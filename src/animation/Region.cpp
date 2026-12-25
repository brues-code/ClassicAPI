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

// The region side of the animation system, and the region methods
// CreateAnimationGroup / GetAnimationGroups / StopAnimating.
//
// 4.3.4 (wowdecomp15595 CScriptRegion.cpp, CSimpleFrame.cpp, CSimpleRegion.cpp,
// CSimpleRender.cpp, CLayoutFrame.cpp):
//   - a region owns its groups (m_animGroups) and lists the playing ones
//     (m_playingAnimGroups);
//   - CSimpleFrame::OnLayerUpdate runs OnUpdate, then every group of the
//     frame, then every group of each of its regions;
//   - when a group starts, the region stores the state its animations change
//     (AnimActivated), unless an earlier group already did; a frame does this
//     for every frame and region below it too. Alpha is the exception here:
//     it is stored at an Alpha animation's first write to a region (a frame
//     its own alpha, a texture or font string its vertex alpha), so a frame's
//     fade never rewrites the vertex alpha of the textures under it
//     (StoreAlpha);
//   - once per UI frame, each region with stored state gets it back
//     (PreOnAnimUpdate), then every group on it sets it (SetAnimAlpha: a
//     frame's own alpha, a region's vertex alpha). 3.80.2 restores every
//     animated target once per frame before any group updates; 4.3.4
//     restored the group's region in each group's update, so a second group
//     on a frame wiped out what the first had applied. Here the first group
//     to update a region in the frame restores it, so GetAlpha in an OnUpdate
//     script still reads the animated value;
//   - when the last group with that kind of animation on the region or any
//     ancestor ends, the stored state goes back (AnimDeactivated).
// So, as in 4.3.4, GetAlpha returns the animated alpha while it plays.
//
// Position animations (Translation, Scale, Rotation) move only what
// is DRAWN, never a frame's rect: a frame hands them to every texture and font
// string below it. A texture moves the four corners its draw record points at
// (+0xD4, TL BL TR BR, the order of 4.3.4's m_positions); a font string moves
// its text block's string position, and is turned and scaled about its origin
// when its glyphs are baked (4.3.4 bakes them again whenever the string's
// rotation or scale changes; so does this, through the engine's node
// invalidate). The glyphs are scaled, not drawn at a larger font size: one
// size per update would fill the glyph cache. Their stored base is what the engine
// itself lays out (4.3.4's StoreAnimPosition): a texture's corners from its
// rect through the engine's corner store, a font string's inset x layout
// scale + its rect's min corner. When the layout moves a region mid-animation,
// the co-hooks on the two OnFrameSizeChanged callbacks move the base and keep
// the animation's offset, as 4.3.4's own OnFrameSizeChanged legs do.
//
// 1.12's regions have no room for these, so they are kept here, keyed by the
// region. A frame's own alpha is Frame::Alpha's (3.x's m_alpha), set through
// the frame's vtable setter as SetAlpha sets it; a region's vertex alpha is the
// engine's region color (FUN_REGION_GET_COLOR / FUN_REGION_SET_COLOR).
// The groups update from a co-hook of CSimpleFrame::OnFrameUpdate, which the
// engine calls for every shown frame after OnUpdate, so a hidden frame's
// groups wait, as in 4.3.4. Only the frames that something plays on, or on
// one of their regions, do that work (g_frameWork). Groups die with their
// region (Frame::Destruction, Frame::RegionDestruction).

#include "animation/Region.h"

#include "animation/Classes.h"
#include "animation/Xml.h"

#include "Game.h"
#include "Offsets.h"
#include "frame/Layout.h"
#include "frame/Alpha.h"
#include "frame/Destruction.h"
#include "frame/Region.h"
#include "frame/RegionDestruction.h"
#include "texture/Atlas.h"
#include "texture/CornerStore.h"
#include "texture/Line.h"
#include "texture/Radial.h"
#include "texture/Transform.h"
#include "tick/FrameTick.h"
#include "xml/Anchors.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

namespace Animation::Region {

namespace {

struct State {
    std::vector<Group *> groups;  // m_animGroups (owned)
    std::vector<Group *> playing; // m_playingAnimGroups
};

// CAnimationData.
struct AnimData {
    bool hasAlpha = false;
    uint8_t alpha = 0xFF;
    bool hasPosition = false;
    // m_position[4]: a texture's four corners {x, y, z}; a font string uses
    // the first as its string position.
    float position[12] = {};
    // A font string's animated rotation and scale (4.3.4's m_rotation /
    // m_scale over the animation base), and what its glyphs were last baked
    // with.
    float rotation = 0.0f;
    float scale = 1.0f;
    float bakedRotation = 0.0f;
    float bakedScale = 1.0f;
    // A texture's eight coordinates, when a TextureCoordTranslation plays on
    // it (3.80.2's texcoord save kind).
    bool hasTexCoords = false;
    float texCoords[8] = {};
    // The UI frame (g_pass) this region was last put back in: the first group
    // to update it in a frame does it, the others apply on top.
    uint32_t restoredPass = 0;
};

std::unordered_map<void *, State> g_states;
std::unordered_map<void *, AnimData> g_data;
// The current UI frame, counted at the head of each frame pass.
uint32_t g_pass = 1;
// Font strings whose rotation or scale an update reset: checked against what
// they were baked with once the update has run.
std::vector<void *> g_touchedStrings;
// Frames and regions with a playing group (State::playing not empty).
std::vector<void *> g_playingObjects;
// What a frame's update runs: its own groups, and the groups of its regions.
// Built from g_playingObjects at the head of every frame pass, through each
// region's parent at that moment: Lua SetParent moves a texture or font string
// to another frame's region list (0x007733D0 -> 0x0077FD10), so an entry kept
// from when the group started could name the wrong frame. A group that starts
// during the pass is added at once; one that ends stays until the next build.
struct FrameWork {
    bool own = false;
    bool regions = false;
};
std::unordered_map<void *, FrameWork> g_frameWork;
// The groups of regions that are gone, until the next frame pass
// (DestroyGroupsOf).
std::vector<Group *> g_orphans;

using FrameUpdate_t = void(__fastcall *)(void *frame, void *edx, float elapsed);
using SetFrameAlpha_t = void(__fastcall *)(void *frame, void *edx, uint32_t alpha);
using SetStringPos_t = void(__fastcall *)(void *block, const float *position);
using SizeChanged_t = void(__fastcall *)(void *layout, void *edx, const float *oldRect);
using InvalidateNode_t = void(__fastcall *)(void *node);

FrameUpdate_t g_origFrameUpdate = nullptr;
SizeChanged_t g_origTextureSizeChanged = nullptr;
SizeChanged_t g_origFontStringSizeChanged = nullptr;

bool IsFrame(void *region) { return Game::Lua::IsA(region, Offsets::VAR_FRAME_LUA_TYPE_ID); }
bool IsTexture(void *region) { return Game::Lua::IsA(region, Offsets::VAR_TEXTURE_LUA_TYPE_ID); }
bool IsFontString(void *region) { return Game::Lua::IsA(region, Offsets::VAR_FONTSTRING_LUA_TYPE_ID); }
void *ParentOf(void *region) { return Game::Read<void *>(region, Offsets::OFF_REGION_PARENT); }

State *Find(void *region) {
    const auto it = g_states.find(region);
    return it != g_states.end() ? &it->second : nullptr;
}

AnimData *DataOf(void *region) {
    const auto it = g_data.find(region);
    return it != g_data.end() ? &it->second : nullptr;
}

template <typename Fn> void ForEachChild(void *frame, Fn fn) {
    Game::ForEachFrameListObject(frame, Offsets::OFF_FRAME_CHILD_LIST, fn);
    Game::ForEachFrameListObject(frame, Offsets::OFF_FRAME_REGION_LIST, fn);
}

// ---- The state alpha animations change -----------------------------------------

uint8_t OwnAlpha(void *frame) { return Frame::Alpha::OwnAlpha(frame); }

void SetOwnAlpha(void *frame, uint8_t alpha) {
    void **vtable = *static_cast<void ***>(frame);
    reinterpret_cast<SetFrameAlpha_t>(vtable[Offsets::VTBL_FRAME_SET_FRAME_ALPHA / sizeof(void *)])(frame, nullptr,
                                                                                                 alpha);
}

uint8_t DrawnParentAlpha(void *frame) {
    void *parent = ParentOf(frame);
    return parent != nullptr ? Game::Read<uint8_t>(parent, Offsets::OFF_FRAME_ALPHA) : 0xFF;
}

uint32_t VertexColor(void *region) { return Frame::Region::Color(region); }

// Frame::Region::SetAlpha writes nothing for an unchanged alpha. Without that,
// restoring the stored alpha (Restore, AnimDeactivated) on a gradient
// under an ancestor's alpha group flattened it to white. 3.3.5's and 4.3.4's
// SetVertexColor drop the gradient there too; here only a region that an
// animation itself fades loses it. The ancestor's fade still reaches the
// gradient: a frame's alpha change refolds every region's entries (0x77FAC0).
void SetVertexAlpha(void *region, uint8_t alpha) { Frame::Region::SetAlpha(region, alpha); }

// An Alpha animation's first write to a region stores what the region had,
// for every frame (Restore) and the end (AnimDeactivated) to put
// back. 3.3.5 stores it at the group's start for the group's region and
// everything below it, so a frame's fade put each texture's vertex alpha back
// on every update. Retail keeps a region's alpha apart from its vertex colour,
// so a fade never touches SetVertexColor; in 1.12 a texture's alpha IS its
// vertex alpha (SetAlpha writes the vertex colour), so only the regions an
// Alpha animation writes are stored: the group's own region, or its target.
void StoreAlpha(void *region, bool frame) {
    AnimData &data = g_data[region];
    if (data.hasAlpha)
        return;
    data.hasAlpha = true;
    data.alpha = frame ? OwnAlpha(region) : static_cast<uint8_t>(VertexColor(region) >> 24);
    // Just stored, so already the base for this frame: a later group's
    // PreOnAnimUpdate must not put back over what this write applies.
    data.restoredPass = g_pass;
}

// CScriptRegion::HasActiveAlphaAnim / HasActivePositionAnim: a playing group
// with that kind of animation on the region or an ancestor.
template <typename Has> bool HasActiveAnim(void *region, Has has) {
    for (void *r = region; r != nullptr; r = ParentOf(r)) {
        const State *state = Find(r);
        if (state == nullptr)
            continue;
        for (const Group *group : state->playing)
            if (has(group))
                return true;
    }
    return false;
}

bool HasAlpha(const Group *group) { return group->HasAlphaAnim(); }

// ---- The state position animations change --------------------------------------

float *Corners(void *texture) { return Game::Ptr<float>(texture, Offsets::OFF_SIMPLETEXTURE_CORNERS); }


void *StringBlock(void *fontString) { return Game::Read<void *>(fontString, Offsets::OFF_FONTSTRING_TEXT_BLOCK); }

// Where the engine lays the string out: inset x layout scale + the rect's min
// corner (the position FUN_FONTSTRING_ON_FRAME_SIZE_CHANGED and SetTextOffset
// pass), as 4.3.4's StoreAnimPosition computes it.
void StringBase(void *fontString, float out[3]) {
    const Frame::Layout::Rect &rect = Frame::Layout::RectOf(fontString);
    const float scale = Game::Read<float>(fontString, Offsets::OFF_LAYOUT_SCALE);
    out[0] = Game::Read<float>(fontString, Offsets::OFF_FONTSTRING_INSET_X) * scale + rect.left;
    out[1] = Game::Read<float>(fontString, Offsets::OFF_FONTSTRING_INSET_Y) * scale + rect.bottom;
    out[2] = 0.0f;
}

// TextBlockGetStringPos: the string node's position, back in DDC.
bool GetStringPos(void *block, float out[3]) {
    const void *node = Game::Read<void *>(block, Offsets::OFF_TEXTBLOCK_NODE);
    if (node == nullptr)
        return false;
    const float *position = Game::Ptr<const float>(node, Offsets::OFF_TEXT_NODE_POSITION);
    Frame::Layout::NdcToDdc(&out[0], &out[1], position[0], position[1]);
    out[2] = position[2];
    return true;
}

void SetStringPos(void *block, const float position[3]) {
    reinterpret_cast<SetStringPos_t>(Offsets::FUN_TEXTBLOCK_SET_STRING_POS)(block, position);
}

// CSimpleTexture / CSimpleFontString::StoreAnimPosition.
void StoreAnimPosition(void *region, AnimData &data) {
    if (IsTexture(region)) {
        Texture::CornerStore::StoreFromRect(region);
        std::memcpy(data.position, Corners(region), sizeof(data.position));
        data.hasPosition = true;
    } else if (IsFontString(region)) {
        StringBase(region, data.position);
        data.hasPosition = true;
    }
}

void *StringNode(void *fontString) {
    void *block = StringBlock(fontString);
    return block != nullptr ? Game::Read<void *>(block, Offsets::OFF_TEXTBLOCK_NODE) : nullptr;
}

// GxuFontStringInvalidate after GxuFontSetRotation / GxuFontSetScale: the
// glyphs are baked again on the next paint, where FontStringBaked turns and
// scales them. Only when the values differ from the baked ones.
void RebakeIfChanged(void *fontString, const AnimData &data) {
    if (data.rotation == data.bakedRotation && data.scale == data.bakedScale)
        return;
    if (void *node = StringNode(fontString))
        reinterpret_cast<InvalidateNode_t>(Offsets::FUN_TEXT_NODE_INVALIDATE)(node);
}

// AnimData_ResetPositionData: the region goes back to where the layout puts it.
void ResetPosition(void *region, AnimData &data) {
    data.hasPosition = false;
    if (IsTexture(region)) {
        Texture::CornerStore::StoreFromRect(region);
    } else if (IsFontString(region)) {
        // 4.3.4 leaves the string where the last update put it until the next
        // layout; it goes back now, as the corners of a texture do.
        if (void *block = StringBlock(region)) {
            float base[3];
            StringBase(region, base);
            SetStringPos(block, base);
        }
        data.rotation = 0.0f;
        data.scale = 1.0f;
        RebakeIfChanged(region, data);
    }
}

// CSimpleFrame / CSimpleRegion::AnimActivated.
float *TexCoords(void *texture) { return Game::Ptr<float>(texture, Offsets::OFF_SIMPLETEXTURE_TEXCOORDS); }

// Alpha is not stored here but at an Alpha animation's first write
// (StoreAlpha).
void AnimActivated(void *region, bool position, bool texCoords) {
    const bool frame = IsFrame(region);
    AnimData &data = g_data[region]; // AnimData_Init
    if ((texCoords && IsTexture(region)) || (position && !frame))
        data.restoredPass = g_pass; // stored now: the base for this frame
    if (texCoords && IsTexture(region)) {
        data.hasTexCoords = true;
        std::memcpy(data.texCoords, TexCoords(region), sizeof(data.texCoords));
    }
    // A frame stores no position of its own, but it is marked, so the end of
    // its last position group resets everything below it (NotifyEnd reads
    // the mark), as the end of an alpha group does.
    if (position) {
        if (frame)
            data.hasPosition = true;
        else
            StoreAnimPosition(region, data);
    }
    if (frame)
        ForEachChild(region, [=](void *child) { AnimActivated(child, position, texCoords); });
}

// CSimpleFrame / CSimpleRegion::AnimDeactivated. A stored alpha goes back
// once no alpha group plays on the region or an ancestor (3.3.5 asks
// HasActiveAnimOfType per region, not once for the group's region).
void AnimDeactivated(void *region, bool alpha, bool position, bool texCoords) {
    const bool frame = IsFrame(region);
    AnimData *data = DataOf(region);
    if (texCoords && data != nullptr && data->hasTexCoords) {
        std::memcpy(TexCoords(region), data->texCoords, sizeof(data->texCoords));
        data->hasTexCoords = false;
    }
    if (alpha && data != nullptr && data->hasAlpha && !HasActiveAnim(region, HasAlpha)) {
        if (frame) {
            if (data->alpha != OwnAlpha(region))
                SetOwnAlpha(region, data->alpha);
        } else {
            SetVertexAlpha(region, data->alpha);
        }
        data->hasAlpha = false;
        data->alpha = 0xFF;
    }
    if (position && data != nullptr) {
        if (frame)
            data->hasPosition = false;
        else
            ResetPosition(region, *data);
    }
    if (frame)
        ForEachChild(region, [=](void *child) { AnimDeactivated(child, alpha, position, texCoords); });
}

// ---- The update ----------------------------------------------------------------------

void UpdateGroups(void *region, float elapsed) {
    State *state = Find(region);
    if (state == nullptr)
        return;
    const std::vector<Group *> groups = state->groups;
    for (Group *group : groups)
        group->OnUpdate(elapsed);
}

void AddFrameWork(void *object) {
    if (IsFrame(object))
        g_frameWork[object].own = true;
    else if (void *parent = ParentOf(object))
        g_frameWork[parent].regions = true;
}

void BuildFrameWork() {
    const std::vector<Group *> orphans = std::move(g_orphans);
    g_orphans.clear();
    for (Group *group : orphans)
        delete group;
    g_frameWork.clear();
    for (void *object : g_playingObjects)
        AddFrameWork(object);
}

const Tick::FrameTick::AutoSubscribeBefore _frameWorkBuild{&BuildFrameWork};

void ForgetPlaying(void *object) {
    g_playingObjects.erase(std::remove(g_playingObjects.begin(), g_playingObjects.end(), object),
                           g_playingObjects.end());
}

// The engine calls this for every shown frame, once per frame: only a frame
// with something playing on it or its regions does more than one lookup.
void __fastcall FrameUpdate_h(void *frame, void *edx, float elapsed) {
    g_origFrameUpdate(frame, edx, elapsed);
    if (!g_frameWork.empty()) {
        const auto it = g_frameWork.find(frame);
        if (it != g_frameWork.end()) {
            // A copy: a group starting in this update can add to the map.
            const FrameWork work = it->second;
            if (work.own)
                UpdateGroups(frame, elapsed);
            if (work.regions)
                Game::ForEachFrameListObject(frame, Offsets::OFF_FRAME_REGION_LIST,
                                             [elapsed](void *region) { UpdateGroups(region, elapsed); });
        }
    }
}

// The font strings PreOnAnimUpdate put back, once every frame's update has set
// their rotation and scale again: baked again only when those changed.
void RebakeTouched() {
    if (g_touchedStrings.empty())
        return;
    for (void *fontString : g_touchedStrings)
        if (const AnimData *data = DataOf(fontString))
            RebakeIfChanged(fontString, *data);
    g_touchedStrings.clear();
}

const Tick::FrameTick::AutoSubscribeAfterUpdate _rebakeTouched{&RebakeTouched};

const Game::HookAutoRegister _frameUpdateHook{Offsets::FUN_FRAME_ON_UPDATE, reinterpret_cast<void *>(&FrameUpdate_h),
                                              reinterpret_cast<void **>(&g_origFrameUpdate)};

// ---- A layout during a position animation -----------------------------------------
//
// The layout writes the region's unanimated position. As in 4.3.4's
// OnFrameSizeChanged legs, the stored base becomes that new position and the
// drawn position keeps the animation's offset from it.

AnimData *PositionData(void *region) {
    if (g_data.empty())
        return nullptr;
    AnimData *data = DataOf(region);
    return data != nullptr && data->hasPosition ? data : nullptr;
}

void __fastcall TextureSizeChanged_h(void *layout, void *edx, const float *oldRect) {
    void *texture = static_cast<char *>(layout) - Offsets::OFF_REGION_ANCHOR;
    AnimData *data = PositionData(texture);
    if (data == nullptr) {
        g_origTextureSizeChanged(layout, edx, oldRect);
        return;
    }
    float animated[12];
    std::memcpy(animated, Corners(texture), sizeof(animated));
    g_origTextureSizeChanged(layout, edx, oldRect);
    float *corners = Corners(texture);
    for (int i = 0; i < 12; ++i) {
        const float base = corners[i];
        corners[i] = animated[i] + (base - data->position[i]);
        data->position[i] = base;
    }
}

void __fastcall FontStringSizeChanged_h(void *layout, void *edx, const float *oldRect) {
    void *fontString = static_cast<char *>(layout) - Offsets::OFF_REGION_ANCHOR;
    AnimData *data = PositionData(fontString);
    if (data == nullptr) {
        g_origFontStringSizeChanged(layout, edx, oldRect);
        return;
    }
    float animated[3];
    void *before = StringBlock(fontString);
    const bool hadString = before != nullptr && GetStringPos(before, animated);
    g_origFontStringSizeChanged(layout, edx, oldRect);
    float base[3];
    StringBase(fontString, base);
    void *block = StringBlock(fontString);
    if (hadString && block != nullptr) {
        float position[3];
        for (int i = 0; i < 3; ++i)
            position[i] = animated[i] + (base[i] - data->position[i]);
        SetStringPos(block, position);
    }
    std::memcpy(data->position, base, sizeof(base));
}

const Game::HookAutoRegister _textureSizeHook{Offsets::FUN_TEXTURE_ON_FRAME_SIZE_CHANGED,
                                              reinterpret_cast<void *>(&TextureSizeChanged_h),
                                              reinterpret_cast<void **>(&g_origTextureSizeChanged)};
const Game::HookAutoRegister _fontStringSizeHook{Offsets::FUN_FONTSTRING_ON_FRAME_SIZE_CHANGED,
                                                 reinterpret_cast<void *>(&FontStringSizeChanged_h),
                                                 reinterpret_cast<void **>(&g_origFontStringSizeChanged)};

// ---- Lifetime ------------------------------------------------------------------------

// A frame, texture or font string is going; only its address is used. Its
// groups go at the next frame pass, not here: Lua can delete a texture from
// one of their handlers (a button's SetNormalTexture deletes the old one), and
// that group is then still running. Until then a group has no region and does
// not play, so what is left of its update changes nothing.
void DestroyGroupsOf(void *object) {
    g_data.erase(object);
    const auto it = g_states.find(object);
    if (it == g_states.end())
        return;
    if (!it->second.playing.empty())
        ForgetPlaying(object);
    for (Group *group : it->second.groups) {
        group->parent = nullptr;
        group->loopState = STATE_NONE;
        g_orphans.push_back(group);
    }
    g_states.erase(it);
}

// Both signals: a frame's destructor does not see every region it had. A
// button deletes its state textures and a status bar its bar texture
// (0x00778850, 0x00782EC0) before the frame destructor body runs.
const Frame::Destruction::AutoSubscribe _frameDestroyed{&DestroyGroupsOf};
const Frame::RegionDestruction::AutoSubscribe _regionDestroyed{&DestroyGroupsOf};

// What is left when the Lua state is replaced (/reload, logout): the groups'
// tables and handlers were in the old one, so they go without touching it.
void DropLeftovers() {
    Object::s_detached = true;
    for (auto &entry : g_states)
        for (Group *group : entry.second.groups)
            delete group;
    for (Group *group : g_orphans)
        delete group;
    Object::s_detached = false;
    g_states.clear();
    g_orphans.clear();
    g_data.clear();
    g_playingObjects.clear();
    g_frameWork.clear();
}

const Game::ReloadAutoRegister _reloadReg{&DropLeftovers};
const Game::GlueBootAutoRegister _glueBootReg{&DropLeftovers};

// ---- Region methods (CScriptRegion_Scripts.cpp) -------------------------------------------

void StopAnimating(void *region) {
    if (State *state = Find(region)) {
        const std::vector<Group *> playing = state->playing;
        for (Group *group : playing)
            group->Stop(true);
    }
    // CSimpleFrame::StopAnimating: and everything below it.
    if (IsFrame(region))
        ForEachChild(region, [](void *child) { StopAnimating(child); });
}

int __fastcall Script_CreateAnimationGroup(void *L) {
    void *region = Game::Lua::ResolveRegion(L);
    if (region == nullptr)
        return 0;
    const char *name = Game::Lua::IsString(L, 2) ? Game::Lua::ToString(L, 2) : nullptr;
    const void *templateNode = nullptr;
    if (Game::Lua::Type(L, 3) == Game::Lua::TYPE_STRING) {
        const char *inherits = Game::Lua::ToString(L, 3);
        templateNode = Xml::Template(inherits);
        if (templateNode == nullptr) {
            Game::Lua::Error(L, "%s:CreateAnimationGroup(): Couldn't find inherited node \"%s\"",
                             Game::Lua::ObjectDisplayName(region), inherits);
            return 0;
        }
    }
    Group *group = new Group(region, name);
    if (templateNode != nullptr) {
        Xml::LoadGroup(group, templateNode, nullptr);
        group->PostLoadXML();
    }
    Push(L, group);
    return 1;
}

int __fastcall Script_GetAnimationGroups(void *L) {
    void *region = Game::Lua::ResolveRegion(L);
    if (region == nullptr)
        return 0;
    const State *state = Find(region);
    if (state == nullptr)
        return 0;
    const int count = static_cast<int>(state->groups.size());
    if (!Game::Lua::CheckStack(L, count)) {
        Game::Lua::Error(L, "%s:GetAnimationGroups(): Stack overflow", Game::Lua::ObjectDisplayName(region));
        return 0;
    }
    for (Group *group : state->groups)
        Push(L, group);
    return count;
}

int __fastcall Script_StopAnimating(void *L) {
    void *region = Game::Lua::ResolveRegion(L);
    if (region != nullptr)
        StopAnimating(region);
    return 0;
}

const Game::Lua::FrameMethodEntry kRegionMethods[] = {
    {"CreateAnimationGroup", &Script_CreateAnimationGroup},
    {"GetAnimationGroups", &Script_GetAnimationGroups},
    {"StopAnimating", &Script_StopAnimating},
};

const Game::Doc::Field kCreateArgs[] = {
    Game::Doc::Opt("name", "string", nullptr, "The group's name; \"$parent\" is the region's."),
    Game::Doc::Opt("templateName", "string", nullptr, "A virtual <AnimationGroup> to inherit."),
};
const Game::Doc::Field kCreateRets[] = {
    Game::Doc::Req("animationGroup", "AnimationGroup"),
};
const Game::Doc::Field kGroupsRets[] = {
    Game::Doc::Vararg("AnimationGroup", "Every animation group of the region, in creation order."),
};
const Game::Doc::Function kCreateAnimationGroup{"Creates an animation group on the region.", kCreateArgs,
                                                kCreateRets};
const Game::Doc::Function kGetAnimationGroups{"Returns the region's animation groups.", {}, kGroupsRets};
const Game::Doc::Function kStopAnimating{
    "Stops every playing animation group of the region and, for a frame, of everything inside it.", {}, {}};
const Game::Doc::Method kRegionDocs[] = {
    {"CreateAnimationGroup", &kCreateAnimationGroup},
    {"GetAnimationGroups", &kGetAnimationGroups},
    {"StopAnimating", &kStopAnimating},
};

void RegisterLuaFunctions() {
    RegisterClass(Group::s_class);
    RegisterClass(Anim::s_class);
    RegisterClass(Anim::s_alphaClass);
    RegisterClass(Anim::s_translationClass);
    RegisterClass(Anim::s_scaleClass);
    RegisterClass(Anim::s_rotationClass);
    RegisterClass(Anim::s_pathClass);
    RegisterClass(Anim::s_vertexColorClass);
    RegisterClass(Anim::s_flipBookClass);
    RegisterClass(Anim::s_texCoordClass);
    RegisterClass(Anim::s_lineTranslationClass);
    RegisterClass(Anim::s_lineScaleClass);
    RegisterClass(ControlPoint::s_class);
    Game::Lua::RegisterFrameMethods(
        reinterpret_cast<void *>(Offsets::VAR_REGION_METHOD_REGISTRY), kRegionMethods, kRegionDocs);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

// ---- The CScriptRegion animation members ---------------------------------------------

void RegisterGroup(void *region, Group *group) { g_states[region].groups.push_back(group); }

void NotifyBegin(void *region, Group *group) {
    // No region: an OnPlay handler deleted it (DestroyGroupsOf).
    if (region == nullptr || group == nullptr)
        return;
    State &state = g_states[region];
    const AnimData *data = DataOf(region);
    const bool position = !(data != nullptr && data->hasPosition) && group->HasPositionAnim();
    const bool texCoords = !(data != nullptr && data->hasTexCoords) && group->HasTexCoordAnim();
    AnimActivated(region, position, texCoords);
    if (state.playing.empty()) {
        g_playingObjects.push_back(region);
        AddFrameWork(region);
    }
    state.playing.push_back(group);
}

void NotifyEnd(void *region, Group *group) {
    State *state = Find(region);
    if (group == nullptr || state == nullptr)
        return;
    const bool wasPlaying = !state->playing.empty();
    state->playing.erase(std::remove(state->playing.begin(), state->playing.end(), group), state->playing.end());
    if (wasPlaying && state->playing.empty())
        ForgetPlaying(region);
    const AnimData *data = DataOf(region);
    const bool alpha = group->HasAlphaAnim();
    const bool position = data != nullptr && data->hasPosition &&
                          !HasActiveAnim(region, [](const Group *g) { return g->HasPositionAnim(); });
    const bool texCoords = !HasActiveAnim(region, [](const Group *g) { return g->HasTexCoordAnim(); });
    AnimDeactivated(region, alpha, position, texCoords);
}

namespace {

// CSimpleFrame / CSimpleTexture / CSimpleFontString::PreOnAnimUpdate for one
// region, not the regions below it: each of those has its own entry.
void Restore(void *region, AnimData &data) {
    if (data.hasAlpha) {
        if (IsFrame(region)) {
            if (data.alpha != OwnAlpha(region))
                SetOwnAlpha(region, data.alpha);
        } else {
            SetVertexAlpha(region, data.alpha);
        }
    }
    if (data.hasTexCoords)
        std::memcpy(TexCoords(region), data.texCoords, sizeof(data.texCoords));
    if (data.hasPosition) {
        if (IsTexture(region)) {
            std::memcpy(Corners(region), data.position, sizeof(data.position));
        } else if (IsFontString(region)) {
            if (void *block = StringBlock(region))
                SetStringPos(block, data.position);
            // Back to the base rotation and scale; the check against what the
            // glyphs were baked with waits for the end of the update pass.
            data.rotation = 0.0f;
            data.scale = 1.0f;
            g_touchedStrings.push_back(region);
        }
    }
}

// The head of each UI frame: a new pass, so each region is put back again.
void BeginPass() {
    ++g_pass;
    // Emptied at the end of every update pass; cleared here too so a pass
    // that never reached its end cannot grow it.
    g_touchedStrings.clear();
}

const Tick::FrameTick::AutoSubscribeBefore _beginPass{&BeginPass};

} // namespace

void PreOnAnimUpdate(void *region) {
    AnimData *data = DataOf(region);
    if (data != nullptr && data->restoredPass != g_pass) {
        data->restoredPass = g_pass;
        Restore(region, *data);
    }
    if (IsFrame(region))
        ForEachChild(region, [](void *child) { PreOnAnimUpdate(child); });
}

void AddAnimTranslation(void *region, void *target, float x, float y) {
    if (IsFrame(region)) {
        // CSimpleFrame::AddAnimTranslation: the frame itself does not move;
        // everything below it does, or only the target below it.
        if (target == region)
            target = nullptr;
        ForEachChild(region, [target, x, y](void *child) { AddAnimTranslation(child, target, x, y); });
        return;
    }
    if (target != nullptr && target != region)
        return;
    // Only a region whose base is stored: PreOnAnimUpdate puts it back in
    // the next frame before the adds, so nothing builds up.
    const AnimData *data = DataOf(region);
    if (data == nullptr || !data->hasPosition)
        return;
    if (IsTexture(region)) {
        // ApplyTranslationAnim(m_positions, translation).
        float *corners = Corners(region);
        for (int i = 0; i < 4; ++i) {
            corners[i * 3 + 0] += x;
            corners[i * 3 + 1] += y;
        }
    } else if (void *block = StringBlock(region)) {
        float position[3];
        if (!GetStringPos(block, position))
            return;
        position[0] += x;
        position[1] += y;
        SetStringPos(block, position);
    }
}

void AddAnimAlpha(void *region, void *target, int16_t alpha) {
    if (IsFrame(region)) {
        // CSimpleFrame::AddAnimAlpha: a target below the frame takes it.
        if (target != nullptr && target != region) {
            ForEachChild(region, [target, alpha](void *child) { AddAnimAlpha(child, target, alpha); });
            return;
        }
        StoreAlpha(region, true);
        const uint8_t own = OwnAlpha(region);
        const int value = alpha + static_cast<uint8_t>(own * DrawnParentAlpha(region) / 255);
        const uint8_t newAlpha = static_cast<uint8_t>(value > 255 ? 255 : (value < 0 ? 0 : value));
        if (newAlpha != own)
            SetOwnAlpha(region, newAlpha);
        return;
    }
    // CSimpleRegion::AddAnimAlpha.
    if (target != nullptr && target != region)
        return;
    StoreAlpha(region, false);
    const int value = alpha + static_cast<int>(VertexColor(region) >> 24);
    SetVertexAlpha(region, static_cast<uint8_t>(value > 255 ? 255 : (value < 0 ? 0 : value)));
}

void SetAnimAlpha(void *region, void *target, uint8_t alpha) {
    if (IsFrame(region)) {
        if (target != nullptr && target != region) {
            ForEachChild(region, [target, alpha](void *child) { SetAnimAlpha(child, target, alpha); });
            return;
        }
        StoreAlpha(region, true);
        if (alpha != OwnAlpha(region))
            SetOwnAlpha(region, alpha);
        return;
    }
    if (target != nullptr && target != region)
        return;
    StoreAlpha(region, false);
    SetVertexAlpha(region, alpha);
}

void KeepAnimAlpha(void *region, void *target) {
    void *shown = target != nullptr ? target : region;
    AnimData *data = DataOf(shown);
    if (data != nullptr && data->hasAlpha)
        data->alpha = IsFrame(shown) ? OwnAlpha(shown) : static_cast<uint8_t>(VertexColor(shown) >> 24);
}

namespace {

// The corners (TL, BL, TR, BR) as 2D points.
float CornerX(const float *corners, int i) { return corners[i * 3 + 0]; }
float CornerY(const float *corners, int i) { return corners[i * 3 + 1]; }

// GetOriginOffset (4.3.4 CSimpleRegion.cpp): the origin point on the drawn
// quad, then the offset along the quad's bottom edge direction, so the
// offset turns with a quad that is already turned.
void GetOriginOffset(int origin, const float *c, float offsetX, float offsetY, float &x, float &y) {
    const auto mid = [c](int a, int b, float &mx, float &my) {
        mx = (CornerX(c, b) - CornerX(c, a)) * 0.5f + CornerX(c, a);
        my = (CornerY(c, b) - CornerY(c, a)) * 0.5f + CornerY(c, a);
    };
    switch (origin) {
    case Offsets::FRAMEPOINT_TOPLEFT: x = CornerX(c, 0); y = CornerY(c, 0); break;
    case Offsets::FRAMEPOINT_TOP: mid(0, 2, x, y); break;
    case Offsets::FRAMEPOINT_TOPRIGHT: x = CornerX(c, 2); y = CornerY(c, 2); break;
    case Offsets::FRAMEPOINT_LEFT: mid(0, 1, x, y); break;
    case Offsets::FRAMEPOINT_CENTER: mid(0, 3, x, y); break;
    case Offsets::FRAMEPOINT_RIGHT: mid(2, 3, x, y); break;
    case Offsets::FRAMEPOINT_BOTTOMLEFT: x = CornerX(c, 1); y = CornerY(c, 1); break;
    case Offsets::FRAMEPOINT_BOTTOM: mid(1, 3, x, y); break;
    case Offsets::FRAMEPOINT_BOTTOMRIGHT: x = CornerX(c, 3); y = CornerY(c, 3); break;
    default: x = 0.0f; y = 0.0f; break;
    }
    if (offsetX * offsetX + offsetY * offsetY > 0.00000011920929f) {
        float dx = CornerX(c, 3) - CornerX(c, 1);
        float dy = CornerY(c, 3) - CornerY(c, 1);
        const float length = dy * dy + dx * dx;
        if (length > 0.00000023841858f) {
            const float scale = 1.0f / std::sqrt(length);
            dx *= scale;
            dy *= scale;
        }
        x = offsetX * dx - offsetY * dy + x;
        y = offsetY * dx + offsetX * dy + y;
    }
}

// The font string that takes a position animation, or nullptr.
AnimData *AnimatedString(void *region, void *target) {
    if (target != nullptr && target != region)
        return nullptr;
    AnimData *data = DataOf(region);
    if (data == nullptr || !data->hasPosition || !IsFontString(region))
        return nullptr;
    return data;
}

// The texture that takes a position animation (the target filter of the
// region overrides), or nullptr.
float *AnimatedCorners(void *region, void *target) {
    if (target != nullptr && target != region)
        return nullptr;
    const AnimData *data = DataOf(region);
    if (data == nullptr || !data->hasPosition || !IsTexture(region))
        return nullptr;
    return Corners(region);
}

} // namespace

void AddAnimScale(void *region, void *target, int origin, float offsetX, float offsetY, float x, float y) {
    if (IsFrame(region)) {
        // CSimpleFrame::AddAnimScale.
        if (target == region)
            target = nullptr;
        ForEachChild(region, [=](void *child) { AddAnimScale(child, target, origin, offsetX, offsetY, x, y); });
        return;
    }
    // CSimpleFontString::AddAnimScale: the text grows from its origin by the
    // x scale; the last scale animation of the update wins.
    if (AnimData *data = AnimatedString(region, target)) {
        data->scale = 1.0f - x;
        return;
    }
    // CSimpleTexture::AddAnimScale -> ApplyScaleAnim.
    float *c = AnimatedCorners(region, target);
    if (c == nullptr)
        return;
    float cx, cy;
    GetOriginOffset(origin, c, offsetX, offsetY, cx, cy);
    for (int i = 0; i < 4; ++i) {
        c[i * 3 + 0] = (cx - c[i * 3 + 0]) * x + c[i * 3 + 0];
        c[i * 3 + 1] = (cy - c[i * 3 + 1]) * y + c[i * 3 + 1];
    }
}

void AddAnimRotation(void *region, void *target, int origin, float offsetX, float offsetY, float radians) {
    if (IsFrame(region)) {
        // CSimpleFrame::AddAnimRotation.
        if (target == region)
            target = nullptr;
        ForEachChild(region, [=](void *child) { AddAnimRotation(child, target, origin, offsetX, offsetY, radians); });
        return;
    }
    // CSimpleFontString::AddAnimRotation: the text turns about its origin;
    // the last rotation animation of the update wins.
    if (AnimData *data = AnimatedString(region, target)) {
        data->rotation = radians;
        return;
    }
    // CSimpleTexture::AddAnimRotation -> ApplyRotationAnim.
    float *c = AnimatedCorners(region, target);
    if (c == nullptr)
        return;
    float cx, cy;
    GetOriginOffset(origin, c, offsetX, offsetY, cx, cy);
    const float cs = std::cos(radians);
    const float sn = std::sin(radians);
    for (int i = 0; i < 4; ++i) {
        const float x = c[i * 3 + 0] - cx;
        const float y = c[i * 3 + 1] - cy;
        c[i * 3 + 0] = x * cs - y * sn + cx;
        c[i * 3 + 1] = x * sn + y * cs + cy;
    }
}

void FontStringBaked(void *node, void *fontString) {
    if (g_data.empty())
        return;
    AnimData *data = DataOf(fontString);
    if (data == nullptr)
        return;
    if (data->rotation != 0.0f || data->scale != 1.0f)
        Texture::Transform::ScaleRotateFontStringNode(node, data->scale, data->rotation);
    data->bakedRotation = data->rotation;
    data->bakedScale = data->scale;
}

// ---- The 3.80.2 client's other animation types ------------------------------------
//
// Each acts on the animation's target, or the group's region when it has
// none, through that region's own slot (3.80.2's animatable object +0x80,
// +0x78, +0x50, +0x48, +0x68). A frame passes texture coordinates and the
// line animations to everything below it and ignores a vertex colour or a
// flip book; a region that has no such slot ignores the animation, with no
// error.

namespace {

// `fn` for `object`, or for every region below it when it is a frame.
template <typename Fn> void ForEachRegionBelow(void *object, Fn &fn) {
    if (IsFrame(object))
        ForEachChild(object, [&fn](void *child) { ForEachRegionBelow(child, fn); });
    else
        fn(object);
}

void *ActedOn(void *region, void *target) { return target != nullptr ? target : region; }

using SetTexCoordCorners_t = void(__fastcall *)(void *texture, void *edx, const float *values);

// The size a flip book's cells are measured against: the atlas's, else the
// loaded image's. False before the image is loaded.
bool ImageSize(void *texture, float &width, float &height) {
    if (const Texture::Atlas::Info *atlas = Texture::Atlas::Current(texture)) {
        width = atlas->width;
        height = atlas->height;
        return width > 0.0f && height > 0.0f;
    }
    void *image = Game::Read<void *>(texture, Offsets::OFF_SIMPLETEXTURE_HTEXTURE);
    const void *device = image != nullptr ? Game::Read<void *>(image, Offsets::OFF_HTEXTURE_DEVICE) : nullptr;
    if (device == nullptr)
        return false;
    width = static_cast<float>(Game::Read<uint32_t>(device, Offsets::OFF_GXTEX_WIDTH));
    height = static_cast<float>(Game::Read<uint32_t>(device, Offsets::OFF_GXTEX_HEIGHT));
    return width > 0.0f && height > 0.0f;
}

} // namespace

void SetAnimVertexColor(void *region, void *target, uint32_t bgra) {
    void *object = ActedOn(region, target);
    if (!IsFrame(object))
        Frame::Region::SetColor(object, bgra);
}

void SetAnimFlipBookFrame(void *region, void *target, uint32_t rows, uint32_t columns, uint32_t frames,
                          uint32_t frameWidth, uint32_t frameHeight, float progress) {
    void *texture = ActedOn(region, target);
    if (rows == 0 || columns == 0 || IsFrame(texture) || !IsTexture(texture))
        return;
    const uint32_t count = frames != 0 ? frames : rows * columns;
    uint32_t index = static_cast<uint32_t>(static_cast<float>(count) * progress);
    if (index > count - 1)
        index = count - 1;
    float cellWidth = 1.0f / static_cast<float>(columns);
    float cellHeight = 1.0f / static_cast<float>(rows);
    float width, height;
    if (frameWidth != 0 && frameHeight != 0 && ImageSize(texture, width, height)) {
        cellWidth = static_cast<float>(frameWidth) / width;
        cellHeight = static_cast<float>(frameHeight) / height;
    }
    const float left = static_cast<float>(index % columns) * cellWidth;
    const float top = static_cast<float>(index / columns) * cellHeight;
    const float right = left + cellWidth;
    const float bottom = top + cellHeight;
    // UL, LL, UR, LR, through the texture's own setter: it stays when the
    // animation ends, and an atlas maps the cell into its piece.
    const float corners[8] = {left, top, left, bottom, right, top, right, bottom};
    reinterpret_cast<SetTexCoordCorners_t>(Offsets::FUN_SIMPLETEXTURE_SET_TEXCOORD_CORNERS)(texture, nullptr, corners);
    // 3.80.2's setter also replaces the stored copy a texture-coordinate
    // animation starts from.
    if (AnimData *data = DataOf(texture); data != nullptr && data->hasTexCoords)
        std::memcpy(data->texCoords, TexCoords(texture), sizeof(data->texCoords));
}

void SetAnimRadialProgress(void *region, void *target, float percent) {
    void *texture = ActedOn(region, target);
    if (!IsFrame(texture) && IsTexture(texture))
        Texture::Radial::SetPercent(texture, percent);
}

void AddAnimTexCoord(void *region, void *target, float u, float v) {
    auto apply = [u, v](void *texture) {
        const AnimData *data = DataOf(texture);
        if (data == nullptr || !data->hasTexCoords || !IsTexture(texture))
            return;
        float *coords = TexCoords(texture);
        for (int i = 0; i < 4; ++i) {
            coords[i * 2 + 0] += u;
            coords[i * 2 + 1] += v;
        }
    };
    ForEachRegionBelow(ActedOn(region, target), apply);
}

void AddAnimLineTranslation(void *region, void *target, float x, float y) {
    auto apply = [x, y](void *line) {
        const AnimData *data = DataOf(line);
        if (data == nullptr || !data->hasPosition || !Texture::Line::Is(line))
            return;
        float *c = Corners(line);
        // 3.80.2's 0x1428D1C60: d = v0 - v2, the line from its end to its
        // start; the offset goes through (dx, dy; dy, -dx). An exactly
        // vertical line moves too (3.80.2's multiplies by dx and drops it).
        float dx = CornerX(c, 0) - CornerX(c, 2);
        float dy = CornerY(c, 0) - CornerY(c, 2);
        const float length = std::sqrt(dx * dx + dy * dy);
        if (!(length > 0.0f))
            return;
        dx /= length;
        dy /= length;
        const float wx = dx * x + dy * y;
        const float wy = dy * x - dx * y;
        for (int i = 0; i < 4; ++i) {
            c[i * 3 + 0] += wx;
            c[i * 3 + 1] += wy;
        }
    };
    ForEachRegionBelow(ActedOn(region, target), apply);
}

void AddAnimLineScale(void *region, void *target, int origin, float offsetX, float offsetY, float x, float y) {
    auto apply = [=](void *line) {
        const AnimData *data = DataOf(line);
        if (data == nullptr || !data->hasPosition || !Texture::Line::Is(line))
            return;
        float *c = Corners(line);
        // 3.80.2's 0x1405AEC80: turn the quad level along the line, scale it
        // toward the origin found on the level quad, turn it back.
        const float angle = std::atan2(CornerY(c, 2) - CornerY(c, 0), CornerX(c, 2) - CornerX(c, 0));
        const float px = CornerX(c, 0), py = CornerY(c, 0);
        const float cs = std::cos(angle), sn = std::sin(angle);
        float level[12];
        for (int i = 0; i < 4; ++i) {
            const float rx = c[i * 3 + 0] - px, ry = c[i * 3 + 1] - py;
            level[i * 3 + 0] = rx * cs + ry * sn;
            level[i * 3 + 1] = -rx * sn + ry * cs;
            level[i * 3 + 2] = c[i * 3 + 2];
        }
        float ox, oy;
        GetOriginOffset(origin, level, offsetX, offsetY, ox, oy);
        for (int i = 0; i < 4; ++i) {
            const float lx = (ox - level[i * 3 + 0]) * x + level[i * 3 + 0];
            const float ly = (oy - level[i * 3 + 1]) * y + level[i * 3 + 1];
            c[i * 3 + 0] = lx * cs - ly * sn + px;
            c[i * 3 + 1] = lx * sn + ly * cs + py;
        }
    };
    ForEachRegionBelow(ActedOn(region, target), apply);
}

float *TextureBaseCorners(void *texture) {
    if (g_data.empty())
        return nullptr;
    AnimData *data = DataOf(texture);
    return data != nullptr && data->hasPosition && IsTexture(texture) ? data->position : nullptr;
}

bool StringAnimated(void *fontString) {
    if (g_data.empty())
        return false;
    const AnimData *data = DataOf(fontString);
    return data != nullptr && (data->rotation != 0.0f || data->scale != 1.0f || data->bakedRotation != 0.0f ||
                               data->bakedScale != 1.0f);
}

void *FindRegionByName(const char *name) {
    void *L = Game::Lua::State();
    if (L == nullptr || name == nullptr)
        return nullptr;
    Game::Lua::PushString(L, name);
    Game::Lua::RawGet(L, Game::Lua::GLOBALS_INDEX);
    void *object = Game::Lua::Type(L, -1) == Game::Lua::TYPE_TABLE ? Game::Lua::ResolveObject(L, -1) : nullptr;
    Game::Lua::SetTop(L, -2);
    if (object == nullptr || IsOurs(object) || !Game::Lua::IsA(object, Offsets::VAR_REGION_LUA_TYPE_ID))
        return nullptr;
    return object;
}

// The leading `$parent` steps that stay among our objects (an animation to
// its group, a group to its region) are taken here; the rest of the path,
// from that region, is the one Xml::Anchors resolves for relativeKey.
void *FindRegionByKey(Object *from, const char *path) {
    if (from == nullptr || path == nullptr)
        return nullptr;
    void *current = from;
    const char *p = path;
    while (current != nullptr && IsOurs(current)) {
        const char *dot = std::strchr(p, '.');
        const std::string part = dot != nullptr ? std::string(p, dot) : std::string(p);
        if (Game::StrCmpI(part.c_str(), "$parent") != 0)
            return nullptr; // a key on a group or animation names no region
        current = static_cast<Object *>(current)->parent;
        p = dot != nullptr ? dot + 1 : p + part.size();
    }
    if (current == nullptr)
        return nullptr;
    if (*p != '\0')
        current = ::Xml::Anchors::ResolveKeyPath(current, p, false);
    if (current == nullptr || IsOurs(current) || !Game::Lua::IsA(current, Offsets::VAR_REGION_LUA_TYPE_ID))
        return nullptr;
    return current;
}

} // namespace Animation::Region
