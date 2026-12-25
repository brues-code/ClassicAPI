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

#include "Game.h"
#include "lua/Arg.h"

namespace Table::Contains {

// `table.contains(table [, value])` as the _forever_ 1.60.1 client has it
// (0x1412E3230): lua_next over every entry, each value compared with lua_equal
// (so `__eq` runs), and no walk at all for a nil value.
static int __fastcall Script_table_contains(void *L) {
    const char *usage = "Usage: local containsValue = table.contains(table [, value])";
    if (Game::Lua::Type(L, 1) != Game::Lua::TYPE_TABLE)
        Game::Lua::Arg::Usage(L, 1, usage);
    Game::Lua::SetTop(L, 2);
    bool found = false;
    if (Game::Lua::Type(L, 2) != Game::Lua::TYPE_NIL) {
        Game::Lua::PushNil(L);
        while (!found && Game::Lua::Next(L, 1) != 0) {
            found = Game::Lua::Equal(L, -1, 2) != 0;
            Game::Lua::SetTop(L, -2); // pop the value, keep the key for Next
        }
    }
    Game::Lua::PushBool(L, found);
    return 1;
}

static const Game::Doc::Field kArgs[] = {
    Game::Doc::Req("table", "table"),
    Game::Doc::Opt("value", "any", nullptr, "The value to look for."),
};
static const Game::Doc::Field kRets[] = {
    Game::Doc::Req("containsValue", "bool", "Always false for a nil value."),
};
static const Game::Doc::Function kDoc{
    "Returns whether any value in a table equals the given value.", kArgs, kRets};

static void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("table", "contains", &Script_table_contains, &kDoc);
}

static const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};
static const Game::GlueModuleAutoRegister _glueAutoreg{&RegisterLuaFunctions};

} // namespace Table::Contains
