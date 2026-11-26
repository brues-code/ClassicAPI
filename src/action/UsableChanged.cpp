// This file is part of ClassicAPI.
//
// ClassicAPI is free software: you can redistribute it and/or modify it under
// the terms of the GNU General Public License as published by the Free Software
// Foundation, either version 3 of the License, or (at your option) any later
// version.
//
// ClassicAPI is distributed in the hope that it will be useful, but WITHOUT ANY
// WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR
// A PARTICULAR PURPOSE. See the GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License along with
// ClassicAPI. If not, see <https://www.gnu.org/licenses/>.

// `ACTION_USABLE_CHANGED(changes)` — the slots whose usable / noMana pair
// changed, as `{ slot, usable, noMana }` entries.
//
// The engine's bulk refresh FUN_ACTION_UPDATE_USABLE already finds them: it
// computes each slot with FUN_ACTION_SLOT_USABLE, compares the pair against
// the caches IsUsableAction reads, stores a changed pair, and signals the
// argument-less ACTIONBAR_UPDATE_USABLE once when any changed. Two of its
// calls are redirected. The per-slot call records the slots whose pair differs
// from the caches, the same compare the engine makes next. The signal sends
// ACTIONBAR_UPDATE_USABLE unchanged, then this event with the recorded slots.
//
// The per-slot refresh in FUN_ACTION_SLOT_CHANGED_NOTIFY stores its pair
// without this event; it signals ACTIONBAR_SLOT_CHANGED for the slot instead.
//
// The payload is one list, and one table per entry, refilled for every fire
// (as UNIT_AURA_DELTA's): the event follows power and target changes, and
// Lua 5.0's collector is stop-the-world.
//
// Action::Extended's slots 121..360 are refreshed in the same pass: when the
// loop asks for its last slot (119), ours are recomputed
// (ExtendedState::RefreshUsable) and their changes join the list. A change in
// ours counts as a change for ACTIONBAR_UPDATE_USABLE, which the engine
// signals once at the end when any slot changed: when one of its own did, its
// signal carries both; when only ours did, the engine will not signal, so
// both events are sent from that last call, after which the engine stores
// slot 119's unchanged pair and returns.

#include "Common.h"
#include "Game.h"
#include "Offsets.h"
#include "action/Extended.h"
#include "action/ExtendedState.h"
#include "event/Custom.h"

#include <cstdint>
#include <cstring>

namespace Action::UsableChanged {

namespace {

using SlotUsable_t = uint32_t(__fastcall *)(uint32_t slot0, uint32_t *outNoMana);
using FireEvent_t = void(__fastcall *)(int eventID);

struct Change {
    uint32_t slot0;
    bool usable;
    bool noMana;
};

// This refresh's changes, the engine's slots then ours. The loop runs slots
// 0..119 in order, so slot 0 starts a new list.
constexpr int kMaxChanges = Action::Extended::kEndSlot0;
Change g_changes[kMaxChanges];
int g_count = 0;

// The payload list, anchored in the registry of the Lua state that made it.
// LUA_NOREF until first use in each state.
constexpr int kNoRef = -2;
int g_listRef = kNoRef;

// Each registration pass is a new Lua state; the old state's ref is gone.
void ResetRef() { g_listRef = kNoRef; }

// Pushes the payload list, refilled with `changes`: the entry tables already
// in it are reused, and what lies past the new end (a longer earlier list, or
// anything a handler appended) is cleared.
void PushChanges(void *L, const Change *changes, int count) {
    if (g_listRef == kNoRef) {
        Game::Lua::NewTable(L);
        g_listRef = Game::Lua::Ref(L, Game::Lua::REGISTRY_INDEX);
    }
    Game::Lua::RawGetI(L, Game::Lua::REGISTRY_INDEX, g_listRef);
    for (int i = 0; i < count; ++i) {
        Game::Lua::RawGetI(L, -1, i + 1);
        if (Game::Lua::Type(L, -1) != Game::Lua::TYPE_TABLE) {
            Game::Lua::SetTop(L, -2);
            Game::Lua::NewTable(L);
            Game::Lua::PushValue(L, -1);
            Game::Lua::RawSetI(L, -3, i + 1);
        }
        Game::Lua::SetFieldNumber(L, "slot", static_cast<double>(changes[i].slot0 + 1));
        Game::Lua::SetFieldBool(L, "usable", changes[i].usable);
        Game::Lua::SetFieldBool(L, "noMana", changes[i].noMana);
        Game::Lua::SetTop(L, -2);
    }
    Game::Lua::ClearArrayFrom(L, -1, count + 1);
    Game::Lua::SetN(L, -1, count);
}

const Game::Doc::Field kStateFields[] = {
    Game::Doc::Req("slot", "luaIndex"),
    Game::Doc::Req("usable", "bool"),
    Game::Doc::Req("noMana", "bool"),
};
const Game::Doc::Structure kState{"ActionUsableState", "ActionBar", kStateFields};

const Game::Doc::Field kPayload[] = {
    Game::Doc::Req("changes", "table", "An ActionUsableState for each slot that changed."),
};
const Game::Doc::Event kDoc{
    "ActionBar", "Fires when the usable or noMana state of one or more action slots changes.",
    kPayload};
const Event::Custom::AutoReserve kEvent{"ACTION_USABLE_CHANGED", &kDoc};

void AddExtended(int slot0, bool usable, bool noMana) {
    if (g_count < kMaxChanges)
        g_changes[g_count++] = {static_cast<uint32_t>(slot0), usable, noMana};
}

void Fire(int eventID);

uint32_t __fastcall SlotUsable_h(uint32_t slot0, uint32_t *outNoMana) {
    const uint32_t usable =
        reinterpret_cast<SlotUsable_t>(Offsets::FUN_ACTION_SLOT_USABLE)(slot0, outNoMana);
    if (slot0 == 0)
        g_count = 0;
    const auto *usableCache =
        reinterpret_cast<const uint32_t *>(static_cast<uintptr_t>(Offsets::VAR_ACTION_USABLE));
    const auto *noManaCache =
        reinterpret_cast<const uint32_t *>(static_cast<uintptr_t>(Offsets::VAR_ACTION_NO_MANA));
    if (slot0 < static_cast<uint32_t>(Offsets::ACTION_TABLE_MAX_SLOTS) &&
        g_count < Offsets::ACTION_TABLE_MAX_SLOTS &&
        (usable != usableCache[slot0] || *outNoMana != noManaCache[slot0]))
        g_changes[g_count++] = {slot0, usable != 0, *outNoMana != 0};
    if (slot0 + 1 == static_cast<uint32_t>(Offsets::ACTION_TABLE_MAX_SLOTS)) {
        const bool engineChanged = g_count != 0;
        if (Action::ExtendedState::RefreshUsable(&AddExtended) != 0 && !engineChanged)
            Fire(Offsets::EVENT_ACTIONBAR_UPDATE_USABLE);
    }
    return usable;
}

void Fire(int eventID) {
    // Copied first: the handlers below can run another refresh.
    Change changes[kMaxChanges];
    const int count = g_count;
    std::memcpy(changes, g_changes, sizeof(Change) * count);
    g_count = 0;

    reinterpret_cast<FireEvent_t>(Offsets::FUN_FIRE_EVENT_NO_ARGS)(eventID);

    const int event = kEvent.Slot();
    void *L = Game::Lua::State();
    if (count == 0 || !Event::Custom::HasListeners(event) || L == nullptr)
        return;
    const int top = Game::Lua::GetTop(L);
    PushChanges(L, changes, count);
    Event::Custom::FireValues(event, L, top + 1, 1);
    Game::Lua::SetTop(L, top);
}

void __fastcall FireUsable_h(int eventID) { Fire(eventID); }

void Register() {
    Common::RedirectCall(Offsets::CALL_UPDATE_USABLE_SLOT_USABLE, Offsets::FUN_ACTION_SLOT_USABLE,
                         reinterpret_cast<const void *>(&SlotUsable_h));
    Common::RedirectCall(Offsets::CALL_UPDATE_USABLE_FIRE, Offsets::FUN_FIRE_EVENT_NO_ARGS,
                         reinterpret_cast<const void *>(&FireUsable_h));
}

const Game::ModuleAutoRegister _autoreg{&Register};
const Game::ModuleAutoRegister _resetRef{&ResetRef};

} // namespace

} // namespace Action::UsableChanged
