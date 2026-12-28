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

// `C_FriendList.SendWhoQueryByName` — sends a /who name-filter query
// invisibly (the server's standard "Players found" chat message
// suppressed; results buffer into the engine's WhoList so the
// existing `GetWhoInfo` / `WHO_LIST_UPDATE` work normally).
//
// Vanilla 1.12 exposes only `SendWho(query)` + `SetWhoToUI(flag)` as
// separate primitives; addons that want to query a specific player
// without triggering the friends-panel popup have to do the dance
// pfUI's `chat.lua` does (~50 lines: pending state, cooldown timer,
// FriendsFrame_OnEvent wrap, flag toggle). This collapses the
// invocation half of that dance to one call.
//
// Routing-flag save/restore: vanilla `VAR_WHO_TO_UI_FLAG` is
// process-global. Setting it to 1 for our query also affects any
// other /who response that lands afterward — a user typing `/who Bob`
// would inherit our flag and lose both the chat-count printer and
// the FriendsFrame popup. To keep our override local to OUR
// response, we hook the SMSG_WHO handler at `FUN_005ADF60`,
// post-original, and restore the prior flag value once our query has
// been answered.
//
// Cooldown: the client has no /who throttle. The server has one, and it
// drops early queries without a reply. The engine's query sender is
// hooked so the cooldown counts every query, not only ours.
//
// The friends-panel suppression itself still needs an addon-side
// `FriendsFrame_OnEvent` wrap — gated on `IsWhoQueryPending()` —
// because we don't hook the WHO_LIST_UPDATE Lua dispatch directly.
// With the wrap + gate, pfUI's ScanWhoName collapses to a one-liner.

#include "Game.h"
#include "Offsets.h"
#include "time/Clock.h"

#include <cstdint>
#include <cstring>

namespace FriendList::Who {

namespace {

// The server's /who cooldown, from tortoise-wow
// `WorldSession::HandleWhoOpcode`: a query less than 30 seconds after the
// last ACCEPTED one is dropped with no reply, and a dropped query does not
// restart the timer.
constexpr uint32_t kCooldownMs = 30000;

// Lost-response safety net: a query with no SMSG_WHO after this long is
// given up on at the next send, whoever makes it.
constexpr uint32_t kPendingWindowMs = 10000;

// When the server last accepted a /who, as far as the client can tell.
uint32_t g_acceptedTick = 0;
bool g_haveAccepted = false;

// True from our send until its SMSG_WHO. The cooldown is longer than
// `kPendingWindowMs`, so two of our queries never overlap. While it is set,
// `VAR_WHO_TO_UI_FLAG` is forced to 1 and `g_savedFlag` holds the value to
// put back.
bool g_pending = false;
int g_savedFlag = 0;

bool OnCooldown() {
    return g_haveAccepted && Time::Clock::Elapsed(g_acceptedTick) < kCooldownMs;
}

void StartCooldown() {
    g_acceptedTick = Time::Clock::NowMs();
    g_haveAccepted = true;
}

int *FlagPtr() {
    return reinterpret_cast<int *>(
        static_cast<uintptr_t>(Offsets::VAR_WHO_TO_UI_FLAG));
}

void BeginPending() {
    g_savedFlag = *FlagPtr();
    *FlagPtr() = 1;
    g_pending = true;
}

void EndPending() {
    if (!g_pending)
        return;
    *FlagPtr() = g_savedFlag;
    g_pending = false;
}

// `__thiscall(this = WhoSystem*, queryStr)` — the inner sender that
// `Script_SendWho` tail-calls. Parses the /who filter syntax and
// ships CMSG_WHO. Returns void; failure is silent (e.g. NULL system
// pointer pre-login).
using SendQuery_t = void(__thiscall *)(void *self, const char *queryStr);

bool SendQueryInternal(const char *fullQuery) {
    auto *system = *reinterpret_cast<void *const *>(
        static_cast<uintptr_t>(Offsets::VAR_SOCIAL_SYSTEM));
    if (system == nullptr)
        return false;
    auto fn = reinterpret_cast<SendQuery_t>(Offsets::FUN_WHO_SYSTEM_SEND_QUERY);
    fn(system, fullQuery);
    return true;
}

// Hook on that same sender. Its only caller is `Script_SendWho` (call at
// 0x005AD3EF), so with our own call above this sees every CMSG_WHO the
// client sends.
//
// A send during the cooldown is one the server drops, so it does not
// restart the cooldown.
using SendQueryHook_t = void(__fastcall *)(void *self, void *edx, const char *queryStr);
SendQueryHook_t SendQuery_o = nullptr;

void __fastcall SendQuery_h(void *self, void *edx, const char *queryStr) {
    if (g_pending && Time::Clock::Elapsed(g_acceptedTick) >= kPendingWindowMs)
        EndPending();
    SendQuery_o(self, edx, queryStr);
    if (!OnCooldown())
        StartCooldown();
}

static const Game::HookAutoRegister _sendHookreg{
    Offsets::FUN_WHO_SYSTEM_SEND_QUERY,
    reinterpret_cast<void *>(&SendQuery_h),
    reinterpret_cast<void **>(&SendQuery_o)};

// Hook on the SMSG_WHO response handler (`FUN_005ADF60`, opcode 0x63).
// All SMSG opcode handlers in 1.12 are `__stdcall(uint32 opcode,
// void *packetReader)` — verified by the `ret 0x8` epilogue on
// `FUN_005ADF60` and its siblings registered via
// `FUN_005AB650(opcode, handler, 0)`. (An earlier version of this
// hook used `__cdecl` based on Ghidra's default decompile signature,
// which corrupted the stack on every call — the trampoline cleaned
// 8 bytes the caller had already cleaned, ESP slid down, and
// execution eventually landed in unmapped memory.)
//
// A reply is the server's proof that it accepted a query, so the cooldown
// restarts here: the server's timer started no later than this, whatever
// the latency was.
//
// The trampoline runs before `EndPending` so the engine's response handling
// (including its `FrameScript_SignalEvent(WHO_LIST_UPDATE)` call
// into Lua) sees `IsWhoQueryPending() == true` and the flag still
// set to 1.
using WhoResponse_t = int(__stdcall *)(uint32_t opcode, void *packet);
WhoResponse_t WhoResponse_o = nullptr;

int __stdcall WhoResponse_h(uint32_t opcode, void *packet) {
    StartCooldown();
    const int result = WhoResponse_o(opcode, packet);
    EndPending();
    return result;
}

static const Game::HookAutoRegister _hookreg{
    Offsets::FUN_SMSG_WHO_RESPONSE,
    reinterpret_cast<void *>(&WhoResponse_h),
    reinterpret_cast<void **>(&WhoResponse_o)};

// `C_FriendList.SendWhoQueryByName(name)` — fires a /who query for
// exactly one character name, buffered into the WhoList so a normal
// `WHO_LIST_UPDATE` + `GetWhoInfo(i)` flow can read the result.
//
// Returns:
//   `true`  — query was sent (sets pending state; cooldown begins).
//   `false` — on cooldown (from any /who, not only ours), name was
//             empty, or the WhoSystem isn't yet initialized (pre-login).
//
// Does NOT suppress the friends-panel popup on response. Addons that
// don't want the popup wrap `FriendsFrame_OnEvent` themselves and
// gate on `C_FriendList.IsWhoQueryPending()`:
//
//   local original = FriendsFrame_OnEvent
//   _G.FriendsFrame_OnEvent = function()
//       if event == "WHO_LIST_UPDATE" and C_FriendList.IsWhoQueryPending() then
//           return
//       end
//       return original()
//   end
//
// (Hooking the engine's signal dispatch to suppress automatically is
// a follow-up — would need a hook on `FrameScript_SignalEvent` or
// the SMSG_WHO handler, both higher-risk than the surface we have
// today.)
const Game::Doc::Field kSendWhoQueryByNameArgs[] = {
    Game::Doc::Req("name", "string"),
};
const Game::Doc::Field kSendWhoQueryByNameRets[] = {
    Game::Doc::Req("sent", "bool",
                   "False when the name is empty, within 30 seconds of the last /who query from "
                   "any source, or before login."),
};
const Game::Doc::Function kSendWhoQueryByName{
    "Sends a /who query for one player name without a chat message.", kSendWhoQueryByNameArgs,
    kSendWhoQueryByNameRets, nullptr, true};

int __fastcall Script_C_FriendList_SendWhoQueryByName(void *L) {
    if (!Game::Lua::IsString(L, 1)) {
        Game::Lua::Error(L,
            "Usage: C_FriendList.SendWhoQueryByName(name)");
        return 0;
    }
    const char *name = Game::Lua::ToString(L, 1);
    if (name == nullptr || *name == '\0') {
        Game::Lua::PushBool(L, 0);
        return 1;
    }
    if (OnCooldown()) {
        Game::Lua::PushBoolean(L, 0);
        return 1;
    }

    // Build the "n-<name>" filter the engine's parser expects. Bound
    // by the realistic max character name length (12) plus the
    // 2-char prefix plus a NUL — 16 bytes is comfortably enough; cap
    // at 48 for paranoia in case a server allows longer names.
    char query[64];
    const size_t prefixLen = 2;
    const size_t maxName = sizeof(query) - prefixLen - 1;
    size_t nameLen = std::strlen(name);
    if (nameLen > maxName)
        nameLen = maxName;
    std::memcpy(query, "n-", prefixLen);
    std::memcpy(query + prefixLen, name, nameLen);
    query[prefixLen + nameLen] = '\0';

    // Fails before login, when the WhoSystem singleton is null.
    if (!SendQueryInternal(query)) {
        Game::Lua::PushBoolean(L, 0);
        return 1;
    }
    // The engine reads the routing flag when the reply arrives, not when
    // the query is sent.
    BeginPending();
    Game::Lua::PushBoolean(L, 1);
    return 1;
}

// `C_FriendList.IsWhoQueryPending()` — true while our
// `SendWhoQueryByName` query still waits for its SMSG_WHO response.
// `WhoResponse_h` clears it; `SendQuery_h` clears it at the next /who of
// any kind when the response is lost.
const Game::Doc::Field kIsWhoQueryPendingRets[] = {
    Game::Doc::Req("isPending", "bool"),
};
const Game::Doc::Function kIsWhoQueryPending{
    "Returns whether a query from SendWhoQueryByName still waits for its results.", {},
    kIsWhoQueryPendingRets, nullptr, true};

int __fastcall Script_C_FriendList_IsWhoQueryPending(void *L) {
    Game::Lua::PushBoolean(L, g_pending);
    return 1;
}

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_FriendList", "SendWhoQueryByName",
                                     &Script_C_FriendList_SendWhoQueryByName,
                                     &kSendWhoQueryByName);
    Game::Lua::RegisterTableFunction("C_FriendList", "IsWhoQueryPending",
                                     &Script_C_FriendList_IsWhoQueryPending,
                                     &kIsWhoQueryPending);
}

// Clear the pending query on every in-game Lua (re)build — login OR
// /reload. The DLL survives a logout→character-select→login, so a query
// whose SMSG_WHO response never crossed that boundary would otherwise leave
// IsWhoQueryPending() true for the next character and our
// VAR_WHO_TO_UI_FLAG override forced on. ModuleAutoRegister fires per login
// and per /reload, before any addon runs, so this always precedes a new
// query.
//
// The cooldown stays: the server keeps its timer on the session, which
// survives both /reload and character select.
void ResetState() {
    EndPending();
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};
const Game::ModuleAutoRegister _resetOnInit{&ResetState};

} // namespace

} // namespace FriendList::Who
