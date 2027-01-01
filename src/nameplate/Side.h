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

#pragma once

#include "Game.h"
#include "Offsets.h"
#include "object/Resolve.h"
#include "unit/Flags.h"
#include "unit/Identity.h"
#include "unit/ShownFriendly.h"

#include <cstdint>

namespace NamePlate::Side {

// Whether `unit` takes a friendly plate for `player` (the active player): the
// plate gate's own test (0x0060F6B7..0x0060F6F1). A player is friendly when
// the two can cooperate and the player cannot attack it; any other unit when
// the player cannot attack it. nameplateUnattackablePlayersFriendly adds the
// units of Unit::ShownFriendly, here and in the gate (Side.cpp). The gate then
// asks ShowFriendNameplates' bit of a friendly unit and ShowNameplates' of any
// other.
inline bool IsFriendly(const void *player, const void *unit) {
    if (Unit::ShownFriendly::Subject(player, unit) != nullptr)
        return true;
    using Test_t = bool(__thiscall *)(const void *self, const void *other);
    const auto canAttack = reinterpret_cast<Test_t>(Offsets::FUN_UNIT_CAN_ATTACK);
    if (Unit::Flags::IsPlayerObject(static_cast<const uint8_t *>(unit)))
        return reinterpret_cast<Test_t>(Offsets::FUN_UNIT_CAN_COOPERATE)(player, unit) &&
               !canAttack(player, unit);
    return !canAttack(player, unit);
}

// Whether `plate` is an enemy plate, 3.80.2's Enum.NamePlateType 1
// (FUN_1416273d0): its unit does not take a friendly plate, or there is no
// player or no unit.
inline bool IsEnemyPlate(const uint8_t *plate) {
    const uint8_t *player = Unit::Identity::PlayerObject();
    if (player == nullptr)
        return true;
    const void *unit = Object::ByGuid(Offsets::TYPEMASK_UNIT,
                                      Game::Read<uint64_t>(plate, Offsets::OFF_NAMEPLATE_GUID));
    return unit == nullptr || !IsFriendly(player, unit);
}

} // namespace NamePlate::Side
