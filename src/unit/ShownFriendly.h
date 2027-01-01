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

namespace Unit::ShownFriendly {

// The player that owns `unit`, a unit that is no player: its charmer, else
// its creator (FUN_UNIT_CONTROLLING_PLAYER). Null with no owner, an owner that
// is no player, or one that is not in view.
const void *OwningPlayer(const void *unit);

// nameplateUnattackablePlayersFriendly: the player whose side and colour
// `unit` is shown with, or null when the engine's own rules apply. That is
// `unit` when it is a player, else its owner, and only for a player that
// cannot cooperate with `player` (the active player) and that `player` cannot
// attack. Null with the cvar off.
const void *Subject(const void *player, const void *unit);

} // namespace Unit::ShownFriendly
