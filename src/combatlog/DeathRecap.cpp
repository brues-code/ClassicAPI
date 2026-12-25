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

// Death recap — 1.60.1's, which the client builds from its own combat log; the
// server sends nothing for it. 3.80.2 has the same recap for the local player
// alone (5 entries, 15 slots); 4.3.4 and 3.3.5 have none.
//
// 0x141F92720 (the UNIT_DIED handler), when the unit that died is the player
// or a member of its group (0x141E67090, by GUID: a member's pet has none):
// walk the kept log newest first over the entries whose target is the unit,
// stopping at the unit's previous death (UNIT_DIED, UNIT_DESTROYED,
// UNIT_DISSIPATES). Keep at most 10 entries of the damage events in the mask
// 0x85640000320B whose amount past the overkill is above 0, and every
// SPELL_INSTAKILL. An entry with overkill starts the list over: the hit that
// killed comes first. Each death takes the next recap ID; a death with entries
// is kept, with the unit's maximum health and whether it is the player's own,
// in the next of 60 slots. The UNIT_DIED entry carries the ID, -1 when nothing
// was kept.
//
// The C_DeathRecap functions find a recap by ID (0x141F925D0); with none
// given, the newest of the player's own. GetRecapEvents returns nothing for an
// unknown ID. Leaving the world empties the slots and restarts the IDs
// (3.80.2's FUN_14143d830, with the combat log), which here is the glue pass
// that empties History.
//
// 1.12's server sends the damage logs to every player who can see the fight,
// group or not, so a member's recap holds what the player's would. The death
// comes from the unit's health field: a member who dies out of view has none.
//
// Ours differs in one case: in a battleground or an arena 1.60.1 keeps every
// player's deaths, the enemies' too; ours keeps the group's, so that those do
// not push the player's own out of the slots.

#include "combatlog/DeathRecap.h"

#include "Game.h"
#include "Offsets.h"
#include "combatlog/Entry.h"
#include "combatlog/History.h"
#include "group/Roster.h"
#include "object/Resolve.h"
#include "unit/Identity.h"

#include <cstdio>
#include <utility>
#include <vector>

namespace CombatLog::DeathRecap {

namespace {

constexpr int kRecaps = 60;
constexpr size_t kEvents = 10;

// The damage events a recap keeps, by Subevent bit: ENVIRONMENTAL_DAMAGE,
// SWING_DAMAGE, RANGE_DAMAGE, SPELL_DAMAGE, SPELL_DRAIN, SPELL_LEECH,
// SPELL_PERIODIC_DAMAGE, _DRAIN, _LEECH, DAMAGE_SHIELD, DAMAGE_SPLIT, and 47,
// which 1.12 never logs.
constexpr uint64_t kDamageEvents = 0x85640000320BULL;

// 3.80.2's UNIT_DISSIPATES, which 1.12 never logs (Deaths.cpp).
constexpr int UNIT_DISSIPATES = 49;

struct Recap {
    int id = 0; // 0: an empty slot (IDs start at 1)
    bool own = false; // the player's death, not a group member's
    double maxHealth = 0;
    std::vector<Entry> events;
};

Recap g_recaps[kRecaps];
int g_lastID = 0;
int g_slot = 0; // the newest recap's

// The values the handler reads from every entry it weighs, whatever its
// suffix: the amount (3.80.2 +0x18c, 1.60.1 +0x384) and the overkill (+0x194,
// +0x38c). In 3.80.2's drain suffix those are the power type and the alternate
// power type, so a drain counts only when its power type is above 0.
int Amount(const Entry &e) { return (e.info & (INFO_DAMAGE | INFO_DRAIN)) ? e.v[1] : 0; }

int Overkill(const Entry &e) {
    if (e.info & INFO_DAMAGE)
        return e.v[2];
    return (e.info & INFO_DRAIN) ? e.v[3] : 0;
}

bool IsDamageEvent(int event) {
    return event >= 0 && event < 64 && ((kDamageEvents >> event) & 1) != 0;
}

const Recap *Find(int id) {
    if (id <= 0)
        return nullptr;
    for (const Recap &r : g_recaps) {
        if (r.id == id)
            return &r;
    }
    return nullptr;
}

const Recap *FindNewestOwn() {
    for (int i = 0; i < kRecaps; ++i) {
        const Recap &r = g_recaps[(g_slot - i + kRecaps) % kRecaps];
        if (r.id != 0 && r.own)
            return &r;
    }
    return nullptr;
}

// The recap an optional ID argument names: none given, the newest of the
// player's own; -1, none.
const Recap *ArgRecap(void *L) {
    if (!Game::Lua::IsNumber(L, 1))
        return FindNewestOwn();
    return Find(static_cast<int>(Game::Lua::ToNumber(L, 1)));
}

void Reset() {
    for (Recap &r : g_recaps)
        r = Recap{};
    g_lastID = 0;
    g_slot = 0;
}

const Game::GlueModuleAutoRegister _gluereg{&Reset};

// C_DeathRecap.GetRecapEvents([recapID]) -> events | nothing
int __fastcall Script_GetRecapEvents(void *L) {
    const Recap *r = ArgRecap(L);
    if (r == nullptr)
        return 0;
    Game::Lua::NewTable(L);
    for (size_t i = 0; i < r->events.size(); ++i) {
        Game::Lua::PushNumber(L, static_cast<double>(i + 1));
        PushTable(L, r->events[i]);
        Game::Lua::SetFieldNumber(L, "currentHP", r->events[i].currentHP);
        Game::Lua::SetTable(L, -3);
    }
    return 1;
}

// C_DeathRecap.GetRecapLink([recapID]) -> link (FUN_1414406f0)
int __fastcall Script_GetRecapLink(void *L) {
    const Recap *r = ArgRecap(L);
    if (r == nullptr) {
        Game::Lua::PushString(L, Game::Lua::GlobalTextOr("DEATH_RECAP_TEXT", ""));
        return 1;
    }
    char link[256];
    std::snprintf(link, sizeof link, Game::Lua::GlobalTextOr("DEATH_RECAP_LINK", ""), r->id);
    Game::Lua::PushString(L, link);
    return 1;
}

// C_DeathRecap.GetRecapMaxHealth([recapID]) -> maxHealth
int __fastcall Script_GetRecapMaxHealth(void *L) {
    const Recap *r = ArgRecap(L);
    Game::Lua::PushNumber(L, r != nullptr ? r->maxHealth : 0);
    return 1;
}

// C_DeathRecap.HasRecapEvents([recapID]) -> hasEvents
int __fastcall Script_HasRecapEvents(void *L) {
    Game::Lua::PushBool(L, ArgRecap(L) != nullptr);
    return 1;
}

const Game::Doc::Field kRecapArgs[] = {
    Game::Doc::Opt("recapID", "number", nullptr, "The latest recap of your own deaths when nil."),
};
const Game::Doc::Field kEventsRets[] = {
    Game::Doc::Opt("events", "table", nullptr,
                   "Up to 10 combat log events, newest first, each with currentHP. Nothing is "
                   "returned for an unknown ID."),
};
const Game::Doc::Function kGetRecapEvents{"Returns the hits that a death recap holds.",
                                          kRecapArgs, kEventsRets};
const Game::Doc::Field kLinkRets[] = {
    Game::Doc::Req("link", "string",
                   "A death link to the recap, or DEATH_RECAP_TEXT when no recap has the ID."),
};
const Game::Doc::Function kGetRecapLink{"Returns a chat link to a death recap.", kRecapArgs,
                                        kLinkRets};
const Game::Doc::Field kMaxHealthRets[] = {
    Game::Doc::Req("maxHealth", "number", "0 when no recap has the ID."),
};
const Game::Doc::Function kGetRecapMaxHealth{
    "Returns the maximum health of the unit that died, when it died.", kRecapArgs,
    kMaxHealthRets};
const Game::Doc::Field kHasEventsRets[] = {
    Game::Doc::Req("hasEvents", "bool"),
};
const Game::Doc::Function kHasRecapEvents{"Returns whether a death recap with the ID exists.",
                                          kRecapArgs, kHasEventsRets};

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_DeathRecap", "GetRecapEvents", &Script_GetRecapEvents,
                                     &kGetRecapEvents);
    Game::Lua::RegisterTableFunction("C_DeathRecap", "GetRecapLink", &Script_GetRecapLink,
                                     &kGetRecapLink);
    Game::Lua::RegisterTableFunction("C_DeathRecap", "GetRecapMaxHealth",
                                     &Script_GetRecapMaxHealth, &kGetRecapMaxHealth);
    Game::Lua::RegisterTableFunction("C_DeathRecap", "HasRecapEvents", &Script_HasRecapEvents,
                                     &kHasRecapEvents);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

int OnDeath(uint64_t unit) {
    const bool own = unit != 0 && unit == Unit::Identity::PlayerGuid();
    if (!own && !Group::Roster::IsMember(unit))
        return -1;
    std::vector<Entry> kept;
    History::ForEachNewest([&](const Entry &e) {
        if (e.dest != unit)
            return true;
        if (e.event == UNIT_DIED || e.event == UNIT_DESTROYED || e.event == UNIT_DISSIPATES)
            return false;
        bool keep = e.event == SPELL_INSTAKILL;
        if (IsDamageEvent(e.event)) {
            const int overkill = Overkill(e);
            const int net = overkill < 1 ? Amount(e) : Amount(e) - overkill;
            if (net >= 1) {
                if (overkill > 0)
                    kept.clear();
                keep = true;
            }
        }
        if (keep)
            kept.push_back(e);
        return kept.size() < kEvents;
    });

    const int id = ++g_lastID;
    if (kept.empty())
        return -1;
    g_slot = (g_slot + 1) % kRecaps;
    Recap &r = g_recaps[g_slot];
    r.id = id;
    r.own = own;
    const uint8_t *fields = ::Object::Fields(::Object::ByGuid(Offsets::TYPEMASK_UNIT, unit));
    r.maxHealth =
        fields != nullptr ? Game::Read<uint32_t>(fields, Offsets::OFF_UNIT_FIELD_MAXHEALTH) : 0;
    r.events = std::move(kept);
    return id;
}

} // namespace CombatLog::DeathRecap
