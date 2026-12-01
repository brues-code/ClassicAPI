# Unit

## `UnitGUID(unit)`

Returns the unit's 64-bit GUID formatted as a hex string
`"0xHHHHHHHHLLLLLLLL"` (16 hex digits, hi dword first), or `nil` if the
resolved unit's GUID is empty (e.g. `"target"` with nothing targeted,
empty party/raid slot).

```lua
local guid = UnitGUID("player")  -- "0x0000000000000777" (low IDs are local-realm characters)
local guid = UnitGUID("target")  -- "0xF13000059A002553" (the F130... prefix tags creatures)
local guid = UnitGUID("party1")  -- works even if party1 is on a different continent
```

The returned string is itself accepted as a unit token — `UnitName(guid)`,
`UnitHealth(guid)`, etc. all work — so a GUID round-trips as a stable
handle. See [Unit tokens (GUID literals)](NamePlate.md#unit-tokens-guid-literals).

**Works for OOR party / raid members.** `"partyN"` / `"raidN"` return
the GUID also when the client cannot see the member (e.g. on another
continent, in a different zone phase).

> **GUID format.** GUIDs here are plain 64-bit integers — there's no
> `"Player-RealmID-CharacterID"` / `"Creature-0-0-MapID-..."` prefix
> system. Addons written for the prefixed form will need to either accept
> the `"0x..."` form or extract the raw hex.

> **Errors on invalid unit tokens.** Same behavior as the other
> unit-token functions (`UnitAffectingCombat`, `UnitName`, etc.) —
> passing a string that doesn't match a known unit ID raises a Lua
> error rather than returning nil. Unit tokens that
> resolve to "no current unit" (like `"target"` with nothing
> targeted) return nil cleanly.

## `UnitTokenFromGUID(guid)`

Best-effort reverse lookup: given a GUID string in the
`"0xHHHHHHHHLLLLLLLL"` format `UnitGUID` returns, walk the
known unit tokens and return the first one currently mapped to that
GUID, or `nil` if none of them point at it.

The search order omits `vehicle`, `arenaN`, and `arenapetN`, because no
unit can have these tokens. `nameplateN`, `bossN`, `focus`, `softenemy`,
`softfriend`, and `softinteract` are included. A boss gives `bossN` before
`target`. As with the other positional tokens, a returned
`"nameplate3"` result is only valid at that instant; the slot may
shift to a different unit between calls, so re-verify with
`UnitGUID(token)` before reusing.

```
player → pet → party1..4 → partypet1..4 → raid1..40
       → raidpet1..40 → nameplate1..N → target → focus
       → npc → mouseover → softenemy → softfriend → softinteract
```

```lua
local name, guid = GameTooltip:GetUnitGUID()
local token = UnitTokenFromGUID(guid)
if token then
    -- can now feed `token` to UnitHealth / UnitClass / etc.
end
```

> **The return is inherently unstable.** Multiple tokens can map to
> the same GUID at once (your target IS your party1, your pet IS
> your raidpet5 if you're in a raid), and the mapping changes every
> time the group roster changes, the player tabs target, or a party
> member loads in. If you cache a
> result, re-verify with `UnitGUID(token) == originalGuid` before
> reusing it.
>
> Returns `nil` for malformed GUID strings, zero GUIDs, and GUIDs
> that don't match any currently-resolvable token — including
> ex-targets, ex-mouseover units, distant players seen in the chat
> log, etc. The client has no token for those.

## `UnitTokenFromName(name [, exactMatch])`

Finds the unit called `name` and returns a token for it, or `nil` when
nobody around matches. The unit functions accept the name of a group member
or a pet directly (see [Unit tokens (names)](NamePlate.md#unit-tokens-names)). Use this
function for other units, for example a player outside your group or an NPC.

```lua
local token = UnitTokenFromName("Feral")
if token then
    print(UnitHealth(token), UnitClass(token))
end
```

The search matches on the start of the name and prefers the nearest unit,
the same rule `TargetByName` uses. Pass a true `exactMatch` to require the
whole name. It looks through your party, then your raid, then every unit
loaded around you, so it reaches units that no standard token names.

The result is a standard token such as `party1` or `target` when one fits,
and otherwise the unit's GUID, which the unit functions also accept.

Treat it as a snapshot. Which token names a unit changes as you retarget or
as the group changes, so resolve it again rather than storing it.

*ClassicAPI extension.*

## `SetUnitCursorTexture(texture, unit [, style [, includeLowPriority [, preferGamepadIcon]]])`

Sets `texture` to the cursor image that the mouse shows when it is over the
unit. For example: the speak bubble for an NPC with gossip, the mail icon
for a mailbox, or the attack sword for an enemy. When you are too far away,
the image is the grey "Unable" form.

- `texture` is a Texture object.
- `unit` is any unit token. `"softinteract"` and `"anyinteract"` can also
  point at a game object or a corpse.
- `style` has no effect.
- When `includeLowPriority` is `true`, the normal pointer also counts as an
  image. When you do not give it, the `SoftTargetLowPriorityIcons` cvar
  sets it.
- When `preferGamepadIcon` is `true` and the unit is the one that
  [`SetPreferredGamepadInteractTarget`](#setpreferredgamepadinteracttargetunit)
  set, the texture shows the gamepad interact icon in place of the cursor
  image.

Returns `true` when it sets the texture. When the unit has no image, it
returns `false` and clears the texture.
Otherwise it returns `false` and does not change the texture.

A quest cursor (see [Expanded cursors](Cursor.md#expanded-cursors-expandedcursors))
has no image, also when `includeLowPriority` is `true`.

```lua
local icon = UIParent:CreateTexture(nil, "OVERLAY")
icon:SetWidth(24)
icon:SetHeight(24)
icon:SetPoint("CENTER", 0, 100)
if SetUnitCursorTexture(icon, "softinteract") then
    icon:Show()
else
    icon:Hide()
end
```

## `SetPreferredGamepadInteractTarget([unit])`

Sets the unit that your gamepad interact button acts on. That unit shows
the gamepad interact icon in place of its cursor image: the left face
button (X on an Xbox controller, the square on a PlayStation controller,
Y on a Nintendo controller), in the label style of the active controller.

The icon shows in two places:

- the soft-interact icon over the unit (see
  [Soft interact](Targeting.md#soft-interact-softinteract--anyinteract)), when the unit is the soft-interact
  unit;
- [`SetUnitCursorTexture`](#setunitcursortexturetexture-unit--style--includelowpriority--prefergamepadicon)
  when you give `preferGamepadIcon` as `true`.

`unit` is a unit token. The function keeps the unit that the token names
at the time of the call, so call it again when the unit changes. Give
`nil` to clear it. A `/reload` also clears it.

```lua
-- Show the gamepad icon over the soft-interact unit while it is in range.
local f = CreateFrame("Frame")
f:RegisterEvent("PLAYER_SOFT_INTERACT_CHANGED")
f:SetScript("OnEvent", function()
    if UnitIsInInteractRange("softinteract") then
        SetPreferredGamepadInteractTarget("softinteract")
    else
        SetPreferredGamepadInteractTarget(nil)
    end
end)
```

## `UnitFactionGroup("player")` while addons load

`UnitFactionGroup("player")` answers while addons load (at file scope,
`ADDON_LOADED` and `VARIABLES_LOADED`), as `UnitName`, `UnitRace` and
`UnitClass` already do and as later clients do. The stock function
returns `nil` until `PLAYER_LOGIN`, and AceDB-3.0 builds its `"<faction> - <realm>"`
profile key from it at file scope.

```lua
-- at file scope, on a Human character
UnitFactionGroup("player")   -- "Alliance", "Alliance" (stock function: nil)
```

Before you enter the world, the answer comes from the character's race. The
game uses the same race-to-faction rule for a player it cannot see, and
[`C_CreatureInfo.GetFactionInfo`](Creature.md#c_creatureinfogetfactioninforaceid)
uses it for a race. After you enter the world, the result is the same as
stock, `nil` included. Results for other units do not change.

## `UnitLevel("player")` while addons load

`UnitLevel("player")` gives the level of your character while addons load
(at file scope, `ADDON_LOADED` and `VARIABLES_LOADED`). `UnitName`,
`UnitRace`, `UnitClass` and `UnitSex` also answer at that time.

```lua
-- at file scope, on a level 42 character
UnitLevel("player")   -- 42
```

Before you enter the world, the answer is the level that the character list
showed when you selected the character. After you enter the world, the
answer is the live level of the player. Only the token `"player"` uses this
rule. Results for other units do not change.

## `UnitSubName(unit)`

Returns the NPC's subtitle / title string (the small italic text
under their name in the tooltip): `"Innkeeper"`, `"Stable Master"`,
`"<Master Engineer>"`, etc. Returns `nil` for players, unsynced
NPCs, and NPCs with no subtitle.

```lua
/dump UnitSubName("target")
-- "Innkeeper"             (Stormwind innkeep)
-- "<Auction House>"       (auctioneer)
-- nil                     (a player, or a wolf in the woods)
```

The stock `UnitName` returns only one value, leaving no
direct route to the subtitle. Addons that wanted it had to scrape
`GameTooltip` text, which is fragile and required the unit to be
hovered. `UnitSubName` reads it from the creature cache, with no
tooltip round-trip.

Coverage caveat: the creature cache row is populated when an NPC
becomes visible to the client AND the server has answered the
creature query. The first time a fresh NPC appears the row may be
briefly empty — usually only one or two frames.
Subsequent calls succeed once the response lands.

## `UnitSelectionColor(unit [, useExtendedColors])` / `UnitSelectionType(unit [, useExtendedColors])`

`UnitSelectionColor` returns the colour of the selection circle of the
unit as `red, green, blue, alpha`, each from 0 to 1. `UnitSelectionType`
returns the number of that colour:

| Type | Colour | Unit |
|---|---|---|
| `0` | red | Hostile |
| `1` | orange | Unfriendly |
| `2` | yellow | Neutral |
| `3` | green | Friendly, or a player flagged for PvP |
| `4` | blue | A player that is not flagged for PvP |
| `5` | light blue `#6060FF` | Same as `4`, with extended colours |
| `6` | lavender `#AAAAFF` | A party member, with extended colours |
| `7` | light green `#AAFFAA` | A party member flagged for PvP, with extended colours |
| `8` | sky blue `#53C8FF` | A player on your friends list, with extended colours |
| `9` | grey | A dead NPC, with extended colours |

When `useExtendedColors` is `true`, the result is the colour of the name
above the head and the selection circle. When it is `false` or absent,
party members and friends get the player colour, and a dead NPC gets
its reaction colour.

```lua
/dump UnitSelectionColor("target")        -- 0, 1, 0, 1 (a friendly NPC)
/dump UnitSelectionType("party1", true)   -- 6
/dump UnitSelectionType("target", true)   -- 8 (a friend)
```

A party or raid member out of range also returns a colour. For this
unit, the PvP flag comes from the group data. A token with no unit,
for example `"target"` with no target, returns the player colour.

## `UnitCreatureFamilyID(unit)`

Returns the numeric **CreatureFamily** id (the `CreatureFamily.dbc`
row — `1` = Wolf, `2` = Cat, `3` = Spider, …) for a unit, or `nil`
when it has no family (players, non-beast NPCs, unsynced NPCs).

```lua
/dump UnitCreatureFamilyID("pet")     -- e.g. 1 for a wolf pet
/dump UnitCreatureFamilyID("target")  -- 2 for a cat, nil for a humanoid
```

Stock `UnitCreatureFamily(unit)` returns only the *localized name*
(`"Wolf"`, `"Chat"`) — awkward to compare and locale-dependent. This
extension exposes the raw id addons actually want for stable checks
(tameable-pet filtering, family-specific ability tables). It is the id
behind the name that `UnitCreatureFamily` returns.
`nil` semantics match `UnitCreatureFamily` (both return nothing for a
family of 0), and it shares `UnitSubName`'s creature-cache coverage
caveat (a fresh NPC's row may be briefly empty for a frame or two).

## `UnitCreatureTypeID(unit)`

Returns the numeric **CreatureType** id (the `CreatureType.dbc` row —
`1` = Beast, `3` = Demon, `7` = Humanoid, …) for a unit, or `nil` when
it has no resolvable type. The raw-id twin of `UnitCreatureFamilyID`.

```lua
/dump UnitCreatureTypeID("target")   -- 7 for a humanoid, 1 for a beast
/dump UnitCreatureTypeID("player")   -- 7 (Humanoid, via the player's race)
```

Stock `UnitCreatureType(unit)` returns only the *localized name*
(`"Humanoid"`, `"Humanoïde"`) — awkward to compare and locale-dependent.
This exposes the id addons want for stable checks. It covers the same
units as `UnitCreatureType`: NPCs, and players by their race (→ Humanoid).
Pair with
[`C_CreatureInfo.GetCreatureTypeInfo`](Creature.md#c_creatureinfogetcreaturetypeinfocreaturetypeid)
to get the localized name back from the id.

## `UnitCreatureID(unit)`

Returns the numeric **creature id** — the NPC / creature-template entry — for a
unit, or `nil`. This is the unit-token twin of
[`C_CreatureInfo.GetCreatureID`](Creature.md#c_creatureinfogetcreatureidguid): it does
`C_CreatureInfo.GetCreatureID(UnitGUID(unit))` for you.

```
creatureID = UnitCreatureID(unit)
```

```lua
/dump UnitCreatureID("target")   -- 1842 for Hogger, nil for a player
/dump UnitCreatureID("pet")      -- your pet's creature-template id
```

The id is read live from the unit, so it always matches the name you see, and
it is the id Wowhead and Turtle's database show for that NPC. For a unit that
is out of view, the same fallback as `C_CreatureInfo.GetCreatureID` applies.
Returns `nil` for a player (a player carries no template), an
unresolvable-but-valid token (`"target"` with nothing targeted, an empty
`"partyN"` slot), an out-of-view pet, and any unit whose GUID isn't a creature
or pet. Raises a Lua error on a garbage token — the standard `UnitX` behavior.
Pair with
[`C_CreatureInfo.GetCreatureInfoByID`](Creature.md#c_creatureinfogetcreatureinfobyidcreatureid)
to get the name from the id.

## `GetUnitSpeed(unit)`

Returns `currentSpeed, runSpeed, flightSpeed, swimSpeed` — all four
in yards/second. There is no
flying, so `flightSpeed` is always `0`.

```lua
local current, run, _, swim = GetUnitSpeed("player")
-- e.g. 7.0, 7.0, 0, 4.722 for an unmounted player running normally
-- e.g. 14.0, 14.0, 0, 4.722 with a 100% mount active (run speed
--      reflects the modifier; swim ignores mount)
```

- **`currentSpeed`** — speed the game applies to this frame's
  movement step. `0` when stationary; otherwise the walk/run/swim/
  backward variant the unit is actually moving with. Walking,
  swimming and taxi paths are handled exactly as the game does.
- **`runSpeed`** — forward-run speed. Includes mount / buff / debuff
  multipliers.
- **`flightSpeed`** — always `0`.
- **`swimSpeed`** — forward-swim speed.

All four returns are `0` if the token doesn't resolve to a visible
unit — empty `"target"`, out-of-range party member, etc. Returns
`0.0` rather than nil for non-visible units.

## `UnitIsAFK(unit)`

Returns `true` if the unit is currently AFK (toggled via `/afk` or
auto-set after idle timeout). Works for any player-controlled unit
— local self, target, party*, raid*, inspect targets. NPCs always
return `false`.

```lua
UnitIsAFK("player")   -- true if you've /afk'd
UnitIsAFK("target")   -- true if the targeted player is AFK
UnitIsAFK("party1")   -- true if party member 1 is AFK
UnitIsAFK("npc")      -- always false
```

## `UnitIsDND(unit)`

Returns `true` if the unit is currently in DND mode ("Do Not Disturb",
toggled via `/dnd`). Same unit-coverage as `UnitIsAFK` — any
player-controlled unit, false for NPCs.

```lua
UnitIsDND("player")
UnitIsDND("target")
```

## `UnitIsFeignDeath(unit)`

Returns `true` if the unit is feigning death (Hunter's `Feign Death`).

```lua
UnitIsFeignDeath("target")   -- true if a feigning hunter
```

## `UnitIsInMyGuild(unitOrName)`

Returns `1` if the unit/character shares the player's guild, `nil`
otherwise. Accepts either a unit token (`"player"`, `"target"`,
`"party1"`, etc.) or a literal character name (`"Bob"`).

```lua
UnitIsInMyGuild("player")    -- 1 if you're in any guild
UnitIsInMyGuild("target")    -- 1 if your target is a guildmate
UnitIsInMyGuild("party1")    -- 1 if party member 1 is a guildmate
UnitIsInMyGuild("Bob")       -- 1 if there's a guildmate named Bob
```

How the function finds the answer:

1. For a unit token of a nearby player, it compares the guild of that
   unit directly, as `GetGuildInfo` does. No roster fetch is needed.
2. For out-of-range party members, distant raid members, and literal
   name input, it searches the guild roster by name. This needs a
   `GuildRoster()` call first, and the server's answer must have
   arrived.

Return convention is `1.0` / `nil`, not boolean. Both
work for `if UnitIsInMyGuild(x) then` checks.

The roster search includes offline guildmates. The "show offline"
toggle has no effect on it.

## `IsUnitUntargetable(unit)`

Returns `true` when `unit` is a player that no one can target, and `false`
for all other units. A Game Master can make a player untargetable on
servers that have this command. A player that is untargetable is also not
selectable, so
[`UNIT_TARGETABLE_CHANGED`](Events.md#unit_targetable_changed-event) fires when the
result changes. If `unit` is not a string, the function raises a usage
error.

```lua
IsUnitUntargetable("target")   -- false for a creature
```

## `UnitIsPossessed(unit)`

Returns `true` if the unit is currently possessed (priest's `Mind
Control`, warlock's `Subjugate Demon`). Works for any unit token.

```lua
UnitIsPossessed("target")   -- true if mind-controlled
```

Distinct from `UnitIsCharmed`: charm covers any charm-type effect
(including pets summoned via mob-charm spells), possess is the
specific spell-driven take-over effect.

## `UnitIsMinion(unit)`

Returns `true` if `unit` is a **minion of a player** — a pet, guardian,
totem, or charmed creature — `false` otherwise. Primarily owner-based: the
unit's owner (summoner, creator, or charmer) must be a player, with
"player-controlled but not itself a player" as a fallback. Owner-based is
needed because summoned **guardians** (shown as "X's Minion") have an
owner but are not marked player-controlled, so a flag-only check would
miss them. Players, NPCs, and world creatures return
`false`.

A unit token that names no unit, or an argument that is not a string, returns
`false`. A string that is not a unit token raises an error.

```lua
UnitIsMinion("pet")     -- your pet → true
UnitIsMinion("player")  -- you → false
UnitIsMinion("target")  -- another player's felhunter → true; a boar → false
```

## `UnitIsPet(unit)`

Returns `true` if `unit` is a **pet** of a player (as opposed to a
guardian/totem "minion"), `false` otherwise — the pet↔minion
discriminator. The unit must have a player owner **and** pass the same
family-based pet/minion test that picks the `UNITNAME_TITLE_PET` vs
`UNITNAME_TITLE_MINION` tooltip label. The GUID does not separate pets
from guardians (both have the `0xF14…` prefix), and a "Minion" can also
be player-controlled. The player-owner rule also excludes wild tameable
beasts of the same family.

`UnitIsMinion` is the umbrella (pet + guardian + totem); `UnitIsPet` is the
controllable subset. A ClassicAPI extension, not a stock WoW global.
A unit token that names no unit, or an argument that is not a string, returns
`false`. A string that is not a unit token raises an error.

```lua
UnitIsPet("pet")                 -- your pet → true
-- another player's "X's Pet"    → UnitIsMinion true, UnitIsPet true
-- another player's "X's Minion" → UnitIsMinion true, UnitIsPet false (guardian, not controllable)
```

## `UnitIsOtherPlayersPet(unit)`

Returns `true` if `unit` is a minion (pet, guardian, totem, or charmed
creature) whose owner is a player **other than you**, `false` otherwise.
Owner-based: the unit's owner (summoner, creator, or charmer) must be a
player other than you. World creatures and
players (no owner) return `false`; your own minions (owner is you) return
`false`. A unit token that names no unit, or an argument that is not a string, returns
`false`. A string that is not a unit token raises an error.

```lua
UnitIsOtherPlayersPet("target")  -- a party member's pet → true; your own pet → false
```

## `UnitOwnerGUID(unit)`

Returns the GUID string (`"0x…"`) of the unit's owner — the summoner of a
pet/guardian/totem, or the charmer of a charmed unit. `nil` for an
unresolved unit and for anything with no owner (players, world creatures).

```lua
local owner = UnitOwnerGUID("pettarget")   -- e.g. the enemy hunter's GUID
if owner == UnitGUID("player") then ... end  -- is it my minion?
```

The owner is the same one that the pet functions above use: the charmer
if there is one, else the creator.

## `UnitCreatedBySpell(unit)`

Returns the spell ID that summoned `unit`: the totem-drop spell for a totem,
or the summon spell for a pet or guardian. Returns `nil` for an unresolved
unit, and for a unit that no spell summoned (players and world creatures).

This is the summoning spell, not a spell that the unit casts later. The spell
that a totem casts stays on the server and never reaches the client. The
client receives this value for every summoned unit, so it works for any unit
in range, not only your own summons. Use `GetSpellInfo` to get a readable
name.

A ClassicAPI extension, not a stock WoW global.

```lua
UnitCreatedBySpell("pet")                -- your pet's summon spell id
local id = UnitCreatedBySpell("target")  -- target a totem → its totem spell id
if id then print(GetSpellInfo(id)) end   -- prints the name, like "Searing Totem"
```

## `UnitStandState(unit)`

Returns the unit's standstate as an integer, matching the
`Enum.PlayerStandState` values:

| Value | Meaning |
|------:|---------|
| `0` | STANDING |
| `1` | SITTING |
| `2` | SITTING_CHAIR |
| `3` | SLEEPING |
| `4` | SITTING_LOW_CHAIR |
| `5` | SITTING_MEDIUM_CHAIR |
| `6` | SITTING_HIGH_CHAIR |
| `7` | DEAD |
| `8` | KNEELING |

Works for any visible unit (player, target, party*, raid*, mouseover,
etc.). Returns `0` (STANDING) as a safe default for unresolvable units
(empty `party*` slot, no current target, etc.).

```lua
UnitStandState("player")    -- 0 standing, 1 sitting, 5 chair-sit, …
UnitStandState("target")    -- works for any visible unit
UnitStandState("party1")    -- 0 if the slot is empty
```

`IsSitOrStanding()` gives only a boolean for the local player.
`UnitStandState` takes a unit token and gives the full enum.

## `UnitInRange(unit)`

Returns `(inRange, checkedRange)`. The function tells you if a member of
your group is within 40 yards of you.

The function checks only group units. A group unit is you, a party or
raid member, or the pet of one of these, while you are in a party or a
raid. For all other units, the result is `(false, false)`. This includes
your target, other players and creatures, and you and your pet when you
are not in a group.

The distance is measured from the unit that you move. Usually this is
you. While you control another unit (for example with Mind Control or
Eyes of the Beast), it is that unit.

```lua
local inRange, checked = UnitInRange("party1")
if checked and not inRange then
    -- the party member is more than 40 yards away: skip the heal
end
```

| Return | Meaning |
|--------|---------|
| `inRange` | `true` when the unit is in view and within the reach of a 40-yard heal. Otherwise `false`. |
| `checkedRange` | `true` for a group unit, also when the unit is not in view or is on a different map. `false` for all other units. |

A group member who is not in view gives `(false, true)`. In a group,
`UnitInRange("player")` gives `(true, true)`.

**Reach-aware.** The threshold is not a flat 40 yards on the raw
center-to-center distance — it's `40 + playerReach + targetReach`, the
same formula the game uses for spell range. Each unit's reach is its
combat reach (see [`UnitCombatReach`](#unitcombatreachunit)). A 40-yard heal lands on a target whose *center* is up to
`40 + reach` yards away, so a bare center-distance cap of 40 wrongly
reports out-of-range for a target the client can actually heal (on a
large target the reach gap is 2–3 yards). If the size of a unit is not
known yet, the reach term is 0 and the check degrades to a plain
40-yard cap. `UnitDistanceSquared` does not add the reach.

## `UnitDistanceSquared(unit)`

Returns `distance, checkedDistance`. `distance` is the **squared**
distance in yards from you to `unit`, as a whole number.

```lua
local distance, checked = UnitDistanceSquared("target")
if checked and distance <= 30 * 30 then
    -- the target is within 30 yards
end
```

| Return | Meaning |
|--------|---------|
| `distance` | The squared distance from you to the unit. `0` when the distance is not known. |
| `checkedDistance` | `true` for you and your group units, also when the distance is not known. For all other units, `true` when the unit is in view. |

The distance is measured from the center of one unit to the center of
the other. It uses only the x and y coordinates, so a difference in
height does not change it. The value is rounded to the nearest whole
number.

The distance is measured from the unit that you move. Usually this is
you. While you control another unit (for example with Mind Control or
Eyes of the Beast), it is that unit.

A group member who is not in view is measured at the last position that
the server sent for that member, in whole yards. If that member is on a
different map, the distance is not known.

> A group unit with no known distance gives `(0, true)`, and so does
> `UnitDistanceSquared("player")`. Thus a `0` distance does not tell you
> if the distance is known.

Spell range uses height and subtracts the combat reach of both units, so
this distance is not the one that spell range measures. See
[`UnitCombatReach`](#unitcombatreachunit).

## `UnitInBattleground([unit [, partyIndex]])`

Returns `position`: the raid slot of `unit` while you are on a
battleground or arena map. `position` is the `N` of the `raidN` token
for that unit, so `GetRaidRosterInfo(position)` gives that member.

```lua
local position = UnitInBattleground("player")
if position then
    local name, rank, subgroup = GetRaidRosterInfo(position)
end
```

| Argument | Meaning |
|----------|---------|
| `unit` | A unit token, or the name of you, a group member, or one of your pets. |
| `partyIndex` | `1` for your own group. This is the default. `2` is an instance group, which does not exist here, so the result is always `nil`. |

The result is `nil` in these conditions:

- You are not on a battleground or arena map.
- The unit is not in your raid. A party is not a raid, so all party members give `nil`.
- You do not give a unit.

## `UnitCombatReach(unit)`

Returns `reach`: the combat reach of the unit, in yards. Returns nothing
when the unit does not exist.

```lua
local reach = UnitCombatReach("target")
```

Spell range, melee range and interact range add the combat reach of
both units to the range. A player has a reach of 1.5 yards. Large
creatures, for example dragons and giants, have a much larger reach. The
reach is `0` until the server sends the size of the unit.

The distance that spell range measures is the 3D distance between the
two centers minus the reach of both units. Use
[`UnitPosition`](#unitpositionunit) for the 3D distance.
`UnitDistanceSquared` ignores height, so on a slope or below a ledge it
gives a shorter distance than spell range measures.

```lua
local px, py, pz = UnitPosition("player")
local tx, ty, tz = UnitPosition("target")
if px and tx then
    local dx, dy, dz = px - tx, py - ty, pz - tz
    local range = math.sqrt(dx * dx + dy * dy + dz * dz)
        - UnitCombatReach("player") - UnitCombatReach("target")
    -- the target is in range of a 30-yard spell when range <= 30
end
```

## `UnitPosition(unit)`

Returns `positionX, positionY, positionZ, mapID`: the world position of
the unit and the map that it is on. The function always returns four
values.

```lua
local x, y, z, mapID = UnitPosition("player")
```

| Return | Meaning |
|--------|---------|
| `positionX` | World X coordinate (the north axis). |
| `positionY` | World Y coordinate (the west axis). |
| `positionZ` | World Z coordinate (height). |
| `mapID` | The map (`Map.dbc` id, for example `0` Eastern Kingdoms, `1` Kalimdor). |

The function reads any unit in view: `"target"`, `"mouseover"`,
nameplate tokens, and group members. It does not limit the result to
your group.

A group member who is not in view gives the last position that the
server sent for that member, in whole yards. For such a member,
`positionZ` is `0`, and `mapID` is the map of the member's zone.

If the position is not known, all four values are `nil`.

The position is the center of the unit.
[`UnitDistanceSquared`](#unitdistancesquaredunit) uses the same
positions, with x and y only.

> **SuperWoW interaction.** SuperWoW also defines a global `UnitPosition`
> with a different return shape. If SuperWoW is loaded, the version that
> loads last wins — install order decides
> which shape is live. Without SuperWoW, this version is the
> one you get.

`C_PlayerInfo.UnitPosition(unit)` is the same function under
`C_PlayerInfo`. A mod that replaces the global
`UnitPosition` does not change it.

## `UnitFacing(unit)`

Returns the direction that `unit` faces, as an angle in radians (`0` …
`2*pi`). The angle is `0` at north and increases counter-clockwise. If
the unit does not exist, the function returns nothing. For `"player"`,
the value is the same as [`GetPlayerFacing`](Targeting.md#getplayerfacing).

```lua
local facing = UnitFacing("target")   -- e.g. 3.11
```

On a boat or a zeppelin, the angle is the direction in the world, not
the direction relative to the ship.

## `UnitInLineOfSight(unit)`

Returns `true` if the player has clear line of sight to `unit`, `false`
if world geometry (terrain or a building) blocks it, and `nil` when the
check can't apply — an absent / unresolvable token, or a non-unit
object. A ClassicAPI extension (not a stock WoW global).

```lua
if UnitInLineOfSight("target") then
    -- clear shot
end
```

The check uses one line from your unit to the other unit. Each end of
the line is at the height of that unit's collision box. The server uses
the same line for its line-of-sight check on spells. Works with or
without UnitXP_SP3.

Notes and limits:
- Terrain, buildings, doodads (trees, rocks, props) and game objects
  can block the line. The client tests only geometry that it has
  loaded.
- The server can block a line that the client sees as clear when its
  position for a unit is different from your client's (for example,
  while the unit moves).
- **Center/eye-line**, not a volume — a sliver of a unit peeking past a
  corner reads as blocked if the eye-line itself is occluded.
- Pairs beyond ~150 yards report `false` (a guard against a
  long-segment crash); such units are usually out of view anyway.
- `UnitInLineOfSight("player")` is `true` (you always see yourself).

## `UnitClassBase(unit)`

Returns `(classFile, classID)` — the locale-independent class
token plus the numeric classID. The token is one of
`"WARRIOR"`, `"PALADIN"`, `"HUNTER"`, `"ROGUE"`, `"PRIEST"`,
`"SHAMAN"`, `"MAGE"`, `"WARLOCK"`, `"DRUID"`. The classID is
1=Warrior, 2=Paladin, 3=Hunter, 4=Rogue, 5=Priest, 7=Shaman,
8=Mage, 9=Warlock, 11=Druid. IDs 6 and 10 are not used.

```lua
local token, id = UnitClassBase("player")    -- "WARRIOR", 1
local token = UnitClassBase("target")        -- works for any synced unit
local color = RAID_CLASS_COLORS[UnitClassBase("party1")]
```

Use the token for class checks. The first return of
`UnitClass(unit)` is localized (for example, `"Krieger"` on a
German client). It is good for display, but a check such as
`if class == "WARRIOR"` fails on other locales. The classID is a
ClassicAPI extension: the standard `UnitClassBase` returns only
the token.

`UnitClassBase` finds the unit and its class the same way as
`UnitClass`, so the two functions always agree:
- `"player"` gives a result before the player is in the world
  (for example, during addon load).
- Party and raid members that are out of range give a result if
  the client has their name data.
- Creatures give the same class as `UnitClass` gives for them.

Returns `(nil, nil)` when `UnitClass` returns `(nil, nil)`. For
example, `"target"` with no target, or an empty `partyN` / `raidN`
slot.

Throws a Lua error if `unit` is missing or is not a string, the
same as `UnitClass`.

## `UnitRaceBase(unit)`

Returns `(raceFile, raceID)` — the locale-independent race token
plus the numeric raceID. The token is one of `"Human"`, `"Orc"`,
`"Dwarf"`, `"NightElf"`, `"Scourge"`, `"Tauren"`, `"Gnome"`,
`"Troll"`; the raceID is `1..8` for those values respectively.

```lua
local token, id = UnitRaceBase("player")    -- "Human", 1
local token = UnitRaceBase("target")        -- works for any synced unit
```

Use the token for race checks. The first return of
`UnitRace(unit)` is localized (for example, `"Mensch"` on a German
client).

`UnitRaceBase` finds the unit and its race the same way as
`UnitRace`, so the two functions always agree. The notes for
[`UnitClassBase`](#unitclassbaseunit) about `"player"`,
out-of-range group members and creatures also apply here.

Returns `(nil, nil)` when `UnitRace` returns `(nil, nil)`. Throws a
Lua error if `unit` is missing or is not a string.

## `ClosestUnitPosition(creatureID)`

Returns `xPos, yPos, distance` — the world position of the nearest
creature with the given NPC (creature-template) ID, and its distance from
the player in yards. Returns nothing (nil) when no matching creature is in
range.

```lua
local x, y, dist = ClosestUnitPosition(3098)   -- nearest Kobold Vermin
if x then
    -- x, y = world coords; dist = yards from the player
end
```

- `creatureID` (number) — the NPC ID (the value
  [`C_CreatureInfo.GetCreatureID(guid)`](Creature.md#c_creatureinfogetcreatureidguid)
  returns, and the entry packed into a creature's GUID).

The function searches the creatures that the client can see. It returns
the position and the center-to-center distance of the closest match.

> **Behavior note.** A `ClosestUnitPosition` that reads a static
> client-side spawn database only works for starting-zone mobs. There is
> no such database here, so this returns the nearest
> **currently-visible** creature of that entry (anywhere, not just
> starting zones). It can't point at un-synced spawns elsewhere in the
> zone the way a static spawn database can — but for "where's the nearest
> `<mob>` I can see" it's more general.

## `UnitHealthMissing(unit)`

The health deficit — `UnitHealthMax(unit) - UnitHealth(unit)` — in one call.
A convenience for healing addons (overheal math, "missing health" bars) that
would otherwise call both functions and subtract in Lua every frame.

```lua
local missing = UnitHealthMissing("player")   -- 0 at full health
```

Returns `0` at full health and for a valid-but-absent unit (e.g. `"target"`
with nothing targeted), matching `UnitHealth`'s 0-for-missing convention;
clamped so a transient `current > max` never returns negative.

Tracks `UnitHealth` / `UnitHealthMax` exactly, including
the percentage form for non-grouped units (where `UnitHealthMax` is
`100`): a target at `85/100` reports `15`.

## `UnitPower(unit [, powerType [, unmodified]])` / `UnitPowerMax(unit [, powerType [, unmodified]])`

Return the current and the maximum power of one type. `UnitMana(unit)` and
`UnitManaMax(unit)` return only the unit's own power (mana for casters, energy
for rogues, rage for warriors). These functions take the power type as an
argument.

```lua
local mana    = UnitPower("player", Enum.PowerType.Mana)
local energy  = UnitPower("player", Enum.PowerType.Energy)
local primary = UnitPower("player")    -- the unit's own power
local points  = UnitPower("player", Enum.PowerType.ComboPoints)
local maxMana = UnitPowerMax("target", Enum.PowerType.Mana)
```

`powerType` is a value of [`Enum.PowerType`](Globals.md#enumpowertype). If you omit it
or give `nil`, the functions use the unit's own power (the type that
`UnitPowerType` returns). Any other value must be an integer from `0` to
`29`, or the call raises a usage error. `-1` also raises the error.

Behavior notes:

- `UnitPower` returns `0` for a power that is not the unit's own power,
  unless the unit is the player or your pet. `UnitPowerMax` returns the
  maximum for every unit.
- **Combo points** (`4`): the player's combo points, from `0` to `5`, for
  rogues and druids. The value does not check your target. The server sets
  the points to `0` when you target a different unit. To get the points on
  your target, use `GetComboPoints("player", "target")`.
  `UnitPowerMax("player", 4)` returns `5` for rogues and druids. For other
  classes and other units, both functions return `0`.
- **Happiness** (`27`): pet happiness.
- A group member that the client cannot see returns the value of its own
  power, from the group data. Other power types return `0`.
- The functions return `0` for a token that names no unit.

The functions divide some powers by a display divisor, as `UnitMana` does:

| type | divisor |
|---|---|
| `1` RAGE | **10** (internal `0..1000`, shown as `0..100`) |
| `27` HAPPINESS | 1000 |
| all others | 1 |

So a warrior's `UnitPower("player", 1)` is `0..100`, not `0..1000`. Give a
true `unmodified` (third argument) to get the internal value:
`UnitPower("player", 1, true)` returns rage as `0..1000`.

[`UNIT_POWER_UPDATE` and `UNIT_MAXPOWER`](Events.md#unit_power_update--unit_power_frequent--unit_maxpower-events)
fire when these values change.

## `UnitPowerMissing(unit [, powerType [, unmodified]])`

Returns `UnitPowerMax(...) - UnitPower(...)` for the type, in one call. It
takes the same arguments as `UnitPower`.

```lua
local energyNeeded = UnitPowerMissing("player", Enum.PowerType.Energy)
local rageMissing  = UnitPowerMissing("player")   -- the unit's own power
```

The result is the difference of the two shown values, so it is the same as
`UnitPowerMax(...) - UnitPower(...)`. The result is not limited to `0` or
more: where `UnitPower` returns `0` and `UnitPowerMax` does not, the result
is the maximum.

## `UnitPartialPower(unit [, powerType [, unmodified]])`

Returns the part of a power point that a unit has built up between whole
points. It takes the same arguments as `UnitPower`. The server sends only
whole points in this client, so the result is always `0`.

## `UnitHasPowerType(unit, powerType)`

Returns `true` if the unit has a power of that type. `powerType` is required.

- The player has the powers of its class: a power with a maximum above `0`,
  and combo points for rogues and druids.
- Your pet has its own power and happiness.
- Another unit has only its own power.
- A group member that the client cannot see has only its own power, from the
  group data.

```lua
UnitHasPowerType("player", Enum.PowerType.ComboPoints)  -- true for a rogue
```

## `UnitPowerDisplayMod(powerType)`

Returns the number that the `UnitPower` functions divide a power by: `10` for
rage, `1000` for happiness, and `1` for all other types.

## `UnitPowerType(unit)`

Returns the unit's own power type and its token: `(powerType, powerToken)`.
Code that reads only the first value works as before.

```lua
local pt, token = UnitPowerType("player")
-- (0, "MANA") for a paladin, (1, "RAGE") for a warrior
```

| value | token |
|---|---|
| `0` | `"MANA"` |
| `1` | `"RAGE"` |
| `2` | `"FOCUS"` |
| `3` | `"ENERGY"` |
| `27` | `"HAPPINESS"` |

Unit resolution is the same as in the stock `UnitPowerType`, with its pet and
totem fallbacks.

## `GetComboPoints(unit, target)`

Returns the combo points that `unit` has on `target`.

```lua
local points = GetComboPoints("player", "target")
local onPlate = GetComboPoints("player", "nameplate3")
```

- With a `target`, `unit` must be a string, or the call raises
  `Usage: GetComboPoints("unit"[, "target"]`.
- Only `"player"` (or another token for the player) has combo points, and
  only for rogues and druids. Other units return `0`.
- The result is `0` unless `target` names the unit that has the points.

Without a `target` argument, `GetComboPoints` ignores `unit` and returns the
points on your current target, so `GetComboPoints()` and
`GetComboPoints("target")` work as before.

## `UnitSpellHaste(unit)`

A spell-haste getter — there is no stock haste API.
Returns the spell haste **percentage**: `0` for an unhasted unit, positive
when casting is sped up, negative when slowed (Curse of Tongues).

```lua
local haste = UnitSpellHaste("player")   -- 0 for most casters
```

The value comes from the unit's cast-time multiplier
(`castTime *= modCastSpeed`), converted to a percentage:
`haste% = (1 / modCastSpeed - 1) * 100`. So `modCastSpeed` `1.0` → `0`,
`0.5` (half cast time) → `100`, `>1.0` → negative.

This is the Blizzard-shaped surface over the field nampower exposes raw as
`GetUnitField(unit, "modCastSpeed")`, so addons can drop that dependency.
Consumers that need the raw multiplier back can recover it as
`1 / (1 + UnitSpellHaste(unit) / 100)`. Returns `0` for invalid units.
[`UNIT_SPELL_HASTE`](Events.md#unit_spell_haste-event) fires when the value changes.

## `UnitSpellTargetName(unit)` / `UnitSpellTargetClass(unit)` / `UnitShouldDisplaySpellTargetName(unit)` / `PlayerIsSpellTarget(unit)`

These four functions tell you about the unit that `unit` casts or channels
a spell **at**. A cast bar uses them to show the name of that target.

```
targetName = UnitSpellTargetName(unit)
classFilename = UnitSpellTargetClass(unit)
result = UnitShouldDisplaySpellTargetName(unit)
result = PlayerIsSpellTarget(unit)
```

```lua
UnitSpellTargetName("target")    -- "Playername" while the mob casts at you
UnitSpellTargetClass("target")   -- "MAGE" for that player
PlayerIsSpellTarget("target")    -- true while the mob casts at you
UnitShouldDisplaySpellTargetName("player")   -- true while you cast at a unit
```

- `UnitShouldDisplaySpellTargetName` returns true when `unit` casts or
  channels a spell at a unit, and the caster or the target is controlled by
  a player. Players, their pets, and mind-controlled units are controlled by
  a player.
- `UnitSpellTargetName` returns the name of that target.
- `UnitSpellTargetClass` returns the class filename of that target, for
  example `"WARRIOR"`. Creatures have a class too.
- `PlayerIsSpellTarget` returns true when that target is you.

When `UnitShouldDisplaySpellTargetName` returns false, the other functions
return `nil`, `nil`, and `false`. This occurs when:

- `unit` does not cast or channel a spell.
- The spell has no unit target. This covers a self-cast, a ground-target
  spell (Blizzard, Rain of Fire), and an item or lock cast.
- A creature casts at another creature, and no player controls one of them.
  A cast bar does not show these targets.

`UnitSpellTargetName` also returns `nil` when the target's name is unknown
(an off-screen stranger). `UnitSpellTargetClass` also returns `nil` when the
class is unknown.

ClassicAPI knows the target for the player and for any remote unit whose
cast you saw from its start. So the same limit as
[`C_Spell.UnitCastingInfo`](Spell.md#c_spellunitcastinginfounit--c_spellcastinginfo)
applies: a remote unit's target is known only while you saw its cast. The
name lookup is the same as for [`UnitNameFromGUID`](NameCache.md#unitnamefromguidguid):
visible players and creatures, then the friends list, then the saved name
cache.

The player's target arrives when the server confirms the cast, about one round-trip
after the cast starts. So for your own cast, these functions can return no
target for the first part of the cast. Then they return the target.

## `UnitHasIncomingResurrection(unit)`

```
hasIncomingResurrection = UnitHasIncomingResurrection(unit)
```

Returns true while somebody casts a resurrection spell at `unit`. Otherwise
it returns false. If `unit` is a released player, the function also includes
casts at the corpse of that player.

```lua
if UnitHasIncomingResurrection("party1") then
    print(UnitName("party1"), "has an incoming resurrection")
end
```

The value changes to true when the cast starts. It changes to false when the
cast stops, for any reason. This includes a completed cast that the target did
not accept yet.

You see a cast only when its caster is near you. If the caster goes out of
range during the cast, the value changes to false.

[`INCOMING_RESURRECT_CHANGED`](Events.md#incoming_resurrect_changed-event) fires at
each change.

## `CanBeRaidTarget(unit)`

Returns true if you can put a raid target icon on the unit. Otherwise it
returns false.

These units are eligible:

- you
- a member of your party or raid, and the pet of a member
- an NPC
- a player of your faction

If you or the other player is charmed, that player is not eligible. A
unit that does not exist returns false.

```lua
if CanBeRaidTarget("target") then
    SetRaidTarget("target", 8)
end
```

## `SetRaidTarget(unit, index)`

Puts the raid target icon `index` (1 to 8) on the unit. Any other `index`
removes the unit's icon. Returns nothing.

In a party or raid, the server keeps the icons, and all members see them.
Only the leader and assistants can change them.

Out of a group, the icon is only on your client. Other players do not see
it. Your icons are removed when you join a group. When you leave a group,
the group's icons are removed. `RAID_TARGET_UPDATE` fires for each change
in both cases.

A unit that `CanBeRaidTarget` rejects shows the error "You cannot raid
target enemy players", and nothing changes.
