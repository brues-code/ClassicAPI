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

// A unit's health as the damage and heal messages leave it — 4.3.4's
// ModifyPredictedHealth, for the overkill and overhealing 1.12's server does
// not send.
namespace CombatLog::PredictedHealth {

struct Hit {
    int health = 0; // the unit's health before the hit; 0 for a unit out of view
    int overkill = 0;
};

// A damage message of `amount` on the unit: its health before the hit, and the
// damage past that health. Counts the damage for the messages after it. A unit
// whose health the server hides has its field's value (a percentage) as health
// and no overkill.
Hit Damage(uint64_t guid, int amount);

// A heal message of `amount` on the unit: the heal past the health it is
// missing. Counts the heal for the messages after it.
int Heal(uint64_t guid, int amount);

} // namespace CombatLog::PredictedHealth
