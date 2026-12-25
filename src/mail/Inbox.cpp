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

// The inbox functions 1.12 does not have.
//
//   AutoLootMailItem(index)       3.3.5 0x00571450, CGMailInfo::AutoLoot 0x00570410
//   HasInboxItem(messageIndex[, attachIndex])
//   C_Mail.HasInboxMoney(inboxIndex)
//   C_Mail.IsCommandPending()
//   C_Mail.CanCheckInbox()        the 1.60.1 client's, 0x1412F0DE0
//
// 3.3.5's AutoLootMailItem sends the take-money request and the first
// take-item request together. Here the item waits for the money's result: 1.12
// has one pending flag for both, and its result handlers delete a mail once it
// is empty by which of the two came last (MailMoneyTaken 0x004AD6B0 deletes
// fewer mails than MailItemTaken 0x004AD7B0), so a letter without text would
// stay or go by the order the server answers in. The engine's functions do the
// taking, with their checks and errors; a mail with money has no cash on
// delivery, which is all TakeInboxItem checks beyond the item.
//
// CanCheckInbox mirrors CheckInbox (0x004AEAB0): it answers while no request
// is out, a mailbox is open, and a minute has passed since the last list. The
// seconds are whole and counted up, and 0 for the other two reasons.

#include "Inbox.h"

#include "Game.h"
#include "Offsets.h"
#include "lua/Arg.h"
#include "net/PacketWriter.h"
#include "time/Clock.h"

#include <cstdint>

namespace Mail::Inbox {

namespace {

constexpr uint32_t kActionTakeMoney = 1;

// The mail whose item follows its money, 0 for none.
uint32_t g_looting = 0;

uint64_t Mailbox() { return Game::Read<uint64_t>(Offsets::VAR_MAILBOX_GUID); }
uint32_t &Pending() { return Game::Ref<uint32_t>(Offsets::VAR_MAIL_REQUEST_PENDING); }

uint32_t Money(const uint8_t *entry) { return Game::Read<uint32_t>(entry, Offsets::OFF_INBOX_ENTRY_MONEY); }
uint32_t ItemID(const uint8_t *entry) { return Game::Read<uint32_t>(entry, Offsets::OFF_INBOX_ENTRY_ITEM_ID); }

int __fastcall Script_AutoLootMailItem(void *L) {
    if (!Game::Lua::IsNumber(L, 1)) {
        Game::Lua::Error(L, "Usage: AutoLootMailItem(index)");
        return 0;
    }
    if (Pending() != 0 || Mailbox() == 0)
        return 0;
    const uint8_t *entry = Entry(static_cast<int>(Game::Lua::ToNumber(L, 1)) - 1);
    if (entry == nullptr)
        return 0;
    if (Money(entry) == 0)
        return Game::Lua::CallScript(Offsets::FUN_SCRIPT_TAKE_INBOX_ITEM, L);
    Game::Lua::CallScript(Offsets::FUN_SCRIPT_TAKE_INBOX_MONEY, L);
    g_looting = ItemID(entry) != 0 ? Game::Read<uint32_t>(entry, Offsets::OFF_INBOX_ENTRY_ID) : 0;
    return 0;
}

int __fastcall Script_HasInboxItem(void *L) {
    if (!Game::Lua::IsNumber(L, 1)) {
        Game::Lua::Error(L, "Usage: HasInboxItem(messageIndex, attachIndex)");
        return 0;
    }
    const uint8_t *entry = Entry(static_cast<int>(Game::Lua::ToNumber(L, 1)) - 1);
    // A mail has one attachment.
    const bool first = !Game::Lua::IsNumber(L, 2) || static_cast<int>(Game::Lua::ToNumber(L, 2)) == 1;
    Game::Lua::PushBool(L, first && entry != nullptr && ItemID(entry) != 0);
    return 1;
}

int __fastcall Script_HasInboxMoney(void *L) {
    uint32_t index = 0;
    Game::Lua::Arg::Index(L, 1, "Usage: local inboxItemHasMoneyAttached = C_Mail.HasInboxMoney(inboxIndex)", index);
    const uint8_t *entry = Entry(static_cast<int>(index));
    Game::Lua::PushBool(L, entry != nullptr && Money(entry) != 0);
    return 1;
}

int __fastcall Script_IsCommandPending(void *L) {
    Game::Lua::PushBool(L, Pending() != 0);
    return 1;
}

int __fastcall Script_CanCheckInbox(void *L) {
    const uint32_t deadline = Game::Read<uint32_t>(Offsets::VAR_MAIL_LIST_DEADLINE);
    const uint32_t wait = deadline != 0 ? Time::Clock::Remaining(deadline) : 0;
    Game::Lua::PushBool(L, wait == 0 && Pending() == 0 && Mailbox() != 0);
    Game::Lua::PushNumber(L, wait != 0 ? static_cast<double>(wait / 1000 + 1) : 0.0);
    return 2;
}

const Game::Doc::Field kIndexArg[] = {
    Game::Doc::Req("index", "luaIndex"),
};
const Game::Doc::Function kAutoLootMailItem{"Takes the money and the item from an inbox message.", kIndexArg, {},
                                            "MailGlobals"};

const Game::Doc::Field kHasItemArgs[] = {
    Game::Doc::Req("messageIndex", "luaIndex"),
    Game::Doc::Opt("attachIndex", "luaIndex", "1", "Only 1 can hold an item; a message has one attachment."),
};
const Game::Doc::Field kHasItemRets[] = {
    Game::Doc::Req("hasItem", "bool"),
};
const Game::Doc::Function kHasInboxItem{"Returns whether an inbox message holds an item.", kHasItemArgs,
                                        kHasItemRets, "MailGlobals"};

const Game::Doc::Field kInboxIndexArg[] = {
    Game::Doc::Req("inboxIndex", "luaIndex"),
};
const Game::Doc::Field kHasMoneyRets[] = {
    Game::Doc::Req("inboxItemHasMoneyAttached", "bool"),
};
const Game::Doc::Function kHasInboxMoney{"Returns whether an inbox message holds money.", kInboxIndexArg,
                                         kHasMoneyRets};

const Game::Doc::Field kPendingRets[] = {
    Game::Doc::Req("isCommandPending", "bool"),
};
const Game::Doc::Function kIsCommandPending{
    "Returns whether a mail request waits for its reply; other mail requests do nothing until then.", {},
    kPendingRets};

const Game::Doc::Field kCanCheckRets[] = {
    Game::Doc::Req("canCheckInbox", "bool"),
    Game::Doc::Req("secondsUntilAllowed", "number",
                   "0 when only an open mailbox or the reply to a mail request is missing."),
};
const Game::Doc::Function kCanCheckInbox{"Returns whether CheckInbox asks the server for the inbox now.", {},
                                         kCanCheckRets};

void RegisterLuaFunctions() {
    g_looting = 0;
    Game::Lua::RegisterGlobalFunction("AutoLootMailItem", &Script_AutoLootMailItem, &kAutoLootMailItem);
    Game::Lua::RegisterGlobalFunction("HasInboxItem", &Script_HasInboxItem, &kHasInboxItem);
    Game::Lua::RegisterTableFunction("C_Mail", "HasInboxMoney", &Script_HasInboxMoney, &kHasInboxMoney);
    Game::Lua::RegisterTableFunction("C_Mail", "IsCommandPending", &Script_IsCommandPending, &kIsCommandPending);
    Game::Lua::RegisterTableFunction("C_Mail", "CanCheckInbox", &Script_CanCheckInbox, &kCanCheckInbox);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

const uint8_t *Entry(int index) {
    if (index < 0 || index >= Game::Read<int>(Offsets::VAR_INBOX_COUNT))
        return nullptr;
    // The address holds a pointer to the array of entry pointers.
    const auto *const *entries = Game::Read<const uint8_t *const *>(Offsets::VAR_INBOX_ENTRIES);
    return entries != nullptr ? entries[index] : nullptr;
}

void OnResult(uint32_t mailID, uint32_t action, uint32_t error) {
    if (g_looting == 0 || mailID != g_looting)
        return;
    g_looting = 0;
    if (action != kActionTakeMoney || error != 0 || Mailbox() == 0)
        return;
    for (int index = 0; const uint8_t *entry = Entry(index); ++index) {
        if (Game::Read<uint32_t>(entry, Offsets::OFF_INBOX_ENTRY_ID) != mailID)
            continue;
        if (ItemID(entry) == 0)
            return;
        Net::OutPacket packet(Offsets::CMSG_MAIL_TAKE_ITEM);
        packet.PutGuid(Mailbox());
        packet.PutU32(mailID);
        packet.Send();
        Pending() = 1;
        return;
    }
}

} // namespace Mail::Inbox
