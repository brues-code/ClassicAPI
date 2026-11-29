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

// The EditBox OnArrowPressed(self, key) script, as 3.80.2 runs it.
//
// 3.80.2's CSimpleEditBox key-down (0x1428BC7F0) runs script 0x47 with the
// key's name through the one-argument runner (0x14058F5F0):
//   - LEFT and RIGHT: after it moves the cursor, in every box.
//   - UP and DOWN: in a single-line box when Alt is not down, where it walks
//     the history with Alt. A multi-line box moves a line and runs nothing.
// The runner's result is true when an untainted handler returned true, and
// the key-down then answers 0, so the key goes on to the frames below. 1.12
// has no secure code, so every handler is an addon's, whose return 3.80.2
// ignores; the return does nothing here, and an arrow stays with the box.
//
// 1.12's key-down (FUN_EDITBOX_ON_KEY_DOWN) has the same four cases, and each
// answers 1, so the script runs after it whenever it took an arrow key. Its
// edits stay 1.12's: a single-line box walks its history on UP and DOWN
// without Alt too (WhoFrameEditBox keeps 32 lines that way), so there the
// script runs after the walk. An ignoreArrows box takes no arrow without Alt
// (the slot's early out), so it runs the script only for LEFT and RIGHT with
// Alt down.

#include "editbox/ArrowPressed.h"

#include "Game.h"
#include "Offsets.h"
#include "frame/ExtraScripts.h"
#include "frame/ScriptArgs.h"
#include "input/Modifier.h"

#include <cstdint>

namespace EditBox::ArrowPressed {
namespace {

const Frame::ExtraScripts::Script g_onArrowPressed{"onarrowpressed", Offsets::VAR_EDITBOX_LUA_TYPE_ID};

constexpr int kAlt = 2; // FUN_GAMEUI_IS_KEY_DOWN's merged Alt

// The key name the script gets, or null for a key it does not follow.
const char *KeyName(void *editBox, uint32_t key) {
    switch (key) {
    case Offsets::KEY_LEFT:
        return "LEFT";
    case Offsets::KEY_RIGHT:
        return "RIGHT";
    case Offsets::KEY_UP:
    case Offsets::KEY_DOWN:
        if ((Game::Read<uint8_t>(editBox, Offsets::OFF_EDITBOX_MODE_FLAGS) & Offsets::EDITBOX_MODE_MULTILINE) != 0 ||
            Input::Modifier::IsKeyDown(kAlt))
            return nullptr;
        return key == Offsets::KEY_UP ? "UP" : "DOWN";
    default:
        return nullptr;
    }
}

} // namespace

void AfterKeyDown(void *editBox, const void *event, int taken) {
    if (taken == 0)
        return;
    const uint32_t *slot = g_onArrowPressed.Slot(editBox);
    if (slot == nullptr)
        return;
    const char *name = KeyName(editBox, Game::Read<uint32_t>(event, Offsets::OFF_KEY_EVENT_KEY));
    if (name == nullptr)
        return;
    Frame::ScriptArgs::RunSlot(slot, editBox, [name](void *L) {
        Game::Lua::PushString(L, name);
        return 1;
    });
}

} // namespace EditBox::ArrowPressed
