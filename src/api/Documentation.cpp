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

// API documentation: the record of every Lua registration plus its
// descriptor, exported on demand as Blizzard `APIDocumentation` tables.
//
//   C_APIDocumentation.GetSystems()      -> sorted array of system Names
//   C_APIDocumentation.GetSystem(name)   -> one System table (Blizzard shape), or nil
//   C_APIDocumentation.GetCVars()        -> array of every cvar ClassicAPI
//                                           registers, which the Settings
//                                           window's cvar list shows
//   _classicapi_UndocumentedAPI()        -> array of registrations lacking a
//                                           descriptor, and its count
//   ExportAPIDocumentation [path]        -> console command: every system as
//                                           JSON, the documentation site's data,
//                                           and cvars.json beside it (every
//                                           cvar ClassicAPI registers)
//
// The registrars in Game.cpp call `Record*` (see Documentation.h). Recording
// runs once per Lua state — the first in-game pass and the first glue pass —
// because the set of registrations is static: every module registers the
// same names on every `/reload`. The recorded list is never materialized
// into Lua wholesale; `GetSystem` builds ONE system's table per call, which
// is how Blizzard's browser loads too (its generated data addon is
// LoadOnDemand). Eager export would create thousands of tables on every
// `/reload` for a feature used from a slash command.
//
// System grouping is derived, never authored, except for two strings:
//   - `C_Spell.X`            -> System "Spell", Namespace "C_Spell" (strip `C_`)
//   - `table.insert`         -> System "table", Namespace "table"
//   - a global               -> `doc->system` ("SpellGlobals"); a global whose
//                               descriptor names no system has no home and is
//                               listed by the coverage function
//   - a frame method         -> Blizzard's widget system for its registry
//                               ("SimpleTextureAPI", Type "ScriptObject")
//   - an enum / constants /
//     structure / event      -> the System named in its declaration
// A system's `Environment` is "All" when its functions were recorded in both
// Lua states, else "Game" or "Glue"; a function whose own environment is
// narrower than its system's gets a Documentation line saying so.

#include "api/Documentation.h"

#include "Game.h"
#include "Offsets.h"
#include "cvar/Character.h"
#include "cvar/Factory.h"
#include "encoding/JSON.h"
#include "event/Custom.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unordered_set>
#include <vector>

namespace Api::Documentation {

using Game::Doc::Field;
using Game::Doc::FieldList;
using Game::Doc::Function;
using Game::Doc::Method;
using Game::Doc::Structure;
// NOT `using Game::Doc::Event` — that name would shadow the global `Event`
// namespace for the whole file, so `Event::Custom::…` would resolve to the
// type. Same trap as `Time::Tick` vs the `Tick` namespace (see CLAUDE.md).
using EventDoc = Game::Doc::Event;

// Head of the self-registering `Structure` list. Constant-initialized, so it
// is valid before any `Structure` constructor runs, whatever the cross-TU
// static-init order.
const Structure *g_structureHead = nullptr;

namespace {

enum Kind : uint8_t {
    KIND_GLOBAL,           // RegisterGlobalFunction / RegisterGlueFunction / RegisterGlobalAlias
    KIND_TABLE,            // RegisterTableFunction
    KIND_FRAME_METHOD,     // RegisterFrameMethods, one per entry
    KIND_ENUM,             // RegisterIntegerEnum
    KIND_CONSTANTS,        // RegisterConstants
    KIND_ORPHAN_METHOD_DOC // a Doc::Method naming no entry in its table
};

// The value-table kinds, which share the enum* fields of Entry.
bool IsValueTable(Kind kind) {
    return kind == KIND_ENUM || kind == KIND_CONSTANTS;
}

struct Entry {
    Kind kind;
    unsigned env;          // Env bits the registration was recorded in
    const char *table;     // KIND_TABLE: the namespace; KIND_ENUM: the parent ("Enum");
                           // KIND_CONSTANTS: "Constants"
    const char *name;      // registered name / method name / enum sub-name
    const void *registry;  // frame methods only
    const Function *doc;   // nullptr = undocumented
    const char *enumSystem;
    const Game::Lua::EnumIntegerEntry *enumEntries;
    int enumCount;
};

std::vector<Entry> g_entries;
Env g_pass = ENV_NONE;
unsigned g_sealed = 0;

// Every name the recorder keeps, copied once. The engine copies the names it
// registers, so a caller may pass a string that dies with the call (a local
// `constexpr char kTable[]`); the record outlives it. Set nodes never move, so
// the pointers stay valid as the set grows.
std::unordered_set<std::string> g_names;

const char *Intern(const char *s) {
    return s != nullptr ? g_names.emplace(s).first->c_str() : nullptr;
}

constexpr const char *kDebugPrefix = "_classicapi_";

bool IsDebugName(const char *name) {
    return std::strncmp(name, kDebugPrefix, std::strlen(kDebugPrefix)) == 0;
}

bool SameText(const char *a, const char *b) {
    if (a == nullptr || b == nullptr)
        return a == b;
    return std::strcmp(a, b) == 0;
}

bool SameTextNoCase(const char *a, const char *b) {
    if (a == nullptr || b == nullptr)
        return a == b;
    return _stricmp(a, b) == 0;
}

Entry *Find(Kind kind, const char *table, const char *name, const void *registry) {
    for (Entry &e : g_entries) {
        if (e.kind == kind && e.registry == registry && SameText(e.table, table) &&
            SameText(e.name, name))
            return &e;
    }
    return nullptr;
}

void Record(Kind kind, const char *table, const char *name, const void *registry,
            const Function *doc) {
    if (g_pass == ENV_NONE || name == nullptr || doc == &Game::Doc::Deprecated)
        return;
    if (Entry *e = Find(kind, table, name, registry)) {
        e->env |= g_pass;
        if (e->doc == nullptr)
            e->doc = doc;
        return;
    }
    Entry e{};
    e.kind = kind;
    e.env = g_pass;
    e.table = Intern(table);
    e.name = Intern(name);
    e.registry = registry;
    e.doc = doc;
    g_entries.push_back(e);
}

// ---- System resolution ------------------------------------------------------

// Blizzard's names for the widget-method systems, keyed by the engine
// registry each `FrameMethodEntry[]` is bound to.
struct WidgetSystem {
    uintptr_t registry;
    const char *system;
};
const WidgetSystem kWidgetSystems[] = {
    {Offsets::VAR_GAMETOOLTIP_METHOD_REGISTRY, "GameTooltipAPI"},
    {Offsets::VAR_REGION_METHOD_REGISTRY, "SimpleScriptRegionAPI"},
    {Offsets::VAR_FRAME_METHOD_REGISTRY, "SimpleFrameAPI"},
    {Offsets::VAR_TEXTURE_METHOD_REGISTRY, "SimpleTextureAPI"},
    {Offsets::VAR_FONTSTRING_METHOD_REGISTRY, "SimpleFontStringAPI"},
    {Offsets::VAR_FONT_METHOD_REGISTRY, "SimpleFontAPI"},
    {Offsets::VAR_EDITBOX_METHOD_REGISTRY, "SimpleEditBoxAPI"},
    {Offsets::VAR_MODEL_METHOD_REGISTRY, "SimpleModelAPI"},
    {Offsets::VAR_BUTTON_METHOD_REGISTRY, "SimpleButtonAPI"},
    {Offsets::VAR_SLIDER_METHOD_REGISTRY, "SimpleSliderAPI"},
    {Offsets::VAR_STATUSBAR_METHOD_REGISTRY, "SimpleStatusBarAPI"},
    {Offsets::VAR_MESSAGEFRAME_METHOD_REGISTRY, "SimpleMessageFrameAPI"},
    {Offsets::VAR_SIMPLEHTML_METHOD_REGISTRY, "SimpleHTMLAPI"},
    // These three have no retail counterpart; they are named the same way.
    {Offsets::VAR_SCROLLINGMESSAGEFRAME_METHOD_REGISTRY, "SimpleScrollingMessageFrameAPI"},
    {Offsets::VAR_PLAYERMODEL_METHOD_REGISTRY, "SimplePlayerModelAPI"},
    {Offsets::VAR_DRESSUPMODEL_METHOD_REGISTRY, "SimpleDressUpModelAPI"},
};

// Hashes of the frame classes this DLL adds (NameWidgetSystem).
std::vector<WidgetSystem> g_ownWidgetSystems;

const char *WidgetSystemFor(const void *registry) {
    for (const WidgetSystem &w : kWidgetSystems)
        if (reinterpret_cast<const void *>(w.registry) == registry)
            return w.system;
    for (const WidgetSystem &w : g_ownWidgetSystems)
        if (reinterpret_cast<const void *>(w.registry) == registry)
            return w.system;
    return nullptr;
}

// "C_Spell" -> "Spell"; anything else is its own system name.
const char *SystemNameForTable(const char *table) {
    if (table[0] == 'C' && table[1] == '_' && table[2] != '\0')
        return table + 2;
    return table;
}

// The System an entry contributes a function to, or nullptr when it has
// none (an undocumented global, a frame method on an unmapped registry).
const char *SystemOf(const Entry &e) {
    switch (e.kind) {
    case KIND_TABLE:
        return SystemNameForTable(e.table);
    case KIND_GLOBAL:
        return e.doc != nullptr ? e.doc->system : nullptr;
    case KIND_FRAME_METHOD:
        return WidgetSystemFor(e.registry);
    case KIND_ENUM:
    case KIND_CONSTANTS:
        return e.enumSystem;
    default:
        return nullptr;
    }
}

struct SystemInfo {
    const char *name;
    const char *ns;        // nullptr for global and widget systems
    const char *type;      // "System" or "ScriptObject"
    unsigned env;          // Env bits; 0 when nothing recorded (structures only)
};

// Merge one entry's contribution into the system list.
void AddSystem(std::vector<SystemInfo> &systems, const char *name, const char *ns,
               const char *type, unsigned env) {
    if (name == nullptr)
        return;
    for (SystemInfo &s : systems) {
        if (SameTextNoCase(s.name, name)) {
            if (s.ns == nullptr)
                s.ns = ns;
            if (type != nullptr)
                s.type = type;
            s.env |= env;
            return;
        }
    }
    systems.push_back(SystemInfo{name, ns, type != nullptr ? type : "System", env});
}

std::vector<SystemInfo> CollectSystems() {
    std::vector<SystemInfo> systems;
    for (const Entry &e : g_entries) {
        switch (e.kind) {
        case KIND_TABLE:
            AddSystem(systems, SystemNameForTable(e.table), e.table, "System", e.env);
            break;
        case KIND_GLOBAL:
            AddSystem(systems, SystemOf(e), nullptr, "System", e.env);
            break;
        case KIND_FRAME_METHOD:
            AddSystem(systems, SystemOf(e), nullptr, "ScriptObject", e.env);
            break;
        case KIND_ENUM:
        case KIND_CONSTANTS:
            AddSystem(systems, e.enumSystem, nullptr, nullptr, 0);
            break;
        default:
            break;
        }
    }
    for (const Structure *s = g_structureHead; s != nullptr; s = s->next)
        AddSystem(systems, s->system, nullptr, nullptr, 0);
    const int events = Event::Custom::ReservedCount();
    for (int i = 0; i < events; ++i) {
        const EventDoc *doc = Event::Custom::ReservedDoc(i);
        if (doc != nullptr)
            AddSystem(systems, doc->system, nullptr, nullptr, 0);
    }
    return systems;
}

const SystemInfo *FindSystem(const std::vector<SystemInfo> &systems, const char *query) {
    for (const SystemInfo &s : systems)
        if (SameTextNoCase(s.name, query) || SameTextNoCase(s.ns, query))
            return &s;
    return nullptr;
}

const char *EnvironmentName(unsigned env) {
    if (env == (ENV_GAME | ENV_GLUE) || env == 0)
        return "All";
    return env == ENV_GLUE ? "Glue" : "Game";
}

// ---- Export builders (each leaves exactly what its comment says) -------------

namespace Lua = Game::Lua;

// Sets `Documentation = { line1 [, line2 [, line3]] }` on the table at
// stack[-1]; no-op when every line is null.
void SetDocumentation(void *L, const char *l1, const char *l2 = nullptr,
                      const char *l3 = nullptr) {
    if (l1 == nullptr && l2 == nullptr && l3 == nullptr)
        return;
    Lua::PushString(L, "Documentation");
    Lua::NewTable(L);
    int n = 0;
    for (const char *line : {l1, l2, l3}) {
        if (line == nullptr)
            continue;
        Lua::PushNumber(L, static_cast<double>(++n));
        Lua::PushString(L, line);
        Lua::SetTable(L, -3);
    }
    Lua::SetTable(L, -3);
}

// A Lua literal from a descriptor's `defaultValue`, pushed as the value it
// denotes: `true`/`false` -> boolean, a quoted string -> string, else number.
void PushDefault(void *L, const char *literal) {
    if (std::strcmp(literal, "true") == 0) {
        Lua::PushBool(L, true);
    } else if (std::strcmp(literal, "false") == 0) {
        Lua::PushBool(L, false);
    } else if (literal[0] == '"') {
        const size_t len = std::strlen(literal);
        Lua::PushLString(L, literal + 1, static_cast<unsigned>(len >= 2 ? len - 2 : 0));
    } else {
        Lua::PushNumber(L, std::strtod(literal, nullptr));
    }
}

// Pushes one field record: { Name, Type, Nilable [, Default] [, Documentation] }.
void PushField(void *L, const Field &f) {
    Lua::NewTable(L);
    Lua::SetFieldString(L, "Name", f.name);
    Lua::SetFieldString(L, "Type", f.type);
    Lua::SetFieldBool(L, "Nilable", f.nilable);
    if (f.defaultValue != nullptr) {
        Lua::PushString(L, "Default");
        PushDefault(L, f.defaultValue);
        Lua::SetTable(L, -3);
    }
    SetDocumentation(L, f.doc);
}

// Sets `stack[-1][key] = { field records }`; no-op for an empty list.
void SetFieldArray(void *L, const char *key, FieldList list) {
    if (list.count <= 0)
        return;
    Lua::PushString(L, key);
    Lua::NewTable(L);
    for (int i = 0; i < list.count; ++i) {
        Lua::PushNumber(L, static_cast<double>(i + 1));
        PushField(L, list.data[i]);
        Lua::SetTable(L, -3);
    }
    Lua::SetTable(L, -3);
}

constexpr const char *kExtensionNote = "ClassicAPI extension - not part of the Blizzard API.";
constexpr const char *kGlueOnlyNote = "Available only on the glue screen.";
constexpr const char *kGameOnlyNote = "Available only in-game.";
// An undocumented function lists with no arguments, which is indistinguishable
// from a function that genuinely takes none. Say which it is, so an empty
// signature is never read as a real one.
constexpr const char *kUndocumentedNote =
    "Not documented yet. Its arguments and return values are not listed here.";

// Pushes one function record. An undocumented entry still lists by name so
// `/classicapi <System> list` shows the whole surface; its shape arrives with
// the descriptor.
void PushFunction(void *L, const Entry &e, unsigned systemEnv) {
    Lua::NewTable(L);
    Lua::SetFieldString(L, "Name", e.name);
    Lua::SetFieldString(L, "Type", "Function");
    const char *envNote = nullptr;
    if (e.env != systemEnv && e.env != 0)
        envNote = (e.env == ENV_GLUE) ? kGlueOnlyNote : kGameOnlyNote;
    if (e.doc == nullptr) {
        SetDocumentation(L, kUndocumentedNote, envNote);
        return;
    }
    SetDocumentation(L, e.doc->summary, e.doc->extension ? kExtensionNote : nullptr, envNote);
    SetFieldArray(L, "Arguments", e.doc->args);
    SetFieldArray(L, "Returns", e.doc->rets);
}

// Pushes { Name, Type = "Enumeration", NumValues, MinValue, MaxValue,
//          Fields = { { Name, Type = <enum>, EnumValue } } }.
void PushEnumeration(void *L, const Entry &e) {
    int minValue = 0, maxValue = 0;
    for (int i = 0; i < e.enumCount; ++i) {
        const int v = e.enumEntries[i].value;
        if (i == 0 || v < minValue)
            minValue = v;
        if (i == 0 || v > maxValue)
            maxValue = v;
    }
    Lua::NewTable(L);
    Lua::SetFieldString(L, "Name", e.name);
    Lua::SetFieldString(L, "Type", "Enumeration");
    Lua::SetFieldNumber(L, "NumValues", e.enumCount);
    Lua::SetFieldNumber(L, "MinValue", minValue);
    Lua::SetFieldNumber(L, "MaxValue", maxValue);
    Lua::PushString(L, "Fields");
    Lua::NewTable(L);
    for (int i = 0; i < e.enumCount; ++i) {
        Lua::PushNumber(L, static_cast<double>(i + 1));
        Lua::NewTable(L);
        Lua::SetFieldString(L, "Name", e.enumEntries[i].key);
        Lua::SetFieldString(L, "Type", e.name);
        Lua::SetFieldNumber(L, "EnumValue", e.enumEntries[i].value);
        Lua::SetTable(L, -3);
    }
    Lua::SetTable(L, -3);
}

// Pushes { Name, Type = "Constants",
//          Values = { { Name, Type = "number", Value } } }.
void PushConstants(void *L, const Entry &e) {
    Lua::NewTable(L);
    Lua::SetFieldString(L, "Name", e.name);
    Lua::SetFieldString(L, "Type", "Constants");
    Lua::PushString(L, "Values");
    Lua::NewTable(L);
    for (int i = 0; i < e.enumCount; ++i) {
        Lua::PushNumber(L, static_cast<double>(i + 1));
        Lua::NewTable(L);
        Lua::SetFieldString(L, "Name", e.enumEntries[i].key);
        Lua::SetFieldString(L, "Type", "number");
        Lua::SetFieldNumber(L, "Value", e.enumEntries[i].value);
        Lua::SetTable(L, -3);
    }
    Lua::SetTable(L, -3);
}

// Pushes { Name, Type = "Structure" [, Documentation], Fields = { … } }.
void PushStructure(void *L, const Structure &s) {
    Lua::NewTable(L);
    Lua::SetFieldString(L, "Name", s.name);
    Lua::SetFieldString(L, "Type", "Structure");
    SetDocumentation(L, s.summary);
    SetFieldArray(L, "Fields", s.fields);
}

// "LOSS_OF_CONTROL_ADDED" -> "LossOfControlAdded" (Blizzard's event Name).
void PascalCase(const char *literal, char *out, size_t cap) {
    size_t o = 0;
    bool upper = true;
    for (const char *p = literal; *p != '\0' && o + 1 < cap; ++p) {
        if (*p == '_') {
            upper = true;
            continue;
        }
        const unsigned char c = static_cast<unsigned char>(*p);
        out[o++] = static_cast<char>(upper ? std::toupper(c) : std::tolower(c));
        upper = false;
    }
    out[o] = '\0';
}

// Pushes { Name, Type = "Event", LiteralName [, Documentation] [, Payload] }.
void PushEvent(void *L, const char *literal, const EventDoc &doc) {
    char name[128];
    PascalCase(literal, name, sizeof name);
    Lua::NewTable(L);
    Lua::SetFieldString(L, "Name", name);
    Lua::SetFieldString(L, "Type", "Event");
    Lua::SetFieldString(L, "LiteralName", literal);
    SetDocumentation(L, doc.summary);
    SetFieldArray(L, "Payload", doc.payload);
}

// Pushes the whole System table for `sys`.
void PushSystem(void *L, const SystemInfo &sys) {
    Lua::NewTable(L);
    Lua::SetFieldString(L, "Name", sys.name);
    Lua::SetFieldString(L, "Type", sys.type);
    if (sys.ns != nullptr)
        Lua::SetFieldString(L, "Namespace", sys.ns);
    Lua::SetFieldString(L, "Environment", EnvironmentName(sys.env));

    Lua::PushString(L, "Functions");
    Lua::NewTable(L);
    int n = 0;
    for (const Entry &e : g_entries) {
        if (e.kind != KIND_GLOBAL && e.kind != KIND_TABLE && e.kind != KIND_FRAME_METHOD)
            continue;
        if (!SameTextNoCase(SystemOf(e), sys.name) || IsDebugName(e.name))
            continue;
        Lua::PushNumber(L, static_cast<double>(++n));
        PushFunction(L, e, sys.env);
        Lua::SetTable(L, -3);
    }
    Lua::SetTable(L, -3);

    Lua::PushString(L, "Events");
    Lua::NewTable(L);
    n = 0;
    const int events = Event::Custom::ReservedCount();
    for (int i = 0; i < events; ++i) {
        const EventDoc *doc = Event::Custom::ReservedDoc(i);
        if (doc == nullptr || !SameTextNoCase(doc->system, sys.name))
            continue;
        Lua::PushNumber(L, static_cast<double>(++n));
        PushEvent(L, Event::Custom::ReservedName(i), *doc);
        Lua::SetTable(L, -3);
    }
    Lua::SetTable(L, -3);

    Lua::PushString(L, "Tables");
    Lua::NewTable(L);
    n = 0;
    for (const Structure *s = g_structureHead; s != nullptr; s = s->next) {
        if (!SameTextNoCase(s->system, sys.name))
            continue;
        Lua::PushNumber(L, static_cast<double>(++n));
        PushStructure(L, *s);
        Lua::SetTable(L, -3);
    }
    for (const Entry &e : g_entries) {
        if (!IsValueTable(e.kind) || !SameTextNoCase(e.enumSystem, sys.name))
            continue;
        Lua::PushNumber(L, static_cast<double>(++n));
        if (e.kind == KIND_ENUM)
            PushEnumeration(L, e);
        else
            PushConstants(L, e);
        Lua::SetTable(L, -3);
    }
    Lua::SetTable(L, -3);
}

// ---- Coverage ---------------------------------------------------------------

std::vector<std::string> Undocumented() {
    std::vector<std::string> out;
    const std::vector<SystemInfo> systems = CollectSystems();
    for (const Entry &e : g_entries) {
        if (IsDebugName(e.name))
            continue;
        switch (e.kind) {
        case KIND_GLOBAL:
            if (e.doc == nullptr) {
                out.push_back(e.name);
            } else if (e.doc->system == nullptr) {
                out.push_back(std::string(e.name) + " (doc has no system)");
            } else if (const SystemInfo *s = FindSystem(systems, e.doc->system);
                       s != nullptr && s->ns != nullptr) {
                out.push_back(std::string(e.name) + " (system '" + e.doc->system +
                              "' is namespaced)");
            }
            break;
        case KIND_TABLE:
            if (e.doc == nullptr)
                out.push_back(std::string(e.table) + "." + e.name);
            break;
        case KIND_FRAME_METHOD: {
            const char *sys = WidgetSystemFor(e.registry);
            if (sys == nullptr)
                out.push_back(std::string(e.name) + " (method registry not mapped)");
            else if (e.doc == nullptr)
                out.push_back(std::string(sys) + ":" + e.name);
            break;
        }
        case KIND_ORPHAN_METHOD_DOC: {
            const char *sys = WidgetSystemFor(e.registry);
            out.push_back(std::string(sys != nullptr ? sys : "?") + ":" + e.name +
                          " (doc for unregistered method)");
            break;
        }
        case KIND_ENUM:
        case KIND_CONSTANTS:
            if (e.enumSystem == nullptr)
                out.push_back(std::string(e.table) + "." + e.name);
            break;
        }
    }
    const int events = Event::Custom::ReservedCount();
    for (int i = 0; i < events; ++i)
        if (Event::Custom::ReservedDoc(i) == nullptr)
            out.push_back(std::string("event ") + Event::Custom::ReservedName(i));
    return out;
}

// ---- Lua surface ------------------------------------------------------------

int __fastcall Script_GetSystems(void *L) {
    std::vector<SystemInfo> systems = CollectSystems();
    std::sort(systems.begin(), systems.end(), [](const SystemInfo &a, const SystemInfo &b) {
        return _stricmp(a.name, b.name) < 0;
    });
    Lua::NewTable(L);
    for (size_t i = 0; i < systems.size(); ++i) {
        Lua::PushNumber(L, static_cast<double>(i + 1));
        Lua::PushString(L, systems[i].name);
        Lua::SetTable(L, -3);
    }
    return 1;
}

int __fastcall Script_GetSystem(void *L) {
    if (!Lua::IsString(L, 1)) {
        Lua::Error(L, "Usage: C_APIDocumentation.GetSystem(name)");
        return 0;
    }
    const char *query = Lua::ToString(L, 1);
    const std::vector<SystemInfo> systems = CollectSystems();
    const SystemInfo *sys = FindSystem(systems, query);
    if (sys == nullptr)
        return 0; // nil
    Lua::CheckStack(L, 32);
    PushSystem(L, *sys);
    return 1;
}

int __fastcall Script_UndocumentedAPI(void *L) {
    const std::vector<std::string> names = Undocumented();
    Lua::NewTable(L);
    for (size_t i = 0; i < names.size(); ++i) {
        Lua::PushNumber(L, static_cast<double>(i + 1));
        Lua::PushString(L, names[i].c_str());
        Lua::SetTable(L, -3);
    }
    Lua::PushNumber(L, static_cast<double>(names.size()));
    return 2;
}

// ---- File export --------------------------------------------------------------

constexpr const char *kExportDefaultPath = "APIDocumentation.json";
constexpr const char *kCVarFileName = "cvars.json";

// Writes the Lua value at stack index `idx` to `path` as indented JSON, and
// reports a failure on the console. Leaves the stack as it found it.
bool WriteJsonFile(void *L, int idx, const std::string &path) {
    std::string json, error;
    if (!Encoding::JSON::SerializeIndented(L, idx, json, error)) {
        Game::Console::Printf("ExportAPIDocumentation: %s", error.c_str());
        return false;
    }
    json.push_back('\n');
    std::FILE *f = nullptr;
    if (fopen_s(&f, path.c_str(), "wb") != 0 || f == nullptr) {
        Game::Console::Printf("ExportAPIDocumentation: cannot open %s for writing", path.c_str());
        return false;
    }
    const bool written = std::fwrite(json.data(), 1, json.size(), f) == json.size();
    std::fclose(f);
    if (!written)
        Game::Console::Printf("ExportAPIDocumentation: write to %s failed", path.c_str());
    return written;
}

// Pushes every cvar ClassicAPI registers (CVar::Factory::Registrations),
// sorted by name without regard to case, as an array of
// {Name, Default, Help, Character}; Help is absent for a cvar registered
// without one. C_APIDocumentation.GetCVars returns it, and cvars.json is made
// from it, which tools/Update-CVarList.ps1 builds docs/api/CVars.md from.
// Returns how many.
size_t PushCVars(void *L) {
    std::vector<const CVar::Factory::Registration *> cvars;
    for (const CVar::Factory::Registration &r : CVar::Factory::Registrations())
        cvars.push_back(&r);
    std::sort(cvars.begin(), cvars.end(), [](const auto *a, const auto *b) {
        return _stricmp(a->name.c_str(), b->name.c_str()) < 0;
    });
    Lua::NewTable(L);
    for (size_t i = 0; i < cvars.size(); ++i) {
        Lua::PushNumber(L, static_cast<double>(i + 1));
        Lua::NewTable(L);
        Lua::PushString(L, "Name");
        Lua::PushString(L, cvars[i]->name.c_str());
        Lua::SetTable(L, -3);
        Lua::PushString(L, "Default");
        Lua::PushString(L, cvars[i]->defaultValue.c_str());
        Lua::SetTable(L, -3);
        if (!cvars[i]->help.empty()) {
            Lua::PushString(L, "Help");
            Lua::PushString(L, cvars[i]->help.c_str());
            Lua::SetTable(L, -3);
        }
        Lua::PushString(L, "Character");
        Lua::PushBool(L, CVar::Character::Is(cvars[i]->cvar));
        Lua::SetTable(L, -3);
        Lua::SetTable(L, -3);
    }
    return cvars.size();
}

int __fastcall Script_GetCVars(void *L) {
    PushCVars(L);
    return 1;
}

// `ExportAPIDocumentation [path]`: writes every system, sorted by name, as a
// JSON array of the same tables `C_APIDocumentation.GetSystem` returns, so
// the file holds exactly what the in-game browser shows. The documentation
// site reads this file. Beside it, in the same folder, goes cvars.json, every
// cvar ClassicAPI registers (PushCVars). Both Lua states must have run their
// first registration pass (the glue pass at launch, the in-game pass on
// entering the world); before that the files would silently lack one
// environment.
int __fastcall Console_ExportAPIDocumentation(const char * /*command*/, const char *args) {
    if (g_sealed != (ENV_GAME | ENV_GLUE)) {
        Game::Console::Write("ExportAPIDocumentation: enter the world with a character first, "
                             "so the in-game API is recorded.",
                             Game::Console::COLOR_ERROR);
        return 1;
    }

    // The argument is the path, verbatim apart from surrounding blanks and quotes.
    std::string path = args != nullptr ? args : "";
    while (!path.empty() && (path.back() == ' ' || path.back() == '\t' || path.back() == '"'))
        path.pop_back();
    const size_t start = path.find_first_not_of(" \t\"");
    path = start == std::string::npos ? std::string(kExportDefaultPath) : path.substr(start);

    std::vector<SystemInfo> systems = CollectSystems();
    std::sort(systems.begin(), systems.end(), [](const SystemInfo &a, const SystemInfo &b) {
        return _stricmp(a.name, b.name) < 0;
    });

    void *L = Lua::State();
    const int top = Lua::GetTop(L);
    Lua::CheckStack(L, 40);
    Lua::NewTable(L);
    for (size_t i = 0; i < systems.size(); ++i) {
        Lua::PushNumber(L, static_cast<double>(i + 1));
        PushSystem(L, systems[i]);
        Lua::SetTable(L, -3);
    }
    const bool systemsWritten = WriteJsonFile(L, Lua::GetTop(L), path);
    Lua::SetTop(L, top);
    if (!systemsWritten)
        return 1;
    Game::Console::Printf("ExportAPIDocumentation: wrote %u systems to %s",
                          static_cast<unsigned>(systems.size()), path.c_str());

    const size_t slash = path.find_last_of("\\/");
    const std::string cvarPath =
        (slash == std::string::npos ? std::string() : path.substr(0, slash + 1)) + kCVarFileName;
    const size_t cvarCount = PushCVars(L);
    const bool cvarsWritten = WriteJsonFile(L, Lua::GetTop(L), cvarPath);
    Lua::SetTop(L, top);
    if (cvarsWritten)
        Game::Console::Printf("ExportAPIDocumentation: wrote %u cvars to %s",
                              static_cast<unsigned>(cvarCount), cvarPath.c_str());
    return 1;
}

// A console command is process-global, so the glue boot registration covers
// the login screen and the world; the registrar dedups the later glue passes.
void RegisterConsoleCommand() {
    Game::Console::RegisterCommand(
        "ExportAPIDocumentation", &Console_ExportAPIDocumentation, Game::Console::CATEGORY_DEBUG,
        "Writes the ClassicAPI documentation of every system to a JSON file. "
        "Usage: ExportAPIDocumentation [path]");
}

const Game::GlueModuleAutoRegister _consoleautoreg{&RegisterConsoleCommand};

const Field kGetSystemsRets[] = {
    Game::Doc::Req("systems", "table", "Array of system Names, sorted without regard to case."),
};
const Function kGetSystems{
    "Returns the name of every documented system.",
    {}, kGetSystemsRets, nullptr, true};

const Field kGetSystemArgs[] = {
    Game::Doc::Req("system", "string", "A system Name or Namespace; case does not matter."),
};
const Field kGetSystemRets[] = {
    Game::Doc::Opt("system", "table", nullptr,
                   "The system in Blizzard's APIDocumentation table shape, or nil when unknown."),
};
const Function kGetSystem{
    "Returns one system's documentation table.",
    kGetSystemArgs, kGetSystemRets, nullptr, true};

const Field kGetCVarsRets[] = {
    Game::Doc::Req("cvars", "table",
                   "An array of tables, sorted by name: Name, Default, Character (true for a cvar "
                   "saved per character), and Help where the cvar has help text."),
};
const Function kGetCVars{"Returns every console variable that ClassicAPI adds.", {}, kGetCVarsRets};

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_APIDocumentation", "GetSystems", &Script_GetSystems,
                                     &kGetSystems);
    Game::Lua::RegisterTableFunction("C_APIDocumentation", "GetSystem", &Script_GetSystem,
                                     &kGetSystem);
    Game::Lua::RegisterTableFunction("C_APIDocumentation", "GetCVars", &Script_GetCVars,
                                     &kGetCVars);
    Game::Lua::RegisterGlobalFunction("_classicapi_UndocumentedAPI", &Script_UndocumentedAPI,
                                      nullptr);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

// ---- Recording (called from Game.cpp) ----------------------------------------

void BeginPass(Env env) {
    g_pass = (g_sealed & env) != 0 ? ENV_NONE : env;
}

void EndPass() {
    if (g_pass == ENV_NONE)
        return;
    g_sealed |= g_pass;
    g_pass = ENV_NONE;
}

void RecordGlobal(const char *name, const Function *doc) {
    Record(KIND_GLOBAL, nullptr, name, nullptr, doc);
}

void RecordTable(const char *table, const char *name, const Function *doc) {
    Record(KIND_TABLE, table, name, nullptr, doc);
}

void RecordFrameMethods(const void *registry,
                        Game::ArrayRef<Game::Lua::FrameMethodEntry> methods,
                        Game::Doc::MethodList docList) {
    if (g_pass == ENV_NONE)
        return;
    const Game::Lua::FrameMethodEntry *table = methods.data;
    const int count = methods.count;
    const Method *docs = docList.data;
    const int docCount = docList.count;
    for (int i = 0; i < count; ++i) {
        const Function *doc = nullptr;
        for (int d = 0; d < docCount; ++d) {
            if (std::strcmp(docs[d].name, table[i].name) == 0) {
                doc = docs[d].doc;
                break;
            }
        }
        Record(KIND_FRAME_METHOD, nullptr, table[i].name, registry, doc);
    }
    for (int d = 0; d < docCount; ++d) {
        bool matched = false;
        for (int i = 0; i < count && !matched; ++i)
            matched = std::strcmp(docs[d].name, table[i].name) == 0;
        if (!matched)
            Record(KIND_ORPHAN_METHOD_DOC, nullptr, docs[d].name, registry, docs[d].doc);
    }
}

void NameWidgetSystem(const void *registry, const char *system) {
    if (WidgetSystemFor(registry) != nullptr)
        return;
    g_ownWidgetSystems.push_back({reinterpret_cast<uintptr_t>(registry), Intern(system)});
}

namespace {

void RecordValueTable(Kind kind, const char *parent, const char *sub,
                      const Game::Lua::EnumIntegerEntry *entries, int count,
                      const char *system) {
    if (g_pass == ENV_NONE || sub == nullptr)
        return;
    if (Entry *e = Find(kind, parent, sub, nullptr)) {
        e->env |= g_pass;
        if (e->enumSystem == nullptr)
            e->enumSystem = Intern(system);
        return;
    }
    Entry e{};
    e.kind = kind;
    e.env = g_pass;
    e.table = Intern(parent);
    e.name = Intern(sub);
    e.enumSystem = Intern(system);
    e.enumEntries = entries;
    e.enumCount = count;
    g_entries.push_back(e);
}

} // namespace

void RecordEnum(const char *parent, const char *sub,
                Game::ArrayRef<Game::Lua::EnumIntegerEntry> entries, const char *system) {
    RecordValueTable(KIND_ENUM, parent, sub, entries.data, entries.count, system);
}

void RecordConstants(const char *sub, Game::ArrayRef<Game::Lua::EnumIntegerEntry> entries,
                     const char *system) {
    RecordValueTable(KIND_CONSTANTS, "Constants", sub, entries.data, entries.count, system);
}

} // namespace Api::Documentation

const Game::Doc::Function Game::Doc::Deprecated{nullptr, {}, {}, nullptr, false};

// The Structure constructor lives here so the list head is private to this
// TU; declared in Game.h beside the other descriptor types.
Game::Doc::Structure::Structure(const char *n, const char *s, FieldList f, const char *sum)
    : name(n), system(s), fields(f), summary(sum), next(Api::Documentation::g_structureHead) {
    Api::Documentation::g_structureHead = this;
}
