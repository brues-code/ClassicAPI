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

#include "HookSecureFunc.h"

#include "Game.h"
#include "Offsets.h"

namespace HookSecureFunc {

namespace {

// The forbidden set (3.80.2 DAT_1444618ec): a registry ref to a table whose
// keys are the functions hooksecurefunc refuses. Made per Lua state by
// ForbidStateLibraries; the state that held the old one is gone by then.
int g_forbidden = 0;

// Pushes the forbidden table, or nil before the state has one.
void PushForbidden(void *L) {
    if (g_forbidden > 0)
        Game::Lua::RawGetI(L, Game::Lua::REGISTRY_INDEX, g_forbidden);
    else
        Game::Lua::PushNil(L);
}

// FUN_1405bb370 with no unmark: forbidden[value] = true for the function at
// the absolute stack index `idx`.
void MarkForbidden(void *L, int idx) {
    if (Game::Lua::Type(L, idx) != Game::Lua::TYPE_FUNCTION)
        return;
    PushForbidden(L);
    if (Game::Lua::Type(L, -1) == Game::Lua::TYPE_TABLE) {
        Game::Lua::PushValue(L, idx);
        Game::Lua::PushBoolean(L, 1);
        Game::Lua::RawSet(L, -3);
    }
    Game::Lua::SetTop(L, -2);
}

bool IsForbidden(void *L, int idx) {
    PushForbidden(L);
    bool forbidden = false;
    if (Game::Lua::Type(L, -1) == Game::Lua::TYPE_TABLE) {
        Game::Lua::PushValue(L, idx);
        Game::Lua::RawGet(L, -2);
        forbidden = Game::Lua::ToBoolean(L, -1) != 0;
        Game::Lua::SetTop(L, -2);
    }
    Game::Lua::SetTop(L, -2);
    return forbidden;
}

// FUN_1405bb440: marks every function reachable from the table at the
// absolute index `t`, entering each table once (`visited` is the absolute
// index of the set of tables already entered). Keys are not walked.
void MarkReachable(void *L, int visited, int t) {
    Game::Lua::PushValue(L, t);
    Game::Lua::RawGet(L, visited);
    const bool seen = Game::Lua::ToBoolean(L, -1) != 0;
    Game::Lua::SetTop(L, -2);
    if (seen)
        return;
    Game::Lua::PushValue(L, t);
    Game::Lua::PushBoolean(L, 1);
    Game::Lua::RawSet(L, visited);
    if (Game::Lua::CheckStack(L, 4) == 0)
        return;
    Game::Lua::PushNil(L);
    while (Game::Lua::Next(L, t) != 0) { // [.., key, value]
        const int value = Game::Lua::GetTop(L);
        if (Game::Lua::Type(L, value) == Game::Lua::TYPE_TABLE)
            MarkReachable(L, visited, value);
        else
            MarkForbidden(L, value);
        Game::Lua::SetTop(L, value - 1);
    }
}

// 1.12's taint is the context word: `lua_tainted` is
// VAR_FRAMESCRIPT_EXEC_CONTEXT, `lua_taintexpected` its depth, and each
// value carries a word at OFF_LUA_TVALUE_CONTEXT (see Offsets.h). A copied
// value with a nonzero word makes that word current while the depth is
// nonzero, and the protected-action gate (0x00494A50) refuses movement and
// similar actions under any nonzero context. 3.3.5's taint calls map 1:1;
// its `lua_taintedclosure` guard has no 1.12 counterpart (the engine's own
// script runner restores on the depth alone).
uint32_t &Context() {
    return Game::Ref<uint32_t>(Offsets::VAR_FRAMESCRIPT_EXEC_CONTEXT);
}

int32_t &Depth() {
    return Game::Ref<int32_t>(Offsets::VAR_FRAMESCRIPT_EXEC_CONTEXT_DEPTH);
}

using IndexAcceptable_t = uint8_t *(__fastcall *)(void *L, int idx);

// `lua_settaint(L, idx, word)` — the value at a stack index takes `word`.
void SetContextWord(void *L, int idx, uint32_t word) {
    uint8_t *o = reinterpret_cast<IndexAcceptable_t>(Offsets::LUA_INDEX_ACCEPTABLE)(L, idx);
    *reinterpret_cast<uint32_t *>(o + Offsets::OFF_LUA_TVALUE_CONTEXT) = word;
}

// `if (lua_taintexpected) lua_tainted = word; if (--lua_taintexpected <= 0)
// lua_taintexpected = 0;` — the close of every 3.3.5 taint scope.
void CloseContextScope(uint32_t word) {
    if (Depth() != 0)
        Context() = word;
    if (--Depth() <= 0)
        Depth() = 0;
}

} // namespace

// Wrapper closure body — called when the hooked function is invoked.
// Stack contains the wrapper's args (`[arg1..argN]`); the closure's
// upvalues hold `(orig, callback)`. 3.3.5's FrameScript_HookWrapper
// (0x00817050):
//
//   1. orig(...) with lua_call under the caller's context — an error in
//      the original propagates to the caller, as it would unhooked, and a
//      protected function hooked from an addon still runs for a key
//      binding.
//   2. Results sink below the args, so they end up as the wrapper's
//      return frame without being copied again.
//   3. callback(...) through lua_pcall with the engine's frame-script
//      message handler as errfunc: a broken hook is REPORTED the way any
//      script error is (the error frame / geterrorhandler), and the
//      original's results still reach the caller. The callback's word
//      becomes current when it is pushed; the caller's context is put back
//      after, so the hook's taint does not leak into the caller.
int __fastcall Wrapper(void *L) {
    const int nargs = Game::Lua::GetTop(L);

    // (1) Stack after: `[arg1..argN, res1..resM]`.
    for (int i = 1; i <= nargs; ++i)
        Game::Lua::PushValue(L, i);
    Game::Lua::PushValue(L, Game::Lua::UpvalueIndex(1));
    Game::Lua::Insert(L, nargs + 1);
    Game::Lua::Call(L, nargs, Game::Lua::MULTRET);
    const int nresults = Game::Lua::GetTop(L) - nargs;

    // (2) Each `Insert(L, 1)` moves the top value to the bottom; nresults
    //     of them rotate the results block beneath the args.
    //     Stack after: `[res1..resM, arg1..argN]`.
    for (int i = 0; i < nresults; ++i)
        Game::Lua::Insert(L, 1);

    // (3) Stack: `[res1..resM, errfunc, callback, arg1..argN]`. The
    //     handler ref is the one every engine script pcall passes; 0 (not
    //     yet set) falls back to no handler rather than a bad index.
    ++Depth();
    const uint32_t taint = Context();
    Game::Lua::PushValue(L, Game::Lua::UpvalueIndex(2));
    Game::Lua::Insert(L, nresults + 1);
    int errIdx = 0;
    if (Game::Lua::PushErrorHandler(L) != 0) {
        Game::Lua::Insert(L, nresults + 1);
        errIdx = nresults + 1;
    }
    Game::Lua::PCall(L, nargs, 0, errIdx);
    CloseContextScope(taint);

    // Drop the handler and any error value — `[res1..resM]` remains.
    Game::Lua::SetTop(L, nresults);
    return nresults;
}

// 3.3.5's `lua_settaint` pair, `lua_pushcclosure`, `lua_settaint` on the
// closure, then the context goes back to the ORIGINAL's word — 3.3.5's
// `savedTaint`, which it reads before its lua_insert and which is the
// original's word there. It cannot be read here: every caller has already
// moved the hook, and copying the hook makes its word current. The store
// that follows runs under that context, and it must: 1.12's lua_insert
// gives a zero-word value the current context (0x006F324B), so the key and
// the wrapper inserted before hooksecurefunc's rawset would otherwise take
// the hook's word. With a hook from /run that put the macro context on
// _G.JumpOrAscendStart, the JUMP binding's GETGLOBAL made it current, and
// the jump was refused with MACRO_ACTION_FORBIDDEN.
void PushWrapper(void *L, uint32_t origWord, uint32_t hookWord) {
    SetContextWord(L, -2, origWord);
    SetContextWord(L, -1, hookWord);
    Game::Lua::PushCClosure(L, &Wrapper, 2);
    SetContextWord(L, -1, origWord);
    Context() = origWord;
}

// 3.3.5's Script_HookScript (0x0049EDB0) from the script lookup on:
//   * no handler: the hook becomes the handler, stored under the caller's
//     context (3.3.5 `m_tainted = lua_tainted`);
//   * otherwise the wrapper over (old, hook) is stored under the SCRIPT's
//     context, which the slot keeps (3.3.5 leaves `m_tainted` alone), so a
//     client script hooked from an addon still runs as the client's.
// The caller's context is current again on return.
int SetHookedScript(void *L, uint32_t hookWord, uint32_t scriptWord,
                    int(__fastcall *setScript)(void *L)) {
    if (Game::Lua::Type(L, 4) != Game::Lua::TYPE_FUNCTION) {
        Game::Lua::SetTop(L, 3);    // (self, type, hook)
        Context() = hookWord;
        return setScript(L);
    }
    Game::Lua::Insert(L, 3);        // (self, type, old, hook)
    PushWrapper(L, scriptWord, hookWord); // (self, type, wrapper)
    if (++Depth() != 0)
        Context() = scriptWord;
    const int n = setScript(L);
    CloseContextScope(hookWord);
    return n;
}

void ErrorHookScriptUsage(void *L, const char *objectName) {
    Game::Lua::Error(L, "%s:HookScript(): Usage: (\"frameScriptTypeName\", function[, bindingType])",
                     objectName);
}

void ErrorHookScriptMissing(void *L, const char *objectName, const char *script) {
    Game::Lua::Error(L, "%s:HookScript(): Doesn't have a \"%s\" script", objectName,
                     script != nullptr ? script : "");
}

void ForbidStateLibraries() {
    void *L = Game::Lua::State();
    if (L == nullptr)
        return;
    const int top = Game::Lua::GetTop(L);
    Game::Lua::NewTable(L);
    const int ref = Game::Lua::Ref(L, Game::Lua::REGISTRY_INDEX);
    g_forbidden = ref > 0 ? ref : 0;
    Game::Lua::NewTable(L); // the visited set
    Game::Lua::PushValue(L, Game::Lua::GLOBALS_INDEX);
    MarkReachable(L, top + 1, top + 2);
    // 1.12 opens these with its base library (0x00811E28); 3.80.2 registers
    // them with the game API, after its walk, so they stay hookable there.
    PushForbidden(L);
    for (const char *name : {"debugprofilestart", "debugprofilestop"}) {
        Game::Lua::PushString(L, name);
        Game::Lua::RawGet(L, Game::Lua::GLOBALS_INDEX);
        if (Game::Lua::Type(L, -1) != Game::Lua::TYPE_FUNCTION) {
            Game::Lua::SetTop(L, -2);
            continue;
        }
        Game::Lua::PushNil(L);
        Game::Lua::RawSet(L, -3);
    }
    Game::Lua::SetTop(L, top);
}

void Forbid(const char *table, std::initializer_list<const char *> names) {
    void *L = Game::Lua::State();
    if (L == nullptr)
        return;
    const int top = Game::Lua::GetTop(L);
    if (table != nullptr) {
        Game::Lua::PushString(L, table);
        Game::Lua::RawGet(L, Game::Lua::GLOBALS_INDEX);
        if (Game::Lua::Type(L, -1) != Game::Lua::TYPE_TABLE) {
            Game::Lua::SetTop(L, top);
            return;
        }
    } else {
        Game::Lua::PushValue(L, Game::Lua::GLOBALS_INDEX);
    }
    for (const char *name : names) {
        Game::Lua::PushString(L, name);
        Game::Lua::RawGet(L, top + 1);
        MarkForbidden(L, top + 2);
        Game::Lua::SetTop(L, top + 1);
    }
    Game::Lua::SetTop(L, top);
}

namespace {

// `hooksecurefunc([table,] "function", hookfunc)` — replaces
// `table[name]` (default `_G`) with a wrapper that runs the original, then
// `hookfunc` with the same args, and returns the original's results.
// 3.3.5's Script_hooksecurefunc (0x00817170):
//   * a non-table first argument means `_G` is inserted at index 1, so
//     both forms share one index layout;
//   * the name only has to pass lua_isstring, so a number works (and is
//     looked up as its string, the same as lua_tostring makes it);
//   * the original is read with lua_gettable (inherited methods resolve
//     through __index) but the wrapper is written with lua_rawset, so a
//     target's __newindex never runs;
//   * the wrapper keeps the ORIGINAL's context word, so hooking a client
//     function from an addon leaves it the client's: the JUMP binding
//     calling a hooked JumpOrAscendStart still passes the protected-action
//     gate. The original is read under a cleared context, so the context
//     afterwards is the original's own word (lua_gettable makes a nonzero
//     word current and stamps a zero one with the cleared context). The
//     hook keeps the caller's word. Both keys are pushed fresh rather than
//     copied, so the name's own word never becomes current;
//   * the error texts are 3.3.5's.
// 3.80.2 (FUN_1405c1d10) adds one check after the read: an original in the
// forbidden set is refused, in either form ("is forbidden for hooking").
int __fastcall Script_HookSecureFunc(void *L) {
    const bool implicitGlobals = Game::Lua::Type(L, 1) != Game::Lua::TYPE_TABLE;
    if (implicitGlobals) {
        Game::Lua::PushValue(L, Game::Lua::GLOBALS_INDEX);
        Game::Lua::Insert(L, 1);
    }

    if (!Game::Lua::IsString(L, 2) ||
        Game::Lua::Type(L, 3) != Game::Lua::TYPE_FUNCTION) {
        Game::Lua::Error(L, "Usage: hooksecurefunc([table,] \"function\", hookfunc)");
        return 0;
    }
    Game::Lua::SetTop(L, 3);                    // [t, name, hookfunc]
    // Converts a number name to its string in place; the string stays on
    // the stack, so the pointer outlives every use below.
    const char *name = Game::Lua::ToString(L, 2);

    const uint32_t taint = Context();
    if (++Depth() != 0)
        Context() = 0;

    Game::Lua::PushString(L, name);
    Game::Lua::GetTable(L, 1);                  // [t, name, hookfunc, orig]
    const bool isFunction = Game::Lua::Type(L, -1) == Game::Lua::TYPE_FUNCTION;
    const bool forbidden = isFunction && IsForbidden(L, 4);
    const bool hooked = isFunction && !forbidden;
    if (hooked) {
        const uint32_t functionTaint = Context();
        Game::Lua::Insert(L, 3);                // [t, name, orig, hookfunc]
        PushWrapper(L, functionTaint, taint);   // [t, name, wrapper]
        Game::Lua::PushString(L, name);
        Game::Lua::Insert(L, 3);                // [t, name, name, wrapper]
        Game::Lua::RawSet(L, 1);                // t[name] = wrapper
    }
    CloseContextScope(taint);

    if (forbidden) {
        Game::Lua::Error(L, "hooksecurefunc(): %s is forbidden for hooking", name);
        return 0;
    }
    if (!hooked) {
        Game::Lua::Error(L, "hooksecurefunc(): %s is not a function", name);
        return 0;
    }
    return 0;
}

// `setsecurehookforbidden(function)` — 3.80.2's FUN_1405c2100: adds the
// function to the forbidden set, from untainted code only.
int __fastcall Script_SetSecureHookForbidden(void *L) {
    if (Game::Lua::Type(L, 1) != Game::Lua::TYPE_FUNCTION) {
        Game::Lua::Error(L, "Usage: setsecurehookforbidden(function)");
        return 0;
    }
    if (Context() != 0) {
        Game::Lua::Error(L, "setsecurehookforbidden(): cannot call from a tainted context");
        return 0;
    }
    MarkForbidden(L, 1);
    return 0;
}

} // namespace

static const Game::Doc::Field kArgs[] = {
    Game::Doc::Opt("table", "table", nullptr,
                   "The table that holds the function; the global table when omitted."),
    Game::Doc::Req("name", "string", "The key of the function to hook."),
    Game::Doc::Req("hookfunc", "function",
                   "Called after the original with the same arguments; its returns are "
                   "discarded."),
};
static const Game::Doc::Function kHookSecureFunc{
    "Hooks a function so another function runs after it, keeping the original's returns.",
    kArgs, {}, "FrameScriptGlobals"};

static const Game::Doc::Field kForbidArgs[] = {
    Game::Doc::Req("func", "function", "The function hooksecurefunc will refuse to hook."),
};
static const Game::Doc::Function kSetSecureHookForbidden{
    "Stops hooksecurefunc from hooking a function. Works only from untainted code.", kForbidArgs,
    {}, "FrameScriptGlobals"};

// Both are FrameScript core functions in 3.80.2, installed before its
// forbidden-set walk, so both are in the set.
static void ForbidCore() { Forbid(nullptr, {"hooksecurefunc", "setsecurehookforbidden"}); }

static void RegisterLuaFunctions() {
    Game::Lua::RegisterGlobalFunction("hooksecurefunc", &Script_HookSecureFunc,
                                      &kHookSecureFunc);
    Game::Lua::RegisterGlobalFunction("setsecurehookforbidden", &Script_SetSecureHookForbidden,
                                      &kSetSecureHookForbidden);
    ForbidCore();
}
// 4.3.4 registers it from FrameScript_Initialize, which runs for the glue
// state (Client.cpp) as well as the world (GameUI.cpp).
static void RegisterGlueFunctions() {
    Game::Lua::RegisterGlueFunction("hooksecurefunc", &Script_HookSecureFunc, &kHookSecureFunc);
    Game::Lua::RegisterGlueFunction("setsecurehookforbidden", &Script_SetSecureHookForbidden,
                                    &kSetSecureHookForbidden);
    ForbidCore();
}

static const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};
static const Game::GlueModuleAutoRegister _autoregGlue{&RegisterGlueFunctions};

} // namespace HookSecureFunc
