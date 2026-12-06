-- Backport of ShowCharacterFrameIfMatchesContext from _forever_'s
-- Blizzard_UIPanels_Game/Camelot/CharacterFrame.lua.
--
-- Differences from the _forever_ source:
--   - It opens the stock character frame through the stock ToggleCharacter.

function ShowCharacterFrameIfMatchesContext()
	if CharacterFrame:IsShown() then
		return;
	end

	local count = 0;
	for i = 1, NUM_INVSLOTS do
		if ItemButtonUtil.GetItemContextMatchResultForPaperDollFrame(i) == ItemButtonUtil.ItemContextMatchResult.Match then
			ToggleCharacter("PaperDollFrame");
			return;
		end
	end
end
