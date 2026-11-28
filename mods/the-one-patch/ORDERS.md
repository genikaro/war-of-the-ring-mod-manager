# Responsive orders: research and design

**Status: built (`src/orders.c`, `[Game] ResponsiveOrders`) and played in a skirmish on
2026-11-29: orders feel immediate, and the game starts and plays without trouble. Not measured
yet (`[Debug] LogOrders`); saved games, a campaign mission, replays and a LAN game are not
checked.** Addresses are for the Russian `Rings.exe` 1.01.0011.

Every order in the game happens late: a move, an attack, a unit trained or research started. It
feels like playing over a slow connection, even alone against the computer. This is how the
game's own design causes it, and how the patch can remove most of the delay in single player.

## Why orders are late

The game is a lockstep RTS, and it uses its lockstep machinery in single player too. Your
orders are not carried out when you give them. They are collected and sent as a **turn**, and a
turn is carried out only when every machine in the game has it.

**The order buffer** (`0xB5070C`: `+4` bytes used, `+8` bytes free, `+0xC` data, 256 bytes).
The functions that give orders (`0x5166xx`-`0x518xxx`) append a record to it: a 16-bit order
type, then its data. A full buffer is sent at once as an extra turn.

**Turns** (the turn timer at `0xB4F580`, its update `0x410F1C`, called every frame and before
every tick). A turn boundary comes every 200 ms of real time (`+0x8C` = 200), once the
simulation has run the ticks of the previous turn. At a boundary the game:

1. gathers turn *N* from every machine (`0x601ADD`); the session's next-turn counter
   (`0xB4F724 +8`) moves to *N*+1. It carries out the orders in it (`0x510AB0`, one player's
   records after another, through the order dispatcher `0x50F739`, 73 order types);
2. sends its buffer as the next turns (the loop at `0x411170`, through `0x510D4E`, which writes
   `*****NextTurn*****` to the protocol log when that is on) until the last turn sent
   (`0xB4F724 +0x10`, -1 at the start) reaches the next turn plus the **latency**; normally that
   is one turn;
3. lets the simulation run that turn's ticks: it adds 200 ms / tick length to the tick budget
   (`+0x9C`). The tick lengths of the 11 game speeds are 40-200 ms (`0x411990`); at normal speed
   a tick is 100 ms, so a turn holds two ticks.

**The latency** (`+0x7C`, `+0x80`) comes from the kind of game (`0xB4DEF4`, set when the game
starts at `0x407F6E`, `0x48DCDA`, and for a host at `0x510F90`): 2 in single player gives
latency 1, 3 (LAN) gives 2, 5 (internet) gives 3 (`0x410E29`). At the start the game sends that
many empty turns (`0x410E83`), so that the first boundaries have something to carry out.

**One turn more than the latency.** The loop sends until the last turn *sent* reaches the next
turn *to carry out* plus the latency, so latency + 1 turns are on the way at every moment. The
buffer that goes out at a boundary is carried out latency + 1 boundaries later, and an order
first waits for the boundary after it is given:

| Game | Latency | Turns on the way | Order to execution |
| --- | --- | --- | --- |
| Single player | 1 | 2 | 400-600 ms, 500 on average |
| LAN | 2 | 3 | 600-800 ms |
| Internet | 3 | 4 | 800-1000 ms |

Turn boundaries fall on ticks, so the tick rate adds nothing to this. Frames the graphics card
has queued may add a little on top (not measured).

## The fix: no turns on the way in single player

In single player nobody waits for your turns, so the patch sends the turn just before the game
carries it out. It does this while the game has no network (`0xB6B0C0` = 0) and is not playing
a replay (`0x404CBA` with `0xBC24C8`); otherwise nothing changes.

| Where | What it is | Patch |
| --- | --- | --- |
| Call `0x510D4E` at `0x410E88` | The empty turns sent at the start | Not sent |
| Call `0x510AB0` at `0x410FD6` | Gather and carry out the next turn | First send the buffer as that turn, if it has not been sent |
| Call `0x6016B2` at `0x4111B3` | The send loop's "last turn sent" | Reports the loop as done, so it sends nothing |
| Call `0x6016B2` at `0x411166` | "Last turn sent" before the loop | One less, because the game adds a turn's ticks only when it sent a turn at that boundary |

An order is then carried out at the next boundary: 0-200 ms, 100 on average, five times sooner.
The patch makes all four changes or none: the send loop stopped without the send before a turn
would stop the game.

**Only from the turn timer's start.** The session enters its game (`0x601177`, which counts
sessions in `0x80E7E0`) before the map is loaded, and the turn update already runs while it
loads. Its turns fail then, because nothing has been sent, until the turn timer starts the game
and sends the first ones. The first build sent a turn at once, so a turn was carried out during
the loading and read the players before they existed (a null read in `0x55CCE5` from
`0x510C8B`; the game crashed on every start). The patch now takes over at the timer's start
(the call at `0x410E88`), and only for that session; until then every call behaves as without
the patch.

`[Debug] LogOrders=1` measures it, with the fix on or off: the turn update's call at
`0x408306` goes through the patch, which looks at the buffer and the turn counters before and
after each update and logs the time from the first order in the buffer to the boundary where
its turn is carried out. Orders are seen at the next turn update after they are written, which
is within the same frame or the next.

**Other calls that touch the turns.** The order functions send a full buffer themselves
(`0x510D4E`, from `0x5166xx`-`0x518xxx`); with the fix that turn is simply the one carried out
next. The timing drift (`0x511550`) compares the last turn sent with what the other machines
have received, not with the next turn to carry out, so the pacing is not affected. A replay
starts its own turns (`0x4049BF`) and is left alone.

What stays the same:

- **The simulation.** Orders are still carried out at a turn boundary, between the same ticks,
  and the turn length, ticks per turn and game speed do not change. Only the turn an order
  lands in is earlier.
- **Replays.** A replay keeps the orders of each turn as they were carried out (`0x404C47`), so
  a replay recorded with the patch plays in the game without it, and older replays play with it
  (playing a replay is left alone).
- **Multiplayer.** Not changed. In LAN and internet games the extra turn could be dropped too:
  each machine decides how far ahead it sends, so the others would only wait for it when its
  turns arrive late. That needs a test between two machines, so it is left for later.

Not planned: shorter turns (100 ms) would halve the wait again, but a turn would then hold a
different number of ticks, so replays would no longer play in the game without the patch, nor
old ones with it.

## Open questions

- Does the machine's own turn reach the session at once, so it can be gathered in the same
  frame it was sent? If not, a boundary waits a frame or two for it.
- Loading a saved game starts the turn timer again (`0x410D9D`); check that the first boundary
  after a load works the same.
- Pausing, and orders given while paused.
