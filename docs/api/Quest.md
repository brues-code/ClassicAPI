# Quest

## `C_QuestLog.GetInfo(questLogIndex)`

Returns a `QuestInfo` table for one row of the quest log, or `nil` if the
index is not a row of the log. The index counts headers, the same as
`GetQuestLogTitle(index)`.

| Field | Value |
|-------|-------|
| `title` | Quest name. For a header row, the header text. |
| `questLogIndex` | The index you gave. |
| `questID` | The quest ID. `0` for a header row. |
| `level`, `difficultyLevel` | Quest level. |
| `suggestedGroup` | Always `0`. The server does not send it. |
| `frequency` | Always `Enum.QuestFrequency.Default`. |
| `isHeader` | `true` for a header row. |
| `isCollapsed` | `true` for a collapsed header row. |
| `questClassification` | Always `Enum.QuestClassification.Normal`. |
| `readyForTranslation` | Always `true`. |
| all other boolean fields | Always `false`. |
| `campaignID`, `headerSortKey` | Always `nil`. |

The table does not show if the quest is complete. Use
`C_QuestLog.GetQuestLogTitle` for that.

```lua
for i = 1, GetNumQuestLogEntries() do
    local info = C_QuestLog.GetInfo(i)
    if info and not info.isHeader then
        print(info.questID, info.title, info.level)
    end
end
```

## `C_QuestLog.GetQuestLogTitle(questLogIndex)`

```lua
title, level, suggestedGroup, isHeader, isCollapsed, isComplete, frequency,
questID, startEvent, displayQuestID, isOnMap, hasLocalPOI, isTask, isBounty,
isStory, isHidden, isScaling = C_QuestLog.GetQuestLogTitle(questLogIndex)
```

Returns the same row data as `C_QuestLog.GetInfo`, as a list of values.
Returns nothing if the index is not a row of the log.

- `isHeader` and `isCollapsed` are `true` or `false`.
- `isComplete` is `1` when the objectives are done, `-1` when the quest
  failed, and `nil` for all other cases.
- `suggestedGroup` is always `0`. `frequency` is always
  `Enum.QuestFrequency.Default`. `questID` is `0` for a header row.
- `startEvent` and all values after `questID` are always `false`.

The third value is `suggestedGroup`, not the quest tag. The global
`GetQuestLogTitle(index)` still returns the tag (`"Elite"`, `"Dungeon"`, …)
in its third value.

## `C_QuestLog.GetQuestIDForLogIndex(index)`

Returns the questID (Quest.dbc row ID) for the entry at the given 1-based
quest log index. The stock `GetQuestLogTitle` doesn't return it.

- Returns the questID for real quests.
- Returns `0` for header rows (zone / category dividers).
- Returns `nil` if the index is out of range.

```lua
for i = 1, GetNumQuestLogEntries() do
    local title, level, questTag, isHeader, isCollapsed, isComplete
        = GetQuestLogTitle(i)
    local questID = C_QuestLog.GetQuestIDForLogIndex(i)  -- 0 for headers
    -- ...
end
```

## `C_QuestLog.GetLogIndexForQuestID(questID)`

The inverse of `GetQuestIDForLogIndex`: returns the 1-based quest log index
of `questID`, or `nil` if the quest isn't in the log. The index spans the
full entry list (headers included), so it can be passed straight to
`GetQuestLogTitle(index)` / `GetQuestLogLeaderBoardID(...)` and the other
index-based quest-log accessors.

```lua
local index = C_QuestLog.GetLogIndexForQuestID(questID)
if index then
    local title = GetQuestLogTitle(index)
    -- ...
end
```

## `C_QuestLog.GetHeaderIndexForQuest(questID)`

Returns the 1-based log index of the collapsible **header** (zone /
`"Dungeon"` / class-sort category, …) that `questID` sits under, or `nil` if
the quest isn't in the log. The quest log is laid out header-then-its-quests,
so this locates the quest and walks back to the nearest preceding header row.
Pass the result to `GetQuestLogTitle(headerIndex)` for the category name.

```lua
local headerIndex = C_QuestLog.GetHeaderIndexForQuest(questID)
if headerIndex then
    local zone = GetQuestLogTitle(headerIndex)  -- e.g. "Westfall"
end
```

## `C_QuestLog.RequestLoadQuestByID(questID)`

Asks the game to fetch the static data for `questID` (title, description,
objectives, reward text) from the server if not already cached. Returns no
values — fire-and-forget.

Fires `QUEST_DATA_LOAD_RESULT(questID, success)` when the data lands in the
cache. Synchronously fired when the data was already cached
(so polling code paths still work), asynchronously fired after the server
answers when the data was not cached.

> **`success` is `true` or `false`,** as for `ITEM_DATA_LOAD_RESULT`
> and `GET_ITEM_INFO_RECEIVED`.

> **Server limitation:** for *invalid* questIDs (ones the server doesn't
> have), the server silently drops the query — it doesn't send a
> "not found" response packet. As a result, `QUEST_DATA_LOAD_RESULT` does
> not fire for these questIDs. If an addon must handle "request timed
> out", use a timer in the addon.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("QUEST_DATA_LOAD_RESULT")
f:SetScript("OnEvent", function()
    -- the event payload is in the `arg1`, `arg2`, ... globals
    if event == "QUEST_DATA_LOAD_RESULT" and arg2 == 1 then
        local questID = arg1
        -- title/description/objectives are now in the engine's quest cache
    end
end)
C_QuestLog.RequestLoadQuestByID(2)
```

## `C_QuestLog.IsOnQuest(questID)`

Returns `true` if `questID` is currently in the player's quest log
(either still in progress or ready to turn in — both states live in
the log). Returns `false` for invalid input (non-positive, non-number,
or simply not in the log).

```lua
if C_QuestLog.IsOnQuest(215) then
    -- player has "Jungle Secrets" accepted
end
```

Cheaper than the stock `IsUnitOnQuest(logIndex, unit)`, which
requires the addon to walk the log to find the matching index first
and resolves a unit token even when the answer is just about the
player. Same answer in a single call.

## `C_QuestLog.IsUnitOnQuest(unit, questID)`

Returns `true` if the unit has `questID` in their quest list. Arg order
is `unit` first, `questID` second — and questID-keyed rather
than log-index-keyed like the stock `IsUnitOnQuest(logIndex, unit)`.

```lua
if C_QuestLog.IsUnitOnQuest("party1", 215) then
    -- partymate is also on Jungle Secrets
end
```

For `unit == "player"` equivalent to
[`C_QuestLog.IsOnQuest(questID)`](#c_questlogisonquestquestid). For
other tokens (party/raid members, target), the unit must be near you.
The client gets the quest list of another player only while that player
is near you. Returns `false` for NPCs, units out of
range, and units that haven't synced their quest list yet.

Returns `false` (no Lua error) for invalid input: non-string unit,
non-number / non-positive questID, unresolvable token, or unit that's
not player-controlled (i.e., a creature).

## `C_QuestLog.GetTitleForQuestID(questID)`

Returns the title (string) for `questID` from the quest cache, or `nil` if the data isn't loaded. Doesn't require the quest to be
in the player's quest log — works for any questID once its data has been
fetched. Header rows are excluded (their titles live in `QuestSort.dbc`,
not in this cache); for those you'd use the existing `GetQuestLogTitle`.

The cache is populated lazily — by the game when
the player has the quest, or explicitly by
`C_QuestLog.RequestLoadQuestByID`. If the title isn't there yet, queue a
load and read on the event:

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("QUEST_DATA_LOAD_RESULT")
f:SetScript("OnEvent", function()
    if event == "QUEST_DATA_LOAD_RESULT" and arg2 == 1 then
        local title = C_QuestLog.GetTitleForQuestID(arg1)
        if title then
            -- title is now available
        end
    end
end)
C_QuestLog.RequestLoadQuestByID(215)
```

## `C_QuestLog.GetQuestDetails(questID)`

Returns a table with the static quest data for `questID` from the
quest cache, or `nil` if the data isn't
loaded. One round-trip alternative to calling
`GetTitleForQuestID` / `GetQuestLogRewardMoney` / etc. across each of
its individual accessors. Quest-helper-style addons that want
structured data per quest are the primary consumers.

Like `GetTitleForQuestID`, this is a pure cache probe — pair it with
`C_QuestLog.RequestLoadQuestByID` and listen for
`QUEST_DATA_LOAD_RESULT` if the quest isn't already cached.

### Returned table

| Field | Type | Notes |
|-------|------|-------|
| `questID` | number | Echo of the input. |
| `title` | string | Locale-applied. |
| `level` | number | Quest level from the static record. |
| `questType` | string \| absent | Localized tag string — `"Elite"`, `"Group"`, `"PvP"`, `"Dungeon"`, `"Raid"` — sourced from `QuestInfo.dbc`. Field is omitted for plain quests with no tag. |
| `rewardMoney` | number | Reward copper. `0` if the quest *requires* money instead. |
| `requiredMoney` | number | Copper the player must hand in to complete (e.g. quartermaster contributions). `0` for quests with no money requirement. |
| `rewardMoneyAtMaxLevel` | number | The level-60 reward bonus. Added to `rewardMoney` when the player is level 60; populated even on low-level quests. |
| `rewardSpellID` | number | `spellID` of a spell *taught* on completion (e.g. profession recipes), or `0` for no learned spell reward. |
| `srcItemID` | number | `itemID` the questgiver hands the player on accept (e.g. the sigil in *"Verdant Sigil"* — given on accept, read by the player, then turned back in). `0` = no source item. Same as the quest's `requirements[].id` for "give-then-return" quests. |
| `questFlags` | number | Raw `QUEST_FLAGS_*` bitfield. Only bit `0x08` (sharable) has a known meaning. |
| `isSharable` | boolean | Convenience extraction of bit `0x08` from `questFlags`. |
| `description` | string | The questgiver's narrative text. Raw — printf-style `$N` (player name), `$C` (class), `$R` (race) tokens are **not** substituted; use `string.gsub` if you need runtime values. |
| `objectives` | string | The "what you must do" summary text, same raw / un-substituted format as `description`. |
| `endText` | string | The end text of the quest, in the raw format of `description`. Most quests have no end text, and the string is empty. |
| `poi` | table \| absent | Point-of-interest marker (`{mapID, x, y, opt}`). Set on quests with a server-supplied "go here" location; omitted when `mapID == 0`. |
| `rewardItems` | array of `{id, count}` | Items the quest gives unconditionally on turn-in. Empty when there are no fixed rewards. |
| `choiceItems` | array of `{id, count}` | "Pick one" reward items. Empty when none. |
| `requirements` | array of `{kind, id, count, text}` | Objectives. `kind` is `"monster"` (creature), `"object"` (gameobject), or `"item"` (collect / interact). `text` is the questgiver's per-objective override (e.g. `"Investigate the cave"` instead of the auto-generated `"Mor'shan Bear: 0/8"`); empty string means use the auto-format. Item objectives always have an empty `text`. Order: NPC/GO objectives first, then item objectives, both 1-indexed. Only non-empty slots included. |

> **Not included** — race, class, skill, time limit, and suggested-player count. The server does not send these fields to the client. The server enforces them and filters quests before it sends them. Thus the client only sees quests that the player can accept. **Addons that need that data must source it from an external scraped database** like pfQuest's.
>
> **Field reliability:** the `poi` field is not tested. No tested quest has a `poi` value.

XP rewards aren't exposed — there is no `GetQuestLogRewardXP`.
The server does not send the XP reward to the client. The server
calculates the XP at turn-in from level-scaling tables.

### Example

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("QUEST_DATA_LOAD_RESULT")
f:SetScript("OnEvent", function()
    if event == "QUEST_DATA_LOAD_RESULT" and arg2 == 1 then
        local d = C_QuestLog.GetQuestDetails(arg1)
        if d then
            print(d.title, "level", d.level, d.questType or "(no tag)")
            for _, r in ipairs(d.requirements) do
                print("  -", r.kind, r.id, "x", r.count)
            end
        end
    end
end)
C_QuestLog.RequestLoadQuestByID(1467)
```

Sample output for quest 1467 (`"Reagents for Reclaimers Inc."`):

```
Reagents for Reclaimers Inc.  level 40  (no tag)
  - item 6253 x 1
```

with `d.choiceItems = {{id=6793, count=1}, {id=6794, count=1}}`,
`d.rewardMoney = 3500`, `d.rewardMoneyAtMaxLevel = 1920`, etc.

## `C_QuestLog.GetQuestDialogInfo()`

Returns a table with the data of the open quest dialog, or `nil` when
there is no active quest session. The quest-frame counterpart of
`GetQuestDetails(questID)`, which reads the *static quest cache* instead.
This reads the current panel, including the quest ID and source GUID
sent by the server, with no cache lookup or server query. The text is
already expanded for the active player.

### Returned table

| Field | Type | Notes |
|-------|------|-------|
| `questID` | number \| absent | ID of the quest in the open dialog; omitted for a greeting. |
| `questGiverGUID` | WOWGUID | Source GUID, in the same `"0x"` hex format as `UnitGUID`. May be a creature, game object, item or sharing player, not necessarily the current target. |
| `panelType` | number | `0` greeting, `1` details, `2` progress, `3` reward. |
| `title` | string \| absent | Title shown in the quest frame; omitted for a greeting. |
| `text` | string | Current panel's greeting, details, progress or reward text, with tokens such as `$N` replaced. |
| `objectives` | string \| absent | Expanded objectives text; details only. |
| `rewardMoney` | number \| absent | Reward copper, 0 for none; details / reward. |
| `requiredMoney` | number \| absent | Copper the player must hand in, 0 for none; details / progress / reward. Same value as `GetQuestMoneyToGet`. |
| `rewardSpellID` | number \| absent | Reward spell ID, 0 for none; details / reward. |
| `rewardItems` | array of `{id, count}` \| absent | Fixed rewards; details / reward. |
| `choiceItems` | array of `{id, count}` \| absent | "Pick one" rewards; details / reward. |
| `requiredItems` | array of `{id, count}` \| absent | Items to hand in; progress only. |
| `isCompletable` | boolean \| absent | Result of the native `IsQuestCompletable()` as a boolean; progress only. |

The item arrays use the same shape as `GetQuestDetails`, are 1-indexed,
and are empty when there are no items. Only nonzero item IDs are
included, even when the display ID is missing. Thus `#requiredItems`
can differ from `GetNumQuestItems()` (which counts by display ID).
`isCompletable` is the stock client predicate, not a guarantee that the
server will accept the turn-in.

Call during `QUEST_GREETING`, `QUEST_DETAIL`, `QUEST_PROGRESS` or
`QUEST_COMPLETE`. The greeting returns just the source GUID, panel kind
and text, not an individual quest ID. The available / active quest lists
are available through `C_GossipInfo.GetAvailableQuests` /
`GetActiveQuests`. Ordinary gossip and the separate party confirmation
dialog are not covered. The getter returns nil after the quest session
closes; save the data before then if needed.

### Example

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("QUEST_GREETING")
f:RegisterEvent("QUEST_DETAIL")
f:RegisterEvent("QUEST_PROGRESS")
f:RegisterEvent("QUEST_COMPLETE")
f:SetScript("OnEvent", function()
    local d = C_QuestLog.GetQuestDialogInfo()
    if d then
        print(d.questGiverGUID, d.panelType, d.questID or 0)
        print(d.text)
    end
end)
```

## `C_QuestLog.GetNumQuestObjectives(questID)`

The number of objectives the quest log shows for the quest: the same
number `GetNumQuestLeaderBoards` returns when the quest is in the log, and
the range of indices `GetQuestLogLeaderBoard` and
`GetQuestLogLeaderBoardID` accept. The count includes the quest's event
line and its reputation objective. It does not include the item the
quest giver gives on accept. Because of this, the count can differ from
the length of `GetQuestDetails(questID).requirements`.

The value is read from the quest cache with **no Lua tables or strings
materialized**. Returns `nil` when the quest isn't cached (same contract
as `GetQuestDetails`).

```lua
local n = C_QuestLog.GetNumQuestObjectives(questID)
```

Use this instead of `GetQuestDetails` when only the count matters —
e.g. bounds-checking authored objective indices across every step of a
guide at load time. `GetQuestDetails` copies the quest's description /
objectives / completion text into Lua strings and builds ~20 table
fields per call; harmless one at a time, but a login-path loop over
hundreds of cached quests can put real pressure on the
fixed-size Lua memory pool. This accessor costs a few dozen byte reads
regardless of cache temperature.

## `C_QuestLog.IsQuestDataCachedByID(questID)`

Returns `true` if the quest's static data is currently in the
client-side quest cache, `false` otherwise. Pure cache probe — no
server query, no side effects. Pair with
`C_QuestLog.RequestLoadQuestByID` when you need to ensure the data
is loaded before checking.

Returns `false` (not error) for invalid input — non-number,
non-positive, or non-existent questIDs all yield `false`, matching
the `C_Item.IsItemDataCachedByID` shape.

```lua
if not C_QuestLog.IsQuestDataCachedByID(questID) then
    C_QuestLog.RequestLoadQuestByID(questID)
    -- listen for QUEST_DATA_LOAD_RESULT, or re-check on a timer
end
```

## `GetQuestLogLeaderBoardID(objectiveIndex [, questIndex])`

Companion to the stock `GetQuestLogLeaderBoard` — returns `(id, kind)`
for the same objective the existing call formats text for. `id` is
always positive; `kind` is one of `"monster"`,
`"object"`, or `"item"`. Returns nothing for: out-of-range
`objectiveIndex`, header rows, quests whose static data hasn't been
cached yet, or event-text-only objectives that have no entry ID.

The arguments are the same as for the stock `GetQuestLogLeaderBoard`,
which also accepts a second argument: with `questIndex` provided, looks up the entry at
that 1-based quest-log slot; without it, falls back to whichever
quest is currently selected via `SelectQuestLogEntry`.

```lua
-- Selected quest path (pairs with GetQuestLogLeaderBoard's selected mode)
SelectQuestLogEntry(13)
local text, kind, done = GetQuestLogLeaderBoard(1)
local id              = GetQuestLogLeaderBoardID(1)
-- text = "Young Stranglethorn Tiger slain: 4/10"
-- kind = "monster"
-- id   = 2630   (the creature template / entry)

-- Explicit-quest path
local text, kind = GetQuestLogLeaderBoard(1, 13)
local id, k2     = GetQuestLogLeaderBoardID(1, 13)
-- kind == k2 always
```

The ID is the same key `creaturecache.wdb` / `gameobjectcache.wdb` /
`itemcache.wdb` use, so cross-referencing against the existing item
or creature caches is direct — no localized-text parsing required.

Why not just expose this on `GetQuestLogLeaderBoard` itself? Modifying
the existing return tuple would silently break addons that
destructure positionally (`local text, type, done = GetQuestLogLeaderBoard(...)`).
A separate function keeps the existing call wire-compatible.

The 1-based `objectiveIndex` counts creature and game object objectives
first, then item objectives. It counts only objectives that exist.

## `GetQuestLogCompletionText([questLogIndex])`

Returns the text that the quest log shows when a quest is ready to turn
in. The text is the quest objectives. Tokens such as `$N` (player name)
and `$C` (class) are replaced, as in the quest log.

- `questLogIndex` is the 1-based index in the quest log. Without it, the
  function uses the selected quest.
- The function returns nothing for a header row or an index that is out
  of range.
- The function returns nothing until the quest data is in the cache. It
  does not request the data. Use `C_QuestLog.RequestLoadQuestByID` for that.

```lua
SelectQuestLogEntry(2)
print(GetQuestLogCompletionText())
-- "Kill 12 Kobold Laborers, then return to Marshal McBride at Northshire Abbey."
```

## Completed quests

The functions in this group give the quests that the character has
completed. They exist only on a Turtle WoW client, or on a client that is
built on it. On other clients, they are not defined.

The server keeps the list of completed quests. The client gets a copy of
the list at these times:

- At each login, a short time after `PLAYER_ENTERING_WORLD`. Until then,
  the list is empty.
- After each `QueryQuestsCompleted` call.
- After each quest turn-in.
- When an addon sends the `.queststatuses` chat command.

Each copy replaces the list, and then `QUEST_QUERY_COMPLETE` fires.

The list does not include repeatable quests. When you turn in a quest, the
quest goes into the list before `QUEST_TURNED_IN` fires. A repeatable quest
stays in the list until the next copy arrives.

The list stays after `/reload`. The server sends the copy as
`CHAT_MSG_ADDON` messages with the prefix `TWQUEST`, so other addons also
see these messages.

## `QueryQuestsCompleted()`

Turtle WoW only (see [Completed quests](#completed-quests)). Sends a
request for the list of completed quests to the server, and returns at
once. When the list arrives, `QUEST_QUERY_COMPLETE` fires.

Each call sends a request. If the server does not answer, the event does
not fire. For example, the server ignores a request that it gets during the
loading screen of a teleport.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("QUEST_QUERY_COMPLETE")
f:SetScript("OnEvent", function()
    local completed = GetQuestsCompleted()
    -- completed[questID] is true for each completed quest
end)
QueryQuestsCompleted()
```

## `GetQuestsCompleted([questTable])`

Turtle WoW only (see [Completed quests](#completed-quests)). Returns a
table in which the key of each completed quest is its quest ID and the
value is `true`.

- If you give `questTable`, the function adds the quests to that table and
  returns it.
- If you do not give a table, the function returns a new table.

The function returns the list that the client has now. It does not send a
request.

```lua
if GetQuestsCompleted()[4813] then
    -- The Fragments Within is complete
end
```

## `C_QuestLog.IsQuestFlaggedCompleted(questID)`

Turtle WoW only (see [Completed quests](#completed-quests)). Returns `true`
if the quest is in the list of completed quests, and `false` if not. Until
the list arrives after login, the function returns `false` for all quests.

## `C_QuestLog.GetAllCompletedQuestIDs()`

Turtle WoW only (see [Completed quests](#completed-quests)). Returns an
array of the completed quest IDs, from the lowest ID to the highest.

## A turn-in always prints "*quest* completed."

Every quest turn-in puts `ERR_QUEST_COMPLETE_S` ("Bashal'Aran completed.")
in chat as a `CHAT_MSG_SYSTEM` line, with its sound. Usually the line
comes before the experience and money lines, and `QUEST_TURNED_IN`
follows it. If the client does not yet have the quest's data, the line
comes when the data arrives: after the experience and money lines, and
after `QUEST_TURNED_IN`. Do not depend on the order.

The line also prints for a quest that has a next quest in its chain.
Thus addons that follow turn-ins through the line, such as Zygor Guides
Viewer 2.0, see each quest in a chain.

```lua
local pattern = "^" .. string.gsub(ERR_QUEST_COMPLETE_S, "%%s", "(.+)")
local f = CreateFrame("Frame")
f:RegisterEvent("CHAT_MSG_SYSTEM")
f:SetScript("OnEvent", function()
    local _, _, title = string.find(arg1, pattern)
    if title then
        -- title was just turned in, chain quests included
    end
end)
```
