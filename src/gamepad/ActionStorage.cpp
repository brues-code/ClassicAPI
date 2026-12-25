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

// C_GamepadUI, the gamepad action bars' storage, as the camelot client
// (_forever_ 1.60.1) has it. 3.80.2 and retail have none of it, and camelot's
// code is protected, so the contract is its generated documentation
// (GamepadUIDocumentation.lua) and its Lua callers
// (Blizzard_GamepadActionBars), with the numbers probed in game (2026-11-25,
// docs/notes/action-slots-extended.md):
//   - GetFirstGamepadActionStorageSlotIndex() = 181, and
//     IsValidGamepadActionStorageSlotIndex is true for 181..360, no gaps:
//     Action::Extended's gamepad slots.
//   - GetFirstGamepadPetActionStorageSlotIndex() = 11, and
//     IsValidGamepadPossessBarStorageSlotIndex is true for 11..18: the pet
//     action indices right after the pet bar's 10
//     (Offsets::PET_ACTION_SLOT_COUNT), one gamepad bar's 8, stored by
//     Pet::ExtendedBar.
//   - GetFirstGamepadActionBarStorageSlotIndexForActiveStance() is nil with no
//     bonus action bar, else one gamepad bar per bonus bar, right after the
//     three pages (265 for bonus bar 1), nil past 360. Read in the client's
//     code (0x140FCCA10): zero-based 0xD8 + 8 * i, i = the bonus bar's page
//     index (0x1424B3900: the form's BonusActionBar + 5).
//
// The override cvars GamepadPossessBarOverride / GamepadStanceBarOverride
// (camelot's defaults, help and category) say which gamepad bar the possess
// and stance bars replace. The bars listen for
// GAMEPAD_POSSESS_BAR_OVERRIDE_CHANGED / GAMEPAD_STANCE_BAR_OVERRIDE_CHANGED
// (oldOverride, newOverride) instead of CVAR_UPDATE, to get both values. A
// change fires at the head of the next UI frame, with the value before the
// first change of that frame and the value then, for CVar::Update's reason:
// the setter can run inside engine code, and the handler reads the cvar back
// (GamepadOverrideBarMixin:UpdateOverrideBarPositioning), which inside the
// setter would still be the old value. No fire when the two are equal.

#include "Game.h"
#include "Offsets.h"
#include "action/Extended.h"
#include "cvar/Factory.h"
#include "event/Custom.h"
#include "lua/Arg.h"
#include "pet/ExtendedBar.h"
#include "tick/FrameTick.h"

#include <cstdint>
#include <cstdlib>

namespace GamePad::ActionStorage {

namespace {

// Constants.GamepadActionBarConstants, as the documentation derives them.
constexpr int kSlotsPerGroup = 4;
constexpr int kGroupsPerBar = 2;
constexpr int kSlotsPerBar = kSlotsPerGroup * kGroupsPerBar;
constexpr int kPageableBarsPerPage = 4;
constexpr int kPageableSlotsPerStandardPage = kPageableBarsPerPage * kSlotsPerBar;
constexpr int kStandardPages = 3;
constexpr int kReservedSlotsPerPage = 4;

constexpr int kFirstActionSlot = Action::Extended::kFirstGamepadSlot0 + 1;
constexpr int kLastActionSlot = Action::Extended::kEndSlot0;
constexpr int kFirstStanceSlot =
    kFirstActionSlot + kStandardPages * (kPageableSlotsPerStandardPage - kReservedSlotsPerPage);
constexpr int kFirstPetSlot = Pet::ExtendedBar::kFirstSlot0 + 1;
constexpr int kLastPetSlot = Pet::ExtendedBar::kEndSlot0;
static_assert(Pet::ExtendedBar::kSlotCount == kSlotsPerBar, "the possess bar is one gamepad bar");

// --- C_GamepadUI ------------------------------------------------------------

int __fastcall Script_GetFirstGamepadActionStorageSlotIndex(void *L) {
    Game::Lua::PushNumber(L, kFirstActionSlot);
    return 1;
}

int __fastcall Script_GetFirstGamepadActionBarStorageSlotIndexForActiveStance(void *L) {
    const uint32_t bonusBar = Game::Read<uint32_t>(Offsets::VAR_BONUS_BAR_OFFSET);
    if (bonusBar == 0 || bonusBar > (kLastActionSlot - kFirstStanceSlot + 1) / kSlotsPerBar)
        Game::Lua::PushNil(L);
    else
        Game::Lua::PushNumber(L, kFirstStanceSlot + (bonusBar - 1) * kSlotsPerBar);
    return 1;
}

int __fastcall Script_GetFirstGamepadPetActionStorageSlotIndex(void *L) {
    Game::Lua::PushNumber(L, kFirstPetSlot);
    return 1;
}

// A luaIndex argument (zero-based out) inside [first, last], counted from 1.
int ValidIn(void *L, const char *usage, int first, int last) {
    uint32_t index0;
    if (!Game::Lua::Arg::Index(L, 1, usage, index0))
        return 0;
    const int64_t index = static_cast<int64_t>(index0) + 1;
    Game::Lua::PushBool(L, index >= first && index <= last);
    return 1;
}

int __fastcall Script_IsValidGamepadActionStorageSlotIndex(void *L) {
    return ValidIn(L,
                   "Usage: local isValid = "
                   "C_GamepadUI.IsValidGamepadActionStorageSlotIndex(gamepadActionStorageSlotIndex)",
                   kFirstActionSlot, kLastActionSlot);
}

int __fastcall Script_IsValidGamepadPossessBarStorageSlotIndex(void *L) {
    return ValidIn(L,
                   "Usage: local isValid = C_GamepadUI.IsValidGamepadPossessBarStorageSlotIndex("
                   "gamepadPossessBarStorageSlotIndex)",
                   kFirstPetSlot, kLastPetSlot);
}

const Game::Doc::Field kFirstActionRets[] = {
    Game::Doc::Req("firstGamepadActionStorageSlotIndex", "luaIndex"),
};
const Game::Doc::Function kFirstActionDoc{
    "Returns the first action slot of the gamepad action bars' storage.", {}, kFirstActionRets};

const Game::Doc::Field kFirstStanceRets[] = {
    Game::Doc::Opt("activeStanceFirstGamepadStorageSlotIndex", "luaIndex", nullptr,
                   "Nil when no stance or form with its own action bar is active."),
};
const Game::Doc::Function kFirstStanceDoc{
    "Returns the first action slot of the gamepad stance bar for the active stance or form.", {},
    kFirstStanceRets};

const Game::Doc::Field kFirstPetRets[] = {
    Game::Doc::Req("firstGamepadPetActionStorageSlotID", "luaIndex"),
};
const Game::Doc::Function kFirstPetDoc{
    "Returns the first pet action slot of the gamepad possess bar's storage.", {}, kFirstPetRets};

const Game::Doc::Field kValidActionArgs[] = {
    Game::Doc::Req("gamepadActionStorageSlotIndex", "luaIndex"),
};
const Game::Doc::Field kValidPossessArgs[] = {
    Game::Doc::Req("gamepadPossessBarStorageSlotIndex", "luaIndex"),
};
const Game::Doc::Field kValidRets[] = {
    Game::Doc::Req("isValid", "bool"),
};
const Game::Doc::Function kValidActionDoc{
    "Returns whether an action slot is in the gamepad action bars' storage.", kValidActionArgs,
    kValidRets};
const Game::Doc::Function kValidPossessDoc{
    "Returns whether a pet action slot is in the gamepad possess bar's storage.",
    kValidPossessArgs, kValidRets};

// --- enums and constants ----------------------------------------------------

const Game::Lua::EnumIntegerEntry kPossessOverride[] = {
    {"SpecialPageTopBar", 1}, {"Page1LeftBar", 2},  {"Page1RightBar", 3},
    {"Page1BottomBar", 4},    {"Page2TopBar", 5},   {"Page2LeftBar", 6},
    {"Page2RightBar", 7},     {"Page2BottomBar", 8}, {"Page3TopBar", 9},
    {"Page3LeftBar", 10},     {"Page3RightBar", 11}, {"Page3BottomBar", 12},
};
const Game::Lua::EnumIntegerEntry kStanceOverride[] = {
    {"None", 1},           {"Page1LeftBar", 2},  {"Page1RightBar", 3},  {"Page1BottomBar", 4},
    {"Page2TopBar", 5},    {"Page2LeftBar", 6},  {"Page2RightBar", 7},  {"Page2BottomBar", 8},
    {"Page3TopBar", 9},    {"Page3LeftBar", 10}, {"Page3RightBar", 11}, {"Page3BottomBar", 12},
};
const Game::Lua::EnumIntegerEntry kBarConstants[] = {
    {"NUM_SLOTS_PER_GAMEPAD_ACTION_BAR_GROUP", kSlotsPerGroup},
    {"NUM_GROUPS_PER_GAMEPAD_ACTION_BAR", kGroupsPerBar},
    {"NUM_SLOTS_PER_GAMEPAD_ACTION_BAR", kSlotsPerBar},
    {"NUM_PAGEABLE_BARS_IN_GAMEPAD_ACTION_BAR_PAGE_UNIT", kPageableBarsPerPage},
    {"NUM_PAGEABLE_SLOTS_PER_GAMEPAD_ACTION_BAR_PAGE_UNIT_STANDARD_PAGE",
     kPageableSlotsPerStandardPage},
    {"NUM_RESERVED_SLOTS_PER_GAMEPAD_ACTION_BAR_PAGE_UNIT", kReservedSlotsPerPage},
    {"NUM_PAGES_PER_GAMEPAD_ACTION_BAR_PAGE_UNIT", 4},
    {"NUM_STANDARD_PAGES_PER_GAMEPAD_ACTION_BAR_PAGE_UNIT", kStandardPages},
    {"GAMEPAD_ACTION_BAR_PAGE_UNIT_SPECIAL_PAGE_INDEX", 4},
    {"NUM_PAGEABLE_SLOTS_PER_GAMEPAD_ACTION_BAR_PAGE_UNIT",
     kPageableSlotsPerStandardPage * kStandardPages},
    {"NUM_GAMEPAD_STANCE_ACTION_BARS", 5},
};

// --- override cvars and their events ----------------------------------------

const Game::Doc::Field kPossessPayload[] = {
    Game::Doc::Req("oldOverride", "GamepadPossessBarOverride"),
    Game::Doc::Req("newOverride", "GamepadPossessBarOverride"),
};
const Game::Doc::Field kStancePayload[] = {
    Game::Doc::Req("oldOverride", "GamepadStanceBarOverride"),
    Game::Doc::Req("newOverride", "GamepadStanceBarOverride"),
};
const Game::Doc::Event kPossessChangedDoc{
    "GamepadUI", "Fires when the gamepad bar that the possess bar replaces changes.",
    kPossessPayload};
const Game::Doc::Event kStanceChangedDoc{
    "GamepadUI", "Fires when the gamepad bar that the stance bar replaces changes.",
    kStancePayload};
const Event::Custom::AutoReserve kPossessChanged{"GAMEPAD_POSSESS_BAR_OVERRIDE_CHANGED",
                                                 &kPossessChangedDoc};
const Event::Custom::AutoReserve kStanceChanged{"GAMEPAD_STANCE_BAR_OVERRIDE_CHANGED",
                                                &kStanceChangedDoc};

struct Override {
    const Event::Custom::AutoReserve &event;
    CVar::Factory::Handle cvar = nullptr;
    bool pending = false;
    int before = 0; // the value before the first change since the last fire
};

Override g_possess{kPossessChanged};
Override g_stance{kStanceChanged};

int __fastcall OnOverrideSet(CVar::Factory::Handle, const char *prevValue, const char *,
                             void *userData) {
    auto *o = static_cast<Override *>(userData);
    if (!o->pending) {
        o->pending = true;
        o->before = prevValue != nullptr ? std::atoi(prevValue) : 0;
    }
    return 1;
}

void Drain(Override &o) {
    if (!o.pending)
        return;
    o.pending = false;
    const int now = CVar::Factory::GetInt(o.cvar, 0);
    if (now != o.before)
        Event::Custom::Fire(o.event.Slot(), "%d%d", o.before, now);
}

void DrainAll() {
    Drain(g_possess);
    Drain(g_stance);
}

// Registration runs the callback too (a new cvar's default with no previous
// value), which is not a change: the queue is cleared after it.
void RegisterCVars() {
    g_possess.cvar = CVar::Factory::Register(
        "GamepadPossessBarOverride",
        "Specifies which of the gamepad action bars is overriden by the possess action bar when it "
        "is available.",
        Offsets::CVAR_CATEGORY_GAME, "1", &OnOverrideSet, &g_possess);
    g_stance.cvar = CVar::Factory::Register(
        "GamepadStanceBarOverride",
        "Specifies which of the gamepad action bars is overriden by the stance action bar when it "
        "is available.",
        Offsets::CVAR_CATEGORY_GAME, "3", &OnOverrideSet, &g_stance);
    g_possess.pending = false;
    g_stance.pending = false;
}

// A change queued under the old interface is not fired into the new one.
void PrepareForReload() {
    g_possess.pending = false;
    g_stance.pending = false;
}

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_GamepadUI", "GetFirstGamepadActionStorageSlotIndex",
                                     &Script_GetFirstGamepadActionStorageSlotIndex,
                                     &kFirstActionDoc);
    Game::Lua::RegisterTableFunction(
        "C_GamepadUI", "GetFirstGamepadActionBarStorageSlotIndexForActiveStance",
        &Script_GetFirstGamepadActionBarStorageSlotIndexForActiveStance, &kFirstStanceDoc);
    Game::Lua::RegisterTableFunction("C_GamepadUI", "GetFirstGamepadPetActionStorageSlotIndex",
                                     &Script_GetFirstGamepadPetActionStorageSlotIndex,
                                     &kFirstPetDoc);
    Game::Lua::RegisterTableFunction("C_GamepadUI", "IsValidGamepadActionStorageSlotIndex",
                                     &Script_IsValidGamepadActionStorageSlotIndex,
                                     &kValidActionDoc);
    Game::Lua::RegisterTableFunction("C_GamepadUI", "IsValidGamepadPossessBarStorageSlotIndex",
                                     &Script_IsValidGamepadPossessBarStorageSlotIndex,
                                     &kValidPossessDoc);
    Game::Lua::RegisterIntegerEnum("Enum", "GamepadPossessBarOverride", kPossessOverride,
                                   "GamepadUI");
    Game::Lua::RegisterIntegerEnum("Enum", "GamepadStanceBarOverride", kStanceOverride,
                                   "GamepadUI");
    Game::Lua::RegisterConstants("GamepadActionBarConstants", kBarConstants, "GamepadUI");
}

const Game::GlueModuleAutoRegister _cvars{&RegisterCVars};
const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};
const Game::ReloadAutoRegister _reload{&PrepareForReload};
const Tick::FrameTick::AutoSubscribeBefore _tick{&DrainAll};

} // namespace

} // namespace GamePad::ActionStorage
