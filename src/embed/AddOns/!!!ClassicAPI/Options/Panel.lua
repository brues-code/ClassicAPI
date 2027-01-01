-- ClassicAPI's own pages in the Settings window, one for each feature, at the
-- top of the window's first tab. Every cvar that ClassicAPI registers has a
-- control here, and so do the player cache and ClassicAPI's key bindings.
--
-- The pages are built the way retail builds its own game settings: each one
-- is a vertical layout of Settings controls, so the window's search finds
-- them, registered as a game category. They have no group, so the list shows
-- no group header above them, and their group comes first, so the window
-- opens on the first of them.
-- A cvar that the window shows as it is gets a cvar setting. A cvar whose
-- value the control reads another way (the soft-target enable cvars, a choice
-- of numbers) gets a proxy setting, as retail does for the same cvars. A
-- setting that takes any number gets ClassicAPI's number box
-- (Options\Controls.lua).
--
-- The settings write when the player uses a control, as retail's cvar settings
-- do, and Defaults puts back each cvar's default. A key binding changes at
-- once and is saved when the window closes.
--
-- The pages are registered once the client has loaded its variables and
-- bindings (SettingsRegistrar), as retail registers its own.
--
-- Every string is a global: the client's own, or one from locales\enUS.lua -
-- retail's GlobalStrings key where retail has the string
-- (ENABLE_INTERACT_TEXT and the like), a CLASSICAPI_ one where it does not.

-- A soft-target enable cvar (Enum.SoftTargetEnableFlags) as retail's Combat
-- and Controls pages show it: ticked is Any, unticked is `offValue`. Retail's
-- Action Targeting and Interact Key boxes untick to Gamepad, so the gamepad
-- keeps them. Retail has no Friend box; it unticks to None, as retail's
-- gamepad mode leaves friend soft targeting off.
local function RegisterSoftTargetSetting(category, variable, cvar, name, offValue)
	local function GetValue()
		return tonumber(GetCVar(cvar)) == Enum.SoftTargetEnableFlags.Any;
	end
	local function SetValue(value)
		SetCVar(cvar, tostring(value and Enum.SoftTargetEnableFlags.Any or offValue));
	end
	local defaultValue = false;
	return Settings.RegisterProxySetting(category, variable, Settings.VarType.Boolean, name, defaultValue, GetValue, SetValue);
end

local function AddHeader(layout, text)
	layout:AddInitializer(CreateSettingsListSectionHeaderInitializer(text));
end

local function AddCVarCheckbox(category, cvar, name, tooltip)
	local _, initializer = Settings.SetupCVarCheckbox(category, cvar, name, tooltip);
	return initializer;
end

local function AddNumberBox(category, cvar, name, tooltip)
	local setting = Settings.RegisterCVarSetting(category, cvar, Settings.VarType.Number, name);
	local initializer = Settings.CreateControlInitializer("ClassicAPISettingsNumberBoxControlTemplate", setting, nil, tooltip);
	SettingsPanel:GetLayout(category):AddInitializer(initializer);
	return initializer;
end

-- `choices` is a list of { value, text }, or a function that returns one.
local function AddDropdown(category, cvar, name, tooltip, choices)
	local function GetOptions()
		local container = Settings.CreateControlTextContainer();
		local list = type(choices) == "function" and choices() or choices;
		for _, choice in ipairs(list) do
			container:Add(choice[1], choice[2]);
		end
		return container:GetData();
	end
	local _, initializer = Settings.SetupCVarDropdown(category, cvar, Settings.VarType.Number, GetOptions, name, tooltip);
	return initializer;
end

local function FormatHundredths(value)
	return string.format("%.2f", value);
end

local function FormatYards(value)
	return string.format(CLASSICAPI_YARDS_FORMAT, value);
end

local function FormatPercent(value)
	return FormatPercentage(value, true);
end

local function AddSlider(category, cvar, name, tooltip, minValue, maxValue, step, formatter)
	local options = Settings.CreateSliderOptions(minValue, maxValue, step);
	options:SetLabelFormatter(MinimalSliderWithSteppersMixin.Label.Right, formatter);
	local _, initializer = Settings.SetupCVarSlider(category, cvar, options, name, tooltip);
	return initializer;
end

local function AddKeybinding(layout, action)
	local bindingIndex = C_KeyBindings.GetBindingIndex(action);
	local initializer = CreateKeybindingEntryInitializer(bindingIndex, true);
	initializer:AddSearchTags(GetBindingName(action));
	layout:AddInitializer(initializer);
	return initializer;
end

local ARC_CHOICES = {
	{ 0, CLASSICAPI_DIRECTION_FRONT },
	{ 1, CLASSICAPI_DIRECTION_CONE },
	{ 2, CLASSICAPI_DIRECTION_ANY },
};

local FORCE_CHOICES = {
	{ 0, CLASSICAPI_LOOSE_TARGET_FOLLOWS_NONE },
	{ 1, CLASSICAPI_LOOSE_TARGET_FOLLOWS_ENEMY },
	{ 2, CLASSICAPI_LOOSE_TARGET_FOLLOWS_FRIEND },
};

local WITH_LOCKED_CHOICES = {
	{ 0, CLASSICAPI_CHOICE_OFF },
	{ 1, CLASSICAPI_CHOICE_ON },
	{ 2, CLASSICAPI_KEEP_ACTION_TARGETING_ALWAYS },
};

local MATCH_LOCKED_CHOICES = {
	{ 0, CLASSICAPI_CHOICE_OFF },
	{ 1, CLASSICAPI_PREFER_YOUR_TARGET_CHOSEN },
	{ 2, CLASSICAPI_PREFER_YOUR_TARGET_SPELLS },
};

local COMBAT_LOCK_CHOICES = {
	{ 0, CLASSICAPI_CHOICE_OFF },
	{ 1, CLASSICAPI_COMBAT_LOCK_IN_COMBAT },
	{ 2, CLASSICAPI_COMBAT_LOCK_ATTACKING },
};

local PVP_PRIORITY_CHOICES = {
	{ 0, CLASSICAPI_CHOICE_OFF },
	{ 1, CLASSICAPI_PVP_PRIORITY_PLAYERS_BOSSES },
	{ 2, CLASSICAPI_PVP_PRIORITY_ALL },
	{ 3, CLASSICAPI_PVP_PRIORITY_PLAYERS },
};

local ANY_ON_SCREEN_CHOICES = {
	{ 0, CLASSICAPI_CHOICE_OFF },
	{ 1, CLASSICAPI_TAB_ANY_IGNORE_COMBAT },
	{ 2, CLASSICAPI_TAB_ANY_OUT_OF_RANGE },
};

-- ---------------------------------------------------------------------------
-- Interact Key
-- ---------------------------------------------------------------------------

local function RegisterInteractKey()
	local category, layout = Settings.RegisterVerticalLayoutCategory(CLASSICAPI_INTERACT_KEY);
	Settings.RegisterCategory(category);

	Settings.CreateCheckbox(category, RegisterSoftTargetSetting(category, "PROXY_ENABLE_INTERACT", "SoftTargetInteract", ENABLE_INTERACT_TEXT, Enum.SoftTargetEnableFlags.Gamepad), OPTION_TOOLTIP_ENABLE_INTERACT);
	AddKeybinding(layout, "INTERACTTARGET");
	AddKeybinding(layout, "INTERACTMOUSEOVER");
	AddDropdown(category, "SoftTargetInteractArc", CLASSICAPI_INTERACT_DIRECTION, CLASSICAPI_INTERACT_DIRECTION_TOOLTIP, ARC_CHOICES);
	AddNumberBox(category, "SoftTargetInteractRange", CLASSICAPI_INTERACT_RANGE, CLASSICAPI_RANGE_TOOLTIP);
	AddCVarCheckbox(category, "SoftTargetInteractRangeIsHard", CLASSICAPI_STRICT_INTERACT_RANGE, CLASSICAPI_STRICT_INTERACT_RANGE_TOOLTIP);

	AddCVarCheckbox(category, "SoftTargetIconInteract", CLASSICAPI_INTERACT_ICON, CLASSICAPI_INTERACT_ICON_TOOLTIP);
	AddCVarCheckbox(category, "SoftTargetNameplateInteract", CLASSICAPI_ALWAYS_SHOW_NAMEPLATE, CLASSICAPI_INTERACT_NAMEPLATE_TOOLTIP);

	-- Retail's "Show Target Tooltip" (Accessibility): one box for the enemy and interact tooltips.
	do
		local function GetValue()
			return C_CVar.GetCVarBool("SoftTargetTooltipEnemy") and C_CVar.GetCVarBool("SoftTargetTooltipInteract");
		end

		local function SetValue(value)
			SetCVar("SoftTargetTooltipEnemy", value and "1" or "0");
			SetCVar("SoftTargetTooltipInteract", value and "1" or "0");
		end

		local setting = Settings.RegisterProxySetting(category, "PROXY_TARGET_TOOLTIP",
			Settings.VarType.Boolean, TARGET_TOOLTIP_OPTION, false, GetValue, SetValue);
		Settings.CreateCheckbox(category, setting, OPTION_TOOLTIP_TARGET_TOOLTIP);
	end

	AddHeader(layout, CLASSICAPI_ALL_SOFT_TARGET_ICONS);
	AddCVarCheckbox(category, "SoftTargetLowPriorityIcons", CLASSICAPI_LOW_PRIORITY_ICONS, CLASSICAPI_LOW_PRIORITY_ICONS_TOOLTIP);
	AddNumberBox(category, "SoftTargetNameplateSize", CLASSICAPI_ICON_SIZE, CLASSICAPI_ICON_SIZE_TOOLTIP);
end

-- ---------------------------------------------------------------------------
-- Action Targeting
-- ---------------------------------------------------------------------------

local function RegisterActionTargeting()
	local category, layout = Settings.RegisterVerticalLayoutCategory(CLASSICAPI_ACTION_TARGETING);
	Settings.RegisterCategory(category);

	AddHeader(layout, CLASSICAPI_ENEMIES);
	Settings.CreateCheckbox(category, RegisterSoftTargetSetting(category, "PROXY_ACTION_TARGETING", "SoftTargetEnemy", ACTION_TARGETING_OPTION, Enum.SoftTargetEnableFlags.Gamepad), OPTION_TOOLTIP_ACTION_TARGETING);
	AddDropdown(category, "SoftTargetEnemyArc", CLASSICAPI_ENEMY_DIRECTION, CLASSICAPI_UNIT_DIRECTION_TOOLTIP, ARC_CHOICES);
	AddNumberBox(category, "SoftTargetEnemyRange", CLASSICAPI_ENEMY_RANGE, CLASSICAPI_RANGE_TOOLTIP);
	AddCVarCheckbox(category, "SoftTargetIconEnemy", CLASSICAPI_ENEMY_ICON, CLASSICAPI_ENEMY_ICON_TOOLTIP);
	AddCVarCheckbox(category, "SoftTargetNameplateEnemy", CLASSICAPI_ALWAYS_SHOW_NAMEPLATE, CLASSICAPI_ENEMY_NAMEPLATE_TOOLTIP);

	AddHeader(layout, CLASSICAPI_FRIENDS);
	Settings.CreateCheckbox(category, RegisterSoftTargetSetting(category, "PROXY_FRIEND_TARGETING", "SoftTargetFriend", CLASSICAPI_FRIEND_TARGETING, Enum.SoftTargetEnableFlags.None), CLASSICAPI_FRIEND_TARGETING_TOOLTIP);
	AddDropdown(category, "SoftTargetFriendArc", CLASSICAPI_FRIEND_DIRECTION, CLASSICAPI_UNIT_DIRECTION_TOOLTIP, ARC_CHOICES);
	AddNumberBox(category, "SoftTargetFriendRange", CLASSICAPI_FRIEND_RANGE, CLASSICAPI_RANGE_TOOLTIP);
	AddCVarCheckbox(category, "SoftTargetIconFriend", CLASSICAPI_FRIEND_ICON, CLASSICAPI_FRIEND_ICON_TOOLTIP);
	AddCVarCheckbox(category, "SoftTargetNameplateFriend", CLASSICAPI_ALWAYS_SHOW_NAMEPLATE, CLASSICAPI_FRIEND_NAMEPLATE_TOOLTIP);

	AddHeader(layout, CLASSICAPI_WHEN_YOU_HAVE_A_TARGET);
	AddDropdown(category, "SoftTargetWithLocked", CLASSICAPI_KEEP_ACTION_TARGETING, CLASSICAPI_KEEP_ACTION_TARGETING_TOOLTIP, WITH_LOCKED_CHOICES);
	AddDropdown(category, "SoftTargetMatchLocked", CLASSICAPI_PREFER_YOUR_TARGET, CLASSICAPI_PREFER_YOUR_TARGET_TOOLTIP, MATCH_LOCKED_CHOICES);
	AddDropdown(category, "SoftTargetForce", CLASSICAPI_LOOSE_TARGET_FOLLOWS, CLASSICAPI_LOOSE_TARGET_FOLLOWS_TOOLTIP, FORCE_CHOICES);

	AddHeader(layout, CLASSICAPI_TARGETS_THE_GAME_SETS);
	AddCVarCheckbox(category, "TargetAutoEnemy", CLASSICAPI_TARGET_AUTO_ENEMY, CLASSICAPI_TARGET_AUTO_ENEMY_TOOLTIP);
	AddCVarCheckbox(category, "TargetAutoFriend", CLASSICAPI_TARGET_AUTO_FRIEND, CLASSICAPI_TARGET_AUTO_FRIEND_TOOLTIP);
	AddCVarCheckbox(category, "TargetEnemyAttacker", CLASSICAPI_TARGET_ENEMY_ATTACKER, CLASSICAPI_TARGET_ENEMY_ATTACKER_TOOLTIP);
	AddCVarCheckbox(category, "TargetAutoLock", CLASSICAPI_TARGET_AUTO_LOCK, CLASSICAPI_TARGET_AUTO_LOCK_TOOLTIP);

	AddHeader(layout, CLASSICAPI_TARGET_PRIORITY);
	AddDropdown(category, "TargetPriorityCombatLock", CLASSICAPI_COMBAT_LOCK, CLASSICAPI_COMBAT_LOCK_TOOLTIP, COMBAT_LOCK_CHOICES);
	AddCVarCheckbox(category, "TargetPriorityCombatLockContextualRelaxation", CLASSICAPI_COMBAT_LOCK_RELAXATION, CLASSICAPI_COMBAT_LOCK_RELAXATION_TOOLTIP);
	AddDropdown(category, "TargetPriorityPvp", CLASSICAPI_PVP_PRIORITY, CLASSICAPI_PVP_PRIORITY_TOOLTIP, PVP_PRIORITY_CHOICES);

	AddHeader(layout, CLASSICAPI_TAB_TARGETING);
	local scoredTab, scoredTabInitializer = Settings.SetupCVarCheckbox(category, "TargetNearestUseNew", CLASSICAPI_SCORED_TAB, CLASSICAPI_SCORED_TAB_TOOLTIP);
	-- The rest of the section only applies to the scored Tab.
	local function IsScoredTab() return scoredTab:GetValue(); end
	AddDropdown(category, "TargetPriorityAllowAnyOnScreen", CLASSICAPI_TAB_ANY_ON_SCREEN, CLASSICAPI_TAB_ANY_ON_SCREEN_TOOLTIP, ANY_ON_SCREEN_CHOICES):SetParentInitializer(scoredTabInitializer, IsScoredTab);
	AddCVarCheckbox(category, "TargetPriorityContinueFromManualTarget", CLASSICAPI_TAB_CONTINUE_FROM_CLICK, CLASSICAPI_TAB_CONTINUE_FROM_CLICK_TOOLTIP):SetParentInitializer(scoredTabInitializer, IsScoredTab);
	AddNumberBox(category, "TargetPriorityAutoTargetIgnoreWindow", CLASSICAPI_TAB_IGNORE_WINDOW, CLASSICAPI_TAB_IGNORE_WINDOW_TOOLTIP):SetParentInitializer(scoredTabInitializer, IsScoredTab);
	AddCVarCheckbox(category, "TargetPriorityPvpLock", CLASSICAPI_TAB_PVP_LOCK, CLASSICAPI_TAB_PVP_LOCK_TOOLTIP):SetParentInitializer(scoredTabInitializer, IsScoredTab);

	AddHeader(layout, CLASSICAPI_TARGET_TOOLTIPS);
	AddCVarCheckbox(category, "SoftTargetTooltipInteract", CLASSICAPI_TOOLTIP_INTERACT, CLASSICAPI_TOOLTIP_INTERACT_TOOLTIP);
	AddCVarCheckbox(category, "SoftTargetTooltipLocked", CLASSICAPI_TOOLTIP_TARGET, CLASSICAPI_TOOLTIP_TARGET_TOOLTIP);
	AddCVarCheckbox(category, "SoftTargetTooltipEnemy", CLASSICAPI_TOOLTIP_ENEMY, CLASSICAPI_TOOLTIP_ENEMY_TOOLTIP);
	AddCVarCheckbox(category, "SoftTargetTooltipFriend", CLASSICAPI_TOOLTIP_FRIEND, CLASSICAPI_TOOLTIP_FRIEND_TOOLTIP);
	AddNumberBox(category, "SoftTargetTooltipDurationMs", CLASSICAPI_TOOLTIP_DURATION, CLASSICAPI_TOOLTIP_DURATION_TOOLTIP);
end

-- ---------------------------------------------------------------------------
-- Combat
-- ---------------------------------------------------------------------------

local function RegisterCombat()
	local category, layout = Settings.RegisterVerticalLayoutCategory(COMBAT_LABEL);
	Settings.RegisterCategory(category);

	AddHeader(layout, CLASSICAPI_ACTION_BARS);
	AddCVarCheckbox(category, "ActionButtonUseKeyDown", ACTION_BUTTON_USE_KEY_DOWN, OPTION_TOOLTIP_ACTION_BUTTON_USE_KEY_DOWN);

	AddHeader(layout, CLASSICAPI_CASTING_AND_ATTACKING);
	AddCVarCheckbox(category, "autoStand", CLASSICAPI_AUTO_STAND, CLASSICAPI_AUTO_STAND_TOOLTIP);
	AddCVarCheckbox(category, "autoDismount", CLASSICAPI_AUTO_DISMOUNT, CLASSICAPI_AUTO_DISMOUNT_TOOLTIP);
	AddCVarCheckbox(category, "autoUnshift", CLASSICAPI_AUTO_UNSHIFT, CLASSICAPI_AUTO_UNSHIFT_TOOLTIP);
	AddCVarCheckbox(category, "stopAutoAttackOnTargetChange", STOP_AUTO_ATTACK, OPTION_TOOLTIP_STOP_AUTO_ATTACK);
end

-- ---------------------------------------------------------------------------
-- Camera
-- ---------------------------------------------------------------------------

-- The camera cvars of the 3.80.2 client (src/camera): indirect visibility, the
-- two motion sickness cvars, the vertical stabilizer and ActionCam's features.
-- Retail's Settings shows only the motion sickness cvars, as one Accessibility
-- box; here each cvar has its own row, with retail's motion sickness strings.
-- Keep Character Centered turns off most of ActionCam in the engine, and it is
-- on by default, so those rows show disabled while it is on. The camera follow
-- rows are on the Gamepad page, where retail has them.

local Z_SMOOTH_CHOICES = {
	{ 0, CLASSICAPI_CHOICE_OFF },
	{ 1, CLASSICAPI_CAMERA_SMOOTH_HEIGHT_MOVING },
	{ 2, CLASSICAPI_CAMERA_SMOOTH_HEIGHT_ALWAYS },
};

local function RegisterCamera()
	local category, layout = Settings.RegisterVerticalLayoutCategory(CAMERA_LABEL);
	Settings.RegisterCategory(category);

	AddHeader(layout, CLASSICAPI_CAMERA_OBSTACLES);
	do
		local indirect, indirectInitializer = Settings.SetupCVarCheckbox(category, "cameraIndirectVisibility", CLASSICAPI_CAMERA_INDIRECT_VISIBILITY, CLASSICAPI_CAMERA_INDIRECT_VISIBILITY_TOOLTIP);
		AddNumberBox(category, "cameraIndirectOffset", CLASSICAPI_CAMERA_INDIRECT_OFFSET, CLASSICAPI_CAMERA_INDIRECT_OFFSET_TOOLTIP):SetParentInitializer(indirectInitializer, function() return indirect:GetValue(); end);
	end

	AddHeader(layout, MOTION_SICKNESS_CHECKBOX);
	local centered = Settings.SetupCVarCheckbox(category, "CameraKeepCharacterCentered", MOTION_SICKNESS_CHARACTER_CENTERED, CLASSICAPI_KEEP_CHARACTER_CENTERED_TOOLTIP);
	local reduce, reduceInitializer = Settings.SetupCVarCheckbox(category, "CameraReduceUnexpectedMovement", MOTION_SICKNESS_REDUCE_CAMERA_MOTION, CLASSICAPI_REDUCE_CAMERA_MOTION_TOOLTIP);

	-- A row whose feature the engine turns off while Keep Character Centered is on.
	local function IsUncentered() return not centered:GetValue(); end
	local function NeedsUncentered(initializer)
		initializer:AddModifyPredicate(IsUncentered);
		initializer:AddEvaluateStateCVar("CameraKeepCharacterCentered");
		return initializer;
	end

	-- The vertical stabilizer runs only while Reduce Camera Motion is on.
	NeedsUncentered(AddDropdown(category, "cameraZSmooth", CLASSICAPI_CAMERA_SMOOTH_HEIGHT, CLASSICAPI_CAMERA_SMOOTH_HEIGHT_TOOLTIP, Z_SMOOTH_CHOICES)):SetParentInitializer(reduceInitializer, function() return reduce:GetValue(); end);

	AddHeader(layout, CLASSICAPI_CAMERA_POSITION_ON_SCREEN);
	do
		-- Reduce Camera Motion turns the offset off too.
		local overShoulder = NeedsUncentered(AddNumberBox(category, "test_cameraOverShoulder", CLASSICAPI_CAMERA_OVER_SHOULDER, CLASSICAPI_CAMERA_OVER_SHOULDER_TOOLTIP));
		overShoulder:AddModifyPredicate(function() return not reduce:GetValue(); end);
		overShoulder:AddEvaluateStateCVar("CameraReduceUnexpectedMovement");
	end
	do
		-- A float cvar that the engine reads as on for any value but 0.
		local cvar = "test_cameraDynamicPitch";
		local function GetValue()
			return (tonumber(GetCVar(cvar)) or 0) ~= 0;
		end
		local function SetValue(value)
			SetCVar(cvar, value and "1" or "0");
		end
		local dynamicPitch = Settings.RegisterProxySetting(category, "PROXY_CLASSICAPI_DYNAMIC_PITCH", Settings.VarType.Boolean, CLASSICAPI_CAMERA_DYNAMIC_PITCH, false, GetValue, SetValue);
		local dynamicPitchInitializer = NeedsUncentered(Settings.CreateCheckbox(category, dynamicPitch, CLASSICAPI_CAMERA_DYNAMIC_PITCH_TOOLTIP));
		local function IsDynamicPitch() return dynamicPitch:GetValue(); end
		for _, initializer in ipairs({
			AddSlider(category, "test_cameraDynamicPitchBaseFovPad", CLASSICAPI_CAMERA_DYNAMIC_PITCH_FEET, CLASSICAPI_CAMERA_DYNAMIC_PITCH_FEET_TOOLTIP, 0, 1, 0.05, FormatPercent),
			AddSlider(category, "test_cameraDynamicPitchBaseFovPadDownScale", CLASSICAPI_CAMERA_DYNAMIC_PITCH_DOWN, CLASSICAPI_CAMERA_DYNAMIC_PITCH_DOWN_TOOLTIP, 0, 1, 0.05, FormatPercent),
			AddNumberBox(category, "test_cameraDynamicPitchSmartPivotCutoffDist", CLASSICAPI_CAMERA_SMART_PIVOT_DISTANCE, CLASSICAPI_CAMERA_SMART_PIVOT_DISTANCE_TOOLTIP),
		}) do
			NeedsUncentered(initializer):SetParentInitializer(dynamicPitchInitializer, IsDynamicPitch);
		end
	end

	AddHeader(layout, CLASSICAPI_CAMERA_HEAD_MOVEMENT);
	do
		local strengthInitializer = NeedsUncentered(AddNumberBox(category, "test_cameraHeadMovementStrength", CLASSICAPI_CAMERA_HEAD_MOVEMENT_STRENGTH, CLASSICAPI_CAMERA_HEAD_MOVEMENT_STRENGTH_TOOLTIP));
		local strength = strengthInitializer:GetSetting();
		local function IsHeadMovement() return strength:GetValue() > 0; end
		for _, initializer in ipairs({
			AddNumberBox(category, "test_cameraHeadMovementRangeScale", CLASSICAPI_CAMERA_HEAD_MOVEMENT_RANGE, CLASSICAPI_CAMERA_HEAD_MOVEMENT_RANGE_TOOLTIP),
			AddNumberBox(category, "test_cameraHeadMovementDeadZone", CLASSICAPI_CAMERA_HEAD_MOVEMENT_DEAD_ZONE, CLASSICAPI_CAMERA_HEAD_MOVEMENT_DEAD_ZONE_TOOLTIP),
			AddNumberBox(category, "test_cameraHeadMovementStandingStrength", CLASSICAPI_CAMERA_HEAD_MOVEMENT_STANDING_STRENGTH, CLASSICAPI_CAMERA_HEAD_MOVEMENT_STANDING_STRENGTH_TOOLTIP),
			AddNumberBox(category, "test_cameraHeadMovementMovingStrength", CLASSICAPI_CAMERA_HEAD_MOVEMENT_MOVING_STRENGTH, CLASSICAPI_CAMERA_HEAD_MOVEMENT_MOVING_STRENGTH_TOOLTIP),
			AddNumberBox(category, "test_cameraHeadMovementStandingDampRate", CLASSICAPI_CAMERA_HEAD_MOVEMENT_STANDING_SPEED, CLASSICAPI_CAMERA_HEAD_MOVEMENT_STANDING_SPEED_TOOLTIP),
			AddNumberBox(category, "test_cameraHeadMovementMovingDampRate", CLASSICAPI_CAMERA_HEAD_MOVEMENT_MOVING_SPEED, CLASSICAPI_CAMERA_HEAD_MOVEMENT_MOVING_SPEED_TOOLTIP),
			AddNumberBox(category, "test_cameraHeadMovementFirstPersonDampRate", CLASSICAPI_CAMERA_HEAD_MOVEMENT_FIRST_PERSON_SPEED, CLASSICAPI_CAMERA_HEAD_MOVEMENT_FIRST_PERSON_SPEED_TOOLTIP),
		}) do
			NeedsUncentered(initializer):SetParentInitializer(strengthInitializer, IsHeadMovement);
		end
	end

	-- The engine clamps the focus strengths to 0..1.
	AddHeader(layout, CLASSICAPI_CAMERA_TARGET_FOCUS);
	do
		local enemy, enemyInitializer = Settings.SetupCVarCheckbox(category, "test_cameraTargetFocusEnemyEnable", CLASSICAPI_CAMERA_FOCUS_ENEMY, CLASSICAPI_CAMERA_FOCUS_ENEMY_TOOLTIP);
		NeedsUncentered(enemyInitializer);
		local function IsEnemyFocus() return enemy:GetValue(); end
		NeedsUncentered(AddSlider(category, "test_cameraTargetFocusEnemyStrengthPitch", CLASSICAPI_CAMERA_FOCUS_PITCH, CLASSICAPI_CAMERA_FOCUS_PITCH_TOOLTIP, 0, 1, 0.05, FormatPercent)):SetParentInitializer(enemyInitializer, IsEnemyFocus);
		NeedsUncentered(AddSlider(category, "test_cameraTargetFocusEnemyStrengthYaw", CLASSICAPI_CAMERA_FOCUS_YAW, CLASSICAPI_CAMERA_FOCUS_YAW_TOOLTIP, 0, 1, 0.05, FormatPercent)):SetParentInitializer(enemyInitializer, IsEnemyFocus);

		-- Keep Character Centered does not turn this one off.
		local interact, interactInitializer = Settings.SetupCVarCheckbox(category, "test_cameraTargetFocusInteractEnable", CLASSICAPI_CAMERA_FOCUS_INTERACT, CLASSICAPI_CAMERA_FOCUS_INTERACT_TOOLTIP);
		local function IsInteractFocus() return interact:GetValue(); end
		AddSlider(category, "test_cameraTargetFocusInteractStrengthPitch", CLASSICAPI_CAMERA_FOCUS_PITCH, CLASSICAPI_CAMERA_FOCUS_PITCH_TOOLTIP, 0, 1, 0.05, FormatPercent):SetParentInitializer(interactInitializer, IsInteractFocus);
		AddSlider(category, "test_cameraTargetFocusInteractStrengthYaw", CLASSICAPI_CAMERA_FOCUS_YAW, CLASSICAPI_CAMERA_FOCUS_YAW_TOOLTIP, 0, 1, 0.05, FormatPercent):SetParentInitializer(interactInitializer, IsInteractFocus);
	end
end

-- ---------------------------------------------------------------------------
-- Gamepad
-- ---------------------------------------------------------------------------

-- Retail's own Gamepad page (Blizzard_SettingsDefinitions_Shared\Gamepad.lua)
-- for the gamepad interface first, under the enable box, as its toggle
-- reloads the interface; then every gamepad cvar the engine side reads, in
-- sections. Retail rows keep retail's strings, ranges and order;
-- its rows whose cvar this client does not have (invert axes, backpedal
-- threshold, face movement mounted/swimming/gliding, focus glow, possess and
-- stance bar overrides) are left out. The gamepad interface rows only show
-- when Blizzard_Gamepad is installed, as nothing else reads their cvars.

-- Retail's formatter for the gamepad sliders.
local function FormatGamepadSlider(value)
	return RoundToSignificantDigits(value, 5);
end

-- The five button cvars: "none" or a gamepad key (PADLTRIGGER and the like),
-- shown as its glyph and key.
local function AddButtonDropdown(category, cvar, name, tooltip)
	local function GetOptions()
		local container = Settings.CreateControlTextContainer();
		container:Add("none", NONE);
		for index = 0, 31 do
			local binding = C_GamePad.ButtonIndexToBinding(index);
			if ( binding ) then
				container:Add(binding, GetBindingText(binding, "KEY_", true) .. " " .. binding);
			end
		end
		return container:GetData();
	end
	local _, initializer = Settings.SetupCVarDropdown(category, cvar, Settings.VarType.String, GetOptions, name, tooltip);
	return initializer;
end

local TURN_WITH_CAMERA_CHOICES = {
	{ 0, GAMEPAD_TURN_WITH_CAMERA_OPTION_MOVING },
	{ 1, GAMEPAD_TURN_WITH_CAMERA_OPTION_MOVING_COMBAT },
	{ 2, GAMEPAD_TURN_WITH_CAMERA_OPTION_ALWAYS },
};

local CURSOR_STICK_RELEASE_CHOICES = {
	{ 0, CLASSICAPI_CHOICE_OFF },
	{ 1, CLASSICAPI_GAMEPAD_MOVEMENT_STICK },
	{ 2, CLASSICAPI_GAMEPAD_ANY_STICK },
};

local function RegisterGamepad()
	local category, layout = Settings.RegisterVerticalLayoutCategory(CLASSICAPI_GAMEPAD);
	Settings.RegisterCategory(category);

	AddCVarCheckbox(category, "GamePadEnable", CLASSICAPI_ENABLE_GAMEPAD, CLASSICAPI_ENABLE_GAMEPAD_TOOLTIP);

	-- Retail's Gamepad UI toggle and the rows under it.
	AddHeader(layout, CLASSICAPI_GAMEPAD_INTERFACE);
	do
		local function GetValue()
			return InputUtil.IsGamepadUIEnabled();
		end
		local function SetValue(value)
			local toSet = Enum.InputDeviceInterfaceType.Mkb;
			if ( value ) then
				toSet = Enum.InputDeviceInterfaceType.Gamepad;
			end
			SetCVar("InputDeviceInterfaceStyle", toSet);
		end
		local setting = Settings.RegisterProxySetting(category, "GAMEPAD_INTERFACE_TOGGLE",
			Settings.VarType.Boolean, ENABLE_GAMEPAD_UI, false, GetValue, SetValue);
		Settings.CreateCheckbox(category, setting, OPTION_TOOLTIP_ENABLE_GAMEPAD_UI);
	end

	if ( C_AddOns.DoesAddOnExist("Blizzard_Gamepad") ) then
		AddCVarCheckbox(category, "GamepadShowPersistentInputLegend", GAMEPAD_SHOW_LEGEND, OPTION_TOOLTIP_GAMEPAD_SHOW_LEGEND);
		AddCVarCheckbox(category, "GamepadEnableReticleSwingTimer", CLASSICAPI_GAMEPAD_RETICLE_SWING_TIMER, CLASSICAPI_GAMEPAD_RETICLE_SWING_TIMER_TOOLTIP);
		AddNumberBox(category, "SmartNavigationScrollSpeed", CLASSICAPI_GAMEPAD_SCROLL_SPEED, CLASSICAPI_GAMEPAD_SCROLL_SPEED_TOOLTIP);

		AddHeader(layout, GAMEPAD_MODIFIER_LABEL);
		AddCVarCheckbox(category, "GamepadHudModifierUsesToggle", GAMEPAD_MODIFIER_TOGGLE, OPTIONS_TOOLTIP_GAMEPAD_MODIFIER_TOGGLE);

		AddHeader(layout, TARGETING_HEADER);
		AddCVarCheckbox(category, "GamepadUsePartyTargeting", GAMEPAD_PARTY_TARGETING_TOGGLE, GAMEPAD_PARTY_TARGETING_TOGGLE_TOOLTIP);
		AddCVarCheckbox(category, "GamepadSwapTargetModifiers", GAMEPAD_SWAP_TARGET_MODIFIERS, GAMEPAD_SWAP_TARGET_MODIFIERS_TOOLTIP);
		AddCVarCheckbox(category, "GamepadSwapFriendlyTargetActions", GAMEPAD_SWAP_FRIENDLY_TARGET_ACTIONS, GAMEPAD_SWAP_FRIENDLY_TARGET_ACTIONS_TOOLTIP);
		AddCVarCheckbox(category, "GamepadSwapHostileTargetActions", GAMEPAD_SWAP_HOSTILE_TARGET_ACTIONS, GAMEPAD_SWAP_HOSTILE_TARGET_ACTIONS_TOOLTIP);
		AddCVarCheckbox(category, "GamepadTabHostileTargetAction", CLASSICAPI_GAMEPAD_TAB_HOSTILE, CLASSICAPI_GAMEPAD_TAB_HOSTILE_TOOLTIP);
		AddCVarCheckbox(category, "GamepadTabFriendlyTargetAction", CLASSICAPI_GAMEPAD_TAB_FRIENDLY, CLASSICAPI_GAMEPAD_TAB_FRIENDLY_TOOLTIP);
		AddNumberBox(category, "GamepadTargetingModifierVisualDelay", CLASSICAPI_GAMEPAD_TARGETING_DELAY, CLASSICAPI_GAMEPAD_TARGETING_DELAY_TOOLTIP);

		AddHeader(layout, RAID_TARGETING_OPTIONS);
		AddCVarCheckbox(category, "GamepadRaidTargetingHoverMode", RAID_TARGETING_OPTIONS_HOVER_MODE, OPTIONS_TOOLTIP_RAID_TARGETING_OPTIONS_HOVER_MODE);
	end

	AddHeader(layout, CLASSICAPI_GAMEPAD_DEVICE);
	-- 0 combines every gamepad; any other value is one device's ID.
	AddDropdown(category, "GamePadSingleActiveID", CLASSICAPI_GAMEPAD_ACTIVE_DEVICE, CLASSICAPI_GAMEPAD_ACTIVE_DEVICE_TOOLTIP, function()
		local choices = { { 0, CLASSICAPI_GAMEPAD_ALL_DEVICES } };
		local current = tonumber(GetCVar("GamePadSingleActiveID")) or 0;
		local combinedID = C_GamePad.GetCombinedDeviceID();
		for _, deviceID in ipairs(C_GamePad.GetAllDeviceIDs()) do
			if ( deviceID ~= combinedID ) then
				local state = C_GamePad.GetDeviceRawState(deviceID);
				table.insert(choices, { deviceID, state and state.name or CLASSICAPI_GAMEPAD_DEVICE_ID:format(deviceID) });
				if ( deviceID == current ) then
					current = 0;
				end
			end
		end
		-- A saved gamepad that is not connected now.
		if ( current ~= 0 ) then
			table.insert(choices, { current, CLASSICAPI_GAMEPAD_DEVICE_ID:format(current) });
		end
		return choices;
	end);
	AddSlider(category, "GamePadVibrationStrength", CLASSICAPI_GAMEPAD_VIBRATION, CLASSICAPI_GAMEPAD_VIBRATION_TOOLTIP, 0, 1, 0.05, FormatPercent);
	AddCVarCheckbox(category, "GamePadFactionColor", CLASSICAPI_GAMEPAD_FACTION_COLOR, CLASSICAPI_GAMEPAD_FACTION_COLOR_TOOLTIP);
	AddCVarCheckbox(category, "GamePadStickAxisButtons", CLASSICAPI_GAMEPAD_STICK_BUTTONS, CLASSICAPI_GAMEPAD_STICK_BUTTONS_TOOLTIP);
	AddNumberBox(category, "GamePadOverlapMouseMs", CLASSICAPI_GAMEPAD_MOUSE_OVERLAP, CLASSICAPI_GAMEPAD_MOUSE_OVERLAP_TOOLTIP);

	AddHeader(layout, CLASSICAPI_GAMEPAD_MODIFIERS);
	AddButtonDropdown(category, "GamePadEmulateShift", CLASSICAPI_GAMEPAD_EMULATE_SHIFT, CLASSICAPI_GAMEPAD_EMULATE_TOOLTIP);
	AddButtonDropdown(category, "GamePadEmulateCtrl", CLASSICAPI_GAMEPAD_EMULATE_CTRL, CLASSICAPI_GAMEPAD_EMULATE_TOOLTIP);
	AddButtonDropdown(category, "GamePadEmulateAlt", CLASSICAPI_GAMEPAD_EMULATE_ALT, CLASSICAPI_GAMEPAD_EMULATE_TOOLTIP);
	AddNumberBox(category, "GamePadEmulateTapWindowMs", CLASSICAPI_GAMEPAD_TAP_WINDOW, CLASSICAPI_GAMEPAD_TAP_WINDOW_TOOLTIP);

	AddHeader(layout, CLASSICAPI_GAMEPAD_MOVEMENT);
	local analog, analogInitializer = Settings.SetupCVarCheckbox(category, "GamePadAnalogMovement", CLASSICAPI_GAMEPAD_ANALOG_MOVEMENT, CLASSICAPI_GAMEPAD_ANALOG_MOVEMENT_TOOLTIP);
	-- The face angles only apply to analog movement.
	local function IsAnalog() return analog:GetValue(); end
	AddSlider(category, "GamePadFaceMovementMaxAngle", GAMEPAD_MOVEMENT_FACE_ANGLE, OPTION_TOOLTIP_GAMEPAD_MOVEMENT_FACE_ANGLE, 0, 180, 1, FormatGamepadSlider):SetParentInitializer(analogInitializer, IsAnalog);
	AddSlider(category, "GamePadFaceMovementMaxAngleCombat", GAMEPAD_MOVEMENT_FACE_ANGLE_COMBAT, OPTION_TOOLTIP_GAMEPAD_MOVEMENT_FACE_ANGLE_COMBAT, 0, 180, 1, FormatGamepadSlider):SetParentInitializer(analogInitializer, IsAnalog);
	AddSlider(category, "GamePadRunThreshold", GAMEPAD_RUN_THRESHOLD, OPTION_TOOLTIP_GAMEPAD_RUN_THRESHOLD, 0, 1, 0.1, FormatGamepadSlider);
	AddDropdown(category, "GamePadTurnWithCamera", GAMEPAD_TURN_WITH_CAMERA, nil, TURN_WITH_CAMERA_CHOICES);
	AddNumberBox(category, "GamePadTankTurnSpeed", CLASSICAPI_GAMEPAD_TANK_TURN, CLASSICAPI_GAMEPAD_TANK_TURN_TOOLTIP);

	AddHeader(layout, CAMERA_LABEL);
	AddSlider(category, "GamePadCameraYawSpeed", GAMEPAD_YAW_SPEED, GAMEPAD_YAW_SPEED_TOOLTIP, 0.5, 5, 0.1, FormatGamepadSlider);
	AddSlider(category, "GamePadCameraPitchSpeed", GAMEPAD_PITCH_SPEED, GAMEPAD_PITCH_SPEED_TOOLTIP, 0.5, 5, 0.1, FormatGamepadSlider);
	AddNumberBox(category, "GamePadCameraLookMaxYaw", CLASSICAPI_GAMEPAD_LOOK_MAX_YAW, CLASSICAPI_GAMEPAD_LOOK_MAX_YAW_TOOLTIP);
	AddNumberBox(category, "GamePadCameraLookMaxPitch", CLASSICAPI_GAMEPAD_LOOK_MAX_PITCH, CLASSICAPI_GAMEPAD_LOOK_MAX_PITCH_TOOLTIP);
	do
		-- Either follow mode turns the follow camera on; the tuning rows apply to both.
		local onStick, onStickInitializer = Settings.SetupCVarCheckbox(category, "CameraFollowOnStick", GAMEPAD_FOLLOW_CAMERA, OPTION_TOOLTIP_GAMEPAD_FOLLOW_CAMERA);
		local followTarget, followTargetInitializer = Settings.SetupCVarCheckbox(category, "CameraFollowTarget", CLASSICAPI_FOLLOW_TARGET, CLASSICAPI_FOLLOW_TARGET_TOOLTIP);
		local function IsFollowingTarget() return followTarget:GetValue(); end
		AddCVarCheckbox(category, "CameraFollowTargetCombat", CLASSICAPI_FOLLOW_TARGET_COMBAT, CLASSICAPI_FOLLOW_TARGET_COMBAT_TOOLTIP):SetParentInitializer(followTargetInitializer, IsFollowingTarget);
		AddCVarCheckbox(category, "CameraFollowTargetPvp", CLASSICAPI_FOLLOW_TARGET_PVP, CLASSICAPI_FOLLOW_TARGET_PVP_TOOLTIP):SetParentInitializer(followTargetInitializer, IsFollowingTarget);

		local function IsFollowing() return onStick:GetValue() or followTarget:GetValue(); end
		local tuning = {
			AddSlider(category, "CameraFollowPitchOffset", GAMEPAD_FOLLOW_CAMERA_PITCH_OFFSET, OPTION_TOOLTIP_GAMEPAD_FOLLOW_CAMERA_PITCH_OFFSET, 0, 45, 1, FormatGamepadSlider),
			AddNumberBox(category, "CameraFollowYawSpeed", CLASSICAPI_FOLLOW_YAW_SPEED, CLASSICAPI_FOLLOW_YAW_SPEED_TOOLTIP),
			AddNumberBox(category, "CameraFollowPitchSpeed", CLASSICAPI_FOLLOW_PITCH_SPEED, CLASSICAPI_FOLLOW_PITCH_SPEED_TOOLTIP),
			AddSlider(category, "CameraFollowPitchStrength", CLASSICAPI_FOLLOW_PITCH_STRENGTH, CLASSICAPI_FOLLOW_PITCH_STRENGTH_TOOLTIP, 0, 1, 0.05, FormatPercent),
			AddNumberBox(category, "CameraFollowPitchDeadZone", CLASSICAPI_FOLLOW_PITCH_DEAD_ZONE, CLASSICAPI_FOLLOW_PITCH_DEAD_ZONE_TOOLTIP),
			AddNumberBox(category, "CameraFollowSnapCharacterAngle", CLASSICAPI_FOLLOW_SNAP_ANGLE, CLASSICAPI_FOLLOW_SNAP_ANGLE_TOOLTIP),
			AddNumberBox(category, "CameraFollowGamepadAdjustDelay", CLASSICAPI_FOLLOW_ADJUST_DELAY, CLASSICAPI_FOLLOW_ADJUST_DELAY_TOOLTIP),
			AddNumberBox(category, "CameraFollowGamepadAdjustEaseIn", CLASSICAPI_FOLLOW_ADJUST_EASE_IN, CLASSICAPI_FOLLOW_ADJUST_EASE_IN_TOOLTIP),
		};
		-- A row has one parent: the follow-camera box gives the indent, and
		-- the Follow Target box re-evaluates the row too.
		for _, initializer in ipairs(tuning) do
			initializer:SetParentInitializer(onStickInitializer, IsFollowing);
			initializer:AddEvaluateStateCVar("CameraFollowTarget");
		end
	end

	AddHeader(layout, CLASSICAPI_CURSOR);
	AddButtonDropdown(category, "GamePadCursorLeftClick", CLASSICAPI_GAMEPAD_LEFT_CLICK, CLASSICAPI_GAMEPAD_CLICK_TOOLTIP);
	AddButtonDropdown(category, "GamePadCursorRightClick", CLASSICAPI_GAMEPAD_RIGHT_CLICK, CLASSICAPI_GAMEPAD_CLICK_TOOLTIP);
	AddCVarCheckbox(category, "GamePadCursorAutoEnable", CLASSICAPI_GAMEPAD_CURSOR_AUTO_ENABLE, CLASSICAPI_GAMEPAD_CURSOR_AUTO_ENABLE_TOOLTIP);
	AddCVarCheckbox(category, "GamePadCursorOnLogin", CLASSICAPI_GAMEPAD_CURSOR_ON_LOGIN, CLASSICAPI_GAMEPAD_CURSOR_ON_LOGIN_TOOLTIP);
	AddCVarCheckbox(category, "GamePadCursorForTargeting", CLASSICAPI_GAMEPAD_CURSOR_FOR_TARGETING, CLASSICAPI_GAMEPAD_CURSOR_FOR_TARGETING_TOOLTIP);
	AddDropdown(category, "GamePadCursorAutoDisableSticks", CLASSICAPI_GAMEPAD_CURSOR_STICK_RELEASE, CLASSICAPI_GAMEPAD_CURSOR_STICK_RELEASE_TOOLTIP, CURSOR_STICK_RELEASE_CHOICES);
	AddCVarCheckbox(category, "GamePadCursorAutoDisableJump", CLASSICAPI_GAMEPAD_CURSOR_JUMP_RELEASE, CLASSICAPI_GAMEPAD_CURSOR_JUMP_RELEASE_TOOLTIP);
	AddNumberBox(category, "GamePadCursorSpeedStart", CLASSICAPI_GAMEPAD_CURSOR_SPEED_START, CLASSICAPI_GAMEPAD_CURSOR_SPEED_START_TOOLTIP);
	AddNumberBox(category, "GamePadCursorSpeedAccel", CLASSICAPI_GAMEPAD_CURSOR_SPEED_ACCEL, CLASSICAPI_GAMEPAD_CURSOR_SPEED_ACCEL_TOOLTIP);
	AddNumberBox(category, "GamePadCursorSpeedMax", CLASSICAPI_GAMEPAD_CURSOR_SPEED_MAX, CLASSICAPI_GAMEPAD_CURSOR_SPEED_MAX_TOOLTIP);
	AddNumberBox(category, "GamePadCursorPushCamera", CLASSICAPI_GAMEPAD_CURSOR_PUSH_CAMERA, CLASSICAPI_GAMEPAD_CURSOR_PUSH_CAMERA_TOOLTIP);
	do
		local centering, centeringInitializer = Settings.SetupCVarCheckbox(category, "GamePadCursorCentering", CLASSICAPI_GAMEPAD_CURSOR_CENTERING, CLASSICAPI_GAMEPAD_CURSOR_CENTERING_TOOLTIP);
		AddCVarCheckbox(category, "GamePadCursorCenteredEmulation", CLASSICAPI_GAMEPAD_CURSOR_CENTERED_CLICKS, CLASSICAPI_GAMEPAD_CURSOR_CENTERED_CLICKS_TOOLTIP):SetParentInitializer(centeringInitializer, function() return centering:GetValue(); end);
	end
	AddSlider(category, "CursorCenteredYPos", CLASSICAPI_GAMEPAD_CURSOR_CENTERED_HEIGHT, CLASSICAPI_GAMEPAD_CURSOR_CENTERED_HEIGHT_TOOLTIP, 0, 1, 0.05, FormatPercent);

	AddHeader(layout, CLASSICAPI_GAMEPAD_TOUCHPAD);
	do
		local touchCursor, touchCursorInitializer = Settings.SetupCVarCheckbox(category, "GamePadTouchCursorEnable", CLASSICAPI_GAMEPAD_TOUCH_CURSOR, CLASSICAPI_GAMEPAD_TOUCH_CURSOR_TOOLTIP);
		local function IsTouchCursor() return touchCursor:GetValue(); end
		AddNumberBox(category, "GamePadTouchCursorSpeed", CLASSICAPI_GAMEPAD_TOUCH_SPEED, CLASSICAPI_GAMEPAD_TOUCH_SPEED_TOOLTIP):SetParentInitializer(touchCursorInitializer, IsTouchCursor);
		AddNumberBox(category, "GamePadTouchCursorAccel", CLASSICAPI_GAMEPAD_TOUCH_ACCEL, CLASSICAPI_GAMEPAD_TOUCH_ACCEL_TOOLTIP):SetParentInitializer(touchCursorInitializer, IsTouchCursor);
		AddNumberBox(category, "GamePadTouchCursorMoveThreshold", CLASSICAPI_GAMEPAD_TOUCH_MOVE_THRESHOLD, CLASSICAPI_GAMEPAD_TOUCH_MOVE_THRESHOLD_TOOLTIP):SetParentInitializer(touchCursorInitializer, IsTouchCursor);
	end
	AddNumberBox(category, "GamePadTouchTapMaxMs", CLASSICAPI_GAMEPAD_TOUCH_TAP_TIME, CLASSICAPI_GAMEPAD_TOUCH_TAP_TIME_TOOLTIP);
	AddCVarCheckbox(category, "GamePadTouchTapOnlyClick", CLASSICAPI_GAMEPAD_TOUCH_TAP_ONLY_CLICK, CLASSICAPI_GAMEPAD_TOUCH_TAP_ONLY_CLICK_TOOLTIP);
	AddCVarCheckbox(category, "GamePadTouchTapRightClick", CLASSICAPI_GAMEPAD_TOUCH_TAP_RIGHT_CLICK, CLASSICAPI_GAMEPAD_TOUCH_TAP_RIGHT_CLICK_TOOLTIP);
	AddCVarCheckbox(category, "GamePadTouchTapButtons", CLASSICAPI_GAMEPAD_TOUCH_TAP_BUTTONS, CLASSICAPI_GAMEPAD_TOUCH_TAP_BUTTONS_TOOLTIP);
end

-- ---------------------------------------------------------------------------
-- Bags and Items
-- ---------------------------------------------------------------------------

local function RegisterBags()
	local category, layout = Settings.RegisterVerticalLayoutCategory(CLASSICAPI_BAGS_AND_ITEMS);
	Settings.RegisterCategory(category);

	AddCVarCheckbox(category, "sortBagsRightToLeft", CLASSICAPI_SORT_BAGS_RIGHT_TO_LEFT, CLASSICAPI_SORT_BAGS_RIGHT_TO_LEFT_TOOLTIP);
	AddCVarCheckbox(category, "backpackAutosortDisabled", CLASSICAPI_IGNORE_BACKPACK, CLASSICAPI_IGNORE_BACKPACK_TOOLTIP);
	AddCVarCheckbox(category, "bankAutosortDisabled", CLASSICAPI_IGNORE_BANK, CLASSICAPI_IGNORE_BANK_TOOLTIP);
	AddCVarCheckbox(category, "dontShowEquipmentSetsOnItems", CLASSICAPI_HIDE_EQUIPMENT_SETS, CLASSICAPI_HIDE_EQUIPMENT_SETS_TOOLTIP);

	AddHeader(layout, LOOT);
	AddCVarCheckbox(category, "autoLootDefault", AUTO_LOOT_DEFAULT_TEXT, OPTION_TOOLTIP_AUTO_LOOT_DEFAULT);
	AddKeybinding(layout, "AOELOOT");
end

-- ---------------------------------------------------------------------------
-- Interface
-- ---------------------------------------------------------------------------

local function RegisterInterface()
	local category, layout = Settings.RegisterVerticalLayoutCategory(CLASSICAPI_INTERFACE);
	Settings.RegisterCategory(category);

	-- The label ends with one of the cursors the setting shows, all the row has
	-- room for, and the tooltip opens with several. The DLL serves each image
	-- at its Interface\Cursor path, and the markup stays out of the translated
	-- strings.
	local function CursorIcon(name)
		return "|TInterface\\Cursor\\" .. name .. ":16|t";
	end
	local expandedCursorIcons = "";
	for _, name in ipairs({ "RepairNPC", "Innkeeper", "StableMaster", "Quest", "QuestTurnIn", "Fishing" }) do
		expandedCursorIcons = expandedCursorIcons .. CursorIcon(name) .. " ";
	end

	AddHeader(layout, CLASSICAPI_CURSOR);
	local cursors = AddCVarCheckbox(category, "expandedCursors", CLASSICAPI_EXPANDED_CURSORS .. " " .. CursorIcon("RepairNPC"), expandedCursorIcons .. "\n" .. CLASSICAPI_EXPANDED_CURSORS_TOOLTIP);
	cursors:AddSearchTags(CLASSICAPI_EXPANDED_CURSORS);

	-- Retail's nameplate rows (Blizzard_SettingsDefinitions_Frame\Nameplates.lua),
	-- less "Enemy Units", which 1.12.1 keeps in ShowNameplates() with no cvar.
	-- Retail shows only the Minions rows; the kinds under them get rows here
	-- too. The Settings list indents one level, so a kind sits at the Minions
	-- row's indent and follows the Minions row.
	AddHeader(layout, CLASSICAPI_NAMEPLATES);
	do
		local enemyMinions, enemyMinionsInitializer = Settings.SetupCVarCheckbox(category, "nameplateShowEnemyMinions", CLASSICAPI_ENEMY_MINIONS, OPTION_TOOLTIP_UNIT_NAMEPLATES_SHOW_ENEMY_MINIONS);
		local function AreEnemyMinionsShown() return enemyMinions:GetValue(); end
		for _, row in ipairs({
			{ "nameplateShowEnemyPets", PETS },
			{ "nameplateShowEnemyGuardians", UNIT_NAMEPLATES_SHOW_ENEMY_GUARDIANS },
			{ "nameplateShowEnemyTotems", UNIT_NAMEPLATES_SHOW_ENEMY_TOTEMS },
		}) do
			AddCVarCheckbox(category, row[1], row[2]):SetParentInitializer(enemyMinionsInitializer, AreEnemyMinionsShown);
		end

		local friendlyPlayers, friendlyPlayersInitializer = Settings.SetupCVarCheckbox(category, "nameplateShowFriendlyPlayers", UNIT_NAMEPLATES_SHOW_FRIENDS, OPTION_TOOLTIP_UNIT_NAMEPLATES_SHOW_FRIENDS);
		local friendlyMinions, friendlyMinionsInitializer = Settings.SetupCVarCheckbox(category, "nameplateShowFriendlyPlayerMinions", UNIT_NAMEPLATES_SHOW_FRIENDLY_MINIONS, OPTION_TOOLTIP_UNIT_NAMEPLATES_SHOW_FRIENDLY_MINIONS);
		friendlyMinionsInitializer:SetParentInitializer(friendlyPlayersInitializer, function() return friendlyPlayers:GetValue(); end);
		local function AreFriendlyMinionsShown() return friendlyPlayers:GetValue() and friendlyMinions:GetValue(); end
		for _, row in ipairs({
			{ "nameplateShowFriendlyPlayerPets", PETS },
			{ "nameplateShowFriendlyPlayerGuardians", UNIT_NAMEPLATES_SHOW_FRIENDLY_GUARDIANS },
			{ "nameplateShowFriendlyPlayerTotems", UNIT_NAMEPLATES_SHOW_FRIENDLY_TOTEMS },
		}) do
			AddCVarCheckbox(category, row[1], row[2]):SetParentInitializer(friendlyMinionsInitializer, AreFriendlyMinionsShown);
		end
		AddCVarCheckbox(category, "nameplateUseClassColorForFriendlyPlayerUnitNames", UNIT_NAMEPLATES_FRIENDLY_PLAYER_NAME_USE_CLASS_COLOR, OPTION_TOOLTIP_UNIT_NAMEPLATES_FRIENDLY_PLAYER_NAME_USE_CLASS_COLOR):SetParentInitializer(friendlyPlayersInitializer, function() return friendlyPlayers:GetValue(); end);

		AddCVarCheckbox(category, "nameplateShowFriendlyNpcs", UNIT_NAMEPLATES_SHOW_FRIENDLY_NPCS, UNIT_NAMEPLATES_SHOW_FRIENDLY_NPCS_TOOLTIP);
		AddCVarCheckbox(category, "nameplateUnattackablePlayersFriendly", CLASSICAPI_UNATTACKABLE_PLAYERS_FRIENDLY, CLASSICAPI_UNATTACKABLE_PLAYERS_FRIENDLY_TOOLTIP);
	end
	-- The 3.80 client's stacking dropdown (Nameplates.lua): a checkbox for each
	-- Enum.NamePlateStackType, "None" while none is ticked. Retail has no row for
	-- the two overlap cvars; here they sit under the dropdown, enabled while a
	-- box is ticked.
	do
		local stackingCVar = "nameplateStackingTypes";
		local function GetValue()
			return Settings.GetCVarMask(stackingCVar, Enum.NamePlateStackType);
		end
		local function SetValue(mask)
			CVarCallbackRegistry:SetCVarBitfieldMask(stackingCVar, mask);
		end
		local function GetOptions()
			local container = Settings.CreateControlTextContainer();
			container:AddCheckbox(Enum.NamePlateStackType.Enemy, UNIT_NAMEPLATES_STACK_ENEMY_UNITS, UNIT_NAMEPLATES_STACK_ENEMY_UNITS_TOOLTIP);
			container:AddCheckbox(Enum.NamePlateStackType.Friendly, UNIT_NAMEPLATES_STACK_FRIENDLY_UNITS, UNIT_NAMEPLATES_STACK_FRIENDLY_UNITS_TOOLTIP);
			return container:GetData();
		end
		local defaultValue = CVarCallbackRegistry:GetCVarBitfieldDefault(stackingCVar);
		local setting = Settings.RegisterProxySetting(category, "UNIT_NAMEPLATES_ENABLE_STACKING", Settings.VarType.Number, UNIT_NAMEPLATES_ENABLE_STACKING, defaultValue, GetValue, SetValue);
		local initializer = Settings.CreateDropdown(category, setting, GetOptions, UNIT_NAMEPLATES_ENABLE_STACKING_TOOLTIP);
		initializer.getSelectionTextFunc = function(selections)
			if #selections == 0 then
				return UNIT_NAMEPLATES_STACK_NONE;
			end
			-- nil keeps DropdownSelectionTextMixin's own text.
			return nil;
		end;

		local function IsStacking() return setting:GetValue() ~= 0; end
		AddNumberBox(category, "nameplateOverlapH", CLASSICAPI_NAMEPLATE_OVERLAP_H, CLASSICAPI_NAMEPLATE_OVERLAP_H_TOOLTIP):SetParentInitializer(initializer, IsStacking);
		AddNumberBox(category, "nameplateOverlapV", CLASSICAPI_NAMEPLATE_OVERLAP_V, CLASSICAPI_NAMEPLATE_OVERLAP_V_TOOLTIP):SetParentInitializer(initializer, IsStacking);
	end
	AddSlider(category, "nameplateSelectedAlpha", CLASSICAPI_TARGET_NAMEPLATE_ALPHA, CLASSICAPI_TARGET_NAMEPLATE_ALPHA_TOOLTIP, 0, 1, 0.05, FormatHundredths);
	AddSlider(category, "nameplateNotSelectedAlpha", CLASSICAPI_OTHER_NAMEPLATE_ALPHA, CLASSICAPI_OTHER_NAMEPLATE_ALPHA_TOOLTIP, 0, 1, 0.05, FormatHundredths);
	AddSlider(category, "nameplateOccludedAlphaMult", CLASSICAPI_OCCLUDED_NAMEPLATE_ALPHA, CLASSICAPI_OCCLUDED_NAMEPLATE_ALPHA_TOOLTIP, 0, 1, 0.05, FormatHundredths);
	-- Classic's distance slider (Classic\NameplatesOverrides.lua), in steps of
	-- 1 yard. Classic stops at 41, its built-in range. Here it goes to 250, the
	-- continent and instance visibility of tortoise-wow's sample server config;
	-- the cvar itself takes up to 1000. Classic's label formatter,
	-- IncrementByOne, is a local of another file there (Graphics.lua), so its
	-- slider shows no number. This one shows the yards.
	AddSlider(category, "nameplateMaxDistance", UNIT_NAMEPLATES_MAX_DISTANCE, OPTION_TOOLTIP_UNIT_NAMEPLATES_MAX_DISTANCE, 20, 250, 1, FormatYards);

	AddHeader(layout, CLASSICAPI_NUMBERS);
	AddCVarCheckbox(category, "breakUpLargeNumbers", CLASSICAPI_SEPARATE_LARGE_NUMBERS, CLASSICAPI_SEPARATE_LARGE_NUMBERS_TOOLTIP);

	AddHeader(layout, CLASSICAPI_MOTION);
	AddNumberBox(category, "ShakeStrengthUI", CLASSICAPI_UI_SHAKE_STRENGTH, CLASSICAPI_UI_SHAKE_STRENGTH_TOOLTIP);
end

-- ---------------------------------------------------------------------------
-- Social
-- ---------------------------------------------------------------------------

-- 4.3.4's chat settings "Show Class Color" column, as rows of checkboxes. A
-- row sets every chat type of its group (ToggleChatColorNamesByClassGroup)
-- and shows checked when any of them is on (IsClassColoringMessageType).
-- The rows are 4.3.4's, less the ones whose 1.12.1 line has no sender link
-- to colour (emotes) and the chat types 1.12.1 does not have.
local CLASS_COLOR_CHAT_ROWS = {
	{ "SAY", CHAT_MSG_SAY, { "SAY" } },
	{ "YELL", CHAT_MSG_YELL, { "YELL" } },
	{ "GUILD", CHAT_MSG_GUILD, { "GUILD" } },
	{ "OFFICER", CHAT_MSG_OFFICER, { "OFFICER" } },
	{ "WHISPER", WHISPER, { "WHISPER", "WHISPER_INFORM" } },
	{ "PARTY", CHAT_MSG_PARTY, { "PARTY" } },
	{ "RAID", CHAT_MSG_RAID, { "RAID", "RAID_LEADER" } },
	{ "RAID_WARNING", CHAT_MSG_RAID_WARNING, { "RAID_WARNING" } },
	{ "BATTLEGROUND", CHAT_MSG_BATTLEGROUND, { "BATTLEGROUND", "BATTLEGROUND_LEADER" } },
};

local function RegisterClassColorSetting(category, key, name, chatTypes)
	local function GetValue()
		for _, chatType in ipairs(chatTypes) do
			local info = ChatTypeInfo[chatType];
			if ( info and info.colorNameByClass ) then
				return true;
			end
		end
		return false;
	end
	local function SetValue(value)
		for _, chatType in ipairs(chatTypes) do
			SetChatColorNameByClass(chatType, value);
		end
	end
	local setting = Settings.RegisterProxySetting(category, "PROXY_CLASSICAPI_CLASS_COLOR_"..key, Settings.VarType.Boolean, name, false, GetValue, SetValue);
	return Settings.CreateCheckbox(category, setting);
end

local function RegisterSocial()
	local category, layout = Settings.RegisterVerticalLayoutCategory(SOCIAL_LABEL);
	Settings.RegisterCategory(category);

	-- C_AutoComplete reads these; the addon that shows the names does the rest.
	AddHeader(layout, CLASSICAPI_NAME_SUGGESTIONS);
	AddCVarCheckbox(category, "autoCompleteResortNamesOnRecency", CLASSICAPI_RECENT_WHISPERS_FIRST, CLASSICAPI_RECENT_WHISPERS_FIRST_TOOLTIP);
	AddCVarCheckbox(category, "autoCompleteWhenEditingFromCenter", CLASSICAPI_MATCH_INSIDE_NAMES, CLASSICAPI_MATCH_INSIDE_NAMES_TOOLTIP);
	AddCVarCheckbox(category, "autoCompleteUseContext", CLASSICAPI_MATCH_THE_COMMAND, CLASSICAPI_MATCH_THE_COMMAND_TOOLTIP);

	AddHeader(layout, SHOW_CLASS_COLOR);
	for _, row in ipairs(CLASS_COLOR_CHAT_ROWS) do
		RegisterClassColorSetting(category, row[1], row[2], row[3]);
	end
	-- The joined channels, as 4.3.4 lists them: "number. name", one row each.
	local index = 1;
	while ( ChatTypeInfo["CHANNEL"..index] ) do
		local channel = index;
		local chatType = "CHANNEL"..channel;
		local initializer = RegisterClassColorSetting(category, chatType, chatType, { chatType });
		initializer.GetName = function()
			local _, name = GetChannelName(channel);
			return channel..". "..(name or "");
		end
		initializer:AddShownPredicate(function()
			return GetChannelName(channel) > 0;
		end);
		index = index + 1;
	end
end

-- ---------------------------------------------------------------------------
-- Text To Speech
-- ---------------------------------------------------------------------------

local function RegisterTextToSpeech()
	local category = Settings.RegisterVerticalLayoutCategory(TEXT_TO_SPEECH);
	Settings.RegisterCategory(category);

	AddDropdown(category, "ttsVoice", TEXT_TO_SPEECH_VOICE_OPTION, TEXT_TO_SPEECH_VOICE_OPTION, function()
		local choices = {};
		for _, voice in ipairs(C_VoiceChat.GetTtsVoices()) do
			table.insert(choices, { voice.voiceID, voice.name });
		end
		return choices;
	end);
	AddSlider(category, "ttsSpeed", TEXT_TO_SPEECH_ADJUST_RATE, TEXT_TO_SPEECH_ADJUST_RATE, -10, 10, 1);
	AddSlider(category, "ttsVolume", TEXT_TO_SPEECH_ADJUST_VOLUME, TEXT_TO_SPEECH_ADJUST_VOLUME, 0, 100, 1);
end

-- ---------------------------------------------------------------------------
-- Graphics
-- ---------------------------------------------------------------------------

-- Retail's frame-rate rows (Blizzard_SettingsDefinitions_Shared\Graphics.lua):
-- a checkbox for each use cvar with a slider for its cap, 8 to 300 (retail
-- stops at 200, too low for high-refresh monitors). 1.12.1's
-- other graphics settings stay in its own Video Options.
local function RegisterGraphics()
	local category, layout = Settings.RegisterVerticalLayoutCategory(GRAPHICS_LABEL);
	Settings.RegisterCategory(category);

	local function FormatFPS(value)
		return SETTINGS_FMT_FPS:format(value);
	end

	local function AddFPSRow(useCVar, fpsCVar, checkVariable, fpsVariable, checkName, name, tooltip)
		local getValue, setValue, getDefaultValue = Settings.CreateCVarAccessorClosures(useCVar, Settings.VarType.Boolean);
		local fpsSetting = Settings.RegisterProxySetting(category, checkVariable,
			Settings.VarType.Boolean, checkName, getDefaultValue(), getValue, setValue);
		fpsSetting:SetCommitFlags(Settings.CommitFlag.KioskProtected);

		getValue, setValue, getDefaultValue = Settings.CreateCVarAccessorClosures(fpsCVar, Settings.VarType.Number);
		local fpsSliderSetting = Settings.RegisterProxySetting(category, fpsVariable,
			Settings.VarType.Number, name, getDefaultValue(), getValue, setValue);
		fpsSliderSetting:SetCommitFlags(Settings.CommitFlag.KioskProtected);

		local minValue, maxValue, step = 8, 300, 1;
		local options = Settings.CreateSliderOptions(minValue, maxValue, step);
		options:SetLabelFormatter(MinimalSliderWithSteppersMixin.Label.Right, FormatFPS);

		local initializer = CreateSettingsCheckboxSliderInitializer(
			fpsSetting, name, tooltip,
			fpsSliderSetting, options, name, tooltip);
		layout:AddInitializer(initializer);
	end

	AddFPSRow("useMaxFPS", "maxFPS", "PROXY_FOREGROUND_FPS_ENABLED", "PROXY_FOREGROUND_FPS", MAXFPS_CHECK, MAXFPS, OPTION_MAXFPS_CHECK);
	AddFPSRow("useMaxFPSBk", "maxFPSBk", "PROXY_BACKGROUND_FPS_ENABLED", "PROXY_BACKGROUND_FPS", MAXFPSBK_CHECK, MAXFPSBK, OPTION_MAXFPSBK_CHECK);
end

-- ---------------------------------------------------------------------------
-- Network
-- ---------------------------------------------------------------------------

-- Retail's own page (Blizzard_SettingsDefinitions_Shared\Network.lua). Retail
-- has an Advanced Combat Logging checkbox there; here one dropdown sets the
-- three cvars the combat log files follow, as each needs the one before it:
-- classicCombatLogging (the Classic file), advancedCombatLogging (its
-- advanced data), advancedCombatLoggingMovement (the movement file).
local COMBAT_LOG_OFF, COMBAT_LOG_STANDARD, COMBAT_LOG_ADVANCED, COMBAT_LOG_MOVEMENT = 0, 1, 2, 3;

local function RegisterNetwork()
	local category = Settings.RegisterVerticalLayoutCategory(NETWORK_LABEL);
	Settings.RegisterCategory(category);

	local function GetValue()
		if ( not C_CVar.GetCVarBool("classicCombatLogging") ) then
			return COMBAT_LOG_OFF;
		elseif ( not C_CVar.GetCVarBool("advancedCombatLogging") ) then
			return COMBAT_LOG_STANDARD;
		elseif ( not C_CVar.GetCVarBool("advancedCombatLoggingMovement") ) then
			return COMBAT_LOG_ADVANCED;
		end
		return COMBAT_LOG_MOVEMENT;
	end
	local function SetValue(value)
		SetCVar("classicCombatLogging", value >= COMBAT_LOG_STANDARD and "1" or "0");
		SetCVar("advancedCombatLogging", value >= COMBAT_LOG_ADVANCED and "1" or "0");
		SetCVar("advancedCombatLoggingMovement", value >= COMBAT_LOG_MOVEMENT and "1" or "0");
	end
	local function GetOptions()
		local container = Settings.CreateControlTextContainer();
		container:Add(COMBAT_LOG_OFF, CLASSICAPI_CHOICE_OFF, CLASSICAPI_COMBAT_LOG_OFF_TOOLTIP);
		container:Add(COMBAT_LOG_STANDARD, CLASSICAPI_COMBAT_LOG_STANDARD, CLASSICAPI_COMBAT_LOG_STANDARD_TOOLTIP);
		container:Add(COMBAT_LOG_ADVANCED, ADVANCED_COMBAT_LOGGING, OPTION_TOOLTIP_ADVANCED_COMBAT_LOGGING);
		container:Add(COMBAT_LOG_MOVEMENT, CLASSICAPI_COMBAT_LOG_MOVEMENT, CLASSICAPI_LOG_MOVEMENT_TOOLTIP);
		return container:GetData();
	end
	local setting = Settings.RegisterProxySetting(category, "PROXY_CLASSICAPI_COMBAT_LOG_FILE", Settings.VarType.Number, CLASSICAPI_COMBAT_LOG_FILE, COMBAT_LOG_STANDARD, GetValue, SetValue);
	Settings.CreateDropdown(category, setting, GetOptions, CLASSICAPI_COMBAT_LOG_FILE_TOOLTIP);
end

-- ---------------------------------------------------------------------------
-- Advanced
-- ---------------------------------------------------------------------------

local function RegisterAdvanced()
	local category, layout = Settings.RegisterVerticalLayoutCategory(CLASSICAPI_ADVANCED);
	Settings.RegisterCategory(category);
	-- Retail's AdvancedOptions.lua names its page this way; the damage meter's
	-- Settings button opens it.
	Settings.ADVANCED_OPTIONS_CATEGORY_ID = category:GetID();

	local function GetRemember()
		return C_PlayerCache.IsEnabled() and true or false;
	end
	local function SetRemember(value)
		C_PlayerCache.SetEnabled(value);
	end
	local remember = Settings.RegisterProxySetting(category, "PROXY_CLASSICAPI_REMEMBER_PLAYERS", Settings.VarType.Boolean, CLASSICAPI_REMEMBER_PLAYERS, false, GetRemember, SetRemember);
	Settings.CreateCheckbox(category, remember, CLASSICAPI_REMEMBER_PLAYERS_TOOLTIP);

	AddNumberBox(category, "combatLogRetentionTime", CLASSICAPI_COMBAT_LOG_RETENTION, CLASSICAPI_COMBAT_LOG_RETENTION_TOOLTIP);
	AddCVarCheckbox(category, "scriptProfile", CLASSICAPI_SCRIPT_PROFILE, CLASSICAPI_SCRIPT_PROFILE_TOOLTIP);

	-- Damage Meter, as retail's AdvancedOptions.lua sets it up. Here the
	-- auto-reset checkbox is a child of the enable checkbox.
	local sectionNewTagID = "DAMAGE_METER_LABEL";
	layout:AddInitializer(CreateSettingsListSectionHeaderInitializer(DAMAGE_METER_LABEL, nil, sectionNewTagID));

	local function TooltipFn()
		local isAvailable, failureReason = C_DamageMeter.IsDamageMeterAvailable();
		if isAvailable then
			return ENABLE_DAMAGE_METER_TOOLTIP;
		else
			return format("%s|n|n%s", ENABLE_DAMAGE_METER_TOOLTIP, failureReason);
		end
	end

	local damageMeter, damageMeterInitializer = Settings.SetupCVarCheckbox(category, "damageMeterEnabled", ENABLE_DAMAGE_METER, TooltipFn);

	local function AutoResetTooltipFn()
		local isAvailable, failureReason = C_DamageMeter.IsDamageMeterAvailable();
		if isAvailable then
			return AUTO_RESET_DAMAGE_METER_TOOLTIP;
		else
			return format("%s|n|n%s", AUTO_RESET_DAMAGE_METER_TOOLTIP, failureReason);
		end
	end

	local autoReset = AddCVarCheckbox(category, "damageMeterResetOnNewInstance", AUTO_RESET_DAMAGE_METER, AutoResetTooltipFn);
	autoReset:SetParentInitializer(damageMeterInitializer, function() return damageMeter:GetValue(); end);

	-- ClassicAPI: the meter's Visibility setting, which retail changes in Edit
	-- Mode. The meter windows' settings dropdowns change it too, but a window
	-- hidden by In Group, In Combat or Hidden cannot show its dropdown, so this
	-- page keeps a way back, and so it alone offers retail's Hidden (the
	-- choice for a replacement meter that reads C_DamageMeter). The options
	-- are retail's, in its order (EditModeSettingDisplayInfo.lua). The value
	-- lives in ClassicAPI_DamageMeter (load on
	-- demand, DamageMeterSystem.lua); until that addon loads it reads as the
	-- preset's Always, and writing it loads the addon.
	local DAMAGE_METER_ADDON = "ClassicAPI_DamageMeter";
	local function GetVisibility()
		if not IsAddOnLoaded(DAMAGE_METER_ADDON) then
			return Enum.DamageMeterVisibility.Always;
		end
		return DamageMeter:GetSettingValue(DamageMeterSystemSetting.Visibility);
	end
	local function SetVisibility(value)
		if not IsAddOnLoaded(DAMAGE_METER_ADDON) then
			UIParentLoadAddOn(DAMAGE_METER_ADDON);
		end
		DamageMeter:OnSystemSettingChange(DamageMeterSystemSetting.Visibility, value);
	end
	local function GetVisibilityOptions()
		local container = Settings.CreateControlTextContainer();
		container:Add(Enum.DamageMeterVisibility.Always, HUD_EDIT_MODE_SETTING_DAMAGE_METER_VISIBILITY_ALWAYS);
		container:Add(Enum.DamageMeterVisibility.InCombat, HUD_EDIT_MODE_SETTING_DAMAGE_METER_VISIBILITY_IN_COMBAT);
		container:Add(Enum.DamageMeterVisibility.Hidden, HUD_EDIT_MODE_SETTING_DAMAGE_METER_VISIBILITY_HIDDEN);
		container:Add(Enum.DamageMeterVisibility.InGroup, HUD_EDIT_MODE_SETTING_DAMAGE_METER_VISIBILITY_IN_GROUP);
		return container:GetData();
	end
	local visibility = Settings.RegisterProxySetting(category, "PROXY_CLASSICAPI_DAMAGE_METER_VISIBILITY", Settings.VarType.Number, HUD_EDIT_MODE_SETTING_DAMAGE_METER_VISIBILITY, Enum.DamageMeterVisibility.Always, GetVisibility, SetVisibility);
	local visibilityInitializer = Settings.CreateDropdown(category, visibility, GetVisibilityOptions, CLASSICAPI_DAMAGE_METER_VISIBILITY_TOOLTIP);
	visibilityInitializer:SetParentInitializer(damageMeterInitializer, function() return damageMeter:GetValue(); end);
end

SettingsRegistrar:AddRegistrant(function()
	Settings.GetOrCreateSettingsGroup(nil, 1);

	RegisterInteractKey();
	RegisterActionTargeting();
	RegisterCombat();
	RegisterCamera();
	RegisterGamepad();
	RegisterBags();
	RegisterInterface();
	RegisterSocial();
	RegisterTextToSpeech();
	RegisterGraphics();
	RegisterNetwork();
	RegisterAdvanced();
end);
