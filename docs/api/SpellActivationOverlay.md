# SpellActivationOverlay

Spell alerts. The client tells a UI when to show an alert around the
center of the screen, and when an action button glows. This system gives
the events and one query function. It draws nothing. An addon draws the
alerts and the glows.

Two kinds of change start an alert or a glow:

- **A spell becomes usable after a combat event.** These are the spells
  that also fire `COMBAT_TEXT_UPDATE` with `SPELL_ACTIVE`: for example,
  Overpower, Revenge, Execute, Riposte, Counterattack, Mongoose Bite and
  Hammer of Wrath. While the spell is usable, it glows. These spells have
  no alert.
- **A proc aura lands on the player.** Shadow Trance shows an alert, and
  Shadow Bolt glows. Clearcasting from Omen of Clarity shows an alert only.

The events are
[`SPELL_ACTIVATION_OVERLAY_SHOW` / `SPELL_ACTIVATION_OVERLAY_HIDE`](Events.md#spell_activation_overlay_show--spell_activation_overlay_hide-events)
for alerts and
[`SPELL_ACTIVATION_OVERLAY_GLOW_SHOW` / `SPELL_ACTIVATION_OVERLAY_GLOW_HIDE`](Events.md#spell_activation_overlay_glow_show--spell_activation_overlay_glow_hide-events)
for glows.

## `C_SpellActivationOverlay.IsSpellOverlayed(spellID)` / `IsSpellOverlayed(spellID)`

Returns `true` while the spell glows, and `false` at other times. The two
names are the same function.

```lua
local actionType, id = GetActionInfo(slot)
if actionType == "spell" and C_SpellActivationOverlay.IsSpellOverlayed(id) then
    MyGlow_Show(button)
end
```

Each rank of a spell has its own spell ID, and every rank in the spellbook
glows. A glow continues through a `/reload`, and its
`SPELL_ACTIVATION_OVERLAY_GLOW_SHOW` does not fire again. Thus, call this
function each time that you draw a button.

## `Enum.ScreenLocationType`

The positions of an alert, as `SPELL_ACTIVATION_OVERLAY_SHOW` gives them in
`locationType`.

| Field | Value | Field | Value |
|---|---|---|---|
| `Center` | 0 | `TopRight` | 6 |
| `Left` | 1 | `LeftOutside` | 7 |
| `Right` | 2 | `RightOutside` | 8 |
| `Top` | 3 | `LeftRight` | 9 |
| `Bottom` | 4 | `TopBottom` | 10 |
| `TopLeft` | 5 | `LeftRightOutside` | 11 |

`LeftRight`, `TopBottom` and `LeftRightOutside` are pairs: the art shows on
both sides. The art on the `Right`, `RightOutside` and `Bottom` sides is a
mirror image.
