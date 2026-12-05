# Hooks

## `hooksecurefunc(name, callback)` / `hooksecurefunc(table, name, callback)`

Post-call hook: the original function runs first, then
`callback` runs with the same args (return values discarded). The
original's return values propagate to the caller.

```lua
hooksecurefunc("GetSpellInfo", function(spellID)
    print("GetSpellInfo called with " .. tostring(spellID))
end)

hooksecurefunc(GameTooltip, "SetInventoryItem", function(self, unit, slot)
    -- runs after the engine fills the tooltip
    print("inventory tooltip:", unit, slot)
end)
```

The hook does not spread its taint. The original function runs with its own
taint, and the hook runs with the taint of the code that installed it. As a
result, a hooked function that does a protected action (for example, a jump)
still works when the default UI calls it.

- All of the original's return values reach the caller, however many
  there are.
- An error in the original reaches the caller, the same as without the
  hook.
- An error in `callback` is shown like any other script error, through
  the error handler (`geterrorhandler()`). The original's return values
  still reach the caller.
- `name` can be a number. It is looked up as its string form.
- The hook is written directly into the table. A `__newindex` metamethod
  on the table does not run. The original is read normally, so a method
  the table inherits through `__index` can be hooked.
- Works in the world and on the login screen.

Errors:
- `Usage: hooksecurefunc([table,] "function", hookfunc)` when `name` is
  not a string or number, or `callback` is not a function.
- `hooksecurefunc(): <name> is not a function` when `table[name]` is not
  a function (a typo, or an unknown frame method).
- `hooksecurefunc(): <name> is forbidden for hooking` when `table[name]`
  is a function that cannot be hooked.

These functions cannot be hooked:

- The functions of the Lua libraries: the base library (`pairs`, `type`,
  `tostring`, `select` and the other base functions), and the `string`,
  `table`, `math`, `bit` and `coroutine` tables. `debugprofilestart` and
  `debugprofilestop` are not in this group.
- The core script functions: `strsplit`, `strjoin`, `strconcat`,
  `strsplittable`, `strlenutf8`, `strcmputf8i`, `securecall`,
  `securecallfunction`, `secureexecuterange`, `hooksecurefunc`,
  `setsecurehookforbidden`, `seterrorhandler`, `geterrorhandler`,
  `debugstack`, `debuglocals`, `date`, `time` and `difftime`.
- `Mixin`, `CreateFromMixins`, `mapvalues`, `scrub`, `securecallmethod`,
  `RegisterEventCallback`, `UnregisterEventCallback`,
  `RegisterUnitEventCallback` and `UnregisterUnitEventCallback`.
- Each function given to `setsecurehookforbidden`.

The test uses the function, not its name. Thus `hooksecurefunc(string,
"format", f)` also gives the error, and so does a hook on a global that
holds one of these functions.

## `setsecurehookforbidden(func)`

Makes `func` a function that `hooksecurefunc` cannot hook. Returns nothing.

Errors:
- `Usage: setsecurehookforbidden(function)` when `func` is not a function.
- `setsecurehookforbidden(): cannot call from a tainted context` when tainted
  code calls it.
