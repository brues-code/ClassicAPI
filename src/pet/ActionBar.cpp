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

// `IsPetAttackAction(index)` — true when the 1-based pet bar slot holds the
// Attack command.
//
// 4.3.4's Script_IsPetAttackAction (0x00952EB0) pushes CGPetInfo::
// IsAttackAction: a pet exists, the index is below 10, and the slot word is
// command 2. That is 1.12's Script_IsPetAttackActive (0x004BE0E0) without
// its attack-latch test, so the slot test below is the 1.12 one: type in
// byte 3 & 0x3F, action in the low 16 bits. Slots 11..18 are
// Pet::ExtendedBar's.
//
// `GetPetActionSlotUsable(index)` — 3.80.2's 0x14173B2A0: no number is the
// usage error ("GetPetActionSlotsUsable", as 3.80.2 spells it); with a pet
// and the index in 1..10 the slot is tested by 0x141738BA0, and anything
// else (no pet, an index outside) answers true. That test: a spell slot runs
// the pet gate 0x141738970 without its stunned / fleeing / confused part,
// then fails when the pet has one of those states and the spell has none of
// its exceptions (later-expansion attribute bits and aura checks 1.12's data
// does not carry), then the spell's usable check (power); any other slot is
// the full pet gate. With no exceptions that is 1.12's own pet-spell test,
// the pet branch of the action bar's usable test (Spell::Usable::PetSpell:
// FUN_PET_ACTIONS_USABLE, whose gate includes those states, then the cost),
// and the full gate is FUN_PET_ACTIONS_USABLE. Slots 11..18 are tested the
// same way, as C_GamepadUI calls them valid.
//
// `C_ActionBar.GetPetActionInfo(index)` — a ClassicAPI name for 3.80.2's
// global GetPetActionInfo (0x14173AB80), whose nine values differ from
// 1.12's seven (no subtext; spellID, checksRange, inRange after), so the
// global keeps 1.12's shape for the stock pet bar. 3.80.2: nothing for no
// pet, an index outside 1..10 or an empty slot. A spell (1.12's types 1..5):
// the name, or nil and the rest unset without a record; with the pet
// resolving, the icon (the active one while its aura is up, the 1.12 test
// FUN_PET_SPELL_AURA_ACTIVE), the autocast bits, the spell ID and the range
// test 0x1413D1DA0 from the pet to AnyTarget, which answers only for a unit
// the spell may be cast at (Spell::Range::CastVsUnit with the pet, at the
// `anytarget` token). A reaction or command: PET_MODE_ / PET_ACTION_ and
// PET_%s_TEXTURE as GetPetActionInfo formats them, isToken 1, isActive the
// current reaction or command, and for Attack the attack latch alone. The
// flags are booleans. Slots 11..18 are Pet::ExtendedBar's.

#include "Game.h"
#include "Offsets.h"
#include "object/Resolve.h"
#include "pet/ExtendedBar.h"
#include "spell/Lookup.h"
#include "spell/Range.h"
#include "spell/Usable.h"

#include <cstdint>
#include <cstdio>

namespace Pet::ActionBar {

namespace {

// The slot's word: the engine's bar for 0..9, Pet::ExtendedBar's for 10..17,
// 0 for anything else.
uint32_t SlotWord(uint32_t index) {
    return index < Offsets::PET_ACTION_SLOT_COUNT
               ? reinterpret_cast<const uint32_t *>(
                     static_cast<uintptr_t>(Offsets::VAR_PET_ACTION_SLOTS))[index]
               : Pet::ExtendedBar::Word(static_cast<int>(index));
}

bool IsAttackAction(uint32_t index) {
    if (Game::Read<uint64_t>(Offsets::VAR_PET_GUID) == 0)
        return false;
    const uint32_t word = SlotWord(index);
    return ((word >> 24) & 0x3F) == Offsets::PET_ACTION_TYPE_COMMAND &&
           (word & 0xFFFF) == Offsets::PET_ACTION_COMMAND_ATTACK;
}

int __fastcall Script_IsPetAttackAction(void *L) {
    if (!Game::Lua::IsNumber(L, 1)) {
        Game::Lua::Error(L, "Usage: IsPetAttackAction(index)");
        return 0;
    }
    const int index = static_cast<int>(Game::Lua::ToNumber(L, 1));
    Game::Lua::PushBool(L, IsAttackAction(static_cast<uint32_t>(index - 1)));
    return 1;
}

bool SlotUsable(uint32_t index) {
    if (Game::Read<uint64_t>(Offsets::VAR_PET_GUID) == 0 || index >= Pet::ExtendedBar::kEndSlot0)
        return true;
    const uint32_t word = SlotWord(index);
    const uint32_t type = (word >> 24) & 0x3F;
    if (type >= Offsets::PET_ACTION_TYPE_SPELL_FIRST && type <= Offsets::PET_ACTION_TYPE_SPELL_LAST) {
        bool noMana = false;
        return Spell::Usable::PetSpell(static_cast<int>(word & 0xFFFF), &noMana);
    }
    using Usable_t = int(__cdecl *)();
    return reinterpret_cast<Usable_t>(Offsets::FUN_PET_ACTIONS_USABLE)() != 0;
}

int __fastcall Script_GetPetActionSlotUsable(void *L) {
    if (!Game::Lua::IsNumber(L, 1)) {
        Game::Lua::Error(L, "Usage: GetPetActionSlotsUsable(index)");
        return 0;
    }
    const int index = static_cast<int>(Game::Lua::ToNumber(L, 1));
    Game::Lua::PushBool(L, SlotUsable(static_cast<uint32_t>(index - 1)));
    return 1;
}

void PushToken(void *L, const char *fmt, uintptr_t table, uint32_t action) {
    char buf[64];
    std::snprintf(buf, sizeof buf, fmt,
                  reinterpret_cast<const char *>(table + action * Offsets::PET_TOKEN_STRIDE));
    Game::Lua::PushString(L, buf);
}

int __fastcall Script_C_ActionBar_GetPetActionInfo(void *L) {
    if (!Game::Lua::IsNumber(L, 1)) {
        Game::Lua::Error(L, "Usage: C_ActionBar.GetPetActionInfo(index)");
        return 0;
    }
    const uint32_t index = static_cast<uint32_t>(static_cast<int>(Game::Lua::ToNumber(L, 1)) - 1);
    const uint64_t guid = Game::Read<uint64_t>(Offsets::VAR_PET_GUID);
    if (guid == 0 || index >= Pet::ExtendedBar::kEndSlot0)
        return 0;
    const uint32_t word = SlotWord(index);
    if (word == 0)
        return 0;
    const uint32_t type = (word >> 24) & 0x3F;
    const uint32_t action = word & 0xFFFF;
    bool isActive = false, allowed = false, enabled = false, checksRange = false, inRange = false;
    uint32_t spellID = 0;
    if (type >= Offsets::PET_ACTION_TYPE_SPELL_FIRST && type <= Offsets::PET_ACTION_TYPE_SPELL_LAST) {
        const uint8_t *rec = Spell::Lookup::RecordForID(static_cast<int>(action));
        if (rec == nullptr) {
            Game::Lua::PushNil(L); // name
            Game::Lua::PushNil(L); // texture
            Game::Lua::PushNil(L); // isToken
        } else {
            const char *name = Spell::Lookup::Name(rec);
            Game::Lua::PushString(L, name != nullptr ? name : "");
            if (Object::ByGuid(Offsets::TYPEMASK_UNIT, guid) == nullptr) {
                Game::Lua::PushNil(L); // texture
                Game::Lua::PushNil(L); // isToken
            } else {
                using AuraActive_t = bool(__fastcall *)(uint32_t spellID);
                const bool aura =
                    reinterpret_cast<AuraActive_t>(Offsets::FUN_PET_SPELL_AURA_ACTIVE)(action);
                if (const char *icon = Spell::Lookup::IconPath(rec, aura))
                    Game::Lua::PushString(L, icon);
                else
                    Game::Lua::PushNil(L);
                Game::Lua::PushNil(L); // isToken
                allowed = (word & Offsets::PET_ACTION_AUTOCAST_ALLOWED) != 0;
                enabled = (word & Offsets::PET_ACTION_AUTOCAST_ENABLED) != 0;
                spellID = action;
                const int range =
                    Spell::Range::CastVsUnit(static_cast<int>(action), "anytarget", true);
                checksRange = range >= 0;
                inRange = range == 1;
            }
        }
    } else if (type == Offsets::PET_ACTION_TYPE_REACTION || type == Offsets::PET_ACTION_TYPE_COMMAND) {
        const uint32_t mode = Game::Read<uint32_t>(Offsets::VAR_PET_MODE);
        if (type == Offsets::PET_ACTION_TYPE_REACTION) {
            PushToken(L, "PET_MODE_%s", Offsets::PET_REACTION_TOKENS, action);
            PushToken(L, "PET_%s_TEXTURE", Offsets::PET_REACTION_TOKENS, action);
            isActive = ((mode & Offsets::PET_MODE_SERVER_BIT) != 0 ? 0 : (mode & 0xFF)) == action;
        } else {
            PushToken(L, "PET_ACTION_%s", Offsets::PET_COMMAND_TOKENS, action);
            PushToken(L, "PET_%s_TEXTURE", Offsets::PET_COMMAND_TOKENS, action);
            isActive = action == Offsets::PET_ACTION_COMMAND_ATTACK
                           ? Game::Read<uint32_t>(Offsets::VAR_PET_ATTACK_LATCH) != 0
                           : (mode >> 8) == action;
        }
        Game::Lua::PushNumber(L, 1.0); // isToken
    } else {
        return 0;
    }
    Game::Lua::PushBool(L, isActive);
    Game::Lua::PushBool(L, allowed);
    Game::Lua::PushBool(L, enabled);
    if (spellID != 0)
        Game::Lua::PushNumber(L, static_cast<double>(spellID));
    else
        Game::Lua::PushNil(L);
    Game::Lua::PushBool(L, checksRange);
    Game::Lua::PushBool(L, inRange);
    return 9;
}

// --- Documentation ----------------------------------------------------------

const Game::Doc::Field kArgs[] = {
    Game::Doc::Req("index", "number", "The pet action slot, 1 to 18."),
};
const Game::Doc::Field kRets[] = {
    Game::Doc::Req("isAttack", "bool", "True if the slot holds the Attack command."),
};
const Game::Doc::Function kIsPetAttackAction{
    "Returns true if a pet bar slot holds the Attack command.",
    kArgs, kRets, "PetGlobals"};

const Game::Doc::Field kUsableRets[] = {
    Game::Doc::Req("isUsable", "bool",
                   "False when the pet cannot act now, or cannot pay the spell's cost. True for "
                   "a slot outside 1 to 18, or with no pet."),
};
const Game::Doc::Function kGetPetActionSlotUsable{
    "Returns whether the action in a pet action slot can be used now.", kArgs, kUsableRets,
    "PetGlobals"};

const Game::Doc::Field kInfoRets[] = {
    Game::Doc::Opt("name", "cstring", nullptr,
                   "The spell's name, or for a command or reaction the name of its global string."),
    Game::Doc::Opt("texture", "fileID", nullptr,
                   "The icon, or for a command or reaction the name of its global string."),
    Game::Doc::Opt("isToken", "bool", nullptr, "1 for a command or reaction, else nil."),
    Game::Doc::Req("isActive", "bool", "True for the current command or reaction."),
    Game::Doc::Req("autoCastAllowed", "bool", "True when the spell can autocast."),
    Game::Doc::Req("autoCastEnabled", "bool", "True when the spell autocasts."),
    Game::Doc::Opt("spellID", "number", nullptr, "The spell, for a spell slot."),
    Game::Doc::Req("checksRange", "bool",
                   "True when the spell can be cast at the target, so inRange applies."),
    Game::Doc::Req("inRange", "bool", "True when the target is in range of the pet."),
};
const Game::Doc::Function kGetPetActionInfo{
    "Returns what a pet action slot holds, in the values and order of the modern client's "
    "GetPetActionInfo. Nothing for no pet, an empty slot or a slot outside 1 to 18.",
    kArgs, kInfoRets, nullptr, true};

} // namespace

static void RegisterLuaFunctions() {
    Game::Lua::RegisterGlobalFunction("IsPetAttackAction", &Script_IsPetAttackAction,
                                      &kIsPetAttackAction);
    Game::Lua::RegisterGlobalFunction("GetPetActionSlotUsable", &Script_GetPetActionSlotUsable,
                                      &kGetPetActionSlotUsable);
    Game::Lua::RegisterTableFunction("C_ActionBar", "GetPetActionInfo",
                                     &Script_C_ActionBar_GetPetActionInfo, &kGetPetActionInfo);
}

static const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace Pet::ActionBar
