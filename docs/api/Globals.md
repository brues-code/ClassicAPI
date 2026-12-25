# Globals

## `CLASSIC_API_VERSION`

Defined once FrameScript has booted. Addons can use this to detect
that the DLL is loaded and which version is in use. The value is
`X*10000 + Y*100 + Z` for a tag of `vX.Y.Z` passed to CMake at
configure time via `-DCLASSICAPI_TAG=vX.Y.Z`.

Untagged builds (local dev, CI without a release tag) get a
**sentinel value of `99999999`** — encoded as `v9999.99.99`, chosen
to be higher than every plausible real release so addon-side
feature gates like `CLASSIC_API_VERSION >= 10200` don't reject the
dev build.

```lua
if CLASSIC_API_VERSION and CLASSIC_API_VERSION >= 10200 then
    -- ClassicAPI v1.2.0 or newer is loaded (or untagged dev build)
end
```

If you specifically want to detect a dev build:

```lua
if CLASSIC_API_VERSION == 99999999 then
    -- running against a locally-built, untagged DLL
end
```

## `INTERFACE_VERSION`

The client's interface (TOC) version number — `11200` on this client. This is
the number the addon loader checks each addon's `## Interface:` line against,
so it's the right value to compare a required version to.

```lua
if INTERFACE_VERSION >= 11200 then ... end
```

## `LE_EXPANSION_*`

The expansion-level enum, exposed as Lua globals so addons don't have to
gate on `if LE_EXPANSION_CLASSIC then` (the constant being defined is
itself the probe). Values match the `Enum.ExpansionLevel` table. The
matching helper functions (`GetClassicExpansionLevel` /
`ClassicExpansionAtLeast` / `ClassicExpansionAtMost`) live in the
[Expansion section](Expansion.md).

| Constant                              | Value |
|---------------------------------------|------:|
| `LE_EXPANSION_LEVEL_CURRENT`          | `0` *(this is Classic)* |
| `LE_EXPANSION_CLASSIC`                | `0` |
| `LE_EXPANSION_BURNING_CRUSADE`        | `1` |
| `LE_EXPANSION_WRATH_OF_THE_LICH_KING` | `2` |
| `LE_EXPANSION_CATACLYSM`              | `3` |
| `LE_EXPANSION_MISTS_OF_PANDARIA`      | `4` |
| `LE_EXPANSION_WARLORDS_OF_DRAENOR`    | `5` |
| `LE_EXPANSION_LEGION`                 | `6` |
| `LE_EXPANSION_BATTLE_FOR_AZEROTH`     | `7` |
| `LE_EXPANSION_SHADOWLANDS`            | `8` |
| `LE_EXPANSION_DRAGONFLIGHT`           | `9` |
| `LE_EXPANSION_WAR_WITHIN`             | `10` |
| `LE_EXPANSION_MIDNIGHT`               | `11` |

```lua
-- Classic version check using modern idiom
if LE_EXPANSION_LEVEL_CURRENT < LE_EXPANSION_BURNING_CRUSADE then
    -- pure-1.x (vanilla / Classic Era) code path
end

-- Probe for ClassicAPI presence
if LE_EXPANSION_LEVEL_CURRENT then
    -- the constants are defined → ClassicAPI is loaded
end
```

## `LE_ITEM_QUALITY_*`

The item-quality enum (`Enum.ItemQuality`), exposed as Lua
globals so addons can do
`if quality >= LE_ITEM_QUALITY_RARE then ...` against the integer
quality returned by `GetItemInfo` / `C_Item.GetItemInfoInstant`.

| Constant                       | Value | Color in tooltip |
|--------------------------------|------:|------------------|
| `LE_ITEM_QUALITY_POOR`         | `0`   | gray (junk) |
| `LE_ITEM_QUALITY_COMMON`       | `1`   | white |
| `LE_ITEM_QUALITY_UNCOMMON`     | `2`   | green |
| `LE_ITEM_QUALITY_RARE`         | `3`   | blue |
| `LE_ITEM_QUALITY_EPIC`         | `4`   | purple |
| `LE_ITEM_QUALITY_LEGENDARY`    | `5`   | orange |
| `LE_ITEM_QUALITY_ARTIFACT`     | `6`   | gold |
| `LE_ITEM_QUALITY_HEIRLOOM`     | `7`   | light blue |
| `LE_ITEM_QUALITY_WOWTOKEN`     | `8`   | orange |

Values 0..5 (POOR..LEGENDARY) correspond to actual qualities present
here. Higher values are exposed for source compatibility — items here
will never carry those quality values, so a comparison like
`quality == LE_ITEM_QUALITY_HEIRLOOM` trivially never matches and the
rest of the code path is unreachable.

```lua
local _, _, quality = GetItemInfo(itemID)
if quality and quality >= LE_ITEM_QUALITY_RARE then
    -- highlight in UI
end
```

## `LE_UNIT_STAT_*`

The primary-stat enum (`Enum.UnitStat`), exposed as Lua globals
so addons can index `UnitStat(unit, statIndex)` symbolically:

| Constant                | Value | Stat |
|-------------------------|------:|------|
| `LE_UNIT_STAT_STRENGTH`  | `1`  | Strength |
| `LE_UNIT_STAT_AGILITY`   | `2`  | Agility |
| `LE_UNIT_STAT_STAMINA`   | `3`  | Stamina |
| `LE_UNIT_STAT_INTELLECT` | `4`  | Intellect |
| `LE_UNIT_STAT_SPIRIT`    | `5`  | Spirit |

Values are stable across every WoW expansion — `UnitStat("player", 1)`
has always returned strength.

```lua
local _, effective = UnitStat("player", LE_UNIT_STAT_AGILITY)
```

## `Enum.AddOnSecurityStatus`

The integer enum `C_AddOns.GetAddOnSecurity` returns. Matches
Blizzard's `Enum.AddOnSecurityStatus`:

| Value | Field          | Notes |
|------:|----------------|-------|
| `0`   | `Secure`       | Blizzard-signed addons. |
| `1`   | `Insecure`     | User addons; default for any registered addon. |
| `2`   | `Banned`       | Server-disqualified entries. |
| `3`   | `NotAvailable` | No addon by that name / index. |

```lua
if C_AddOns.GetAddOnSecurity(name) == Enum.AddOnSecurityStatus.Secure then
    -- it's a Blizzard_* addon
end
```

## `Enum.BagIndex`

The container indices that the `C_Container` functions and the stock
container functions take:

| Value | Field |
|------:|-------|
| `-2` | `Keyring` |
| `-1` | `Bank` |
| `0` | `Backpack` |
| `1` to `4` | `Bag_1` to `Bag_4` |
| `5` to `10` | `BankBag_1` to `BankBag_6` |

`Keyring` and `Bank` have the same values as `KEYRING_CONTAINER` and
`BANK_CONTAINER`.

```lua
for bag = Enum.BagIndex.Backpack, NUM_TOTAL_BAG_FRAMES do
    -- the backpack and the equipped bags
end
```

## `Enum.InventoryType`

The equip-type enum — the numeric `inventoryType` reported by
[`C_Item.GetItemInfoInstant`](Item.md#c_itemgetiteminfoinstantitem) /
[`C_Item.GetItemInventoryType`](Item.md#c_itemgetiteminventorytypeitemlocation--c_itemgetiteminventorytypebyiditem),
and the argument the `C_Item.GetItemInventorySlot*` functions take.

| Value | Field | Value | Field |
|------:|-------|------:|-------|
| 0 | `IndexNonEquipType` | 15 | `IndexRangedType` |
| 1 | `IndexHeadType` | 16 | `IndexCloakType` |
| 2 | `IndexNeckType` | 17 | `Index2HweaponType` |
| 3 | `IndexShoulderType` | 18 | `IndexBagType` |
| 4 | `IndexBodyType` | 19 | `IndexTabardType` |
| 5 | `IndexChestType` | 20 | `IndexRobeType` |
| 6 | `IndexWaistType` | 21 | `IndexWeaponmainhandType` |
| 7 | `IndexLegsType` | 22 | `IndexWeaponoffhandType` |
| 8 | `IndexFeetType` | 23 | `IndexHoldableType` |
| 9 | `IndexWristType` | 24 | `IndexAmmoType` |
| 10 | `IndexHandType` | 25 | `IndexThrownType` |
| 11 | `IndexFingerType` | 26 | `IndexRangedrightType` |
| 12 | `IndexTrinketType` | 27 | `IndexQuiverType` |
| 13 | `IndexWeaponType` | 28 | `IndexRelicType` |
| 14 | `IndexShieldType` | | |

Values `29..34` (`IndexProfessionToolType`, `IndexProfessionGearType`,
`IndexEquipablespell{Offensive,Utility,Defensive,Weapon}Type`) are
included for parity — items here never report them.

```lua
if C_Item.GetItemInventoryType(loc) == Enum.InventoryType.IndexHeadType then ...
```

## `Enum.ItemClass`

The item-class enum — the numeric `classID` reported as the 12th return
of [`GetItemInfo`](Item.md#c_itemgetiteminfoiteminfo) and taken by
[`GetItemClassInfo`](Item.md#getitemclassinfoclassid) /
[`GetItemSubClassInfo`](Item.md#getitemsubclassinfoclassid-subclassid--c_itemgetitemsubclassinfoclassid-subclassid). The
obsolete slots keep their key names even though `ItemClass.dbc` labels
them `"…(OBSOLETE)"`.

| Value | Field | Value | Field |
|------:|-------|------:|-------|
| 0 | `Consumable` | 8 | `ItemEnhancement` |
| 1 | `Container` | 9 | `Recipe` |
| 2 | `Weapon` | 10 | `CurrencyTokenObsolete` |
| 3 | `Gem` | 11 | `Quiver` |
| 4 | `Armor` | 12 | `Questitem` |
| 5 | `Reagent` | 13 | `Key` |
| 6 | `Projectile` | 14 | `PermanentObsolete` |
| 7 | `Tradegoods` | 15 | `Miscellaneous` |

Values `16..19` (`Glyph`, `Battlepet`, `WoWToken`, `Profession`) are
included for parity — items here never report them.

```lua
if select(12, GetItemInfo(id)) == Enum.ItemClass.Weapon then ...
```

## `Enum.ItemWeaponSubclass`

The weapon types: the `subClassID` of an item whose class is
`Enum.ItemClass.Weapon`. [`GetItemInfo`](Item.md#c_itemgetiteminfoiteminfo)
returns it as its 13th value.

| Value | Field | Value | Field | Value | Field |
|------:|-------|------:|-------|------:|-------|
| 0 | `Axe1H` | 7 | `Sword1H` | 14 | `Generic` |
| 1 | `Axe2H` | 8 | `Sword2H` | 15 | `Dagger` |
| 2 | `Bows` | 9 | `Warglaive` | 16 | `Thrown` |
| 3 | `Guns` | 10 | `Staff` | 17 | `Obsolete3` |
| 4 | `Mace1H` | 11 | `Bearclaw` | 18 | `Crossbow` |
| 5 | `Mace2H` | 12 | `Catclaw` | 19 | `Wand` |
| 6 | `Polearm` | 13 | `Unarmed` | 20 | `Fishingpole` |

`Unarmed` is the fist weapons.

## `Enum.ItemQuality`

The item-quality enum — the numeric `quality` reported by
[`GetItemInfo`](Item.md#c_itemgetiteminfoiteminfo) /
[`C_Item.GetItemQuality`](Item.md#c_itemgetitemqualityitemlocation--c_itemgetitemqualitybyiditem).

| Value | Field | Value | Field |
|------:|-------|------:|-------|
| 0 | `Poor` | 4 | `Epic` |
| 1 | `Common` | 5 | `Legendary` |
| 2 | `Uncommon` | 6 | `Artifact` |
| 3 | `Rare` | | |

The `Heirloom` (7) and `WoWToken` (8) tiers are omitted —
no such items exist here.

```lua
if select(3, GetItemInfo(id)) == Enum.ItemQuality.Epic then ...
```

## `Enum.PlayerSwingType`

The weapon that a [`PLAYER_SWING`](Events.md#player_swing-event) or
[`C_SwingTimer`](SwingTimer.md) value applies to:

| Value | Field      | Meaning |
|------:|------------|---------|
| `0`   | `MainHand` | The main-hand melee weapon. |
| `1`   | `OffHand`  | The off-hand melee weapon, when one is equipped. |
| `2`   | `Ranged`   | The ranged weapon: a bow, gun, crossbow, or wand. |

## `Enum.PowerType`

The integer enum `UnitPowerType` returns and the `UnitPower` functions take.

| Value | Field | Notes |
|------:|-------|-------|
| `-2` | `HealthCost` | A spell that costs health. |
| `-1` | `None` | |
| `0` | `Mana` | |
| `1` | `Rage` | |
| `2` | `Focus` | |
| `3` | `Energy` | |
| `4` | `ComboPoints` | The player's combo points. |
| `27` | `Happiness` | Pet happiness. |

The enum also has the other values from `5` to `29` (`Runes`,
`RunicPower`, `SoulShards`, and so on). No unit has these powers. The
`UnitPower` functions accept them and return `0`.

```lua
local rage = UnitPower("player", Enum.PowerType.Rage)
local points = UnitPower("player", Enum.PowerType.ComboPoints)
```

## `Enum.SpellBookSpellBank`

Selects which spellbook a `C_SpellBook.*` slot query reads. Passed as the
`spellBank` argument to
[`C_SpellBook.GetSpellBookItemInfo`](SpellBook.md#c_spellbookgetspellbookiteminfoslotindex-spellbank).

| Value | Field    |
|------:|----------|
| `0`   | `Player` |
| `1`   | `Pet`    |

## `Enum.SpellBookItemType`

Categorizes a spellbook slot. The spellbook only ever holds real
spells, so `C_SpellBook.GetSpellBookItemInfo` returns `Spell` for a
player-book slot and `PetAction` for a pet-book slot. The other values
exist for signature parity but never occur.

| Value | Field         | Notes |
|------:|---------------|-------|
| `0`   | `None`        | Empty slot. Never returned — an empty slot yields `nil` instead. |
| `1`   | `Spell`       | A player-book spell. |
| `2`   | `FutureSpell` | A not-yet-learned trainer spell. Never occurs. |
| `3`   | `PetAction`   | A pet-book spell. |
| `4`   | `Flyout`      | A flyout group. Never occurs. |

## `Enum.UICursorType`

What the cursor is holding. Reported as the `newCursorType` and
`oldCursorType` arguments of
[`CURSOR_CHANGED`](Events.md#cursor_changed-event).

| Value | Field | Notes |
|------:|-------|-------|
| `0` | `Default` | Cursor empty. |
| `1` | `Item` | |
| `2` | `Money` | |
| `3` | `Spell` | |
| `4` | `PetAction` | |
| `5` | `Merchant` | |
| `6` | `ActionBar` | Never occurs. |
| `7` | `Macro` | |
| `8` | `Ammo` | Never occurs. |
| `9` | `Pet` | A pet dragged in the stable. |
| `10`-`20` | `GuildBank` … `PerksProgramVendorItem` | Never occur. |

The values marked "never occur" name content this client does not have.
They are still defined, so comparing against any field is valid.

`PetAction` and `Pet` are reported with the same meaning as the
`"petaction"` and `"pet"` strings of [`GetCursorInfo`](Cursor.md#getcursorinfo).

## `Enum.UIMapType`

The kind of a map: the `mapType` field of
[`C_Map.GetMapInfo`](Map.md#c_mapgetmapinfouimapid) and the filter of
[`C_Map.GetMapChildrenInfo`](Map.md#c_mapgetmapchildreninfouimapid--maptype-alldescendants).

| Value | Field | Notes |
|------:|-------|-------|
| `0` | `Cosmic` | Never occurs. |
| `1` | `World` | The whole-world map. |
| `2` | `Continent` | |
| `3` | `Zone` | |
| `4` | `Dungeon` | A dungeon, a raid or a battleground. |
| `5` | `Micro` | Never occurs. |
| `6` | `Orphan` | Never occurs. |
