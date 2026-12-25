// This file is part of ClassicAPI.
//
// ClassicAPI is free software: you can redistribute it and/or modify it under the terms
// of the GNU General Public License as published by the Free Software Foundation, either
// version 3 of the License, or (at your option) any later version.
//
// ClassicAPI is distributed in the hope that it will be useful, but WITHOUT ANY
// WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR
// PURPOSE. See the GNU General Public License for more details.

// `C_Spell.GetSpellCooldown(spellIdentifier)` — modern table-shape
// cooldown query that accepts spellID, name, name(rank), or
// `|Hspell:N|h` hyperlink, and returns a `SpellCooldownInfo` table
// (or nil for unrecognized spells). Vanilla 1.12 only ships
// `GetSpellCooldown(slot, bookType)`, which forces callers to walk
// the spellbook first and rejects spellIDs not in it (talent
// passives, profession recipes, etc.).
//
// Same `FUN_SPELL_QUERY_COOLDOWN` helper `Spell::Usable` uses for
// the cooldown gate, just exposed through the modern table shape.

#include "Cooldown.h"

#include "Arg.h"
#include "Lookup.h"

#include "Game.h"
#include "Offsets.h"
#include "dbc/Lookup.h"
#include "storm/List.h"
#include "time/Clock.h"

#include <cstdint>

namespace Spell::Cooldown {

namespace {

// The engine writes *unsigned* millisecond ticks into `outStart`/`outDuration`
// (same OS counter, same epoch as `GetTime()`). Reading `outStart` into a
// signed `int` makes every timestamp negative once the machine has been up
// past 2^31 ms (~24.9 days) — `startTime + duration` then lands a month in the
// past and callers see every cooldown as already elapsed. Keep them unsigned;
// see `Time::Clock` for the full rationale.
using QueryCooldown_t = void(__fastcall *)(int spellID, int pet,
                                            uint32_t *outDuration,
                                            uint32_t *outStart,
                                            uint32_t *outEnable);

int __fastcall Script_C_Spell_GetSpellCooldown(void *L) {
    const int spellID = Spell::Arg::ResolveSpellID(L, 1);
    int petBook = 0;
    Spell::Lookup::FindSpellbookSlot(spellID, &petBook);
    const bool pet = petBook != 0;
    uint32_t durationMs = 0, startMs = 0;
    bool enabled = false;
    if (!Query(spellID, pet, &startMs, &durationMs, &enabled))
        return 0;

    // `buf` (arg 2, a ClassicAPI extension): action bars call this per button
    // per cooldown update.
    const bool refill = Game::Lua::PushOutTable(L, 2);
    const Source source = SourceOf(spellID, pet, durationMs);
    FillInfo(L, refill, startMs, durationMs, enabled, &source);
    return 1;
}

// --- Documentation ----------------------------------------------------------

const Game::Doc::Field kSpellCooldownInfoFields[] = {
    Game::Doc::Req("startTime", "number",
                   "When the cooldown began, in seconds on the GetTime clock; 0 when none runs."),
    Game::Doc::Req("duration", "number", "Cooldown length in seconds; 0 when none runs."),
    Game::Doc::Req("isEnabled", "bool", "False while the cooldown is on hold."),
    Game::Doc::Req("isActive", "bool",
                   "True while the cooldown is enabled and has a start time and a duration."),
    Game::Doc::Req("modRate", "number", "Always 1."),
    Game::Doc::Opt("activeCategory", "number", nullptr,
                   "The spell category the cooldown comes from; nil for the spell's own cooldown, "
                   "for an item, and when none runs."),
    Game::Doc::Opt("timeUntilEndOfStartRecovery", "number", nullptr,
                   "Seconds until the cooldown ends; nil for an item and when none runs."),
    Game::Doc::Opt("isOnGCD", "bool", nullptr,
                   "True when the reported cooldown is the global cooldown; nil for an item."),
};
const Game::Doc::Structure kSpellCooldownInfo{
    "SpellCooldownInfo", "Spell", kSpellCooldownInfoFields,
    "Cooldown state for one spell."};

const Game::Doc::Field kGetSpellCooldownArgs[] = {
    Game::Doc::Req("spell", "SpellIdentifier", "A spell ID, spell link, or spell name."),
    Game::Doc::Opt("buf", "table", nullptr,
                   "A table to write the cooldown into and return instead of a new one. A "
                   "ClassicAPI extension."),
};
const Game::Doc::Field kGetSpellCooldownRets[] = {
    Game::Doc::Opt("cooldownInfo", "SpellCooldownInfo", nullptr,
                   "Nil when the spell cannot be resolved."),
};
const Game::Doc::Function kGetSpellCooldown{
    "Returns when a spell's cooldown began and how long it lasts.",
    kGetSpellCooldownArgs, kGetSpellCooldownRets};

} // namespace

// Whether a history record's category cooldown covers every spell.
static bool CoversAll(uint32_t category) {
    const uint8_t *rec =
        DBC::Record(Offsets::VAR_SPELL_CATEGORY_RECORDS, Offsets::VAR_SPELL_CATEGORY_COUNT, category);
    return rec != nullptr &&
           (Game::Read<uint32_t>(rec, Offsets::OFF_SPELL_CATEGORY_FLAGS) & Offsets::SPELL_CATEGORY_FLAG_COVERS_ALL) != 0;
}

// The walk of SpellHistory::GetCooldown (0x006E13E0), test for test, which
// reports the times of the one that ends last (the later one of a tie) but not
// which it was. 1.60.1's reader is the same walk with an out for the category;
// it keeps the category of an earlier leg when the spell's own cooldown then
// ends later, which its own documentation contradicts. Ours clears it.
Source SourceOf(int spellID, bool pet, uint32_t durationMs) {
    Source source;
    const auto *spell = Spell::Lookup::RecordForID(spellID);
    if (durationMs == 0 || spell == nullptr)
        return source;
    const auto category = Game::Read<uint32_t>(spell, Offsets::OFF_SPELL_RECORD_CATEGORY);
    const auto gcdCategory = Game::Read<uint32_t>(spell, Offsets::OFF_SPELL_RECORD_START_RECOVERY_CATEGORY);
    const uint32_t now = Time::Clock::NowMs();
    uint32_t end = now;
    const auto weigh = [&](uint32_t legEnd, uint32_t legCategory, bool global) {
        if (static_cast<int32_t>(legEnd - end) < 0)
            return;
        end = legEnd;
        source.category = legCategory;
        source.global = global;
    };
    const uintptr_t list = Offsets::VAR_SPELL_HISTORY + (pet ? Offsets::SPELL_HISTORY_STRIDE : 0);
    for (auto rec = Game::Read<uintptr_t>(list + Offsets::OFF_SPELL_HISTORY_HEAD); Storm::IsNode(rec);
         rec = Game::Read<uintptr_t>(rec + Offsets::OFF_SPELL_HISTORY_RECORD_NEXT)) {
        const auto field = [rec](uintptr_t offset) { return Game::Read<uint32_t>(rec + offset); };
        const uint32_t start = field(Offsets::OFF_SPELL_HISTORY_RECORD_START);
        // On hold until an event starts it: until then it runs from now.
        const bool onHold = Game::Read<uint8_t>(rec + Offsets::OFF_SPELL_HISTORY_RECORD_ON_HOLD) != 0;

        const uint32_t own = field(Offsets::OFF_SPELL_HISTORY_RECORD_TIME);
        if (field(Offsets::OFF_SPELL_HISTORY_RECORD_SPELL) == static_cast<uint32_t>(spellID) &&
            field(Offsets::OFF_SPELL_HISTORY_RECORD_ITEM) == 0 && (own != 0 || onHold))
            weigh(own + (onHold ? now + 1 : start), 0, false);

        const uint32_t recCategory = field(Offsets::OFF_SPELL_HISTORY_RECORD_CATEGORY);
        const uint32_t categoryTime = field(Offsets::OFF_SPELL_HISTORY_RECORD_CATEGORY_TIME);
        if (categoryTime != 0 && ((recCategory != 0 && recCategory == category) || CoversAll(recCategory)))
            weigh(categoryTime + (onHold ? now : field(Offsets::OFF_SPELL_HISTORY_RECORD_CATEGORY_START)), category,
                  false);

        const uint32_t globalTime = field(Offsets::OFF_SPELL_HISTORY_RECORD_GCD_TIME);
        if (globalTime != 0 && field(Offsets::OFF_SPELL_HISTORY_RECORD_GCD_CATEGORY) == gcdCategory)
            weigh(start + globalTime, gcdCategory, true);
    }
    source.remainingMs = end - now;
    return source;
}

void FillInfo(void *L, bool refill, uint32_t startMs, uint32_t durationMs, bool enabled,
              const Source *source) {
    // Engine returns ms with the same epoch as `GetTime()` — multiply
    // by 0.001 to match modern's seconds-from-`GetTime` shape, same
    // conversion `Script_GetSpellCooldown` does at the Lua boundary.
    Game::Lua::SetFieldNumber(L, "startTime", static_cast<double>(startMs) * 0.001);
    Game::Lua::SetFieldNumber(L, "duration", static_cast<double>(durationMs) * 0.001);
    Game::Lua::SetFieldBool(L, "isEnabled", enabled);
    Game::Lua::SetFieldBool(L, "isActive", enabled && startMs != 0 && durationMs != 0);
    // Vanilla has no haste-on-cooldown mechanic. Hard-code 1.0 so
    // modern code that divides remaining-time by `modRate` works.
    Game::Lua::SetFieldNumber(L, "modRate", 1.0);
    if (source != nullptr)
        Game::Lua::SetFieldBool(L, "isOnGCD", source->global);
    else if (refill)
        Game::Lua::SetFieldNil(L, "isOnGCD");
    if (source != nullptr && source->category != 0)
        Game::Lua::SetFieldNumber(L, "activeCategory", static_cast<double>(source->category));
    else if (refill)
        Game::Lua::SetFieldNil(L, "activeCategory");
    if (source != nullptr && source->remainingMs != 0)
        Game::Lua::SetFieldNumber(L, "timeUntilEndOfStartRecovery", static_cast<double>(source->remainingMs) * 0.001);
    else if (refill)
        Game::Lua::SetFieldNil(L, "timeUntilEndOfStartRecovery");
}

void PushInfo(void *L, uint32_t startMs, uint32_t durationMs, bool enabled, const Source *source) {
    Game::Lua::NewTable(L);
    FillInfo(L, false, startMs, durationMs, enabled, source);
}

bool Query(int spellID, uint32_t *startMs, uint32_t *durationMs,
           bool *enabled) {
    int pet = 0;
    Spell::Lookup::FindSpellbookSlot(spellID, &pet);
    return Query(spellID, pet != 0, startMs, durationMs, enabled);
}

bool Query(int spellID, bool pet, uint32_t *startMs, uint32_t *durationMs,
           bool *enabled) {
    if (spellID <= 0 || Spell::Lookup::RecordForID(spellID) == nullptr)
        return false;
    auto fn = reinterpret_cast<QueryCooldown_t>(
        static_cast<uintptr_t>(Offsets::FUN_SPELL_QUERY_COOLDOWN));
    uint32_t duration = 0, start = 0, enable = 0;
    fn(spellID, pet, &duration, &start, &enable);
    *startMs = start;
    *durationMs = duration;
    *enabled = enable != 0;
    return true;
}

static void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_Spell", "GetSpellCooldown",
                                     &Script_C_Spell_GetSpellCooldown,
                                     &kGetSpellCooldown);
}

static const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace Spell::Cooldown
