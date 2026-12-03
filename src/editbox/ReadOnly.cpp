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

// `editBox:SetReadOnly(readOnly)` / `editBox:IsReadOnly()` and the EditBox XML
// attribute `readOnly` (default false).
//
// Announced for a future retail patch: a read-only edit box blocks typing,
// cutting, pasting and deleting, and still allows selecting, copying and
// SetText. No client on disk ships it yet, so this follows the announcement
// over 1.12's own edit paths.
//
// The state is a bit in the box's mode word (Offsets::EDITBOX_MODE_READ_ONLY,
// next to numeric and password), so it lives and dies with the object like
// the engine's own modes.
//
// Every user edit in 1.12 is one engine action called from one of three
// input slots: OnChar's InsertChar; OnKeyDown's deletes, cuts, pastes,
// history walks and multi-line Enter; and the input-method slot. Each of
// OnChar's and OnKeyDown's calls is redirected to a gate that makes the same
// call unless the box is read-only. Script calls (SetText, SetNumber,
// Insert) never pass through those sites, so they still edit, and the key
// slot's other work (moving, selecting, copying, Enter / Tab / Escape
// scripts) is untouched. A cut keeps its copy, because only the delete after
// it is gated. The input method is kept out the way the engine keeps it out
// of a password box: its two mode-word tests also test this bit, so focus
// does not switch the input method on and the input-method slot ignores the
// box.

#include "Common.h"
#include "Game.h"
#include "Offsets.h"
#include "xml/FrameLoad.h"
#include "xml/TypeLoad.h"

#include <cstdint>
#include <cstring>

namespace EditBox::ReadOnly {

namespace {

bool IsReadOnly(const void *editBox) {
    return (Game::Read<uint32_t>(editBox, Offsets::OFF_EDITBOX_MODE_FLAGS) & Offsets::EDITBOX_MODE_READ_ONLY) != 0;
}

// As the engine's SetNumeric / SetPassword do: read, modify, write the word.
void SetReadOnly(void *editBox, bool readOnly) {
    uint32_t *mode = Game::Ptr<uint32_t>(editBox, Offsets::OFF_EDITBOX_MODE_FLAGS);
    if (readOnly)
        *mode |= Offsets::EDITBOX_MODE_READ_ONLY;
    else
        *mode &= ~static_cast<uint32_t>(Offsets::EDITBOX_MODE_READ_ONLY);
}

// --- Gates ---

using Action_t = void(__fastcall *)(void *editBox);
using InsertChar_t = void(__fastcall *)(void *editBox, void *edx, uint32_t codepoint);
using Insert_t = void(__fastcall *)(void *editBox, void *edx, const char *text, const char *context, int runScripts,
                                    int highlight);

template <uintptr_t Target> void __fastcall GateAction(void *editBox) {
    if (!IsReadOnly(editBox))
        reinterpret_cast<Action_t>(Target)(editBox);
}

void __fastcall GateInsertChar(void *editBox, void *edx, uint32_t codepoint) {
    if (!IsReadOnly(editBox))
        reinterpret_cast<InsertChar_t>(Offsets::FUN_EDITBOX_INSERT_CHAR)(editBox, edx, codepoint);
}

void __fastcall GateInsert(void *editBox, void *edx, const char *text, const char *context, int runScripts,
                           int highlight) {
    if (!IsReadOnly(editBox))
        reinterpret_cast<Insert_t>(Offsets::FUN_EDITBOX_INSERT)(editBox, edx, text, context, runScripts, highlight);
}

struct Redirect {
    uintptr_t site;
    uintptr_t target;
    const void *gate;
};

template <uintptr_t Target> constexpr Redirect Gated(uintptr_t site) {
    return {site, Target, reinterpret_cast<const void *>(&GateAction<Target>)};
}

const Redirect g_redirects[] = {
    {Offsets::CALL_EDITBOX_ON_CHAR_INSERT_CHAR, Offsets::FUN_EDITBOX_INSERT_CHAR,
     reinterpret_cast<const void *>(&GateInsertChar)},
    {Offsets::CALL_EDITBOX_KEY_ENTER_NEWLINE, Offsets::FUN_EDITBOX_INSERT, reinterpret_cast<const void *>(&GateInsert)},
    Gated<Offsets::FUN_EDITBOX_DELETE_CHAR_FORWARD>(Offsets::CALL_EDITBOX_KEY_DELETE_CHAR_FORWARD),
    Gated<Offsets::FUN_EDITBOX_DELETE_WORD_FORWARD>(Offsets::CALL_EDITBOX_KEY_DELETE_WORD_FORWARD),
    Gated<Offsets::FUN_EDITBOX_DELETE_CHAR_BACK>(Offsets::CALL_EDITBOX_KEY_DELETE_CHAR_BACK),
    Gated<Offsets::FUN_EDITBOX_DELETE_WORD_BACK>(Offsets::CALL_EDITBOX_KEY_CTRL_W),
    Gated<Offsets::FUN_EDITBOX_DELETE_WORD_BACK>(Offsets::CALL_EDITBOX_KEY_CTRL_BACKSPACE),
    Gated<Offsets::FUN_EDITBOX_DELETE_TO_START>(Offsets::CALL_EDITBOX_KEY_DELETE_TO_START),
    Gated<Offsets::FUN_EDITBOX_DELETE_TO_END>(Offsets::CALL_EDITBOX_KEY_DELETE_TO_END),
    Gated<Offsets::FUN_EDITBOX_HISTORY_BACK>(Offsets::CALL_EDITBOX_KEY_HISTORY_BACK),
    Gated<Offsets::FUN_EDITBOX_HISTORY_FORWARD>(Offsets::CALL_EDITBOX_KEY_HISTORY_FORWARD),
    Gated<Offsets::FUN_EDITBOX_DELETE_SELECTION>(Offsets::CALL_EDITBOX_KEY_CTRL_X_CUT),
    Gated<Offsets::FUN_EDITBOX_DELETE_SELECTION>(Offsets::CALL_EDITBOX_KEY_SHIFT_DELETE_CUT),
    Gated<Offsets::FUN_EDITBOX_PASTE>(Offsets::CALL_EDITBOX_KEY_CTRL_V),
    Gated<Offsets::FUN_EDITBOX_PASTE>(Offsets::CALL_EDITBOX_KEY_SHIFT_INSERT),
};

// Rewrites the mask byte that ends the `len` bytes at `site` when they still
// hold `original`. Anything else (already patched, another DLL's patch) is
// left alone.
void WidenModeTest(uintptr_t site, const uint8_t *original, size_t len) {
    if (std::memcmp(reinterpret_cast<const void *>(site), original, len) != 0)
        return;
    uint8_t bytes[8];
    std::memcpy(bytes, original, len);
    bytes[len - 1] |= Offsets::EDITBOX_MODE_READ_ONLY;
    Common::PatchBytes(reinterpret_cast<void *>(site), bytes, len);
}

constexpr uint8_t kFocusImeTest[] = {0xA8, 0x0C};                                // test al, 0xC
constexpr uint8_t kImeSlotTest[] = {0xF6, 0x87, 0x18, 0x03, 0x00, 0x00, 0x08}; // test byte [edi+0x318], 0x8

// --- XML ---

void OnEditBoxNode(void *object, const void *node, void * /*status*/) {
    const char *value = Xml::Attr(node, "readOnly");
    if (value == nullptr || *value == '\0')
        return;
    SetReadOnly(object, Game::StringToFlag(value));
}

const Xml::TypeLoad::AutoSubscribe _xmlSub{Xml::TypeLoad::EDIT_BOX, &OnEditBoxNode};

// --- Lua ---

int __fastcall Script_SetReadOnly(void *L) {
    void *editBox = Game::Lua::ResolveEditBox(L);
    if (editBox != nullptr)
        SetReadOnly(editBox, Game::Lua::ToBoolean(L, 2));
    return 0;
}

int __fastcall Script_IsReadOnly(void *L) {
    void *editBox = Game::Lua::ResolveEditBox(L);
    if (editBox == nullptr)
        return 0;
    Game::Lua::PushBool(L, IsReadOnly(editBox));
    return 1;
}

const Game::Lua::FrameMethodEntry g_methods[] = {
    {"SetReadOnly", &Script_SetReadOnly},
    {"IsReadOnly", &Script_IsReadOnly},
};

const Game::Doc::Field kSetReadOnlyArgs[] = {
    Game::Doc::Opt("readOnly", "bool", "false"),
};
const Game::Doc::Function kSetReadOnly{
    "Sets whether the edit box is read-only: typing, cutting, pasting and deleting do nothing, while "
    "selecting, copying and SetText still work.",
    kSetReadOnlyArgs, {}};

const Game::Doc::Field kIsReadOnlyRets[] = {
    Game::Doc::Req("readOnly", "bool"),
};
const Game::Doc::Function kIsReadOnly{"Returns whether the edit box is read-only.", {}, kIsReadOnlyRets};

const Game::Doc::Method g_methodDocs[] = {
    {"SetReadOnly", &kSetReadOnly},
    {"IsReadOnly", &kIsReadOnly},
};

void RegisterLuaFunctions() {
    for (const Redirect &r : g_redirects)
        Common::RedirectCall(r.site, r.target, r.gate);
    WidenModeTest(Offsets::PATCH_EDITBOX_FOCUS_IME_MODE_TEST, kFocusImeTest, sizeof kFocusImeTest);
    WidenModeTest(Offsets::PATCH_EDITBOX_IME_SLOT_MODE_TEST, kImeSlotTest, sizeof kImeSlotTest);
    Game::Lua::RegisterFrameMethods(
        reinterpret_cast<void *>(Offsets::VAR_EDITBOX_METHOD_REGISTRY), g_methods, g_methodDocs);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

} // namespace EditBox::ReadOnly
