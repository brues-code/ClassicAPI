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

#include "Game.h"
#include "Offsets.h"
#include "gx/Device.h"
#include "model/M2.h"
#include "model/Teardown.h"
#include <cmath>
#include <unordered_map>
#include <unordered_set>
#include <vector>
// Offsets.h declares these three identifiers in global scope.
#define D3DTOP_SELECTARG1 SDK_SELECTARG1
#define D3DTOP_SELECTARG2 SDK_SELECTARG2
#define D3DTOP_MODULATE SDK_MODULATE
#include <d3d9.h>
#undef D3DTOP_SELECTARG1
#undef D3DTOP_SELECTARG2
#undef D3DTOP_MODULATE

namespace Model::PortraitClip {
namespace {
// Frame methods and teardown receive a pane, but the renderer receives its
// private M2 scene. Keep both lookups independent of the number of portraits.
std::unordered_map<void *, void *> scenesByPane;
std::unordered_set<void *> clippedScenes;

void Forget(void *pane) {
    auto it = scenesByPane.find(pane);
    if (it == scenesByPane.end())
        return;
    clippedScenes.erase(it->second);
    scenesByPane.erase(it);
}

bool RegisterScene(void *pane, void *scene) {
    if (!scene || !clippedScenes.insert(scene).second)
        return false;
    scenesByPane.emplace(pane, scene);
    return true;
}

const Teardown::AutoSubscribe cleanup{&Forget};

IDirect3DDevice9 *Device() {
    if (!Gx::IsD3d())
        return nullptr;
    auto dev = Game::Read<void *>(Offsets::VAR_GX_DEVICE);
    if (!Game::Read<int>(dev, Offsets::OFF_GXDEVD3D_ALIVE))
        return nullptr;
    return Game::Read<IDirect3DDevice9 *>(dev, Offsets::OFF_GXDEVD3D_DEVICE9);
}

// Clears depth to the near plane outside the ellipse inscribed in the live
// viewport, so depth-tested geometry there fails. No state changes, render
// targets, resources or scene copies.
//
// The viewport, not the frame's rect, is the right box. SimpleModelDraw
// (0x76D240) clamps the rect to the screen for the viewport but builds the
// projection over the unclamped rect, so a portrait partly off the screen is
// squashed into the visible strip, not cropped. The ellipse in the viewport
// is the circle squashed the same way; a square portrait on screen gets a
// circle.
void Clip() {
    auto dev = Device();
    if (!dev)
        return;
    D3DVIEWPORT9 v{};
    if (FAILED(dev->GetViewport(&v)) || v.Width == 0 || v.Height == 0)
        return;
    const int x = int(v.X), y = int(v.Y), w = int(v.Width), h = int(v.Height);
    // Two spans per row at most. The viewport grows with the resolution and
    // UI scale, so the list is sized from it, not from a fixed bound.
    static std::vector<D3DRECT> rects;
    rects.resize(2 * size_t(h));
    DWORD count = 0;
    const double rx = 0.5 * w, ry = 0.5 * h;
    for (int i = 0; i < h; ++i) {
        const double t = (i + 0.5 - ry) / ry;
        const double half = t * t < 1.0 ? rx * std::sqrt(1.0 - t * t) : 0.0;
        const int n = int(std::ceil(rx - half - 0.5));
        if (n <= 0)
            continue;
        rects[count++] = {x, y + i, x + n, y + i + 1};
        rects[count++] = {x + w - n, y + i, x + w, y + i + 1};
    }
    if (count)
        dev->Clear(count, rects.data(), D3DCLEAR_ZBUFFER, 0, 0.0f, 0);
}

using DrawFn = void(__thiscall *)(void *, uint32_t);
DrawFn original = nullptr;
void __fastcall Draw(void *scene, void *, uint32_t pass) {
    if (pass == 0 && !clippedScenes.empty() && clippedScenes.count(scene))
        Clip();
    original(scene, pass);
}
const Game::HookAutoRegister drawHook{Offsets::FUN_M2SCENE_DRAW, reinterpret_cast<void *>(&Draw),
                                      reinterpret_cast<void **>(&original)};

int __fastcall Enable(void *L) {
    void *pane = Game::Lua::ResolveModel(L);
    if (!pane)
        return 0;
    Forget(pane);
    // Only the device kind gates registration: a lost device (alt-tabbed full
    // screen) comes back, and each draw checks it again (Clip).
    const bool active = Game::Lua::ToBoolean(L, 2) && Gx::IsD3d() && original &&
                        RegisterScene(pane, Pane::Scene(pane));
    Game::Lua::PushBool(L, active);
    return 1;
}

const Game::Lua::FrameMethodEntry methods[] = {{"SetPortraitClip", &Enable}};
const Game::Doc::Field args[] = {Game::Doc::Req("enabled", "bool")};
const Game::Doc::Field enabled[] = {Game::Doc::Req("active", "bool")};
const Game::Doc::Function setDoc{"Turns circular clipping of the portrait on or off.", args, enabled,
                                 nullptr, true};
const Game::Doc::Method docs[] = {{"SetPortraitClip", &setDoc}};
void RegisterLuaFunctions() {
    Game::Lua::RegisterFrameMethods(reinterpret_cast<void *>(Offsets::VAR_MODEL_METHOD_REGISTRY),
                                    methods, docs);
}
const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};
} // namespace
} // namespace Model::PortraitClip
