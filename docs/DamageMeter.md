# Damage meter

ClassicAPI contains a backport of the retail damage meter
(`Blizzard_DamageMeter`), with the name `ClassicAPI_DamageMeter`. The DLL
contains the addon, so you do not install it.

## Turn the meter on

1. Open the game menu and click **AddOn Options**.
2. Select the **Advanced** category.
3. Select **Enable Damage Meter**.
4. To clear the meter each time you enter a different instance, also select
   **Auto Reset Damage Meter**.

## Sessions

The meter starts a session for each fight. A fight against a world boss is
one session from the pull to the kill or the wipe, also when you die before
the end. Other fights last while you or a member of your group near you is
in combat. The meter keeps the last 30 sessions. It counts only what your
client sees, so a member of your group that is far away can show less than
the real amount.

## The window

- The menu at the top changes what the window shows, for example damage
  done, healing done, interrupts or deaths.
- The session menu shows the current session, all sessions together
  (**Overall**), or one earlier session.
- Click a row to see the spells of that unit.
- The gear button opens the settings menu. Click **Unlock Window**, then
  drag the window or its corner to move or resize it. The menu also has
  **Create New Window**, the style, the number format and when the window
  shows.

Absorbs and avoidable damage taken are always empty on this client.

## For addon authors

[`C_DamageMeter`](api/DamageMeter.md) gives the same totals to addons.
