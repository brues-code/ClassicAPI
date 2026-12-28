# Glue

Backports of two `C_Glue` session helpers. `C_Glue` is registered on the glue
(login / character-select) Lua state; `IsOnGlueScreen` is *also* registered
in-game, so code that runs in either environment can branch on it. Neither
needs an engine flag — both answers fall out of which glue boot / Lua state
is asking.

## `C_Glue.IsFirstLoadThisSession()`

Returns `true` only while the **first** glue screen since the process
launched is showing, `false` on every later return to the glue screen. Login
↔ character-select transitions stay within the first glue session (they never
enter the world), so it stays `true` across them — it flips `false` only once
you've entered the world and logged back out. Glue state only.

```lua
if C_Glue.IsFirstLoadThisSession() then
    -- one-time-per-launch startup (intro cinematic, news, …)
end
```

Backed by a process-static count of glue boots (the glue script-registration
pass fires once per boot: initial launch + each world→glue logout); boot 1 is
the first load.

## `C_Glue.IsOnGlueScreen()`

Returns `true` when a GlueXML screen is showing (login or character select —
no character in the world), `false` in the world. Registered on **both** Lua
states, so it's callable from glue and in-game code alike. The two states are
mutually exclusive (the glue state exists only when no character is in the
world), so the answer is fixed per state — `true` from the glue registration,
`false` from the in-game one.

```lua
if C_Glue.IsOnGlueScreen() then
    -- at login / character select
end
```

## Other functions on the login screens

GlueXML code can also use these functions. The
[API site](https://brues-code.github.io/ClassicAPI/) shows for each system if
it works on the login screens.

| Group | Functions |
|---|---|
| [Character order](CharacterList.md) | `SaveCharacterOrder` |
| [Cvars](CVar.md) | `GetCVar`, `SetCVar`, `RegisterCVar`, `GetCVarDefault`, `C_CVar.GetCVarBool`, `C_CVar.SetTempCVar`, `C_CVar.RemoveTempCVar`. The game and the login screens use the same cvars. |
| [Input](Input.md#getcursordelta) | `GetCursorDelta` |
| [Login](Login.md) | The `C_Login` functions. |
| [State](State.md#isloggedin) | `IsLoggedIn`. It returns `false` on the login screens. |
| Script | `RunScript(text)` runs a string of Lua code. |
