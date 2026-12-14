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

// Deferred registration changes during an event dispatch, after the 3.80.2
// client's FrameScriptEvents (docs/notes/event-dispatch-3802.md):
//
//   - each fire function installs a DeferredRegistration list on the event's
//     listener list for the walk, unless one is already there (0x140A6F950);
//   - while it is there, listener add (0x1405C4240), remove (0x1405C4430) and
//     UnregisterAllEvents (0x1405C3F90, per list) only queue {frame, op}
//     (0x1405C4670): an entry for the same frame with the same op makes the call
//     a no-op, one with the other op is removed (swap with the last) instead;
//   - the walk skips a listener whose frame has a queued remove;
//   - the guard at the end of the fire function (0x1405C5090) applies the queue,
//     in order, only if it installed it.
//
// 1.12 keeps listeners on Storm linked lists, not arrays, and its walks hold the
// next node: queuing is what keeps that node alive. The queue is applied through
// the engine's own RegisterEvent / UnregisterEvent (the hooks' trampolines).
//
// 3.80.2 keeps RegisterAllEvents frames on one separate list that every fire
// function walks after the event's own list, with its own queue installed only
// for that walk. So RegisterAllEvents in a handler of the event's own list adds
// the frame at once: it hears the rest of the dispatch, and a remove queued on
// the event's list by an earlier UnregisterAllEvents no longer matters. 1.12
// puts such a frame on every event's chain instead (FUN_FRAME_REGISTER_ALL_EVENTS
// skips a chain that already holds it), so RegisterAllEvents runs the engine's
// at once and then cancels the frame's queued removes: the same outcome.
//
// Where we differ: the destruction path (FUN_SCRIPT_OBJECT_DESTRUCT) cannot wait,
// so it unregisters at once, as stock 1.12 does, and drops the object's queued
// changes. 1.12 only destroys script objects when the UI is torn down.

#include "event/Dispatch.h"

#include "Common.h"
#include "Game.h"
#include "Offsets.h"
#include "baselib/Ascii.h"
#include "debug/Log.h"
#include "profile/ScriptTime.h"

#include <utility>
#include <vector>

namespace Event::Dispatch {

namespace {

struct Change {
    void *frame;
    bool unregister;
    Apply now; // the engine function that applies it
};

// An event being dispatched. A handler can fire the same event again
// (ADDON_LOADED from LoadAddOn): the nested dispatch shares the queue and the
// outermost applies it.
struct Active {
    int id;
    int depth;
    std::vector<Change> queue;
};

std::vector<Active> g_active;
std::vector<int> g_stack; // event ids being walked, innermost last
uint32_t g_edits = 0;

const char *EventName(int id) {
    auto *base = Game::Read<const uint8_t *>(Offsets::VAR_EVENT_TABLE_BASE_PTR);
    const int count = Game::Read<int>(Offsets::VAR_EVENT_TABLE_COUNT);
    if (base == nullptr || id < 0 || id >= count)
        return nullptr;
    return Game::Read<const char *>(base + id * Offsets::EVENT_ENTRY_STRIDE,
                                    Offsets::OFF_EVENT_ENTRY_NAME);
}

Active *Find(int id) {
    for (Active &a : g_active)
        if (a.id == id)
            return &a;
    return nullptr;
}

// The dispatch of the event the engine matches `eventName` to (its SStrCmpI).
Active *FindByName(const char *eventName) {
    if (eventName == nullptr)
        return nullptr;
    for (Active &a : g_active)
        if (Ascii::EqualCI(EventName(a.id), eventName))
            return &a;
    return nullptr;
}

// 0x1405C4670.
void Queue(Active &a, void *frame, bool unregister, Apply now) {
    for (size_t i = 0; i < a.queue.size(); ++i) {
        if (a.queue[i].frame != frame)
            continue;
        if (a.queue[i].unregister == unregister)
            return;
        a.queue[i] = a.queue.back();
        a.queue.pop_back();
        ++g_edits;
        return;
    }
    a.queue.push_back({frame, unregister, now});
    ++g_edits;
}

void EndDispatch() {
    if (g_stack.empty())
        return;
    const int id = g_stack.back();
    g_stack.pop_back();
    std::vector<Change> queue;
    for (size_t i = 0; i < g_active.size(); ++i) {
        if (g_active[i].id != id)
            continue;
        if (--g_active[i].depth > 0)
            return;
        queue = std::move(g_active[i].queue);
        g_active.erase(g_active.begin() + static_cast<ptrdiff_t>(i));
        break;
    }
    const char *name = EventName(id);
    if (name == nullptr)
        return;
    for (const Change &c : queue)
        c.now(c.frame, nullptr, name);
}

bool SkipsListener(const void *frame) { return Skips(frame); }

// Stands in for Script_RegisterAllEvents' call. Appending never frees a node a
// walk holds, so the engine's runs now; the frame then stays on the events
// being dispatched (Queue keeps at most one change per frame).
void __fastcall RegisterAllEvents(void *frame) {
    reinterpret_cast<void(__fastcall *)(void *)>(Offsets::FUN_FRAME_REGISTER_ALL_EVENTS)(frame);
    if (frame == nullptr)
        return;
    for (Active &a : g_active)
        for (size_t i = 0; i < a.queue.size(); ++i)
            if (a.queue[i].frame == frame) {
                if (a.queue[i].unregister) {
                    a.queue[i] = a.queue.back();
                    a.queue.pop_back();
                }
                break;
            }
}

// ---- the engine's walks ------------------------------------------------------

void BeginEntry(const uint8_t *entry) {
    auto *base = Game::Read<const uint8_t *>(Offsets::VAR_EVENT_TABLE_BASE_PTR);
    Begin(static_cast<int>((entry - base) / Offsets::EVENT_ENTRY_STRIDE));
}

void *GetContext() {
    return reinterpret_cast<void *(*)()>(Offsets::FUN_FRAMESCRIPT_GET_CONTEXT)();
}

// Stand in for each walk's `call FUN_FRAMESCRIPT_GET_CONTEXT`. The variadic
// walk is where Profile::ScriptTime counts a signal that has listeners (the
// no-arg one counts through Event::SignalHook).
void *__cdecl BeginArgs(const uint8_t *entry) {
    Profile::ScriptTime::CountSignal();
    BeginEntry(entry);
    return GetContext();
}

void *__cdecl BeginNoArgs(const uint8_t *entry) {
    BeginEntry(entry);
    return GetContext();
}

constexpr uintptr_t addrRunWithContext = Offsets::FUN_FRAME_RUN_SCRIPT_WITH_CONTEXT;
constexpr uintptr_t addrFireScript = Offsets::FUN_FRAME_FIRE_SCRIPT;
constexpr uintptr_t addrUnref = Offsets::LUA_REF_UNREF;

// EDI holds the event's table entry at both sites.
__declspec(naked) void BeginArgsThunk() {
    __asm {
        push edi
        call BeginArgs
        add esp, 4
        ret
    }
}

__declspec(naked) void BeginNoArgsThunk() {
    __asm {
        push edi
        call BeginNoArgs
        add esp, 4
        ret
    }
}

// cdecl (frame, slot, fmt, va); the caller pops.
__declspec(naked) void RunListenerArgsThunk() {
    __asm {
        push dword ptr [esp + 4]
        call SkipsListener
        add esp, 4
        test al, al
        jnz skip
        mov eax, addrRunWithContext
        jmp eax
    skip:
        ret
    }
}

// __thiscall (ECX frame, slot), `ret 4`.
__declspec(naked) void RunListenerNoArgsThunk() {
    __asm {
        push ecx
        push ecx
        call SkipsListener
        add esp, 4
        pop ecx
        test al, al
        jnz skip
        mov eax, addrFireScript
        jmp eax
    skip:
        ret 4
    }
}

// luaL_unref: ECX = L, EDX = t, the ref on the stack.
__declspec(naked) void EndThunk() {
    __asm {
        push ecx
        push edx
        call EndDispatch
        pop edx
        pop ecx
        mov eax, addrUnref
        jmp eax
    }
}

struct Walk {
    const char *name;
    uintptr_t begin, run, end; // call sites
    uintptr_t runTarget;       // the fire the run site calls
    const void *beginThunk, *runThunk;
};

const Walk kWalks[] = {
    {"FUN_FIRE_EVENT", Offsets::CALL_FIRE_EVENT_GET_CONTEXT, Offsets::CALL_FIRE_EVENT_RUN_LISTENER,
     Offsets::CALL_FIRE_EVENT_UNREF, Offsets::FUN_FRAME_RUN_SCRIPT_WITH_CONTEXT,
     reinterpret_cast<const void *>(&BeginArgsThunk),
     reinterpret_cast<const void *>(&RunListenerArgsThunk)},
    {"FUN_FIRE_EVENT_NO_ARGS", Offsets::CALL_FIRE_EVENT_NO_ARGS_GET_CONTEXT,
     Offsets::CALL_FIRE_EVENT_NO_ARGS_RUN_LISTENER, Offsets::CALL_FIRE_EVENT_NO_ARGS_UNREF,
     Offsets::FUN_FRAME_FIRE_SCRIPT, reinterpret_cast<const void *>(&BeginNoArgsThunk),
     reinterpret_cast<const void *>(&RunListenerNoArgsThunk)},
};

bool CallsEither(uintptr_t site, uintptr_t engine, const void *ours) {
    const uintptr_t to = Common::CallTarget(site);
    return to == engine || to == reinterpret_cast<uintptr_t>(ours);
}

// All three sites of a walk, or none: a begin without its end would leave the
// event's queue open for good. RegisterAllEvents' site stands alone: nothing is
// queued while no walk is patched. Idempotent.
void PatchCode() {
    const void *end = reinterpret_cast<const void *>(&EndThunk);
    for (const Walk &w : kWalks) {
        if (!CallsEither(w.begin, Offsets::FUN_FRAMESCRIPT_GET_CONTEXT, w.beginThunk) ||
            !CallsEither(w.run, w.runTarget, w.runThunk) ||
            !CallsEither(w.end, Offsets::LUA_REF_UNREF, end)) {
            Debug::Log::Printf("[event] %s is patched by someone else; registration changes "
                               "during its dispatch apply at once",
                               w.name);
            continue;
        }
        Common::RedirectCall(w.begin, Offsets::FUN_FRAMESCRIPT_GET_CONTEXT, w.beginThunk);
        Common::RedirectCall(w.run, w.runTarget, w.runThunk);
        Common::RedirectCall(w.end, Offsets::LUA_REF_UNREF, end);
    }
    Common::RedirectCall(Offsets::CALL_SCRIPT_REGISTER_ALL_EVENTS,
                         Offsets::FUN_FRAME_REGISTER_ALL_EVENTS,
                         reinterpret_cast<const void *>(&RegisterAllEvents));
}

const Game::GlueModuleAutoRegister _gluePatch{&PatchCode};
const Game::ModuleAutoRegister _patch{&PatchCode};

// No walk is running when the UI is torn down. A walk that a Lua error left
// between its begin and its end (an error from a _G metamethod at its
// `event` get/set) must not keep its event queuing for good.
void PrepareForReload() {
    g_active.clear();
    g_stack.clear();
}

const Game::ReloadAutoRegister _reload{&PrepareForReload};
const Game::GlueBootAutoRegister _glueBoot{&PrepareForReload};

} // namespace

void Begin(int eventId) {
    g_stack.push_back(eventId);
    if (Active *a = Find(eventId))
        ++a->depth;
    else
        g_active.push_back({eventId, 1, {}});
}

void End() { EndDispatch(); }

bool Skips(const void *frame) {
    if (g_stack.empty())
        return false;
    const Active *a = Find(g_stack.back());
    if (a == nullptr)
        return false;
    // The walk checks the first queued change for the frame (0x140A6F950).
    for (const Change &c : a->queue)
        if (c.frame == frame)
            return c.unregister;
    return false;
}

bool DeferRegister(void *frame, const char *eventName, Apply now) {
    Active *a = frame != nullptr ? FindByName(eventName) : nullptr;
    if (a == nullptr)
        return false;
    Queue(*a, frame, false, now);
    return true;
}

bool DeferUnregister(void *frame, const char *eventName, Apply now) {
    Active *a = frame != nullptr ? FindByName(eventName) : nullptr;
    if (a == nullptr)
        return false;
    Queue(*a, frame, true, now);
    return true;
}

bool DeferUnregisterAll(void *frame, Apply unregisterNow) {
    if (frame == nullptr || g_active.empty())
        return false;
    // The engine's UnregisterEvent compacts this list: walk a copy.
    const uint32_t count = Game::Read<uint32_t>(frame, Offsets::OFF_SCRIPTOBJECT_EVENT_COUNT);
    const auto *indices =
        Game::Read<const uint32_t *>(frame, Offsets::OFF_SCRIPTOBJECT_EVENT_INDICES);
    const std::vector<uint32_t> events(indices, indices + (indices != nullptr ? count : 0));
    for (const uint32_t id : events)
        if (Find(static_cast<int>(id)) == nullptr)
            if (const char *name = EventName(static_cast<int>(id)))
                unregisterNow(frame, nullptr, name);
    // 0x1405C3F90 queues a remove on every list being dispatched, listed or not:
    // that also cancels a queued register.
    for (Active &a : g_active)
        Queue(a, frame, true, unregisterNow);
    return true;
}

void Forget(const void *frame) {
    for (Active &a : g_active)
        for (size_t i = a.queue.size(); i-- > 0;)
            if (a.queue[i].frame == frame)
                a.queue.erase(a.queue.begin() + static_cast<ptrdiff_t>(i));
}

uint32_t Edits() { return g_edits; }

const char *DispatchingName(const char *eventName) {
    const Active *a = FindByName(eventName);
    return a != nullptr ? EventName(a->id) : nullptr;
}

} // namespace Event::Dispatch
