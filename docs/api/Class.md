# Class

## `FillLocalizedClassList(table [, isFemale])`

Fills the passed-in table with `[classToken] = localizedClassName`
pairs for every class in `ChrClasses.dbc`, and returns the same
table for chaining.

The table is mutated in place. Existing keys are overwritten;
unrelated keys are preserved.

```lua
local classes = FillLocalizedClassList({})
-- classes.WARRIOR = "Warrior"
-- classes.MAGE    = "Mage"
-- classes.PRIEST  = "Priest"
-- ...
```

The function accepts an optional `isFemale` boolean but ignores it. The
client has no female-form class names. The function returns the same
names either way. Most locales (English included) use the same names for
both forms.

The class list has gaps (for example, classID 6). The function skips these
IDs.
