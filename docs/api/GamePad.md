# GamePad

Gamepad support reads the gamepads that are connected to the computer.
Addons read their buttons, axes, and sticks through `C_GamePad`. Gamepad
support is off by default. The `GamePadEnable` cvar turns it on and off.
`C_GamePad` is available on the login screens and in the world.

## Devices

Each gamepad that connects gets a device ID from 1 to 4. Device 5 is the
combined device. It holds the input of all connected gamepads together:

- A button is down when it is down on one or more gamepads.
- Each axis and each stick direction has the value with the largest size
  of all gamepads.
- The battery level is the lowest level of all gamepads.

The active device is the device that the game reads. The
`GamePadSingleActiveID` cvar sets it. The default value `0` selects the
combined device. Functions that take an optional `deviceID` use the active
device when the argument is `nil` or `0`.

A device has 32 buttons, 10 axes, and 8 sticks. Indices start at 0 in the
index functions and in configs. In the tables of
`C_GamePad.GetDeviceMappedState`, they start at 1.

| Index | Button key | Config name | Index | Button key | Config name |
|-------|-----------|-------------|-------|-----------|-------------|
| 0 | `PADDUP` | `Up` | 16 | `PADLSTICKUP` | `LStickUp` |
| 1 | `PADDRIGHT` | `Right` | 17 | `PADLSTICKRIGHT` | `LStickRight` |
| 2 | `PADDDOWN` | `Down` | 18 | `PADLSTICKDOWN` | `LStickDown` |
| 3 | `PADDLEFT` | `Left` | 19 | `PADLSTICKLEFT` | `LStickLeft` |
| 4 | `PAD1` | `Face1` | 20 | `PADRSTICKUP` | `RStickUp` |
| 5 | `PAD2` | `Face2` | 21 | `PADRSTICKRIGHT` | `RStickRight` |
| 6 | `PAD3` | `Face3` | 22 | `PADRSTICKDOWN` | `RStickDown` |
| 7 | `PAD4` | `Face4` | 23 | `PADRSTICKLEFT` | `RStickLeft` |
| 8 | `PAD5` | `Face5` | 24 | `PADPADDLE1` | `Paddle1` |
| 9 | `PAD6` | `Face6` | 25 | `PADPADDLE2` | `Paddle2` |
| 10 | `PADLSTICK` | `LStickIn` | 26 | `PADPADDLE3` | `Paddle3` |
| 11 | `PADRSTICK` | `RStickIn` | 27 | `PADPADDLE4` | `Paddle4` |
| 12 | `PADLSHOULDER` | `LShoulder` | 28 | `PADFORWARD` | `Forward` |
| 13 | `PADRSHOULDER` | `RShoulder` | 29 | `PADBACK` | `Back` |
| 14 | `PADLTRIGGER` | `LTrigger` | 30 | `PADSYSTEM` | `System` |
| 15 | `PADRTRIGGER` | `RTrigger` | 31 | `PADSOCIAL` | `Social` |

The axes are `LStickX`, `LStickY`, `RStickX`, `RStickY`, `GStickX`,
`GStickY`, `PStickX`, `PStickY`, `LTrigger`, and `RTrigger`, index 0 to 9.
`G` is the gyro (the tilt of the gamepad) and `P` is the touchpad. Stick
axes go from -1 to 1. Trigger axes go from 0 to 1.

The sticks are `Left`, `Right`, `Gyro`, `Pad`, `Movement`, `Camera`,
`Look`, and `Cursor`, index 0 to 7. `Movement` uses the left stick axes.
`Camera` and `Cursor` use the right stick axes. `Look` uses the gyro axes.
Each stick has its own deadzone.

The triggers are also the buttons `PADLTRIGGER` and `PADRTRIGGER`. Each is
down when its trigger axis is 0.5 or more. When
`GamePadStickAxisButtons` is `1`, the stick directions are also buttons,
`PADLSTICKUP` to `PADRSTICKLEFT`.

While the game window is not the foreground window, the game reads all
buttons as up and all axes at their rest position.

## Configs

A config maps the raw buttons and raw axes of a gamepad model to the
buttons and axes above. It also sets the deadzones and the stick axes. A
`configID` table identifies a config:

| `configID` | The config applies to |
|------------|----------------------|
| `{}` | All devices. |
| `{vendorID = v}` | All devices of the vendor `v`. |
| `{vendorID = v, productID = p}` | One gamepad model. |

The game merges configs from three sources, in this order:

1. The default configs of the game. The file
   `WTF\GamePadConfig_Default.json` shows them, with a description of the
   file format. The game writes this file again, so changes to it are lost.
2. Your own files `WTF\GamePadConfig_<name>.json`, in alphabetical order.
   They use the format of the default file.
3. The configs that addons set with `C_GamePad.SetConfig` and
   `C_GamePad.ApplyConfigs`. The game saves them in
   `WTF\GamePadConfig_Addons.json` when you log out and when you exit.

In each source, the config for all devices comes first, then the config of
the vendor, then the config of the model. A config changes only the fields
that it sets. Use `GamePadListDevices` to see the vendorID and productID of
your gamepads.

The file `WTF\gamecontrollerdb.txt` holds SDL mapping strings for gamepad
models that the game does not know. The game makes this file when it is not
there. It reads the file when gamepad support starts.

## GamePad cvars and commands

| Cvar | Default | Value |
|------|---------|-------|
| `GamePadEnable` | `0` | `1` turns gamepad support on. |
| `GamePadSingleActiveID` | `0` | The active device: `0` is the combined device, `1` to `5` a device ID. Other values are refused. |
| `GamePadStickAxisButtons` | `0` | `1` makes the stick directions into buttons. A saved `1` takes effect at the first logout, or when the value changes. |
| `GamePadVibrationStrength` | `1` | Multiplies the strength of `C_GamePad.SetVibration`. |
| `GamePadFactionColor` | `1` | `1` sets the gamepad light to the color of your faction. |
| `GamePadTouchCursorEnable` | `1` | `1` lets the touchpad move the cursor and click. |
| `GamePadTouchCursorMoveThreshold` | `0.042` | How far a finger moves on the touchpad before the touch is not a tap. |
| `GamePadTouchCursorAccel` | `1` | The acceleration of the touchpad cursor, 0 to 10. |
| `GamePadTouchCursorSpeed` | `1` | The speed of the touchpad cursor, 0 to 10. |
| `GamePadTouchTapMaxMs` | `200` | The longest touch, in milliseconds, that is a tap. |
| `GamePadTouchTapButtons` | `0` | `1` makes a tap on the touchpad press a touchpad button. |
| `GamePadTouchTapOnlyClick` | `1` | `1`: only a tap clicks the mouse. `0`: a touchpad click also clicks the mouse. |
| `GamePadTouchTapRightClick` | `0` | `1` makes a tap a right click. |

The console command `GamePadListDevices` shows the connected gamepads with
their vendorID and productID.

The touchpad also gives two buttons. A click on the left half of the
touchpad is a press of the `PADBACK` button by default. A click on the
right half is a press of `PAD6`.

## Gamepad interface cvars

A gamepad interface addon, for example `Blizzard_Gamepad`, reads these
cvars. The game saves them, but nothing in ClassicAPI acts on them. When
`Blizzard_Gamepad` is installed, the Gamepad page of the ClassicAPI options
shows all of them except the compass filters.

| Cvar | Default | Value |
|------|---------|-------|
| `GamepadCompassCustomFilterBoss` | `0` | `1` adds boss icons to the custom filter of the compass. |
| `GamepadCompassCustomFilterCritter` | `0` | `1` adds critter icons to the custom filter of the compass. |
| `GamepadCompassCustomFilterEnemy` | `0` | `1` adds enemy icons to the custom filter of the compass. |
| `GamepadCompassCustomFilterFriendly` | `0` | `1` adds friendly icons to the custom filter of the compass. |
| `GamepadCompassCustomFilterParty` | `0` | `1` adds party icons to the custom filter of the compass. |
| `GamepadEnableReticleSwingTimer` | `1` | `1` shows a swing timer on the gamepad reticle while you attack. |
| `GamepadHudModifierUsesToggle` | `0` | `1`: a tap turns the HUD modifier on or off. `0`: the modifier is on while you hold it. |
| `GamepadRaidTargetingHoverMode` | `0` | `1`: raid targeting spells target the indicated player, and your current target does not change. |
| `GamepadShowPersistentInputLegend` | `1` | `1` always shows the list of gamepad actions on the screen. |
| `GamepadSwapFriendlyTargetActions` | `0` | `1` swaps the d-pad actions and the face button actions while you hold the friendly target modifier. |
| `GamepadSwapHostileTargetActions` | `0` | `1` swaps the d-pad actions and the face button actions while you hold the hostile target modifier. |
| `GamepadSwapTargetModifiers` | `0` | `1` swaps the friendly target modifier and the hostile target modifier. |
| `GamepadTabFriendlyTargetAction` | `1` | `1`: when you release the friendly target action, it targets the next friendly unit. |
| `GamepadTabHostileTargetAction` | `1` | `1`: when you release the hostile target action, it targets the next hostile unit. |
| `GamepadTargetingModifierVisualDelay` | `0.35` | The time in seconds that you can hold the targeting modifier before the interface changes. A release in this time targets the next unit. |
| `GamepadUsePartyTargeting` | `1` | `1`: the d-pad targets party members. `0`: the d-pad uses directional targeting. |
| `SmartNavigationScrollSpeed` | `5000` | The speed at which the right stick scrolls an area. |

## GamePad events

| Event | Arguments | Fires when |
|-------|-----------|------------|
| `GAME_PAD_CONNECTED` | none | A gamepad connects. |
| `GAME_PAD_DISCONNECTED` | none | A gamepad disconnects. |
| `GAME_PAD_CONFIGS_CHANGED` | none | Gamepad support starts, you log out, or `GamePadStickAxisButtons` changes. The game reads all config sources again at these times. |
| `GAME_PAD_POWER_CHANGED` | `powerLevel` | The battery level of the active device changes. |
| `GAME_PAD_ALLOW_HOVER_EVENTS_WITH_FREE_LOOK_CHANGED` | `enabled` | `C_GamePad.SetAllowHoverEventsWithFreeLook` changes the value. |

`UPDATE_BINDINGS` also fires when the active device connects or
disconnects. In the world, a chat line shows each gamepad that connects or
disconnects.

`Enum.GamePadPowerLevel` has the battery levels:

| Name | Value |
|------|-------|
| `Critical` | 0 |
| `Low` | 1 |
| `Medium` | 2 |
| `High` | 3 |
| `Wired` | 4 |
| `Unknown` | 5 |

## Gamepad buttons and bindings

The game sends each button of the active device to frames first, then to
the key bindings. A gamepad button does not repeat while it is held.

A frame gets the buttons when it enabled them with
`frame:EnableGamePadButton()`, or when `SetScript` or `HookScript` set its
`OnGamePadButtonDown` or `OnGamePadButtonUp` script. A script in XML does
not enable the buttons. The game sends a button press to the visible
frames that enabled buttons and have one of the two scripts, topmost first.
Each runs `OnGamePadButtonDown(self, button)`. `button` is the button key,
for example `"PAD1"`, without modifiers.

The first frame without `propagateKeyboardInput` takes the button. Only
this frame gets `OnGamePadButtonUp(self, button)` when the button goes up.
A frame that has only `OnGamePadButtonUp` also takes the press. The return
value of the scripts has no effect.

When no frame takes the press, the button runs its key binding. The
binding key is the chord of the held modifiers and the button, for example
`"SHIFT-PAD1"`, as `SetBinding` stores it. When the binding runs, the release
runs the same chord, also when the modifier went up first. Bindings use
gamepad keys like keyboard keys: movement, `SPELL`, `ITEM`, `MACRO`, and
`CLICK` bindings, and override bindings.

`SetBinding` and the key binding window accept the button keys, with or
without modifiers. The key binding window takes a gamepad button while it
waits for a key.

## Emulated modifiers

Three cvars make gamepad buttons into modifier keys:

| Cvar | Default | The button that is |
|------|---------|--------------------|
| `GamePadEmulateShift` | `PADLTRIGGER` | Shift |
| `GamePadEmulateCtrl` | `PADLSHOULDER` | Ctrl |
| `GamePadEmulateAlt` | `none` | Alt |

A button that is a modifier is a key press of the right Shift, Ctrl, or
Alt key. `IsShiftKeyDown` and `IsRightShiftKeyDown` return `1`, and
`MODIFIER_STATE_CHANGED` fires with `"RSHIFT"`. Such a button goes to
frames and bindings as its button key only when you tap it. A tap is a
release within `GamePadEmulateTapWindowMs` (350 milliseconds), with no
other button press in that time. A tap presses and releases the button key. A value that is not a button key or `none` is refused, and the
console shows the valid names.

## Gamepad binding text

`GetBindingText` shows a gamepad key as its button glyph. The glyph
matches the label style of the active gamepad: Xbox letters, PlayStation
shapes, or Nintendo letters. A modifier shows as the glyph of the button
that is that modifier, for example `SHIFT-PAD1` as LT + A. The parts are
joined with `+`, or with nothing in the abbreviated text.

`IsBindingForGamePad(key)` returns `true` when `key` is a gamepad key: it
has `PAD` at its start or after a `-`. `"NUMPAD1"` is not a gamepad key.

## Gamepad sticks

A frame gets the sticks when it enabled them with
`frame:EnableGamePadStick()`, or when `SetScript` or `HookScript` set its
`OnGamePadStick` script. In each frame of the game, each stick that is off
center sends `OnGamePadStick(self, stick, x, y, len)`. `stick` is the stick
name, for example `"Movement"`. The game also sends one more event with all
values at 0 after the stick returns to the center.

Only the topmost visible frame that enabled sticks and has the script gets
the event. The stick then also moves the character or the camera when the
script returns `true`, or when the frame has `propagateKeyboardInput`.
Otherwise the frame takes the stick for this frame of the game. The
`Cursor` stick is sent only in gamepad cursor mode. In cursor mode, a
stick that uses an axis of the `Cursor` stick is not sent.

## Gamepad movement and camera

The `Movement` stick moves the character and the `Camera` stick turns the
camera. A stick that a frame took with `OnGamePadStick` does neither in
that frame of the game.

The `Movement` stick presses the movement commands that the movement keys
use, so the stick and the keys work together like two keys bound to one
command. When `GamePadAnalogMovement` is `0`, the stick moves the character
in 8 directions relative to the camera, and the character faces the
camera. When it is `1`, the character faces the direction of the stick and
runs forward. In combat, a stick near the camera direction strafes or
back-pedals instead (`GamePadFaceMovementMaxAngleCombat`). A stick moved
less than `GamePadRunThreshold` walks.

The `Camera` stick turns the camera like mouse-look. At the defaults, it
turns 225 degrees a second sideways and 90 degrees a second up or down.
The `Look` stick moves the camera by up to `GamePadCameraLookMaxYaw` and
`GamePadCameraLookMaxPitch` degrees, and the camera returns when the stick
is released.

Gamepad freelook comes on when you use a stick or hold a gamepad button.
It goes off when you move the mouse after `GamePadOverlapMouseMs` without
gamepad input, and then the character turns to the camera.
`GAME_PAD_ACTIVE_CHANGED` fires with `true` or `false` on each change.
While freelook is on, the camera keeps its direction when the character
turns, and `GamePadTurnWithCamera` turns the character with the camera.

| Cvar | Default | Value |
|------|---------|-------|
| `GamePadAnalogMovement` | `0` | `1` faces the stick direction instead of 8 directions. |
| `GamePadRunThreshold` | `0.5` | The stick distance, 0 to 1, where walking changes to running. |
| `GamePadFaceMovementMaxAngle` | `0` | Out of combat with `GamePadAnalogMovement` `1`: the angle from the camera, in degrees, beyond which the character faces the stick. |
| `GamePadFaceMovementMaxAngleCombat` | `180` | The same angle in combat. |
| `GamePadTankTurnSpeed` | `0` | Not 0: the stick turns the character like a tank at this speed. |
| `GamePadCameraYawSpeed` | `1` | Multiplies the sideways camera speed. |
| `GamePadCameraPitchSpeed` | `1` | Multiplies the up and down camera speed. |
| `GamePadCameraLookMaxYaw` | `0` | The sideways range of the `Look` stick, in degrees. |
| `GamePadCameraLookMaxPitch` | `0` | The up and down range of the `Look` stick, in degrees. |
| `GamePadTurnWithCamera` | `1` | `0` never, `1` while moving or in combat, `2` always. |
| `GamePadOverlapMouseMs` | `2000` | The time, in milliseconds, after gamepad input before the mouse ends freelook. |

| Function | Returns |
|----------|---------|
| `IsGamePadFreelookEnabled()` | `true` while gamepad freelook is on. |
| `SetGamePadFreeLook(enable)` | Turns gamepad freelook on or off. |
| `IsUsingGamepad()` | `true` when the gamepad was used within `GamePadOverlapMouseMs`. |
| `IsUsingMouse()` | `true` when the mouse moved within `GamePadOverlapMouseMs`. |

## Gamepad cursor

In cursor mode, the gamepad controls the mouse cursor. The `Cursor` stick
moves the cursor. The `GamePadCursorLeftClick` button is the left mouse
button and the `GamePadCursorRightClick` button is the right mouse button.
A gamepad click is the same as a mouse click for frames and for the world.
Outside cursor mode, these two buttons are usual gamepad buttons. In cursor
mode, a stick that uses an axis of the `Cursor` stick does nothing. At the
defaults, this is the `Camera` stick.

The cursor starts at the speed `GamePadCursorSpeedStart`. The speed
increases by `GamePadCursorSpeedAccel` each second, up to
`GamePadCursorSpeedMax`. At speed `1`, the full stick moves the cursor one
window width a second, also up and down. A movement of less than one pixel
in a frame of the game does not move the cursor. At the edge of the window,
more stick movement turns the camera at the rate `GamePadCursorPushCamera`.
The cursor does not move while a mouse button holds mouse-look.

These turn cursor mode on:

- `SetGamePadCursorControl(true)`.
- The login and character screens, when `GamePadCursorOnLogin` is `1`.
  There, cursor mode stays on, and the `Movement` stick also moves the
  cursor.
- A finger that moves on the touchpad.
- A spell that needs a target point, cast from a gamepad key binding while
  you have a target, when `GamePadCursorForTargeting` is not `0`. The
  cursor then starts on the target.
- With the gamepad in use and `GamePadCursorAutoEnable` `1`: a window, a
  bag or the game menu opens. Escape also turns cursor mode on, unless it
  stops a cast, stops spell targeting or clears your target.

These turn cursor mode off:

- `SetGamePadCursorControl(false)`.
- Mouse movement, or a mouse button that starts mouse-look.
- Stick movement, as `GamePadCursorAutoDisableSticks` sets.
- A jump, when `GamePadCursorAutoDisableJump` is `1`.
- With `GamePadCursorAutoEnable` `1`: windows or the game menu close, or
  Escape has nothing else to close or stop.

While a spell waits for a target point, sticks and jumps do not turn
cursor mode off. If you cast the same spell again from a gamepad key
binding, or while gamepad freelook is on, the spell goes down where the
targeting circle is. Cursor mode does not come on while a mouse button holds
mouse-look, or when the active device is not connected.

While gamepad freelook is on, the cursor is hidden, unless cursor mode is
on or the mouse moved within `GamePadOverlapMouseMs`. While the cursor is
hidden, no frame gets the mouse, and `GetMouseFocus()` returns
`WorldFrame`. The mouseover unit and the targeting circle are then at the
center of the screen, at the height `CursorCenteredYPos`.

The touchpad also moves the cursor (`GamePadTouchCursorEnable`). A move
on the touchpad turns cursor mode on, and in this mode the click buttons
are usual gamepad buttons. A tap on the touchpad clicks, also outside
cursor mode. A tap with two fingers is a right click.

| Cvar | Default | Value |
|------|---------|-------|
| `GamePadCursorLeftClick` | `PADRTRIGGER` | The button for the left mouse button, or `none`. |
| `GamePadCursorRightClick` | `PADRSHOULDER` | The button for the right mouse button, or `none`. |
| `GamePadCursorSpeedStart` | `0.1` | The speed when the cursor starts to move. |
| `GamePadCursorSpeedAccel` | `2` | The speed increase each second. |
| `GamePadCursorSpeedMax` | `1` | The highest speed. |
| `GamePadCursorPushCamera` | `1` | The rate at which the cursor at the window edge turns the camera. `0` stops it. |
| `GamePadCursorAutoEnable` | `1` | `1` lets the interface turn cursor mode on and off. |
| `GamePadCursorOnLogin` | `1` | `1` keeps cursor mode on in the login and character screens. |
| `GamePadCursorAutoDisableSticks` | `2` | `0` never. `1`: the `Movement` stick. `2`: the `Movement` stick while the `Cursor` stick moves, or the `Camera` stick. |
| `GamePadCursorAutoDisableJump` | `1` | `1` turns cursor mode off when you jump. |
| `GamePadCursorForTargeting` | `1` | Not `0`: a spell that needs a target point puts the cursor on your target. |
| `GamePadCursorCentering` | `0` | With `GamePadCursorCenteredEmulation` `1`: the click buttons also click while freelook hides the cursor. |
| `GamePadCursorCenteredEmulation` | `1` | See `GamePadCursorCentering`. |
| `CursorCenteredYPos` | `0.6` | The height of the screen center point, 0 at the bottom to 1 at the top. |

| Function | Returns |
|----------|---------|
| `SetGamePadCursorControl(enable)` | Turns cursor mode on or off. Nothing. |
| `IsGamePadCursorControlEnabled()` | `true` while cursor mode is on. |
| `CanAutoSetGamePadCursorControl(enable)` | `true` when the interface can turn cursor mode on (`enable` is `true`) or off (`false`). On: `GamePadCursorAutoEnable` is `1`, gamepad freelook is on and cursor mode is off. Off: `GamePadCursorAutoEnable` is `1` and cursor mode is on. |
| `CanGamePadControlCursor()` | `true` when the active device is connected. |

## `C_GamePad.SetAllowHoverEventsWithFreeLook(enable)` / `C_GamePad.GetAllowHoverEventsWithFreeLook()`

While gamepad freelook hides the cursor, the center point of the screen
is the mouseover. `SetAllowHoverEventsWithFreeLook(false)` stops this. Then
no unit is the mouseover, no unit tooltip shows, and `GetMouseFocus()`
returns nil. `SetAllowHoverEventsWithFreeLook(true)` turns the center
point on again. A gamepad interface turns it off while a menu has the
focus.

- The argument is necessary.
- The default is `true`. A reload sets the value back to `true`.
- `GetAllowHoverEventsWithFreeLook()` returns the value.
- When the value changes,
  `GAME_PAD_ALLOW_HOVER_EVENTS_WITH_FREE_LOOK_CHANGED(enabled)` fires.

```lua
C_GamePad.SetAllowHoverEventsWithFreeLook(not menuHasFocus)
```

## Gamepad frame methods

| Method | Does |
|--------|------|
| `frame:EnableGamePadButton([enable])` | Turns gamepad buttons on (`true` or no argument) or off for the frame. |
| `frame:IsGamePadButtonEnabled()` | Returns whether the frame gets gamepad buttons, also while it is hidden. |
| `frame:EnableGamePadStick([enable])` | Turns gamepad sticks on or off for the frame. |
| `frame:IsGamePadStickEnabled()` | Returns whether the frame gets gamepad sticks. |

## `C_GamePad.IsEnabled()`

Returns `true` when gamepad support is on. `GamePadEnable` is `1` and the
game started the gamepad support. Otherwise it returns `false`.

## `C_GamePad.GetActiveDeviceID()`

Returns the ID of the active device, from 1 to 5.

## `C_GamePad.GetCombinedDeviceID()`

Returns `5`, the ID of the combined device.

## `C_GamePad.GetAllDeviceIDs()`

Returns a table with the IDs of the connected devices, in increasing
order. When one or more gamepads are connected, the table also has `5`.

```lua
/dump C_GamePad.GetAllDeviceIDs()
-- { 1, 5 }
```

## `C_GamePad.GetDeviceMappedState([deviceID])`

Returns the state of a device after its config, as a table:

| Field | Value |
|-------|-------|
| `name` | The name of the config, or else the name of the gamepad. |
| `labelStyle` | The button labels of the gamepad: `"Generic"`, `"Letters"` (Xbox), `"Shapes"` (PlayStation), or `"Reverse"` (Nintendo). |
| `buttonCount` | Always `32`. |
| `axisCount` | Always `10`. |
| `stickCount` | Always `8`. |
| `buttons` | 32 booleans, `true` for each button that is down. |
| `axes` | 10 numbers. |
| `sticks` | 8 tables `{x, y, len}`. `len` is the distance from the center. |

Returns `nil` when gamepad support is off, or when the device is not
connected.

```lua
local state = C_GamePad.GetDeviceMappedState()
if state and state.buttons[C_GamePad.ButtonBindingToIndex("PAD1") + 1] then
    print("PAD1 is down")
end
```

## `C_GamePad.GetDeviceRawState(deviceID)`

Returns the raw input of a gamepad, before its config, as a table:

| Field | Value |
|-------|-------|
| `name` | The name of the config, or else the name of the gamepad. |
| `vendorID`, `productID` | The IDs of the gamepad model. |
| `rawButtonCount`, `rawAxisCount` | The number of raw buttons and raw axes. |
| `rawButtons` | A boolean for each raw button. |
| `rawAxes` | A number for each raw axis. |

The argument is necessary. `0` is the active device. The combined device
has no raw state. Its ID, and an active combined device, return `nil`.
The function also returns `nil` when gamepad support is off, or when the
device is not connected.

## `C_GamePad.GetPowerLevel([deviceID])`

Returns the battery level of a device, an `Enum.GamePadPowerLevel` value.
A device that is not connected returns `Unknown`.

## `C_GamePad.GetConfig(configID)`

Returns a config that addons set, as a table, or `nil` when there is no
such config. The table has the fields that `C_GamePad.SetConfig` takes.
The four arrays are always there. The default configs and your own config
files are not available through this function.

Button names in the result are button keys, for example `"PAD1"`. A raw
button or an axis that maps to nothing shows as `"None"`.

## `C_GamePad.GetAllConfigIDs()`

Returns a table with the `configID` of each config that addons set. The
default configs and your own config files are not in it.

## `C_GamePad.SetConfig(config)`

Merges `config` into the configs that addons set. The changes have no
effect on the devices until `C_GamePad.ApplyConfigs()`. A config that is
already there keeps each field that `config` does not set.

| Field | Value |
|-------|-------|
| `configID` | Necessary. The `configID` table. |
| `name`, `comment` | Optional strings. The name is cut to 255 bytes. |
| `labelStyle` | Optional. `"Generic"`, `"Letters"`, `"Reverse"`, or `"Shapes"`. |
| `rawButtonMappings` | Necessary array of `{rawIndex, button, axis, axisValue, comment}`. `button` is a button key or a config name. A raw button with `axis` and `axisValue` also sets that axis to `axisValue` while it is down. |
| `rawAxisMappings` | Necessary array of `{rawIndex, axis, comment}`. |
| `axisConfigs` | Necessary array of `{axis, shift, scale, deadzone, buttonThreshold, buttonPos, buttonNeg, comment}`. The axis value is `(raw + shift) * scale`, then the deadzone. `buttonPos` is down when the value is `buttonThreshold` or more. `buttonNeg` is down when the value is `-buttonThreshold` or less. |
| `stickConfigs` | Necessary array of `{stick, axisX, axisY, deadzone, deadzoneX, deadzoneY, comment}`. |

The arrays can be empty. Names are not case-sensitive. The function ignores
a name that it does not know. An `axisConfigs` or `stickConfigs` entry with
an unknown `axis` or `stick` has no effect. An `axis` without an
`axisValue` has no effect. `buttonThreshold` has an effect only together
with `buttonPos`, `buttonNeg`, or both. Deadzones are limited to the range
0 to 0.99.

A field of the wrong type raises an error that names the field.

```lua
-- Swap PAD1 and PAD2 on all devices.
C_GamePad.SetConfig({
    configID = {},
    rawButtonMappings = {
        { rawIndex = 0, button = "PAD2" },
        { rawIndex = 1, button = "PAD1" },
    },
    rawAxisMappings = {},
    axisConfigs = {},
    stickConfigs = {},
})
C_GamePad.ApplyConfigs()
```

## `C_GamePad.DeleteConfig(configID)`

Removes a config that addons set. The change has no effect on the devices
until `C_GamePad.ApplyConfigs()`.

## `C_GamePad.ApplyConfigs()`

Replaces the saved addon configs with the configs that addons set, and
applies all configs to the devices. The game writes the file at logout and
at exit.

The game loads the saved addon configs for `C_GamePad` at the first call of
`C_GamePad.GetConfig`, `C_GamePad.GetAllConfigIDs`, or
`C_GamePad.SetConfig`. After each `GAME_PAD_CONFIGS_CHANGED`, it loads them
again at the next of these calls. Before that load, `C_GamePad.DeleteConfig`
removes nothing, and `C_GamePad.ApplyConfigs` removes all saved addon
configs.

## `C_GamePad.SetVibration(vibrationType, intensity)`

Vibrates the active device for half a second. To vibrate for a longer
time, call the function again before the half second ends.
`vibrationType` is one of these values:

| `vibrationType` | Motor |
|-----------------|-------|
| `"Low"` | The large motor. |
| `"High"` | The small motor. |
| `"LTrigger"` | The motor of the left trigger. |
| `"RTrigger"` | The motor of the right trigger. |

`intensity` goes from 0 to 1. The game multiplies it by
`GamePadVibrationStrength`. An unknown `vibrationType` does nothing. When
the active device is the combined device, all gamepads vibrate.

## `C_GamePad.StopVibration()`

Stops the vibration of the active device.

## `C_GamePad.GetLedColor()`

Returns the color of the gamepad light, as a `ColorMixin` with `r`, `g`,
and `b`. The table has no `a`.

The color is the color that `C_GamePad.SetLedColor` set. Otherwise, when
`GamePadFactionColor` is `1`, it is the color of the faction of your
character: red for the Horde and blue for the Alliance. On the character
screen, the selected character gives the color. Without a character, the
light is gray. When `GamePadFactionColor` is `0`, the light is off.

## `C_GamePad.SetLedColor(color)`

Sets the color of the gamepad light. `color` is a table with `r`, `g`, and
`b` from 0 to 1, for example a `ColorMixin`. Only gamepads with a color
light show it. The color stays until `C_GamePad.ClearLedColor()`, or until
you leave the world.

## `C_GamePad.ClearLedColor()`

Removes the color that `C_GamePad.SetLedColor` set.

## `C_GamePad.AddSDLMapping(platform, mapping)`

Adds an SDL mapping string for a gamepad model, until you exit the game.
`platform` is an `Enum.ClientPlatformType` value. The function returns
`true` when it adds or changes the mapping. It returns `false` for
`Macintosh`, for a string that is not a valid mapping, and when gamepad
support is off.

To keep a mapping, put it in `WTF\gamecontrollerdb.txt`.

## Index and name functions

| Function | Returns |
|----------|---------|
| `C_GamePad.ButtonIndexToBinding(buttonIndex)` | The button key, for example `"PAD1"`. |
| `C_GamePad.ButtonBindingToIndex(bindingName)` | The index of a button key. `nil` for any other string, also for a key with a modifier, for example `"SHIFT-PAD1"`. |
| `C_GamePad.ButtonIndexToConfigName(buttonIndex)` | The config name, for example `"Face1"`. After gamepad support starts for the first time, this returns the button key. |
| `C_GamePad.AxisIndexToConfigName(axisIndex)` | The axis name, for example `"LStickX"`. |
| `C_GamePad.StickIndexToConfigName(stickIndex)` | The stick name, for example `"Movement"`. |

Indices start at 0. An index that is too large returns `nil`. The functions
use only the lowest 8 bits of an index, so `256` is the same as `0`. A
negative number or a value that is not a number raises an error.

## `C_GamepadTargeting`

With these functions, the `Camera` stick selects your target. Push the stick,
and the unit in that direction from your character on the screen becomes your
target.

| Function | Effect |
|----------|--------|
| `C_GamepadTargeting.Enable()` | Starts targeting with the stick. |
| `C_GamepadTargeting.Disable()` | Stops it. Returns `true` if the stick selected the unit that was already your target. |
| `C_GamepadTargeting.SetFilter(filter)` | Sets which units the stick can select. |

`filter` is a value of `Enum.GamepadTargetingFilters`:

| Value | Field | Units |
|------:|-------|-------|
| 0 | `Hostile` | Units that you can attack. |
| 1 | `Friendly` | All other living units. |
| 2 | `All` | All units, also dead ones. This is the default. |

```lua
-- While a button is held, the stick selects an enemy.
local function OnButton(isDown)
    if isDown then
        C_GamepadTargeting.SetFilter(Enum.GamepadTargetingFilters.Hostile)
        C_GamepadTargeting.Enable()
    else
        C_GamepadTargeting.Disable()
    end
end
```

If more than one unit is on the line of the stick, the nearest one on the
screen becomes the target. If no unit is on the line, the unit nearest to the
direction of the stick becomes the target. The stick selects only units that
you can see. An enemy must also be in range for `Tab`.

While targeting with the stick is on, the `Camera` and `Look` sticks do not turn
the camera. If a spell waits for a target, the spell is cast on the unit that
the stick selects.

Two cvars set how the stick reacts:

| CVar | Default | Effect |
|------|---------|--------|
| `GamepadTargetingAnalogDeadzone` | `0.6` | How far you must push the stick, from 0 to 1. |
| `GamepadTargetingAnalogPullbackThreshold` | `0.15` | If the stick moves back by more than this, it stops selecting units. As a result, your target does not change when you release the stick. |

`/reload` stops targeting with the stick and sets the filter to `All`.

## Gamepad action bar storage

The gamepad action bars keep their actions in action slots 181 to 360. The
gamepad possess bar uses pet action slots 11 to 18.

| Function | Returns |
|----------|---------|
| `C_GamepadUI.GetFirstGamepadActionStorageSlotIndex()` | `181`. |
| `C_GamepadUI.IsValidGamepadActionStorageSlotIndex(slot)` | `true` for 181 to 360. |
| `C_GamepadUI.GetFirstGamepadActionBarStorageSlotIndexForActiveStance()` | The first slot of the stance bar for the active stance or form. `nil` when the stance or form has no action bar of its own. |
| `C_GamepadUI.GetFirstGamepadPetActionStorageSlotIndex()` | `11`. |
| `C_GamepadUI.IsValidGamepadPossessBarStorageSlotIndex(slot)` | `true` for 11 to 18. |

Each stance bar has 8 slots. The first stance bar starts at slot 265, the
second at 273, and so on. The number of the stance bar is the value of
`GetBonusBarOffset()`.

Pet action slots 11 to 18 are kept in the character's `WTF` folder. Each pet
has its own 8 slots. These functions accept slots 11 to 18:

- `GetPetActionInfo(index)`
- `GetPetActionCooldown(index)`
- `PickupPetAction(index)`
- `CastPetAction(index)`
- `TogglePetAutocast(index)`
- `IsPetAttackAction(index)`
- `GetPetActionSlotUsable(index)`
- `C_ActionBar.GetPetActionInfo(index)`
- `GameTooltip:SetPetAction(index)`

A pet action can be in slots 1 to 10 and in slots 11 to 18 at the same time.
Autocast is a property of the spell. When you change it in one slot, all
slots that hold that spell change.

`Enum.GamepadPossessBarOverride`, `Enum.GamepadStanceBarOverride` and
`Constants.GamepadActionBarConstants` give the bar layout.

Two settings tell which gamepad bar the possess bar and the stance bar
replace:

| Setting | Default |
|---|---|
| `GamepadPossessBarOverride` | `1` (`SpecialPageTopBar`) |
| `GamepadStanceBarOverride` | `3` (`Page1RightBar`) |

When a setting changes, `GAMEPAD_POSSESS_BAR_OVERRIDE_CHANGED` or
`GAMEPAD_STANCE_BAR_OVERRIDE_CHANGED` fires with the old value and the new
value. The event fires one time per frame, after the change.

```lua
local frame = CreateFrame("Frame")
frame:RegisterEvent("GAMEPAD_STANCE_BAR_OVERRIDE_CHANGED")
frame:SetScript("OnEvent", function(self, event, oldOverride, newOverride)
    print(event, oldOverride, newOverride)
end)
```
