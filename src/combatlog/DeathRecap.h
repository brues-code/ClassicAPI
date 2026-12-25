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

namespace CombatLog::DeathRecap {

// The recap of a unit's death, made from the kept combat log before the
// death's UNIT_DIED entry is queued (1.60.1's 0x141F92720). Only the player
// and the members of its party or raid get one, and each of their deaths takes
// the next recap ID. Returns that ID, or -1 for any other unit and for a death
// the log holds no hit for, which keeps no recap.
int OnDeath(uint64_t unit);

} // namespace CombatLog::DeathRecap
