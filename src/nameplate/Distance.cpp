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

// The `nameplateMaxDistance` cvar, as the 3.80.2 client has it: the farthest,
// in yards, that a unit shows a nameplate. Registered at 0x1401973C0 with help
// "The max distance to show nameplates.", category Game and default 41 (60 in
// a build whose flag FUN_1401F7EF0 is off), and read clamped to 0..1000
// (FUN_1419B7050). Classic Era's default is 41 too.
//
// 1.12's plate gate compares the squared distance from the camera's unit with
// VAR_NAMEPLATE_RANGE_SQ, which starts as the exe's own range: 20 yards in
// the stock 1.12.1 exe, 41 in Turtle's and Octo's. The cvar's change callback
// writes the clamped square there.
//
// nampower's NP_NameplateDistance writes the same float, and both cvars stay:
//   - the first registration in a process applies this cvar's value. When
//     that value is still the default and NP_NameplateDistance holds a value
//     other than its own default (nampower registers it with the range the
//     engine had then, before any UI loads), this cvar takes that value and
//     saves it, so a range set through nampower is kept;
//   - a later registration (each /reload) applies nothing, so a range set
//     through nampower during the session stays;
//   - otherwise the cvar set last wins.

#include "Game.h"
#include "Offsets.h"
#include "cvar/Factory.h"

#include <algorithm>
#include <cstdlib>

namespace NamePlate::Distance {

namespace {

using CVar::Factory::Handle;

bool g_registering = false;
bool g_applied = false;

double Number(const char *value) { return value != nullptr ? std::atof(value) : 0.0; }

int __fastcall OnChange(Handle, const char *, const char *value, void *) {
    if (value == nullptr || (g_registering && g_applied))
        return 1;
    const float yards = std::clamp(static_cast<float>(Number(value)), 0.0f, 1000.0f);
    Game::Ref<float>(Offsets::VAR_NAMEPLATE_RANGE_SQ) = yards * yards;
    return 1;
}

// nampower's range, when the player set one there.
const char *NampowerRange() {
    Handle np = CVar::Factory::Find("NP_NameplateDistance");
    if (np == nullptr)
        return nullptr;
    const char *value = CVar::Factory::GetString(np);
    if (value == nullptr || Number(value) == Number(CVar::Factory::GetDefaultString(np)))
        return nullptr;
    return value;
}

void Register() {
    g_registering = true;
    Handle cvar = CVar::Factory::Register("nameplateMaxDistance", "The max distance to show nameplates.",
                                          Offsets::CVAR_CATEGORY_GAME, "41", &OnChange);
    g_registering = false;
    if (cvar == nullptr || g_applied)
        return;
    g_applied = true;
    if (Number(CVar::Factory::GetString(cvar)) != Number(CVar::Factory::GetDefaultString(cvar)))
        return;
    if (const char *range = NampowerRange())
        CVar::Factory::SetString(cvar, range);
}

const Game::ModuleAutoRegister _autoreg{&Register};

} // namespace

} // namespace NamePlate::Distance
