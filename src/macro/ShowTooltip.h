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

#pragma once

#include <cstddef>
#include <cstdint>

// `#showtooltip` / `#show` for action-bar macros.
//
// The engine caches one "primary spell" per macro (`MacroEntry +
// OFF_MACRO_PRIMARY_SPELL`, pet flag at `+IS_PET`) and its slot→spell helper
// (`FUN_ACTION_SLOT_TO_SPELL`) returns it for every macro slot — so cooldown,
// usable, range, current and auto-repeat state for a macro button all follow
// that one field. Vanilla only ever fills it from the first `/cast` line.
//
// This module resolves what a macro shows — its `#showtooltip [conditions]
// value` or `#show`, else its first action line, 3.3.5's rule for every
// macro — on the world tick — conditionals evaluated by the Lua `SecureCmdOptionParse`, the value
// resolved to a spell (the engine's own name resolver) or an item (inventory
// walk) — writes the spell into that same engine field, and repaints the
// affected slots through the engine's own slot-changed notifier. The icon
// (`Macro::IconPath`, a hook on the engine's macro icon getter), tooltip
// (`Tooltip::SetAction`) and item count / cooldown / consumable overrides
// (`Action::ItemState`) read the resolution through `Lookup` / `ForSlot` /
// `LookupPassive`.
//
// Yields entirely when SuperCleveRoidMacros is loaded (it owns macro display
// with its own conditional dialect): every lookup fails, so the overrides
// pass straight through to the engine. A build that sets
// `CleveRoids.ClassicAPIMacroDisplay` drives us through `Publish` instead and
// lifts that wholesale yield.
//
// PUBLISHING. An addon with its own macro parser can hand us the resolution
// and let this module do the display work, instead of replacing
// `GetActionTexture` / `GetActionCooldown` / `IsUsableAction` / … in Lua.
// That is a strictly better deal for it: writing the spell into the engine's
// own per-macro cache is what makes cooldown, range, usable, current and
// auto-repeat correct for a macro button without a single override, and the
// icon reaches two places Lua cannot — the cursor while a macro is dragged,
// and the macro window grid — because both come from an engine getter we
// hook. A published macro is not re-parsed or re-evaluated by us, and it is
// honored even while yielding.

namespace Macro::ShowTooltip {

// Show / ShowTooltip: the body has a `#show` / `#showtooltip` line. Implicit:
// no directive, but action lines to show — 3.3.5 resolves every macro's first
// action, so a question-mark macro shows its icon and its button follows its
// cooldown, count and usable state, while the tooltip stays the engine's.
enum class Kind : uint8_t { None, Implicit, Show, ShowTooltip };
// EquipmentSet: an `/equipset` line (3.80.2's macro line type 7), which shows
// its set's icon and, under `#showtooltip`, its tooltip.
enum class Target : uint8_t { None, Spell, Item, EquipmentSet };

struct Info {
    Kind kind;
    Target target;
    uint32_t spellID; // Target::Spell
    uint32_t isPet;   // Target::Spell — 1 when it resolved from the pet book
    int itemID;       // Target::Item
    uint32_t setID;   // Target::EquipmentSet
    // The directive carries conditions, so its answer can change with nothing
    // to announce it — a modifier going down, a new mouseover. A tooltip built
    // from it has to keep re-reading while the cursor rests on the button.
    bool conditional;
    // The unit the macro's spell is aimed at, 4.3.4's MACRONODE::m_target: the
    // `[@unit]` of the clause that matched, the target a `SetMacroSpell` /
    // `SetMacroItem` named, or whoever the token a `SetMacroDisplay` named
    // points at as of this lookup. 0 means the current target, as for any
    // action.
    uint64_t unit;
};

// What a published value may resolve to: every form a `#showtooltip` value
// takes (`C_Macro.SetMacroDisplay`), a spellbook spell only (`SetMacroSpell`),
// or an item only (`SetMacroItem`).
enum class Accept : uint8_t { Any, Spell, Item };

struct PublishOptions {
    Accept accept = Accept::Any;
    // A unit token or a name the spell is aimed at; null for the current target.
    const char *unit = nullptr;
    // Resolve `unit` at every lookup rather than once, here, so the macro
    // keeps following whoever the token names (a new mouseover, focus or
    // target) with no republish. `unit` must then be a token the engine's
    // resolver accepts: one that resolves once never raises later, since the
    // resolver tells a token's family from its spelling alone.
    bool liveUnit = false;
    // The claim ends when the macro's body is edited, as 4.3.4's SetMacroSpell
    // and SetMacroItem last only until the macro is parsed again. Otherwise it
    // lasts until `Release` or a reload.
    bool untilEdit = false;
};

// Publish the resolution for macro slot `macroSlot` (1-based, as
// `GetMacroInfo` / `GetMacroSpell` index macros). `value` takes the forms a
// `#showtooltip` value takes — a spell name or ID, an item name, `item:N`,
// an item link, an inventory slot, `bag slot`, `equipset:<name>` — and null
// or empty means the publisher's conditions matched nothing, which shows the
// question mark rather than handing the macro back to our parser.
//
// Returns true when the value resolved to a spell, an item or a set. Applies
// immediately: the engine cache is written and the affected buttons repaint
// before it returns, so a publisher can call it straight out of its own
// evaluation.
//
// The published value always drives the icon, cooldown, count and usable
// state. Whether it also replaces the TOOLTIP is the macro body's call: only
// `#showtooltip` hands the tooltip over, while `#show` (icon only) and a body
// with no directive at all keep the engine's macro-name tooltip.
bool Publish(int macroSlot, const char *value, const PublishOptions &options = {});

// Give a published macro back, so our own `#showtooltip` parse resumes for
// it. No-op for a macro that was never published.
void Release(int macroSlot);

// The resolution for a macro (by macroID — what the action table stores) or
// for an action slot (0-based). False when the macro has nothing to show,
// nothing resolved, or the module is yielding. A pending rescan
// / dirty entry is processed on the spot (the engine repaints buttons and
// the Macro UI in the same frame it re-parses an edited macro, before the
// next tick), so readers never see a stale resolution.
bool Lookup(uint32_t macroID, Info *out);
bool ForSlot(int slot0, Info *out);

// `Lookup` without the on-the-spot catch-up — for callers the engine can
// reach from a click or a drag, where re-entering Lua is not safe (the
// catch-up evaluates conditions through `SecureCmdOptionParse` and repaints,
// which fires `ACTIONBAR_SLOT_CHANGED` and runs addon handlers). Reads only
// what the entries already hold, so a resolution can be one world tick
// behind an edit; the tick's own repaint brings the button up to date.
bool LookupPassive(uint32_t macroID, Info *out);

// The name of the macro on action slot `slot0` (0-based), or null when that
// slot holds no macro. Points into the engine's macro entry, so copy it if you
// need it past the current call.
const char *MacroNameForSlot(int slot0);

// True when the macro's own icon is the question mark
// (`INV_Misc_QuestionMark`) — the one icon the directive replaces on the
// action bar and in the Macro UI; any other chosen icon stays.
bool HasQuestionMarkIcon(uint32_t macroID);

// True when the macro's body carries `#showtooltip` by the same parse that
// decides the tooltip handover. Reads the body itself, so it answers while
// the module yields or a publisher owns the macro.
bool HasShowTooltipDirective(uint32_t macroID);

// Texture path of the resolved target: the spell's icon (its active icon
// when `activeIcon`, exactly the engine's toggle-up choice) or the item's
// icon. False (out empty) when nothing resolved or no icon record exists.
bool ResolvedIconPath(const Info &info, bool activeIcon, char *out, size_t outSize);

} // namespace Macro::ShowTooltip
