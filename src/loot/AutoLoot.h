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

// The auto-loot decision shared with every path that can open a loot window.
namespace Loot::AutoLoot {

// The value to write to the player's auto-loot byte (`CGPlayer_C +
// OFF_PLAYER_AUTO_LOOT`) so the loot-window readers sweep exactly when the
// current decision says to: `autoLootDefault` (or `C_AutoLoot.SetUseAutoLootToggle`'s
// override) XOR the `AUTOLOOTTOGGLE` modified click, written in the polarity
// the running executable reads (a quickloot-flipped exe sweeps on a clear
// byte, so the value is inverted there). This is the same byte the engine's
// right-click / OpenItem paths already write via `AutoLootKey_h`; other code
// writes it for windows those paths never reach (spell-cast personal loot).
uint8_t SweepByte();

} // namespace Loot::AutoLoot
