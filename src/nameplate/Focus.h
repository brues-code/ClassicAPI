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
#include "target/SoftInteract.h"
#include "target/SoftUnit.h"

#include <cstdint>

namespace NamePlate::Focus {

// How far a plate's unit stands above the others, as 3.80.2 ranks it
// (FUN_14194e8b0, kept at plate+0x2A0): 4 the target, 3 the soft enemy, 2 the
// soft friend, 1 the soft interact unit, 0 any other.
inline int Rank(uint64_t guid) {
    if (guid == 0)
        return 0;
    if (guid == Game::Read<uint64_t>(Offsets::VAR_CURRENT_SELECTION_GUID_LO))
        return 4;
    if (guid == Target::SoftUnit::Get(Target::SoftUnit::Side::Enemy))
        return 3;
    if (guid == Target::SoftUnit::Get(Target::SoftUnit::Side::Friend))
        return 2;
    return guid == Target::SoftInteract::Get() ? 1 : 0;
}

} // namespace NamePlate::Focus
