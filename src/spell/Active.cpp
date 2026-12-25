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

// `C_Spell.IsActiveSpell(spellIdentifier [, targetUnit])` — whether a toggle
// spell (a stance, an aura, an aspect, stealth, a mount) is on.
//
// The _forever_ 1.60.1 client's rule (0x1415EF060 -> 0x141EF1FF0): the spell
// has an active icon or is a mount, and the unit holds a cancelable aura of
// that spell. Without a unit it asks the pet for a pet spell and the player
// for any other. This is 1.12's own test for the active icon of an action
// button (FUN_ACTION_SPELL_ICON_ACTIVE, 0x004E55F0) plus the mounts: two of
// the 493 mount spells have no active icon. The newer client also answers for
// summon spells whose pet or critter is out; no 1.12 summon spell with an
// active icon calls one the client keeps track of.

#include "Arg.h"
#include "Lookup.h"

#include "Game.h"
#include "Offsets.h"
#include "aura/Data.h"
#include "lua/Arg.h"
#include "object/Resolve.h"
#include "unit/Identity.h"

#include <cstdint>

namespace Spell::Active {

namespace {

bool IsToggle(const uint8_t *record) {
    return Game::Read<uint32_t>(record, Offsets::OFF_SPELL_RECORD_ACTIVE_ICON_ID) != 0 ||
           Lookup::HasAuraEffect(record, Offsets::SPELL_AURA_MOUNTED);
}

const uint8_t *DefaultUnit(int spellID) {
    int bookType = 0;
    Lookup::FindSpellbookSlot(spellID, &bookType);
    return bookType == 1 ? Unit::Identity::PetObject() : Unit::Identity::PlayerObject();
}

int __fastcall Script_IsActiveSpell(void *L) {
    const int spellID = Spell::Arg::ResolveSpellID(L, 1);
    const bool namesUnit = Game::Lua::Type(L, 2) > Game::Lua::TYPE_NIL;
    uint64_t guid = 0;
    Game::Lua::Arg::UnitToken(L, 2,
                              "Usage: local isActiveSpell = C_Spell.IsActiveSpell(spellIdentifier "
                              "[, targetUnit])",
                              guid, true);
    const uint8_t *record = Lookup::RecordForID(spellID);
    if (record == nullptr || !IsToggle(record)) {
        Game::Lua::PushBool(L, false);
        return 1;
    }
    const uint8_t *unit =
        namesUnit ? static_cast<const uint8_t *>(::Object::ByGuid(Offsets::TYPEMASK_UNIT, guid))
                  : DefaultUnit(spellID);
    Game::Lua::PushBool(
        L, Aura::Data::HoldsCancelable(unit, static_cast<uint32_t>(spellID)));
    return 1;
}

const Game::Doc::Field kArgs[] = {
    Game::Doc::Req("spellIdentifier", "SpellIdentifier", "A spell ID, spell link, or spell name."),
    Game::Doc::Opt("targetUnit", "UnitToken", nullptr,
                   "The unit to test. By default your pet for a pet spell, else you."),
};
const Game::Doc::Field kRets[] = {
    Game::Doc::Req("isActiveSpell", "bool"),
};
const Game::Doc::Function kDoc{
    "Returns whether a toggle spell, such as a stance, an aura or a mount, is on.", kArgs, kRets};

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_Spell", "IsActiveSpell", &Script_IsActiveSpell, &kDoc);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

} // namespace Spell::Active
