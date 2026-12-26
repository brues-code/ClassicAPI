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

// The items attached to the mail the player writes: 3.3.5's 12 slots
// (`CGMailInfo::m_sendItems`) over the one the 1.12 engine has.
//
// The engine's own cells (VAR_SEND_MAIL_ITEM_*) always hold one of the slots,
// the focused one, and the other 11 sit here. The engine's functions work on
// their cells, so a caller focuses a slot and runs them: the checks, the
// cursor swap, the lock and the tooltip stay the engine's. Nothing has to
// focus slot 1 again afterwards, because every reader of the cells either
// goes through here or is told about all slots (the lock and the reset).
namespace Mail::Attachments {

// 3.3.5's MAX_SEND_ITEMS (ATTACHMENTS_MAX_SEND). Slots are 1 to kSlots.
constexpr int kSlots = 12;

// The GUID in `slot`, 0 when it is empty.
uint64_t Guid(int slot);

// How many slots hold an item, and the first that does (0 for none).
int Count();
int First();

// Whether the cash on delivery is for each item (SetSendMailCOD's perItem).
bool CodPerItem();

// Puts `slot` into the engine's cells.
void Focus(int slot);

// Empties `slot`. The item's lock stays as it is.
void Forget(int slot);

} // namespace Mail::Attachments
