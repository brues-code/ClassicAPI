# ClassicAPI

[![Latest release](https://img.shields.io/github/v/release/brues-code/ClassicAPI?label=release)](https://github.com/brues-code/ClassicAPI/releases/latest)
[![Downloads](https://img.shields.io/github/downloads/brues-code/ClassicAPI/total)](https://github.com/brues-code/ClassicAPI/releases)
![Client](https://img.shields.io/badge/client-1.12.1%20%285875%29-8a5cc8)
[![License](https://img.shields.io/badge/license-GPL--3.0--or--later-blue)](LICENSE)

ClassicAPI is a DLL for World of Warcraft 1.12.1. It
backports a large part of the modern WoW API — 950+ functions and 80+ events,
plus much of Lua 5.1, so addons written for later
versions (3.3.5+ or Classic Era) run with little or no change.

It hooks the engine after WoW boots and registers everything the same way WoW
registers its own Lua functions. Nothing else to install — the DLL is
self-contained.

## Highlights

The headline features. For the rest, see the
[full API reference](#full-api-reference).

| Feature | Effect |
|---------|--------|
| Lua 5.1 code | Addon code written for Lua 5.1 runs on the 1.12 Lua 5.0 VM. This includes the [5.1 syntax](docs/api/Lua.md#lua-51-syntax), [method calls on strings](docs/api/Lua.md#string-methods-supper-sformat), [more upvalues](docs/api/Lua.md#upvalue-limit) and [new `for` loop variables](docs/api/Lua.md#for-loop-variables-per-pass) on each pass. |
| [Retail-like `/reload`](docs/api/AddOns.md#reload-picks-up-new-addons-and-new-files) | `/reload` loads new addon folders, new files in a TOC, and changes to `##` metadata such as `## SavedVariables:`. A deleted addon folder leaves the addon list. |
| [Soft targeting](docs/api/Targeting.md#soft-interact-softinteract--anyinteract) | Bind **Interact With Target** to a key to interact with the nearest NPC, corpse, chest or node in front of you. The [`softenemy` and `softfriend`](docs/api/Targeting.md#soft-enemy-and-soft-friend-softenemy--softfriend--anyenemy--anyfriend) tokens point at the nearest enemy and friendly unit. |
| [Macro conditions](docs/api/Macros.md#more-commands-with-conditions) | `[conditions]` and `@unit` work on 42 slash commands, from `/cast` and `/use` to `/target` and `/pet`. Addons read the same rules through `SecureCmdOptionParse`. |
| [`#showtooltip`](docs/api/Macros.md#showtooltip-and-show) | A macro button shows the spell or item that its macro will use: icon, tooltip, cooldown, range and usable state. Action-bar addons get this with no change. |
| Inline textures | Texture markup (`\|T…\|t`) and atlas markup (`\|A…\|a`) show as icons in font strings, chat and tooltips. `GetStringWidth` and `GetStringHeight` count the icons. |
| [Model scenes](docs/api/ModelScene.md) | Real 3D scenes inside the UI. Put a dungeon or a piece of the world around the models, and creatures or copies of players run, jump and swim through it, with a camera that follows them. This is enough to build a small game in the client. |
| [Cooldown frames](docs/api/Frame.md#createframecooldown--name-parent-template) | `CreateFrame("Cooldown")` draws the modern cooldown sweep, edge and countdown numbers by itself. The addon does not need an `OnUpdate` script to animate it. |
| [Timer bars](docs/api/Frame.md#statusbarsettimerdurationduration--interpolation--direction--statusbargettimerduration) | `statusBar:SetTimerDuration` fills a bar from a cast, channel or other duration, and `SetValue` can slide smoothly to a new value. The bar animates by itself, with no `OnUpdate` script. |
| [Animations](docs/api/Animation.md) | Animation groups on frames, textures and font strings, made in Lua or XML, with `Alpha`, `Translation`, `Scale`, `Rotation` and `Path` animations. |
| [Event-driven nameplates](docs/api/NamePlate.md) | The `C_NamePlate` API, with `NAME_PLATE_UNIT_ADDED` and `NAME_PLATE_UNIT_REMOVED` events. The `nameplateN` unit tokens work with every `UnitX` function and unit event. |
| [Focus target](docs/api/Focus.md) | `FocusUnit` sets a focus unit, `ClearFocus` clears it, and `PLAYER_FOCUS_CHANGED` fires on each change. The `focus` and `focustarget` tokens work with every `UnitX` function and unit event. |
| [Combat log events](docs/api/Events.md#combat_log_event_unfiltered--combat_log_event-events) | `COMBAT_LOG_EVENT_UNFILTERED` and `CombatLogGetCurrentEventInfo` give each combat event with GUIDs and flags. Damage meters do not need to parse chat text. |
| [Advanced combat log](docs/api/CombatLog.md#combat-log-file-advancedcombatlogging) | `/combatlog` also writes a log in the layout of the Classic Era combat log, with encounters, the health and position of each unit with `advancedCombatLogging`, and an optional [movement file](docs/api/CombatLog.md#movement-file-advancedcombatloggingmovement). |
| [Encounter replay](docs/EncounterReplay.md) | `/replay` plays a recorded log back in 3D: the map, each player in its own gear, each creature, doors and other objects, spell areas on the ground, their moves, casts, auras, health and deaths. [`C_CombatLogReplay`](docs/api/CombatLogReplay.md) gives the same data to addons. |
| [Damage meter](docs/DamageMeter.md) | The retail damage meter. It shows the damage, healing, interrupts, dispels, damage taken and deaths of your group for each fight, and keeps the last 30 fights. [`C_DamageMeter`](docs/api/DamageMeter.md) gives the same totals to addons. |
| [Modern script handlers](docs/api/Frame.md#setmodernscriptargsenable--getmodernscriptargs) | Frame scripts get their values as arguments, for example `OnClick(self, button, down)`. [XML script bodies](docs/api/Frame.md#xml-script-bodies-see-self-and-their-arguments) see `self` and their arguments by name. The `this` / `arg1` globals stay set. |
| [Multi-flavor & conditional TOC](docs/api/AddOns.md#conditional-and-multi-flavor-toc-loading) | Loads addons that ship one folder for many game versions. This includes `<Name>_ClassicAPI.toc` and `<Name>_Turtle.toc`, version lists in `## Interface:`, and conditions on TOC lines and XML file paths. |
| [XML attributes](docs/api/XMLUtil.md#parentkey-in-xml) | Modern XML works. This includes `parentKey`, `parentArray`, `mixin`, `<KeyValues>`, `inherits` with more than one template, `method` and `function` script handlers, and `intrinsic` frame types. Frames, textures, font strings and other widgets also take many new attributes. |
| [Menus and dropdowns](docs/api/XMLUtil.md#menus-and-dropdowns) | The modern menu system: `MenuUtil.CreateContextMenu` and `DropdownButton` build context menus and dropdowns with the retail API. |
| Tooltip line cap | Removes the 30-line limit of `GameTooltip` and every other tooltip made from `GameTooltipTemplate`, so long tooltips keep all their lines. |
| [Addon memory and CPU usage](docs/api/Profiling.md) | `GetAddOnMemoryUsage` gives the Lua memory of each addon. When `scriptProfile` is `1`, the CPU functions give the time of each addon, function, frame and event. |
| [Any texture size](docs/api/Frame.md#texture-size-and-shape) | Textures load at any width and height, not only powers of two. The only limit is the maximum texture size of the graphics card. |

Smaller behavior fixes, such as frame alpha and `SetParent` frame levels, are
in **[docs/api](docs/api/README.md)** with the API that they change.

## Full API reference

You can read the complete reference in three places:

- **[docs/api](docs/api/README.md)** has one page for each system, with an
  index of all functions and events.
- The **[API site](https://brues-code.github.io/ClassicAPI/)** has a search for
  functions, events and cvars.
- `/classicapi search <name>` searches the reference in the game chat.

These pages list one type of entry:
[events](docs/api/Events.md),
[cvars](docs/api/CVars.md),
[macros and slash commands](docs/api/Macros.md),
[key bindings](docs/api/Bindings.md),
[unit tokens](docs/api/NamePlate.md#unit-tokens-nameplaten),
[globals and enums](docs/api/Globals.md),
[console commands](docs/api/Console.md) and
[functions for the login screens](docs/api/Glue.md).

## Installation

Download the prebuilt `ClassicAPI.dll` from the
[latest release](https://github.com/brues-code/ClassicAPI/releases/latest)
(or [build it yourself](#building)). It's loaded with
[VanillaFixes](https://github.com/hannesmann/vanillafixes):

1. Install VanillaFixes if it isn't already.
2. Copy `ClassicAPI.dll` into your game directory.
3. Add `ClassicAPI.dll` to `dlls.txt`.
4. Launch the game with `VanillaFixes.exe`.

The `!!!ClassicAPI`, `ClassicAPI_DebugTools`, `ClassicAPI_EventTrace` and
`ClassicAPI_Replay` addons are *inside* the DLL. You do not download or install them. The
`src/embed/AddOns/` folder in this repository is source code for the DLL.
Do not copy it into your game.

### Make sure that a copy is official

GitHub signs each release of `ClassicAPI.dll`. The signature shows that GitHub
built the DLL from this repository. If you got the DLL from a different place,
for example a launcher or a chat, you can test your copy:

1. Install the [GitHub CLI](https://cli.github.com/).
2. Run `gh auth login` to sign in to GitHub.
3. Open a terminal in the folder that contains the DLL.
4. Run this command:

```
gh attestation verify ClassicAPI.dll --repo brues-code/ClassicAPI
```

If the copy is official, the command shows `Verification succeeded!`. If the
command shows `no attestations found`, do not use the copy. Download the DLL
from the [latest release](https://github.com/brues-code/ClassicAPI/releases/latest).

## Bundled addon: !!!ClassicAPI

The Lua-side companion library lives in
[`src/embed/AddOns/!!!ClassicAPI/`](src/embed/AddOns/!!!ClassicAPI/). It's a 1.12.1 /
Lua 5.0 backport of the modern Blizzard helpers that aren't engine
functions but that consumer code still expects to find as globals —
`CallbackRegistryMixin`, `EventRegistry`, `ColorMixin` + `CreateColor`,
`Item` / `ItemLocation`, `MathUtil`(`Lerp` / `Clamp` / `CreateCounter`),
`TableUtil` (`tCompare`, `MergeTable`, `SafePack`, etc.), `EventUtil`
(`ContinueOnAddOnLoaded` and more), `Event` (`Event.RegisterCallback`,
`Event.RegisterUnitCallback`), `FormattingUtil` (`GetMoneyString`,
`FormatLargeNumber` and more), `FrameUtil`, `DataProvider`, `CircularBuffer`,
`EasingUtil`, `ScriptAnimationUtil`, `Interpolator`, `EnumUtil`, `StringUtil`, `AnchorUtil`,
`GridLayoutUtil`, the layout frame templates (`VerticalLayoutFrame`,
`HorizontalLayoutFrame`, `ResizeLayoutFrame`, `GridLayoutFrame`,
`StaticGridLayoutFrame`), and the retail Settings window (`Settings`,
`SettingsPanel`) with the `InterfaceOptions_AddCategory` functions on
top, and the retail addon list (`AddonList`), which `/addons` and the
AddOn List button of the Settings window open. It also holds the conditional slash commands and
`SecureCmdOptionParse`, the parser that reads `[conditions]` and `@unit`
for them.

**You don't have to install the addon manually** — the DLL embeds
the contents of [`src/embed/AddOns/!!!ClassicAPI/`](src/embed/AddOns/!!!ClassicAPI/) and
registers them with the engine as a synthetic addon on startup, so
the library is always available when the DLL is loaded. It fires
`ADDON_LOADED`, supports `SavedVariables`, and is resolvable by name —
`IsAddOnLoaded("!!!ClassicAPI")`, `GetAddOnInfo("!!!ClassicAPI")`, and
`## Dependencies: !!!ClassicAPI` all work as usual.

**It is intentionally always-on and cannot be disabled.** The library
provides FrameXML-compat fixes that other addons and the DLL's own
features rely on, so leaving it toggleable would let a user (or a
one-off character-select uncheck) silently break them. The DLL
therefore hides it from the character-select AddOns list and
force-enables it every login — so it never appears as a checkbox and
can't be switched off. Being hidden means it's omitted from the
index-based `GetNumAddOns()` / `GetAddOnInfo(i)` enumeration, but every
by-name lookup and dependency reference still resolves normally.

For development, you can put a copy of the addon folder in
`Interface/AddOns/` and add an empty `.classicapi-dev` file to it. The
game then reads the Lua files from that copy, so you can edit them
without a DLL rebuild. Without this file, the game uses the copy with the
newer `## Version:`. The copy is hidden and always enabled, the same as
the embedded addon.

## Lua errors

ClassicAPI replaces the game's Lua error box with a Lua error window. The
window opens when an error occurs. It shows the message, the time, the count,
the stack and the local variables of each error. You can select and copy the
text. The arrow buttons show the previous and the next error. The
**Reload UI** button reloads the interface.

If you use `!BugGrabber` (with BugSack), BugGrabber gets the errors and the
window does not open. If an addon sets its own error handler, the window also
does not open.

| Command | Purpose |
|---------|---------|
| `/luaerrors` (or `/scripterrors`) | Opens or closes the Lua error window. |
| `/luaerrors clear` | Removes all errors from the window. |

## Debug tools

ClassicAPI contains backports of two Blizzard addons: `Blizzard_DebugTools`,
with the name `ClassicAPI_DebugTools`, and `Blizzard_EventTrace`, with the
name `ClassicAPI_EventTrace`. The DLL contains these addons, so you do not
install them. They are not in the AddOns list, and you cannot disable them.

The slash commands are always available. Each addon loads the first time
that you use one of its commands:

| Command | Purpose |
|---------|---------|
| `/dump <expr>` | Shows a Lua value in the chat frame. It shows tables and all return values. Use it to examine the return values of `GetSpellInfo`, `C_Item.GetItemInfoInstant`, and other functions. |
| `/etrace` (or `/eventtrace`) | Opens or closes the event trace window. The window logs each event with its time and its arguments. Move the mouse over an event to see its arguments, and the contents of each table argument. You can search the log, hide events with the filter, and pause the log. `/etrace mark <text>` adds a line of text to the log. |
| `/framestack [showHidden [showRegions]]` (or `/fstack`) | Shows a tooltip with a list of the frames under the cursor. A `-->` mark shows one frame, with its anchors and the file and line that made it. Left Alt and Right Alt move the mark. Ctrl opens the marked frame in the table inspector. Shift shows its texture files. The tooltip also shows the addon that made the marked frame. When `scriptProfile` is `1`, it shows the CPU time of the frame scripts. |
| `/tinspect [expr]` (or `/tins`) | Opens a table inspector on the result of `expr`. With no table, it opens on the frame under the cursor. The window shows the anchors and the fields of the table, grouped by type. You can edit numbers, strings and booleans, filter the lines, and open a child table or frame. |
| `/profiler` (or `/prof`) | Opens the profiler. The profiler shows the Lua memory, the allocations and the CPU time of each addon, frame, event and global function. `/profiler widget` shows a small window with the Lua memory, the frame rate and the addons that use the most. `/profiler reset` sets the counters to zero. CPU times need `scriptProfile` `1`. `/profiler profile on` sets it and reloads the UI. |

## Building

Requires CMake (3.10+) and an MSVC toolchain that can target 32-bit Windows.
WoW.exe is x86, so the DLL must be built as Win32; an x64 build will not
load.

```powershell
git submodule update --init --recursive   # fetches MinHook, unordered_dense, rapidjson
cmake -B build -A Win32
cmake --build build --config Release
```

The output is `build/Release/ClassicAPI.dll`.

To stamp a version into `CLASSIC_API_VERSION`, pass `-DCLASSICAPI_TAG=vX.Y.Z`
at configure time; the value exposed to Lua will be `X*10000 + Y*100 + Z`.

## License

GPL v3 or later. See the headers in `src/` for the full notice.
