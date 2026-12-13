# Command-Button Active Highlight

Part of [Building construction](../building-construction.md).

Construction and training rawcodes have no ability-table entry, so `GetAbilityIndex(NULL)`
produces the byte sentinel `255`. Idle units likewise publish `entityState_t.ability = 255`.
The client must exclude that sentinel before comparing a command frame's `stat` with the selected
unit's ability; equality alone lit every construction choice while the worker was idle.
Ability index zero remains valid, and `UIFLAG_ALTERNATE_ACTIVE` independently enables autocast glow.
The regression test `client_layout.command_glow_requires_an_ability_or_autocast` checks the actual
renderer submission for all these cases.

For a bounded visual check, load Bandit Ridge with `+idleworker +button CmdBuild +screenshot 10
+com_frame_limit 25` after the map argument, in both ROC and TFT. The native construction card
should show normal icon borders while the idle Peasant is selected.
