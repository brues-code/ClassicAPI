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

namespace Mail::Inbox {

// The stored mail at 0-based `index`, or null past the end. Its fields are
// OFF_INBOX_ENTRY_*.
const uint8_t *Entry(int index);

// A mail request's result, after the engine's handler: AutoLootMailItem goes
// on from the money to the item.
void OnResult(uint32_t mailID, uint32_t action, uint32_t error);

} // namespace Mail::Inbox
