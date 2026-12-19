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

// The macro code's line buffers, held to their sizes for bodies of 512
// characters.
//
// The macro parser, the macro file loader and the macro file writer split a
// body into lines with Storm's tokenizer, each into a 256-byte stack buffer,
// and each hands Storm that size, so stock 1.12.1 cuts a long line and never
// overruns. Two changes broke that:
//   - the body cut (0x4F1582) went from 256 characters to 512 (Turtle's exe on
//     disk, SuperWoW at runtime), so one line can fill the whole body buffer,
//     MACRO_LINE_BUFFER_SIZE bytes;
//   - SuperWoWhook.dll's DllMain writes 0x200 into the size operand of each of
//     those 256-byte buffers. A line of 256 bytes or more then runs over the
//     frame: in the parser over the record pointer, in the writer over its
//     file handles, return address and scope (the crash at 0x4F0C3D at logout,
//     which left the macro files empty).
//
// The fix, applied from the module registration pass. Under VanillaFixes our
// install runs from `Load`, after every DllMain (SuperWoW's included), and
// CGGameUI::Initialize runs LoadScriptFunctions (0x48FE9C) before it registers
// the macro file readers (0x4900D1). So the sizes are right before the first
// load, and set again on every /reload:
//   1. Parser: its sizes go back to 256. A cut line costs nothing there, since
//      no cast line is that long.
//   2. Loader: each line goes to g_loadLine, as large as the body it is
//      appended to, through the five instructions that address the stack
//      buffer; the header keyword and id sizes go back to 256.
//   3. Writer: SaveMacrosIfDirty calls SaveFiles instead: the same block per
//      macro, the same files and order, each line through the same tokenizer
//      into a buffer as large as the body, and no 0x570 block limit.
// A line of any length the body holds then survives a logout and the next
// login, with SuperWoW or without it. See docs/notes/macro-files.md.

#include "Common.h"
#include "Game.h"
#include "Offsets.h"
#include "macro/Slot.h"
#include "storm/String.h"

#include <windows.h>

#include <cstdint>
#include <cstring>
#include <string>

namespace Macro::LineBuffers {

namespace {

// The size the engine hands Storm for each 256-byte line buffer, and the size
// SuperWoW writes over it.
constexpr uint32_t kStockLineSize = 0x100;
constexpr uint32_t kSuperWoWLineSize = 0x200;

// The loader's line, as large as the body each line is appended to.
char g_loadLine[Offsets::MACRO_LINE_BUFFER_SIZE];

// Sets the operand of the `push imm32` at `site` to `size` when it holds the
// stock size or SuperWoW's. Any other value is someone else's patch and stays.
void SetPushedSize(uintptr_t site, uint32_t size) {
    const auto *code = reinterpret_cast<const uint8_t *>(site);
    if (code[0] != 0x68)
        return;
    uint32_t current = 0;
    std::memcpy(&current, code + 1, sizeof current);
    if (current == size || (current != kStockLineSize && current != kSuperWoWLineSize))
        return;
    Common::PatchBytes(reinterpret_cast<uint8_t *>(site) + 1, &size, sizeof size);
}

// The loader's five uses of its stack line `[ebp-0x21C]`, each 6 bytes, and
// the opcode that loads g_loadLine in its place: `lea r32,[ebp-0x21C]`
// becomes `mov r32, imm32`, `mov al,[ebp-0x21C]` becomes `mov al,[moffs32]`,
// both followed by a nop. Neither form touches the flags.
struct LineUse {
    uintptr_t site;
    uint8_t original[6];
    uint8_t opcode;
};

const LineUse kLoadLineUses[] = {
    {Offsets::SITE_MACRO_LOAD_LINE_OUT, {0x8D, 0x8D, 0xE4, 0xFD, 0xFF, 0xFF}, 0xB9},
    {Offsets::SITE_MACRO_LOAD_LINE_TEST, {0x8A, 0x85, 0xE4, 0xFD, 0xFF, 0xFF}, 0xA0},
    {Offsets::SITE_MACRO_LOAD_LINE_CURSOR, {0x8D, 0x85, 0xE4, 0xFD, 0xFF, 0xFF}, 0xB8},
    {Offsets::SITE_MACRO_LOAD_LINE_LENGTH, {0x8D, 0x8D, 0xE4, 0xFD, 0xFF, 0xFF}, 0xB9},
    {Offsets::SITE_MACRO_LOAD_LINE_APPEND, {0x8D, 0x95, 0xE4, 0xFD, 0xFF, 0xFF}, 0xBA},
};
constexpr size_t kLineUseCount = sizeof kLoadLineUses / sizeof kLoadLineUses[0];

// Moves the loader's line to g_loadLine: all five uses and the size together,
// or nothing, since a loader that tokenized into one buffer and read another
// would see empty lines.
void MoveLoadLine() {
    uint8_t moved[kLineUseCount][6];
    const auto address = reinterpret_cast<uintptr_t>(g_loadLine);
    for (size_t i = 0; i < kLineUseCount; ++i) {
        moved[i][0] = kLoadLineUses[i].opcode;
        std::memcpy(&moved[i][1], &address, sizeof address);
        moved[i][5] = 0x90;
        const void *at = reinterpret_cast<const void *>(kLoadLineUses[i].site);
        if (std::memcmp(at, kLoadLineUses[i].original, 6) != 0 &&
            std::memcmp(at, moved[i], 6) != 0)
            return;
    }
    for (size_t i = 0; i < kLineUseCount; ++i)
        Common::ReplaceBytes(kLoadLineUses[i].site, kLoadLineUses[i].original, moved[i], 6);
    SetPushedSize(Offsets::SITE_MACRO_LOAD_LINE_SIZE, Offsets::MACRO_LINE_BUFFER_SIZE);
}

using OsWriteFile_t = int(__fastcall *)(void *file, const void *buffer, uint32_t size,
                                        uint32_t *written);

// FUN_MACRO_SAVE_FILES as the engine writes it, with a line buffer as large
// as the body and no block limit. WriteAccountData calls it with the scope's
// two files open: the local file for macros with the local flag, the cache
// file for the rest.
void __fastcall SaveFiles(void *localFile, void *cacheFile, uint32_t scope) {
    const auto *delims = reinterpret_cast<const char *>(Offsets::VAR_MACRO_LINE_DELIMS);
    const uint32_t first = scope * Offsets::MACRO_SLOTS_PER_SCOPE;
    std::string block;
    char line[Offsets::MACRO_LINE_BUFFER_SIZE];
    for (uint32_t slot = first; slot < first + Offsets::MACRO_SLOTS_PER_SCOPE; ++slot) {
        const uint8_t *entry = ::Macro::Slot::Entry(slot);
        if (entry == nullptr)
            continue;
        void *file =
            Game::Read<uint32_t>(entry, Offsets::OFF_MACRO_LOCAL_FLAG) != 0 ? localFile : cacheFile;
        if (file == INVALID_HANDLE_VALUE)
            continue;

        // "MACRO %d \"%s\" %s\r\n" (0x84CB60).
        block = "MACRO ";
        block += std::to_string(static_cast<int>(
            Game::Read<uint32_t>(entry, Offsets::OFF_MACRO_RECORD_ID)));
        block += " \"";
        block += reinterpret_cast<const char *>(entry + Offsets::OFF_MACRO_NAME);
        block += "\" ";
        block += reinterpret_cast<const char *>(entry + Offsets::OFF_MACRO_ICON);
        block += "\r\n";

        const char *cursor = reinterpret_cast<const char *>(entry + Offsets::OFF_MACRO_BODY);
        while (cursor != nullptr && *cursor != '\0') {
            Storm::Tokenize(&cursor, line, sizeof line, delims);
            if (line[0] == '\0')
                continue;
            block += line;
            block += delims;
        }
        block += "END\r\n"; // 0x84CB58

        uint32_t written = 0;
        reinterpret_cast<OsWriteFile_t>(Offsets::FUN_OS_WRITE_FILE)(
            file, block.data(), static_cast<uint32_t>(block.size()), &written);
    }
}

// Runs on every registration pass; each patch is idempotent.
void Apply() {
    SetPushedSize(Offsets::SITE_MACRO_PARSE_LINE_SIZE, kStockLineSize);
    SetPushedSize(Offsets::SITE_MACRO_PARSE_ALIAS_SIZE, kStockLineSize);
    SetPushedSize(Offsets::SITE_MACRO_PARSE_NEXT_ALIAS_SIZE, kStockLineSize);
    SetPushedSize(Offsets::SITE_MACRO_LOAD_KEYWORD_SIZE, kStockLineSize);
    SetPushedSize(Offsets::SITE_MACRO_LOAD_ID_SIZE, kStockLineSize);
    MoveLoadLine();
    Common::RedirectSlot(Offsets::SLOT_MACRO_SAVE_ACCOUNT_FILES, Offsets::FUN_MACRO_SAVE_FILES,
                         reinterpret_cast<const void *>(&SaveFiles));
    Common::RedirectSlot(Offsets::SLOT_MACRO_SAVE_CHARACTER_FILES, Offsets::FUN_MACRO_SAVE_FILES,
                         reinterpret_cast<const void *>(&SaveFiles));
}

const Game::ModuleAutoRegister _autoreg{&Apply};

} // namespace

} // namespace Macro::LineBuffers
