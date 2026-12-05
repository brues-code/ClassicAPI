# Currency

## `GetCoinText(amount [, separator])` / `C_CurrencyInfo.GetCoinText(amount [, separator])`

Returns the amount of copper as money text, with a word for each coin.
Both names call the same function.

```lua
GetCoinText(123456)       -- "12 Gold, 34 Silver, 56 Copper"
GetCoinText(123456, " ")  -- "12 Gold 34 Silver 56 Copper"
GetCoinText(5)            -- "5 Copper"
GetCoinText(0)            -- ""
```

| Arg | Type | Description |
|-----|------|-------------|
| `amount` | number | The amount of money, in copper. |
| `separator` | string, optional | The text between the coin parts. The default is `", "`. |

Only the coin parts that are not zero appear, in the order gold, silver,
copper. An `amount` of `0` returns an empty string. If `amount` is not a
number, the function raises the error
`Usage: GetCoinText(amount [,separator])`.

The word for each coin comes from the global strings `GOLD_AMOUNT`,
`SILVER_AMOUNT` and `COPPER_AMOUNT`. The embedded `!!!ClassicAPI` addon
gives these strings for each language.

## `GetCoinTextureString(amount [, fontHeight])` / `C_CurrencyInfo.GetCoinTextureString(amount [, fontHeight])`

Returns the amount of copper as a money string with real coin icons —
for example `"12<gold> 34<silver> 56<copper>"`. The icons are inline
`|T…|t` markup over the `UI-MoneyIcons` sprite sheet, rendered by
ClassicAPI's inline-texture backport. Both names call the same C
function.

Only the non-zero denominations appear, in gold → silver → copper
order. An `amount` of `0` returns `"0<copper>"`. A negative or
fractional `amount` is clamped to `0` / rounded.

A space separates the denominations.

`fontHeight` sets the icon size. The default is `14`. Like every size in
`|T…|t` markup, the value is relative to a 14-point font: the coin grows and
shrinks with the text of the fontstring that shows it. A `fontHeight` of `0`
makes each coin as tall as that text. Below a UI scale of 1, icons are drawn
smaller than the text by the UI scale.

```lua
GetCoinTextureString(123456)   -- "12g 34s 56c" with coin icons
GetCoinTextureString(5)        -- "5c" with a copper icon
GetCoinTextureString(5, 28)    -- same, with a coin twice the default size
```

The per-denomination formats are the GlobalStrings
`GOLD_AMOUNT_TEXTURE` / `SILVER_AMOUNT_TEXTURE` /
`COPPER_AMOUNT_TEXTURE`, backported in the embedded `!!!ClassicAPI`
addon's locale layer — a locale can override them.

## `Constants.MoneyFormattingConstants`

A table of constants for money text.

| Field | Value | Description |
|-------|-------|-------------|
| `GOLD_REWARD_THRESHOLD_TO_HIDE_COPPER` | `10` | With `checkGoldThreshold`, `GetMoneyString` shows no copper for an amount of more than this number of gold. |

```lua
GetMoneyString(1234567, nil, true)  -- "123g 45s" with coin icons, no copper
GetMoneyString(51234, nil, true)    -- "5g 12s 34c" with coin icons
```
