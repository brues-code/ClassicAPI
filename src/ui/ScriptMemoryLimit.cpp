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

// The interface memory limit is gone, as in every later client.
//
// 1.12's world frame update (CGGameUI::Update 0x00495590) opens with a
// watchdog over the `scriptMemory` cvar (KB, default 49152): above it, a full
// collection, then MEMORY_EXHAUSTED (FrameXML's "disable some interface
// add-ons" popup) and, 15 seconds later, a quit (Offsets.h,
// SITE_UI_UPDATE_MEMORY_WATCHDOG). The limit is a number from 2006, and the
// quit ends the sessions of people whose addons work.
//
// Blizzard removed the whole thing: the stock 2.4.3 interface has no
// MEMORY_EXHAUSTED, ScriptMemory box or SetScriptMemory, and the 3.3.5 and
// 3.80.2 clients have no scriptMemory cvar, no MEMORY_EXHAUSTED or
// MEMORY_RECOVERED and no Get/SetScriptMemory. Lua's own allocator has no
// ceiling of its own (lmemPool.cpp's FUN_006FAE90 falls through to the Storm
// heap), so the bound becomes the process address space (the client is
// Large Address Aware) and Lua's collector, as there.
//
// The watchdog's first gate, the world-entered `JZ` to the block's end,
// becomes an unconditional jump there (`0F 84` to `90 E9`; the rel32 keeps
// its value, since the JMP ends where the JZ did). Everything after the block
// (the reload request, the play-time poll, the keyboard LCD) runs as before.
// The cvar, the AddOns dialog's Script Memory box and Get/SetScriptMemory
// stay, since Turtle's GlueXML calls them, but no value turns the limit back
// on. The two events never fire.
//
// Code is process-global, so the first glue boot covers the session; the
// patch is idempotent, so later boots change nothing. A site that holds
// anything else (another DLL's patch, a different build) is left alone.

#include "Common.h"
#include "Game.h"
#include "Offsets.h"

#include <cstdint>

namespace UI::ScriptMemoryLimit {

namespace {

constexpr uint8_t kGate[] = {0x0F, 0x84, 0xA3, 0x00, 0x00, 0x00};  // jz  0x0049565B
constexpr uint8_t kSkip[] = {0x90, 0xE9, 0xA3, 0x00, 0x00, 0x00};  // nop; jmp 0x0049565B

void Apply() {
    Common::ReplaceBytes(Offsets::SITE_UI_UPDATE_MEMORY_WATCHDOG, kGate, kSkip, sizeof kGate);
}

const Game::GlueModuleAutoRegister _autoreg{&Apply};

} // namespace

} // namespace UI::ScriptMemoryLimit
