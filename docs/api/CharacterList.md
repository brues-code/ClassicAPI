# CharacterList

## `SaveCharacterOrder(translationTable)` — GlueXML only

Saves the order of the character list on the character-select screen. The
order is kept for each realm on the account. From the next time the
character list arrives, the client gives the characters in this order:
`GetCharacterInfo(1)` is the first character in the saved order, and
`SelectCharacter` and `DeleteCharacter` use the same indices.

> **Only callable from the login / character-select screens** (the
> "glue" Lua state). In-world Lua does not have this function.

- `translationTable` — a table with one entry for each character. Entry
  `i` is the character index (as `GetCharacterInfo` takes it) of the
  character that shows at position `i`.

The function saves nothing when the table does not have a valid index for
each character. It does not change the list that is on the screen now.
The order applies when the client gets the character list again, for
example after you log out of the world.

The client remembers the last character that entered the world by its GUID
(the `lastCharacterGuid` console variable). When the list loads, that
character is selected, also after the order changes.

Characters that are not in the saved order, for example a new character,
show after the saved characters.

### Storage file

The order is saved in `WTF\Account\<ACCOUNT>\character-list-order.txt`:

```text
Version: 1
MyRealm 0x0000000000012A4F 1
MyRealm 0x0000000000009C10 2
Another Realm 0x0000000000031B77 1
```

Each line has the realm name, the character GUID (in the format that
`UnitGUID` uses) and the position of the character (1 is the first).

### Addon example

```lua
-- GlueXML, e.g. CharacterSelect.lua. translationTable[i] is the
-- character index shown at position i after a drag-to-reorder.
SaveCharacterOrder(translationTable)
```
