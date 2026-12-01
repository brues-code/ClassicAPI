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

// `Pet::ExtendedBar` — pet action slots 11..18, the camelot gamepad possess
// bar's storage (C_GamepadUI), after the 10 the server keeps
// (Offsets::PET_ACTION_SLOT_COUNT). Client-side: each pet keeps its own 8
// slots, keyed by its creature entry, in the character's WTF folder.
// GetPetActionInfo, GetPetActionCooldown, PickupPetAction, CastPetAction,
// TogglePetAutocast and GameTooltip:SetPetAction take them.

#include "Offsets.h"

#include <cstdint>

namespace Pet::ExtendedBar {

// 0-based bounds: slot0 10 is Lua slot 11, slot0 17 is Lua slot 18.
constexpr int kFirstSlot0 = Offsets::PET_ACTION_SLOT_COUNT;
constexpr int kSlotCount = 8;
constexpr int kEndSlot0 = kFirstSlot0 + kSlotCount;

inline bool Owns(int slot0) { return slot0 >= kFirstSlot0 && slot0 < kEndSlot0; }

// The slot's word for the current pet, in the engine's slot-word form with
// the pet's live autocast bits; 0 for an empty slot, no pet, or a slot0 not
// ours.
uint32_t Word(int slot0);

} // namespace Pet::ExtendedBar
