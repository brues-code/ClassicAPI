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

// `SetRaidTarget(unit, index)` with solo marks, as the 3.80.2 client has
// them (FUN_140d95dd0 → FUN_1416d81f0 → FUN_141aaeaf0; docs/notes/
// raid-target-solo-3802.md):
//
//   - In a party or raid, the call goes to the engine's Script_SetRaidTarget
//     (0x004BBEC0) with the stack as it is. That sends MSG_RAID_TARGET_UPDATE
//     and the server's echo writes the mark. SuperWoW and nampower detour that
//     address, so their own arguments and rules still apply here.
//   - Solo, the mark is the client's own. 3.80.2 writes a table of its own,
//     sends nothing and signals the update. Here it goes into 1.12's one mark
//     table (VAR_RAID_TARGET_GUIDS), which every reader already uses
//     (GetRaidTargetIndex, nameplates, the markN tokens). 1.12 clears that
//     table on every join (the group list outside a raid, the full mode-1
//     list in a raid) and every leave (the empty group list), so solo marks
//     go away when a group starts, as 3.80.2's do.
//
// The arguments and the target test are 1.12's, so both paths agree: the
// usage error, a GUID of 0 doing nothing, the slot as the index's low byte
// minus 1 (0..7 sets, anything else clears the unit's mark), and
// ERR_INVALID_RAID_TARGET for a unit that cannot be marked. The write is the
// one 1.12's 0x321 handler (0x004BA220) makes: the slot, a nameplate icon
// refresh (0x00608A90) for the old and the new holder, and
// RAID_TARGET_UPDATE once. A set also takes the GUID out of its other slot,
// as 3.80.2 and the server do.

#include "Game.h"
#include "Offsets.h"
#include "group/Roster.h"
#include "object/Resolve.h"
#include "unit/Identity.h"
#include "unit/RaidTargetEligible.h"

#include <cstdint>

namespace Unit::RaidTargetSet {

namespace {

constexpr uint32_t kSlots = 8;

using FindSlot_t = uint32_t(__stdcall *)(uint32_t guidLo, uint32_t guidHi);
using RefreshIcon_t = void(__fastcall *)(void *unit);
using FireEvent_t = void(__fastcall *)(int eventID);
using DisplayError_t = void(__cdecl *)(int id, ...);

uint64_t *Table() { return reinterpret_cast<uint64_t *>(static_cast<uintptr_t>(Offsets::VAR_RAID_TARGET_GUIDS)); }

uint32_t SlotOf(uint64_t guid) {
    return reinterpret_cast<FindSlot_t>(Offsets::FUN_RAID_TARGET_FIND_SLOT)(static_cast<uint32_t>(guid),
                                                                           static_cast<uint32_t>(guid >> 32));
}

void RefreshIcon(uint64_t guid) {
    if (guid == 0)
        return;
    if (void *unit = Object::ByGuid(Offsets::TYPEMASK_UNIT, guid))
        reinterpret_cast<RefreshIcon_t>(Offsets::FUN_UNIT_NAMEPLATE_RAID_ICON_UPDATE)(unit);
}

void SignalUpdate() {
    reinterpret_cast<FireEvent_t>(Offsets::FUN_FIRE_EVENT_NO_ARGS)(Offsets::EVENT_RAID_TARGET_UPDATE);
}

bool InGroup() { return ::Group::Roster::RaidCount() > 0 || ::Group::Roster::PartyCount() > 0; }

// The slot 1.12 takes from the index: __ftol's low byte, minus 1.
uint32_t SlotArg(double index) {
    const int64_t whole = (index >= -9.2e18 && index <= 9.2e18) ? static_cast<int64_t>(index) : INT64_MIN;
    return static_cast<uint32_t>(whole & 0xFF) - 1;
}

void SetLocal(uint32_t slot, uint64_t guid) {
    uint64_t *table = Table();
    const uint64_t previous = table[slot];
    for (uint32_t i = 0; i < kSlots; ++i)
        if (table[i] == guid)
            table[i] = 0;
    table[slot] = guid;
    if (previous != guid)
        RefreshIcon(previous);
    RefreshIcon(guid);
    SignalUpdate();
}

void ClearLocal(uint64_t guid) {
    const uint32_t slot = SlotOf(guid);
    if (slot >= kSlots)
        return;
    Table()[slot] = 0;
    RefreshIcon(guid);
    SignalUpdate();
}

int __fastcall Script_SetRaidTarget(void *L) {
    if (InGroup())
        return reinterpret_cast<Game::Lua::CFunction>(Offsets::FUN_SCRIPT_SET_RAID_TARGET)(L);
    if (!Game::Lua::IsString(L, 1) || !Game::Lua::IsNumber(L, 2)) {
        Game::Lua::Error(L, "Usage: SetRaidTarget(unit, index)");
        return 0;
    }
    const uint64_t guid = Unit::Identity::GuidForToken(Game::Lua::ToString(L, 1));
    if (guid == 0)
        return 0;
    const uint32_t slot = SlotArg(Game::Lua::ToNumber(L, 2));
    if (slot >= kSlots) {
        ClearLocal(guid);
        return 0;
    }
    if (!Unit::RaidTargetEligible::CanBeRaidTarget(guid)) {
        reinterpret_cast<DisplayError_t>(Offsets::FUN_GAMEUI_DISPLAY_ERROR)(Offsets::GAME_ERROR_INVALID_RAID_TARGET);
        return 0;
    }
    SetLocal(slot, guid);
    return 0;
}

const Game::Doc::Field kArgs[] = {
    Game::Doc::Req("unit", "string"),
    Game::Doc::Req("index", "number", "1 to 8 puts that icon on the unit. Any other value removes the unit's icon."),
};
const Game::Doc::Function kSetRaidTarget{
    "Puts a raid target icon on a unit, or removes it. Out of a group, the icon is only on this client.", kArgs,
    {}, "UnitGlobals"};

void RegisterLuaFunctions() {
    Game::Lua::RegisterGlobalFunction("SetRaidTarget", &Script_SetRaidTarget, &kSetRaidTarget);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

} // namespace Unit::RaidTargetSet
