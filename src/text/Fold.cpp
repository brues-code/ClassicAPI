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

#include "text/Fold.h"

#include "Offsets.h"
#include "localization/Locale.h"

#include <windows.h>

#include <cstdint>

namespace Text::Fold {

namespace {

// 4.3.4's ToLower (0x004E6930): ASCII, Latin-1 0xC0..0xDE, Œ, Cyrillic.
char16_t ToLower(char16_t c) {
    if (static_cast<uint16_t>(c - u'A') <= 25 || static_cast<uint16_t>(c - 0xC0) <= 30)
        return static_cast<char16_t>(c + 32);
    if (c == 0x152)
        return 0x153;
    if (static_cast<uint16_t>(c - 0x410) <= 31)
        return static_cast<char16_t>(c + 32);
    if (c == 0x401)
        return 0x451;
    return c;
}

// 4.3.4's accent-folding sets. 4.3.4 picks one by its locale index (frFR 2,
// deDE 3, esES/esMX 6/7, ruRU 8); 1.12's index has other slots, so the set
// is picked by locale name.
enum class Folding { None, French, German, Spanish, Russian };

Folding ClientFolding() {
    using Localization::Locale::Is;
    if (Is("frFR"))
        return Folding::French;
    if (Is("deDE"))
        return Folding::German;
    if (Is("esES") || Is("esMX"))
        return Folding::Spanish;
    if (Is("ruRU"))
        return Folding::Russian;
    return Folding::None;
}

// Appends the lowercased `c` with `folding`'s accent folding; æ, œ and ß
// become two letters. Returns the new length.
size_t AppendFolded(Folding folding, char16_t c, char16_t *out, size_t n) {
    switch (folding) {
    case Folding::French:
        switch (c) {
        case 0xE0: case 0xE2: case 0xE4: c = u'a'; break;
        case 0xE6: out[n++] = u'a'; c = u'e'; break;
        case 0xE7: c = u'c'; break;
        case 0xE8: case 0xE9: case 0xEA: case 0xEB: c = u'e'; break;
        case 0xEE: case 0xEF: c = u'i'; break;
        case 0xF2: case 0xF3: case 0xF4: case 0xF6: c = u'o'; break;
        case 0x153: out[n++] = u'o'; c = u'e'; break;
        case 0xF9: case 0xFA: case 0xFB: case 0xFC: c = u'u'; break;
        }
        break;
    case Folding::German:
        if (c == 0xDF) {
            out[n++] = u's';
            c = u's';
        }
        break;
    case Folding::Spanish:
        switch (c) {
        case 0xE1: c = u'a'; break;
        case 0xE9: c = u'e'; break;
        case 0xED: c = u'i'; break;
        case 0xF3: c = u'o'; break;
        case 0xFA: case 0xFC: c = u'u'; break;
        case 0xF1: c = u'n'; break;
        }
        break;
    case Folding::Russian:
        if (c == 0x451)
            c = 0x435;
        break;
    case Folding::None:
        break;
    }
    out[n++] = c;
    return n;
}

} // namespace

// UTF-8 → UTF-16 through the engine's converter, lowercased, then
// accent-folded.
size_t Fold(const char *text, char16_t (&out)[kCap]) {
    using Convert_t = int(__stdcall *)(char16_t *dst, uint32_t cap, const char *src,
                                       uint32_t len, uint32_t *written, uint32_t *read);
    char16_t wide[kCap] = {};
    // One unit short of the buffer: a full conversion stores no terminator.
    reinterpret_cast<Convert_t>(Offsets::FUN_SUNI_CONVERT_UTF8_TO_16)(
        wide, kCap - 1, text, 0x7FFFFFFF, nullptr, nullptr);
    const Folding folding = ClientFolding();
    size_t n = 0;
    for (size_t i = 0; wide[i] != 0 && n + 2 < kCap; ++i)
        n = AppendFolded(folding, ToLower(wide[i]), out, n);
    out[n] = 0;
    return n;
}

bool Contains(const char *text, std::u16string_view folded) {
    if (text == nullptr || text[0] == '\0')
        return false;
    char16_t buf[kCap];
    const size_t n = Fold(text, buf);
    return std::u16string_view(buf, n).find(folded) != std::u16string_view::npos;
}

std::string ToUtf8(std::u16string_view folded) {
    if (folded.empty())
        return {};
    const wchar_t *src = reinterpret_cast<const wchar_t *>(folded.data());
    const int len = static_cast<int>(folded.size());
    const int size = WideCharToMultiByte(CP_UTF8, 0, src, len, nullptr, 0, nullptr, nullptr);
    std::string out(static_cast<size_t>(size), '\0');
    WideCharToMultiByte(CP_UTF8, 0, src, len, out.data(), size, nullptr, nullptr);
    return out;
}

} // namespace Text::Fold
