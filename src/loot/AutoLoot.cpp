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

// Auto-loot as 3.80.2 decides it: the autoLootDefault cvar, the
// AUTOLOOTTOGGLE modified click, and camelot's (_forever_ 1.60.1)
// C_AutoLoot.SetUseAutoLootToggle(useAutoLootToggle).
//
// 1.12 keeps the decision in one byte on the player (OFF_PLAYER_AUTO_LOOT):
// set, the loot response takes everything (AutoLootAll), which then clears
// it. Its writer, CGPlayer_C::SetAutoLoot, also sweeps a window already open
// when it is given a set byte. The value comes from EventIsKeyDown(Shift),
// asked at seven sites (Offsets::CALL_*_AUTOLOOT_KEY): three decide a loot
// (the world right-click, which InteractUnit and
// C_PlayerInteractionManager.InteractUnit also run; the re-interact after a
// declined quest; OpenItem) and four pick the hover cursor, which shows the
// auto-loot cursor while the answer is set. All seven call
// AutoLootKey_h here; the rest of the chain is the engine's.
//
// The answer is 3.80.2's (0x14169F330): autoLootDefault XOR the toggle. The
// toggle is IsModifiedClick("AUTOLOOTTOGGLE") (Shift by default, as 1.12's
// fixed key is), so a rebound modifier now counts. With no modifier set,
// 3.80.2 asks a binding lookup instead (0x141252750 / 0x1412487A0), which
// this port does not follow: the toggle then reads as not held.
//
// A loot window a cast opens (Pick Pocket, Disenchant, Skinning from a
// button) passes none of those sites, so 1.12 reads whatever byte the last
// loot left. 3.80.2 decides these in its SMSG_SPELL_GO handler
// (0x1413D8360..0x1413D84C6), for the active player's own cast, from the
// spell's effects:
//   - Pick Pocket (71), Skinning (95), Skin Player Corpse (116): the byte
//     takes autoLootDefault. The modifier is not read.
//   - Disenchant (99): only when the decision above says auto-loot does the
//     byte take autoLootDefault, so it auto-loots when the cvar is set and
//     the modifier is up.
// (Its other effects there, 107/127/158/261, are not in 1.12.) This port
// writes the same answer from the same packet (Spell::CastPacket's SPELL_GO,
// which runs before the loot response). Two differences, both for 1.12's
// byte living on between loots:
//   - 3.80.2 writes only while the byte is clear, which on a clear byte gives
//     the answers above. Here the byte is whatever the last loot left, so the
//     answer is always written.
//   - A right-clicked skinnable corpse goes through InteractWithSpell, which
//     casts Skinning and THEN calls SetAutoLoot with the right-click's
//     decision (modifier included, or the autoloot argument of another DLL's
//     interact, such as ducielperf's InteractNearest). That call is
//     redirected (Offsets::CALL_INTERACT_WITH_SPELL_SET_AUTO_LOOT) to mark
//     the cast, and the next Skinning SPELL_GO leaves the byte alone. The
//     mark is dropped by that SPELL_GO and by every new decision at a
//     deciding site.
//
// Two other DLLs change the same chain:
//   - vanilla-tweaks' quickloot patch, which Turtle's WoW.exe ships with,
//     flips the two readers of the byte (Offsets::SITE_LOOT_*_AUTOLOOT_JCC),
//     so a CLEAR byte sweeps. It leaves SetAutoLoot's own sweep and
//     AutoLootAll's reset alone, so on such an exe a set byte both asks for
//     the window and sweeps a window or request already open. Here the two
//     readers are put back to stock at the first glue boot, and the patch's
//     intent becomes autoLootDefault's default: 1 when the exe came flipped,
//     so plain loots and the modifier opens the window, as the patch alone
//     does. A set byte then means auto-loot to every part of the engine.
//   - SuperWoW points all seven key reads at a reader of its flag
//     (0x100018F0: `movzx eax, byte [0x100F1301]; ret`), from its DllMain.
//     The flag's only writer is its Lua SetAutoloot (0x10008070:
//     `flag = arg ~= 0`; no argument only reads it), and it starts at 0. It
//     also ORs the flag into the byte when the loot window opens
//     (OpenLootWindow, loot types 2 and 4: Pick Pocket and everything a
//     server sends as it, Skinning, insignia and open-lock loot, and
//     Disenchant). Alone, SuperWoW never auto-loots. An addon such as
//     SuperAPI makes the whole decision through SetAutoloot, Shift
//     included: its "Shift to toggle off" sets the flag to "Shift not
//     held" on every frame.
//     The flag cannot tell "no addon set it" from "an addon set 0", so the
//     call is watched: as the first addon loads, `_G.SetAutoloot` is
//     wrapped (AddOns::LoadState::AutoBeforeLoad, after every DLL's
//     LoadScriptFunctions hook whatever their install order). Once an addon
//     has set it, the reader each site had decides that site and the cast
//     loots, and autoLootDefault, the modifier and SetUseAutoLootToggle do
//     not apply. Before that, they decide and the flag is not read.
//     On an exe that came with the quickloot flip, the addon chose its
//     setting against the flipped readers, where a set byte meant the
//     window (SuperAPI's own help says its options are reversed there), so
//     its answer is read inverted. SuperWoW's OR still sets the byte after
//     the decision, so on such an exe a flag of 1 auto-loots loot types 2
//     and 4 where the flipped readers opened the window; nothing that runs
//     after the OR and before the readers is ours to take.
//     1.25.0 asked the reader only when its own answer was the window, so
//     with Shift held the modifier auto-looted whatever the flag said
//     (issue #179).
//
// SetUseAutoLootToggle is camelot's only (3.80.2 and retail have no
// C_AutoLoot). Its client's code is protected (no plain reference even to
// GetSpellCooldown's name), so its effect is read from its Lua, and it is
// NOT verified against the engine:
//   - Blizzard_GamepadActionBars (MakeInteractAction) sets it to
//     `autoLootOnTap ~= isHoldAction` before each interact, with
//     autoLootOnTap = autoLootDefault, and after a hold sets it back to
//     autoLootOnTap. A tap then follows the cvar and a hold the opposite,
//     and between interacts the value equals the cvar.
//   - ContainerFrame's held open sets true, opens, sets false.
// The reading that fits both: the value is whether to auto-loot, in place
// of autoLootDefault, and the modifier still flips it. ("Counts as the
// modifier held" would make a tap never auto-loot and a hold always, at
// either cvar value, and would invert every mouse click after a pad
// interact while autoLootDefault is 1.) It stays until the next call;
// before the first, and after a reload, autoLootDefault decides.

#include "Common.h"
#include "Game.h"
#include "Offsets.h"
#include "addons/LoadState.h"
#include "bindings/ModifiedClick.h"
#include "cvar/Factory.h"
#include "lua/Arg.h"
#include "spell/CastPacket.h"
#include "spell/Lookup.h"
#include "unit/Identity.h"

#include <intrin.h>
#include <cstdint>

namespace Loot::AutoLoot {

namespace {

CVar::Factory::Handle g_default = nullptr;
// SetUseAutoLootToggle's value: -1 before any call, else 0 / 1.
int g_use = -1;
// InteractWithSpell has set the byte for the Skinning cast it started.
bool g_interactDecided = false;
// The readers came flipped by the quickloot patch (and were put back).
bool g_exeAutoLoots = false;
// The SetAutoloot that `_G.SetAutoloot` held before it was wrapped.
Game::Lua::CFunction g_setAutoloot = nullptr;
// An addon has set the flag through SetAutoloot in this Lua state.
bool g_addonDecides = false;

using KeyRead_t = uint32_t(__fastcall *)(uint32_t key);

struct KeySite {
    uintptr_t call;
    bool decides; // a loot decision, not a hover cursor
    uintptr_t before; // the target the call had before this module took it
};

KeySite g_sites[] = {
    {Offsets::CALL_SPRITE_RIGHT_CLICK_AUTOLOOT_KEY, true, 0},
    {Offsets::CALL_DECLINE_QUEST_AUTOLOOT_KEY, true, 0},
    {Offsets::CALL_OPEN_ITEM_AUTOLOOT_KEY, true, 0},
    {Offsets::CALL_HOVER_UNIT_AUTOLOOT_KEY, false, 0},
    {Offsets::CALL_HOVER_UNIT_FAR_AUTOLOOT_KEY, false, 0},
    {Offsets::CALL_HOVER_CORPSE_AUTOLOOT_KEY, false, 0},
    {Offsets::CALL_HOVER_CORPSE_FAR_AUTOLOOT_KEY, false, 0},
};

// autoLootDefault, or SetUseAutoLootToggle's value in its place.
bool UseAutoLoot() {
    return g_use >= 0 ? g_use != 0 : CVar::Factory::GetInt(g_default, 0) != 0;
}

bool ToggleHeld() { return Bindings::ModifiedClick::IsModifiedClick("AUTOLOOTTOGGLE"); }

// The site's previous target, when an addon's SetAutoloot answers through it.
KeyRead_t AddonReader(const KeySite &site) {
    if (!g_addonDecides || site.before == 0 || site.before == Offsets::FUN_GAMEUI_IS_KEY_DOWN)
        return nullptr;
    return reinterpret_cast<KeyRead_t>(site.before);
}

// The addon's answer from its reader, in the readers' stock meaning.
bool AddonAutoLoots(KeyRead_t reader, uint32_t key) {
    return (reader(key) != 0) != g_exeAutoLoots;
}

// Stands in for `EventIsKeyDown(0)` at every key site: __fastcall(key), 0 or
// 1 (OpenItem tests the result `== 1`). The site is the caller's.
uint32_t __fastcall AutoLootKey_h(uint32_t key) {
    const uintptr_t call = reinterpret_cast<uintptr_t>(_ReturnAddress()) - 5;
    for (const KeySite &site : g_sites) {
        if (site.call != call)
            continue;
        if (site.decides)
            g_interactDecided = false;
        if (const KeyRead_t reader = AddonReader(site))
            return AddonAutoLoots(reader, key) ? 1u : 0u;
        break;
    }
    return UseAutoLoot() != ToggleHeld() ? 1u : 0u;
}

// Stands in for SetAutoloot: notes that an addon set the flag, then runs it.
int __fastcall Script_SetAutoloot_h(void *L) {
    if (Game::Lua::Type(L, 1) > Game::Lua::TYPE_NIL)
        g_addonDecides = true;
    return g_setAutoloot(L);
}

// Wraps `_G.SetAutoloot` when it holds another C function. Each Lua state
// gets the other DLL's function again at its registration, so this runs
// before every addon load and does nothing once the state is wrapped.
void WrapSetAutoloot() {
    void *L = Game::Lua::State();
    if (L == nullptr)
        return;
    constexpr const char *kName = "SetAutoloot";
    Game::Lua::PushString(L, kName);
    Game::Lua::RawGet(L, Game::Lua::GLOBALS_INDEX);
    const Game::Lua::CFunction current = Game::Lua::ToCFunction(L, -1);
    Game::Lua::SetTop(L, -2);
    if (current == nullptr || current == &Script_SetAutoloot_h)
        return;
    g_setAutoloot = current;
    Game::Lua::PushString(L, kName);
    Game::Lua::PushCClosure(L, &Script_SetAutoloot_h, 0);
    Game::Lua::RawSet(L, Game::Lua::GLOBALS_INDEX);
}

const AddOns::LoadState::AutoBeforeLoad _beforeLoad{&WrapSetAutoloot};

// Stands in for InteractWithSpell's `CGPlayer_C::SetAutoLoot(player,
// autoLoot)` (__thiscall, ret 4: ECX the player, EDX unused).
void __fastcall InteractSetAutoLoot_h(void *player, void * /*edx*/, uint32_t autoLoot) {
    g_interactDecided = true;
    using SetAutoLoot_t = void(__thiscall *)(void *, uint32_t);
    reinterpret_cast<SetAutoLoot_t>(Offsets::FUN_PLAYER_SET_AUTO_LOOT)(player, autoLoot);
}

void OnSpellGo(const Spell::CastPacket::Go &g) {
    if (g.header.caster == 0 || g.header.caster != Unit::Identity::PlayerGuid())
        return;
    const uint8_t *spell = Spell::Lookup::RecordForID(static_cast<int>(g.header.spellId));
    if (spell == nullptr)
        return;
    using Spell::Lookup::HasEffect;
    // An addon's SetAutoloot decides cast loots too, through the reader the
    // sites had (all seven had the same one).
    KeyRead_t addon = nullptr;
    for (const KeySite &site : g_sites) {
        addon = AddonReader(site);
        if (addon != nullptr)
            break;
    }
    bool autoLoot = false;
    if (HasEffect(spell, Offsets::SPELL_EFFECT_SKINNING) ||
        HasEffect(spell, Offsets::SPELL_EFFECT_SKIN_PLAYER_CORPSE)) {
        if (g_interactDecided) {
            g_interactDecided = false;
            return;
        }
        autoLoot = addon != nullptr ? AddonAutoLoots(addon, 0) : UseAutoLoot();
    } else if (HasEffect(spell, Offsets::SPELL_EFFECT_PICKPOCKET)) {
        autoLoot = addon != nullptr ? AddonAutoLoots(addon, 0) : UseAutoLoot();
    } else if (HasEffect(spell, Offsets::SPELL_EFFECT_DISENCHANT)) {
        autoLoot = addon != nullptr ? AddonAutoLoots(addon, 0) : UseAutoLoot() && !ToggleHeld();
    } else {
        return;
    }
    auto *player = const_cast<uint8_t *>(Unit::Identity::PlayerObject());
    if (player != nullptr)
        player[Offsets::OFF_PLAYER_AUTO_LOOT] = autoLoot ? 1 : 0;
}

const Spell::CastPacket::AutoGo _spellGo{&OnSpellGo};

constexpr const char *kUsage = "Usage: C_AutoLoot.SetUseAutoLootToggle(useAutoLootToggle)";

int __fastcall Script_SetUseAutoLootToggle(void *L) {
    bool use = false;
    if (!Game::Lua::Arg::Bool(L, 1, kUsage, use))
        return 0;
    g_use = use ? 1 : 0;
    return 0;
}

const Game::Doc::Field kArgs[] = {
    Game::Doc::Req("useAutoLootToggle", "bool",
                   "True to auto-loot, false to open the loot window. The auto-loot modifier "
                   "still gives the opposite."),
};
const Game::Doc::Function kDoc{
    "Sets whether interactions and opened items auto-loot, in place of the autoLootDefault "
    "setting, until the next call.",
    kArgs, {}, "AutoLoot"};

// Whether the reader's jump at `site` is the quickloot patch's `jnz` (after
// `test cl,cl`), and puts the stock `jz` back when it is.
bool UnflipReader(uintptr_t site) {
    const auto *code = reinterpret_cast<const uint8_t *>(site);
    if (code[-2] != 0x84 || code[-1] != 0xC9 || code[0] != Offsets::JCC_OPCODE_JNZ)
        return false;
    const uint8_t jz = Offsets::JCC_OPCODE_JZ;
    Common::PatchBytes(reinterpret_cast<void *>(site), &jz, 1);
    return true;
}

// Cvars are process-global; the first glue boot registers it before any
// world, and unflips the readers before any loot.
void Register() {
    static const bool exeAutoLoots = [] {
        const bool open = UnflipReader(Offsets::SITE_LOOT_OPEN_AUTOLOOT_JCC);
        const bool lastItem = UnflipReader(Offsets::SITE_LOOT_LAST_ITEM_AUTOLOOT_JCC);
        return open || lastItem;
    }();
    g_exeAutoLoots = exeAutoLoots;
    g_default = CVar::Factory::Register("autoLootDefault",
                                        "Automatically loot items when the loot window opens",
                                        Offsets::CVAR_CATEGORY_GAME, exeAutoLoots ? "1" : "0");
}

const Game::GlueModuleAutoRegister _glue{&Register};

// Takes every key site, keeping what it called before. Another DLL that
// rewrites a site after this pass (SuperWoW does from its DllMain, which a
// loader other than VanillaFixes can run later) is taken from on the next.
void TakeKeySites() {
    const auto ours = reinterpret_cast<uintptr_t>(&AutoLootKey_h);
    for (KeySite &site : g_sites) {
        const uintptr_t current = Common::CallTarget(site.call);
        if (current == 0 || current == ours)
            continue;
        if (Common::RedirectCall(site.call, current, reinterpret_cast<const void *>(ours)))
            site.before = current;
    }
}

void RegisterLuaFunctions() {
    TakeKeySites();
    Common::RedirectCall(Offsets::CALL_INTERACT_WITH_SPELL_SET_AUTO_LOOT,
                         Offsets::FUN_PLAYER_SET_AUTO_LOOT,
                         reinterpret_cast<const void *>(&InteractSetAutoLoot_h));
    Game::Lua::RegisterTableFunction("C_AutoLoot", "SetUseAutoLootToggle",
                                     &Script_SetUseAutoLootToggle, &kDoc);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

void PrepareForReload() {
    g_use = -1;
    g_addonDecides = false;
}

const Game::ReloadAutoRegister _reload{&PrepareForReload};

} // namespace

} // namespace Loot::AutoLoot
