# AddOns

The `C_AddOns` functions read and change the addons of the client.

The functions that take `name` accept a 1-based index
(`1..C_AddOns.GetNumAddOns()`) or an addon folder name. A name is not
case-sensitive. An unknown name is not an error: each function then
returns the value that its section gives.

These arguments cause an error that contains the usage line of the
function:

- an index that is less than 1 or more than the number of addons. The
  message also gives the valid range.
- `nil`, or a value that is not a number or a string.

## `C_AddOns.GetNumAddOns()`

Returns the number of addons in the addon list. Blizzard addons are not
in the list.

## `C_AddOns.GetAddOnInfo(name)`

Returns six values: `name, title, notes, loadable, reason, security`.

- `name`: the folder name. For an unknown name, the name as you gave it.
- `title`, `notes`: the same values as
  [`GetAddOnTitle`](#c_addonsgetaddontitlename) and
  [`GetAddOnNotes`](#c_addonsgetaddonnotesname).
- `loadable`, `reason`: the same values as
  [`IsAddOnLoadable(name)`](#c_addonsisaddonloadablename--character-demandloaded)
  with no other arguments.
- `security`: the string `"SECURE"`, `"INSECURE"` or `"BANNED"`.

For an unknown name, the function returns
`name, nil, nil, false, "MISSING", "INSECURE"`. Thus the first value is
never `nil`. To find out if an addon exists, use
[`DoesAddOnExist`](#c_addonsdoesaddonexistname).

The global `GetAddOnInfo` is a different function and keeps its seven
values.

## `C_AddOns.GetAddOnName(name)`

Returns the folder name of the addon, with the case that the addon has
on disk. Returns `nil` for an unknown name.

```lua
C_AddOns.GetAddOnName(1)            -- "Atlas-TW"
C_AddOns.GetAddOnName("myaddon")    -- "MyAddon"
C_AddOns.GetAddOnName("garbage")    -- nil
```

## `C_AddOns.GetAddOnTitle(name)`

Returns the `## Title:` of the addon TOC, with color codes applied. When
the TOC has no title, the function returns the folder name. Returns
`nil` for an unknown name.

```lua
C_AddOns.GetAddOnTitle("MyAddon") -- "My Addon"
```

## `C_AddOns.GetAddOnNotes(name)`

Returns the `## Notes:` of the addon TOC. Returns `nil` for an unknown
name, or when the TOC has no notes.

```lua
C_AddOns.GetAddOnNotes("MyAddon") -- "Shows a thing on the screen."
```

## `C_AddOns.GetAddOnMetadata(name, variable)`

Returns the value of a `##` key from the `.toc` file of an addon. The
key is not case-sensitive. The function returns `nil` when the TOC has
no such key, or when no addon has that name. `variable` must be a
string.

The function reads these keys, and every key that starts with them:
`Title`, `Notes`, `Author`, `Version`, `IconTexture`, `IconAtlas`,
`AddonCompartmentFunc`, `Category`, `Group` and `X-`. It cannot read
other keys, for example `SavedVariables` or `Interface`.

A key with a locale suffix, such as `## Title-deDE:`, applies only when
that locale is your client locale. It then replaces the key without the
suffix. When the same key occurs on two lines, the last line wins.
`Title` is the folder name when the TOC has no `## Title:`.

`Group` names the addon that this addon belongs to. When the TOC has no
`## Group:`, the value comes from the addon names. The value is the name
of an addon that comes earlier in alphabetical order and that matches
both of these conditions:

1. Its name is the start of this addon's name.
2. One of the two addons lists the other in `## Dependencies:` or
   `## OptionalDeps:`.

When no addon matches, `Group` is the addon's own name.

```lua
-- MyAddon.toc contains: ## IconTexture: Interface\Icons\INV_Misc_QuestionMark
C_AddOns.GetAddOnMetadata("MyAddon", "IconTexture")  -- "Interface\Icons\INV_Misc_QuestionMark"
C_AddOns.GetAddOnMetadata("MyAddon", "x-website")    -- the ## X-Website: value
-- MyAddon_Options.toc contains: ## Dependencies: MyAddon
C_AddOns.GetAddOnMetadata("MyAddon_Options", "Group")  -- "MyAddon"
```

## `C_AddOns.GetAddOnEnableState(name [, character])`

Returns an `Enum.AddOnEnableState` number:

| Value | `Enum.AddOnEnableState.*` | When |
|------:|---------------------------|------|
| `0`   | `None`                    | The addon is disabled. |
| `1`   | `Some`                    | Only with no `character`: the addon is enabled for some characters and disabled for others. |
| `2`   | `All`                     | The addon is enabled. |

`character` is the name of a character on your realm. The name is not
case-sensitive. A player GUID, such as the value of `UnitGUID("player")`,
also names its character. When `character` is `nil`, `"0"` or `""`, the
function reads all characters on the realm.

A character that has no setting for the addon uses the state over all
characters. When no character has a setting, the state comes from
`## DefaultState:` in the TOC. A name that is not one of your characters
also gets this default. An unknown addon returns `0`.

```lua
C_AddOns.GetAddOnEnableState("MyAddon", UnitName("player"))  -- 2
C_AddOns.GetAddOnEnableState("MyAddon")                       -- 1 (enabled on some characters)
```

## `C_AddOns.EnableAddOn(name [, character])`

Enables the addon for `character`. When `character` is `nil`, `"0"` or
`""`, the function enables the addon for all characters on the realm.
The change takes effect at the next reload or login.

A name that is not one of your characters has no effect. The setting is
also kept for an unknown addon name.

## `C_AddOns.DisableAddOn(name [, character])`

Disables the addon. It takes the same arguments as `EnableAddOn`.

A Blizzard addon cannot be disabled. For a Blizzard addon, the function
raises the error `DisableAddOn(): Cannot disable a Secure AddOn`.

## `C_AddOns.EnableAllAddOns([character])` and `C_AddOns.DisableAllAddOns([character])`

Enable or disable every addon in the addon list for `character`, or for
all characters when `character` is `nil`, `"0"` or `""`. Blizzard addons
are not in the list and do not change.

## `C_AddOns.SaveAddOns()`

Writes the changed enable states to disk now. A logout or a reload also
writes them.

## `C_AddOns.ResetAddOns()` and `C_AddOns.ResetDisabledAddOns()`

Discard the enable-state changes that are not saved yet.
`ResetAddOns` reads the states of all characters again from disk.
`ResetDisabledAddOns` does this only for your current character.

## `C_AddOns.IsAddOnDefaultEnabled(name)`

Returns `true` when the addon is enabled for a character that has no
setting for it. This is `false` when the TOC has
`## DefaultState: disabled`. Returns `false` for an unknown name.

## `C_AddOns.IsAddOnLoadOnDemand(name)`

Returns `true` when the TOC has `## LoadOnDemand: 1`. Returns `false`
for an unknown name.

## `C_AddOns.IsAddOnLoadable(name [, character, demandLoaded])`

Returns `loadable, reason`. `reason` is an empty string when `loadable`
is `true`. When `loadable` is `false`, `reason` is one of these strings:

| `reason` | Cause |
|----------|-------|
| `"MISSING"` | No addon has that name. |
| `"DISABLED"` | The addon is disabled for `character`. |
| `"BANNED"` | The addon is banned. |
| `"CORRUPT"` | The addon is corrupt. |
| `"INSECURE"` | The addon is not secure. |
| `"INTERFACE_VERSION"` | The `## Interface:` of the TOC is out of date, and the addon version check is on (see [`SetAddonVersionCheck`](#c_addonsisaddonversioncheckenabled-and-c_addonssetaddonversioncheckenabled)). |
| `"DEMAND_LOADED"` | The addon has `## LoadOnDemand: 1`, and `demandLoaded` is `false`. |
| `"DEP_"` + a reason | A required dependency cannot load, for example `"DEP_DISABLED"`. |

`character` selects whose enable state counts, as for
[`GetAddOnEnableState`](#c_addonsgetaddonenablestatename--character).
With all characters, an addon that is enabled for some characters counts
as enabled. Only the state `None` gives `"DISABLED"`.

`demandLoaded` is `false` by default. Set it to `true` to ask about a load
on demand. The function does not examine if the addon is loaded. Thus a
load-on-demand addon gives `false, "DEMAND_LOADED"` when `demandLoaded`
is `false`, also after it has loaded.

```lua
C_AddOns.IsAddOnLoadable("MyAddon")                    -- true, ""
C_AddOns.IsAddOnLoadable("HardcoreTooltips")           -- false, "DISABLED"
C_AddOns.IsAddOnLoadable("Blizzard_AuctionUI")         -- false, "DEMAND_LOADED"
C_AddOns.IsAddOnLoadable("Blizzard_AuctionUI", nil, true)  -- true, ""
C_AddOns.IsAddOnLoadable("garbage")                    -- false, "MISSING"
```

## `C_AddOns.IsAddOnLoaded(name)`

Returns `loadedOrLoading, loaded`, two booleans.

```lua
C_AddOns.IsAddOnLoaded("MyAddon")       -- true, true
C_AddOns.IsAddOnLoaded("garbage")       -- false, false
C_AddOns.IsAddOnLoaded(1)               -- true, true   (first addon by index)
```

The two values are different while an addon loads. The files of an
addon run during its load, so code at file scope sees the addon as
loading, but not loaded:

```lua
-- at file scope in MyAddon.lua
C_AddOns.IsAddOnLoaded("MyAddon")       -- true, false
-- and when the load is complete
C_AddOns.IsAddOnLoaded("MyAddon")       -- true, true
```

The same is true for all other code that runs during the load, for
example a dependency that loads first. That code sees the addon that
loads it as `true, false`.

> An addon that asks about **itself** from its own `ADDON_LOADED`
> handler gets `true, false`, because that event fires just before its
> load is complete. A question about any *other* addon there gets the
> correct answer.

## `C_AddOns.LoadAddOn(name)`

Loads a load-on-demand addon. Returns `loaded, value`:

- `loaded`: `true` when the addon loaded, or was already loaded.
  `false` when it did not load.
- `value`: when the load fails, a reason that does not change with the
  locale, such as `"DISABLED"`. `"MISSING"` for an unknown name, and
  `"UNKNOWN_ERROR"` when no reason is known. `nil` when the addon
  loaded.

```lua
local loaded, reason = C_AddOns.LoadAddOn("Blizzard_AuctionUI")
if not loaded then
    print("could not load:", reason)
end
```

The global `LoadAddOn` keeps its `1` or `nil` as the first value.

## `C_AddOns.DoesAddOnHaveLoadError(name)`

Returns `true` when the addon had an error while it loaded:

- a script error, also in a frame script that ran during the load
- a file in the TOC that is missing
- a SavedVariables file that has an error

The value stays `true` until the next reload or login. An error while a
dependency loads counts for the dependency. The name is case-sensitive:
give the folder name with its exact case. Returns `false` for an unknown
name.

## `C_AddOns.GetAddOnSecurity(name)`

Returns an `Enum.AddOnSecurityStatus` number:

| Value | `Enum.AddOnSecurityStatus.*` | When |
|------:|------------------------------|------|
| `0`   | `Secure`                     | Blizzard addons (`Blizzard_*`). |
| `1`   | `Insecure`                   | All other addons, and an unknown name. |
| `2`   | `Banned`                     | An addon that the server banned. |
| `3`   | `NotAvailable`               | Not used by this client. |

```lua
C_AddOns.GetAddOnSecurity("Blizzard_TalentUI") -- 0 (Secure)
C_AddOns.GetAddOnSecurity("MyAddon")           -- 1 (Insecure)
```

## `C_AddOns.DoesAddOnExist(name)`

Returns `true` when an addon has that name, Blizzard addons included.
Returns `false` for an unknown name.

```lua
C_AddOns.DoesAddOnExist("MyAddon")     -- true
C_AddOns.DoesAddOnExist("garbage")     -- false
```

## `C_AddOns.GetAddOnDependencies(name)` and `C_AddOns.GetAddOnOptionalDependencies(name)`

Return the names in `## Dependencies:` (or `## RequiredDeps:`), or in
`## OptionalDeps:`, as multiple values in TOC order. An addon without the
key returns no values. An unknown name also returns no values.

```lua
-- ## OptionalDeps: Atlas, pfQuest
C_AddOns.GetAddOnOptionalDependencies("MyAddon")  -- "Atlas", "pfQuest"
C_AddOns.GetAddOnOptionalDependencies("Atlas")    -- (no values)
```

## `C_AddOns.GetAddOnInterfaceVersion(name)`

Returns the `## Interface:` value of the addon TOC as a number.

The line can list more than one value, separated by commas or spaces.
The function returns the client interface version when the line contains
it. If not, it returns the largest value that is less than the client
interface version. If there is no such value, it returns 0. An unknown
name also returns 0.

```lua
-- ## Interface: 11200
C_AddOns.GetAddOnInterfaceVersion("MyAddon")  -- 11200
-- ## Interface: 120100, 50504, 11200
C_AddOns.GetAddOnInterfaceVersion("Multi")    -- 11200
-- ## Interface: 20504, 11100, 11000
C_AddOns.GetAddOnInterfaceVersion("Old")      -- 11100
-- ## Interface: 11300
C_AddOns.GetAddOnInterfaceVersion("Future")   -- 0
```

## `C_AddOns.IsAddonVersionCheckEnabled()` and `C_AddOns.SetAddonVersionCheck(enabled)`

The addon version check stops an addon from loading when its
`## Interface:` is out of date. The cvar `checkAddonVersion` holds the
setting.

`IsAddonVersionCheckEnabled` returns `true` when the check is on.
`SetAddonVersionCheck(enabled)` turns the check on or off. `enabled` is
necessary: `nil` causes an error.

## `C_AddOns.GetScriptsDisallowedForBeta()`

Always returns `false`.

## `C_AddOns.GetAddOnLocalTable(name)`

Returns the private table of the addon. This is the same table that the
files of the addon receive as the second value of `...`:

```lua
-- inside MyAddon's files
local addonName, addonTable = ...
```

Another addon gets that table only when both of these conditions are
true:

1. `MyAddon` is loaded.
2. The `.toc` file of `MyAddon` has `## AllowAddOnTableAccess: 1`.

If one condition is false, the function returns no value. An addon
without this key keeps its table private.

```lua
-- MyAddon.toc contains: ## AllowAddOnTableAccess: 1
local t = C_AddOns.GetAddOnLocalTable("MyAddon")   -- MyAddon's table
t.sharedValue = 5                                  -- MyAddon sees this too

C_AddOns.GetAddOnLocalTable("OtherAddon")   -- (no value: no AllowAddOnTableAccess)
C_AddOns.GetAddOnLocalTable("DoesNotExist") -- (no value)
```

## Conditional and multi-flavor TOC loading

Some addons support several game versions from one folder. ClassicAPI
reads the TOC conventions that those addons use, so they load here.

**Flavor TOC files.** An addon that supports several clients can name its
TOC after the client that it targets. The plain `<Name>.toc` is then
optional. ClassicAPI looks for these names, in this order:

1. `<Name>-Turtle.toc`, on a Turtle client only.
2. `<Name>_Turtle.toc`, on a Turtle client only.
3. `<Name>-ClassicAPI.toc`, on all clients.
4. `<Name>_ClassicAPI.toc`, on all clients.

The first file that exists wins, also over a plain `<Name>.toc`. Thus an
addon can keep its plain TOC for other clients and put its ClassicAPI
build in a flavor file.

ClassicAPI does not read `_Vanilla`, `_Classic` or the other flavor names
of Blizzard clients. Those files are for clients with a different engine
and a different API. Such a file can start the addon and then fail inside
it, on a function or a template that this client does not have. Thus an
addon that ships only `_Vanilla` and `_Mainline` TOCs does not load. Add a
`_ClassicAPI.toc` to support this client.

**Note the word `vanilla`.** The two TOC conventions use it for different
things. As a file suffix, `_Vanilla` names the Classic Era client, so
ClassicAPI ignores it. As a game type, `vanilla` names this client, so
`[AllowLoadGameType vanilla]` loads the line.

**Flavor Bindings files.** The same names apply to the keybinding file of
an addon: `Bindings-Turtle.xml`, `Bindings_Turtle.xml`,
`Bindings-ClassicAPI.xml`, then `Bindings_ClassicAPI.xml`. The first file
that exists wins over a plain `Bindings.xml`. An addon that has no plain
`Bindings.xml` loads its bindings from a flavor file.

**Multi-flavor `## Interface:` version.** A TOC can list several interface
versions on one line. Commas, spaces, or both separate the versions:

```
## Interface: 120100, 50504, 38002, 20506, 11200
```

The addon loads when the list contains the interface version of this
client, `11200`. The position of that entry in the list is not important.
If the list does not contain `11200`, the addon is out of date and does
not load.

**Directives.** A TOC line can have conditions and path variables:

```
# Loads on this client (its game types are classic and vanilla):
Vanilla.lua              [AllowLoadGameType vanilla]

# Does not load on this client:
Mainline.lua             [AllowLoadGameType mainline]

# Loads only when the client locale is deDE:
Localization\deDE.lua    [AllowLoadTextLocale deDE]

# Path variables change before the file loads:
[Family]\Init.lua                # -> Classic\Init.lua
[Game]\Init.lua                  # -> Vanilla\Init.lua
Localization\[TextLocale].lua    # -> Localization\enUS.lua  (your locale)

# Metadata lines take directives too:
## SavedVariables: MyAddonDB_[Game]       # -> MyAddonDB_Vanilla
## Title: My Addon (Mainline) [AllowLoadGameType mainline]
```

Directives also apply to the `file` value of `<Include>` and `<Script>`
in an XML file:

```xml
<Script file="Classic.lua [AllowLoadGameType classic]"/>
<Include file="[Family]\Frames.xml"/>
```

The result of each directive on this client:

| Directive | Result |
|---|---|
| `[AllowLoadGameType ...]` | Loads the line when the list contains `classic` or `vanilla`. |
| `[ExcludeLoadGameType ...]` | Loads the line when the list contains neither `classic` nor `vanilla`. |
| `[AllowLoadTextLocale ...]` | Loads the line when the list contains your client locale (the `GetLocale()` code). |
| `[AllowLoad ...]` | One word. `game` and `both` load the line. `glue` and all other values drop it. |
| `[AllowLoadEnvironment ...]` | Loads the line when the list contains `Global` and the line is a file line of an addon. Drops a metadata line. |
| `[LoadIntoEnvironment ...]` | Loads the line. |
| `[Family]` | `Classic` |
| `[Game]` | `Vanilla` |
| `[TextLocale]` | Your client locale code, for example `enUS`. |

These rules apply to directives:

- Commas, spaces, or both separate the items of a list. The names in a
  list are not case-sensitive.
- The game-type names are `mainline`, `standard`, `plunderstorm`,
  `classic`, `vanilla`, `tbc`, `wrath`, `cata`, `mists` and `wowhack`.
  A game-type list ignores other names. A list that contains no known name
  loads the line, for both `AllowLoadGameType` and `ExcludeLoadGameType`.
- A line loads only when all of its conditions pass. A line that does not
  load sets no metadata value and loads no file.
- Directive names are case-sensitive. An unknown directive stays in the
  line as text. In a file line, the path then has no match, so that file
  does not load.

**The `turtle` game type.** ClassicAPI also knows the game type `turtle`,
which matches a Turtle client only. `[ExcludeLoadGameType turtle]` loads a
line on all clients except Turtle.

> **Caution:** Do not use `[AllowLoadGameType turtle]` for files that must
> load only on Turtle. Blizzard clients do not know the name `turtle`, so
> they load that line. Put Turtle-only files in `<Name>_Turtle.toc`.

**Whole-addon conditions.** Two metadata keys gate the full addon:

- `## AllowLoadGameType: <list>` - the addon loads only when the list
  contains `classic` or `vanilla`. Several lines add their names
  together. A list with no known name has no effect.
- `## AllowLoad: <word>` - `game` (the default) and `both` let the addon
  load. `glue` and all other values stop it.

An addon that these keys stop does not load. `LoadAddOn` returns the
reason `WRONG_GAME_TYPE` or `WRONG_ACTIVE_INTERFACE`, and an addon that
depends on it gets `DEP_WRONG_GAME_TYPE` or `DEP_WRONG_ACTIVE_INTERFACE`.
`GetAddOnInfo` and `IsAddOnLoadable` do not report these reasons.

## Other TOC metadata keys

ClassicAPI reads these `##` keys in addition to the keys above:

| Key | Result |
|---|---|
| `## AlwaysUpToDate: 1` | The addon is never out of date. Its interface version is the client interface version. A `## Interface:` line after this line replaces the value. |
| `## OnlyBetaAndPTR: 1` | The addon is not available. It is not in the addon list, and no function finds it. The last line of this key wins. |
| `## LoadManagers: A, B` | Before the addon loads at login, its managers load, in the listed order. When a manager loads, the addon becomes load-on-demand and does not load at login. When no manager loads, the addon loads as usual. Several lines add their names together. |

A key with a true or false value, such as `## AllowAddOnTableAccess:`,
`## LoadSavedVariablesFirst:` or `## AlwaysUpToDate:`, reads the value
this way:

- True: a value that starts with `1` to `9`, `T`, `t`, `Y` or `y`, and
  the values `on` and `enabled`, in any case.
- False: all other values.

For `## AllowAddOnTableAccess:` and `## LoadSavedVariablesFirst:`, one
true line is sufficient.

An addon that `## AllowLoadGameType:` stops is also not in the addon
list (`GetNumAddOns` and `GetAddOnInfo(index)`). Functions that take its
name still find it.

## SavedVariables loaded first

Normally an addon's files run first, then its SavedVariables load,
then `ADDON_LOADED` fires. So file-scope code sees its SavedVariables as
`nil`. An addon avoids this with one TOC line:

```
## SavedVariables: MyAddonDB
## LoadSavedVariablesFirst: 1
```

ClassicAPI honors `## LoadSavedVariablesFirst`. For a flagged addon, its
SavedVariables load **before** its files run, so file-scope code sees them:

```lua
-- With the directive, in MyAddon's file:
local db = MyAddonDB       -- the restored table, not nil
```

This covers both `## SavedVariables` and `## SavedVariablesPerCharacter`.
File-scope reads and writes both work. A SavedVariables file exists only
after the first save, so the first-ever login still sees `nil` — there is
nothing on disk to load yet.

## SavedVariables files and backups

The client writes each SavedVariables file in a safe sequence:

1. It writes the new data to `<Name>.lua.tmp`.
2. It renames the old `<Name>.lua` to `<Name>.lua.bak`. This replaces the
   older backup.
3. It renames `<Name>.lua.tmp` to `<Name>.lua`.

Thus a crash or a full disk during the write cannot destroy the old
file. The client does not write a variable whose name has a character
other than `A`-`Z`, `a`-`z`, `0`-`9` or `_`.

When `<Name>.lua` is missing, the client loads `<Name>.lua.bak` in its
place. This applies only when the TOC declares that scope:
`## SavedVariables:` for the account file, and
`## SavedVariablesPerCharacter:` for the character file.

> **Note:** To reset the saved variables of an addon, delete both
> `<Name>.lua` and `<Name>.lua.bak`.

## `/reload` picks up new addons and new files

A stock client fixes its view of the game folder at launch. A file
you add while the game runs does not load until you restart the client.
Only edits to files that already existed at launch take effect on
`/reload`.

ClassicAPI removes the restart requirement. On every `/reload`:

- **A new folder under `Interface\AddOns\` loads as a normal addon.** It
  appears in `GetNumAddOns()` / `GetAddOnInfo()`, fires `ADDON_LOADED`,
  and its dependencies, SavedVariables, keybindings, and flavor TOC all
  work as usual.
- **New files added to an existing addon load** (add the file and its
  TOC line, then `/reload`).
- **A first-time SavedVariables file survives `/reload`.** On a stock
  client, the first save of a newly installed addon is written to disk
  but cannot be read back until a restart, so the settings appear lost.
  That quirk is fixed.
- **`##` metadata edits take effect.** Change any `##` line — for
  example the `## SavedVariables:` or `## Dependencies:` list, the
  `## Title:`, or the `## Interface:` version — and `/reload` applies
  it. `GetAddOnMetadata` returns the new values.
- **Deleting an addon folder removes it from the addon list** on the
  next `/reload`.

## `<Script file>` paths in XML files

A `<Script file>` path that has a folder in it, such as
`<Script file="widgets\Button.lua"/>`, loads relative to the folder of its
XML file, the same as `<Include file>`. Libraries such as AceGUI-3.0 load
their files this way.

A path that exists as given, such as
`<Script file="Interface\AddOns\MyAddon\Button.lua"/>`, still loads from
there. The XML file's folder is tried only when the path does not exist as
given, and only when the file is in that folder. If the file is in neither
place, `FrameXML.log` shows "Error loading" with the path.
