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

#include <cstdint>

// The player's (and the camera's) line of sight to a unit, as 3.80.2 tests it
// for soft targeting and for its nameplates.
//
// This is not `UnitInLineOfSight` (unit/LineOfSight.cpp). That one asks
// whether the server would refuse a cast, so it copies the server's single
// ray. This one asks whether the player sees the unit, and is kinder: melee
// range always counts, and a blocked ray to a very tall unit is tried again
// lower down.
namespace Unit::Sight {

// An object's model box (OFF_CGOBJECT_BOUNDS) times its scale: the half width
// about the position, and the bottom and the height above it.
struct Box {
    float radius;
    float base;
    float height;
};
Box ReadBox(const void *object);

// Whether the player has the unit `guid` in line of sight. With `orCamera`,
// true also when the camera has it in line of sight. The answers are kept for
// 50 to 55 ms. False for a unit that is not in the world or has no model.
bool Sees(uint64_t guid, bool orCamera);

} // namespace Unit::Sight
