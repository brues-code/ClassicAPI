# Chat

## `GetCurrentChatEvent()`

Returns the name and the arguments of the `CHAT_MSG_*` event that is being
handled now. It returns nothing when you call it outside a chat event.
This is a ClassicAPI extension.

```lua
event, arg1, arg2, ..., arg12 = GetCurrentChatEvent()
```

The values are the values that the event gave to its handlers, in the same
order: the event name, `arg1` to `arg10`, then the line ID (`arg11`) and the
sender GUID (`arg12`) (see
[`CHAT_MSG_*` arguments](Events.md#chat_msg_-arguments-lineid-arg11-and-guid-arg12)).

Use it when the `event` and `arg1` to `arg12` globals are not reliable. Other
handlers and hooks can change these globals before your code reads them. This
function always gives the values of the event that is in progress.

```lua
local orig = ChatFrame_OnEvent
function ChatFrame_OnEvent(event)
    local name, text, sender = GetCurrentChatEvent()
    if name then
        -- name, text and sender are the real values, even if a hook changed arg1/arg2
    end
    return orig(event)
end
```

If a chat event handler causes another chat event, the function gives the
inner event while that handler runs. When the inner handler returns, it gives
the outer event again.

## `GetCurrentChatGUID()`

Returns the sender's GUID for the `CHAT_MSG_*` event that is being handled
now, or `nil`. It gives the same sender as the event's `arg12` (see
[`CHAT_MSG_*` arguments](Events.md#chat_msg_-arguments-lineid-arg11-and-guid-arg12)),
with `nil` where `arg12` is `""`. It is also `nil` when you call it outside a chat event.

The format is the same as `UnitGUID`: `"0xHHHHHHHHLLLLLLLL"`.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("CHAT_MSG_CHANNEL")
f:SetScript("OnEvent", function()
    local guid = GetCurrentChatGUID()
    if guid then
        local _, class, _, race = GetPlayerInfoByGUID(guid)
        print(string.format("%s: %s [%s %s]", arg2, arg1, class or "?", race or "?"))
    end
end)
```

If a chat event handler causes another chat event, the function gives the
inner event's sender while that handler runs. When the inner handler
returns, it gives the outer event's sender again.

## `SendSystemMessage(message)`

Shows `message` in chat as a system message. Only your client shows the
line. Nothing goes to the server.

The line has the system message color and fires `CHAT_MSG_SYSTEM`, with
`message` as `arg1`. Chat frames and addons that watch system messages see
it as they see a message from the game.

```lua
SendSystemMessage("Raid check complete.")
```

| Argument | Type | Description |
|---|---|---|
| `message` | string | The text of the line. A number is also accepted. |

If `message` is not a string or a number, the function raises the error
`Usage: SendSystemMessage("message")`.

The line cannot show icons. A `|T` or `|A` escape shows as text.

## `IsChatAFK()`

Returns `true` when the player is marked AFK, `false` otherwise. Takes no
arguments.

The value changes as soon as you type `/afk`, and when AFK clears because
you chat or move with the `autoClearAFK` setting on. It also follows the
server: when the server clears AFK (for example, in combat), the value
becomes `false`. Use it to decide whether the next `/afk` sets or clears
the status.

```lua
if IsChatAFK() then
    SendChatMessage("", "AFK") -- clears AFK
end
```

To get the AFK status of another player, use `UnitIsAFK(unit)`.

## `IsChatDND()`

Returns `true` when the player is marked DND, `false` otherwise. Takes no
arguments.

The value changes when the server confirms the `/dnd` command, a short
time after you type it.

```lua
if not IsChatDND() then
    SendChatMessage("Busy", "DND")
end
```

To get the DND status of another player, use `UnitIsDND(unit)`.

## `SetChatColorNameByClass(chatType, colorNameByClass)`

Sets the option that shows sender names in their class color for one chat
type. When the option is on, the chat frame shows the `[Name]` link of each
message of that type in the class color of the sender.

```lua
SetChatColorNameByClass("GUILD", true)
SetChatColorNameByClass("CHANNEL1", true)
```

| Argument | Type | Description |
|---|---|---|
| `chatType` | string | A chat type, for example `"SAY"`, `"GUILD"` or `"WHISPER"`, or a channel from `"CHANNEL1"` to `"CHANNEL10"`. The case of the letters is not important. |
| `colorNameByClass` | boolean | `true` shows the names in class color. `false` shows them in the color of the chat type. |

The option is off for all chat types by default. The client saves the option
with the chat colors of the character. `ResetChatColors()` does not change
the option.

If `chatType` is not a string, the function raises the error
`Usage: SetChatColorNameByClass(chatType, colorNameByClass)`. An unknown
chat type changes nothing.

The chat frame keeps the option in `ChatTypeInfo[chatType].colorNameByClass`.
A name gets a class color only when the client knows the class of the
sender. The function returns no value.

### `UPDATE_CHAT_COLOR_NAME_BY_CLASS` event

Fires when `SetChatColorNameByClass` changes the option of a chat type. It
also fires one time for each chat type when the chat settings load after
login.

| Argument | Type | Description |
|---|---|---|
| `arg1` | string | The chat type. |
| `arg2` | boolean | `true` when names of this chat type show in class color. |

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("UPDATE_CHAT_COLOR_NAME_BY_CLASS")
f:SetScript("OnEvent", function(self, event, chatType, colorNameByClass)
    print(chatType, colorNameByClass)
end)
```

## `C_ChatInfo.SendChatMessage(message [, chatType [, languageID [, target]]])`

Sends a chat message. The arguments are the same as for
`SendChatMessage`, but the language is an ID from `Languages.dbc`, for
example `7` for Common and `1` for Orcish. If `languageID` is nil, you
speak the language of your race. If no language has the ID, the message is
not sent.

```lua
C_ChatInfo.SendChatMessage("Hello", "SAY")
C_ChatInfo.SendChatMessage("Hello", "SAY", 7)
C_ChatInfo.SendChatMessage("Need help?", "WHISPER", nil, "Thrall")
```

## `C_ChatInfo.PerformEmote(emoteName [, targetName [, suppressMoveError]])`

Does the emote, the same as `DoEmote(emoteName, targetName)`. It always
returns `false`, because no emote is restricted. `suppressMoveError` has
no effect, because movement does not stop an emote.

```lua
C_ChatInfo.PerformEmote("WAVE")
C_ChatInfo.PerformEmote("BOW", "target")
```
