# ChatBubbles

## `C_ChatBubbles.GetAllChatBubbles([includeForbidden])`

Returns a 1-based table of the currently-active chat-bubble `Frame`
objects (the speech bubbles above characters who `/say` or `/yell`).
This replaces the old "iterate over `WorldFrame` children and guess
which are bubbles" idiom — we hand you the exact set instead.

```lua
for _, bubble in ipairs(C_ChatBubbles.GetAllChatBubbles()) do
    -- The spoken text lives in the bubble's FontString region.
    for _, region in ipairs({bubble:GetRegions()}) do
        if region.GetText and region:GetText() then
            print(region:GetText())
        end
    end
end
```

The game creates chat bubbles without `CreateFrame` (the same as
default nameplates). The returned frames are real frames with all
methods (`:GetRegions()`, `:IsShown()`, `:GetPoint()`, …). Each one is
the same object that any other addon that touches the bubble sees, so
decorations survive. The spoken-text
FontString is parented to the bubble, so it shows up in
`:GetRegions()`.

`includeForbidden` is accepted for signature parity and ignored —
there are no forbidden frames here, so every active bubble is returned
regardless. Returns an empty table when no bubbles are showing. A
bubble whose owner just despawned can linger for one frame before the
engine prunes it; filter on `bubble:IsShown()` if that matters.
