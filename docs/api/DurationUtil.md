# DurationUtil

## `C_DurationUtil.CreateDuration()`

Returns a new duration object. A duration object holds a time span: a start
time and a total duration. All times are `GetTime()` seconds, kept in whole
milliseconds. A new duration object holds a zero time span that starts at 0.

```lua
local duration = C_DurationUtil.CreateDuration()
duration:SetTimeFromStart(GetTime(), 2.5)
print(duration:GetRemainingDuration())  -- 2.5
```

These methods set the time span:

| Method | Time span |
|---|---|
| `SetTimeFromStart(startTime, duration [, modRate])` | Starts at `startTime` and lasts `duration` seconds. |
| `SetTimeFromEnd(endTime, duration [, modRate])` | Ends at `endTime` and lasts `duration` seconds. |
| `SetTimeSpan(startTime, endTime)` | Starts at `startTime` and ends at `endTime`. If `endTime` is before `startTime`, the time span is zero and starts at `startTime`. |
| `Reset()` / `SetToDefaults()` | Zero, and starts at 0. |
| `Assign(other)` | The same as the time span of the duration object `other`. |

These methods read the time span. Each one takes an optional `modifier`
argument (see below):

| Method | Returns |
|---|---|
| `GetStartTime()` | The start time. |
| `GetEndTime()` | The end time. |
| `GetTotalDuration()` | The total duration, in seconds. |
| `GetElapsedDuration()` | The seconds from the start time to now, from 0 to the total duration. Before the start time, it is 0. |
| `GetRemainingDuration()` | The total duration minus the elapsed duration. Before the start time, it is the total duration. |
| `GetElapsedPercent()` / `GetRemainingPercent()` | The elapsed or remaining duration as a part of the total duration, from 0 to 1. A zero time span gives 1 elapsed and 0 remaining. |
| `HasStarted()` | `true` when now is at or after the start time. |
| `HasExpired()` | `true` when now is at or after the end time. |
| `IsActive()` | `true` from the start time until the end time. |

These methods take no arguments:

| Method | Returns |
|---|---|
| `IsZero()` | `true` when the total duration is 0. |
| `GetModRate()` | The mod rate of the time span. The default is 1. |
| `Copy()` | A new duration object with the same time span. A change to one of the two objects does not change the other. |
| `GetClockTime()` | The current time, as `GetTime()` gives it. |
| `GetClock()` | Always `nil`. |
| `HasSecretValues()` | Always `false`. |

- A new or reset duration object has started and has expired.
- `modRate` changes only the results for
  `Enum.DurationTimeModifier.BaseTime`. A mod rate of 0 works as 1.
- `modifier` is a value of `Enum.DurationTimeModifier`. `RealTime` (0) is
  the default. With `BaseTime` (1), the total duration is the duration
  divided by the mod rate. A time span from `SetTimeFromStart` keeps its
  start time, and a time span from `SetTimeFromEnd` keeps its end time. For
  example, 1 second into a 4-second time span from `SetTimeFromStart` with a
  mod rate of 2, the remaining duration is 1 second of a 2-second total.
  `SetTimeSpan` has no mod rate.
- Use a start time and a duration that are not negative. A negative value is
  not an error, but it gives a very large time span.
- Two Lua objects for the same time span are equal (`==`).
- A function that returns a duration object returns a new Lua object on each
  call. Two of these Lua objects can hold the same time span. For example,
  `statusBar:GetTimerDuration` returns a new Lua object for the time span
  that you gave to `statusBar:SetTimerDuration`. A change made through one
  of them shows in the other.
- A missing or wrong argument is an error.
- `FormatElapsedDuration(formatter [, modifier])`,
  `FormatRemainingDuration(formatter [, modifier])` and
  `FormatTotalDuration(formatter [, modifier])` return the text that a
  [`NumericRuleFormatter`](Localization.md#c_stringutilcreatenumericruleformatter) makes
  from the duration.
- The `Evaluate…` methods and `SetClock` are not available.

## `C_DurationUtil.CreateDurationTextBinding()`

Returns a new text binding. A text binding writes text into a font string
on each frame, from the time span of a
[duration object](#c_durationutilcreateduration). Use it for a countdown
text. Your code does not call `SetText` on each frame.

```lua
local formatter = C_StringUtil.CreateNumericRuleFormatter()
formatter:AddBreakpoint({ threshold = 0, format = "%.1f" })

local binding = C_DurationUtil.CreateDurationTextBinding()
binding:SetFontString(castBar.timeText)
binding:SetDuration(UnitCastingDuration("player"))
binding:SetFormatter(formatter)
binding:SetEnabled(true)
```

A new text binding is disabled. It writes text only when it has a font
string, a duration object and a format. Each `Set...` method writes the text
at once, also when the binding is disabled. When the binding is enabled, it
also writes the text on each frame. These methods configure it:

| Method | Result |
|---|---|
| `SetFontString(fontString)` / `GetFontString()` | The font string that gets the text. |
| `SetDuration(duration)` / `GetDuration()` | The duration object. The binding keeps the object, not a copy. |
| `SetFormatter(formatter)` | The text is the text of `formatter` for the remaining seconds. |
| `SetTextFormat(formatString, components)` | The text is `formatString`, with each `{}` replaced by the text of one component, in order. The number of `{}` must be the same as the number of components. If it is not, the call is an error and the binding keeps its old format. |
| `SetExpiredText([text])` / `GetExpiredText()` | The text after the end time. `nil` removes it. |
| `SetZeroDurationText([text])` / `GetZeroDurationText()` | The text for a zero time span, or when the binding has no duration object. `nil` removes it. |
| `SetUpdateInterval(seconds)` / `GetUpdateInterval()` | The time between two updates, counted in frame time. 0, the default, updates on each frame. A negative value is 0. |
| `SetTimeModifier(modifier)` / `GetTimeModifier()` | The `Enum.DurationTimeModifier` that the binding reads the time span with. The default is `RealTime`. |
| `SetEnabled(enabled)`, `Enable()`, `Disable()` / `IsEnabled()` | Starts or stops the updates. |

Each component of `SetTextFormat` is a table
`{ property = property, formatter = formatter }`. `property` is a value of
`Enum.DurationTextBindingProperty`: `RemainingDuration` (0),
`RemainingPercent` (1), `ElapsedDuration` (2), `ElapsedPercent` (3),
`TotalDuration` (4), `StartTime` (5) or `EndTime` (6). `formatter` is a
`NumericRuleFormatter`. The durations and times are in seconds.
`RemainingPercent` and `ElapsedPercent` go from 0 to 100.

```lua
binding:SetTextFormat("{} / {}", {
    { property = Enum.DurationTextBindingProperty.RemainingDuration, formatter = formatter },
    { property = Enum.DurationTextBindingProperty.TotalDuration, formatter = formatter },
})
```

Other methods:

| Method | Result |
|---|---|
| `GetFormattedText()` | The text that the binding writes now. |
| `UpdateFontString()` | Writes the text now. |
| `CanFormatText()` | `true` when the binding has a duration object and a format that is not empty. |
| `CanUpdateFontString()` | `true` when `CanFormatText()` is `true` and the binding has a font string. |
| `Copy()` | A new binding with the same configuration. The copy is disabled. |
| `Assign(other)` | Copies the configuration of the binding `other`. The enabled state does not change. |
| `SetToDefaults()` | Removes the configuration and disables the binding. |
| `HasSecretValues()` | Always `false`. |

- Keep a reference to an enabled binding. When Lua collects a binding that
  your code has no reference to, the binding stops.
- When you enable a binding, it writes the text immediately.
- The binding writes the text only when the text changes.
- A zero time span, or no duration object, shows the zero duration text. If
  the binding has no zero duration text, it shows no text.
- After the end time, the binding shows the expired text. If the binding has
  no expired text, it shows no text. The binding stays enabled.
- When the font string goes away with its frame, the binding has no font
  string. It then writes nothing.
- The color curve methods are not available.
