-- Backport of _forever_'s Blizzard_FrameXMLUtil/ItemUtil.lua: ItemButtonUtil
-- and the ItemUtil table.
--
-- Differences from the _forever_ source:
--   - ItemButtonUtil.GetItemContext knows only the Enchanting context. The
--     others come from frames this client does not have (scrapping,
--     runeforging, soulbinds, keystones, item upgrades, recrafting, bank
--     tabs), from spell conditions no client defines for us
--     (CheckItemCondition, ReplaceBonusTree, JumpUpgradeTrack), or from
--     C_PetInfo.CanPetEatItem (FeedPet). ItemContextEnum keeps every value so
--     code that compares against them still runs.
--   - The stock bag and character frames do not use it: nothing here dims a
--     slot or opens a frame on its own. A bag addon reads
--     GetItemContextMatchResultForItem and listens for
--     ItemButtonUtil.Event.ItemContextChanged; the UPDATE_SPELL_TARGET_ITEM_CONTEXT
--     handler from Blizzard_Game's EventImplementation that triggers it is
--     below. Its ENCHANT_SPELL_SELECTED handler, which opens the bags and the
--     character frame, is not: the addon calls OpenAndFilterBags /
--     OpenAndFilterCharacterFrame when it wants that.
--   - The pending item selection source needs no secure delegates: there is
--     no taint.
--   - No ItemUtil.DoesAnyItemSlotMatchItemContext (no retail caller here).
--   - ItemTransmogInfoMixin's appearanceID is an item ID and its illusionID a
--     SpellItemEnchantment ID, as the ModelSceneActor ItemTransmogInfo
--     methods read and write them.
--   - ItemUtil.GetItemDetails has no currency path: there are no currencies.
--   - No ItemUtil.GetCraftingReagentCount: it picks between the reagent bank
--     and the account bank, and neither exists.

local ITEM_SELECTION_SOURCE_BAG = 1;
local ITEM_SELECTION_SOURCE_ACTION_BAR_ITEM = 2;

local pendingItemSelectionSource = nil;

local function SetPendingItemSelectionSource(itemSelectionSource)
	pendingItemSelectionSource = itemSelectionSource;
end

local function ClearPendingItemSelectionSource()
	pendingItemSelectionSource = nil;
end

local function GetPendingItemSelectionSource()
	return pendingItemSelectionSource;
end

local function ConsumePendingItemSelectionSource()
	local itemSelectionSource = pendingItemSelectionSource;
	pendingItemSelectionSource = nil;
	return itemSelectionSource;
end

ItemButtonUtil = {};

ItemButtonUtil.ItemContextEnum = {
	Scrapping = 1,
	CleanseCorruption = 2,
	PickRuneforgeBaseItem = 3,
	ReplaceBonusTree = 4,
	SelectRuneforgeItem = 5,
	SelectRuneforgeUpgradeItem = 6,
	Soulbinds = 7,
	MythicKeystone = 8,
	UpgradableItem = 9,
	RunecarverScrapping = 10,
	ItemConversion = 11,
	ItemRecrafting = 12,
	JumpUpgradeTrack = 13,
	BankDepositing = 14,
	Enchanting = 15,
	CheckItemCondition = 16,
	FeedPet = 17,
	GuildBankDepositing = 18,
};

ItemButtonUtil.ItemContextMatchResult = {
	Match = 1,
	Mismatch = 2,
	DoesNotApply = 3,
};

local ItemButtonUtilRegistry = CreateFromMixins(CallbackRegistryMixin);
ItemButtonUtilRegistry:OnLoad();
ItemButtonUtilRegistry:GenerateCallbackEvents(
{
    "ItemContextChanged",
});

ItemButtonUtil.Event = ItemButtonUtilRegistry.Event;

function ItemButtonUtil.RegisterCallback(...)
	return ItemButtonUtilRegistry:RegisterCallback(...);
end

function ItemButtonUtil.UnregisterCallback(...)
	return ItemButtonUtilRegistry:UnregisterCallback(...);
end

function ItemButtonUtil.TriggerEvent(...)
	return ItemButtonUtilRegistry:TriggerEvent(...);
end

function ItemButtonUtil.GetItemContext()
	if C_Spell.TargetSpellIsEnchanting() then
		return ItemButtonUtil.ItemContextEnum.Enchanting;
	end
	return nil;
end

function ItemButtonUtil.OpenAndFilterBags(frame)
	ItemButtonUtil.TriggerEvent(ItemButtonUtil.Event.ItemContextChanged);

	local openedCount = OpenAllBagsMatchingContext(frame);
	frame.closeBagsOnHide = openedCount > 0;
end

function ItemButtonUtil.OpenAndFilterCharacterFrame()
	ItemButtonUtil.TriggerEvent(ItemButtonUtil.Event.ItemContextChanged);

	ShowCharacterFrameIfMatchesContext();
end

function ItemButtonUtil.IsItemSelectionSourceTrackingEnabled()
	return false;
end

function ItemButtonUtil.ShouldOpenBagsForEnchantSelection()
	return true;
end

function ItemButtonUtil.MarkItemSelectionFromBag()
	SetPendingItemSelectionSource(ITEM_SELECTION_SOURCE_BAG);
end

function ItemButtonUtil.MarkItemSelectionFromActionBarItem()
	SetPendingItemSelectionSource(ITEM_SELECTION_SOURCE_ACTION_BAR_ITEM);
end

function ItemButtonUtil.ClearPendingItemSelectionSource()
	ClearPendingItemSelectionSource();
end

function ItemButtonUtil.ConsumePendingItemSelectionSource()
	return ConsumePendingItemSelectionSource();
end

function ItemButtonUtil.GetPendingItemSelectionSource()
	return GetPendingItemSelectionSource();
end

function ItemButtonUtil.ShouldOpenCharacterFrameForEnchantSelection()
	if not ItemButtonUtil.IsItemSelectionSourceTrackingEnabled() then
		return true;
	end

	local itemSelectionSource = ItemButtonUtil.GetPendingItemSelectionSource();
	return itemSelectionSource == ITEM_SELECTION_SOURCE_BAG;
end

function ItemButtonUtil.CloseFilteredBags(frame)
	ItemButtonUtil.TriggerEvent(ItemButtonUtil.Event.ItemContextChanged);

	if frame.closeBagsOnHide then
		local forceUpdate = true;
		CloseAllBags(frame, forceUpdate);
		frame.closeBagsOnHide = nil;
	end
end

function ItemButtonUtil.HasItemContext()
	return ItemButtonUtil.GetItemContext() ~= nil;
end

function ItemButtonUtil.GetItemContextMatchResultForItem(itemLocation)
	local itemContext = ItemButtonUtil.GetItemContext();
	if itemContext == nil then
		return ItemButtonUtil.ItemContextMatchResult.DoesNotApply;
	end

	if C_Item.DoesItemExist(itemLocation) then
		local function CheckMatch(expr)
			return expr and ItemButtonUtil.ItemContextMatchResult.Match or ItemButtonUtil.ItemContextMatchResult.Mismatch;
		end

		if itemContext == ItemButtonUtil.ItemContextEnum.Enchanting then
			return CheckMatch(C_Item.DoesItemMatchTargetEnchantingSpell(itemLocation));
		else
			return ItemButtonUtil.ItemContextMatchResult.DoesNotApply;
		end
	end

	return ItemButtonUtil.ItemContextMatchResult.DoesNotApply;
end

function ItemButtonUtil.GetItemContextMatchResultForContainer(bagID)
	local itemContext = ItemButtonUtil.GetItemContext();
	if itemContext == nil or itemContext == ItemButtonUtil.ItemContextEnum.BankDepositing then
		return ItemButtonUtil.ItemContextMatchResult.DoesNotApply;
	end

	local itemLocation = ItemLocation:CreateEmpty();
	for slotIndex = 1, ContainerFrame_GetContainerNumSlots(bagID) do
		itemLocation:SetBagAndSlot(bagID, slotIndex);
		if ItemButtonUtil.GetItemContextMatchResultForItem(itemLocation) == ItemButtonUtil.ItemContextMatchResult.Match then
			return ItemButtonUtil.ItemContextMatchResult.Match;
		end
	end

	return ItemButtonUtil.ItemContextMatchResult.Mismatch;
end

function ItemButtonUtil.GetItemContextMatchResultForPaperDollFrame()
	if ItemButtonUtil.GetItemContext() == nil then
		return ItemButtonUtil.ItemContextMatchResult.DoesNotApply;
	end

	local itemLocation = ItemLocation:CreateEmpty();
	local numInvSlots = (INVSLOT_LAST_EQUIPPED - INVSLOT_FIRST_EQUIPPED) + 1;
	for slotIndex = 1, numInvSlots do
		itemLocation:SetEquipmentSlot(slotIndex);
		if ItemButtonUtil.GetItemContextMatchResultForItem(itemLocation) == ItemButtonUtil.ItemContextMatchResult.Match then
			return ItemButtonUtil.ItemContextMatchResult.Match;
		end
	end

	return ItemButtonUtil.ItemContextMatchResult.Mismatch;
end

-- Blizzard_Game/Mainline/EventImplementation.lua's
-- GameEvent.HandleUpdateSpellTargetItemContext.
local itemContextFrame = CreateFrame("Frame");
itemContextFrame:RegisterEvent("UPDATE_SPELL_TARGET_ITEM_CONTEXT");
itemContextFrame:SetScript("OnEvent", function()
	if not C_Spell.TargetSpellIsEnchanting() then
		ItemButtonUtil.ClearPendingItemSelectionSource();
	end

	ItemButtonUtil.TriggerEvent(ItemButtonUtil.Event.ItemContextChanged);
end);

ItemUtil = {};
function ItemUtil.GetItemDetails(itemLink, quantity)
	local itemName, itemRarity, itemTexture, _;
	itemName, itemLink, itemRarity, _, _, _, _, _, _, itemTexture = C_Item.GetItemInfo(itemLink);
	return itemName, itemTexture, quantity, itemRarity, itemLink;
end

function ItemUtil.GetItemHyperlink(itemID)
	local _, link = C_Item.GetItemInfo(itemID);
	return link;
end

function ItemUtil.PickupBagItem(itemLocation)
	local bag, slot = itemLocation:GetBagAndSlot();
	if bag and slot then
		C_Container.PickupContainerItem(bag, slot);
	end
end

function ItemUtil.IterateBagSlots(bag, callback)
	-- Only includes the backpack and held bag slots.
	for slot = 1, ContainerFrame_GetContainerNumSlots(bag) do
		local itemLocation = ItemLocation:CreateFromBagAndSlot(bag, slot);
		if C_Item.DoesItemExist(itemLocation) then
			if callback(itemLocation) then
				return true;
			end
		end
	end
	return false;
end

function ItemUtil.IterateInventorySlots(firstSlot, lastSlot, callback)
	for slot = firstSlot, lastSlot do
		local itemLocation = ItemLocation:CreateFromEquipmentSlot(slot);
		if C_Item.DoesItemExist(itemLocation) then
			if callback(itemLocation) then
				return;
			end
		end
	end
end

function ItemUtil.IteratePlayerInventory(callback)
	-- Only includes the backpack and held bag slots.
	for bag = Enum.BagIndex.Backpack, NUM_TOTAL_BAG_FRAMES do
		if ItemUtil.IterateBagSlots(bag, callback) then
			return true;
		end
	end

	if(C_ActionBar.ShouldShowKeyring()) then
		if ItemUtil.IterateBagSlots(KEYRING_CONTAINER, callback) then
			return true;
		end
	end

	return false;
end

function ItemUtil.IteratePlayerInventoryAndEquipment(callback)
	local found = ItemUtil.IteratePlayerInventory(callback);
	if not found then
		ItemUtil.IterateInventorySlots(INVSLOT_FIRST_EQUIPPED, INVSLOT_LAST_EQUIPPED, callback);
	end
end

function ItemUtil.FilterOwnedItems(itemIDs)
	local found = {};
	ItemUtil.IteratePlayerInventory(function(itemLocation)
		local itemID = C_Item.GetItemID(itemLocation);
		TableUtil.TrySet(found, itemID);
	end);

	local filtered = {};
	for index, itemID in ipairs(itemIDs) do
		if found[itemID] then
			table.insert(filtered, itemID);
		end
	end
	return filtered;
end

function ItemUtil.CreateItemTransmogInfo(appearanceID, secondaryAppearanceID, illusionID)
	return CreateAndInitFromMixin(ItemTransmogInfoMixin, appearanceID, secondaryAppearanceID, illusionID);
end

function ItemUtil.TransformItemIDsToItems(itemIDs)
	local items = {};
	for index, itemID in ipairs(itemIDs) do
		table.insert(items, Item:CreateFromItemID(itemID));
	end
	return items;
end

function ItemUtil.TransformItemLocationsToItems(itemLocations)
	local items = {};
	for index, itemLocation in ipairs(itemLocations) do
		table.insert(items, Item:CreateFromItemLocation(itemLocation));
	end
	return items;
end

function ItemUtil.TransformItemGUIDsToItems(itemGUIDs)
	local items = {};
	for index, itemGUID in ipairs(itemGUIDs) do
		local item = Item:CreateFromItemGUID(itemGUID);
		table.insert(items, item);
	end
	return items;
end

function ItemUtil.TransformItemLocationItemsToGUIDItems(itemLocations)
	local items = {};
	for index, itemLocation in ipairs(itemLocations) do
		table.insert(items, Item:CreateFromItemLocation(itemLocation));
	end
	return items;
end

function ItemUtil.GetValidatedItemLocation(equipSlot)
	if equipSlot then
		local itemLocation = ItemLocation:CreateFromEquipmentSlot(equipSlot);
		if itemLocation:IsValid() then
			return itemLocation;
		end
	end

	return nil;
end

function ItemUtil.GetEmptyEquipSlotTooltipForSlotName(equipSlotName)
	if equipSlotName then
		return _G[strupper(equipSlotName)];
	end

	return nil;
end

function ItemUtil.GetEmptyEquipSlotTooltip(equipSlot)
	if equipSlot then
		local _, _, _, slotName = C_PaperDollInfo.GetInventorySlotInfoForInvSlot(equipSlot);
		return ItemUtil.GetEmptyEquipSlotTooltipForSlotName(slotName);
	end

	return nil;
end

function ItemUtil.DisplayEquipSlotTooltip(frame, tooltip, equipSlot, suppressComparison, checkRelic)
	if suppressComparison then
		GameTooltip_SuppressAutomaticCompareItem(tooltip);
	end

	local hasItem, hasCooldown, repairCost = tooltip:SetInventoryItem("player", equipSlot);
	if not hasItem then
		-- This SetOwner is needed because calling SetInventoryItem now hides tooltip if there is no item
		tooltip:SetOwner(frame, "ANCHOR_RIGHT");

		local asRelic = checkRelic and UnitHasRelicSlot("player");
		if asRelic then
			tooltip:SetText(RELICSLOT);
		else
			local text = ItemUtil.GetEmptyEquipSlotTooltip(equipSlot);
			tooltip:SetText(text);
			tooltip:Show();
		end
	end
end

function ItemUtil.GetEquipSlotTexture(equipSlot)
	-- First try to look up the equipped item's texture from the equipped item in the slot
	-- If there's no equipment there, then use the paper doll slot texture for an empty slot
	-- If this cooldown item doesn't refer to equipment, don't return a texture.
	if equipSlot then
		local itemLocation = ItemUtil.GetValidatedItemLocation(equipSlot);
		if itemLocation then
			local icon = C_Item.GetItemIcon(itemLocation);
			return icon;
		end

		local _, icon = C_PaperDollInfo.GetInventorySlotInfoForInvSlot(equipSlot);
		return icon;
	end

	return nil;
end

ItemTransmogInfoMixin = {};

function ItemTransmogInfoMixin:Init(appearanceID, secondaryAppearanceID, illusionID)
	self.appearanceID = appearanceID;
	self.secondaryAppearanceID = secondaryAppearanceID or Constants.Transmog.NoTransmogID;
	self.illusionID = illusionID or Constants.Transmog.NoTransmogID;
end

function ItemTransmogInfoMixin:IsEqual(itemTransmogInfo)
	if not itemTransmogInfo then
		return false;
	end
	return self.appearanceID == itemTransmogInfo.appearanceID and self.secondaryAppearanceID == itemTransmogInfo.secondaryAppearanceID and self.illusionID == itemTransmogInfo.illusionID;
end

function ItemTransmogInfoMixin:Clear()
	self.appearanceID = Constants.Transmog.NoTransmogID;
	self.secondaryAppearanceID = Constants.Transmog.NoTransmogID;
	self.illusionID = Constants.Transmog.NoTransmogID;
end

-- There is no slot info in ItemTransmogInfo so the following 3 MainHand functions must be used with correct itemTransmogInfo at call site
function ItemTransmogInfoMixin:ConfigureSecondaryForMainHand(isLegionArtifact)
	if isLegionArtifact then
		self.secondaryAppearanceID = Constants.Transmog.MainHandTransmogIsPairedWeapon;
	else
		self.secondaryAppearanceID = Constants.Transmog.MainHandTransmogIsIndividualWeapon;
	end
end

function ItemTransmogInfoMixin:IsMainHandIndividualWeapon()
	return self.secondaryAppearanceID == Constants.Transmog.MainHandTransmogIsIndividualWeapon;
end

function ItemTransmogInfoMixin:IsMainHandPairedWeapon()
	-- paired weapon can be value Constants.Transmog.MainHandTransmogIsPairedWeapon or greater
	return not self:IsMainHandIndividualWeapon();
end
