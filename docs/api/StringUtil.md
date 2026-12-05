# StringUtil

`C_StringUtil` has functions that change text and that write numbers as
text. The formatters of this namespace are in
[Localization](Localization.md). Each function raises an error when an
argument has the wrong type. A `text` argument can also be a number.

## `C_StringUtil.EscapeDecimalNonPrintables(text)`

Returns `text` with each control character written as a decimal escape: a
`\` and three digits. Bytes that are not valid UTF-8 and zero bytes also
change to escapes. Tab, line feed and carriage return do not change.

```lua
C_StringUtil.EscapeDecimalNonPrintables("a\1b\200")  -- the text a\001b\200
C_StringUtil.EscapeDecimalNonPrintables("a\tb")      -- the text does not change
```

## `C_StringUtil.EscapeLuaFormatString(text)`

Returns `text` with each `%` written two times. As a result,
`string.format` writes the text without a change. The text stops at its
first zero byte.

```lua
C_StringUtil.EscapeLuaFormatString("50%")  -- "50%%"
```

## `C_StringUtil.EscapeLuaPatterns(text)`

Returns `text` with a `%` before each character that has a special meaning
in a Lua pattern: `%`, `(`, `)`, `*`, `+`, `-`, `.`, `?`, `[` and `]`. A `^`
gets a `%` only as the first character. A `$` gets a `%` only as the last
character.

```lua
C_StringUtil.EscapeLuaPatterns("1.5 (max)")  -- "1%.5 %(max%)"
```

## `C_StringUtil.EscapeQuotedCodes(text)`

Returns `text` with each `|` written two times. As a result, color codes
and links show as plain text. The text stops at its first zero byte.

```lua
C_StringUtil.EscapeQuotedCodes("|cffff0000Red|r")  -- "||cffff0000Red||r"
```

## `C_StringUtil.FloorToNearestString(number)`

Returns `number` as a whole number in text. The function cuts the fraction,
so a negative number moves toward zero.

```lua
C_StringUtil.FloorToNearestString(2.7)   -- "2"
C_StringUtil.FloorToNearestString(-1.5)  -- "-1"
```

## `C_StringUtil.RoundToNearestString(number)`

Returns `number` rounded to a whole number, in text. A number halfway
between two whole numbers moves away from zero.

```lua
C_StringUtil.RoundToNearestString(2.5)   -- "3"
C_StringUtil.RoundToNearestString(-2.5)  -- "-3"
C_StringUtil.RoundToNearestString(2.4)   -- "2"
```

## `C_StringUtil.TruncateWhenZero(number)`

Returns `number` as a whole number in text, as
[`FloorToNearestString`](#c_stringutilfloortoneareststringnumber) does.
When `number` is between `-0.000001` and `0.000001`, the result is an empty
string.

```lua
C_StringUtil.TruncateWhenZero(12.9)  -- "12"
C_StringUtil.TruncateWhenZero(0)     -- ""
C_StringUtil.TruncateWhenZero(0.5)   -- "0"
```

## `C_StringUtil.RemoveContiguousSpaces(text, maxAllowedSpaces)`

Returns `text` with each series of spaces cut to `maxAllowedSpaces` spaces.
Only the space character counts, not tabs or line feeds.
`maxAllowedSpaces` is a whole number from `0` to `4294967295`. With `0`,
the function removes all spaces.

```lua
C_StringUtil.RemoveContiguousSpaces("a    b  c", 1)  -- "a b c"
```

## `C_StringUtil.WrapString(infix [, prefix, suffix])`

Returns `prefix`, `infix` and `suffix` as one string. When `infix` is
empty, the result is an empty string, without `prefix` and `suffix`.

```lua
C_StringUtil.WrapString("12", "(", ")")  -- "(12)"
C_StringUtil.WrapString("", "(", ")")    -- ""
```

## `C_StringUtil.StripHyperlinks(text [, maintainColor, maintainBrackets, stripNewlines, maintainAtlases, maintainTextures])`

Returns `text` without links and other display codes. All options are
`false` by default.

```lua
local link = "|cff1eff00|Hitem:2589:0:0:0|h[Linen Cloth]|h|r"
C_StringUtil.StripHyperlinks(link)              -- "Linen Cloth"
C_StringUtil.StripHyperlinks(link, true, true)  -- "|cff1eff00[Linen Cloth]|r"
```

| Code | What the function does |
|------|------------------------|
| `\|H...\|h` and the closing `\|h` of a link | Removes them. The function also removes the brackets around the text of the link, unless `maintainBrackets` is `true`. Brackets outside a link do not change. |
| `\|cAARRGGBB` and `\|r` | Removes them, unless `maintainColor` is `true`. |
| `\|A...\|a` | Removes the atlas, unless `maintainAtlases` is `true`. |
| `\|T...\|t` | Removes the texture, unless `maintainTextures` is `true`. |
| `\|W...\|w` | Removes the code and the text between. |
| `\|n` | Removes it only when `stripNewlines` is `true`. |
| `\|\|` | Does not change. |

When a code has no closing code, the function removes the rest of the
text. The text stops at its first zero byte.

## `C_StringUtil.StripTextureMarkupForLooseFiles(text)`

Returns `text` without the `|T...|t` textures that come from loose files.
A loose file is a file on the disk, for example in a folder of an addon,
and not a file in the archives of the game. Other textures and other text
do not change.

```lua
C_StringUtil.StripTextureMarkupForLooseFiles(
    "|TInterface\\Icons\\INV_Misc_QuestionMark:16|t |TInterface\\AddOns\\MyAddon\\icon:16|t")
-- "|TInterface\\Icons\\INV_Misc_QuestionMark:16|t ", when the icon of MyAddon is on the disk
```

For each texture, the function looks for the same files as
`texture:SetTexture`: `X.blp`, then `X.tga`. When a
`|T` has no closing `|t`, the text before the `|T` appears two times in
the result. The text stops at its first zero byte.
