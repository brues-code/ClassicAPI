-- The Settings window's Console Variables page: every cvar that ClassicAPI
-- adds (C_APIDocumentation.GetCVars), with its value now, its default and what
-- it does. Retail has no such page.
--
-- It changes a value only back to its default. The other ClassicAPI pages
-- have a control for most of these cvars, with the choices and the limits that
-- a plain text box would not have.
--
-- The description is the cvar's own help text. That text is retail's, word for
-- word, so a cvar that has none on retail has none here; DESCRIPTIONS fills in
-- for those, with the tooltip of the cvar's control where it has one.

local DOCS_URL = "https://brues-code.github.io/ClassicAPI/#/CVars/c/";

-- Not a setting: the client writes the last character played here. It never
-- counts as changed, so no reset and no copied list has it.
local LAST_CHARACTER_CVAR = "lastCharacterGuid";

local DESCRIPTIONS = {
	backpackAutosortDisabled = CLASSICAPI_IGNORE_BACKPACK_TOOLTIP,
	bankAutosortDisabled = CLASSICAPI_IGNORE_BANK_TOOLTIP,
	cameraIndirectOffset = CLASSICAPI_CAMERA_INDIRECT_OFFSET_TOOLTIP,
	cameraIndirectVisibility = CLASSICAPI_CAMERA_INDIRECT_VISIBILITY_TOOLTIP,
	SoftTargetTooltipDurationMs = CLASSICAPI_TOOLTIP_DURATION_TOOLTIP,
	SoftTargetTooltipEnemy = CLASSICAPI_TOOLTIP_ENEMY_TOOLTIP,
	SoftTargetTooltipFriend = CLASSICAPI_TOOLTIP_FRIEND_TOOLTIP,
	SoftTargetTooltipInteract = CLASSICAPI_TOOLTIP_INTERACT_TOOLTIP,
	SoftTargetTooltipLocked = CLASSICAPI_TOOLTIP_TARGET_TOOLTIP,
	SoftTargetWorldtextFarDist = CLASSICAPI_CVAR_WORLDTEXT_FAR_DIST,
	SoftTargetWorldtextNearDist = CLASSICAPI_CVAR_WORLDTEXT_NEAR_DIST,
	SoftTargetWorldtextNearScale = CLASSICAPI_CVAR_WORLDTEXT_NEAR_SCALE,
	SoftTargetWorldtextSize = CLASSICAPI_CVAR_WORLDTEXT_SIZE,
	sortBagsRightToLeft = CLASSICAPI_SORT_BAGS_RIGHT_TO_LEFT_TOOLTIP,
	test_cameraHeadMovementDeadZone = CLASSICAPI_CAMERA_HEAD_MOVEMENT_DEAD_ZONE_TOOLTIP,
	test_cameraHeadMovementFirstPersonDampRate = CLASSICAPI_CAMERA_HEAD_MOVEMENT_FIRST_PERSON_SPEED_TOOLTIP,
	test_cameraHeadMovementMovingDampRate = CLASSICAPI_CAMERA_HEAD_MOVEMENT_MOVING_SPEED_TOOLTIP,
	test_cameraHeadMovementMovingStrength = CLASSICAPI_CAMERA_HEAD_MOVEMENT_MOVING_STRENGTH_TOOLTIP,
	test_cameraHeadMovementRangeScale = CLASSICAPI_CAMERA_HEAD_MOVEMENT_RANGE_TOOLTIP,
	test_cameraHeadMovementStandingDampRate = CLASSICAPI_CAMERA_HEAD_MOVEMENT_STANDING_SPEED_TOOLTIP,
	test_cameraHeadMovementStandingStrength = CLASSICAPI_CAMERA_HEAD_MOVEMENT_STANDING_STRENGTH_TOOLTIP,
	test_cameraHeadMovementStrength = CLASSICAPI_CAMERA_HEAD_MOVEMENT_STRENGTH_TOOLTIP,
	test_cameraOverShoulder = CLASSICAPI_CAMERA_OVER_SHOULDER_TOOLTIP,
	test_cameraTargetFocusEnemyEnable = CLASSICAPI_CAMERA_FOCUS_ENEMY_TOOLTIP,
	test_cameraTargetFocusEnemyStrengthPitch = CLASSICAPI_CAMERA_FOCUS_ENEMY_TOOLTIP.." "..CLASSICAPI_CAMERA_FOCUS_PITCH_TOOLTIP,
	test_cameraTargetFocusEnemyStrengthYaw = CLASSICAPI_CAMERA_FOCUS_ENEMY_TOOLTIP.." "..CLASSICAPI_CAMERA_FOCUS_YAW_TOOLTIP,
	test_cameraTargetFocusInteractEnable = CLASSICAPI_CAMERA_FOCUS_INTERACT_TOOLTIP,
	test_cameraTargetFocusInteractStrengthPitch = CLASSICAPI_CAMERA_FOCUS_INTERACT_TOOLTIP.." "..CLASSICAPI_CAMERA_FOCUS_PITCH_TOOLTIP,
	test_cameraTargetFocusInteractStrengthYaw = CLASSICAPI_CAMERA_FOCUS_INTERACT_TOOLTIP.." "..CLASSICAPI_CAMERA_FOCUS_YAW_TOOLTIP,
	ttsSpeed = CLASSICAPI_CVAR_TTS_SPEED,
	ttsVoice = CLASSICAPI_CVAR_TTS_VOICE,
	ttsVolume = CLASSICAPI_CVAR_TTS_VOLUME,
};
for slot = 1, 4 do
	DESCRIPTIONS["bagSlotFlags"..slot] = CLASSICAPI_CVAR_BAG_SLOT_FLAGS:format(slot);
end
for slot = 1, 6 do
	DESCRIPTIONS["bankBagSlotFlags"..slot] = CLASSICAPI_CVAR_BANK_BAG_SLOT_FLAGS:format(slot);
end

-- ---------------------------------------------------------------------------
-- The cvars
-- ---------------------------------------------------------------------------

local function StackTypeText(mask)
	local names = {};
	if bit.band(mask, bit.lshift(1, Enum.NamePlateStackType.Enemy - 1)) ~= 0 then
		table.insert(names, UNIT_NAMEPLATES_STACK_ENEMY_UNITS);
	end
	if bit.band(mask, bit.lshift(1, Enum.NamePlateStackType.Friendly - 1)) ~= 0 then
		table.insert(names, UNIT_NAMEPLATES_STACK_FRIENDLY_UNITS);
	end
	return #names > 0 and table.concat(names, ", ") or UNIT_NAMEPLATES_STACK_NONE;
end

-- The one cvar whose value is a bit array (C_CVar.GetCVarBitfield), which
-- reads as a control character and letters.
local STACKING_CVAR = "nameplateStackingTypes";

local function ValueText(entry)
	if entry.name == STACKING_CVAR then
		return StackTypeText(Settings.GetCVarMask(STACKING_CVAR, Enum.NamePlateStackType));
	end
	return entry.value ~= "" and entry.value or CLASSICAPI_CVAR_EMPTY;
end

local function DefaultText(entry)
	if entry.name == STACKING_CVAR then
		return StackTypeText(CVarCallbackRegistry:GetCVarBitfieldDefault(STACKING_CVAR));
	end
	return entry.default ~= "" and entry.default or CLASSICAPI_CVAR_EMPTY;
end

-- A slider writes "1" where the default is "1.000000", so two numbers compare
-- as numbers.
local function IsDefault(entry)
	if entry.value == entry.default then
		return true;
	end
	local value = tonumber(entry.value);
	return value ~= nil and value == tonumber(entry.default);
end

local function CreateEntries()
	local entries = {};
	for _, cvar in ipairs(C_APIDocumentation.GetCVars()) do
		local help = cvar.Help or DESCRIPTIONS[cvar.Name] or "";
		table.insert(entries, {
			name = cvar.Name,
			default = cvar.Default,
			character = cvar.Character,
			help = help,
			searchText = (cvar.Name.." "..help):lower(),
		});
	end
	return entries;
end

local function UpdateEntry(entry)
	entry.value = GetCVar(entry.name) or "";
	entry.changed = entry.name ~= LAST_CHARACTER_CVAR and not IsDefault(entry);
	entry.valueText = ValueText(entry);
	entry.defaultText = DefaultText(entry);
end

-- One cvar that refuses its default must not keep the rest of a reset from
-- running.
local function ResetEntry(entry)
	securecallfunction(SetCVar, entry.name, entry.default);
end

local function CopyText(text, message)
	local copied = CopyToClipboard(text) > 0;
	SettingsPanel:SetOutputText(copied and message or CLASSICAPI_CVAR_COPY_FAILED);
end

-- ---------------------------------------------------------------------------
-- A row
-- ---------------------------------------------------------------------------

ClassicAPICVarRowMixin = {};

function ClassicAPICVarRowMixin:Init(entry)
	self.Name:SetText(entry.name);
	self.Value:SetText(entry.valueText);
	self.Default:SetText(entry.defaultText);
	self.Character:SetText(entry.character and YES or "");

	local color = entry.changed and GREEN_FONT_COLOR or HIGHLIGHT_FONT_COLOR;
	self.Name:SetTextColor(color.r, color.g, color.b);
	self.Value:SetTextColor(color.r, color.g, color.b);

	self:UpdateSelected();
end

function ClassicAPICVarRowMixin:UpdateSelected()
	self.SelectedHighlight:SetShown(self:GetElementData() == ClassicAPICVarBrowser.selected);
end

function ClassicAPICVarRowMixin:OnClick()
	PlaySound(SOUNDKIT.IG_MAINMENU_OPTION_CHECKBOX_ON);
	ClassicAPICVarBrowser:Select(self:GetElementData());
end

-- ---------------------------------------------------------------------------
-- The page
-- ---------------------------------------------------------------------------

ClassicAPICVarBrowserMixin = {};

function ClassicAPICVarBrowserMixin:OnLoad()
	self.searchText = "";

	self.Title:SetText(CLASSICAPI_CVARS);
	self.NameHeader:SetText(NAME);
	self.ValueHeader:SetText(CLASSICAPI_CVAR_VALUE);
	self.DefaultHeader:SetText(CLASSICAPI_CVAR_DEFAULT);
	self.CharacterHeader:SetText(CLASSICAPI_CVAR_PER_CHARACTER);
	self.EmptyText:SetText(SETTINGS_SEARCH_NOTHING_FOUND);

	local view = CreateScrollBoxListLinearView();
	view:SetElementInitializer("ClassicAPICVarRowTemplate", function(row, entry)
		row:Init(entry);
	end);
	ScrollUtil.InitScrollBoxListWithScrollBar(self.ScrollBox, self.ScrollBar, view);

	self.SearchBox:HookScript("OnTextChanged", function(searchBox)
		local text = searchBox:GetText():lower();
		if text ~= self.searchText then
			self.searchText = text;
			self:UpdateList(ScrollBoxConstants.DiscardScrollPosition);
		end
	end);

	self.OnlyChanged.Label:SetText(CLASSICAPI_CVAR_ONLY_CHANGED);
	self.OnlyChanged:SetScript("OnClick", function()
		PlaySound(SOUNDKIT.IG_MAINMENU_OPTION_CHECKBOX_ON);
		self:UpdateList(ScrollBoxConstants.DiscardScrollPosition);
	end);

	self.CopyChangedButton:SetText(CLASSICAPI_CVAR_COPY_CHANGED);
	self.CopyChangedButton:SetScript("OnClick", function()
		self:CopyChanged();
	end);
	self.ResetAllButton:SetText(CLASSICAPI_CVAR_RESET_ALL);
	self.ResetAllButton:SetScript("OnClick", function()
		StaticPopup_Show("CLASSICAPI_RESET_CVARS", self.numChanged);
	end);

	self.Details.ResetButton:SetText(RESET);
	self.Details.ResetButton:SetScript("OnClick", function()
		ResetEntry(self.selected);
		self:Refresh();
	end);
	self.Details.CopyLinkButton:SetText(CLASSICAPI_CVAR_COPY_LINK);
	self.Details.CopyLinkButton:SetScript("OnClick", function()
		CopyText(DOCS_URL..self.selected.name, CLASSICAPI_CVAR_LINK_COPIED);
	end);
end

function ClassicAPICVarBrowserMixin:OnShow()
	CVarCallbackRegistry:RegisterCallbackForAllCVarUpdates(self.OnCVarChanged, self);
	self:Refresh();
end

function ClassicAPICVarBrowserMixin:OnHide()
	CVarCallbackRegistry:UnregisterCallback(CVarCallbackRegistry.Event.OnCVarChanged, self);
	self:SetScript("OnUpdate", nil);
	SettingsPanel:ClearOutputText();
end

-- A reset changes many cvars in one frame, each with a callback of its own.
function ClassicAPICVarBrowserMixin:OnCVarChanged()
	self:SetScript("OnUpdate", self.Refresh);
end

function ClassicAPICVarBrowserMixin:Refresh()
	self:SetScript("OnUpdate", nil);

	if not self.entries then
		self.entries = CreateEntries();
	end

	self.numChanged = 0;
	for _, entry in ipairs(self.entries) do
		UpdateEntry(entry);
		if entry.changed then
			self.numChanged = self.numChanged + 1;
		end
	end
	self.CopyChangedButton:SetEnabled(self.numChanged > 0);
	self.ResetAllButton:SetEnabled(self.numChanged > 0);

	self:UpdateList(ScrollBoxConstants.RetainScrollPosition);
	self:UpdateDetails();
end

function ClassicAPICVarBrowserMixin:UpdateList(retainScrollPosition)
	if not self.entries then
		return;
	end

	local onlyChanged = self.OnlyChanged:GetChecked();
	local shown = {};
	for _, entry in ipairs(self.entries) do
		if (entry.changed or not onlyChanged) and entry.searchText:find(self.searchText, 1, true) then
			table.insert(shown, entry);
		end
	end
	self.ScrollBox:SetDataProvider(CreateDataProvider(shown), retainScrollPosition);
	self.EmptyText:SetShown(#shown == 0);
end

function ClassicAPICVarBrowserMixin:Select(entry)
	self.selected = entry;
	self.ScrollBox:ForEachFrame(function(row)
		row:UpdateSelected();
	end);
	self:UpdateDetails();
end

function ClassicAPICVarBrowserMixin:UpdateDetails()
	local entry = self.selected;
	local details = self.Details;
	details.ResetButton:SetShown(entry ~= nil);
	details.CopyLinkButton:SetShown(entry ~= nil);
	if not entry then
		details.Name:SetText(CLASSICAPI_CVAR_SELECT);
		return;
	end

	details.Name:SetText(entry.name);
	details.Values:SetText(CLASSICAPI_CVAR_VALUES:format(entry.valueText, entry.defaultText));
	details.Help:SetText(entry.help);
	details.ResetButton:SetEnabled(entry.changed);
end

function ClassicAPICVarBrowserMixin:CopyChanged()
	local lines = { "ClassicAPI "..CLASSIC_API_VERSION };
	for _, entry in ipairs(self.entries) do
		if entry.changed then
			table.insert(lines, ("%s = %s (default %s)"):format(entry.name, entry.valueText, entry.defaultText));
		end
	end
	CopyText(table.concat(lines, "\n"), CLASSICAPI_CVAR_CHANGED_COPIED:format(self.numChanged));
end

function ClassicAPICVarBrowserMixin:ResetAll()
	for _, entry in ipairs(self.entries) do
		if entry.changed then
			ResetEntry(entry);
		end
	end
	self:Refresh();
end

StaticPopupDialogs["CLASSICAPI_RESET_CVARS"] = {
	text = CLASSICAPI_CVAR_RESET_ALL_CONFIRM,
	button1 = RESET,
	button2 = CANCEL,
	OnAccept = function()
		ClassicAPICVarBrowser:ResetAll();
	end,
	hideOnEscape = 1,
	whileDead = 1,
	timeout = 0,
};

SettingsRegistrar:AddRegistrant(function()
	local category = Settings.RegisterCanvasLayoutCategory(ClassicAPICVarBrowser, CLASSICAPI_CVARS);
	Settings.RegisterCategory(category);
end);
