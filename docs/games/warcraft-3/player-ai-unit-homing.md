# A computer's units walk to its town

What 1.29.2 does with a unit a script gives a computer player, measured for #1006 and #1008. Open Work Work does none
of it yet: such a unit stands where it was made, and the engine never issues `AImove` or order 851974 for a computer.

## Measured in 1.29.2

Plunder Isle with Player 2 a Human computer running the melee AI, units made 1500 west and 500 north of its start
location S unless said otherwise (`order-ends-computer.j` to `-4.j` in the AI-heal probe folder; results
`build/retail/order-ends-computer*.txt`). Points are relative to S.

- **Made by `CreateUnit`**, the unit issues `stop` (851972), the nameless 851974 and `move` (851986) before
  `CreateUnit` returns, after its default autocast order (`healon` for a Priest). The move names no point or unit
  (`GetOrderPointX` 0, `GetOrderTargetUnit` null), yet the unit walks toward the town at once: a Priest made at
  (-1500, 500) stopped 5.1 s later at (-177, 352). A creep issues only `stop` and 851974
  ([autocast](autocast.md)); a user's unit issues nothing.
- **On that walk it casts nothing on its own**: the Priest passed its mate at 40% life and healed it never (#1008). A
  script's `stop` right after `CreateUnit` keeps it in place, and the Priest then healed at 0.023 s and every 1.53 s.
- **The AI gathers units near its town** at its captain home, (256, 288) here, with `AImove` (851988). It checks once a
  second, at whole seconds + 0.008 s after the unit was made, and takes a unit once it is nearer the home than some
  distance between 833 and about 1000: at 0.008 s one made at (-369, 275), at 2.008 s one walking in from (1500, -500), at 4.008 s one from (-1500, 500).
  On arrival the unit issues 851974 twice. The walking Priest was never taken.
- **When an order of a computer's unit ends** away from home, the unit may issue 851974 and `move` and walk back
  toward the town (#1006). A Paladin did after a script's move ordered at 0.5 s or 1.2 s and after its own idle Holy
  Light, once the cast animation ended 2.27 s after the order, but not after a Holy Light a script ordered at 0.5 s.
  A Footman did after a move ordered 1.2 s or 4 s after it was made, not after one ordered at 0.5 s, and never once a
  script had ordered it to `stop`; the Paladin walked back after a `stop` too.
- **Idle Holy Light**: a Paladin stopped by a script at 1 s lit its wounded mate at 3.008 s, on the
  [3 s beat](ai-spell-casting.md#when-a-unit-gets-its-turn), with or without `holdposition` at 1.2 s.

## Not settled

Where the walk ends (394 and 460 from S in two runs, so perhaps where the town's buildings block it), which units the
captain takes (the Priest was not), and which orders end in the walk back. Each needs a probe before the bot
(`G_BotUnitReady` in `g_bot.c` is where a new unit reaches it, `G_BotSetCaptainHome` holds the homes) can do it.
