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

// `C_CVar.GetCVarBitfield(name, index)` / `C_CVar.SetCVarBitfield(name, index,
// value)` — one bit of a cvar, so one cvar carries many booleans, in the
// 3.80.2 client's own bit-array format (CVarArrayWrapper), the one
// Blizzard's Lua packs and unpacks (CVarCallbackRegistry's
// GetCVarBitfieldDefault / SetCVarBitfieldMask):
//   - character 0 is the version, 2. Each later character holds 6 bits:
//     bit b is bit b % 6 of character b / 6 + 1, and a character is 0x40 |
//     its bits, so an empty array is "\002" (nameplateStackingTypes'
//     default);
//   - the reader (FUN_142A33990) answers false for an empty value and for a
//     bit past the last character;
//   - the writer (FUN_142A33A10) copies the value (at most 255 characters),
//     stores version 2, refuses a bit whose character index reaches 255
//     (FUN_142A337B0), pads with 0x40 up to the bit's character to set it,
//     and after a clear drops the trailing 0x40 characters. Clearing a bit
//     past the end changes nothing. 3.80.2 upgrades a version-1 value first
//     (FUN_142A33640); 1.12 has none.
// The Lua index is 1-based: index i is bit i - 1.
//
// Getting answers nil for an unknown cvar, as 3.80.2 does. Setting refuses,
// returning false, for an unknown cvar, a read-only one, or an index out of
// range. The lookup is the filtering one behind C_CVar.DoesCVarExist, so a
// cvar preserved out of Config.wtf without being implemented is refused here
// as by every other Lua cvar function.
//
// Writing goes through CVar::Factory::SetString, which declares
// FUN_SET_CVAR_VALUE as the __thiscall it is. A write fires the cvar's change
// callback and marks the config dirty, as SetCVar does. Config.wtf keeps the
// value: its `set` reader splits only on space, comma, semicolon, tab, quote,
// CR and LF (benilla-re cvar/config), and the format's characters are 0x02
// and 0x40..0x7F.

#include "Bitfield.h"

#include "Game.h"

#include <cstdint>
#include <cstring>

namespace CVar::Bitfield {

namespace {

constexpr uint8_t kVersion = 2;
constexpr int kBitsPerChar = 6;
constexpr uint8_t kCharBase = 0x40;
constexpr size_t kMaxLength = 0xFF;

// The character that holds 0-based bit `bit`.
size_t CharOf(int bit) { return static_cast<size_t>(bit / kBitsPerChar) + 1; }

// The last Lua index whose character is below 255.
constexpr int kMaxIndex = kBitsPerChar * static_cast<int>(kMaxLength - 1);

// A Lua index this can address: an integer from 1 to kMaxIndex.
bool IndexInRange(double index) {
    return index >= 1.0 && index <= kMaxIndex && index == static_cast<double>(static_cast<int>(index));
}

// FUN_142A33990.
bool ReadBit(const char *value, int bit) {
    if (value == nullptr || *value == '\0')
        return false;
    const size_t length = std::strlen(value);
    if (static_cast<size_t>(bit) >= length * kBitsPerChar - kBitsPerChar)
        return false;
    return ((static_cast<uint8_t>(value[CharOf(bit)]) >> (bit % kBitsPerChar)) & 1) != 0;
}

// FUN_142A33A10. False when the value is too long or the bit's character
// would reach 255.
bool WriteBit(CVar::Factory::Handle cvar, int bit, bool set) {
    const char *value = CVar::Factory::GetString(cvar);
    const size_t length = value != nullptr ? std::strlen(value) : 0;
    if (length > kMaxLength)
        return false;
    const size_t at = CharOf(bit);
    if (at >= kMaxLength)
        return false;
    char buf[kMaxLength + 1] = {};
    if (length != 0)
        std::memcpy(buf, value, length);
    buf[0] = static_cast<char>(kVersion);
    const auto mask = static_cast<char>(1 << (bit % kBitsPerChar));
    if (!set) {
        if (length <= at)
            return true;
        buf[at] = static_cast<char>(buf[at] & ~mask);
        for (size_t i = length - 1; i != 0 && static_cast<uint8_t>(buf[i]) == kCharBase; --i)
            buf[i] = '\0';
    } else {
        if (length <= at) {
            for (size_t i = length != 0 ? length : 1; i <= at; ++i)
                buf[i] = static_cast<char>(kCharBase);
            buf[at + 1] = '\0';
        }
        buf[at] = static_cast<char>(buf[at] | mask);
    }
    CVar::Factory::SetString(cvar, buf);
    return true;
}

// `C_CVar.GetCVarBitfield(name, index) -> value`
int __fastcall Script_GetCVarBitfield(void *L) {
    if (!Game::Lua::IsString(L, 1) || !Game::Lua::IsNumber(L, 2)) {
        Game::Lua::PushNil(L);
        return 1;
    }
    const double index = Game::Lua::ToNumber(L, 2);
    CVar::Factory::Handle cvar = CVar::Factory::Find(Game::Lua::ToString(L, 1));
    if (cvar == nullptr || !IndexInRange(index)) {
        Game::Lua::PushNil(L);
        return 1;
    }
    Game::Lua::PushBool(L, ReadBit(CVar::Factory::GetString(cvar), static_cast<int>(index) - 1));
    return 1;
}

// `C_CVar.SetCVarBitfield(name, index, value) -> success`
int __fastcall Script_SetCVarBitfield(void *L) {
    if (!Game::Lua::IsString(L, 1) || !Game::Lua::IsNumber(L, 2)) {
        Game::Lua::PushBool(L, false);
        return 1;
    }
    const double index = Game::Lua::ToNumber(L, 2);
    CVar::Factory::Handle cvar = CVar::Factory::Find(Game::Lua::ToString(L, 1));
    if (cvar == nullptr || !IndexInRange(index) || CVar::Factory::IsReadOnly(cvar)) {
        Game::Lua::PushBool(L, false);
        return 1;
    }
    Game::Lua::PushBool(L, WriteBit(cvar, static_cast<int>(index) - 1, Game::Lua::ToBoolean(L, 3) != 0));
    return 1;
}

const Game::Doc::Field kGetArgs[] = {
    Game::Doc::Req("name", "cstring"),
    Game::Doc::Req("index", "luaIndex"),
};
const Game::Doc::Field kGetRets[] = {
    Game::Doc::Opt("value", "bool", nullptr,
                   "Nil when no cvar has that name or the index is out of range."),
};
const Game::Doc::Function kGetCVarBitfield{
    "Returns whether one bit of a console variable's bit array is set.", kGetArgs, kGetRets};

const Game::Doc::Field kSetArgs[] = {
    Game::Doc::Req("name", "cstring"),
    Game::Doc::Req("index", "luaIndex"),
    Game::Doc::Req("value", "bool", "True sets the bit, false clears it."),
};
const Game::Doc::Field kSetRets[] = {
    Game::Doc::Req("success", "bool",
                   "False when no cvar has that name, the cvar is read-only, or the index is "
                   "out of range."),
};
const Game::Doc::Function kSetCVarBitfield{
    "Sets or clears one bit of a console variable's bit array and saves it.", kSetArgs,
    kSetRets};

void Register() {
    Game::Lua::RegisterTableFunction("C_CVar", "GetCVarBitfield", &Script_GetCVarBitfield,
                                     &kGetCVarBitfield);
    Game::Lua::RegisterTableFunction("C_CVar", "SetCVarBitfield", &Script_SetCVarBitfield,
                                     &kSetCVarBitfield);
}

const Game::ModuleAutoRegister _autoreg{&Register};
const Game::GlueModuleAutoRegister _glueAutoreg{&Register};

} // namespace

bool Get(CVar::Factory::Handle cvar, int index) {
    if (cvar == nullptr || !IndexInRange(index))
        return false;
    return ReadBit(CVar::Factory::GetString(cvar), index - 1);
}

} // namespace CVar::Bitfield
