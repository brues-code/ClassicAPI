# Macros

Macro features: the `/cast` and `/use` commands with `[conditions]`, the
`#showtooltip` and `#show` directives, and extensions to how the engine
reads cast lines. Macro authors get them once `ClassicAPI.dll` is loaded.

## `/cast` and `/use`

Both commands accept `[conditions]` and a `@unit` target. The first clause
that matches gives the value. See
[`SecureCmdOptionParse`](Frame.md#securecmdoptionparseoptions--quiet) for the syntax and
the list of conditions.

```
/cast Frostbolt
/cast [mod:shift] Frostbolt; Fireball
/cast [@player] Renew
/cast [@mouseover,help] Flash Heal; Flash Heal
/use Healthstone
/use 13
/use 0 1
```

The value is read in this order:

- `bag slot` (for example `0 1`) uses the item in that bag slot.
- A number from 1 to 19 uses the item equipped in that inventory slot.
- `item:N`, or a pasted item link, uses that item by ID.
- The name of an item that you carry uses that item. An item name wins
  over a spell name.
- Every other value is cast as a spell. A number is a spellID
  (`/cast 5019`), see
  [Numeric spellIDs](#numeric-spellids-in-cast-and-castspellbyname).

A `!` in front of a spell name starts the spell but never turns it off. Use
it for the abilities that toggle: auto-repeat shots (Shoot, Auto Shot) and
the self-buffs (stance, aspect, seal, form, tracking). If the ability is
already on, the line does nothing, so you can press the button again without
stopping it.

```
/cast !Shoot
/cast !Auto Shot
/cast [@focus] !Auto Shot
/cast !Battle Stance
```

With a `@unit` target other than `target`, a spell is cast on that unit
through [`C_Spell.CastAtUnit`](Spell.md#c_spellcastatunitspellidorname-unit--placegroundspell), and the
item is used on that unit. `[@player]` uses the item on yourself. This works
for an item named by `bag slot` or by inventory slot as well as by name.

`/use` always uses the item. Clicking a bag slot sells the item while a
merchant window is open, and repairs it under the repair cursor, but the
command does neither.

`[@cursor]` places a ground-target spell or item at the position under your
mouse, through
[`C_Spell.CastAtCursor`](Spell.md#c_spellcastatcursorspellidorname) and
[`C_Item.UseAtCursor`](Item.md#c_itemuseatcursoritem). A spell or item with no
ground effect is cast or used normally.

`[@unit]` places a ground-target spell or item at the position of that unit,
for example `[@player]` at your own feet or `[@mouseover]` at the unit under
your mouse. A spell or item with no ground effect is cast or used on the unit.

```
/cast [@cursor] Blizzard
/cast [@mouseover,exists][@cursor] Blizzard
/use [@cursor] item:4390
/use [@player] item:4390
```

`/use` is `/cast` under a second name. Each client language has its own
command names next to the English ones (for example `/benutzen` on a German
client).

If SuperCleveRoidMacros is loaded, it handles `/cast` lines that contain
conditions and all `/use` lines. Plain `/cast Name` lines still go through
ClassicAPI.

## `/castsequence`

Casts one action from a list, and moves to the next one each time a cast
succeeds. The list is separated by commas and takes the same
`[conditions]` and `@unit` syntax as `/cast`.

```
/castsequence Insect Swarm, Moonfire, Wrath
/castsequence [@focus] Insect Swarm, Moonfire, Wrath
/castsequence reset=combat Immolate, Corruption, Shadow Bolt
```

Each step is read the same way a `/cast` value is, so a step can name a
spell, an item you carry, a `bag slot`, or an inventory slot. A step that
names an item you can equip, and are not wearing, equips it instead of
using it.

The sequence moves on only when a cast succeeds. A cast that fails or is
interrupted leaves the sequence where it is, so the next press tries the
same step again. A step that names nothing castable is stepped past.

`reset=` restarts the sequence. It takes one or more of these, joined by
`/`:

| Value | Restarts when |
|---|---|
| `target` | Your target changes. |
| `combat` | You leave combat. |
| `shift`, `ctrl`, `alt` | You press the button with that key held. |
| A number | That many seconds pass without a press. |

```
/castsequence reset=target/3 Rend, Thunder Clap
```

The sequence is keyed by its text. Two macros with the same list share one
position and advance together, and the same list in one macro on two action
bars is one sequence.

With [`#showtooltip`](#showtooltip-and-show), the action button follows the
step the sequence is on.

## `/castrandom` and `/userandom`

Casts one action picked at random from a comma-separated list. Both names
are the same command, the way `/use` is `/cast` under a second name, so
either one casts a spell or uses an item.

```
/castrandom Moonfire, Starfire, Wrath
/userandom [@player] Healing Potion, Rejuvenation Potion
```

The pick is held until a cast succeeds. A cast that fails or is interrupted
keeps the same pick, so the next press tries that action again rather than
picking another one.

The action button shows the first action in the list: its icon, cooldown and
usable state, and with [`#showtooltip`](#showtooltip-and-show) its tooltip.
Name a value on the `#showtooltip` line to show a different one:

```
#showtooltip Starfire
/castrandom Moonfire, Starfire, Wrath
```

## More commands with `[conditions]`

These commands take the same `[conditions]` and `@unit` syntax as `/cast`.
Each client language has its own command names next to the English ones.

**Targeting.** `@unit` sets what is acted on. A value that is not a unit
token is matched against character names, nearest first, by the start of
the name.

| Command | Does |
|---|---|
| `/target` | Targets a unit or a name. |
| `/targetexact` | Targets only a full name match. |
| `/cleartarget` | Drops the target. |
| `/targetlasttarget` | Targets your previous target. |
| `/targetlastenemy` | Targets your previous enemy. |
| `/targetenemy` | Steps through nearby enemies. |
| `/targetfriend` | Steps through nearby friendly units. |
| `/targetenemyplayer` | Steps through nearby hostile players. |
| `/targetfriendplayer` | Steps through nearby friendly players. |
| `/targetparty` | Steps through your party. |
| `/targetraid` | Steps through your raid. |
| `/assist` | Targets what another unit has targeted. |
| `/follow` | Follows a unit. |
| `/focus` | Sets your focus to a unit token or to the name of a group member. With no value, it uses your target. |
| `/clearfocus` | Clears your focus. |
| `/startattack` | Starts auto-attack on your target, or on the unit that you give. |
| `/stopattack` | Stops auto-attack. |

The stepping commands treat their value as a reverse flag, so
`/targetenemy [mod:shift] 1` steps backwards while shift is held.

```
/target [@mouseover,harm] [] Bob
/targetexact Bobby
/assist [@focus]
/cleartarget [dead]
```

**Casting and player state.**

| Command | Does |
|---|---|
| `/stopcasting` | Stops the current cast. |
| `/stopmacro` | Stops the rest of the macro. |
| `/cancelaura` | Removes one of your buffs by name. |
| `/cancelform` | Leaves your current shapeshift form. |
| `/dismount` | Dismounts you. |

```
/cancelaura Power Word: Shield
/cancelform [stance:1]
/stopcasting [mod:alt]
```

`/stopmacro` stops the macro that is running it. The lines after it do not
run. A line that runs a second macro is not affected: a `/stopmacro` in that
second macro stops the second one, and the first one goes on.

```
/cast Moonfire
/stopmacro [mod:shift]
/cast Wrath
```

**Equipment.** `/equip` takes an item name, and `/equipslot` takes an
inventory slot number from 1 to 19 followed by an item name.

```
/equip Thunderfury
/equipslot 16 Thunderfury
```

`/equipset` takes the name of an equipment set.

**Action bars.** `/changeactionbar` takes a page from 1 to 6.
`/swapactionbar` takes two pages and moves to whichever one you are not on.

```
/changeactionbar 2
/swapactionbar 1 2
```

**Buttons.** `/click` takes the frame name of a button and clicks it. A second
word gives the mouse button.

```
/click MyAddonButton
/click [mod:shift] MyAddonButton RightButton
```

**Pet.** `/petattack`, `/petfollow`, `/petstay`, `/petpassive`,
`/petdefensive` and `/petaggressive` take conditions only.
`/petautocaston`, `/petautocastoff` and `/petautocasttoggle` take a pet
spell name.

```
/petattack [harm]
/petautocaston Growl
/petfollow [@player,noharm]
```

`/petattack` always sends the pet at your current target. Conditions still
decide whether it runs, so `/petattack [@mouseover]` cannot aim at your
mouseover.

## `#showtooltip` and `#show`

Put `#showtooltip` in a macro, usually on the first line. The action button then shows
the spell or item that the macro is about: its tooltip, cooldown, usable
state, count, range, and auto-repeat highlight. If the macro icon is the
question mark, the button, the macro window, and the cursor while you drag
the macro also show the icon of that spell or item. The icon selector still
shows the question mark, because that is the icon the macro keeps. `#show`
does the same, but keeps the macro name as the tooltip.

```
#showtooltip
/cast Frostbolt

#showtooltip [mod:shift] Frostbolt; Fireball
/cast [mod:shift] Frostbolt; Fireball

#showtooltip Healthstone
/use Healthstone

#showtooltip spell:1539
/cast 1539

#showtooltip
/cast !Shoot

#show 13
/use 13
```

- `#showtooltip <value>` shows that value. The value takes the same forms
  as `/cast`: a spell name, a spellID, an item name, `item:N`, an item
  link, an inventory slot (`1` to `23`), or `bag slot`. It also takes `spell:N`, which
  names a spell by ID and nothing else, and `equipset:<name>`, which names an
  equipment set as an `/equipset` line does. It accepts the same
  `[conditions]`. An item that you carry wins over a spell of the same
  name, as in `/cast`. A spell name can carry the `!` prefix, and the
  button shows that spell.
- A spell you name by ID shows even when you have not learned it. The icon
  and the tooltip come from the spell itself, so `#showtooltip spell:1539`
  and `#showtooltip 1539` both show spell 1539. The button is still greyed
  out, because you cannot cast it. This applies to a value the directive
  names itself. The bare form below reads your `/cast` lines, and a spell
  there resolves only as far as the cast does.
- An item named by ID shows even when you carry none of it, since the icon
  and tooltip come from the item itself. An item named by name has to be on
  you or equipped for the button to find it.
- `#showtooltip` with no value reads the action lines of the macro, in
  order, up to the first line without conditions. It shows the first line
  whose clause matches. The line without conditions is the default. The
  action lines are `/cast`, `/use`, `/castsequence` (the step it is on),
  `/castrandom` and `/userandom` (the first entry), `/equip` and
  `/equipslot` (items only), and `/equipset`.
- An `/equipset` line shows the equipment set with exactly that name. The
  name must match the case of the set name. The icon is the icon of the set,
  and with `#showtooltip` the tooltip is the tooltip of the set. If no set
  has that name, the button is greyed out.
- `#showtooltip none` or `#show none` shows nothing. The button keeps the
  macro's own icon and name, and has no cooldown or usable state.
- Conditions are evaluated again when a modifier key, your target, your
  mouseover unit, or your combat state changes, and about five times per
  second otherwise. So the button follows `[mod:...]`, `[combat]`,
  `[@target,harm]` and the other conditions.
- If no clause matches, the button shows the macro's own icon and name. A
  group that only names a unit (`[@mouseover]`) matches only while that unit
  exists, so `[@mouseover] Rejuvenation` alone shows `?` with nothing under
  the cursor, and `[@mouseover][] Rejuvenation` shows the spell and casts on
  your target instead. If the value names a spell by name that you do not
  know, nothing shows. Name it by ID to show it anyway.
- The unit of the clause that matched (`[@focus]`, `[target=party1]`) is the
  unit for the button's range check. `IsActionInRange` then tells whether that
  unit is in range, not whether your target is. With no unit in the clause, the
  range check uses your target.

A macro without `#showtooltip` or `#show` works the same way as `#show`
with no value. If its icon is the question mark, it shows the icon of its
first action, and its button follows that action's cooldown, count and
usable state. The tooltip stays the macro name.

Lines that start with `#` are comments. They never run, and they never
reach chat.

[`GetMacroSpell`](#getmacrospellmacroslot) and
[`GetMacroItem`](#getmacroitemmacroslot) return what the directive resolved
to.

If SuperCleveRoidMacros is loaded, it controls macro display, and ClassicAPI
does not evaluate `#showtooltip`. A build that hands its own results over
through
[`C_Macro.SetMacroDisplay`](#c_macrosetmacrodisplaymacroslot-value--unit) keeps
`#showtooltip` working for the macros it does not claim.

A macro that names a condition
[`SecureCmdOptionParse`](Frame.md#securecmdoptionparseoptions--quiet) does not know
belongs to another macro addon. Its conditions decide what the macro does,
and ClassicAPI cannot evaluate them, so the button stays as the engine left
it. The addon that owns those conditions can still drive the button through
`C_Macro.SetMacroDisplay`. Nothing is printed about the condition: the macro
works, and the player has nothing to correct. An edit to the macro tests the
conditions again.

## Numeric spellIDs in `/cast` and `CastSpellByName`

Pure-numeric input is now accepted anywhere a spell name would be:

```
/cast 5019                     -- in a macro line; casts Shoot if known
CastSpellByName("5019")        -- same effect from Lua / /run / chat
```

The spell ID changes to the spell name in your client's language. Then the
cast works the same as a cast by name:

- You must know the spell.
- Action-bar UIs see the cast as if you had typed the name.
- Macros that contain `/cast 5019` get tagged with the right spellID, so
  `IsCurrentAction(slot)` and `IsAutoRepeatAction(slot)` work for the
  macro slot.

| Input        | Outcome                                                |
|--------------|--------------------------------------------------------|
| `/cast 5019` | Casts Shoot if you know it (any rank, highest known)   |
| `/cast 1234` | Falls through as "unknown spell," same as `/cast Foo`  |
| `/cast Shoot`| Unchanged — names still work                           |
| `/cast 5019(Rank 1)` | Falls through — rank suffix with a numeric stem isn't supported (use the name form if you need a specific rank) |

Numeric IDs work everywhere the game accepts a spell name: `/cast`,
`/castsequence` aliases, `CastSpellByName`, and macro tagging. Input with
other characters after the number is treated as a normal name.

## `CastSpellNoToggle` as a macro cast line

Putting `CastSpellNoToggle("Shoot")` in a macro body now tags the
macro with Shoot's spellID the same way `/cast Shoot` or
`CastSpellByName("Shoot")` would. Without this, the macro casts
correctly but the macro parser doesn't know to associate the
slot with any spell — so action-bar UIs that call
`IsCurrentAction(slot)` / `IsAutoRepeatAction(slot)` (pfUI's
actionbar, ShaguTweaks, etc.) never light up the slot.

Recognized forms in a macro body:

```
CastSpellNoToggle("Shoot")        -- by name (string)
CastSpellNoToggle("Cat Form")     -- shapeshift / aspect / stance all tag the same way
CastSpellNoToggle(5019)           -- by spellID
```

The engine's first-match-wins rule still applies — if your macro is:

```
/cast Wand
CastSpellNoToggle("Shoot")
```

…the macro is tagged with Wand. A `CastSpellNoToggle` line counts only
when the macro has no other cast line.

Macro tagging happens at macro edit/save time. Existing macros need
to be opened in the Macro UI and re-saved once after dropping in the
new DLL to pick up the new parser behavior.

## `StopMacro()`

Stops the macro body that is running right now. The lines after the call do
not run. This is what [`/stopmacro`](#more-commands-with-conditions) calls
once its conditions pass.

```lua
StopMacro()
```

The call applies to the macro that is running it. If a macro line runs a
second macro, a `StopMacro` in that second macro stops the second one only,
and the first one goes on. A call made while no macro is running does
nothing, and leaves nothing behind for the next macro you press.

## `RunMacro(macro [, button])`

Runs a saved macro. Each line runs as a line of
[`RunMacroText`](#runmacrotexttext--button) runs. `macro` is the index or the
name of the macro.

```lua
RunMacro(1)
RunMacro("MyMacro", "RightButton")
```

| Argument | Type | Description |
|---|---|---|
| `macro` | number or string | The index or the name of the macro. A numeric string (`"3"`) is an index. |
| `button` | string (optional) | The button that the macro runs with. [`GetRunningMacroButton()`](#getrunningmacrobutton) returns it, and `[button:N]` tests it. |

If no macro has this index or name, the function does nothing. While the
macro runs, [`GetRunningMacro()`](#getrunningmacro) returns its index.

## `RunMacroText(text [, button])`

Runs `text` as a macro. Each line runs as a line of a saved macro runs: a
slash command runs, and any other line goes to chat. `#` lines are skipped,
and [`/stopmacro`](#stopmacro) stops the lines after it.

```lua
RunMacroText("/target Hogger\n/cast Fireball")
RunMacroText("/cast [button:2] Frost Nova; Fireball", "RightButton")
```

| Argument | Type | Description |
|---|---|---|
| `text` | string | The macro text. Separate the lines with `\n`. The first 1023 bytes are used. |
| `button` | string (optional) | The button that the macro runs with. [`GetRunningMacroButton()`](#getrunningmacrobutton) returns it, and `[button:N]` tests it. |

If `text` is not a string or a number, the function raises the error
`Usage: RunMacroText("text" [, "button"])`.

## `GetRunningMacro()`

Returns the index of the saved macro that is running now. Returns `nil` when
no macro is running, and while a [`RunMacroText`](#runmacrotexttext--button)
text runs, because that text is not a saved macro.

```lua
macroIndex = GetRunningMacro()
```

If a macro line runs a second macro, the function returns the index of the
second macro while it runs. Then it returns the index of the first macro
again.

## `GetRunningMacroButton()`

Returns the button that the running macro was started with, or `nil`.

```lua
button = GetRunningMacroButton()
```

| Started by | Button |
|---|---|
| [`RunMacro(macro, button)`](#runmacromacro--button) | `button` |
| [`RunMacroText(text, button)`](#runmacrotexttext--button) | `button` |
| A [secure button](Frame.md#framesetattributename-value--framesetattributenohandlername-value--frameclearattributename--framegetattribute) with the `macro` type | The clicked button, for example `"RightButton"` |
| A key bound with `SetBindingMacro` | `"LeftButton"` |
| An action bar button | `nil` |

If a macro line runs a second macro, the function returns the button of the
second macro while it runs. Then it returns the button of the first macro
again.

## Macro names in `GetMacroInfo` / `EditMacro` / `PickupMacro` / `DeleteMacro`

The four take a macro name wherever they take an index. A name matches the
macro that `GetMacroIndexByName` finds. An unknown name is treated like an
index with no macro, so code can clear macros that may not exist:

- `GetMacroInfo` returns nils.
- `PickupMacro` and `DeleteMacro` do nothing.
- `EditMacro` changes no macro. It returns the index of the first empty
  macro slot, or 0 when all slots are full.

```lua
DeleteMacro("MyScratchMacro")              -- no error if it doesn't exist
local name, texture, body = GetMacroInfo("MyMacro")
PickupMacro("MyMacro")
```

Numbers and numeric strings (`"3"`) are still indexes.

## `GetMacroBody(macro)`

Returns the text of a macro. `macro` is the macro's index or its name.
If no macro is there, the function returns nothing.

```lua
/dump GetMacroBody(1)
/dump GetMacroBody("MyMacro")
```

## `GetMacroSpell(macroSlot)`

Returns `(name, rank, spellID)` for the spell that a macro shows. When the
macro has a [`#showtooltip` or `#show`](#showtooltip-and-show) directive,
this is the spell that the directive resolved to. Otherwise it is the spell
that the first `/cast` / `/castsequence` / `CastSpellByName(...)` line
resolves to. Returns nothing when the macro slot is empty, the macro has
no cast, the shown value is an item, or the name does not resolve to a
spell that the player knows.

```lua
-- macro slot 1's body: "/cast Fireball(Rank 5)"
local name, rank, id = GetMacroSpell(1)
-- name = "Fireball", rank = "Rank 5", id = 25306

-- macro slot 2's body: "/cast Fireball"  (no explicit rank)
local name, rank, id = GetMacroSpell(2)
-- name = "Fireball", rank = "Rank 5", id = 25306  (the highest known rank)

-- macro slot 3's body: only /script lines or no cast
GetMacroSpell(3)
-- (no returns)
```

`CastSpellNoToggle("<name>")` macros are also recognized. As the
[`CastSpellNoToggle`](#castspellnotoggle-as-a-macro-cast-line) section
describes, they get the same spellID that a `/cast` line gets, so
`GetMacroSpell` sees them too.

> **Re-save existing macros once after dropping in the DLL.** The
> spellID cache is populated at edit time. Macros that existed
> before ClassicAPI loaded (or that use `CastSpellNoToggle` and were
> last edited without ClassicAPI) have a stale `0` cache. Open them
> in the Macro UI and click Okay to update the cache.

## `GetMacroItem(macroSlot)`

Returns `(name, link)` for the item that a macro shows: the item its
[`#showtooltip` or `#show`](#showtooltip-and-show) line resolved to, or else
its first action line. Returns nothing when the macro shows a spell or
nothing. If you carry the item, the name and the link are those
of your item, with its suffix and enchant.

```lua
-- macro slot 4's body: "#showtooltip Healthstone" then "/use Healthstone"
local name, link = GetMacroItem(4)
-- name = "Major Healthstone", link = "|cffffffff|Hitem:9421:0:0:0|h[Major Healthstone]|h|r"
```

## `SetMacroSpell(macro, spell [, target])` / `SetMacroItem(macro, item [, target])`

Sets the spell or the item that a macro's action button shows. The button
then follows it, as for a [`#showtooltip`](#showtooltip-and-show) value: icon,
cooldown, count, usable state and range.

```lua
SetMacroSpell("Heal", "Flash Heal", "focus")   -- show Flash Heal, range to focus
SetMacroItem(3, "Hearthstone")                 -- show the Hearthstone
```

| Argument | Type | Description |
|---|---|---|
| `macro` | number or string | The macro's index, or its name. |
| `spell` | string | `SetMacroSpell` only. A spell in your spellbook, by name, with an optional `(Rank N)`. |
| `item` | string | `SetMacroItem` only. An item you carry, by name, or `item:N` or an item link. |
| `target` | string (optional) | A unit token or a name. The button's range check uses this unit in place of your target. |

Both functions return `1` when they find the spell or the item. If they do
not find it, they return `nil`, and the button is greyed. If no macro has that
index or name, they return nothing.

The setting stays until you edit the macro, or until the interface reloads.
Then the macro shows what its own lines resolve to again. The unit of
`target` is found when you call the function. If that unit goes away, the
button has no range state.

If `spell` or `item` is not a string or a number, the function raises the
error `Usage: SetMacroSpell(macro, spell [,target])` or
`Usage: SetMacroItem(macro, item [,target])`.

## `GetMacroIcons` / `GetMacroItemIcons` / `GetLooseMacroIcons` / `GetLooseMacroItemIcons`

A 4-function append-to-table icon enumeration
surface. Each takes a Lua table as its only argument and appends icon
basenames; returns nothing (mutation is the contract).

```lua
local spellList, itemList = {}, {}

-- Modern's canonical call order (mirrors IconDataProvider.lua):
GetLooseMacroIcons(spellList)
GetLooseMacroItemIcons(itemList)
GetMacroIcons(spellList)
GetMacroItemIcons(itemList)

-- spellList now has `Ability_*` / `Spell_*` basenames;
-- itemList now has `INV_*` basenames.
```

The split is `loose` (icons you dropped into `Interface\Icons\` on
disk) vs `mpq` (icons that ship inside the game's MPQ archives),
crossed with `Spell` (basenames that start with `Ability_` or
`Spell_`) vs `Item` (basenames that start with `INV_`).

**Quirk worth noting**: `GetMacroIconInfo(i)` lists only the
`Ability_*` and `Spell_*` icons, plus the question-mark icon
(`INV_Misc_QuestionMark`), which is always entry 1. A macro needs that
icon for `#showtooltip` to show the spell or item icon. The archives hold thousands of
`INV_*` icons that it never shows. These four functions do return
them, so `GetMacroItemIcons` gives you the item icons that
`GetMacroIconInfo` cannot reach.

An `INV_*` file that you put in `Interface\Icons\` yourself is
different: `GetMacroIconInfo` does list it, after a restart of the
client.

Each appended entry is the uppercase basename stripped of the
`Interface\Icons\` prefix and any `.blp`/`.tga` extension (e.g.
`"INV_SWORD_25"`, `"ABILITY_KICK"`). Callers concat the prefix
themselves before `texture:SetTexture(...)`. Output is alphabetically
sorted within each function (sorted lazily on first read).

Capture-time dedup ensures each unique basename only appears once
per source/prefix combination even though most files flow through
multiple scan callbacks. There is **no cross-dedup** between loose
and mpq, or between spell and item (a file that exists both as a loose
drop-in and inside an MPQ will appear in both the loose and mpq lists).

The legacy globals `GetNumMacroIcons` / `GetMacroIconInfo`
remain available.

## `C_Macro.CreateMacro` / `C_Macro.EditMacro`

These functions create or edit a macro. You give the icon as a texture
string — a full `Interface\Icons\<name>` path or a bare `<name>`
basename — instead of a `GetMacroIconInfo` index.

```lua
C_Macro.CreateMacro(name, iconTexture, body, isCharacterMacro) -> index
C_Macro.EditMacro(index, name, iconTexture, body) -> index
```

Why this exists: the stock `CreateMacro` / `EditMacro` globals take an
icon index into the `GetMacroIconInfo` list. That list does not include
`INV_*` item icons. As a result, the stock API cannot set an item icon,
even though the engine stores and shows it correctly. These two functions
write the icon basename directly. Any texture under `Interface\Icons\`,
including an item icon, can be saved.

`CreateMacro(name, iconTexture, body, isCharacterMacro)`:
- `name` — the macro name. This argument is necessary.
- `iconTexture` — a string, for example `"INV_Sword_25"` or
  `"Interface\\Icons\\INV_Sword_25"`. The function removes the
  `Interface\Icons\` prefix, and adds it again when a caller reads the
  icon. A nil value sets no icon.
- `body` — the macro text. A nil value sets an empty body.
- `isCharacterMacro` — a true value puts the macro in the per-character
  tab. A false or nil value uses the general tab.
- The function returns the 1-based index of the new macro. It returns nil
  when the list is full (18 macros per tab).

`EditMacro(index, name, iconTexture, body)`:
- `index` — a 1-based slot number or a macro name.
- `name` / `iconTexture` / `body` — a nil argument keeps that field
  unchanged.
- The function returns the 1-based index of the macro. It returns nil when
  `index` does not match a macro that exists.

```lua
-- item icon that legacy CreateMacro cannot set:
local i = C_Macro.CreateMacro("Bag", "INV_Misc_Bag_08", "/say hi", false)
-- change only the icon; name and body stay:
C_Macro.EditMacro(i, nil, "INV_Potion_51", nil)
-- edit by name:
C_Macro.EditMacro("Bag", nil, nil, "/wave")
```

The `iconTexture` argument must be a string. `CreateMacro` reads a number
as no icon. `EditMacro` reads a number as no change. For the numeric-index
path, use the legacy globals.

The legacy `CreateMacro` / `EditMacro` globals do not change. They stay
index-only. String-icon callers use the `C_Macro` namespace instead.
Edits persist across sessions, the same as edits in the Macro UI.

## `C_Macro.GetMacroIcon(macroSlot)`

Returns the icon the macro currently shows, as `Interface\Icons\<name>`.
Returns nothing when the slot is empty.

```lua
C_Macro.GetMacroIcon(1)   -- "Interface\\Icons\\Spell_Nature_Rejuvenation"
```

This is the icon on the action button: the spell's or item's when the macro
[shows one](#showtooltip-and-show) and the macro's own icon is the question
mark, and the macro's own icon otherwise.

`GetMacroInfo` returns the icon the macro stores, which is the icon its icon
selector edits. Use this function when you want the icon a macro shows, and
`GetMacroInfo` when you want the one the player picked.

## `C_Macro.SetMacroDisplay(macroSlot, value [, unit])`

Tells the client what a macro is about, so the action button shows it. For
an addon that parses macros itself and wants the button to follow, instead
of replacing `GetActionTexture`, `GetActionCooldown`, `IsUsableAction` and
the rest in Lua.

```lua
C_Macro.SetMacroDisplay(1, "Frostbolt")                -- show this
C_Macro.SetMacroDisplay(1, "Flash Heal", "mouseover")  -- show this, range to the mouseover
C_Macro.SetMacroDisplay(1, false)                      -- mine, nothing matched, show ?
C_Macro.SetMacroDisplay(1, nil)                        -- released, `#showtooltip` resumes
```

`macroSlot` is the macro index, the same one
`GetMacroInfo` and
[`GetMacroSpell`](#getmacrospellmacroslot) take. `value` takes every form a
[`#showtooltip`](#showtooltip-and-show) value takes: a spell name or ID,
`spell:N`, an item name, `item:N`, an item link, an inventory slot,
`bag slot`, or `equipset:<name>`. An item you carry wins over a spell of the
same name, as in `/cast`. A spell you name by ID shows even when the player
has not learned it, the same as a directive that names its own value.
`equipset:PvP` shows the equipment set named `PvP`, as an `/equipset PvP`
line does.

Returns `true` when the value named a spell, an item, or an equipment set.

**The range unit.** `unit` is optional. It names the unit that the button's
range check uses in place of your target. Usually it is the `[@unit]` of the
clause that your parser matched. It takes any unit token or GUID string that
`UnitExists` takes, for example `"mouseover"`, `"focus"` or
`"party2target"`. If you give no `unit`, or `nil`, the range check uses your
target.

The client finds the unit again each time it checks the button's range. So
if `"mouseover"` moves to a different unit, the range follows it with no new
call. The same is true for `"focus"`, `"target"` and every other token. This
is different from the `target` of
[`SetMacroSpell`](#setmacrospellmacro-spell--target--setmacroitemmacro-item--target),
which is found once, when you call it.

If the token points at no unit at that time, for example `"mouseover"` with
nothing under the cursor, the range check uses your target. If the unit is
too far away for the client to see it, for example a party member in another
zone, the button has no range state.

The function ignores `unit` when `value` is `false`, `nil` or an empty
string, because the macro then aims at nothing. A call with the same `value`
and a different `unit` changes the unit. If `unit` is not a unit token, it
names no unit, and the range check uses your target as above.

**What the button picks up.** The spell is written where the client keeps
each macro's spell, which is the field its own buttons read. So cooldown,
range, usable, out-of-mana greying, the current-cast highlight and
auto-repeat all follow, with no function replaced. The count, cooldown and
consumable state for an item follow too. The tooltip follows only when the
macro has a `#showtooltip` line. A macro with `#show`, or with no
directive, keeps its own name as the tooltip. The icon appears on the action
button, on the cursor while you drag the macro, and in the macro window.
[`C_Macro.GetMacroIcon`](#c_macrogetmacroiconmacroslot) reads it back.

The icon replaces the macro's own only when that is the question mark, which
is the same rule `#showtooltip` follows. A macro with a chosen icon keeps it.

**Call it whenever your answer changes.** Nothing is re-evaluated for you,
except the unit that a `unit` token points at. The value stands until you publish another, and it survives the client
re-reading the macro, so an edit elsewhere cannot quietly replace it.

Publishing takes the macro over: `#showtooltip` is not parsed for it while
you hold it, and `nil` gives it back.

> **For macro addons that currently take over the action bar.** ClassicAPI
> stands down from macro display entirely when SuperCleveRoidMacros is
> loaded, since it owns the bar with its own conditionals. A build that
> drives this instead sets `CleveRoids.ClassicAPIMacroDisplay = true`, which
> lifts that. Ownership is then per macro: published ones show what you
> published, and ones you do not claim fall back to `#showtooltip`. Forks
> that do not set the flag keep the old all-or-nothing behavior, so an
> older one cannot end up fighting for the same buttons.
