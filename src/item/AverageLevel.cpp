// This file is part of ClassicAPI.
//
// ClassicAPI is free software: you can redistribute it and/or modify it under the terms
// of the GNU General Public License as published by the Free Software Foundation, either
// version 3 of the License, or (at your option) any later version.
//
// ClassicAPI is distributed in the hope that it will be useful, but WITHOUT ANY
// WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR
// PURPOSE. See the GNU General Public License for more details.

// `GetAverageItemLevel()` → `(avgItemLevel, avgItemLevelEquipped,
// avgItemLevelPvp)` and `PLAYER_AVG_ITEM_LEVEL_UPDATE`, shaped as the 3.80.2
// client has them, over 4.3.4's calculation.
//
// 3.80.2 computes nothing (docs/notes/average-item-level-3802.md): the server
// sends six averages (Enum.AvgItemLevelCategories) in a player field, the
// script (0x1419BF850) returns Base, EquippedBase and PvP from it, and a
// change handler on that field (0x141450320) signals the event, with no
// payload, for the active player only. 3.80.2 has no READY event. Our server
// sends no such field, so the numbers come from 4.3.4's client-side
// calculation, the newest one a client shipped:
// `CGCharacterInfo::CalculateAverageItemLevel` (0x0097E0F0) — wowdecomp15595
// Ui/PaperDollInfoFrame.cpp.
//
// The calculation:
//   - Walks player inventory slots 0..18 (equipped only) or 0..last bank bag
//     (everything). An item that is a container contributes its CONTENTS,
//     not itself, so equipped bags, bank bags and quivers are looked inside
//     and an empty bag in the backpack adds nothing.
//   - Skips any item the player cannot use (`CGPlayer_C::CanUseItem`) and
//     any with inventory type 0.
//   - Keeps the best item level per INVENTORY TYPE, plus the second best for
//     rings, trinkets and one-hand weapons (the types that fill two slots).
//   - Merges chest + robe, and ranged + thrown + ranged-right + relic.
//   - Weapons: a player who can dual wield takes the two best of {main-hand
//     only, best of shield / off-hand / held-in-off-hand, best one-hand,
//     second one-hand}; anyone else takes max(main-hand only, one-hand) and
//     max(held-in-off-hand, shield). The answer is the better of
//     (rest + mainHand + offHand) / 17 and (rest + twoHand) / 16, in float.
//
// 1.12 differences, each the vanilla form of the same rule:
//   - Dual wield: 4.3.4 hard-codes the classes that learn Dual Wield (and
//     adds two two-handers for a Titan's Grip warrior). We ask whether this
//     character has learned Dual Wield (Spell::Known::CanDualWield). No
//     Titan's Grip, so the second-two-hander bucket is gone.
//   - The everything walk ends at INVMGR_BANK_BAG_LAST_SLOT (68), 1.12's last
//     bank-bag slot (4.3.4: 73). Reading the GUID array directly reaches the
//     bank without the bank window open, as 4.3.4's walk does.
//   - A container whose own record is missing is still looked inside, so
//     one pass requests every missing record (see Calculate).
//   - Quiver (type 27) is zeroed with the other non-slot types. 1.12's
//     quivers are containers, so the walk already looks inside them; 4.3.4
//     had no quivers to zero.
//
// The PvP average is avgItemLevel. 1.12 items have no PvP item level, and
// retail's paper doll (PaperDollFrame_SetItemLevel) shows the PvP line only
// when it differs from avgItemLevel, so the two are the same measure.
//
// The stored answer stands for 3.80.2's field: the last COMPLETE answer.
// Every call recomputes it, so a call is always current (a BAG_UPDATE
// handler sees the new bag), and the event fires at the tail of the frame in
// which the stored answer changed. To see a change no call asked about, the
// module also recomputes at the frame tail after any input of the
// calculation changed:
//   - the items: Bag::UpdateDelayed (bags, bank, worn items' fields — the
//     BAG_UPDATE sources; 4.3.4's container update is where its dirty flag
//     is set), plus the 19 worn-slot fields, because an item destroyed in a
//     worn slot changes no bag;
//   - item records: the last load this module waits on finishing;
//   - world entry (4.3.4's CGCharacterInfo::EnterWorld sets the flag);
//   - CanUseItem's inputs (0x005EA930): level (UNIT_LEVEL), proficiency
//     (SMSG_SET_PROFICIENCY, which signals nothing), skills
//     (SKILL_LINES_CHANGED), spells and Dual Wield (SPELLS_CHANGED), honor
//     rank and PvP medals (their player fields), reputation (UPDATE_FACTION).
//     4.3.4 marks none of these, so a level-up there leaves the average stale
//     until the next bag change.
// The tail runs from Tick::WorldTick, in no set order against
// Bag::UpdateDelayed's drain, so a bag change can be seen a frame later.
// The answer survives /reload as the field does: a reload fires nothing
// unless the answer changed.
//
// Missing records. 4.3.4 requests each uncached record with a callback,
// counts the outstanding ones, returns 0 from the calculation while any are
// out, and keeps the last complete answer meanwhile. We do the same through
// `Item::Data::WarmCache` (the module that owns every item query and its
// world gate / rate limit), waiting on the set of itemIDs and observing
// completions with a `LoadSubscriber`. When the last arrives, 4.3.4 fires
// PLAYER_AVG_ITEM_LEVEL_READY; here it marks the answer for a recompute, and
// UPDATE fires only if the completed answer differs. A FAILED load also
// leaves the set (4.3.4 only counts successes down, which strands the answer
// until logout), but a wait with a failure in it marks nothing: a recompute
// would only send the failed query again, after every failure. A query lost
// to a loading screen fails after its resends, and the next input change or
// call asks again.

#include "Game.h"
#include "Offsets.h"
#include "bag/UpdateDelayed.h"
#include "event/Custom.h"
#include "event/EnteringWorld.h"
#include "event/SignalHook.h"
#include "item/Data.h"
#include "item/ID.h"
#include "item/Location.h"
#include "item/Record.h"
#include "net/PacketDispatch.h"
#include "object/Resolve.h"
#include "player/ActiveWatchers.h"
#include "player/CanUseItem.h"
#include "spell/Known.h"
#include "tick/WorldTick.h"
#include "unit/Identity.h"
#include "unit/TokenEvents.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <utility>
#include <vector>

namespace Item::AverageLevel {

namespace {

constexpr const char *kUpdateEvent = "PLAYER_AVG_ITEM_LEVEL_UPDATE";
const Game::Doc::Event kUpdateDoc{"PaperDollInfo",
                                  "Fires when the player's average item level changes.", {}};
const Event::Custom::AutoReserve _reserveUpdate{kUpdateEvent, &kUpdateDoc};

// Inventory types (ItemRecord InventoryType).
constexpr uint32_t kTypeBody = 4;
constexpr uint32_t kTypeChest = 5;
constexpr uint32_t kTypeFinger = 11;
constexpr uint32_t kTypeTrinket = 12;
constexpr uint32_t kTypeWeapon = 13;
constexpr uint32_t kTypeShield = 14;
constexpr uint32_t kTypeRanged = 15;
constexpr uint32_t kType2HWeapon = 17;
constexpr uint32_t kTypeBag = 18;
constexpr uint32_t kTypeTabard = 19;
constexpr uint32_t kTypeRobe = 20;
constexpr uint32_t kTypeWeaponMainHand = 21;
constexpr uint32_t kTypeWeaponOffHand = 22;
constexpr uint32_t kTypeHoldable = 23;
constexpr uint32_t kTypeAmmo = 24;
constexpr uint32_t kTypeThrown = 25;
constexpr uint32_t kTypeRangedRight = 26;
constexpr uint32_t kTypeQuiver = 27;
constexpr uint32_t kTypeRelic = 28;
constexpr int kTypeCount = 29;

constexpr int kLastEquippedSlot = 18; // 0-based: INVSLOT_TABARD

// Item IDs whose records the last calculation asked for and that have not
// loaded yet (4.3.4's m_avgItemLevelPending, as a set so each completion
// is matched to its item).
std::vector<uint32_t> g_waiting;
// A load in the current wait failed.
bool g_loadFailed = false;
// The last complete answer (m_avgItemLevel / m_avgItemLevelEquipped; 3.80.2's
// Base and EquippedBase).
float g_avgItemLevel = 0.0f;
float g_avgItemLevelEquipped = 0.0f;
// An input of the calculation changed since the last calculation
// (4.3.4's m_avgItemLevelDirty).
bool g_dirty = false;
// The stored answer changed since PLAYER_AVG_ITEM_LEVEL_UPDATE last fired.
bool g_changed = false;

struct Levels {
    int32_t byType[kTypeCount] = {};
    int32_t secondFinger = 0;
    int32_t secondTrinket = 0;
    int32_t secondWeapon = 0;
};

// UpdateBestItemLevel (0x0097B360).
void UpdateBest(int32_t level, int32_t *best, int32_t *second) {
    if (second == nullptr) {
        *best = std::max(*best, level);
    } else if (level > *best) {
        *second = *best;
        *best = level;
    } else if (level > *second) {
        *second = level;
    }
}

struct Walk {
    const uint8_t *player;
    Levels levels;
    bool incomplete = false; // a record is missing
};

// The record for `item`, or nullptr after queuing its load and noting the
// wait.
const uint8_t *RecordOrWait(Walk &walk, const uint8_t *item) {
    const int itemID = Item::ID::FromCGItem(item);
    if (itemID <= 0)
        return nullptr;
    if (const uint8_t *record = Item::PeekRecord(static_cast<uint32_t>(itemID)))
        return record;
    walk.incomplete = true;
    if (Item::Data::WarmCache(static_cast<uint32_t>(itemID)) &&
        std::find(g_waiting.begin(), g_waiting.end(), static_cast<uint32_t>(itemID)) ==
            g_waiting.end())
        g_waiting.push_back(static_cast<uint32_t>(itemID));
    return nullptr;
}

// The player can use the item and it has an inventory type.
bool IsUsable(const Walk &walk, const uint8_t *record) {
    return Player::CanUseItem::Check(walk.player, record) &&
           Game::Read<uint32_t>(record, Offsets::OFF_ITEMSTATS_INVENTORY_TYPE) != 0;
}

// The record of a usable, equippable item, else nullptr.
const uint8_t *UsableRecord(Walk &walk, const uint8_t *item) {
    const uint8_t *record = RecordOrWait(walk, item);
    return record != nullptr && IsUsable(walk, record) ? record : nullptr;
}

void Bucket(Levels &levels, const uint8_t *record) {
    const uint32_t type = Game::Read<uint32_t>(record, Offsets::OFF_ITEMSTATS_INVENTORY_TYPE);
    if (type >= static_cast<uint32_t>(kTypeCount))
        return;
    int32_t *second = nullptr;
    switch (type) {
    case kTypeFinger:
        second = &levels.secondFinger;
        break;
    case kTypeTrinket:
        second = &levels.secondTrinket;
        break;
    case kTypeWeapon:
        second = &levels.secondWeapon;
        break;
    default:
        break;
    }
    UpdateBest(static_cast<int32_t>(
                   Game::Read<uint32_t>(record, Offsets::OFF_ITEMSTATS_ITEM_LEVEL)),
               &levels.byType[type], second);
}

const uint64_t *GuidArray(const uint8_t *invMgr, int &count) {
    count = static_cast<int>(Game::Read<uint32_t>(invMgr, Offsets::OFF_INVMGR_SLOT_COUNT));
    return Game::Read<const uint64_t *>(invMgr, Offsets::OFF_INVMGR_GUID_ARRAY);
}

void WalkContainer(Walk &walk, const uint8_t *container) {
    auto *invMgr = static_cast<const uint8_t *>(Item::Location::ContainerInventory(container));
    if (invMgr == nullptr)
        return;
    int count = 0;
    const uint64_t *guids = GuidArray(invMgr, count);
    if (guids == nullptr)
        return;
    for (int i = 0; i < count; ++i) {
        const uint8_t *item = Item::Location::ResolveByGUID(guids[i]);
        if (item == nullptr)
            continue;
        if (const uint8_t *record = UsableRecord(walk, item))
            Bucket(walk.levels, record);
    }
}

// `complete` is cleared when there is no answer: a record is missing (its
// load queued) or the player and its inventory are not there. The 0
// returned then is not an answer.
float Calculate(bool equippedOnly, bool &complete) {
    const uint8_t *player = Unit::Identity::PlayerObject();
    const uint8_t *invMgr = Unit::Identity::PlayerInventoryManager();
    int count = 0;
    const uint64_t *guids = invMgr != nullptr ? GuidArray(invMgr, count) : nullptr;
    if (!g_waiting.empty() || player == nullptr || guids == nullptr) {
        complete = false;
        return 0.0f;
    }

    Walk walk{player};
    const int lastSlot =
        std::min(equippedOnly ? kLastEquippedSlot : Offsets::INVMGR_BANK_BAG_LAST_SLOT, count - 1);
    for (int slot = 0; slot <= lastSlot; ++slot) {
        const uint8_t *item = Item::Location::ResolveByGUID(guids[slot]);
        if (item == nullptr)
            continue;
        const uint8_t *record = RecordOrWait(walk, item);
        const auto *container = static_cast<const uint8_t *>(
            Object::ByGuid(Offsets::TYPEMASK_CONTAINER, guids[slot], "AverageLevel"));
        // A container whose own record is still loading is walked anyway,
        // only to queue its contents' loads in this same pass; the walk is
        // already incomplete, so nothing it buckets is used. 4.3.4 skips
        // it, which costs a second round once the bag's record arrives.
        if (record == nullptr) {
            if (container != nullptr)
                WalkContainer(walk, container);
            continue;
        }
        if (!IsUsable(walk, record))
            continue;
        if (container != nullptr)
            WalkContainer(walk, container);
        else
            Bucket(walk.levels, record);
    }
    if (walk.incomplete) {
        complete = false;
        return 0.0f;
    }

    int32_t *lv = walk.levels.byType;
    const int32_t ranged =
        std::max({lv[kTypeRangedRight], lv[kTypeRelic], lv[kTypeThrown], lv[kTypeRanged]});
    const int32_t twoHand = lv[kType2HWeapon];
    int32_t mainHand;
    int32_t offHand;
    if (Spell::Known::CanDualWield()) {
        int32_t weapons[4] = {
            lv[kTypeWeaponMainHand],
            std::max({lv[kTypeShield], lv[kTypeWeaponOffHand], lv[kTypeHoldable]}),
            lv[kTypeWeapon],
            walk.levels.secondWeapon,
        };
        std::sort(std::begin(weapons), std::end(weapons), std::greater<int32_t>());
        mainHand = weapons[0];
        offHand = weapons[1];
    } else {
        mainHand = std::max(lv[kTypeWeaponMainHand], lv[kTypeWeapon]);
        offHand = std::max(lv[kTypeHoldable], lv[kTypeShield]);
    }

    for (uint32_t type : {0u, kTypeBody, kTypeRelic, kType2HWeapon, kTypeBag, kTypeTabard,
                          kTypeWeapon, kTypeShield, kTypeRanged, kTypeWeaponMainHand,
                          kTypeWeaponOffHand, kTypeHoldable, kTypeAmmo, kTypeThrown,
                          kTypeRangedRight, kTypeQuiver})
        lv[type] = 0;
    lv[kTypeChest] = std::max(lv[kTypeChest], lv[kTypeRobe]);
    lv[kTypeRobe] = 0;

    int32_t total = 0;
    for (int type = 1; type < kTypeCount; ++type)
        total += lv[type];
    total += walk.levels.secondFinger + walk.levels.secondTrinket + ranged;
    const float oneHanded = static_cast<float>(total + mainHand + offHand) * (1.0f / 17.0f);
    const float twoHanded = static_cast<float>(total + twoHand) * (1.0f / 16.0f);
    return oneHanded > twoHanded ? oneHanded : twoHanded;
}

// Recomputes. A complete answer is stored, and noted for the event when it
// differs. While loads are out nothing is calculated and the dirty flag
// stays for after them (OnItemLoaded).
void Refresh() {
    if (!g_waiting.empty())
        return;
    g_dirty = false;
    bool complete = true;
    const float total = Calculate(false, complete);
    const float equipped = Calculate(true, complete);
    if (!complete)
        return;
    if (total != g_avgItemLevel || equipped != g_avgItemLevelEquipped)
        g_changed = true;
    g_avgItemLevel = total;
    g_avgItemLevelEquipped = equipped;
}

// --- Inputs of the calculation --------------------------------------------

void MarkDirty() { g_dirty = true; }

// Player::ActiveWatchers callback: runs only when the field's bytes changed.
int __fastcall OnPlayerFieldChanged(uint32_t /*fieldOffset*/, uint32_t /*size*/,
                                    uint32_t /*guidLo*/, uint32_t /*guidHi*/,
                                    const void * /*oldValues*/, void * /*userArg*/) {
    g_dirty = true;
    return 1;
}

void OnUnitEvent(uint64_t guid, uint32_t eventId) {
    if (eventId == Offsets::UNIT_EVENT_UNIT_LEVEL && guid != 0 &&
        guid == Unit::Identity::PlayerGuid())
        g_dirty = true;
}

// Runs before the engine's handler stores the mask; the recompute is at the
// frame tail, after it.
void OnPacket(uint32_t opcode, Net::CDataStore * /*packet*/) {
    if (opcode == Offsets::SMSG_SET_PROFICIENCY)
        g_dirty = true;
}

void OnItemLoaded(uint32_t itemID, bool success) {
    const auto it = std::find(g_waiting.begin(), g_waiting.end(), itemID);
    if (it == g_waiting.end())
        return;
    g_waiting.erase(it);
    if (!success)
        g_loadFailed = true;
    if (!g_waiting.empty())
        return;
    if (!g_loadFailed)
        g_dirty = true;
    g_loadFailed = false;
}

// A worn slot's GUID field (slot = (offset - 0x4A8) >> 3), one watch per
// slot as the engine's own slot watchers and Bag::BankUpdate's are.
constexpr uint32_t EquipSlotOffset(size_t slot) {
    return static_cast<uint32_t>(Offsets::OFF_DESC_PLAYER_EQUIP_FIRST + slot * sizeof(uint64_t));
}

using Player::ActiveWatchers::AutoWatch;
using Player::ActiveWatchers::Watch;

template <class Slots> struct EquipSlotWatches;
template <size_t... I> struct EquipSlotWatches<std::index_sequence<I...>> {
    const AutoWatch watches[sizeof...(I)]{
        AutoWatch{Watch{EquipSlotOffset(I), sizeof(uint64_t), &OnPlayerFieldChanged}}...};
};

const Bag::UpdateDelayed::AutoSubscribe _bags{&MarkDirty};
const EquipSlotWatches<std::make_index_sequence<Offsets::DESC_PLAYER_EQUIP_SLOTS>> _equipSlots;
const Item::Data::LoadSubscriber _loads{&OnItemLoaded};
const Event::EnteringWorld::AutoObserve _enterWorld{&MarkDirty};
const Unit::TokenEvents::AutoObserve _level{&OnUnitEvent};
const Net::PacketDispatch::AutoSubscribe _proficiency{&OnPacket};
const Event::SignalHook::AutoObserve _skills{Offsets::EVENT_SKILL_LINES_CHANGED, &MarkDirty};
const Event::SignalHook::AutoObserve _spells{Offsets::EVENT_SPELLS_CHANGED, &MarkDirty};
const AutoWatch _honorRank{{Offsets::OFF_CGPLAYER_HONOR_RANK, 1, &OnPlayerFieldChanged}};
const AutoWatch _pvpMedals{{Offsets::OFF_CGPLAYER_PVP_MEDALS, 4, &OnPlayerFieldChanged}};
const Event::SignalHook::AutoObserve _reputation{Offsets::EVENT_UPDATE_FACTION, &MarkDirty};

// --- The frame tail ----------------------------------------------------------

// Recompute after an input changed, then announce a changed answer. Held
// while the world is not up, as Bag::UpdateDelayed holds its signal: behind
// a loading screen the inventory is still streaming in.
void OnWorldTick() {
    if (Game::Read<uint8_t>(Offsets::VAR_IN_WORLD) == 0)
        return;
    if (g_dirty)
        Refresh();
    if (!g_changed)
        return;
    g_changed = false;
    Event::Custom::Fire(_reserveUpdate.Slot(), "");
}

const Tick::WorldTick::AutoSubscribe _tick{&OnWorldTick};

// --- Lua -------------------------------------------------------------------------

int __fastcall Script_GetAverageItemLevel(void *L) {
    Refresh();
    Game::Lua::PushNumber(L, g_avgItemLevel);
    Game::Lua::PushNumber(L, g_avgItemLevelEquipped);
    Game::Lua::PushNumber(L, g_avgItemLevel); // avgItemLevelPvp
    return 3;
}

const Game::Doc::Field kRets[] = {
    Game::Doc::Req("avgItemLevel", "number"),
    Game::Doc::Req("avgItemLevelEquipped", "number"),
    Game::Doc::Req("avgItemLevelPvp", "number", "Always equal to avgItemLevel."),
};
const Game::Doc::Function kGetAverageItemLevel{
    "Returns the average item level of the best gear the player owns and can use, of the gear "
    "the player wears, and for PvP.",
    {},
    kRets,
    "PaperDollInfoGlobals"};

void RegisterLuaFunctions() {
    Game::Lua::RegisterGlobalFunction("GetAverageItemLevel", &Script_GetAverageItemLevel,
                                      &kGetAverageItemLevel);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

} // namespace Item::AverageLevel
