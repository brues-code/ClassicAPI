// This file is part of ClassicAPI.
//
// ClassicAPI is free software: you can redistribute it and/or modify it under the terms
// of the GNU General Public License as published by the Free Software Foundation, either
// version 3 of the License, or (at your option) any later version.
//
// ClassicAPI is distributed in the hope that it will be useful, but WITHOUT ANY
// WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR
// PURPOSE. See the GNU General Public License for more details.

#pragma once

#include <cstddef>
#include <cstdint>

// Unit identity helpers shared across modules. The Lua surface
// (`UnitGUID` / `UnitTokenFromGUID`) lives in `Identity.cpp`; these are the
// reusable C++ cores other modules call directly (e.g. `Aura::Data`
// resolving an aura's caster GUID to a `sourceUnit` token).

namespace Unit::Identity {

// The local player's 64-bit GUID, read from the canonical local-player
// pointer (`VAR_LOCAL_PLAYER_PTR + OFF_LOCAL_PLAYER_GUID`). Independent of
// object-manager state, so it stays valid across zone transitions / brief
// CGPlayer rebuilds. Returns 0 before login (pointer null) or before the
// GUID is populated. This is the canonical "who am I" read — prefer it over
// re-dereferencing the globals inline.
uint64_t PlayerGuid();

// The local player's in-world object pointer, resolved straight from the
// object manager by GUID (`FUN_OBJECT_RESOLVE_BY_GUID`) — the fastest path we
// have (one hash lookup, no token-string work) and naturally non-throwing:
// null before the player object exists (pre-world) or before char-select,
// never a raise. Safe from any context — Lua callback, world tick, packet
// hook. Deliberately NOT `VAR_LOCAL_PLAYER_PTR`: that global carries the
// player GUID at +0xC0 but is NOT the CGPlayer whose descriptor and
// CGPlayer-local fields are readable (see Offsets.h).
const uint8_t *PlayerObject();

// The unit the pet bar controls (VAR_PET_GUID): the player's pet or a charmed
// unit. Null with none, or when it is not in the object manager.
const uint8_t *PetObject();

// True for the local player's own pet: the unit the pet bar controls, when it
// is a pet and not a charmed unit. This is the caster whose spells the server
// gives the player's spell mods (vmangos GetSpellModOwner).
bool IsOwnPet(uint64_t guid);

// The local player's `m_objectFields` descriptor
// (`Object::Fields(PlayerObject())`), or null. This is the broadcast UpdateField block
// (health / power / flags / UNIT_FIELD_CHANNEL_SPELL / …). Prefer this over
// re-deriving the player object + descriptor offset in each module.
const uint8_t *PlayerDescriptor();

// A unit's race, class and sex (UNIT_FIELD_BYTES_0 bytes 0, 1 and 2) from its
// descriptor block (`Object::Fields`), or 0 for a null block. Sex is 0 male,
// 1 female.
uint8_t Race(const uint8_t *fields);
uint8_t Class(const uint8_t *fields);
uint8_t Sex(const uint8_t *fields);

// The local player's inventory manager (`PlayerObject() +
// OFF_PLAYER_INVENTORY_MANAGER`), or null. Layout: slot count at `+0x00`,
// flat GUID array at `+OFF_INVMGR_GUID_ARRAY`; it's the `this` that
// `GetItemBySlot` expects. This is the SAME pointer the throwing token
// resolver (`FUN_RESOLVE_UNIT_TOKEN("player")`) yields — both resolve the
// local player's GUID through the object manager (verified: the token
// resolver is `TokenToGUID → FUN_OBJECT_RESOLVE_BY_GUID`, differing only in
// the type-mask, which both the player object passes) — but non-throwing
// (null pre-world). Prefer this over re-deriving `player + 0x1D38` per module.
const uint8_t *PlayerInventoryManager();

// A unit's owner or controller: UNIT_FIELD_CHARMEDBY, else
// UNIT_FIELD_CREATEDBY — the charmer-or-creator pair the engine itself reads
// for ownership (a pet, guardian or totem names its summoner in CREATEDBY; a
// charmed unit its charmer in CHARMEDBY). 0 for players, world creatures,
// anything unowned, and a null object or descriptor.
uint64_t OwnerGuid(const void *unitObject);

// The spell that summoned a unit (UNIT_CREATED_BY_SPELL): the totem-drop spell
// for a totem, the summon spell for a pet or guardian. 0 for a unit no spell
// summoned (players, world creatures) and a null object or descriptor.
uint32_t CreatedBySpell(const void *unitObject);

// Case-insensitive match against the literal `"player"` token, mirroring
// the engine's `SStrCmpI(token, "player")` fast-path tests (e.g.
// `Script_UnitClass`/`Script_UnitRace`, which special-case `"player"` to
// read login-time globals available before the in-world descriptor spawns).
// Returns false for a null pointer.
bool IsPlayerToken(const char *token);

// Resolves a unit token (`"player"`, `"target"`, `"party3"`, …) to its
// 64-bit GUID, or 0 if the token currently maps to nothing. `"player"` is
// read from the canonical local-player pointer so it works regardless of
// object-manager state; everything else goes through the engine's
// token→GUID resolver (so out-of-range party/raid members resolve too).
// A string the resolver doesn't know answers 0, as any absent unit does
// (unit/TokenExtensions.cpp catches the engine's "Unknown unit name" raise).
uint64_t GuidForToken(const char *token);

// The engine's by-name unit search (`FUN_UNIT_FIND_BY_NAME`, behind
// `TargetByName`): party members, then raid members — both including ones
// out of range, matched through the name cache — then every visible object
// of `typeMask` (TYPEMASK_UNIT or TYPEMASK_PLAYER). `exact` false takes the
// longest case-insensitive prefix match; true needs the whole name. `mode`
// is the engine's candidate-set selector: 0 = party, raid, then objects
// (what `TargetByName` passes); 2 = the same candidates with the engine's
// mode-2 unit filter (what `PromoteByName` / `FollowByName` pass); 3 = party
// then objects, skipping the raid.
// Returns 0 on no match, or before the local player object exists.
uint64_t FindGuidByName(const char *name, uint32_t typeMask, bool exact, int mode = 0);

// Best-effort reverse lookup: given a unit GUID, writes the first unit
// token currently mapped to it into `buf` and returns `buf`, or returns
// nullptr if no known token points at it (or `guid` is 0). The mapping is
// unstable across frames — callers should treat the result as a snapshot.
// `buf` should be at least 32 bytes.
const char *TokenFromGUID(uint64_t guid, char *buf, size_t bufSize);

// Enumerate EVERY unit token currently mapping to `guid` (not just the
// first, unlike `TokenFromGUID`). Writes each token string into `out[i]`
// (each row must hold >= 32 bytes) and returns the count, capped at
// `maxTokens`. Engine-native tokens (player/pet/target/party/partypet/raid/
// raidpet/npc) come from the engine's reverse map
// (`FUN_UNIT_TOKENS_FROM_GUID`), less mouseover; ClassicAPI's tokens
// (`Unit::TokenEvents::TokensOf`) join them, and the list is in the 3.80.2
// client's unit-event order (its builder 0x141B90E10): player, pet,
// party/partypet, raid/raidpet, nameplate, boss, target, targettarget, focus,
// focustarget, npc, softenemy, softfriend, softinteract, then markN, totemN.
// The result is snapshotted into `out` (safe to fire re-entrant Lua events
// while iterating). Returns 0 pre-world or when no token maps to `guid`. Used
// to fire ClassicAPI's own unit events once per token, as 3.80.2 fires them.
int TokensForGUID(uint64_t guid, char (*out)[32], int maxTokens);

// Room for every token one unit can have at once.
constexpr int kMaxUnitTokens = 16;

// Calls `fn(token)` for every token naming `guid` (TokensForGUID). The tokens
// are snapshotted first, so `fn` may fire re-entrant events.
template <class Fn> void ForEachToken(uint64_t guid, Fn &&fn) {
    char tokens[kMaxUnitTokens][32];
    const int n = TokensForGUID(guid, tokens, kMaxUnitTokens);
    for (int i = 0; i < n; ++i)
        fn(static_cast<const char *>(tokens[i]));
}

// The engine's cached player-info record for `guid` — the NameCache data block
// (name @ `OFF_PLAYER_INFO_NAME`, realm, race @ `_RACE`, sex, class @ `_CLASS`),
// or null if the GUID isn't cached. Object-independent: it resolves players who
// are out of range / on another map / have left the group, since the cache is
// populated on sync (SMSG_NAME_QUERY_RESPONSE). The single primitive for "what
// do we know about this player GUID" — read fields via the `OFF_PLAYER_INFO_*`
// offsets. Called with a NULL callback, so it only peeks (never fires a query).
const uint8_t *PlayerInfoRecord(uint64_t guid);

// The cached character name for a player `guid` (the NameCache record's
// `OFF_PLAYER_INFO_NAME`), or nullptr if the GUID isn't cached or the name is
// empty. Passive peek — never fires a query. Convenience over PlayerInfoRecord
// for callers that only want the name (friend/ignore GUID→name compares).
const char *NameForGuid(uint64_t guid);

// The engine's own name for a resolved unit object (`FUN_OBJECT_GET_NAME`,
// CGUnit_C::GetUnitName): a player's from the name cache, a pet's from the pet
// name cache, a creature's from its creature record, else the engine's
// `"UNKNOWNOBJECT"` / `"Unknown Being"` text. `outRealm` (optional) receives
// the player's realm when the name cache record carries one and is left
// untouched otherwise, so initialize it. Unlike NameForGuid this is not a
// passive peek: a player whose name isn't cached yet gets a name query.
const char *NameForUnit(const void *unit, const char **outRealm = nullptr);

// Calls `visit(guid, record, context)` for every loaded NameCache record
// (`record` as PlayerInfoRecord returns it; nodes whose query is still pending
// are skipped). Stops early when `visit` returns false. Passive — never fires
// a query.
using CachedPlayerVisitor = bool (*)(uint64_t guid, const uint8_t *record,
                                     void *context);
void ForEachCachedPlayer(CachedPlayerVisitor visit, void *context);

} // namespace Unit::Identity
