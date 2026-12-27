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

// Keeps a font that is let go of during a draw until the draw is over.
//
// A layer batch holds its text by font: each run has a raw pointer to the font
// (+0x18), and drawing one uploads that font's eight glyph pages first, also
// when no string is left in it (FUN_TEXT_PAINT, 0x005C8FE0). The batches of a
// stratum are built before any of it is drawn (0x007657D0). The world is drawn
// from inside the WORLD stratum's first level, before the levels the nameplates
// are on, and it runs scripts: a plate's OnShow and OnHide, for example
// (0x0060F600). A script that changes the font or the scale of a string there
// closes its font at once (CSimpleFontString::SetFont, 0x007714F0). When
// nothing else used the font it was destroyed, and the batch, drawn next, read
// the freed memory: a crash in the upload (0x00594B9E, 0x005A09B8).
//
// The strings need nothing: a closed one leaves its run by itself. So only the
// font waits, from the start of the interface's frame to the end of its draw,
// and the next frame builds the batch again without it.
//
// The one call that destroys a font string's font is redirected, in the text
// font's destructor (0x0044DD60). The other caller of the function is the unit
// names' shutdown.

#include "Common.h"
#include "Game.h"
#include "Offsets.h"
#include "tick/FrameTick.h"

#include <vector>

namespace Font::DrawHold {

namespace {

using DestroyFont_t = void(__fastcall *)(void **font);

bool g_drawing = false;
std::vector<void *> g_held;

void Destroy(void **font) { reinterpret_cast<DestroyFont_t>(Offsets::FUN_GXU_FONT_DESTROY)(font); }

void __fastcall DestroyFont(void **font) {
    if (!g_drawing || *font == nullptr) {
        Destroy(font);
        return;
    }
    g_held.push_back(*font);
    *font = nullptr;
}

void Begin() { g_drawing = true; }

void End() {
    g_drawing = false;
    for (void *font : g_held)
        Destroy(&font);
    g_held.clear();
}

const Tick::FrameTick::AutoSubscribeBefore _begin{&Begin};
const Tick::FrameTick::AutoSubscribeAfterDraw _end{&End};

void Apply() {
    Common::RedirectCall(Offsets::CALL_TEXT_FONT_DESTROY_FONT, Offsets::FUN_GXU_FONT_DESTROY,
                         reinterpret_cast<const void *>(&DestroyFont));
}

const Game::GlueModuleAutoRegister _autoreg{&Apply};

} // namespace

} // namespace Font::DrawHold
