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

#include "item/TypeInfo.h"

#include "Game.h"
#include "Offsets.h"
#include "dbc/Lookup.h"

#include <cstdint>
#include <initializer_list>

namespace Item::TypeInfo {

// Localized ItemClass.dbc name for a class ID (records indexed by ID, the
// standard DBC shape — same lookup `Script_GetItemInfo` uses). Returns ""
// for an unknown class. Obsolete slots keep the client's literal string
// (classID 3 → "Jewelry(OBSOLETE)", 8 → "Generic(OBSOLETE)", …) — that's
// the real vanilla data; Enum.ItemClass supplies the modern key names.
const char *ClassName(uint32_t classID) {
    const char *s = DBC::LocalizedField(Offsets::VAR_ITEMCLASS_RECORDS,
                                        Offsets::VAR_ITEMCLASS_COUNT, classID,
                                        Offsets::OFF_ITEMCLASS_NAMES);
    return (s != nullptr && s[0] != '\0') ? s : "";
}

// Linear-scan ItemSubClass.dbc for the (classID, subClassID) compound-key
// row — same scan Item::GetData uses. Returns the record or nullptr.
const uint8_t *FindSubClass(uint32_t classID, uint32_t subClassID) {
    const int count = *reinterpret_cast<const int *>(
        static_cast<uintptr_t>(Offsets::VAR_ITEMSUBCLASS_COUNT));
    if (count <= 0)
        return nullptr;
    auto *records = *reinterpret_cast<const uint8_t *const *>(
        static_cast<uintptr_t>(Offsets::VAR_ITEMSUBCLASS_RECORDS));
    if (records == nullptr)
        return nullptr;
    for (int i = 0; i < count; ++i) {
        const uint8_t *rec =
            records + i * Offsets::OFF_ITEMSUBCLASS_RECORD_STRIDE;
        if (*reinterpret_cast<const uint32_t *>(
                rec + Offsets::OFF_ITEMSUBCLASS_CLASS_ID) == classID &&
            *reinterpret_cast<const uint32_t *>(
                rec + Offsets::OFF_ITEMSUBCLASS_SUBCLASS_ID) == subClassID)
            return rec;
    }
    return nullptr;
}

// Verbose name first, short name on miss: Script_GetItemInfo's fallback chain
// (0x48E311..0x48E32C); locale-applied.
const char *SubClassName(const uint8_t *rec) {
    if (const char *verbose = DBC::LocalizedString(rec, Offsets::OFF_ITEMSUBCLASS_DISPLAY_NAME))
        return verbose;
    return SubClassShortName(rec);
}

const char *SubClassShortName(const uint8_t *rec) {
    const char *s = DBC::LocalizedString(rec, Offsets::OFF_ITEMSUBCLASS_NAME);
    return s != nullptr ? s : "";
}

// Either localized name of the subclass row equals `name`, ignoring case —
// 4.3.4's `FindItemClassTypeCallback` (0x008DAAC0) tests both the verbose
// and the display name, so "One-Handed Swords" and "Sword" both match.
bool SubClassNamed(const uint8_t *rec, const char *name) {
    for (const int off :
         {Offsets::OFF_ITEMSUBCLASS_DISPLAY_NAME, Offsets::OFF_ITEMSUBCLASS_NAME}) {
        const char *s = DBC::LocalizedString(rec, off);
        if (s != nullptr && Game::StrCmpI(s, name) == 0)
            return true;
    }
    return false;
}

// The engine's INVTYPE table holds the equipLoc KEY string ("INVTYPE_HEAD",
// …) indexed by inventory type. Returns "" for out-of-range / empty slots.
const char *InvTypeKey(int invType) {
    if (invType < 0 || invType > Offsets::INVTYPE_TABLE_MAX_INDEX)
        return "";
    auto **table = reinterpret_cast<const char **>(
        static_cast<uintptr_t>(Offsets::VAR_INVTYPE_STRING_TABLE));
    const char *s = table[invType];
    return (s != nullptr && s[0] != '\0') ? s : "";
}

const char *InvTypeName(int invType) {
    const char *key = InvTypeKey(invType);
    if (key[0] == '\0')
        return "";
    return Game::Lua::GlobalText(key);
}

namespace {

// `GetItemClassInfo(classID)` → `className` (localized). `nil` for an
// unknown class. Backport of the modern global (also exposed as
// `C_Item.GetItemClassInfo`).
int __fastcall Script_GetItemClassInfo(void *L) {
    if (!Game::Lua::IsNumber(L, 1)) {
        Game::Lua::Error(L, "Usage: GetItemClassInfo(classID)");
        return 0;
    }
    const char *name = ClassName(static_cast<uint32_t>(Game::Lua::ToNumber(L, 1)));
    if (name[0] == '\0') {
        Game::Lua::PushNil(L);
        return 1;
    }
    Game::Lua::PushString(L, name);
    return 1;
}

// `C_Item.GetItemSubClassInfo(classID, subClassID)` →
// `subClassName, subClassUsesInvType`. Also exposed as the global
// `GetItemSubClassInfo(classID, subClassID)` → `name, isArmorType`, the
// same two values (the second is true for the armor material subclasses).
//
// `subClassName` is the localized ItemSubClass.dbc name (verbose form, e.g.
// "One-Handed Swords"; falls back to the short form for subclasses that
// only populate it, e.g. "Consumable"). `subClassUsesInvType` is true for
// subclasses whose items display by inventory slot rather than by subclass
// name — the armor material types (Misc / Cloth / Leather / Mail / Plate),
// per the ItemSubClass flags bit at +0x10. Returns `nil` if the
// (classID, subClassID) pair has no row.
int __fastcall Script_GetItemSubClassInfo(void *L) {
    if (!Game::Lua::IsNumber(L, 1) || !Game::Lua::IsNumber(L, 2)) {
        Game::Lua::Error(
            L, "Usage: C_Item.GetItemSubClassInfo(classID, subClassID)");
        return 0;
    }
    const auto classID = static_cast<uint32_t>(Game::Lua::ToNumber(L, 1));
    const auto subClassID = static_cast<uint32_t>(Game::Lua::ToNumber(L, 2));
    const uint8_t *rec = FindSubClass(classID, subClassID);
    if (rec == nullptr) {
        Game::Lua::PushNil(L);
        return 1;
    }
    const uint32_t flags = *reinterpret_cast<const uint32_t *>(
        rec + Offsets::OFF_ITEMSUBCLASS_FLAGS);
    Game::Lua::PushString(L, SubClassName(rec));
    Game::Lua::PushBool(L,
                        (flags & Offsets::ITEMSUBCLASS_FLAG_USES_INVTYPE) != 0);
    return 2;
}

// `C_Item.GetItemInventorySlotKey(inventorySlot)` → the equipLoc key string
// for an `Enum.InventoryType` value (e.g. `1` → "INVTYPE_HEAD"). `nil` for
// non-equip (0) or out-of-range values.
int __fastcall Script_GetItemInventorySlotKey(void *L) {
    if (!Game::Lua::IsNumber(L, 1)) {
        Game::Lua::Error(
            L, "Usage: C_Item.GetItemInventorySlotKey(inventorySlot)");
        return 0;
    }
    const char *key = InvTypeKey(static_cast<int>(Game::Lua::ToNumber(L, 1)));
    if (key[0] == '\0') {
        Game::Lua::PushNil(L);
        return 1;
    }
    Game::Lua::PushString(L, key);
    return 1;
}

// `C_Item.GetItemInventorySlotInfo(inventorySlot)` → the localized display
// name for an `Enum.InventoryType` value (e.g. `1` → "Head"). The engine's
// INVTYPE table stores the KEY ("INVTYPE_HEAD"); the display name is the
// FrameXML global string of that name (`INVTYPE_HEAD = "Head"`), so we
// resolve it via that global with the key itself as the fallback. `nil` for
// non-equip (0) or out-of-range values.
int __fastcall Script_GetItemInventorySlotInfo(void *L) {
    if (!Game::Lua::IsNumber(L, 1)) {
        Game::Lua::Error(
            L, "Usage: C_Item.GetItemInventorySlotInfo(inventorySlot)");
        return 0;
    }
    const char *key = InvTypeKey(static_cast<int>(Game::Lua::ToNumber(L, 1)));
    if (key[0] == '\0') {
        Game::Lua::PushNil(L);
        return 1;
    }
    Game::Lua::PushString(L, Game::Lua::GlobalTextOr(key, key));
    return 1;
}

// `Enum.InventoryType` — the modern equip-type enum. Values 0..28 are the
// ones vanilla items actually report; 29..34 (profession / equippable-spell
// types) are post-vanilla but included so backport code that references those
// keys resolves (the comparisons just never match on 1.12 data).
constexpr Game::Lua::EnumIntegerEntry kInventoryTypeEntries[] = {
    {"IndexNonEquipType", 0},
    {"IndexHeadType", 1},
    {"IndexNeckType", 2},
    {"IndexShoulderType", 3},
    {"IndexBodyType", 4},
    {"IndexChestType", 5},
    {"IndexWaistType", 6},
    {"IndexLegsType", 7},
    {"IndexFeetType", 8},
    {"IndexWristType", 9},
    {"IndexHandType", 10},
    {"IndexFingerType", 11},
    {"IndexTrinketType", 12},
    {"IndexWeaponType", 13},
    {"IndexShieldType", 14},
    {"IndexRangedType", 15},
    {"IndexCloakType", 16},
    {"Index2HweaponType", 17},
    {"IndexBagType", 18},
    {"IndexTabardType", 19},
    {"IndexRobeType", 20},
    {"IndexWeaponmainhandType", 21},
    {"IndexWeaponoffhandType", 22},
    {"IndexHoldableType", 23},
    {"IndexAmmoType", 24},
    {"IndexThrownType", 25},
    {"IndexRangedrightType", 26},
    {"IndexQuiverType", 27},
    {"IndexRelicType", 28},
    {"IndexProfessionToolType", 29},
    {"IndexProfessionGearType", 30},
    {"IndexEquipablespellOffensiveType", 31},
    {"IndexEquipablespellUtilityType", 32},
    {"IndexEquipablespellDefensiveType", 33},
    {"IndexEquipablespellWeaponType", 34},
};

// `Enum.ItemClass` — the modern item-class enum. Values 0..15 are the
// classes vanilla items actually report (the numeric IDs match retail; the
// obsolete slots 3/8/10/14 keep their modern key names — Gem /
// ItemEnhancement / CurrencyTokenObsolete / PermanentObsolete — even
// though ItemClass.dbc labels them "…(OBSOLETE)"). 16..19 are post-vanilla
// and never appear in 1.12 item data, included so backport code that
// references those keys resolves (comparisons just never match).
constexpr Game::Lua::EnumIntegerEntry kItemClassEntries[] = {
    {"Consumable", 0},
    {"Container", 1},
    {"Weapon", 2},
    {"Gem", 3},
    {"Armor", 4},
    {"Reagent", 5},
    {"Projectile", 6},
    {"Tradegoods", 7},
    {"ItemEnhancement", 8},
    {"Recipe", 9},
    {"CurrencyTokenObsolete", 10},
    {"Quiver", 11},
    {"Questitem", 12},
    {"Key", 13},
    {"PermanentObsolete", 14},
    {"Miscellaneous", 15},
    {"Glyph", 16},
    {"Battlepet", 17},
    {"WoWToken", 18},
    {"Profession", 19},
};

// `Enum.ItemWeaponSubclass` — the `subClassID` of a weapon, the newer
// client's names (ItemConstantsDocumentation) for ItemSubClass.dbc's rows of
// class 2, which has the same numbers.
constexpr Game::Lua::EnumIntegerEntry kItemWeaponSubclassEntries[] = {
    {"Axe1H", 0},      {"Axe2H", 1},     {"Bows", 2},        {"Guns", 3},
    {"Mace1H", 4},     {"Mace2H", 5},    {"Polearm", 6},     {"Sword1H", 7},
    {"Sword2H", 8},    {"Warglaive", 9}, {"Staff", 10},      {"Bearclaw", 11},
    {"Catclaw", 12},   {"Unarmed", 13},  {"Generic", 14},    {"Dagger", 15},
    {"Thrown", 16},    {"Obsolete3", 17}, {"Crossbow", 18},  {"Wand", 19},
    {"Fishingpole", 20},
};

// `Enum.ItemQuality` — the numeric `quality` reported by `GetItemInfo` /
// `C_Item.GetItemQuality`. Values 0..6 are all vanilla ever uses; the
// post-vanilla Heirloom (7) and WoWToken (8) tiers are omitted (no such
// items exist on 1.12).
constexpr Game::Lua::EnumIntegerEntry kItemQualityEntries[] = {
    {"Poor", 0},
    {"Common", 1},
    {"Uncommon", 2},
    {"Rare", 3},
    {"Epic", 4},
    {"Legendary", 5},
    {"Artifact", 6},
};

// --- Documentation ----------------------------------------------------------

const Game::Doc::Field kClassInfoArgs[] = {
    Game::Doc::Req("itemClassID", "number"),
};
const Game::Doc::Field kClassInfoRets[] = {
    Game::Doc::Opt("className", "cstring", nullptr, "Nil when no item class has the ID."),
};
const Game::Doc::Function kGetItemClassInfoGlobal{
    "Returns the name of an item class.", kClassInfoArgs, kClassInfoRets, "ItemGlobals"};
const Game::Doc::Function kGetItemClassInfo{
    "Returns the name of an item class.", kClassInfoArgs, kClassInfoRets};

const Game::Doc::Field kSubClassInfoArgs[] = {
    Game::Doc::Req("itemClassID", "number"),
    Game::Doc::Req("itemSubClassID", "number"),
};
const Game::Doc::Field kSubClassInfoGlobalRets[] = {
    Game::Doc::Opt("subClassName", "cstring", nullptr,
                   "Nil when the class has no such subclass."),
    Game::Doc::Opt("isArmorType", "bool", nullptr,
                   "True for the armor materials: Miscellaneous, Cloth, Leather, Mail and "
                   "Plate."),
};
const Game::Doc::Function kGetItemSubClassInfoGlobal{
    "Returns the name of an item subclass and whether it is an armor material.",
    kSubClassInfoArgs, kSubClassInfoGlobalRets, "ItemGlobals"};
const Game::Doc::Field kSubClassInfoRets[] = {
    Game::Doc::Opt("subClassName", "cstring", nullptr,
                   "Nil when the class has no such subclass."),
    Game::Doc::Opt("subClassUsesInvType", "bool", nullptr,
                   "True when items of the subclass are named by their slot: the armor "
                   "materials."),
};
const Game::Doc::Function kGetItemSubClassInfo{
    "Returns the name of an item subclass and whether its items are named by their slot.",
    kSubClassInfoArgs, kSubClassInfoRets};

const Game::Doc::Field kInventorySlotArgs[] = {
    Game::Doc::Req("inventorySlot", "InventoryType"),
};
const Game::Doc::Field kInventorySlotKeyRets[] = {
    Game::Doc::Opt("result", "cstring", nullptr,
                   "An INVTYPE_* key; nil for IndexNonEquipType or a value out of range."),
};
const Game::Doc::Function kGetItemInventorySlotKey{
    "Returns the INVTYPE_* key of an inventory type.", kInventorySlotArgs,
    kInventorySlotKeyRets};
const Game::Doc::Field kInventorySlotInfoRets[] = {
    Game::Doc::Opt("result", "cstring", nullptr,
                   "Nil for IndexNonEquipType or a value out of range."),
};
const Game::Doc::Function kGetItemInventorySlotInfo{
    "Returns the localized name of an inventory type, such as \"Head\".", kInventorySlotArgs,
    kInventorySlotInfoRets};

void RegisterLuaFunctions() {
    Game::Lua::RegisterGlobalFunction("GetItemClassInfo",
                                      &Script_GetItemClassInfo, &kGetItemClassInfoGlobal);
    Game::Lua::RegisterGlobalFunction("GetItemSubClassInfo",
                                      &Script_GetItemSubClassInfo, &kGetItemSubClassInfoGlobal);
    Game::Lua::RegisterTableFunction("C_Item", "GetItemClassInfo",
                                     &Script_GetItemClassInfo, &kGetItemClassInfo);
    Game::Lua::RegisterTableFunction("C_Item", "GetItemSubClassInfo",
                                     &Script_GetItemSubClassInfo, &kGetItemSubClassInfo);
    Game::Lua::RegisterTableFunction("C_Item", "GetItemInventorySlotKey",
                                     &Script_GetItemInventorySlotKey, &kGetItemInventorySlotKey);
    Game::Lua::RegisterTableFunction("C_Item", "GetItemInventorySlotInfo",
                                     &Script_GetItemInventorySlotInfo,
                                     &kGetItemInventorySlotInfo);
    Game::Lua::RegisterIntegerEnum("Enum", "InventoryType", kInventoryTypeEntries, "Item");
    Game::Lua::RegisterIntegerEnum("Enum", "ItemClass", kItemClassEntries, "Item");
    Game::Lua::RegisterIntegerEnum("Enum", "ItemQuality", kItemQualityEntries, "Item");
    Game::Lua::RegisterIntegerEnum("Enum", "ItemWeaponSubclass", kItemWeaponSubclassEntries,
                                   "Item");
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

} // namespace Item::TypeInfo
