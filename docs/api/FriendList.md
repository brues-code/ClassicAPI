# FriendList

## `C_FriendList.SendWhoQueryByName(name)`

Issues a /who name-filter query for a specific player. Results
go into the who list so a normal `WHO_LIST_UPDATE` +
`GetWhoInfo(i)` flow can read them — no chat output, no
`"Found N players matching..."` system message.

The stock API has `SendWho(query)` and `SetWhoToUI(flag)` only as
separate functions, so addons that want to silently look up a
single player's class/level/zone (e.g. to color an unknown name in
chat) have to manage state, cooldown timing, and friends-panel
suppression themselves. This collapses the invocation half of that
dance to one call with a clean true/false return.

Returns `true` if the query was sent, `false` if any of:

- the name was empty
- the 30-second cooldown is active
- the who system is not ready yet (before login)

A name that is nil or not a string raises a usage error. A `false`
return changes nothing: the call sends no query, sets no pending flag,
and does not extend the cooldown. You can call this function on every
chat line that names an unknown player.

The server controls how often you can send a /who query. On Turtle WoW
(tortoise-wow), it accepts one query every 30 seconds. It drops an
earlier query and sends no answer or error.

The cooldown counts every /who query that the client sends. This
includes a `/who` that the player types and a `SendWho` call from
another addon. A query that the server drops does not start the cooldown
again. The cooldown continues through a `/reload`.

```lua
if C_FriendList.SendWhoQueryByName("Bob") then
    -- query sent; result will arrive via WHO_LIST_UPDATE within ~1s
end
```

This call alone does **not** suppress the friends-panel popup on
response — for that, wrap `FriendsFrame_OnEvent` and gate on
[`C_FriendList.IsWhoQueryPending()`](#c_friendlistiswhoquerypending):

```lua
local original = FriendsFrame_OnEvent
_G.FriendsFrame_OnEvent = function()
    if event == "WHO_LIST_UPDATE" and C_FriendList.IsWhoQueryPending() then
        return
    end
    return original()
end
```

## `C_FriendList.IsWhoQueryPending()`

Returns `true` while a query from
[`SendWhoQueryByName`](#c_friendlistsendwhoquerybynamename) waits for
its answer; otherwise `false`. The flag clears when the answer arrives,
usually after a few hundred ms. If no answer arrives in 10 seconds, the
next /who query of any type clears the flag.

The intended use is gating an addon-side `FriendsFrame_OnEvent`
wrap so the user-issued `/who` window still works while addon-
issued silent queries don't pop the panel — see the example under
`SendWhoQueryByName`.

All addons share one pending flag and one cooldown. If two addons call
`SendWhoQueryByName` close in time, only the first call sends a query.
The second call returns `false`, but the flag is `true` for both addons.
To know if a pending query is yours, keep the return value of your call.

## `C_FriendList.GetNumWhoResults()`

Returns two numbers: how many /who results you can read, and a
server-reported count.

```lua
local shown, serverCount = C_FriendList.GetNumWhoResults()
```

`shown` is the number of entries you can index with
[`GetWhoInfo`](#c_friendlistgetwhoinfoindex). The server caps the list
(50, or 49 on some cores), so `shown` is at most that. Run a `/who` (or
[`SendWhoQueryByName`](#c_friendlistsendwhoquerybynamename)) first to
populate the list.

`serverCount` is the second header value the server sends, and its
meaning depends on the server core:

- Mangos and cmangos derived cores send the number of characters that
  matched your query.
- Turtle WoW (tortoise-wow) sends the whole realm's online population
  when more than 49 players are online, ignoring your filter. Below
  that count it sends the match count.

Do not rely on one meaning across servers. On Turtle it is a live
population counter for any query. On other cores it is a match total.

## `C_FriendList.GetWhoInfo(index)`

Returns a table for the /who result at `index` (1-based), or `nil` when
the index is out of range.

```lua
local info = C_FriendList.GetWhoInfo(1)
-- {
--   fullName = "Nadamage", fullGuildName = "",
--   level = 26, raceStr = "Troll",
--   classStr = "Mage", filename = "MAGE",
--   area = "Hillsbrad Foothills",
-- }
```

Table fields:

- `fullName` — the character name.
- `fullGuildName` — the guild name, or `""` when the player has no
  guild.
- `level` — the character level.
- `raceStr` — localized race name, or `nil` when unknown.
- `classStr` — localized class name, or `nil` when unknown.
- `filename` — locale-independent class token (`"WARRIOR"`, `"MAGE"`,
  …), or `nil` when unknown. This is the key for `RAID_CLASS_COLORS`.
  The stock `GetWhoInfo` does not provide it, which is the main
  reason to use this table form.
- `area` — the zone name.

There is no `gender` field — the /who result stores no sex.

The global `GetWhoInfo(index)` is also kept, which returns positional
values and no class token. This namespaced form returns a table and
adds `filename`.

## `C_FriendList.IsFriend(guid)`

Returns `true` if the player with the given GUID is on your friends
list, `false` if not.

```lua
C_FriendList.IsFriend(UnitGUID("target"))    -- true if the target is a friend
C_FriendList.IsFriend("0x00000000000ABCDE")
```

`guid` is a GUID string — the `"0x…"` form that `UnitGUID` returns.
You can also pass a plain character name, because the friends
list is keyed by name (`AddFriend(name)`).

The check matches the input GUID against the GUID of each friend. The server sends that
GUID for both online and offline friends. As a fallback it also
compares character names, so the answer holds for any friend the
client saw this session.

## `C_FriendList.IsIgnored(token)`

Returns `true` if the player is on your ignore list, `false` if not.

```lua
C_FriendList.IsIgnored("Bob")
C_FriendList.IsIgnored("0x00000000000ABCDE")
```

`token` is a character name or a GUID string. The ignore list stores
GUIDs, not names. A GUID always matches. A name matches only a player
the client has seen this session — the same players `GetIgnoreName` can
name — because the name comes from the client's name cache.

## `C_FriendList.IsIgnoredByGuid(guid)`

Returns `true` if the player with the given GUID is on your ignore
list, `false` if not.

```lua
C_FriendList.IsIgnoredByGuid(UnitGUID("target"))
C_FriendList.IsIgnoredByGuid("0x00000000000ABCDE")
```

`guid` is a GUID string — the `"0x…"` form that `UnitGUID` returns.
This is the exact key the ignore list uses, so it works for every
ignored player.

## `C_FriendList.GetNumFriends()`

Returns the number of players on your friends list. The stock global
`GetNumFriends()` returns the same count — this is the namespaced form.

```lua
C_FriendList.GetNumFriends()   -- e.g. 12
```

## `C_FriendList.GetNumOnlineFriends()`

Returns how many friends on your list are online. This is a subset of
[`GetNumFriends`](#c_friendlistgetnumfriends), which counts online and
offline friends together.

```lua
C_FriendList.GetNumOnlineFriends()   -- e.g. 3
```

There is no stored online count, so the value is the number of friends
whose `connected` flag is set — the same flag
[`GetFriendInfo`](#c_friendlistgetfriendinfoname) reports.

## `C_FriendList.GetFriendInfo(name)`

Returns a `FriendInfo` table for the friend with the given name, or
`nil` if that name is not on your list. The name match is
case-insensitive.

```lua
local info = C_FriendList.GetFriendInfo("Sarahnity")
-- {
--   name = "Sarahnity", connected = true, level = 60,
--   className = "Druid", classFilename = "DRUID", area = "Stratholme",
--   guid = "0x000000003B9CB7BF",
--   afk = false, dnd = false,
--   mobile = false, referAFriend = false, rafLinkType = 0,
-- }
```

Table fields:

- `name` — the friend's character name.
- `connected` — `true` when the friend is online.
- `level` — the friend's level, or `0` when unknown.
- `className` — localized class name, or `nil` when unknown.
- `classFilename` — locale-independent class token (`"WARRIOR"`,
  `"MAGE"`, …), or `nil` when unknown. Present whenever `className`
  is. This is the key for `RAID_CLASS_COLORS` and other class tables,
  so you can color a friend's name without matching the localized
  class name.
- `area` — localized zone name, resolved to the parent zone, or `nil`
  when unknown.
- `guid` — the friend's GUID string.
- `notes` — your note for this friend, or `nil` if none. Set it with
  [`SetFriendNotes`](#c_friendlistsetfriendnotesname-notes).
- `afk` / `dnd` — the friend's status flags.
- `mobile` / `referAFriend` / `rafLinkType` — always `false` / `false`
  / `0`. There is no mobile app, Recruit-A-Friend, or RAF link data.

Notes are a ClassicAPI addition — there is no stock note field. ClassicAPI
persists them per character in
`WTF\Account\<acct>\<realm>\<char>\ClassicAPI_FriendNotes.txt`, local to
this client (not stored on the server, not shared with other machines).

## `C_FriendList.GetFriendInfoByIndex(index)`

The same `FriendInfo` table, addressed by a 1-based list index instead
of a name. Returns `nil` for an index below 1 or above
[`GetNumFriends`](#c_friendlistgetnumfriends).

```lua
for i = 1, C_FriendList.GetNumFriends() do
    local info = C_FriendList.GetFriendInfoByIndex(i)
    print(info.name, info.connected, info.className, info.area)
end
```

See [`C_FriendList.GetFriendInfo`](#c_friendlistgetfriendinfoname) for
the field list.

## `C_FriendList.SetFriendNotes(name, notes)`

Sets your note for the friend with the given name. Pass an empty string
or `nil` to clear it. There is no return value, and the name must
already be on your friends list.

```lua
C_FriendList.SetFriendNotes("Sarahnity", "raid healer")
C_FriendList.SetFriendNotes("Sarahnity", "")   -- clears the note
```

The note is stored client-side and read back through the `notes` field
of [`GetFriendInfo`](#c_friendlistgetfriendinfoname). Setting a note
fires `FRIENDLIST_UPDATE` so the friends UI and note-aware addons
refresh. See the persistence note under `GetFriendInfo`.

## `C_FriendList.SetFriendNotesByIndex(index, notes)`

The same as
[`SetFriendNotes`](#c_friendlistsetfriendnotesname-notes), addressed by
a 1-based list index instead of a name. An out-of-range index does
nothing.

```lua
C_FriendList.SetFriendNotesByIndex(1, "tank")
```

## `AddOrRemoveFriend(name[, notes])`

If a friend has the name `name`, removes that friend. If not, adds `name`
as a friend. The name compare ignores case. When `name` is not a string,
the function does nothing.

When the function adds a friend, it keeps `notes` as the note of that
friend. The note is set when the server adds the friend. If the server
does not add the friend, the note is discarded at logout.

```lua
AddOrRemoveFriend(UnitName("target"), "met in Stranglethorn")
```
