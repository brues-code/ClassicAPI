// This file is part of ClassicAPI.
//
// ClassicAPI is free software: you can redistribute it and/or modify it under the terms
// of the GNU General Public License as published by the Free Software Foundation, either
// version 3 of the License, or (at your option) any later version.
//
// ClassicAPI is distributed in the hope that it will be useful, but WITHOUT ANY
// WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR
// PURPOSE. See the GNU General Public License for more details.

#pragma once

#include "AutoList.h"

// Shared per-frame tick that fires in BOTH the glue and in-world states — the
// counterpart to Tick::WorldTick, which is world-only.
//
// The hook target is `FUN_UI_RENDER_ROOT` (`0x00764330`), the CSimpleTop
// singleton's per-frame render callback: it runs every frame the UI draws,
// and because the UI root is (re)built on both the world-init and glue-boot
// paths, that includes the login / character-select screens. WorldTick
// (`FUN_WORLD_TICK`) only fires in-world, so UI-object upkeep that must also
// run on glue — inline-texture icon regions being the motivating case —
// belongs here.
//
// HISTORY: an earlier version of this hook was blamed for an in-world chat
// regression and reverted. That regression was actually the LAA pointer-bound
// bug (see the laa-pointer-bounds memory / commit dc61f77's message) rolling
// its allocation dice at the moment the tick moved — the flicker persisted
// after the revert, which already exonerated the hook. This tick is safe.
//
// Semantics vs WorldTick (choose deliberately per subscriber):
//   • WorldTick  = "world simulation advanced" — world state (units, auras,
//     casts, camera) is valid. World-only. Use for gameplay-state upkeep.
//   • FrameTick  = "a UI frame is rendering" — fires always, world state may
//     be absent (glue). Use ONLY for UI-object upkeep safe with no world.
//
// Subscribers run at the **tail** of the render callback (after the UI strata
// walk completes, so no frame is mid-draw and mutating regions is safe;
// mutations take effect next frame). WorldTick's subscribers run from here
// too, in a frame whose walk drew the world. Order across subscribers is
// unspecified.
//
// Module pattern (identical to WorldTick): declare a file-scope
// `static const Tick::FrameTick::AutoSubscribe` in your TU; the constructor
// chains the callback onto the internal list at static-init time.

namespace Tick::FrameTick {

using Callback = void (*)();

using AutoSubscribe = AutoList<struct AutoSubscribeTag, Callback>;

// Subscribers that run at the HEAD of the render callback instead: before
// the frame pass runs any OnUpdate or draws, so a region they change draws in
// this same frame. Nothing is mid-draw there either. Use for UI upkeep that
// must not show a frame late (Duration::TextBinding's text, which has to match
// a timer bar's fill computed in the same pass). Same module pattern and
// unspecified order.
using AutoSubscribeBefore = AutoList<struct AutoSubscribeBeforeTag, Callback>;

// Subscribers that run at the END of the update pass: after every shown
// frame's update (its OnUpdate and animation groups), before the pass's
// second layout drain and the draw pass. For upkeep that must see every
// frame's update of this pass and still show in this frame (a font string
// whose animation changed is re-baked here). They run from the drain's call
// site in CSimpleTop::OnLayerUpdate (Offsets::CALL_TOP_UPDATE_SECOND_DRAIN),
// which TakeAfterUpdate redirects. Same module pattern and unspecified order.
using AutoSubscribeAfterUpdate = AutoList<struct AutoSubscribeAfterUpdateTag, Callback>;

// Subscribers that run right after the draw, before every tail subscriber
// (WorldTick's, which run scripts, among them). For putting back what an
// after-update subscriber changed for the draw alone. Same module pattern and
// unspecified order.
using AutoSubscribeAfterDraw = AutoList<struct AutoSubscribeAfterDrawTag, Callback>;

// Points the drain's call site at the after-update subscribers, keeping what
// it called (the engine's drain, or another DLL's redirect of it) to call
// after them. Runs on every registration pass, game and glue, so a site
// another DLL takes later is taken back. Idempotent; true when the site
// calls the subscribers. A module whose own patches depend on them calls it
// at registration and gates on the result.
bool TakeAfterUpdate();

// The `elapsed` the current frame pass hands to every frame's per-frame
// update — the value `OnUpdate` receives. Latched on entry to the render
// callback, before any `OnUpdate` runs, so every reader in the pass sees its
// own frame's delta. Code that runs earlier in the engine tick (timers,
// packets and their events) runs before the pass and sees the previous pass's
// delta; WorldTick's subscribers, `C_Timer` among them, run at the pass's tail
// and see its own. The engine keeps no persisting
// copy: its accumulator `DAT_00885608` is zeroed once the pass presents.
// 0 before the first pass.
float Elapsed();

} // namespace Tick::FrameTick
