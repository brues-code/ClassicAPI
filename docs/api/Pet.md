# Pet

## `IsPetAttackAction(index)`

Returns true if the pet bar slot holds the Attack command. Otherwise it
returns false. The index is 1 to 10. If you have no pet, it returns false.

`IsPetAttackActive(index)` also needs the pet to attack now.
`IsPetAttackAction` does not.

```lua
for i = 1, NUM_PET_ACTION_SLOTS do
    if IsPetAttackAction(i) then
        print("Attack is in slot", i)
    end
end
```

## `IsAtStableMaster()`

Returns true while the stable window is open. Otherwise it returns false.

```lua
if IsAtStableMaster() then
    print("Stable slots:", GetNumStableSlots())
end
```
