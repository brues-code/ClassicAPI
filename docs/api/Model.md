# Model

These methods are on `PlayerModel` frames unless the heading says
otherwise. `DressUpModel` and `TabardModel` frames are `PlayerModel`
frames too, so they have the same methods. A `PlayerModel` sets its own
light and camera, so a model shows correctly without `SetLight` or
`SetCamera`.

## `model:SetDisplayInfo(displayID)`

Shows a creature on the model by its display ID (a `CreatureDisplayInfo`
ID). The model gets the creature's skin textures.

A character-based display (an NPC on the shared `Character\<Race>\<Sex>`
model) is dressed the same way a spawned NPC is: baked body texture, hair,
face, facial hair, and equipment, with the attached helm and shoulder
models. The dressing starts when the model file finishes loading, a short
time after the call. Weapons do not show: the server sends NPC weapons only
for spawned units, and no client table holds them.

A display ID of 0, or an ID that is not in `CreatureDisplayInfo`, does not
change the model. The model stays on the display until the next
`SetDisplayInfo`, `SetCreature`, or `SetUnit` call. This is also true when
you hide the frame and show it again.

```lua
local m = CreateFrame("PlayerModel", "PreviewModel", UIParent)
m:SetWidth(200)
m:SetHeight(260)
m:SetPoint("CENTER", 0, 0)
m:SetDisplayInfo(330)   -- a human NPC
```

## `model:SetCreature(creatureID [, displayID])`

Shows a creature on the model by its creature ID (the creature's database
ID, not a display ID). The model is the same as `SetDisplayInfo` with the
creature's display ID. If you give `displayID`, the model shows that
display in place of the creature's own display.

The creature must be in the client creature cache. The client adds a
creature to the cache when you see it, target it, or put the mouse on it.
The client also loads the cache from `creaturecache.wdb` at login. If the
creature is not in the cache, the call does not change the model. To show
such a creature, request its data. When the data arrives, call
`SetCreature`:

```lua
local creatureID = 448
C_CreatureInfo.RequestLoadCreatureByID(creatureID)

local f = CreateFrame("Frame")
f:RegisterEvent("CREATURE_DATA_LOAD_RESULT")
f:SetScript("OnEvent", function()
    if arg1 == creatureID and arg2 then   -- (creatureID, success)
        PreviewModel:SetCreature(creatureID)
    end
end)
```

## `model:SetItem(itemID [, appearanceModID, itemVisualID])`

Shows the model of one item: a weapon, a shield, a helm, a shoulder, a
quiver, or ammo. The item has its skin texture and its glow, if it has one.
`appearanceModID` has no effect.

`itemVisualID` is an `ItemVisuals` ID, for example the glow of a weapon
enchant. The model shows it only when the item has no glow of its own.

A helm model is made for one race and sex. The model shows the helm for the
race and sex of your character.

An item that has no model of its own, for example a chest item, shows
nothing. If the item is not in the client item cache, the model shows
nothing at first. The client requests the item, and the model shows it when
the data arrives.

The model shows the item until the next `SetItem`, `SetDisplayInfo`,
`SetCreature`, or `SetUnit` call. This is also true when you hide the frame
and show it again.

```lua
PreviewModel:SetItem(19019)   -- Thunderfury
```

## `model:SetPortraitZoom(zoom)`

Moves the camera between the full-body view and the model's portrait view.
`0` is the full-body view (the default). `1` is the portrait view: the head
and shoulders, as in a unit-frame portrait. A value between 0 and 1 gives a
view between the two.

A model that has no portrait camera keeps the full-body view.

```lua
-- a 3D portrait for a unit frame
local p = CreateFrame("PlayerModel", nil, PlayerFrame)
p:SetWidth(64)
p:SetHeight(64)
p:SetPoint("TOPLEFT", PlayerFrame, "TOPLEFT", 0, 0)
p:SetUnit("player")
p:SetPortraitZoom(1)
```

## `model:SetPortraitClip(enabled)`

Enable circular depth clipping on a square 3D portrait after binding its unit.
Returns true when registered. Pass false to release the registration. Disabling
returns false. Reapply after changing the unit. Destroying the frame releases
the registration automatically.

This ClassicAPI extension requires Direct3D 9. The viewport
must be 8 to 256 pixels on each side, with at most two pixels difference
between width and height. Only geometry that respects depth testing is clipped.

```lua
if model.SetPortraitClip and model:SetPortraitClip(true) then
    -- Inspect model:GetPortraitClipStatus() after the next draw.
end
```

## `model:GetPortraitClipStatus()`

Returns no value for an unregistered frame. Otherwise returns the most recent
draw result. A successful depth clear does not guarantee every effect was clipped.

| Result | Meaning |
| --- | --- |
| 0 | Waiting for the first draw |
| 1 | Depth clear accepted |
| -1 | Device unavailable |
| -2 | Viewport query failed |
| -3 | Unsupported viewport size |
| -4 | Depth clear failed |

## `model:SetCamDistanceScale(scale)`

Changes the distance of the camera from the model. `1` is the default
distance. `2` moves the camera two times farther away. `0.5` moves it half
the distance. The method uses 0.1 for a value less than 0.1. A value of 0 or
less is an error.

This works together with `SetPortraitZoom`: the scale applies to the view
that `SetPortraitZoom` selects.

## `model:RefreshCamera()`

Configures the camera again for the current model. The model configures
its camera when it finishes loading. Usually, you do not need this method.

## `model:SetRotation(rotation [, animate])`

Turns the model to a facing, in radians. By default the model turns with a
short step animation. If `animate` is `false`, the model turns at once,
with no animation.

```lua
PreviewModel:SetRotation(math.pi / 2, false)
```

## `model:SetUnit(unit)`

Shows a unit on the model. Returns `true` when the unit exists, and `false`
when it does not. An unknown unit token is an error.

```lua
if not PreviewModel:SetUnit("target") then
    PreviewModel:SetUnit("player")
end
```

## `model:CanSetUnit(unit)`

Returns `true` when the unit exists, so `SetUnit` can show it. The call
does not change the model. An unknown unit token is an error, the same as
in `SetUnit`.

## `model:GetDisplayInfo()`

Returns the display ID (a `CreatureDisplayInfo` ID) that the model shows:

- After `SetDisplayInfo` or `SetCreature`, the display that the model got.
- After `SetUnit`, the display that the unit has now. For a shapeshifted
  druid, this is the display of the form.

Returns 0 when the model shows nothing or an item, or when its unit no
longer exists.

## `model:SetAnimation(animation [, variation])`

Sets the animation that the model plays. `animation` is an `AnimationData`
ID, for example 0 Stand, 4 Walk, 5 Run, 60 EmoteTalk, 67 EmoteWave, 69
EmoteDance. `variation` selects one of the model's versions of the
animation. The default is 0. The value -1 selects a version at random.

The model plays the animation again each time it ends. The model goes back
to Stand when the frame loads a new model: after `SetUnit`, `RefreshUnit`,
`SetDisplayInfo`, `SetCreature`, `SetItem`, or `DressUpModel:Dress()`, and
when the
frame shows again after it was hidden (see `SetKeepModelOnHide`). To go
back to Stand at any time, call `SetAnimation(0)`.

If the model does not have the animation, it plays the fallback animation
that `AnimationData` gives, or Stand. Use `HasAnimation` to find out first.
While the animation is not Stand, `SetRotation` turns the model without the
step animation.

Call `SetAnimation` after `SetUnit`, `SetDisplayInfo`, or `SetCreature`. The
animation starts when the model finishes loading.

```lua
PreviewModel:SetUnit("player")
PreviewModel:SetAnimation(69)   -- dance
```

## `model:FreezeAnimation(animation, variation, frame)`

Holds the model still in one pose of an animation. `animation` and
`variation` are the same as in `SetAnimation`. `frame` is the time into the
animation, in milliseconds. A time past the end of the animation wraps to
the start.

The model holds the pose until the frame loads a new model, the same as
with `SetAnimation`. To make the model move again, call `SetAnimation`.

```lua
PreviewModel:FreezeAnimation(69, 0, 500)   -- dance pose, 0.5 seconds in
```

## `model:HasAnimation(animation)`

Returns `true` when the model has the animation (an `AnimationData` ID).
Returns `false` until the model finishes loading. A model file that the
client already loaded in this session is ready at once.

```lua
local anim = PreviewModel:HasAnimation(69) and 69 or 0
PreviewModel:SetAnimation(anim)
```

## `model:SetDoBlend([doBlend])`

Sets how the model starts the animation that `SetAnimation` set. If
`doBlend` is `true`, the model blends from the animation that plays now into
that animation. If `doBlend` is `false` or not given, the animation starts
at once. The default is `false`.

## `model:GetDoBlend()`

Returns the value that `SetDoBlend` set.

## `model:SetKeepModelOnHide(keepModelOnHide)`

Sets whether the frame keeps its model while the frame is hidden. The
default is `false`: the frame removes the model when it hides, and loads
the model again from its unit, display, or item when it shows.

If `keepModelOnHide` is `true`, the model comes back as it was when the
frame shows again, with its animation and the items that `TryOn` put on
it. If you call `SetUnit`, `RefreshUnit`, `SetDisplayInfo`, `SetCreature`,
`SetItem`, or `DressUpModel:Dress()` while the frame is hidden, the frame loads the
new model when it shows, the same as with `false`.

```lua
DressUpModel:SetKeepModelOnHide(true)
```

## `model:GetKeepModelOnHide()`

Returns the value that `SetKeepModelOnHide` set.

## `model:ApplySpellVisualKit(spellVisualKitID [, oneShot])`

Shows the effects of a spell visual kit (a `SpellVisualKit` ID) on the
model, for example the glow on the hands while a spell is cast. Each effect
attaches to its point on the model: head, chest, base, hands, breath, or
weapons. An effect whose point the model does not have does not show.

If `oneShot` is `true`, each effect plays one time and then fades out. If
`oneShot` is `false` or not given, the effects play again and again until
the model changes. The model changes after `SetUnit`, `SetDisplayInfo`,
`SetCreature`, `SetItem`, and when the frame shows again after it was
hidden.

A kit can also change the color or the transparency of the model. This
change stays until the model changes. The kit does not play its animation
or its sound. A kit ID that is not in `SpellVisualKit` does nothing.

```lua
PreviewModel:SetUnit("player")
PreviewModel:ApplySpellVisualKit(99)          -- holy glow on both hands
PreviewModel:ApplySpellVisualKit(154, true)   -- Holy Light flash, one time
```

## `DressUpModel:UndressSlot(slot)`

Removes the item in one inventory slot from a `DressUpModel`. `slot` is an
inventory slot number: 1 head, 3 shoulder, 4 shirt, 5 chest, 6 waist,
7 legs, 8 feet, 9 wrist, 10 hands, 15 back, 16 main hand, 17 off hand,
19 tabard. Other slot numbers do nothing.

```lua
DressUpModel:UndressSlot(1)   -- remove the helm
```

## `DressUpModel:TryOn(item [, handSlotName, spellEnchantID])`

Puts an item on a `DressUpModel`. `item` is one of these:

- An item ID.
- An item link, or an `item:` string.
- A trade-skill recipe link (`enchant:`). The model tries on the item that
  the recipe makes.
- The name of an item that you carry, equipped or in your bags.

If the item is a pattern, plan, or other recipe item, the model tries on
the item that the recipe makes. Thus Control-click on a pattern opens the
dressing room with the item that the pattern makes.

If `item` is none of these, the game shows the error "That item can't be
equipped".

`handSlotName` sets the hand that holds a weapon, a shield, or an off-hand
item. Give `"MAINHANDSLOT"` or `"SECONDARYHANDSLOT"`. Upper and lower case
are the same. If the item in the other hand cannot be held with the new
item, the model removes it. Armor ignores `handSlotName`.

If `handSlotName` is `nil` or another name, the model chooses the hand. A
one-hand weapon goes into the off hand only when the main hand holds a
one-hand weapon and the unit can dual wield.

`spellEnchantID` is an enchant ID from `SpellItemEnchantment.dbc`, for
example 1900 (Crusader). The weapon shows the glow of that enchant. If
`spellEnchantID` is `nil`, the weapon shows the glow of the enchant in the
item link. An item that has its own glow keeps its own glow.

If the item is not in the item cache, the model wears it when the data
arrives. But then the model chooses the hand, and the weapon shows no
enchant glow.

`TryOn` returns an `Enum.ItemTryOnReason` value:

- `Success` (0): the model wears the item.
- `NotEquippable` (2): the model cannot wear the item. Necklaces, rings,
  trinkets, and items that are not equipment give this result. Armor gives
  this result when the model shows a shapeshifted unit or a creature.
- `DataPending` (3): the item is not in the item cache. The game requests
  the item. When the data arrives, the model wears the item.

`WrongRace` (1) is in the enum, but `TryOn` does not return it.

```lua
local result = DressUpModel:TryOn("|cff1eff00|Hitem:2077:0:0:0|h[Magician Staff]|h|r")
if result == Enum.ItemTryOnReason.DataPending then
    print("The item loads now.")
end
```

## `DressUpModel:IsGeoReady()`

Returns `true` when the model file and all item models on it have
loaded. Otherwise it returns `false`. A model that the frame does not show
also gives `false`.

## `DressUpModel:SetSheathed([sheathed, hideWeapons])`

Moves the main-hand and off-hand weapons of the model. If `sheathed` is
`true`, the weapons go to their sheath positions. If `sheathed` is `false`
or `nil`, the weapons go into the hands. If `hideWeapons` is `true`, the
model shows no main-hand or off-hand weapon.

The setting stays on the frame. It applies to weapons that `TryOn` adds
later. It also applies when the model is built again: when you call
`SetUnit` or `Dress`, or when the frame shows again. `SetSheathed` does not
move a ranged weapon. The weapons keep their enchant glow.

Before the first `SetSheathed` call, the model holds its weapons the same
way as its unit. Weapons that `TryOn` adds then go into the hands.

```lua
DressUpModel:SetSheathed(true)          -- weapons on the back and hips
DressUpModel:SetSheathed(false, true)   -- no weapons
DressUpModel:SetSheathed()              -- weapons in the hands
```

## `DressUpModel:GetSheathed()`

Returns the `sheathed` value of the last `SetSheathed` call on the frame.
Before the first call, it returns `false`.

## `DressUpModel:SetAutoDress([enabled])`

Sets whether the model wears the equipment of its unit. If `enabled` is
`true`, `SetUnit` shows the unit with its equipment. If `enabled` is
`false` or `nil`, `SetUnit` shows the unit with no equipment. The default
is `true`.

The setting applies the next time that the model is built: when you call
`SetUnit`, or when the frame shows again. `Dress()` always dresses the model
in the equipment of its unit.

```lua
DressUpModel:SetAutoDress(false)
DressUpModel:SetUnit("player")   -- no equipment
DressUpModel:TryOn(2077)         -- only the staff
```

## `DressUpModel:GetAutoDress()`

Returns the value of the last `SetAutoDress` call on the frame. Before the
first call, it returns `true`.

## `DressUpModel:GetItemTransmogInfo(slot)` / `DressUpModel:GetItemTransmogInfoList()`

These return what a `DressUpModel` wears, as `ItemTransmogInfoMixin` tables.
The tables have the same fields as the tables of the ModelScene actor (see
[`actor:GetItemTransmogInfo`](ModelScene.md#actorgetitemtransmoginfoslot--actorgetitemtransmoginfolist)):
`appearanceID` is the item ID, and `illusionID` is the enchant glow on a
weapon.

`GetItemTransmogInfo` returns the table for one inventory slot, from `1`
(head) to `19` (tabard). It returns nothing for a frame that shows no model,
or for a slot number outside this range. `GetItemTransmogInfoList` returns a
list of 19 tables, one for each inventory slot, in slot order.

A frame that shows a player (`SetUnit`, `Dress`) starts with the items that
the player wears. A helm or a cloak that the player hides is `0`. The neck,
the rings, the trinkets, and the ranged slot are always `0`. An NPC starts
with all slots at `0`. `TryOn`, `UndressSlot`, and `Undress` change the
values.

## `DressUpModel:SetItemTransmogInfo(info [, slot, ignoreChildItems])`

Puts the item `info.appearanceID` on the frame, as `TryOn` does. A weapon
shows the glow of the enchant `info.illusionID`. It returns the same
`Enum.ItemTryOnReason` values as `TryOn`. These are the differences:

- It shows no error message. The caller shows `ERR_NOT_EQUIPPABLE` when the
  result is not `Success`.
- A `slot` of `16` or `17` selects the hand that holds a weapon. With all
  other values, the item goes into its own slot.
- An `appearanceID` of `0` changes nothing and returns `NotEquippable`.
  `UndressSlot` empties a slot.
- `ignoreChildItems` has no effect.

```lua
-- Copy the outfit of the dressing room to a second frame.
for slot, info in ipairs(DressUpModel:GetItemTransmogInfoList()) do
  if info.appearanceID == Constants.Transmog.NoTransmogID then
    OtherModel:UndressSlot(slot)
  else
    OtherModel:SetItemTransmogInfo(info, slot)
  end
end
```

## `DressUpModel:IsSlotAllowed(slot)` / `DressUpModel:IsSlotVisible(slot)`

`IsSlotAllowed` returns `true` when the frame can wear an item in the
inventory slot:

- The hands (`16` and `17`) are allowed on all models.
- The armor slots are allowed when `TryOn` can put armor on the frame. A
  shapeshifted player, or a creature without a character model, has no armor
  slots.
- The neck, the rings, the trinkets, and the ranged slot are not allowed. A
  ranged weapon that `TryOn` puts on goes into a hand.

It returns `false` for a frame that shows no model. `IsSlotVisible` returns
the same value, because an item in an allowed slot always shows.

## `OnDressModel` (script)

A `DressUpModel` runs this script each time that it puts an item in a slot
or takes an item out of a slot. The handler gets only `self`. Set it with
`SetScript`, `HookScript`, or in XML.

One call can run the script many times, one time for each slot change:

- `TryOn` or `SetItemTransmogInfo` with armor: two times. The model clears
  the slot, then sets it.
- `TryOn` or `SetItemTransmogInfo` with a weapon: one time to hold the
  weapon, and one time for each item that it takes out of a hand.
- `UndressSlot`: one time for a hand or an armor slot.
- `Undress`: one time for each of the 12 armor slots of a character model,
  and one time for each hand that holds an item.
- `SetSheathed`, when `sheathed` or `hideWeapons` changes: two times for the
  hands, then one time for each weapon.
- `SetUnit`, `Dress`, or when the frame shows again, with auto-dress on: two
  times for each armor slot that the unit shows, and one time for each
  weapon.

If the client does not have the data of an item yet, the script runs when
the data loads. The script runs after the call makes all its changes. To
update one time for each call, wait for the next frame:

```lua
DressUpModel:HookScript("OnDressModel", function(self)
  if self.dressPending then return end
  self.dressPending = true
  C_Timer.After(0, function()
    self.dressPending = nil
    UpdateSlots()
  end)
end)
```

## `Model:SetGlow(value)`

This method exists on every `Model` frame, for code from later clients. It
has no effect in the game.

## `OnModelLoaded` (script)

A `Model` frame runs this script when its model has loaded. `PlayerModel`,
`DressUpModel`, and `TabardModel` frames are `Model` frames too. The handler
gets only `self`. Set it with `SetScript`, `HookScript`, or in XML.

The frame sets its camera before the script runs, so a handler can change
the camera. The script runs one time for each model that the frame gets:

- If the model is already loaded, the script runs at the end of the call
  that gives the model: `SetModel`, `SetUnit`, `SetDisplayInfo`,
  `SetCreature`, `SetItem`, `Dress`, or when the frame shows again.
- If the model is not loaded yet, the script runs at the start of the first
  UI frame after it loads.

The script runs only if the frame has a handler when its model loads. On a
`DressUpModel`, `OnModelLoaded` runs before the `OnDressModel` scripts of
the same call.

```lua
model:SetScript("OnModelLoaded", function(self)
  self:SetCamera(1)
end)
```

## `OnAnimStarted` (script)

A `Model` frame runs this script each time that an animation starts on its
model. The handler gets only `self`. Set it with `SetScript`, `HookScript`,
or in XML.

An animation starts when a method plays one (for example `SetSequence`,
`SetAnimation`, or `SetUnit`), and when the model plays an animation again
after it ends. A `PlayerModel` plays its stand animation again each time that
it ends, so the script runs again at that time. A model that is not loaded yet
starts its animation when it loads. A play of an animation that the model
does not have starts nothing.

The script runs after the call that started the animation, and not later
than the start of the next UI frame. It runs only if the frame has a handler
when the animation starts.

```lua
model:SetScript("OnAnimStarted", function(self)
  self.FadeOut:Play()
end)
```
