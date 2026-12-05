# Time

## `GetServerTime()`

Returns the current server clock as a Unix epoch timestamp (seconds since
1970-01-01 UTC), or `nil` before login.

```lua
local now = GetServerTime()
-- now = 1778260148 (Fri 2026-05-08 17:09:08 UTC)
```

> **A client can replace this global.** Some clients declare their own
> `GetServerTime` function in FrameXML, which replaces the global with a
> different return value. Turtle WoW is one, and its version returns the
> server hour and the server minute. Call
> [`ClassicAPI.GetServerTime()`](ClassicAPI-namespace.md) to reach the
> timestamp on such a client.

The value is an instant, with second resolution. It is independent of the
realm's timezone and of any per-zone time shift the realm applies, so it
stays continuous when the player changes continents. That makes it the
right call for log timestamps, sorting, and anything that counts down.
Stock `GetTime()` measures the session instead, and cannot be compared
against it.

To print the realm's clock digits rather than the instant, use
[`C_DateAndTime.GetServerTimeLocal()`](#c_dateandtimegetservertimelocal).

> **Right after login.** The realm reports the instant on request, and
> the answer takes a moment to arrive. Until it does, this function
> reports the realm's wall clock instead, which is wrong by the realm's
> timezone offset. The value corrects itself once the answer lands, so a
> caller that starts at login can see it step once.

## `GetTimeCached()`

Returns the same value as [`GetTime()`](https://warcraft.wiki.gg/wiki/API_GetTime)
— seconds on the client's uptime clock — but **frame-stable**: every call
within a single frame returns the identical value, refreshed once per
frame. Same epoch as `GetTime()`, so the two are directly comparable.

Provides a frame-stable `GetTime()` (sampled once per frame in the main
loop) under a distinct name, leaving the stock
`GetTime()` untouched — `GetTime()` is *live*, reading the clock on
every call, so two same-frame `GetTime()` calls can differ.

```lua
-- Frame-stable: consistent timestamps across a frame's work
local now = GetTimeCached()
if now - lastFire >= interval then
    lastFire = now
    ...
end
```

> **Not a performance feature.** The underlying clock read is cheap, and
> both functions pay the same Lua→C call overhead, which dominates. So
> `GetTimeCached()` is not meaningfully faster than `GetTime()` — its
> only advantage is the frame-stable semantics. To actually cut cost in a
> hot `OnUpdate`, cache the value in a Lua local
> (`local now = GetTime()`) and reuse it; that removes the per-call Lua
> dispatch, which a cached C function cannot.

Before the first frame in the world (pre-login / glue), it returns a
live sample, so it never returns 0.

## `GetTickTime()`

Returns the time in seconds that the current frame advanced. The value is
the same `elapsed` value that the `OnUpdate` scripts of this frame receive.
The value changes one time in each frame, before the first `OnUpdate`
script runs.

```lua
local elapsed = GetTickTime()
```

> **Code that runs before `OnUpdate`.** Events and `C_Timer` callbacks run
> earlier in the frame than `OnUpdate` scripts. For these callers, the
> function returns the value of the previous frame.

## `C_Timer.After(seconds, callback)`

Calls `callback` one time after `seconds`. Returns nothing. `callback`
gets no arguments.

```lua
C_Timer.After(0.5, function() print("half a second later") end)
C_Timer.After(0, function() print("next frame") end)
```

## `C_Timer.NewTimer(seconds, callback)`

Calls `callback` one time after `seconds`, and returns its container
(`cbObject`). `callback` gets the container as its one argument.

```lua
local timer = C_Timer.NewTimer(10, function() print("never if I cancel") end)
timer:Cancel()              -- the callback does not run
print(timer:IsCancelled())  -- true
```

## `C_Timer.NewTicker(seconds, callback, [iterations])`

Calls `callback` every `seconds`, and returns its container
(`cbObject`). `callback` gets the container as its one argument, so a
ticker can stop itself:

```lua
C_Timer.NewTicker(1, function(ticker)
  if done() then ticker:Cancel() end
end)

C_Timer.NewTicker(0.25, function() print("tick") end, 8)  -- 8 calls, 250ms apart
```

`iterations` is the number of calls. Without it, the ticker runs until
you cancel it. A value of 0 also runs until you cancel it.

The next call comes `seconds` after the last call. A long frame does
not cause extra calls to make up the lost time. A `seconds` of 0 calls
`callback` one time in each frame.

### Rules for the three functions

- `callback` is a Lua function, or a container from
  [`C_FunctionContainers.CreateCallback`](Events.md#c_functioncontainerscreatecallbackfunc).
  Another value causes the usage error at argument 2.
- `iterations` must be a number from 0 to 4294967295.
- A negative `seconds` does not make a timer. It causes the error
  `After(): C_Timer.After requires a non-negative duration`. NewTimer
  and NewTicker give the same error with their names, and both use the
  text `C_Timer.NewTicker`.
- A `seconds` of more than 4294967.295 does not make a timer. It causes
  the error `After(): C_Timer.After duration is too large`. NewTimer and
  NewTicker give this error with the same names as above.
- Timers count in whole milliseconds. A timer for 0.0005 seconds is the
  same as a timer for 0. A timer for 0 runs on a later frame, never in
  the frame that made it.
- An error in `callback` goes to the error handler. The other timers
  still run.
- After a reload, no timer from before the reload runs.

### The returned container

The container is the one that holds `callback`. If `callback` is a
container, NewTimer and NewTicker return that same container. Thus
`C_Timer.NewTimer(1, cb) == cb` is `true`. If `callback` is a function,
the container is new.

- `Cancel()` stops the timer. It also stops each event callback that
  holds the same container.
- `IsCancelled()` is `true` only after `Cancel()` or a reload. It stays
  `false` after the timer makes its last call.
- `Invoke(...)` calls the function at once, with the arguments.

The container that `callback` gets is equal to the returned container
with `==`. It is a different value, so `rawequal` gives `false`. See
[`C_FunctionContainers.CreateCallback`](Events.md#c_functioncontainerscreatecallbackfunc)
for the other functions of a container.

## `C_DateAndTime` overview

The `C_DateAndTime` functions do date arithmetic and read the server
clock. The calendar functions use `CalendarTime` tables with these
fields:

| Field | Range | Notes |
|-------|-------|-------|
| `day` | 0 | Always 0 in a result. An argument can leave it out. |
| `year` | full year, for example 2026 | |
| `month` | 1..12 | luaIndex (1-based) |
| `monthDay` | 1..31 | luaIndex (1-based) |
| `weekday` | 1..7 | luaIndex. 1 is Sunday. |
| `hour` | 0..23 | |
| `minute` | 0..59 | |

A table that you give as an argument must have all the fields except
`day`. The functions drop the fraction of a value. These causes give an
error:

- an argument that is not a table.
- a missing field. The message names the field.
- a field that is not a number, or a number out of range. `month`,
  `monthDay` and `weekday` must be from 0 to 4294967295. `year`, `hour`
  and `minute` must be 32-bit integers.

```text
bad argument #3 to `AdjustTimeByDays' (Current Field: [hour], Usage: local newDate = C_DateAndTime.AdjustTimeByDays(date, days))
```

> **Two clocks.** A realm sends the client two clocks: the instant, and
> the wall clock of the realm. They differ by the time zone of the realm.
> `GetServerTime` and `GetSecondsUntilDailyReset` use the instant. Use
> these to compare, sort, store and count down.
> `GetCurrentCalendarTime` and `GetServerTimeLocal` use the wall clock.
> They are for display, and they always agree with `GetGameTime()`.
>
> **Daily reset.** `GetSecondsUntilDailyReset` counts down to midnight
> UTC, where the day of a realm starts. A realm can move this boundary by
> a configured amount, and it does not tell the client. On such a realm,
> the reset occurs at a different time.
>
> **No weekly reset.** There is no
> `C_DateAndTime.GetSecondsUntilWeeklyReset`. The server sends no weekly
> reset schedule, and raids reset on different cycles.

## `C_DateAndTime.GetCurrentCalendarTime()`

Returns the date and time of the realm as a CalendarTime table. Before
login, it returns nothing. The `hour` and `minute` fields always agree
with `GetGameTime()`. This is realm time, not the instant. Thus on a
realm that is not on UTC, it is not the same as the result of
`GetCalendarTimeFromEpoch`.

```lua
local t = C_DateAndTime.GetCurrentCalendarTime()
-- t = { day=0, year=2026, month=5, monthDay=11, weekday=2, hour=14, minute=30 }
```

## `C_DateAndTime.GetCalendarTimeFromEpoch(epoch)`

Converts `epoch` to a CalendarTime table in the time zone of the
computer. `epoch` is in **microseconds** since 1970-01-01 UTC. The
function uses no game state.

`GetServerTime()` and `time()` give seconds. Multiply their value by
1000000 before you give it to this function.

```lua
local t = C_DateAndTime.GetCalendarTimeFromEpoch(GetServerTime() * 1000000)
```

An `epoch` that is not a number from 0 to 9007199254740991 causes an
error.

CAUTION: The function uses the daylight-saving state of the current
moment for all dates. Thus the hour of a date in the other half of the
year can be one hour wrong.

## `C_DateAndTime.AdjustTimeByDays(date, days)` / `AdjustTimeByMinutes(date, minutes)`

Return a new CalendarTime, moved by `days` or by `minutes`. A negative
value moves back in time. The functions normalize a date that is out of
range, for example `month=13` or `monthDay=32`.

`AdjustTimeByDays` changes only the date and the weekday. The `hour` and
`minute` fields do not change. The input `weekday` has no effect.

If `year` is before 2000, or `month` or `monthDay` is 0, the date does
not change.

`days` and `minutes` must be 32-bit integers. Another value causes an
error.

```lua
local today = C_DateAndTime.GetCurrentCalendarTime()
local tomorrow = C_DateAndTime.AdjustTimeByDays(today, 1)
local yesterday = C_DateAndTime.AdjustTimeByDays(today, -1)
```

## `C_DateAndTime.CompareCalendarTime(lhs, rhs)`

Returns `1` if `lhs` is earlier than `rhs`, `0` if they are equal, and
`-1` if `lhs` is later. The sign tells you where `rhs` is in relation to
`lhs`.

The function compares the fields one at a time in this sequence: `year`,
`month`, `monthDay`, `weekday`, `hour`, `minute`. It does not normalize
the fields. It skips a field when the field is not set in one of the
tables. A field is not set when it has one of these values:

- `month`, `monthDay` or `weekday` is 0.
- `year` is before 2000.
- `hour` or `minute` is negative.

## `C_DateAndTime.GetServerTimeLocal()`

Returns [`GetServerTime()`](#getservertime) moved by the time zone of
the server. The result is a display value, not an instant. When you
format it as UTC, it shows the clock of the realm. If the realm shows
14:30, this function returns the epoch for 14:30 UTC, so
`date("!%H:%M", t)` prints `14:30`. Do not compare it with a real
timestamp.

## `C_DateAndTime.GetSecondsUntilDailyReset()`

Returns the seconds until the next midnight UTC, where the day of the
realm starts. The count stops at the last second before midnight. Thus
the value is from 0 to 86399. Before login, it returns nothing. Refer to
"Daily reset" in the overview.
