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

#include "Game.h"
#include "Offsets.h"
#include "object/Resolve.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

// Shared world-position and facing reads for any CGObject-derived unit.
// The position comes from the object's `GetPosition` virtual (vtable
// slot 5) — the same one `CheckInteractDistance` / `UnitInRange` use —
// and the facing from its `GetFacing` virtual (slot 6).
// Header-only so callers (UnitInRange, CastAtUnit, UseAtUnit) don't
// each re-derive the vtable-slot math.

namespace Unit::Position {

// Reads `obj`'s world position into `out[3]` (x, y, z). Calls
// `obj->vtable[5](outBuf)`; the returned float* may equal `outBuf`
// (object filled it) or point at a cached position field — either
// way the values land in `out`. Returns false if `obj` is null or
// the virtual yields no position (object has no known position yet).
inline bool Read(void *obj, float out[3]) {
    if (obj == nullptr)
        return false;
    auto **vtable = *reinterpret_cast<void ***>(obj);
    using GetPosition_t = float *(__thiscall *)(void *self, float outBuf[3]);
    auto fn = reinterpret_cast<GetPosition_t>(
        vtable[Offsets::OFF_CGOBJECT_VTBL_GET_POSITION / 4]);
    float *p = fn(obj, out);
    if (p == nullptr)
        return false;
    if (p != out) {
        out[0] = p[0];
        out[1] = p[1];
        out[2] = p[2];
    }
    return true;
}

// `obj`'s world facing in radians (0 = north, counter-clockwise, 0..2pi)
// from its `GetFacing` virtual (vtable slot 6). On units and players that
// is CGUnit_C::GetFacing (0x5F1F30): the mover's facing passed through
// CMovement::TransportFacingToWorld (0x7C4AE0), so a unit on a boat or
// zeppelin reads its world facing, not the transport-relative one the
// mover stores.
inline float Facing(void *obj) {
    auto **vtable = *reinterpret_cast<void ***>(obj);
    using GetFacing_t = float(__thiscall *)(void *self);
    return reinterpret_cast<GetFacing_t>(
        vtable[Offsets::OFF_CGOBJECT_VTBL_GET_FACING / 4])(obj);
}

// A unit's own facing as its movement keeps it (transport-local, 0..2pi):
// what CGUnit_C::SetFacing writes. 0 without movement info.
inline float MoverFacing(const void *unit) {
    const uint8_t *mv = Game::Read<const uint8_t *>(unit, Offsets::OFF_UNIT_MOVEMENT_INFO_PTR);
    return mv != nullptr ? Game::Read<float>(mv, Offsets::OFF_MOVEMENT_FACING) : 0.0f;
}

// Turns the unit through CGUnit_C::SetFacing (FUN_UNIT_SET_FACING), the
// facing wrapped into 0..2pi. An unchanged facing queues nothing.
inline void SetFacing(void *unit, uint32_t now, float facing) {
    constexpr float kTwoPi = 6.28318530717959f;
    facing = std::fmod(facing, kTwoPi);
    if (facing < 0.0f)
        facing += kTwoPi;
    if (std::fabs(facing - MoverFacing(unit)) < 1e-4f)
        return; // still: no event to queue
    using SetFacing_t = void(__fastcall *)(void *unit, void *edx, uint32_t time, float facing);
    reinterpret_cast<SetFacing_t>(static_cast<uintptr_t>(Offsets::FUN_UNIT_SET_FACING))(unit, nullptr, now,
                                                                                       facing);
}

// Convenience: resolve a token and read its position in one step.
inline bool ReadToken(const char *token, float out[3]) {
    return Read(Game::ResolveUnitToken(token), out);
}

// `obj`'s combat reach in yards (UNIT_FIELD_COMBATREACH): the size each
// side adds to a range check, as the engine's spell, interact, loot and
// melee checks add it. 0 for a null object or one whose descriptor is not
// populated yet.
inline float CombatReach(const void *obj) {
    const uint8_t *fields = Object::Fields(obj);
    if (fields == nullptr)
        return 0.0f;
    return Game::Read<float>(fields, Offsets::OFF_UNIT_FIELD_COMBAT_REACH);
}

// `obj`'s bounding radius in yards (UNIT_FIELD_BOUNDINGRADIUS), the
// smaller body size the server's IsWithinDistInMap adds. No client range
// check uses it. 0 for a null object or an unpopulated descriptor.
inline float BoundingRadius(const void *obj) {
    const uint8_t *fields = Object::Fields(obj);
    if (fields == nullptr)
        return 0.0f;
    return Game::Read<float>(fields, Offsets::OFF_UNIT_FIELD_BOUNDING_RADIUS);
}

// Whether two units are in melee range of each other, as 3.80.2 asks it
// (FUN_1414c71e0): both reaches plus the leeway, at least the engine's floor,
// against the full 3D distance. Not the swing gate, which ignores height:
// Combat::Swing::InMeleeRange.
inline bool InMeleeRange(const void *a, const float aPos[3], const void *b, const float bPos[3]) {
    const float leeway = Game::Read<float>(static_cast<uintptr_t>(Offsets::VAR_MELEE_REACH_LEEWAY));
    const float floor = Game::Read<float>(static_cast<uintptr_t>(Offsets::VAR_MELEE_REACH_MIN));
    const float range = std::max(CombatReach(a) + CombatReach(b) + leeway, floor);
    const float dx = aPos[0] - bPos[0], dy = aPos[1] - bPos[1], dz = aPos[2] - bPos[2];
    return dx * dx + dy * dy + dz * dz < range * range;
}

} // namespace Unit::Position
