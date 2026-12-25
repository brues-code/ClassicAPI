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

// Shared spell-range core. One place for "does this spell have a range"
// and "is a cast of this spell in range of a unit", used by
// `C_Spell.SpellHasRange`, `C_Spell.IsSpellInRange`, (via the item's
// on-use spell) `C_Item.IsItemInRange`, and the swing-range probe.
namespace Spell::Range {

// True iff the engine's own range resolver (`FUN_GET_MIN_MAX_RANGE`)
// reports a non-near-zero min or max for the spell — the same notion
// vanilla's `ActionHasRange` uses. Covers what a raw `SpellRange.dbc`
// read misses: `Attributes & 0x404` spells (flat 100-yard max), melee
// rows whose max folds combat reach, and the stationary / ranged-item /
// spell-mod bonuses. Rangeless spells (self buffs, etc.) have no
// meaningful "in range" answer.
bool SpellIDHasRange(int spellID);

// The caster's effective min/max range for `spellID` from the engine's own
// resolver (`FUN_GET_MIN_MAX_RANGE`): spell-mod, ranged-item, stationary and
// combat-reach folds included. A null caster yields 0/0. With `target`, a unit,
// its reach is the one folded.
void CasterMinMax(void *caster, int spellID, float &minRange, float &maxRange, void *target = nullptr);

// Range check of the local player's cast of `spellID` against
// `unitToken` (`"target"`, `"mouseover"`, `"party1"`, …). Returns:
//   1  — in range
//   0  — out of range
//  -1  — no answer: `spellID <= 0`, a rangeless spell, a null/absent
//        unit token, or either unit's position can't be read.
// Backed by the engine's geometric range core `FUN_SPELL_RANGE_CHECK`
// (the same test the action-button range coloring uses), which folds in
// both units' combat reach so the boundary matches the client's own
// "in range" exactly — melee and min-range (too-close) spells included.
// Ignores line of sight and whether the spell may target the unit at all;
// `CastVsUnit` is the check with that gate.
int PlayerVsUnit(int spellID, const char *unitToken);

// The range answer for casting `spellID` at `unitToken`: 4.3.4's
// `Spell_C_RangeCheckSelected` (the core of its `IsSpellInRange` /
// `IsItemInRange`) on 1.12's own target gate. Returns 1 / 0 like
// `PlayerVsUnit`, and -1 also when the spell cannot be cast at that unit
// (wrong reaction, creature type, dead or alive state). The caster is the
// player's pet when `petCaster` is set. A spell aimed at the pet measures to
// the pet, and a resurrect aimed at a ghost measures to its corpse.
int CastVsUnit(int spellID, const char *unitToken, bool petCaster);

} // namespace Spell::Range
