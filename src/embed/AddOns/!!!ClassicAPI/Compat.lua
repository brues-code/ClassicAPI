if not _G then
    _G = getfenv(0)
end

-- Retail names for what this client already has. Retail's Deprecated files
-- alias the old globals to the C_ functions; here the old globals are the
-- implementations.
C_Container.GetContainerNumSlots = GetContainerNumSlots
C_Container.PickupContainerItem = PickupContainerItem

-- The addon list already leaves out Blizzard's addons, as 3.80.2's does, and
-- ResetDisabledAddOns already rereads the current character's AddOns.txt.
C_AddOns.GetNumAddOns = GetNumAddOns
C_AddOns.ResetDisabledAddOns = ResetDisabledAddOns

-- 3.80.2 answers false always.
function C_AddOns.GetScriptsDisallowedForBeta()
    return false
end

-- This client has no taint, no secret values and no addon restrictions, so
-- every caller is secure, nothing is secret and no restriction is active.
-- An addon with ## UseSecureEnvironment already runs in the global
-- environment.
function issecure()
    return true
end

function issecurevalue(table, key)
    return true
end

function issecretvalue(value)
    return false
end

function forceinsecure()
end

function SwapToGlobalEnvironment()
end

C_RestrictedActions = C_RestrictedActions or {}

function C_RestrictedActions.IsAddOnRestrictionActive(type)
    return false
end

C_CVar.GetCVar = GetCVar
C_CVar.GetCVarDefault = GetCVarDefault
C_CVar.RegisterCVar = RegisterCVar

C_KeyBindings = C_KeyBindings or {}

-- This client's binding list holds each action once.
function C_KeyBindings.GetBindingIndex(action)
    for index = 1, GetNumBindings() do
        if GetBinding(index) == action then
            return index
        end
    end
    return nil
end

-- This client has no custom binding types (retail's push-to-talk key).
function C_KeyBindings.GetCustomBindingType(bindingIndex)
    return nil
end

C_ActionBar = C_ActionBar or {}

-- Retail answers per game type. This client always has a keyring.
function C_ActionBar.ShouldShowKeyring()
    return true
end

-- The engine never sets an action button's check or cooldown by itself in this
-- client, so no button is registered with it.
function C_ActionBar.UnregisterActionUIButton(checkboxFrame)
end

-- No learned spell flies to an action bar in this client, so none waits for
-- its animation.
function C_SpellBook.AbortSpellIntro(spellID)
end

-- This client has no level link, no game rules, no build options and no "move
-- to" pet order that waits for a click.
C_LevelLink = C_LevelLink or {}

function C_LevelLink.IsSpellLocked(spellID)
    return false
end

C_GameRules = C_GameRules or {}

function C_GameRules.IsGameRuleActive(gameRule)
    return false
end

Enum.GameRule = {
    ActionbarIconIntroDisabled = 60,
}

function GetBuildOption(name)
    return nil
end

C_PetInfo = C_PetInfo or {}

function C_PetInfo.IsPetOrderMoveToPending()
    return false
end

-- C_AutoComplete's names come from the DLL. This client has no Battle.net
-- friends to give a presence ID for, and no other realm a name can address.
function C_AutoComplete.GetAutoCompletePresenceID(name)
    return nil
end

function C_AutoComplete.GetAutoCompleteRealms()
    return {}
end

-- C_GossipInfo's window functions come from the DLL. This client has no
-- forced gossip, no option descriptions and no friendship factions. The
-- friendship answers are the ones the Classic client gives for a faction
-- without a friendship record.
function C_GossipInfo.ForceGossip()
    return false
end

function C_GossipInfo.GetCompletedOptionDescriptionString()
    return nil
end

function C_GossipInfo.GetCustomGossipDescriptionString()
    return nil
end

function C_GossipInfo.GetFriendshipReputation(friendshipFactionID)
    local id = tonumber(friendshipFactionID)
    if not id then
        error("Usage: local reputationInfo = C_GossipInfo.GetFriendshipReputation(friendshipFactionID)", 2)
    end
    if id <= 0 then
        return
    end
    return {
        friendshipFactionID = 0,
        standing = 0,
        maxRep = 0,
        text = "",
        texture = 0,
        reaction = "",
        reactionThreshold = 0,
    }
end

function C_GossipInfo.GetFriendshipReputationRanks(friendshipFactionID)
    if not tonumber(friendshipFactionID) then
        error("Usage: local rankInfo = C_GossipInfo.GetFriendshipReputationRanks(friendshipFactionID)", 2)
    end
    return { currentLevel = 0, maxLevel = 0 }
end

-- C_LootHistory's store comes from the DLL. This client rolls no master-loot
-- items, so no history item can be given out by the master looter.
function C_LootHistory.CanMasterLoot(itemIdx, playerIdx)
    if not tonumber(itemIdx) or not tonumber(playerIdx) then
        error("Usage: CanMasterLoot(itemIdx, playerIdx)", 2)
    end
end

function C_LootHistory.GiveMasterLoot(itemIdx, playerIdx)
    if not tonumber(itemIdx) or not tonumber(playerIdx) then
        error("Usage: GiveMasterLoot(itemIdx, playerIdx)", 2)
    end
end

-- This client has no alternate player forms.
function C_PlayerInfo.GetAlternateFormInfo()
    return false, false
end

-- 3.80.2 tests the mirror-image unit flag (UNIT_FLAG2_MIRROR_IMAGE). This
-- client has no such flag and no mirror image.
function C_PlayerInfo.IsMirrorImage()
    return false
end

-- 3.80.2 tests the item-ID target flag (0x200000) of the spell waiting for a
-- target. No spell in this client has that flag.
function SpellCanTargetItemID()
    return false
end

-- Retail marks the settings added in the current version as new. Nothing in
-- this client is new.
function IsNewSettingInCurrentVersion(variable)
    return false
end

function MarkNewSettingAsSeen(variable)
end

-- Classic clients before Wrath answer true: combo points stay on the player
-- in a vehicle. This client has no vehicles.
function UnitIgnoresVehicleComboPoints(unit)
    return true
end

-- SitOrStand is the sit/stand toggle.
ToggleSit = SitOrStand

C_ChatInfo = C_ChatInfo or {}

-- DoEmote finds the emote and its target as 3.80.2's PerformEmote does. The
-- result is true only for an emote the client restricts, and this client
-- restricts none. Its emotes have no movement check, so there is no error to
-- suppress.
function C_ChatInfo.PerformEmote(emoteName, targetName, suppressMoveError)
    DoEmote(emoteName, targetName)
    return false
end

C_PvP.TogglePVP = TogglePVP

-- A fully installed client has nothing to stream or load in the background.
function GetFileStreamingStatus()
    return 0
end

function GetBackgroundLoadingStatus()
    return 0
end
