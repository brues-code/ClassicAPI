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

#include "Game.h"
#include "Offsets.h"
#include "group/Roster.h"

#include <cstdint>

namespace Group::Info {

namespace {

bool InRaid() { return Group::Roster::RaidCount() > 0; }

bool InParty() { return Group::Roster::PartyCount() > 0; }

// 3.80.2's group picker FUN_141801210, which IsInGroup, IsInRaid and
// GetNumGroupMembers share: a number 1 or 2 picks the home or the instance
// group; anything else, or no argument, the instance group while there is
// one, else the home group. 1.12 has only the home group (a battleground
// puts the player in an ordinary raid), so only an explicit 2 picks none.
bool PicksHomeGroup(void *L) {
    return !(Game::Lua::IsNumber(L, 1) &&
             static_cast<int>(Game::Lua::ToNumber(L, 1)) == Group::Roster::kCategoryInstance);
}

// IsInGroup([groupType]) — 3.80.2's 0x141801300: the picked group exists.
int __fastcall Script_IsInGroup(void *L) {
    Game::Lua::PushBool(L, PicksHomeGroup(L) && (InRaid() || InParty()));
    return 1;
}

// IsInRaid([groupType]) — 3.80.2's 0x141801380: the picked group exists and
// is a raid (its flags +0x190 & 2).
int __fastcall Script_IsInRaid(void *L) {
    Game::Lua::PushBool(L, PicksHomeGroup(L) && InRaid());
    return 1;
}

// GetNumGroupMembers([groupType]) — 3.80.2's 0x1418012C0: the picked group's
// member count (+0x178), 0 when there is none: the raid roster (you
// included) in a raid, the party slots plus you in a party.
int __fastcall Script_GetNumGroupMembers(void *L) {
    int count = 0;
    if (PicksHomeGroup(L)) {
        if (InRaid())
            count = Group::Roster::RaidCount();
        else if (InParty())
            count = Group::Roster::PartyCount() + 1;
    }
    Game::Lua::PushNumber(L, count);
    return 1;
}

const Game::Doc::Field kGroupTypeArgs[] = {
    Game::Doc::Opt("groupType", "number", nullptr,
                   "LE_PARTY_CATEGORY_HOME (1) or LE_PARTY_CATEGORY_INSTANCE (2). This client has "
                   "no instance group, so 2 gives false."),
};
const Game::Doc::Field kIsInRaidRets[] = {
    Game::Doc::Req("isInRaid", "bool"),
};
const Game::Doc::Function kIsInRaid{"Returns whether the player is in a raid group.",
                                    kGroupTypeArgs, kIsInRaidRets, "PartyInfoGlobals"};

const Game::Doc::Field kIsInGroupRets[] = {
    Game::Doc::Req("isInGroup", "bool"),
};
const Game::Doc::Function kIsInGroup{"Returns whether the player is in a party or a raid group.",
                                     kGroupTypeArgs, kIsInGroupRets, "PartyInfoGlobals"};

const Game::Doc::Field kNumMembersArgs[] = {
    Game::Doc::Opt("groupType", "number", nullptr,
                   "LE_PARTY_CATEGORY_HOME (1) or LE_PARTY_CATEGORY_INSTANCE (2). This client has "
                   "no instance group, so 2 gives 0."),
};
const Game::Doc::Field kNumMembersRets[] = {
    Game::Doc::Req("numGroupMembers", "number", "Includes the player. 0 when not in a group."),
};
const Game::Doc::Function kGetNumGroupMembers{
    "Returns the number of players in the player's party or raid group.", kNumMembersArgs,
    kNumMembersRets, "PartyInfoGlobals"};

// 3.80.2 sets these with its other LE_ globals (FUN_141686D80).
struct Constant {
    const char *name;
    int value;
};
constexpr Constant kCategoryConstants[] = {
    {"LE_PARTY_CATEGORY_HOME", Group::Roster::kCategoryHome},
    {"LE_PARTY_CATEGORY_INSTANCE", Group::Roster::kCategoryInstance},
    {"NUM_LE_PARTY_CATEGORYS", 2},
};

void RegisterLuaFunctions() {
    Game::Lua::RegisterGlobalFunction("IsInRaid", &Script_IsInRaid, &kIsInRaid);
    Game::Lua::RegisterGlobalFunction("IsInGroup", &Script_IsInGroup, &kIsInGroup);
    Game::Lua::RegisterGlobalFunction("GetNumGroupMembers", &Script_GetNumGroupMembers,
                                      &kGetNumGroupMembers);
    if (void *L = Game::Lua::State()) {
        for (const auto &c : kCategoryConstants)
            Game::Lua::SetGlobalNumber(L, c.name, c.value);
    }
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

} // namespace Group::Info
