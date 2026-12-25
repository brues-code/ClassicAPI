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

// Type-wide watchers of unit fields: one callback for every unit whose field a
// server update changes, on the list the engine's own unit handlers are on
// (FUN_TYPE_OBSERVER_REGISTER; CGUnit_C::RegisterFieldWatchers, 0x006041F0).
namespace Unit::FieldWatch {

// `oldValue` is the field before the update: the update copies a watched field
// just before it writes it (0x00466590). The new value is on the unit. Returns
// 1. The arguments are the engine's (Offsets.h, Observer callback ABI).
using Callback_t = int(__fastcall *)(uint32_t fieldOffset, uint32_t size, uint32_t guidLo,
                                     uint32_t guidHi, const void *oldValue, void *userArg);

// Watches the 4-byte field at `fieldOffset` (OFF_UNIT_FIELD_*). Call it from a
// ModuleAutoRegister function, so on every in-world registration pass: the
// first pass of a session runs in CGGameUI::InitializeGame, after
// MirrorInitialize has built the tables the watcher's copy offset comes from.
// The watcher already there is removed first, so `/reload` stacks no second
// one.
void Watch(uint32_t fieldOffset, Callback_t callback);

inline uint64_t Guid(uint32_t lo, uint32_t hi) { return (static_cast<uint64_t>(hi) << 32) | lo; }

} // namespace Unit::FieldWatch
