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

// Line of sight as 3.80.2 tests it for soft targeting and for the nameplates'
// occlusion (FUN_1405f48b0, cache FUN_1405f4fe0, test FUN_1405f4940):
//   - each end is a body (FUN_1405f46e0): its position, a radius, and a height
//     80% of the way up its model's box, times its scale. A flat box stands
//     twice its scale;
//   - from the player: when the two are in melee range (FUN_1414c71e0), or
//     when the two bodies overlap, the unit is in sight, from the camera too.
//     Past 150 yards it is out of sight. Otherwise a ray goes from the
//     player's height to the unit's; on a hit both heights halve and the ray
//     goes again, while one of them is above 3 (so only a height above 6 gets
//     a second ray);
//   - from the camera: in sight when the camera is inside the unit's body, out
//     of sight past 150 yards, otherwise the same rays from the camera to the
//     unit's height, which halves;
//   - the answers are kept per unit for 50 to 55 ms, a random time each round,
//     so that the units do not all come due in the same frame. The player's
//     and the camera's are worked out apart, each when it is first asked for.
//
// Where 1.12 differs:
//   - a ray that hits the unit itself is clear in 3.80.2. 1.12's trace
//     (WORLD_TRACE_CLASS_LOS) never hits a unit, so that needs nothing here.
//     It does hit game objects, which would block the ray to themselves;
//     nothing asks about one, so only units are answered for;
//   - 3.80.2's radius is a value of its model that 1.12 does not have. Here it
//     is half the larger width of the box;
//   - 3.80.2 looks from the unit the player moves. Soft targeting here looks
//     from the player, so this does too;
//   - 3.80.2 empties the cache as a whole (FUN_1405f47b0). Here a unit's
//     answers go when nothing has asked for them for a second.

#include "unit/Sight.h"

#include "Game.h"
#include "Offsets.h"
#include "object/Resolve.h"
#include "time/Clock.h"
#include "unit/Identity.h"
#include "unit/Position.h"

#include <algorithm>
#include <iterator>
#include <random>
#include <unordered_map>

namespace Unit::Sight {

namespace {

using Intersect_t = char(__fastcall *)(const float *start, const float *end, int unused,
                                       float *hit, float *t, uint32_t flags);

constexpr float kMaxDistance = 150.0f;
constexpr float kMinHeight = 3.0f;
constexpr float kBodyHeight = 0.8f;
constexpr float kFlat = 2.3841858e-07f;
constexpr float kSamePointSq = 1.0000001e-06f;
constexpr uint32_t kSweepMs = 1000;

struct Body {
    const void *unit;
    float pos[3];
    float radius;
    float height;
};

struct Answers {
    uint32_t expires;
    bool playerDone, playerSees;
    bool cameraDone, cameraSees;
};

std::unordered_map<uint64_t, Answers> g_answers;
uint32_t g_lastSweep = 0;
std::minstd_rand g_random;

bool ReadBody(void *unit, Body &b) {
    if (unit == nullptr || Game::Read<void *>(unit, Offsets::OFF_CGOBJECT_MODEL) == nullptr ||
        !Position::Read(unit, b.pos))
        return false;
    const Box box = ReadBox(unit);
    b.unit = unit;
    b.radius = box.radius;
    b.height = box.height < kFlat ? 2.0f * Game::Read<float>(unit, Offsets::OFF_CGOBJECT_SCALE)
                                  : box.base + kBodyHeight * box.height;
    return true;
}

const float *CameraPosition() {
    const void *worldFrame = Game::Read<void *>(Offsets::VAR_GAME_STATE_PTR);
    const void *camera =
        worldFrame != nullptr
            ? Game::Read<void *>(worldFrame, Offsets::OFF_GAME_STATE_CAMERA_PTR)
            : nullptr;
    return camera != nullptr ? Game::Ptr<float>(camera, Offsets::OFF_CAMERA_POSITION) : nullptr;
}

float FlatDistSq(const float *a, const float *b) {
    const float dx = a[0] - b[0], dy = a[1] - b[1];
    return dx * dx + dy * dy;
}

float DistSq(const float *a, const float *b) {
    const float dz = a[2] - b[2];
    return FlatDistSq(a, b) + dz * dz;
}

bool ClearRay(const float *start, const float *end) {
    if (DistSq(start, end) < kSamePointSq)
        return true;
    float hit[3];
    float t = 1.0f;
    const char blocked = reinterpret_cast<Intersect_t>(Offsets::FUN_CWORLD_INTERSECT)(
        start, end, 0, hit, &t, Offsets::WORLD_TRACE_CLASS_LOS);
    return blocked == 0 || t < 0.0f || t > 1.0f;
}

bool PlayerSees(const Body &player, const Body &unit) {
    if (DistSq(player.pos, unit.pos) >= kMaxDistance * kMaxDistance)
        return false;
    float playerHeight = player.height, unitHeight = unit.height;
    do {
        const float start[3] = {player.pos[0], player.pos[1], player.pos[2] + playerHeight};
        const float end[3] = {unit.pos[0], unit.pos[1], unit.pos[2] + unitHeight};
        if (ClearRay(start, end))
            return true;
        playerHeight *= 0.5f;
        unitHeight *= 0.5f;
    } while (playerHeight > kMinHeight || unitHeight > kMinHeight);
    return false;
}

bool CameraSees(const float *camera, const Body &unit) {
    if (camera[2] > unit.pos[2] && camera[2] < unit.pos[2] + unit.height &&
        FlatDistSq(camera, unit.pos) < unit.radius * unit.radius)
        return true;
    if (DistSq(camera, unit.pos) >= kMaxDistance * kMaxDistance)
        return false;
    float unitHeight = unit.height;
    do {
        const float end[3] = {unit.pos[0], unit.pos[1], unit.pos[2] + unitHeight};
        if (ClearRay(camera, end))
            return true;
        unitHeight *= 0.5f;
    } while (unitHeight > kMinHeight);
    return false;
}

// Close enough that nothing can stand between the two: in melee range, or the
// bodies overlap.
bool Touching(const Body &player, const Body &unit) {
    if (Position::InMeleeRange(player.unit, player.pos, unit.unit, unit.pos))
        return true;
    const float reach = player.radius + unit.radius;
    return player.pos[2] < unit.pos[2] + unit.height &&
           unit.pos[2] < player.pos[2] + player.height &&
           FlatDistSq(player.pos, unit.pos) < reach * reach;
}

// 52.5 ms give or take 2.5, cut to whole milliseconds.
uint32_t RoundMs() {
    std::uniform_real_distribution<float> spread(-1.0f, 1.0f);
    return static_cast<uint32_t>(spread(g_random) * 2.5f + 52.5f);
}

void Sweep(uint32_t now) {
    if (Time::Clock::Elapsed(g_lastSweep, now) < kSweepMs)
        return;
    g_lastSweep = now;
    for (auto it = g_answers.begin(); it != g_answers.end();)
        it = Time::Clock::Reached(now, it->second.expires + kSweepMs) ? g_answers.erase(it)
                                                                      : std::next(it);
}

// The unit's answers of this round, emptied when a new round starts.
Answers &Current(uint64_t guid) {
    const uint32_t now = Time::Clock::NowMs();
    Sweep(now);
    const auto [it, added] = g_answers.try_emplace(guid);
    if (added || Time::Clock::Reached(now, it->second.expires))
        it->second = Answers{now + RoundMs()};
    return it->second;
}

} // namespace

Box ReadBox(const void *object) {
    const float scale = Game::Read<float>(object, Offsets::OFF_CGOBJECT_SCALE);
    const float *b = Game::Ptr<float>(object, Offsets::OFF_CGOBJECT_BOUNDS);
    return {0.5f * std::max(b[3] - b[0], b[4] - b[1]) * scale, b[2] * scale,
            (b[5] - b[2]) * scale};
}

bool Sees(uint64_t guid, bool orCamera) {
    Body unit;
    if (!ReadBody(Object::ByGuid(Offsets::TYPEMASK_UNIT, guid), unit))
        return false;
    Answers &a = Current(guid);
    if (!a.playerDone) {
        a.playerDone = true;
        Body player;
        if (ReadBody(const_cast<uint8_t *>(Unit::Identity::PlayerObject()), player)) {
            if (Touching(player, unit))
                a.playerSees = a.cameraDone = a.cameraSees = true;
            else
                a.playerSees = PlayerSees(player, unit);
        }
    }
    if (a.playerSees || !orCamera)
        return a.playerSees;
    if (!a.cameraDone) {
        a.cameraDone = true;
        const float *camera = CameraPosition();
        a.cameraSees = camera != nullptr && CameraSees(camera, unit);
    }
    return a.cameraSees;
}

} // namespace Unit::Sight
