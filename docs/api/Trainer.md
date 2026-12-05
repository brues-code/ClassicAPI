# Trainer

## `GetTrainerServiceItemLink(index)`

Returns the link to the item that the recipe in row `index` of the trainer
window makes. Only a profession trainer gives a link. For other trainers,
for a header row, for a recipe that makes no item, and for an index outside
the list, the function returns nil.

The function also returns nil if the item is not in the item cache. When
you select a row, the trainer window gets the data for the item of that row.

```lua
-- at a profession trainer
local link = GetTrainerServiceItemLink(GetTrainerSelectionIndex())
if link then
    print(link)
end
```
