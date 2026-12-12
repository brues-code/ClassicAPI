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

// The TradeSkill window's 3.3.5 filters: `TradeSkillOnlyShowMakeable`,
// `TradeSkillOnlyShowSkillUps`, `Set/GetTradeSkillItemLevelFilter`,
// `Set/GetTradeSkillItemNameFilter` and `TRADE_SKILL_FILTER_UPDATE`.
//
// 3.3.5 keeps them on CGTradeSkillInfo and applies them in its visibility
// pass, SetInvTypeFilter (0x005DCC40). A recipe row is hidden there when its
// subclass is not shown, its slot fails the slot mask, the makeable filter is
// on and its available count is 0, the skill-up filter is on and its
// difficulty is above easy, or a level or name filter is set and
// Profession_FilterSpell (0x005DC110) rejects it. A header is hidden when no
// row of its group is visible.
//
// 1.12's pass (FUN_TRADE_SKILL_APPLY_FILTERS) is the same pass with only the
// subclass and slot filters. It tests the slot mask at two places, both for
// recipe rows only: the header member count, and the row's visible flag.
// Each loads the mask into ECX and tests the row's slot bit against it. Here
// each load answers the mask when the row passes the 3.3.5 filters and 0
// when it fails, so the engine's own test hides the row and leaves its
// header without members, which hides the header too: 3.3.5's result.
//
// State as in 3.3.5:
//   - Opening another skill line clears the name, level and makeable
//     filters, not the skill-up filter (SetTradeSkill, 0x005DE120). 1.12's
//     open (FUN_TOGGLE_TRADE_SKILL) resets its own masks the same way.
//   - Logging out clears the name filter and forgets the line
//     (CGTradeSkillInfo::ShutdownGame), so the next open clears the others
//     whatever the line. Neither reset signals an event.
//   - Each setter re-runs the pass with flag 1 and signals TRADE_SKILL_UPDATE,
//     open window or not, as 3.3.5's do; the name setter signals
//     TRADE_SKILL_FILTER_UPDATE instead (SetItemNameFilter, 0x005DCF60).
//
// The name filter is folded once when set (Text::Fold, 3.3.5's
// CaseAccentInsensitiveParse), and a recipe matches when the folded filter
// is in the folded text of any of these, in Profession_FilterSpell's order:
//   1. the created item's stat lines ("+5 Stamina"), resistance lines and
//      spells ("Use: Restores 500 health ..."), and its description;
//   2. the recipe's name, its reagents' names, its tools' names, its spell
//      focus's name ("Anvil") and its description.
// An item not in the cache gives no text, as in 3.3.5. 3.3.5's socket, gem
// and totem-category texts have no 1.12 data. The setter skips text whose
// fold equals the current filter: it matches the same recipes.
//
// One 1.12 difference is undone: 1.12's build stores 0 as the available
// count of a recipe with no reagent slot, where 3.3.5 keeps -1, which its
// makeable filter lets through. Such a recipe passes here too.

#include "Common.h"
#include "Game.h"
#include "Offsets.h"
#include "dbc/Lookup.h"
#include "event/Custom.h"
#include "item/Record.h"
#include "spell/Description.h"
#include "spell/Lookup.h"
#include "text/Fold.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <iterator>
#include <string>
#include <string_view>

namespace TradeSkill::Filter {

namespace {

using ApplyFilters_t = void(__fastcall *)(int applyMasks);
using FireEvent_t = void(__fastcall *)(int eventID);

// CGTradeSkillInfo's filter state.
struct State {
    uint32_t line = 0; // the skill line the state belongs to (m_lastSkillLineID)
    bool onlyMakeable = false;
    bool onlySkillUps = false;
    int minLevel = 0;
    int maxLevel = 0;
    std::u16string name; // folded (m_itemNameFilter); empty means none
};

State g_state;

// Clears the line-bound filters when the window shows another line.
State &Current() {
    const uint32_t open = Game::Read<uint32_t>(Offsets::VAR_CURRENT_TRADESKILL_LINE);
    if (open != 0 && open != g_state.line) {
        g_state.line = open;
        g_state.onlyMakeable = false;
        g_state.minLevel = 0;
        g_state.maxLevel = 0;
        g_state.name.clear();
    }
    return g_state;
}

// Whether the recipe has a reagent slot with an item and a count: the slots
// 3.3.5's available count takes its minimum over.
bool HasReagent(const uint8_t *spell) {
    for (int i = 0; i < Offsets::SPELL_MAX_REAGENTS; ++i) {
        if (Game::Read<int>(spell, Offsets::OFF_SPELL_REAGENT_ID + i * 4) != 0 &&
            Game::Read<int>(spell, Offsets::OFF_SPELL_REAGENT_COUNT + i * 4) != 0)
            return true;
    }
    return false;
}

// 3.3.5's s_itemModTokens over the stat types 1.12 items carry; "" has no
// line.
constexpr const char *kItemModTokens[] = {
    "ITEM_MOD_MANA",     "ITEM_MOD_HEALTH",    "",
    "ITEM_MOD_AGILITY",  "ITEM_MOD_STRENGTH",  "ITEM_MOD_INTELLECT",
    "ITEM_MOD_SPIRIT",   "ITEM_MOD_STAMINA",
};

// Resistance schools as the item record orders them from OFF_ITEMSTATS_RES_HOLY.
constexpr int kSchoolHoly = 1;
constexpr int kSchoolFire = 2;
constexpr int kSchoolArcane = 6;

// ITEM_SPELL_TRIGGER codes.
constexpr uint32_t kTriggerOnUse = 0;
constexpr uint32_t kTriggerOnEquip = 1;
constexpr uint32_t kTriggerOnProc = 2;

// 3.3.5's text buffers.
constexpr int kTextSize = 1024;

int Resistance(const uint8_t *item, int school) {
    return Game::Read<int>(item, Offsets::OFF_ITEMSTATS_RES_HOLY + (school - kSchoolHoly) * 4);
}

// The created item's texts: stat lines, resistance lines, spells and the
// description.
bool ItemTextMatches(const uint8_t *item, std::u16string_view name) {
    using Game::Lua::GlobalText;
    using Text::Fold::Contains;
    char text[kTextSize];

    for (int i = 0; i < Offsets::ITEMSTATS_STAT_SLOT_COUNT; ++i) {
        const int value = Game::Read<int>(item, Offsets::OFF_ITEMSTATS_STAT_VALUE + i * 4);
        const int type = Game::Read<int>(item, Offsets::OFF_ITEMSTATS_STAT_TYPE + i * 4);
        if (value <= 0 || type < 0 || type >= static_cast<int>(std::size(kItemModTokens)) ||
            kItemModTokens[type][0] == '\0')
            continue;
        std::snprintf(text, sizeof text, GlobalText(kItemModTokens[type]), '+', value);
        if (Contains(text, name))
            return true;
    }

    // One line per school unless all six are equal: then one "all" line.
    const int all = Resistance(item, kSchoolHoly);
    int school = kSchoolFire;
    while (school <= kSchoolArcane && Resistance(item, school) == all)
        ++school;
    if (school <= kSchoolArcane) {
        for (school = kSchoolFire; school <= kSchoolArcane; ++school) {
            const int value = Resistance(item, school);
            if (value == 0)
                continue;
            char token[32];
            std::snprintf(token, sizeof token, "SPELL_SCHOOL%d_CAP", school);
            std::snprintf(text, sizeof text, GlobalText("ITEM_RESIST_SINGLE"),
                          value > 0 ? '+' : '-', std::abs(value), GlobalText(token));
            if (Contains(text, name))
                return true;
        }
    } else if (all != 0) {
        std::snprintf(text, sizeof text, GlobalText("ITEM_RESIST_ALL"), all > 0 ? '+' : '-',
                      std::abs(all));
        if (Contains(text, name))
            return true;
    }

    for (int i = 0; i < Offsets::ITEMSTATS_SPELL_SLOT_COUNT; ++i) {
        const uint8_t *spell = Spell::Lookup::RecordForID(
            Game::Read<int>(item, Offsets::OFF_ITEMSTATS_SPELL_ID + i * 4));
        if (spell == nullptr)
            continue;
        char description[kTextSize];
        Spell::Description::Expand(spell, description, sizeof description);
        const char *prefix = nullptr;
        switch (Game::Read<uint32_t>(item, Offsets::OFF_ITEMSTATS_SPELL_TRIGGER + i * 4)) {
        case kTriggerOnUse: prefix = "ITEM_SPELL_TRIGGER_ONUSE"; break;
        case kTriggerOnEquip: prefix = "ITEM_SPELL_TRIGGER_ONEQUIP"; break;
        case kTriggerOnProc: prefix = "ITEM_SPELL_TRIGGER_ONPROC"; break;
        }
        if (prefix != nullptr)
            std::snprintf(text, sizeof text, "%s %s", GlobalText(prefix), description);
        else
            std::snprintf(text, sizeof text, "%s", description);
        if (Contains(text, name))
            return true;
    }

    return Contains(Game::Read<const char *>(item, Offsets::OFF_ITEMSTATS_DESCRIPTION), name);
}

// The name of the cached item `itemID`, or nullptr.
const char *CachedItemName(int itemID) {
    const uint8_t *item = itemID != 0 ? Item::PeekRecord(static_cast<uint32_t>(itemID)) : nullptr;
    return item != nullptr ? Game::Read<const char *>(item, Offsets::OFF_ITEMSTATS_NAME) : nullptr;
}

// The recipe's texts: its name, reagents, tools, spell focus and description.
bool SpellTextMatches(const uint8_t *spell, std::u16string_view name) {
    using Text::Fold::Contains;
    if (Contains(Spell::Lookup::Name(spell), name))
        return true;
    for (int i = 0; i < Offsets::SPELL_MAX_REAGENTS; ++i) {
        const int reagent = Game::Read<int>(spell, Offsets::OFF_SPELL_REAGENT_ID + i * 4);
        if (reagent != 0 &&
            Game::Read<int>(spell, Offsets::OFF_SPELL_REAGENT_COUNT + i * 4) != 0 &&
            Contains(CachedItemName(reagent), name))
            return true;
    }
    for (int i = 0; i < 2; ++i) {
        if (Contains(CachedItemName(Game::Read<int>(spell, Offsets::OFF_SPELL_RECORD_TOTEM + i * 4)),
                     name))
            return true;
    }
    const uint32_t focus =
        Game::Read<uint32_t>(spell, Offsets::OFF_SPELL_RECORD_REQUIRES_SPELL_FOCUS);
    if (focus != 0 &&
        Contains(DBC::LocalizedField(Offsets::VAR_SPELL_FOCUS_OBJECT_RECORDS,
                                     Offsets::VAR_SPELL_FOCUS_OBJECT_COUNT, focus,
                                     Offsets::OFF_SPELL_FOCUS_OBJECT_RECORD_NAME),
                 name))
        return true;
    char description[kTextSize];
    Spell::Description::Expand(spell, description, sizeof description);
    return Contains(description, name);
}

// 3.3.5's Profession_FilterSpell: a missing spell fails; an uncached created
// item passes the level filter and gives no text.
bool FilterSpell(const uint8_t *spell, const State &s) {
    if (spell == nullptr)
        return false;
    const uint8_t *item =
        Item::PeekRecord(Game::Read<uint32_t>(spell, Offsets::OFF_SPELL_RECORD_EFFECT_ITEM_TYPE));
    if (item != nullptr) {
        const int required = Game::Read<int>(item, Offsets::OFF_ITEMSTATS_REQUIRED_LEVEL);
        if ((s.minLevel != 0 && required < s.minLevel) ||
            (s.maxLevel != 0 && required > s.maxLevel))
            return false;
    }
    if (s.name.empty())
        return true;
    if (item != nullptr && ItemTextMatches(item, s.name))
        return true;
    return SpellTextMatches(spell, s.name);
}

bool Passes(const uint8_t *row) {
    const State &s = Current();
    const int spellID = Game::Read<int>(row, Offsets::OFF_TRADESKILL_ROW_SPELL);
    const uint8_t *spell = Spell::Lookup::RecordForID(spellID);
    if (s.onlyMakeable && Game::Read<int>(row, Offsets::OFF_TRADESKILL_ROW_AVAILABLE) == 0 &&
        spell != nullptr && HasReagent(spell))
        return false;
    if (s.onlySkillUps && Game::Read<int>(row, Offsets::OFF_TRADESKILL_ROW_DIFFICULTY) >
                              Offsets::TRADESKILL_DIFFICULTY_EASY)
        return false;
    if ((!s.name.empty() || s.minLevel != 0 || s.maxLevel != 0) && !FilterSpell(spell, s))
        return false;
    return true;
}

// The slot mask the pass tests `row` against: 0 for a row the filters hide.
uint32_t __fastcall SlotMask(const uint8_t *row) {
    return Passes(row) ? Game::Read<uint32_t>(Offsets::VAR_TRADESKILL_SLOT_FILTER) : 0;
}

// Stand in for `mov ecx,[VAR_TRADESKILL_SLOT_FILTER]`: ECX gets the mask,
// every other register is kept. The row is in EDX at the member count and in
// EAX at the visible flag.
__declspec(naked) void SlotMaskRowInEdx() {
    __asm {
        push eax
        push edx
        mov ecx, edx
        call SlotMask
        mov ecx, eax
        pop edx
        pop eax
        ret
    }
}

__declspec(naked) void SlotMaskRowInEax() {
    __asm {
        push eax
        push edx
        mov ecx, eax
        call SlotMask
        mov ecx, eax
        pop edx
        pop eax
        ret
    }
}

// SetInvTypeFilter(1) and TRADE_SKILL_UPDATE, as each 3.3.5 setter ends.
void Apply() {
    reinterpret_cast<ApplyFilters_t>(Offsets::FUN_TRADE_SKILL_APPLY_FILTERS)(1);
    reinterpret_cast<FireEvent_t>(Offsets::FUN_FIRE_EVENT_NO_ARGS)(
        Offsets::EVENT_TRADE_SKILL_UPDATE);
}

void SetFlag(bool State::*flag, bool on) {
    State &s = Current();
    if (s.*flag == on)
        return;
    s.*flag = on;
    Apply();
}

const Game::Doc::Event kFilterUpdateDoc{
    "TradeSkillUI", "Fires when the trade-skill window's name filter changes.", {}};
const Event::Custom::AutoReserve _filterUpdate{"TRADE_SKILL_FILTER_UPDATE", &kFilterUpdateDoc};

// --- Lua ----------------------------------------------------------------------

// `TradeSkillOnlyShowMakeable(on)` — 3.3.5's 0x005DD3E0.
int __fastcall Script_TradeSkillOnlyShowMakeable(void *L) {
    SetFlag(&State::onlyMakeable, Game::Lua::ToFlag(L, 1, true));
    return 0;
}

// `TradeSkillOnlyShowSkillUps(on)` — 3.3.5's 0x005DD420.
int __fastcall Script_TradeSkillOnlyShowSkillUps(void *L) {
    SetFlag(&State::onlySkillUps, Game::Lua::ToFlag(L, 1, true));
    return 0;
}

// `SetTradeSkillItemLevelFilter(minLevel, maxLevel)` — 3.3.5's 0x005DD090,
// whose lua_tointeger rounds to nearest (FISTP at 0x0084E0A4).
int __fastcall Script_SetTradeSkillItemLevelFilter(void *L) {
    if (!Game::Lua::IsNumber(L, 1) || !Game::Lua::IsNumber(L, 2)) {
        Game::Lua::Error(L, "Usage: SetTradeSkillItemLevelFilter(minLevel, maxLevel)");
        return 0;
    }
    const int minLevel = static_cast<int>(std::lrint(Game::Lua::ToNumber(L, 1)));
    const int maxLevel = static_cast<int>(std::lrint(Game::Lua::ToNumber(L, 2)));
    State &s = Current();
    if (minLevel != s.minLevel || maxLevel != s.maxLevel) {
        s.minLevel = minLevel;
        s.maxLevel = maxLevel;
        Apply();
    }
    return 0;
}

// `SetTradeSkillItemNameFilter(text)` — 3.3.5's 0x005DCF60 behind
// lua_tostring: nil, a non-string or "" clears the filter.
int __fastcall Script_SetTradeSkillItemNameFilter(void *L) {
    const char *text = Game::Lua::ToString(L, 1);
    char16_t folded[Text::Fold::kCap];
    const size_t n = text != nullptr ? Text::Fold::Fold(text, folded) : 0;
    State &s = Current();
    if (std::u16string_view(folded, n) == s.name)
        return 0;
    s.name.assign(folded, n);
    reinterpret_cast<ApplyFilters_t>(Offsets::FUN_TRADE_SKILL_APPLY_FILTERS)(1);
    Event::Custom::Fire(_filterUpdate.Slot(), "");
    return 0;
}

// `GetTradeSkillItemNameFilter()` — 3.3.5's 0x005DA150: the folded text, or
// nil.
int __fastcall Script_GetTradeSkillItemNameFilter(void *L) {
    const State &s = Current();
    if (s.name.empty()) {
        Game::Lua::PushNil(L);
        return 1;
    }
    Game::Lua::PushString(L, Text::Fold::ToUtf8(s.name).c_str());
    return 1;
}

// `GetTradeSkillItemLevelFilter()` — 3.3.5's 0x005DA170.
int __fastcall Script_GetTradeSkillItemLevelFilter(void *L) {
    const State &s = Current();
    Game::Lua::PushNumber(L, s.minLevel);
    Game::Lua::PushNumber(L, s.maxLevel);
    return 2;
}

// --- Documentation ------------------------------------------------------------

const Game::Doc::Field kShowArgs[] = {
    Game::Doc::Opt("show", "bool", "true"),
};
const Game::Doc::Function kTradeSkillOnlyShowMakeable{
    "Shows only the recipes that you have the reagents for in the trade-skill window, or all of "
    "them again.",
    kShowArgs, {}, "TradeSkillGlobals"};
const Game::Doc::Function kTradeSkillOnlyShowSkillUps{
    "Hides the trivial recipes, which give no more skill, in the trade-skill window, or shows "
    "them again.",
    kShowArgs, {}, "TradeSkillGlobals"};

const Game::Doc::Field kLevelArgs[] = {
    Game::Doc::Req("minLevel", "number", "0 for no minimum."),
    Game::Doc::Req("maxLevel", "number", "0 for no maximum."),
};
const Game::Doc::Function kSetTradeSkillItemLevelFilter{
    "Shows only the recipes whose item has a required level in the range.", kLevelArgs, {},
    "TradeSkillGlobals"};

const Game::Doc::Field kNameArgs[] = {
    Game::Doc::Opt("text", "cstring", nullptr, "Nil or an empty string clears the filter."),
};
const Game::Doc::Function kSetTradeSkillItemNameFilter{
    "Shows only the recipes whose name, reagents, tools, description or created item contain "
    "the text.",
    kNameArgs, {}, "TradeSkillGlobals"};

const Game::Doc::Field kNameRets[] = {
    Game::Doc::Opt("text", "string", nullptr, "Lowercase; nil when no filter is set."),
};
const Game::Doc::Function kGetTradeSkillItemNameFilter{
    "Returns the text of the trade-skill window's name filter.", {}, kNameRets,
    "TradeSkillGlobals"};

const Game::Doc::Field kLevelRets[] = {
    Game::Doc::Req("minLevel", "number"),
    Game::Doc::Req("maxLevel", "number"),
};
const Game::Doc::Function kGetTradeSkillItemLevelFilter{
    "Returns the required-level range of the trade-skill window's level filter.", {}, kLevelRets,
    "TradeSkillGlobals"};

void RegisterLuaFunctions() {
    static const uint8_t kMaskLoad[6] = {0x8B, 0x0D, 0x64, 0xDD, 0x84, 0x00};
    static_assert(Offsets::VAR_TRADESKILL_SLOT_FILTER == 0x0084DD64,
                  "kMaskLoad loads VAR_TRADESKILL_SLOT_FILTER");

    // The functions need both sites. A site patched alone changes nothing:
    // without the functions the filters stay off and every row passes.
    if (!Common::ReplaceWithCall(Offsets::SITE_TRADE_SKILL_FILTER_VISIBLE, kMaskLoad,
                                 sizeof kMaskLoad,
                                 reinterpret_cast<const void *>(&SlotMaskRowInEax)) ||
        !Common::ReplaceWithCall(Offsets::SITE_TRADE_SKILL_FILTER_COUNT, kMaskLoad,
                                 sizeof kMaskLoad,
                                 reinterpret_cast<const void *>(&SlotMaskRowInEdx)))
        return;

    Game::Lua::RegisterGlobalFunction("TradeSkillOnlyShowMakeable",
                                      &Script_TradeSkillOnlyShowMakeable,
                                      &kTradeSkillOnlyShowMakeable);
    Game::Lua::RegisterGlobalFunction("TradeSkillOnlyShowSkillUps",
                                      &Script_TradeSkillOnlyShowSkillUps,
                                      &kTradeSkillOnlyShowSkillUps);
    Game::Lua::RegisterGlobalFunction("SetTradeSkillItemLevelFilter",
                                      &Script_SetTradeSkillItemLevelFilter,
                                      &kSetTradeSkillItemLevelFilter);
    Game::Lua::RegisterGlobalFunction("GetTradeSkillItemLevelFilter",
                                      &Script_GetTradeSkillItemLevelFilter,
                                      &kGetTradeSkillItemLevelFilter);
    Game::Lua::RegisterGlobalFunction("SetTradeSkillItemNameFilter",
                                      &Script_SetTradeSkillItemNameFilter,
                                      &kSetTradeSkillItemNameFilter);
    Game::Lua::RegisterGlobalFunction("GetTradeSkillItemNameFilter",
                                      &Script_GetTradeSkillItemNameFilter,
                                      &kGetTradeSkillItemNameFilter);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

// CGTradeSkillInfo::ShutdownGame clears the name filter and forgets the last
// line; the glue boot runs on every return to the character screen.
void ShutdownGame() {
    g_state.name.clear();
    g_state.line = 0;
}

const Game::GlueModuleAutoRegister _shutdownGame{&ShutdownGame};

} // namespace

} // namespace TradeSkill::Filter
