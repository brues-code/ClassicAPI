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

#pragma once

#include "animation/Object.h"

#include <cstdint>
#include <string>
#include <vector>

// 4.3.4's CSimpleAnimGroup and CSimpleAnim (and its Alpha, Translation,
// Scale, Rotation and Path subclasses, and Path's CSimpleControlPoint), ported from the decompiled client
// (wowdecomp15595 Engine/Source/Frame/CSimpleAnimGroup.cpp, CSimpleAnim.cpp).
// Field and function names follow it; the comments say where 1.12 differs.
namespace Animation {

class Anim;
class ControlPoint;

enum LoopType { LOOP_NONE = 0, LOOP_REPEAT = 1, LOOP_BOUNCE = 2 };
enum LoopState { STATE_NONE = 0, STATE_FORWARD = 1, STATE_REVERSE = 2 };

// m_flags.
constexpr uint8_t GROUP_LOADING = 0x01;
constexpr uint8_t GROUP_PENDING_FINISH = 0x02;
constexpr uint8_t GROUP_PAUSED = 0x04;
constexpr uint8_t GROUP_STOPPING = 0x08;
// SetIgnoreFramerateThrottle (a 4.3.4 method 3.80.2 does not have, kept for
// addons that call it): progress steps on every frame.
constexpr uint8_t GROUP_IGNORE_THROTTLE = 0x10;

// Script indexes (Class::scriptNames order).
enum GroupScript { G_ONLOAD, G_ONPLAY, G_ONPAUSE, G_ONSTOP, G_ONFINISHED, G_ONUPDATE, G_ONLOOP };
enum AnimScript { A_ONLOAD, A_ONPLAY, A_ONPAUSE, A_ONSTOP, A_ONFINISHED, A_ONUPDATE };

class Group : public Object {
  public:
    static Class s_class;

    // `region`: the 1.12 region (frame, texture or font string) it animates.
    Group(void *region, const char *name);
    ~Group();

    void *RegionObject() const { return parent; }

    bool IsDone() const;
    bool IsPlaying() const { return loopState != STATE_NONE && !(flags & GROUP_PAUSED); }
    // 3.80.2's Play (0x1405A7130): `offset` seconds of update run at once.
    bool Play(bool reverse, float offset);
    void Pause();
    void Stop(bool requested);
    void Finish();
    // RemoveAnimations: stop, then detach every animation and release it.
    void RemoveAnimations();
    // The direction the group was started in (3.80.2's +0x81: Play's
    // `reverse`, flipped by a BOUNCE loop, not by Play's in-place flip).
    // IsReverse, GetLoopState and OnLoop read it.
    bool StartedReverse() const { return loopState != STATE_NONE && startedReverse; }
    bool OnUpdate(float elapsedSec);
    bool HasAlphaAnim() const;
    bool HasPositionAnim() const;
    bool HasTexCoordAnim() const;

    // Later clients' setToFinalAlpha: when the group finishes, its alpha
    // animations' targets keep the alpha they end on (KeepAnimAlpha).
    bool setToFinalAlpha = false;

    void NotifyAnimAdded(Anim *anim);
    void SetAnimOrder(Anim *anim, int value);
    void NotifyAnimRemoved(Anim *anim);
    void SortAnimations();
    void ComputeDuration();
    // XML: 4.3.4's PostLoadXML - every animation's, then sort, then OnLoad.
    void PostLoadXML();

    LoopType loopType = LOOP_NONE;
    float duration = 0.0f;
    // SetAnimationSpeedMultiplier: each animation's step is dt x this.
    float speedMultiplier = 1.0f;
    bool startedReverse = false;
    LoopState loopState = STATE_NONE;
    uint8_t flags = 0;
    int currentOrder = -1;
    float elapsed = 0.0f;
    float progress = 0.0f;
    std::vector<Anim *> animations;              // m_animations, creation order
    std::vector<std::vector<Anim *>> animLists;  // m_animLists, by order

  private:
    std::vector<Anim *> *RegisterAnimList(int order);
    bool AddAnimListNode(std::vector<Anim *> *list, Anim *anim);
    bool RemoveAnimListNode(Anim *anim);
    bool AdvanceLoopState(float elapsedSec, float remaining);
    bool DoGroupUpdateWork(float elapsedSec);
    void ResetAnims();
    // Play on a playing group in the other direction: turn around where it is.
    void FlipDirection();
};

enum AnimKind {
    KIND_ANIMATION,
    KIND_ALPHA,
    KIND_TRANSLATION,
    KIND_SCALE,
    KIND_ROTATION,
    KIND_PATH,
    // The 3.80.2 client's other five (CSimpleVertexColorAnim, CSimpleFlipBookAnim,
    // CSimpleTextureCoordTranslationAnim, CSimpleLineTranslationAnim,
    // CSimpleLineScaleAnim).
    KIND_VERTEX_COLOR,
    KIND_FLIPBOOK,
    KIND_TEXCOORD,
    KIND_LINE_TRANSLATION,
    KIND_LINE_SCALE,
    // Retail's SimpleAnimRadialProgress: a texture's radial progress bar
    // percent (Texture::Radial).
    KIND_RADIAL_PROGRESS,
};

class Anim : public Object {
  public:
    static Class s_class;            // "Animation"
    static Class s_alphaClass;       // "Alpha"
    static Class s_translationClass; // "Translation"
    static Class s_scaleClass;       // "Scale"
    static Class s_rotationClass;    // "Rotation"
    static Class s_pathClass;        // "Path"
    static Class s_vertexColorClass; // "VertexColor"
    static Class s_flipBookClass;    // "FlipBook"
    static Class s_texCoordClass;    // "TextureCoordTranslation"
    static Class s_lineTranslationClass; // "LineTranslation", a Translation
    static Class s_lineScaleClass;   // "LineScale", a Scale
    static Class s_radialProgressClass; // "RadialProgress"
    // The class of a CreateAnimation type name, any case; Animation for any
    // other (3.80.2's factory 0x1405A76A0). Texture coordinates are
    // "TextureCoord" here.
    static AnimKind KindOf(const char *typeName);
    // The same for an XML element, where they are <TextureCoordTranslation>.
    static AnimKind KindOfTag(const char *tag);

    Anim(Group *group, AnimKind kind, const char *name);
    ~Anim();

    Group *GetGroup() const { return static_cast<Group *>(parent); }
    void *GetRegionParent() const { return parent != nullptr ? GetGroup()->RegionObject() : nullptr; }

    bool Play();
    void Pause();
    void Stop(bool requested);
    bool IsDelaying() const;
    // `elapsedSec` is the step (scaled by the group's speed); OnUpdate gets
    // `rawSec`, the frame's.
    bool OnUpdate(float elapsedSec, float rawSec, float &consumed);
    // The direction turned in place: elapsed and progress mirrored.
    void Mirror();
    // RemoveAnimations: the animation leaves its group and is freed at the
    // next UI frame, when no script of it is running.
    static void Release(Anim *anim);
    void Apply(float progress);
    void SetStartDelay(float delay, bool notify);
    void SetEndDelay(float delay, bool notify);
    void SetDuration(float value, bool notify);
    static int ClampOrder(int value) { return value < 0 ? 0 : (value > 99 ? 99 : value); }
    void SetSmoothing(float in, float out);
    bool GetSmoothing(float &in, float &out) const;
    // SetParent to another group: out of the old group at the order it has,
    // then into the new one at `newOrder`.
    void ChangeParent(Group *group, int newOrder);
    // XML: 4.3.4's PostLoadXML - OnLoad.
    void PostLoadXML();

    AnimKind kind;
    float startDelay = 0.0f;
    float endDelay = 0.0f;
    float duration = 0.0f;
    float frameElapsed = 0.0f;
    float elapsed = 0.0f;
    float progressWithDelay = 0.0f;
    float progress = 0.0f;
    float smoothProgress = 0.0f;
    float orderPadding = 0.0f;
    int order = 0; // 0..99; a new animation is at 0 (3.80.2's constructor)
    uint8_t flags = 0;
    int playState = 0; // 0 stopped, 1 playing, 2 paused
    int loopState = STATE_NONE;
    void *target = nullptr;          // m_target, resolved from targetName or targetKey on Play
    char targetName[128] = {};       // m_targetName
    // Later clients' targetKey: a key path from the animation itself, where
    // `$parent` steps to the group, then the group's region, then that
    // region's parent. childKey "Icon" is "$parent.$parent.Icon".
    std::string targetKey;
    bool hasSmoother = false;
    float smoothIn = 0.0f, smoothOut = 0.0f;

    // Resolves targetName or targetKey into target, when either is set.
    void ResolveTarget();

    // Alpha: the alpha it fades from and to, as bytes (3.80.2's +0xA0 / +0xA1),
    // or, after SetChange (4.3.4's, kept for addons that call it), a change
    // of -255..255 added to the stored alpha.
    uint8_t fromAlpha = 0, toAlpha = 0;
    bool alphaRelative = false;
    int16_t change = 0;
    // Translation: the offset; Scale: the scale and origin; Rotation: the
    // angle and origin. Offsets in layout units, as 4.3.4 keeps them.
    float offsetX = 0.0f, offsetY = 0.0f;
    // Scale: from and to, 1 by default. Without SetScaleFrom / SetScaleTo
    // (scaleFromTo off) it scales from 1 to scaleTo, 4.3.4's m_scaleChange.
    float scaleFromX = 1.0f, scaleFromY = 1.0f;
    float scaleToX = 1.0f, scaleToY = 1.0f;
    bool scaleFromTo = false;
    float radians = 0.0f;
    int originPoint = 4; // FRAMEPOINT_CENTER
    float originX = 0.0f, originY = 0.0f;
    // VertexColor: the colours it blends from and to, BGRA, opaque white by
    // default.
    uint32_t startColor = 0xFFFFFFFF, endColor = 0xFFFFFFFF;
    // FlipBook: the sprite sheet's grid, its frame count (rows x columns
    // when 0) and a cell's size in pixels (the grid's when 0).
    uint32_t flipRows = 0, flipColumns = 0, flipFrames = 0, flipFrameWidth = 0, flipFrameHeight = 0;
    // TextureCoordTranslation: what is added to the texture coordinates.
    float texOffsetU = 0.0f, texOffsetV = 0.0f;
    // RadialProgress: the fill percentage it moves from and to, 0 by default
    // (UI.xsd's RadialProgressType).
    float fromPercent = 0.0f, toPercent = 0.0f;
    // Whether the start delay is running (3.80.2's Alpha and FlipBook draw
    // nothing then).
    bool InStartDelay() const;

    // Path (CSimplePathAnim, Path.cpp): the control points it owns in link
    // order (m_controlPoints), the same sorted by order (m_sortedPoints),
    // and the curve type (false NONE, true SMOOTH).
    std::vector<ControlPoint *> controlPoints;
    std::vector<ControlPoint *> sortedPoints;
    bool curve = false;
    void BuildSpline();
    void UpdateControlPointPositions();
    int FindControlPoint(int order) const;
    int GetMaxControlPointOrder() const;
    int RegisterSplineControlPoint(ControlPoint *point);
    void NotifyControlPointAdded(ControlPoint *point);
    void NotifyControlPointRemoved(ControlPoint *point);
    void NotifyControlPointOrderChanged(ControlPoint *point);
    void ApplyPath(float progress);

  private:
    float UpdateProgress(float elapsedSec);
};

// CSimpleControlPoint: a point of a Path, an offset from where the region
// is, in layout units.
class ControlPoint : public Object {
  public:
    static Class s_class; // "ControlPoint"

    // Links the point at the end of the path's points.
    ControlPoint(Anim *path, const char *name);
    ~ControlPoint();

    Anim *GetPath() const { return static_cast<Anim *>(parent); }
    bool ChangeParent(Anim *path);
    void SetOffset(float x, float y);
    void SetOrder(int value, bool notify, bool wrap);

    float offsetX = 0.0f, offsetY = 0.0f;
    float position = 0.0f; // m_position: the path progress the point is at
    int order = -1;
};

// 4.3.4's s_frameInterval: progress steps at most this often unless the
// group ignores the framerate throttle. 1/30 s until SetMaxAnimFramerate
// (Framerate.cpp) changes it.
extern float g_frameInterval;

// AnimationGroup:CreateAnimation (Anim.cpp, where the animation classes are).
int __fastcall Script_CreateAnimation(void *L);

const char *LoopTypeToString(LoopType type);
bool StringToLoopType(const char *text, LoopType &type);
const char *LoopStateToString(int state);
bool StringToSmoothWeights(const char *text, float &in, float &out);
const char *SmoothWeightsToString(float in, float out);

} // namespace Animation
