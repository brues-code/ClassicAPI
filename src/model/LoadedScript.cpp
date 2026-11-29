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

// The OnModelLoaded script of Model frames (Model, PlayerModel, DressUpModel,
// TabardModel), as 3.80.2 runs it.
//
// 3.80.2's CSimpleModel::SetModelInstance (0x1428C8340) gives the new model a
// load-complete callback (0x1428C8670): the frame's model-ready virtual
// (+0x3A8: camera, bounds, and PlayerModel's unit camera), then OnModelLoaded
// with no arguments. The callback runs once the model and its child models
// have loaded, or inside SetModelInstance when they already have. 1.12's
// SetModelInstance (0x0076CD30) installs the same kind of callback
// (0x0076CDF0, the model-ready slot 39), and SetLoadedCallback runs it at once
// for a loaded model. So that callback is replaced with one that runs the
// engine's, then queues the frame.
//
// The queue runs where no build is in progress: after the Lua Model:SetModel,
// after the PlayerModel unit build and display build (their engine calls, the
// unit one in DressUp.cpp), and at the head of each UI frame for a model that
// loaded later. A model loads from the file loader or from an IsLoaded wait
// inside other engine code, so no handler runs there. The unit build also
// keeps using its model after SetModelInstance returns, and a handler's
// SetUnit could free that model. A frame is queued only when it has a handler
// as its model loads, as 3.80.2 runs the handler the frame has then.

#include "model/LoadedScript.h"

#include "Common.h"
#include "Game.h"
#include "Offsets.h"
#include "frame/ExtraScripts.h"
#include "frame/ScriptArgs.h"
#include "tick/FrameTick.h"

#include <vector>

namespace Model::LoadedScript {
namespace {

using Loaded_t = void(__fastcall *)(void *model, void *frame);
using BuildFromDisplay_t = void(__thiscall *)(void *pane, const void *record);

const Frame::ExtraScripts::Script g_onModelLoaded{"onmodelloaded", Offsets::VAR_MODEL_LUA_TYPE_ID};

std::vector<void *> g_pending; // frames whose model has loaded, in load order

void __fastcall OnModelReady(void *model, void *frame) {
    reinterpret_cast<Loaded_t>(Offsets::FUN_SIMPLEMODEL_LOADED_CALLBACK)(model, frame);
    if (g_onModelLoaded.Slot(frame) != nullptr)
        g_pending.push_back(frame);
}

void __fastcall BuildFromDisplay(void *pane, void * /*edx*/, const void *record) {
    reinterpret_cast<BuildFromDisplay_t>(Offsets::FUN_PLAYERMODEL_ATTACH_DISPLAY_MODEL)(pane, record);
    RunScripts();
}

int __fastcall Script_SetModel(void *L) {
    const int n = Game::Lua::CallScript(Offsets::FUN_SCRIPT_MODEL_SET_MODEL, L);
    RunScripts();
    return n;
}

const Game::Lua::FrameMethodEntry g_methods[] = {
    {"SetModel", &Script_SetModel},
};

const Game::Doc::Field kSetModelArgs[] = {
    Game::Doc::Req("file", "cstring", "The path of a model file."),
};
const Game::Doc::Function kSetModel{
    "Shows a model file on the frame. Raises an error when the file makes no model.",
    kSetModelArgs, {}};
const Game::Doc::Method g_methodDocs[] = {
    {"SetModel", &kSetModel},
};

// The glue screen's models (character select) take the callback too.
void InstallCallback() {
    Common::RedirectSlot(Offsets::SLOT_SIMPLEMODEL_LOADED_CALLBACK,
                         Offsets::FUN_SIMPLEMODEL_LOADED_CALLBACK,
                         reinterpret_cast<const void *>(&OnModelReady));
}

void RegisterLuaFunctions() {
    InstallCallback();
    const uintptr_t displayBuilds[] = {Offsets::CALL_SET_DISPLAY_BUILD,
                                       Offsets::CALL_ON_SHOW_DISPLAY_BUILD};
    for (const uintptr_t site : displayBuilds)
        Common::RedirectCall(site, Offsets::FUN_PLAYERMODEL_ATTACH_DISPLAY_MODEL,
                             reinterpret_cast<const void *>(&BuildFromDisplay));
    Game::Lua::RegisterFrameMethods(reinterpret_cast<void *>(Offsets::VAR_MODEL_METHOD_REGISTRY),
                                    g_methods, g_methodDocs);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};
const Game::GlueModuleAutoRegister _glueReg{&InstallCallback};

// Frames are rebuilt on /reload and on each glue / world switch.
void PrepareForReload() {
    g_pending.clear();
}

const Game::ReloadAutoRegister _reloadReg{&PrepareForReload};
const Tick::FrameTick::AutoSubscribeBefore _tick{&RunScripts};

} // namespace

void RunScripts() {
    while (!g_pending.empty()) {
        std::vector<void *> batch;
        batch.swap(g_pending);
        for (void *frame : batch)
            Frame::ScriptArgs::RunSlot(g_onModelLoaded.Slot(frame), frame);
    }
}

} // namespace Model::LoadedScript
