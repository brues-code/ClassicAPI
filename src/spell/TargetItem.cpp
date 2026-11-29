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

// Item targets for the spell waiting for a target.
//
// `SpellCanTargetItem()` — true while that spell takes an item. 3.80.2
// (0x1413DC060): a targeting spell is pending and its needed-target mask has
// 0x4010 (item | locked item); pushes a boolean. 3.3.5 (0x007FDD10) tests the
// same and pushes 1/nil. 1.12 has the test as its own function,
// FUN_SPELL_TARGET_WANTS_ITEM, which the bag and inventory click paths use;
// its mask word is non-zero only while a spell is targeting, so it alone is
// the whole answer.
//
// `SpellTargetItem(itemID|"name"|"itemlink")` — casts that spell on the
// first carried item the argument names. 3.80.2 (0x1413DC0B0) and 3.3.5
// (0x008007E0): nothing unless a targeting spell wants an item (3.80.2 also
// takes its item-ID bit, which no 1.12 spell has); a number is found with
// `FindItemOfType`, a string with `FindItemByName`, both `BAG_SEARCH_NONE`
// (equipment, bags, keyring); anything else raises the usage error; the item
// goes to `CastItemSpell(guid, 0)`; returns nothing. 1.12's
// `PickupContainerItem` gives a clicked item to the same kind of call,
// FUN_SPELL_TARGET_ITEM with suppress 0, so the enchant checks and the
// replace-enchant confirm run as they do for a click. The protected-action
// gate both newer clients test first has no 1.12 counterpart.

#include "Game.h"
#include "Offsets.h"
#include "item/Arg.h"
#include "item/Location.h"
#include "object/Resolve.h"

#include <cstdint>

namespace Spell::TargetItem {

namespace {

bool WantsItem() {
    using Fn = bool(__cdecl *)();
    return reinterpret_cast<Fn>(Offsets::FUN_SPELL_TARGET_WANTS_ITEM)();
}

void TargetItem(const uint8_t *item) {
    using Fn = void(__fastcall *)(int suppress, uint32_t unused, uint32_t guidLo,
                                  uint32_t guidHi);
    const uint64_t guid = Object::Guid(item);
    reinterpret_cast<Fn>(Offsets::FUN_SPELL_TARGET_ITEM)(
        0, 0, static_cast<uint32_t>(guid), static_cast<uint32_t>(guid >> 32));
}

int __fastcall Script_SpellCanTargetItem(void *L) {
    Game::Lua::PushBool(L, WantsItem());
    return 1;
}

int __fastcall Script_SpellTargetItem(void *L) {
    if (!WantsItem())
        return 0;
    if (!Game::Lua::IsNumber(L, 1) && !Game::Lua::IsString(L, 1)) {
        Game::Lua::Error(L, "Usage: SpellTargetItem(itemID|\"name\"|\"itemlink\")");
        return 0;
    }
    const uint8_t *item = Item::Location::FindForArg(Item::Arg::Resolve(L, 1), 0);
    if (item != nullptr)
        TargetItem(item);
    return 0;
}

// --- Documentation ----------------------------------------------------------

const Game::Doc::Field kCanTargetRets[] = {
    Game::Doc::Req("canTarget", "bool",
                   "True when the spell waiting for a target can be cast on an item."),
};
const Game::Doc::Function kSpellCanTargetItem{
    "Returns whether the spell waiting for a target can be cast on an item.",
    {}, kCanTargetRets, "SpellGlobals"};

const Game::Doc::Field kTargetArgs[] = {
    Game::Doc::Req("item", "ItemInfo",
                   "An item ID, item name, or item link of an item you carry; the first match is used."),
};
const Game::Doc::Function kSpellTargetItem{
    "Casts the spell waiting for a target on an item you carry.",
    kTargetArgs, {}, "SpellGlobals"};

} // namespace

static void RegisterLuaFunctions() {
    Game::Lua::RegisterGlobalFunction("SpellCanTargetItem", &Script_SpellCanTargetItem,
                                      &kSpellCanTargetItem);
    Game::Lua::RegisterGlobalFunction("SpellTargetItem", &Script_SpellTargetItem,
                                      &kSpellTargetItem);
}

static const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace Spell::TargetItem
