# Order of region events

Which enter and leave triggers come first when a moment raises several
([#3071](https://github.com/saschb2b/open-work-work/issues/3071)). Code: `script/region_touch.c` (filters) and
`G_RegionEventsLast` in `script/region_arrival.c` (actions). Tests: `wc3_region_overlap.*`.

| Probe in `tools/parity/probes/` | Shows |
| --- | --- |
| `region-cell-order.j` | one unit in three regions whose areas were added in pieces, added again or cleared |
| `region-moment-order.j` | several units, steps and kinds of events in one script or one tick |

```text
Regions A (west half), B (east half), C (both, added last). f, g: enter and leave filter; e, l: their actions.
A script puts unit 1 in, unit 2 out, unit 3 in, all in the west half:
1.29.2:  fC1 fA1 gC2 gA2 fC3 fA3 back  eC1 eC3 eA1 eA3 lC2 lA2
before:  fA1 fC1 gA2 gC2 fA3 fC3 back  eA1 eC1 lA2 lC2 eA3 eC3
```

## Filters

- They run at once, unit by unit: the leave filters of the cell the unit left, then the enter filters of the new one.
- Of several walkers that cross in one tick the one ordered last comes first: ordered 3, 1, 4, 2, they came in as
  2, 4, 1, 3 ([#3196](https://github.com/saschb2b/open-work-work/issues/3196)). `walk_compare`
  (`script/region_crossing.c`) goes by the waypoint each walks to, the newest first. Units sent to one point share it;
  there the newer unit comes first. Not measured: units that follow or attack another, which ours takes last.
- Regions come in the order of the 32x32 cell, the one added to that cell last first. `RegionAddRect` or `RegionAddCell`
  on a region that has the cell already moves it to the front there, and so does clearing and adding it.
- Within a region it is the order of the registrations.

Every area a script adds gets the next number (`regionArea_t.order`, 0 clears), and `G_RegionOrderAt` gives the number of
the area that decides at a point. It is in the [save](save-load.md) since version 304.

## Actions

- They wait for the end of the script and for the other triggers of the moment: orders, deaths, summons. A unit that dies
  in the same script still runs its enter action, after its death's.
- Those of one registration run together, the registrations in the order in which they first came up, the units in the
  order of their steps. So it is for teleports, new units and walkers of one tick, for enter and leave alike.

`events_drain` moves all region events of the queue behind the rest when it reaches the first (`REGION_EVENT_NEW`). Ours
grouped new units only, in the order of the registrations, and walkers only within one region.
