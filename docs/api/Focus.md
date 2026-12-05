# Focus

The focus is one unit that you keep as a second target. Use the
`"focus"` unit token to address it in every `UnitX` function.

The focus stays through `/reload`. It clears when you log out.

**When the focus clears.** The focus clears, and
[`PLAYER_FOCUS_CHANGED`](Events.md#player_focus_changed-event) fires, when one of
these occurs:

- The unit goes out of range or despawns. The focus stays when the unit is
  you, your pet, a party or raid member, or the pet of one. When that unit
  comes back into range, it is the focus again.
- The unit dies and it is not friendly to you.
- The unit comes back into range dead, and it is not friendly to you.
- The unit changes so that you cannot select it.

You can focus a unit that is already dead or that you cannot select. The
focus clears only when the unit changes to that state.

**`%f` and `%t` in chat.** In a chat message that you send, `%f` changes to
the name of your focus, and `%t` (also `%n`) changes to the name of your
target. When the unit has a raid marker, the name starts with that marker
(`{rt8}Name`). With no focus, `%f` changes to `FOCUS_TOKEN_NOT_FOUND`
(`"<no focus>"`). With no target, `%t` changes to `TARGET_TOKEN_NOT_FOUND`.

```lua
SendChatMessage("Sheep on %f", "PARTY")   -- "Sheep on {rt5}Defias Thug"
SendChatMessage("Kill %t first", "RAID")  -- "Kill {rt8}Defias Pillager first"
```

## `FocusUnit(unit)`

Sets focus to the given unit. Argument is a unit token —
`"target"`, `"mouseover"`, `"party1"`, `"nameplate1"`, anything the
resolver accepts. Calling with no argument is shorthand for
`FocusUnit("target")` (the `/focus` slash command default).

```lua
FocusUnit("target")        -- pin the current target
FocusUnit("nameplate1")    -- pin the unit behind nameplate1
FocusUnit()                -- same as FocusUnit("target")
```

Fires [`PLAYER_FOCUS_CHANGED`](Events.md#player_focus_changed-event) if the
resolved GUID differs from the current focus. No-op (no event) if
the same unit is already focused (identity-checked first).

Passing a token that doesn't resolve to a unit (e.g. `"target"`
with nothing targeted, or `"party5"` solo) clears focus — same as
calling `ClearFocus()`.

## `ClearFocus()`

Drops the focus. Fires `PLAYER_FOCUS_CHANGED` if there was one;
no-op otherwise.

```lua
ClearFocus()
```

## Unit token (`focus` / `focustarget`)

`"focus"` resolves to whatever GUID `FocusUnit` last stashed.
Accepted by every `UnitX` function:

```lua
local name = UnitName("focus")             -- nil if no focus
local hp   = UnitHealth("focus")
local _, class = UnitClass("focus")
```

Chains such as `"focustarget"` and `"focustargettarget"` work. They
behave the same as `"targettarget"`.

Returns `nil` cleanly when no focus is set; doesn't raise the
"Unknown unit name" error.

**Unit events fire for `"focus"`.** Every unit event fires with
`arg1 == "focus"` for the focused unit, as it does for `"target"`. This
includes `UNIT_HEALTH`, `UNIT_AURA`, `UNIT_COMBAT`, `UNIT_NAME_UPDATE`,
`UNIT_PORTRAIT_UPDATE`, and `UNIT_MODEL_CHANGED`. The events fire also when
the focus is not your target, and for a focused groupmate out of range.
A unit that is your target and your focus fires each event two times: one
time with `"target"` and one time with `"focus"`. (`OnEvent` handlers read
the `arg1` global, not a function parameter.)

**Unit events for `"focustarget"`.** The unit that your focus targets also
fires its unit events, with `arg1 == "focustarget"`. When the focus changes
its target, the events follow the new target within one frame. Refer to
[Unit events and tokens](NamePlate.md#unit-events-and-tokens).

[`UnitTokenFromGUID`](Unit.md#unittokenfromguidguid) scans `"focus"` right
after `"target"`, so a focused unit's GUID
reverse-resolves to `"focus"` only if it isn't already addressable
as `"player"` / `"party*"` / `"raid*"` / `"nameplate*"` / `"target"`.
