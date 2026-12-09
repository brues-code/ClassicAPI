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
#include "HookSecureFunc.h"
#include "Offsets.h"

namespace Table::Wipe {

// `table.wipe(t)` — removes every key from `t`, keeping its capacity, and
// returns `t`. Port of 3.3.5's `twipe` (0x00852180), call for call: clear
// with `lua_next` + `rawset(k, nil)`, which is safe mid-walk because
// `luaH_next` (0x006FA2A0) walks the node array linearly.
//
// The one addition: 1.12's Lua 5.0 keeps the `getn` length out of band
// (`t.n` or the registry's `sizes`), so clearing keys alone leaves it
// stale. The clear removes `t.n` with the other keys; the `sizes` entry is
// removed here too, which leaves the table as a fresh `{}` is: `luaL_getn`
// finds no stored length and counts. Storing 0 instead pins the length at 0
// for code that refills with `t[i] = v` (issue #173: `table.sort` then sorts
// nothing). Table::Length's getn heal does not cover either case: it only
// lowers a stored length, and it skips weak-valued tables on purpose.
static void DropStoredLength(void *L) {
    Game::Lua::RawGetI(L, Game::Lua::REGISTRY_INDEX,
                       Offsets::LUA_REGISTRY_SIZES_REF); // [t, sizes]
    if (Game::Lua::Type(L, -1) == Game::Lua::TYPE_TABLE) {
        Game::Lua::PushValue(L, 1);
        Game::Lua::PushNil(L);
        Game::Lua::RawSet(L, -3);                         // sizes[t] = nil
    }
    Game::Lua::SetTop(L, -2);                             // pop sizes
}

static int __fastcall Script_table_wipe(void *L) {
    if (Game::Lua::Type(L, 1) != Game::Lua::TYPE_TABLE) {
        Game::Lua::Error(L, "Usage: table.wipe(table)");
        return 0;
    }

    Game::Lua::PushNil(L);
    while (Game::Lua::Next(L, 1) != 0) {
        Game::Lua::SetTop(L, -2);    // pop value
        Game::Lua::PushValue(L, -1); // duplicate key
        Game::Lua::PushNil(L);
        Game::Lua::RawSet(L, 1);     // t[key] = nil
    }

    DropStoredLength(L);

    Game::Lua::SetTop(L, 1);  // return t
    return 1;
}

// --- Documentation ----------------------------------------------------------

const Game::Doc::Field kWipeArgs[] = {
    Game::Doc::Req("tbl", "table"),
};
const Game::Doc::Field kWipeRets[] = {
    Game::Doc::Req("tbl", "table", "The same table, now empty."),
};
const Game::Doc::Function kWipe{"Removes every key from a table.", kWipeArgs, kWipeRets,
                                "LuaGlobals"};

// `wipe` is the global alias 3.3.5's FrameScript compat preamble sets next
// to `tinsert` / `tremove` (`wipe = tab.wipe`), so `wipe == table.wipe`.
// 1.12's preamble predates table.wipe, so the alias is made here; retail
// FrameXML calls it. 3.80.2's table library is in its forbidden set.
static void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("table", "wipe", &Script_table_wipe, &kWipe);
    Game::Lua::RegisterGlobalAlias("wipe", "table", "wipe", &kWipe);
    HookSecureFunc::Forbid("table", {"wipe"});
}

static const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace Table::Wipe
