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

// nameplateUnattackablePlayersFriendly on the plates themselves
// (Unit::ShownFriendly has the rule). The plate gate's two side questions and
// the bar colour's two reaction questions are redirected: a unit shown as a
// friend cooperates, cannot be attacked and reacts as a friend. The engine
// does the rest as for any friend: the friendly switch, no plate for a totem,
// the player colour on a player's bar and the friendly one on another unit's.
//
// Side.h answers the same question for the modules that ask it outside the
// gate.

#include "Common.h"
#include "Game.h"
#include "Offsets.h"
#include "unit/Relation.h"
#include "unit/ShownFriendly.h"

#include <cstdint>
#include <initializer_list>

namespace NamePlate::Side {

namespace {

bool ShownFriendly(const void *player, const void *unit) {
    return Unit::ShownFriendly::Subject(player, unit) != nullptr;
}

// The calls are `__thiscall(self, other)`, ret 4: the stack of a `__fastcall`
// with an unused EDX.
bool __fastcall GateCanCooperate(const void *player, void *, const void *unit) {
    return Unit::Relation::CanCooperate(player, unit) || ShownFriendly(player, unit);
}

bool __fastcall GateCanAttack(const void *player, void *, const void *unit) {
    return Unit::Relation::CanAttack(player, unit) && !ShownFriendly(player, unit);
}

int __fastcall BarReaction(const void *unit, void *, const void *player) {
    return ShownFriendly(player, unit) ? Offsets::UNIT_REACTION_FRIENDLY
                                       : Unit::Relation::Reaction(unit, player);
}

void Register() {
    Common::RedirectCall(Offsets::CALL_NAMEPLATE_GATE_CAN_COOPERATE,
                         Offsets::FUN_UNIT_CAN_COOPERATE,
                         reinterpret_cast<const void *>(&GateCanCooperate));
    Common::RedirectCall(Offsets::CALL_NAMEPLATE_GATE_CAN_ATTACK, Offsets::FUN_UNIT_CAN_ATTACK,
                         reinterpret_cast<const void *>(&GateCanAttack));
    for (const uintptr_t site : {Offsets::CALL_NAMEPLATE_BAR_REACTION_HOSTILE,
                                 Offsets::CALL_NAMEPLATE_BAR_REACTION_FRIENDLY})
        Common::RedirectCall(site, Offsets::FUN_UNIT_REACTION,
                             reinterpret_cast<const void *>(&BarReaction));
}

const Game::ModuleAutoRegister _autoreg{&Register};

} // namespace

} // namespace NamePlate::Side
