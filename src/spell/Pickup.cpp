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

// `C_Spell.PickupSpell(spellIdentifier)` and
// `C_SpellBook.PickupSpellBookItem(slotIndex, spellBank)` — a spell onto the
// cursor, through the engine's own pickup from the spellbook
// (FUN_PICKUP_BOOK_SPELL, the function under PickupSpell(slot, bookType)).
//
// The newer client (_forever_ 1.60.1: 0x1415F5CB0 -> 0x14287C500, and
// 0x141616180) refuses a passive spell before it touches the cursor, and its
// by-ID form takes only a spell the player knows. The rest is what the engine
// function does here too: a cursor that already holds a spell is emptied and
// takes no new one.

#include "Arg.h"
#include "Lookup.h"

#include "Game.h"
#include "Offsets.h"

#include <cstdint>

namespace Spell::Pickup {

namespace {

void FromBook(int slot1, int bookType) {
    const uint8_t *record =
        Lookup::RecordForID(Lookup::SpellbookSlotToID(slot1, bookType));
    if (record == nullptr ||
        (Game::Read<uint32_t>(record, Offsets::OFF_SPELL_RECORD_ATTRIBUTES) &
         Offsets::SPELL_ATTR_PASSIVE) != 0)
        return;
    using PickupBookSpell_t = void(__fastcall *)(uint32_t slot0, int bookType);
    reinterpret_cast<PickupBookSpell_t>(Offsets::FUN_PICKUP_BOOK_SPELL)(
        static_cast<uint32_t>(slot1 - 1), bookType);
}

int __fastcall Script_PickupSpell(void *L) {
    int bookType = 0;
    const int slot1 = Lookup::FindSpellbookSlot(Spell::Arg::ResolveSpellID(L, 1), &bookType);
    if (slot1 > 0 && bookType == 0)
        FromBook(slot1, bookType);
    return 0;
}

int __fastcall Script_PickupSpellBookItem(void *L) {
    if (Game::Lua::IsNumber(L, 1))
        FromBook(static_cast<int>(Game::Lua::ToNumber(L, 1)),
                 Lookup::SpellBankArgToBookType(L, 2));
    return 0;
}

const Game::Doc::Field kSpellArgs[] = {
    Game::Doc::Req("spellIdentifier", "SpellIdentifier", "A spell ID, spell link, or spell name."),
};
const Game::Doc::Function kPickupSpell{
    "Puts a spell from your spellbook on the cursor. Does nothing for a passive spell.",
    kSpellArgs, {}};

const Game::Doc::Field kItemArgs[] = {
    Game::Doc::Req("spellBookItemSlotIndex", "luaIndex", "A spellbook slot, counted from 1."),
    Game::Doc::Opt("spellBookItemSpellBank", "SpellBookSpellBank", "0", "Player by default."),
};
const Game::Doc::Function kPickupSpellBookItem{
    "Puts the spell in a spellbook slot on the cursor. Does nothing for a passive spell.",
    kItemArgs, {}};

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_Spell", "PickupSpell", &Script_PickupSpell,
                                     &kPickupSpell);
    Game::Lua::RegisterTableFunction("C_SpellBook", "PickupSpellBookItem",
                                     &Script_PickupSpellBookItem, &kPickupSpellBookItem);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

} // namespace Spell::Pickup
