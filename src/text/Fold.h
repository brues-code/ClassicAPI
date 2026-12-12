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

#include <cstddef>
#include <string>
#include <string_view>

// The newer clients' CaseAccentInsensitiveParse, the fold their searches
// compare through: the bag search (4.3.4, 0x004E6990) and the trade-skill
// name filter (3.3.5, 0x007E11D0). Both sides of a compare are folded, and a
// match is a plain substring test on the folded text.
namespace Text::Fold {

// 4.3.4's fold buffers hold 512 UTF-16 units; longer text is cut there.
constexpr size_t kCap = 512;

// Folds the UTF-8 `text` into `out`, NUL-terminated, and returns its length:
// lowercased, then accent-folded for the client's locale (frFR, deDE,
// esES/esMX, ruRU). 4.3.4 leaves koKR/zhCN/zhTW unlowercased and lets its
// case-insensitive SStrStrUTF8I match them; this lowercases every locale so
// a plain compare matches the same way.
size_t Fold(const char *text, char16_t (&out)[kCap]);

// Whether the folded `text` contains `folded`, text already folded. False for
// a null or empty `text`.
bool Contains(const char *text, std::u16string_view folded);

// `folded` back in UTF-8, for a getter that returns the folded text.
std::string ToUtf8(std::u16string_view folded);

} // namespace Text::Fold
