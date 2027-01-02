# Events

## `C_EventUtils.IsEventValid(eventName)`

Returns `true` if the named event exists in the engine's event-name table
and can be registered for, `false` otherwise. Useful for addons that gate
code behind feature detection (e.g. registering for events that exist in
some client builds but not others).

```lua
if C_EventUtils.IsEventValid("PLAYER_LOGIN") then ... end   -- true
if C_EventUtils.IsEventValid("NOT_AN_EVENT") then ... end   -- false
```

The result matches what `frame:RegisterEvent` accepts. This includes
events that other loaded DLLs add. For example, on a Turtle WoW client
with SuperWoWhook, `IsEventValid("UNIT_CASTEVENT")` returns `true`. A
callback event that frames cannot register, such as
`TOOLTIP_SHOW_ITEM_COMPARISON`, returns `false`. A value that is not a
string causes an error.

## `C_EventUtils.IsCallbackEvent(eventName)`

Returns `true` when `eventName` is a callback event. The name is not
case-sensitive. A value that is not a string causes an error.

The callback events are `COMBAT_LOG_EVENT`, `COMBAT_LOG_EVENT_UNFILTERED`,
`COMBAT_LOG_EVENT_INTERNAL_UNFILTERED`, `COMBAT_LOG_APPLY_FILTER_SETTINGS`,
`COMBAT_LOG_REFILTER_ENTRIES`, `ENCOUNTER_STATE_CHANGED`, `MINIMAP_PING` and
`TOOLTIP_SHOW_ITEM_COMPARISON`. Only these events accept the event-callback
functions in this section. This client fires the callbacks of
`COMBAT_LOG_EVENT`, `COMBAT_LOG_EVENT_UNFILTERED` and `MINIMAP_PING`. The
other callback events accept callbacks, but they do not fire.

```lua
C_EventUtils.IsCallbackEvent("MINIMAP_PING")   -- true
C_EventUtils.IsCallbackEvent("PLAYER_LOGIN")   -- false
```

## `RegisterEventCallback(eventName, callback)` and `UnregisterEventCallback(eventName, callback)`

`RegisterEventCallback` calls `callback` each time the callback event
fires. It returns `true`. Callbacks run after the `OnEvent` scripts of the
frames that registered the same event.

`callback` is a Lua function, or a container from
[`C_FunctionContainers.CreateCallback`](#c_functioncontainerscreatecallbackfunc).
The callback gets `nil` as its first argument, then the values of the
event. It does not get the event name. An error in a callback goes to the
error handler, as for a frame script.

| Event | Values after the first argument |
|-------|---------------------------------|
| `COMBAT_LOG_EVENT`, `COMBAT_LOG_EVENT_UNFILTERED` | None. Call `CombatLogGetCurrentEventInfo()` in the callback. |
| `MINIMAP_PING` | `unitToken, x, y` |

These causes give an error:

- an event that is not a callback event. The message is
  `RegisterEventCallback Attempt to register unknown event "<name>"`.
- a `callback` that is not a Lua function or a container
  (`invalid callback`).

`UnregisterEventCallback` removes a callback that `RegisterEventCallback`
added. It always returns `true`.

CAUTION: Each call with a plain function makes a new registration. Thus
the same function, registered two times, runs two times. Also,
`UnregisterEventCallback` with a plain function removes nothing. To remove
a callback, register a container and unregister the same container.

```lua
local cb = C_FunctionContainers.CreateCallback(function(_, unit, x, y)
    print(unit, "pinged at", x, y)
end)
RegisterEventCallback("MINIMAP_PING", cb)
UnregisterEventCallback("MINIMAP_PING", cb)
```

A registration or removal that a callback makes takes effect after the
current fire of the event. A reload removes all callbacks.

## `RegisterUnitEventCallback(eventName, callback, unit)` and `UnregisterUnitEventCallback(eventName, callback, unit)`

Register and remove a callback that runs only when the event fires for
`unit`. They work as `RegisterEventCallback` and `UnregisterEventCallback`.
Only `MINIMAP_PING` accepts a unit. `unit` is one unit token. Another event,
or a value that is not a unit token, causes the unknown-event error.

When `MINIMAP_PING` fires, the callbacks without a unit run first. Then the
callbacks for the unit that sent the ping run. The unit is `player`, a
`partyN` token or a `raidN` token.

## `frame:RegisterEventCallback(eventName, cb)` and `frame:RegisterUnitEventCallback(eventName, cb, unit)`

Register a callback that gets the frame as its first argument, then the
values of the event. Both return `true`. The rules for `cb` and for the
event are the same as for the global functions. The error message starts
with the frame name, for example
`MyFrame:RegisterEventCallback(): Attempt to register unknown event "<name>"`.

Frames have no `UnregisterEventCallback` method. `frame:UnregisterEvent(eventName)`
removes the frame callbacks for that event, and `frame:UnregisterAllEvents()`
removes all of them. `frame:IsEventRegistered` does not include callbacks.
A frame that is hidden also gets its callbacks.

```lua
local f = CreateFrame("Frame", "MyFrame")
f:RegisterEventCallback("MINIMAP_PING", function(self, unit, x, y)
    print(self:GetName(), unit, x, y)
end)
f:UnregisterEvent("MINIMAP_PING")   -- removes the callback
```

## `C_FunctionContainers.CreateCallback(func)`

Returns a container for the Lua function `func`. You can register a
container with the event-callback functions, and remove it later. You
can also give it to the `C_Timer` functions as the callback. `func`
must be a Lua function. Another value causes the error
`Usage: C_FunctionContainers.CreateCallback(func)`.

A container has these methods:

- `callback:Invoke(...)` calls `func` with the arguments. It returns no
  value. An error in `func` goes to the error handler. After `Cancel`, it
  does nothing.
- `callback:Cancel()` releases `func`. A cancelled container stays
  registered, but it does not run.
- `callback:IsCancelled()` returns `true` after `Cancel`, and after a
  reload.

You can set your own fields on a container. You cannot replace a method:
`callback.Cancel = nil` causes the error
`Attempted to assign to read-only key Cancel`. Two values are equal only
when they are the same container. You cannot call a container directly.

## `GetFramesRegisteredForEvent(event)`

Returns the frames currently registered for `event`, as multiple return
values (not a table). Returns nothing when no frame is registered or the
event name is unknown.

```lua
local f1, f2 = GetFramesRegisteredForEvent("PLAYER_LOGIN")
for i = 1, select("#", GetFramesRegisteredForEvent("BAG_UPDATE")) do
    local frame = select(i, GetFramesRegisteredForEvent("BAG_UPDATE"))
    print(frame:GetName())
end
```

The result always matches the real registrations, including
registrations for ClassicAPI's custom events. Frames that the game
creates without Lua (nameplates, etc.) come back as normal frame
objects, so `:GetName()` and other methods work. An anonymous frame's
`:GetName()` is `nil`.

## `PLAYER_ENTERING_WORLD` payload (`isInitialLogin`, `isReloadingUi`)

Adds a payload to the otherwise arg-less `PLAYER_ENTERING_WORLD`:

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("PLAYER_ENTERING_WORLD")
f:SetScript("OnEvent", function()
    local isInitialLogin, isReloadingUi = arg1, arg2
    if isInitialLogin then       -- fresh character login (from char-select)
    elseif isReloadingUi then    -- /reload
    else                          -- zone / instance transition
    end
end)
```

- `isInitialLogin` — `true` on a fresh login (including logging out to
  char-select and back in), `nil` otherwise.
- `isReloadingUi` — `true` when the fire is caused by a `/reload`, `nil`
  otherwise.
- Both `nil` on an instance/zone transition.

Delivered as real event args (`arg1`/`arg2`), so positional handlers work
unchanged. Values are `true`→`1` / false→`nil` (event args cannot be
booleans), so `if isInitialLogin then …` reads naturally. Existing handlers
that ignore the args are unaffected.

## `CHAT_MSG_*` arguments `lineID` (`arg11`) and `guid` (`arg12`)

Every `CHAT_MSG_*` event has two more arguments after the usual ten:

- `arg11` — `lineID`. A number that identifies the message. Each message
  gets the next number, and all frames that get the message see the same
  number.
- `arg12` — `guid`. The sender's GUID, in the same format as `UnitGUID`
  (`"0xHHHHHHHHLLLLLLLL"`). It is an empty string `""` when the sender is
  not a player: monster chat, system messages and channel notices. It is
  also `""` for messages from a GM.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("CHAT_MSG_SAY")
f:RegisterEvent("CHAT_MSG_WHISPER")
f:SetScript("OnEvent", function()
    local lineID, guid = arg11, arg12
    if guid ~= "" then
        local _, class = GetPlayerInfoByGUID(guid)
        print(arg2 .. " is a " .. (class or "?"))
    end
end)
```

Use `lineID` when several handlers see the same message and you want to
act on it only one time.

## `PLAYER_TOTEM_UPDATE` event

Fires with `arg1 = totemSlot` (1 Fire, 2 Earth, 3 Water, 4 Air) when the
state of a totem slot changes. This is the companion event to
[`GetTotemInfo`](Totem.md#gettoteminfoslot).

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("PLAYER_TOTEM_UPDATE")
f:SetScript("OnEvent", function()
    local slot = arg1
    local have, name, start, duration, icon = GetTotemInfo(slot)
    -- read the changed slot again
end)
```

The event fires in these cases:

- You drop a totem into the slot.
- The client finds the totem creature, or the name of the totem changes.
  Until then, `GetTotemInfo` returns `nil` for the name.
- The totem goes away: it dies, it expires, you recall it, or it moves
  out of view.

A drop fires on the next frame. Other changes can come up to 250 ms
later.

## `ADDONS_UNLOADING` event

Fires when the interface unloads, right before `PLAYER_LOGOUT`. The
client writes the SavedVariables after both events. Thus a handler can
still change its SavedVariables. The payload is `closingClient`: `true`
when the client quits, `false` for a reload or a logout to the character
screen.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("ADDONS_UNLOADING")
f:SetScript("OnEvent", function(self, event, closingClient)
    MyAddonDB.lastExit = closingClient and "quit" or "logout"
end)
```

## `BAG_UPDATE_DELAYED` event

Fires once in each frame in which one or more `BAG_UPDATE` events
fired, after all of them. The event has no payload. Register for
`BAG_UPDATE_DELAYED` instead of `BAG_UPDATE` to scan the bags one time
in each frame.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("BAG_UPDATE_DELAYED")
f:SetScript("OnEvent", function() RescanMyInventory() end)
```

A trade of 6 stacks fires 12 `BAG_UPDATE` events in one frame. That
frame then fires 1 `BAG_UPDATE_DELAYED`.

- If a `BAG_UPDATE_DELAYED` handler causes a `BAG_UPDATE`, the next
  frame fires `BAG_UPDATE_DELAYED` again.
- A bag that you remove from a bag slot fires only `BAG_CLOSED`. If no
  other bag goes into the slot, `BAG_UPDATE_DELAYED` does not fire.
- A change in the main slots of the bank fires `BAG_UPDATE` with bag
  `0`. As a result, `BAG_UPDATE_DELAYED` also fires.
- While a loading screen shows, the event waits. It fires one time when
  the player is in the world.

## `PLAYER_EQUIPMENT_CHANGED` event

Fires once per paperdoll slot change — equip, unequip, or swap:

```
PLAYER_EQUIPMENT_CHANGED: equipmentSlot, hasCurrent
```

- **`equipmentSlot`** (number) — the 1-based inventory slot that
  changed (`1` = head … `19` = tabard; same numbering as
  `GetInventoryItemLink("player", slot)`).
- **`hasCurrent`** — `true` when the slot now holds an item, `false`
  when the slot is now empty.

The stock `UNIT_INVENTORY_CHANGED("player")` doesn't say *which* slot
changed; this event lets gear trackers, stat sheets, and tooltip
decorators refresh exactly one slot instead of rescanning all 19.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("PLAYER_EQUIPMENT_CHANGED")
f:SetScript("OnEvent", function()
    print("slot", arg1, arg2 and "equipped" or "now empty")
end)
```

Fully event-driven — no polling. The event fires when the server
update puts a new item into a slot, once per changed slot. Swapping
two items (e.g. weapon ⇄ bag) fires once per affected equipment slot.

## `UPDATE_INVENTORY_DURABILITY` event

Fires with no payload when the durability of an item changes. Examples
are combat damage, the resurrection penalty, and repairs. To update your
display, read each slot again with `GetInventoryItemDurability`.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("UPDATE_INVENTORY_DURABILITY")
f:SetScript("OnEvent", RefreshMyDurabilityHUD)
```

The event also fires at login, when your equipment or the equipment of
a player near you changes, when an item
breaks or is enchanted, and when you call `UpdateInventoryAlertStatus()`.
It does not tell you what changed, and one action can make it fire
more than one time. For example, a death fires it once for each damaged
item. Keep the handler fast.

## `PLAYER_AVG_ITEM_LEVEL_UPDATE` event

Fires (with no payload) when a value that
[`GetAverageItemLevel`](Item.md#getaverageitemlevel) returns changes.
The event fires at the end of the frame, at most one time in a frame.

These actions can change the values:

- The player gets, loses, equips or removes an item.
- Item data that `GetAverageItemLevel` requested loads.
- The player can use different items, for example after a level-up, a
  new skill, a new spell, a new honor rank or a new reputation standing.

A `/reload` does not fire the event.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("PLAYER_AVG_ITEM_LEVEL_UPDATE")
f:SetScript("OnEvent", function()
    local overall, equipped = GetAverageItemLevel()
    print(overall, equipped)
end)
```

## `HEARTHSTONE_BOUND` event

Fires (with no payload) every time the player binds their
hearthstone at an innkeeper, including a rebind at the same inn.
Addons listen to `HEARTHSTONE_BOUND` and re-read `GetBindLocation()`
to refresh whatever bind-location UI they show.

It never fires on login, on a character switch, or on a map change.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("HEARTHSTONE_BOUND")
f:SetScript("OnEvent", function()
    local newLocation = GetBindLocation()
    -- update UI...
end)
```

## `DYNAMIC_GOSSIP_POI_UPDATED` event

Fires (with no payload) when a gossip point of interest is added to the map or
removed from it. When it fires, read the marker again with
[`C_GossipInfo.GetPoiForUiMapID`](Gossip.md#c_gossipinfogetpoiforuimapiduimapid).

## Player input-state events

Three pairs of events with no payload. Each pair tells you when one kind
of player input starts and stops.

| Event | Fires on |
|-------|----------|
| `PLAYER_STARTED_MOVING` / `PLAYER_STOPPED_MOVING` | The movement keys, autorun, holding both mouse buttons to run, or holding the right mouse button and a turn key to strafe |
| `PLAYER_STARTED_TURNING` / `PLAYER_STOPPED_TURNING` | Turning the character while holding the right mouse button |
| `PLAYER_STARTED_LOOKING` / `PLAYER_STOPPED_LOOKING` | Moving the camera while holding the left mouse button |

```lua
local f = CreateFrame("Frame")
for _, ev in ipairs({
    "PLAYER_STARTED_MOVING", "PLAYER_STOPPED_MOVING",
    "PLAYER_STARTED_LOOKING", "PLAYER_STOPPED_LOOKING",
    "PLAYER_STARTED_TURNING", "PLAYER_STOPPED_TURNING",
}) do
    f:RegisterEvent(ev)
end
f:SetScript("OnEvent", function(_, event) print(event) end)
```

**MOVING follows the input, not the motion.** `STOPPED_MOVING` fires when
the movement input stops, even if the character is still in the air from a
jump. For the current motion of the character, use `GetUnitSpeed("player")`
and read the first return.

**TURNING and LOOKING fire once per button hold.** `STARTED` fires when
you hold the button and the character or the camera turns.
A click without a drag fires nothing. `STOPPED` fires when the button is
released. If you stop and drag again during the same hold, the pair does
not fire again.

The right mouse button fires only TURNING, and the left mouse button fires
only LOOKING. While you turn the character, the camera turns with it, so
LOOKING does not fire.

## `GLOBAL_MOUSE_DOWN` / `GLOBAL_MOUSE_UP` events

`GLOBAL_MOUSE_DOWN` fires when you press a mouse button, and
`GLOBAL_MOUSE_UP` fires when you release one. The events fire when a
frame takes the click, and when the click is not on a frame. The
payload is the name of the button.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("GLOBAL_MOUSE_DOWN")
f:RegisterEvent("GLOBAL_MOUSE_UP")
f:SetScript("OnEvent", function()
    print(event, arg1)  -- "GLOBAL_MOUSE_DOWN", "LeftButton"
end)
```

| Payload | Button |
|---------|--------|
| `"LeftButton"` | Left button |
| `"RightButton"` | Right button |
| `"MiddleButton"` | Middle button |
| `"Button4"` | First side button |
| `"Button5"` | Second side button |

Behavior notes:

- `GLOBAL_MOUSE_DOWN` fires before the frame under the cursor gets its
  `OnMouseDown`.
- `GLOBAL_MOUSE_UP` fires after the frame that took the press gets its
  `OnMouseUp`.
- When you drag a frame by its title region, the release does not fire
  `GLOBAL_MOUSE_UP`.
- If the game window loses the mouse while you hold a button,
  `GLOBAL_MOUSE_UP` fires for each held button.
- Clicks during a loading screen or a screen fade do not fire the
  events. Clicks that the open console takes also do not fire them.

## `GLOBAL_REGION_MOUSE_DOWN` / `GLOBAL_REGION_MOUSE_UP` events

```
GLOBAL_REGION_MOUSE_DOWN: region, button
GLOBAL_REGION_MOUSE_UP: region, button
```

`GLOBAL_REGION_MOUSE_DOWN` fires when you press a mouse button, and
`GLOBAL_REGION_MOUSE_UP` fires when you release one. `region` is the
frame, texture or font string that gets the press or the release. When the
click goes to the world, or to nothing, `region` is nil. `button` is the
name of the button, the same as for `GLOBAL_MOUSE_DOWN`.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("GLOBAL_REGION_MOUSE_DOWN")
f:SetScript("OnEvent", function(self, event, region, button)
    if region then
        print(region:GetName(), button)
    else
        print("world", button)
    end
end)
```

Behavior notes:

- The events fire before `region` gets its `OnMouseDown` or `OnMouseUp`.
- When you press a second button while you hold the first, the second
  press goes to the same `region`.
- A press that moves or sizes a frame does not fire the events.

## `ACTION_RANGE_CHECK_UPDATE` event

Fires when an action-bar slot that has
[`EnableActionRangeCheck`](Action.md#c_actionbarenableactionrangecheckslot-enable)
on goes into or out of range of its target.

```
ACTION_RANGE_CHECK_UPDATE: slot, isInRange, checksRange
```

- **`slot`** (number) — the 1-based action-bar slot.
- **`isInRange`** (boolean) — `true` when the target is in range. Do not
  use this value when `checksRange` is `false`.
- **`checksRange`** (boolean) — `false` when the client did not do a range
  check. For example, the slot is empty, its action has no range, or there
  is no target.

The values are the values that `IsActionInRange(slot)` gives: `1` is
`isInRange = true`, `0` is `isInRange = false`, and `nil` is
`checksRange = false`. A macro that is aimed at a unit (for example
`[@focus]`) uses that unit as its target.

The client checks the enabled slots on each frame, but only while a frame
is registered for the event. The event fires only when the state of a
slot changes, and after each enable call. When the action in a slot
changes, the client checks the new action. The event fires if its state
is different.

## `ACTION_USABLE_CHANGED` event

Fires when the usable state of one or more action-bar slots changes. The
payload gives only the slots that changed. Thus, a handler does not have
to read `IsUsableAction` for each button.

```
ACTION_USABLE_CHANGED: changes
```

- **`changes`** (table) — a list with one table for each slot that
  changed:

| Field | Type | Meaning |
|---|---|---|
| `slot` | number | The 1-based action-bar slot. |
| `usable` | boolean | The new first return value of `IsUsableAction(slot)`, as a boolean. |
| `noMana` | boolean | The new second return value of `IsUsableAction(slot)`, as a boolean. |

The client uses the same `changes` table and the same entry tables again
for the next event, with new values. To keep a value after the handler
returns, copy it.

The event fires immediately after `ACTIONBAR_UPDATE_USABLE`, which does
not change. When the action in a slot changes, the client fires
`ACTIONBAR_SLOT_CHANGED` for that slot, not this event. Thus, read
`IsUsableAction` for a slot on `ACTIONBAR_SLOT_CHANGED`.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("ACTION_USABLE_CHANGED")
f:SetScript("OnEvent", function()
    for _, change in ipairs(arg1) do
        print("Slot", change.slot, change.usable, change.noMana)
    end
end)
```

## `COMBAT_LOG_EVENT_UNFILTERED` / `COMBAT_LOG_EVENT` events

`COMBAT_LOG_EVENT_UNFILTERED` fires once for each combat log event: a hit, a
miss, a heal, a power gain, damage from the environment, a cast, a summon, an
aura that starts or ends, a dispel, a death. `COMBAT_LOG_EVENT` fires only for the
events that match the combat log filter (see
[`CombatLogAddFilter`](CombatLog.md#combatlogaddfilterevents--source--dest--spell--combatlogresetfilter)).
With no filter, it fires for each event. The text lines in the chat frames
(`CHAT_MSG_COMBAT_*`, `CHAT_MSG_SPELL_*`) do not change.

The values identify units by GUID, not by name, and do not depend on the
client language. Events come only for what the server sends, which is the
area near you.

The first 11 values are the same for each event:

| # | Value | Description |
|---|-------|-------------|
| 1 | `timestamp` | The Unix time of the event, in seconds, with milliseconds. |
| 2 | `subevent` | What happened, for example `"SPELL_DAMAGE"`. |
| 3 | `hideCaster` | `true` when the event has no source, else `false`. |
| 4 | `sourceGUID` | The GUID of the unit that did it, in the `UnitGUID` format. |
| 5 | `sourceName` | The name of that unit. `nil` when there is no source. |
| 6 | `sourceFlags` | `COMBATLOG_OBJECT_*` bits that describe the source. |
| 7 | `sourceRaidFlags` | The `COMBATLOG_OBJECT_RAIDTARGET*` bit of the raid mark on the source. |
| 8 | `destGUID` | The GUID of the unit it happened to. |
| 9 | `destName` | The name of that unit. |
| 10 | `destFlags` | `COMBATLOG_OBJECT_*` bits that describe the target. |
| 11 | `destRaidFlags` | The raid mark bit of the target. |

A name that is not known yet is the `UNKNOWNOBJECT` text ("Unknown").

The values after these depend on the subevent. First comes the prefix:

| Subevent starts with | Prefix values |
|----------------------|---------------|
| `SWING_`, `UNIT_`, `PARTY_KILL` | *(none)* |
| `ENVIRONMENTAL_` | `environmentalType`: `"Fatigue"`, `"Drowning"`, `"Falling"`, `"Lava"`, `"Slime"` or `"Fire"` |
| `SPELL_`, `SPELL_PERIODIC_`, `RANGE_`, `DAMAGE_SHIELD`, `DAMAGE_SPLIT` | `spellId`, `spellName`, `spellSchool` |

Then comes the suffix:

| Subevent ends with | Suffix values |
|--------------------|---------------|
| `_DAMAGE`, `DAMAGE_SHIELD`, `DAMAGE_SPLIT` | `amount`, `overkill`, `school`, `resisted`, `blocked`, `absorbed`, `critical`, `glancing`, `crushing`, `isOffHand` |
| `_MISSED` | `missType`, `isOffHand`, then `amountMissed` for an `"ABSORB"`, `"BLOCK"` or `"RESIST"` |
| `_HEAL` | `amount`, `overhealing`, `absorbed`, `critical` |
| `_ENERGIZE` | `amount`, `powerType`, `alternatePowerType` |
| `_DRAIN`, `_LEECH` | `amount`, `powerType`, `extraAmount`, `alternatePowerType` |
| `_CAST_FAILED` | `failedType`: the error text that the client showed |
| `_INTERRUPT`, `_DISPEL_FAILED` | `extraSpellId`, `extraSpellName`, `extraSchool` |
| `_DISPEL` | `extraSpellId`, `extraSpellName`, `extraSchool`, `auraType` |
| `_EXTRA_ATTACKS` | `amount` |
| `_DURABILITY_DAMAGE` | `itemId`, `itemName` |
| `_AURA_APPLIED`, `_AURA_REMOVED`, `_AURA_REFRESH` | `auraType`: `"BUFF"` or `"DEBUFF"` |
| `_AURA_APPLIED_DOSE`, `_AURA_REMOVED_DOSE` | `auraType`, `amount` |
| `UNIT_DIED`, `UNIT_DESTROYED` | `recapID`, `unconsciousOnDeath`. `recapID` is the [death recap](DeathRecap.md) of the death, for you and the members of your party or raid. It is `-1` for every other unit, and when the death has no recap. `unconsciousOnDeath` is always `0`. |
| `_CAST_START`, `_CAST_SUCCESS`, `_INSTAKILL`, `_RESURRECT`, `_SUMMON`, `_CREATE`, `_DURABILITY_DAMAGE_ALL`, `PARTY_KILL` | *(none)* |

The subevents that fire:

- `SWING_DAMAGE`, `SWING_MISSED`
- `RANGE_DAMAGE`, `RANGE_MISSED` (Auto Shot, Shoot, Throw)
- `SPELL_DAMAGE`, `SPELL_MISSED`, `SPELL_HEAL`, `SPELL_ENERGIZE`
- `SPELL_PERIODIC_DAMAGE`, `SPELL_PERIODIC_MISSED`, `SPELL_PERIODIC_HEAL`,
  `SPELL_PERIODIC_ENERGIZE`, `SPELL_PERIODIC_DRAIN`, `SPELL_PERIODIC_LEECH`
- `DAMAGE_SHIELD`, `DAMAGE_SHIELD_MISSED`, `DAMAGE_SPLIT`
- `ENVIRONMENTAL_DAMAGE`
- `SPELL_CAST_START`, `SPELL_CAST_SUCCESS`, `SPELL_CAST_FAILED`
- `SPELL_DRAIN`, `SPELL_LEECH`, `SPELL_INTERRUPT`, `SPELL_EXTRA_ATTACKS`,
  `SPELL_INSTAKILL`, `SPELL_RESURRECT`, `SPELL_DURABILITY_DAMAGE`,
  `SPELL_DURABILITY_DAMAGE_ALL`
- `SPELL_SUMMON` (a pet, a totem or another summoned unit), `SPELL_CREATE`
  (a game object, for example a portal or a fishing bobber)
- `SPELL_AURA_APPLIED`, `SPELL_AURA_REMOVED`, `SPELL_AURA_REFRESH`,
  `SPELL_AURA_APPLIED_DOSE`, `SPELL_AURA_REMOVED_DOSE`
- `SPELL_DISPEL`, `SPELL_DISPEL_FAILED`
- `UNIT_DIED`, `UNIT_DESTROYED` (a totem or another summoned unit),
  `PARTY_KILL`

A unit's `UNIT_DIED` or `UNIT_DESTROYED` comes after the hit that killed it.
The server sends the death first. Thus the event waits for the next hit on
the unit, or for the end of the frame when no hit comes in that frame.

Some values have fixed contents:

- `critical`, `glancing`, `crushing` and `isOffHand` are `1` or `nil`.
- `resisted`, `blocked` and `absorbed` in a damage suffix are `nil` when
  they are 0.
- `missType` is one of `"MISS"`, `"RESIST"`, `"DODGE"`, `"PARRY"`,
  `"BLOCK"`, `"EVADE"`, `"IMMUNE"`, `"DEFLECT"`, `"ABSORB"` or `"REFLECT"`.
- Schools are bit masks: 1 physical, 2 holy, 4 fire, 8 nature, 16 frost,
  32 shadow, 64 arcane.
- `overkill` is the damage above the health of the target. It is 0 when the
  target lives. `overhealing` is the part of a heal above the health that
  the target was missing. Both are 0 when the target is not in view, or when
  the server sends the health of the target as a percentage. Most servers do
  this for units outside your group. The `absorbed` of a heal is always 0.
- `alternatePowerType` is always `nil`.
- `DAMAGE_SHIELD` names its spell when the owner of the shield has one
  damage-shield aura of that school, for example Thorns. Otherwise `spellId`
  is 0, `spellName` is `nil`, and `spellSchool` is the school of the damage.
- `DAMAGE_SHIELD_MISSED` with the `missType` `"IMMUNE"` fires for a target
  that is immune to the damage of a damage shield or of a periodic effect.
- The `COMBATLOG_OBJECT_MAINTANK` and `COMBATLOG_OBJECT_MAINASSIST` bits are
  never set.
- `SPELL_CAST_START` fires for a spell with a cast time, and has no target.
  `SPELL_CAST_SUCCESS` fires when any cast finishes. An interrupted cast
  gets no `SPELL_CAST_SUCCESS`.
- `SPELL_CAST_FAILED` fires only for your own casts.
- A spell that the game hides from the combat log fires no event, except
  `SPELL_CAST_FAILED`. The mage portals are such spells.
- The `amount` of an `_AURA_APPLIED_DOSE` or `_AURA_REMOVED_DOSE` is the
  number of stacks after the change.
- `SPELL_AURA_REFRESH` fires when the duration of an aura starts again while
  the aura stays. For your own auras, each refresh fires. For another unit,
  a refresh fires when the client saw the cast that caused it.
- `SPELL_DISPEL` and `SPELL_DISPEL_FAILED` name the dispelling spell when
  its cast was seen, for example Dispel Magic or Purge. A dispel from an
  aura, for example Abolish Poison, has `spellId` 0 and `spellName` `nil`.
  The extra spell is the aura that the dispel removed, or did not remove.
- `SPELL_INSTAKILL` has a source when the cast was seen. Otherwise it has
  none.
- These events have no source: `ENVIRONMENTAL_DAMAGE`, `UNIT_DIED`,
  `UNIT_DESTROYED`, and an aura event when the caster of the aura is not
  known.
- `ENCHANT_APPLIED` and `ENCHANT_REMOVED` do not fire.
- On some servers, `SPELL_INTERRUPT` does not fire for a spell that also
  does direct damage, for example Pummel, Kick or Earth Shock. These servers
  do not send the interrupt for such a spell.

The flag constants are globals:

| Constant | Value |
|----------|-------|
| `COMBATLOG_OBJECT_AFFILIATION_MINE` / `_PARTY` / `_RAID` / `_OUTSIDER` | `0x1` / `0x2` / `0x4` / `0x8` |
| `COMBATLOG_OBJECT_REACTION_FRIENDLY` / `_NEUTRAL` / `_HOSTILE` | `0x10` / `0x20` / `0x40` |
| `COMBATLOG_OBJECT_CONTROL_PLAYER` / `_NPC` | `0x100` / `0x200` |
| `COMBATLOG_OBJECT_TYPE_PLAYER` / `_NPC` / `_PET` / `_GUARDIAN` / `_OBJECT` | `0x400` / `0x800` / `0x1000` / `0x2000` / `0x4000` |
| `COMBATLOG_OBJECT_TARGET` / `_FOCUS` | `0x10000` / `0x20000` |
| `COMBATLOG_OBJECT_MAINTANK` / `_MAINASSIST` | `0x40000` / `0x80000` |
| `COMBATLOG_OBJECT_NONE` | `0x80000000` (no unit) |
| `COMBATLOG_OBJECT_RAIDTARGET1` … `_RAIDTARGET8` | `0x1` … `0x80` (star … skull) |

Each group also has a `_MASK` constant, for example
`COMBATLOG_OBJECT_AFFILIATION_MASK`.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("COMBAT_LOG_EVENT_UNFILTERED")
f:SetScript("OnEvent", function(self, event, timestamp, subevent, hideCaster,
        sourceGUID, sourceName, sourceFlags, sourceRaidFlags,
        destGUID, destName, destFlags, destRaidFlags, ...)
    if subevent == "SPELL_DAMAGE" and sourceGUID == UnitGUID("player") then
        local spellName, amount = arg[2], arg[4]
        print(spellName, "hit", destName, "for", amount)
    end
end)
```

A handler that reads the `arg1` … `argN` globals gets the same
values: `arg1` is the timestamp, `arg2` the subevent, and so on.

## `CURSOR_CHANGED` event

Fires when what the cursor holds changes, and says what it held before:

```
CURSOR_CHANGED: isDefault, newCursorType, oldCursorType, oldCursorVirtualID
```

- **`isDefault`** — `1` when the cursor is now empty, `nil` when it is
  holding something (write `if isDefault then` — the event dispatcher
  cannot push real booleans).
- **`newCursorType`** (number) — what the cursor holds now, as an
  [`Enum.UICursorType`](Globals.md#enumuicursortype) value.
- **`oldCursorType`** (number) — what it held before, same enum.
- **`oldCursorVirtualID`** (number) — the previous content's
  identifying number: itemID, spellID, macro slot, merchant slot, stable
  slot, or a money amount in copper. `0` when the cursor was empty, and
  for a pet action.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("CURSOR_CHANGED")
f:SetScript("OnEvent", function()
    if arg2 == Enum.UICursorType.Item then
        -- an item was just picked up; GetCursorInfo() has the details
    end
end)
```

`CURSOR_UPDATE` is untouched and still fires as it always has, so
nothing that listens to it needs changing. Prefer `CURSOR_CHANGED` for
new code, because it reports every kind of cursor. `CURSOR_UPDATE`
announces a pickup only for items: picking up money, a spell, a macro,
a pet action or a stabled pet gives you one `CURSOR_UPDATE` that
describes an *empty* cursor, and nothing at all once the new content is
in place. `CURSOR_UPDATE` also fires in cases where the cursor did not
change, such as one per item while a stack is moved.

`CURSOR_CHANGED` compares the cursor against the last state it reported,
so it fires once per real change and stays quiet otherwise. It is
checked once a frame, which means it arrives on the frame after the
change rather than during it.

Two holdings that look alike still count as a change: picking up one of
two identical stacks, dropping it, and picking up the other reports each
pickup separately.

## `CVAR_UPDATE` event (fires for every change)

```
CVAR_UPDATE: cvarName, value
```

Fires when the value of a cvar changes. `cvarName` is the name of the cvar,
and `value` is its new value as a string. The Settings window and
`CVarCallbackRegistry` use this event to keep their controls up to date.

- The event fires only when the value changes, and only for a cvar that
  `GetCVar` can read.
- The event fires at the start of the next frame, not during the call that
  changes the cvar. A script that sets a cvar sees the event after the
  script ends.
- A cvar that changes more than one time in a frame fires one event.
  `value` is the value that the cvar has when the event fires.
- `SetCVar(name, value, eventName)` fires a second `CVAR_UPDATE`, with
  `eventName` in place of the cvar name.

## `DAMAGE_METER_COMBAT_SESSION_UPDATED` / `DAMAGE_METER_CURRENT_SESSION_UPDATED` / `DAMAGE_METER_RESET` events

```
DAMAGE_METER_COMBAT_SESSION_UPDATED: type, sessionID
DAMAGE_METER_CURRENT_SESSION_UPDATED
DAMAGE_METER_RESET
```

Each event fires one time in a frame at most.

- `DAMAGE_METER_COMBAT_SESSION_UPDATED` fires when the data of a type
  changes. It fires two times: one time with `sessionID` `0` for `Overall`,
  and one time with the ID of the session that changed. It also fires when a
  session ends, for each type that has data, because the duration is then
  final.
- `DAMAGE_METER_CURRENT_SESSION_UPDATED` fires when a new session starts.
- `DAMAGE_METER_RESET` fires when the sessions are cleared.

## `ENCHANT_SPELL_SELECTED` / `UPDATE_SPELL_TARGET_ITEM_CONTEXT` events

These events have no payload.

- `UPDATE_SPELL_TARGET_ITEM_CONTEXT` fires when the spell that waits for an
  item target changes. It also fires when such a spell starts to wait. It
  fires again when the spell stops waiting, because you chose an item or
  cancelled the spell. When this event fires, use
  `C_Item.DoesItemMatchTargetEnchantingSpell` on your item buttons again.
- `ENCHANT_SPELL_SELECTED` fires immediately after
  `UPDATE_SPELL_TARGET_ITEM_CONTEXT` when the new spell is an enchant, an
  oil, or a stone. Use it to open the bags or the character frame.

Each event fires not more than one frame after the change.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("ENCHANT_SPELL_SELECTED")
f:RegisterEvent("UPDATE_SPELL_TARGET_ITEM_CONTEXT")
f:SetScript("OnEvent", function()
    if event == "ENCHANT_SPELL_SELECTED" then
        -- open the bags
    end
    -- redraw the bag buttons
end)
```

## `EQUIPMENT_SETS_CHANGED` event

Fires (with no payload) after any mutation: `Create`, `Save`,
`Modify`, `Delete`, and the four `*IgnoredSlot*` calls. Addon UI
should re-read its set list / button state when this fires.

## `EQUIPMENT_SWAP_PENDING` event

Fires with one payload argument, `setID`, when `UseEquipmentSet` starts
a swap. Until `EQUIPMENT_SWAP_FINISHED` fires, `CanUseEquipmentSets()`
returns `false` and equipment-set buttons are grayed out.

## `EQUIPMENT_SWAP_FINISHED` event

Fires with two payload arguments, `success` and `setID`, when a swap
from `UseEquipmentSet` ends. It always comes after
`EQUIPMENT_SWAP_PENDING`, and never during the `UseEquipmentSet` call.

`success` is `1` when every slot that the swap changed holds its set
item. `success` is `nil` when:

- the server refused a move of a set item, or
- an item could not be taken off because the bags were full, or
- the equipped items stopped changing before the swap was complete.
  This occurs, for example, when you cancel the bind-on-equip
  confirmation for a set item.

Slots that the swap skipped (missing items, combat, a closed bank) do
not make the swap fail.

## `WEAR_EQUIPMENT_SET` event

Fires with one payload argument, `setID`, when the player uses an
equipment-set action button. The event does not equip the set.

The built-in handler equips the set with `UseEquipmentSet`. If an item
of the set is locked, or the player is casting, the handler does not
equip the set. Instead, it shows `ERR_CLIENT_LOCKED_OUT` ("You can't do
that right now.") in the error frame.

## `FACTION_STANDING_CHANGED` event

Fires once per reputation change with `(factionID, newStanding, repGained)`:

| arg1 (`factionID`)    | Faction.dbc row ID of the faction whose standing changed |
| arg2 (`newStanding`)  | New total standing value (post-change `barValue`)        |
| arg3 (`repGained`)    | Signed delta — positive on gain, negative on loss        |

Without this event, addons get only `CHAT_MSG_COMBAT_FACTION_CHANGE`,
whose `arg1` is the localized chat string (`"Your Stormwind reputation
has increased by 100."`). Addons then must parse the text and find the
faction ID from the name. This event lets addons skip that work.

Does **not** fire for the initial faction sync at login or `/reload`.
Only fires when a real reputation gain or loss arrives from the server.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("FACTION_STANDING_CHANGED")
f:SetScript("OnEvent", function()
    -- OnEvent receives no args; the game sets `event`
    -- and `arg1..argN` as globals before invoking the handler.
    if event == "FACTION_STANDING_CHANGED" then
        local name = GetFactionInfoByID(arg1)
        print(string.format("%s: %+d  (now %d)", name, arg3, arg2))
    end
end)
```

`repGained` is signed: positive for gains, negative for the rare loss
case (e.g. killing a Goblin Commodity Exchange NPC drops your rep
with Booty Bay).

`CHAT_MSG_COMBAT_FACTION_CHANGE` still fires, and it fires before this
event. Addons that use the chat text see no change. Inside that chat
event, [`C_Reputation.GetLastStandingChange`](Faction.md#c_reputationgetlaststandingchange)
gives `(factionID, newStanding, repGained)`, so addons do not have to
parse the localized string.

## `GROUP_JOINED` / `GROUP_FORMED` / `GROUP_LEFT` events

```
GROUP_JOINED: category, partyGUID
GROUP_FORMED: category, partyGUID
GROUP_LEFT: category, partyGUID
```

`GROUP_JOINED` fires when you join a party or a raid. `GROUP_FORMED` fires
one time for each group, when the group has two players. A group always has
you and one more player, so `GROUP_FORMED` fires immediately after each
`GROUP_JOINED`. `GROUP_LEFT` fires when you leave the group, or when the
group is disbanded.

These events fire immediately before the `PARTY_MEMBERS_CHANGED` or
`RAID_ROSTER_UPDATE` that shows the change.

- `category` is always `1`, `LE_PARTY_CATEGORY_HOME`. A battleground group
  is an ordinary raid on this client.
- `partyGUID` is always `nil`. This client does not get an ID for the group.
- When you log in inside a group, `GROUP_JOINED` and `GROUP_FORMED` fire
  when the group information arrives.
- When you reload the UI or go through a loading screen, these events do
  not fire. Use `IsInGroup()` to read the group state at that time.
- When you log out, `GROUP_LEFT` does not fire.

## `GROUP_ROSTER_UPDATE` event

Fires one time in each frame in which the members of your group changed.
The event has no payload. It also fires when you join or leave a group,
after `GROUP_JOINED` or `GROUP_LEFT`.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("GROUP_ROSTER_UPDATE")
f:SetScript("OnEvent", function() print(GetNumRaidMembers(), GetNumPartyMembers()) end)
```

## `INCOMING_RESURRECT_CHANGED` event

Fires when a resurrection cast at a unit starts or stops. `arg1` is the unit
token. The event gives no value.
[`UnitHasIncomingResurrection`](Unit.md#unithasincomingresurrectionunit) gives the
new value.

The event fires one time for each token that names the unit, for example
`"party1"` and `"target"`. If the cast is at the corpse of a released player,
`arg1` names that player.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("INCOMING_RESURRECT_CHANGED")
f:SetScript("OnEvent", function()
    print(arg1, UnitHasIncomingResurrection(arg1))
end)
```

## `INSTANCE_ENCOUNTER_ENGAGE_UNIT` event

Fires when a boss gets a [`bossN`](NamePlate.md#unit-tokens-bossn) token, and when a
boss loses its token at the end of the encounter. The event gives no
value. Read the `bossN` tokens again in the handler.

The event fires one time for each boss. At the end of an encounter with two
bosses, it fires two times.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("INSTANCE_ENCOUNTER_ENGAGE_UNIT")
f:SetScript("OnEvent", function()
    for i = 1, 5 do
        local unit = "boss" .. i
        print(unit, UnitGUID(unit))
    end
end)
```

## `INVENTORY_SEARCH_UPDATE` event

Fires with no payload when
[`C_Container.SetItemSearch`](Container.md#c_containersetitemsearchsearchstring)
changes the bag search. When it fires, read `isFiltered` from
`C_Container.GetContainerItemInfo` and the result of
`C_Container.IsContainerFiltered` again. A logout clears the search, but
it does not fire this event.

## `LOOT_HISTORY_ROLL_CHANGED` / `LOOT_HISTORY_ROLL_COMPLETE` / `LOOT_HISTORY_FULL_UPDATE` / `LOOT_HISTORY_AUTO_SHOW` events

These events fire while group-loot rolls change, so a loot-history UI can
update without polling. Register them like any engine event
(`frame:RegisterEvent("LOOT_HISTORY_ROLL_COMPLETE")`). Then read the item with
[`C_LootHistory.GetItem`](LootHistory.md#c_loothistorygetitemitemidx) and
[`C_LootHistory.GetPlayerInfo`](LootHistory.md#c_loothistorygetplayerinfoitemidx-playeridx).

| Event | Args | When |
|---|---|---|
| `LOOT_HISTORY_ROLL_CHANGED` | `itemIdx`, `playerIdx` (numbers) | A player in the list of the item selected need, greed, or pass, or rolled the dice. |
| `LOOT_HISTORY_ROLL_COMPLETE` | `itemIdx` (number) | The item has a winner, or all players passed. The player list of the item is now in its final order. ClassicAPI extension: the `itemIdx` argument. |
| `LOOT_HISTORY_FULL_UPDATE` | — | A roll started and its item was added, old items were removed, or the data of an item arrived. Every index can be different. Read the whole list again. `C_LootHistory.Clear()` also fires it. |
| `LOOT_HISTORY_AUTO_SHOW` | `rollID` (number), `isMasterLoot` (always `nil`) | A roll started on an item that binds when picked up. A loot-history UI can open itself for this roll. |

See the [LootHistory](LootHistory.md) section for the read API.

## `LEARNED_SPELL_IN_SKILL_LINE` event

Fires when the player learns a spell that enters the spellbook.

```lua
-- arg1 = spellID, arg2 = skillLineIndex, arg3 = isGuildPerkSpell
local f = CreateFrame("Frame")
f:RegisterEvent("LEARNED_SPELL_IN_SKILL_LINE")
f:SetScript("OnEvent", function()
    local tab = C_SpellBook.GetSpellBookSkillLineInfo(arg2)
    print("learned", C_Spell.GetSpellName(arg1), "in", tab.name)
end)
```

| Arg | Type | Notes |
|---|---|---|
| `spellID` | number | The spell that was learned. |
| `skillLineIndex` | number | The 1-based spellbook tab that now holds it. Feed it to [`C_SpellBook.GetSpellBookSkillLineInfo`](SpellBook.md#c_spellbookgetspellbookskilllineinfoskilllineindex). |
| `isGuildPerkSpell` | boolean | Always `false`. |

The event fires next to the stock `LEARNED_SPELL_IN_TAB`, under the same
rule: the game announced the new spell (a trainer, a quest reward, a talent)
and the spell got a spellbook slot. The spells restored at login do not fire
it. Profession recipes do not enter the spellbook, so they do not fire it.

## `LOOT_SCAN_COMPLETED` event

Fires (no payload) once a [`C_Loot.ScanNearbyLoot()`](Loot.md#c_lootscannearbyloot)
call has finished walking every reachable corpse. Handler should call
[`C_Loot.GetLastScanResults()`](Loot.md#c_lootgetlastscanresults) to read the
collected `{ guid, coin, items }` array.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("LOOT_SCAN_COMPLETED")
f:SetScript("OnEvent", function()
    local results = C_Loot.GetLastScanResults()
    -- ... process results
end)
C_Loot.ScanNearbyLoot()
```

Fires exactly once per `ScanNearbyLoot()` call regardless of
outcome — even if every corpse timed out and the results table is
empty. Doesn't fire spuriously for scans triggered by other addons
(only one scan runs at a time; concurrent attempts return `false`
from `ScanNearbyLoot`). See the Loot section for the full scan flow.

## `LOSS_OF_CONTROL_ADDED` / `LOSS_OF_CONTROL_UPDATE` events

These events fire when the loss-of-control effects on the player change.
Register them like any engine event
(`frame:RegisterEvent("LOSS_OF_CONTROL_ADDED")`).

| Event | Args | When |
|---|---|---|
| `LOSS_OF_CONTROL_ADDED` | `unitToken` (string), `effectIndex` (number) | An effect lands on the player, or a running effect gets a later end time. `unitToken` is always `"player"`. `effectIndex` is the 1-based position of the effect for [`C_LossOfControl.GetActiveLossOfControlData`](LossOfControl.md#c_lossofcontrolgetactivelossofcontroldataindex--c_lossofcontrolgetactivelossofcontroldatabyunitunittoken-index), at the time the event fires. |
| `LOSS_OF_CONTROL_UPDATE` | `unitToken` (string) | The effects changed: an effect was added, changed, fell off or expired. `unitToken` is always `"player"`. |

The events fire in the frame after the change. When an effect lands, its
`ADDED` fires first, then one `UPDATE` for all the changes of that frame. A
second `ADDED` in the same frame can move the effects after it, so read the
list again on `UPDATE`.

See the [LossOfControl](LossOfControl.md) section for the effect data.

## `MAP_EXPLORATION_UPDATED` event

Fires (with no payload) when the player explores a new area. When it
fires, [`C_MapExplorationInfo`](MapExplorationInfo.md) already returns
the new state. Use it to redraw a map-reveal layer only when the
explored areas change.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("MAP_EXPLORATION_UPDATED")
f:SetScript("OnEvent", function()
    MyMapReveal_Refresh()
end)
```

## `MODIFIER_STATE_CHANGED` event

Fires on every modifier-key press and release with `(key, down)`:

| arg1 (`key`) | `LSHIFT`, `RSHIFT`, `LCTRL`, `RCTRL`, `LALT`, `RALT` |
| arg2 (`down`) | `1` on press, `0` on release |

Only transitions fire — key autorepeat does not.

Releases that happen while WoW is **not the focused window** are also
handled: keyboard messages only reach WoW while it has focus, so a
modifier let go in the background is never seen live. On regaining focus
the cached state is reconciled against the true physical key state and
any missed transition fires then (see the focus-regain note below).

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("MODIFIER_STATE_CHANGED")
f:SetScript("OnEvent", function()
    -- OnEvent receives no args; the game sets `event` and
    -- `arg1..argN` as globals before invoking the handler.
    if event == "MODIFIER_STATE_CHANGED" and arg1 == "LSHIFT" then
        print("left shift", arg2 == 1 and "down" or "up")
    end
end)
```

The event and the L/R query functions keep working after a change of
the video settings that recreates the game window (for example,
vertical sync).

**Focus-regain reconciliation.** If you release a modifier while WoW is
in the background (alt-tabbed away), the event fires when WoW gets the
focus again. `IsLeftShiftKeyDown`, `IsRightShiftKeyDown`, and the other
L/R functions give the correct state immediately.

> Note: the stock `IsShiftKeyDown` / `IsControlKeyDown` /
> `IsAltKeyDown` do not get this correction. After a release in the
> background, they can report the key as down. Only ClassicAPI's L/R
> query functions and the event show the corrected state. Prefer
> `IsModifierKeyDown` / the L/R functions if you need the un-stuck value.

## `NAME_PLATE_CREATED` / `NAME_PLATE_UNIT_ADDED` / `NAME_PLATE_UNIT_REMOVED` events

Fire when nameplate state actually changes. Payloads:

| Event | `arg1` | Notes |
|-------|--------|-------|
| `NAME_PLATE_CREATED` | nameplate **Frame** | Fires once per nameplate frame — a frame that the game uses again for another unit does NOT refire. |
| `NAME_PLATE_UNIT_ADDED` | `"nameplateN"` **unit token** | Pass straight to `UnitName` / `UnitGUID` / `UnitClass` / etc., or to [`GetNamePlateForUnit`](NamePlate.md#c_nameplategetnameplateforunitunittoken) for the frame. The token is positional — see [Unit tokens](NamePlate.md#unit-tokens-nameplaten) for ordering semantics. |
| `NAME_PLATE_UNIT_REMOVED` | `"nameplateN"` **unit token** | Same as above. The token still names the leaving unit while the event handlers run. It stops naming the unit after the handlers return. |

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("NAME_PLATE_CREATED")
f:RegisterEvent("NAME_PLATE_UNIT_ADDED")
f:RegisterEvent("NAME_PLATE_UNIT_REMOVED")
f:SetScript("OnEvent", function()
    if event == "NAME_PLATE_CREATED" then
        -- arg1 = the nameplate Frame itself
        arg1:SetAlpha(0.8)
    elseif event == "NAME_PLATE_UNIT_ADDED" then
        -- arg1 = "nameplate1" / "nameplate2" / ...
        local name = UnitName(arg1)
        local plate = C_NamePlate.GetNamePlateForUnit(arg1)
        -- ... style based on the unit ...
    end
end)
```

> **CREATED timing with nameplate addons (pfUI / TidyPlates / etc).**
> The event fires when the game creates the nameplate frame.
> Nameplate-mod addons typically decorate the
> frame on their own per-frame update — so `arg1` at `CREATED` time
> is a bare frame with no addon-side decorations yet. For
> unit-specific work after the addon has decorated, use
> `NAME_PLATE_UNIT_ADDED` (fires next tick at the latest) or fetch
> the current frame on-demand via `GetNamePlateForUnit(arg1)`.

> **Token stability gotcha.** A plate keeps its token for its whole
> life, and the other plates never renumber when one plate is
> removed. But a removed plate frees its slot, and a later plate can
> reuse that slot. So `"nameplate3"` can name a different unit at a
> later time. For a key that stays with one unit, call
> `UnitGUID(arg1)` and store the GUID. See
> [Unit tokens](NamePlate.md#unit-tokens-nameplaten) for the slot rules.

The events fire at most one frame after the change. The cost is
~20-50µs/frame even in busy raids — well below noise.

The game sometimes rebuilds a unit's plate, for example when the unit's
name arrives. A rebuild fires `NAME_PLATE_UNIT_REMOVED` and then
`NAME_PLATE_UNIT_ADDED`, also when the unit gets the same frame back.
The unit can get a different token number.

## `PLAYER_DATA_LOAD_RESULT` event

Fires when the server answers a
[`C_PlayerInfo.RequestLoadPlayerDataByGUID`](PlayerInfo.md#c_playerinforequestloadplayerdatabyguidguid)
request. The payload is `guid, success`. `guid` is the GUID string of
the player. `success` is `true` when the game's cache has the player,
and `false` when the server did not send the player.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("PLAYER_DATA_LOAD_RESULT")
f:SetScript("OnEvent", function(self, event, guid, success)
    if success then
        print(UnitNameFromGUID(guid))
    end
end)
```

The event fires one time for each request. If the player is already
in the cache, it fires during the request call. The queries that
`GetPlayerInfoByGUID` and `UnitNameFromGUID` send do not fire this
event.

## `PLAYER_FOCUS_CHANGED` event

Fires whenever the player's focus changes — assignment via
[`FocusUnit`](Focus.md#focusunitunit), clear via [`ClearFocus`](Focus.md#clearfocus),
or a `FocusUnit(token)` call where the token resolves to no GUID
(implicit clear). No payload args; the new focus GUID is read off
[`UnitGUID("focus")`](Unit.md#unitguidunit) in the handler.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("PLAYER_FOCUS_CHANGED")
f:SetScript("OnEvent", function()
    local guid = UnitGUID("focus")
    if guid then
        print("focusing", UnitName("focus"))
    else
        print("focus cleared")
    end
end)
```

**Identity-checked**: assigning the same GUID twice is a no-op
(no event refires). Fired whenever the player's focus target is
changed, including when the focus target is lost or cleared.

## `PLAYER_IN_COMBAT_CHANGED` event

Fires when the player enters or leaves combat. The payload is `inCombat`, a
boolean: `true` when the player enters combat, `false` when the player
leaves it. The value is the same as `UnitAffectingCombat("player")` at that
time.

When the player enters combat, the event fires immediately after
`PLAYER_REGEN_DISABLED`. When the player leaves combat, it fires immediately
before `PLAYER_REGEN_ENABLED`.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("PLAYER_IN_COMBAT_CHANGED")
f:SetScript("OnEvent", function(self, event, inCombat)
    print(inCombat and "In combat" or "Out of combat")
end)
```

## `PLAYER_LEVEL_CHANGED` event

```
PLAYER_LEVEL_CHANGED: oldLevel, newLevel, real
```

Fires when your level changes, after `UnitLevel("player")` has the new
level. `PLAYER_LEVEL_UP` fires before it. `real` is always `true`: this
client has no level scaling.

## `PLAYER_MOUNT_DISPLAY_CHANGED` event

Fires when the player mounts, dismounts, or changes to a different mount.
The event has no payload.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("PLAYER_MOUNT_DISPLAY_CHANGED")
f:SetScript("OnEvent", function()
    print("Mount display changed")
end)
```

## `PLAYER_SOFT_ENEMY_CHANGED` / `PLAYER_SOFT_FRIEND_CHANGED` events

Fires when the `"softenemy"` or the `"softfriend"` unit changes to a
different unit, or to nothing. The events have no arguments. Read the new
unit through its token. See
[Soft enemy and soft friend](Targeting.md#soft-enemy-and-soft-friend-softenemy--softfriend--anyenemy--anyfriend).

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("PLAYER_SOFT_ENEMY_CHANGED")
f:SetScript("OnEvent", function()
    print("soft enemy:", UnitName("softenemy"))
end)
```

## `PLAYER_SOFT_TARGET_INTERACTION` event

Fires when
[`C_PlayerInteractionManager.InteractUnit`](Targeting.md#c_playerinteractionmanagerinteractunitunit--exactmatch--loosetargeting)
uses a `"soft…"` or `"any…"` token, for example when you press the
Interact Key. It has no arguments.

## `PLAYER_SOFT_INTERACT_CHANGED` event

Fires when the `"softinteract"` object changes to a different object, or
to nothing, and when you become able or unable to interact with it from
where you stand. It fires before `PLAYER_SOFT_ENEMY_CHANGED` and
`PLAYER_SOFT_FRIEND_CHANGED`. See
[Soft interact](Targeting.md#soft-interact-softinteract--anyinteract).

- `arg1` is the GUID of the previous object, or `nil`.
- `arg2` is the GUID of the new object, or `nil`.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("PLAYER_SOFT_INTERACT_CHANGED")
f:SetScript("OnEvent", function()
    if arg2 then
        print("can interact with", arg2)
    end
end)
```

## `PLAYER_SWING` event

Fires each time one of your attack timers resets.

```
PLAYER_SWING: swingDuration, swingType
```

- **`swingDuration`** (number) — the number of seconds from now until
  the next swing of this type.
- **`swingType`** — an
  [`Enum.PlayerSwingType`](Globals.md#enumplayerswingtype) value: which weapon
  reset.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("PLAYER_SWING")
f:SetScript("OnEvent", function()
    if arg2 == Enum.PlayerSwingType.MainHand then
        MainHandBar_Start(arg1)
    end
end)
```

A landed main-hand or off-hand hit resets that weapon's timer. An
on-next-swing ability (Heroic Strike, Maul) resets the main-hand timer
in its place. A ranged shot resets the ranged timer. Several melee hits
can land at the same moment, such as an extra attack from Windfury.
Even then, this event fires once per weapon, not once per hit. A
parried hit can shorten `swingDuration` below the weapon's normal
speed.

`PLAYER_SWING` does not fire for an attack that you declare while out
of melee range. It fires once a swing is close enough to be real.

A spell that interrupts the melee timers fires `PLAYER_SWING` only while
you auto-attack. If you cast it before you attack, the event fires when
the attack starts, with the time that is left.

## `PLAYER_SWING_RANGE_UPDATE` event

Fires when your current target moves into or out of range for a swing
type that has range checking on. See
[`C_SwingTimer.EnableRangeCheck`](SwingTimer.md#c_swingtimerenablerangecheckswingtype-enable).

```
PLAYER_SWING_RANGE_UPDATE: swingType, isInRange, checksRange
```

- **`swingType`** — the [`Enum.PlayerSwingType`](Globals.md#enumplayerswingtype)
  value this update is for.
- **`isInRange`** — `1` when the target is in range, `nil` when it is
  not. Ignore this value when `checksRange` is `nil`.
- **`checksRange`** — `1` when a range check was possible, `nil` when
  it was not: for example, there is no current target, the target
  cannot be attacked, or no weapon is equipped for this swing type.

## `PVP_TIMER_UPDATE` event

Fires with `"player"` when the PvP timer starts or stops. Then
[`IsPVPTimerRunning()` and `GetPVPTimer()`](PvP.md#ispvptimerrunning--getpvptimer)
return the new values.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("PVP_TIMER_UPDATE")
f:SetScript("OnEvent", function()
    if IsPVPTimerRunning() then
        f.endTime = GetTime() + GetPVPTimer() / 1000
    else
        f.endTime = nil
    end
end)
```

## `QUEST_ACCEPTED` event

Fires once per quest the player just accepted, with two payload args:
the 1-based quest log index and the questID. The signature is
`QUEST_ACCEPTED(questLogIndex, questID)`.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("QUEST_ACCEPTED")
f:SetScript("OnEvent", function()
    -- the event payload is in the `arg1`, `arg2`, ... globals
    if event == "QUEST_ACCEPTED" then
        local questLogIndex, questID = arg1, arg2
        -- ...
    end
end)
```

The event fires for every path that adds a quest to the local quest
log. These paths include an accept from an NPC, a quest shared by a
party member, and an auto-grant from a quest item. The quest is in the
quest log before the event fires, so `GetQuestLogTitle(questLogIndex)`
is valid inside the handler.

The client prints the "Quest accepted" system message first, then
fires this event. A handler for `CHAT_MSG_SYSTEM` therefore also sees
a current quest log.

The event fires again when a quest returns from complete to
incomplete, because the client announces that quest a second time.

**Does not fire on login or character entry.** The bulk sync at that
point is not an accept, and the client does not announce those quests
either.

When the static data for a quest is not in the client cache yet, the
event waits for the server to answer. The delay is one round trip. The
system message waits with it, so the order does not change.

## `QUEST_QUERY_COMPLETE` event

Fires on a Turtle WoW client when a copy of the list of completed quests
arrives from the server. The event has no payload. Read the list with
`GetQuestsCompleted` or `C_QuestLog.GetAllCompletedQuestIDs`.

The event fires a short time after each login, and after each request for
the list. A request can come from `QueryQuestsCompleted`, from a quest
turn-in, or from another addon. See [Completed quests](Quest.md#completed-quests).

## `QUEST_REMOVED` event

Fires once per quest leaving the local quest log, with the questID as
the single payload arg. Covers **both turn-ins and abandons** — the
two are distinguishable by whether a `QUEST_TURNED_IN` accompanies
the removal. The signature is the bare questID.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("QUEST_REMOVED")
f:SetScript("OnEvent", function()
    if event == "QUEST_REMOVED" then
        local questID = arg1
        -- ...
    end
end)
```

A `QUEST_TURNED_IN` event for the same quest identifies a turn-in. An
abandon has no such event. For a turn-in, `QUEST_TURNED_IN` fires
first and `QUEST_REMOVED` follows, because the turn-in reply does not
change the quest log by itself.

When a quest log slot takes a different quest directly,
`QUEST_REMOVED` fires for the old quest and `QUEST_ACCEPTED` fires for
the new one.

**Does not fire on login or character entry.** The bulk sync at that
point is not a removal.

## `QUEST_TURNED_IN` event

Fires when the server confirms a quest turn-in. Payload is
`(questID, xpReward, moneyReward)` — `xpReward` is the experience
awarded (0 at max level or for non-XP-bearing quests), `moneyReward`
is in copper.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("QUEST_TURNED_IN")
f:SetScript("OnEvent", function()
    if event == "QUEST_TURNED_IN" then
        local questID, xp, money = arg1, arg2, arg3
        -- ...
    end
end)
```

Does NOT fire on quest abandon, on `QUEST_FINISHED` window
transitions (which fire on Detail → Progress → Reward → Close —
not a clean turn-in signal), or on server-reject paths (bag-full,
quest invalidated, etc.). Only fires on a real successful turn-in.

> **Why not key off `QUEST_FINISHED`?** The stock `QUEST_FINISHED`
> fires on every quest-window state transition, including reads,
> aborts, and player-side close. `QUEST_TURNED_IN` fires only after
> the server completes the turn-in (XP / money / item awards done,
> quest removed from log).

## `SELF_RES_SPELL_CHANGED` event

Fires with no payload when the self-resurrection spell of the player
changes. For example, it fires when the player dies with a Soulstone, and
again when the player comes back to life. When it fires, read
[`C_DeathInfo.GetSelfResurrectOptions`](DeathInfo.md#c_deathinfogetselfresurrectoptions)
again. A change to an item option does not fire this event.

## `SETTINGS_LOADED` event

Fires one time, when the Settings window has registered all of its
settings. It has no payload.

## `SETTINGS_PANEL_OPEN` event

Fires when an addon asks the Settings window to open.

```
SETTINGS_PANEL_OPEN: openToCategoryID, scrollToElementName
```

- **`openToCategoryID`** (number or string, or nil) — the category to show.
- **`scrollToElementName`** (string or nil) — the setting to scroll to.

## `SOUNDKIT_FINISHED` event

Fires when a sound finishes playing.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("SOUNDKIT_FINISHED")
f:SetScript("OnEvent", function()
    print("finished:", arg1)   -- the handle of the sound that ended
end)

C_Sound.PlaySound(8959, nil, nil, true)
```

| Argument | Meaning |
|---|---|
| `arg1` | `soundHandle` — the handle [`C_Sound.PlaySound`](Sound.md#c_soundplaysoundsoundkitid--channel-forcenoduplicates-runfinishcallback-overridepriority-volumeoverride) returned for the sound that just ended. |

A sound stopped with [`StopSound`](Sound.md#stopsoundsoundhandle--fadeouttime)
also sends the event.

It fires **only** for sounds played with `runFinishCallback` set to `true`.
Sounds played any other way report nothing — every footstep and button
click would otherwise raise an event.

The event arrives on the frame after the sound ends, which is when the
client releases it.

## `SPELL_ACTIVATION_OVERLAY_SHOW` / `SPELL_ACTIVATION_OVERLAY_HIDE` events

Fire when a spell alert starts or ends. See the
[SpellActivationOverlay](SpellActivationOverlay.md) section for the spells
that have alerts.

| Event | Args | When |
|---|---|---|
| `SPELL_ACTIVATION_OVERLAY_SHOW` | `spellID`, `texture`, `locationType`, `scale`, `r`, `g`, `b` | A proc aura landed on the player. `spellID` is the aura. |
| `SPELL_ACTIVATION_OVERLAY_HIDE` | `spellID` (or nil) | The aura left the player. If `spellID` is nil, every alert ends. |

- `texture` is a texture path that names the art of the alert. An addon
  that draws the alert supplies a texture file for each path.
- `locationType` is an [`Enum.ScreenLocationType`](SpellActivationOverlay.md#enumscreenlocationtype)
  value.
- `scale` is a size multiplier, and `r`, `g` and `b` are a tint from 0
  to 255.

When the player enters the world (login, `/reload` or a zone change),
`SPELL_ACTIVATION_OVERLAY_HIDE` fires with nil. Then
`SPELL_ACTIVATION_OVERLAY_SHOW` fires again for each alert that continues.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("SPELL_ACTIVATION_OVERLAY_SHOW")
f:RegisterEvent("SPELL_ACTIVATION_OVERLAY_HIDE")
f:SetScript("OnEvent", function()
    if event == "SPELL_ACTIVATION_OVERLAY_SHOW" then
        MyAlert_Show(arg1, arg2, arg3, arg4, arg5, arg6, arg7)
    elseif arg1 then
        MyAlert_Hide(arg1)
    else
        MyAlert_HideAll()
    end
end)
```

## `SPELL_ACTIVATION_OVERLAY_GLOW_SHOW` / `SPELL_ACTIVATION_OVERLAY_GLOW_HIDE` events

Fire when the glow of a spell starts or ends.

| Event | Args | When |
|---|---|---|
| `SPELL_ACTIVATION_OVERLAY_GLOW_SHOW` | `spellID` | The glow of the spell started. |
| `SPELL_ACTIVATION_OVERLAY_GLOW_HIDE` | `spellID` | The glow of the spell ended. |

Each event names one spell ID. A spell with ranks fires one event for each
rank in the spellbook. When the event fires,
[`IsSpellOverlayed`](SpellActivationOverlay.md#c_spellactivationoverlayisspelloverlayedspellid--isspelloverlayedspellid)
already gives the new answer.

When you learn or unlearn a spell while a glow is active, the events fire
for the spells that start or stop glowing. For example, a new rank of a
glowing spell starts to glow at once.

## `TRADE_SKILL_FILTER_UPDATE` event

Fires with no payload when
[`SetTradeSkillItemNameFilter`](TradeSkillUI.md#settradeskillitemnamefiltertext)
changes the name filter of the trade-skill window. When the window opens on
a different profession, or after a logout, the filter clears, but this
event does not fire.

## `UI_SCALE_CHANGED` event

Fires (with no payload) each time the game applies the interface scale to
`UIParent`. This occurs when:

- the `uiScale` setting changes while `useUiScale` is on,
- the `useUiScale` setting changes, or
- the size of the game window changes.

The event also fires one time when you log in and after each reload of the
UI, before `PLAYER_LOGIN`.

`DISPLAY_SIZE_CHANGED` always fires immediately before `UI_SCALE_CHANGED`.
This is also true for a change of the `uiScale` or `useUiScale` setting.
When the events fire, `UIParent` already has the new scale.

The event also fires when the new scale is the same as the old scale. A call
to `UIParent:SetScale()` from Lua does not fire it.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("UI_SCALE_CHANGED")
f:SetScript("OnEvent", function()
    print(UIParent:GetScale())
end)
```

## `UNIT_AREA_CHANGED` event

Fires when a group member moves to a different zone.

```
UNIT_AREA_CHANGED: unitTarget
```

- **`unitTarget`** (string) — the unit token of the member, for example
  `party1` or `raid12`. A member that has more than one token (for
  example `party1` and `raid3`) gets one event for each token.

The event also fires for a member that the client cannot see, for example
a member in another zone. The client puts a member that it can see in the
zone of the player. As a result, the event fires when a member comes into
view from a different zone. It does not fire when a member that the client
can see moves to a different zone. The event does not fire for `player`.

For a raid member, the zone value of
[`GetRaidRosterInfo`](https://warcraft.wiki.gg/wiki/API_GetRaidRosterInfo)
already gives the new zone when the event fires.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("UNIT_AREA_CHANGED")
f:SetScript("OnEvent", function()
    print(UnitName(arg1), "changed zone")
end)
```

## `UNIT_AURA_DELTA` event

Fires when the auras on a unit change. The payload tells you which auras
changed, so a handler does not have to read all the auras of the unit
again. This is a ClassicAPI extension. Its payload has the shape of the
modern `UNIT_AURA` payload, but it holds instance IDs only. `UNIT_AURA`
itself does not change.

```
UNIT_AURA_DELTA: unitTarget, updateInfo
```

- **`unitTarget`** (string) — the unit token. A unit that has more than
  one token (for example `target` and `party1`) gets one event for each
  token.
- **`updateInfo`** (table):

| Field | Type | Meaning |
|---|---|---|
| `isFullUpdate` | boolean | `true` when the handler must read all the auras of the unit again. The three lists are then `nil`. |
| `addedAuraInstanceIDs` | table? | The instance IDs of the auras that the unit got. `nil` when there are none. |
| `updatedAuraInstanceIDs` | table? | The instance IDs of the auras that stayed on the unit but changed: a new stack count, a refresh, or a new duration. `nil` when there are none. |
| `removedAuraInstanceIDs` | table? | The instance IDs of the auras that went off the unit. `nil` when there are none. |

The client uses the same `updateInfo` table and the same lists again for the
next event, with new values. To keep a value after the handler returns, copy
it.

An instance ID is the `auraInstanceID` field of an
[`AuraData`](UnitAuras.md#auradata-table-shape) table. To read an added or updated
aura, give its ID to
[`C_UnitAuras.GetAuraDataByAuraInstanceID`](UnitAuras.md#c_unitaurasgetauradatabyaurainstanceidunit-aurainstanceid--buf).

```lua
local spells = {}  -- auraInstanceID -> spellId, for the player
local buf = {}

local function ReadAll()
    spells = {}
    for _, filter in ipairs({ "HELPFUL", "HARMFUL" }) do
        local i = 1
        local d = C_UnitAuras.GetAuraDataByIndex("player", i, filter)
        while d do
            if d.auraInstanceID then
                spells[d.auraInstanceID] = d.spellId
            end
            i = i + 1
            d = C_UnitAuras.GetAuraDataByIndex("player", i, filter)
        end
    end
end

local f = CreateFrame("Frame")
f:RegisterEvent("PLAYER_ENTERING_WORLD")
f:RegisterEvent("UNIT_AURA_DELTA")
f:SetScript("OnEvent", function()
    if event == "PLAYER_ENTERING_WORLD" then
        ReadAll()
        return
    end
    if arg1 ~= "player" then
        return
    end
    if arg2.isFullUpdate then
        ReadAll()
        return
    end
    for _, id in ipairs(arg2.removedAuraInstanceIDs or {}) do
        spells[id] = nil
    end
    for _, id in ipairs(arg2.addedAuraInstanceIDs or {}) do
        local d = C_UnitAuras.GetAuraDataByAuraInstanceID("player", id, buf)
        if d then
            spells[id] = d.spellId
        end
    end
end)
```

Some rules:

- **The tables are valid only during the handler.** Each fire uses the
  same `updateInfo` table and the same three lists again. To keep a list,
  copy it.
- **The event gives changes, not the start state.** Read all the auras of
  a unit before you use its deltas: when you register the event, and when
  a token starts to name a different unit (for example on
  `PLAYER_TARGET_CHANGED`). The event does not fire when a unit only gets
  a new token.
- **One event for each unit and token in each frame.** All the changes of
  one frame come together.
- **`isFullUpdate`** is `true` when no list is available. For example,
  this occurs when a unit comes back into view.
- A refresh that changes nothing that the client can see does not fire
  the event.
- When no frame is registered for the event, the client builds no lists.

## `UNIT_CONNECTION` event

Fires when a group member goes offline or comes back online.

```
UNIT_CONNECTION: unitTarget, isConnected
```

- **`unitTarget`** (string) — the unit token of the member, for example
  `party1` or `raid12`. A member that has more than one token (for
  example `party1` and `raid3`) gets one event for each token.
- **`isConnected`** (boolean) — `true` when the member is online, `false`
  when the member is offline.

The event also fires for a member that the client cannot see, for example
a member in another zone. When the event fires,
[`UnitIsConnected(unitTarget)`](https://warcraft.wiki.gg/wiki/API_UnitIsConnected)
already gives the new state.

The event does not fire for a member that joins the group offline, or for a
member that leaves. In a party, it fires before `PARTY_MEMBERS_CHANGED`. In
a raid, it fires after `RAID_ROSTER_UPDATE`, so the `raidN` tokens are the
new ones.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("UNIT_CONNECTION")
f:SetScript("OnEvent", function()
    print(UnitName(arg1), arg2 and "is online" or "is offline")
end)
```

## `UNIT_DISTANCE_CHECK_UPDATE` event

Fires when a unit comes within 250 yards of you or goes farther away.

```
UNIT_DISTANCE_CHECK_UPDATE: unitTarget, isInDistance
```

- **`unitTarget`** (string) — the unit token.
- **`isInDistance`** (boolean) — `true` when the unit is less than 250
  yards from you.

The distance is measured on the map, without height. It is measured
from the unit that you move. Usually this is you. The event measures
these units:

- you, and the members of your party or raid, and the pets of these
  units;
- a member who is not in view, from the last position that the server
  sent for that member. A member on a different map is not in distance.

All other units are always in distance. A unit with no known position
is also in distance.

The units, the first event and the tokens follow the same rules as
[`UNIT_IN_RANGE_UPDATE`](#unit_in_range_update-event):

- Only the units that you give to `RegisterUnitEvent` are measured.
- The first measurement of a unit fires the event.
- The event fires one time for each token of the unit.

```lua
local f = CreateFrame("Frame")
f:RegisterUnitEvent("UNIT_DISTANCE_CHECK_UPDATE", "party1", "party2")
f:SetScript("OnEvent", function()
    print(UnitName(arg1), arg2 and "is near" or "is far away")
end)
```

## `UNIT_FACTION` event (fire-coverage fix)

`UNIT_FACTION` is a stock event, but the stock client **never fires it**
for the faction changes below. ClassicAPI fires it in these cases, so
addons that observe `UNIT_FACTION` see these state changes.

Payload: `arg1` is the unit token string, always `"player"` for these
paths (you can only toggle / sync rep on the local player).

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("UNIT_FACTION")
f:SetScript("OnEvent", function()
    if event == "UNIT_FACTION" and arg1 == "player" then
        RefreshFactionUI()
    end
end)
```

**Paths that now fire `UNIT_FACTION("player")`:**

| Path | Trigger | Fires when |
|------|---------|-----------|
| `FactionToggleAtWar` | Lua call to toggle AT_WAR | The faction's flags changed (not for PEACE_FORCED no-ops, looting-blocked attempts, standing-blocked attempts) |
| `SetFactionInactive` / `SetFactionActive` | Lua call to toggle INACTIVE | The faction's flags changed |
| Server reputation update | Server rep-change push (kills, quest turn-ins, etc.) | The flags of any faction changed — includes AT_WAR changes when standing crosses the -3000 threshold |
| Server AT_WAR update | Server force-change of AT_WAR (faction reset, server-side state push) | Always |
| Login faction sync | Server initial faction sync at login | Always, after the faction list is complete |

With the last one, addons that use `UNIT_FACTION` (not `PLAYER_LOGIN` /
`VARIABLES_LOADED`) also see the initial load.

One server update can change many factions. It fires `UNIT_FACTION`
one time.

**Not yet covered:**
- Unit-faction-template changes for *non-player* units (mind control,
  charm, server-side faction scripts). For these changes, ClassicAPI
  does not fire `UNIT_FACTION` on the affected unit token.
  Mostly affects nameplate / threat addons in rare encounter mechanics.

## `UNIT_IN_RANGE_UPDATE` event

Fires when a unit moves into or out of the range that
[`UnitInRange`](Unit.md#unitinrangeunit) checks.

```
UNIT_IN_RANGE_UPDATE: unitTarget, isInRange
```

- **`unitTarget`** (string) — the unit token.
- **`isInRange`** (boolean) — the new first return value of
  `UnitInRange(unitTarget)`.

The client checks only the units that frames give to
`RegisterUnitEvent` for this event. A frame that uses `RegisterEvent`
adds no units. It gets the events for the units that other frames give.
The client checks the units on each frame, while a frame is registered
for the event.

The client keeps one value for each unit:

- The first check of a unit fires the event, also when the value is
  `false`.
- After that, the event fires only when the value changes.
- When you go through a loading screen, the client forgets the values.
  Thus, the next check of each unit fires the event again.

The event fires one time for each token of the unit, for example
`party1`, `raid3` and `target`. A frame that uses `RegisterUnitEvent`
gets only the events for its own tokens.

```lua
local f = CreateFrame("Frame")
f:RegisterUnitEvent("UNIT_IN_RANGE_UPDATE", "party1", "party2")
f:SetScript("OnEvent", function()
    print(arg1, arg2 and "is in range" or "is out of range")
end)
```

## `UNIT_POWER_UPDATE` / `UNIT_POWER_FREQUENT` / `UNIT_MAXPOWER` events

`UNIT_POWER_UPDATE` and `UNIT_POWER_FREQUENT` fire when the power of a
unit changes. `UNIT_MAXPOWER` fires when the maximum power of a unit
changes.

```
UNIT_POWER_UPDATE: unitTarget, powerType
UNIT_POWER_FREQUENT: unitTarget, powerType
UNIT_MAXPOWER: unitTarget, powerType
```

- **`unitTarget`** (string) — the unit token. A unit that has more than
  one token (for example `target` and `focus`) gets one event for each
  token.
- **`powerType`** (string) — the power that changed: `"MANA"`, `"RAGE"`,
  `"FOCUS"`, `"ENERGY"`, `"COMBO_POINTS"`, or `"HAPPINESS"`.

A change of the player's combo points fires `UNIT_POWER_UPDATE` and
`UNIT_POWER_FREQUENT` with `"COMBO_POINTS"` for each token of the player.
`PLAYER_COMBO_POINTS` also fires, as before. The maximum of combo points does
not change, so `UNIT_MAXPOWER` does not fire for them.

The client gets each power change from the server, so
`UNIT_POWER_FREQUENT` fires at the same times as `UNIT_POWER_UPDATE`. The
events fire for each unit token that gets unit events. For a unit that the
client can see, they fire for every power of the unit, not only for its
primary power. For a group member that the client cannot see, for example
a member in another zone, they fire for the primary power of the member
only. For such a member, a change of status (for example online or offline)
fires them only when the member dies, becomes a ghost, or comes back to life.
The new values are
[`UnitPower(unitTarget, type)` and `UnitPowerMax(unitTarget, type)`](Unit.md#unitpowerunit--powertype--unmodified--unitpowermaxunit--powertype--unmodified).

```lua
local f = CreateFrame("Frame")
f:RegisterUnitEvent("UNIT_POWER_UPDATE", "player")
f:SetScript("OnEvent", function()
    if arg2 == "ENERGY" then
        print("Energy:", UnitPower("player", Enum.PowerType.Energy))
    end
end)
```

## `COMBO_TARGET_CHANGED` event

Fires when the player's combo points move to another unit, that is, when
the first combo point lands on a new unit. The event has no arguments.

When a rogue or druid targets a different unit, the server sets the combo
points to `0` (`PLAYER_COMBO_POINTS` and `UNIT_POWER_UPDATE` fire). The combo
target stays the old unit until a combo point lands on another unit, so this
event fires then, not when you change targets.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("COMBO_TARGET_CHANGED")
f:SetScript("OnEvent", function()
    print("Combo points on target:", GetComboPoints("player", "target"))
end)
```

## `UNIT_SPELL_HASTE` event

Fires when the spell haste of a unit changes.

```
UNIT_SPELL_HASTE: unitTarget
```

- **`unitTarget`** (string) — the unit token. A unit that has more than
  one token (for example `target` and `focus`) gets one event for each
  token.

The new value is
[`UnitSpellHaste(unitTarget)`](Unit.md#unitspellhasteunit). The event fires for
each unit token that gets unit events, and only for units that the client
can see.

## `UNIT_TARGET` event

Fires when the target of a unit changes.

```
UNIT_TARGET: unitTarget
```

- **`unitTarget`** (string) — the unit token. A unit that has more than
  one token (for example `target` and `focus`) gets one event for each
  token.

The event fires for each unit token that gets unit events, `focus`
included. It fires only for units that the client can see. The token of
the new target is `unitTarget .. "target"`, for example `focustarget`.

```lua
local f = CreateFrame("Frame")
f:RegisterUnitEvent("UNIT_TARGET", "focus")
f:SetScript("OnEvent", function()
    print("Focus target:", UnitName("focustarget") or "none")
end)
```

## `UNIT_TARGETABLE_CHANGED` event

Fires when a unit becomes selectable or stops being selectable, for
example a boss that leaves the fight for a phase.

```
UNIT_TARGETABLE_CHANGED: unitTarget
```

- **`unitTarget`** (string) — the unit token. A unit that has more than
  one token (for example `target` and `focus`) gets one event for each
  token.

The event fires for each unit token that gets unit events, and only for
units that the client can see. It fires one time per unit at the end of
the frame. If the unit changes more than one time in a frame, one event
fires.

When a unit stops being selectable, the game first removes it as your
target, your focus, and your last target. If it is a soft target, the soft
targets are selected again. These changes occur before the event fires.

## `UNIT_VISIBILITY_CHANGED` event

Fires when a unit comes into the view of the client, or leaves it. This is
a ClassicAPI extension.

```
UNIT_VISIBILITY_CHANGED: unitTarget, isVisible
```

- **`unitTarget`** (string) — the unit token, or the GUID for a frame that
  used [`RegisterGUIDEvent`](Frame.md#frameregisterguideventevent-guids). A unit that
  has more than one token gets one event for each token.
- **`isVisible`** (boolean) — `true` when the unit came into view, `false`
  when it left. This is the value that `UnitIsVisible` returns when the event
  fires.

The event fires at the end of the frame, one time per unit. If a unit leaves
and comes back in the same frame, no event fires.

When a unit leaves, the event fires only for the tokens that still name it.
For example, `partyN` names a group member out of view, but `target` stops
naming a unit that is not in your group. To follow such a unit, register
its GUID.

A loading screen fires no event. After a loading screen, read
`UnitIsVisible` in your `PLAYER_ENTERING_WORLD` handler.

```lua
local f = CreateFrame("Frame")
f:RegisterGUIDEvent("UNIT_VISIBILITY_CHANGED", UnitGUID("party1target"))
f:SetScript("OnEvent", function(self, event, guid, isVisible)
    print(guid, isVisible and "came into view" or "left view")
end)
```

## `UPDATE_MOUSEOVER_UNIT` event (loss-fire fix)

The stock `UPDATE_MOUSEOVER_UNIT` fires when a mouseover unit is
**gained**, but **never on loss** — moving the cursor off a unit clears
the mouseover and signals nothing. ClassicAPI also fires it on loss, so
addons observing `UnitExists("mouseover")` can react when it becomes
false.

Payload: the event carries no args; handlers read
`UnitExists("mouseover")`, which is `nil`/false at fire time on the
loss path.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("UPDATE_MOUSEOVER_UNIT")
f:SetScript("OnEvent", function()
    if event == "UPDATE_MOUSEOVER_UNIT" then
        if UnitExists("mouseover") then
            -- gained (or changed to) a mouseover unit
        else
            -- mouseover unit lost
        end
    end
end)
```

**Transitions and who fires them:**

| From | To | Fires? | Source |
|------|----|:------:|--------|
| unit | nothing | yes | ClassicAPI (stock is silent here) |
| unit | gameobject | yes | ClassicAPI (mouseover unit genuinely lost) |
| gameobject | nothing | no | — (never fired a gain; not a unit) |
| anything | unit | yes | stock client (gain / unit→unit) |

Moving the cursor off a herb node, chest, or other game object does not
fire the event. A transition to a unit fires the event one time, not
two times.

## `UPDATE_SHAPESHIFT_FORM` event

Fires whenever the local player's shapeshift form changes — entering
or leaving cat / bear / travel / stance / shadowform / stealth /
ghost wolf / etc. No payload; call
[`GetShapeshiftFormID()`](State.md#getshapeshiftformid) from the handler to
read the new form.

The stock plural `UPDATE_SHAPESHIFT_FORMS` fires when the *list* of
available forms changes — learning a new form, not changing into one.
This singular event fires when the *current* form changes.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("UPDATE_SHAPESHIFT_FORM")
f:SetScript("OnEvent", function()
    if event == "UPDATE_SHAPESHIFT_FORM" then
        print("now in form", GetShapeshiftFormID())
    end
end)
```

The event fires only when the form ID changes. Other changes, such as
sitting or standing, do not fire it.

## `UNIT_SPELLCAST_*` events

Cast/channel events for the **local player and other units**. Cast-bar /
rotation addons register these instead of the arg-less `SPELLCAST_*` events
and read `unit, castGUID, spellID` directly. Fifteen events are provided;
six also fire for non-player units, and two fire only for your target and
focus:

| Event | Fires when | Units | Args |
|-------|-----------|-------|------|
| `UNIT_SPELLCAST_SENT` | the cast request leaves the client (earliest point) | player | `unit, target, castGUID, spellID, spellName, rank` |
| `UNIT_SPELLCAST_START` | a cast-time spell begins | all | `unit, castGUID, spellID, spellName, rank` |
| `UNIT_SPELLCAST_STOP` | a cast-time spell ends (any reason) | all | same |
| `UNIT_SPELLCAST_DELAYED` | pushback extends the cast | player | same |
| `UNIT_SPELLCAST_SUCCEEDED` | the spell goes off — incl. instants | all | same |
| `UNIT_SPELLCAST_INTERRUPTED` | a started **cast** is interrupted (a kick, or a cancel by moving or jumping) — never for channels | all | same |
| `UNIT_SPELLCAST_FAILED` | a cast fails with an error shown: it is refused before it starts (range, mana, cooldown, moving), or a started cast fails (line of sight, target died) | player | same |
| `UNIT_SPELLCAST_FAILED_QUIET` | a cast fails with **no** error shown (spammy retry, reticle cancel, …) | player | same |
| `UNIT_SPELLCAST_CHANNEL_START` | a channel begins | all | same |
| `UNIT_SPELLCAST_CHANNEL_UPDATE` | pushback shortens a channel | player | same |
| `UNIT_SPELLCAST_CHANNEL_STOP` | a channel ends | all | same |
| `UNIT_SPELLCAST_RETICLE_TARGET` | a ground-target reticle appears (AoE placement — Blizzard, Flare, …) | player | `unit, "", spellID, spellName, rank` |
| `UNIT_SPELLCAST_RETICLE_CLEAR` | the reticle is placed or cancelled | player | `unit, "", spellID, spellName, rank` |
| `UNIT_SPELLCAST_INTERRUPTIBLE` | the unit's current cast can be interrupted again | target, focus | `unit` |
| `UNIT_SPELLCAST_NOT_INTERRUPTIBLE` | the unit's current cast can no longer be interrupted | target, focus | `unit` |

`unit` (arg1) is the token of the casting unit — `"player"` for your own
casts, or a unit token (`"target"`, `"focus"`, `"party3"`, `"nameplate2"`,
`"pet"`, `"mouseover"`, …) for another unit. `spellName` / `rank` are
ClassicAPI tail extensions; addons reading only the first three positional
args are unaffected.

**Per-token fan-out.** A caster GUID can map to several tokens at once (your
`target` is also `party2` and `nameplate1`). The event fires
**once per token** currently pointing at the caster, so a `target`-frame
cast bar, a `party2` frame, and a nameplate cast bar each get their own
event with the same castGUID. Tokens are resolved fresh at fire time (they
shift frame-to-frame). If you run **SuperWoW**, its raw-GUID token (`"0x…"`)
is deliberately filtered out — only standard tokens are fanned out.

**Non-player limits.** Only the six events above fire for other units, and
they're **best-effort** — driven purely by the packets an observer receives:
- `SENT` never fires (only your own outgoing casts are visible).
- `DELAYED` / `CHANNEL_UPDATE` never fire (pushback is sent only to the
  caster, so another unit's bar can't stretch/shrink from damage).
- `FAILED` never fires (a pre-cast requirement failure is client-local).
- A remote cast/channel only has timing from the moment the client saw
  it start. Casters who were already casting when they came into range
  have no start time.

**Channels never fire `INTERRUPTED`.** Only `CHANNEL_STOP` fires when a
channel ends, whether it completed or was cut short, for both the player and
other units. `INTERRUPTED` is a cast-only event.

**Channels without a bar.** Some channels are flagged to show no channel bar
(Hakkar's Blood Siphon, for example). They fire no channel events, and
`C_Spell.UnitChannelInfo` returns nothing for them.

**Interruptible events.** `NOT_INTERRUPTIBLE` and `INTERRUPTIBLE` fire when
the `notInterruptible` value of your target's or your focus's current cast
changes during that cast. For example, the caster gains or loses an aura
that blocks your interrupts. The first value of a cast fires no event: read it
from `C_Spell.UnitCastingInfo` or `C_Spell.UnitChannelInfo` at `START`. The
only argument is the unit token.

**Reticle events** fire for ground-targeted (AoE) spells only, always for the
player: `RETICLE_TARGET` when the placement reticle comes up, `RETICLE_CLEAR`
when it's placed or cancelled. There's no cast yet, so the castGUID slot
(arg2) is empty. An event argument cannot be `nil` in the middle of the
list, so arg2 is `""` here. `unit` (arg1) and `spellID`
(arg3) are exact; arg2 is inconsequential for a reticle.

**castGUID.** A synthesized string of the shape
`Cast-<type>-<serverID>-<instanceID>-<zoneUID>-<spellID>-<castUID>`. Server /
instance / zone aren't known here, so those three fields are `0`; the
load-bearing parts are the `spellID` (field 6, which addons `strsplit("-")`
out) and a unique-per-cast `castUID` (field 7). **Every event of one cast
carries the same castGUID**, so `SENT` → `START`/`CHANNEL_START` →
`SUCCEEDED` → `STOP`/`CHANNEL_STOP` all pair up — including across the caster
and observers (they converge on the same value), and a chained same-spell
recast gets its own castUID. The `type` and `castUID` follow the
[spell-cast-GUID spec](https://warcraft.wiki.gg/wiki/GUID#Cast):
- **Type 3** (real casts — the common case): `castUID` is time-based — the
  low 23 bits are the cast's UNIX-epoch second, the higher bits a per-second
  counter.
- **Type 2** (`UNIT_SPELLCAST_FAILED` — a local-only cast that never reached
  the server): `castUID` is a plain locally-incrementing integer.

**Ordering:**

- Cast-time spell: `SENT → START → SUCCEEDED → STOP`.
- Channel: `SENT → CHANNEL_START → SUCCEEDED → CHANNEL_STOP` (CHANNEL_START
  before SUCCEEDED).
- Cast, then channel (Mind Control, Seduction): `SENT → START → SUCCEEDED →
  STOP → CHANNEL_START → CHANNEL_STOP`. All of these events carry the same
  castGUID.
- Instant: `SENT → SUCCEEDED`.

**INTERRUPTED vs FAILED vs FAILED_QUIET:** the reason that the game gives
for the failure decides the event:

- `INTERRUPTED`: the reason is an interrupt. This includes an enemy kick, and
  a cast that you cancel by moving, jumping or pressing Escape.
- `FAILED_QUIET`: the reason is one of three that show no error:
  `SPELL_IN_PROGRESS` (casting while already casting, or a spell-queue
  rejection), `DONT_REPORT` (fake fails, a cancelled ground reticle) and
  `CHARMED`.
- `FAILED`: any other reason. This includes a spell that never started (out
  of range, not enough mana, on cooldown, moving) and a started cast that
  fails at the end (line of sight, target died).

A started cast that fails then fires `STOP`. Holding the cast key while
running fires `FAILED` once for each new attempt.

**Channel pushback (player).** Taking damage while channeling shortens the
channel; `CHANNEL_UPDATE` fires on each hit and
[`C_Spell.UnitChannelInfo`](Spell.md#c_spellunitchannelinfounit--c_spellchannelinfo)'s
`endTimeMs` re-anchors to the server's new remaining time, so cast bars
shrink correctly. (The event carries no time — it's a "re-read now" trigger;
timing is read back from `UnitChannelInfo`.)

An event fires only when a frame is registered for it. When no addon
uses these events, they have almost no cost.

```lua
local f = CreateFrame("Frame")
for _, e in ipairs({
    "UNIT_SPELLCAST_START", "UNIT_SPELLCAST_STOP",
    "UNIT_SPELLCAST_SUCCEEDED", "UNIT_SPELLCAST_CHANNEL_START",
}) do f:RegisterEvent(e) end
f:SetScript("OnEvent", function()
    -- event, arg1, ... arrive as globals, not function params
    if arg1 == "target" then print(event, arg3) end  -- arg3 = spellID
end)
```

> **Additive to the stock `SPELLCAST_*` events.** The stock arg-less
> `SPELLCAST_START` / `SPELLCAST_CHANNEL_UPDATE` / … still fire as before;
> these `UNIT_`-prefixed events sit on top. The empowered-cast events
> (`UNIT_SPELLCAST_EMPOWER_*`) are not implemented — there are no empowered
> casts here.

## `USER_WAYPOINT_UPDATED` event

Fires (with no payload) whenever the user waypoint changes — when
[`C_Map.SetUserWaypoint`](Map.md#c_mapsetuserwaypointuimappoint) places one, and
when [`C_Map.ClearUserWaypoint`](Map.md#c_mapgetuserwaypoint--c_maphasuserwaypoint--c_mapclearuserwaypoint)
removes one. Re-read the pin with `C_Map.GetUserWaypoint` when it fires.

Clearing while no pin is set changes nothing, so it fires nothing.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("USER_WAYPOINT_UPDATED")
f:SetScript("OnEvent", function()
    local point = C_Map.GetUserWaypoint()
    -- redraw the pin, or hide it when point is nil
end)
```

## `WEAPON_ENCHANT_CHANGED` event

Fires (with no payload) when the temporary enchant on an equipped
weapon changes: main hand (16), off hand (17), or ranged (18). Poisons,
oils, sharpening stones, and shaman weapon imbues are temporary
enchants.

The event fires when an enchant is applied, renewed, or removed, and
when it loses a charge. A renewal of the same enchant changes only the
time left. For a renewal, this event is the only event that fires.

The event collapses to one fire per frame. It does not fire when a
different weapon goes into the slot. `WEAPON_SLOT_CHANGED` fires for
that change.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("WEAPON_ENCHANT_CHANGED")
f:RegisterEvent("WEAPON_SLOT_CHANGED")
f:SetScript("OnEvent", function()
    local hasMain, mainMs = GetWeaponEnchantInfo()
    -- restart the enchant timer from mainMs
end)
```

## `WEAPON_SLOT_CHANGED` event

Fires (with no payload) when the item in a weapon slot changes: main
hand (16), off hand (17), or ranged (18). Equip, unequip, and swap all
fire it.

Slot 18 holds relics (Libram, Idol, Totem) for Paladins, Shamans, and
Druids. A relic is not a weapon, so the event does not fire for one.
`UnitHasRelicSlot("player")` reports which kind of slot 18 the player
has.

Use this instead of `PLAYER_EQUIPMENT_CHANGED` when only the weapons
matter — a swing-timer bar, or any code that re-reads
`UnitAttackSpeed` and `UnitRangedDamage`.

The event collapses to one fire per frame. A single action that changes
two weapon slots fires the event one time, not two.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("WEAPON_SLOT_CHANGED")
f:SetScript("OnEvent", function()
    SwingBars_ReadWeapons()
end)
```
