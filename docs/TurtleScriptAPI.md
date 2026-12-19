# Lottery and minigame globals — `C:\WoW\Octo\WoW.exe`

Two batches of Lua globals that the 1.12.1 client registers. Same extraction
methodology as [`BlizzardScriptAPI.md`](BlizzardScriptAPI.md): the functions
sit in two `{name, func}` tables in `.data` that the same loop pattern walks at
startup.

**These are stock 1.12.1, not Turtle additions.** An earlier version of this
file said they were Turtle additions. A byte comparison on 2026-12-18 showed
that their code (`0x4C4210`–`0x4C4E30`) and the lottery table (`0x8481B8`) are
identical in stock 1.12.1 (`C:\WoW\WoW 1.12.1 Tiny\origWoW.exe`).
`RegisterScriptFunctions` (`0x490250`) calls both registrars in both clients
(`0x490373`, `0x490379`). See `docs/notes/lua-vm-swap.md` section 13.

* The lottery batch is a vendor / drawing / past-results surface.
* The minigame batch is a 3-function "type / move / state" surface.

## Lottery `[table 0x008481B8 — registered @ 0x004C473F]` — 12

```
  0: 0x004C4210  CloseLottery
  1: 0x004C4220  GetLastLotteryNumbers
  2: 0x004C4290  SubmitNumbers
  3: 0x004C43D0  IsVendorActive
  4: 0x004C4400  BuyRandomPicks
  5: 0x004C44B0  GetNumLotteryPrizes
  6: 0x004C44E0  GetLotteryPrizeInfo
  7: 0x004C45D0  GetJackpotAmount
  8: 0x004C45F0  GetMoneyPrizes
  9: 0x004C4630  GetNextDrawTime
 10: 0x004C4660  GetNumPastDrawResults
 11: 0x004C4690  GetPastDrawResult
```

## Minigame `[table 0x0084838C — registered @ 0x004C4E1F]` — 3

```
  0: 0x004C4D50  GetMinigameType
  1: 0x004C4D80  MakeMinigameMove
  2: 0x004C4DF0  GetMinigameState
```

## Notes

* Both batches register from the same code region (`0x004C4xxx`).
* No matching frame method tables — these are pure Lua globals.
* What the server does with them depends on the server.
