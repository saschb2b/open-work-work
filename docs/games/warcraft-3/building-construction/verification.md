# Verification

Part of [Building construction](../building-construction.md).

Focused automated checks after building:

```sh
make test-wc3-engine WC3_PATTERN='wc3_building.instant_build_cheat_*'
make test-wc3-engine WC3_PATTERN='wc3_building.*'
make test-wc3-engine WC3_PATTERN='wc3_api.issue_build_order_by_id_*'
make test-wc3-engine WC3_PATTERN='wc3_api.construct_finish_*'
make test-wc3-engine WC3_PATTERN='wc3_combat.*'
make test-wc3-engine WC3_PATTERN='wc3_movement.*'
make test-wc3-engine WC3_PATTERN='wc3_jass_map.player_technology_*'
make test
```

Runtime checks should cover at least:

1. Peasant Build submenu only exposes its `Builds` entries.
2. A `SetPlayerTechMaxAllowed(..., 0)` structure disappears; `+set wc3_build_all 1` restores it.
3. A trainable unit hidden by a tech maximum or disabled by `Requires` becomes available with `+set wc3_build_all 1`, while units absent from that producer's `Trains` list remain absent.
4. Missing structure `Requires` or resources disable the button; the cvar bypasses those structure gates.
5. Farm/Barracks ghost and spawned structure use the same 64/32 alignment.
6. Terrain, tree/building static pathing, map edges, and live units reject placement.
7. Obstruction introduced while the Peasant walks causes arrival-time rejection without charging resources.
8. One Peasant constructs at the base rate; stopping it pauses progress.
9. A replacement Peasant resumes construction.
10. Additional Peasants accelerate according to Repair `DataD` and consume incremental `DataC` costs.
11. Build a Lumber Mill and then order its primary Peasant away; the worker must begin outside the baked footprint and move normally.
12. Reject a blocked placement and verify the UI displays `Unable to build there.`, not the map name.
13. Select a building, right-click terrain and a unit, and verify placement cancels without moving/ordering the Peasant.
14. Select a building, press the command-card Cancel button, and verify the ghost model disappears when the cursor-clear message is processed.
15. Set a trainable unit maximum to zero and verify its button disappears; set the maximum back to `-1` and verify it returns.
16. Set a trainable unit prerequisite unmet/met and verify its button is disabled/enabled without changing the producer's `Trains` list.
17. With maximum one, queue the unit in one producer and verify another producer hides the command while the first unit is still training.
18. Standard `Aren` / `Arst` Repair rejects unfinished construction; `Arep` power building only accepts paused Human construction.
19. Damage a completed owned building and verify Repair uses `reptm`, `DataA`, and `DataB`, including fractional gold/lumber deductions.
20. Order Repair from outside `Rng`; the worker must walk to the building footprint rather than teleport to it.
21. Right-click a damaged owned building with a Repair-capable worker; Smart Repair should start. Right-click a full-health building; Repair should decline and normal Smart fallback remains available.
22. Interrupt Repair or kill the worker and verify a paused building retains no stale primary-builder association.
23. Stop/Move a Peasant while it is still walking to a build site and verify `build_project` is cleared with no resource loss.
24. Select an unfinished Human building and verify `CmdCancelBuild` appears; clicking either it or the active construction icon cancels the structure.
25. Cancel an undamaged Human construction with known paid costs and verify the payer receives the 75% base gold/lumber refund, while subsequent cancellation attempts refund nothing.
26. Cancel a Human construction with primary/additional builders and verify every Repair participant is released and stops spending power-build resources.
27. Verify construct-cancel events follow the ordinary death events and `GetCancelledStructure()` resolves the unfinished building.
28. Cancel or destroy a footprint-bearing building and verify the vacated footprint becomes pathable immediately.
29. Enter normal building placement and verify the snapped footprint displays an approximately 90%-alpha green per-cell terrain plan beneath the ghost.
30. Move the ghost across unwalkable/unbuildable terrain or outside the map and verify only affected preview cells turn red.
31. Move a live unit into the footprint and verify the cells overlapped by its gameplay collision circle turn red while the selected builder itself does not.
32. Kill the blocking unit and verify its non-selectable corpse no longer paints placement cells red.
33. Verify a build-on-target structure keeps normal ghost snapping but does not display the coloured grid until parent-target preview metadata is implemented.
34. Start Orc construction and verify the Peon is hidden, paused, invulnerable, and returned outside the completed/cancelled structure.
35. Start Undead construction and verify the Acolyte remains visible for the summon-work window, is released before completion, and the building continues autonomously.
36. Start Night Elf Ancient construction and verify the Wisp leaves Food Used while inside, is consumed on completion, is restored with Food Used on cancellation, and dies with the site on destruction.
37. Attempt standard or Human Repair on autonomous Orc/Undead/Night Elf construction and verify it is rejected rather than adding a second construction clock.
38. Save/load while a race-owned construction worker is attached and verify the `construction.worker` edict reference and lifecycle flags round-trip.
39. Place a gold-return Town Hall-class ghost 704 by 256 world units (749.1) from a live Gold Mine and verify the whole preview footprint is red and clicking reports `Unable to build so close to the gold mine.`; move the snapped centre to exactly 768 units on an axis and verify the mine-distance rule no longer rejects it.
40. Hold Shift and accept three building sites; verify the first active site and both delayed queued sites show translucent owner-only Construction Site Indicators while the movable placement ghost remains under the cursor.
41. Release Shift and verify only the movable placement ghost disappears; all accepted-site indicators remain visible.
42. Replace/cancel the worker's queued orders and verify delayed queued-site indicators disappear immediately without leaving stale models.
43. Let a queued Build reach the front of the FIFO and verify its delayed indicator transitions to the ordinary active-build indicator without leaving a duplicate placeholder.
44. Enable `instant build`, start Human and autonomous-race construction, and verify each structure completes through the normal construction lifecycle on its next entity frame even when no Repair worker frame runs first.
45. Enable `instant build`, start an in-place `uupt` building upgrade, and verify it completes on the next upgrade frame through the normal morph/finish-event lifecycle.

## Campaign construction diagnostics

`+set wc3_quest_debug 1` also traces construction tutorial transitions as
`WC3_QUEST_BUILD`. The log records construct-event registrations and dispatcher
matching, the worker/building linkage when construction starts, legacy-race
completion entering `G_CompleteConstruction`, publication of
`EVENT_PLAYER_UNIT_CONSTRUCT_FINISH`, and the builder state immediately after
release. This is intended for campaign compatibility debugging and does not
change construction semantics.
