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

// The damage meter's totals: sessions -> sources -> spells -> targets, for
// each of retail's storages (Enum.DamageMeterStorageType), and a list of
// deaths, fed with neutral events. Nothing here knows where an event comes
// from: the live front end (damagemeter/Live.cpp) feeds it from the combat
// log entries, and the replay can feed it from a recording with its own unit
// keys. The caller resolves each unit's identity and owner; the meter applies
// retail's rules for which storage an event fills.
//
// Times are milliseconds on the caller's clock, any epoch, as long as it only
// moves forward.

#include <cstdint>
#include <deque>
#include <map>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace DamageMeter {

// Enum.DamageMeterType.
enum Type : int {
    TYPE_DAMAGE_DONE = 0,
    TYPE_DPS = 1,
    TYPE_HEALING_DONE = 2,
    TYPE_HPS = 3,
    TYPE_ABSORBS = 4,
    TYPE_INTERRUPTS = 5,
    TYPE_DISPELS = 6,
    TYPE_DAMAGE_TAKEN = 7,
    TYPE_AVOIDABLE_DAMAGE_TAKEN = 8,
    TYPE_DEATHS = 9,
    TYPE_ENEMY_DAMAGE_TAKEN = 10,
    TYPE_COUNT = 11,
};

// Enum.DamageMeterSessionType.
enum SessionType : int {
    SESSION_OVERALL = 0,
    SESSION_CURRENT = 1,
    SESSION_EXPIRED = 2,
    SESSION_TYPE_COUNT = 3,
};

// Enum.DamageMeterSourceDisplayType.
enum SourceDisplayType : int {
    DISPLAY_NONE = 0,
    DISPLAY_ALLY = 1,
    DISPLAY_ENEMY = 2,
};

// Enum.DamageMeterSpellDetailsDisplayType: how a source's spell lines are
// listed for a type (3.80.2's FUN_142987a80 switch).
enum SpellDetailsDisplayType : int {
    DETAILS_SPELL_CASTED = 0,               // DamageDone .. Absorbs: one line a spell
    DETAILS_UNIT_SPECIFIC_SPELL_CASTED = 1, // DamageTaken, Avoidable: a spell and attacker
    DETAILS_SPELL_AFFECTED = 2,             // Interrupts, Dispels: the spell stopped
    DETAILS_DEATHS = 3,                     // Deaths: the hits of one death
    DETAILS_ENEMY_DAMAGE_TAKEN = 4,         // EnemyDamageTaken: one line an attacker
};

// The SpellDetailsDisplayType of a DamageMeterType; DETAILS_SPELL_CASTED for a
// value that is not one.
int DetailsOf(int type);

// Enum.DamageMeterStorageType: what the meter keeps. Two types read one
// storage (DamageDone and Dps, HealingDone and Hps), as in retail.
enum Storage : int {
    STORAGE_DAMAGE = 0,
    STORAGE_HEALING_AND_ABSORBS = 1,
    STORAGE_ABSORBS = 2,
    STORAGE_INTERRUPTS = 3,
    STORAGE_DISPELS = 4,
    STORAGE_DAMAGE_TAKEN = 5,
    STORAGE_AVOIDABLE_DAMAGE_TAKEN = 6,
    STORAGE_DEATHS = 7,
    STORAGE_ENEMY_DAMAGE_TAKEN = 8,
    STORAGE_COUNT = 9,
};

// The storage a DamageMeterType reads, -1 for a value that is not one.
int StorageOf(int type);

// A unit as the meter shows it. `key` is the caller's identity for it: two
// units with one key are one source. The other fields are what the Lua
// tables carry.
struct MeterUnit {
    uint64_t key = 0;            // 0: no unit
    std::string guid;            // the WOWGUID string to push; empty pushes nil
    std::string name;
    std::string classFilename;   // a player's class token ("MAGE"), else ""
    std::string classification;  // UnitClassification's word
    std::string factionGroup;    // a player's "Alliance" / "Horde", else ""
    uint32_t creatureID = 0;     // 0 pushes nil
    bool isPlayer = false;
    bool isPet = false; // a pet, a guardian or a totem: controlled by another unit
    bool isLocalPlayer = false;
    bool ally = false;    // the player, its group, or a unit one of them controls
    bool enemy = false; // hostile or neutral to the player
};

// One side of an event, its owner already resolved by the caller: `unit` is
// who the meter credits (a pet's or a guardian's owner, as retail's
// RedirectSourceToOwner), and `petName` the name of the minion that acted
// when it was one, else "".
struct Actor {
    MeterUnit unit;
    std::string petName;
};

enum class EventKind {
    Damage,    // amount, absorbed, overkill, periodic, instanced
    Heal,      // amount, overhealing
    Interrupt, // the spell the source interrupted
    Dispel,    // the spell the source dispelled
    Death,     // dest died
};

// One combat event. The meter does not check the kind's fields against the
// subevent: the caller maps its own events (a combat log entry, a replay
// line) to these. Deaths take no spell; the meter keeps the killing hit.
struct MeterEvent {
    EventKind kind = EventKind::Damage;
    int64_t timeMs = 0;
    Actor source;
    Actor dest;
    uint32_t spellID = 0;
    double amount = 0;   // a hit's damage without what was absorbed; 0 when all of it was
    double absorbed = 0;
    double overkill = 0;
    double overhealing = 0;
    bool periodic = false;  // a tick of an aura, which starts no session
    bool instanced = false; // in a dungeon or a raid, where overkill is left out
    int deathRecapID = 0;   // a Death's C_DeathRecap ID; 0 for none
};

// Whether the event starts a session when none is running: damage between an
// ally and an enemy that is not periodic (1.60.1's 0x141e67690 leaves out its
// event kinds 0x21-0x26, SPELL_PERIODIC_MISSED to SPELL_PERIODIC_LEECH).
bool StartsSession(const MeterEvent &event);

// The amount one spell of a source did to, or took from, one other unit.
struct Target {
    MeterUnit unit;
    double amount = 0;
};

// A spell of a source: its ID and, for a minion's spell credited to its
// owner, the minion's name.
struct SpellKey {
    uint32_t spellID = 0;
    std::string creatureName;
    bool operator<(const SpellKey &o) const {
        return spellID != o.spellID ? spellID < o.spellID : creatureName < o.creatureName;
    }
};

struct Spell {
    SpellKey key;
    double amount = 0;
    std::unordered_map<uint64_t, Target> targets; // by Unit::key
};

// One hit a member of the group took, kept for its next death (a death's lines).
struct DeathHit {
    int64_t timeMs = 0;
    Actor attacker;
    uint32_t spellID = 0;
    double amount = 0; // with what was absorbed
    double overkill = 0;
    bool deadly = false;
};

// A source of a storage, or one death in Totals::deaths: a death is a source
// of its own (3.80.2's map<int, SourceCombatData> at session +0x30), with its
// time, its C_DeathRecap ID and the hits before it.
struct Source {
    MeterUnit unit;
    double total = 0; // a death: 1
    std::map<SpellKey, Spell> spells;
    int64_t deathMs = 0;
    int deathRecapID = 0; // 0 for none
    std::vector<DeathHit> hits;
};

// Every storage's sources, by Unit::key, and the deaths in the order they
// came. storages[STORAGE_DEATHS] stays empty.
struct Totals {
    std::unordered_map<uint64_t, Source> storages[STORAGE_COUNT];
    std::vector<Source> deaths;
};

// A session's state (3.80.2's and 1.60.1's +0x04: 1, 2, 3). Combat that ends
// leaves its session closing for kClosingMs, and combat that starts in that
// time goes on with it.
enum class SessionState { Active, Closing, Ended };

constexpr int64_t kClosingMs = 3000;

// A session runs from its start to its last activity (+0x00): the last hit that
// was not periodic, or the end of combat when that is later. While it is active
// or closing it counts up to now (1.60.1's 0x141e66f10).
struct Session {
    uint32_t id = 0;
    std::string name; // "" until an ally fights an enemy
    int64_t startMs = 0;
    int64_t lastActivityMs = 0;
    SessionState state = SessionState::Active;
    Totals totals;
    bool Expired(int64_t nowMs) const; // closing for longer than kClosingMs
    int64_t DurationMs(int64_t nowMs) const;
    // The time from its start to its last activity.
    int64_t ActiveMs() const;
};

// What a C_DamageMeter query reads: totals over a duration. `totals` null is
// an empty session. A duration of 0 pushes durationSeconds nil.
// `timedDeaths` false pushes deathTimeSeconds -1 (Overall: "no timestamps
// for overall session", DamageMeterEntry.lua), else the whole seconds from
// `startMs`.
struct View {
    const Totals *totals = nullptr;
    int64_t durationMs = 0;
    bool timedDeaths = false;
    int64_t startMs = 0;
};

class Meter {
public:
    // 30 sessions are kept, oldest first; the 31st drops the oldest
    // (1.60.1's 0x141e67190). Overall keeps what the dropped ones held.
    static constexpr size_t kMaxSessions = 30;
    // A death lists the last 10 hits its unit took in the 5 seconds before it
    // (1.60.1's 0x141f92720).
    static constexpr size_t kDeathHits = 10;
    static constexpr int64_t kDeathHitsMs = 5000;

    // Drops every session and Overall. The next session ID is 1 again, as
    // 3.80.2's reset (FUN_14298b6c0) sets it.
    void Reset();

    // Ends the running session, if any, and starts a new one; returns its ID.
    uint32_t Open(int64_t nowMs, const std::string &name);
    // A session is running: active or closing.
    bool IsOpen() const;
    // Combat ended: an active session closes.
    void BeginClosing(int64_t nowMs);
    // Combat started again: a closing session is active again.
    void Resume(int64_t nowMs);
    // Ends a session that closed for longer than kClosingMs, at its last
    // activity. Returns the storages it holds data in, as bits (1 <<
    // STORAGE_*), 0 when no session ended.
    uint32_t Expire(int64_t nowMs);
    // An encounter started: a session that has run for kEncounterJoinMs or
    // less becomes the encounter's, else that session ends and a new one
    // starts. Returns true for a new one.
    bool StartEncounter(int64_t nowMs, const std::string &name);

    // Adds the event to the latest session and to Overall; damage and healing
    // only while that session runs. Returns the storages it changed as bits
    // (1 << Storage), 0 when it fills none. Deaths need the hits before them:
    // the meter keeps each member's last kDeathHits hits taken, also between
    // sessions.
    uint32_t Feed(const MeterEvent &event);

    // The sessions kept, oldest first.
    const std::deque<Session> &Sessions() const { return sessions_; }
    // The latest session, or null.
    const Session *Current() const;
    const Session *Find(uint32_t sessionID) const;

    View ViewOfType(int sessionType, int64_t nowMs) const;
    View ViewOfSession(uint32_t sessionID, int64_t nowMs) const;

private:
    static constexpr int64_t kEncounterJoinMs = 3000;

    void End(int64_t endMs);
    void Add(int storage, const Actor &subject, const Actor &other, uint32_t spellID,
             const std::string &creatureName, double amount);
    void Name(const MeterEvent &event);

    std::deque<Session> sessions_;
    uint32_t nextID_ = 1;
    Totals overall_;
    int64_t overallClosedMs_ = 0; // the ended sessions' time since the reset
    std::unordered_map<uint64_t, std::deque<DeathHit>> lastHits_;
};

} // namespace DamageMeter
