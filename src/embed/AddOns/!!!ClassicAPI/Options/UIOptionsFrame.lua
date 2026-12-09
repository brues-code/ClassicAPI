-- The autoLootDefault checkbox on the client's own Controls page of the
-- Interface Options (UIOptionsFrame), right below Auto Self Cast.
--
-- The page builds itself from the client's UIOptionsFrame.xml/lua:
-- `UIOptionsFrameCheckButtons` maps a global string name to an index and a
-- cvar (or a uvar, or a func), and `UIOptionsFrameCheckButton<index>` is the
-- checkbutton with `UIOptionsFrameCheckButton<index>Text` beside it. The page
-- loads the table on show (text from that global, checked from the cvar,
-- tooltip from OPTION_TOOLTIP_<name>) and saves it on hide (each cvar from
-- its checked state), so one table entry plus the two frames is all a new
-- option needs. The cvar is the one the DLL registered; the page's own
-- on-hide save writes it exactly as the Settings window does.
--
-- Clients whose Controls page has Auto Self Cast (index 61, under the Block
-- Trades box at 14) get the row; a stock 1.12 page has no index 61, so this
-- file does nothing there.

if not UIOptionsFrameCheckButtons then
	return;
end

local autoSelfCast = getglobal("UIOptionsFrameCheckButton61");
if not autoSelfCast then
	return;
end

local AUTO_LOOT_INDEX = 70;

-- The page derives each tooltip as OPTION_TOOLTIP_<entry name>.
OPTION_TOOLTIP_CLASSICAPI_AUTO_LOOT = CLASSICAPI_AUTO_LOOT_TOOLTIP;

UIOptionsFrameCheckButtons["CLASSICAPI_AUTO_LOOT"] = {
	index = AUTO_LOOT_INDEX,
	cvar = "autoLootDefault",
};

local button = CreateFrame("CheckButton", "UIOptionsFrameCheckButton"..AUTO_LOOT_INDEX, autoSelfCast:GetParent(), "UIOptionsCheckButtonTemplate");
button:SetPoint("TOP", autoSelfCast, "BOTTOM", 0, 0);
