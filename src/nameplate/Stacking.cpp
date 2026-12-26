// This file is part of ClassicAPI.
//
// ClassicAPI is free software: you can redistribute it and/or modify it under the terms
// of the GNU General Public License as published by the Free Software Foundation, either
// version 3 of the License, or (at your option) any later version.
//
// ClassicAPI is distributed in the hope that it will be useful, but WITHOUT ANY
// WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR
// PURPOSE. See the GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License along with
// ClassicAPI. If not, see <https://www.gnu.org/licenses/>.

// Nameplate stacking, as the 3.80.2 client lays plates out each frame
// (FUN_1419B5B60: collect FUN_1419B5FA0, stack FUN_1419B6320, glide
// FUN_14194E040, place FUN_14194E700):
//   - nameplateStackingTypes is a bitfield cvar of Enum.NamePlateStackType
//     (None 0, Enemy 1, Friendly 2, registered with it at FUN_140D4B690):
//     bit 1 stacks enemy plates, bit 2 friendly ones. Its default is "\002",
//     an empty bit array (CVar::Bitfield). An enemy plate is one whose unit
//     takes no friendly plate
//     (NamePlate::Side::IsEnemyPlate, the hit-test insets' type);
//   - plates are placed one by one (FUN_1419B5DF0): players first, then elite
//     and boss units, then the rest, each group by nameplateN number
//     (OrderGroup puts bosses before elites, see below). A placed plate keeps
//     its own spot unless it overlaps one placed before it;
//   - each stacking plate moves up onto every placed stacking plate whose box
//     its box overlaps: its centre goes to that plate's centre plus both box
//     half heights plus 0.001. A box is the plate's size times
//     nameplateOverlapH (0.8) across and nameplateOverlapV (1.1) up;
//   - in a stack 6 or more plates tall each plate sits 0.7 of that height
//     above the one below it (0.35 for 0.5), and a plate on one that moved
//     follows it;
//   - a plate glides to its place: each frame its offset covers
//     dt * 0.025 * 60 of the way (2.5% at 60 fps), and back to 0 when it no
//     longer stacks;
//   - while a plate's offset is not 0 (|offset| >= 2.3841858e-07), its bottom
//     stays at or below 92% of the screen height less half its box height;
//     the target's or a soft target's also at or above 10% plus half its box.
// Where this differs from 3.80.2:
//   - 3.80.2 scales the boxes about the screen's corner, which leaves
//     nameplateOverlapH without effect and applies nameplateOverlapV twice to
//     the gap. Here they scale the box about its centre, as their help texts
//     say and as Forever 1.60.1 does (14240c380);
//   - 3.80.2 and Forever put elites (rank 1 and 2) and bosses (the template's
//     boss flag) in one group. The adds of a raid boss are elites too, so there
//     they can push the boss's plate up. Here bosses come first, and a boss is
//     also rank 3, 1.12's own boss rank: the one that shows a skull for the
//     level;
//   - 3.80.2 anchors a plate's BOTTOM at its point; 1.12 hangs its TOP from
//     it, so the clamps on the bottom edge go through the plate's height.
//
// 1.12 keeps every plate apart by itself: LayoutNamePlates seats each plate
// with SeatNamePlate, which moves it off the plates already seated (claim list
// 0) and clamps it onto the screen. With no stacking bit set and no plate
// still gliding back, the hook leaves the whole layout to it. Otherwise:
//   - stacking plates, and plates still gliding back, are placed here first,
//     with the seat's own screen clamp, and claimed into list 0 as the seat
//     claims;
//   - every other plate is seated by the engine after them, so 1.12's own
//     search moves it off the stacked plates as off any seated plate.
// The layout only runs in a frame where a plate was created or moved (the
// world frame's reposition bit). While a plate glides, the world tick sets
// the bit so the next frame lays out again.

#include "Game.h"
#include "Offsets.h"
#include "cvar/Bitfield.h"
#include "cvar/Factory.h"
#include "nameplate/Focus.h"
#include "nameplate/Side.h"
#include "nameplate/Stacking.h"
#include "nameplate/Walk.h"
#include "object/Resolve.h"
#include "storm/List.h"
#include "tick/FrameTick.h"
#include "tick/WorldTick.h"
#include "unit/Flags.h"

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace NamePlate::Stacking {

namespace {

using CVar::Factory::Handle;

constexpr int kBitEnemy = 1;    // Enum.NamePlateStackType.Enemy
constexpr int kBitFriendly = 2; // Enum.NamePlateStackType.Friendly
constexpr uint32_t kRankElite = 1;
constexpr uint32_t kRankRareElite = 2;
constexpr uint32_t kRankWorldBoss = 3;
constexpr int kLongStack = 6;
constexpr float kGap = 0.5f;
constexpr float kLongStackGap = 0.35f;
constexpr float kOverlapSlack = 0.001f;
constexpr float kGlideRate = 0.025f; // FUN_1419B5B60's 0x3CCCCCCD, times 60 by the lerp
constexpr float kNonZero = 2.3841858e-07f;
constexpr float kTopInset = 0.08f;
constexpr float kFocusBottomInset = 0.1f;

Handle g_types = nullptr;
Handle g_overlapH = nullptr;
Handle g_overlapV = nullptr;

// A plate frame this pass places: the unit it shows and its offset up.
struct Glide {
    uint64_t guid;
    float offset;
    bool seen;
};

std::unordered_map<const uint8_t *, Glide> g_glides;
bool g_gliding = false;

struct Plate {
    uint8_t *frame;
    float point[2]; // where the engine hangs the plate's TOP from
    float width, height;
    float cy;     // centre y at offset 0
    float hw, hh; // the box's half extents
    int group;    // OrderGroup: lower is placed first
    int order;    // the nameplateN number, within a group
    bool stacks;
    bool focus; // the target or a soft target
    Glide *glide;
    float target = 0.0f;
    int below = -1; // the plate this one sits on
    int depth = 0;
};

std::vector<Plate> g_plates;
std::vector<int> g_order;
std::vector<int> g_placed;

void *LayoutOf(void *object) { return static_cast<uint8_t *>(object) + Offsets::OFF_FRAME_LAYOUT_SUBOBJECT; }

// The layout's width or height, read as SeatNamePlate reads them.
float Extent(void *layout, uintptr_t slot) {
    using Extent_t = float(__thiscall *)(void *self);
    const auto vtable = *static_cast<const uintptr_t *const *>(layout);
    return reinterpret_cast<Extent_t>(vtable[slot / sizeof(uintptr_t)])(layout);
}

// The nameplateN number of `guid`, or INT_MAX while it has none yet.
int SlotOf(uint64_t guid) {
    const int index = NamePlate::Events::IndexOf(guid);
    return index != 0 ? index : INT_MAX;
}

// Which plates are placed first: 0 a player, 1 a boss, 2 an elite, 3 any other
// unit, 4 none.
int OrderGroup(uint64_t guid) {
    const auto *unit = static_cast<const uint8_t *>(Object::ByGuid(Offsets::TYPEMASK_UNIT, guid));
    if (unit == nullptr)
        return 4;
    if (Unit::Flags::IsPlayerObject(unit))
        return 0;
    const auto *creature = Game::Read<const uint8_t *>(unit, Offsets::OFF_UNIT_CREATURE_CACHE_ROW);
    const bool boss = creature != nullptr && (Game::Read<uint32_t>(creature, Offsets::OFF_CREATURE_TYPE_FLAGS) &
                                              Offsets::CREATURE_TYPE_FLAG_BOSS) != 0;
    using GetCreatureRank_t = uint32_t(__fastcall *)(const void *unit);
    const uint32_t rank = reinterpret_cast<GetCreatureRank_t>(Offsets::FUN_UNIT_GET_CREATURE_RANK)(unit);
    if (boss || rank == kRankWorldBoss)
        return 1;
    return rank == kRankElite || rank == kRankRareElite ? 2 : 3;
}

// The shown plates, in the engine's list order, as LayoutNamePlates walks it.
void Collect(bool stackEnemy, bool stackFriendly, float overlapH, float overlapV) {
    g_plates.clear();
    for (auto &entry : g_glides)
        entry.second.seen = false;
    constexpr int kMaxPlates = 1024; // a broken link must not spin forever
    uintptr_t node = Game::Read<uintptr_t>(Offsets::VAR_NAMEPLATE_LIST_HEAD);
    for (int guard = 0; Storm::IsNode(node) && guard < kMaxPlates; ++guard) {
        auto *frame = reinterpret_cast<uint8_t *>(node);
        node = Game::Read<uintptr_t>(frame, Offsets::OFF_NAMEPLATE_LINK_NEXT);
        const uint64_t guid = Game::Read<uint64_t>(frame, Offsets::OFF_NAMEPLATE_GUID);

        Plate p{};
        p.frame = frame;
        p.point[0] = Game::Read<float>(frame, Offsets::OFF_NAMEPLATE_POINT);
        p.point[1] = Game::Read<float>(frame, Offsets::OFF_NAMEPLATE_POINT + sizeof(float));
        void *layout = LayoutOf(frame);
        p.width = Extent(layout, Offsets::VTBL_LAYOUT_GET_WIDTH);
        p.height = Extent(layout, Offsets::VTBL_LAYOUT_GET_HEIGHT);
        p.cy = p.point[1] - p.height * 0.5f;
        p.hw = p.width * overlapH * 0.5f;
        p.hh = p.height * overlapV * 0.5f;
        p.group = OrderGroup(guid);
        p.order = SlotOf(guid);
        p.stacks = (stackEnemy || stackFriendly) &&
                   (NamePlate::Side::IsEnemyPlate(frame) ? stackEnemy : stackFriendly);
        p.focus = NamePlate::Focus::Rank(guid) != 0;

        // A plate placed here keeps its glide while it stacks or is still
        // gliding back; one back at 0 that no longer stacks, or now showing
        // another unit, goes back to the engine.
        auto it = g_glides.find(frame);
        if (it != g_glides.end() &&
            (it->second.guid != guid || (!p.stacks && it->second.offset == 0.0f))) {
            g_glides.erase(it);
            it = g_glides.end();
        }
        if (it == g_glides.end() && p.stacks)
            it = g_glides.emplace(frame, Glide{guid, 0.0f, false}).first;
        if (it != g_glides.end()) {
            it->second.seen = true;
            p.glide = &it->second;
        }
        g_plates.push_back(p);
    }
}

float Centre(const Plate &p) { return p.cy + p.target; }

bool Overlaps(const Plate &a, const Plate &b) {
    return std::fabs(a.point[0] - b.point[0]) < a.hw + b.hw &&
           std::fabs(Centre(a) - Centre(b)) < a.hh + b.hh;
}

// Each stacking plate, in order, moves up onto every placed plate its box
// overlaps; then a tall stack closes up.
void Stack() {
    g_order.clear();
    for (int i = 0; i < static_cast<int>(g_plates.size()); ++i)
        if (g_plates[i].stacks)
            g_order.push_back(i);
    std::stable_sort(g_order.begin(), g_order.end(), [](int a, int b) {
        const Plate &p = g_plates[a], &q = g_plates[b];
        return p.group != q.group ? p.group < q.group : p.order < q.order;
    });

    // Placed plates, lowest centre first.
    g_placed.clear();
    for (int i : g_order) {
        Plate &p = g_plates[i];
        for (int j : g_placed) {
            const Plate &q = g_plates[j];
            if (!Overlaps(p, q))
                continue;
            p.target = Centre(q) + p.hh + q.hh + kOverlapSlack - p.cy;
            p.below = j;
        }
        const auto at = std::find_if(g_placed.begin(), g_placed.end(),
                                     [&p](int k) { return Centre(p) < Centre(g_plates[k]); });
        g_placed.insert(at, i);
    }

    // A plate's depth is the length of the longest stack it is part of
    // (FUN_1419B62D0), counted from each top plate down.
    for (size_t n = g_placed.size(); n-- > 1;) {
        const int top = g_placed[n];
        if (g_plates[top].depth != 0)
            continue;
        int length = 1;
        for (int k = g_plates[top].below; k >= 0; k = g_plates[k].below)
            ++length;
        for (int k = top; k >= 0; k = g_plates[k].below)
            g_plates[k].depth = std::max(g_plates[k].depth, length);
    }

    // Lowest first: a plate in a long stack sits closer on the one below it,
    // and a plate on one that moved here follows it (depth -1 marks a moved
    // plate).
    for (int i : g_placed) {
        Plate &p = g_plates[i];
        if (p.below < 0) {
            p.depth = 0;
            continue;
        }
        const Plate &q = g_plates[p.below];
        float gap = kGap;
        if (p.depth >= kLongStack) {
            gap = kLongStackGap;
        } else if (q.depth != -1) {
            p.depth = 0;
            continue;
        }
        p.target = std::max(0.0f, Centre(q) + (p.hh + q.hh) * 2.0f * gap - p.cy);
        p.depth = -1;
    }
}

// SeatNamePlate's clamp: up to `lo`, then down to `hi`, which wins.
float ClampSeat(float value, float lo, float hi) {
    const float raised = value < lo ? lo : value;
    return raised >= hi ? hi : raised;
}

// Moves the plate a step along its glide, anchors it there and claims its
// rect, as SeatNamePlate does past its search.
void Place(const Plate &p, Glide &glide, void *rootLayout, float step, float screenW, float screenH) {
    glide.offset = (1.0f - step) * glide.offset + step * p.target;
    if (std::fabs(p.target - glide.offset) < kNonZero)
        glide.offset = p.target;
    else
        g_gliding = true;

    const float halfW = p.width * 0.5f;
    const float halfH = p.height * 0.5f;
    float top = p.point[1] + glide.offset;
    if (std::fabs(glide.offset) >= kNonZero) {
        const float halfBox = p.hh;
        const float highest = (screenH - screenH * kTopInset) - halfBox;
        float bottom = top - p.height;
        if (!p.focus) {
            if (highest <= bottom)
                bottom = highest;
        } else {
            const float lowest = screenH * kFocusBottomInset + halfBox;
            if (bottom < lowest)
                bottom = lowest;
            else if (highest <= bottom)
                bottom = highest;
        }
        top = bottom + p.height;
    }
    const float x = ClampSeat(p.point[0], halfW, screenW - halfW);
    top = ClampSeat(top, halfH, screenH - halfH);

    float rect[4] = {top, x - halfW, top - p.height, x + halfW}; // top, left, bottom, right
    reinterpret_cast<void(__fastcall *)(float *)>(Offsets::FUN_SCREEN_RECT_NORMALIZE)(rect);
    reinterpret_cast<void(__fastcall *)(int, const float *)>(Offsets::FUN_SCREEN_RECT_CLAIM)(
        Offsets::SCREEN_RECTS_NAMEPLATES, rect);

    void *layout = LayoutOf(p.frame);
    reinterpret_cast<void(__fastcall *)(void *)>(Offsets::FUN_LAYOUT_CLEAR_ALL_POINTS)(layout);
    using SetPoint_t = void(__thiscall *)(void *layout, int point, void *relative, int relativePoint, float x,
                                          float y, int flag);
    reinterpret_cast<SetPoint_t>(Offsets::FUN_REGION_SET_POINT)(layout, Offsets::FRAMEPOINT_TOP, rootLayout,
                                                                Offsets::FRAMEPOINT_BOTTOMLEFT, x, top, 1);
}

using Layout_t = void(__fastcall *)(void *worldFrame);
Layout_t g_original = nullptr;

void __fastcall Layout_h(void *worldFrame) {
    const bool stackEnemy = CVar::Bitfield::Get(g_types, kBitEnemy);
    const bool stackFriendly = CVar::Bitfield::Get(g_types, kBitFriendly);
    if (worldFrame == nullptr || (!stackEnemy && !stackFriendly && g_glides.empty())) {
        g_glides.clear();
        g_gliding = false;
        g_original(worldFrame);
        return;
    }

    Collect(stackEnemy, stackFriendly, CVar::Factory::GetFloat(g_overlapH, 1.0f),
            CVar::Factory::GetFloat(g_overlapV, 1.0f));
    Stack();

    void *rootLayout = LayoutOf(worldFrame);
    const float step = std::clamp(Tick::FrameTick::Elapsed() * kGlideRate * 60.0f, 0.0f, 1.0f);
    const float screenW = Game::Read<float>(Offsets::VAR_COORD_DDC_WIDTH_SCALE);
    const float screenH = Game::Read<float>(Offsets::VAR_COORD_DDC_HEIGHT_SCALE);
    g_gliding = false;
    for (const Plate &p : g_plates)
        if (p.glide != nullptr)
            Place(p, *p.glide, rootLayout, step, screenW, screenH);

    using Seat_t = void(__fastcall *)(int id, void *layout, void *root, const float *point, int flag);
    for (const Plate &p : g_plates) {
        if (p.glide != nullptr)
            continue;
        const float point[2] = {p.point[0], p.point[1]};
        reinterpret_cast<Seat_t>(Offsets::FUN_NAMEPLATE_SEAT)(Offsets::SCREEN_RECTS_NAMEPLATES, LayoutOf(p.frame),
                                                               rootLayout, point, 0);
    }
    reinterpret_cast<void(__cdecl *)()>(Offsets::FUN_LAYOUT_QUEUE_DRAIN)();

    // A plate no longer shown is forgotten.
    for (auto it = g_glides.begin(); it != g_glides.end();) {
        if (it->second.seen)
            ++it;
        else
            it = g_glides.erase(it);
    }
}

const Game::HookAutoRegister _hook{Offsets::FUN_NAMEPLATE_LAYOUT, reinterpret_cast<void *>(&Layout_h),
                                   reinterpret_cast<void **>(&g_original)};

// Lays the plates out again in the next frame.
void RequestLayout() {
    void *worldFrame = Game::Read<void *>(Offsets::VAR_GAME_STATE_PTR);
    if (worldFrame != nullptr)
        reinterpret_cast<void(__fastcall *)(void *)>(Offsets::FUN_WORLDFRAME_SET_NAMEPLATE_UPDATE)(worldFrame);
}

void OnWorldTick() {
    if (g_gliding)
        RequestLayout();
}

const Tick::WorldTick::AutoSubscribe _tick{&OnWorldTick};

int __fastcall OnChange(Handle, const char *, const char *, void *) {
    RequestLayout();
    return 1;
}

const Game::Lua::EnumIntegerEntry kStackTypeEntries[] = {{"None", 0}, {"Enemy", 1}, {"Friendly", 2}};

void Register() {
    Game::Lua::RegisterIntegerEnum("Enum", "NamePlateStackType", kStackTypeEntries, "NamePlate");
    g_types = CVar::Factory::Register("nameplateStackingTypes",
                                      "Determines which types of nameplates stack to prevent overlapping each other.",
                                      Offsets::CVAR_CATEGORY_GAME, "\x02", &OnChange);
    g_overlapH = CVar::Factory::Register("nameplateOverlapH", "Percentage amount for horizontal overlap of nameplates",
                                         Offsets::CVAR_CATEGORY_GAME, "0.8", &OnChange);
    g_overlapV = CVar::Factory::Register("nameplateOverlapV", "Percentage amount for vertical overlap of nameplates",
                                         Offsets::CVAR_CATEGORY_GAME, "1.1", &OnChange);
}

const Game::ModuleAutoRegister _autoreg{&Register};

} // namespace

bool IsOn() { return CVar::Bitfield::Get(g_types, kBitEnemy) || CVar::Bitfield::Get(g_types, kBitFriendly); }

} // namespace NamePlate::Stacking
