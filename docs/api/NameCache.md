# NameCache

GUID-keyed cache of player names and classes. The game keeps in memory
every player name that the server sends, and empties that cache each
time you enter the world. `GetPlayerInfoByGUID` reads it. An opt-in
**persistent** cache survives `/reload` and full client restarts.

**`C_PlayerCache.SetEnabled`** turns on the on-disk cache. It is off
by default. Without it, the functions read only the game's in-memory
cache.

Three sources feed the cache when it is on:

1. **Name-query responses.** Every player name that the server sends
   is copied to the cache. This covers chat,
   group and raid sync, guild updates, and every player you can
   see — anything the engine queries a name for.
2. **`C_PlayerCache.RememberPlayer`** (no-op when the cache is off).
   Lets addons add sources the engine never sees, such as `/who`
   results.
3. **Import on enable.** When you turn the cache on, it copies
   every player the engine already knows from this session.

When a player gets a new name, the server tells every client that is
online. The cache then forgets the old name. If you were offline
during the rename, the cache keeps the old name until the game gets
the player's name again.

Storage:

- `WTF\Account\<account>\ClassicAPI.txt` — account-level settings
  (`PersistentNameCacheEnabled`). The opt-in toggle stays
  per-account.
- `WTF\ClassicAPI\NameCache-<realm>@<realmList>.txt` — one cache
  file for each realm, **shared across every account on the same
  server**. The file name has the realm name and the realmlist
  address, so two private servers with the same realm name do not
  share a file. Alts on different accounts use the same file. Each
  line is one player: the GUID, the name, the realm, the class, the
  race, and the sex, with tabs between them. The realm is empty for a
  player on your realm. You can edit the file by hand. If you used
  the cache before, the old file
  (`WTF\ClassicAPI\<realmList>\<realm>\ClassicAPI_NameCache.txt`) is
  copied into the new file the first time you log in to that realm.
  The old file and its empty folders are deleted after the new file
  is saved.

## `GetPlayerInfoByGUID(guid)`

Returns
`localizedClass, englishClass, localizedRace, englishRace, sex, name, realm`
for a player GUID the engine has cached, or `nil` on a cache miss.

```lua
local _, class, _, race, sex, name = GetPlayerInfoByGUID(UnitGUID("target"))
-- e.g. "WARRIOR", "NightElf", 2, "Sylphir"

GetPlayerInfoByGUID("0x0000000000000777")  -- same shape for a literal GUID
```

`guid` is the `"0xHHHHHHHHLLLLLLLL"` string returned by `UnitGUID`.
Bare 8-hex `"0xLLLLLLLL"` (hi-dword zero) is also accepted.

Returns:

| 1 `localizedClass` | `"Warrior"` / `"Krieger"` etc. — from `ChrClasses.dbc` indexed by locale. |
| 2 `englishClass`   | `"WARRIOR"` (uppercase tag, the same value `UnitClass` returns as its 2nd return) — `ChrClasses.dbc` filename field. |
| 3 `localizedRace`  | `"Human"` / `"Mensch"` / `"Humain"` etc. — from `ChrRaces.dbc` indexed by locale. |
| 4 `englishRace`    | `"Human"`, `"Orc"`, `"Dwarf"`, `"NightElf"`, `"Scourge"` (the filename for what addons call Undead), `"Tauren"`, `"Gnome"`, `"Troll"` — from `ChrRaces.dbc` filename field. |
| 5 `sex`            | `2` = male, `3` = female. Matches `UnitSex` convention. |
| 6 `name`           | Character name. |
| 7 `realm`          | The realm that the server sends with the player's name, or `""` when the server sends no realm. |

**Cache coverage**: the game adds an entry each time the server sends
a player's name. Anything the client has already seen
populates the cache: chat (whispers, says, party chat), raid/group
events, guild updates, visible objects (target, party, raid in
zone).

**Server query**: if the game's cache does not have the player,
`GetPlayerInfoByGUID` asks the server for the name of the player.
That call returns `nil`, or the entry from the persistent cache (see
below). A later call returns the player after the server answers.
The game sends only one query for each player. Thus, you can call the
function in each frame. If the server does not know the GUID, the
function always returns `nil`.

**Persistent fallback**: when
[`C_PlayerCache.SetEnabled(true)`](#c_playercachesetenabledenabled)
has been opted into, a per-realm on-disk cache extends coverage
across sessions. If the in-memory cache does not have the player,
`GetPlayerInfoByGUID` uses the persistent cache. It returns `name`,
`realm`, `class`, `race`, and `sex` from storage.
Returns `nil` only when both the in-memory and persistent caches miss.

## `UnitNameFromGUID(guid)`

Returns `name, realm` for the player identified by `guid`, or `nil`
if no player with that GUID has been encountered yet.

It tries four sources in order:

1. The object manager — any currently-synced unit (a player you can
   see, your target, a party or raid member, an NPC in range).
2. Your friends list — it keeps name and GUID for online and offline
   friends, so a friend resolves even when not synced and never seen
   in chat. Always on.
3. The in-memory name cache — every player name that the client got in
   this session, in range or not.
4. The persistent on-disk name cache, when you have enabled it.

```lua
local name, realm = UnitNameFromGUID(UnitGUID("target"))
if name then
    ChatFrame1:AddMessage("Target: " .. name)
end

-- Resolving a chat link
local name, realm = UnitNameFromGUID("0x0000000000000777")
```

`realm` is the realm that the server sends with the player's name.
It is `""` when the server sends no realm, and when the name comes
from your friends list. It is never `nil`, so you can test
`realm == ""`.

If no source has the player, `UnitNameFromGUID` asks the server for
the name of the player and returns `nil`. A later call returns the
name after the server answers. The game sends only one query for each
player. Thus, you can call the function in each frame.

## `C_PlayerCache.GetPlayerInfoByName(name)`

Returns
`localizedClass, englishClass, localizedRace, englishRace, sex, name, realm, guid`
for a player, or `nil` if the name is not known. Use it when you have a
player's name but not the GUID. For example, a system message names a
player in its text, and its `arg12` is `""`.

```lua
local _, class, _, race, _, _, _, guid = C_PlayerCache.GetPlayerInfoByName("Gedwyr")
-- "MAGE", "Human", "0x000000003B9ADAA7"

C_PlayerCache.GetPlayerInfoByName("NeverSeen")  -- nil (not known)
```

The function looks for the name in this order:

1. Your party and raid members. This includes members that are out of
   range or in a different zone.
2. Players near you.
3. Your friends list, including offline friends.
4. Players the game knows by name in this session. For example, players
   who sent a chat message, were in your group, or were near you. The game
   forgets these players when you log out.
5. The persistent NameCache, if you enabled it with
   `C_PlayerCache.SetEnabled(true)`.

Steps 1–4 work when the persistent NameCache is off.

The name must be the full name. Case does not matter (`"gedwyr"`
finds `"Gedwyr"`). A name without a realm finds a player on your
realm. For a player from a different realm, pass `"Name-Realm"`, the
form that chat events give for the sender. Spaces in the realm name
do not matter. For a `"Name-Realm"` name, the function uses only
steps 4 and 5. The `name` return is the name as the server stores
it, without the realm, not the text you passed in.

The function only finds players, never NPCs. It does not send a query
to the server.

Returns (vs. `GetPlayerInfoByGUID`):

| Slot | Value | Notes |
|------|-------|-------|
| 1–7  | same as `GetPlayerInfoByGUID` | see above |
| 8    | `guid` | `"0xHHHHHHHHLLLLLLLL"` — the player's full GUID, so you can pass it to GUID-keyed functions. `GetPlayerInfoByGUID` does not return it, because you already have it. |

## `C_PlayerCache.RememberPlayer(guid, name, classToken)`

Adds a `(guid → name, classID, raceID, sex)` entry to the persistent
name cache. The game adds players to the cache when it learns about them
through chat, your group, your guild, or nearby units. This call is for the
other sources that addons collect players from, such as `/who` results,
mouseover, and target snapshots.

```
C_PlayerCache.RememberPlayer(guid, name, classToken [, raceToken [, sex]])
```

Returns `true` on success. Returns `false` when the persistent cache is
off, or when `guid` or `name` is not valid. When the cache is on, a
missing `guid`, `name`, or `classToken` raises an error.

When the game already has the player's data from the server in this
session, the call keeps the server's data. It still returns `true`.

- `guid` — `"0xHHHHHHHHLLLLLLLL"` string (same format `UnitGUID`
  returns). 8-hex `"0xLLLLLLLL"` is also accepted (hi-dword zero).
- `name` — the name of a player on your realm, or `"Name-Realm"` for
  a player from a different realm. Names in any language work, for
  example Chinese. The cache keeps at most 47 bytes of a name (15
  Chinese characters) and never cuts a character in two. Tabs and
  line breaks are removed.
- `classToken` — uppercase token like `"WARRIOR"`, `"MAGE"`. Looked
  up against `ChrClasses.dbc` filename field, case-insensitive.
  Passing an unknown token keeps the entry's prior class (so a
  name-only sighting doesn't erase good class data).
- `raceToken` *(optional)* — uppercase token like `"NIGHTELF"`,
  `"SCOURGE"` (the filename for Undead). Same resolution as
  classToken, against `ChrRaces.dbc`. Omitted/unknown → leaves
  prior race alone.
- `sex` *(optional)* — `0` (male) or `1` (female). `UnitSex`
  uses `2`/`3`; pass `UnitSex - 2` if you're forwarding
  that value. Omitted/`0` → leaves prior sex alone (so this call
  can't be used to flip a stored value back to male). The server's
  data replaces the stored value the next time the game gets the
  player's name.

```lua
-- Harvest /who results into the persistent cache
local function OnWhoUpdate()
    for i = 1, GetNumWhoResults() do
        local name, _, _, _, class, _, _, _, _, _, _, sex = GetWhoInfo(i)
        -- class/race come back localized from GetWhoInfo; the
        -- locale-token tables in pfUI/AceLocale handle the
        -- inverse mapping. RememberPlayer expects engine tokens
        -- ("WARRIOR" etc.).
    end
end
```

Each non-zero field is updated on the existing entry; zeros are
treated as "caller doesn't know" and preserve prior real data. A
`name`-only update (classToken passed but unknown) refreshes the
name without erasing class.

The "deleted character recreated with same name, different class"
collision case that name-keyed caches suffer from doesn't apply
here: GUIDs are permanent for the life of a character, so
the new character has a different GUID and replaces the old
character's entry.

## `C_PlayerCache.SetEnabled(enabled)`

Opts into (or out of) the persistent name cache. `enabled` is a
boolean (numeric `0`/`1` also accepted). Persists to
`WTF\Account\<account>\ClassicAPI.txt` as
`PersistentNameCacheEnabled=1`/`0`, so the choice survives
client restarts.

When enabled:

- Every player name that the server sends is also
  written to `WTF\ClassicAPI\NameCache-<realm>@<realmList>.txt`.
- Lua-side `C_PlayerCache.RememberPlayer` calls become effective
  (they're no-ops when the cache is disabled).
- `GetPlayerInfoByGUID` gains the cross-session fallback path
  documented above.
- Every player the engine already knows from this session is
  copied to the cache.

When disabled, the on-disk file is left in place (re-enabling later
restores the prior contents); future writes are simply suppressed.

```lua
C_PlayerCache.SetEnabled(true)
```

Returns nothing.

## `C_PlayerCache.IsEnabled()`

Returns the current state of the persistent name cache as a
boolean. `false` until
[`SetEnabled`](#c_playercachesetenabledenabled)
has been called (or its prior call survived in the on-disk settings
file).

```lua
if C_PlayerCache.IsEnabled() then
    -- persistent fallback is active for GetPlayerInfoByGUID
end
```
