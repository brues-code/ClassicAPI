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
//
// The enchant item context: `C_Spell.TargetSpellIsEnchanting`,
// `C_Spell.GetTargetSpellID`, `C_Item.DoesItemMatchTargetEnchantingSpell` and
// the events ENCHANT_SPELL_SELECTED / UPDATE_SPELL_TARGET_ITEM_CONTEXT, which
// `_forever_`'s ItemButtonUtil uses to dim the slots an oil or enchant cannot
// take. 3.80.2 compiles all of it out (its TargetSpellIsEnchanting,
// 0x140dcafc0, always pushes false; nothing loads the three event slots), so
// the contract is `_forever_`'s and the match is 1.12's own: the enchant leg
// of the item click validator `FUN_SPELL_TARGET_ITEM` (0x495D60), which this
// file cannot call because it binds or reports as it checks. The item-level
// test after it is `_forever_`'s; 1.12 leaves that one to the server. As in
// `_forever_` (0x141170800), a location that holds no item is an argument
// error, raised before the waiting spell is looked at, and the match does not
// ask that the spell enchant. See docs/notes/item-context-3802.md.

#include "Game.h"
#include "Offsets.h"
#include "event/Custom.h"
#include "item/Arg.h"
#include "item/ID.h"
#include "item/Location.h"
#include "item/Record.h"
#include "object/Resolve.h"
#include "spell/Lookup.h"
#include "spell/Placement.h"
#include "tick/FrameTick.h"

#include <cstdint>

namespace Spell::TargetItem {

namespace {

bool WantsItem() {
    using Fn = bool(__cdecl *)();
    return reinterpret_cast<Fn>(Offsets::FUN_SPELL_TARGET_WANTS_ITEM)();
}

// The spell waiting for a target, 0 when none is.
int TargetSpellID() {
    return Spell::Placement::IsActive() ? Game::Read<int>(Offsets::VAR_PENDING_CAST_SPELL) : 0;
}

// The validator runs its enchant checks for an ENCHANT_ITEM (53) or
// ENCHANT_ITEM_TEMPORARY (54) effect, and only once the spell wants an item.
// Returns the record of that spell, or nullptr.
const uint8_t *EnchantingRecord() {
    if (!WantsItem())
        return nullptr;
    const uint8_t *rec = Spell::Lookup::RecordForID(TargetSpellID());
    if (rec == nullptr)
        return nullptr;
    if (!Spell::Lookup::HasEffect(rec, Offsets::SPELL_EFFECT_ENCHANT_ITEM) &&
        !Spell::Lookup::HasEffect(rec, Offsets::SPELL_EFFECT_ENCHANT_ITEM_TEMPORARY))
        return nullptr;
    return rec;
}

// The validator's enchant checks, as `0x495DF7`..`0x495E6E` make them: a
// charter is refused; a subclass mask needs the item's class to equal the
// spell's and its subclass bit in the mask; an inventory-type mask needs the
// item's type bit. The engine reads the item through GetItemClass /
// GetItemSubClass / GetItemInventoryType (0x5D9F30 / 0x5D9F90 / 0x5D9FF0) and
// the flags thunk 0x5DA2A0, each a passive lookup of the item's cached record
// that answers 0 when the record is missing; PeekRecord is that lookup. These
// checks do not depend on which effect triggered them, so one pass covers a
// spell with two enchant effects.
//
// A spell with no item requirement matches nothing: 1.60.1's match answers
// false for a spell without a row in its equipped-items table, and 1.12 keeps
// that row in the spell record, EquippedItemClass -1 when there is none. The
// shaman weapon spells have -1 too, but never wait for a click: with Attributes
// 0x200 the arm (0x6E5250) takes the main-hand item or the cast is refused.
//
// The last check is not the validator's: 1.12 sends the cast and the server
// refuses an item below the enchant's level, where 1.60.1's match function
// (0x141EFDC20, through Spell_C_EnchantItemValidator 0x141EF2FE0) answers
// false. The level is the spell's BaseLevel, for a permanent enchant only: on
// a temporary one (poisons, Windfury Weapon) it is the caster's level.
bool ItemMatches(const uint8_t *spellRec, const uint8_t *item) {
    const int cls = Game::Read<int>(spellRec, Offsets::OFF_SPELL_RECORD_EQUIPPED_ITEM_CLASS);
    if (cls < 0)
        return false;
    const uint8_t *itemRec = Item::PeekRecord(static_cast<uint32_t>(Item::ID::FromCGItem(item)));
    auto field = [itemRec](int off) {
        return itemRec != nullptr ? Game::Read<uint32_t>(itemRec, off) : 0u;
    };
    if ((field(Offsets::OFF_ITEMSTATS_FLAGS) & Offsets::ITEM_FLAG_CHARTER) != 0)
        return false;
    const uint32_t subMask =
        Game::Read<uint32_t>(spellRec, Offsets::OFF_SPELL_RECORD_EQUIPPED_ITEM_SUBCLASS_MASK);
    if (subMask != 0) {
        if (field(Offsets::OFF_ITEMSTATS_CLASS) != static_cast<uint32_t>(cls))
            return false;
        if ((subMask & (1u << (field(Offsets::OFF_ITEMSTATS_SUBCLASS) & 0x1F))) == 0)
            return false;
    }
    const uint32_t invMask =
        Game::Read<uint32_t>(spellRec, Offsets::OFF_SPELL_RECORD_EQUIPPED_ITEM_INV_TYPE_MASK);
    if (invMask != 0 &&
        (invMask & (1u << (field(Offsets::OFF_ITEMSTATS_INVENTORY_TYPE) & 0x1F))) == 0)
        return false;
    return !Spell::Lookup::HasEffect(spellRec, Offsets::SPELL_EFFECT_ENCHANT_ITEM) ||
           field(Offsets::OFF_ITEMSTATS_ITEM_LEVEL) >=
               Game::Read<uint32_t>(spellRec, Offsets::OFF_SPELL_RECORD_BASE_LEVEL);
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

int __fastcall Script_TargetSpellIsEnchanting(void *L) {
    Game::Lua::PushBool(L, EnchantingRecord() != nullptr);
    return 1;
}

int __fastcall Script_GetTargetSpellID(void *L) {
    Game::Lua::PushNumber(L, TargetSpellID());
    return 1;
}

int __fastcall Script_DoesItemMatchTargetEnchantingSpell(void *L) {
    const uint8_t *item = Item::Location::Resolve(L, 1);
    if (item == nullptr) {
        Game::Lua::ArgError(L, 1,
                            "Usage: local matchesTargetEnchantingSpell = "
                            "C_Item.DoesItemMatchTargetEnchantingSpell(itemLoc)");
        return 0;
    }
    const uint8_t *spellRec = Spell::Lookup::RecordForID(TargetSpellID());
    Game::Lua::PushBool(L, spellRec != nullptr && ItemMatches(spellRec, item));
    return 1;
}

// --- Events -----------------------------------------------------------------
//
// 1.12 has no event for a spell that starts or stops waiting for an item. The
// nearest is CURRENT_SPELL_CAST_CHANGED (0x4B3250), which the arm (0x6E5250),
// the cancel (0x6E4940) and the binders (0x6E5B40 when nothing is left to
// bind, 0x6E6900 for the trade slot) all fire. But every cast fires it, and
// the arm does so before it tries a target of its own: a shaman weapon spell
// has the word set there and has taken the main-hand item when the arm
// returns. So the word is read once a frame, as PollReticle reads it, after
// the strata walk, and a spell that never waited is not seen.
// UPDATE_SPELL_TARGET_ITEM_CONTEXT fires whenever the spell waiting for an
// item changes, including to none; ENCHANT_SPELL_SELECTED follows when the new
// one is an enchant.

const Game::Doc::Event kSelectedDoc{"Spell",
    "Fires when you use an enchant, oil or stone and it waits for you to choose the item.", {}};
const Game::Doc::Event kContextDoc{"Spell",
    "Fires when the spell waiting for an item target changes, starts or ends. Check which items it can take again.",
    {}};
const Event::Custom::AutoReserve kSelected{"ENCHANT_SPELL_SELECTED", &kSelectedDoc};
const Event::Custom::AutoReserve kContext{"UPDATE_SPELL_TARGET_ITEM_CONTEXT", &kContextDoc};

int s_itemSpell = 0; // the spell last seen waiting for an item, 0 = none

void PollItemTarget() {
    // While the word is set the pending spell can read 0 for a frame
    // (PollReticle's note); that frame is not a change.
    int spellID = 0;
    if (WantsItem()) {
        spellID = TargetSpellID();
        if (spellID == 0)
            return;
    }
    if (spellID == s_itemSpell)
        return;
    s_itemSpell = spellID;
    Event::Custom::Fire(kContext.Slot(), "");
    if (EnchantingRecord() != nullptr)
        Event::Custom::Fire(kSelected.Slot(), "");
}

const Tick::FrameTick::AutoSubscribe _tick{&PollItemTarget};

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

const Game::Doc::Field kIsEnchantingRets[] = {
    Game::Doc::Req("isEnchanting", "bool",
                   "True while an enchant, oil or stone waits for you to choose an item."),
};
const Game::Doc::Function kTargetSpellIsEnchanting{
    "Returns whether the spell waiting for a target puts an enchantment on an item.",
    {}, kIsEnchantingRets};

const Game::Doc::Field kTargetSpellIDRets[] = {
    Game::Doc::Req("spellID", "number", "0 when no spell waits for a target."),
};
const Game::Doc::Function kGetTargetSpellID{
    "Returns the spell that waits for you to choose a target.", {}, kTargetSpellIDRets};

const Game::Doc::Field kMatchArgs[] = {
    Game::Doc::Req("itemLoc", "ItemLocation",
                   "An item location or an item GUID. It is an error when it holds no item."),
};
const Game::Doc::Field kMatchRets[] = {
    Game::Doc::Req("matchesTargetEnchantingSpell", "bool",
                   "False when no spell waits for a target, or the one that waits needs no item type."),
};
const Game::Doc::Function kDoesItemMatchTargetEnchantingSpell{
    "Returns whether this item is the type that the enchant, oil or stone waiting for an item needs.",
    kMatchArgs, kMatchRets};

} // namespace

static void RegisterLuaFunctions() {
    Game::Lua::RegisterGlobalFunction("SpellCanTargetItem", &Script_SpellCanTargetItem,
                                      &kSpellCanTargetItem);
    Game::Lua::RegisterGlobalFunction("SpellTargetItem", &Script_SpellTargetItem,
                                      &kSpellTargetItem);
    Game::Lua::RegisterTableFunction("C_Spell", "TargetSpellIsEnchanting",
                                     &Script_TargetSpellIsEnchanting, &kTargetSpellIsEnchanting);
    Game::Lua::RegisterTableFunction("C_Spell", "GetTargetSpellID", &Script_GetTargetSpellID,
                                     &kGetTargetSpellID);
    Game::Lua::RegisterTableFunction("C_Item", "DoesItemMatchTargetEnchantingSpell",
                                     &Script_DoesItemMatchTargetEnchantingSpell,
                                     &kDoesItemMatchTargetEnchantingSpell);
}

static const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace Spell::TargetItem
