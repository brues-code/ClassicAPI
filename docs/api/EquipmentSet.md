# EquipmentSet

`C_EquipmentSet.*` — named sets of gear you can save and equip again
with one call.

Sets belong to one character. Each character keeps its own sets in a file
on disk, so a set does not follow you to another character, and a copy of
your `WTF` folder carries its sets with it.

## Overview & file format

Sets are stored in
`WTF\Account\<account>\<realm>\<character>\ClassicAPI_EquipmentSets.txt`
in a line-oriented, human-readable format:

```
# ClassicAPI Equipment Sets v1
set 1
  name=Tanking
  icon=INV_Shield_06
  slot 1 guid=0x0000000040000123
  slot 2 ignored
  slot 5 guid=0x0000000040000789
set 2
  name=Healing
  icon=Spell_Holy_HolyBolt
  ...
```

Identity is by **item GUID**, saved at `CreateEquipmentSet` /
`SaveEquipmentSet` time. A set remembers the exact items you wore, not
the kind of item. `UseEquipmentSet` finds those items in your bags and
moves each one that is not already in its slot.

Items in the bank count only while the bank window is open. Then
`UseEquipmentSet` can equip them directly from the bank. When the bank
is closed, a set item in the bank counts as missing.

We accept icon path strings (e.g. `"INV_Shield_06"`), since there is no
fileDataID system here. Missing or unknown icons fall back to a default.

No cap on the number of sets per character. The full list re-
serializes on every mutation; a corrupted file is harmless (parse
errors leave the in-memory list empty and the next save rewrites the
file from scratch).

> Note: this is a **fresh client-side namespace**. It mirrors the
> `C_EquipmentSet.*` shape where it can, but anything that requires
> server-side state (cross-character sharing, the "Equipment Manager"
> specialization tab) isn't supported.

## `C_EquipmentSet.CanUseEquipmentSets()`

Returns `false` while a swap from `UseEquipmentSet` is in progress, and
`true` at all other times.

## `C_EquipmentSet.GetNumEquipmentSets()`

Returns the count of sets stored for the current character. Loads
the file on first call after login.

## `C_EquipmentSet.GetEquipmentSetIDs()`

Returns a numeric-keyed table of every setID in storage order
(insertion-order; not alphabetical). Empty table when nothing's
saved.

## `C_EquipmentSet.GetEquipmentSetID(name)`

Returns the numeric setID for a set with the given name, or `nil` if
no set by that name exists. Names are exact (case-sensitive, no
trimming).

## `C_EquipmentSet.GetEquipmentSetInfo(setID)`

Returns nine values:

```
name, icon, setID, isEquipped,
numItems, numEquipped, numInInventory, numMissing, numIgnored
```

Each slot of the set that holds an item counts one time:

- `numEquipped` — you wear the item, in any equipment slot.
- `numInInventory` — the item is in your bags, or in the bank while the
  bank window is open.
- `numMissing` — the item is in none of these places.
- `numIgnored` — the slot is ignored.

`numItems` is `numEquipped + numInInventory + numMissing`. Slots that
the set saved as empty are not counted.

`isEquipped` is `true` only when every slot that is not ignored holds
exactly what the set saved. A slot that the set saved as empty must be
empty. A missing item makes `isEquipped` `false`.

Returns nothing for an unknown setID.

## `C_EquipmentSet.GetIgnoredSlots(setID)`

Returns a numeric-keyed table of slot indices (1..19) that the set
has flagged ignored. Empty table when no slots are ignored. Ignored
slots are recorded **per-set at save time**, by reading the global
`IgnoreSlotForSave` state — not retroactively editable on a saved set.

## `C_EquipmentSet.GetItemIDs(setID)`

Returns a table `{ [slot] = value }` with an entry for each of the 19
slots:

- `0` — the set saved the slot as empty.
- `1` — the slot is ignored.
- the itemID — for an item slot. The set saves the itemID with the item,
  so you get it also when the item is gone.
- `-1` — the itemID is not known. This occurs only for sets that were
  saved before ClassicAPI saved itemIDs.

## `C_EquipmentSet.GetItemLocations(setID)`

Returns a table `{ [slot] = locationCode }` with an entry for each of
the 19 slots. Location codes use
the same bit-packed encoding Blizzard's FrameXML
`EquipmentManager_UnpackLocation` decodes (constants in
`Blizzard_FrameXMLBase/Classic/Constants.lua`):

| Bit/field | Meaning |
|-----------|---------|
| `0x00100000` (PLAYER) | Item is in a player slot (equipped or in a player bag) |
| `0x00200000` (BAGS)   | Item is inside a bag (player or bank) |
| `0x00400000` (BANK)   | Item is in the bank (main or bank bag) |
| bits 0..7             | Slot. Inside a bag, the 1-based slot in that bag. Otherwise, the inventory slot ID |
| bits 8..15            | Bag index — present only when BAGS bit is set |

PLAYER and BANK are **mutually exclusive** in the encoding (the
unpack uses `if player elseif bank`). Bank bags subtract 4 from the
bagID before storing so the field fits cleanly. Unpack reverses this
to give back bag IDs 5..10. Composition:

| Location | Bits | Example |
|----------|------|---------|
| Equipped (paperdoll slot 1..19) | `PLAYER | slot` | `0x100007` = legs (slot 7) |
| Backpack / player bag 1..4 | `PLAYER | BAGS | (bag<<8) | slot` | `0x300205` = bag 2 slot 5 |
| Main bank slot 1..24 | `BANK | invSlot` | `0x40002A` = bank slot 3 (inventory slot 42) |
| Bank bag 5..10 | `BANK | BAGS | ((bag-4)<<8) | slot` | `0x600101` = bank bag 5 slot 1 |

A main-bank code holds the inventory slot ID, not the bank slot
number. This is the value that `BankButtonIDToInvSlotID(bankSlot)`
returns: bank slot N is inventory slot 39 + N. A location without the
BAGS bit therefore goes straight to `GetInventoryItemLink("player", slot)`,
the same way the Blizzard helper `EquipmentManager_GetItemInfoByLocation`
reads it.

Special values returned in the table entry:
- `0` — the set saved the slot as empty
- `1` — slot is ignored (`GetIgnoredSlots` lists these)
- `-1` — item is missing (was in the set, can't find now)

Bank locations are returned only while the bank window is open. When
the bank is closed, an item in the bank is `-1`.

The packed codes pass cleanly through Blizzard's
`EquipmentManager_UnpackLocation` if you want to use the
shared-FrameXML helpers in your addon UI.

## `C_EquipmentSet.CreateEquipmentSet(name [, icon])`

Snapshots the player's currently-equipped items into a new set and
returns its setID. Honors `IgnoreSlotForSave` — slots flagged ignored
at call time get the ignored marker instead of the equipped item's
GUID.

Returns the new setID on success. Returns nothing if the name is
empty or already in use.

The name must be valid UTF-8, have no line break, and be shorter than 32
characters. If not, the call raises the error `Invalid string for
setName`. The `|` character is removed from the name.

`icon` defaults to `"INV_Misc_QuestionMark"` if omitted.

## `C_EquipmentSet.SaveEquipmentSet(setID [, icon])`

Overwrites an existing set's contents with the player's currently-
equipped items. Same ignored-slot handling as `CreateEquipmentSet`.
If `icon` is provided it replaces the set's previous icon; otherwise
the icon is left unchanged.

## `C_EquipmentSet.ModifyEquipmentSet(setID, newName [, newIcon])`

Gives a set a new name and a new icon. `newIcon` is a texture name, as in
`CreateEquipmentSet`. Without it, the set keeps its icon. To change only the
icon, pass the name that the set has.

When a different set has the name, or no set has the ID, the function changes
nothing, and the icon stays the same too. The new name follows the same rules
as in `CreateEquipmentSet`. An empty name raises an error.

## `C_EquipmentSet.DeleteEquipmentSet(setID)`

Removes the set. SetIDs are not reused — the next `Create` call
allocates one higher than any seen.

## `C_EquipmentSet.IgnoreSlotForSave(slot)` / `UnignoreSlotForSave` / `IsSlotIgnoredForSave` / `ClearIgnoredSlotsForSave`

Global "skip this slot the next time `CreateEquipmentSet` or
`SaveEquipmentSet` runs" state, indexed by 1-based slot (1..19).
Persists for the rest of the session; not written to the WTF file.
Use it when building a set that should leave (say) the tabard slot
free — set the ignore flag, then call `CreateEquipmentSet`, then
optionally `ClearIgnoredSlotsForSave()` afterward.

## `C_EquipmentSet.EquipmentSetContainsLockedItems(setID)`

Returns `true` if any item in the set is currently flagged "locked"
by the engine — a pending pickup or use is in flight that
`UseEquipmentSet` would race with. The function examines each set item
that it can find.

## `C_EquipmentSet.UseEquipmentSet(setID)`

Equips the set. Each item that is not in its slot moves with one
server-side swap. Slots that the set saved as empty are emptied into
free bag slots. The cursor is not used.

Returns `true` when the swap starts. Returns `false` when the setID is
unknown, or when the swap cannot start. The result of the swap comes
later, in `EQUIPMENT_SWAP_FINISHED`.

The swap does not start when another swap from `UseEquipmentSet` is in
progress, or when the cursor holds an item. Then the error frame shows
`ERR_CLIENT_LOCKED_OUT` ("You can't do that right now.").

Rules for each slot:

- **In combat**, only the main hand, off hand, and ranged slots change.
  If a different slot had to change, the error frame shows
  `ERR_EQUIPMENT_MANAGER_COMBAT_SWAP_S` one time.
- **A missing item** is skipped. The error frame shows
  `ERR_EQUIPMENT_MANAGER_MISSING_ITEM_S` one time.
- **Items in the bank** are equipped only while the bank window is open.
- **No free bag slot** for an item that the set takes off: that slot
  keeps its item. When the swap ends, `EQUIPMENT_SWAP_FINISHED` reports
  a failure, and the error frame shows `ERR_EQUIPMENT_MANAGER_BAGS_FULL`.

> **`CURSOR_UPDATE` fires one time for each item that moves.** The
> game's swap does a cursor cleanup after each move, also when the
> cursor did not change. Addons that react to `CURSOR_UPDATE` should
> check `CursorHasItem()` before they do work.

## `C_EquipmentSet.PickupEquipmentSet(setID)`

Puts the set on the cursor. Drop it on an action button to make an
equipment-set button. An unknown `setID` does nothing.

An equipment-set button shows the icon and the name of the set. When
the player uses the button, `WEAR_EQUIPMENT_SET` fires, and the
built-in handler equips the set. The button is grayed out while a swap
is in progress, while an item of the set is locked, and while an item
that the set would replace is locked. Its tooltip is the `GameTooltip:SetEquipmentSet`
tooltip.

The button works like other action buttons. Drag it off to put the set
on the cursor again. Drop another action on it, and the set goes to the
cursor.

The game saves the button for each character. It comes back after the
next login. If another client changes that action slot, the change of
the other client is kept.

Changes to the set go to its buttons:

- `ModifyEquipmentSet` and `SaveEquipmentSet` update the name and the
  icon.
- `DeleteEquipmentSet` removes all buttons of the set.

For an equipment-set button, `GetActionInfo(slot)` returns
`"equipmentset", setName`, and `GetActionText(slot)` returns the set
name. While the set is on the cursor, `GetCursorInfo()` returns
`"equipmentset", setName`, and `CURSOR_CHANGED` reports
`Enum.UICursorType.EquipmentSet`.
