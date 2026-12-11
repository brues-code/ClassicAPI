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

#pragma once

#include <cstdint>

namespace Item::Location {

// Resolves an item-location arg at Lua stack index `locIdx` to a `CGItem *`
// pointer (returned as a raw byte pointer for use with `OFF_*` offsets).
//
// Accepts:
//   - location tables: `{ equipmentSlotIndex = N }` or
//     `{ bagID = B, slotIndex = S }` — same shapes the modern
//     `ItemLocation` mixin uses.
//   - GUID strings: `"0xHHHHHHHHLLLLLLLL"` — the form
//     `C_Item.GetItemGUID` returns, found with `FindByGUID` wherever
//     the player holds the item: equipped, bags, keyring, buyback, and
//     the bank while a banker is open.
//
// Returns `nullptr` when the value isn't a valid location arg, the
// table doesn't carry recognizable fields, the GUID is malformed, or
// the resolved slot is empty / the GUID isn't resident. Does NOT
// raise a Lua error — callers should validate the argument type
// beforehand with `IsLocationArg` if they want a typed error.
const uint8_t *Resolve(void *L, int locIdx);

// Type-check helper: returns true if the value at `idx` could be a
// valid location arg (a table or a string). Used by every C_Item.*
// function that takes a location, to validate before calling
// `Resolve`. Does not dereference the value.
bool IsLocationArg(void *L, int idx);

// Resolves a `(bagID, slotIndex)` pair directly to a `CGItem *`. Used by
// the positional-arg C_Container.* APIs that don't go through the
// ItemLocation table shape, and by every Lua-free bag walk. Null for an empty
// slot or a slot `ResolveBagSlotDetail` does not resolve. No Lua stack.
const uint8_t *ResolveBag(int bagID, int slotIndex);

// Resolves the `(bagID, slotIndex)` a script was called with — Lua stack[1]
// and stack[2], read the way the engine's own container scripts read them —
// to a `CGItem *`. Unlike `ResolveBag` it leaves the stack untouched, so the
// script's later arguments are still there. Null for an empty slot or bad
// coordinates. Callers validate both arguments as numbers first.
const uint8_t *ResolveBagArgs(void *L);

// Resolves a 1-based character-pane equipment slot directly to a
// `CGItem *`. Used by the positional-arg `GetInventoryItemDurability`
// (and any future per-slot getter) that doesn't take an ItemLocation
// table. Player-only — walks the local player's private inventory
// manager, same path the `{equipmentSlotIndex=N}` table form uses.
// Returns nullptr for out-of-range slots or empty equipment.
const uint8_t *ResolveEquipmentSlot(int slot1Based);

// Returns the number of slots in player bag `bagID` (0..4) without
// going through `Script_GetContainerNumSlots` — bag 0 is the fixed
// 16-slot backpack, bags 1..4 read `m_containerSlots` off the
// equipped bag's cached `ItemStats_C` record. Returns 0 for empty
// bag slots and out-of-range `bagID`. No Lua stack interaction —
// safe to call outside a callback. Equipped-bag ItemStats are
// guaranteed cached by the engine's bag-sync flow at login.
int GetBagSlotCount(int bagID);

// Given a `CGContainer*` (an equipped bag or bank bag, resolved by GUID via
// `FUN_OBJECT_RESOLVE_BY_GUID` with `TYPEMASK_CONTAINER`), returns its own
// inventory-manager object via the container's vtable method at
// `+OFF_CONTAINER_GET_INVENTORY`. The returned object has the same layout as
// the player inventory manager: slot count at `+0x00`, flat GUID array at
// `+OFF_INVMGR_GUID_ARRAY`. Null-safe (null container → null). Pure C — no
// Lua stack, safe from any context. Consolidates the vtable dispatch that was
// hand-rolled across the bag/bank walks in `item/Count`, `item/AverageLevel`,
// `equipmentset/Locations`, and `item/NewItems`.
void *ContainerInventory(const uint8_t *container);

// Returns the bag in container `bagID` — an equipped bag (1..4) or a bank
// bag (5..10) — as its CGContainer, which is also its CGItem. The GUID comes
// from `FUN_GET_EQUIPPED_BAG_GUID`, which itself answers 0 for a bank bag
// while no bank window is open, so bank bags resolve only at a banker, the
// way the engine's bag map resolves them. Null for any other `bagID` or an empty
// bag slot. Pure C — no Lua stack.
const uint8_t *BagContainer(int bagID);

// `ContainerInventory(BagContainer(bagID))`: the inventory object of the bag
// in container `bagID` (1..10, bank bags only at a banker). The result has
// the player-invMgr shape (slot count at `+0x00`, GUID array at
// `+OFF_INVMGR_GUID_ARRAY`) and is what `GetItemBySlot` indexes with a
// 0-based slot. Null when `BagContainer` is. Pure C — no Lua stack. (The
// backpack, `bagID` 0, has no container object; index it directly off the
// player inventory manager at `INVMGR_BACKPACK_FIRST_SLOT + slot - 1`.)
void *BagInventory(int bagID);

// Where a found item sits. Bank covers the main bank, the bank bags and
// the bank bag slots; equipped covers the equipped bags too.
enum Place { PLACE_EQUIPPED, PLACE_BAGS, PLACE_BANK, PLACE_KEYRING, PLACE_BUYBACK };

// An item and its location. `equipmentSlotIndex != 0` is an inventory
// slot (`linear + 1`: 1..19 gear, 20..23 equipped bags, 64..69 bank
// bags); otherwise it's `bagID`/`slotIndex` (0..4, -1 and 5..10, -2).
// A buyback item has neither. `item` always points to the found CGItem
// when the finder returns true.
struct ByGUIDResult {
    int equipmentSlotIndex;
    int bagID;
    int slotIndex;
    const uint8_t *item;
    Place place;
};

// True while the bank window is open: the engine's banker GUID at
// `VAR_BANK_GATE_GUID` is set — 4.3.4's `CGBankInfo::m_banker`, the gate
// `GetItemBySlot` applies to slots 39..68. The server moves nothing out
// of the bank without a banker.
bool BankerOpen();

// The ONE GUID → item search. Finds the item with `guid` in the player's
// own inventory list (equipment, equipped bags, backpack, buyback,
// keyring, and — when `includeBank` — main bank and bank bag slots) or
// in the contents of an equipped bag or (when `includeBank`) a bank bag.
// Reads the GUID arrays directly, as `FUN_INVMGR_WALK` does, so the bank
// is readable with the window closed. Only an item the player still
// holds is found: a deleted, mailed or traded-away item can linger in the
// object manager, and `ResolveByGUID` alone would still return it. No Lua
// stack.
bool FindByGUID(uint64_t guid, bool includeBank, ByGUIDResult *out);

// `FindByGUID` for a location: the bank only while `BankerOpen` (the
// slots a bank location reads are gated on it), and false for a buyback
// item, which no location names. Clears `*out` on a miss.
bool FindLocationByGUID(uint64_t guid, ByGUIDResult *out);

// Pushes the ItemLocationMixin table for a found location: `bagID` and
// `slotIndex`, or `equipmentSlotIndex` (3.80.2's itemLocation return,
// 0x140B3C770 / 0x140A61FA0; lua/MixinTable.h).
void PushLocation(void *L, const ByGUIDResult &found);

// Same equipment-first, bag-second walk as `FindByGUID`, but matches
// on itemID instead. Returns the FIRST instance found — equipment
// slots are checked before bags, so an equipped enchanted copy is
// preferred over an unenchanted duplicate in the backpack. Used
// when we only have the itemID for a slot (e.g. cursor-held items
// picked up from the action bar, which the engine stores as a
// bare itemID with no GUID) and want to recover the live CGItem
// for link-decoration purposes. No Lua stack.
bool FindByItemID(int itemID, ByGUIDResult *out);

// A bag slot as the engine addresses it, for callers that drive the engine's
// cursor and swap primitives, which need the container and the linear slot,
// not only the CGItem.
struct BagSlotDetail {
    const uint8_t *container; // the inventory list: the player's (backpack, bank, keyring), else the bag's
    uint64_t containerGuid;   // the list's owner, the container GUID the engine's pickup and swap send
    int linearSlot;           // the slot's 0-based index in that list
    bool isBank;              // a bank position: bagID -1 or 5..10
    const uint8_t *item;      // CGItem at the slot, or null if the slot is empty
};

// Resolves `(bagID, slotIndex)` the way the engine's own map does
// (`FUN_PACK_BAG_SLOT` 0x004F9820, which every container Script_ function
// calls), without its Lua stack. Backpack, main bank and keyring are ranges of
// the player's list (linear bases 23, 39 and 81); bags and bank bags 1..10
// each have their own list, reached through `BagContainer`. Like the engine,
// it bounds the slot only by the list's own count, so a backpack slot past 16
// reaches the bank range. False for a slot outside the list or a bag that is
// not there; a resolved but empty slot returns true with `out->item` null.
// `GetItemBySlot` returns null for a bank slot while no banker is open. No Lua
// stack.
bool ResolveBagSlotDetail(int bagID, int slotIndex, BagSlotDetail *out);

// The CGItem in 0-based `linearSlot` of the inventory list `inventory`, or
// null (`FUN_ITEMMGR_GET_ITEM_BY_SLOT`; slots 39..68 of the player's list
// only while a banker is open).
const uint8_t *SlotItem(const void *inventory, int linearSlot);

} // namespace Item::Location

// Forward-declare for `FindByArgInBags` below.
namespace Item::Arg { struct Resolved; }

namespace Item::Location {

// The single item name/id match predicate: true if `cgItem` satisfies
// the resolved arg. `arg.itemID > 0` ⇒ exact itemID compare; otherwise
// `arg.name` is matched case-insensitively against the item's *decorated*
// display name (random suffix included — via `Item::Link::NameFromCGItem`,
// which falls back to the base name for unsuffixed items). Matches modern
// `IsEquippedItem` / by-name semantics: "Foo of the Owl" matches, the base
// "Foo" does not. Null / uncached / unnameable items → false. Shared by
// `FindByArgInBags` and `C_Item.IsEquippedItem` so the match logic lives
// in exactly one place.
bool MatchesArg(const uint8_t *cgItem, const Item::Arg::Resolved &arg);

// The itemID of the first carried item whose decorated name is `name`
// (`MatchesArg`), or 0. 3.3.5's `GetItemIDByName` reads `s_itemByName`, a map
// filled with each item object's name as it is created; 1.12 has no such map,
// so this walks the engine's own inventory search (FUN_INVMGR_WALK) with
// `flags` (0 = equipment, bags, keyring; `INVMGR_SEARCH_BANK` adds the bank).
// No Lua stack — safe from any context.
int IDForName(const char *name, uint32_t flags);

// The player's inventory search (FUN_INVMGR_WALK): the first item `cb`
// answers nonzero for, in the slots `flags` selects (see `IDForName`;
// `INVMGR_SEARCH_EQUIPMENT` alone is the equipped gear), or nullptr. Like
// every engine search it skips broken items. No Lua stack.
using WalkCallback = int(__fastcall *)(const uint8_t *item, void *ctx);
const uint8_t *Walk(WalkCallback cb, void *ctx, uint32_t flags);

// The first carried item `arg` names (`MatchesArg`: the itemID, else the
// decorated name), searched by `Walk` with `flags`, or nullptr. 3.3.5's
// `CGBag_C::FindItemOfType` / `FindItemByName` with `BAG_SEARCH_NONE` when
// `flags` is 0. No Lua stack.
const uint8_t *FindForArg(const Item::Arg::Resolved &arg, uint32_t flags);

// The item argument every item function with an `ItemInfo` parameter reads:
// 3.80.2's shared ItemInfo reader (0x140B0BDE0) and 3.3.5 / 4.3.4's
// `GetItemIDByName`. The itemID of a number, of the item an item GUID string
// names, of an `item:` string or a link (`Item::Arg::Resolve`), else of the
// carried item with that name (`IDForName` with `flags`). 3.80.2 looks a name
// up among every item the client knows; 1.12 has no such table, so a name
// resolves only for an item the player carries. 0 when nothing resolves.
int IDForArg(void *L, int idx, uint32_t flags);

// Walks the player's bags (0..4 only — no equipment) looking for the
// first item matching `arg` (via `MatchesArg`). On hit, populates
// `out->bagID` / `out->slotIndex` / `out->item` and sets
// `equipmentSlotIndex = 0`. No Lua stack.
//
// Used by the by-name action APIs (`C_Item.EquipItemByName`,
// `C_Item.UseItemByName`, `C_Item.UseAtCursor`) — none of them want
// equipment in the candidate pool (the engine doesn't equip-from-
// equipped or use-from-equipped; the item has to be in bags first).
bool FindByArgInBags(const Item::Arg::Resolved &arg, ByGUIDResult *out);

// Like `FindByArgInBags` but searches **equipment (1..19) first, then
// bags** — for callers that act on an item wherever it's carried (e.g.
// `C_Item.PickupItem`). On hit `out->equipmentSlotIndex` is non-zero for
// an equipped match, else `out->bagID`/`out->slotIndex` for a bag match.
// `FindByItemID` is the itemID-only specialization of this. No Lua stack.
bool FindByArg(const Item::Arg::Resolved &arg, ByGUIDResult *out);

// Resolves the item argument of the "use this item" APIs, which take
// EITHER an item location or an item reference:
//   - a location — `{equipmentSlotIndex=N}` / `{bagID=B, slotIndex=S}`, or
//     an item GUID string — names ONE exact item, so it is tried first and
//     resolved through `Resolve`;
//   - a reference — itemID, `item:N`, an item link, or the name of an item
//     the player carries — is searched for with `FindByArgInBags`, which
//     takes the first match.
// The distinction matters wherever two stacks of the same item are held: a
// location says which one, a reference does not.
//
// Returns nullptr when the argument is neither form, or names nothing the
// player has.
const uint8_t *ResolveItemArgOrLocation(void *L, int idx);

// Same resolution, for callers that need WHERE the item is and not only
// which one — the equip paths encode the source slot in their packet. Fills
// `*out` the way `FindByArg` does: `equipmentSlotIndex` non-zero for an
// equipped item, else `bagID` / `slotIndex`. A reference is searched for in
// the bags only, so it never resolves to an equipped item; a location can
// name either.
bool FindItemArgOrLocation(void *L, int idx, ByGUIDResult *out);

// The string half of `FindItemArgOrLocation`, for callers holding the
// argument as a C string (a frame attribute): an item GUID string is a
// location, anything else a reference searched for in the bags. No Lua stack.
bool FindItemStringArg(const char *s, ByGUIDResult *out);

// Parses the `"0xHHHHHHHHLLLLLLLL"` GUID string format
// `C_Item.GetItemGUID` returns. Strict: requires exactly `0x` prefix
// + 16 case-insensitive hex digits. Returns false (and leaves `*out`
// untouched) on malformed input.
bool ParseGUIDString(const char *s, uint64_t *out);

// Looks up a CGItem by GUID via the engine's
// `FUN_OBJECT_RESOLVE_BY_GUID`. Returns nullptr if the GUID isn't
// known to the client (item not loaded, sentinel zero/-1, etc.).
// Side-effect free — doesn't touch the Lua stack, safe outside a
// Lua callback. Same path the equipment-set walks and the merchant
// buyback chain go through.
const uint8_t *ResolveByGUID(uint64_t guid);

} // namespace Item::Location
