# Profiling

These functions measure how much Lua memory and CPU time each addon uses.
Addon managers and performance tools read them.

## `UpdateAddOnMemoryUsage()` / `GetAddOnMemoryUsage(index or "name")`

`GetAddOnMemoryUsage` returns the Lua memory that an addon uses, in
kilobytes. The value comes from the last call to `UpdateAddOnMemoryUsage`.
Call `UpdateAddOnMemoryUsage` first. Each call counts all memory again, so
do not call it every frame.

```lua
UpdateAddOnMemoryUsage()
print(GetAddOnMemoryUsage("MyAddon"))   -- 854.04
print(GetAddOnMemoryUsage(3))           -- the third addon in the list
```

- The memory of an addon is all Lua memory that the addon's code makes. This
  includes the memory that its file load, its SavedVariables, and its
  scripts make.
- The objects that an XML template makes belong to the addon that defines
  the template. This is true when a different addon uses the template.
- Blizzard addons, unknown names, and addons that have not loaded return `0`.
- An index that is not in the range `1..GetNumAddOns()` raises an error.

## `scriptProfile`

A setting that turns CPU profiling on (`1`) or off (`0`, the default). The
CPU functions in this section return `0` while profiling is off. The game
reads the setting when the UI loads, so a change starts after `/reload`.

```
/console scriptProfile 1
/reload
```

Profiling makes each Lua function call slower. Turn it on only when you
measure.

## `GetFunctionCPUUsage(func [, includeSubroutines])`

Returns two values: the time in milliseconds that the function ran, and the
number of calls to it. If `includeSubroutines` is `true` (the default), the
time includes the functions that it calls. If `includeSubroutines` is
`false`, the time is only the function's own code.

```lua
ResetCPUUsage()
MyAddon_Update()
print(GetFunctionCPUUsage(MyAddon_Update))         -- 11.81  1
print(GetFunctionCPUUsage(MyAddon_Update, false))  -- 0.004  1
```

- A recursive call counts in the call count. Its time counts only once.
- A coroutine that waits in `coroutine.yield` does not add time.
- An argument that is not a function raises an error.

## `UpdateAddOnCPUUsage()` / `GetAddOnCPUUsage(index or "name")`

`GetAddOnCPUUsage` returns the time in milliseconds that an addon's
functions ran. The value comes from the last call to `UpdateAddOnCPUUsage`.
The time of each function counts once, for the addon that made the
function.

```lua
UpdateAddOnCPUUsage()
print(GetAddOnCPUUsage("MyAddon"))   -- 23.96
```

## `GetFrameCPUUsage(frame [, includeChildren])`

Returns two values: the time in milliseconds that the frame's scripts ran,
and the number of calls to them. Each script counts, `OnUpdate` included.
If `includeChildren` is `true` (the default), the values include the child
frames of the frame.

```lua
print(GetFrameCPUUsage(MyFrame))          -- the frame and its children
print(GetFrameCPUUsage(MyFrame, false))   -- the frame only
```

A script that you remove with `SetScript(name, nil)` does not count.

## `GetEventCPUUsage([event])`

Returns two values: the time in milliseconds that event handlers ran, and
the number of events that fired. The values are for all events. The
`event` argument has no effect.

```lua
print(GetEventCPUUsage())   -- 39.06  27
```

The event count increases also when profiling is off. The time stays `0`
when profiling is off.

## `GetScriptCPUUsage()`

Returns the time in milliseconds that all frame scripts ran. When a script
runs inside a different script, the time counts for both scripts.

## `ResetCPUUsage()`

Sets all CPU times and call counts to `0`, and the event count too. Memory
values do not change.

## `C_AddOnProfiler.GetAddOnMetric(name, metric)`

Returns a measurement of the time that the scripts of an addon use. The
profiler is always on. It needs no setting and no `/reload`.

A tick is one update of the screen. `metric` is an
`Enum.AddOnProfilerMetric` value:

| Value | `Enum.AddOnProfilerMetric.*` | Result |
|------:|------------------------------|--------|
| `0` | `SessionAverageTime` | The average milliseconds for each tick since the game started. |
| `1` | `RecentAverageTime` | The average milliseconds for each tick in the last 60 ticks. |
| `2` | `EncounterAverageTime` | The average milliseconds for each tick during boss encounters. |
| `3` | `LastTime` | The milliseconds in the last tick. |
| `4` | `PeakTime` | The highest milliseconds in one tick since the game started. |
| `5`–`11` | `CountTimeOver1Ms` … `CountTimeOver1000Ms` | The number of ticks that used 1, 5, 10, 50, 100, 500 or 1000 ms, or more. |

```lua
local recent = Enum.AddOnProfilerMetric.RecentAverageTime
print(C_AddOnProfiler.GetAddOnMetric("MyAddon", recent))   -- milliseconds
```

- The time of a script counts for the addon that owns its frame. A frame
  that an addon makes while it loads belongs to that addon. A frame that a
  script makes belongs to the owner of that script. Timers and event
  callbacks belong to the addon that made them.
- When a script runs inside a different script, its time counts for the
  outer script only.
- Scripts that run while an addon loads do not count.
- Blizzard addons and the addons that ClassicAPI includes do not count.
  They return `0`.
- The values stay after `/reload`. All values start at `0` when the game
  starts.
- `name` is the folder name of the addon, with the same uppercase and
  lowercase letters. An unknown name returns `0`.
- A `metric` that is not a number from `0` to `11` raises an error.

## `C_AddOnProfiler.GetApplicationMetric(metric)` / `C_AddOnProfiler.GetOverallMetric(metric)`

`GetApplicationMetric` returns the same measurement for the full time of
each tick. `GetOverallMetric` returns it for the scripts of all addons
together.

The share of one addon in the time that is not for other addons:

```lua
local m = Enum.AddOnProfilerMetric.RecentAverageTime
local app = C_AddOnProfiler.GetApplicationMetric(m)
local all = C_AddOnProfiler.GetOverallMetric(m)
local mine = C_AddOnProfiler.GetAddOnMetric("MyAddon", m)
print(format("%.2f%%", 100 * mine / (app - all + mine)))
```

## `C_AddOnProfiler.GetTopKAddOnsForMetric(metric, k)`

Returns a table of the `k` addons with the largest values of `metric`, the
largest first. Each entry is `{ addOnName = name, metricValue = value }`.
If `k` is negative, the table has all addons.

```lua
local m = Enum.AddOnProfilerMetric.PeakTime
for _, r in ipairs(C_AddOnProfiler.GetTopKAddOnsForMetric(m, 3)) do
    print(r.addOnName, r.metricValue)
end
```

## `C_AddOnProfiler.GetTicksPerSecond()` / `C_AddOnProfiler.IsEnabled()`

`GetTicksPerSecond` returns the number of clock units in one second for
the clock that the profiler uses. `IsEnabled` always returns `true`.

## `addonPerformanceMsgWarning`

This cvar sets when the addon list warns about the CPU time of addons. The
value is a fraction of the CPU time of the game: `0.1` is 10%. The default
`0` gives no warning, and so does a value of `1` or more.

- At the top, the addon list shows the current, average and peak CPU time
  of all addons. A time that is more than the value shows in red with an
  alert icon. The tooltip of a red time tells you to disable some addons.
- The tooltip of an addon always shows its average CPU time. It shows its
  current, peak and encounter CPU time only when they are more than the
  value, in red with an alert icon.

```lua
SetCVar("addonPerformanceMsgWarning", 0.05)   -- warn at more than 5%
```

## `_classicapi_LuaHeapAudit()` / `_classicapi_GcTagOf(value)`

Two aids for developers who test the memory values.

`_classicapi_LuaHeapAudit()` returns three values: the bytes of all Lua
objects, the total bytes of Lua memory, and the number of objects that
belong to an addon. The first value is a little less than the second.

`_classicapi_GcTagOf(value)` returns the name of the addon that a table,
function, userdata, or thread belongs to. It returns `nil` for an object
that the game's own code made. For an object that a macro or `/run` made,
it returns a hexadecimal string such as `"0x0083DE24"`.

```lua
print(_classicapi_GcTagOf(MyAddon_Update))   -- "MyAddon"
print(_classicapi_GcTagOf(UIParent))         -- nil
```
