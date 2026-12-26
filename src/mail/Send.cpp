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

// `SendMail(target, subject, body)` with more than one attached item.
//
// CMSG_SEND_MAIL names one item, and so does the server's side of it, so a
// mail for each item goes out. The order of things is 3.3.5's own for a
// request that takes several packets (AutoLootMailItem, `m_autoLooting` in
// Packet_SMSG_SEND_MAIL_RESULT 0x005717B0): the next one is sent when the last
// one's result arrives, and the request-pending flag stays set in between, so
// no other mail request gets in. With one item or none, SendMail is the
// engine's.
//
// A result of success is not enough to go on. When the sender is over its
// limit of different recipients, the server answers success and keeps the
// mail (tortoise-wow HandleSendMailCallback, `!data.CanMail`), and it answers
// before it takes the item in any case. So the queue waits until the player
// no longer holds the item. If the item is still there a frame after the
// result, it asks for the next mail time, a request without side effects: the
// server handles it after the mail, so an item that is there when the reply
// comes was not sent. That needs no time limit.
//
// At most one mail is unanswered, which also keeps clear of the server's
// flood check (more than two CMSG_SEND_MAIL in one session update are dropped
// without a reply).
//
// Every mail has the subject and body the player wrote. A subject that is the
// first item's title is not one the player wrote: the mail window puts it there
// (stock SendMailFrame_Update, "Linen Cloth (20)"), so each mail then has the
// title of its own item. The window needs no change for that, and an empty
// subject stays refused, as in the engine.
//
// The last mail has the money, so a mail that fails before it leaves the money
// on the draft and another SendMail cannot send it twice. Cash on delivery is
// refused unless SetSendMailCOD asked for it on each mail: with it on one mail
// the items of the others would be free to take. The postage of all mails and
// the money must be there before the first one goes, so the server does not
// refuse one halfway.
//
// A mail that fails ends the queue through the engine's handler (its error
// text, MAIL_FAILED). The items that were not sent and the money stay on the
// draft, so another SendMail sends the rest only.

#include "Send.h"

#include "Game.h"
#include "Offsets.h"
#include "event/Custom.h"
#include "item/CGItem.h"
#include "item/Link.h"
#include "item/Location.h"
#include "mail/Attachments.h"
#include "mail/Result.h"
#include "net/PacketDispatch.h"
#include "net/PacketWriter.h"
#include "object/Resolve.h"
#include "tick/WorldTick.h"
#include "unit/Identity.h"

#include <cstdint>
#include <string>

namespace Mail::Send {

namespace {

using FireEvent_t = void(__fastcall *)(int eventID);
using DisplayError_t = void(__cdecl *)(int id, ...);
using ResetCompose_t = void(__fastcall *)(int signal);
using InventoryResultToError_t = int(__fastcall *)(int result);

// The server drops a mail with a longer subject and sends no result
// (tortoise-wow HandleSendMail). Bytes, so about 32 Cyrillic letters.
constexpr size_t kMaxSubjectBytes = 64;

enum class Stage {
    Idle,
    Result, // a mail is out, its result is not here
    Item,   // accepted; the item should leave the bags
    Reply,  // the item did not leave; the next-mail-time reply decides
};

struct Queue {
    Stage stage = Stage::Idle;
    std::string target;
    std::string subject;
    bool titled = false; // each mail has its item's title for a subject
    std::string body;
    uint32_t stationery = 0;
    uint32_t package = 0;
    uint32_t money = 0; // for the last mail
    uint32_t cod = 0;   // for each mail
    int slot = 0;       // of the mail that is out
    bool replied = false;
};

Queue g_queue;

uint32_t &Pending() { return Game::Ref<uint32_t>(Offsets::VAR_MAIL_REQUEST_PENDING); }
uint32_t &InFlight() { return Game::Ref<uint32_t>(Offsets::VAR_SEND_MAIL_IN_FLIGHT); }

void Signal(int eventID) {
    reinterpret_cast<FireEvent_t>(Offsets::FUN_FIRE_EVENT_NO_ARGS)(eventID);
}

void ShowError(int id) { reinterpret_cast<DisplayError_t>(Offsets::FUN_GAMEUI_DISPLAY_ERROR)(id); }

uint32_t Coinage() {
    const uint8_t *player = Unit::Identity::PlayerObject();
    const auto *info = player != nullptr ? Game::Read<const uint8_t *>(player, Offsets::OFF_CGPLAYER_INFO) : nullptr;
    return info != nullptr ? Game::Read<uint32_t>(info, Offsets::OFF_CGPLAYER_INFO_COINAGE) : 0;
}

// SendMail's test of its item (0x004AE91D): a live object the player owns.
bool OwnedByPlayer(uint64_t guid) {
    const auto *item = static_cast<const uint8_t *>(Object::ByGuid(Offsets::TYPEMASK_ITEM, guid));
    const uint8_t *fields = Item::ObjectFields(item);
    return fields != nullptr &&
           Game::Read<uint64_t>(fields, Offsets::OFF_DESCRIPTOR_OWNER) == Unit::Identity::PlayerGuid();
}

// The title the mail window gives a mail for its item: the name that
// GetSendMailItem returns, with the count of a stack. A name too long for
// `maxBytes` is cut at a whole character, the count is not. Empty when the
// client does not know the item.
std::string ItemTitle(uint64_t guid, size_t maxBytes = std::string::npos) {
    const auto *item = static_cast<const uint8_t *>(Object::ByGuid(Offsets::TYPEMASK_ITEM, guid));
    char name[256];
    if (!Item::Link::NameFromCGItem(item, name, sizeof(name)))
        return {};
    std::string title = name;
    const uint32_t stack = Item::StackCount(item);
    const std::string count = stack > 1 ? " (" + std::to_string(stack) + ")" : std::string();
    if (title.size() + count.size() > maxBytes) {
        size_t end = maxBytes - count.size();
        while (end > 0 && (title[end] & 0xC0) == 0x80)
            --end;
        title.resize(end);
    }
    return title + count;
}

// The mail for the first attached item, field for field as SendMail
// (0x004AEA01..0x004AEA7B) writes it.
void SendNext() {
    g_queue.slot = Attachments::First();
    g_queue.stage = Stage::Result;
    const uint64_t guid = Attachments::Guid(g_queue.slot);
    std::string subject = g_queue.titled ? ItemTitle(guid, kMaxSubjectBytes) : g_queue.subject;
    if (subject.empty())
        subject = g_queue.subject;
    Net::OutPacket packet(Offsets::CMSG_SEND_MAIL);
    packet.PutGuid(Game::Read<uint64_t>(Offsets::VAR_MAILBOX_GUID));
    packet.PutString(g_queue.target.c_str());
    packet.PutString(subject.c_str());
    packet.PutString(g_queue.body.c_str());
    packet.PutU32(g_queue.stationery);
    packet.PutU32(g_queue.package);
    packet.PutGuid(guid);
    packet.PutU32(Attachments::Count() == 1 ? g_queue.money : 0);
    packet.PutU32(g_queue.cod);
    packet.PutGuid(0);
    packet.PutU8(0);
    packet.Send();
    InFlight() = 1;
    Pending() = 1;
}

// The mail that is out was sent.
void Advance() {
    Attachments::Forget(g_queue.slot);
    if (Attachments::First() == 0) {
        // The engine's handler for a sent mail (0x004AD0B8..0x004AD16A).
        g_queue.stage = Stage::Idle;
        ShowError(Offsets::GAME_ERROR_MAIL_SENT);
        reinterpret_cast<ResetCompose_t>(Offsets::FUN_MAIL_RESET_COMPOSE)(1);
        InFlight() = 0;
        Pending() = 0;
        Signal(Offsets::EVENT_MAIL_FAILED);
        Result::SignalSuccess();
        return;
    }

    SendNext();
    // Last: a handler may close the mailbox.
    Signal(Offsets::EVENT_MAIL_SEND_INFO_UPDATE);
}

// The server said yes and kept the mail. It gives no reason, so the text is
// the handler's for an error it does not know.
void Refused() {
    g_queue.stage = Stage::Idle;
    ShowError(Offsets::GAME_ERROR_MAIL_DATABASE);
    InFlight() = 0;
    Pending() = 0;
    Signal(Offsets::EVENT_MAIL_FAILED);
}

void OnTick() {
    if (g_queue.stage != Stage::Item && g_queue.stage != Stage::Reply)
        return;
    Item::Location::ByGUIDResult found;
    if (!Item::Location::FindByGUID(Attachments::Guid(g_queue.slot), false, &found)) {
        Advance();
        return;
    }
    if (g_queue.stage == Stage::Item) {
        g_queue.stage = Stage::Reply;
        g_queue.replied = false;
        Net::OutPacket(Offsets::MSG_QUERY_NEXT_MAIL_TIME).Send();
    } else if (g_queue.replied) {
        Refused();
    }
}

void OnPacket(uint32_t opcode, Net::CDataStore * /*packet*/) {
    if (opcode == Offsets::MSG_QUERY_NEXT_MAIL_TIME)
        g_queue.replied = true;
}

const Tick::WorldTick::AutoSubscribe _tick{&OnTick};
const Net::PacketDispatch::AutoSubscribe _packets{&OnPacket};

// Ends a SendMail that sends nothing. The mail window disables its Send button
// on the click and enables it on MAIL_FAILED.
int Refuse() {
    Signal(Offsets::EVENT_MAIL_FAILED);
    return 0;
}

int __fastcall Script_SendMail(void *L) {
    if (Busy())
        return 0;
    const int count = Attachments::Count();
    if (count <= 1) {
        if (count == 1)
            Attachments::Focus(Attachments::First());
        return Game::Lua::CallScript(Offsets::FUN_SCRIPT_SEND_MAIL, L);
    }

    // The engine's guards, in its order.
    if (!Game::Lua::IsString(L, 1)) {
        Game::Lua::Error(L, "Usage: SendMail(target, subject, body)");
        return 0;
    }
    if (Pending() != 0 || Game::Read<uint64_t>(Offsets::VAR_MAILBOX_GUID) == 0 || InFlight() != 0)
        return 0;
    const char *target = Game::Lua::ToString(L, 1);
    const char *subject = Game::Lua::IsString(L, 2) ? Game::Lua::ToString(L, 2) : "";
    const char *body = Game::Lua::IsString(L, 3) ? Game::Lua::ToString(L, 3) : "";
    const uint32_t stationery = Game::Read<uint32_t>(Offsets::VAR_SEND_MAIL_STATIONERY);
    if (*target == '\0' || *subject == '\0' || stationery == 0)
        return 0;
    for (int slot = 1; slot <= Attachments::kSlots; ++slot) {
        const uint64_t guid = Attachments::Guid(slot);
        if (guid == 0 || OwnedByPlayer(guid))
            continue;
        ShowError(reinterpret_cast<InventoryResultToError_t>(Offsets::FUN_INVENTORY_RESULT_TO_ERROR)(
            Offsets::INVENTORY_RESULT_ITEM_NOT_FOUND));
        Attachments::Forget(slot);
        Signal(Offsets::EVENT_MAIL_SEND_INFO_UPDATE);
        return 0;
    }

    const uint32_t money = Game::Read<uint32_t>(Offsets::VAR_SEND_MAIL_MONEY);
    const uint32_t cod = Game::Read<uint32_t>(Offsets::VAR_SEND_MAIL_COD);
    if (cod != 0 && !Attachments::CodPerItem()) {
        Event::Custom::Fire(Offsets::EVENT_UI_ERROR_MESSAGE, "%s",
                            Game::Lua::GlobalTextOr("ERR_MAIL_TOO_MANY_ATTACHMENTS",
                                                    "A mail included too many attachments."));
        return Refuse();
    }
    // The engine's too (0x004AE99E): a mail asks for money or brings it.
    if (cod != 0 && money != 0)
        return 0;
    const uint64_t cost = static_cast<uint64_t>(money) + static_cast<uint64_t>(Offsets::MAIL_POSTAGE) * count;
    if (cost > Coinage()) {
        ShowError(Offsets::GAME_ERROR_NOT_ENOUGH_MONEY);
        return Refuse();
    }

    g_queue.target = target;
    g_queue.subject = subject;
    g_queue.titled = g_queue.subject == ItemTitle(Attachments::Guid(Attachments::First()));
    g_queue.body = body;
    g_queue.stationery = stationery;
    g_queue.package = Game::Read<uint32_t>(Offsets::VAR_SEND_MAIL_PACKAGE);
    g_queue.money = money;
    g_queue.cod = cod;
    SendNext();
    return 0;
}

const Game::Doc::Field kArgs[] = {
    Game::Doc::Req("target", "string"),
    Game::Doc::Req("subject", "string",
                   "The title of the first item, as in \"Linen Cloth (20)\", gives each mail its own item's title."),
    Game::Doc::Opt("body", "string", "\"\""),
};
const Game::Doc::Function kSendMail{
    "Sends the mail that the player writes; each attached item goes in a mail of its own.", kArgs, {},
    "MailGlobals"};

void RegisterLuaFunctions() { Game::Lua::RegisterGlobalFunction("SendMail", &Script_SendMail, &kSendMail); }

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

bool Busy() { return g_queue.stage != Stage::Idle; }

bool OnResult(uint32_t error) {
    if (g_queue.stage != Stage::Result)
        return false;
    if (error != 0) {
        g_queue.stage = Stage::Idle;
        return false;
    }
    g_queue.stage = Stage::Item;
    return true;
}

void Cancel() {
    // The engine's handler clears the flag for a result still to come; one
    // the queue took already does not come again.
    if (g_queue.stage == Stage::Item || g_queue.stage == Stage::Reply)
        Pending() = 0;
    g_queue.stage = Stage::Idle;
}

} // namespace Mail::Send
