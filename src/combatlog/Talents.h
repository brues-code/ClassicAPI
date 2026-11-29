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

// Other group members' talent points per tree, for the COMBATANT_INFO lines,
// asked from their own clients on Turtle-lineage servers. See Talents.cpp.

#include <cstdint>

namespace CombatLog::Talents {

constexpr int kTrees = 3;

// The points `guid` has spent in each tree, from its last answer. False when
// that player has not answered.
bool Points(uint64_t guid, int (&out)[kTrees]);

} // namespace CombatLog::Talents
