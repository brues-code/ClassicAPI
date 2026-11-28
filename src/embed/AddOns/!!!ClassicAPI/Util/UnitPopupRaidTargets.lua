-- Raid target icons in the unit menus when you are not in a group.
--
-- UnitPopup_HideButtons (FrameXML UnitPopup.lua) hides every RAID_TARGET_
-- entry -- the "Target Icon" submenu of the self / party / player menus, and
-- the icon list that is an NPC's whole menu -- unless you are in a party and
-- are its leader or an assistant. That rule is from when marks only existed
-- in a group. SetRaidTarget now marks locally out of a group
-- (src/unit/RaidTargetSet.cpp), so out of a group this post-hook shows them
-- again. Current clients show the submenu with no group test at all.
--
-- In a group, the leader / assistant rule stays: the server ignores marks
-- from other members. The enemy-player rule also stays (noRaidMarks in the
-- client's UnitPopup.lua; it reads "target", not the menu's unit), because
-- SetRaidTarget would refuse that mark.
--
-- Turtle's FrameXML keeps the shown flags per menu level
-- (UnitPopupShown[UIDROPDOWNMENU_MENU_LEVEL][index]); stock 1.12.1's keeps
-- one flat list (UnitPopupShown[index]). The flags are written in whichever
-- layout the client has.
--
-- Every unit menu runs UnitPopup_HideButtons, so this covers the stock frames
-- and ClassicAPI_ToggleUnitMenu (Util/SecureUnitMenu.lua) alike.

local function HiddenForEnemyPlayer(which)
	if which == "SELF" then
		return false;
	end
	return UnitExists("target") and UnitIsPlayer("target")
		and not UnitCanCooperate("player", "target") and not UnitIsUnit("target", "player");
end

hooksecurefunc("UnitPopup_HideButtons", function()
	if IsInGroup() then
		return;
	end
	local shownFlags = UnitPopupShown[UIDROPDOWNMENU_MENU_LEVEL];
	if type(shownFlags) ~= "table" then
		shownFlags = UnitPopupShown;
	end
	local dropdownMenu = _G[UIDROPDOWNMENU_INIT_MENU];
	local menu = dropdownMenu and UnitPopupMenus[dropdownMenu.which];
	if not menu then
		return;
	end
	local shown = HiddenForEnemyPlayer(dropdownMenu.which) and 0 or 1;
	for index, value in ipairs(menu) do
		if strsub(value, 1, 12) == "RAID_TARGET_" then
			shownFlags[index] = shown;
		end
	end
end);
