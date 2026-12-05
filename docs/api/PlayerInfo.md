# PlayerInfo

## `C_PlayerInfo.CanUseItem(itemID)`

Returns `true` if the local player meets the item's **use/equip
requirements**, `false` otherwise. This is the "would the item be red in
the tooltip" gate, and rounds out the item-usability trio:

| Function | Question it answers |
|----------|---------------------|
| `C_Item.IsEquippableItem(item)` | Does the item fit *some* slot? (static, player-independent) |
| `IsUsableItem(item)` | Is the item's *on-use* ability castable right now? |
| `C_PlayerInfo.CanUseItem(itemID)` | May *this* player equip/use it at all? |

So this is what answers "a Mail chest on a Mage" (armor proficiency), "a
level-40 item at level 20" (RequiredLevel), and class/race-restricted gear.

`itemID` is a number. An item link is also accepted (ClassicAPI extension).
A missing argument, a number outside the int32 range, or a string with no
item link in it raises a usage error. Checks performed:

1. **Proficiency** — for weapons and armor, the player must have the
   proficiency for the item's subclass. Item classes with no proficiency concept
   (consumables, trade goods, …) are unrestricted.
2. **RequiredLevel** ≤ player level.
3. **AllowableClass / AllowableRace** masks include the player.
4. **RequiredSkill** — the player must have the item's skill line at an
   effective rank ≥ `RequiredSkillRank` (e.g. a mount that "Requires
   Riding (150)", a tool that "Requires Engineering (200)").
5. **RequiredSpell** — the player must know the item's prerequisite spell
   (or a higher rank of it): a crafting specialization ("Requires
   Armorsmith") or a proficiency spell.
6. **RequiredHonorRank / RequiredCityRank** — PvP-rank gates (the player's
   honor rank and earned PvP-medal bitmask).
7. **RequiredReputation** — current standing with the item's faction must
   reach the required reaction band (e.g. "Requires Honored with …").

```lua
C_PlayerInfo.CanUseItem(12640)  -- Lionheart Helm (plate) → true on a Warrior, false on a Mage
C_PlayerInfo.CanUseItem(6948)   -- Hearthstone → true (no restrictions)
C_PlayerInfo.CanUseItem(19872)  -- a mount → false without Riding (150)
C_PlayerInfo.CanUseItem(12717)  -- Plans: Lionheart Helm → false without the Armorsmith spec
```

> Synchronous, like `C_Item.IsEquippableItem`: an uncached item returns
> `false` with no async load fired. Warm the cache
> (`C_Item.RequestLoadItemDataByID`) and re-check on `ITEM_DATA_LOAD_RESULT`
> if needed.

## `C_PlayerInfo.GUIDIsPlayer(guid)` / `GUIDIsCreature` / `GUIDIsPet` / `GUIDIsGameObject`

Type checks on the raw GUID format. GUIDs encode the
entity type in the high 16 bits of the qword — players have
`0x0000` (low dword = player ID), creatures `0xF130xxxx`, pets
`0xF140xxxx`, game objects (herbs / chests / etc.) `0xF110xxxx`,
items `0x4000xxxx`. Each function returns `true` only for its
specific prefix; the `"0x0000000000000000"` sentinel returns
`false` from all four.

```lua
if C_PlayerInfo.GUIDIsPlayer(UnitGUID("target")) then
    -- target is a player
end

-- Combat log triage: did a player or a creature land that hit?
local function OnCombatLogEvent(self, event, timestamp, subevent, hideCaster, sourceGUID)
    if subevent == "SWING_DAMAGE" then
        if C_PlayerInfo.GUIDIsPlayer(sourceGUID) then ... end
    end
end
```

`GUIDIsPlayer` takes a single GUID argument; the other three are
companions for the most common type-distinction needs.
For other types (corpse, dynamic object, transport, item) the
underlying classifier exists internally — let us know if you need
one exposed.

Accepts either the 16-digit `"0xHHHHHHHHLLLLLLLL"` form or the
8-digit `"0xLLLLLLLL"` shortcut (high dword implicitly zero).
Malformed input returns `false` rather than raising — tolerant of
stale GUIDs from addon-side caches.

## `C_PlayerInfo.RequestLoadPlayerDataByGUID(guid)`

Asks the server for the name, class, race, and sex of a player that is
not in the game's cache. When the server answers, the game fires
[**`PLAYER_DATA_LOAD_RESULT(guid, success)`**](Events.md#player_data_load_result-event).
After this event,
[`GetPlayerInfoByGUID`](NameCache.md#getplayerinfobyguidguid) and
[`UnitNameFromGUID`](NameCache.md#unitnamefromguidguid) return the player.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("PLAYER_DATA_LOAD_RESULT")
f:SetScript("OnEvent", function()
    -- event args arrive as globals: arg1 = guid, arg2 = success
    if arg2 then
        local _, class, _, _, _, name = GetPlayerInfoByGUID(arg1)
        print(name .. " is a " .. class)
    end
end)

C_PlayerInfo.RequestLoadPlayerDataByGUID("0x0000000000000777")
```

The function returns `true` when it accepts the request. It returns
`false` when `guid` is not the GUID of a player.

If the player is already in the cache, the event fires immediately,
during the call, with `success = true`. Each call fires one event. If
the server does not answer, the game sends the query two more times.
Then the event fires with `success = false`.

The game does not send queries during a loading screen. If you request
many players, the game sends the queries over time, not all at the same
time.

## `C_PlayerInfo.IsPlayerDataCachedByGUID(guid)`

Returns `true` when the game's cache has the player's name, class,
race, and sex. It returns `false` for a GUID that is not the GUID of a
player. This function does not send a query to the server.

```lua
if not C_PlayerInfo.IsPlayerDataCachedByGUID(guid) then
    C_PlayerInfo.RequestLoadPlayerDataByGUID(guid)
end
```

## `C_PlayerInfo.GetName / GetClass / GetRace / GetSex / IsConnected(playerLocation)`

The `PlayerLocation`-taking player accessors. A `PlayerLocation` (see
`PlayerLocation` / `PlayerLocationMixin`) wraps one way to identify a player;
these resolve it to a unit and return the requested attribute.

| Function | Returns |
|----------|---------|
| `C_PlayerInfo.GetName(playerLocation)` | `name` |
| `C_PlayerInfo.GetClass(playerLocation)` | `className, classFilename, classID` |
| `C_PlayerInfo.GetRace(playerLocation)` | `raceID` |
| `C_PlayerInfo.GetSex(playerLocation)` | `sex` (2 male / 3 female) |
| `C_PlayerInfo.IsConnected([playerLocation])` | `isConnected` |

```lua
local loc = PlayerLocation:CreateFromUnit("target")
local className, classFile, classID = C_PlayerInfo.GetClass(loc)
local name = C_PlayerInfo.GetName(loc)
local raceID = C_PlayerInfo.GetRace(loc)          -- feed into C_CreatureInfo.GetRaceInfo
local sex = C_PlayerInfo.GetSex(loc)
```

- **Supported location kinds: `unit` and `guid`.** `GetName`, `GetClass`,
  `GetRace`, and `GetSex` return nil unless the player is a visible unit
  (your target, a party or raid member nearby, someone in range). This is
  true for unit locations as well as GUID locations. The local player always
  works. The chat-line, who, battlefield-score, community, and voice kinds
  are not supported and return nil.
- `GetSex` reports `2` / `3`, the same as `UnitSex`. `IsConnected` gives the
  same answer as `UnitIsConnected`, so it also works for group members who
  are not in range. With no argument, `IsConnected` checks the local player.
- **`GetRace` / `GetClass`** return the numeric ids that
  `UnitRace` / `UnitClass` don't (those give only names). `classID` round-trips
  with [`C_CreatureInfo.GetClassInfo`](Creature.md#c_creatureinfogetclassinfoclassid) and
  `raceID` with [`C_CreatureInfo.GetRaceInfo`](Creature.md#c_creatureinfogetraceinforaceid);
  `GetClass`'s `className` / `classFilename` are the same localized name +
  non-localized token (`"WARRIOR"`) those return.
- An unresolvable or unsupported location returns nil. A malformed unit token
  raises an error, the same as passing it to `UnitName` or `UnitClass`.

## `C_PlayerInfo.GetDisplayID()` / `GetNativeDisplayID()` / `IsDisplayRaceNative()`

These functions give the creature display of your character. They take no
arguments.

| Function | Returns |
|----------|---------|
| `C_PlayerInfo.GetDisplayID()` | `displayID`, the display that your character shows now |
| `C_PlayerInfo.GetNativeDisplayID()` | `nativeDisplayID`, the display of your character with no form |
| `C_PlayerInfo.IsDisplayRaceNative()` | `true` when the display shows the race of your character |

- A shapeshift form or a transform changes `GetDisplayID`.
  `GetNativeDisplayID` does not change.
- `IsDisplayRaceNative` is `false` when your character shows a character model
  of a different race. A creature display, for example a cat form or a
  polymorph, gives `true`.
- With no character in the world, the two IDs are `0` and
  `IsDisplayRaceNative` is `false`.

```lua
if C_PlayerInfo.GetDisplayID() ~= C_PlayerInfo.GetNativeDisplayID() then
    print("You are in a form or a transform.")
end
```
