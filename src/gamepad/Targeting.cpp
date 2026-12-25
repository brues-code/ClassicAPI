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

// C_GamepadTargeting: while it is on, the Camera stick points from the
// character to a unit on the screen, and that unit becomes the target. Read
// in the _forever_ 1.60.1 client (build 71619: the frame step 0x1425E7C30, the
// test of one unit 0x1425E7930).
//
// Each frame:
//   1. The stick. Shorter than GamepadTargetingAnalogDeadzone it points
//      nowhere. Let back by more than GamepadTargetingAnalogPullbackThreshold
//      from the farthest it was, it points nowhere either, so a released stick
//      does not sweep to another unit on its way to the centre. The farthest
//      length follows the stick down, two thresholds behind.
//   2. The candidates are those of the soft targets (Target::Priority) that are
//      units, in view, and fit the filter; an enemy must also be in the frustum
//      and in range. Of the creature types that Tab never targets, the newer
//      client leaves out all but critters; critters are 1.12's only such type
//      (CreatureType.dbc), so that flag plays no part here.
//   3. The pick, on the screen in DDC units, from the character's position
//      (the middle of the lower edge when that is behind the camera): the
//      nearest unit whose position the stick's line passes within kLineRadius
//      of; with none on the line, the one at the smallest angle to it.
//   4. The unit is set as a chosen target. Disable's answer is whether the
//      unit was already the chosen target when the last frame picked it.
//
// The newer client's screen point has a third component, the projected depth,
// which is the same for every point there (a reversed, infinite projection:
// its depth column is 0 but for the constant 0.2), so the pick is in two
// dimensions here.
//
// While a spell waits for its target, 1.12's setter gives it the unit (or
// raises the wrong-target error) on every call, so a unit is then handed to it
// once, not each frame.
//
// Not here: the arrow under the character (a model 1.12 cannot load) and the
// aimed unit's own outline. The unit is lit as any target is.

#include "gamepad/Targeting.h"

#include "Game.h"
#include "Offsets.h"
#include "cvar/Factory.h"
#include "gamepad/Device.h"
#include "gamepad/GamePad.h"
#include "gamepad/Names.h"
#include "gamepad/State.h"
#include "lua/Arg.h"
#include "object/Resolve.h"
#include "target/Priority.h"
#include "target/Reason.h"
#include "tick/FrameTick.h"
#include "unit/Identity.h"
#include "unit/Position.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdint>

namespace GamePad::Targeting {

namespace {

namespace Priority = ::Target::Priority;
namespace Reason = ::Target::Reason;

enum Filter : uint32_t { Hostile = 0, Friendly = 1, All = 2 };

constexpr float kLineRadius = 0.03f;

struct Point {
    float x, y;
};

CVar::Factory::Handle g_deadzone = nullptr;
CVar::Factory::Handle g_pullback = nullptr;

bool g_enabled = false;
bool g_alreadySelected = false;
uint32_t g_filter = All;
float g_farthest = 0.0f; // the stick's farthest length, following it down
uint64_t g_aimed = 0;

void Reset() {
    g_enabled = false;
    g_alreadySelected = false;
    g_filter = All;
    g_farthest = 0.0f;
    g_aimed = 0;
}

// The direction the stick points in, by the deadzone and the pullback rule;
// false when it points nowhere.
bool StickDirection(const State::StickValue &stick, Point &direction) {
    if (stick.len < CVar::Factory::GetFloat(g_deadzone)) {
        g_farthest = 0.0f;
        return false;
    }
    const float pullback = CVar::Factory::GetFloat(g_pullback);
    const float length = std::min(stick.len, 1.0f);
    g_farthest = std::max(length, std::min(g_farthest, length + 2.0f * pullback));
    if (std::max(g_farthest - pullback, 0.0f) > length)
        return false;
    const float scale = 1.0f / std::sqrt(stick.x * stick.x + stick.y * stick.y);
    direction = {stick.x * scale, stick.y * scale};
    return true;
}

// A world position on the screen, also outside its edges; false behind the
// camera, where the engine writes nothing.
bool Project(void *worldFrame, const float *world, Point &out) {
    using ScreenCoords_t = bool(__thiscall *)(void *worldFrame, const float *world, float *screen);
    float screen[2] = {FLT_MAX, FLT_MAX};
    reinterpret_cast<ScreenCoords_t>(Offsets::FUN_WORLDFRAME_GET_SCREEN_COORDS)(worldFrame, world,
                                                                              screen);
    out = {screen[0], screen[1]};
    return screen[0] != FLT_MAX;
}

bool Fits(uint32_t flags) {
    constexpr uint32_t kSeen = Priority::Visible | Priority::Unit;
    constexpr uint32_t kReachable = Priority::InFrustum | Priority::InRange;
    if ((flags & kSeen) != kSeen)
        return false;
    const bool enemy = (flags & Priority::Enemy) != 0;
    if (enemy && (flags & kReachable) != kReachable)
        return false;
    if (g_filter == Hostile)
        return enemy;
    if (g_filter == Friendly)
        return !enemy && (flags & (Priority::Dead | Priority::Friend)) != Priority::Dead;
    return true;
}

// The unit the direction picks, or 0.
uint64_t Pick(void *worldFrame, const Point &origin, const Point &direction) {
    uint64_t best = 0;
    bool onLine = false;
    float nearest = FLT_MAX;
    float straightest = -2.0f;
    for (size_t rank = 0; rank < Priority::TabSize(); ++rank) {
        if (!Fits(Priority::TabFlags(rank)))
            continue;
        const uint64_t guid = Priority::TabGuid(rank);
        float world[3];
        Point at;
        if (!Unit::Position::Read(Object::ByGuid(Offsets::TYPEMASK_UNIT, guid), world) ||
            !Project(worldFrame, world, at))
            continue;
        const float dx = at.x - origin.x, dy = at.y - origin.y;
        const float distanceSq = dx * dx + dy * dy;
        const float along = dx * direction.x + dy * direction.y;
        constexpr float kRadiusSq = kLineRadius * kLineRadius;
        if ((along >= 0.0f || distanceSq <= kRadiusSq) &&
            distanceSq - along * along <= kRadiusSq) {
            onLine = true;
            if (distanceSq < nearest) {
                nearest = distanceSq;
                best = guid;
            }
        } else if (!onLine) {
            const float cosine = along / std::sqrt(distanceSq);
            if (cosine > straightest) {
                straightest = cosine;
                best = guid;
            }
        }
    }
    return best;
}

void OnFrameTick() {
    if (!g_enabled || !Object::RegistryReady())
        return;
    const uint32_t id = ActiveID();
    const Device::Slot *slot = Device::SlotByID(id);
    void *worldFrame = Game::Read<void *>(Offsets::VAR_GAME_STATE_PTR);
    void *player = const_cast<uint8_t *>(Unit::Identity::PlayerObject());
    if (!Started() || slot == nullptr || !slot->connected || player == nullptr ||
        worldFrame == nullptr ||
        Game::Read<void *>(worldFrame, Offsets::OFF_GAME_STATE_CAMERA_PTR) == nullptr)
        return;

    Point direction;
    if (!StickDirection(State::MappedOf(id).sticks[Names::Camera], direction)) {
        g_aimed = 0;
        return;
    }
    float world[3];
    Point origin;
    if (!Unit::Position::Read(player, world) || !Project(worldFrame, world, origin))
        origin = {0.5f, 0.0f};

    const uint64_t guid = Pick(worldFrame, origin, direction);
    const uint64_t before = g_aimed;
    g_aimed = guid;
    if (guid == 0)
        return;
    g_alreadySelected = Reason::Selection() == guid && Reason::Current() == Reason::Chosen;
    if (guid != before || Game::Read<uint32_t>(Offsets::VAR_SPELL_TARGETING_FLAGS) == 0)
        Reason::Set(guid, Reason::Chosen);
}

const Tick::FrameTick::AutoSubscribe _tick{&OnFrameTick};
const Game::ReloadAutoRegister _reload{&Reset};

// --- Lua --------------------------------------------------------------------

int __fastcall Script_Enable(void *) {
    g_enabled = true;
    g_alreadySelected = false;
    g_aimed = 0;
    Priority::Refresh();
    return 0;
}

int __fastcall Script_Disable(void *L) {
    g_enabled = false;
    Game::Lua::PushBool(L, g_alreadySelected);
    return 1;
}

int __fastcall Script_SetFilter(void *L) {
    Game::Lua::Arg::Enum(L, 1, "Usage: C_GamepadTargeting.SetFilter(filter)", All, g_filter);
    return 0;
}

const Game::Lua::EnumIntegerEntry kFilters[] = {
    {"Hostile", Hostile}, {"Friendly", Friendly}, {"All", All}};

const Game::Doc::Field kDisableRets[] = {
    Game::Doc::Req("targetAlreadySelected", "bool",
                   "True when the stick picked the unit that was already your target."),
};
const Game::Doc::Field kFilterArgs[] = {
    Game::Doc::Req("filter", "GamepadTargetingFilters", "The units to pick from."),
};
const Game::Doc::Function kEnable{
    "Starts targeting with the camera stick: the unit it points to becomes your target.", {}, {}};
const Game::Doc::Function kDisable{"Stops targeting with the camera stick.", {}, kDisableRets};
const Game::Doc::Function kSetFilter{"Sets which units the camera stick can target.", kFilterArgs,
                                     {}};

void RegisterCVars() {
    g_deadzone = CVar::Factory::Register(
        "GamepadTargetingAnalogDeadzone",
        "Magnitude of input the stick must receive for analog targeting to take effect (0.0-1.0)",
        Offsets::CVAR_CATEGORY_GAME, "0.6");
    g_pullback = CVar::Factory::Register(
        "GamepadTargetingAnalogPullbackThreshold",
        "Magnitude difference at which analog targeting turns itself off (0.0-1.0)",
        Offsets::CVAR_CATEGORY_GAME, "0.15");
}

void RegisterLuaFunctions() {
    constexpr const char *kNamespace = "C_GamepadTargeting";
    Game::Lua::RegisterTableFunction(kNamespace, "Enable", &Script_Enable, &kEnable);
    Game::Lua::RegisterTableFunction(kNamespace, "Disable", &Script_Disable, &kDisable);
    Game::Lua::RegisterTableFunction(kNamespace, "SetFilter", &Script_SetFilter, &kSetFilter);
    Game::Lua::RegisterIntegerEnum("Enum", "GamepadTargetingFilters", kFilters,
                                   "GamepadTargeting");
}

const Game::GlueModuleAutoRegister _cvars{&RegisterCVars};
const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

bool HoldsCamera() { return g_enabled; }

} // namespace GamePad::Targeting
