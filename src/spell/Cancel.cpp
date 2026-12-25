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

// `C_Spell.CancelSpellByID(spellID)` and `CancelSpellByName(name)` —
// modern aura-cancel primitives. Both reduce to a single direct call
// to the engine's CMSG_CANCEL_AURA sender at `FUN_CANCEL_AURA_SEND`
// (`__fastcall(spellID)`), skipping `Script_CancelPlayerBuff`'s
// client-side cancelable-flag gate. The server is the source of
// truth on what's actually cancelable — non-cancelable auras are
// rejected server-side as no-ops.
//
// `C_Spell.CancelAutoRepeatSpell()` stops the auto-repeat spell through
// FUN_STOP_AUTO_REPEAT_SPELL. It answers as the _forever_ 1.60.1 client does
// (0x141F18190): true, also with nothing to stop; false only for a repeating
// spell with an attribute that forbids it, which no 1.12 spell has.
//
// Vanilla server only accepts cancel for the local player's own
// auras, so there's no `unit` parameter — matches what these modern
// functions actually do.

#include "Cancel.h"
#include "Lookup.h"

#include "Game.h"
#include "Offsets.h"
#include "aura/Data.h"
#include "unit/Identity.h"

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace Spell::Cancel {

namespace {


int __fastcall Script_CancelSpellByID(void *L) {
    if (!Game::Lua::IsNumber(L, 1))
        return 0;
    SendCancel(static_cast<int>(Game::Lua::ToNumber(L, 1)));
    return 0;
}

int __fastcall Script_CancelAutoRepeatSpell(void *L) {
    if (Game::Read<int32_t>(Offsets::VAR_ACTIVE_AUTO_REPEAT_SPELL) != 0)
        reinterpret_cast<void(__cdecl *)()>(Offsets::FUN_STOP_AUTO_REPEAT_SPELL)();
    Game::Lua::PushBool(L, true);
    return 1;
}

int __fastcall Script_CancelSpellByName(void *L) {
    if (!Game::Lua::IsString(L, 1))
        return 0;
    const char *targetName = Game::Lua::ToString(L, 1);
    if (targetName == nullptr || *targetName == '\0')
        return 0;
    const uint8_t *player = Unit::Identity::PlayerObject();
    if (player == nullptr)
        return 0;
    // 3.80.2's CancelSpellByName (FUN_1413dca30) name pass: cut the name at
    // its first '(' — "Name(Rank 3)" names any rank — then cancel the first
    // aura in slot order, buff or debuff, whose spell name equals it ignoring
    // case (SStrCmpUTF8I there, SStrCmpI here). Its spellbook pass before that,
    // which maps a known spell to the aura it applies, finds the same aura for
    // 1.12 spells and is not ported.
    char wanted[256];
    std::snprintf(wanted, sizeof wanted, "%s", targetName);
    if (char *paren = std::strchr(wanted, '('))
        *paren = '\0';
    for (int slot = 0; slot < Offsets::UNIT_AURA_TOTAL; ++slot) {
        if (!Aura::Data::IsSlotPopulated(player, slot))
            continue;
        const uint32_t spellID = Aura::Data::ReadSpellID(player, slot);
        const char *name = Lookup::Name(Lookup::RecordForID(static_cast<int>(spellID)));
        if (name != nullptr && Game::StrCmpI(name, wanted) == 0) {
            SendCancel(static_cast<int>(spellID));
            return 0;
        }
    }
    return 0;
}

// --- Documentation ----------------------------------------------------------

const Game::Doc::Field kByIDArgs[] = {
    Game::Doc::Req("spellID", "number", "The buff to cancel."),
};
const Game::Doc::Function kCancelSpellByID{
    "Cancels one of your own buffs by spell ID.", kByIDArgs, {}};

const Game::Doc::Field kAutoRepeatRets[] = {
    Game::Doc::Req("wasCancelled", "bool", "True, also when no spell was repeating."),
};
const Game::Doc::Function kCancelAutoRepeatSpell{
    "Stops your auto repeat spell, such as Auto Shot or Shoot.", {}, kAutoRepeatRets};

const Game::Doc::Field kByNameArgs[] = {
    Game::Doc::Req("name", "string",
                   "The aura's name, matched without regard to case. The text from the "
                   "first \"(\" is not read, so \"Name(Rank 3)\" matches any rank."),
};
const Game::Doc::Function kCancelSpellByName{
    "Cancels the first of your own auras whose name matches.",
    kByNameArgs, {}, "SpellGlobals"};

} // namespace

bool CancelPlayerAura(int auraType, int miscValue) {
    const uint8_t *player = Unit::Identity::PlayerObject();
    if (player == nullptr)
        return false;
    for (int slot = 0; slot < Offsets::UNIT_AURA_BUFF_COUNT; ++slot) {
        if (!Aura::Data::IsSlotPopulated(player, slot))
            continue;
        const uint32_t spellID = Aura::Data::ReadSpellID(player, slot);
        const uint8_t *record = Spell::Lookup::RecordForID(static_cast<int>(spellID));
        if (record == nullptr)
            continue;
        auto *auraTypes = reinterpret_cast<const int32_t *>(
            record + Offsets::OFF_SPELL_RECORD_EFFECT_APPLY_AURA_NAME);
        auto *miscValues = reinterpret_cast<const int32_t *>(
            record + Offsets::OFF_SPELL_RECORD_EFFECT_MISC_VALUE);
        for (int eff = 0; eff < Offsets::SPELL_RECORD_EFFECT_COUNT; ++eff) {
            if (auraTypes[eff] != auraType)
                continue;
            if (miscValue >= 0 && miscValues[eff] != miscValue)
                continue;
            SendCancel(static_cast<int>(spellID));
            return true;
        }
    }
    return false;
}

static void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_Spell", "CancelSpellByID",
                                     &Script_CancelSpellByID, &kCancelSpellByID);
    Game::Lua::RegisterTableFunction("C_Spell", "CancelAutoRepeatSpell",
                                     &Script_CancelAutoRepeatSpell, &kCancelAutoRepeatSpell);
    Game::Lua::RegisterGlobalFunction("CancelSpellByName",
                                      &Script_CancelSpellByName, &kCancelSpellByName);
}

static const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

void SendCancel(int spellID) {
    using CancelAuraSend_t = void(__fastcall *)(int spellID);
    if (Spell::Lookup::RecordForID(spellID) == nullptr)
        return;
    reinterpret_cast<CancelAuraSend_t>(Offsets::FUN_CANCEL_AURA_SEND)(spellID);
}

} // namespace Spell::Cancel
