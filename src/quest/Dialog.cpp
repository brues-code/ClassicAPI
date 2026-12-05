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

// `C_QuestLog.GetQuestDialogInfo()` — the quest-frame counterpart of
// `GetQuestDetails(questID)`, returning the data of the open dialog instead
// of the static cache record. The panel-begin helper (0x00500BD0) stores
// the source GUID and quest ID; the publishers fill the text, item and
// money cells before signaling the QUEST_* events.
//
// The close worker clears the GUID before QUEST_FINISHED, but leaves some
// of the other cells intact. Return nil without a live session, and only
// read the fields written for its panel kind (see Offsets.h). A greeting
// has no single quest ID. Ordinary gossip and QUEST_ACCEPT_CONFIRM have
// their own state.

#include "Game.h"
#include "Offsets.h"
#include "guid/Guid.h"

#include <cstdint>

namespace Quest::Dialog {

namespace {

constexpr int kGreeting = 0;
constexpr int kDetail = 1;
constexpr int kProgress = 2;
constexpr int kReward = 3;

// The text setter expands $N / $C / etc. into the buffer for the panel
// kind, as the stock GetGreetingText / GetQuestText / GetProgressText /
// GetRewardText read it.
constexpr uintptr_t kPanelText[] = {
    Offsets::VAR_QUEST_GREETING_TEXT,
    Offsets::VAR_QUEST_DETAIL_TEXT,
    Offsets::VAR_QUEST_PROGRESS_TEXT,
    Offsets::VAR_QUEST_REWARD_TEXT,
};

// Pushes an array of `{id=itemID, count=N}` tables for one of the three
// interleaved item triples. The ID is the same cell GetQuestItemID's
// resolver reads; unlike GetNumQuestItems, this doesn't stop at a zero
// display ID. Leaves exactly one table on top of the stack.
void PushItemArray(void *L, uintptr_t off, int count) {
    Game::Lua::NewTable(L);
    int next = 1;
    for (int i = 0; i < count; ++i) {
        const uintptr_t slot = Offsets::VAR_QUEST_PANEL_ITEMS +
                               i * Offsets::QUEST_PANEL_ITEM_STRIDE + off;
        const uint32_t itemID = Game::Read<uint32_t>(slot);
        if (itemID == 0)
            continue;
        const uint32_t itemCount =
            Game::Read<uint32_t>(slot + Offsets::OFF_QUEST_PANEL_ITEM_COUNT);

        Game::Lua::PushNumber(L, static_cast<double>(next++));
        Game::Lua::NewTable(L);
        Game::Lua::SetFieldNumber(L, "id", static_cast<double>(itemID));
        Game::Lua::SetFieldNumber(L, "count", static_cast<double>(itemCount));
        Game::Lua::SetTable(L, -3);
    }
}

// Script_IsQuestCompletable (0x00501D40) calls the engine predicate
// with no arguments, then maps its integer result to Lua 1 / nil.
using IsQuestCompletable_t = int(__cdecl *)();

const Game::Doc::Field kQuestDialogInfoFields[] = {
    Game::Doc::Opt("questID", "number", nullptr, "Nil on the greeting panel."),
    Game::Doc::Req("questGiverGUID", "WOWGUID",
                   "The source GUID; may be a creature, game object, item or player."),
    Game::Doc::Req("panelType", "number",
                   "0 greeting, 1 details, 2 progress, 3 reward."),
    Game::Doc::Opt("title", "string", nullptr, "Nil on the greeting panel."),
    Game::Doc::Req("text", "string",
                   "The panel's text, with tokens such as $N replaced."),
    Game::Doc::Opt("objectives", "string", nullptr, "Only on the details panel."),
    Game::Doc::Opt("rewardMoney", "number", nullptr,
                   "In copper; 0 for none, only on the details and reward panels."),
    Game::Doc::Opt("requiredMoney", "number", nullptr,
                   "The copper that the quest takes; 0 for none, nil on the greeting panel."),
    Game::Doc::Opt("rewardSpellID", "number", nullptr,
                   "The reward spell, 0 for none; only on the details and reward panels."),
    Game::Doc::Opt("rewardItems", "table", nullptr,
                   "Array of QuestDetailsItem; only on the details and reward panels."),
    Game::Doc::Opt("choiceItems", "table", nullptr,
                   "Array of QuestDetailsItem; only on the details and reward panels."),
    Game::Doc::Opt("requiredItems", "table", nullptr,
                   "Array of QuestDetailsItem; only on the progress panel."),
    Game::Doc::Opt("isCompletable", "bool", nullptr,
                   "The result of IsQuestCompletable, as a bool; only on the progress panel."),
};
const Game::Doc::Structure kQuestDialogInfo{
    "QuestDialogInfo", "QuestLog", kQuestDialogInfoFields, "The data of the open quest dialog."};

const Game::Doc::Field kGetQuestDialogInfoRets[] = {
    Game::Doc::Opt("info", "QuestDialogInfo", nullptr, "Nil when no quest dialog is open."),
};
const Game::Doc::Function kGetQuestDialogInfo{
    "Returns the data of the open quest dialog.", {}, kGetQuestDialogInfoRets, nullptr, true};

int __fastcall Script_GetQuestDialogInfo(void *L) {
    const uint64_t guid = Game::Read<uint64_t>(Offsets::VAR_QUESTGIVER_GUID);
    if (guid == 0)
        return 0;

    const int panel = Game::Read<int32_t>(Offsets::VAR_QUEST_PANEL_TYPE);
    if (panel < kGreeting || panel > kReward)
        return 0;

    const uint32_t questID = panel == kGreeting ? 0 :
        Game::Read<uint32_t>(Offsets::VAR_QUEST_PANEL_QUEST_ID);
    if (panel != kGreeting && questID == 0)
        return 0;

    Game::Lua::NewTable(L);

    char guidBuf[Guid::STRING_SIZE];
    Game::Lua::SetFieldString(L, "questGiverGUID",
                              Guid::FormatAsString(guid, guidBuf, sizeof guidBuf));
    Game::Lua::SetFieldNumber(L, "panelType", static_cast<double>(panel));
    Game::Lua::SetFieldString(L, "text",
                              reinterpret_cast<const char *>(kPanelText[panel]));

    if (panel == kGreeting)
        return 1;

    Game::Lua::SetFieldNumber(L, "questID", static_cast<double>(questID));
    Game::Lua::SetFieldString(L, "title",
                              reinterpret_cast<const char *>(Offsets::VAR_QUEST_TITLE_TEXT));
    Game::Lua::SetFieldNumber(
        L, "requiredMoney",
        static_cast<double>(Game::Read<int32_t>(Offsets::VAR_QUEST_REQUIRED_MONEY)));

    if (panel == kDetail)
        Game::Lua::SetFieldString(
            L, "objectives",
            reinterpret_cast<const char *>(Offsets::VAR_QUEST_OBJECTIVE_TEXT));

    // Only return the fields for this panel: e.g. the reward spell is
    // not cleared by the progress publisher or the session close.
    if (panel == kDetail || panel == kReward) {
        Game::Lua::SetFieldNumber(
            L, "rewardMoney",
            static_cast<double>(Game::Read<int32_t>(Offsets::VAR_QUEST_REWARD_MONEY)));
        Game::Lua::SetFieldNumber(
            L, "rewardSpellID",
            static_cast<double>(Game::Read<uint32_t>(Offsets::VAR_QUEST_REWARD_SPELL_ID)));

        Game::Lua::PushString(L, "rewardItems");
        PushItemArray(L, Offsets::OFF_QUEST_PANEL_REWARD_ITEM,
                      Offsets::QUEST_PANEL_REWARDS_MAX);
        Game::Lua::SetTable(L, -3);

        Game::Lua::PushString(L, "choiceItems");
        PushItemArray(L, Offsets::OFF_QUEST_PANEL_CHOICE_ITEM,
                      Offsets::QUEST_PANEL_ITEMS_MAX);
        Game::Lua::SetTable(L, -3);
    } else if (panel == kProgress) {
        Game::Lua::PushString(L, "requiredItems");
        PushItemArray(L, Offsets::OFF_QUEST_PANEL_REQUIRED_ITEM,
                      Offsets::QUEST_PANEL_ITEMS_MAX);
        Game::Lua::SetTable(L, -3);

        // The engine's predicate checks the request flag and the player's
        // required-item counts, not just the flag at 0x00BE0820.
        const bool isCompletable = reinterpret_cast<IsQuestCompletable_t>(
            Offsets::FUN_IS_QUEST_COMPLETABLE)() != 0;
        Game::Lua::SetFieldBool(L, "isCompletable", isCompletable);
    }

    return 1;
}

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_QuestLog", "GetQuestDialogInfo",
                                     &Script_GetQuestDialogInfo, &kGetQuestDialogInfo);
}

} // namespace

static const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace Quest::Dialog
