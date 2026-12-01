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

// `Enum.PlayerSwingType` values, matching the `_classic_beta_`
// `SwingTimerDocumentation.lua` contract exactly (MainHand=0, OffHand=1,
// Ranged=2). Shared between `Combat::Swing` (PLAYER_SWING) and
// `Combat::SwingRange` (C_SwingTimer / PLAYER_SWING_RANGE_UPDATE).

namespace Combat::Swing {

enum SwingType : int { MAIN_HAND = 0, OFF_HAND = 1, RANGED = 2 };

// Live read of the player's current (already-hasted) swing time for `type`,
// in ms — `UNIT_FIELD_BASEATTACKTIME` / `_OFFHAND` / `UNIT_FIELD_RANGEDATTACKTIME`
// off the player's own descriptor, the same fields `UnitAttackSpeed` /
// `UnitRangedDamage` read. 0 when the player object isn't resolvable or no
// weapon is equipped for that hand (no off-hand weapon, no ranged weapon) —
// callers treat 0 as "this swing type doesn't apply right now".
uint32_t AttackTimeMs(SwingType type);

// Called by `Player::Equipment` from the engine's inventory-slot observer
// when the item GUID in 0-based equipment slot `slot0` changes. A weapon
// slot (15 / 16 / 17) changed in combat resets that hand's swing timer; any
// other slot is ignored.
void OnWeaponSlotChanged(int slot0);

// True if `player` and `target` (raw CGUnit* object pointers, e.g. from
// `Unit::Position::ResolveToken` or `Object::ByGuid`) are within pure 2D
// (X/Y) melee reach of each other -- the server's own auto-attack distance
// test (`Unit::CanReachWithMeleeAutoAttackAtPosition` /
// `WorldObject::CanReachWithMeleeSpellAttack`, both explicitly 2D; see
// `Offsets::VAR_MELEE_REACH_LEEWAY`'s comment for why the generic 3D spell-
// range core can't be reused here). False if either pointer is null or
// either position can't be read. Shared by `Combat::Swing` (to decide
// whether an attack-start reset is close enough to promise a real swing
// time) and `Combat::SwingRange` (the melee `C_SwingTimer` check).
bool InMeleeRange(void *player, void *target);

// The server's melee rules for a spell record (null reads false):
// IsNextSwing — Attributes & ON_NEXT_SWING: the spell replaces the next
// main-hand white hit (Heroic Strike, Maul, Raptor Strike).
// ResetsSwing — InterruptFlags & AUTOATTACK, exempted by AttributesEx2
// NOT_RESET_AUTO_ACTIONS: a non-triggered cast restarts both melee timers.
bool IsNextSwing(const uint8_t *spellRecord);
bool ResetsSwing(const uint8_t *spellRecord);

} // namespace Combat::Swing
