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

// `ProxyUtil.CreateProxyMixin(proxyCollection, privateMixin, funcs)` from
// retail's Blizzard_SharedXMLBase/ProxyUtil.lua, as a C function. The rest of
// ProxyUtil stays Lua in the embedded addon (Util/ProxyUtil.lua), which adds
// its functions to the table registered here.
//
// Retail returns a new table with one wrapper per name in `funcs` (read with
// ipairs): `mixin[name] = function(self, ...) return
// func(proxyCollection:ToPrivate(self), ...) end`, where `func` is
// privateMixin[name] read when the mixin is made. On 1.12's Lua 5.0 that
// wrapper builds an `arg` table on every call, and every public method of a
// pool (Acquire, Release, EnumerateActive, ...) and of a menu description
// goes through one. Lua 5.0's collector is stop-the-world, so pools used per
// UNIT_AURA or per scroll step turn that churn into hitches.
//
// Here each wrapper is a C closure over (func, proxyCollection) that swaps
// self for proxyCollection:ToPrivate(self) and calls func with the other
// arguments at their exact count, returning every result. An error in either
// call propagates to the caller, as in retail.

#include "Game.h"

namespace SharedXml::ProxyUtil {

namespace {

// Upvalues: 1 = func, 2 = proxyCollection.
int __fastcall Wrapper(void *L) {
    if (Game::Lua::GetTop(L) == 0)
        Game::Lua::SetTop(L, 1); // a nil self
    const int nargs = Game::Lua::GetTop(L);
    if (Game::Lua::CheckStack(L, 4) == 0)
        Game::Lua::Error(L, "stack overflow");
    Game::Lua::PushValue(L, Game::Lua::UpvalueIndex(2)); // [.., pc]
    Game::Lua::PushString(L, "ToPrivate");
    Game::Lua::GetTable(L, -2);                          // [.., pc, ToPrivate]
    Game::Lua::Insert(L, -2);                            // [.., ToPrivate, pc]
    Game::Lua::PushValue(L, 1);
    Game::Lua::Call(L, 2, 1);                            // [.., private]
    Game::Lua::Replace(L, 1);                            // [private, args..]
    Game::Lua::PushValue(L, Game::Lua::UpvalueIndex(1));
    Game::Lua::Insert(L, 1);                             // [func, private, args..]
    Game::Lua::Call(L, nargs, Game::Lua::MULTRET);
    return Game::Lua::GetTop(L);
}

int __fastcall Script_CreateProxyMixin(void *L) {
    Game::Lua::SetTop(L, 3); // proxyCollection, privateMixin, funcs
    if (Game::Lua::Type(L, 3) != Game::Lua::TYPE_TABLE)
        Game::Lua::Error(L, "bad argument #1 to `ipairs' (table expected, got %s)",
                         Game::Lua::TypeName(L, Game::Lua::Type(L, 3)));
    Game::Lua::NewTable(L); // 4: mixin
    for (int i = 1;; ++i) {
        Game::Lua::RawGetI(L, 3, i); // 5: funcString
        if (Game::Lua::Type(L, 5) == Game::Lua::TYPE_NIL) {
            Game::Lua::SetTop(L, 4);
            break;
        }
        Game::Lua::PushValue(L, 5);
        Game::Lua::GetTable(L, 2); // 6: privateMixin[funcString]
        Game::Lua::PushValue(L, 1);
        Game::Lua::PushCClosure(L, &Wrapper, 2); // 6: wrapper
        Game::Lua::SetTable(L, 4);               // mixin[funcString] = wrapper
    }
    return 1;
}

const Game::Doc::Field kArgs[] = {
    Game::Doc::Req("proxyCollection", "table", "Converts a proxy to its private object with ToPrivate."),
    Game::Doc::Req("privateMixin", "table"),
    Game::Doc::Req("funcs", "table", "The names of the privateMixin methods to expose."),
};
const Game::Doc::Field kRets[] = {
    Game::Doc::Req("mixin", "table"),
};
const Game::Doc::Function kCreateProxyMixin{
    "Returns a mixin whose methods call the same methods of the private object behind a proxy.",
    kArgs, kRets};

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("ProxyUtil", "CreateProxyMixin", &Script_CreateProxyMixin,
                                     &kCreateProxyMixin);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

} // namespace SharedXml::ProxyUtil
