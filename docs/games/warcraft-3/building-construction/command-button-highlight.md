# Command-Button Active Highlight

Part of [Building construction](../building-construction.md).

The green frame marks what the unit does now. [The lit button](../command-card-layout.md#the-lit-button) lists what
1.29.2 frames, and [The look of the frame](../command-card-layout.md#the-look-of-the-frame) the picture. The client draws
it for two reasons (`SCR_CommandButtonIsLit`, `client/cl_scrn.c`):

- the server says so with `UIFLAG_ABILITY_ENGAGED`, for Stop, Hold Position, Hide and a spell the unit was ordered to cast
- the command frame's `stat` is the ability of the selected unit's running move, `entityState_t.ability`, as for Move,
  Attack, Patrol and Repair

The client knows only one unit's move, that of the first selected entity. With several units selected the server says it
all with the flag, and every `stat` is the sentinel below ([Several units](../command-card-layout.md#several-units)).

Construction and training rawcodes have no ability-table entry, so `GetAbilityIndex(NULL)`
produces the byte sentinel `255`. Idle units likewise publish `entityState_t.ability = 255`.
The client must exclude that sentinel before comparing the two; equality alone lit every construction choice while the
worker was idle. The server gives Move the same sentinel while the unit walks up to a spell's target, as the frame is
the spell's then. Ability index zero remains valid. `UIFLAG_ALTERNATE_ACTIVE`, an autocast that is on, frames nothing.
The regression test `client_layout.command_glow_requires_the_current_action` checks the actual
renderer submission for all these cases.

For a bounded visual check, load Bandit Ridge with `+idleworker +button CmdBuild +screenshot 10
+com_frame_limit 25` after the map argument, in both ROC and TFT. The native construction card
should show normal icon borders while the idle Peasant is selected.
