# Totem

## `GetTotemInfo(slot)`

Returns `haveTotem, totemName, startTime, duration, icon, modRate,
spellID` for one of the four shaman totem slots (`1` Fire, `2` Earth, `3` Water, `4` Air).

```lua
local have, name, start, duration, icon = GetTotemInfo(1)   -- Fire slot
if start > 0 then                                          -- a totem is active
    local remaining = duration - (GetTime() - start)
end
```

When a totem is active in the slot:

| Return | Meaning |
|--------|---------|
| `haveTotem` | `true`. |
| `totemName` | The localized name of the totem creature. This is `nil` until the client sees the creature. [`PLAYER_TOTEM_UPDATE`](Events.md#player_totem_update-event) fires when the name arrives. |
| `startTime` | The `GetTime()` value when you dropped the totem, in whole seconds. |
| `duration` | The full duration of the totem, in whole seconds. |
| `icon` | The icon texture path of the summon spell. |
| `modRate` | Always `1`. Totems have no haste. |
| `spellID` | The ID of the summon spell. |

When no totem is active in the slot:

| Return | Meaning |
|--------|---------|
| `haveTotem` | `true` if you carry the totem tool of the slot (`Fire Totem` 5176, `Earth Totem` 5175, `Water Totem` 5177, `Air Totem` 5178). |
| `totemName` | `""` |
| `startTime` | `0` |
| `duration` | `0` |
| `icon` | `""` |
| `modRate` | `1` |
| `spellID` | `0` |

To find out if a totem is active, test `startTime > 0`. Do not use
`haveTotem` for this test, because it is also `true` when you only
carry the tool.

`startTime` and `duration` are whole seconds. Thus, `startTime + duration`
can be up to one second different from the real end time. For an exact
countdown, use [`GetTotemTimeLeft`](#gettotemtimeleftslot).

A slot that is not a number causes the error `Usage: GetTotemInfo(slot)`.
A number that is not 1 to 4 causes the error
`Totem slot must be in range of 1 to 4`.

All totems are found from their spell data, so custom totems also work.
The slot becomes empty when the totem creature goes away (it dies,
expires, is recalled, or moves out of view). The slot also becomes empty
when you leave the world, but not on a UI reload. Slot changes fire
[`PLAYER_TOTEM_UPDATE`](Events.md#player_totem_update-event).

To get the GUID, the health, or other unit data of the totem, use its unit
token. See [Unit tokens (`totemN`)](NamePlate.md#unit-tokens-totemn).

## `GetTotemTimeLeft(slot)`

Returns the time, in whole seconds, until the totem in the slot expires.
Returns `0` when the slot has no active totem. Slots: `1` Fire,
`2` Earth, `3` Water, `4` Air.

```lua
local remaining = GetTotemTimeLeft(1)   -- Fire slot, e.g. 12
```

The value counts down from the full duration of the totem. It is `0`
after the duration ends, until the totem goes away. The slot errors are
the same as for [`GetTotemInfo`](#gettoteminfoslot).

## `GetTotemDuration(slot)`

Returns a [duration object](DurationUtil.md#c_durationutilcreateduration) for the active
totem in the slot. Its time span starts when the totem appears and lasts
the full duration of the totem. When the slot has no active totem, it
returns nothing. Each call returns a new duration object.

```lua
local duration = GetTotemDuration(1)
if duration then
    print(duration:GetTotalDuration())  -- e.g. 60
    bar:SetTimerDuration(duration, Enum.StatusBarInterpolation.Immediate,
        Enum.StatusBarTimerDirection.RemainingTime)
end
```

- The times are exact. `GetTotemInfo` gives the start time and the
  duration in whole seconds.
- A slot that is not a number is an error. A slot that is out of range
  returns nothing.

## `TargetTotem(slot)`

Targets your totem in the slot (`1` Fire, `2` Earth, `3` Water, `4`
Air).

```lua
TargetTotem(2)   -- target your Earth totem
```

If the slot has no active totem, the function does nothing. It also does
nothing until the client sees the totem creature. The slot errors are
the same as for [`GetTotemInfo`](#gettoteminfoslot).
