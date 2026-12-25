# Sound

Every sound the client plays comes from one table of sound entries. Each
entry has an id — a **SoundKitID** — and one or more audio files. The same
ids the modern client uses are the ids here, so `8959` is the raid warning
in both.

To see the file paths, extract them with the
[`ExportSoundFiles`](Console.md#exportsoundfiles-subpath-console-command) console
command.

## `PlaySound(soundKitID)` / `PlaySound(soundName)`

Plays a sound.

- Give a **number** and it plays that SoundKitID. It returns
  `willPlay, soundHandle`.
- Give a **string** and it plays the sound entry with that name, exactly as
  before. It returns nothing.

```lua
PlaySound(8959)                  -- true, 394043692
PlaySound("igMainMenuOpen")      -- plays, returns nothing
```

The id is the only thing added here. For a channel, or to be told when the
sound ends, use `C_Sound.PlaySound` below.

## `C_Sound.PlaySound(soundKitID [, channel, forceNoDuplicates, runFinishCallback, overridePriority, volumeOverride])`

Plays a SoundKitID, and takes only a number. Returns
`willPlay, soundHandle`.

```lua
local willPlay, handle = C_Sound.PlaySound(8959)
```

`willPlay` is `false` when the sound cannot start. That happens when the
file is muted, when the id names no entry, or when a duplicate is
refused. It is also `false` while the interface loads, and while you
enter or leave the world. `PlaySound` with a sound name is silent at
those times too.

An entry can hold several files. The client picks one of them, with the
same weighting it uses for its own sounds.

| Argument | Meaning |
|---|---|
| `channel` | The volume slider that applies: `"SFX"`, `"Music"`, `"Ambience"` or `"Master"`. Upper and lower case do not matter. Leave it out, or give another value, for `"SFX"`. `"Master"` uses only the master volume. `"Ambience"` uses the sound volume for a SoundKitID. |
| `forceNoDuplicates` | Pass `true` to play nothing while the same file is already playing. An entry with several files can still play a second copy if the client picks a different file. |
| `runFinishCallback` | Pass `true` to get the [`SOUNDKIT_FINISHED`](Events.md#soundkit_finished-event) event when this sound ends. |
| `overridePriority` | Has no effect. |
| `volumeOverride` | Scales the sound's volume. `1` leaves it alone, `0` is silent. Leave it out to play at the sound's own volume. |

## `C_Sound.PlaySoundWithOptions(params)`

The same as `C_Sound.PlaySound`, with the arguments in a table. Returns
`success, soundHandle`.

```lua
local ok, handle = C_Sound.PlaySoundWithOptions({
    soundKitID = 8959,
    volumeOverride = 0.4,
    runFinishCallback = true,
})
```

| Field | Meaning |
|---|---|
| `soundKitID` | The sound to play. |
| `volumeOverride` | Scales the sound's volume. `1` leaves it alone, `0` is silent. Leave it out to play at the sound's own volume. |
| `runFinishCallback` | Pass `true` to get the [`SOUNDKIT_FINISHED`](Events.md#soundkit_finished-event) event when this sound ends. |
| `forceNoDuplicates` | Pass `true` to play nothing while the same file is already playing. |
| `uiSoundSubType` | Accepted and ignored. |
| `overridePriority` | Accepted and ignored. |

## `C_Sound.GetSoundScaledVolume(soundHandle)`

Returns the volume a sound is playing at — its own volume after any
scaling. Returns `nil` once the sound has ended.

```lua
local _, handle = C_Sound.PlaySoundWithOptions({ soundKitID = 8959, volumeOverride = 0.4 })
C_Sound.GetSoundScaledVolume(handle)
```

## `C_Sound.IsPlaying(soundHandle)`

Returns `true` while the sound for that handle is still playing.

```lua
local _, handle = C_Sound.PlaySound(8959)
C_Sound.IsPlaying(handle)   -- true, until the sound ends
```

A handle is only meaningful while its sound plays. After the sound ends
the client can give the same handle value to a later sound, so a handle
you have held for a while can report `true` for a different sound. Read it
soon after you get it.

## `StopSound(soundHandle [, fadeoutTime])`

Stops a sound that one of the play functions on this page started.

```lua
local _, handle = C_Sound.PlaySound(8959)
StopSound(handle)          -- stops at once
StopSound(handle, 1500)    -- fades out over 1.5 seconds
```

`fadeoutTime` is in milliseconds. A fade shorter than 100 ms stops the
sound at once. `StopSound` does nothing when the sound has already ended.
It also does nothing for a sound that the client started itself, such as
music or ambience.

A stopped sound with `runFinishCallback` set sends
[`SOUNDKIT_FINISHED`](Events.md#soundkit_finished-event) when it ends.

## `PlaySoundFile(file [, channel])`

Plays an audio file by its path. Returns `willPlay, soundHandle`.

```lua
local willPlay, handle = PlaySoundFile("Sound\\Interface\\RaidWarning.wav", "Master")
```

`channel` takes the same values as in
[`C_Sound.PlaySound`](#c_soundplaysoundsoundkitid--channel-forcenoduplicates-runfinishcallback-overridepriority-volumeoverride).
For a file, `"Ambience"` uses the ambience volume.

The client limits how many files can play at the same time. When the limit
is reached, `PlaySoundFile` returns `false`. A file holds its place until it
ends. A file that fades out still holds its place. Give the handle to
[`StopSound`](#stopsoundsoundhandle--fadeouttime) to stop the file before it ends.

## `C_Sound.PlayItemSound(soundType, item)`

Plays the noise an item makes when you handle it, without doing the action.

```lua
C_Sound.PlayItemSound(Enum.ItemSoundType.Pickup, { bagID = 0, slotIndex = 1 })
C_Sound.PlayItemSound(Enum.ItemSoundType.Drop, { equipmentSlotIndex = 1 })
```

`soundType` is an `Enum.ItemSoundType` value:

| Value | Field |
|---|---|
| 0 | `Pickup` |
| 1 | `Drop` |
| 2 | `Use` |
| 3 | `Close` |

`item` is an item location — `{ bagID = B, slotIndex = S }` or
`{ equipmentSlotIndex = N }`. It also takes the other forms this
documentation's item functions accept: an item GUID string, an itemID, an
item link, or the name of an item you carry.

All four types are passed through to the client, which looks the sound up
in its own item-sound data. With the data a stock client ships, only
`Pickup` and `Drop` produce a sound: items are grouped into sound groups,
and every group a real item belongs to fills in those two while leaving
`Use` and `Close` empty. Those two are accepted and play nothing.

A server that fills in the missing entries gets them for free — nothing
here limits the type, so `Use` and `Close` start playing as soon as the
data defines them.

The sound comes from the item's **display**, so items that look alike
sound alike. A sword sounds like metal and a robe sounds like cloth,
whatever else differs between them.

Nothing plays, and nothing is raised, when the item cannot be found or
its data has not arrived yet.

## `C_Sound.PlayVocalErrorSound(vocalErrorSoundID)`

Plays your character's spoken complaint for an error — "my bags are full",
"I have no ammo" — in the voice of their race and sex.

```lua
C_Sound.PlayVocalErrorSound(Enum.Vocalerrorsounds.Inventoryfull)
C_Sound.PlayVocalErrorSound(Enum.Vocalerrorsounds.Outofammo)
```

`Enum.Vocalerrorsounds` holds all 68 values, from `Inventoryfull` (0) to
`ExhaustedObsolete` (67). Every one of them has recordings for the
playable races.

Some combinations have no recording for one sex, and a few have none at
all. Those play nothing, and raise nothing.

## `MuteSoundFile(file)` / `UnmuteSoundFile(file)`

Stops a sound file from playing, and lets it play again.

```lua
MuteSoundFile("Sound\\Interface\\RaidWarning.wav")
PlaySound(8959)      -- false: silent
UnmuteSoundFile("Sound\\Interface\\RaidWarning.wav")
PlaySound(8959)      -- true: plays again
```

`file` is the path of the audio file, such as
`"Sound\\Creature\\Ragnaros\\RagnarosAggro01.wav"`. Upper and lower case
do not matter, and you can use `/` in place of `\\`.

A mute applies to the file, so it covers every sound that uses it, whoever
starts it. `MuteSoundFile` returns `true` when the path is now muted.
`UnmuteSoundFile` returns `true` when the path had been muted.

Mutes last until you exit the game. A reload or a logout does not remove
them. The game does not save them. To keep them for the next session, save
your list and apply it again on login.

## `C_Sound.GetRecentSoundFiles()`

Returns the files that played most recently, newest first. Use it to find
the path of a sound you just heard.

```lua
local recent = C_Sound.GetRecentSoundFiles()
-- recent[1] = { file = "Sound\\interface\\RaidWarning.wav",
--               time = 96036833, muted = false }
```

Each entry has three fields:

| Field | Meaning |
|---|---|
| `file` | The path of the audio file. Pass it to `MuteSoundFile`. |
| `time` | When it played, in milliseconds on `GetTime()`'s scale. `GetTime() * 1000 - time` is how long ago. |
| `muted` | `true` when the file is muted. |

The list holds the last 64 **different** files. A file that plays again
moves to the front instead of taking a second place, so a repeating
footstep cannot push the rest out.

Muted files stay in the list, marked `muted = true`, so you can still find
one to un-mute.

The list covers every sound the client plays, not only the ones you start.
Opening a bag or taking a step puts a file in it.
