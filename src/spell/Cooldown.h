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

#pragma once

#include <cstdint>

namespace Spell::Cooldown {

// The engine's own cooldown query (`FUN_SPELL_QUERY_COOLDOWN`) for
// `spellID`, read from the pet's spell history when the spell is in the
// pet's book and not the player's (4.3.4's by-ID `GetSpellCooldown` picks
// the history the same way), else the player's: start tick and duration in engine milliseconds
// (unsigned, `GetTime()` epoch — see `Time::Clock`), and whether the
// cooldown is enabled (false = "on hold"). Both times are 0 when no
// cooldown is active. Returns false without touching the outputs when
// `spellID` has no Spell.dbc row.
bool Query(int spellID, uint32_t *startMs, uint32_t *durationMs,
           bool *enabled);

// Same, read from the history the caller names (`pet` = the pet's) — the
// shape 4.3.4's `Spell_C_GetSpellCooldown(spellId, isPet, …)` takes, for
// callers that are handed the history instead of deriving it.
bool Query(int spellID, bool pet, uint32_t *startMs, uint32_t *durationMs,
           bool *enabled);

// What a reported cooldown comes from. The engine's reader (0x006E13E0) weighs
// three cooldowns of each cast in the history, the spell's own, its category's
// and the global one, and reports the one that ends last.
struct Source {
    uint32_t category = 0;    // of the category or the global one; 0 for the spell's own
    bool global = false;
    uint32_t remainingMs = 0; // until it ends; 0 when no cooldown runs
};

// The source of the cooldown Query reported for the spell from that history;
// `durationMs` is what it reported (0: no cooldown, no source).
Source SourceOf(int spellID, bool pet, uint32_t durationMs);

// Sets the SpellCooldownInfo fields on the table at the top of the stack:
// startTime / duration in GetTime() seconds, isEnabled, isActive (enabled
// with a start and a duration, as 3.80.2's builder FUN_1417fb4a0 sets it) and
// modRate 1. With a `source`: isOnGCD, activeCategory when a category decided
// and timeUntilEndOfStartRecovery when time is left (1.60.1's 0x1428A2390; the
// name says less than it holds, the time left on whatever is reported). An
// item's cooldown has none (`source` null, 1.60.1's 0x1424C41C0) and leaves the
// three nil. On a refilled `buf` table (`refill`, Game::Lua::PushOutTable), the
// absent ones are cleared.
void FillInfo(void *L, bool refill, uint32_t startMs, uint32_t durationMs, bool enabled,
              const Source *source);

// Pushes a new SpellCooldownInfo table, filled by FillInfo.
void PushInfo(void *L, uint32_t startMs, uint32_t durationMs, bool enabled, const Source *source);

} // namespace Spell::Cooldown
