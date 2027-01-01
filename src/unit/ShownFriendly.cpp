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

// nameplateUnattackablePlayersFriendly: a player of the other faction that
// the active player cannot attack (no PvP flag) is shown as a friend, and so
// are the units it owns. Display only: the nameplate's side (nameplate/Side)
// and bar colour, and the colour of the name and the selection circle
// (unit/SelectionColor) ask Subject; attacking, targeting and UnitIsFriend
// do not.
//
// No Blizzard client has the cvar. 1.12's plate gate and 3.80.2's
// (FUN_1415d54e0) both want a player to cooperate, the same faction group,
// before its plate is friendly. 3.80.2 does judge an owned unit by its
// owner; 1.12 judges it by its own reaction, so a summoned unit with its
// owner's faction and no UNIT_FLAG_PLAYER_CONTROLLED counts as attackable
// even though its owner is not.
//
// The engine redraws a unit whose relation to the player changed with
// RefreshReaction (the PvP flag, faction, duel team and player flags call
// it). That does not reach all that Subject depends on: the other flags
// CanAttack reads (a flight path), an owned unit that is not its owner's
// summon or charm (a totem, guardian or companion), an owner that comes into
// view after its unit, and the cvar. So the tick compares the units shown as
// friends with the last frame's, and runs RefreshReaction on each one that
// joined or left.

#include "ShownFriendly.h"

#include "Game.h"
#include "Offsets.h"
#include "cvar/Factory.h"
#include "object/Resolve.h"
#include "tick/WorldTick.h"
#include "unit/Flags.h"
#include "unit/Identity.h"
#include "unit/Relation.h"

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <vector>

namespace Unit::ShownFriendly {

namespace {

CVar::Factory::Handle g_cvar = nullptr;

bool Enabled() { return CVar::Factory::GetInt(g_cvar) != 0; }

// The units shown as friends at the last tick, sorted.
std::vector<uint64_t> g_shown;

void OnWorldTick() {
    const bool enabled = Enabled();
    if (!enabled && g_shown.empty())
        return;

    std::vector<uint64_t> shown;
    const uint8_t *player = Unit::Identity::PlayerObject();
    if (enabled && player != nullptr) {
        shown.reserve(g_shown.size());
        ::Object::ForEachVisible([&](uint64_t guid) {
            const void *unit = ::Object::ByGuid(Offsets::TYPEMASK_UNIT, guid);
            if (unit != nullptr && Subject(player, unit) != nullptr)
                shown.push_back(guid);
            return true;
        });
        std::sort(shown.begin(), shown.end());
    }

    std::vector<uint64_t> changed;
    std::set_symmetric_difference(shown.begin(), shown.end(), g_shown.begin(), g_shown.end(),
                                  std::back_inserter(changed));
    g_shown.swap(shown);
    // RefreshReaction runs UNIT_FACTION handlers, so each unit is looked up
    // again. One that left the view needs no redraw.
    for (const uint64_t guid : changed) {
        using RefreshReaction_t = void(__thiscall *)(void *unit);
        if (void *unit = ::Object::ByGuid(Offsets::TYPEMASK_UNIT, guid))
            reinterpret_cast<RefreshReaction_t>(Offsets::FUN_UNIT_REFRESH_REACTION)(unit);
    }
}

const Tick::WorldTick::AutoSubscribe _tick{&OnWorldTick};

void Register() {
    g_cvar = CVar::Factory::Register(
        "nameplateUnattackablePlayersFriendly",
        "Show players of the other faction that you cannot attack, and their units, as friendly.",
        Offsets::CVAR_CATEGORY_GAME, "0");
}

const Game::ModuleAutoRegister _autoreg{&Register};

} // namespace

const void *OwningPlayer(const void *unit) {
    using ControllingPlayer_t = void *(__fastcall *)(const void *unit);
    const void *owner =
        reinterpret_cast<ControllingPlayer_t>(Offsets::FUN_UNIT_CONTROLLING_PLAYER)(unit);
    return owner == unit ? nullptr : owner;
}

const void *Subject(const void *player, const void *unit) {
    if (!Enabled())
        return nullptr;
    const void *subject =
        Unit::Flags::IsPlayerObject(static_cast<const uint8_t *>(unit)) ? unit : OwningPlayer(unit);
    if (subject == nullptr || subject == player || Unit::Relation::CanCooperate(player, subject) ||
        Unit::Relation::CanAttack(player, subject))
        return nullptr;
    return subject;
}

} // namespace Unit::ShownFriendly
