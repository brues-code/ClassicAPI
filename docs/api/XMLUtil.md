# XMLUtil

## `C_XMLUtil.GetTemplates()`

Returns an array of every registered **virtual XML template** — the
`virtual="true"` frames that `inherits=` targets — one entry per template:

```lua
for _, t in ipairs(C_XMLUtil.GetTemplates()) do
    print(t.name, t.type)   -- e.g.  "UIPanelButtonTemplate"  "Button"
end
```

Each entry is `{ name = <string>, type = <frameType> }`, where `type` is the
XML element tag the template was declared with (`"Frame"`, `"Button"`,
`"CheckButton"`, `"StatusBar"`, …).

The list holds every template that `inherits=` can use, so it covers every
template currently loaded from **both** Blizzard FrameXML and addon `.xml` files, and is
rebuilt on `/reload`. Font templates live in a separate registry and are not
included (`GetTemplates` returns frame templates).
Returns an empty table if no template has registered yet.

> **Note:** the standard `XMLTemplateListInfo` carries only
> the `name` and `type` fields, both provided here. There's no filtering —
> every virtual template is returned, in hash-table order (not load or
> alphabetical order).

## `C_XMLUtil.GetTemplateInfo(name)`

Returns an `XMLTemplateInfo` table for the named template, or `nil` if no
template of that name is registered:

```lua
local info = C_XMLUtil.GetTemplateInfo("StatFrameTemplate")
-- { type = "Frame", width = 104, height = 13, keyValues = {}, inherits = nil }
```

| Field | Type | Notes |
|---|---|---|
| `type` | string | The template's frame type — its XML element tag (`"Frame"`, `"Button"`, …). |
| `width` / `height` | number | The size **statically declared on the template itself** via a `<Size>` element, or `0` if it declares none (including when the size comes from an inherited template rather than a direct `<Size>`). |
| `keyValues` | table | The template's own [`<KeyValues>`](#keyvalues-in-xml) entries, in file order. Each entry is `{ key, keyType, type, value }`, with the text as written in the file. `keyType` and `type` are `"string"` when the file leaves them out. Entries from inherited templates are not included. The table is empty when the template has no entries. |
| `inherits` | string? | The template's `inherits=` attribute (a comma-delimited list), or `nil` if it inherits nothing. |

Lookup by name works as `inherits=` does, so it's case-insensitive and
covers both Blizzard FrameXML and addon templates.

> **Not provided:** the `sourceLocation` field (file:line where the
> template was defined); the client does not record source
> locations, so the field is omitted (reads as `nil`).

## `C_XMLUtil.DoesTemplateExist(name)`

Returns `true` if a virtual template of that name is registered, `false`
otherwise. It is the Blizzard global `DoesTemplateExist`, under `C_XMLUtil`:

```lua
if C_XMLUtil.DoesTemplateExist("MyAddonRowTemplate") then
    button = CreateFrame("Button", nil, parent, "MyAddonRowTemplate")
end
```

Case-insensitive, resolved through the same registry as `inherits=`.

## `inherits` with more than one template

A frame element can name a list of templates in `inherits`. Commas or
spaces divide the names. The templates apply from left to right, so a
later template overrides an earlier one. The element's own attributes and
children apply last.

```xml
<Button name="MyButton" inherits="UIPanelButtonTemplate, MyButtonTemplate"/>
```

If a name in the list is not a template, `FrameXML.log` gets the line
`Couldn't find inherited node: <name>`. The other templates still apply.

A frame element without a `parent` attribute gets its parent from the
templates. The first template in the list that names a parent gives it.

Textures and font strings use only one template.

## `parentKey` in XML

`parentKey="Name"` on a frame, texture or font string element sets
`parent.Name` to that object, so code reaches unnamed children as
`self.Icon` or `self.Close`:

```xml
<Frame name="MyFrame">
    <Layers>
        <Layer level="ARTWORK">
            <Texture parentKey="Icon" file="Interface\Icons\INV_Misc_QuestionMark"/>
            <FontString parentKey="Label" inherits="GameFontNormal"/>
        </Layer>
    </Layers>
    <Frames>
        <Button parentKey="Close" inherits="UIPanelCloseButton"/>
    </Frames>
    <Scripts>
        <OnLoad>this.Label:SetText("Hello")</OnLoad>
    </Scripts>
</Frame>
```

Keys are set while the parent is being built, so the parent's `OnLoad`
already sees them, and a `parentKey` inside a virtual template is set on
every frame built from it. A button's `<NormalTexture parentKey="...">`
works the same way.

## `KeyValues` in XML

A `<KeyValues>` element sets fields on the Lua table of the element that
holds it. Each `<KeyValue>` inside it is the same as `object[key] = value`:

```xml
<Frame name="MyFrame">
    <KeyValues>
        <KeyValue key="layoutIndex" value="3" type="number"/>
        <KeyValue key="title" value="Options"/>
        <KeyValue key="tooltipFrame" value="GameTooltip" type="global"/>
    </KeyValues>
    <Scripts>
        <OnLoad>print(this.layoutIndex, this.title, this.tooltipFrame:GetName())</OnLoad>
    </Scripts>
</Frame>
```

Frames, textures, font strings, `<AnimationGroup>` and animation elements
can hold a `<KeyValues>` element.

`type` sets how `value` is read. `keyType` sets how `key` is read. Both
are `string` if you leave them out:

| Type | Result |
|---|---|
| `string` | The text as written. |
| `number` | The text as a number. |
| `boolean` | `true` if the text starts with `t`, `y` or a digit from `1` to `9` (any case), or is `on` or `enabled`. Otherwise `false`. |
| `nil` | `nil`. This type clears a field that a template set. |
| `global` | The global variable with that name, `_G[value]`. A name with dots, such as `ScrollControllerMixin.Directions.Decrease`, reads one field at each dot. |

Numbers keep about seven significant digits, so integers up to 16777216
are exact.

A template's entries apply first, so an element's own entries replace
entries with the same key. The fields are set before `OnLoad` runs, and a
`<KeyValues>` element inside a virtual template applies to every frame
built from it. A `global` value reads the global when the element loads, so
the global must exist by then.

If an entry has no `key`, has no `value`, or has an unknown type,
`FrameXML.log` gets a warning and the entry is skipped.

## `mixin` in XML

A `mixin` attribute names one or more global tables. Commas or spaces
divide the names. Each table's fields are copied onto the element's Lua
table, the same as `Mixin(object, ...)`:

```xml
<Frame name="MyFrame" mixin="MyFrameMixin">
    <Scripts>
        <OnLoad method="OnLoad"/>
        <OnEvent method="OnEvent"/>
    </Scripts>
</Frame>
```

Frames, textures, font strings and `<AnimationGroup>` elements take a
`mixin` attribute. The tables must exist when the XML loads, so define them
in a Lua file that loads before the XML file.

The mixins of the templates in `inherits` apply first, in template order.
Then the element's own mixins apply, so a later mixin replaces fields of an
earlier one. All mixins apply before the element's
[`<KeyValues>`](#keyvalues-in-xml) and scripts load, so a `<KeyValue>`
replaces a default that a mixin gives. Frames from `CreateFrame` with a
template get the template's mixins too.

If a name is not a global table, `FrameXML.log` gets the warning
`Couldn't find mixin` and the other names still apply.

## `intrinsic` frame types in XML

A top-level frame element with `intrinsic="true"` makes a new frame type.
The element does not make a frame. Its `name` becomes the name of the type:

```xml
<Frame name="MyEventFrame" mixin="MyEventFrameMixin" intrinsic="true">
    <Scripts>
        <OnLoad method="OnLoad_Intrinsic"/>
        <OnShow method="OnShow_Intrinsic" intrinsicOrder="postcall"/>
    </Scripts>
</Frame>
```

Use the name as an XML element, or as the type in `CreateFrame`:

```xml
<MyEventFrame name="MyFrame" parent="UIParent"/>
```

```lua
local f = CreateFrame("MyEventFrame", nil, UIParent)
```

- The frame has the type of the element that made the type. In the
  example, `GetObjectType()` returns `"Frame"`.
- The content of the type applies first. Then the templates in `inherits`
  apply, then the element's own content. The [mixins](#mixin-in-xml) of the
  type also apply before all other mixins.
- The scripts of the type are its
  [intrinsic scripts](Frame.md#script-binding-types). They always run, also after
  the frame gets a different handler. An element with
  `intrinsicOrder="postcall"` runs after the frame's handler. All other
  intrinsic scripts run before it.
- A type cannot inherit from templates. `FrameXML.log` gets a warning for
  an unnamed type, a type with `inherits`, and a type whose name is
  already a template.

ClassicAPI defines four types: `EventFrame`, `EventButton`,
`EventEditBox` and `EventScrollFrame`. Each one is a
`CallbackRegistryMixin` that sends a callback event for some of its
scripts. For example, an `EventFrame` sends `OnShow`, `OnHide` and
`OnSizeChanged`:

```lua
local f = CreateFrame("EventFrame", nil, UIParent)
f:RegisterCallback("OnShow", function() print("shown") end, f)
```


## ScrollBox and scroll bars

ClassicAPI has the ScrollBox system of the later clients: scroll boxes,
their views, data providers, `ScrollUtil` and scroll bars. A scroll box
shows its frames only inside its own area.

| Template | Use |
|---|---|
| `WowScrollBoxList` | A list or a grid of frames from a data provider. |
| `WowScrollBox` | A scroll box with one frame that you make, such as a long text. |
| `WowClassicScrollBar` | A vertical scroll bar with the client's own scroll bar art. |
| `WowTrimScrollBar`, `MinimalScrollBar` | The same as `WowClassicScrollBar`. |
| `WowTrimHorizontalScrollBar` | A horizontal scroll bar. It uses the art of `WowClassicScrollBar`, turned on its side. |
| `ScrollingEditBoxTemplate`, `ScrollingFontTemplate` | An edit box or a font string in a scroll box. |

```lua
local box = CreateFrame("Frame", nil, UIParent, "WowScrollBoxList")
box:SetSize(200, 200)
box:SetPoint("CENTER")
local bar = CreateFrame("EventFrame", nil, UIParent, "WowClassicScrollBar")
bar:SetPoint("TOPLEFT", box, "TOPRIGHT")
bar:SetPoint("BOTTOMLEFT", box, "BOTTOMRIGHT")

local view = CreateScrollBoxListLinearView()
view:SetElementExtent(20)
view:SetElementInitializer("Button", function(button, data)
    if not button.text then
        button.text = button:CreateFontString(nil, "OVERLAY", "GameFontNormal")
        button.text:SetAllPoints()
    end
    button.text:SetText(data)
end)
ScrollUtil.InitScrollBoxListWithScrollBar(box, bar, view)
box:SetDataProvider(CreateDataProvider({"one", "two", "three"}))
```

The scroll bar arrows do not play a click sound.


## BackdropTemplate

ClassicAPI has the `BackdropTemplate` template and the
`BackdropTemplateMixin` mixin. A frame that inherits `BackdropTemplate` gets
these methods:

| Method | Use |
|---|---|
| `frame:SetBackdrop(backdropInfo)` | Sets the backdrop and keeps the table in `frame.backdropInfo`. If the frame already uses this table, nothing changes and the colors stay. `nil`, or a table without `bgFile` and `edgeFile`, removes the backdrop. |
| `frame:ApplyBackdrop()` | Sets the backdrop from `frame.backdropInfo`. The colors change to white. |
| `frame:ClearBackdrop()` | Removes the backdrop. |
| `frame:HasBackdropInfo(backdropInfo)` | Returns `true` if the frame uses this table. |
| `frame:GetEdgeSize()` | Returns the edge size of the backdrop. If the table has no `edgeSize`, it returns the default size. |

`GetBackdrop`, `SetBackdropColor`, `GetBackdropColor`,
`SetBackdropBorderColor` and `GetBackdropBorderColor` are the same on all
frames.

When the frame loads, it applies these `<KeyValues>`:

| Key | Type | Value |
|---|---|---|
| `backdropInfo` | `global` | The backdrop table, for example `BACKDROP_DIALOG_32_32`. |
| `backdropColor` | `global` | A color object for the background. |
| `backdropColorAlpha` | `number` | The alpha of the background. |
| `backdropBorderColor` | `global` | A color object for the border. |
| `backdropBorderColorAlpha` | `number` | The alpha of the border. |

```xml
<Frame name="MyPanel" parent="UIParent" inherits="BackdropTemplate">
    <Size x="200" y="100"/>
    <Anchors><Anchor point="CENTER"/></Anchors>
    <KeyValues>
        <KeyValue key="backdropInfo" value="BACKDROP_TUTORIAL_16_16" type="global"/>
        <KeyValue key="backdropBorderColor" value="NORMAL_FONT_COLOR" type="global"/>
    </KeyValues>
</Frame>
```

```lua
local f = CreateFrame("Frame", nil, UIParent, "BackdropTemplate")
f:SetBackdrop(BACKDROP_DIALOG_32_32)
```

The `BACKDROP_*` tables are available. These tables name textures that
are not in the game files, and those parts of the backdrop do not show:
`BACKDROP_ACHIEVEMENTS_0_64`, `BACKDROP_ARENA_32_32` (border),
`BACKDROP_DARK_DIALOG_32_32` (background), `BACKDROP_WATERMARK_DIALOG_0_16`,
`BACKDROP_TOAST_12_12`, `BACKDROP_CALLOUT_GLOW_0_16` and
`BACKDROP_CALLOUT_GLOW_0_20`.

`frame:SetBorderBlendMode` and the `backdropBorderBlendMode` key are not
available.

## Menus and dropdowns

ClassicAPI has the menu system: `Menu`, `MenuUtil`, `MenuTemplates`,
`MenuConstants`, `MenuResponse`, `MenuVariants` and the `DropdownButton`
frame type. Menus and dropdowns use the game's own dropdown art.

These dropdown templates are available:

| Template | Use |
|---|---|
| `WowStyle1DropdownTemplate` | A dropdown that shows the selected options as its text. Its menu has the dialog border. |
| `WowStyle1ThinDropdownTemplate` | The same dropdown. Its menu has less space at the sides, for short options. |
| `WowStyle1ArrowDropdownTemplate` | A dropdown that is only an arrow button. |
| `WowStyle1FilterDropdownTemplate` | A red button with fixed text, "Filter" by default. Its menu has the tooltip border. |

A menu description has these functions to add elements: `CreateButton`,
`CreateTitle`, `CreateCheckbox`, `CreateRadio`, `CreateDivider`,
`CreateSpacer`, `CreateColorSwatch`, `CreateFrame` and `CreateTemplate`.
An element that has elements of its own opens them as a submenu.

```lua
local dropdown = CreateFrame("DropdownButton", nil, UIParent, "WowStyle1DropdownTemplate")
dropdown:SetPoint("CENTER")
dropdown:SetWidth(150)

local selected = 1
dropdown:SetupMenu(function(dropdown, rootDescription)
    rootDescription:CreateTitle("Size")
    local names = { "Small", "Medium", "Large" }
    for i = 1, table.getn(names) do
        rootDescription:CreateRadio(names[i],
            function(index) return selected == index end,
            function(index) selected = index end, i)
    end
end)
```

`MenuUtil.CreateContextMenu(owner, generator)` opens a menu at the cursor.
The menu closes when `owner` is hidden. A context menu has the tooltip
border.

```lua
frame:SetScript("OnMouseUp", function(self, button)
    if button == "RightButton" then
        MenuUtil.CreateContextMenu(self, function(owner, rootDescription)
            rootDescription:CreateButton("Say hello", function() print("Hello") end)
        end)
    end
end)
```

The `ColorSwatchTemplate` template is also available.

`MenuUtil.CreateHighlightRadio`, `WowStyle2DropdownTemplate` and
`WowStyle2IconButtonTemplate` are not available.

## Atlases in XML

A `<Texture>` element takes an `atlas` attribute and a `useAtlasSize`
attribute. They are the same as
`texture:SetAtlas(atlas, useAtlasSize)`:

```xml
<Texture parentKey="Middle" atlas="UI-ClassicScrollBar-Center" useAtlasSize="true"/>
```

The atlas applies after the other content of the element. An atlas that
ClassicAPI does not know keeps the texture that the element set.

A `<Color>` element inside an atlas texture tints the atlas. It is the same
as `texture:SetVertexColor`:

```xml
<Texture parentKey="BottomLeft" atlas="uiframebackground-nineslice-cornerbottomleft" useAtlasSize="true">
    <Color r="0.2" g="0.2" b="0.2"/>
</Texture>
```

A `<Size>` element, an `<Anchor>` or an `<Offset>` can give only `x` or
only `y`. The value that it does not give is 0.

## Global colors in XML

A `<Color>` element takes a `color` attribute: the name of a global color,
such as `NORMAL_FONT_COLOR` or `PANEL_BACKGROUND_COLOR`. An `a` attribute
on the same element replaces the alpha of that color:

```xml
<Texture parentKey="Shade" setAllPoints="true">
    <Color color="BLACK_FONT_COLOR" a="0.5"/>
</Texture>
```

A name that is not a global color keeps the `r`, `g`, `b` and `a` values of
the element.

## Masks in XML

A `<Texture>` element takes a `mask` attribute. It is the same as
[`texture:SetMask(path)`](Frame.md#texturesetmaskpath):

```xml
<Texture parentKey="Portrait" file="Interface\Icons\INV_Misc_QuestionMark"
         mask="Interface\CharacterFrame\TempPortraitAlphaMask"/>
```

A `<Layer>` also takes a `<MaskTexture>` element. It is the same as
[`frame:CreateMaskTexture`](Frame.md#framecreatemasktexturename-drawlayer-templatename-sublevel): the mask
loads like a texture (`file`, `inherits`, `parentKey`, `<Size>`, `<Anchors>`)
and never draws itself. Each `<MaskedTexture>` inside `<MaskedTextures>`
attaches the mask to one texture, the same as
[`texture:AddMaskTexture(mask)`](Frame.md#textureaddmasktexturemask):

- `childKey="Icon"` names the texture at `parent.Icon`, where `parent` is the
  frame that holds the layer. Keys can be joined with dots
  (`childKey="Art.Icon"`), and a `$parent` part steps up to the parent of the
  object before it.
- `target="$parentIcon"` names a texture by its global name. `$parent` at the
  start stands for the name of that frame (ClassicAPI extension).
- When both are present, `target` is used.

```xml
<Frame name="MyFrame">
    <Layers>
        <Layer level="ARTWORK">
            <Texture parentKey="Icon" file="Interface\Icons\INV_Misc_QuestionMark"/>
            <MaskTexture file="Interface\CharacterFrame\TempPortraitAlphaMask">
                <Anchors>
                    <Anchor point="TOPLEFT" relativeTo="$parent" x="4" y="-4"/>
                    <Anchor point="BOTTOMRIGHT" relativeTo="$parent" x="-4" y="4"/>
                </Anchors>
                <MaskedTextures>
                    <MaskedTexture childKey="Icon"/>
                </MaskedTextures>
            </MaskTexture>
        </Layer>
    </Layers>
</Frame>
```

A `<MaskedTexture>` can name a texture from any layer of the same frame. A
template that a `<MaskTexture>` inherits also attaches its own
`<MaskedTextures>`. If an entry names no texture, the load log gets a warning
(`Texture <mask>: Can't find texture to be masked <target>`, or `Can't find
child texture to be masked <childKey>`) and the mask is not attached.

## `function` and `method` on XML script handlers

A script element with `function="Name"` uses the global function `Name` as
that script's handler. It is the same as
`frame:SetScript("OnLoad", MyFrame_OnLoad)`:

```xml
<Scripts>
    <OnLoad function="MyFrame_OnLoad"/>
    <OnEvent function="MyFrame_OnEvent"/>
</Scripts>
```

A script element with `method="Name"` uses the frame's own field
`self.Name` as the handler. The field usually comes from a
[mixin](#mixin-in-xml):

```xml
<Scripts>
    <OnLoad method="OnLoad"/>
</Scripts>
```

Animation groups and animations take `function` and `method` the same way.

The function is looked up when the element loads, so it must be defined by then. A bound `OnLoad` runs at the
usual point, once the frame is built, and with
[positional script arguments](Frame.md#setmodernscriptargsenable--getmodernscriptargs)
on (the default) the function gets `self` and the script's arguments like
any other handler.

## `inherit` on XML script handlers

A script element with `inherit="prepend"` or `inherit="append"` adds its
handler to the handler that the frame got from its templates. Without
`inherit`, the handler of the element replaces the handler of the
template.

- `prepend`: the handler of the template runs first, then the handler of
  the element.
- `append`: the handler of the element runs first, then the handler of the
  template.

Both handlers get the same arguments. The handler of the element can be a
body, a `function` or a `method`.

```xml
<Button inherits="MyButtonTemplate">
    <Scripts>
        <OnEnter inherit="prepend">self.Highlight:Show();</OnEnter>
    </Scripts>
</Button>
```

- If one frame has two elements for the same script, both apply, in the
  order of the document.
- On the definition of an [intrinsic type](#intrinsic-frame-types-in-xml),
  `inherit` has no effect.

When `frameScriptFunctionInheritanceWarningMode` is `1`, `FrameXML.log`
gets a warning for two errors in a script that uses `inherit`. The cvar is
`0` by default.

- `Frame <name>: Using inheritance but will result in duplicate calls to <handler>`:
  the handler of the element is the same function as the handler of the
  template, so the function runs two times.
- `Frame <name>: Already has a handler named <handler>`: the handler is
  already a handler of the intrinsic type of the frame.

`<handler>` is the `function` or `method` name of the element, or
`External` for a body.

## `style` on button font elements

A button's font element can name its font with `style`:

```xml
<Button name="MyButton" text="Click">
    <NormalFont style="GameFontNormal"/>
    <HighlightFont style="GameFontHighlight"/>
    <DisabledFont style="GameFontDisable"/>
</Button>
```

A `NormalFont`, `HighlightFont` or `DisabledFont` with `style` and no
`inherits` gets the named font object,
through the same setters as `SetTextFontObject`, `SetHighlightFontObject`
and `SetDisabledFontObject`. An element with `inherits` loads as before.
CheckButtons get the same.

## `alpha`, `scale` and `registerForDrag` in XML

A `<Texture>` or `<FontString>` element takes an `alpha` attribute. It is
the same as `region:SetAlpha(alpha)`. The value goes from 0 to 1. Values
outside this range are clamped. The alpha applies after the `<Color>` of
the element:

```xml
<Texture parentKey="Glow" file="Interface\Buttons\UI-ActionButton-Border" alphaMode="ADD" alpha="0.5"/>
```

A frame element takes a `scale` attribute. It is the same as
`frame:SetScale(scale)`. A negative scale changes nothing. On a `<Model>`
and the model types that come from it, `scale` stays the scale of the model:

```xml
<Frame name="MySmallFrame" scale="0.8"/>
```

A frame element takes a `registerForDrag` attribute. It is the same as
`frame:RegisterForDrag(...)` with the button names in the attribute. Spaces
or commas separate the names:

```xml
<Frame name="MyMovableFrame" movable="true" enableMouse="true" registerForDrag="LeftButton"/>
```
