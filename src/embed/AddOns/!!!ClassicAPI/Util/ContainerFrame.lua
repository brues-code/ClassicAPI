-- Backport of the bag-count globals and OpenAllBagsMatchingContext from
-- retail's Blizzard_UIPanels_Game/Mainline/ContainerFrame.lua.
--
-- Differences from the retail source:
--   - NUM_TOTAL_BAG_FRAMES is NUM_BAG_FRAMES: there is no reagent bag.
--   - ContainerFrame_GetContainerNumSlots gives the backpack no extra slots.
--     Retail counts 4 more for an account without an authenticator; here
--     the backpack's size does not depend on the account.
--   - OpenAllBagsMatchingContext opens the bags through the stock OpenBag and
--     does not record the frame that opened them: the stock CloseAllBags
--     takes no frame and closes every bag.

NUM_TOTAL_BAG_FRAMES = NUM_BAG_FRAMES;

function ContainerFrame_GetContainerNumSlots(bagId)
	if bagId == KEYRING_CONTAINER then
		local keyRingSize = GetKeyRingSize();
		return keyRingSize, keyRingSize;
	end

	local currentNumSlots = C_Container.GetContainerNumSlots(bagId);
	local maxNumSlots = currentNumSlots;

	return maxNumSlots, currentNumSlots;
end

function OpenAllBagsMatchingContext(frame)
	local count = 0;
	for i = 0, NUM_TOTAL_BAG_FRAMES do
		if ItemButtonUtil.GetItemContextMatchResultForContainer(i) == ItemButtonUtil.ItemContextMatchResult.Match then
			if not IsBagOpen(i) then
				OpenBag(i);
				count = count + 1;
			end
		end
	end

	if (C_ActionBar.ShouldShowKeyring())  then
		if ItemButtonUtil.GetItemContextMatchResultForContainer(KEYRING_CONTAINER) == ItemButtonUtil.ItemContextMatchResult.Match then
			if not IsBagOpen(KEYRING_CONTAINER) then
				OpenBag(KEYRING_CONTAINER);
				count = count + 1;
			end
		end
	end

	return count;
end
