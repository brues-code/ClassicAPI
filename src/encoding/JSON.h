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

#include <string>

namespace Encoding::JSON {

// Writes the Lua value at absolute stack index `idx` as JSON with two-space
// indentation, by C_EncodingUtil.SerializeJSON's rules (arrays for 1..n
// tables, objects in `next` order, errors not ignored). Leaves the stack as
// it found it. False with `error` set when the value cannot be written.
bool SerializeIndented(void *L, int idx, std::string &out, std::string &error);

} // namespace Encoding::JSON
