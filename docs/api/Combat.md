# Combat

## `InCombatLockdown()`

Always returns `false`. Combat lockdown gates secure-frame UI
manipulation, and there is no secure-frame system here — there's nothing
to lock down. This function is a no-op stub, so addons that call it don't
error on a missing global.

For "is the player actually in combat?", use `UnitAffectingCombat("player")`,
which the engine ships.

```lua
if not InCombatLockdown() then
    -- always runs: InCombatLockdown() always returns false
end

if UnitAffectingCombat("player") then
    -- this is the real check
end
```

## `StartAttack([target])`

Starts your melee auto-attack. The `AttackTarget()` global turns the attack on
or off with each call. `StartAttack` only starts it — a call while you attack
your current target does not toggle the attack off. So a `/startattack` macro
can use it safely.

With no argument, it attacks your current target. With a unit token (`"target"`,
`"focus"`, `"party1"`), it attacks that unit. A name or an unknown token uses the
current target instead.

When you have no target, it attacks `"softenemy"` and your target stays
empty. `AttackTarget()` does the same. If there is no soft enemy, the nearest
enemy becomes your target and you attack it. See
[Soft enemy and soft friend](Targeting.md#soft-enemy-and-soft-friend-softenemy--softfriend--anyenemy--anyfriend).

```lua
StartAttack()            -- attack the current target; never cancels an attack
StartAttack("focus")     -- attack your focus unit
```

## `StopAttack()`

Stops your melee auto-attack. If you are not attacking, the call does nothing.

Both functions also exist as slash commands: `/startattack [target]` and
`/stopattack`. The commands accept the same `[conditions]` that `/focus`
accepts, and each client language has its own command names next to the
English ones (for example `/angriffstart` and `/angriffstop` on a German
client).

```
/startattack
/startattack focus
/startattack [harm] target
/stopattack
```

## `stopAutoAttackOnTargetChange`

A setting for your attacks when you change target. At `0` (the default),
melee auto-attack continues on the new target if you can attack it. At `1`,
a target change stops melee auto-attack, Auto Shot and wand shots. Each
character has its own value.

```
/console stopAutoAttackOnTargetChange 1
```
