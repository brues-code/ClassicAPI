// This file is part of ClassicAPI.
//
// ClassicAPI is free software: you can redistribute it and/or modify it under the terms
// of the GNU General Public License as published by the Free Software Foundation, either
// version 3 of the License, or (at your option) any later version.
//
// ClassicAPI is distributed in the hope that it will be useful, but WITHOUT ANY
// WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR
// PURPOSE. See the GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License along with
// ClassicAPI. If not, see <https://www.gnu.org/licenses/>.

// `GetPlayerInfoByGUID(guid)` — modern signature returning
// `localizedClass, englishClass, localizedRace, englishRace, sex,
//  name, realm` for any player GUID the engine has cached. Vanilla
// 1.12 has the cache (populated by SMSG_NAME_QUERY_RESPONSE) but
// doesn't expose it to Lua.
//
// Cache lookup path: `FUN_PLAYER_INFO_LOOKUP` (0x0055F080) on the cache
// instance at `VAR_PLAYER_NAME_CACHE` (0x00C0E228). The engine returns
// a pointer to the entry's data block if the GUID is loaded; NULL
// otherwise (miss, or a query still pending).
//
// `GetPlayerInfoByGUID` asks the server on a miss, as 3.80.2's does
// (see `RequestPlayerInfo`): the call that misses returns nothing and
// a later call returns the player once SMSG_NAME_QUERY_RESPONSE has
// filled the record. `UnitNameFromGUID` asks the same way;
// `C_PlayerCache.GetPlayerInfoByName` stays a passive read (a name
// gives no GUID to ask for).
//
// `C_PlayerInfo.RequestLoadPlayerDataByGUID` / `IsPlayerDataCachedByGUID`
// and `PLAYER_DATA_LOAD_RESULT` are ClassicAPI's, shaped like
// `C_CreatureInfo.RequestLoadCreatureByID`; retail has no request API or
// event for players.

#include "FullName.h"
#include "Game.h"
#include "Info.h"
#include "NameCache.h"
#include "Offsets.h"
#include "cache/QueryLoad.h"
#include "dbc/Names.h"
#include "event/Custom.h"
#include "friendlist/FriendList.h"
#include "guid/Guid.h"
#include "object/Resolve.h"
#include "unit/Identity.h"

#include <cstdint>
#include <cstring>

namespace Player::Info {

namespace {

// Bounded, always-terminated copy. Returns true iff a non-empty name landed.
bool CopyName(char *dst, const char *src, size_t n) {
    if (dst == nullptr || n == 0)
        return false;
    size_t i = 0;
    for (; src && src[i] && i + 1 < n; ++i)
        dst[i] = src[i];
    dst[i] = '\0';
    return dst[0] != '\0';
}

// Thin shim: parses a GUID string and splits to hi/lo dwords. Shared parser
// lives in `Guid::Parse`.
bool ParseGUID(const char *str, uint32_t &outHi, uint32_t &outLo) {
    uint64_t value = 0;
    if (!Guid::Parse(str, &value))
        return false;
    outHi = static_cast<uint32_t>(value >> 32);
    outLo = static_cast<uint32_t>(value);
    return true;
}

// The name cache's Cache::QueryLoad id for `guid`: its low dword, since a
// 1.12 player GUID's high dword is 0 (HIGHGUID_PLAYER). 0 for anything that
// is not a player GUID.
uint32_t LoadId(uint64_t guid) {
    return Guid::IsPlayer(guid) && (guid >> 32) == 0 ? static_cast<uint32_t>(guid) : 0;
}

// Completion event for C_PlayerInfo.RequestLoadPlayerDataByGUID: once per
// request, when the name query is answered or every send went unanswered.
// The getters' own queries (RequestPlayerInfo) fire nothing; retail has no
// event for them.
constexpr const char *kPlayerDataLoadResult = "PLAYER_DATA_LOAD_RESULT";
const Game::Doc::Field kLoadResultPayload[] = {
    Game::Doc::Req("guid", "WOWGUID"),
    Game::Doc::Req("success", "bool", "False when the server did not send the player."),
};
const Game::Doc::Event kLoadResultDoc{
    "PlayerInfo",
    "Fires when a player asked for with C_PlayerInfo.RequestLoadPlayerDataByGUID loads or "
    "fails to load.",
    kLoadResultPayload};
const Event::Custom::AutoReserve _reserveLoadResult{kPlayerDataLoadResult, &kLoadResultDoc};

void FireLoadResult(uint32_t id, bool success) {
    const int slot = _reserveLoadResult.Slot();
    void *L = Game::Lua::State();
    if (L == nullptr || !Event::Custom::HasListeners(slot))
        return;
    char buf[Guid::STRING_SIZE];
    const int top = Game::Lua::GetTop(L);
    Game::Lua::PushString(L, Guid::FormatAsString(id, buf, sizeof buf));
    Game::Lua::PushBool(L, success);
    Event::Custom::FireValues(slot, L, top + 1, 2);
    Game::Lua::SetTop(L, top);
}

void OnLoadDone(uint32_t id, bool success, int requests, bool /*implicit*/) {
    for (int i = 0; i < requests; ++i)
        FireLoadResult(id, success);
}
const Cache::QueryLoad::Client _queryClient{Cache::QueryLoad::KIND_PLAYER, &OnLoadDone};

// Asks the server for a player the engine's name cache does not hold, as
// 3.80.2's GetPlayerInfoByGUID (0x140D77540) does: its lookup (0x14136B900)
// queues a name query for a player GUID with no record and no pending query,
// and its batch send (0x14136B250) is rate limited. Here the query goes
// through Cache::QueryLoad as a warm-up: the world gate (CMSG_NAME_QUERY is
// STATUS_LOGGEDIN, so one sent behind a loading screen is dropped and the
// engine's pending node never resends), the shared rate floor, and the resend.
// A pending id is tracked once, so per-frame callers cost one query per GUID.
void RequestPlayerInfo(uint64_t guid) {
    Cache::QueryLoad::Track(Cache::QueryLoad::KIND_PLAYER, LoadId(guid), false);
}

// Pushes `(localizedClass, englishClass, localizedRace, englishRace, sex,
// name, realm)` for a player GUID and returns 7, or pushes nothing and
// returns 0 if nothing knows that GUID. Engine name cache first, then the
// persistent NameCache (when enabled).
int PushPlayerInfo(void *L, uint64_t guid) {
    if (guid == 0)
        return 0;

    const char *name = nullptr;
    const char *realm = nullptr;
    uint32_t race = 0;
    uint32_t sex = 0;
    uint32_t classID = 0;

    if (const uint8_t *entry = Unit::Identity::PlayerInfoRecord(guid)) {
        name = reinterpret_cast<const char *>(
            entry + Offsets::OFF_PLAYER_INFO_NAME);
        realm = reinterpret_cast<const char *>(
            entry + Offsets::OFF_PLAYER_INFO_REALM);
        race = *reinterpret_cast<const uint32_t *>(
            entry + Offsets::OFF_PLAYER_INFO_RACE);
        sex = *reinterpret_cast<const uint32_t *>(
            entry + Offsets::OFF_PLAYER_INFO_SEX);
        classID = *reinterpret_cast<const uint32_t *>(
            entry + Offsets::OFF_PLAYER_INFO_CLASS);
    } else {
        const NameCache::Entry *cached = NameCache::Lookup(guid);
        if (cached == nullptr || cached->name.empty())
            return 0;
        name = cached->name.c_str();
        realm = cached->realm.c_str();
        classID = cached->classID;
        race = cached->raceID;
        sex = cached->sex;
    }

    const char *englishClass = DBC::ClassToken(classID);
    const char *localizedClass = DBC::ClassName(classID);
    const char *englishRace = DBC::RaceToken(race);
    const char *localizedRace = DBC::RaceName(race);

    Game::Lua::PushString(L, localizedClass ? localizedClass : "");
    Game::Lua::PushString(L, englishClass ? englishClass : "");
    Game::Lua::PushString(L, localizedRace ? localizedRace : "");
    Game::Lua::PushString(L, englishRace ? englishRace : "");
    // Match modern UnitSex convention: 2 = male, 3 = female. The
    // wire format and cache use 0/1 (per CMaNGOS GENDER_MALE/
    // GENDER_FEMALE); modern WoW remaps for the Lua surface.
    Game::Lua::PushNumber(L, static_cast<double>(sex + 2));
    Game::Lua::PushString(L, name);
    Game::Lua::PushString(L, realm);
    return 7;
}

int __fastcall Script_GetPlayerInfoByGUID(void *L) {
    if (!Game::Lua::IsString(L, 1)) {
        Game::Lua::Error(L, "Usage: GetPlayerInfoByGUID(\"0x...\")");
        return 0;
    }
    uint32_t hi, lo;
    if (!ParseGUID(Game::Lua::ToString(L, 1), hi, lo))
        return 0;
    const uint64_t guid = (static_cast<uint64_t>(hi) << 32) | lo;
    RequestPlayerInfo(guid);
    return PushPlayerInfo(L, guid);
}

// `UnitNameFromGUID(guid)` → `(name, realm)`. Modern WoW backport;
// vanilla 1.12 doesn't expose any GUID → name accessor at the Lua
// surface, so addons that need to resolve a chat link or combat-log
// GUID can't get a name without round-tripping through a unit token.
//
// Resolution order (matches vanilla's own `Script_UnitName` at
// `0x00517020`):
//   1. Resolve the GUID through the object manager. Any currently-
//      synced unit — player you can see, NPC in interact range,
//      target / mouseover / party / raid member — gets a `CGObject *`
//      back. Call the engine's canonical polymorphic name getter
//      `FUN_OBJECT_GET_NAME` on it; this routes through the player
//      NameCache for players AND the creature cache for NPCs, so it
//      works for both with a single call.
//   2. Friends list. It keeps name + GUID for online AND offline
//      friends (SMSG_FRIEND_LIST), so a friend resolves even while
//      unsynced and never seen in chat. Always on (not opt-in).
//   3. The engine's name cache — anyone it has named this session (a
//      chat sender, an ex-target no longer in range).
//   4. If still unresolved (player seen in an earlier session), fall
//      back to the persistent NameCache (when enabled).
//
// `realm` is the server name the name cache record carries — the
// field SMSG_NAME_QUERY_RESPONSE fills for a cross-realm player, which
// the persistent cache keeps too. It's `""` when the record has none
// or the name came from the friends list. Retail documents both
// returns as non-nil strings, so the empty case pushes `""` rather
// than nil.
//
// Returns nothing on:
//   - Missing or non-string arg (raises an error rather than return).
//   - Unparseable GUID string.
//   - Zero / NULL GUID.
//   - GUID not resolvable in the object manager, not on the friends
//     list, not in the engine's name cache, AND not in the persistent
//     NameCache (never seen this unit).
//
// A player the engine's name cache does not hold is asked for, as
// `GetPlayerInfoByGUID` does (`RequestPlayerInfo`): neither 3.80.2 nor
// 4.3.4 has this function, and retail's code is encrypted, but its
// callers handle a name that is not loaded yet rather than a nil
// (Blizzard_CustomAuraButton tests `~= UNKNOWNOBJECT`, CastingBarFrame
// `#unitName > 0`). `NameFromGuid` itself stays passive for its
// internal callers.
int __fastcall Script_UnitNameFromGUID(void *L) {
    if (!Game::Lua::IsString(L, 1)) {
        Game::Lua::Error(L, "Usage: UnitNameFromGUID(\"0x...\")");
        return 0;
    }
    uint32_t hi, lo;
    if (!ParseGUID(Game::Lua::ToString(L, 1), hi, lo))
        return 0;
    const uint64_t guid = (static_cast<uint64_t>(hi) << 32) | lo;
    RequestPlayerInfo(guid);
    char name[64];
    const char *realm = "";
    if (!NameFromGuid(guid, name, sizeof name, &realm))
        return 0;
    Game::Lua::PushString(L, name);
    Game::Lua::PushString(L, realm);
    return 2;
}

// `C_PlayerCache.GetPlayerInfoByName(name)` — returns `(localizedClass,
// englishClass, localizedRace, englishRace, sex, name, realm, guid)` or
// nothing if the name can't be resolved. Resolves the name with
// `GuidFromName`, then builds the same tuple as `GetPlayerInfoByGUID`, so any
// player the engine has named this session works whether or not the
// persistent cache is on.
//
// Companion to `GetPlayerInfoByGUID` for the case where an addon has
// a player's name from a `|Hplayer:Name|h` chat link or
// CHAT_MSG_SYSTEM string, where the event's arg12 sender GUID is ""
// (the name is in the message text, not the sender).
// The 8th `guid` return — absent from `GetPlayerInfoByGUID` since
// the caller already has it — lets name-based callers chain into
// any GUID-keyed API (e.g., friend list, ignore list).
int __fastcall Script_C_PlayerCache_GetPlayerInfoByName(void *L) {
    if (!Game::Lua::IsString(L, 1))
        return 0;
    const uint64_t guid = GuidFromName(Game::Lua::ToString(L, 1));
    if (PushPlayerInfo(L, guid) == 0)
        return 0;
    char buf[Guid::STRING_SIZE];
    Game::Lua::PushString(L, Guid::FormatAsString(guid, buf, sizeof buf));
    return 8;
}

// The player GUID at stack index 1 as its QueryLoad id, or 0 for a missing,
// unparseable or non-player GUID.
uint32_t LoadIdArg(void *L) {
    uint64_t guid = 0;
    if (!Game::Lua::IsString(L, 1) || !Guid::Parse(Game::Lua::ToString(L, 1), &guid))
        return 0;
    return LoadId(guid);
}

// `C_PlayerInfo.RequestLoadPlayerDataByGUID(guid)` -> accepted. Queues a name
// query for the player through Cache::QueryLoad and fires
// PLAYER_DATA_LOAD_RESULT(guid, success) when it resolves; at once, inside
// the call, when the player is already cached. False for a non-player GUID.
int __fastcall Script_RequestLoadPlayerDataByGUID(void *L) {
    const uint32_t id = LoadIdArg(L);
    Game::Lua::PushBool(L, id != 0 &&
                               Cache::QueryLoad::Track(Cache::QueryLoad::KIND_PLAYER, id, true));
    return 1;
}

// `C_PlayerInfo.IsPlayerDataCachedByGUID(guid)` -> isCached. Never sends a
// query.
int __fastcall Script_IsPlayerDataCachedByGUID(void *L) {
    const uint32_t id = LoadIdArg(L);
    Game::Lua::PushBool(L, id != 0 &&
                               Cache::QueryLoad::IsCached(Cache::QueryLoad::KIND_PLAYER, id));
    return 1;
}

const Game::Doc::Field kGuidArgs[] = {
    Game::Doc::Req("guid", "WOWGUID"),
};
const Game::Doc::Field kPlayerInfoRets[] = {
    Game::Doc::Opt("localizedClass", "cstring", nullptr,
                   "Nil, with the rest, when no cache knows the player."),
    Game::Doc::Opt("englishClass", "cstring", nullptr, "For example \"WARRIOR\"."),
    Game::Doc::Opt("localizedRace", "cstring"),
    Game::Doc::Opt("englishRace", "cstring", nullptr, "For example \"NightElf\"."),
    Game::Doc::Opt("sex", "number", nullptr, "2 for male, 3 for female."),
    Game::Doc::Opt("name", "string"),
    Game::Doc::Opt("realmName", "cstring", nullptr,
                   "Empty for a player whose name came with no realm."),
};
const Game::Doc::Function kGetPlayerInfoByGUID{
    "Returns the class, race, sex, name and realm of a player. When the client does not know "
    "the player, it asks the server and returns nothing; call again after the answer arrives.",
    kGuidArgs, kPlayerInfoRets, "PlayerGlobals"};

const Game::Doc::Field kUnitNameFromGUIDArgs[] = {
    Game::Doc::Req("unitGUID", "WOWGUID"),
};
const Game::Doc::Field kUnitNameFromGUIDRets[] = {
    Game::Doc::Opt("unitName", "cstring", nullptr,
                   "Nil, with unitServer, when the client has never seen the unit."),
    Game::Doc::Opt("unitServer", "cstring", nullptr,
                   "Empty when the name came with no realm or from the friends list."),
};
const Game::Doc::Function kUnitNameFromGUID{
    "Returns the name and realm of a unit. When the client does not know the player, it asks "
    "the server and returns nothing; call again after the answer arrives.",
    kUnitNameFromGUIDArgs, kUnitNameFromGUIDRets, "UnitGlobals"};

const Game::Doc::Field kNameArgs[] = {
    Game::Doc::Req("name", "string", "The full name; \"Name-Realm\" for a player from another realm."),
};
const Game::Doc::Field kPlayerInfoByNameRets[] = {
    Game::Doc::Opt("localizedClass", "cstring", nullptr,
                   "Nil, with the rest, when no source knows the name."),
    Game::Doc::Opt("englishClass", "cstring", nullptr, "For example \"WARRIOR\"."),
    Game::Doc::Opt("localizedRace", "cstring"),
    Game::Doc::Opt("englishRace", "cstring", nullptr, "For example \"NightElf\"."),
    Game::Doc::Opt("sex", "number", nullptr, "2 for male, 3 for female."),
    Game::Doc::Opt("name", "string", nullptr, "The stored name, without the realm."),
    Game::Doc::Opt("realmName", "cstring", nullptr,
                   "Empty for a player whose name came with no realm."),
    Game::Doc::Opt("guid", "WOWGUID"),
};
const Game::Doc::Function kGetPlayerInfoByName{
    "Returns the class, race, sex, name, realm and GUID of a player the client knows by name.",
    kNameArgs, kPlayerInfoByNameRets, nullptr, true};

const Game::Doc::Field kRequestRets[] = {
    Game::Doc::Req("accepted", "bool", "False for a GUID that is not a player's."),
};
const Game::Doc::Function kRequestLoadPlayerDataByGUID{
    "Asks the server for a player that is not cached; PLAYER_DATA_LOAD_RESULT fires with the "
    "answer.",
    kGuidArgs, kRequestRets, nullptr, true};

const Game::Doc::Field kIsCachedRets[] = {
    Game::Doc::Req("isCached", "bool"),
};
const Game::Doc::Function kIsPlayerDataCachedByGUID{
    "Returns whether the client holds a player's name, class, race and sex; it never asks the "
    "server.",
    kGuidArgs, kIsCachedRets, nullptr, true};

} // namespace

// Resolution order matches vanilla's own `Script_UnitName` (0x00517020):
//   1. Object manager — TYPEMASK_OBJECT (0x01) is permissive; the name getter
//      at `FUN_OBJECT_GET_NAME` does its own type check and routes through the
//      player NameCache for players AND the creature cache for NPCs, so it
//      resolves both with a single call. It returns the "UNKNOWNOBJECT"
//      sentinel for non-unit objects (gameobjects etc.), so we gate on that
//      rather than pre-filtering by typemask.
//   2. Friends list — keeps name + GUID for online AND offline friends, so a
//      friend resolves even while unsynced and never seen in chat.
//   3. The engine's name cache — anyone it has named this session, in range
//      or not.
//   4. Persistent NameCache (when enabled) — players seen in earlier sessions.
// The realm comes from the engine's name cache record, through the getter's
// own out-param in step 1, as vanilla's UnitName reads it, or from the
// persistent entry in step 4.
bool NameFromGuid(uint64_t guid, char *buf, size_t bufSize, const char **outRealm) {
    if (guid == 0 || buf == nullptr || bufSize == 0)
        return false;

    if (void *obj = Object::ByGuid(Offsets::TYPEMASK_OBJECT, guid, nullptr, 0)) {
        const char *name = Unit::Identity::NameForUnit(obj, outRealm);
        if (name != nullptr && *name != '\0' &&
            std::strcmp(name, "UNKNOWNOBJECT") != 0 &&
            std::strcmp(name, "Unknown Being") != 0)
            return CopyName(buf, name, bufSize);
    }

    if (const char *fname = FriendList::NameForGuid(guid))
        return CopyName(buf, fname, bufSize);

    if (const uint8_t *rec = Unit::Identity::PlayerInfoRecord(guid)) {
        const char *name = Game::Ptr<const char>(rec, Offsets::OFF_PLAYER_INFO_NAME);
        if (*name != '\0') {
            if (outRealm != nullptr)
                *outRealm = Game::Ptr<const char>(rec, Offsets::OFF_PLAYER_INFO_REALM);
            return CopyName(buf, name, bufSize);
        }
    }

    const NameCache::Entry *cached = NameCache::Lookup(guid);
    if (cached != nullptr && !cached->name.empty()) {
        if (outRealm != nullptr)
            *outRealm = cached->realm.c_str();
        return CopyName(buf, cached->name.c_str(), bufSize);
    }

    return false;
}

// The GUID of the player the engine's name cache knows by `fullName`
// (`Player::FullName` form), or 0. Walks every loaded record, so it resolves
// anyone the engine has named this session whether or not they're in range.
// Passive — never fires a query. First match wins.
static uint64_t GuidForCachedName(const std::string &fullName) {
    struct Search {
        const std::string *fullName;
        uint64_t guid;
    } search{&fullName, 0};
    Unit::Identity::ForEachCachedPlayer(
        [](uint64_t guid, const uint8_t *rec, void *context) {
            auto *s = static_cast<Search *>(context);
            const std::string cached =
                FullName::Make(Game::Ptr<const char>(rec, Offsets::OFF_PLAYER_INFO_NAME),
                               Game::Ptr<const char>(rec, Offsets::OFF_PLAYER_INFO_REALM));
            if (cached.empty() || Game::StrCmpI(cached.c_str(), s->fullName->c_str()) != 0)
                return true;
            s->guid = guid;
            return false;
        },
        &search);
    return search.guid;
}

// Resolution order, most live first. `name` is "Name", or "Name-Realm" for a
// player from another realm (`Player::FullName`); only the two caches keep a
// player's realm, so such a name skips steps 1 and 2.
//   1. The engine's by-name search (`Unit::Identity::FindGuidByName`,
//      players only, whole-name match) — party and raid members, including
//      out-of-range ones, then every visible player.
//   2. Friends list — online and offline friends.
//   3. The engine's name cache — anyone it has named this session (chat
//      senders, group, guild, seen units), in range or not.
//   4. Persistent NameCache (when enabled) — players seen in earlier sessions.
uint64_t GuidFromName(const char *name) {
    const std::string fullName = FullName::Parse(name);
    if (fullName.empty())
        return 0;
    if (fullName.find('-') == std::string::npos) {
        if (const uint64_t guid = Unit::Identity::FindGuidByName(
                fullName.c_str(), Offsets::TYPEMASK_PLAYER, /*exact*/ true))
            return guid;
        if (const uint64_t guid = FriendList::GuidForName(fullName.c_str()))
            return guid;
    }
    if (const uint64_t guid = GuidForCachedName(fullName))
        return guid;
    return NameCache::GuidForName(fullName);
}

static void RegisterLuaFunctions() {
    Game::Lua::RegisterGlobalFunction("GetPlayerInfoByGUID",
                                       &Script_GetPlayerInfoByGUID, &kGetPlayerInfoByGUID);
    Game::Lua::RegisterGlobalFunction("UnitNameFromGUID",
                                       &Script_UnitNameFromGUID, &kUnitNameFromGUID);
    Game::Lua::RegisterTableFunction("C_PlayerCache", "GetPlayerInfoByName",
                                     &Script_C_PlayerCache_GetPlayerInfoByName,
                                     &kGetPlayerInfoByName);
    Game::Lua::RegisterTableFunction("C_PlayerInfo", "RequestLoadPlayerDataByGUID",
                                     &Script_RequestLoadPlayerDataByGUID,
                                     &kRequestLoadPlayerDataByGUID);
    Game::Lua::RegisterTableFunction("C_PlayerInfo", "IsPlayerDataCachedByGUID",
                                     &Script_IsPlayerDataCachedByGUID,
                                     &kIsPlayerDataCachedByGUID);
}

static const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace Player::Info
