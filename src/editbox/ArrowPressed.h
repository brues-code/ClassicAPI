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

// The EditBox OnArrowPressed script (ArrowPressed.cpp).
namespace EditBox::ArrowPressed {

// After the engine's key-down slot (FUN_EDITBOX_ON_KEY_DOWN) handled `event`
// on `editBox` and answered `taken`: runs OnArrowPressed when the slot took an
// arrow key the script follows. Frame::KeyboardPropagation owns the slot's
// hook and calls this.
void AfterKeyDown(void *editBox, const void *event, int taken);

} // namespace EditBox::ArrowPressed
