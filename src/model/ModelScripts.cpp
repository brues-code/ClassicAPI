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

// The OnModelLoaded and OnAnimStarted scripts of Model frames (Model,
// PlayerModel, DressUpModel, TabardModel), as 3.80.2 runs them. Both run with
// no arguments.
//
// OnModelLoaded: 3.80.2's CSimpleModel::SetModelInstance (0x1428C8340) gives
// the new model a load-complete callback (0x1428C8670): the frame's
// model-ready virtual (+0x3A8: camera, bounds, and PlayerModel's unit
// camera), then the script. The callback runs once the model and its child
// models have loaded, or inside SetModelInstance when they already have.
// 1.12's SetModelInstance (0x0076CD30) installs the same kind of callback
// (0x0076CDF0, the model-ready slot 39), and SetLoadedCallback runs it at once
// for a loaded model. So that callback is replaced with one that runs the
// engine's, then queues the script.
//
// OnAnimStarted: the same SetModelInstance gives the model an anim-start
// callback (+0x600, 0x1428C7CA0), which the model runs each time a sequence
// starts on one of its bones (0x140EDB4F0): a play, and the next variation the
// done step (0x140EE7E40) starts after a sequence ends. (Its start step skips
// the sequence a bone already plays within its blend time; 1.12's
// PlayAnimation always restarts it, so that is a start here.) 1.12's model
// has no such callback: every sequence starts in PlayAnimation
// (0x007121A0), including the Model frame's replays from its done callback,
// the pane's Stand re-arm and a load's deferred plays. So PlayAnimation is
// hooked, and a play the engine's own lookups say starts a sequence queues
// the script for the Model frame that owns the model. The owner is the done
// callback's argument: SetModelInstance gives the model the frame's done
// callback, and a pane's build its own, both with the frame.
//
// The queue runs where no build is in progress: after the Lua Model:SetModel,
// after the PlayerModel unit build and display build (their engine calls, the
// unit one in DressUp.cpp), and at the head of each UI frame. A model loads
// from the file loader or from an IsLoaded wait inside other engine code, and
// a pane re-arms Stand from its paint, so no handler runs there. The unit
// build also keeps using its model after SetModelInstance returns, and a
// handler's SetUnit could free that model. A script is queued only when the
// frame has a handler for it then, as 3.80.2 runs the handler the frame has.

#include "model/ModelScripts.h"

#include "Common.h"
#include "Game.h"
#include "Offsets.h"
#include "frame/ExtraScripts.h"
#include "frame/ScriptArgs.h"
#include "tick/FrameTick.h"

#include <cstdint>
#include <vector>

namespace Model::Scripts {
namespace {

using Loaded_t = void(__fastcall *)(void *model, void *frame);
using BuildFromDisplay_t = void(__thiscall *)(void *pane, const void *record);
using PlayAnimation_t = void(__thiscall *)(void *model, uint32_t keyBone, uint32_t id, int variation,
                                           uint32_t offset, float speed, int blend, int primary);
using ResolveAnimationId_t = void(__thiscall *)(void *model, uint32_t *out, uint32_t id);
using LookupIndex_t = uint16_t(__fastcall *)(uint32_t id, const void *table);

const Frame::ExtraScripts::Script g_onModelLoaded{"onmodelloaded", Offsets::VAR_MODEL_LUA_TYPE_ID};
const Frame::ExtraScripts::Script g_onAnimStarted{"onanimstarted", Offsets::VAR_MODEL_LUA_TYPE_ID};

struct Pending {
    void *frame;
    const Frame::ExtraScripts::Script *script;
};
std::vector<Pending> g_pending; // in the order the models raised them

PlayAnimation_t g_origPlayAnimation = nullptr;

void Queue(void *frame, const Frame::ExtraScripts::Script &script) {
    if (script.Slot(frame) != nullptr)
        g_pending.push_back({frame, &script});
}

void __fastcall OnModelReady(void *model, void *frame) {
    reinterpret_cast<Loaded_t>(Offsets::FUN_SIMPLEMODEL_LOADED_CALLBACK)(model, frame);
    Queue(frame, g_onModelLoaded);
}

// The Model frame whose model this is, or null.
void *FrameOf(void *model) {
    const auto done = Game::Read<uintptr_t>(model, Offsets::OFF_M2MODEL_DONE_CALLBACK);
    if (done != Offsets::FUN_SIMPLEMODEL_DONE_CALLBACK && done != Offsets::FUN_PLAYERMODEL_ON_ANIM_DONE)
        return nullptr;
    return Game::Read<void *>(model, Offsets::OFF_M2MODEL_DONE_ARG);
}

// PlayAnimation's own gates, with its own lookups: whether the play starts a
// sequence now. An unloaded model defers the play, which comes back through
// PlayAnimation once it loads.
bool StartsSequence(void *model, uint32_t keyBone, uint32_t id) {
    if (Game::Read<int>(model, Offsets::OFF_M2MODEL_LOADED) == 0 || id == 0xFFFFFFFFu)
        return false;
    const auto lookup = reinterpret_cast<LookupIndex_t>(Offsets::FUN_M2_LOOKUP_INDEX);
    const auto *data = Game::Read<const uint8_t *>(Game::Read<void *>(model, Offsets::OFF_M2MODEL_SHARED),
                                                   Offsets::OFF_M2SHARED_DATA);
    const uint32_t bone = keyBone == 0xFFFFFFFFu ? 0 : lookup(keyBone, data + Offsets::OFF_M2DATA_KEY_BONE_LOOKUP);
    if (bone >= Game::Read<uint32_t>(data, Offsets::OFF_M2DATA_BONE_COUNT))
        return false;
    uint32_t resolved = 0;
    reinterpret_cast<ResolveAnimationId_t>(Offsets::FUN_M2MODEL_RESOLVE_ANIMATION_ID)(model, &resolved, id);
    return lookup(resolved & 0xFFFF, data + Offsets::OFF_M2DATA_ANIMATION_LOOKUP) <
           Game::Read<uint32_t>(data, Offsets::OFF_M2DATA_SEQUENCE_COUNT);
}

void __fastcall PlayAnimation_h(void *model, void * /*edx*/, uint32_t keyBone, uint32_t id, int variation,
                                uint32_t offset, float speed, int blend, int primary) {
    void *frame = FrameOf(model);
    const bool started = frame != nullptr && g_onAnimStarted.Slot(frame) != nullptr &&
                         StartsSequence(model, keyBone, id);
    g_origPlayAnimation(model, keyBone, id, variation, offset, speed, blend, primary);
    if (started)
        Queue(frame, g_onAnimStarted);
}

const Game::HookAutoRegister _playHook{Offsets::FUN_M2MODEL_PLAY_ANIMATION,
                                       reinterpret_cast<void *>(&PlayAnimation_h),
                                       reinterpret_cast<void **>(&g_origPlayAnimation)};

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
        std::vector<Pending> batch;
        batch.swap(g_pending);
        for (const Pending &p : batch)
            Frame::ScriptArgs::RunSlot(p.script->Slot(p.frame), p.frame);
    }
}

} // namespace Model::Scripts
