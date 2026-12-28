# Bundled addon: !!!ClassicAPI

`!!!ClassicAPI` is a Lua library inside the DLL. It contains Blizzard helpers
that are Lua code, not engine functions, but that modern addons expect to find
as globals. You do not install it. The source is in
[`src/embed/AddOns/!!!ClassicAPI/`](../src/embed/AddOns/!!!ClassicAPI/).

## What it contains

| Group | Examples |
|---|---|
| Events and callbacks | `CallbackRegistryMixin`, `EventRegistry`, `Event.RegisterCallback`, `Event.RegisterUnitCallback`, `EventUtil.ContinueOnAddOnLoaded` |
| Data | `TableUtil` (`tCompare`, `MergeTable`, `SafePack`), `EnumUtil`, `DataProvider`, `CircularBuffer`, `Item`, `ItemLocation` |
| Text, numbers and colors | `StringUtil`, `FormattingUtil` (`GetMoneyString`, `FormatLargeNumber`), `MathUtil` (`Lerp`, `Clamp`, `CreateCounter`), `ColorMixin`, `CreateColor` |
| Frames and layout | `FrameUtil`, `AnchorUtil`, `GridLayoutUtil`, and the templates `VerticalLayoutFrame`, `HorizontalLayoutFrame`, `ResizeLayoutFrame`, `GridLayoutFrame` and `StaticGridLayoutFrame` |
| Animation | `EasingUtil`, `ScriptAnimationUtil`, `Interpolator` |
| Settings window | `Settings`, `SettingsPanel`, and the `InterfaceOptions_AddCategory` functions |
| Addon list | `AddonList`. `/addons` and the AddOn List button of the Settings window open it. |
| Slash commands | The [commands with conditions](api/Macros.md#more-commands-with-conditions), and `SecureCmdOptionParse`, which reads `[conditions]` and `@unit` for them. |

## It is always on

Other addons and the DLL use the fixes in this library, so you cannot turn it
off. It is not in the AddOns list on the character screen.

For an addon, it is a normal addon in most ways:

- `ADDON_LOADED` fires for it.
- `IsAddOnLoaded("!!!ClassicAPI")` and `GetAddOnInfo("!!!ClassicAPI")` work.
- An addon can have `## Dependencies: !!!ClassicAPI` in its TOC file.
- `GetNumAddOns()` and `GetAddOnInfo(index)` do not include it.

## Edit it without a DLL build

1. Copy the addon folder to `Interface/AddOns/`.
2. Add an empty file with the name `.classicapi-dev` to that folder.

The game then reads the Lua files from your copy. Without this file, the game
uses the copy with the newer `## Version:`. Your copy is also hidden and always
on.
