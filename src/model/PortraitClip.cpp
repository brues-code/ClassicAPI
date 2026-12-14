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
std::unordered_map<void *, int> statusByScene;

void Forget(void *pane) {
    auto it = scenesByPane.find(pane);
    if (it == scenesByPane.end())
        return;
    statusByScene.erase(it->second);
    scenesByPane.erase(it);
}

bool RegisterScene(void *pane, void *scene) {
    if (!scene || !statusByScene.try_emplace(scene, 0).second)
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

// Clear depth only, at the near plane outside a pixel-centred circle.
// No state changes, render targets, resources or scene copies.
int Clip() {
    auto dev = Device();
    if (!dev)
        return -1;
    D3DVIEWPORT9 v{};
    if (FAILED(dev->GetViewport(&v)))
        return -2;
    const int w = int(v.Width), h = int(v.Height);
    if (w < 8 || h < 8 || w > 256 || h > 256 || std::abs(w - h) > 2)
        return -3;
    const int x = int(v.X), y = int(v.Y);
    D3DRECT rects[512];
    DWORD count = 0;
    const double r = 0.5 * (w < h ? w : h);
    for (int i = 0; i < h; ++i) {
        const double dy = i + 0.5 - h * 0.5;
        const double d = r * r - dy * dy;
        const int n = int(std::ceil(0.5 * w - (d > 0 ? std::sqrt(d) : 0) - 0.5));
        if (n <= 0)
            continue;
        rects[count++] = {x, y + i, x + n, y + i + 1};
        rects[count++] = {x + w - n, y + i, x + w, y + i + 1};
    }
    return count && SUCCEEDED(dev->Clear(count, rects, D3DCLEAR_ZBUFFER, 0, 0.0f, 0)) ? 1 : -4;
}

using DrawFn = void(__thiscall *)(void *, uint32_t);
DrawFn original = nullptr;
void __fastcall Draw(void *scene, void *, uint32_t pass) {
    if (pass == 0 && !statusByScene.empty()) {
        auto it = statusByScene.find(scene);
        if (it != statusByScene.end())
            it->second = Clip();
    }
    original(scene, pass);
}
const Game::HookAutoRegister drawHook{Offsets::FUN_M2SCENE_DRAW, reinterpret_cast<void *>(&Draw),
                                      reinterpret_cast<void **>(&original)};

int __fastcall Enable(void *L) {
    void *pane = Game::Lua::ResolveModel(L);
    if (!pane)
        return 0;
    Forget(pane);
    const bool active = Game::Lua::ToBoolean(L, 2) && Device() && original &&
                        RegisterScene(pane, Pane::Scene(pane));
    Game::Lua::PushBool(L, active);
    return 1;
}

int __fastcall Status(void *L) {
    auto it = scenesByPane.find(Game::Lua::ResolveModel(L));
    if (it == scenesByPane.end())
        return 0;
    auto status = statusByScene.find(it->second);
    if (status == statusByScene.end())
        return 0;
    Game::Lua::PushNumber(L, status->second);
    return 1;
}

const Game::Lua::FrameMethodEntry methods[] = {{"SetPortraitClip", &Enable},
                                               {"GetPortraitClipStatus", &Status}};
const Game::Doc::Field args[] = {Game::Doc::Req("enabled", "bool")};
const Game::Doc::Field enabled[] = {Game::Doc::Req("active", "bool")};
const Game::Doc::Field result[] = {Game::Doc::Req("status", "number")};
const Game::Doc::Function setDoc{"Enable experimental circular portrait depth clipping.", args,
                                 enabled};
const Game::Doc::Function getDoc{"Return the last depth clip result.", {}, result};
const Game::Doc::Method docs[] = {{"SetPortraitClip", &setDoc}, {"GetPortraitClipStatus", &getDoc}};
void Register() {
    Game::Lua::RegisterFrameMethods(reinterpret_cast<void *>(Offsets::VAR_MODEL_METHOD_REGISTRY),
                                    methods, docs);
}
const Game::ModuleAutoRegister reg{&Register};
} // namespace
} // namespace Model::PortraitClip
