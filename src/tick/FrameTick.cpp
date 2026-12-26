// This file is part of ClassicAPI.
//
// ClassicAPI is free software: you can redistribute it and/or modify it under the terms
// of the GNU General Public License as published by the Free Software Foundation, either
// version 3 of the License, or (at your option) any later version.
//
// ClassicAPI is distributed in the hope that it will be useful, but WITHOUT ANY
// WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR
// PURPOSE. See the GNU General Public License for more details.

#include "FrameTick.h"

#include "Common.h"
#include "Game.h"
#include "Offsets.h"

namespace Tick::FrameTick {

namespace {

float g_elapsed = 0.0f;

// FUN_UI_RENDER_ROOT is `__stdcall(const float *bounds, float elapsed)`,
// RET 0x8 (see the Offsets.h note). `elapsed` is the frame delta the UI layout
// pass hands to every frame's per-frame update — the same value OnUpdate
// receives; `bounds` is the layer rect the HLAYER drain passes to every layer,
// which this callback never reads. Both are forwarded untouched; the caller
// discards the return value. Match the convention exactly so the stack stays
// balanced.
using UIRenderRoot_t = void(__stdcall *)(const float *bounds, float elapsed);
UIRenderRoot_t UIRenderRoot_o = nullptr;

void __stdcall UIRenderRoot_h(const float *bounds, float elapsed) {
    g_elapsed = elapsed;
    // The head subscribers run before the frame pass starts; the tail ones
    // after the strata walk is complete. Either way no frame is mid-draw when
    // regions are mutated.
    for (auto *node = AutoSubscribeBefore::head; node != nullptr; node = node->next)
        node->fn();
    UIRenderRoot_o(bounds, elapsed);
    for (auto *node = AutoSubscribeAfterDraw::head; node != nullptr; node = node->next)
        node->fn();
    for (auto *node = AutoSubscribe::head; node != nullptr; node = node->next)
        node->fn();
}

} // namespace

namespace {

// What the drain's call site reached before it was taken: the engine's drain
// (FUN_LAYOUT_QUEUE_DRAIN, `void __cdecl()`), or another DLL's redirect.
uintptr_t g_beforeDrain = 0;

void __cdecl AfterUpdate_h() {
    for (auto *node = AutoSubscribeAfterUpdate::head; node != nullptr; node = node->next)
        node->fn();
    reinterpret_cast<void(__cdecl *)()>(g_beforeDrain)();
}

void TakeOnRegistration() { TakeAfterUpdate(); }

const Game::ModuleAutoRegister _autoreg{&TakeOnRegistration};
const Game::GlueModuleAutoRegister _glueReg{&TakeOnRegistration};

} // namespace

float Elapsed() { return g_elapsed; }

bool TakeAfterUpdate() {
    const auto ours = reinterpret_cast<uintptr_t>(&AfterUpdate_h);
    const uintptr_t current = Common::CallTarget(Offsets::CALL_TOP_UPDATE_SECOND_DRAIN);
    if (current == 0)
        return false;
    if (current == ours)
        return true;
    // Set first: the site calls the thunk as soon as it is written.
    const uintptr_t before = g_beforeDrain;
    g_beforeDrain = current;
    if (Common::RedirectCall(Offsets::CALL_TOP_UPDATE_SECOND_DRAIN, current, reinterpret_cast<const void *>(ours)))
        return true;
    g_beforeDrain = before;
    return false;
}

static const Game::HookAutoRegister _hook{
    Offsets::FUN_UI_RENDER_ROOT,
    reinterpret_cast<void *>(&UIRenderRoot_h),
    reinterpret_cast<void **>(&UIRenderRoot_o)};

} // namespace Tick::FrameTick
