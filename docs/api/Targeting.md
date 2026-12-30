# Targeting

More target-selection functions, next to `TargetNearestEnemy`,
`TargetNearestFriend`, `TargetNearestPartyMember`, `TargetNearestRaidMember`,
`TargetLastEnemy`, `TargetLastTarget`, `AssistUnit`, `TargetUnit` and
`ClearTarget`.

Not backported (no equivalent here — soft-target / action-camera features):
`TargetPriorityHighlightStart/End`, `TargetToggle`.

## `GetPlayerFacing()`

Returns the player's facing as an angle in radians (`0` … `2*pi`,
increasing counter-clockwise), or nothing off-world (glue / loading).

```lua
local facing = GetPlayerFacing()   -- e.g. 1.65
```

## `TargetDirectionEnemy(facing [, angle])`

Targets the enemy in a direction on the screen. Use it for keys or a
gamepad stick that move the target left, right, up or down.

- `facing` is the direction in radians, measured clockwise on the
  screen. `0` is up (ahead of the camera), `math.pi / 2` is right,
  `math.pi` is down and `3 * math.pi / 2` is left.
- `angle` is the width of the cone in radians. The cone is never
  narrower than 22.5°.

```lua
TargetDirectionEnemy(math.pi / 2)  -- the next enemy to the right of the target
```

The search starts at your target when your target is on the screen,
else at you. It picks the enemy closest on the screen inside the cone.
When no enemy is inside the cone, it picks the one closest to the
direction. The enemy must be on the screen, within
`targetNearestDistance` yards of you (default 41), and not a critter.

After a call selects a target, later calls do nothing until you call
`TargetDirectionFinished()`. The lock also ends when the selected unit
leaves your view or you can no longer select it.

```lua
-- One step per key press:
TargetDirectionEnemy(math.pi / 2)
TargetDirectionFinished()
```

## `TargetDirectionFriend(facing [, angle])`

Same as `TargetDirectionEnemy`, but for friendly units that you can
assist.

## `TargetDirectionFinished()`

Ends the lock from `TargetDirectionEnemy` or `TargetDirectionFriend`, so
the next call can select a target again.

## `TargetNearest([reverse])`

Cycles through the nearest units, of any kind. It works like
`TargetNearestEnemy`:

- Units in front of you come first, then units nearer to you.
- Units in front count up to `targetNearestDistance` yards (default 41).
  Units behind you count up to `targetNearestDistanceRadius` yards
  (default 10).
- Critters and units you cannot see are skipped.
- Each call selects the next unit. `reverse` (a true value) goes the
  other way.
- After 3 seconds without a call, the list is made again and the
  nearest unit is selected first.

`TargetNearest`, `TargetNearestEnemyPlayer`, `TargetNearestFriendPlayer`,
`TargetNearestEnemy` and `TargetNearestFriend` use one list together. A
call to a different function makes the list again.

## `TargetNearestEnemyPlayer([reverse])`

Like `TargetNearest`, but only enemy **players**.

## `TargetNearestFriendPlayer([reverse])`

Like `TargetNearest`, but only friendly **players** that you can assist.

## Scored Tab targeting (`TargetNearestUseNew`)

When `TargetNearestUseNew` is `1`, the Tab functions pick from the scored
list that [soft targeting](#soft-enemy-and-soft-friend-softenemy--softfriend--anyenemy--anyfriend)
uses. These functions are `TargetNearestEnemy`, `TargetNearestFriend`,
`TargetNearestPartyMember`, `TargetNearestRaidMember`, `TargetNearest`,
`TargetNearestEnemyPlayer` and `TargetNearestFriendPlayer`. The Tab key and
an attack with no target also use the scored list. When the cvar is `0`
(the default), the functions work as described above.

**The order.** Units near the center of the camera and near you come
first. An enemy that casts or channels a spell counts for more. A unit must
be on the screen, in line of sight and in range. Critters are skipped.

**Soft units first.** When there is a `"softenemy"`, `TargetNearestEnemy`
targets it, unless it is already your locked target. `TargetNearestFriend`
does the same with `"softfriend"`. When your target is loose and the
function accepts it, the call only locks the target.
`PLAYER_TARGET_CHANGED` does not fire for this change.

**The cycle.** Each call selects the best unit that the cycle has not
selected yet. A call with `reverse` goes back through the units that the
cycle selected, in the reverse order. After you go back, a call without
`reverse` replaces the units that came after the target.

When you have no target and no unit qualifies, a call with `reverse` targets
a unit that you had as your target before:

- `TargetNearestEnemy` and `TargetNearestEnemyPlayer`: your last enemy target.
- `TargetNearestFriend` and `TargetNearestFriendPlayer`: your last target that
  you can assist.
- The other functions: your last target.

This unit must be near you, or in your group.

**Restarts.** The cycle starts again from the best unit in these cases:

- 3 seconds after the target changed.
- The camera turned more than 20° since the target changed.
- You moved more than 15 yards since the target changed.

The cycle forgets the units that it selected after 6 seconds, a turn of
more than 80°, or a move of more than 100 yards. It also forgets them when
your target is cleared. When you click a unit, the next call continues from
that unit.

**Combat.** When your target is an enemy in combat with you, only enemies
in combat count (`TargetPriorityCombatLock`). When no enemy in combat is in
front of the camera, all enemies count
(`TargetPriorityCombatLockContextualRelaxation`). When no enemy in combat
qualifies, all enemies count. When no unit qualifies, the target does not
change.

`TargetNearestRaidMember` selects only the members of your own party. In a
raid, that is your group.

| cvar | default | values |
|---|---|---|
| `TargetNearestUseNew` | `0` | `1`: the Tab functions use the scored list. `0`: they use the list of nearest units. |
| `TargetPriorityAllowAnyOnScreen` | `0` | `1`: when your target does not qualify, enemies that are not in combat also count at once. `2`: the same, and when no unit qualifies, units out of range or behind you also count. |
| `TargetPriorityContinueFromManualTarget` | `1` | `1`: after you click a unit, the next call continues from it. `0`: the next call starts from the best unit. |
| `TargetPriorityAutoTargetIgnoreWindow` | `500` | Milliseconds. For this time after the game set your target (for example `TargetEnemyAttacker`), that target does not set the place in the cycle. |
| `TargetPriorityPvpLock` | `0` | `1`: when `TargetPriorityPvp` is `2` and your target is a PvP unit in a duel, in free-for-all PvP or on a battleground, only PvP units count. `0`: no such rule. |

```
/dump SetCVar("TargetNearestUseNew", "1"), GetCVar("TargetNearestUseNew")
```

## `InteractUnit(unit [, exactMatch])`

Targets a unit or object and interacts with it. The result is the same
as a right-click on it in the world. For example, it opens a vendor,
loots a corpse, or opens a mailbox.

- `unit` is a unit token, `"mouseover"` or a name.
- `"mouseover"` is the unit or object under the cursor. This includes
  game objects and corpses, not only units.
- A unit token that points at nothing finds nothing. The function does
  not search for that text as a name.
- For any other text, the function finds the nearest unit or object with
  that name. A name that starts with the text is a match. If
  `exactMatch` is true, only the full name is a match.

Returns `1` if the interaction ran, or `nil` if nothing matched. The
interaction can still fail, for example if you are too far away.

```lua
InteractUnit("target")
InteractUnit("mouseover")
```

### Bindings (`INTERACTTARGET` / `INTERACTMOUSEOVER`)

The Key Bindings window shows **Interact With Target** and **Interact
With Mouseover** in the Targeting group.

- **Interact With Target** interacts with `"anyinteract"`. This is the
  Interact Key. See [Soft interact](#soft-interact-softinteract--anyinteract).
- **Interact With Mouseover** interacts with the unit or object under the
  cursor. If there is nothing under the cursor, it interacts with
  `"anyinteract"`.

**Interact With Target** does not attack a hostile target. Use **Attack
Target** for that.

## `C_PlayerInteractionManager.InteractUnit(unit [, exactMatch [, looseTargeting]])`

Does the same as [`InteractUnit`](#interactunitunit--exactmatch), but
returns a boolean.

- `unit` and `exactMatch` are the same as for `InteractUnit`. Use
  `"anyinteract"` for the object that the Interact Key uses.
- `looseTargeting` is `true` if you do not give it. When it is `true`, a
  unit that you interact with becomes your loose target, but a target that
  you chose does not change. A `"soft…"` or `"any…"` token also fires
  [`PLAYER_SOFT_TARGET_INTERACTION`](Events.md#player_soft_target_interaction-event).
  When it is `false`, a unit that you interact with becomes your target.
- `"anyleftinteract"` does nothing and returns `false`.

Returns `true` if the interaction ran, or `false` if nothing matched.

```lua
if not C_PlayerInteractionManager.InteractUnit("mouseover", false, false) then
    C_PlayerInteractionManager.InteractUnit("anyinteract")
end
```

## Soft interact (`softinteract` / `anyinteract`)

Soft interact picks the best object in front of you that you can
interact with. Bind **Interact With Target** to a key, then press it to
interact with that object. This is the Interact Key.

By default, soft interact is on only while you control the camera with a
gamepad. To turn it on for the keyboard and mouse too:

```
/console SoftTargetInteract 3
```

**What it picks.** It picks only an object that shows an interact cursor
when you put the mouse over it. For example: an NPC with a service, a
corpse that you can loot or skin, a mailbox, a chest, or an herb or mining
node. It does not pick an enemy that you can only attack, or a player's
corpse. A game object or a dead unit must be within 16 yards. The object
must be on the screen and inside the arc. If more than one object
qualifies, the best one wins, the same as for the
[soft enemy](#soft-enemy-and-soft-friend-softenemy--softfriend--anyenemy--anyfriend):
near the center of the view and near to you. While you fish, your bobber
is picked first, wherever it is on the screen. When `SoftTargetMatchLocked`
is `1`, your locked target is picked when you can interact with it now.
The pick is made again 10 times each second. Between two picks, the object
can only be removed, for example when it goes out of the range below.

**Unit tokens.**

- `"softinteract"` is the object that soft interact picked. It is empty
  when nothing qualifies or when soft interact is off.
- `"anyinteract"` is your locked target when you can interact with it now.
  This is true also when the target is behind you. When your target is
  too far away or loose, `"anyinteract"` is the same as `"softinteract"`.
  If `"softinteract"` is empty, `"anyinteract"` is your target. When you
  cannot interact with your target, `"anyinteract"` is the same as
  `"softinteract"`.
- `"anyleftinteract"` is the same as `"anyinteract"`.

Both tokens can point at a game object. `UnitGUID` returns
the GUID of that object. Functions that read unit data, such as
`UnitName`, return nothing for a game object.

**Settings.**

| cvar | default | values |
|---|---|---|
| `SoftTargetInteract` | `1` | `0` off, `1` gamepad, `2` keyboard and mouse, `3` always. `1` is on while you control the camera with a gamepad (`IsGamePadFreelookEnabled()`). `2` is on at all other times. |
| `SoftTargetInteractArc` | `0` | `0`: directly in front. The object is very near, or the center line of the camera or of your character goes through it. `1`: also inside a small cone in front of the camera. `2`: anywhere on the screen. |
| `SoftTargetInteractRange` | `10` | The maximum distance in yards. A soft object farther away is removed. |
| `SoftTargetInteractRangeIsHard` | `0` | `0`: an object that you can interact with now is picked also when it is past the range. `1`: the range always applies. |

**The circle and the name.** When the picked object is a unit, it shows
the soft circle and its name, the same as `"softenemy"`. A game object
shows neither. For the details, see the circles and the names of
[soft enemy and soft friend](#soft-enemy-and-soft-friend-softenemy--softfriend--anyenemy--anyfriend).

**The icon.** When `SoftTargetIconInteract` is `1`, an icon shows over the
picked object. The icon is the cursor image that the mouse shows over the
object (see
[`SetUnitCursorTexture`](Unit.md#setunitcursortexturetexture-unit--style--includelowpriority--prefergamepadicon)).
When you are too far away, the icon is the grey "Unable" form. For the
unit that
[`SetPreferredGamepadInteractTarget`](Unit.md#setpreferredgamepadinteracttargetunit)
set, the icon is the gamepad interact icon. When the
unit has a nameplate, the icon is on the nameplate. In all other cases,
the icon is above the name of the unit, or above the top of a game object.
A raid target marker over the unit replaces the icon. The icon is hidden
when the object is off the screen.

An icon on a nameplate is `SoftTargetNameplateSize` pixels square. Any
other icon is `SoftTargetWorldtextSize` screen pixels square at all
distances. When `SoftTargetWorldtextNearScale` is more than `1`, a near
icon is larger. At `SoftTargetWorldtextNearDist` yards from the camera,
the size is multiplied by `SoftTargetWorldtextNearScale`. At
`SoftTargetWorldtextFarDist` yards and more, the size is multiplied by
`1`. When an icon appears, it grows from half size to full size in
approximately a tenth of a second.

| cvar | default | values |
|---|---|---|
| `SoftTargetIconInteract` | `1` | `1` shows the icon, `0` hides it. |
| `SoftTargetIconGameObject` | `0` | The game saves this value, but it has no effect. `SoftTargetIconInteract` also controls the icon over game objects. |
| `SoftTargetNameplateSize` | `19` | The size in pixels of an icon on a nameplate. `0` hides the icons on nameplates. This also applies to the soft enemy and soft friend icons. |
| `SoftTargetWorldtextSize` | `32` | The size in screen pixels of an icon that is not on a nameplate. This also applies to the soft enemy and soft friend icons. |
| `SoftTargetWorldtextNearScale` | `1` | The size multiplier for a near icon. `1` or less gives all icons the same size. |
| `SoftTargetWorldtextNearDist` | `4` | The distance in yards where the full near multiplier applies. |
| `SoftTargetWorldtextFarDist` | `40` | The distance in yards where the multiplier is `1`. |

**The tooltip.** The game tooltip can show a soft target without the
mouse over it. It shows the first of these whose setting is on: the soft
interact object, your target, the soft enemy, the soft friend. It shows
when that object changes. After `SoftTargetTooltipDurationMs`, it fades
out. When none of them is set, the tooltip hides. While the mouse is over
an object in the world, that object has the tooltip. **Show Target
Tooltip** in the Interact Key options turns on the soft interact and the
soft enemy tooltips together.

The unit name shows in the same reaction color as on the mouseover
tooltip. For this tooltip, `GameTooltip:GetUnit()` returns the token that
`UnitTokenFromGUID` gives for the unit, for example `"target"` or
`"softenemy"`.

| cvar | default | values |
|---|---|---|
| `SoftTargetTooltipInteract` | `0` | `1` shows the tooltip of `"softinteract"`. |
| `SoftTargetTooltipLocked` | `0` | `1` shows the tooltip of your target. |
| `SoftTargetTooltipEnemy` | `0` | `1` shows the tooltip of `"softenemy"`. |
| `SoftTargetTooltipFriend` | `0` | `1` shows the tooltip of `"softfriend"`. |
| `SoftTargetTooltipDurationMs` | `2000` | The time in milliseconds before the tooltip fades out. `0` keeps it. |

When the picked object changes,
[`PLAYER_SOFT_INTERACT_CHANGED`](Events.md#player_soft_interact_changed-event)
fires.

```
/dump UnitGUID("softinteract"), UnitGUID("anyinteract")
```

## `UnitIsInteractable([unit])` / `UnitIsInInteractRange(unit)`

`UnitIsInteractable` returns `true` if the unit or object is a soft
interact candidate, at any range. `UnitIsInInteractRange` returns `true` if
you are close enough to the unit or object to interact with it. Both return
`false` otherwise.

- The candidates are the units and objects that soft interact can select
  (see [Soft interact](#soft-interact-softinteract--anyinteract)). The
  answer comes from the last update of the candidates.
- The token can name a game object, for example `"softinteract"` on a
  chest.
- If `unit` is nil, `UnitIsInteractable` returns `false`.
- `UnitIsInInteractRange` tests only the distance. It also returns `true` for
  a unit that you cannot interact with, for example a hostile creature next
  to you. To know if you can interact with the unit, call
  `UnitIsInteractable`.
- The range of a unit is approximately 5.5 yards. A corpse that you can loot
  or skin has the range of that action.
- Each game object has its own range, 5 yards for most of them. If you open
  its lock with a spell or a key, the range is that of the spell.

```lua
if UnitIsInInteractRange("softinteract") then
    print("Press interact to use", UnitName("softinteract"))
end
```

## `UnitIsGameObject([unit])`

Returns `true` if the token names a game object that is loaded, for example
`"softinteract"` on a herb or a chest. Otherwise it returns `false`.

## `UnitHasLootInteraction(unit)`

Returns `true` if the unit is dead, has loot for you, and you can loot it now.
It also returns `true` for the unit that you are looting. Otherwise it returns
`false`.

You can loot a unit now when all of these conditions are true:

- You are alive, you are not stunned, and you control your character.
- You are not in the air from a jump or a fall.
- You are not looting something else.
- You are close enough to loot the unit. If click-to-move is on, the distance
  does not matter, because a click makes you walk to the unit.

The function does not test for a mount. You cannot loot while you are mounted.

## Soft enemy and soft friend (`softenemy` / `softfriend` / `anyenemy` / `anyfriend`)

Soft enemy picks the best enemy near you, and soft friend picks the
best friendly unit. They never change a target that you chose. An addon or a
macro uses the picked unit through its token.

By default, soft enemy is on only while you control the camera with a
gamepad, and soft friend is off. To turn both on at all times:

```
/console SoftTargetEnemy 3
/console SoftTargetFriend 3
```

**What they pick.** Soft enemy picks a living unit that you can attack and
that does not show as dead.
When you are not flagged for PvP, it does not pick a unit that is flagged
for PvP, except in a duel, in free-for-all PvP, or on a battleground. Soft friend picks a living, friendly unit that you can assist, for
example a party member. Neither picks you or a unit that you control. The
unit must be on the screen, in line of sight (for an enemy that is not a
player), not far behind you, and inside the arc. An enemy in melee range is
always in line of sight. Units farther from where you and the camera face
must be nearer: the full distance (51 yards) is allowed only near the
front. If more than one unit qualifies, the best one wins. The best unit is
near the center of the view and near to you. A unit
in melee range, a unit in the center of the camera, and an enemy that is in
combat with you while you attack count for more. Critters count for much
less. The pick is made again 10 times each second. Between two picks, a soft
unit can only be removed, for example when it goes out of the range below.

**PvP.** In a duel, in free-for-all PvP, or on a battleground, PvP units
count for much more. A PvP player is a player that is flagged for PvP, in
free-for-all PvP, or in a duel with you. `TargetPriorityPvp` sets which
units count for more:

- `1`: PvP players and bosses. They also count as enemies in combat with
  you.
- `2`: the same, and every other unit that is flagged for PvP.
- `3`: PvP players only.
- `0`: no unit.

**Locked and loose targets.** A target that you choose (with a click,
Tab, `/target` or `TargetUnit`) is a locked target. A target that soft
targeting sets is a loose target. Soft targeting never replaces a locked
target. A click on a loose target makes it locked.
[`IsTargetLoose()`](#istargetloose) tells the two apart.

**Your target.** When `SoftTargetMatchLocked` is `1`, a locked target is
the soft unit when it qualifies, also when another unit is better. When it
is `2`, a loose target that your spell set also counts. When
`SoftTargetWithLocked` is `0`, there is no soft enemy and no soft friend
while you have a target. When you attack your locked target, it is not the
soft enemy, unless `SoftTargetWithLocked` is `2`.

**Attacks.** **Attack Target**, `/startattack`, `AttackTarget()` and
`StartAttack()` attack `"anyenemy"` when you give no unit. That is
`"softenemy"`, unless your locked target is an enemy that qualifies. Your
target does not change. When you attack a different unit, that unit
becomes your locked target.

**Spells.** When you give no unit, a harmful spell goes to `"anyenemy"`
and a helpful spell goes to `"anyfriend"`. When that unit is empty, or when
the spell is not harmful or helpful, the spell goes to `"anytarget"`. This
rule applies to action buttons, `/cast`, `CastSpellByName()`, `CastSpell()`,
`UseContainerItem()` and `UseInventoryItem()`. When you give a unit, or set
the `onSelf` argument, the spell goes to that unit. For example, with a
friendly locked target, a harmful spell goes to `"softenemy"`. A spell that
only you can receive still goes to you.

**Range and results.** `IsActionInRange()` tests the range to the unit
that the spell goes to. If that unit is out of the spell's range, the cast
fails with "Out of range". When your harmful spell lands on `"softenemy"`
and `TargetAutoEnemy` is `1`, that unit becomes your loose target.
`TargetAutoFriend` does the same for a helpful spell on `"softfriend"`.

**Pets and emotes.** When you give no unit, `PetAttack()`, a click on the
pet bar, `CastPetAction()` and `CastSpell()` for the pet book use
`"anytarget"`. `DoEmote()` uses `"anytarget"` when you give no name, or a
name that starts with `%`.

**The forced target.** When `SoftTargetForce` is `1` and you have no
locked target, your target is set to `"softenemy"`, and it changes to each
new `"softenemy"`. This target is hidden: `UnitExists("target")` is
`false` for it, and `PLAYER_TARGET_CHANGED` does not fire. A running
attack moves to each new soft enemy. When `stopAutoAttackOnTargetChange`
is `1`, the attack stops instead. When there is no soft enemy and
`SoftTargetEnemyArc` is `0`, the forced target is cleared at once. With
another arc, it is cleared when it is no longer a soft unit. When
`SoftTargetForce` is `2`, the same happens with `"softfriend"`.

`ClearTarget()` clears a loose target that is a soft unit, but returns
false for it, unless you attack. So Escape opens the game menu, and soft
targeting sets the forced target again.

A click on the forced target, or a spell that makes it your loose target,
shows it: `UnitExists("target")` becomes `true` and `PLAYER_TARGET_CHANGED`
fires. To show the soft unit in a frame, use
[`PLAYER_SOFT_ENEMY_CHANGED`](Events.md#player_soft_enemy_changed--player_soft_friend_changed-events)
and `"softenemy"`.

**Unit tokens.**

- `"softenemy"` is the unit that soft enemy picked. It is empty when
  nothing qualifies or when soft enemy is off.
- `"softfriend"` is the unit that soft friend picked, in the same way.
- `"anyenemy"` is `"softenemy"`. It is your target instead when your
  target is locked and qualifies as a soft enemy, or when there is no soft
  enemy.
- `"anyfriend"` is the same, for `"softfriend"`.
- `"anytarget"` is the first of `"softenemy"` and `"softfriend"` that
  exists, when your target is empty or loose. If neither exists and you
  have no target, it is `"softinteract"`. Otherwise, it is your target.

A `target` suffix also works, for example `"softenemytarget"`.

**Unit events.** Every unit event fires with `arg1 == "softenemy"` for the
soft enemy, the same as it does for `"target"`. Every unit event fires with
`arg1 == "softfriend"` for the soft friend in the same way. This includes
`UNIT_HEALTH`, `UNIT_AURA`, `UNIT_COMBAT`, and `UNIT_SPELLCAST_START`. A unit
that is your target and your soft enemy fires each event two times: one time
with `"target"` and one time with `"softenemy"`. `"anyenemy"` and
`"anyfriend"` fire no unit events.

**Settings.**

| cvar | default | values |
|---|---|---|
| `SoftTargetEnemy` | `1` | `0` off, `1` gamepad, `2` keyboard and mouse, `3` always. `1` is on while you control the camera with a gamepad (`IsGamePadFreelookEnabled()`). `2` is on at all other times. |
| `SoftTargetFriend` | `0` | The same values, for soft friend. |
| `SoftTargetEnemyArc` / `SoftTargetFriendArc` | `2` | `0`: directly in front. The unit is very near, or the center line of the camera or of your character goes through it. `1`: also inside a small cone in front of the camera. `2`: anywhere on the screen. |
| `SoftTargetEnemyRange` / `SoftTargetFriendRange` | `45` | The maximum distance in yards. A soft unit farther away is removed. `0` turns the side off. |
| `SoftTargetMatchLocked` | `1` | `1`: a locked target is the soft unit when it qualifies. `2`: a loose target that your spell set also counts. `0`: the soft unit is always the best unit. |
| `SoftTargetWithLocked` | `1` | `0`: no soft enemy and no soft friend while you have a target. `1`: they are picked also while you have a target. `2`: the same, and your attacked target can also be the soft enemy. |
| `TargetPriorityCombatLock` | `1` | `1`: while you attack, an enemy that is in combat counts for more. `2`: only an enemy in combat that attacks. |
| `TargetPriorityCombatLockContextualRelaxation` | `1` | `1`: enemies in combat count for more only when one of them is in front of the camera. `0`: always. |
| `TargetPriorityPvp` | `1` | In a duel, in free-for-all PvP, or on a battleground: `1` PvP players and bosses count for more, `2` also every unit that is flagged for PvP, `3` PvP players only, `0` no unit. |
| `SoftTargetForce` | `1` | `1`: with no locked target, your target is set to `"softenemy"`. `2`: the same with `"softfriend"`. `0`: soft targeting sets no target. |
| `TargetAutoEnemy` | `1` | `1`: your harmful spell that lands on `"softenemy"` makes it your loose target. `0`: it does not. This setting is saved for each character. |
| `TargetAutoFriend` | `0` | The same, for your helpful spell on `"softfriend"`. This setting is saved for each character. |
| `TargetEnemyAttacker` | `1` | `1`: a unit becomes your target when its melee attack hits you, or when it starts to cast a spell at you and cannot help you. This occurs when you have no target or one that the game set. `0`: being attacked never sets your target. While you attack, a running attack does not move to it. This setting is saved for each character. |
| `TargetAutoLock` | `1` | `1`: a target that the game sets (`TargetEnemyAttacker`, `C_PlayerInteractionManager.InteractUnit` on a unit token) is locked. `0`: it is loose. This setting is saved for each character. |

**The circles.** A soft circle shows under `"softenemy"`, under
`"softfriend"` and under a `"softinteract"` unit. The soft circle is an
even ring over a filled disc. It is smaller and fainter than the circle
under your target, and its color is paler. When a soft unit is also your
target, the unit shows only one circle. A loose target, for example the
forced target, shows the soft circle. A locked target shows the target
circle. `ObjectSelectionCircle` `0` hides the soft circles with the target
circle. A soft unit and a loose target do not light up. The model of a
locked target lights up, the same as when the mouse is over a model.

**The names.** The names of `"softenemy"`, `"softfriend"` and a
`"softinteract"` unit show above the unit, the same as the name of your
target. When the `UnitName` cvars
hide the names of other units, the soft unit names also show. When a soft
unit has a nameplate, the nameplate shows and the name does not, the same as
for your target.

**The icons.** When `SoftTargetIconEnemy` is `1`, an icon shows above the
name of `"softenemy"`. When `SoftTargetIconFriend` is `1`, an icon shows
above the name of `"softfriend"`. The icon is the cursor image that the
mouse shows over the unit. It has the same place and the same size as the
[soft interact icon](#soft-interact-softinteract--anyinteract). A unit
gets one icon, also when it is more than one soft unit.
When the mouse shows only the normal pointer over the unit, for example
over a party member, the icon is low priority. A low-priority icon shows
only when `SoftTargetLowPriorityIcons` is `1`.

| cvar | default | values |
|---|---|---|
| `SoftTargetIconEnemy` | `0` | `1` shows the icon over `"softenemy"`, `0` hides it. |
| `SoftTargetIconFriend` | `0` | `1` shows the icon over `"softfriend"`, `0` hides it. |
| `SoftTargetLowPriorityIcons` | `0` | `1` shows the normal pointer as the icon, `0` shows no icon for it. This applies to all soft-target icons. |

When a picked unit changes,
[`PLAYER_SOFT_ENEMY_CHANGED` or `PLAYER_SOFT_FRIEND_CHANGED`](Events.md#player_soft_enemy_changed--player_soft_friend_changed-events)
fires.

```
/dump UnitName("softenemy"), UnitName("anyenemy"), UnitName("softfriend")
```

## `IsTargetLoose()`

Returns `true` when your target is loose, and `false` when it is locked.
See [Soft enemy and soft friend](#soft-enemy-and-soft-friend-softenemy--softfriend--anyenemy--anyfriend).

- The forced target of `SoftTargetForce` is loose. It is hidden from
  `"target"`, so `UnitExists("target")` is `false` for it.
- A spell that makes its unit your target (`TargetAutoEnemy`,
  `TargetAutoFriend`) makes a loose target.
- The Interact Key (`C_PlayerInteractionManager.InteractUnit` with
  `"anyinteract"`) makes a loose target.
- A target that you choose is locked.
- With no target, the result is `false`.

```lua
if UnitExists("target") and IsTargetLoose() then
    print("soft targeting picked", UnitName("target"))
end
```
