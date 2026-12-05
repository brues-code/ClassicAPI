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

// `mapvalues(func, ...)` as the 3.80.2 client has it: an engine C function
// (0x140C6A480, registered with the frame-script globals by 0x140C6B070 next
// to Mixin):
//
//   luaL_checktype(L, 1, LUA_TFUNCTION);
//   for each argument i >= 2: push func, push value i, lua_call(L, 1, 1),
//                             lua_replace(L, i)
//   return gettop - 1
//
// so each value is replaced by exactly one result (nil when func returns
// none), in order. After the loop 3.80.2 raises any client error a C
// function left pending (0x1405AC990, a secret-value read in a call); nothing
// in 1.12 leaves one, so that step has nothing to raise here.

#include "Game.h"
#include "HookSecureFunc.h"

namespace BaseLib::MapValues {

namespace {

int __fastcall Script_mapvalues(void *L) {
    Game::Lua::CheckType(L, 1, Game::Lua::TYPE_FUNCTION);
    const int top = Game::Lua::GetTop(L);
    for (int i = 2; i <= top; ++i) {
        Game::Lua::PushValue(L, 1);
        Game::Lua::PushValue(L, i);
        Game::Lua::Call(L, 1, 1);
        Game::Lua::Replace(L, i);
    }
    return top - 1;
}

const Game::Doc::Field kArgs[] = {
    Game::Doc::Req("func", "function", "Called once with each value."),
    Game::Doc::Vararg("any", "The values."),
};
const Game::Doc::Field kRets[] = {
    Game::Doc::Vararg("any", "The first result of each call, in the order of the values."),
};
const Game::Doc::Function kMapValues{
    "Calls func on each value and returns the results in place of the values.",
    kArgs, kRets, "FrameScriptGlobals"};

void RegisterFns() {
    Game::Lua::RegisterGlobalFunction("mapvalues", &Script_mapvalues, &kMapValues);
    HookSecureFunc::Forbid(nullptr, {"mapvalues"}); // registered with the forbidden flag
}

// Registered on both states, as Mixin is: 3.80.2 registers it with the same
// frame-script globals.
const Game::ModuleAutoRegister _autoreg{&RegisterFns};
const Game::GlueModuleAutoRegister _autoregGlue{&RegisterFns};

} // namespace

} // namespace BaseLib::MapValues
