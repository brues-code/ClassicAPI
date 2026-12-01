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

// Pet action slots 11..18 (see ExtendedBar.h).
//
// Camelot (_forever_ 1.60.1) keeps them on its server: its possess bar
// (Blizzard_GamepadActionBars PossessBar.lua) gives its buttons IDs from
// C_GamepadUI.GetFirstGamepadPetActionStorageSlotIndex() and drives them
// through the pet bar functions, with no API of its own. A 1.12 server stores
// 10, so these live here, per pet as the server keeps the 10.
//
// Store. File `ClassicAPI_PetActionSlots.txt` in the character's WTF folder
// (Settings::Paths::CharacterFile), one `<entry> <slot> 0x<word>` line per
// filled slot, `entry` the pet's creature entry, rewritten whole through
// Os::File::Write on every change. Loaded and forgotten as Action::Extended's
// file is (first read / world entry; the glue pass). A word is kept without
// its autocast bits (PET_ACTION_WORD_MASK): autocast belongs to the pet's
// spell, so Word() takes the bits from the pet's spell list (FUN_PET_FIND_
// SPELL), the list the engine's own toggles keep current.
//
// Each Lua entry is the engine's for slots 1..10 (CallScript, its errors
// included) and a mirror of it for ours, decompiled from 1.12 (benilla-re
// systems/ui/petbar.md):
//   - GetPetActionInfo 0x004BDC50, GetPetActionCooldown 0x004BDFA0 and
//     GameTooltip:SetPetAction 0x00532730 read the word.
//   - PickupPetAction 0x004BE180 and CastPetAction 0x004BE330, when the pet
//     resolves and is not possessed (UNIT_FLAG_POSSESSED), clear the cursor
//     and drop a held pet action on the slot. Else Pickup puts the slot on
//     the cursor (FUN_CURSOR_SET_PET_ACTION) and empties a spell slot (type
//     1; the engine's bar keeps the type with spell 0), and Cast presses it
//     (FUN_PRESS_PET_ACTION, zero target = the selection) with the
//     GAMEABILITYACTIVATE sound. Cast skips an empty slot, which the engine
//     would press as word 0 and send.
//   - TogglePetAutocast 0x004BE290 clears the cursor and drops a held pet
//     action, else toggles the slot's spell. The engine's slot toggle sends
//     the bar index to the server (0x174), which knows only 10; ours runs the
//     pet book's toggle (FUN_PET_SEND_SPELL_AUTOCAST), which updates the
//     spell list and every bar slot holding the spell and fires
//     PET_BAR_UPDATE.
//   - A drop mirrors SetPetBarSlot 0x004BC9A0 with send (FUN_CURSOR_EDIT_
//     ALLOWED(9), FUN_PET_ACTIONS_USABLE) and DropOnPetBar 0x004BCE00 over our
//     8 slots: the same word does nothing, a passive spell is refused, another
//     of our slots holding the action is emptied and takes the displaced word,
//     a displaced reaction or command with no duplicate moves to the first
//     slot that is neither and holds no action (none: nothing changes), and
//     otherwise the displaced word goes to the cursor. Then PET_BAR_UPDATE,
//     which the engine fires after its send.
// The engine's bar and ours are separate, as the 10 are one server bar: a
// duplicate is looked for only within the same bar.

#include "pet/ExtendedBar.h"

#include "Game.h"
#include "event/EnteringWorld.h"
#include "object/Resolve.h"
#include "os/File.h"
#include "settings/Paths.h"
#include "spell/Lookup.h"
#include "time/Clock.h"

#include <cstdio>
#include <cstdlib>
#include <map>
#include <sstream>
#include <string>

namespace Pet::ExtendedBar {

namespace {

using EditAllowed_t = int(__fastcall *)(int kind);
using Usable_t = int(__cdecl *)();
using CursorClear_t = void(__fastcall *)(int returnItem, int fireMoneyEvent);
using CursorSetPetAction_t = void(__thiscall *)(const uint32_t *word);
using FindSpell_t = const uint32_t *(__fastcall *)(uint32_t spellID);
using AuraActive_t = bool(__fastcall *)(uint32_t spellID);
using SendAutocast_t = void(__fastcall *)(uint32_t spellID);
using Press_t = void(__fastcall *)(const uint32_t *word, const uint64_t *target);
using PlaySound_t = void(__fastcall *)(const char *soundName);
using FireEvent_t = void(__fastcall *)(int eventID);
using QueryCooldown_t = void(__fastcall *)(int spellID, int pet, uint32_t *duration,
                                           uint32_t *start, uint32_t *enable);
using BuildSpell_t = int(__thiscall *)(void *tooltip, int spellID, int compact, int cooldownMs,
                                       int pet, int showRank, int talent, int rebuild);

constexpr const char *kLeaf = "ClassicAPI_PetActionSlots.txt";

struct Bar {
    uint32_t words[kSlotCount] = {};
};

std::string g_path; // empty: not resolved for this character yet
std::map<uint32_t, Bar> g_bars; // creature entry -> its slots

uint32_t TypeOf(uint32_t word) { return (word >> 24) & 0x3F; }

bool IsSpell(uint32_t word) {
    const uint32_t type = TypeOf(word);
    return type >= Offsets::PET_ACTION_TYPE_SPELL_FIRST && type <= Offsets::PET_ACTION_TYPE_SPELL_LAST;
}

// A word the engine could have put on the cursor: a spell, a reaction 0..2
// or a command 0..3 (the token tables' rows).
bool StorableWord(uint32_t word) {
    const uint32_t type = TypeOf(word), action = word & 0xFFFF;
    if (IsSpell(word))
        return action != 0;
    if (type == Offsets::PET_ACTION_TYPE_REACTION)
        return action <= 2;
    if (type == Offsets::PET_ACTION_TYPE_COMMAND)
        return action <= 3;
    return false;
}

void Load() {
    g_bars.clear();
    std::string text;
    if (!Os::File::Read(g_path, text))
        return;
    std::istringstream in(text);
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#')
            continue;
        char *end = nullptr;
        const unsigned long entry = std::strtoul(line.c_str(), &end, 10);
        const long slot = std::strtol(end, &end, 10);
        const uint32_t word =
            static_cast<uint32_t>(std::strtoul(end, nullptr, 0)) & Offsets::PET_ACTION_WORD_MASK;
        if (entry != 0 && Owns(static_cast<int>(slot) - 1) && StorableWord(word))
            g_bars[static_cast<uint32_t>(entry)].words[slot - 1 - kFirstSlot0] = word;
    }
}

void Save() {
    std::string out = "# ClassicAPI pet action slots 11-18: <pet creature entry> <slot> <action word>\n";
    char line[48];
    for (const auto &[entry, bar] : g_bars)
        for (int i = 0; i < kSlotCount; ++i) {
            if (bar.words[i] == 0)
                continue;
            std::snprintf(line, sizeof line, "%u %d 0x%08X\n", static_cast<unsigned>(entry),
                          kFirstSlot0 + i + 1, static_cast<unsigned>(bar.words[i]));
            out += line;
        }
    Os::File::Write(g_path, out);
}

void Resolve() {
    if (!g_path.empty())
        return;
    g_path = Settings::Paths::CharacterFile(kLeaf);
    if (!g_path.empty())
        Load();
}

void Forget() {
    g_path.clear();
    g_bars.clear();
}

const Event::EnteringWorld::AutoObserve _enterWorld{&Resolve};
const Game::GlueModuleAutoRegister _glue{&Forget};

uint64_t PetGuid() { return Game::Read<uint64_t>(Offsets::VAR_PET_GUID); }

void *PetUnit() {
    const uint64_t guid = PetGuid();
    return guid != 0 ? Object::ByGuid(Offsets::TYPEMASK_UNIT, guid) : nullptr;
}

// The current pet's slots, or null with no pet (or no file path yet).
// `create` adds an empty set for a pet that has none.
Bar *CurrentBar(bool create) {
    Resolve();
    void *pet = PetUnit();
    if (g_path.empty() || pet == nullptr)
        return nullptr;
    const uint32_t entry = Object::Entry(pet);
    if (entry == 0)
        return nullptr;
    const auto it = g_bars.find(entry);
    if (it != g_bars.end())
        return &it->second;
    return create ? &g_bars[entry] : nullptr;
}

uint32_t Live(uint32_t stored) {
    if (stored == 0 || !IsSpell(stored))
        return stored;
    const uint32_t *listed =
        reinterpret_cast<FindSpell_t>(Offsets::FUN_PET_FIND_SPELL)(stored & 0xFFFF);
    return listed != nullptr ? stored | (*listed & ~static_cast<uint32_t>(Offsets::PET_ACTION_WORD_MASK))
                             : stored;
}

void FireBarUpdate() {
    reinterpret_cast<FireEvent_t>(Offsets::FUN_FIRE_EVENT_NO_ARGS)(Offsets::EVENT_PET_BAR_UPDATE);
}

void Changed() {
    Save();
    FireBarUpdate();
}

void ClearCursor() { reinterpret_cast<CursorClear_t>(Offsets::FUN_CURSOR_CLEAR)(1, 1); }

void ToCursor(uint32_t word) {
    reinterpret_cast<CursorSetPetAction_t>(Offsets::FUN_CURSOR_SET_PET_ACTION)(&word);
}

uint32_t HeldPetAction() { return Game::Read<uint32_t>(Offsets::VAR_CURSOR_PETACTION_PACKED); }

// Pickup's and Cast's gate before a drop: the pet resolves and is not
// possessed (`[pet fields + 0xA3] & 1`).
bool PetTakesDrop() {
    void *pet = PetUnit();
    if (pet == nullptr)
        return false;
    const uint8_t *fields = Game::Read<const uint8_t *>(pet, Offsets::OFF_OBJECT_FIELDS);
    return fields != nullptr &&
           (Game::Read<uint32_t>(fields, Offsets::OFF_UNIT_FIELD_FLAGS) & Offsets::UNIT_FLAG_POSSESSED) == 0;
}

// SetPetBarSlot's gate with send: FUN_CURSOR_EDIT_ALLOWED(9) and the pet bar
// usable.
bool EditAllowed() {
    return reinterpret_cast<EditAllowed_t>(Offsets::FUN_CURSOR_EDIT_ALLOWED)(9) != 0 &&
           reinterpret_cast<Usable_t>(Offsets::FUN_PET_ACTIONS_USABLE)() != 0;
}

// SetPetBarSlot + DropOnPetBar over our slots (see the header comment).
void Drop(int slot0, uint32_t held) {
    if (!EditAllowed())
        return;
    Bar *bar = CurrentBar(true);
    if (bar == nullptr)
        return;
    uint32_t *words = bar->words;
    const int i = slot0 - kFirstSlot0;
    const uint32_t word = held & Offsets::PET_ACTION_WORD_MASK;
    const uint32_t displaced = words[i];
    if (word == displaced)
        return;
    if (TypeOf(word) == Offsets::PET_ACTION_TYPE_SPELL_FIRST) {
        const uint8_t *rec = Spell::Lookup::RecordForID(static_cast<int>(word & 0xFFFF));
        if (rec != nullptr &&
            (Game::Read<uint32_t>(rec, Offsets::OFF_SPELL_RECORD_ATTRIBUTES) & Offsets::SPELL_ATTR_PASSIVE) != 0)
            return;
    }
    int moved = -1;
    if (TypeOf(word) != Offsets::PET_ACTION_TYPE_SPELL_FIRST || (word & 0xFFFF) != 0) {
        for (int j = 0; j < kSlotCount; ++j)
            if (j != i && words[j] == word) {
                moved = j;
                break;
            }
    }
    if (moved < 0 && (TypeOf(displaced) == Offsets::PET_ACTION_TYPE_REACTION ||
                      TypeOf(displaced) == Offsets::PET_ACTION_TYPE_COMMAND)) {
        for (int j = 0; j < kSlotCount; ++j) {
            const uint32_t type = TypeOf(words[j]);
            if (type != Offsets::PET_ACTION_TYPE_REACTION && type != Offsets::PET_ACTION_TYPE_COMMAND &&
                (words[j] & 0xFFFF) == 0) {
                moved = j;
                break;
            }
        }
        if (moved < 0)
            return;
    }
    if (moved >= 0)
        words[moved] = displaced;
    words[i] = word;
    Changed();
    if (moved < 0)
        ToCursor(Live(displaced));
}

void Pickup(int slot0) {
    if (!PetTakesDrop())
        return;
    const uint32_t held = HeldPetAction();
    ClearCursor();
    if (held != 0) {
        Drop(slot0, held);
        return;
    }
    Bar *bar = CurrentBar(false);
    if (bar == nullptr)
        return;
    uint32_t &stored = bar->words[slot0 - kFirstSlot0];
    if (stored == 0)
        return;
    ToCursor(Live(stored));
    // The engine empties it through SetPetBarSlot, behind the same gate as
    // a drop.
    if (TypeOf(stored) == Offsets::PET_ACTION_TYPE_SPELL_FIRST && EditAllowed()) {
        stored = 0;
        Changed();
    }
}

void Cast(int slot0) {
    if (PetTakesDrop()) {
        const uint32_t held = HeldPetAction();
        ClearCursor();
        if (held != 0) {
            Drop(slot0, held);
            return;
        }
    }
    const uint32_t word = Word(slot0);
    if (word == 0)
        return;
    const uint64_t target = 0;
    reinterpret_cast<Press_t>(Offsets::FUN_PRESS_PET_ACTION)(&word, &target);
    reinterpret_cast<PlaySound_t>(Offsets::FUN_PLAY_SOUND_BY_NAME)("GAMEABILITYACTIVATE");
}

void ToggleAutocast(int slot0) {
    const uint32_t held = HeldPetAction();
    ClearCursor();
    if (held != 0) {
        Drop(slot0, held);
        return;
    }
    const uint32_t word = Word(slot0);
    if (IsSpell(word))
        reinterpret_cast<SendAutocast_t>(Offsets::FUN_PET_SEND_SPELL_AUTOCAST)(word & 0xFFFF);
}

// --- Lua ----------------------------------------------------------------------

// Arg `idx` as one of our slots: a number whose `ftol - 1` is 10..17.
bool SlotArg(void *L, int idx, int *slot0) {
    if (!Game::Lua::IsNumber(L, idx))
        return false;
    const double v = Game::Lua::ToNumber(L, idx);
    if (!(v >= kFirstSlot0 + 1 && v < kEndSlot0 + 1))
        return false;
    *slot0 = static_cast<int>(v) - 1;
    return true;
}

void PushText(void *L, const char *s) { Game::Lua::PushString(L, s != nullptr ? s : ""); }

void PushToken(void *L, const char *fmt, uintptr_t table, uint32_t action) {
    char buf[64];
    std::snprintf(buf, sizeof buf, fmt,
                  reinterpret_cast<const char *>(table + action * Offsets::PET_TOKEN_STRIDE));
    Game::Lua::PushString(L, buf);
}

// GetPetActionInfo's seven values for one word.
int PushInfo(void *L, uint32_t word) {
    const uint32_t action = word & 0xFFFF;
    const uint32_t type = TypeOf(word);
    if (IsSpell(word)) {
        const uint8_t *rec = Spell::Lookup::RecordForID(static_cast<int>(action));
        if (rec != nullptr) {
            PushText(L, Spell::Lookup::Name(rec));
            PushText(L, Spell::Lookup::Rank(rec));
            const bool active = reinterpret_cast<AuraActive_t>(Offsets::FUN_PET_SPELL_AURA_ACTIVE)(action);
            if (const char *icon = Spell::Lookup::IconPath(rec, active))
                Game::Lua::PushString(L, icon);
            else
                Game::Lua::PushNil(L);
        } else {
            Game::Lua::PushNil(L);
            Game::Lua::PushNil(L);
            Game::Lua::PushNil(L);
        }
        Game::Lua::PushNil(L); // isToken
        Game::Lua::PushNil(L); // isActive
        Game::Lua::PushFlag(L, rec != nullptr && (word & Offsets::PET_ACTION_AUTOCAST_ALLOWED) != 0);
        Game::Lua::PushFlag(L, rec != nullptr && (word & Offsets::PET_ACTION_AUTOCAST_ENABLED) != 0);
        return 7;
    }
    const uint32_t mode = Game::Read<uint32_t>(Offsets::VAR_PET_MODE);
    bool current = false;
    if (type == Offsets::PET_ACTION_TYPE_REACTION) {
        PushToken(L, "PET_MODE_%s", Offsets::PET_REACTION_TOKENS, action);
        Game::Lua::PushNil(L);
        PushToken(L, "PET_%s_TEXTURE", Offsets::PET_REACTION_TOKENS, action);
        current = ((mode & Offsets::PET_MODE_SERVER_BIT) != 0 ? 0 : (mode & 0xFF)) == action;
    } else if (type == Offsets::PET_ACTION_TYPE_COMMAND) {
        PushToken(L, "PET_ACTION_%s", Offsets::PET_COMMAND_TOKENS, action);
        Game::Lua::PushNil(L);
        PushToken(L, "PET_%s_TEXTURE", Offsets::PET_COMMAND_TOKENS, action);
        current = (mode >> 8) == action ||
                  (action == Offsets::PET_ACTION_COMMAND_ATTACK &&
                   Game::Read<uint32_t>(Offsets::VAR_PET_ATTACK_LATCH) != 0);
    } else {
        for (int n = 0; n < 7; ++n)
            Game::Lua::PushNil(L);
        return 7;
    }
    Game::Lua::PushNumber(L, 1.0); // isToken
    Game::Lua::PushFlag(L, current);
    Game::Lua::PushNil(L);
    Game::Lua::PushNil(L);
    return 7;
}

int __fastcall Script_GetPetActionInfo(void *L) {
    int slot0 = 0;
    if (!SlotArg(L, 1, &slot0))
        return Game::Lua::CallScript(Offsets::FUN_SCRIPT_GET_PET_ACTION_INFO, L);
    const uint32_t word = PetGuid() != 0 ? Word(slot0) : 0;
    if (word == 0) {
        for (int n = 0; n < 7; ++n)
            Game::Lua::PushNil(L);
        return 7;
    }
    return PushInfo(L, word);
}

// The spell slot's cooldown from the pet's bank, zeros for anything else.
void CooldownOf(uint32_t word, uint32_t *start, uint32_t *duration, uint32_t *enable) {
    *start = *duration = *enable = 0;
    if (IsSpell(word))
        reinterpret_cast<QueryCooldown_t>(Offsets::FUN_SPELL_QUERY_COOLDOWN)(
            static_cast<int>(word & 0xFFFF), 1, duration, start, enable);
}

int __fastcall Script_GetPetActionCooldown(void *L) {
    int slot0 = 0;
    if (!SlotArg(L, 1, &slot0))
        return Game::Lua::CallScript(Offsets::FUN_SCRIPT_GET_PET_ACTION_COOLDOWN, L);
    uint32_t start, duration, enable;
    CooldownOf(PetGuid() != 0 ? Word(slot0) : 0, &start, &duration, &enable);
    Game::Lua::PushNumber(L, static_cast<double>(start) * 0.001);
    Game::Lua::PushNumber(L, static_cast<double>(duration) * 0.001);
    Game::Lua::PushNumber(L, static_cast<double>(enable));
    return 3;
}

int __fastcall Script_PickupPetAction(void *L) {
    int slot0 = 0;
    if (!SlotArg(L, 1, &slot0))
        return Game::Lua::CallScript(Offsets::FUN_SCRIPT_PICKUP_PET_ACTION, L);
    Pickup(slot0);
    return 0;
}

int __fastcall Script_CastPetAction(void *L) {
    int slot0 = 0;
    if (!SlotArg(L, 1, &slot0))
        return Game::Lua::CallScript(Offsets::FUN_SCRIPT_CAST_PET_ACTION, L);
    Cast(slot0);
    return 0;
}

int __fastcall Script_TogglePetAutocast(void *L) {
    int slot0 = 0;
    if (!SlotArg(L, 1, &slot0))
        return Game::Lua::CallScript(Offsets::FUN_SCRIPT_TOGGLE_PET_AUTOCAST, L);
    ToggleAutocast(slot0);
    return 0;
}

int __fastcall Script_SetPetAction(void *L) {
    int slot0 = 0;
    if (Game::Lua::Type(L, 1) != Game::Lua::TYPE_TABLE || !SlotArg(L, 2, &slot0))
        return Game::Lua::CallScript(Offsets::FUN_SCRIPT_GAMETOOLTIP_SET_PET_ACTION, L);
    void *tooltip = Game::Lua::ResolveTooltip(L);
    if (tooltip == nullptr)
        return 0;
    const uint32_t word = PetGuid() != 0 ? Word(slot0) : 0;
    if (word == 0) {
        Game::Lua::PushNil(L);
        return 1;
    }
    const auto build = reinterpret_cast<BuildSpell_t>(Offsets::FUN_GAMETOOLTIP_BUILD_SPELL_TOOLTIP);
    const int action = static_cast<int>(word & 0xFFFF);
    uint32_t start, duration, enable;
    CooldownOf(word, &start, &duration, &enable);
    if (enable == 0 || duration == 0 || start == 0) {
        build(tooltip, action, 0, 0, 1, 1, 0, 0);
        Game::Lua::PushNil(L);
        return 1;
    }
    const int left =
        static_cast<int>(Time::Clock::Remaining(Time::Clock::NowMs(), start + duration));
    Game::Lua::PushFlag(L, build(tooltip, action, 0, left, 1, 1, 0, 0) != 0);
    return 1;
}

// --- Documentation ----------------------------------------------------------

const Game::Doc::Field kIndexArgs[] = {
    Game::Doc::Req("index", "luaIndex",
                   "The pet action slot, 1 to 18. Slots 11 to 18 are the gamepad possess bar's; "
                   "each pet keeps its own."),
};
const Game::Doc::Field kInfoRets[] = {
    Game::Doc::Opt("name", "string", nullptr,
                   "The spell's name, or for a command or reaction the name of its global string."),
    Game::Doc::Opt("subtext", "string", nullptr, "The spell's rank text."),
    Game::Doc::Opt("texture", "string", nullptr,
                   "The icon path, or for a command or reaction the name of its global string."),
    Game::Doc::Opt("isToken", "bool", nullptr, "1 for a command or reaction."),
    Game::Doc::Opt("isActive", "bool", nullptr, "1 for the current command or reaction."),
    Game::Doc::Opt("autoCastAllowed", "bool", nullptr, "1 when the spell can autocast."),
    Game::Doc::Opt("autoCastEnabled", "bool", nullptr, "1 when the spell autocasts."),
};
const Game::Doc::Function kGetPetActionInfo{
    "Returns what a pet action slot holds. All nil for no pet or an empty slot.", kIndexArgs,
    kInfoRets, "PetGlobals"};

const Game::Doc::Field kCooldownRets[] = {
    Game::Doc::Req("start", "number", "When the cooldown started, in GetTime() seconds; 0 for none."),
    Game::Doc::Req("duration", "number", "The cooldown's length in seconds; 0 for none."),
    Game::Doc::Req("enable", "number", "1 when the cooldown is running, 0 while it waits to start."),
};
const Game::Doc::Function kGetPetActionCooldown{
    "Returns the cooldown of the spell in a pet action slot.", kIndexArgs, kCooldownRets,
    "PetGlobals"};

const Game::Doc::Function kPickupPetAction{
    "Drops the pet action on the cursor on a slot, or picks up the slot's action.", kIndexArgs,
    {}, "PetGlobals"};
const Game::Doc::Function kCastPetAction{
    "Drops the pet action on the cursor on a slot, or uses the slot's action on the target.",
    kIndexArgs, {}, "PetGlobals"};
const Game::Doc::Function kTogglePetAutocast{
    "Drops the pet action on the cursor on a slot, or turns the slot's spell's autocast on or off.",
    kIndexArgs, {}, "PetGlobals"};

const Game::Doc::Field kSetPetActionArgs[] = {
    Game::Doc::Req("slot", "luaIndex", "The pet action slot, 1 to 18."),
};
const Game::Doc::Field kSetPetActionRets[] = {
    Game::Doc::Opt("refresh", "number", nullptr,
                   "1 when the tooltip should be set again soon, while a cooldown runs; "
                   "otherwise nil."),
};
const Game::Doc::Function kSetPetAction{"Shows the tooltip of a pet action slot.",
                                        kSetPetActionArgs, kSetPetActionRets};

const Game::Lua::FrameMethodEntry g_methods[] = {
    {"SetPetAction", &Script_SetPetAction},
};
const Game::Doc::Method g_methodDocs[] = {
    {"SetPetAction", &kSetPetAction},
};

void RegisterLuaFunctions() {
    Game::Lua::RegisterGlobalFunction("GetPetActionInfo", &Script_GetPetActionInfo, &kGetPetActionInfo);
    Game::Lua::RegisterGlobalFunction("GetPetActionCooldown", &Script_GetPetActionCooldown,
                                      &kGetPetActionCooldown);
    Game::Lua::RegisterGlobalFunction("PickupPetAction", &Script_PickupPetAction, &kPickupPetAction);
    Game::Lua::RegisterGlobalFunction("CastPetAction", &Script_CastPetAction, &kCastPetAction);
    Game::Lua::RegisterGlobalFunction("TogglePetAutocast", &Script_TogglePetAutocast,
                                      &kTogglePetAutocast);
    Game::Lua::RegisterFrameMethods(reinterpret_cast<void *>(Offsets::VAR_GAMETOOLTIP_METHOD_REGISTRY),
                                    g_methods, g_methodDocs);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

uint32_t Word(int slot0) {
    if (!Owns(slot0))
        return 0;
    const Bar *bar = CurrentBar(false);
    return bar != nullptr ? Live(bar->words[slot0 - kFirstSlot0]) : 0;
}

} // namespace Pet::ExtendedBar
