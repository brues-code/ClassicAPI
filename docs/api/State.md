# State

Player movement / visibility state queries, as no-arg globals.

## `IsMounted()`

Returns `true` if the player is currently mounted, `false` otherwise.

```lua
if not IsMounted() then
    CastSpellByName("Summon Dreadsteed")
end
```

## `Dismount()`

Dismisses the player's currently summoned mount. No-op when the
player isn't mounted.

```lua
if IsMounted() then Dismount() end
```

The function finds the mount aura (aura `78`) on the player and cancels
it, as [`C_Spell.CancelSpellByID`](Spell.md#c_spellcancelspellbyidspellid--cancelspellbynamename)
does. After the server processes the cancel, `IsMounted()` returns
`false`.

## `IsStealthed()`

Returns `true` if the player is currently in Stealth (Rogue) or
Prowl (Druid), `false` otherwise.

A mounted player is never reported as stealthed. The function is not
tested in Druid shapeshift forms. If you find a false positive there,
file an issue.

```lua
if IsStealthed() then
    -- defer the spell that would break stealth
end
```

## `IsFalling([unit])`

Returns `true` if the unit is in the air from a jump or a fall. Without
`unit`, the function uses you. Returns `false` for a unit that is not in
view.

```lua
if not IsFalling() then
    -- safe to bind ground-targeted spell
end
```

## `IsSwimming([unit])`

Returns `true` if the unit swims. Without `unit`, the function uses you.
Returns `false` for a unit that is not in view.

```lua
if IsSwimming() then
    -- breath bar logic, mount-failure suppression, etc.
end
```

## `IsIndoors()`

Returns `1` if you are inside a building, a cave, or an instance interior,
and `nil` at other times. It also returns `nil` before you enter the world.

The value changes when you go through the entrance of an interior. It does
not follow the zone or subzone, so you can be indoors and outdoors in the
same subzone. It uses the same test as spells that you can cast only indoors
or only outdoors, for example mounts.

`IsIndoors()` does not tell you which view the minimap shows. In some
places, for example Orgrimmar, the minimap shows its indoor view while
`IsIndoors()` returns `nil`. To get the area that the minimap shows, use
[`C_Minimap.GetViewRadius()`](Minimap.md#c_minimapgetviewradius).

The return value is `1` or `nil`, not `true` or `false`. As a result, both
`if IsIndoors()` and `IsIndoors() == 1` work.

```lua
if IsIndoors() then
    -- suppress a mount cast that would just fail
end
```

## `IsOutdoors()`

Returns `1` if you are outdoors, and `nil` at other times. When you are in
the world, it is the opposite of [`IsIndoors()`](#isindoors). Both return
`nil` before you enter the world.

```lua
if IsOutdoors() then
    CastSpellByName("Mount Up")
end
```

## `IsAssistingRitual()`

Returns `true` if the local player is currently clicking a warlock
summoning portal (the channel-on-GameObject state with no castbar
UI, where movement breaks the channel), `false` otherwise.

This is distinct from spell channeling: the function fires for
*participants* who clicked the portal, not the warlock who cast
Ritual of Summoning. The default cast bar does not show this channel,
and `C_Spell.CastingInfo()` returns nothing. Addons that want to react
to the player being committed to a ritual (for example, to warn before
movement) use this function.

The function returns `false` for the warlock who channels the ritual,
and for mining and other casts on game objects.

The game fires `SPELLCAST_CHANNEL_START` / `SPELLCAST_CHANNEL_STOP`
on the portal click, even though there's no castbar — Blizzard's
castbar UI filters out spell ID 698 (Ritual of Summoning),
but the events themselves fire normally. Combine them with this
function for ritual-specific triggers:

```lua
local frame = CreateFrame("Frame")
frame:RegisterEvent("SPELLCAST_CHANNEL_START")
frame:RegisterEvent("SPELLCAST_CHANNEL_STOP")
frame:SetScript("OnEvent", function()
    if event == "SPELLCAST_CHANNEL_START" and IsAssistingRitual() then
        -- player just committed to a ritual portal
    elseif event == "SPELLCAST_CHANNEL_STOP" then
        -- channel ended; was it a ritual?
    end
end)
```

Local-player only. The function can't report state for `target` /
`party*` / etc. Returns `false` when called before the player is in
the world (login screen).

## `IsInGroup()`

Returns `true` if the player is in a party or a raid, `false`
otherwise. Shortcut over
`GetNumPartyMembers() > 0 or GetNumRaidMembers() > 0`.

The optional `groupType` argument is `LE_PARTY_CATEGORY_HOME` (`1`) or
`LE_PARTY_CATEGORY_INSTANCE` (`2`). A battleground group is a home group, so
`LE_PARTY_CATEGORY_INSTANCE` always gives `false`. With no `groupType`, or
with a different value, the function looks at your home group.

```lua
if IsInGroup() then
    SendChatMessage("ready check", "PARTY")
end
```

## `IsInRaid()`

Returns `true` if the player is in a raid, `false` otherwise. A party
gives `false`. The `groupType` argument is the same as for `IsInGroup`.

```lua
local channel = IsInRaid() and "RAID" or "PARTY"
SendChatMessage("ready check", channel)
```

## `GetNumGroupMembers([groupType])`

Returns the number of players in your group. The number includes you. If you
are not in a group, the function returns `0`.

- In a raid, the number is the number of players in the raid.
- In a party, the number is the number of party members plus 1.

`groupType` is `LE_PARTY_CATEGORY_HOME` (`1`) or
`LE_PARTY_CATEGORY_INSTANCE` (`2`). A battleground group is a home group, so
`LE_PARTY_CATEGORY_INSTANCE` always gives `0`. With no `groupType`, or with a
different value, the function counts your home group.
`NUM_LE_PARTY_CATEGORYS` is `2`.

```lua
local size = GetNumGroupMembers()
if size > 0 then
    print("Players in your group: " .. size)
end
```

## `GetMirrorTimerInfo(index)` / `GetMirrorTimerProgress(timer)`

These functions read the state of the mirror timer bars: EXHAUSTION
(fatigue in deep water), BREATH (under water), and FEIGNDEATH.

`GetMirrorTimerInfo(index)` returns the state of one timer slot.
`index` is 1, 2, or 3. Slot 1 is EXHAUSTION, slot 2 is BREATH, and
slot 3 is FEIGNDEATH. If `index` is a different number, the function
returns nothing.

| Return | Type | Meaning |
|--------|------|---------|
| `timer` | string | `"EXHAUSTION"`, `"BREATH"`, or `"FEIGNDEATH"`. `"UNKNOWN"` when the slot is empty |
| `value` | number | The value in milliseconds when the timer started. It does not change while the timer runs |
| `maxValue` | number | The full value in milliseconds |
| `scale` | number | The change of the value for each millisecond. A negative scale drains the bar (`-1` under water). A positive scale fills it |
| `paused` | number | `1` when the timer is paused, else `0` |
| `label` | string | The text of the bar, for example `"Breath"`. When a spell started the timer, the name of that spell |
| `spellID` | number | The spell that started the timer, or `0` |

An empty slot returns `"UNKNOWN"` and `0` for each number.

`GetMirrorTimerProgress(timer)` returns the current value of a timer
in milliseconds. `timer` is a timer name, in any letter case. The
function calculates the value from `value`, `scale`, and the time
since the timer started.

- If the timer is not active, the function returns `0`.
- If the timer is paused, the function returns `value`.
- If `timer` is not a timer name, the function returns `nil`.
- The result can go below `0` or above `maxValue` before the server
  stops or changes the timer.

Both functions already return the new state in a `MIRROR_TIMER_START`
or `MIRROR_TIMER_STOP` handler. When the player leaves the world (a
logout or a loading screen), all slots become empty.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("PLAYER_ENTERING_WORLD")
f:RegisterEvent("MIRROR_TIMER_START")
f:SetScript("OnEvent", function()
    for i = 1, 3 do
        local timer, value, maxValue, scale, paused, label = GetMirrorTimerInfo(i)
        if timer ~= "UNKNOWN" then
            print(format("%s: %d / %d ms (%s)", label, value, maxValue,
                paused == 1 and "paused" or "active"))
        end
    end
end)

-- bar is a StatusBar with SetMinMaxValues(0, maxValue / 1000)
bar:SetScript("OnUpdate", function()
    bar:SetValue(GetMirrorTimerProgress("BREATH") / 1000)
end)
```

## `GetShapeshiftForm([requireForm])`

Returns the stance-bar index of your active form or stance. This is
the same 1-based index that `GetShapeshiftFormInfo(index)` takes.
Returns `0` when no form or stance is active. `GetShapeshiftForm(true)`
is the number that `[stance:N]` and `[form:N]` test.

```lua
local index = GetShapeshiftForm()
if index > 0 and index <= GetNumShapeshiftForms() then
    local icon, name = GetShapeshiftFormInfo(index)
    print("active:", name)
end
```

- The index depends on which forms you know and on their order on the
  stance bar. The same form can have a different index on a different
  character. To identify a form, use
  [`GetShapeshiftFormID()`](#getshapeshiftformid).
- If you are in a form that is not on your stance bar, the result is
  the number of stance-bar spells plus 1.
- If `requireForm` is `true` and you have no shapeshift form, the
  result is `0`, even when a stance-bar spell that is not a form is
  active.

## `GetShapeshiftFormID()`

Returns the player's current shapeshift form as the integer ID from
`SpellShapeshiftForm.dbc`. Returns `0` when the
player isn't shifted.

| Class | Form IDs |
|-------|----------|
| Druid | `1` Cat, `2` Tree, `3` Travel, `4` Aquatic, `5` Bear, `8` Dire Bear, `31` Moonkin |
| Warrior | `17` Battle, `18` Defensive, `19` Berserker |
| Shaman | `16` Ghost Wolf |
| Rogue | `30` Stealth |
| Priest | `28` Shadowform, `32` Spirit of Redemption |

**Turtle WoW** extends the DBC with custom rows that aren't present
on the stock client:

| ID | Name | Notes |
|----|------|-------|
| `9` | Tree of Life Form | Restoration druid endgame form |
| `11` | Swift Travel Form | Mounted-speed travel form |

> **Form numbering is client-specific.** These IDs are the ones this
> client uses — e.g. `3` for Travel; Turtle uses `9` for Tree of Life.
> Other clients number the table differently.
> Don't copy named constants from another addon and expect them to
> match.

```lua
if GetShapeshiftFormID() == 0 then
    CastSpellByName("Cat Form")
end
```

The value is live, so you do not need an event listener.

`GetShapeshiftFormInfo(index)` takes a 1-based bar index.
`GetShapeshiftFormID` gives the form ID directly, so callers can write
`if formID == CAT_FORM` without iterating the bar.

## `CancelShapeshiftForm()`

Cancels the player's current shapeshift form, dropping them back to
caster (or whatever neutral state the class uses). No-op when the
player isn't shifted.

```lua
if GetShapeshiftFormID() ~= 0 then
    CancelShapeshiftForm()
end
```

Covers druid forms (Cat / Bear / Travel / Aquatic / Moonkin / Dire
Bear / Tree of Life), shaman Ghost Wolf, priest Shadowform / Spirit of
Redemption, and rogue Stealth. There is no fixed list of forms. The
function cancels whichever buff gives the active form.

> **Does not cover warrior stances.** Warriors are *always* in a
> stance — the game has no "no stance" state and
> right-clicking the active stance in the stance bar does nothing. The
> server rejects the cancel for stances, so this function is a
> no-op when called as a warrior. Switch stances with the normal stance
> spells instead.

## `GetSheathState()`

Returns the weapon type that the player has drawn. Takes no arguments.
The value is 1-based:

| Value | Meaning |
|-------|---------|
| `1` | None. The weapons are put away. |
| `2` | A melee weapon is drawn. |
| `3` | A ranged weapon is drawn. |

Returns `1` before the player is in the world.

```lua
if GetSheathState() == 3 then
    -- the ranged weapon is out
end
```

`GetSheathState` is the query that matches the built-in
`ToggleSheath()`. To change the state, use `ToggleSheath()`.

## `IsLoggedIn()`

Returns `true` after `PLAYER_LOGIN` fires, also in the handlers of that event.
Returns `false` while the addons load, at login and after `/reload`, and on
the login screens.

```lua
if IsLoggedIn() then
    Initialize()
else
    frame:RegisterEvent("PLAYER_LOGIN")
end
```

## `IsLoggingOut()`

Returns `true` while a logout or quit countdown runs, `false` otherwise.
Takes no arguments.

The value becomes `true` when `Logout()` or `Quit()` starts the countdown.
It becomes `false` when the logout completes, when the player cancels it,
or when the server refuses it. An instant logout (for example, in an inn)
does not set it.

```lua
if IsLoggingOut() then
    CancelLogout()
end
```

## `IsPlayerInWorld()`

Returns `true` when the player is in the world, `false` during a loading
screen. Takes no arguments.

The value becomes `false` at the start of each loading screen (login,
instance or continent change, logout). It becomes `true` again when the
player enters the world, before `PLAYER_ENTERING_WORLD` fires.

```lua
if IsPlayerInWorld() then
    -- safe to read world state
end
```
