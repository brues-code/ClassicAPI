// This file is part of ClassicAPI.
//
// ClassicAPI is free software: you can redistribute it and/or modify it under the terms
// of the GNU General Public License as published by the Free Software Foundation, either
// version 3 of the License, or (at your option) any later version.
//
// ClassicAPI is distributed in the hope that it will be useful, but WITHOUT ANY
// WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR
// PURPOSE. See the GNU General Public License for more details.

// `C_UnitAuras.*` — modern aura-data namespace. Returns AuraData
// tables built by `Aura::Data::Push` (see `Data.h`). The fields the
// vanilla descriptor exposes (`name`, `icon`, `applications`,
// `spellId`, `dispelName`, `isHelpful`, `isHarmful`, `timeMod`)
// match modern; the fields that depend on systems vanilla doesn't
// have (`duration`, `expirationTime`, `auraInstanceID`, charges,
// nameplate flags, etc.) are populated with vanilla-truthful
// defaults so consumers reading those keys get sensible values.
//
// Filters are parsed by `Aura::Data::ParseFilter` (see `Data.h` for the token
// rules and the range model). Honored: `HELPFUL` / `HARMFUL` (the aura's real
// polarity — see `Aura::Data::IsSlotHarmful`), `PLAYER` / `!PLAYER` (caster
// is / isn't the local player or a unit they own, from the Aura::Source
// cache), `RAID` (the engine's raid filter — see `Aura::Data::IsRaidAura`),
// `CANCELABLE` / `NOT_CANCELABLE` (the descriptor's cancelable bit),
// `DISPELLABLE` / `!DISPELLABLE` (Spell.dbc Dispel is / isn't one of Magic,
// Curse, Disease, Poison — the server's DISPEL_ALL_MASK), and `CROWD_CONTROL`
// / `!CROWD_CONTROL` (via the shared `Spell::CrowdControl` classifier that
// also backs C_LossOfControl).

#include "Data.h"

#include "Game.h"
#include "Offsets.h"
#include "aura/Instance.h"
#include "spell/Cancel.h"
#include "spell/Lookup.h"
#include "ui/ColorData.h"
#include "unit/Identity.h"

#include <algorithm>
#include <cstdint>
#include <cstring>

namespace Aura::Api {

namespace {

const uint8_t *ResolveUnit(const char *token) {
    return static_cast<const uint8_t *>(Game::ResolveUnitToken(token));
}

// Resolves a token to its GUID for the out-of-range (no live CGUnit) path.
// Only valid to call AFTER `ResolveUnit(token)` returned null *without raising*:
// `ResolveUnit` runs the engine's token→GUID resolver first, so reaching a null
// return means the token was well-formed (the resolver never raised). This runs
// the same non-raising resolver and returns 0 for a token that maps to no
// rostered member — which the group-array push paths treat as "no auras".
uint64_t GuidForOutOfRange(const char *token) {
    if (token == nullptr)
        return 0;
    return Unit::Identity::GuidForToken(token);
}

const char *ArgUnit(void *L, int idx) {
    if (!Game::Lua::IsString(L, idx))
        return nullptr;
    return Game::Lua::ToString(L, idx);
}

int ArgInt(void *L, int idx) {
    if (!Game::Lua::IsNumber(L, idx))
        return 0;
    return static_cast<int>(Game::Lua::ToNumber(L, idx));
}

const char *ArgOptString(void *L, int idx) {
    if (!Game::Lua::IsString(L, idx))
        return nullptr;
    return Game::Lua::ToString(L, idx);
}

// The optional `buf` argument of the AuraData getters (a ClassicAPI
// extension): with a table at `idx`, pushes it and gives Emit::Fill, so the
// aura is written into that table, which is returned; else gives Emit::Table.
// Lua 5.0's collector is stop-the-world, so a scan that reuses one table per
// aura instead of a new ~22-field table per call keeps it out of the hitches.
Data::Emit BeginOut(void *L, int idx) {
    if (Game::Lua::Type(L, idx) != Game::Lua::TYPE_TABLE)
        return Data::Emit::Table;
    Game::Lua::PushValue(L, idx);
    return Data::Emit::Fill;
}

// The miss result of a getter that called BeginOut: drops the caller's table
// (left untouched) and returns a single nil.
int Miss(void *L, Data::Emit emit) {
    if (emit == Data::Emit::Fill)
        Game::Lua::SetTop(L, -2);
    Game::Lua::PushNil(L);
    return 1;
}

// Pushes `AuraData` for the n-th aura on `unit` matching `filter`,
// or nil if no such aura. Used by `GetAuraDataByIndex` and the
// filter-locked aliases.
int PushAuraByIndex(void *L, const char *unitToken, int index,
                    Data::Filter filter, Data::Match match, int bufIdx) {
    const Data::Emit emit = BeginOut(L, bufIdx);
    const uint8_t *unit = ResolveUnit(unitToken);
    if (unit != nullptr) {
        const int slot = Data::FindNthSlot(unit, index, filter, match);
        if (slot >= 0) {
            Data::Push(L, unit, slot, emit);
            return 1;
        }
        // Descriptor exhausted — an aura the engine dropped from the slot array
        // (rogue stealth, nearby party range fluctuation) may still be live in
        // the Aura::Source cache. Surface it after the descriptor entries.
        if (Data::PushNthCacheFallback(L, unit, index, filter, match, emit))
            return 1;
    } else {
        // No live CGUnit — an out-of-range / cross-map groupmate. The server
        // still sends their aura spell IDs via SMSG_PARTY_MEMBER_STATS; read
        // them the same way the built-in UnitBuff/UnitDebuff do.
        if (Data::PushNthGroupAura(L, GuidForOutOfRange(unitToken), index,
                                   filter, match, emit))
            return 1;
    }
    return Miss(L, emit);
}

// Positional (multi-return) sibling of `PushAuraByIndex` for the
// `C_UnitAuras.UnitAura` family: pushes the Classic-Era `UnitAura` 15-tuple plus
// `auraInstanceID` with NO table allocation (the zero-GC path). Returns
// `Data::kPositionalValues` on a hit, or 1 (a single nil) on a miss. The
// bool-returning push helpers leave exactly the tuple on a hit and nothing on a
// miss, so the miss `PushNil` + `return 1` needs no cleanup.
int PushUnitAuraPositional(void *L, const char *unitToken, int index,
                           Data::Filter filter, Data::Match match = {}) {
    const uint8_t *unit = ResolveUnit(unitToken);
    if (unit != nullptr) {
        const int slot = Data::FindNthSlot(unit, index, filter, match);
        if (slot >= 0) {
            Data::Push(L, unit, slot, Data::Emit::Positional);
            return Data::kPositionalValues;
        }
        if (Data::PushNthCacheFallback(L, unit, index, filter, match,
                                       Data::Emit::Positional))
            return Data::kPositionalValues;
    } else if (Data::PushNthGroupAura(L, GuidForOutOfRange(unitToken), index,
                                      filter, match, Data::Emit::Positional)) {
        return Data::kPositionalValues;
    }
    Game::Lua::PushNil(L);
    return 1;
}

int __fastcall Script_GetAuraDataByIndex(void *L) {
    const char *unit = ArgUnit(L, 1);
    const int index = ArgInt(L, 2);
    const char *filterStr = ArgOptString(L, 3);
    if (unit == nullptr || index < 1) {
        Game::Lua::PushNil(L);
        return 1;
    }
    const Data::ParsedFilter pf = Data::ParseFilter(filterStr);
    return PushAuraByIndex(L, unit, index, pf.Range(), pf.match, 4);
}

// 3.80.2 forces the range (HELPFUL / HARMFUL replaces the other) and keeps the
// rest of the caller's filter.
int __fastcall Script_GetBuffDataByIndex(void *L) {
    const char *unit = ArgUnit(L, 1);
    const int index = ArgInt(L, 2);
    if (unit == nullptr || index < 1) {
        Game::Lua::PushNil(L);
        return 1;
    }
    const Data::ParsedFilter pf = Data::ParseFilter(ArgOptString(L, 3));
    return PushAuraByIndex(L, unit, index, Data::Filter::Helpful, pf.match, 4);
}

int __fastcall Script_GetDebuffDataByIndex(void *L) {
    const char *unit = ArgUnit(L, 1);
    const int index = ArgInt(L, 2);
    if (unit == nullptr || index < 1) {
        Game::Lua::PushNil(L);
        return 1;
    }
    const Data::ParsedFilter pf = Data::ParseFilter(ArgOptString(L, 3));
    return PushAuraByIndex(L, unit, index, Data::Filter::Harmful, pf.match, 4);
}

// Zero-allocation positional accessors — Classic-Era `UnitAura`/`UnitBuff`/
// `UnitDebuff` shape, namespaced under `C_UnitAuras` to avoid clashing with the
// native `UnitBuff`/`UnitDebuff` globals (which keep their vanilla short return).
// `UnitAura` reads the range from the filter (helpful by default); `UnitBuff` /
// `UnitDebuff` lock the range and still honor the filter's PLAYER/DISPELLABLE/
// CROWD_CONTROL predicates.
int __fastcall Script_UnitAura(void *L) {
    const char *unit = ArgUnit(L, 1);
    const int index = ArgInt(L, 2);
    const char *filterStr = ArgOptString(L, 3);
    if (unit == nullptr || index < 1) {
        Game::Lua::PushNil(L);
        return 1;
    }
    const Data::ParsedFilter pf = Data::ParseFilter(filterStr);
    return PushUnitAuraPositional(L, unit, index, pf.Range(), pf.match);
}

int __fastcall Script_UnitBuff(void *L) {
    const char *unit = ArgUnit(L, 1);
    const int index = ArgInt(L, 2);
    const char *filterStr = ArgOptString(L, 3);
    if (unit == nullptr || index < 1) {
        Game::Lua::PushNil(L);
        return 1;
    }
    const Data::ParsedFilter pf = Data::ParseFilter(filterStr);
    return PushUnitAuraPositional(L, unit, index, Data::Filter::Helpful,
                                  pf.match);
}

int __fastcall Script_UnitDebuff(void *L) {
    const char *unit = ArgUnit(L, 1);
    const int index = ArgInt(L, 2);
    const char *filterStr = ArgOptString(L, 3);
    if (unit == nullptr || index < 1) {
        Game::Lua::PushNil(L);
        return 1;
    }
    const Data::ParsedFilter pf = Data::ParseFilter(filterStr);
    return PushUnitAuraPositional(L, unit, index, Data::Filter::Harmful,
                                  pf.match);
}

// 3.80.2 takes no filter: the first aura with the spell ID in the unit's
// storage order, either polarity.
int __fastcall Script_GetUnitAuraBySpellID(void *L) {
    const char *unitToken = ArgUnit(L, 1);
    const int spellID = ArgInt(L, 2);
    if (unitToken == nullptr || spellID <= 0) {
        Game::Lua::PushNil(L);
        return 1;
    }
    const Data::Emit emit = BeginOut(L, 3);
    const uint8_t *unit = ResolveUnit(unitToken);
    if (unit != nullptr) {
        const int slot =
            Data::FindSlotBySpellID(unit, static_cast<uint32_t>(spellID), nullptr);
        if (slot >= 0) {
            Data::Push(L, unit, slot, emit);
            return 1;
        }
    } else if (Data::PushGroupAuraBySpellID(L, GuidForOutOfRange(unitToken),
                                            static_cast<uint32_t>(spellID), emit)) {
        // Out-of-range groupmate — read from the group-member aura array.
        return 1;
    }
    return Miss(L, emit);
}

int __fastcall Script_GetAuraDataBySpellName(void *L) {
    const char *unitToken = ArgUnit(L, 1);
    const char *spellName = ArgUnit(L, 2);
    const char *filterStr = ArgOptString(L, 3);
    if (unitToken == nullptr || spellName == nullptr || *spellName == '\0') {
        Game::Lua::PushNil(L);
        return 1;
    }
    const uint8_t *unit = ResolveUnit(unitToken);
    const Data::ParsedFilter pf = Data::ParseFilter(filterStr);
    Data::Filter f = pf.Range();
    const Data::Filter *fp = pf.NamesRange() ? &f : nullptr;
    const Data::Emit emit = BeginOut(L, 4);
    if (unit != nullptr) {
        const int slot = Data::FindSlotBySpellName(unit, spellName, fp, pf.match);
        if (slot >= 0) {
            Data::Push(L, unit, slot, emit);
            return 1;
        }
    } else if (Data::PushGroupAuraBySpellName(L, GuidForOutOfRange(unitToken),
                                              spellName, fp, pf.match, emit)) {
        // Out-of-range groupmate — read from the group-member aura array.
        return 1;
    }
    return Miss(L, emit);
}

int __fastcall Script_GetPlayerAuraBySpellID(void *L) {
    const int spellID = ArgInt(L, 1);
    if (spellID <= 0) {
        Game::Lua::PushNil(L);
        return 1;
    }
    const uint8_t *unit = ResolveUnit("player");
    const int slot = Data::FindSlotBySpellID(unit, static_cast<uint32_t>(spellID), nullptr);
    if (slot < 0) {
        Game::Lua::PushNil(L);
        return 1;
    }
    Data::Push(L, unit, slot, BeginOut(L, 2));
    return 1;
}

// C_UnitAuras.GetAuraSlots(unit [, filter [, maxSlots [, continuationToken]]])
//   -> continuationToken, slot1, slot2, ...
//
// Enumerates the opaque slot ids of every aura on `unit` matching `filter`, in
// the order the by-index getters visit them, `maxSlots` at a time (nil / 0 =
// all). The first return is the token to pass back for the next batch, or nil
// when this batch reached the end — retail's batching contract, and what makes
// AuraUtil.ForEachAura linear: one enumeration per batch plus a direct by-slot
// fetch per aura, instead of a fresh from-slot-0 walk per index. The token is
// the 1-based ordinal to resume at; opaque to callers. Encoding of the slot ids
// is documented at `Data::OPAQUE_STRIDE`.
int __fastcall Script_GetAuraSlots(void *L) {
    const char *unitToken = ArgUnit(L, 1);
    const char *filterStr = ArgOptString(L, 2);
    const int maxSlots = ArgInt(L, 3);
    const int token = ArgInt(L, 4);
    // ClassicAPI extension: a table as the 5th argument selects FILL mode —
    // the slot ids are written into it (t[1..n], stale tail cleared, t.n = n)
    // and the call returns `continuationToken, n` instead of the vararg list.
    // Lua 5.0 builds an `arg` table for every vararg CALL, so a Lua helper
    // that receives the retail multi-return allocates one table per batch;
    // filling the caller's table here is what keeps a per-frame scan
    // allocation-free (AuraUtil and pfUI's ScanAuraSlots use this form).
    const bool fill = Game::Lua::Type(L, 5) == Game::Lua::TYPE_TABLE;

    int slots[Data::OPAQUE_SLOTS_MAX];
    int total = 0;
    if (unitToken != nullptr) {
        const uint8_t *unit = ResolveUnit(unitToken);
        const uint64_t guid = (unit == nullptr) ? GuidForOutOfRange(unitToken) : 0;
        const Data::ParsedFilter pf = Data::ParseFilter(filterStr);
        total = Data::CollectSlots(unit, guid, pf.Range(), pf.match, slots,
                                   Data::OPAQUE_SLOTS_MAX);
    }
    int start = (token > 0) ? token - 1 : 0;
    if (start > total)
        start = total;
    int n = total - start;
    if (maxSlots > 0 && n > maxSlots)
        n = maxSlots;
    const bool more = start + n < total;

    if (fill) {
        for (int i = 0; i < n; ++i) {
            Game::Lua::PushNumber(L, static_cast<double>(i + 1));
            Game::Lua::PushNumber(L, static_cast<double>(slots[start + i]));
            Game::Lua::RawSet(L, 5);
        }
        Game::Lua::ClearArrayFrom(L, 5, n + 1);
        Game::Lua::PushString(L, "n");
        Game::Lua::PushNumber(L, static_cast<double>(n));
        Game::Lua::RawSet(L, 5);
        Game::Lua::SetTop(L, 0);
        if (more)
            Game::Lua::PushNumber(L, static_cast<double>(start + n + 1));
        else
            Game::Lua::PushNil(L);
        Game::Lua::PushNumber(L, static_cast<double>(n));
        return 2;
    }

    // Vararg form. Everything below only pushes, so the args can go; a full
    // batch is up to OPAQUE_SLOTS_MAX + 1 values, past Lua's guaranteed C-call
    // headroom.
    Game::Lua::SetTop(L, 0);
    if (Game::Lua::CheckStack(L, n + 1) == 0) {
        Game::Lua::PushNil(L);
        return 1;
    }
    if (more)
        Game::Lua::PushNumber(L, static_cast<double>(start + n + 1));
    else
        Game::Lua::PushNil(L);
    for (int i = 0; i < n; ++i)
        Game::Lua::PushNumber(L, static_cast<double>(slots[start + i]));
    return 1 + n;
}

// Shared body of GetAuraDataBySlot (table, or the `buf` at arg 3) /
// UnitAuraBySlot (positional): pushes the aura an opaque slot id from
// GetAuraSlots names, or a single nil for an id that no longer names one.
int PushAuraBySlot(void *L, bool positional) {
    const char *unitToken = ArgUnit(L, 1);
    if (unitToken == nullptr || !Game::Lua::IsNumber(L, 2)) {
        Game::Lua::PushNil(L);
        return 1;
    }
    const int slot = ArgInt(L, 2);
    const uint8_t *unit = ResolveUnit(unitToken);
    const uint64_t guid = (unit == nullptr) ? GuidForOutOfRange(unitToken) : 0;
    const Data::Emit emit = positional ? Data::Emit::Positional : BeginOut(L, 3);
    if (Data::PushBySlot(L, unit, guid, slot, emit))
        return positional ? Data::kPositionalValues : 1;
    return Miss(L, emit);
}

// C_UnitAuras.GetAuraDataByAuraInstanceID(unit, auraInstanceID [, buf])
//   -> AuraData | nil
// With `buf`, the fields go into that table (cleared of any this aura lacks)
// and it is returned — the allocation-free form for UNIT_AURA_DELTA handlers
// that look up each changed ID. Only auras of a unit in view have IDs.
int __fastcall Script_GetAuraDataByAuraInstanceID(void *L) {
    const char *unitToken = ArgUnit(L, 1);
    if (unitToken == nullptr || !Game::Lua::IsNumber(L, 2)) {
        Game::Lua::PushNil(L);
        return 1;
    }
    const auto id = static_cast<uint32_t>(Game::Lua::ToNumber(L, 2));
    const uint8_t *unit = ResolveUnit(unitToken);
    const int slot = Aura::Instance::SlotForID(unit, id);
    if (slot < 0) {
        Game::Lua::PushNil(L);
        return 1;
    }
    Data::Push(L, unit, slot, BeginOut(L, 3));
    return 1;
}

const Game::Doc::Field kByInstanceIDArgs[] = {
    Game::Doc::Req("unit", "UnitToken"),
    Game::Doc::Req("auraInstanceID", "number"),
    Game::Doc::Opt("buf", "table", nullptr,
                   "A table to write the aura into and return instead of a new one."),
};
const Game::Doc::Field kByInstanceIDRets[] = {
    Game::Doc::Opt("aura", "AuraData", nullptr, "Nil when no aura on the unit has that ID."),
};
const Game::Doc::Function kGetAuraDataByAuraInstanceID{
    "Returns the aura with the given instance ID on a unit.", kByInstanceIDArgs, kByInstanceIDRets};

// C_UnitAuras.GetAuraDataBySlot(unit, slot) -> AuraData | nil
int __fastcall Script_GetAuraDataBySlot(void *L) {
    return PushAuraBySlot(L, false);
}

// C_UnitAuras.UnitAuraBySlot(unit, slot) -> the positional UnitAura values | nil
// Zero-allocation sibling of GetAuraDataBySlot, namespaced under C_UnitAuras
// like C_UnitAuras.UnitAura. What AuraUtil's non-packed iteration reads.
int __fastcall Script_UnitAuraBySlot(void *L) {
    return PushAuraBySlot(L, true);
}

constexpr int kListMax = 2 * Data::OPAQUE_SLOTS_MAX;

// The auras GetUnitAuras / GetUnitAuraInstanceIDs list, as opaque slot ids:
// args `(unit, filter [, maxCount, sortRule, sortDirection])`. 3.80.2's order of
// operations (FUN_141a25e00): filter, sort by the rule, reverse when the
// direction is Reverse, then cut to maxCount.
//
// The range is ClassicAPI's: HELPFUL and/or HARMFUL select those ranges and a
// filter naming neither selects both, so `"PLAYER"` alone lists every aura the
// player cast. (3.80.2 lists nothing for such a filter.) Buffs are collected
// before debuffs. `CollectListed` returns false after raising a usage error
// for a sortRule / sortDirection that is not one of the enum's values.
struct Listed {
    const uint8_t *unit;
    uint64_t guid;
    int n;
    int ids[kListMax];
};

bool OptEnumArg(void *L, int idx, int count, int *out) {
    const int t = Game::Lua::Type(L, idx);
    if (t == Game::Lua::TYPE_NONE || t == Game::Lua::TYPE_NIL)
        return true;
    if (t != Game::Lua::TYPE_NUMBER)
        return false;
    const int v = static_cast<int>(Game::Lua::ToNumber(L, idx));
    if (v < 0 || v >= count)
        return false;
    *out = v;
    return true;
}

bool CollectListed(void *L, const char *usage, Listed *out) {
    int rule = static_cast<int>(Data::SortRule::Unsorted);
    int direction = 0; // Enum.UnitAuraSortDirection.Normal
    if (!OptEnumArg(L, 4, Data::SORT_RULE_COUNT, &rule) || !OptEnumArg(L, 5, 2, &direction)) {
        Game::Lua::Error(L, usage);
        return false;
    }
    const char *unitToken = ArgUnit(L, 1);
    out->unit = ResolveUnit(unitToken);
    out->guid = (out->unit == nullptr) ? GuidForOutOfRange(unitToken) : 0;
    out->n = 0;
    if (unitToken != nullptr && (out->unit != nullptr || out->guid != 0)) {
        const Data::ParsedFilter pf = Data::ParseFilter(ArgOptString(L, 2));
        if (pf.AcceptsPolarity(false))
            out->n += Data::CollectSlots(out->unit, out->guid, Data::Filter::Helpful,
                                         pf.match, out->ids, kListMax);
        if (pf.AcceptsPolarity(true))
            out->n += Data::CollectSlots(out->unit, out->guid, Data::Filter::Harmful,
                                         pf.match, out->ids + out->n, kListMax - out->n);
    }
    Data::SortSlots(out->unit, out->guid, out->ids, out->n, static_cast<Data::SortRule>(rule));
    if (direction == 1)
        std::reverse(out->ids, out->ids + out->n);
    if (Game::Lua::IsNumber(L, 3)) {
        const int maxCount = static_cast<int>(Game::Lua::ToNumber(L, 3));
        out->n = std::min(out->n, std::max(maxCount, 0));
    }
    return true;
}

// The list result of GetUnitAuras / GetUnitAuraInstanceIDs, alone on the
// stack at index 1: the caller's `buf` at arg 6 (a ClassicAPI extension, so a
// per-event scan reuses one list), else a new table.
void BeginList(void *L) {
    if (Game::Lua::Type(L, 6) == Game::Lua::TYPE_TABLE)
        Game::Lua::PushValue(L, 6);
    else
        Game::Lua::NewTable(L);
    Game::Lua::Insert(L, 1);
    Game::Lua::SetTop(L, 1);
}

// With a `buf`, each entry that already holds a table is refilled in place
// (Emit::Fill clears the fields an aura lacks), so a scan of unchanged length
// allocates nothing.
int __fastcall Script_GetUnitAuras(void *L) {
    Listed listed;
    if (!CollectListed(L,
                       "Usage: local auras = C_UnitAuras.GetUnitAuras(unit, filter [, "
                       "maxCount, sortRule, sortDirection])",
                       &listed))
        return 0;
    BeginList(L);
    int key = 1;
    for (int i = 0; i < listed.n; ++i) {
        Game::Lua::PushNumber(L, static_cast<double>(key));
        Game::Lua::RawGetI(L, 1, key);
        const bool reuse = Game::Lua::Type(L, -1) == Game::Lua::TYPE_TABLE;
        if (!reuse)
            Game::Lua::SetTop(L, -2);
        const Data::Emit emit = reuse ? Data::Emit::Fill : Data::Emit::Table;
        if (!Data::PushBySlot(L, listed.unit, listed.guid, listed.ids[i], emit)) {
            Game::Lua::SetTop(L, 1);
            continue;
        }
        Game::Lua::RawSet(L, 1);
        ++key;
    }
    Game::Lua::ClearArrayFrom(L, 1, key);
    return 1;
}

// Only auras with an instance ID are listed: those of a unit in view.
int __fastcall Script_GetUnitAuraInstanceIDs(void *L) {
    Listed listed;
    if (!CollectListed(L,
                       "Usage: local auraInstanceIDs = C_UnitAuras.GetUnitAuraInstanceIDs("
                       "unit, filter [, maxCount, sortRule, sortDirection])",
                       &listed))
        return 0;
    BeginList(L);
    int key = 1;
    for (int i = 0; i < listed.n; ++i) {
        const uint32_t id = Data::InstanceIDBySlot(listed.unit, listed.ids[i]);
        if (id == 0)
            continue;
        Game::Lua::PushNumber(L, static_cast<double>(key++));
        Game::Lua::PushNumber(L, static_cast<double>(id));
        Game::Lua::RawSet(L, 1);
    }
    Game::Lua::ClearArrayFrom(L, 1, key);
    return 1;
}

// True when the aura is NOT one `filter` selects, or no aura on the unit has
// that ID (3.80.2 answers true then too). The range is read as GetUnitAuras
// reads it: a filter naming neither HELPFUL nor HARMFUL accepts both.
int __fastcall Script_IsAuraFilteredOutByInstanceID(void *L) {
    const char *unitToken = ArgUnit(L, 1);
    bool filtered = true;
    if (unitToken != nullptr && Game::Lua::IsNumber(L, 2)) {
        const uint8_t *unit = ResolveUnit(unitToken);
        const int slot = Aura::Instance::SlotForID(
            unit, static_cast<uint32_t>(Game::Lua::ToNumber(L, 2)));
        if (slot >= 0) {
            const Data::ParsedFilter pf = Data::ParseFilter(ArgOptString(L, 3));
            filtered = !(pf.AcceptsPolarity(Data::IsSlotHarmful(unit, slot)) &&
                         Data::SlotMatches(unit, slot, pf.match));
        }
    }
    Game::Lua::PushBool(L, filtered);
    return 1;
}

// Pushes a plain `{r, g, b, a}` table decoded from the packed argb
// int in `ColorData.h`. Used only on the fallback path where
// `!!!ClassicAPI/Util/Color.lua` hasn't run — without `CreateColor`
// we can't build a real ColorMixin, but addons reading `.r/.g/.b/.a`
// still get the right numbers.
void PushPlainColorTable(void *L, int32_t argb) {
    const uint32_t v = static_cast<uint32_t>(argb);
    Game::Lua::NewTable(L);
    Game::Lua::SetFieldNumber(L, "r", ((v >> 16) & 0xFF) / 255.0);
    Game::Lua::SetFieldNumber(L, "g", ((v >>  8) & 0xFF) / 255.0);
    Game::Lua::SetFieldNumber(L, "b", ( v        & 0xFF) / 255.0);
    Game::Lua::SetFieldNumber(L, "a", ((v >> 24) & 0xFF) / 255.0);
}

bool PushColorByTag(void *L, const char *baseTag) {
    for (int i = 0; i < UI::ColorData::kColorCount; ++i) {
        if (strcmp(UI::ColorData::kColors[i].baseTag, baseTag) == 0) {
            PushPlainColorTable(L, UI::ColorData::kColors[i].argb);
            return true;
        }
    }
    return false;
}

// Mirrors modern retail's one-liner:
//     return _G["DEBUFF_TYPE_"..type:upper().."_COLOR"]
//            or DEBUFF_TYPE_NONE_COLOR
//
// `!!!ClassicAPI/Util/Color.lua` walks `C_UIColor.GetColors()` at
// addon load and publishes every entry as a ColorMixin under its
// `baseTag` global. By the time any addon calls us,
// `_G.DEBUFF_TYPE_MAGIC_COLOR` etc. are already ColorMixin
// instances — we push the same one, no rebuild, no duplicate
// source of truth. The Enrage row is a ClassicAPI extension in
// `ColorData.h` so it gets the same treatment.
//
// Fallback path: if `!!!ClassicAPI` isn't loaded (or hasn't reached
// `Color.lua` yet), the global lookup returns nil. We then read the
// raw argb out of `ColorData.h` and push a plain `{r,g,b,a}` table
// so consumers don't get a nil and crash on `:GetRGB()`. The plain
// table loses ColorMixin methods but preserves the field access most
// callers actually use.
int __fastcall Script_GetAuraDispelTypeColor(void *L) {
    const char *type = ArgOptString(L, 1);

    char tag[64];
    if (type != nullptr && type[0] != '\0') {
        std::memcpy(tag, "DEBUFF_TYPE_", 12);
        size_t off = 12;
        for (size_t i = 0; type[i] != '\0' && off < sizeof(tag) - 7;
             ++i, ++off) {
            const char c = type[i];
            tag[off] = (c >= 'a' && c <= 'z') ? c - 32 : c;
        }
        std::memcpy(tag + off, "_COLOR", 7); // includes the NUL
    } else {
        std::memcpy(tag, "DEBUFF_TYPE_NONE_COLOR", 23);
    }

    Game::Lua::SetTop(L, 0);
    Game::Lua::PushString(L, tag);
    Game::Lua::GetTable(L, Game::Lua::GLOBALS_INDEX);
    if (Game::Lua::Type(L, -1) == Game::Lua::TYPE_TABLE)
        return 1;

    Game::Lua::SetTop(L, 0);
    if (PushColorByTag(L, tag))
        return 1;
    PushColorByTag(L, "DEBUFF_TYPE_NONE_COLOR");
    return 1;
}

// CancelUnitBuff(unit, index [, filter]) — 4.3.4's Script_CancelUnitBuff.
// Only the player's own auras: its other branch exits a vehicle seat, which
// 1.12 has no counterpart for. The index counts in `FindNthSlot` order, the
// same order 4.3.4's GetSortedAuraSlot walks, so it matches the
// C_UnitAuras by-index getters for the same filter (HELPFUL by default).
// The cancel gate is the engine's: the slot's cancelable bit, or the spell's
// `SPELL_ATTR_EX_CHANNELED_1`, before the CMSG_CANCEL_AURA sender.
int __fastcall Script_CancelUnitBuff(void *L) {
    if (!Game::Lua::IsString(L, 1) || !Game::Lua::IsNumber(L, 2)) {
        Game::Lua::Error(L, "Usage: CancelUnitBuff(\"unit\", index[, \"filter\"])");
        return 0;
    }
    const uint8_t *player = Unit::Identity::PlayerObject();
    if (player == nullptr ||
        Unit::Identity::GuidForToken(Game::Lua::ToString(L, 1)) !=
            Unit::Identity::PlayerGuid())
        return 0;
    const Data::ParsedFilter pf = Data::ParseFilter(ArgOptString(L, 3));
    const int slot =
        Data::FindNthSlot(player, ArgInt(L, 2), pf.Range(), pf.match);
    if (slot < 0)
        return 0;
    const int spellID = static_cast<int>(Data::ReadSpellID(player, slot));
    const uint8_t *record = Spell::Lookup::RecordForID(spellID);
    if (record == nullptr)
        return 0;
    const bool cancelable =
        (Data::SlotNibble(player, slot) & Offsets::UNIT_AURA_FLAG_CANCELABLE) != 0 ||
        (Game::Read<uint32_t>(record, Offsets::OFF_SPELL_RECORD_ATTRIBUTES_EX) &
         Offsets::SPELL_ATTR_EX_CHANNELED_1) != 0;
    if (!cancelable)
        return 0;
    Spell::Cancel::SendCancel(spellID);
    return 0;
}

const Game::Doc::Field kCancelUnitBuffArgs[] = {
    Game::Doc::Req("unit", "string", "Must be the player."),
    Game::Doc::Req("index", "number",
                   "Which aura of the ones `filter` selects, from 1."),
    Game::Doc::Opt("filter", "string", "\"HELPFUL\"",
                   "Aura filter tokens, the same as `C_UnitAuras.GetAuraDataByIndex`."),
};
const Game::Doc::Function kCancelUnitBuff{
    "Cancels one of your own auras by index.", kCancelUnitBuffArgs, {},
    "SpellGlobals"};

const Game::Doc::Field kAuraDataFields[] = {
    Game::Doc::Req("name", "string"),
    Game::Doc::Req("icon", "string", "The icon's texture path."),
    Game::Doc::Req("applications", "number", "The stack count."),
    Game::Doc::Req("spellId", "number"),
    Game::Doc::Req("dispelName", "string",
                   "Magic, Curse, Disease, or Poison; empty when the aura has no dispel type."),
    Game::Doc::Req("isHelpful", "bool"),
    Game::Doc::Req("isHarmful", "bool"),
    Game::Doc::Req("duration", "number", "In seconds; 0 when the duration is not known."),
    Game::Doc::Req("expirationTime", "number",
                   "When the aura ends, in GetTime() seconds; 0 when not known."),
    Game::Doc::Opt("sourceUnit", "UnitToken", nullptr,
                   "Nil when the cast was not seen or the caster has no unit token."),
    Game::Doc::Opt("sourceGUID", "WOWGUID", nullptr,
                   "The caster's GUID, a ClassicAPI extension; nil when the cast was not seen."),
    Game::Doc::Opt("auraInstanceID", "number", nullptr,
                   "Nil for an aura that is not in the unit's aura list."),
    Game::Doc::Req("timeMod", "number", "Always 1."),
    Game::Doc::Req("isFromPlayerOrPlayerPet", "bool",
                   "True when any player or a player's pet applied the aura."),
    Game::Doc::Req("canApplyAura", "bool",
                   "True when the player or the pet knows the spell that applies the aura."),
    Game::Doc::Req("isRaid", "bool", "True when the aura passes the RAID filter."),
    Game::Doc::Req("canActivePlayerDispel", "bool",
                   "True for a debuff whose dispel type the player can remove."),
    Game::Doc::Req("isStealable", "bool",
                   "True when the player can remove this buff from an enemy."),
    Game::Doc::Req("isBossAura", "bool", "Always false."),
    Game::Doc::Req("isNameplateOnly", "bool", "Always false."),
    Game::Doc::Req("nameplateShowAll", "bool", "Always false."),
    Game::Doc::Req("nameplateShowPersonal", "bool", "Always false."),
};
const Game::Doc::Structure kAuraData{"AuraData", "UnitAuras", kAuraDataFields,
                                     "One aura on a unit."};

// The Classic Era `UnitAura` tuple plus `auraInstanceID`, shared by the four
// positional getters. `Data::PushPositional` is the source of the order.
const Game::Doc::Field kPositionalRets[] = {
    Game::Doc::Opt("name", "string", nullptr,
                   "Nil, as the only return, when there is no such aura."),
    Game::Doc::Opt("icon", "string"),
    Game::Doc::Opt("count", "number"),
    Game::Doc::Opt("dispelType", "string", nullptr,
                   "Empty when the aura has no dispel type."),
    Game::Doc::Opt("duration", "number"),
    Game::Doc::Opt("expirationTime", "number"),
    Game::Doc::Opt("source", "UnitToken", nullptr, "Nil when the caster is not known."),
    Game::Doc::Opt("isStealable", "bool"),
    Game::Doc::Opt("nameplateShowPersonal", "bool", nullptr, "Always false."),
    Game::Doc::Opt("spellId", "number"),
    Game::Doc::Opt("canApplyAura", "bool"),
    Game::Doc::Opt("isBossDebuff", "bool", nullptr, "Always false."),
    Game::Doc::Opt("castByPlayer", "bool", nullptr,
                   "True when a player applied the aura; false for a pet."),
    Game::Doc::Opt("nameplateShowAll", "bool", nullptr, "Always false."),
    Game::Doc::Opt("timeMod", "number", nullptr, "Always 1."),
    Game::Doc::Opt("auraInstanceID", "number", nullptr,
                   "Nil when the aura has none. A ClassicAPI extension."),
};

const Game::Doc::Field kAuraRets[] = {
    Game::Doc::Opt("aura", "AuraData", nullptr, "Nil when there is no such aura."),
};

const Game::Doc::Field kByIndexArgs[] = {
    Game::Doc::Req("unit", "UnitToken"),
    Game::Doc::Req("index", "luaIndex"),
    Game::Doc::Opt("filter", "AuraFilters", nullptr,
                   "Tokens such as HELPFUL, HARMFUL, PLAYER, RAID; HELPFUL when no range is given."),
};
const Game::Doc::Field kDataByIndexArgs[] = {
    Game::Doc::Req("unit", "UnitToken"),
    Game::Doc::Req("index", "luaIndex"),
    Game::Doc::Opt("filter", "AuraFilters", nullptr,
                   "Tokens such as HELPFUL, HARMFUL, PLAYER, RAID; HELPFUL when no range is given."),
    Game::Doc::Opt("buf", "table", nullptr,
                   "A table to write the aura into and return instead of a new one. A ClassicAPI "
                   "extension."),
};
const Game::Doc::Function kGetAuraDataByIndex{
    "Returns the aura at an index among a unit's auras that match a filter.", kDataByIndexArgs,
    kAuraRets};
const Game::Doc::Function kUnitAura{
    "Returns the aura at an index as positional values, without making a table.",
    kByIndexArgs, kPositionalRets};

const Game::Doc::Field kLockedFilterArgs[] = {
    Game::Doc::Req("unit", "UnitToken"),
    Game::Doc::Req("index", "luaIndex"),
    Game::Doc::Opt("filter", "AuraFilters", nullptr,
                   "Further tokens such as PLAYER or RAID; the range is fixed."),
};
const Game::Doc::Field kDataLockedFilterArgs[] = {
    Game::Doc::Req("unit", "UnitToken"),
    Game::Doc::Req("index", "luaIndex"),
    Game::Doc::Opt("filter", "AuraFilters", nullptr,
                   "Further tokens such as PLAYER or RAID; the range is fixed."),
    Game::Doc::Opt("buf", "table", nullptr,
                   "A table to write the aura into and return instead of a new one. A ClassicAPI "
                   "extension."),
};
const Game::Doc::Function kGetBuffDataByIndex{
    "Returns the buff at an index on a unit.", kDataLockedFilterArgs, kAuraRets};
const Game::Doc::Function kGetDebuffDataByIndex{
    "Returns the debuff at an index on a unit.", kDataLockedFilterArgs, kAuraRets};
const Game::Doc::Function kUnitBuff{
    "Returns the buff at an index as positional values, without making a table.",
    kLockedFilterArgs, kPositionalRets};
const Game::Doc::Function kUnitDebuff{
    "Returns the debuff at an index as positional values, without making a table.",
    kLockedFilterArgs, kPositionalRets};

const Game::Doc::Field kSlotsArgs[] = {
    Game::Doc::Req("unit", "UnitToken"),
    Game::Doc::Opt("filter", "AuraFilters"),
    Game::Doc::Opt("maxSlots", "number", nullptr, "Nil or 0 returns all of them."),
    Game::Doc::Opt("continuationToken", "number", nullptr,
                   "The first return of the previous call, to get the next batch."),
    Game::Doc::Opt("buf", "table", nullptr,
                   "A table to fill with the slot IDs instead; the call then returns the "
                   "token and the count. A ClassicAPI extension."),
};
const Game::Doc::Field kSlotsRets[] = {
    Game::Doc::Opt("outContinuationToken", "number", nullptr,
                   "Nil when this batch reaches the last aura."),
    Game::Doc::Vararg("number", "The slot IDs, valid only in the frame they are returned."),
};
const Game::Doc::Function kGetAuraSlots{
    "Returns the slot IDs of a unit's auras that match a filter, in batches.", kSlotsArgs,
    kSlotsRets};

const Game::Doc::Field kBySlotArgs[] = {
    Game::Doc::Req("unit", "UnitToken"),
    Game::Doc::Req("slot", "number", "A slot ID from C_UnitAuras.GetAuraSlots."),
};
const Game::Doc::Field kDataBySlotArgs[] = {
    Game::Doc::Req("unit", "UnitToken"),
    Game::Doc::Req("slot", "number", "A slot ID from C_UnitAuras.GetAuraSlots."),
    Game::Doc::Opt("buf", "table", nullptr,
                   "A table to write the aura into and return instead of a new one. A ClassicAPI "
                   "extension."),
};
const Game::Doc::Function kGetAuraDataBySlot{
    "Returns the aura that a slot ID names.", kDataBySlotArgs, kAuraRets};
const Game::Doc::Function kUnitAuraBySlot{
    "Returns the aura that a slot ID names as positional values, without making a table.",
    kBySlotArgs, kPositionalRets};

const Game::Doc::Field kBySpellIDArgs[] = {
    Game::Doc::Req("unit", "UnitToken"),
    Game::Doc::Req("spellID", "number"),
    Game::Doc::Opt("buf", "table", nullptr,
                   "A table to write the aura into and return instead of a new one. A ClassicAPI "
                   "extension."),
};
const Game::Doc::Function kGetUnitAuraBySpellID{
    "Returns the first aura on a unit with a spell ID, buff or debuff.", kBySpellIDArgs,
    kAuraRets};

const Game::Doc::Field kPlayerBySpellIDArgs[] = {
    Game::Doc::Req("spellID", "number"),
    Game::Doc::Opt("buf", "table", nullptr,
                   "A table to write the aura into and return instead of a new one. A ClassicAPI "
                   "extension."),
};
const Game::Doc::Function kGetPlayerAuraBySpellID{
    "Returns the first aura on the player with a spell ID.", kPlayerBySpellIDArgs, kAuraRets};

const Game::Doc::Field kBySpellNameArgs[] = {
    Game::Doc::Req("unit", "UnitToken"),
    Game::Doc::Req("spellName", "cstring", "The localized name, matched exactly."),
    Game::Doc::Opt("filter", "AuraFilters", nullptr, "Nil searches buffs, then debuffs."),
    Game::Doc::Opt("buf", "table", nullptr,
                   "A table to write the aura into and return instead of a new one. A ClassicAPI "
                   "extension."),
};
const Game::Doc::Function kGetAuraDataBySpellName{
    "Returns the first aura on a unit with a spell name; the player's own aura comes first.",
    kBySpellNameArgs, kAuraRets};

const Game::Doc::Field kUnitAurasArgs[] = {
    Game::Doc::Req("unit", "UnitToken"),
    Game::Doc::Opt("filter", "AuraFilters", nullptr,
                   "With no HELPFUL or HARMFUL token, both are returned."),
    Game::Doc::Opt("maxCount", "number", nullptr,
                   "Returns at most this many, counted after sorting."),
    Game::Doc::Opt("sortRule", "UnitAuraSortRule", "Unsorted",
                   "Unsorted lists buffs, then debuffs."),
    Game::Doc::Opt("sortDirection", "UnitAuraSortDirection", "Normal",
                   "Reverse reverses the whole list, after sorting."),
    Game::Doc::Opt("buf", "table", nullptr,
                   "A table to fill and return instead of a new one; entries past the new end are "
                   "cleared, and GetUnitAuras refills the tables already in it. A ClassicAPI "
                   "extension."),
};
const Game::Doc::Field kUnitAurasRets[] = {
    Game::Doc::Req("auras", "table", "An array of AuraData; empty when the unit has none."),
};
const Game::Doc::Function kGetUnitAuras{
    "Returns all of a unit's auras that match a filter, in a sort order.", kUnitAurasArgs,
    kUnitAurasRets};

const Game::Doc::Field kInstanceIDsRets[] = {
    Game::Doc::Req("auraInstanceIDs", "table",
                   "An array of numbers; only auras of a unit in view have an ID."),
};
const Game::Doc::Function kGetUnitAuraInstanceIDs{
    "Returns the instance IDs of a unit's auras that match a filter, in a sort order.",
    kUnitAurasArgs, kInstanceIDsRets};

const Game::Doc::Field kFilteredOutArgs[] = {
    Game::Doc::Req("unit", "UnitToken"),
    Game::Doc::Req("auraInstanceID", "number"),
    Game::Doc::Req("filter", "AuraFilters", "With no HELPFUL or HARMFUL token, both pass."),
};
const Game::Doc::Field kFilteredOutRets[] = {
    Game::Doc::Req("isFiltered", "bool",
                   "True when the filter rejects the aura, or no aura on the unit has the ID."),
};
const Game::Doc::Function kIsAuraFilteredOutByInstanceID{
    "Returns whether a filter rejects one of a unit's auras.", kFilteredOutArgs,
    kFilteredOutRets};

const Game::Lua::EnumIntegerEntry kUnitAuraSortRule[] = {
    {"Unsorted", static_cast<int>(Data::SortRule::Unsorted)},
    {"Default", static_cast<int>(Data::SortRule::Default)},
    {"BigDefensive", static_cast<int>(Data::SortRule::BigDefensive)},
    {"Expiration", static_cast<int>(Data::SortRule::Expiration)},
    {"ExpirationOnly", static_cast<int>(Data::SortRule::ExpirationOnly)},
    {"Name", static_cast<int>(Data::SortRule::Name)},
    {"NameOnly", static_cast<int>(Data::SortRule::NameOnly)},
};
const Game::Lua::EnumIntegerEntry kUnitAuraSortDirection[] = {
    {"Normal", 0},
    {"Reverse", 1},
};

const Game::Doc::Field kDispelColorArgs[] = {
    Game::Doc::Opt("dispelName", "string", nullptr,
                   "Magic, Curse, Disease, Poison, or Enrage; any other value gives the "
                   "no-type color."),
};
const Game::Doc::Field kDispelColorRets[] = {
    Game::Doc::Req("color", "colorRGBA"),
};
const Game::Doc::Function kGetAuraDispelTypeColor{
    "Returns the border color for an aura's dispel type.", kDispelColorArgs,
    kDispelColorRets};

} // namespace

static void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_UnitAuras", "GetAuraDataByIndex",
                                     &Script_GetAuraDataByIndex, &kGetAuraDataByIndex);
    Game::Lua::RegisterTableFunction("C_UnitAuras", "GetBuffDataByIndex",
                                     &Script_GetBuffDataByIndex, &kGetBuffDataByIndex);
    Game::Lua::RegisterTableFunction("C_UnitAuras", "GetDebuffDataByIndex",
                                     &Script_GetDebuffDataByIndex, &kGetDebuffDataByIndex);
    Game::Lua::RegisterTableFunction("C_UnitAuras", "UnitAura",
                                     &Script_UnitAura, &kUnitAura);
    Game::Lua::RegisterTableFunction("C_UnitAuras", "UnitBuff",
                                     &Script_UnitBuff, &kUnitBuff);
    Game::Lua::RegisterTableFunction("C_UnitAuras", "UnitDebuff",
                                     &Script_UnitDebuff, &kUnitDebuff);
    Game::Lua::RegisterTableFunction("C_UnitAuras", "GetAuraSlots",
                                     &Script_GetAuraSlots, &kGetAuraSlots);
    Game::Lua::RegisterTableFunction("C_UnitAuras", "GetAuraDataBySlot",
                                     &Script_GetAuraDataBySlot, &kGetAuraDataBySlot);
    Game::Lua::RegisterTableFunction("C_UnitAuras", "GetAuraDataByAuraInstanceID",
                                     &Script_GetAuraDataByAuraInstanceID,
                                     &kGetAuraDataByAuraInstanceID);
    Game::Lua::RegisterTableFunction("C_UnitAuras", "UnitAuraBySlot",
                                     &Script_UnitAuraBySlot, &kUnitAuraBySlot);
    Game::Lua::RegisterTableFunction("C_UnitAuras", "GetUnitAuraBySpellID",
                                     &Script_GetUnitAuraBySpellID, &kGetUnitAuraBySpellID);
    Game::Lua::RegisterTableFunction("C_UnitAuras", "GetPlayerAuraBySpellID",
                                     &Script_GetPlayerAuraBySpellID, &kGetPlayerAuraBySpellID);
    Game::Lua::RegisterTableFunction("C_UnitAuras", "GetAuraDataBySpellName",
                                     &Script_GetAuraDataBySpellName, &kGetAuraDataBySpellName);
    Game::Lua::RegisterTableFunction("C_UnitAuras", "GetUnitAuras",
                                     &Script_GetUnitAuras, &kGetUnitAuras);
    Game::Lua::RegisterTableFunction("C_UnitAuras", "GetUnitAuraInstanceIDs",
                                     &Script_GetUnitAuraInstanceIDs, &kGetUnitAuraInstanceIDs);
    Game::Lua::RegisterTableFunction("C_UnitAuras", "IsAuraFilteredOutByInstanceID",
                                     &Script_IsAuraFilteredOutByInstanceID,
                                     &kIsAuraFilteredOutByInstanceID);
    Game::Lua::RegisterIntegerEnum("Enum", "UnitAuraSortRule", kUnitAuraSortRule, "UnitAuras");
    Game::Lua::RegisterIntegerEnum("Enum", "UnitAuraSortDirection", kUnitAuraSortDirection,
                                   "UnitAuras");
    Game::Lua::RegisterTableFunction("C_UnitAuras", "GetAuraDispelTypeColor",
                                     &Script_GetAuraDispelTypeColor, &kGetAuraDispelTypeColor);
    Game::Lua::RegisterGlobalFunction("CancelUnitBuff", &Script_CancelUnitBuff,
                                      &kCancelUnitBuff);
}

static const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace Aura::Api
