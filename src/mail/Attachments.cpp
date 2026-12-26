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

// Up to 12 items on the mail the player writes, as 3.3.5 has them. See
// Attachments.h for how the slots share the engine's one, and Send.cpp for how
// they are sent.
//
// The functions 1.12 has take 3.3.5's slot number:
//
//   ClickSendMailItemButton([index[, clear]])   3.3.5 0x00570550
//   GetSendMailItem([index])                    3.3.5 0x00570750
//   GetSendMailItemLink([index])                3.3.5 0x0056E3A0
//   GameTooltip:SetSendMailItem([index])
//   GetSendMailPrice()                          3.3.5 0x00571B00
//   SetSendMailCOD(amount[, perItem])           3.3.5 0x0056D610
//
// perItem is ours: 3.3.5 sends all items in one mail with one price. Here each
// item is a mail of its own, so a price for the whole mail cannot be sent, and
// the caller must say that it means a price for each.
//
// WITHOUT an index they mean slot 1, 1.12's only one. 3.3.5's
// ClickSendMailItemButton() takes the first free slot instead, but 1.12's
// interface and its mail addons use that call to swap or pick up THE
// attachment: a second item would go out unseen, and the item an addon takes
// back off would stay on.
//
// UseContainerItem attaches the item while SetSendMailShowing(true) is in
// force and a mailbox is open: the branch 3.3.5's (0x005D8650) has after the
// ones for the banker and the merchant. Nothing in 1.12's interface calls
// SetSendMailShowing, so a right click uses an item as before until an addon
// does.

#include "Attachments.h"

#include "Game.h"
#include "Offsets.h"
#include "cursor/Info.h"
#include "event/Custom.h"
#include "item/CGItem.h"
#include "item/Cursor.h"
#include "item/ID.h"
#include "item/Link.h"
#include "item/Location.h"
#include "mail/Send.h"
#include "object/Resolve.h"

#include <cstdint>
#include <utility>

namespace Mail::Attachments {

namespace {

struct Slot {
    uint64_t guid;
    uint64_t container;
    uint8_t slot;
};

// The slots that are not focused; the focused one's entry is not read.
Slot g_slots[kSlots];
int g_focus = 1;
bool g_sendMailShowing = false;
bool g_codPerItem = false;

using FireEvent_t = void(__fastcall *)(int eventID);
using ClearCursor_t = void(__fastcall *)(int returnItem, int fireMoneyEvent);
using UnlockItemOfEntry_t = int(__fastcall *)(const uint8_t *item, const int *entry);
using ResetCompose_t = void(__fastcall *)(int signal);

UnlockItemOfEntry_t g_unlockItemOfEntry = nullptr;
ResetCompose_t g_resetCompose = nullptr;

Slot ReadCells() {
    return {Game::Read<uint64_t>(Offsets::VAR_SEND_MAIL_ITEM_GUID),
            Game::Read<uint64_t>(Offsets::VAR_SEND_MAIL_ITEM_CONTAINER),
            Game::Read<uint8_t>(Offsets::VAR_SEND_MAIL_ITEM_SLOT)};
}

void WriteCells(const Slot &s) {
    Game::Ref<uint64_t>(Offsets::VAR_SEND_MAIL_ITEM_GUID) = s.guid;
    Game::Ref<uint64_t>(Offsets::VAR_SEND_MAIL_ITEM_CONTAINER) = s.container;
    Game::Ref<uint8_t>(Offsets::VAR_SEND_MAIL_ITEM_SLOT) = s.slot;
}

bool Valid(int slot) { return slot >= 1 && slot <= kSlots; }

int FirstFree() {
    for (int slot = 1; slot <= kSlots; ++slot)
        if (Guid(slot) == 0)
            return slot;
    return 0;
}

// The slot argument: 1 without one, 0 for a number that is no slot.
int SlotArg(void *L, int arg) {
    if (!Game::Lua::IsNumber(L, arg))
        return 1;
    const double index = Game::Lua::ToNumber(L, arg);
    return index >= 1 && index < kSlots + 1 ? static_cast<int>(index) : 0;
}

void SignalInfoUpdate() {
    reinterpret_cast<FireEvent_t>(Offsets::FUN_FIRE_EVENT_NO_ARGS)(Offsets::EVENT_MAIL_SEND_INFO_UPDATE);
}

void ShowNoFreeSlot() {
    Event::Custom::Fire(Offsets::EVENT_UI_ERROR_MESSAGE, "%s",
                        Game::Lua::GlobalTextOr("ERR_MAIL_INVALID_ATTACHMENT_SLOT",
                                                "You cannot attach more than 12 items to mail."));
}

// Swaps the cursor's item with the one in `slot`, all of it the engine's.
void Click(void *L, int slot) {
    Focus(slot);
    Game::Lua::CallScript(Offsets::FUN_SCRIPT_CLICK_SEND_MAIL_ITEM_BUTTON, L);
    // An attached item is locked, so the cursor cannot take it from the bags
    // again; after an unlock (C_Item.UnlockItem) it can. It leaves its old
    // slot then, as in 3.3.5's SetSendItem.
    const uint64_t guid = Guid(slot);
    bool moved = false;
    for (int other = 1; guid != 0 && other <= kSlots; ++other) {
        if (other != slot && Guid(other) == guid) {
            Forget(other);
            moved = true;
        }
    }
    if (moved)
        SignalInfoUpdate();
}

int __fastcall Script_ClickSendMailItemButton(void *L) {
    if (Send::Busy())
        return 0;
    const int slot = SlotArg(L, 1);
    if (Game::Lua::ToBoolean(L, 2)) {
        const uint64_t guid = Valid(slot) ? Guid(slot) : 0;
        if (guid == 0)
            return 0;
        Forget(slot);
        Item::SetLocked(guid, false);
        SignalInfoUpdate();
        return 0;
    }
    if (!Valid(slot)) {
        if (Cursor::Info::HasItem())
            ShowNoFreeSlot();
        return 0;
    }
    Click(L, slot);
    return 0;
}

int __fastcall Script_GetSendMailItem(void *L) {
    const int slot = SlotArg(L, 1);
    if (!Valid(slot)) {
        Game::Lua::PushNil(L);
        Game::Lua::PushNil(L);
        Game::Lua::PushNumber(L, 0.0);
        Game::Lua::PushNumber(L, 0.0);
        return 4;
    }
    Focus(slot);
    return Game::Lua::CallScript(Offsets::FUN_SCRIPT_GET_SEND_MAIL_ITEM, L);
}

int __fastcall Script_HasSendMailItem(void *L) {
    if (!Game::Lua::IsNumber(L, 1)) {
        Game::Lua::Error(L, "Usage: HasSendMailItem(sendMailIndex)");
        return 0;
    }
    const int slot = SlotArg(L, 1);
    Game::Lua::PushBool(L, Valid(slot) && Guid(slot) != 0);
    return 1;
}

int __fastcall Script_GetSendMailItemLink(void *L) {
    const int slot = SlotArg(L, 1);
    const uint64_t guid = Valid(slot) ? Guid(slot) : 0;
    if (guid == 0)
        return 0;
    // The item stays a live CGItem in the bags until the mail is sent, so the
    // link keeps its enchant and random suffix.
    const auto *item = static_cast<const uint8_t *>(Object::ByGuid(Offsets::TYPEMASK_ITEM, guid));
    if (item == nullptr)
        return 0;
    const char *link = Item::Link::FromCGItem(item);
    if (link == nullptr || *link == '\0')
        return 0;
    Game::Lua::PushString(L, link);
    Game::Lua::PushNumber(L, static_cast<double>(Item::ID::FromCGItem(item)));
    return 2;
}

int __fastcall Script_GetSendMailPrice(void *L) {
    const int results = Game::Lua::CallScript(Offsets::FUN_SCRIPT_GET_SEND_MAIL_PRICE, L);
    const int count = Count();
    if (count <= 1)
        return results;
    // The engine counts the postage of one mail; each item is one.
    const double price = Game::Lua::ToNumber(L, -1);
    Game::Lua::PushNumber(L, price + static_cast<double>(Offsets::MAIL_POSTAGE) * (count - 1));
    return 1;
}

// The engine stores the amount only while its cells hold an item, and only a
// number. perItem never outlives the amount it came with.
int __fastcall Script_SetSendMailCOD(void *L) {
    const int slot = First();
    if (slot != 0)
        Focus(slot);
    g_codPerItem = slot != 0 && Game::Lua::IsNumber(L, 1) && Game::Lua::ToBoolean(L, 2);
    return Game::Lua::CallScript(Offsets::FUN_SCRIPT_SET_SEND_MAIL_COD, L);
}

int __fastcall Script_SetSendMailShowing(void *L) {
    if (Game::Lua::Type(L, 1) != Game::Lua::TYPE_BOOLEAN) {
        Game::Lua::Error(L, "Usage: SetSendMailShowing(bool)");
        return 0;
    }
    g_sendMailShowing = Game::Lua::ToBoolean(L, 1) != 0;
    return 0;
}

int __fastcall Script_UseContainerItem(void *L) {
    const bool attach = g_sendMailShowing && Game::Read<uint64_t>(Offsets::VAR_MAILBOX_GUID) != 0 &&
                        Game::Lua::IsNumber(L, 1) && Game::Lua::IsNumber(L, 2);
    const uint8_t *item = attach ? Item::Location::ResolveBagArgs(L) : nullptr;
    // An empty slot or a locked item: the engine's function does nothing more
    // than clear the cursor for either.
    if (item == nullptr || Item::IsLocked(item))
        return Game::Lua::CallScript(Offsets::FUN_SCRIPT_USE_CONTAINER_ITEM, L);
    if (Send::Busy())
        return 0;
    const int slot = FirstFree();
    if (slot == 0) {
        ShowNoFreeSlot();
        return 0;
    }

    // Through the cursor, so the engine's attach function checks the item
    // (bound, conjured, quest, a bag with contents) and shows its error.
    const uint64_t guid = Object::Guid(item);
    const auto clearCursor = reinterpret_cast<ClearCursor_t>(Offsets::FUN_CURSOR_CLEAR);
    clearCursor(1, 1);
    if (!Item::Cursor::PickupBagItem(static_cast<int>(Game::Lua::ToNumber(L, 1)),
                                     static_cast<int>(Game::Lua::ToNumber(L, 2))))
        return 0;
    Click(L, slot);
    if (Guid(slot) != guid) {
        clearCursor(1, 1);
        // The pickup locks the item even when the player has no control and
        // the cursor stayed empty.
        if (Item::IsLocked(static_cast<const uint8_t *>(Object::ByGuid(Offsets::TYPEMASK_ITEM, guid))))
            Item::SetLocked(guid, false);
    }
    return 0;
}

int __fastcall Tooltip_SetSendMailItem(void *L) {
    const int slot = SlotArg(L, 2);
    if (!Valid(slot)) {
        Game::Lua::PushNil(L);
        return 1;
    }
    Focus(slot);
    return Game::Lua::CallScript(Offsets::FUN_SCRIPT_TOOLTIP_SET_SEND_MAIL_ITEM, L);
}

// 3.3.5's IsSendItem test in the same callback (0x00753A10): an attached item
// keeps its lock.
int __fastcall UnlockItemOfEntry_h(const uint8_t *item, const int *entry) {
    const uint64_t guid = Object::Guid(item);
    for (int slot = 1; guid != 0 && slot <= kSlots; ++slot)
        if (Guid(slot) == guid)
            return 0;
    return g_unlockItemOfEntry(item, entry);
}

// Every reset of the draft: a mailbox that opens or closes, a sent mail and
// ClearSendMail. The cells are emptied before the first unlock, whose
// ITEM_LOCK_CHANGED may run a handler that focuses another slot.
void __fastcall ResetCompose_h(int signal) {
    uint64_t guids[kSlots];
    for (int slot = 1; slot <= kSlots; ++slot) {
        guids[slot - 1] = Guid(slot);
        Forget(slot);
    }
    g_codPerItem = false;
    Send::Cancel();
    for (const uint64_t guid : guids)
        if (guid != 0)
            Item::SetLocked(guid, false);
    // Only CloseMailbox passes 0. A request the server dropped without a
    // reply would block every mail function until the next world entry.
    if (signal == 0)
        Game::Ref<uint32_t>(Offsets::VAR_MAIL_REQUEST_PENDING) = 0;
    g_resetCompose(signal);
}

const Game::HookAutoRegister _hookUnlock{Offsets::FUN_UNLOCK_ITEM_OF_ENTRY,
                                         reinterpret_cast<void *>(&UnlockItemOfEntry_h),
                                         reinterpret_cast<void **>(&g_unlockItemOfEntry)};
const Game::HookAutoRegister _hookReset{Offsets::FUN_MAIL_RESET_COMPOSE,
                                        reinterpret_cast<void *>(&ResetCompose_h),
                                        reinterpret_cast<void **>(&g_resetCompose)};

const Game::Doc::Field kIndexArg[] = {
    Game::Doc::Opt("sendMailIndex", "luaIndex", "1", "1 to 12."),
};

const Game::Doc::Field kClickArgs[] = {
    Game::Doc::Opt("sendMailIndex", "luaIndex", "1", "1 to 12."),
    Game::Doc::Opt("clear", "bool", "false", "Takes the item off the mail and leaves the cursor as it is."),
};
const Game::Doc::Function kClickSendMailItemButton{
    "Swaps the item on the cursor with the item in an attachment slot.", kClickArgs, {}, "MailGlobals"};

const Game::Doc::Field kGetSendMailItemRets[] = {
    Game::Doc::Opt("itemName", "string", nullptr, "Nil, with the texture, when the slot is empty."),
    Game::Doc::Opt("itemTexture", "string"),
    Game::Doc::Req("stackCount", "number"),
    Game::Doc::Req("quality", "number", "-1 for an item that cannot be equipped."),
};
const Game::Doc::Function kGetSendMailItem{"Returns the item in an attachment slot of the mail that the player writes.",
                                           kIndexArg, kGetSendMailItemRets, "MailGlobals"};

const Game::Doc::Field kHasArgs[] = {
    Game::Doc::Req("sendMailIndex", "luaIndex", "1 to 12."),
};
const Game::Doc::Field kHasRets[] = {
    Game::Doc::Req("hasItem", "bool"),
};
const Game::Doc::Function kHasSendMailItem{
    "Returns whether an attachment slot of the mail that the player writes holds an item.", kHasArgs, kHasRets,
    "MailGlobals"};

const Game::Doc::Field kLinkRets[] = {
    Game::Doc::Opt("itemLink", "string", nullptr, "Nil, with itemID, when the slot is empty."),
    Game::Doc::Opt("itemID", "number", nullptr, "A ClassicAPI extension."),
};
const Game::Doc::Function kGetSendMailItemLink{
    "Returns the item link of the item in an attachment slot of the mail that the player writes.", kIndexArg,
    kLinkRets, "MailGlobals"};

const Game::Doc::Field kPriceRets[] = {
    Game::Doc::Req("price", "WOWMONEY", "The postage of each attached item, plus the money in the mail."),
};
const Game::Doc::Function kGetSendMailPrice{"Returns what the mail that the player writes costs to send.", {},
                                            kPriceRets, "MailGlobals"};

const Game::Doc::Field kCodArgs[] = {
    Game::Doc::Req("amount", "WOWMONEY"),
    Game::Doc::Opt("perItem", "bool", "false",
                   "Each attached item has this price. Without it, SendMail refuses more than one item."),
};
const Game::Doc::Function kSetSendMailCOD{
    "Sets the cash on delivery of the mail that the player writes; does nothing with no item attached.", kCodArgs,
    {}, "MailGlobals"};

const Game::Doc::Field kShowingArgs[] = {
    Game::Doc::Req("showing", "bool"),
};
const Game::Doc::Function kSetSendMailShowing{
    "Sets whether UseContainerItem attaches the item to the mail that the player writes.", kShowingArgs, {},
    "MailGlobals"};

const Game::Doc::Field kUseArgs[] = {
    Game::Doc::Req("containerIndex", "BagIndex"),
    Game::Doc::Req("slotIndex", "luaIndex"),
    Game::Doc::Opt("onSelf", "bool", "false"),
};
const Game::Doc::Function kUseContainerItem{
    "Uses, equips, banks, sells or mails the item in a bag slot, by the window that is open.", kUseArgs, {},
    "ContainerGlobals"};

const Game::Doc::Field kTooltipRets[] = {
    Game::Doc::Opt("success", "number", nullptr, "1, or nil when the slot is empty."),
};
const Game::Doc::Function kTooltipSetSendMailItem{
    "Shows the item in an attachment slot of the mail that the player writes.", kIndexArg, kTooltipRets};

const Game::Lua::FrameMethodEntry g_methods[] = {
    {"SetSendMailItem", &Tooltip_SetSendMailItem},
};
const Game::Doc::Method g_methodDocs[] = {
    {"SetSendMailItem", &kTooltipSetSendMailItem},
};

void RegisterLuaFunctions() {
    // The mail window is closed after a reload.
    g_sendMailShowing = false;
    Game::Lua::RegisterGlobalFunction("ClickSendMailItemButton", &Script_ClickSendMailItemButton,
                                      &kClickSendMailItemButton);
    Game::Lua::RegisterGlobalFunction("GetSendMailItem", &Script_GetSendMailItem, &kGetSendMailItem);
    Game::Lua::RegisterGlobalFunction("GetSendMailItemLink", &Script_GetSendMailItemLink, &kGetSendMailItemLink);
    Game::Lua::RegisterGlobalFunction("GetSendMailPrice", &Script_GetSendMailPrice, &kGetSendMailPrice);
    Game::Lua::RegisterGlobalFunction("HasSendMailItem", &Script_HasSendMailItem, &kHasSendMailItem);
    Game::Lua::RegisterGlobalFunction("SetSendMailCOD", &Script_SetSendMailCOD, &kSetSendMailCOD);
    Game::Lua::RegisterGlobalFunction("SetSendMailShowing", &Script_SetSendMailShowing, &kSetSendMailShowing);
    Game::Lua::RegisterGlobalFunction("UseContainerItem", &Script_UseContainerItem, &kUseContainerItem);
    Game::Lua::RegisterFrameMethods(reinterpret_cast<void *>(Offsets::VAR_GAMETOOLTIP_METHOD_REGISTRY), g_methods,
                                    g_methodDocs);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

uint64_t Guid(int slot) {
    return slot == g_focus ? Game::Read<uint64_t>(Offsets::VAR_SEND_MAIL_ITEM_GUID) : g_slots[slot - 1].guid;
}

int Count() {
    int count = 0;
    for (int slot = 1; slot <= kSlots; ++slot)
        count += Guid(slot) != 0;
    return count;
}

bool CodPerItem() { return g_codPerItem; }

int First() {
    for (int slot = 1; slot <= kSlots; ++slot)
        if (Guid(slot) != 0)
            return slot;
    return 0;
}

void Focus(int slot) {
    if (slot == g_focus)
        return;
    g_slots[g_focus - 1] = ReadCells();
    WriteCells(g_slots[slot - 1]);
    g_focus = slot;
}

void Forget(int slot) {
    if (slot == g_focus)
        WriteCells({});
    else
        g_slots[slot - 1] = {};
}

} // namespace Mail::Attachments
