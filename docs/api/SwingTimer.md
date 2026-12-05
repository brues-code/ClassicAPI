# SwingTimer

`C_SwingTimer` reports whether your current target is in range for a
melee or ranged auto-attack. See
[`PLAYER_SWING`](Events.md#player_swing-event) for the matching attack-timer
event, and [`Enum.PlayerSwingType`](Globals.md#enumplayerswingtype) for the
weapon values both use.

## `C_SwingTimer.EnableRangeCheck(swingType, enable)`

Turns [`PLAYER_SWING_RANGE_UPDATE`](Events.md#player_swing_range_update-event)
on or off for one swing type.

```lua
C_SwingTimer.EnableRangeCheck(Enum.PlayerSwingType.MainHand, true)
```

After you enable a swing type, call
[`C_SwingTimer.IsTargetWithinSwingRange`](#c_swingtimeristargetwithinswingrangeswingtype)
once to read the current range. The event fires only on a later change.

## `C_SwingTimer.IsTargetWithinSwingRange(swingType)`

Returns whether your current target is in range for a swing type
(an [`Enum.PlayerSwingType`](Globals.md#enumplayerswingtype) value).

```lua
local inRange = C_SwingTimer.IsTargetWithinSwingRange(Enum.PlayerSwingType.MainHand)
```

Returns `nil` when no range answer is possible. Reasons include no
current target, an unattackable target, or no weapon equipped for that
swing type. A `nil` value must not be read as out of range.
Auto-attacks apply only to the current target, so no other unit can be
queried.
