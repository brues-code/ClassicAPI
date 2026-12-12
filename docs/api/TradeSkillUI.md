# TradeSkillUI

A **profession link** (`|Htrade:...|h[Blacksmithing]|h`) shows the
profession of a player and the recipes that the player knows. The link also
carries the skill rank of the player.

When you click a received link in chat, the profession window opens with
that profession. The window lists the recipes of the linked player. The
difficulty colors use the rank of the linked player. The reagent counts come
from your bags.

While the window shows a profession from a link, the window does not show its
Create, Create All, and count controls. `GetTradeSkillLine` gives the rank of
the linked player. When you open a profession from your spellbook, the window
shows your own profession again.

Enchanting opens in the craft window. The craft window has two functions of
its own: [`GetCraftListLink`](#getcraftlistlink) and
[`IsCraftLinked`](#iscraftlinked). While the craft window shows a link,
`GetCraftName` and `GetCraftDisplaySkillLine` give the linked profession and
rank.

You can link every profession that opens from the spellbook. This includes
Smelting, Poisons, and Beast Training.

The client must know the player who sent the link. If the client does not
know the player, it asks the server for the name. The link opens when the
answer arrives.

A link holds one bit for each recipe of the profession, in the order of the
DBC files. If two clients have different DBC files, the link does not open,
or it shows the wrong recipes.

## `GetTradeSkillListLink()`

Returns the link for your profession in the trade-skill window. The link has
your skill rank and the recipes that you know. When the window is closed, the
function returns nil.

```lua
local link = GetTradeSkillListLink()
-- "|cffffd000|Htrade:9785:300:300:2A6F1:Ug/E...|h[Blacksmithing]|h|r"
ChatFrameEditBox:Insert(link)
```

The trade-skill window has a button next to its title. The button puts this
link in the chat box.

The link has this format:

```
|cffffd000|Htrade:<spellID>:<rank>:<maxRank>:<GUID>:<bits>|h[<profession>]|h|r
```

- `spellID`: the profession spell that opened the window.
- `rank`, `maxRank`: your skill rank and maximum rank, as `GetTradeSkillLine`
  gives them.
- `GUID`: the GUID of your character, in hexadecimal.
- `bits`: the recipes that you know, six recipes for each base64 character.

## `GetCraftListLink()`

Returns the link for your profession in the craft window, for example
Enchanting. When the craft window is closed, the function returns nil. This
function works like
[`GetTradeSkillListLink`](#gettradeskilllistlink). This is a ClassicAPI
extension.

```lua
local link = GetCraftListLink()   -- with Enchanting open
-- "|cffffd000|Htrade:13920:300:300:2A6F1:...|h[Enchanting]|h|r"
```

## `GetTradeSkillRecipeLink(index)`

Returns the link for the recipe in row `index` of the trade-skill window.
The link is an `enchant:` link to the recipe spell, so it carries the
recipe's spell ID. `GetTradeSkillItemLink` links only the item that a
recipe makes. The link text is `<profession>: <recipe>`. If the recipe
has no profession for the player's race and class, the text is the
recipe name only. A header row, or an index outside the list, returns
nothing.

Click the link in chat, or give it to
[`GameTooltip:SetHyperlink`](GameTooltip.md#gametooltipsethyperlinklink), to see the
recipe's spell tooltip.

```lua
-- with Tailoring open, row 2 = Bolt of Linen Cloth
GetTradeSkillRecipeLink(2)   -- "|cffffd000|Henchant:2963|h[Tailoring: Bolt of Linen Cloth]|h|r"
local _, _, spellID = string.find(GetTradeSkillRecipeLink(2), "|Henchant:(%d+)")
```

The Craft window (Enchanting, pet training) already has this in
`GetCraftItemLink`.

## `GetTradeSkillDescription(index)`

Returns the description of the recipe in row `index` of the trade-skill
window. The function fills in the values in the text, such as amounts and
durations, as the spell tooltip does. Most recipes that make an item have
no description. For these recipes, for a header row, and for an index
outside the list, the function returns nil.

```lua
local description = GetTradeSkillDescription(GetTradeSkillSelectionIndex())
if description then
    print(description)
end
```

The Craft window (Enchanting, pet training) already has this in
`GetCraftDescription`.

## `GetTradeSkillTools(index)`

Returns what the recipe in row `index` of the trade-skill window needs near
the player. The values come in pairs: a name, then 1 when the requirement is
met or nil when it is not. The spell focus, for example a Cooking Fire or an
Anvil, is the first pair. The tools, for example a Blacksmith Hammer, come
after it.

The spell-focus flag is 1 only when a matching object is in range of the
player. The range is the same range that the server uses for the cast. If the
client does not show the object, the flag is nil.

While the trade-skill window is open, it reads the flags again every 0.75
seconds. A requirement that is not met shows in red, and the Create buttons
stay disabled.

```lua
local function PrintMissing(...)
    for i = 1, select("#", ...), 2 do
        local name, met = select(i, ...)
        if not met then
            print("Missing: " .. name)
        end
    end
end
PrintMissing(GetTradeSkillTools(GetTradeSkillSelectionIndex()))
```

## `GetCraftSpellFocus(index)`

Returns what the recipe in row `index` of the craft window needs near the
player. The function works like
[`GetTradeSkillTools`](#gettradeskilltoolsindex), and the craft window reads
the flags again in the same way.

## `IsTradeSkillLinked()`

When the trade-skill window shows a profession from a link, the function
returns 1 and the name of the linked player. Otherwise, it returns nil and
nil. If the client does not know the name, the second value is nil.

After the window closes, the function gives the same values until the window
opens again. Addons use this function to keep a linked profession out of the
recipe records of the player.

```lua
local isLinked, playerName = IsTradeSkillLinked()
if not isLinked then
    -- the rows are your own recipes
end
```

## `IsCraftLinked()`

When the craft window shows a profession from a link, the function returns 1
and the name of the linked player. Otherwise, it returns nil and nil. This
function works like [`IsTradeSkillLinked`](#istradeskilllinked). This is a
ClassicAPI extension.

## `TradeSkillOnlyShowMakeable(show)`

When `show` is true, the trade-skill window shows only the recipes that you
have the reagents for. A recipe that needs no reagents always shows. When
`show` is false, the window shows all recipes again. If you give no
argument, the filter turns on.

When the window opens on a different profession, this filter turns off.
After you log out, the filter turns off when the window opens again.

```lua
TradeSkillOnlyShowMakeable(true)
print(GetNumTradeSkills())   -- the rows that you can make, with their headers
```

## `TradeSkillOnlyShowSkillUps(show)`

When `show` is true, the trade-skill window hides the trivial (gray)
recipes. These recipes give no more skill. When `show` is false, the window
shows them again. If you give no argument, the filter turns on.

This filter stays on when the window opens on a different profession.

## `SetTradeSkillItemLevelFilter(minLevel, maxLevel)`

The trade-skill window shows only the recipes whose item has a required level
from `minLevel` to `maxLevel`. A value of 0 sets no limit on that side, so
`0, 0` shows all recipes again. If the client does not have the data of the
item yet, the recipe shows.

When the window opens on a different profession, the range goes back to
`0, 0`. After you log out, the range goes back to `0, 0` when the window
opens again.

```lua
SetTradeSkillItemLevelFilter(20, 30)   -- items for levels 20 to 30
SetTradeSkillItemLevelFilter(0, 0)     -- all recipes
```

## `GetTradeSkillItemLevelFilter()`

Returns the range of the level filter: `minLevel`, then `maxLevel`. A value
of 0 means no limit on that side.

## `SetTradeSkillItemNameFilter(text)`

The trade-skill window shows only the recipes that contain `text`. The
search ignores case. In French, German, Spanish, and Russian clients, it
also ignores accents. A `nil` or empty `text` shows all recipes again.

A recipe matches when `text` is part of one of these:

- the name of the recipe
- the names of its reagents and tools
- the name of its required object, for example "Anvil"
- the description of the recipe
- the stat and resistance lines of its item, for example "+5 Stamina"
- the "Use:", "Equip:", and "Chance on hit:" lines of its item
- the description of its item

If the client does not have the data of an item yet, that item gives no
text. This applies to the item of the recipe and to its reagents and tools.

When the filter changes, the
[`TRADE_SKILL_FILTER_UPDATE`](Events.md#trade_skill_filter_update-event)
event fires. If the new text gives the same filter, the event does not
fire. For example, "Cloth" after "cloth" does not fire it.

When the window opens on a different profession, the filter clears. A
logout also clears it. These two clears do not fire the event.

```lua
-- In the OnTextChanged script of a search box:
SetTradeSkillItemNameFilter(this:GetText())
```

## `GetTradeSkillItemNameFilter()`

Returns the text of the name filter in lowercase, or `nil` when no filter is
set.
