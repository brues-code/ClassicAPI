# DeathInfo

## `C_DeathInfo.GetSelfResurrectOptions()`

```
options = C_DeathInfo.GetSelfResurrectOptions()
```

Returns an array of the ways that the dead player can resurrect themselves.
Each entry is a `SelfResurrectOption` table:

| Field | Type | Description |
|---|---|---|
| `name` | string | The name of the spell or the item. |
| `optionType` | number | `Enum.SelfResurrectOptionType.Spell` (0) or `Enum.SelfResurrectOptionType.Item` (1). |
| `id` | number | The spell ID or the item ID. |
| `canUse` | boolean | Always `true`. |
| `isLimited` | boolean | Always `false`. |
| `priority` | number | Always `0`. |

The array has one entry at most. A self-resurrection spell, such as
Soulstone Resurrection or Reincarnation, comes before an item. The array is
empty when the player is alive or a ghost, or has no option. The function
returns nothing before the player enters the world.

```lua
local options = C_DeathInfo.GetSelfResurrectOptions()
if options and options[1] then
    print("You can resurrect with", options[1].name)
end
```

[`SELF_RES_SPELL_CHANGED`](Events.md#self_res_spell_changed-event) fires when the
self-resurrection spell changes.

## `C_DeathInfo.UseSelfResurrectOption(optionType, id)`

Resurrects the dead player with an option from
[`C_DeathInfo.GetSelfResurrectOptions`](#c_deathinfogetselfresurrectoptions).
`optionType` and `id` must match an entry that it returns now. If they do
not match, the call does nothing. An item option uses the item, and this
stops a spell cast in progress.

```lua
local options = C_DeathInfo.GetSelfResurrectOptions()
local option = options and options[1]
if option then
    C_DeathInfo.UseSelfResurrectOption(option.optionType, option.id)
end
```
