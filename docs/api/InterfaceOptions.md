# InterfaceOptions

## `InterfaceOptionsFrame` and addon option panels

Addons add option panels to the Settings window in two ways. Older addons
call `InterfaceOptions_AddCategory(panel)`. Ace3's `AddToBlizOptions` does
this for every Ace3 addon. Newer addons call
`Settings.RegisterCanvasLayoutCategory` and `Settings.RegisterAddOnCategory`.
Both kinds of panel show in the same window, in its AddOns list.

```lua
local panel = CreateFrame("Frame")
panel.name = "MyAddon"                   -- required: the list entry
panel.okay = function(self) end          -- optional: the window commits
panel.cancel = function(self) end        -- optional: the window closes without a commit
panel.default = function(self) end       -- optional: defaults are set
panel.refresh = function(self) end       -- optional: the window opens, or the panel shows
InterfaceOptions_AddCategory(panel)

local sub = CreateFrame("Frame")
sub.name, sub.parent = "Display", "MyAddon"   -- listed under MyAddon
InterfaceOptions_AddCategory(sub)

InterfaceOptionsFrame_OpenToCategory(panel)   -- or the category's name
```

The name of a panel is also the ID of its category. Thus
`Settings.GetCategory("MyAddon")` and `Settings.OpenToCategory("MyAddon")`
find the panel. The `parent` field can name a category that an addon added
through either API. If the parent is not in the list yet, the panel shows at
the top level. The list sorts addon categories by name, so the `position`
argument has no effect.

The window calls the panel functions at these times:

- **Close**, **Apply** and Escape commit. Then `okay` runs on every panel.
- `cancel` runs only when the window closes without a commit. That occurs
  when you click Exit in the dialog about settings that are not applied, or
  when an addon clicks `InterfaceOptionsFrameCancel`.
- **Defaults** opens a dialog. **All Settings** runs `default` on every
  panel. **These Settings** runs `default` on the panel that shows. On a
  client whose dialogs have only two buttons, the dialog has no These
  Settings choice.
- `refresh` runs when the window opens and each time the panel shows.

The Defaults button shows above a list of settings, not above a panel. After
the window closes, the game menu opens. A panel can have its own `OnCommit`,
`OnDefault` or `OnRefresh` method. Then that method runs in place of `okay`,
`default` or `refresh`.

To open the window, click AddOn Options in the game menu (above Key
Bindings). `InterfaceOptionsFrame_Show()` opens or closes the window.
`InterfaceAddOnsList_Update()` builds the list again. The window shows its
Game and AddOns tabs only when both lists have categories.

The names of the earlier Interface Options window are parts of the Settings
window, because addons use these names directly:

| Name | Part of the Settings window |
|------|-----------------------------|
| `InterfaceOptionsFrame` | `SettingsPanel`, the window |
| `InterfaceOptionsFrameAddOns`, `InterfaceOptionsFrameCategories` | The category list. Its `buttons` table is empty. Its `update` field builds the list again. |
| `InterfaceOptionsFrameAddOnsList` | The scroll box of the category list |
| `InterfaceOptionsFrameAddOnsListScrollBar` | The scroll bar of the category list |
| `InterfaceOptionsFramePanelContainer` | The frame that holds the panel. Its `displayedPanel` field is the panel that shows. |
| `InterfaceOptionsFrameOkay` | The Close button |
| `InterfaceOptionsFrameCancel` | A hidden button. A click closes the window without a commit. |
| `InterfaceOptionsFrameDefaults` | A hidden button. A click sets the defaults of the category that shows. |

`INTERFACEOPTIONS_ADDONCATEGORIES` lists the panels that
`InterfaceOptions_AddCategory` added.
