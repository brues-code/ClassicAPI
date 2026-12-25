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

// The server sends most damage and heal messages from the handler that deals
// them, and the unit's health in the update that ends the tick, so a message's
// target still shows the health before it (verified live: a target at 148, 113,
// 91, 63, 37, 10 of 194 under Fireballs of 34, 22, 27, 26, 27, then the kill at
// 10 with a 26). Overkill is the damage past that health and overhealing the
// heal past the missing health: the server's own arithmetic, one tick early. A
// tick's second message on a unit must count its first, so the messages since
// the health field last changed are kept as a change of it.
//
// A melee kill comes the other way round. The server deals the swing before it
// sends the swing's message (tortoise Unit::AttackerStateUpdate:
// DealMeleeDamage, then SendAttackStateUpdate, "in sniffs"), and Unit::Kill
// sends the health of 0 at once, so the field reads 0 when the killing blow's
// message arrives. The field's watcher gets the health it had before: that,
// with the messages since it was set, is what the killing blow had to take.
// A swing whose proc already killed finds nothing left, and is all overkill.

#include "combatlog/PredictedHealth.h"

#include "Game.h"
#include "Offsets.h"
#include "object/Resolve.h"
#include "time/Clock.h"
#include "unit/FieldWatch.h"

#include <algorithm>
#include <iterator>
#include <unordered_map>

namespace CombatLog::PredictedHealth {

namespace {

// The messages on a unit since its health field last changed. A create block,
// for a unit that comes back into view, takes no copy of the old fields
// (0x00466590), so its change may reach no watcher: the messages count only
// while the field has the value they came on.
struct Pending {
    int field = 0;
    int change = 0;       // what they do to the unit's health
    uint32_t sinceMs = 0; // the first of them
};

// The field answers a tick's messages at the end of that tick, and a killing
// blow's message comes right behind the 0. So messages the field has not
// answered this long after the first of them cost the unit no health (one whose
// health the server keeps from falling further: a game master in god mode, a
// creature a script holds at 1), and counting on would leave it none. A server
// tick, with room for its packets to reach the client in two frames.
constexpr uint32_t kStaleMs = 1000;

// The units with messages the field can still answer; Count drops the rest.
std::unordered_map<uint64_t, Pending> g_pending;

// A server that hides health sends a percentage with this maximum (tortoise-
// wow Object::BuildValuesUpdate with ShowHealthValues off — the stock setting,
// for every unit outside the player's group; Turtle shows real values). Its
// damage would read as overkill, so such a unit gets none.
constexpr int kHiddenMaxHealth = 100;

bool Stale(const Pending &p, uint32_t now) {
    return Time::Clock::Elapsed(p.sinceMs, now) > kStaleMs;
}

// The unit's health with the messages since its field became `field`.
int Predict(uint64_t guid, int field, uint32_t now) {
    const auto it = g_pending.find(guid);
    if (it == g_pending.end() || it->second.field != field || Stale(it->second, now))
        return field;
    return field + it->second.change;
}

void Count(uint64_t guid, int field, int change, uint32_t now) {
    for (auto it = g_pending.begin(); it != g_pending.end();)
        it = Stale(it->second, now) ? g_pending.erase(it) : std::next(it);
    Pending &p = g_pending.try_emplace(guid, Pending{field, 0, now}).first->second;
    if (p.field != field)
        p = {field, 0, now};
    p.change += change;
}

const uint8_t *UnitFields(uint64_t guid) {
    const void *unit = ::Object::ByGuid(Offsets::TYPEMASK_UNIT, guid);
    return unit != nullptr ? ::Object::Fields(unit) : nullptr;
}

// A changed field already counts the messages before it. The exception is the
// drop to 0, which the killing blow's message may still follow: the health
// they left the unit is kept for it, as a change from 0.
int __fastcall OnHealthChanged(uint32_t, uint32_t, uint32_t guidLo, uint32_t guidHi,
                               const void *oldValue, void *) {
    const uint64_t guid = Unit::FieldWatch::Guid(guidLo, guidHi);
    const uint32_t now = Time::Clock::NowMs();
    const int left = Predict(guid, *static_cast<const int *>(oldValue), now);
    g_pending.erase(guid);
    const uint8_t *fields = UnitFields(guid);
    if (left > 0 && fields != nullptr &&
        Game::Read<int>(fields, Offsets::OFF_UNIT_FIELD_HEALTH) == 0)
        Count(guid, 0, left, now);
    return 1;
}

void RegisterWatcher() {
    Unit::FieldWatch::Watch(Offsets::OFF_UNIT_FIELD_HEALTH, &OnHealthChanged);
}

const Game::ModuleAutoRegister _autoreg{&RegisterWatcher};

} // namespace

Hit Damage(uint64_t guid, int amount) {
    const uint8_t *fields = UnitFields(guid);
    if (fields == nullptr)
        return {};
    const int field = Game::Read<int>(fields, Offsets::OFF_UNIT_FIELD_HEALTH);
    if (Game::Read<int>(fields, Offsets::OFF_UNIT_FIELD_MAXHEALTH) == kHiddenMaxHealth)
        return {field, 0};
    const uint32_t now = Time::Clock::NowMs();
    const int health = std::max(Predict(guid, field, now), 0);
    if (amount <= 0)
        return {health, 0};
    const int overkill = std::max(amount - health, 0);
    Count(guid, field, overkill - amount, now);
    return {health, overkill};
}

int Heal(uint64_t guid, int amount) {
    const uint8_t *fields = UnitFields(guid);
    if (amount <= 0 || fields == nullptr)
        return 0;
    const int max = Game::Read<int>(fields, Offsets::OFF_UNIT_FIELD_MAXHEALTH);
    if (max == kHiddenMaxHealth)
        return 0;
    const uint32_t now = Time::Clock::NowMs();
    const int field = Game::Read<int>(fields, Offsets::OFF_UNIT_FIELD_HEALTH);
    const int overhealing = std::clamp(amount - (max - Predict(guid, field, now)), 0, amount);
    Count(guid, field, amount - overhealing, now);
    return overhealing;
}

} // namespace CombatLog::PredictedHealth
