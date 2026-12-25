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

// The unit interaction tests a gamepad UI asks (docs/notes/
// gamepad-interact-api-3802.md). Each reads its unit with the generated
// UnitToken reader (lua/Arg) and answers one bool, never nil.
//   - UnitIsInteractable([unit]) — 3.80.2's 0x140E3C230: the unit is a soft
//     target candidate with the interact flag, as of the last rebuild
//     (Target::Priority; the flag has no range gate).
//   - UnitIsGameObject([unit]) — 3.80.2's 0x140E3B8A0: the GUID is a game
//     object loaded now. `softinteract` can name one.
//   - UnitHasLootInteraction(unit) — 1.60.1's 0x141809D30: a lootable unit
//     the player can loot now or is looting (HasLootInteraction).
//   - UnitIsInInteractRange(unit) — 1.60.1's 0x141819850: the distance to
//     the unit or game object alone, whether or not the player can interact
//     with it. The ranges are 1.12's own (UnitInRange, GameObjectInRange).

#include "Game.h"
#include "Offsets.h"
#include "cursor/Hover.h"
#include "loot/Request.h"
#include "lua/Arg.h"
#include "object/Resolve.h"
#include "spell/Range.h"
#include "target/Priority.h"
#include "time/Clock.h"
#include "unit/Identity.h"
#include "unit/Position.h"
#include "unit/Relation.h"

#include <cstdint>

namespace Unit::Interaction {

namespace {

namespace Arg = Game::Lua::Arg;

int PushBool(void *L, bool value) {
    Game::Lua::PushBool(L, value);
    return 1;
}

bool IsLootable(void *unit) {
    using IsLootable_t = int(__fastcall *)(void *unit, void *edx, uint32_t now);
    return reinterpret_cast<IsLootable_t>(Offsets::FUN_UNIT_IS_LOOTABLE)(unit, nullptr, Time::Clock::NowMs()) != 0;
}

// The pair of tests 1.12's hover cursor picks its loot cursor by, not the
// greyed out one (0x004824F2-0x0048251D): CanLootNow refuses every unit while
// a loot is held, the held unit too, so that one is asked for by itself.
bool HasLootInteraction(void *player, void *unit, uint64_t guid) {
    using CanLootNow_t = int(__fastcall *)(void *player, void *edx, void *object);
    return IsLootable(unit) &&
           (reinterpret_cast<CanLootNow_t>(Offsets::FUN_PLAYER_CAN_LOOT_NOW)(player, nullptr, unit) != 0 ||
            Loot::Request::HeldTarget(player) == guid);
}

// The player's spell that takes from this corpse (Skinning, Remove Insignia),
// or 0: ClassifyHoveredUnit's skinning leg, 0x00482561.
uint32_t SkinSpell(void *player, void *unit) {
    if ((Game::Read<uint32_t>(Object::Fields(unit), Offsets::OFF_UNIT_FIELD_FLAGS) & Offsets::UNIT_FLAG_SKINNABLE) == 0)
        return 0;
    const bool isPlayer = (Object::Type(unit) & Offsets::TYPEMASK_PLAYER) != 0;
    if (isPlayer && Unit::Relation::CanAssist(player, unit))
        return 0;
    return Game::Read<uint32_t>(Offsets::VAR_INTERACT_SPELLS + (isPlayer ? 4 : 0));
}

// 1.60.1's 0x1420C5410: the distance against the unit's interact range, the
// skinning spell's for a corpse to skin. The ranges are those 1.12's hover
// cursor greys out by (0x00482200): the loot reach, which grows with the
// corpse, the skinning spell's, else the NPC range.
bool UnitInRange(void *player, void *unit, float distanceSq) {
    if (IsLootable(unit))
        return Loot::Request::InReach(player, unit);
    if (const uint32_t spell = SkinSpell(player, unit)) {
        float min, max;
        Spell::Range::CasterMinMax(player, static_cast<int>(spell), min, max, unit);
        return distanceSq <= max * max;
    }
    return distanceSq <= Game::Read<float>(Offsets::VAR_UNIT_INTERACT_RANGE_SQ);
}

// The type handler's range test. 1.60.1 has it as a function of its own
// (vtable +0x60, 0x141FBD8D0); 1.12 has it only at the end of the use check
// (0x005F32F4-0x005F33BC), after the tests of the player's state, so that part
// is repeated here. An object that passes the whole check is in range: a
// chair's check measures to its seats. Its own range is 100 yd in 1.12, so past
// the state tests it gets the seats' 3 yd, which is 1.60.1's chair range.
bool GameObjectInRange(void *player, void *object, float distanceSq) {
    if (Cursor::Hover::IsUsable(object))
        return true;
    const bool isChair = Game::Read<uint32_t>(Object::Fields(object), Offsets::OFF_GAMEOBJECT_FIELD_TYPE_ID) ==
                         Offsets::GAMEOBJECT_TYPE_CHAIR;
    float range = isChair ? Game::Read<float>(Offsets::VAR_CHAIR_SEAT_RANGE)
                          : Game::Read<float>(Game::Read<void *>(object, Offsets::OFF_GAMEOBJECT_HANDLER),
                                              Offsets::OFF_GAMEOBJECT_HANDLER_USE_RANGE);
    using FindOpener_t = bool(__thiscall *)(void *object, uint32_t *spell, int *, int *, int *, uint32_t *);
    uint32_t opener = 0;
    const bool locked = reinterpret_cast<FindOpener_t>(Offsets::FUN_GAMEOBJECT_FIND_LOCK_OPENER)(
        object, &opener, nullptr, nullptr, nullptr, nullptr);
    if (!locked && opener != 0) {
        float min;
        Spell::Range::CasterMinMax(player, static_cast<int>(opener), min, range);
    } else if (Game::Read<uint32_t>(object, Offsets::OFF_GAMEOBJECT_SHOWN_STATE) ==
               Offsets::GAMEOBJECT_STATE_ACTIVE_ALTERNATIVE) {
        return false;
    }
    return distanceSq <= range * range;
}

int __fastcall Script_UnitIsInteractable(void *L) {
    uint64_t guid;
    if (!Arg::UnitToken(L, 1, "Usage: local result = UnitIsInteractable([unit])", guid, true))
        return 0;
    return PushBool(L, guid != 0 && Target::Priority::Has(guid, Target::Priority::Interact));
}

int __fastcall Script_UnitIsGameObject(void *L) {
    uint64_t guid;
    if (!Arg::UnitToken(L, 1, "Usage: local result = UnitIsGameObject([unit])", guid, true))
        return 0;
    return PushBool(L, guid != 0 && Object::ByGuid(Offsets::TYPEMASK_GAMEOBJECT, guid) != nullptr);
}

int __fastcall Script_UnitHasLootInteraction(void *L) {
    uint64_t guid;
    if (!Arg::UnitToken(L, 1, "Usage: local result = UnitHasLootInteraction(unit)", guid))
        return 0;
    void *player = const_cast<uint8_t *>(Unit::Identity::PlayerObject());
    void *unit = guid != 0 ? Object::ByGuid(Offsets::TYPEMASK_UNIT, guid) : nullptr;
    return PushBool(L, player != nullptr && unit != nullptr && HasLootInteraction(player, unit, guid));
}

int __fastcall Script_UnitIsInInteractRange(void *L) {
    uint64_t guid;
    if (!Arg::UnitToken(L, 1, "Usage: local result = UnitIsInInteractRange(unit)", guid))
        return 0;
    void *player = const_cast<uint8_t *>(Unit::Identity::PlayerObject());
    void *object =
        guid != 0 ? Object::ByGuid(Offsets::TYPEMASK_UNIT | Offsets::TYPEMASK_GAMEOBJECT, guid) : nullptr;
    float from[3], to[3];
    if (!Unit::Position::Read(player, from) || !Unit::Position::Read(object, to))
        return PushBool(L, false);
    const float distanceSq = Game::DistanceSq(from, to);
    return PushBool(L, (Object::Type(object) & Offsets::TYPEMASK_UNIT) != 0
                           ? UnitInRange(player, object, distanceSq)
                           : GameObjectInRange(player, object, distanceSq));
}

const Game::Doc::Field kUnitArg[] = {Game::Doc::Opt("unit", "UnitToken")};
const Game::Doc::Field kRequiredUnitArg[] = {Game::Doc::Req("unit", "UnitToken")};
const Game::Doc::Field kResult[] = {Game::Doc::Req("result", "bool")};

const Game::Doc::Function kUnitIsInteractable{
    "Returns true if the unit is a soft target candidate you can interact with (at any range).", kUnitArg,
    kResult, "Unit"};
const Game::Doc::Function kUnitIsGameObject{"Returns true if the unit token names a game object.", kUnitArg,
                                            kResult, "Unit"};
const Game::Doc::Function kUnitHasLootInteraction{
    "Returns true if the unit is dead and you can loot it now, or are looting it.", kRequiredUnitArg, kResult,
    "Unit"};
const Game::Doc::Function kUnitIsInInteractRange{
    "Returns true if the unit or game object is close enough to interact with, whether or not you can.",
    kRequiredUnitArg, kResult, "Unit"};

void RegisterLuaFunctions() {
    Game::Lua::RegisterGlobalFunction("UnitIsInteractable", &Script_UnitIsInteractable, &kUnitIsInteractable);
    Game::Lua::RegisterGlobalFunction("UnitIsGameObject", &Script_UnitIsGameObject, &kUnitIsGameObject);
    Game::Lua::RegisterGlobalFunction("UnitHasLootInteraction", &Script_UnitHasLootInteraction,
                                      &kUnitHasLootInteraction);
    Game::Lua::RegisterGlobalFunction("UnitIsInInteractRange", &Script_UnitIsInInteractRange,
                                      &kUnitIsInInteractRange);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

} // namespace Unit::Interaction
