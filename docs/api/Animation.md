# Animation

Animation groups on frames, textures and font strings, made in Lua or XML.
Groups and animations are real UI objects: `GetObjectType`,
`IsObjectType`, `GetName`, `GetParent` and named globals work as they do
for frames.

A group updates once per frame, after its frame's `OnUpdate`. A group on a
hidden frame does not advance until the frame shows again.

## `region:CreateAnimationGroup([name [, templateName]])`

Creates an `AnimationGroup` on a frame, texture or font string and returns
it. `name` can start with `$parent`. `templateName` names a virtual
`<AnimationGroup>` to inherit. `region:GetAnimationGroups()` returns the
region's groups. `region:StopAnimating()` stops every playing group of the
region and, for a frame, of every frame, texture and font string inside it.

```lua
local group = frame:CreateAnimationGroup()
local fade = group:CreateAnimation("Alpha")
fade:SetFromAlpha(1)
fade:SetToAlpha(0)
fade:SetDuration(0.5)
fade:SetSmoothing("OUT")
group:SetScript("OnFinished", function(self) frame:Hide() end)
group:Play()
```

## Arguments and errors

The methods of groups, animations and control points check their
arguments. A wrong argument raises `bad argument #n to 'Method' (usage)`,
where `usage` is the method's usage text, for example
`Usage: self:SetLooping(loopType)`. A number that is not finite raises
`must be a finite number - usage`. A number out of range raises
`outside of expected range a to b - usage`. Methods that take a whole
number drop the fraction.

## AnimationGroup

| Method | Description |
|---|---|
| `Play([reverse, offset])` | Starts the group. `offset` runs that many seconds of the group at once, right after `OnPlay`. |
| `Restart([reverse, offset])` | Stops the group, then plays it. |
| `SetPlaying(play)` | `true` plays the group from the start. `false` stops it. |
| `Pause()`, `Stop()`, `Finish()` | `Finish` lets the current loop end, then the group stops. |
| `IsPlaying()`, `IsPaused()`, `IsDone()`, `IsPendingFinish()`, `IsReverse()` | `IsReverse` returns the direction that the group started in. |
| `GetProgress()`, `GetElapsed()`, `GetDuration()` | |
| `SetAnimationSpeedMultiplier(multiplier)` / `GetAnimationSpeedMultiplier()` | 1 by default. |
| `SetLooping(loopType)` / `GetLooping()`, `GetLoopState()` | `"NONE"`, `"REPEAT"` or `"BOUNCE"`. |
| `SetToFinalAlpha(setToFinalAlpha)` / `IsSetToFinalAlpha()` | |
| `SetIgnoreFramerateThrottle(ignore)` / `GetIgnoreFramerateThrottle()` | `true` makes the progress step on every frame. Refer to `SetMaxAnimFramerate`. |
| `CreateAnimation([animationType, name, templateName])`, `GetAnimations()`, `RemoveAnimations()` | |

The scripts are `OnLoad`, `OnPlay`, `OnPause`, `OnStop(self, requested)`,
`OnFinished(self, requested)`, `OnLoop(self, loopState)` and
`OnUpdate(self, elapsed)`. Use `SetScript`, `GetScript`, `HookScript` and
`HasScript`.

`Play` has these results:

- A paused group continues from where it is. `reverse` has no effect.
- A group that plays in the same direction does not change.
- A group that plays in the other direction turns around where it is. It
  does not start again, and `OnPlay` does not run. A group that loops does
  not turn around.

When a group ends, its progress goes back to 0. After the end, `IsDone`
returns false. To find out when a group ends, use `OnFinished`.

Animations with the same order play together, and the orders play one
after another. An order lasts as long as its longest
`startDelay + duration + endDelay`. `BOUNCE` plays every other loop
backwards.

`SetAnimationSpeedMultiplier` changes how fast the animations move. 2 is
twice as fast, and 0 stops them. A negative value moves them backwards.
`GetElapsed` is in the changed time. `OnUpdate` gets the time of the frame.

`RemoveAnimations` stops the group, with `requested` false. Then it removes
every animation from the group and destroys it.

After `SetToFinalAlpha(true)`, each `Alpha` animation of the group keeps
the alpha that it ends on when the group finishes. This includes a group
that ends after `Finish`. `Stop` puts the stored alpha back.

## Animation

`group:CreateAnimation(animationType)` takes one of the type names in the
next table. Letter case has no effect. Any other name makes an
`"Animation"`, which has only timing and scripts. A new animation has
order 0.

| `animationType` | `GetObjectType()` |
|---|---|
| `"Animation"`, `"Alpha"`, `"Translation"`, `"Scale"`, `"Rotation"`, `"Path"` | The same name. |
| `"VertexColor"`, `"FlipBook"` | The same name. |
| `"TextureCoord"` | `"TextureCoordTranslation"` |
| `"LineTranslation"`, `"LineScale"` | The same name. `IsObjectType("Translation")` or `IsObjectType("Scale")` is also true. |

CAUTION: `CreateAnimation("TextureCoordTranslation")` makes an
`"Animation"`, not a texture coordinate animation. Use `"TextureCoord"`.

| Method | Description |
|---|---|
| `Play()`, `Pause()`, `Stop()`, `Restart()`, `SetPlaying(play)` | These change only the animation, not its group. `Pause` pauses the group too. |
| `IsPlaying()`, `IsPaused()`, `IsStopped()`, `IsDelaying()`, `IsDone()` | |
| `GetElapsed()`, `GetProgress()`, `GetSmoothProgress()` / `SetSmoothProgress(progress)` | |
| `SetDuration(durationSec [, recomputeGroupDuration])` / `GetDuration()` | |
| `SetStartDelay(delaySec [, recomputeGroupDuration])` / `GetStartDelay()` | |
| `SetEndDelay(delaySec [, recomputeGroupDuration])` / `GetEndDelay()` | |
| `SetOrder(newOrder)` / `GetOrder()` | 0 to 99. |
| `SetSmoothing(weights)` / `GetSmoothing()` | `"NONE"`, `"IN"`, `"OUT"`, `"IN_OUT"` or `"OUT_IN"`. |
| `SetParent(parent [, order])`, `GetRegionParent()` | `parent` is a group or the name of a group. |

- A negative duration or delay becomes 0. The group's duration changes
  too, unless `recomputeGroupDuration` is `false`.
- `SetOrder` has no effect on an animation that has no group. A value out
  of range becomes 0 or 99.
- Smoothing follows a cosine curve: `IN` starts slow, `OUT` ends slow and
  `IN_OUT` does both. `GetSmoothing` returns `"IN_OUT"` for `"OUT_IN"`.
  `SetSmoothing("NONE")` does not remove a smoothing that you set before.
- Progress steps at most 30 times a second, unless the group ignores the
  framerate throttle.
- The scripts are those of the group, except `OnLoop`. An animation's
  `OnFinished` gets no `requested` argument.

An animation changes the region of its group, or the target that you set.
The target must be that region, or a frame, texture or font string inside
it:

| Method | Target |
|---|---|
| `SetTarget(region)` | The region. Another object raises `Error setting target <name>`. |
| `SetTargetName(name)` | The region with that global name. `name` can start with `$parent`. |
| `SetChildKey(childKey)` | The region at `region[childKey]`, where `region` is the region of the group. |
| `SetTargetKey(key)` | The region at the key path. `$parent` steps from the animation to its group, then to the region of the group, then to the parent of that region. The other parts are keys. |
| `SetTargetParent()` | The region of the group. |

- Each method returns `true`.
- A name or a key is looked up again each time that the animation plays.
- `GetTarget()` returns the target, or the region of the group if there
  is no target.

```lua
local glow = group:CreateAnimation("Alpha")
glow:SetChildKey("Glow")                    -- same as SetTargetKey("$parent.$parent.Glow")
```

## Animation types: `Alpha`, `Translation`, `Scale`, `Rotation`

| Type | Methods |
|---|---|
| `Alpha` | `SetFromAlpha(normalizedAlpha)` / `GetFromAlpha()`, `SetToAlpha(normalizedAlpha)` / `GetToAlpha()`, from 0 to 1; `SetChange(change)` / `GetChange()`, from -1 to 1 |
| `Translation` | `SetOffset(offsetX, offsetY)` / `GetOffset()` |
| `Scale` | `SetScale(x, y)` / `GetScale()`, `SetScaleFrom(x, y)` / `GetScaleFrom()`, `SetScaleTo(x, y)` / `GetScaleTo()`, `SetOrigin(point, x, y)` / `GetOrigin()` |
| `Rotation` | `SetDegrees(angle)` / `GetDegrees()`, `SetRadians(angle)` / `GetRadians()`, `SetOrigin(point, x, y)` / `GetOrigin()` |

`Alpha` changes the region's alpha while its group plays:

- When an `Alpha` animation first changes a region, the alpha of that
  region is stored. Only this region is stored: the region of the group,
  or the target of the animation.
- An `Alpha` animation on a frame changes only the alpha of the frame. It
  does not change the vertex color of the textures and font strings in
  the frame.
- On each update, the alpha becomes `from + (to - from) × progress`. A
  value that you do not set is 0. While the group plays, `GetAlpha`
  returns the animated value.
- The alpha values are kept in 256 steps, so `SetFromAlpha(0.5)` reads
  back as about 0.498. A value out of range becomes 0 or 1.
- When the last group with an `Alpha` animation on the region, or on a
  frame around it, stops or finishes, the stored alpha comes back.
- While the group plays, a value that you set with `SetAlpha` on the
  changed region is replaced on the next update. On a texture or a font
  string, the alpha is the alpha of the vertex color. Thus a value from
  `SetVertexColor` is also replaced.
- During its start delay, an `Alpha` animation does not change the alpha.
- When more than one `Alpha` animation applies to one region, the last one
  in the group wins. An animation that has finished keeps its end value
  until the group ends. An earlier order keeps its end value until the
  current order replaces it.
- `SetChange(change)` makes the animation add `change × progress` to the
  stored alpha. `SetFromAlpha` or `SetToAlpha` sets the animation back to
  `from` and `to`.

```lua
local fadeIn = group:CreateAnimation("Alpha")
fadeIn:SetFromAlpha(frame:GetAlpha())       -- start from the current alpha
fadeIn:SetToAlpha(1)
```

`Translation` moves what the region draws:

- The offset is in UI pixels at a scale of 1. The scale of the region does
  not change it.
- On a texture or font string, the texture or the text moves. On a frame,
  every texture and font string inside it moves, also those of the frames
  inside it. The frame itself does not move.
- The rect of the region does not move. `GetLeft`, `GetRect`, anchors and
  mouse clicks stay where the layout puts them.
- If the layout moves the region while the group plays, the drawing moves
  with it and keeps the offset.
- When the last group with a `Translation`, `Scale` or `Rotation` animation
  stops or finishes, the drawing goes back to its place.

`Scale` has two modes:

- `SetScale(x, y)` scales from 1 to `x, y`. In this mode, `GetScaleFrom`
  returns `0, 0`.
- `SetScaleFrom(x, y)` and `SetScaleTo(x, y)` set the scale at the start
  and at the end. Each is 1 by default. In this mode, `GetScale` returns
  `0, 0`.
- Each value is 0.001 or more.

`Scale` and `Rotation` change the drawing in the same way:

- On a texture, they scale or turn it around the origin from `SetOrigin`. The
  default origin is the center. The origin offset is in UI pixels, and it
  follows the direction of the texture's bottom edge.
- A positive angle turns counter-clockwise.
- More than one animation adds up in the order they apply. For example, a
  `Rotation` after a `Translation` turns around the moved texture.
- On a font string, the text scales and turns around the point where its
  first line starts, and `SetOrigin` does not change that point. A font
  string uses only the x value of `SetScale`. When more than one `Scale`
  or `Rotation` animation applies to one font string, the last one wins.
- Scaled text is stretched. It is not drawn again at the larger font size.

## Animation types: `VertexColor`, `FlipBook`, `TextureCoordTranslation`

| Type | Methods |
|---|---|
| `VertexColor` | `SetStartColor(color)` / `GetStartColor()`, `SetEndColor(color)` / `GetEndColor()` |
| `FlipBook` | `SetFlipBookRows(rows)`, `SetFlipBookColumns(columns)`, `SetFlipBookFrames(frames)`, `SetFlipBookFrameWidth(width)`, `SetFlipBookFrameHeight(height)`, and a `Get` method for each |
| `TextureCoordTranslation` | `SetOffset(offsetU, offsetV)` / `GetOffset()` |

`VertexColor` changes the vertex color of a texture, a line or a font
string from the start color to the end color:

- `color` is a table with all four of `r`, `g`, `b` and `a`, for example
  from `CreateColor`. A missing field raises the usage error. Each value
  becomes a value from 0 to 1.
- Both colors are opaque white by default. The getters return a new
  `ColorMixin` color.
- The animation replaces the color and the alpha of the region. It shows
  the start color during the start delay.
- The color stays after the animation ends. A gradient on the region is
  removed.
- On a frame, the animation has no effect.

`FlipBook` shows one cell of a sprite sheet at a time on a texture or a
line:

- The sheet is `rows` × `columns` cells. The cells go from left to right,
  then from top to bottom.
- `frames` is the number of cells to show. When it is 0, it is
  `rows × columns`.
- `frameWidth` and `frameHeight` give the size of a cell in pixels of the
  image. When one of them is 0, a cell is the image divided by the grid.
- On a texture that shows an atlas, the cells divide the atlas piece.
- With 0 rows or 0 columns, the animation shows nothing. It shows nothing
  during the start delay either.
- The last cell stays after the animation ends.

`TextureCoordTranslation` moves the texture coordinates of a texture or a
line by `offset × progress`. On a frame, it moves the texture coordinates
of every texture inside it. The coordinates go back when the group ends.
A pair of offsets that is almost 0 becomes 0.

```lua
local sheet = group:CreateAnimation("FlipBook")
sheet:SetFlipBookRows(4)
sheet:SetFlipBookColumns(4)
sheet:SetDuration(1)
group:SetLooping("REPEAT")
```

## Animation type: `RadialProgress`

| Method | What it does |
|---|---|
| `SetFromPercent(percent)` / `GetFromPercent()` | The fill percentage at the start. The default is 0. |
| `SetToPercent(percent)` / `GetToPercent()` | The fill percentage at the end. The default is 0. |

`RadialProgress` moves the fill of a
[radial progress bar](Frame.md#radial-progress-bars) from the start percentage to
the end percentage. The fill stays after the animation ends. The animation
does not turn the radial progress bar on, and it has no effect on a region
that is not a texture.

In XML, the attributes are `fromPercent` and `toPercent`:

```xml
<AnimationGroup parentKey="HoldAnim">
    <RadialProgress childKey="LoadBar" fromPercent="0" toPercent="1" duration="2"/>
</AnimationGroup>
```

## Animation types: `LineTranslation`, `LineScale`

These types change a Line (refer to `frame:CreateLine`). They have the
methods of `Translation` and of `Scale`.

- `LineTranslation` moves the line in its own frame. `offsetX` goes along
  the line, toward its start. `offsetY` goes across it.
- `LineScale` scales the line in its own frame. `x` is along the line and
  `y` is across it.
- On a frame, the animations change every line inside it. Other regions
  have no change.

## `Path` and `ControlPoint`

A `Path` moves the region through its control points. Each point is an
offset from where the region is, in the same units as a `Translation`.

```lua
local path = group:CreateAnimation("Path")
path:SetDuration(2)
path:SetCurveType("SMOOTH")
path:CreateControlPoint():SetOffset(50, 20)
path:CreateControlPoint():SetOffset(100, 0)
```

- The path starts at offset 0 and ends at its last point.
- The points are spread evenly over the animation: with 4 points, the
  region is at point 1 at a quarter of the progress, at point 2 at half,
  and so on.
- `SetCurveType("NONE")` (the default) moves in straight lines between the
  points. `SetCurveType("SMOOTH")` moves along a smooth curve through them.
- The drawing moves as with a `Translation`: the rect of the region does
  not move, and the drawing goes back to its place when the group ends.

| Object | Methods |
|---|---|
| `Path` | `SetCurveType(curveType)` / `GetCurveType()`, also as `SetCurve` / `GetCurve`; `CreateControlPoint([name, templateName, order])`, `GetControlPoints()`, `GetMaxControlPointOrder()` |
| `ControlPoint` | `SetOffset(offsetX, offsetY)` / `GetOffset()`, `SetOrder(order)` / `GetOrder()`, `SetParent(path [, order])`, `GetParent()`, `GetName()`, `GetObjectType()`, `IsObjectType(type)` |

- The points go in the order of their `order`, from 0 to 99. A point
  without an order goes after the last one.
- `GetMaxControlPointOrder` returns -1 when the path has no points.
- If you give a point an order that another point already has, the new
  point takes it, and the other points move up by one.
- `SetParent` moves a point to another path. The point keeps its order.

## `<Animations>` in XML

```xml
<Frame name="MyFrame">
    <Animations>
        <AnimationGroup parentKey="Pulse" looping="BOUNCE">
            <Alpha fromAlpha="1" toAlpha="0.5" duration="0.4" smoothing="IN_OUT"/>
            <Scripts>
                <OnFinished>MyFrame_OnPulseDone(self)</OnFinished>
            </Scripts>
        </AnimationGroup>
    </Animations>
</Frame>
```

An `<Animations>` block on a frame, texture or font string builds its
groups before the frame's `OnLoad`, and each group's `OnLoad` runs when it
is built. Groups read `name`, `inherits`, `parentKey`, `parentArray`,
`looping` and `setToFinalAlpha`. `parentArray` adds the group to a list on
its region, as it does for a frame or a texture. Animations read `name`,
`inherits`, `parentKey`, `target`, `targetKey`, `childKey`, `duration`,
`startDelay`, `endDelay`, `order`, `smoothing`, and their type's own
attributes:

| Element | Attributes and children |
|---|---|
| `<Alpha>` | `fromAlpha` / `toAlpha` |
| `<Translation>`, `<LineTranslation>` | `offsetX` / `offsetY` |
| `<Scale>`, `<LineScale>` | `scaleX` / `scaleY`, `fromScaleX` / `fromScaleY` / `toScaleX` / `toScaleY`, `<Origin>` |
| `<Rotation>` | `degrees` / `radians`, `<Origin>` |
| `<VertexColor>` | `<StartColor>` / `<EndColor>`, color elements |
| `<FlipBook>` | `flipBookRows`, `flipBookColumns`, `flipBookFrames`, `flipBookFrameWidth`, `flipBookFrameHeight` |
| `<TextureCoordTranslation>` | `offsetU` / `offsetV` |

- `order` is 0 to 99. A value out of range is reported and becomes 0 or
  99.
- `flipBookRows="0"` or `flipBookColumns="0"` is reported, and the value
  does not change.

```xml
<Frame name="MyButtonGlow">
    <Layers>
        <Layer level="OVERLAY">
            <Texture parentKey="Glow" file="Interface\Buttons\UI-ActionButton-Border" alphaMode="ADD" alpha="0"/>
        </Layer>
    </Layers>
    <Animations>
        <AnimationGroup parentKey="FlashIn" setToFinalAlpha="true">
            <Alpha childKey="Glow" fromAlpha="0" toAlpha="1" duration="0.3"/>
        </AnimationGroup>
    </Animations>
</Frame>
```
A `<Path>` reads `curve` and a `<ControlPoints>` block:

```xml
<Path curve="SMOOTH" duration="2">
    <ControlPoints>
        <ControlPoint offsetX="50" offsetY="20"/>
        <ControlPoint parentKey="End" offsetX="100" offsetY="0"/>
    </ControlPoints>
</Path>
```

A `<ControlPoint>` reads `name`, `inherits`, `parentKey` (set on the path)
and `offsetX` / `offsetY`.

- A virtual `<AnimationGroup>`, animation element or `<ControlPoint>` at
  the top level of a file is a template for `inherits` and for the
  `templateName` arguments.
- Animations without an `order` have order 0, and they play together.
- `<Scripts>` bodies see `self` and their script's arguments (`elapsed`,
  `requested`, `loopState`). A script element can name a global function
  with `function=`.

## `SetMaxAnimFramerate(framesPerSec)` / `GetMaxAnimFramerate()`

Animations change what they show at most this many times per second. The
default is `30`. A group with `SetIgnoreFramerateThrottle(true)` changes
on every frame.

```lua
SetMaxAnimFramerate(60)
print(GetMaxAnimFramerate())   -- 60
```

- The value is for all animations.
- `0` stops the animations from changing until they finish.

## `ShakeStrengthUI`

This cvar sets how far interface effects shake a frame.
`ScriptAnimationUtil.ShakeFrame` and `ScriptAnimationUtil.ShakeFrameRandom`
multiply each shake offset by the value. The default is `1`. At `0` or
less, the frame does not shake.

The "UI Shake Strength" box under Motion on the Interface page of the
ClassicAPI options sets the cvar.
