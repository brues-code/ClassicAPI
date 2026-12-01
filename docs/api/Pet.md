# Pet

## `IsPetAttackAction(index)`

Returns true if the pet bar slot holds the Attack command. Otherwise it
returns false. The index is 1 to 18. If you have no pet, it returns false.

`IsPetAttackActive(index)` also needs the pet to attack now.
`IsPetAttackAction` does not.

```lua
for i = 1, NUM_PET_ACTION_SLOTS do
    if IsPetAttackAction(i) then
        print("Attack is in slot", i)
    end
end
```

## `GetPetActionSlotUsable(index)`

Returns true if your pet can use the action in a pet action slot now.
Otherwise it returns false. The index is 1 to 18.

- For a spell, the pet must be able to act and must have enough power for
  the cost.
- For a command, a reaction or an empty slot, the pet must be able to act.
- If you have no pet, or the index is not 1 to 18, it returns true.

The pet cannot act while it is stunned, fleeing or confused, or while you
are charmed.

```lua
for i = 1, NUM_PET_ACTION_SLOTS do
    if not GetPetActionSlotUsable(i) then
        print("Pet action", i, "cannot be used now")
    end
end
```

## `C_ActionBar.GetPetActionInfo(index)`

Returns what a pet action slot holds. The values and their order are the
same as `GetPetActionInfo` in the modern client. The global
`GetPetActionInfo` keeps its own values for the pet bar.

The index is 1 to 18. If you have no pet, the slot is empty, or the index is
not 1 to 18, it returns nothing.

| Value | Spell | Command or reaction |
|---|---|---|
| `name` | The spell name | The name of its global string, for example `PET_ACTION_ATTACK` |
| `texture` | The icon path | The name of its global string, for example `PET_ATTACK_TEXTURE` |
| `isToken` | `nil` | `1` |
| `isActive` | `false` | `true` for the current command or reaction |
| `autoCastAllowed` | `true` if the spell can autocast | `false` |
| `autoCastEnabled` | `true` if the spell autocasts | `false` |
| `spellID` | The spell ID | `nil` |
| `checksRange` | `true` if the spell can be cast at the target | `false` |
| `inRange` | `true` if the target is in range of the pet | `false` |

The target is the same unit that a pet action without a unit uses: your
target, or your soft target when you have no target. For the Attack
command, `isActive` is `true` while your pet attacks.

```lua
local name, texture, isToken, isActive = C_ActionBar.GetPetActionInfo(1)
if isToken then
    name = _G[name]
end
print(name, texture, isActive)
```

## `IsAtStableMaster()`

Returns true while the stable window is open. Otherwise it returns false.

```lua
if IsAtStableMaster() then
    print("Stable slots:", GetNumStableSlots())
end
```

## `C_StableInfo.GetStablePetInfo(index)`

Returns a `PetInfo` table for a stable slot. `index` `0` is your summoned
pet, and `1` and up are your stabled pets. For an empty slot, or a pet
whose data is not loaded yet, it returns nil.

| Field | Value |
|-------|-------|
| `icon`, `name`, `level`, `familyName`, `loyaltyName` | The values of `GetStablePetInfo(index)`. |
| `slotID` | `index`. |
| `specialization`, `type` | `""`. |
| `petAbilities`, `specAbilities` | `{}`. |
| `isFavorite`, `isExotic` | `false`. |
| `uiModelSceneID` | `718`. |
| `displayID`, `petNumber`, `creatureID`, `specID`, `loyaltyLevel`, `happinessLevel`, `experience`, `experienceNeeded` | `0`. |

```lua
for i = 1, GetNumStableSlots() do
    local info = C_StableInfo.GetStablePetInfo(i)
    if info then
        print(i, info.name, info.level, info.familyName)
    end
end
```
