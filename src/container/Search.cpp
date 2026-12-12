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

// `C_Container.SetItemSearch(searchString)`,
// `C_Container.IsContainerFiltered(containerIndex)` and
// `INVENTORY_SEARCH_UPDATE` — 4.3.4's bag search (`CGContainerInfo`,
// SetItemSearch 0x009BB230, IsItemFiltered 0x009BE790, ItemRecIsFiltered
// 0x009BD3C0, Script_IsContainerFiltered 0x009BE8D0). It also feeds the
// `isFiltered` field of `C_Container.GetContainerItemInfo`.
//
// One search covers every container. `SetItemSearch` folds the text once
// (Text::Fold: case, and accents for the client's locale) and fires the
// event when the folded text changes; an empty string clears it. An item
// matches when the folded text is a substring of any of these, in 4.3.4's
// order:
//   1. the name of an equipment set that holds this very item (by GUID, so a
//      second copy of the same itemID does not count);
//   2. its full name, random suffix included;
//   3. its subclass's short name ("Bow", "Cloth") — skipped for cloaks and
//      for the rows flagged ITEMSUBCLASS_FLAG_NO_SEARCH_NAME (the melee
//      weapons), as 4.3.4 skips them;
//   4. its equip slot's name ("Head", "Two-Hand").
// An item whose static data isn't cached counts as a match, as in 4.3.4.
// Nothing re-checks when that data arrives: UIs re-read on BAG_UPDATE and on
// INVENTORY_SEARCH_UPDATE, which is all 4.3.4's FrameXML does.
//
// Two departures from 4.3.4:
//   - 4.3.4 folds the search text with its CHARACTER count as the byte size,
//     which cuts a non-ASCII search short; this folds the whole string.
//   - The keyring (-2) is searched like any bag: 1.12 still has it, and
//     GetContainerItemInfo already reports its slots. 4.3.4 had dropped it,
//     so its IsContainerFiltered reported it filtered.
//
// The search lives in the engine in 4.3.4, not the UI, so it survives
// /reload; logging out clears it without the event (4.3.4's LeaveWorld).

#include "container/Search.h"

#include "Game.h"
#include "Offsets.h"
#include "equipmentset/Data.h"
#include "event/Custom.h"
#include "item/CGItem.h"
#include "item/ID.h"
#include "item/Link.h"
#include "item/Location.h"
#include "item/Record.h"
#include "item/TypeInfo.h"
#include "object/Resolve.h"
#include "text/Fold.h"
#include "unit/Identity.h"

#include <algorithm>
#include <climits>
#include <cstdint>
#include <string>
#include <string_view>

namespace Container::Search {

namespace {

// The folded search text; empty means no search.
std::u16string g_search;

// Whether the folded `text` contains the search.
bool Contains(const char *text) { return Text::Fold::Contains(text, g_search); }

// Whether an equipment set that holds this very item has a matching name.
// The GUID test goes first: it is cheap, and most items are in no set.
bool InMatchingSet(const uint8_t *item) {
    const uint64_t guid = ::Object::Guid(item);
    if (guid == EquipmentSet::GUID_EMPTY || guid == EquipmentSet::GUID_IGNORED)
        return false;
    for (const EquipmentSet::Set &set : EquipmentSet::Data::All()) {
        const uint64_t *end = set.items + EquipmentSet::SLOT_COUNT;
        if (std::find(set.items, end, guid) != end && Contains(set.name.c_str()))
            return true;
    }
    return false;
}

// IsItemFiltered for an active search, with the equipment sets loaded.
bool Filtered(const uint8_t *item) {
    if (InMatchingSet(item))
        return false;
    const int itemID = Item::ID::FromCGItem(item);
    const uint8_t *record =
        itemID > 0 ? Item::PeekRecord(static_cast<uint32_t>(itemID)) : nullptr;
    if (record == nullptr)
        return false;
    char name[256];
    if (Item::Link::NameFromCGItem(item, name, sizeof(name)) && Contains(name))
        return false;
    const int invType = Game::Read<int>(record, Offsets::OFF_ITEMSTATS_INVENTORY_TYPE);
    const uint8_t *subClass = Item::TypeInfo::FindSubClass(
        Game::Read<uint32_t>(record, Offsets::OFF_ITEMSTATS_CLASS),
        Game::Read<uint32_t>(record, Offsets::OFF_ITEMSTATS_SUBCLASS));
    if (subClass != nullptr && invType != Offsets::INVTYPE_CLOAK &&
        (Game::Read<uint32_t>(subClass, Offsets::OFF_ITEMSUBCLASS_FLAGS) &
         Offsets::ITEMSUBCLASS_FLAG_NO_SEARCH_NAME) == 0 &&
        Contains(Item::TypeInfo::SubClassShortName(subClass)))
        return false;
    return !Contains(Item::TypeInfo::InvTypeName(invType));
}

} // namespace

bool IsItemFiltered(const uint8_t *cgItem) {
    if (g_search.empty() || cgItem == nullptr)
        return false;
    EquipmentSet::Data::EnsureLoaded();
    return Filtered(cgItem);
}

namespace {

const Game::Doc::Event kSearchUpdateDoc{
    "Container", "Fires when the bag search text changes.", {}};
const Event::Custom::AutoReserve _evt{"INVENTORY_SEARCH_UPDATE", &kSearchUpdateDoc};

// How many slots of `bagID` to walk. The engine's bag map
// (`Item::Location::ResolveBagSlotDetail`) bounds a bag by the bag's
// own size, but the backpack and the main bank are ranges of the player's
// inventory that it bounds only by the whole inventory's size, so those two
// get their fixed sizes. The keyring is the inventory's last range, so the
// whole-inventory bound is its own. Any other index is no container.
int SlotsToWalk(int bagID) {
    if (bagID == Offsets::BAG_INDEX_BACKPACK)
        return Offsets::BACKPACK_NUM_SLOTS;
    if (bagID == Offsets::BAG_INDEX_BANK)
        return Offsets::INVMGR_BANK_MAIN_LAST_SLOT - Offsets::INVMGR_BANK_MAIN_FIRST_SLOT + 1;
    if (bagID == Offsets::BAG_INDEX_KEYRING ||
        (bagID >= Offsets::BAG_INDEX_BAG_FIRST && bagID <= Offsets::BAG_INDEX_BANK_BAG_LAST))
        return INT_MAX;
    return 0;
}

int __fastcall Script_SetItemSearch(void *L) {
    if (!Game::Lua::IsString(L, 1)) {
        Game::Lua::Error(L, "Usage: C_Container.SetItemSearch(searchString)");
        return 0;
    }
    char16_t folded[Text::Fold::kCap];
    const size_t n = Text::Fold::Fold(Game::Lua::ToString(L, 1), folded);
    // 4.3.4 skips text equal to the current search ignoring case, and an
    // empty string while none is set. Equal folded text matches the same
    // items, so it is skipped here too.
    if (std::u16string_view(folded, n) == g_search)
        return 0;
    g_search.assign(folded, n);
    Event::Custom::Fire(_evt.Slot(), "");
    return 0;
}

// True when a search is active and no item in the container matches it —
// so an empty bag, an unknown index and a closed bank all read as filtered
// (the bank's items and its bags' GUIDs are gated on the bank being open).
int __fastcall Script_IsContainerFiltered(void *L) {
    if (!Game::Lua::IsNumber(L, 1)) {
        Game::Lua::Error(L, "Usage: C_Container.IsContainerFiltered(containerIndex)");
        return 0;
    }
    if (g_search.empty() || Unit::Identity::PlayerInventoryManager() == nullptr) {
        Game::Lua::PushBool(L, false);
        return 1;
    }
    const int bagID = static_cast<int>(Game::Lua::ToNumber(L, 1));
    EquipmentSet::Data::EnsureLoaded();
    const int slots = SlotsToWalk(bagID);
    Item::Location::BagSlotDetail d;
    for (int slot = 1;
         slot <= slots && Item::Location::ResolveBagSlotDetail(bagID, slot, &d); ++slot) {
        if (d.item != nullptr && !Filtered(d.item)) {
            Game::Lua::PushBool(L, false);
            return 1;
        }
    }
    Game::Lua::PushBool(L, true);
    return 1;
}

void ClearOnLogout() { g_search.clear(); }
const Game::GlueModuleAutoRegister _clearOnLogout{&ClearOnLogout};

const Game::Doc::Field kSetItemSearchArgs[] = {
    Game::Doc::Req("searchString", "cstring", "An empty string clears the search."),
};
const Game::Doc::Function kSetItemSearch{
    "Sets the text that the items in bags and the bank are matched against.",
    kSetItemSearchArgs, {}};

const Game::Doc::Field kIsContainerFilteredArgs[] = {
    Game::Doc::Req("containerIndex", "BagIndex"),
};
const Game::Doc::Field kIsContainerFilteredRets[] = {
    Game::Doc::Req("isFiltered", "bool",
                   "True when a search is active and no item in the container matches it."),
};
const Game::Doc::Function kIsContainerFiltered{
    "Returns whether the bag search hides every item in a container.", kIsContainerFilteredArgs,
    kIsContainerFilteredRets};

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_Container", "SetItemSearch", &Script_SetItemSearch,
                                     &kSetItemSearch);
    Game::Lua::RegisterTableFunction("C_Container", "IsContainerFiltered",
                                     &Script_IsContainerFiltered, &kIsContainerFiltered);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

} // namespace Container::Search
