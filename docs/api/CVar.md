# CVar

## `GetCVar(name)`

Returns the value of the cvar as a string. If no cvar has that name, it
returns no values, so the result reads as `nil`. Use this to find out if a
cvar exists:

```lua
if not GetCVar("cameraYawE") then return end
```

If `name` is not a string or a number, `GetCVar` raises an error. `GetCVar` works the
same way on the glue screens.

## `GetCVarDefault(name)`

Returns the default value of the cvar as a string. If no cvar has that name,
it returns no values. If `name` is not a string or a number,
`GetCVarDefault` raises an error. `GetCVarDefault` works the same way on the
glue screens.

## `C_CVar.GetCVar(name)` / `C_CVar.GetCVarDefault(name)` / `C_CVar.RegisterCVar(name [, value])`

The same functions as [`GetCVar`](#getcvarname),
[`GetCVarDefault`](#getcvardefaultname) and `RegisterCVar`, under their
`C_CVar` names.

## `C_CVar.SetCVar(name [, value])`

Sets a cvar and saves it to Config.wtf, as `SetCVar` does. Returns `true`
when the cvar is set.

```lua
C_CVar.SetCVar("SoftTargetFriend", 2)     -- true, GetCVar gives "2"
C_CVar.SetCVar("SoftTargetFriend")        -- true, GetCVar gives "0"
C_CVar.SetCVar("realmList", "x")          -- false: read-only
C_CVar.SetCVar("doesNotExist", 1)         -- nothing
```

- A number value is set as its text, so `1.5` becomes `"1.5"`.
- If `value` is `nil` or missing, the cvar gets `"0"`.
- For a read-only cvar, it returns `false` and the value does not change.
- If no cvar has that name, it returns no values, so the result reads as
  `nil`.
- If `name` is not a string or a number, or `value` is a boolean or a table,
  it raises an error.

It also works on the glue screens.

## `C_CVar.GetCVarInfo(name)`

Returns a cvar's value, its default, and what may be done to it. Seven values:

```
value, defaultValue, isStoredServerAccount, isStoredServerCharacter,
isLockedFromUser, isSecure, isReadOnly = C_CVar.GetCVarInfo(name)
```

| Return | Type | Meaning |
|--------|------|---------|
| `value` | string | the current value |
| `defaultValue` | string | the value it was registered with |
| `isStoredServerAccount` | boolean | always `false` |
| `isStoredServerCharacter` | boolean | `true` when each character has its own value (see [character cvars](#character-cvars)) |
| `isLockedFromUser` | boolean | always `false` |
| `isSecure` | boolean | always `false` |
| `isReadOnly` | boolean | `true` when `SetCVar` will refuse to change it |

```lua
local value, default = C_CVar.GetCVarInfo("gxResolution")
-- "2560x1080", "640x480"

local _, _, _, _, _, _, readOnly = C_CVar.GetCVarInfo("realmList")
-- readOnly is true
```

`isReadOnly` is the useful one: it tells you in advance whether `SetCVar`
will work, and `realmList`, `realmName` and `scriptMemory` are read-only.
`isStoredServerAccount` is always `false`, and no cvar is locked or secure.

### Character cvars

These cvars have a value for each character:

- `damageMeterEnabled`
- `damageMeterResetOnNewInstance`
- `nameplateSelectedAlpha`
- `stopAutoAttackOnTargetChange`

The game saves them in
`WTF\Account\<account>\<realm>\<character>\config-cache.wtf`, not in
`WTF\Config.wtf`. When you log in, each one gets the value from that file. If
the file does not have the cvar, it gets its default.

Returns `nil` for a name that is not a cvar, so you can tell "no such cvar"
from "set to an empty string". Console commands are not cvars, so a command
name returns `nil` too — `C_CVar.GetCVarInfo("help")` is `nil`, while
[`ConsoleGetAllCommands`](Console.md#consolegetallcommands) lists both.

Any line left in `Config.wtf` becomes a cvar the next time the client
starts, whether or not a setting by that name exists. The client keeps it,
saves it again on exit, and lets you change it from the console, but Lua
cannot read it. `GetCVar`, `SetCVar` and this function all return `nil` for
one of these, so the Lua cvar functions agree with each other.
[`ConsoleGetAllCommands`](Console.md#consolegetallcommands) does list them, because
the console can reach them.

Available on the login screen as well as in-game.

## `C_CVar.DoesCVarExist(name)`

Returns whether a cvar by that name can be read and written from Lua. A
ClassicAPI extension.

```lua
C_CVar.DoesCVarExist("gxResolution")   -- true
C_CVar.DoesCVarExist("doesNotExist")   -- false
C_CVar.DoesCVarExist("help")           -- false: a console command, not a cvar
```

It answers the question worth asking before you call `GetCVar` or `SetCVar`,
so it is true exactly when those work:

```lua
C_CVar.DoesCVarExist(name) == (C_CVar.GetCVarInfo(name) ~= nil)
```

That includes the `Config.wtf` case described above: a name the client keeps
but does not implement is reported as `false`, because no Lua function can
read it. Returns `false` for anything that is not a string.

## `C_CVar.AreCVarsLoaded()`

Returns whether the client has finished loading its settings.

This is always `true` by the time any addon runs. Settings are read while the
client starts, before there is any Lua to ask, and none of them are fetched
over the network, so there is nothing to wait for. It is here so that ported
code which checks it keeps working.

## `C_CVar.GetCVarBitfield(name, index)` / `C_CVar.SetCVarBitfield(name, index, value)`

Read or write one bit of a cvar, so a single cvar can hold many separate
true/false settings. The index counts from 1.

The value of such a cvar is a bit array, in the format that the game's own
settings use. The first character is the version, `"\002"`. Each next
character holds 6 bits. An empty array is `"\002"`. Use these two functions
to read and write the bits, because `GetCVar` returns the encoded text.

```lua
RegisterCVar("myAddonFlags", "\002")

C_CVar.SetCVarBitfield("myAddonFlags", 1, true)
C_CVar.SetCVarBitfield("myAddonFlags", 8, true)
C_CVar.GetCVarBitfield("myAddonFlags", 8)        -- true
C_CVar.GetCVarBitfield("myAddonFlags", 2)        -- false
```

The index can be 1 to 1524. `GetCVarBitfield` returns `nil` outside that
range, or for a name that is not a cvar, so "no such bit" stays apart from
"the bit is false". A bit after the end of the value is `false`.

`SetCVarBitfield` returns whether it worked. It returns `false` for an index
outside the range, for a name that is not a cvar, and for a read-only cvar —
the same cvars [`GetCVarInfo`](#c_cvargetcvarinfoname) reports `isReadOnly`
for. A successful write saves the cvar the same way `SetCVar` does. When you
clear a bit, the characters at the end that hold no set bit go away.

Any cvar works, and a cvar you register yourself is the usual way to use
these. Every bit is independent, so setting one leaves the rest alone.

## `C_CVar.SetTempCVar(name, value)` / `C_CVar.RemoveTempCVar(name)`

`SetTempCVar` changes a cvar for this session only. The game uses the new
value at once, but it does not save the value to Config.wtf.
`RemoveTempCVar` puts back the value that the cvar had before the first
`SetTempCVar`. Neither function returns a value.

```lua
-- Saved value of cameraDistanceMax is "15".
C_CVar.SetTempCVar("cameraDistanceMax", "40")
GetCVar("cameraDistanceMax")      -- "40"
-- After /reload or logout, Config.wtf still holds "15".
C_CVar.RemoveTempCVar("cameraDistanceMax")
GetCVar("cameraDistanceMax")      -- "15"
```

Use this pair for a mode that changes many cvars and later turns off, for
example a gamepad mode. The saved settings of the user do not change.

- If you call `SetTempCVar` two times on one cvar, `RemoveTempCVar` puts
  back the value from before the first call.
- If `SetCVar` changes a cvar that has a temp value, the `SetCVar` value
  replaces the temp value. The game saves it, and `RemoveTempCVar` then does
  not change the cvar.
- If `value` is `nil` (or another value that is not a string or a number),
  the cvar gets `"0"`, as with `SetCVar`.
- Some graphics and sound cvars (for example `gxVSync`) change only when
  the game restarts that system. A temp value on such a cvar starts to
  work at the same time as a `SetCVar` value would. It is not saved.
- `RemoveTempCVar` does nothing for a cvar that has no temp value.

Both functions give the same errors as `SetCVar`: for a name that is not a
cvar, and for a read-only cvar. Both are also available on the login and
character-select screens.

## `C_CVar.GetCVarBool(cvar)`

Returns the cvar's value coerced to a boolean, or `nil` if no cvar
by that name is registered. The stock `GetCVar` returns a string.

```lua
C_CVar.GetCVarBool("gxMaximize")    -- true if the window is set fullscreen
C_CVar.GetCVarBool("CombatDamage")  -- false if floating damage text is off
C_CVar.GetCVarBool("doesNotExist")  -- nil — distinguishable from false
```

Coercion rules (only applied when the cvar exists):

| Cvar string value | Result |
|---|---|
| `"1"` or any non-zero numeric (`"42"`, `"-3"`, …) | `true` |
| `"true"` (case-insensitive) | `true` |
| `"0"` or empty | `false` |
| Non-numeric, non-`"true"` (`"on"`, `"yes"`) | `false` |
| Cvar name not registered | `nil` |

For an unknown cvar, the function returns `nil` and does not raise an
error. The `nil` return lets callers distinguish
"the cvar exists and is falsy" from "no such cvar."

### Glue-state availability

`C_CVar.GetCVarBool` is also available on the glue screens. The stock
`GetCVar` / `SetCVar` / `RegisterCVar` / `GetCVarDefault` functions
are also available there. GlueXML patches at the login / realm /
char-select screens can now read and write CVars directly. CVar
storage is process-global, so writes on either state are
immediately visible on the other (a `SetCVar("foo", "1")` from a
GlueXML script will read back as `"1"` on the in-world side, and
vice versa).

## The interface memory limit

The `scriptMemory` cvar caps how much memory the interface may use, counted
in kilobytes. Its own value is 49152, which is 48 MB.

| Stage | What happens |
|---|---|
| Interface memory goes over the limit | The client frees what it can. |
| It is still over | A popup asks you to disable add-ons and restart. |
| 15 seconds later | The client closes. |

A value of 0 turns the check off. ClassicAPI sets 0 for you, so a large
add-on set does not meet the popup, and it does that only while the cvar
still holds its own value. If you picked a value yourself, your value
stands.

`SetCVar` cannot change this cvar while you are in the world, because the
client makes it read-only there. To pick your own limit, close the game and
add the line yourself in `WTF\Config.wtf`:

```
SET scriptMemory "65536"
```

That asks for a 64 MB limit, and any value above 0 turns the check back on.
