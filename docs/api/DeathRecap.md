# DeathRecap

When you or a member of your party or raid dies, the client keeps a death
recap: the last hits that the unit took before the death. The recap comes from
the [combat log](CombatLog.md) that the client keeps. Thus it holds only the
hits that the log still has, and the `combatLogRetentionTime` cvar limits that
time. A member who dies out of your view has no recap. Pets have no recap.

A recap holds up to 10 hits, newest first. The hit that killed the unit comes
first. A hit counts when it did damage past any overkill, and every
`SPELL_INSTAKILL` counts. The hits start after the previous death of the unit.
A death with no such hit has no recap.

Each of these deaths gets the next recap ID, also a death with no recap. The
client keeps the last 60 recaps. The IDs and the recaps are cleared when you
log out.

The `UNIT_DIED` combat log event of the death gives the recap ID as `recapID`.
The `Deaths` mode of the [damage meter](DamageMeter.md) gives it as
`deathRecapID`.

## Death recap window

There is no recap window by default. An addon that has one defines the global
function `OpenDeathRecapUI(recapID)`. A click on a death link calls this
function, and so does a click on a death with a recap in the damage meter. When
no addon defines it, a click on a death link does nothing, and the damage meter
shows the hits in its own window.

## `C_DeathRecap.GetRecapEvents([recapID])`

Returns an array of the hits in the recap, newest first. Without `recapID`,
the function uses the last recap of your own deaths. Returns nothing when no
recap has the ID.

Each hit is a table of the combat log event. Its keys are the names of the
event's values: `timestamp`, `event`, `hideCaster`, `sourceGUID`,
`sourceName`, `sourceFlags`, `sourceRaidFlags`, `destGUID`, `destName`,
`destFlags`, `destRaidFlags`, and `spellId`, `spellName`, `spellSchool` when
the event has a spell. The damage values are `amount`, `overkill`, `school`,
`critical`, `glancing`, `crushing`, `isOffHand`, and `resisted`, `blocked`,
`absorbed` when they are not `0`. An `ENVIRONMENTAL_DAMAGE` hit also has
`environmentalType`.

`currentHP` is the health of the unit just before the hit. `0` means that the
client did not know it.

```lua
local maxHealth = C_DeathRecap.GetRecapMaxHealth()
for _, hit in ipairs(C_DeathRecap.GetRecapEvents() or {}) do
    print(hit.spellName or hit.event, hit.amount, floor(hit.currentHP / maxHealth * 100) .. "%")
end
```

## `C_DeathRecap.GetRecapLink([recapID])`

Returns a chat link to the recap: `DEATH_RECAP_LINK` with the ID, for
example `[You died.]`. The text is the same for the death of a group member.
Without `recapID`, the function uses the last recap of your own deaths. When no
recap has the ID, it returns the plain text `DEATH_RECAP_TEXT`.

## `C_DeathRecap.GetRecapMaxHealth([recapID])`

Returns the maximum health of the unit when it died. Without `recapID`, the
function uses the last recap of your own deaths. Returns `0` when no recap has
the ID.

## `C_DeathRecap.HasRecapEvents([recapID])`

Returns `true` when a recap with the ID exists. Without `recapID`, the
function returns `true` when a recap of one of your own deaths exists.
