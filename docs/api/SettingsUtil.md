# SettingsUtil

## `C_SettingsUtil.OpenSettingsPanel([openToCategoryID [, scrollToElementName]])`

Opens the Settings window. With a category ID, the window shows that
category. With `scrollToElementName` too, the list of settings scrolls to
the setting of that name. `Settings.OpenToCategory` calls this function.

The function fires `SETTINGS_PANEL_OPEN` with its two arguments, and the
window opens on that event. A category ID is the number that the category
gets, or the value that an addon puts in the `ID` field of the category.
Many addons set `ID` to the name of the category. Then the name opens the
category.

## `C_SettingsUtil.NotifySettingsLoaded()`

Fires `SETTINGS_LOADED`. The Settings window calls this function one time,
after `VARIABLES_LOADED` and `PLAYER_ENTERING_WORLD`. At that time, every
function that addons gave to `SettingsRegistrar:AddRegistrant` has run.
