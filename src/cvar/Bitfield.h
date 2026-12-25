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

#include "cvar/Factory.h"

namespace CVar::Bitfield {

// Bit `index` (1-based, 1..64) of the cvar's value, read as
// `C_CVar.GetCVarBitfield` reads it. False for a null `cvar` or an index out
// of range.
bool Get(CVar::Factory::Handle cvar, int index);

} // namespace CVar::Bitfield
