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

// `CallbackRegistryMixin:TriggerEvent(event, ...)` from retail's
// Blizzard_SharedXMLBase/CallbackRegistry.lua, as a C function. The rest of
// the mixin stays Lua in the embedded addon (Util/CallbackRegistry.lua),
// which adds its methods to the table registered here.
//
// TriggerEvent forwards its arguments to every callback, so in Lua it must
// read `...`, and on 1.12's Lua 5.0 that builds an `arg` table on every
// call, even with no listeners. Every library event goes through it
// (DataProvider, ScrollBox, EventFrame, EventRegistry, the CVar registry),
// and Lua 5.0's stop-the-world collector turns that churn into hitches.
//
// The body is retail's, step for step:
//   - `event` must be a string, and unless self.isUndefinedEventAllowed it
//     must be a key of self.Event; else the retail error texts.
//   - self.executingEvents[event] counts nested dispatches of the event.
//   - self:GetCallbacksByEvent(Closure, event), then each closure through
//     securecallfunction(closure, ...); then GetCallbacksByEvent(Function,
//     event), each through securecallfunction(func, owner, ...). An error
//     goes to the error handler and the other callbacks still run.
//   - The outermost dispatch clears the count and calls
//     self:ReconcileDeferredCallbacks(event, closures, funcs).
// The methods are looked up on self, so a registry that overrides them is
// still honored. CallbackType is EnumUtil.MakeEnum("Closure", "Function").

#include "Game.h"

namespace SharedXml::CallbackRegistry {

namespace {

constexpr int kClosure = 1;
constexpr int kFunction = 2;

// Pushes self[name]. `self` is stack index 1.
void PushField(void *L, const char *name) {
    Game::Lua::PushString(L, name);
    Game::Lua::GetTable(L, 1);
}

// Pushes self:GetCallbacksByEvent(callbackType, event).
void PushCallbacks(void *L, int callbackType) {
    PushField(L, "GetCallbacksByEvent");
    Game::Lua::PushValue(L, 1);
    Game::Lua::PushNumber(L, static_cast<double>(callbackType));
    Game::Lua::PushValue(L, 2);
    Game::Lua::Call(L, 3, 1);
}

// `for owner, cb in pairs(t) do securecallfunction(cb, [owner,] ...) end`
// over the table at `t`, with the arguments at 3..nargs.
void CallEach(void *L, int t, int nargs, bool withOwner) {
    if (Game::Lua::Type(L, t) != Game::Lua::TYPE_TABLE)
        Game::Lua::Error(L, "bad argument #1 to `pairs' (table expected, got %s)",
                         Game::Lua::TypeName(L, Game::Lua::Type(L, t)));
    Game::Lua::PushNil(L);
    const int key = Game::Lua::GetTop(L);
    while (Game::Lua::Next(L, t) != 0) { // [.., key, cb]
        const int errfunc = Game::Lua::PushErrorHandler(L);
        Game::Lua::PushValue(L, key + 1);
        int n = 0;
        if (withOwner) {
            Game::Lua::PushValue(L, key);
            ++n;
        }
        for (int i = 3; i <= nargs; ++i)
            Game::Lua::PushValue(L, i);
        Game::Lua::PCall(L, n + nargs - 2, 0, errfunc);
        Game::Lua::SetTop(L, key); // the key, for the next step
    }
    Game::Lua::SetTop(L, key - 1);
}

int __fastcall Script_TriggerEvent(void *L) {
    const int nargs = Game::Lua::GetTop(L);
    if (Game::Lua::CheckStack(L, nargs + 8) == 0)
        Game::Lua::Error(L, "stack overflow");
    if (Game::Lua::Type(L, 2) != Game::Lua::TYPE_STRING)
        Game::Lua::Error(L, "CallbackRegistryMixin:TriggerEvent 'event' requires string type.");
    PushField(L, "isUndefinedEventAllowed");
    const bool undefinedAllowed = Game::Lua::ToBoolean(L, -1) != 0;
    Game::Lua::SetTop(L, nargs);
    if (!undefinedAllowed) {
        PushField(L, "Event");
        Game::Lua::PushValue(L, 2);
        Game::Lua::GetTable(L, -2);
        const bool defined = Game::Lua::ToBoolean(L, -1) != 0;
        Game::Lua::SetTop(L, nargs);
        if (!defined)
            Game::Lua::Error(L, "CallbackRegistryMixin:TriggerEvent event '%s' doesn't exist.",
                             Game::Lua::ToString(L, 2));
    }

    // local count = (self.executingEvents[event] or 0) + 1
    PushField(L, "executingEvents");
    const int executing = Game::Lua::GetTop(L);
    Game::Lua::PushValue(L, 2);
    Game::Lua::GetTable(L, executing);
    const double count =
        (Game::Lua::ToBoolean(L, -1) != 0 ? Game::Lua::ToNumber(L, -1) : 0.0) + 1.0;
    Game::Lua::SetTop(L, executing);
    Game::Lua::PushValue(L, 2);
    Game::Lua::PushNumber(L, count);
    Game::Lua::SetTable(L, executing);
    Game::Lua::SetTop(L, nargs);

    PushCallbacks(L, kClosure);
    const int closures = nargs + 1;
    if (Game::Lua::ToBoolean(L, closures) != 0)
        CallEach(L, closures, nargs, false);

    PushCallbacks(L, kFunction);
    const int funcs = nargs + 2;
    if (Game::Lua::ToBoolean(L, funcs) != 0)
        CallEach(L, funcs, nargs, true);

    if (count == 1.0) {
        PushField(L, "executingEvents");
        Game::Lua::PushValue(L, 2);
        Game::Lua::PushNil(L);
        Game::Lua::SetTable(L, -3);
        Game::Lua::SetTop(L, funcs);

        PushField(L, "ReconcileDeferredCallbacks");
        Game::Lua::PushValue(L, 1);
        Game::Lua::PushValue(L, 2);
        Game::Lua::PushValue(L, closures);
        Game::Lua::PushValue(L, funcs);
        Game::Lua::Call(L, 4, 0);
    }
    return 0;
}

const Game::Doc::Field kArgs[] = {
    Game::Doc::Req("event", "string"),
    Game::Doc::Vararg("any", "Passed to every callback."),
};
const Game::Doc::Function kTriggerEvent{
    "Calls every callback registered for an event with the given arguments.", kArgs, {}};

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("CallbackRegistryMixin", "TriggerEvent", &Script_TriggerEvent,
                                     &kTriggerEvent);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

} // namespace SharedXml::CallbackRegistry
