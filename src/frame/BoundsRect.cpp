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

// `frame:GetBoundsRect()` -> left, bottom, width, height: the smallest rect
// that holds the frame, its shown regions and, recursively, its shown child
// frames, in the frame's own units. Nothing when that rect is empty.
//
// 4.3.4's CSimpleFrame::GetBoundsRect grows a rect seeded {FLT_MAX, FLT_MAX,
// 0, 0} by the frame's rect, each shown region's and each shown child's
// bounds, resolving any pending layout first (`if (IsResizePending())
// Resize(1)`). It is virtual: CSimpleScrollFrame's override leaves out its
// scroll child, whose content is drawn clipped. Script_GetBoundsRect then
// converts the rect as GetLeft does.
//
// 1.12 has the same walk without the override and without the resolve
// (0x00786F80, used only for the scroll range), so it can't be called for
// this. The walk below is 4.3.4's, on the engine's own pieces: the rect
// reader, the pending-layout test and resolve GetLeft uses, and the region
// and child lists with their shown flags.
//
// The 3.80.2 client's walk (0x140588BA0) also takes a filter. The one it
// measures nameplates with (0x1405911E0) lets through font strings with text
// and textures with an image, and no frame: OfContent.

#include "frame/BoundsRect.h"

#include "Game.h"
#include "Offsets.h"
#include "frame/Layout.h"

#include <cfloat>
#include <cstdint>

namespace Frame::BoundsRect {

namespace {

using Frame::Layout::Rect;

// Grows `rect` by a region's own rect, resolving a pending layout first.
void AddRegionRect(void *region, Rect &rect) {
    Rect own;
    if (!Frame::Layout::GetResolvedRect(region, own))
        return;
    rect.left = own.left < rect.left ? own.left : rect.left;
    rect.right = own.right > rect.right ? own.right : rect.right;
    rect.bottom = own.bottom < rect.bottom ? own.bottom : rect.bottom;
    rect.top = own.top > rect.top ? own.top : rect.top;
}

// Whether a region draws: a font string with text or a texture with an image.
bool HasContent(void *region) {
    if (Game::Lua::IsA(region, Offsets::VAR_FONTSTRING_LUA_TYPE_ID)) {
        const char *text = Game::Read<const char *>(region, Offsets::OFF_FONTSTRING_TEXT);
        return text != nullptr && *text != '\0';
    }
    return Game::Lua::IsA(region, Offsets::VAR_TEXTURE_LUA_TYPE_ID) &&
           Game::Read<void *>(region, Offsets::OFF_SIMPLETEXTURE_HTEXTURE) != nullptr;
}

void AddBounds(void *frame, Rect &rect, bool contentOnly) {
    if (!contentOnly)
        AddRegionRect(frame, rect);
    Game::ForEachFrameListObject(frame, Offsets::OFF_FRAME_REGION_LIST, [&rect, contentOnly](void *region) {
        if (Game::Read<int>(region, Offsets::OFF_REGION_DESIRED_SHOWN) != 0 && (!contentOnly || HasContent(region)))
            AddRegionRect(region, rect);
    });
    // CSimpleScrollFrame's override: everything but the scroll child.
    void *scrollChild = Game::Lua::IsA(frame, Offsets::VAR_SCROLLFRAME_LUA_TYPE_ID)
                            ? Game::Read<void *>(frame, Offsets::OFF_SCROLLFRAME_SCROLL_CHILD)
                            : nullptr;
    Game::ForEachFrameListObject(
        frame, Offsets::OFF_FRAME_CHILD_LIST, [&rect, scrollChild, contentOnly](void *child) {
            if (child != scrollChild && Game::Read<int>(child, Offsets::OFF_FRAME_SHOWN) != 0)
                AddBounds(child, rect, contentOnly);
        });
}

bool Measure(void *frame, Rect &rect, bool contentOnly) {
    rect = {FLT_MAX, FLT_MAX, 0.0f, 0.0f};
    AddBounds(frame, rect, contentOnly);
    return rect.top > rect.bottom && rect.right > rect.left;
}

int __fastcall Script_GetBoundsRect(void *L) {
    void *frame = Game::Lua::ResolveFrame(L);
    if (frame == nullptr)
        return 0;
    Rect rect;
    if (!Of(frame, rect))
        return 0;
    // Script GetLeft's conversion.
    Game::Lua::PushNumber(L, Frame::Layout::ToLocalUnits(frame, rect.left));
    Game::Lua::PushNumber(L, Frame::Layout::ToLocalUnits(frame, rect.bottom));
    Game::Lua::PushNumber(L, Frame::Layout::ToLocalUnits(frame, rect.right - rect.left));
    Game::Lua::PushNumber(L, Frame::Layout::ToLocalUnits(frame, rect.top - rect.bottom));
    return 4;
}

const Game::Lua::FrameMethodEntry g_methods[] = {
    {"GetBoundsRect", &Script_GetBoundsRect},
};

const Game::Doc::Field kRets[] = {
    Game::Doc::Req("left", "number"),
    Game::Doc::Req("bottom", "number"),
    Game::Doc::Req("width", "number"),
    Game::Doc::Req("height", "number"),
};
const Game::Doc::Function kGetBoundsRect{
    "Returns the smallest rect that holds the frame, its shown regions and its shown child frames. "
    "Returns nothing when that rect is empty.",
    {}, kRets};

const Game::Doc::Method g_methodDocs[] = {
    {"GetBoundsRect", &kGetBoundsRect},
};

void RegisterLuaFunctions() {
    Game::Lua::RegisterFrameMethods(
        reinterpret_cast<void *>(Offsets::VAR_FRAME_METHOD_REGISTRY), g_methods, g_methodDocs);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

bool Of(void *frame, Rect &rect) { return Measure(frame, rect, false); }

bool OfContent(void *frame, Rect &rect) { return Measure(frame, rect, true); }

} // namespace Frame::BoundsRect
