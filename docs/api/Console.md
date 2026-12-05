# Console

The developer console is the overlay you open with `~`. The key works when the
client is started with `-console`, or after
[`/console enable`](#enable-console-command). These functions run commands in
it, write to it, and read its state.

## `ConsoleExec(command)`

Runs a console command line, the same way typing it into the console does.

```lua
ConsoleExec("ExportDBCFiles")
ConsoleExec("gxRestart")
```

Every command [`ConsoleGetAllCommands`](#consolegetallcommands) lists can be run
this way, so anything the console can do is now reachable from Lua. The command
is added to the console's history, and an unknown command writes
`Unknown command` to the console rather than raising.

The console's own `set` command is **not** the same as `SetCVar`. It writes any
cvar, including one `SetCVar` refuses as read-only and one no Lua function can
read. `ConsoleExec("set …")` is therefore a way around the limits every other
cvar function keeps, and it changes settings that persist. Prefer `SetCVar`
unless you specifically want the console's behaviour.

Works whether or not the console is open, and whether or not `-console` was
used.

## `ConsoleAddMessage(message)`

Writes a line of text to the console. An empty string writes nothing. An
argument that is not a string raises an error.

```lua
ConsoleAddMessage("Hello from Lua")
```

## `ConsoleEcho(message [, colorType])`

Writes one line to the console. `colorType` is 0 to 8 and picks the colour, as
[`ConsoleGetColorFromType`](#consolegetcolorfromtypecolortype) describes;
it defaults to 0, white.

```lua
ConsoleEcho("something happened")
ConsoleEcho("something went wrong", 3)   -- red
```

The line is kept whether or not the console is open, so it is there when you
next open it.

## `ConsolePrintAllMatchingCommands(prefix)`

Writes every command whose name begins with `prefix` to the console, the way its
own completion lists candidates. The match ignores case. An empty prefix prints
nothing; use [`ConsoleGetAllCommands`](#consolegetallcommands) to get everything.

## `ConsoleIsActive()`

Returns whether the console is open right now. Always `false` while the console
is off (no `-console` and no `/console enable`), because the key that opens it
does nothing then.

## `ConsoleGetColorFromType(colorType)`

Returns `r, g, b, a` for one of the console's nine line colours, each 0 to 1, or
`nil` outside that range.

| Type | Colour | | Type | Colour |
|---|---|---|---|---|
| 0 | white | | 5 | white |
| 1 | white | | 6 | white |
| 2 | grey | | 7 | white, half alpha |
| 3 | red | | 8 | black |
| 4 | yellow | | | |

## `ConsoleGetFontHeight()`

Returns the console's text height as a fraction of the screen height. The
default is `0.02`.

There is no matching setter. The font is built once while the client starts, and
rebuilding it afterwards leaves every line already in the console pointing at a
font that no longer exists.

## `SetConsoleKey(keyCode)`

Sets the key that opens and closes the console.

`keyCode` is the client's own numeric key code, not a key name — the console
compares raw key codes and nothing in it reads names. The key still only works
when the console is on: the client was started with `-console`, or
`/console enable` was used.

## `CalculateStringEditDistance(a, b)`

Returns how many single-character insertions, deletions or substitutions turn
one string into the other. The console uses it to suggest a command when one is
mistyped.

```lua
CalculateStringEditDistance("kitten", "sitting")   -- 3
CalculateStringEditDistance("help", "hepl")        -- 2
```

Returns `nil` if the shorter string is 256 characters or longer.

## `ConsoleGetAllCommands()`

Returns a list of every console command and console variable the client has,
each as a table:

| Field | Type | Meaning |
|-------|------|---------|
| `command` | string | the name you type in the console |
| `help` | string | the description, or `""` when it has none |
| `category` | number | an `Enum.ConsoleCategory` value |
| `commandType` | number | an `Enum.ConsoleCommandType` value |
| `scriptContents` | string | always `""` |
| `scriptParameters` | string | always `""` |

```lua
for _, info in ipairs(ConsoleGetAllCommands()) do
    if info.commandType == Enum.ConsoleCommandType.Cvar then
        print(info.command, GetCVar(info.command))
    end
end
```

Console variables are included, and most of them carry no description, so
`help` is often `""` for them. Console macros and scripts do not exist on this
client, so `commandType` is only ever `Cvar` or `Command`, and the two script
fields are always empty.

`Enum.ConsoleCategory` holds `Debug` 0, `Graphics` 1, `Console` 2, `Combat` 3,
`Game` 4, `Default` 5, `Net` 6, `Sound` 7, `Gm` 8, `Reveal` 9 and `None` 10.
Every command reports one of `Debug` through `Gm`.
`Enum.ConsoleCommandType` holds `Cvar` 0, `Command` 1, `Macro` 2 and
`Script` 3.

The list is live: a command added while the game runs, such as one of the export
commands below, appears in the next call.

## `enable` (console command)

Turns the console on, the same as starting the client with `-console`. Type it
in the chat box:

```
/console enable
```

The command does not open the console. After it, the `~` key opens and closes
the console until the client exits. The command then removes itself, so it is
not in [`ConsoleGetAllCommands`](#consolegetallcommands) anymore. When the
client is started with `-console`, the command does not exist.

## `ExportInterfaceFiles art|code` (console command)

A **developer-console command** (not a Lua function) — type it into the
`~` console, which is available when the client is launched with
`-console` or after [`/console enable`](#enable-console-command). It extracts Blizzard's stock UI files out of the game's MPQ
archives onto disk. Useful for reading the FrameXML / GlueXML source you're
backporting addons against, or pulling out the default art.

- `ExportInterfaceFiles code` — writes `.lua` / `.xml` / `.toc` /
  `.xsd` files to `BlizzardInterfaceCode\…`
- `ExportInterfaceFiles art` — writes `.blp` / `.tga` files to
  `BlizzardInterfaceArt\…`

Files are written relative to the client's working directory (next to
`WoW.exe`), preserving their `Interface\…` subtree under the
destination folder — e.g. `Interface\FrameXML\FrameXML.toc` becomes
`BlizzardInterfaceCode\FrameXML\FrameXML.toc`. On completion the command
prints a `wrote N file(s)` line back to the console.

```
> ExportInterfaceFiles code
ExportInterfaceFiles: wrote 1234 code file(s) to BlizzardInterfaceCode\
```

Notes:

- It enumerates the mounted MPQs' `(listfile)`, so it surfaces whatever
  the archives actually ship — including Blizzard's own UI addons under
  `Interface\AddOns\Blizzard_*` (AuctionUI, TalentUI, TradeSkillUI,
  etc.), which are part of the stock UI source. Files present in
  multiple archives (base + patches) are written once.
- Your own loose, on-disk addons are *not* exported — they aren't in
  any archive's listfile, so they're never enumerated.
- It runs synchronously and briefly freezes the client while it walks
  `Interface\` — expected for a one-shot extraction.

## `ExportDBCFiles` (console command)

A ClassicAPI-original companion to `ExportInterfaceFiles` that dumps
every `.dbc` table the client loads to `DBFilesClient\` under the working
directory (next to `WoW.exe`). No subcommand — there's only one thing to
export.

```
> ExportDBCFiles
ExportDBCFiles: wrote 155 .dbc file(s) to DBFilesClient\
```

The export is complete. It writes two groups of files:

1. Every table that the client loads. This includes about 18 tables that
   the MPQ `(listfile)` does not list (mostly cosmetic animation, sound,
   and lookup DBCs).
2. Every file under `DBFilesClient\` in the MPQ `(listfile)`. This includes
   files that the client does not load (for example, `wowerror_strings.dbc`).

Each file is written one time (names are compared case-insensitively). Use
the dump to examine DBC schemas and values without an MPQ extraction tool.

## `ExportSoundFiles [subpath]` (console command)

A ClassicAPI-original companion that dumps the client's sound files out
of the MPQ archives to `BlizzardSound\` under the working directory
(next to `WoW.exe`). Every sound the client can play lives under one
`Sound\` root, and the export preserves that subtree — e.g.
`Sound\Creature\Ragnaros\RagnarosAggro01.wav` becomes
`BlizzardSound\Creature\Ragnaros\RagnarosAggro01.wav`.

```
> ExportSoundFiles Creature\Ragnaros
ExportSoundFiles: wrote 27 file(s) under Sound\Creature\Ragnaros to BlizzardSound\
```

The optional `subpath` narrows the export to a path prefix under
`Sound\`. It is plain prefix matching, so `Creature\Rag` also catches
`Creature\Ragnaros`. Use it: the whole tree is roughly a gigabyte, and
the command runs synchronously, freezing the client until it finishes.
Bare `ExportSoundFiles` exports everything.

Notes:

- Every file under `Sound\` is exported, whatever its extension. The
  tree is entirely audio (`.wav`, `.mp3`, `.ogg`), and a few files are
  named inconsistently, so filtering by extension would only hide them.
- The export covers every sound the client can play, not only the ones
  its archives index: several hundred files it ships are named by no
  index at all, and the client's own sound table supplies them instead.
  That table also names files this build does not ship (sounds
  belonging to later content); those are skipped, so the written count
  lands under the number of names.
- A narrowed export writes into the same layout a full one would, so
  running it repeatedly with different subpaths builds up one tree.
- The destination is `BlizzardSound\`, deliberately not `Sound\`. The
  client prefers a loose file over the archived copy of the same path,
  so exporting into `Sound\` would shadow the archives with a gigabyte
  of duplicates that get re-indexed at every launch.

## `pitchLimit degrees` (console command)

Sets how far the camera can tilt up and down. The limit is in degrees and
applies in both directions. The default limit is 89 degrees.

```
> pitchLimit 60
```

The command does not validate the value. A bare `pitchLimit` sets the limit
to 0, which holds the camera level. The limit stays until you change it or
restart the client.

## `AppendLogToFile [filename] [numLines]` (console command)

Writes the console output to a text file. This is a ClassicAPI extension.

- `filename` is relative to the client's working directory (next to
  `WoW.exe`). The default is `ConsoleLogs\Log<Timestamp>.txt`. The command
  makes missing folders. If the file exists, the command adds the lines to
  the end of it.
- `numLines` limits the output to the most recent lines. Without it, the
  command writes all lines.

The file has the oldest line first. The line that you type at the time is
not part of the output.

```
> AppendLogToFile
AppendLogToFile: wrote 212 line(s) to ConsoleLogs\Log20261019_143022.txt
```

## Tab completion in the console

The console has three Tab functions:

- **Tab** on a command name completes the name. Press Tab again for the
  next match. Press Shift+Tab for the previous match.
- **Tab** after `set`, `cvar_reset` or `cvar_default` completes the CVar
  name. Matches cycle in alphabetical order, the same as for command names.
  This is a ClassicAPI extension.
- **Ctrl+Tab** lists every command whose name contains the typed text, in
  alphabetical order. Case is not important. After `set`, `cvar_reset` or
  `cvar_default`, it lists the CVar names that start with the typed text.
