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

// CenterCamera() — 3.80.2's 0x141B56200: ease the follow camera back behind
// its unit, through the camera's own transition setters.
//   1. ArmPitch(15 degrees (0x3E860A92, pi/12), delay 0, factor 0.25, now).
//   2. The yaw that is behind the unit: 0 while the yaw frame is relative
//      (3.80.2's counter +0xC4 below 1, 1.12's OFF_CAMERA_ABSOLUTE_FRAMES;
//      3.80.2's mouselook raises the pitch counter beside it, +0xC8, as
//      1.12's raises +0xA8), else the facing of the unit the camera follows.
//      A target that is not a unit stops here, with the pitch armed.
//   3. ArmYaw(that yaw, delay 0, factor 0.25, now).
// 3.80.2's setters (0x141B65960 / 0x141B65C50) are 1.12's ArmPitch /
// ArmYaw: the same channels, running flags, repeat test and speed-CVar
// duration, so the ease is the one 1.12's auto-return and keys use.
//
// The facing in the absolute frame: 3.80.2 reads the unit's (+0x82C), or an
// object at camera +0x430 when one is set. 1.12 has no such object; it uses
// the facing its own auto-return arms the yaw to in the absolute frame
// (ArmAutoReturn, 0x00510EA6..0x00510F04): the track facing while the camera
// tracks an external move, else the display facing after
// UpdateDisplayFacing.

#include "Game.h"
#include "Offsets.h"
#include "object/Resolve.h"
#include "time/Clock.h"

#include <cstdint>

namespace Camera::Center {

namespace {

using Arm_t = uint32_t(__thiscall *)(void *camera, float target, float delay, float factor,
                                     uint32_t now);
using UpdateDisplayFacing_t = void(__thiscall *)(void *unit);

constexpr float kPitch = 0.2617994f; // 0x3E860A92
constexpr float kFactor = 0.25f;     // 0x3E800000

void *FollowCamera() {
    const uint8_t *world = Game::Read<const uint8_t *>(Offsets::VAR_GAME_STATE_PTR);
    return world != nullptr ? Game::Read<void *>(world, Offsets::OFF_GAME_STATE_CAMERA_PTR)
                            : nullptr;
}

// The yaw that puts the camera behind its unit; false when the target is not
// a unit.
bool BehindYaw(void *camera, float &yaw) {
    if (Game::Read<int32_t>(camera, Offsets::OFF_CAMERA_ABSOLUTE_FRAMES) < 1) {
        yaw = 0.0f;
        return true;
    }
    void *unit = Object::ByGuid(Offsets::TYPEMASK_UNIT,
                                Game::Read<uint64_t>(camera, Offsets::OFF_CAMERA_TARGET_GUID));
    if (unit == nullptr)
        return false;
    if ((Game::Read<uint32_t>(camera, Offsets::OFF_CAMERA_MODE) & Offsets::CAMERA_MODE_TRACK) != 0) {
        yaw = Game::Read<float>(Offsets::VAR_TRACK_FACING);
        return true;
    }
    reinterpret_cast<UpdateDisplayFacing_t>(Offsets::FUN_UNIT_UPDATE_DISPLAY_FACING)(unit);
    yaw = Game::Read<float>(unit, Offsets::OFF_UNIT_DISPLAY_FACING);
    return true;
}

int __fastcall Script_CenterCamera(void * /*L*/) {
    void *camera = FollowCamera();
    if (camera == nullptr)
        return 0;
    const uint32_t now = Time::Clock::NowMs();
    reinterpret_cast<Arm_t>(Offsets::FUN_CAMERA_ARM_PITCH)(camera, kPitch, 0.0f, kFactor, now);
    float yaw;
    if (BehindYaw(camera, yaw))
        reinterpret_cast<Arm_t>(Offsets::FUN_CAMERA_ARM_YAW)(camera, yaw, 0.0f, kFactor, now);
    return 0;
}

const Game::Doc::Function kDoc{
    "Turns the camera back to behind the character, at the normal height.", {}, {},
    "CameraGlobals"};

void RegisterLuaFunctions() {
    Game::Lua::RegisterGlobalFunction("CenterCamera", &Script_CenterCamera, &kDoc);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

} // namespace Camera::Center
