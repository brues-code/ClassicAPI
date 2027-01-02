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

namespace Input::GlobalMouse {

// Fires GLOBAL_MOUSE_UP for a mouse-button bit (Offsets::MOUSE_BUTTON_*).
// Frame::MouseInput calls it at the end of a release, after the pressed
// frames ran their OnMouseUp.
void FireUp(uint32_t button);

} // namespace Input::GlobalMouse
