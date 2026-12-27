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

// A default nameplate's alpha, as 3.80.2's plate update works it out each frame
// (FUN_14194e8b0):
//   - a plate is selected when its unit is the target or a soft target
//     (FUN_14194f0f0), and has nameplateSelectedAlpha;
//   - only a locked target dims the others, to nameplateNotSelectedAlpha, and
//     only when that is not negative. Under a loose one (Target::Reason) they
//     keep their no-target alpha: without that, every SoftTargetForce pick
//     dimmed them while no target showed, flickering as the crosshair moved;
//   - in the no-target alpha, a unit that the player does not have in line of
//     sight (Unit::Sight, without the camera) takes nameplateOccludedAlphaMult
//     times it (registered at 0x140196f50, the help text below);
//   - the alpha then moves clamp(elapsed * 0.25 * 60) of the way to the new
//     value each frame (FUN_14194e040): 25% at 60 fps.
//
// The defaults are 1.12's look, not 3.80.2's. nameplateNotSelectedAlpha is 0.5
// (3.80.2: -1, no dimming, so there occlusion shows with a target too).
// nameplateOccludedAlphaMult is 1 (3.80.2: 0.4), and at 1 nothing is tested.
// The alpha glides only into the occluded alpha and back out of it. Every other
// change is made at once, as 1.12 makes it.
//
// 1.12's CGNamePlateFrame::OnUpdate (0x007CB950) picks 0xFF (no target, or the
// target's plate) or 0x7F, and calls the alpha setter only when the plate's
// byte differs from its pick. That compare and call are replaced
// (SITE_NAMEPLATE_ALPHA_WRITE), because a plate at 0xFF whose unit goes out of
// sight would never reach the setter. The plate's Lua OnUpdate runs after it,
// inside the same OnUpdate, so an alpha that a script sets there stays.
//
// Not in 1.12, so not here: the distance alphas (nameplateMinAlpha,
// nameplateMaxAlpha and their distances), so the no-target alpha is 1; and
// widget-only plates, which 3.80.2 always counts as selected.

#include "Common.h"
#include "Game.h"
#include "Offsets.h"
#include "cvar/Character.h"
#include "cvar/Factory.h"
#include "frame/Destruction.h"
#include "nameplate/Focus.h"
#include "target/Reason.h"
#include "unit/Sight.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <unordered_map>

namespace NamePlate::Alpha {

namespace {

using SetFrameAlpha_t = void(__thiscall *)(void *frame, uint32_t alpha);

constexpr float kGlideRate = 0.25f;
constexpr float kSettled = 0.5f / 255.0f;

CVar::Factory::Handle g_selected = nullptr;
CVar::Factory::Handle g_notSelected = nullptr;
CVar::Factory::Handle g_occludedMult = nullptr;

// What a plate shows. Plates are reused, so `guid` tells a new unit.
struct Shown {
    uint64_t guid;
    float alpha;
    bool away; // occluded, or moving back from it
};
std::unordered_map<const void *, Shown> g_shown;

float Clamp01(float v) { return std::min(std::max(v, 0.0f), 1.0f); }

float Value(CVar::Factory::Handle cvar, float fallback) {
    return Clamp01(CVar::Factory::GetFloat(cvar, fallback));
}

// The alpha the plate of `guid` goes to. `engine` is 1.12's own pick: full for
// a plate that is not selected means there is no target. It dims a plate whose
// unit is gone, target or not, and so does this.
float Decide(uint64_t guid, uint8_t engine, bool &occluded) {
    occluded = false;
    if (Focus::Rank(guid) != 0)
        return Value(g_selected, 1.0f);
    if (engine != Offsets::NAMEPLATE_ALPHA_FULL && !Target::Reason::IsLoose() &&
        CVar::Factory::GetFloat(g_notSelected, 0.5f) >= 0.0f)
        return Value(g_notSelected, 0.5f);
    const float mult = Value(g_occludedMult, 1.0f);
    if (mult == 1.0f || Unit::Sight::Sees(guid, false))
        return 1.0f;
    occluded = true;
    return mult;
}

// One frame of the plate towards `target`. A plate with a new unit is there at
// once.
float Step(const void *plate, uint64_t guid, float target, bool occluded, float elapsed) {
    Shown &s = g_shown[plate];
    if (s.guid != guid || !(occluded || s.away)) {
        s = Shown{guid, target, occluded};
        return target;
    }
    const float k = Clamp01(elapsed * kGlideRate * 60.0f);
    s.alpha = (1.0f - k) * s.alpha + k * target;
    if (std::fabs(s.alpha - target) < kSettled) {
        s.alpha = target;
        s.away = occluded;
    } else {
        s.away = true;
    }
    return s.alpha;
}

void __stdcall Update(void *plate, uint32_t engine, float elapsed) {
    const auto guid = Game::Read<uint64_t>(plate, Offsets::OFF_NAMEPLATE_GUID);
    bool occluded;
    const float target = Decide(guid, static_cast<uint8_t>(engine), occluded);
    // Cut to a byte, as 3.80.2 does: the defaults give 1.12's own 0xFF / 0x7F.
    const auto alpha =
        static_cast<uint8_t>(Step(plate, guid, target, occluded, elapsed) * 255.0f);
    if (Game::Read<uint8_t>(plate, Offsets::OFF_FRAME_ALPHA) == alpha)
        return;
    auto *vtable = Game::Read<uintptr_t *>(plate, 0);
    reinterpret_cast<SetFrameAlpha_t>(
        vtable[Offsets::VTBL_FRAME_SET_FRAME_ALPHA / sizeof(uintptr_t)])(plate, alpha);
}

// Stands in for the compare and the setter call: the plate in ESI, the pick in
// AL, and OnUpdate's elapsed seconds at its [EBP+8].
__declspec(naked) void UpdateThunk() {
    __asm {
        push dword ptr [ebp + 8]
        push eax
        push esi
        call Update
        ret
    }
}

void OnFrameDestroyed(void *frame) { g_shown.erase(frame); }

const Frame::Destruction::AutoSubscribe _destructionSub{&OnFrameDestroyed};

void Register() {
    g_notSelected = CVar::Factory::Register(
        "nameplateNotSelectedAlpha",
        "When you have a target, the alpha of other nameplates (not used if value is negative).",
        Offsets::CVAR_CATEGORY_GAME, "0.5");
    // Retail keeps this one per character and the others per install.
    g_selected = CVar::Character::Register(
        "nameplateSelectedAlpha",
        "The alpha of a nameplate whose unit is the target, from 0 to 1",
        Offsets::CVAR_CATEGORY_GAME, "1");
    g_occludedMult = CVar::Factory::Register(
        "nameplateOccludedAlphaMult", "Alpha multiplier of nameplates for occluded targets.",
        Offsets::CVAR_CATEGORY_GAME, "1");

    // cmp [esi+0xC8],al; mov [ebp-4],al; jz +0xB; mov eax,[ebp-4]; mov edx,[esi];
    // push eax; mov ecx,esi; call [edx+0x28]
    static const uint8_t kWrite[22] = {0x38, 0x86, 0xC8, 0x00, 0x00, 0x00, 0x88, 0x45,
                                       0xFC, 0x74, 0x0B, 0x8B, 0x45, 0xFC, 0x8B, 0x16,
                                       0x50, 0x8B, 0xCE, 0xFF, 0x52, 0x28};
    Common::ReplaceWithCall(Offsets::SITE_NAMEPLATE_ALPHA_WRITE, kWrite, sizeof kWrite,
                            reinterpret_cast<const void *>(&UpdateThunk));
}

const Game::ModuleAutoRegister _autoreg{&Register};

} // namespace

} // namespace NamePlate::Alpha
