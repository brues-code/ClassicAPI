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

#include "frame/Layout.h"

namespace Frame::BoundsRect {

// The smallest rect that holds the frame, its shown regions and, recursively,
// its shown child frames, in layout units. False when it is empty.
bool Of(void *frame, Frame::Layout::Rect &rect);

// The smallest rect that holds what the frame draws: its shown font strings
// with text and textures with an image, and those of its shown child frames,
// in layout units. The frames' own rects do not count. False when it draws
// nothing.
bool OfContent(void *frame, Frame::Layout::Rect &rect);

} // namespace Frame::BoundsRect
