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

// The C_DamageMeter tables, as the 3.80.2 client builds them: the session
// (FUN_14191e340), the source (FUN_14191ebe0) and their lines (FUN_142987a80).
// Field names and types are retail's (DamageMeterDocumentation.lua). 1.12 has
// no specializations, so specIconID is 0, and no avoidable-spell list, so
// isAvoidable is false.
//
// Numbers:
//   - durations are whole seconds (ms / 1000), nil for 0 ms;
//   - a source's amountPerSecond is its amount over those whole seconds, 0
//     under a second; a line's is its amount over the exact seconds; both are
//     0 for Interrupts, Dispels and Deaths;
//   - deathTimeSeconds is the whole seconds from the session's start, -1 in
//     Overall.
//
// A source's lines, by the type's SpellDetailsDisplayType:
//   - SpellCasted: one line a spell; a minion's spells are lines of their own
//     with its name as creatureName; the details are empty.
//   - UnitSpecificSpellCasted: one line a spell and attacking unit, the
//     attacker in the details; isPet tells the source is a pet, isMob the
//     attacker is a creature.
//   - SpellAffected: one line a spell stopped or removed, its count.
//   - Deaths: one line a hit of the death, with its overkill and isDeadly and
//     the attacker's name.
//   - EnemyDamageTaken: one line an attacking unit, spellID 0.
//
// Refill (a ClassicAPI extension): with a caller's table, the session or
// source is written into it, and every nested table already in it (the
// combatSources / combatSpells arrays, each source or line, each line's
// details) is refilled in place, with the entries past the new end and the
// optional fields a source lacks set to nil. Lua 5.0's collector is
// stop-the-world, and a meter window reads its session every frame in
// combat, a table per source each time otherwise.

#include "damagemeter/Tables.h"

#include "Game.h"

#include <algorithm>
#include <map>
#include <string>
#include <vector>

namespace DamageMeter::Tables {

namespace {

namespace Lua = Game::Lua;

// A creature has a creature record; a player or a pet is keyed by its GUID
// (3.80.2's "player-like" sources, unit details +0x54 clear).
bool PlayerLike(const MeterUnit &u) { return u.creatureID == 0; }

bool HasPerSecond(int type) {
    return type != TYPE_INTERRUPTS && type != TYPE_DISPELS && type != TYPE_DEATHS;
}

int64_t WholeSeconds(const View &view) { return view.durationMs / 1000; }

double SourcePerSecond(double amount, const View &view, int type) {
    const int64_t seconds = WholeSeconds(view);
    return HasPerSecond(type) && seconds > 0 ? amount / static_cast<double>(seconds) : 0;
}

double LinePerSecond(double amount, const View &view, int type) {
    return HasPerSecond(type) && view.durationMs > 0
               ? amount / (static_cast<double>(view.durationMs) * 0.001)
               : 0;
}

void SetDurationField(void *L, const View &view, bool refill = false) {
    if (view.durationMs > 0)
        Lua::SetFieldNumber(L, "durationSeconds", static_cast<double>(WholeSeconds(view)));
    else if (refill)
        Lua::SetFieldNil(L, "durationSeconds");
}

// UnitClassification's word for a creature, "" for a player or a pet.
const char *ClassificationOf(const MeterUnit &u) {
    return PlayerLike(u) ? "" : u.classification.c_str();
}

// Opens `t[key]` on the table at the top: leaves the key and a table pushed
// for CloseField, the one already there when refilling, else a new one.
void OpenField(void *L, const char *key, bool refill = false) {
    Lua::PushString(L, key);
    if (refill) {
        Lua::PushValue(L, -1);
        Lua::GetTable(L, -3);
        if (Lua::Type(L, -1) == Lua::TYPE_TABLE)
            return;
        Lua::SetTop(L, -2);
    }
    Lua::NewTable(L);
}

void CloseField(void *L) { Lua::SetTable(L, -3); }

// Pushes the table for entry `i` of the array at the top: the one already
// there when refilling, else a new one. Store it with RawSetI(L, -2, i).
void OpenElement(void *L, int i, bool refill) {
    if (refill) {
        Lua::RawGetI(L, -1, i);
        if (Lua::Type(L, -1) == Lua::TYPE_TABLE)
            return;
        Lua::SetTop(L, -2);
    }
    Lua::NewTable(L);
}

// The result table: the caller's at `bufIdx` when it is a table, else a new
// one (bufIdx 0: always new). Gives whether it refills.
bool OpenResult(void *L, int bufIdx) {
    if (bufIdx != 0)
        return Lua::PushOutTable(L, bufIdx);
    Lua::NewTable(L);
    return false;
}

// The sources in rank order: by amount, the most first; deaths in the order
// they came (3.80.2 walks its death map in key order and does not sort it).
std::vector<const Source *> Ranked(const View &view, int type) {
    std::vector<const Source *> out;
    const int storage = StorageOf(type);
    if (view.totals == nullptr || storage < 0)
        return out;
    if (storage == STORAGE_DEATHS) {
        for (const Source &death : view.totals->deaths)
            out.push_back(&death);
        return out;
    }
    for (const auto &entry : view.totals->storages[storage])
        out.push_back(&entry.second);
    std::sort(out.begin(), out.end(), [](const Source *a, const Source *b) {
        if (a->total != b->total)
            return a->total > b->total;
        return a->unit.name < b->unit.name;
    });
    return out;
}

struct Details {
    std::string unitName;
    std::string unitClassFilename;
    std::string classification;
    bool isPet = false;
    bool isMob = false;
    double amount = 0;
};

struct Line {
    uint32_t spellID = 0;
    double amount = 0;
    double perSecond = 0;
    std::string creatureName;
    double overkill = 0;
    bool deadly = false;
    Details details;
};

Details AttackerDetails(const MeterUnit &attacker, bool sourceIsPet, double amount) {
    Details d;
    d.unitName = attacker.name;
    d.unitClassFilename = attacker.classFilename;
    d.classification = ClassificationOf(attacker);
    d.isPet = sourceIsPet;
    d.isMob = !PlayerLike(attacker);
    d.amount = amount;
    return d;
}

// `byGuid`: the source was asked for by its GUID. 3.80.2's EnemyDamageTaken
// lines then carry no amountPerSecond and no class; asked for by creature ID
// (FUN_14298a680) they carry both.
std::vector<Line> Lines(const Source &source, const View &view, int type, bool byGuid) {
    std::vector<Line> out;
    switch (DetailsOf(type)) {
    case DETAILS_SPELL_CASTED:
        for (const auto &[key, spell] : source.spells) {
            Line line;
            line.spellID = key.spellID;
            line.amount = spell.amount;
            line.perSecond = LinePerSecond(spell.amount, view, type);
            line.creatureName = key.creatureName;
            out.push_back(std::move(line));
        }
        break;
    case DETAILS_UNIT_SPECIFIC_SPELL_CASTED:
        for (const auto &[key, spell] : source.spells) {
            for (const auto &[unitKey, target] : spell.targets) {
                Line line;
                line.spellID = key.spellID;
                line.amount = target.amount;
                line.perSecond = LinePerSecond(target.amount, view, type);
                line.details = AttackerDetails(target.unit, source.unit.isPet, target.amount);
                out.push_back(std::move(line));
            }
        }
        break;
    case DETAILS_SPELL_AFFECTED:
        for (const auto &[key, spell] : source.spells) {
            Line line;
            line.spellID = key.spellID;
            line.amount = spell.amount;
            out.push_back(std::move(line));
        }
        break;
    case DETAILS_DEATHS:
        for (const DeathHit &hit : source.hits) {
            if (hit.attacker.unit.key == 0)
                continue;
            Line line;
            line.spellID = hit.spellID;
            line.amount = hit.amount;
            line.overkill = hit.overkill;
            line.deadly = hit.deadly;
            line.details.unitName = hit.attacker.unit.name;
            out.push_back(std::move(line));
        }
        break;
    case DETAILS_ENEMY_DAMAGE_TAKEN: {
        std::map<uint64_t, std::pair<const MeterUnit *, double>> attackers;
        for (const auto &[key, spell] : source.spells) {
            for (const auto &[unitKey, target] : spell.targets) {
                auto &a = attackers[unitKey];
                a.first = &target.unit;
                a.second += target.amount;
            }
        }
        for (const auto &[unitKey, a] : attackers) {
            Line line;
            line.amount = a.second;
            line.details.unitName = a.first->name;
            if (!byGuid) {
                line.perSecond = LinePerSecond(a.second, view, type);
                line.details.unitClassFilename = a.first->classFilename;
            }
            out.push_back(std::move(line));
        }
        break;
    }
    }
    std::stable_sort(out.begin(), out.end(),
                     [](const Line &a, const Line &b) { return a.amount > b.amount; });
    return out;
}

bool Matches(const MeterUnit &u, bool byGuid, const char *guid, uint32_t creatureID) {
    return byGuid ? u.guid == guid : u.creatureID == creatureID;
}

// The source a SourceFrom* call names: by GUID, else by creature ID, else
// none. A death: the unit's latest in the view (our choice; 3.80.2's death
// lookup takes its map's key 0 whatever the GUID).
const Source *FindSource(const View &view, int storage, bool byGuid, const char *guid,
                         uint32_t creatureID) {
    if (view.totals == nullptr || storage < 0 || (!byGuid && creatureID == 0))
        return nullptr;
    if (storage == STORAGE_DEATHS) {
        const auto &deaths = view.totals->deaths;
        for (auto it = deaths.rbegin(); it != deaths.rend(); ++it) {
            if (Matches(it->unit, byGuid, guid, creatureID))
                return &*it;
        }
        return nullptr;
    }
    for (const auto &entry : view.totals->storages[storage]) {
        if (Matches(entry.second.unit, byGuid, guid, creatureID))
            return &entry.second;
    }
    return nullptr;
}

double DeathTimeSeconds(const Source &source, const View &view) {
    if (!view.timedDeaths)
        return -1;
    const int64_t ms = source.deathMs > view.startMs ? source.deathMs - view.startMs : 0;
    return static_cast<double>(ms / 1000);
}

int DisplayType(const MeterUnit &u) {
    if (!PlayerLike(u))
        return DISPLAY_NONE;
    if (u.ally)
        return DISPLAY_ALLY;
    return u.enemy ? DISPLAY_ENEMY : DISPLAY_NONE;
}

// Fills the details table at the top.
void FillDetails(void *L, const Details &d) {
    Lua::SetFieldString(L, "unitName", d.unitName.c_str());
    Lua::SetFieldString(L, "unitClassFilename", d.unitClassFilename.c_str());
    Lua::SetFieldString(L, "classification", d.classification.c_str());
    Lua::SetFieldBool(L, "isPet", d.isPet);
    Lua::SetFieldBool(L, "isMob", d.isMob);
    Lua::SetFieldNumber(L, "amount", d.amount);
    Lua::SetFieldNumber(L, "specIconID", 0);
}

// Fills the line table at the top.
void FillLine(void *L, const Line &line, bool refill) {
    Lua::SetFieldNumber(L, "spellID", line.spellID);
    Lua::SetFieldNumber(L, "totalAmount", line.amount);
    Lua::SetFieldNumber(L, "amountPerSecond", line.perSecond);
    Lua::SetFieldString(L, "creatureName", line.creatureName.c_str());
    Lua::SetFieldNumber(L, "overkillAmount", line.overkill);
    Lua::SetFieldBool(L, "isAvoidable", false);
    Lua::SetFieldBool(L, "isDeadly", line.deadly);
    OpenField(L, "combatSpellDetails", refill);
    FillDetails(L, line.details);
    CloseField(L);
}

// Fills the source table at the top.
void FillCombatSource(void *L, const Source &source, const View &view, int type, bool refill) {
    const MeterUnit &u = source.unit;
    const bool playerLike = PlayerLike(u);
    const bool deaths = type == TYPE_DEATHS;
    const int display = DisplayType(u);
    if (playerLike && !u.guid.empty())
        Lua::SetFieldString(L, "sourceGUID", u.guid.c_str());
    else if (refill)
        Lua::SetFieldNil(L, "sourceGUID");
    if (u.creatureID != 0)
        Lua::SetFieldNumber(L, "sourceCreatureID", u.creatureID);
    else if (refill)
        Lua::SetFieldNil(L, "sourceCreatureID");
    Lua::SetFieldString(L, "name", u.name.c_str());
    Lua::SetFieldString(L, "classFilename", playerLike ? u.classFilename.c_str() : "");
    Lua::SetFieldNumber(L, "specIconID", 0);
    Lua::SetFieldNumber(L, "totalAmount", source.total);
    Lua::SetFieldNumber(L, "amountPerSecond", SourcePerSecond(source.total, view, type));
    Lua::SetFieldBool(L, "isLocalPlayer", playerLike && u.isLocalPlayer);
    Lua::SetFieldNumber(L, "deathRecapID", deaths ? source.deathRecapID : 0);
    Lua::SetFieldNumber(L, "deathTimeSeconds", deaths ? DeathTimeSeconds(source, view) : 0);
    Lua::SetFieldString(L, "classification", ClassificationOf(u));
    Lua::SetFieldNumber(L, "sourceDisplayType", display);
    if (display == DISPLAY_ENEMY && !u.factionGroup.empty())
        Lua::SetFieldString(L, "factionGroup", u.factionGroup.c_str());
    else if (refill)
        Lua::SetFieldNil(L, "factionGroup");
}

} // namespace

void PushCombatSession(void *L, const View &view, int type, int bufIdx) {
    const std::vector<const Source *> sources = Ranked(view, type);
    double total = 0;
    const bool refill = OpenResult(L, bufIdx);
    OpenField(L, "combatSources", refill);
    int i = 0;
    for (const Source *s : sources) {
        total += s->total;
        OpenElement(L, ++i, refill);
        FillCombatSource(L, *s, view, type, refill);
        Lua::RawSetI(L, -2, i);
    }
    if (refill)
        Lua::ClearArrayFrom(L, -1, i + 1);
    CloseField(L);
    Lua::SetFieldNumber(L, "maxAmount", sources.empty() ? 0 : sources.front()->total);
    Lua::SetFieldNumber(L, "totalAmount", total);
    SetDurationField(L, view, refill);
}

void PushCombatSessionSource(void *L, const View &view, int type, const char *sourceGUID,
                             uint32_t sourceCreatureID, int bufIdx) {
    const bool byGuid = sourceGUID != nullptr && *sourceGUID != '\0';
    const Source *source =
        FindSource(view, StorageOf(type), byGuid, sourceGUID, sourceCreatureID);
    std::vector<Line> lines;
    if (source != nullptr)
        lines = Lines(*source, view, type, byGuid);
    double total = 0;
    const bool refill = OpenResult(L, bufIdx);
    OpenField(L, "combatSpells", refill);
    int i = 0;
    for (const Line &line : lines) {
        total += line.amount;
        OpenElement(L, ++i, refill);
        FillLine(L, line, refill);
        Lua::RawSetI(L, -2, i);
    }
    if (refill)
        Lua::ClearArrayFrom(L, -1, i + 1);
    CloseField(L);
    Lua::SetFieldNumber(L, "maxAmount", lines.empty() ? 0 : lines.front().amount);
    Lua::SetFieldNumber(L, "totalAmount", total);
}

void PushAvailableSessions(void *L, const Meter &meter, int64_t nowMs) {
    Lua::NewTable(L);
    int i = 0;
    for (const Session &s : meter.Sessions()) {
        Lua::NewTable(L);
        Lua::SetFieldNumber(L, "sessionID", s.id);
        Lua::SetFieldString(L, "name", s.name.c_str());
        View view;
        view.durationMs = s.DurationMs(nowMs);
        SetDurationField(L, view);
        Lua::RawSetI(L, -2, ++i);
    }
}

} // namespace DamageMeter::Tables
