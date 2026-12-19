# Clearing the site

Part of [Building construction](../building-construction.md).

1.29.2 sends a player's own units off the place of a building as soon as the order for it is given, whether a worker
is to build there or an uprooted Ancient is [to root there](../race-mechanics.md#the-root-order). Open Work Work left
them standing until the worker came and pushed them aside then (#3210). `G_ClearSite`
(`games/warcraft-3/game/units/site_clear.c`) does it now, called by `G_ExecuteBuildOrder` and by Root's point order.

Measured with `tools/parity/probes/input-site-clear.j` (idle units at 18 sites) and
`tools/parity/probes/input-site-busy.j` (busy ones at 15), on the map `shadow-strength.py --plain` writes:

- **Who goes:** own units that can walk and whose collision square overlaps the footprint. A Footman (collision 16)
  72 from a Farm's middle went, one 100 away stayed. Holding its position does not keep a unit there. Flyers stay, and
  so does a unit whose order is already `move` (851986), at a point or at a unit. A paused unit blocks the site, and
  the order is refused ([computer sites](../ai-build-site.md)).
- **Where to:** a `move` order with its issued event, in the call that gives the build order. It leaves over the side it
  stands nearest to, measured from the edge, and north from the middle. The point is 160 to 192 past the edge, and
  its other coordinate is the unit's own plus 0 to 32, so a Footman at (72, 0) of a Farm got (227.7, 28.4).
- **What a busy unit does next:** it takes its order up again where the Move ends, with that order's issued event:
  `attack` at a point or a unit, `smart`, `harvest`, `repair`, a patrol at a unit, and a worker's own building order.
  That one gives its cost back when it is interrupted and pays it again when it goes on.
- **Patrol between points** goes on between the same two points, reads 851991 again and raises no event.
- **A channelled spell ends.** An Archmage's Blizzard stopped and he stood where the Move took him.

Ours queues the old order in front of those that wait behind it (`site_send_off`), so a Shift queue survives. A worker's
pending building is charged as it is queued and not when it starts, so the player's gold never shows the refund.

Not measured: a unit on its way to cast (it loses the order here), orders that wait in a Shift queue in 1.29.2, allied
units, and whether a unit that held its position holds again.

Tests: `wc3_site_clear.*`, `wc3_root_order.an_own_unit_in_the_way_is_sent_off_the_place`.
