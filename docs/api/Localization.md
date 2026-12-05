# Localization

Functions that write numbers as text, with the separators and abbreviations
of the client language.

## `BreakUpLargeNumbers(largeNumber [, natural])`

Returns the number as text, with a separator between each group of three
digits.

```lua
BreakUpLargeNumbers(1234567)          -- "1,234,567"
BreakUpLargeNumbers(1234567.891)      -- "1,234,567"
BreakUpLargeNumbers(123.456)          -- "123.5"
BreakUpLargeNumbers(5)                -- "5"
BreakUpLargeNumbers(-1234567)         -- "-1,234,567"
BreakUpLargeNumbers(12345678, true)   -- "12.3 million"
BreakUpLargeNumbers(123456, true)     -- "123,456"
```

| Arg | Type | Description |
|-----|------|-------------|
| `largeNumber` | number | The number to write. |
| `natural` | boolean, optional | `true` writes a number of one million or more with a word, for example `"1.2 million"`. The default is `false`. |

A whole number, or a number of 1000 or more, loses its decimals. The
function removes them and does not round. Any other number keeps one
decimal, rounded to the nearest tenth. A half rounds away from zero: `0.25`
becomes `"0.3"`. A number with a decimal has no separator, so `999.96`
becomes `"1000.0"`.

The separator is the global string `LARGE_NUMBER_SEPERATOR`, and the decimal
point is `DECIMAL_SEPERATOR`. When the
[`breakUpLargeNumbers`](#breakuplargenumbers-cvar) CVar is `0`, the function
writes the digits with no separator.

With `natural`, a positive number of one million or more gets the largest
word that fits: million, billion or trillion. The number before the word
keeps one decimal when it is less than 100. The function removes the other
decimals and does not round, and it does not show a decimal of `.0`:
`2000000` becomes `"2 million"`. Smaller numbers and negative numbers are
whole numbers with separators.

The words are the global strings `SECOND_NUMBER`, `THIRD_NUMBER` and
`FOURTH_NUMBER`. On Chinese and Korean clients, these words count in steps
of ten thousand, so the words start at 10,000. On German, Spanish and French
clients, the words contain a `|7` plural code, which shows as written.

## `AbbreviateNumbers(number [, options])`

Returns a short form of the number, for example `"1.2K"` for 1234.

```lua
AbbreviateNumbers(999.9)     -- "999.9"
AbbreviateNumbers(1234)      -- "1.2K"
AbbreviateNumbers(12345)     -- "12K"
AbbreviateNumbers(1999999)   -- "1.9M"
AbbreviateNumbers(-12345)    -- "-12345"
AbbreviateNumbers(1234, { breakpointData = {
    { breakpoint = 100, abbreviation = "h", significandDivisor = 10,
      fractionDivisor = 10, abbreviationIsGlobal = false },
} })                         -- "12.3h"
```

| Arg | Type | Description |
|-----|------|-------------|
| `number` | number | The number to shorten. |
| `options` | table, optional | A `NumberAbbrevOptions` table. See below. |

The function uses a list of breakpoints, from the largest to the smallest.
It uses the first breakpoint that the number reaches. The result is
`floor(number / significandDivisor) / fractionDivisor`, followed by the
abbreviation. Because the function rounds down, `1999999` becomes `"1.9M"`.
When the number is less than all breakpoints, the function returns the
number as Lua writes it. This is always true for a negative number.

The default breakpoints give one decimal below ten of a unit, and no decimal
from ten up. The units are thousands (`K`), millions (`M`), billions and
trillions. The abbreviations for billions and trillions name global strings
that do not exist, so these numbers have no letter:
`AbbreviateNumbers(1.5e10)` returns `"15"`. On Chinese and Korean clients,
the default units are ten thousand and one hundred million.

`NumberAbbrevOptions` fields:

| Field | Type | Description |
|-------|------|-------------|
| `breakpointData` | table, optional | A list of `NumberAbbreviationBreakpoint` tables, from the largest breakpoint to the smallest. The list replaces the default breakpoints. |
| `locale` | string, optional | The language of the default breakpoints. `"koKR"`, `"zhCN"` and `"zhTW"` give the Chinese and Korean breakpoints. The default is the language of the client. |

A `config` field has no effect.

`NumberAbbreviationBreakpoint` fields:

| Field | Type | Description |
|-------|------|-------------|
| `breakpoint` | number | The smallest number for this entry. |
| `abbreviation` | string | The name of the global string that comes after the number. |
| `significandDivisor` | number | The function divides the number by this value and rounds down. |
| `fractionDivisor` | number | The function then divides by this value, which gives the decimals. |
| `abbreviationIsGlobal` | boolean, optional | `false` puts the `abbreviation` text itself after the number. The default is `true`. |

When an abbreviation names a global string that does not exist, nothing
comes after the number. When an entry of `breakpointData` is not a table, or
a field has the wrong type, the function raises an error.

## `AbbreviateLargeNumbers(number [, options])`

Returns a short form of a large number, in whole thousands or millions.

```lua
AbbreviateLargeNumbers(12345)       -- "12,345"
AbbreviateLargeNumbers(123456)      -- "123 K"
AbbreviateLargeNumbers(12345678)    -- "12345 K"
AbbreviateLargeNumbers(123456789)   -- "123 M"
AbbreviateLargeNumbers(-12345)      -- "-12,345"
```

The arguments are the same as for
[`AbbreviateNumbers`](#abbreviatenumbersnumber--options), and the function
uses breakpoints in the same way. The default breakpoints start at 100,000
for thousands (`FIRST_NUMBER_CAP`, `" K"`) and at 100,000,000 for millions
(`SECOND_NUMBER_CAP`, `" M"`). When the number is less than all breakpoints,
the result is `BreakUpLargeNumbers(number)`.

The function rounds the result to the nearest whole number. With the
breakpoint from the `AbbreviateNumbers` example, `123456` becomes `"1235h"`.
On Chinese and Korean clients, or with one of their `locale` values, the
result keeps its decimals. There, the default breakpoints use ten thousand
and one hundred million: `123456789` becomes `1.23` and the
`SECOND_NUMBER_CAP` string.

## `C_StringUtil.GetDefaultAbbreviationBreakpoints([locale])`

Returns a new list of the default breakpoints of `AbbreviateNumbers`, as
`NumberAbbreviationBreakpoint` tables. You can change the list and give it
as `breakpointData`.

| Arg | Type | Description |
|-----|------|-------------|
| `locale` | string, optional | The language, for example `"zhCN"`. The default is the language of the client. |

```lua
local breakpoints = C_StringUtil.GetDefaultAbbreviationBreakpoints()
-- breakpoints[1] = { breakpoint = 10000000000000,
--                    abbreviation = "FOURTH_NUMBER_CAP_NO_SPACE",
--                    significandDivisor = 1000000000000,
--                    fractionDivisor = 1, abbreviationIsGlobal = true }
```

## `C_StringUtil.CreateNumericRuleFormatter()`

Returns a new formatter that changes numbers into text. The formatter has a
list of breakpoints. Each breakpoint is a rule for the numbers from its
`threshold` up to the next breakpoint.

```lua
local Up = Enum.NumericRuleFormatRounding.Up
local formatter = C_StringUtil.CreateNumericRuleFormatter()
formatter:SetBreakpoints({
    { threshold = 0, step = 0.1, rounding = Up, format = "%.1f" },
    { threshold = 5, step = 1, rounding = Up, format = "%d" },
    { threshold = 60, format = "%dm", components = { { div = 60, step = 1, rounding = Up } } },
})
formatter:FormatNumber(3.24)   -- "3.3"
formatter:FormatNumber(42.5)   -- "43"
formatter:FormatNumber(125)    -- "3m"
formatter:FormatNumber(-1)     -- "-1"
```

| Method | Notes |
| --- | --- |
| `formatter:FormatNumber(number)` | Returns the text for `number`. The formatter uses the breakpoint with the largest `threshold` that is equal to or less than `number`. If no breakpoint applies, the text is the number as `tostring` writes it, for example `"9.99"`. `number` must be a finite number. |
| `formatter:SetBreakpoints(breakpoints)` | Replaces all breakpoints with the `NumericRuleFormatBreakpoint` tables in the list. If one table is not correct, the breakpoints do not change. |
| `formatter:AddBreakpoint(breakpoint)` | Adds one `NumericRuleFormatBreakpoint`. |
| `formatter:GetBreakpoints()` | Returns a new list of the breakpoints, from the largest `threshold` to the smallest. Each field has a value: `step` and `rounding` are `0` if you did not set them, and `components` is an empty table. `min` and `max` are in the table only if you set them. |
| `formatter:ClearBreakpoints()` | Removes all breakpoints. |
| `formatter:Copy()` | Returns a new formatter with the same breakpoints. A change to one formatter does not change the other. |

If two breakpoints have the same `threshold`, the first one that you added
applies. When `SetBreakpoints` gets more than 32 breakpoints, the order of
breakpoints with the same `threshold` is not known.

You can store other values in a formatter, for example
`formatter.name = "cast"`. All objects of the same formatter share these
values, and `Copy` does not copy them. A method name cannot be replaced: an
assignment to it is an error. Two objects of the same formatter are equal
(`==`).

`NumericRuleFormatBreakpoint`:

| Field | Type | Description |
|-------|------|-------------|
| `threshold` | number | The smallest number that the breakpoint applies to. |
| `step` | number, optional | Rounds the number to a multiple of `step`. A `step` of `0` or less does not round. |
| `rounding` | `Enum.NumericRuleFormatRounding`, optional | How `step` rounds. The default is `Nearest`. |
| `min` | number, optional | After the rounding, a smaller number changes to `min`. |
| `max` | number, optional | After the rounding, a larger number changes to `max`. |
| `format` | string | A format string, similar to `string.format`. Without `components`, the format gets the number as its one value. The format can contain color codes, for example `"\|cffff3333%d\|r"`. See the notes on the format below. |
| `components` | table, optional | A list of `NumericRuleFormatComponent` tables. Each component gives one value to `format`, in order. |

`NumericRuleFormatComponent`:

| Field | Type | Description |
|-------|------|-------------|
| `div` | number, optional | Divides the number by `div`. The result keeps its fraction, so `"%d"` writes `125` with `div = 60` as `2`. |
| `mod` | number, optional | After `div`, keeps the remainder of a division by `mod`. The remainder has the sign of the number: `-65` with `mod = 60` gives `-5`. |
| `step` | number, optional | After `div` and `mod`, rounds the result to a multiple of `step`. |
| `rounding` | `Enum.NumericRuleFormatRounding`, optional | How `step` rounds. The default is `Nearest`. |

A `div` or `mod` of `0` or less has no effect. Each component starts from
the number after the `step`, `min`, and `max` of its breakpoint.

Each number field must be a finite number. `rounding` cuts a fraction to a
whole number, so `1.7` is `Up`.

`Enum.NumericRuleFormatRounding`:

| Name | Value | Description |
|------|-------|-------------|
| `Nearest` | `0` | To the nearest multiple. A positive number halfway between two multiples goes up: `2.5` gives `3`. A negative number goes to the multiple nearer to zero: `-2.5` and `-2.6` give `-2`. |
| `Up` | `1` | To the next larger multiple. |
| `Down` | `2` | To the next multiple nearer to zero: `2.5` gives `2`, and `-2.5` gives `-2`. |

The formatter selects the breakpoint before it rounds. For example, with
breakpoints at `0` (`step = 1`, `Up`) and at `60`, the number `59.5` uses
the first breakpoint and gives `"60"`.

Each component rounds separately. With `format = "%d:%02d"` and the
components `{ div = 60, step = 1, rounding = Down }` and
`{ mod = 60, step = 1, rounding = Up }`, `116` gives `"1:56"`, but `119.5`
gives `"1:60"`. If you also set `step = 1` and `rounding = Up` on the
breakpoint, `119.5` changes to `120` first and gives `"2:00"`.

Notes on the format:

- It takes `%d`, `%i`, `%o`, `%u`, `%x`, `%X`, `%c`, `%e`, `%E`, `%f`, `%g`,
  `%G`, `%s` and `%%`. `%t`, `%F` and `%T` are the same as `%f`. `%q` is an
  error.
- `%1$` to `%9$` select a value by its position, for example `"%2$d %1$d"`.
- `%d` cuts a fraction: `4.7` gives `"4"`. `%s` writes a number as `tostring`
  does.
- The text stops at 1023 characters, and at a zero byte from `%c`.

If `format` asks for more values than the breakpoint gives, or has an option
that is not in the list, `FormatNumber` gives an error that starts with
`NumericFormatter:FormatNumber():`.

## `C_StringUtil.CreateAbbreviatedNumberFormatter()`

Returns a new formatter that shortens numbers with an abbreviation. The
formatter has a list of `NumberAbbreviationBreakpoint` tables, as
[`AbbreviateNumbers`](#abbreviatenumbersnumber--options) uses them. A new
formatter has the default breakpoints for the language of the client.

```lua
local formatter = C_StringUtil.CreateAbbreviatedNumberFormatter()
formatter:FormatNumber(1234)    -- "1.2K"
formatter:FormatNumber(12345)   -- "12K"
formatter:FormatNumber(999)     -- "999"
formatter:SetBreakpoints({
    { breakpoint = 100, abbreviation = "h", significandDivisor = 10, fractionDivisor = 10,
      abbreviationIsGlobal = false },
})
formatter:FormatNumber(1234)    -- "12.3h"
```

| Method | Notes |
| --- | --- |
| `formatter:FormatNumber(number)` | Returns the text for `number`, as `AbbreviateNumbers` makes it. The formatter uses the first breakpoint that `number` reaches. If no breakpoint applies, the text is the number as `tostring` writes it. |
| `formatter:SetBreakpoints(breakpoints)` | Replaces all breakpoints with the tables in the list. The formatter sorts them from the largest `breakpoint` to the smallest. If one table is not correct, the breakpoints do not change. |
| `formatter:AddBreakpoint(breakpoint)` | Adds one breakpoint, after all breakpoints that are equal or larger. |
| `formatter:GetBreakpoints()` | Returns a new list of the breakpoints, from the largest to the smallest. Each table has all five fields. |
| `formatter:ClearBreakpoints()` | Removes all breakpoints. |
| `formatter:ResetBreakpoints()` | Replaces the breakpoints with the default breakpoints for the language of the client. |
| `formatter:Copy()` | Returns a new formatter with the same breakpoints. |

`breakpoint`, `significandDivisor` and `fractionDivisor` must be more than
`0`. If one is not, `AddBreakpoint` and `SetBreakpoints` give an error that
starts with `AbbreviatedNumberFormatter:`. `abbreviationIsGlobal` is
`true` when you do not set it.

You can store other values in the formatter, as in a
[`NumericRuleFormatter`](#c_stringutilcreatenumericruleformatter). Two
objects of the same formatter are equal (`==`).

## `C_StringUtil.CreateSecondsFormatter()`

Returns a new formatter that writes a number of seconds as a duration. In a
font string, `93` shows as `"1 Minute 33 Seconds"`.

```lua
local A = Enum.SecondsFormatterAbbreviation
local formatter = C_StringUtil.CreateSecondsFormatter()
formatter:Format(93)                 -- "1 |4Minute:Minutes; 33 |4Second:Seconds;"
formatter:Format(93, A.OneLetter)    -- "1 m 33 s"
formatter:Format(3661)               -- 1 hour 1 minute: two units by default
formatter:SetApproximationSeconds(60)
formatter:Format(30)                 -- "< 1 |4Minute:Minutes;"
```

The text comes from the global strings `D_SECONDS`, `D_MINUTES`, `D_HOURS`
and `D_DAYS`, and for the abbreviations from `SECONDS_ABBR` and
`SECOND_ONELETTER_ABBR` and the related strings. Their `|4` codes select
the singular or the plural when the text shows. With `Truncate`, the text
has the unit word without the count, for example `"Min Sec"`.

How `Format` works:

1. If `seconds` is less than the milliseconds threshold, the text is the
   number with one decimal, for example `"3.1"`. The default threshold is
   `0`, so a negative number gives text such as `"-5.0"`.
2. Otherwise the formatter rounds `seconds` up to a whole number.
3. If the result is `0`, the text is the zero text: `0` of the minimum
   interval.
4. If the result is less than the approximation seconds, the text is
   `"< "` and the count of one unit, rounded up. The unit is minutes or
   larger.
5. Otherwise the formatter writes units from the maximum interval down to
   the minimum interval, and stops after the desired unit count. It rounds
   each count down. With `CanRoundUpLastUnit`, it rounds the last count up.

With `CanRoundUpIntervals`, a count equal to the number of seconds in its
own unit changes to one more of the next unit. As a result, 60 minutes
change to 1 hour, but 1 second also changes to 1 more minute: `61` gives
`"2 Minutes"`.

| Method | Notes |
| --- | --- |
| `formatter:Format(seconds [, abbreviation])` | Returns the text. Without `abbreviation`, the formatter uses its default abbreviation. |
| `formatter:FormatZero([abbreviation])` | Returns the zero text. |
| `formatter:FormatNumber(seconds)` | The same as `Format` with the default abbreviation. |
| `formatter:SetDefaultAbbreviation(abbreviation)` / `GetDefaultAbbreviation()` | An `Enum.SecondsFormatterAbbreviation`. The default is `None`. |
| `formatter:SetMinInterval(interval)` / `GetMinInterval()` | The smallest unit, an `Enum.SecondsFormatterInterval`. The default is `Seconds`. |
| `formatter:SetMaxInterval(interval)` / `GetMaxInterval()` | The largest unit. The default is `Days`. When the minimum interval is larger, the formatter uses the minimum interval. |
| `formatter:SetDesiredUnitCount(count)` / `GetDesiredUnitCount()` | The number of units, from `0` to `255`. The default is `2`. |
| `formatter:SetMinIntervalCurve(curve)` / `GetMinIntervalCurve()` | Gets the minimum interval from a curve. See below. |
| `formatter:SetMaxIntervalCurve(curve)` / `GetMaxIntervalCurve()` | Gets the maximum interval from a curve. |
| `formatter:SetDesiredUnitCountCurve(curve)` / `GetDesiredUnitCountCurve()` | Gets the unit count from a curve. |
| `formatter:EvaluateMinInterval(seconds)` / `EvaluateMaxInterval(seconds)` / `EvaluateDesiredUnitCount(seconds)` | Return the value that the formatter uses for `seconds`. |
| `formatter:SetApproximationSeconds(seconds)` / `GetApproximationSeconds()` | Below this number, the text is `"< "` and one unit. The default is `0`. |
| `formatter:CanApproximate(seconds)` | Returns `true` when `seconds` is more than `0` and less than the approximation seconds. |
| `formatter:SetMillisecondsThreshold(threshold)` / `GetMillisecondsThreshold()` | Below this number, the text is the number with one decimal. The default is `0`. |
| `formatter:SetCanRoundUpLastUnit(canRound)` / `CanRoundUpLastUnit()` | Rounds the last count up. The default is `false`. |
| `formatter:SetCanRoundUpIntervals(canRound)` / `CanRoundUpIntervals()` | Changes a full unit to the next unit. The default is `false`. |
| `formatter:SetConvertToLower(convert)` / `GetConvertToLower()` | Writes the unit text in lowercase. The default is `false`. |
| `formatter:SetStripIntervalWhitespace(strip)` / `GetStripIntervalWhitespace()` | An `Enum.SecondsFormatterIntervalWhitespace`. The default is `Preserve`. |
| `formatter:Reset()` | Sets all values to their defaults. |

A setter that ends in `Curve` takes a
[`LuaCurveObject`](CurveUtil.md#c_curveutilcreatecurve). The formatter keeps the curve
itself, not a copy, so a change to the curve changes the formatter. For each
duration, the formatter gets the value of the curve at the number of seconds
and cuts the fraction. An interval past `Days` changes to `Seconds`. While a
curve is set, the getter without `Curve` returns `nil`. A setter without
`Curve` removes the curve. The getter with `Curve` returns a new object of
the same curve, which is equal (`==`) to the curve that you set.

`Strip` removes the spaces in the unit text, but not on German and Russian
clients. `StripIgnoreLocale` always removes them. The spaces between units
stay.

`Enum.SecondsFormatterAbbreviation`: `None` (`0`), `Truncate` (`1`),
`OneLetter` (`2`).
`Enum.SecondsFormatterInterval`: `Seconds` (`0`), `Minutes` (`1`), `Hours`
(`2`), `Days` (`3`).
`Enum.SecondsFormatterIntervalWhitespace`: `Preserve` (`0`), `Strip`
(`1`), `StripIgnoreLocale` (`2`).

You can store other values in the formatter, as in a
[`NumericRuleFormatter`](#c_stringutilcreatenumericruleformatter).

## `breakUpLargeNumbers` (CVar)

A setting for `BreakUpLargeNumbers` and the functions that use it. `1` (the
default) puts a separator between each group of three digits. `0` writes the
digits with no separator.

```
/console breakUpLargeNumbers 0
```
