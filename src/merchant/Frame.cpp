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

// `C_MerchantFrame.*` — six functions modeled on retail's namespace,
// all engine-direct (no Lua-roundtrip through `GetMerchantItemInfo`
// etc.). Storage layouts and the `MerchantSellItem` dispatcher are
// documented in Offsets.h.
//
// `GetBuybackItemID` and the global `GetBuybackItemLink` walk:
//   buyback slot → invMgr slot index → GUID → engine
//   `ResolveItemByGUID` → CGItem. The ID is the instance block's
//   +0x0C; the link is the engine's builder (Item::Link::FromCGItem).
//
// `GetNumJunkItems` / `SellAllJunkItems` walk player bags 0..4 via
// the existing `Item::Location::ResolveBag` helper and look up
// quality via the ItemStats cache. The sell loop calls
// `FUN_MERCHANT_SELL_ITEM` directly with the merchant NPC GUID +
// the item's GUID + count=0 (sell whole stack), exactly what the
// merchant branch of `Script_UseContainerItem` does internally —
// no Lua-side `UseContainerItem` round-trip, no risk of triggering
// the use-not-sell branch, immune to addon hooks on
// `UseContainerItem`.

#include "Game.h"
#include "Offsets.h"
#include "item/CGItem.h"
#include "item/ID.h"
#include "item/Link.h"
#include "item/Location.h"
#include "item/Record.h"
#include "object/Resolve.h"
#include "player/CanUseItem.h"
#include "unit/Identity.h"
#include "tick/WorldTick.h"

#include <cstdint>
#include <cstdio>
#include <vector>

namespace Merchant::Frame {

namespace {

// Read the 64-bit merchant NPC GUID. Both halves zero means no
// merchant window is open and the rest of the merchant globals are
// stale.
bool MerchantOpen(uint32_t &outGuidLo, uint32_t &outGuidHi) {
    outGuidLo = *reinterpret_cast<const uint32_t *>(
        Offsets::VAR_MERCHANT_NPC_GUID_LO);
    outGuidHi = *reinterpret_cast<const uint32_t *>(
        Offsets::VAR_MERCHANT_NPC_GUID_HI);
    return (outGuidLo | outGuidHi) != 0;
}

// Looks up `itemID` in the ItemStats cache and reads quality from
// `+0x1C`. Quality 0 = Poor (grey junk). Returns -1 on cache miss
// so callers can distinguish "not loaded" from "loaded poor-quality".
int ItemQuality(uint32_t itemID) {
    auto *record = Item::PeekRecord(itemID);
    if (record == nullptr)
        return -1;
    return static_cast<int>(*reinterpret_cast<const uint32_t *>(
        record + Offsets::OFF_ITEMSTATS_QUALITY));
}

// Player invMgr lives inline at player + 0x1D38. First uint32 is the
// max slot count; +0x04 is the GUID array pointer.
// Walk a single bag, invoking `cb(cgItem)` for each non-empty slot.
// `cb` returns true to continue, false to stop iteration.
template <typename Cb>
void ForEachItemInBag(int bagID, Cb &&cb) {
    const int slotCount = Item::Location::GetBagSlotCount(bagID);
    for (int slot = 1; slot <= slotCount; ++slot) {
        const uint8_t *item = Item::Location::ResolveBag(bagID, slot);
        if (item == nullptr)
            continue;
        if (!cb(bagID, slot, item))
            return;
    }
}

// ---------------------------------------------------------------------
// Buyback slots
// ---------------------------------------------------------------------

// The item in the 0-based buyback `slot`, or nullptr. Mirrors 1.12's
// Script_GetBuybackItemInfo (0x004FB310) and 4.3.4's
// Script_GetBuybackItemLink: no vendor-GUID check, so the cached list
// still answers after the window closes (the close handler clears the
// GUID but not VAR_BUYBACK_COUNT).
const uint8_t *BuybackItem(int slot) {
    const int count = static_cast<int>(*reinterpret_cast<const uint32_t *>(
        Offsets::VAR_BUYBACK_COUNT));
    if (slot < 0 || slot >= count)
        return nullptr;

    // Buyback slot → linear invMgr slot index → GUID.
    const uint32_t invSlot = *reinterpret_cast<const uint32_t *>(
        Offsets::VAR_BUYBACK_SLOTS + slot * 4);
    if (invSlot == 0)
        return nullptr;

    auto *invMgr = Unit::Identity::PlayerInventoryManager();
    if (invMgr == nullptr)
        return nullptr;
    // First u32 of the invMgr struct is the max slot count.
    const uint32_t maxSlots = *reinterpret_cast<const uint32_t *>(invMgr);
    if (invSlot >= maxSlots)
        return nullptr;
    auto *guidArray = *reinterpret_cast<const uint64_t *const *>(
        invMgr + Offsets::OFF_INVMGR_GUID_ARRAY);
    if (guidArray == nullptr)
        return nullptr;
    const uint64_t guid = guidArray[invSlot];
    if (guid == 0)
        return nullptr;

    return Item::Location::ResolveByGUID(guid);
}

int __fastcall Script_GetBuybackItemID(void *L) {
    if (!Game::Lua::IsNumber(L, 1)) {
        Game::Lua::Error(L,
            "Usage: C_MerchantFrame.GetBuybackItemID(slot)");
        return 0;
    }
    const int slot = static_cast<int>(Game::Lua::ToNumber(L, 1)) - 1;
    const int itemID = Item::ID::FromCGItem(BuybackItem(slot));
    if (itemID == 0)
        return 0;
    Game::Lua::PushNumber(L, static_cast<double>(itemID));
    return 1;
}

int __fastcall Script_GetBuybackItemLink(void *L) {
    if (!Game::Lua::IsNumber(L, 1)) {
        Game::Lua::Error(L, "Usage: GetBuybackItemLink(slot)");
        return 0;
    }
    const int slot = static_cast<int>(Game::Lua::ToNumber(L, 1)) - 1;
    const char *link = Item::Link::FromCGItem(BuybackItem(slot));
    if (link == nullptr)
        return 0;
    Game::Lua::PushString(L, link);
    return 1;
}

// ---------------------------------------------------------------------
// GetItemInfo — returns a table mirroring retail's MerchantItemInfo
// shape, populated from what vanilla actually has on hand.
// ---------------------------------------------------------------------

int __fastcall Script_GetItemInfo(void *L) {
    if (!Game::Lua::IsNumber(L, 1)) {
        Game::Lua::Error(L, "Usage: C_MerchantFrame.GetItemInfo(slot)");
        return 0;
    }
    const int slot = static_cast<int>(Game::Lua::ToNumber(L, 1)) - 1;
    if (slot < 0)
        return 0;

    uint32_t merchantLo, merchantHi;
    if (!MerchantOpen(merchantLo, merchantHi))
        return 0;

    const int count = static_cast<int>(*reinterpret_cast<const uint32_t *>(
        Offsets::VAR_MERCHANT_COUNT));
    if (slot >= count)
        return 0;

    auto *entry = reinterpret_cast<const uint8_t *>(
        Offsets::VAR_MERCHANT_ITEMS + slot * Offsets::MERCHANT_STRIDE);
    const uint32_t itemID = *reinterpret_cast<const uint32_t *>(
        entry + Offsets::OFF_MERCHANT_ITEM_ID);
    if (itemID == 0)
        return 0;
    const uint32_t price = *reinterpret_cast<const uint32_t *>(
        entry + Offsets::OFF_MERCHANT_PRICE);
    const uint32_t stackCount = *reinterpret_cast<const uint32_t *>(
        entry + Offsets::OFF_MERCHANT_STACK_COUNT);
    const int32_t numAvailable = *reinterpret_cast<const int32_t *>(
        entry + Offsets::OFF_MERCHANT_NUM_AVAILABLE);

    // The name, icon and usability as Script_GetMerchantItemInfo (0x004FB150)
    // gives them: the icon comes with the list, the name with the item record,
    // and an item counts as usable until its record says otherwise.
    using ItemRecord_t = const uint8_t *(__fastcall *)(uint32_t itemID);
    const uint8_t *record = reinterpret_cast<ItemRecord_t>(Offsets::FUN_MERCHANT_ITEM_RECORD)(itemID);
    const uint8_t *player = Unit::Identity::PlayerObject();
    using InventoryIcon_t = const char *(__fastcall *)(uint32_t displayID);
    char texture[260];
    std::snprintf(texture, sizeof texture, "Interface\\Icons\\%s",
                  reinterpret_cast<InventoryIcon_t>(Offsets::FUN_ITEM_DISPLAY_INVENTORY_ICON)(
                      Game::Read<uint32_t>(entry, Offsets::OFF_MERCHANT_DISPLAY_ID)));

    Game::Lua::NewTable(L);
    if (record != nullptr)
        Game::Lua::SetFieldString(L, "name", Game::Read<const char *>(record, Offsets::OFF_ITEMSTATS_NAME));
    Game::Lua::SetFieldString(L, "texture", texture);
    Game::Lua::SetFieldBool(L, "isUsable",
                            record == nullptr || player == nullptr || Player::CanUseItem::Check(player, record));
    Game::Lua::SetFieldBool(L, "isQuestStartItem",
                            record != nullptr && Game::Read<uint32_t>(record, Offsets::OFF_ITEMSTATS_START_QUEST) != 0);
    Game::Lua::SetFieldNumber(L, "itemID", static_cast<double>(itemID));
    Game::Lua::SetFieldNumber(L, "price", static_cast<double>(price));
    Game::Lua::SetFieldNumber(L, "stackCount", static_cast<double>(stackCount));
    Game::Lua::SetFieldNumber(L, "numAvailable", static_cast<double>(numAvailable));
    Game::Lua::SetFieldBool(L, "isPurchasable", true);
    Game::Lua::SetFieldBool(L, "isThrottled", false);
    Game::Lua::SetFieldBool(L, "hasExtendedCost", false);
    return 1;
}

// ---------------------------------------------------------------------
// GetNumJunkItems
// ---------------------------------------------------------------------

int __fastcall Script_GetNumJunkItems(void *L) {
    // Retail returns 0 unless a merchant frame is currently open —
    // the count is a "what would SellAllJunkItems do right now"
    // signal, not a passive inventory query.
    uint32_t merchantLo, merchantHi;
    if (!MerchantOpen(merchantLo, merchantHi)) {
        Game::Lua::PushNumber(L, 0);
        return 1;
    }

    int junkCount = 0;
    for (int bag = 0; bag <= 4; ++bag) {
        ForEachItemInBag(bag, [&](int, int, const uint8_t *item) {
            const int itemID = Item::ID::FromCGItem(item);
            if (itemID > 0 && ItemQuality(static_cast<uint32_t>(itemID)) == 0)
                ++junkCount;
            return true;
        });
    }
    Game::Lua::PushNumber(L, static_cast<double>(junkCount));
    return 1;
}

// ---------------------------------------------------------------------
// IsMerchantItemRefundable — vanilla has no refund mechanic.
// ---------------------------------------------------------------------

int __fastcall Script_IsMerchantItemRefundable(void *L) {
    Game::Lua::PushBoolean(L, 0);
    return 1;
}

// ---------------------------------------------------------------------
// IsSellAllJunkEnabled — no client-side gate in vanilla; always on.
// ---------------------------------------------------------------------

int __fastcall Script_IsSellAllJunkEnabled(void *L) {
    Game::Lua::PushBoolean(L, 1);
    return 1;
}

// ---------------------------------------------------------------------
// SellAllJunkItems — direct call into the engine's CMSG_SELL_ITEM
// dispatcher per junk item. No `UseContainerItem` round-trip.
// ---------------------------------------------------------------------

// Irregular calling convention: `count` in ECX, then **four stack
// dwords** (merchantLo, merchantHi, itemLo, itemHi). The callee
// reads them from `[ebp+8]..[ebp+0x14]` and ignores EDX entirely —
// see the call site at `0x004FA371` inside `Script_UseContainerItem`,
// which does `push edi; push esi; push ecx; push eax; xor ecx,
// ecx; call`. MSVC `__fastcall` puts arg1/arg2 in ECX/EDX, so we
// declare a dummy EDX arg to force the remaining four onto the
// stack in the right slots.
using MerchantSellItem_t = void(__fastcall *)(unsigned int count,
                                              unsigned int /*edx, unused*/,
                                              uint32_t merchantLo,
                                              uint32_t merchantHi,
                                              uint32_t itemLo,
                                              uint32_t itemHi);

// Pending-sell queue. Selling 10+ items in one frame loses one or
// more to a flood throttle (verified empirically — burst-sending 10
// CMSG_SELL_ITEM packets via FUN_MERCHANT_SELL_ITEM consistently
// drops the 2nd-to-last; running SellAllJunkItems again sells the
// straggler cleanly). Spreading them one-per-frame via the shared
// WorldTick subscriber sidesteps the throttle and matches the
// natural cadence of click-by-click selling.
//
// We track the merchant GUID at enqueue time so a mid-drain change
// (player closes the vendor, opens a different one, etc.) cancels
// the rest of the queue rather than mis-routing sells to the new
// merchant.
struct PendingSells {
    std::vector<uint64_t> queue;
    uint32_t merchantLo = 0;
    uint32_t merchantHi = 0;
};

PendingSells g_pending;

void TickDrainPending() {
    if (g_pending.queue.empty())
        return;

    uint32_t curMerchantLo, curMerchantHi;
    if (!MerchantOpen(curMerchantLo, curMerchantHi) ||
        curMerchantLo != g_pending.merchantLo ||
        curMerchantHi != g_pending.merchantHi) {
        // Merchant changed/closed — abandon the rest.
        g_pending.queue.clear();
        return;
    }

    const uint64_t guid = g_pending.queue.back();
    g_pending.queue.pop_back();

    auto sell = reinterpret_cast<MerchantSellItem_t>(
        Offsets::FUN_MERCHANT_SELL_ITEM);
    sell(/*count=*/0, /*edx, unused=*/0,
         g_pending.merchantLo, g_pending.merchantHi,
         static_cast<uint32_t>(guid),
         static_cast<uint32_t>(guid >> 32));
}

static const Tick::WorldTick::AutoSubscribe _drain{&TickDrainPending};

int __fastcall Script_SellAllJunkItems(void *L) {
    uint32_t merchantLo, merchantHi;
    if (!MerchantOpen(merchantLo, merchantHi))
        return 0;

    // If a previous call's queue is still draining (extremely rare —
    // the tick fires every frame so the queue empties in N frames
    // for N items), abandon it. The new call is the authoritative
    // intent.
    g_pending.queue.clear();
    g_pending.merchantLo = merchantLo;
    g_pending.merchantHi = merchantHi;

    for (int bag = 0; bag <= 4; ++bag) {
        ForEachItemInBag(bag, [&](int, int, const uint8_t *item) {
            const int itemID = Item::ID::FromCGItem(item);
            if (itemID <= 0 || ItemQuality(static_cast<uint32_t>(itemID)) != 0)
                return true;
            const uint64_t guid = ::Object::Guid(item);
            if (guid != 0)
                g_pending.queue.push_back(guid);
            return true;
        });
    }
    // The WorldTick subscriber drains one per frame.
    return 0;
}

const Game::Doc::Field kSlotArgs[] = {
    Game::Doc::Req("slot", "number", "The buyback slot, 1 to 12."),
};
const Game::Doc::Field kLinkRets[] = {
    Game::Doc::Opt("itemLink", "string", nullptr,
                   "The item link, or nil if the slot is empty."),
};
const Game::Doc::Function kGetBuybackItemLink{
    "Returns the item link of an item in the buyback list of the vendor.",
    kSlotArgs, kLinkRets, "MerchantGlobals"};

const Game::Doc::Field kGetBuybackItemIDRets[] = {
    Game::Doc::Opt("buybackItemID", "number", nullptr, "Nil when the slot is empty."),
};
const Game::Doc::Function kGetBuybackItemID{
    "Returns the item ID of an item in the buyback list of the vendor.", kSlotArgs,
    kGetBuybackItemIDRets};

const Game::Doc::Field kMerchantItemInfoFields[] = {
    Game::Doc::Opt("name", "string", nullptr,
                   "Nil until the client has the item's data; MERCHANT_UPDATE fires when it arrives."),
    Game::Doc::Req("texture", "string", "Icon texture path; give it to texture:SetTexture."),
    Game::Doc::Req("isUsable", "bool",
                   "False when you do not meet the item's requirements; true until the client has "
                   "the item's data."),
    Game::Doc::Req("isQuestStartItem", "bool", "True when the item begins a quest."),
    Game::Doc::Req("itemID", "number"),
    Game::Doc::Req("price", "number", "In copper, for one purchase of stackCount items."),
    Game::Doc::Req("stackCount", "number", "The number of items that one purchase gives."),
    Game::Doc::Req("numAvailable", "number", "-1 when the stock is not limited."),
    Game::Doc::Req("isPurchasable", "bool", "Always true."),
    Game::Doc::Req("isThrottled", "bool", "Always false."),
    Game::Doc::Req("hasExtendedCost", "bool", "Always false."),
};
const Game::Doc::Structure kMerchantItemInfo{"MerchantItemInfo", "MerchantFrame",
                                             kMerchantItemInfoFields,
                                             "One item that the vendor sells."};

const Game::Doc::Field kGetItemInfoArgs[] = {
    Game::Doc::Req("index", "luaIndex"),
};
const Game::Doc::Field kGetItemInfoRets[] = {
    Game::Doc::Opt("info", "MerchantItemInfo", nullptr,
                   "Nil when no vendor window is open or the slot is out of range."),
};
const Game::Doc::Function kGetItemInfo{"Returns an item that the open vendor sells.",
                                       kGetItemInfoArgs, kGetItemInfoRets};

const Game::Doc::Field kGetNumJunkItemsRets[] = {
    Game::Doc::Req("numJunkItems", "number", "0 when no vendor window is open."),
};
const Game::Doc::Function kGetNumJunkItems{
    "Returns the number of poor-quality items in the player's bags.", {}, kGetNumJunkItemsRets};

const Game::Doc::Field kIsMerchantItemRefundableArgs[] = {
    Game::Doc::Req("index", "luaIndex"),
};
const Game::Doc::Field kIsMerchantItemRefundableRets[] = {
    Game::Doc::Req("refundable", "bool", "Always false."),
};
const Game::Doc::Function kIsMerchantItemRefundable{
    "Returns whether an item that the vendor sells can be refunded.",
    kIsMerchantItemRefundableArgs, kIsMerchantItemRefundableRets};

const Game::Doc::Field kIsSellAllJunkEnabledRets[] = {
    Game::Doc::Req("enabled", "bool", "Always true."),
};
const Game::Doc::Function kIsSellAllJunkEnabled{
    "Returns whether SellAllJunkItems is available.", {}, kIsSellAllJunkEnabledRets};

const Game::Doc::Function kSellAllJunkItems{
    "Sells every poor-quality item in the player's bags to the open vendor, one per frame.", {},
    {}};

void Register() {
    Game::Lua::RegisterGlobalFunction("GetBuybackItemLink", &Script_GetBuybackItemLink,
                                      &kGetBuybackItemLink);
    Game::Lua::RegisterTableFunction("C_MerchantFrame", "GetBuybackItemID",
                                     &Script_GetBuybackItemID, &kGetBuybackItemID);
    Game::Lua::RegisterTableFunction("C_MerchantFrame", "GetItemInfo",
                                     &Script_GetItemInfo, &kGetItemInfo);
    Game::Lua::RegisterTableFunction("C_MerchantFrame", "GetNumJunkItems",
                                     &Script_GetNumJunkItems, &kGetNumJunkItems);
    Game::Lua::RegisterTableFunction("C_MerchantFrame",
                                     "IsMerchantItemRefundable",
                                     &Script_IsMerchantItemRefundable,
                                     &kIsMerchantItemRefundable);
    Game::Lua::RegisterTableFunction("C_MerchantFrame", "IsSellAllJunkEnabled",
                                     &Script_IsSellAllJunkEnabled, &kIsSellAllJunkEnabled);
    Game::Lua::RegisterTableFunction("C_MerchantFrame", "SellAllJunkItems",
                                     &Script_SellAllJunkItems, &kSellAllJunkItems);
}

} // namespace

static const Game::ModuleAutoRegister _autoreg{&Register};

} // namespace Merchant::Frame
