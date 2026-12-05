# Expansion

Helpers for addons that want to gate code on which expansion the client
targets. We always answer as `LE_EXPANSION_CLASSIC` (`0`) — there's
nothing to detect. The matching number constants (`LE_EXPANSION_*`) are
in the [Globals section](Globals.md#le_expansion_).

## `GetClassicExpansionLevel()`

Returns the live expansion level as a number. Always `0`
(`LE_EXPANSION_CLASSIC`) here.

```lua
if GetClassicExpansionLevel() >= LE_EXPANSION_BURNING_CRUSADE then
    -- never taken here
end
```

## `ClassicExpansionAtLeast(expansionLevel)`

Returns `true` iff `GetClassicExpansionLevel() >= expansionLevel`.
That reduces to `expansionLevel <= 0`, so only
`ClassicExpansionAtLeast(LE_EXPANSION_CLASSIC)` (and any negative
argument) are true; every later expansion answers `false`.

Errors if `expansionLevel` is missing or non-numeric.

```lua
if ClassicExpansionAtLeast(LE_EXPANSION_WRATH_OF_THE_LICH_KING) then
    -- WotLK+ code path; never taken here
end
```

## `ClassicExpansionAtMost(expansionLevel)`

Returns `true` iff `GetClassicExpansionLevel() <= expansionLevel`.
That reduces to `expansionLevel >= 0`, so the only `false`
answer is for negative input.

Errors if `expansionLevel` is missing or non-numeric.

```lua
if ClassicExpansionAtMost(LE_EXPANSION_CLASSIC) then
    -- vanilla / Classic Era only code path
end
```

## `GetExpansionLevel()` / `GetAccountExpansionLevel()`

`GetExpansionLevel()` returns the expansion level of the game.
`GetAccountExpansionLevel()` returns the expansion level of the account.
Both always return `0` (`LE_EXPANSION_CLASSIC`).

```lua
local expansionLevel = GetExpansionLevel()          -- 0
local accountLevel = GetAccountExpansionLevel()     -- 0
```

## `GetMaxPlayerLevel()`

Returns the highest level that a character can reach. Always `60`.

```lua
if UnitLevel("player") == GetMaxPlayerLevel() then
    -- hide the experience bar
end
```
