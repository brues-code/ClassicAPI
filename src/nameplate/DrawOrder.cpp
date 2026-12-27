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

// Which nameplate draws on top, as the 3.80.2 client orders them each frame
// (FUN_1419B5B60, sort FUN_1419B7CA0): by focus rank (NamePlate::Focus), then
// the plate farthest from the camera first, each at a frame level above the
// one before. So the target draws over every other plate, then the soft
// targets, then a near plate over a far one. Forever 1.60.1 does the same
// (14240be00 / 14240dec0). Chat bubbles stay above every plate: 3.80.2 starts
// plates at level 100 and bubbles at 300 (FUN_1418EB510).
//
// 1.12 builds every plate at one level, so plates that overlap draw into each
// other. It does order its chat bubbles this way itself: UpdateChatBubbles
// (0x004B1060) gives them levels 2, 3, ... from the farthest to the nearest,
// with the level setter used here.
//
// This runs only while nameplateStackingTypes stacks plates. Where it differs
// from 3.80.2:
//   - only plates that overlap are raised, each just above the plates it
//     covers. The others share their levels, and so their draw batches;
//   - a plate is raised by its whole range of levels, the frames an addon put
//     on it included, so no part of one plate draws between parts of another;
//   - the levels are raised for the draw pass only: after the last OnUpdate,
//     and back once the pass is over, before any event or timer. 1.12's
//     SetFrameLevel leaves a frame's children where they are, so an addon that
//     sets the level of a raised plate would tear it from its children a
//     little more each time;
//   - handlers run inside the pass too (OnEnter, a plate's OnShow and OnHide),
//     and may set the level of any frame on a plate. So each raised frame goes
//     back to its own old level, and one that a handler gave another level
//     keeps that. Moving the children back with their parent instead, as they
//     went up, left those of a frame a handler had put back too high for good.
//     The next raise then started from there, and the levels doubled until the
//     client had no memory for their nodes;
//   - a plate that the engine lets go of inside the pass goes back at once
//     (OnRelease). It can show another unit before the pass is over, and its
//     OnShow would work levels out from the raised ones.
//
// The mouse list keeps frames of one level in the order they joined it
// (RegisterForEvent, 0x00764AA0), and a level change makes a frame join again.
// So the plates go back front to back, which leaves the plate on top the first
// to take the mouse between two draws. For that, the bottom plate of a pile is
// raised as well, by one level.

#include "nameplate/DrawOrder.h"

#include "Game.h"
#include "Offsets.h"
#include "frame/BoundsRect.h"
#include "frame/Destruction.h"
#include "frame/Layout.h"
#include "nameplate/Focus.h"
#include "nameplate/Stacking.h"
#include "nameplate/Walk.h"
#include "storm/List.h"
#include "tick/FrameTick.h"
#include "unit/Position.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace NamePlate::DrawOrder {

namespace {

using Frame::Layout::Rect;

struct Plate {
    void *frame;
    int focus;
    float distance; // from the camera, squared
    int index;      // the nameplateN number, for plates at one distance
    Rect rect;      // all it draws
    int low, high;  // the levels it draws at
    int raise;
};

struct Raised {
    void *root; // the plate or the bubble it is on, or is
    void *frame;
    int before;
    int level; // the level it was raised to
};

std::vector<Plate> g_plates;
// The roots back to front, each with the frames on it, parents first.
std::vector<Raised> g_raised;

int LevelOf(const void *frame) { return Game::Read<int>(frame, Offsets::OFF_FRAME_LEVEL); }

// With `children`, the frame's children move by as many levels.
void SetLevel(void *frame, int level, bool children) {
    using SetFrameLevel_t = void(__thiscall *)(void *frame, int level, int children);
    reinterpret_cast<SetFrameLevel_t>(Offsets::FUN_FRAME_SET_FRAME_LEVEL)(frame, level, children ? 1 : 0);
}

// The frames the level setter moves with `frame`: the children of its stratum,
// and theirs.
void Record(void *root, void *frame) {
    g_raised.push_back({root, frame, LevelOf(frame), 0});
    const int strata = Game::Read<int>(frame, Offsets::OFF_FRAME_STRATA);
    Game::ForEachFrameListObject(frame, Offsets::OFF_FRAME_CHILD_LIST, [root, strata](void *child) {
        if (Game::Read<int>(child, Offsets::OFF_FRAME_STRATA) == strata)
            Record(root, child);
    });
}

void Raise(void *root, int by) {
    const size_t first = g_raised.size();
    Record(root, root);
    SetLevel(root, LevelOf(root) + by, true);
    for (size_t i = first; i < g_raised.size(); ++i)
        g_raised[i].level = LevelOf(g_raised[i].frame);
}

// Puts back the frames of one root, g_raised[first] up to `end`. A frame that a
// handler gave another level keeps it, but joins the mouse list again in its
// turn like the others.
void PutBack(size_t first, size_t end) {
    for (size_t i = first; i < end; ++i) {
        const Raised &r = g_raised[i];
        const int now = LevelOf(r.frame);
        if (now != r.level)
            SetLevel(r.frame, r.level, false);
        SetLevel(r.frame, now != r.level ? now : r.before, false);
    }
}

void Lower() {
    for (size_t end = g_raised.size(); end > 0;) {
        size_t first = end - 1;
        while (first > 0 && g_raised[first - 1].root == g_raised[first].root)
            --first;
        PutBack(first, end);
        end = first;
    }
    g_raised.clear();
}

// The levels a frame and its shown children draw at. A child of another
// stratum does not follow its parent's level, so it does not count.
void AddLevels(void *frame, int &low, int &high) {
    const int level = LevelOf(frame);
    low = std::min(low, level);
    high = std::max(high, level);
    const int strata = Game::Read<int>(frame, Offsets::OFF_FRAME_STRATA);
    Game::ForEachFrameListObject(frame, Offsets::OFF_FRAME_CHILD_LIST, [&](void *child) {
        if (Game::Read<int>(child, Offsets::OFF_FRAME_VISIBLE) != 0 &&
            Game::Read<int>(child, Offsets::OFF_FRAME_STRATA) == strata)
            AddLevels(child, low, high);
    });
}

// The shown plates, back to front.
void Collect(const float eye[3]) {
    g_plates.clear();
    NamePlate::Walk::ForEachNamePlatedUnit([eye](const uint8_t *unit, const uint8_t *frame, uint64_t guid) {
        Plate p{};
        float at[3];
        p.frame = const_cast<uint8_t *>(frame);
        if (!Unit::Position::Read(const_cast<uint8_t *>(unit), at) || !Frame::BoundsRect::Of(p.frame, p.rect))
            return;
        const float dx = eye[0] - at[0], dy = eye[1] - at[1], dz = eye[2] - at[2];
        p.distance = dx * dx + dy * dy + dz * dz;
        p.focus = NamePlate::Focus::Rank(guid);
        p.index = NamePlate::Events::IndexOf(guid);
        p.low = p.high = LevelOf(p.frame);
        AddLevels(p.frame, p.low, p.high);
        g_plates.push_back(p);
    });
    std::sort(g_plates.begin(), g_plates.end(), [](const Plate &a, const Plate &b) {
        if (a.focus != b.focus)
            return a.focus < b.focus;
        if (a.distance != b.distance)
            return a.distance > b.distance;
        return a.index < b.index;
    });
}

bool Intersects(const Rect &a, const Rect &b) {
    return a.left < b.right && b.left < a.right && a.bottom < b.top && b.bottom < a.top;
}

// Every chat bubble goes above `top`, keeping their order. The list's first
// bubble is the farthest, at the lowest level.
void RaiseBubbles(int top) {
    int by = 0;
    uintptr_t node = Game::Read<uintptr_t>(Offsets::VAR_CHAT_BUBBLE_LIST_HEAD);
    while (Storm::IsNode(node)) {
        void *bubble = reinterpret_cast<void *>(node);
        if (by == 0 && (by = top + 1 - LevelOf(bubble)) <= 0)
            return;
        Raise(bubble, by);
        node = Game::Read<uintptr_t>(bubble, Offsets::OFF_CHAT_BUBBLE_LINK_NEXT);
    }
}

void BeforeDraw() {
    Lower();
    void *world = Game::Read<void *>(Offsets::VAR_GAME_STATE_PTR);
    const void *camera =
        world != nullptr ? Game::Read<void *>(world, Offsets::OFF_GAME_STATE_CAMERA_PTR) : nullptr;
    if (camera == nullptr || !NamePlate::Stacking::IsOn())
        return;
    Collect(Game::Ptr<float>(camera, Offsets::OFF_CAMERA_POSITION));

    int top = 0;
    for (size_t i = 0; i < g_plates.size(); ++i) {
        Plate &p = g_plates[i];
        for (size_t k = 0; k < g_plates.size(); ++k) {
            const Plate &q = g_plates[k];
            if (k == i || !Intersects(p.rect, q.rect))
                continue;
            p.raise = std::max(p.raise, k < i ? q.high + q.raise + 1 - p.low : 1);
        }
        if (p.raise > 0)
            Raise(p.frame, p.raise);
        top = std::max(top, p.high + p.raise);
    }
    if (!g_raised.empty())
        RaiseBubbles(top);
}

const Tick::FrameTick::AutoSubscribeAfterUpdate _before{&BeforeDraw};
const Tick::FrameTick::AutoSubscribeAfterDraw _after{&Lower};

void OnFrameDestroyed(void *frame) {
    g_raised.erase(std::remove_if(g_raised.begin(), g_raised.end(),
                                  [frame](const Raised &r) { return r.frame == frame; }),
                   g_raised.end());
}

const Frame::Destruction::AutoSubscribe _destroyed{&OnFrameDestroyed};

// The frames are gone with the UI.
void ForgetFrames() { g_raised.clear(); }

const Game::ReloadAutoRegister _reload{&ForgetFrames};

} // namespace

void OnRelease(const void *plate) {
    const auto isOn = [plate](const Raised &r) { return r.root == plate; };
    const auto first = std::find_if(g_raised.begin(), g_raised.end(), isOn);
    const auto end = std::find_if_not(first, g_raised.end(), isOn);
    PutBack(first - g_raised.begin(), end - g_raised.begin());
    g_raised.erase(first, end);
}

} // namespace NamePlate::DrawOrder
