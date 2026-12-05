# LossOfControl

`C_LossOfControl` gives the loss-of-control effects on the **local player**.
There are two kinds of effect:

- **Control effects** come from the player's debuffs. Each effect of a debuff
  that stuns, fears, confuses, charms, possesses, roots, silences, pacifies or
  disarms is one entry. Thus a debuff with two such effects gives two entries.
- **School lockouts** come from the lockout that the server sends after a
  Counterspell, Kick or other interrupt. Each locked school is one entry.

The list is in this order:

1. The full-screen effects (`displayType` 2), by `priority`, highest first.
   Effects with the same priority are sorted by end time, the latest first.
2. All other effects, in the order that they landed.

A control effect stays in the list until its debuff goes, also after its timer
has run out. A school lockout leaves the list when its timer runs out.

## `C_LossOfControl.GetActiveLossOfControlDataCount()` / `C_LossOfControl.GetActiveLossOfControlDataCountByUnit(unitToken)`

Return the number of loss-of-control effects on the player, `0` when there
are none. `GetActiveLossOfControlDataCountByUnit` gives the count when
`unitToken` is the player, and `0` for any other unit.

## `C_LossOfControl.GetActiveLossOfControlData(index)` / `C_LossOfControl.GetActiveLossOfControlDataByUnit(unitToken, index)`

Return a `LossOfControlData` table for the effect at position `index`
(1-based), or `nil` when no effect has that position.
`GetActiveLossOfControlDataByUnit` gives `nil` for any unit but the player. A
missing or negative `index` raises a usage error.

```lua
for i = 1, C_LossOfControl.GetActiveLossOfControlDataCount() do
    local d = C_LossOfControl.GetActiveLossOfControlData(i)
    print(d.locType, d.displayText, d.timeRemaining)
end
```

| Field | Type | Notes |
|---|---|---|
| `locType` | string | `"POSSESS"`, `"CONFUSE"`, `"CHARM"`, `"FEAR"`, `"STUN"`, `"PACIFY"`, `"ROOT"`, `"SILENCE"`, `"PACIFYSILENCE"`, `"DISARM"` or `"SCHOOL_INTERRUPT"`. |
| `spellID` | number | The spell of the debuff. `0` for `SCHOOL_INTERRUPT`, because the server does not send the interrupting spell. |
| `displayText` | string | The global string `LOSS_OF_CONTROL_DISPLAY_<mechanic>` for the mechanic of the effect, for example `"Polymorphed"` or `"Sapped"`. Without a mechanic, it is `LOSS_OF_CONTROL_DISPLAY_<locType>`, for example `"Stunned"`. When that global string is missing, it is the name of the global string. |
| `iconTexture` | string | The icon path of the spell. `""` for `SCHOOL_INTERRUPT`. |
| `startTime` | number? | In `GetTime()` seconds. `nil` when the effect has no timer. |
| `timeRemaining` | number? | In seconds. `0` after the timer has run out. `nil` when the effect has no timer. |
| `duration` | number? | In seconds. `nil` when the effect has no timer. |
| `lockoutSchool` | number | The mask of the locked school for `SCHOOL_INTERRUPT`, for `C_Spell.GetSchoolString`. `0` for a control effect. |
| `priority` | number | See the table below. |
| `displayType` | number | `0` not shown, `1` alert, `2` full screen. See the table below. |
| `auraInstanceID` | number? | The instance ID of the debuff (see [`AuraData`](UnitAuras.md#auradata-table-shape)). `nil` for `SCHOOL_INTERRUPT`. |

| `locType` | `priority` | `displayType` |
|---|---|---|
| `POSSESS`, `CONFUSE`, `CHARM`, `FEAR`, `STUN` | 5 | 2 |
| `PACIFYSILENCE` | 4 | 1 |
| `PACIFY`, `SILENCE`, `DISARM` | 3 | 1 |
| `SCHOOL_INTERRUPT` | 2 | 1 |
| `ROOT` | 1 | 0 |

Notes:

- **`SCHOOL_INTERRUPT`**: the server locks every spell of the interrupted
  school for the same duration, so the school and the duration are exact.
- **Control-effect timing** comes from the server's timer for your debuff, the
  same timer that `GetPlayerBuffTimeLeft` uses. It includes diminishing returns
  and the talents of the caster.
- **`displayText` strings**: ClassicAPI gives the `LOSS_OF_CONTROL_DISPLAY_*`
  global strings in all supported locales, together with
  `LOSS_OF_CONTROL_DISPLAY_INTERRUPT_SCHOOL` (`"%s Locked"`).

## `C_LossOfControl.GetActiveLossOfControlDuration(unitToken, index)`

Returns the timer of the effect at position `index` as a duration object (see
[`C_DurationUtil.CreateDuration`](DurationUtil.md#c_durationutilcreateduration)), or `nil` when no effect has that
position. The object is zero for an effect with no timer. It is `nil` for any
unit but the player.

## `Constants.LossOfControlConsts`

| Field | Value |
|---|---|
| `LOSS_OF_CONTROL_ACTIVE_INDEX` | 1 |

## `C_LossOfControl.GetSchoolLockout([filterMask])`

**ClassicAPI extension.** Returns `lockedMask, secondsRemaining` for the school
lockouts: the `SCHOOL_INTERRUPT` part of the list above, without building the
list.

```lua
local mask, remaining = C_LossOfControl.GetSchoolLockout()
if mask ~= 0 then
    print(C_Spell.GetSchoolString(mask), "locked for", remaining)
end

-- One school's own remaining time. Masks are 1 << schoolIndex:
-- physical 1, holy 2, fire 4, nature 8, frost 16, shadow 32, arcane 64.
local locked, fireRemaining = C_LossOfControl.GetSchoolLockout(4)
if locked ~= 0 and fireRemaining < 0.5 then
    -- fire clears within half a second
end
```

| Return | Type | Notes |
|---|---|---|
| `lockedMask` | number | All locked schools together, as `1 << schoolIndex`. This is the same form as `lockoutSchool`. `0` when no school is locked. |
| `secondsRemaining` | number? | The time until all schools in `lockedMask` are clear, that is, until the last lockout ends. `nil` when `lockedMask` is `0`. |

`filterMask` limits the result to those schools. Thus the remaining time of one
school is `GetSchoolLockout(1 << schoolIndex)`. Omitted or `0` means all
schools.

Two schools can be locked at the same time: each interrupt locks one school.
For example, a Kick on a fire spell and then on a frost spell locks both. For
this reason the function returns a mask.

The function makes no table and does not read the debuffs, so you can call it
each frame, for example from a macro conditional.

For the effect that blocks one spell, as a cooldown, see
[`C_Spell.GetSpellLossOfControlCooldown`](Spell.md#c_spellgetspelllossofcontrolcooldownspellidentifier)
and the related functions.
