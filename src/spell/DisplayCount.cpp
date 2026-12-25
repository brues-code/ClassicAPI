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

// `C_Spell.GetSpellDisplayCount(spellIdentifier [, maxDisplayCount,
// replacementString])`, as the _forever_ 1.60.1 client has it (0x1415E3360):
// a spell with a reagent cost gives the casts its reagents allow, or the
// replacement when that is over the maximum; any other spell gives its
// charges when it has two or more, else "". No 1.12 spell has charges.

#include "DisplayCount.h"

#include "Arg.h"
#include "CastCount.h"

#include "Game.h"
#include "lua/Arg.h"

#include <cstdint>
#include <cstdio>

namespace Spell::DisplayCount {

Limit ReadLimit(void *L, int arg, const char *usage) {
    Limit limit;
    int32_t maxCount = limit.maxCount;
    Game::Lua::Arg::Text replacement{limit.replacement, 0};
    Game::Lua::Arg::Int32(L, arg, usage, maxCount, true);
    Game::Lua::Arg::String(L, arg + 1, usage, replacement, true);
    limit.maxCount = maxCount;
    limit.replacement = replacement.data;
    return limit;
}

void Push(void *L, int count, const Limit &limit) {
    if (limit.maxCount < count) {
        Game::Lua::PushString(L, limit.replacement);
        return;
    }
    char text[16];
    std::snprintf(text, sizeof text, "%d", count);
    Game::Lua::PushString(L, text);
}

namespace {

int __fastcall Script_GetSpellDisplayCount(void *L) {
    const int spellID = Spell::Arg::ResolveSpellID(L, 1);
    const Limit limit = ReadLimit(L, 2,
                                  "Usage: local displayCount = C_Spell.GetSpellDisplayCount("
                                  "spellIdentifier [, maxDisplayCount, replacementString])");
    if (Spell::CastCount::NeedsReagents(spellID))
        Push(L, Spell::CastCount::ForSpell(spellID), limit);
    else
        Game::Lua::PushString(L, "");
    return 1;
}

const Game::Doc::Field kArgs[] = {
    Game::Doc::Req("spellIdentifier", "SpellIdentifier", "A spell ID, spell link, or spell name."),
    Game::Doc::Opt("maxDisplayCount", "number", "9999", "The largest count to show."),
    Game::Doc::Opt("replacementString", "cstring", "\"*\"", "The text for a larger count."),
};
const Game::Doc::Field kRets[] = {
    Game::Doc::Req("displayCount", "string", "Empty for a spell that needs no reagents."),
};
const Game::Doc::Function kDoc{
    "Returns the count text of a spell: how many times you can cast it with the reagents you "
    "carry.",
    kArgs, kRets};

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_Spell", "GetSpellDisplayCount",
                                     &Script_GetSpellDisplayCount, &kDoc);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

} // namespace Spell::DisplayCount
