# WC3 Resource-Gain Floating Text

## Scope

Warcraft resource income has two separate responsibilities:

1. gameplay commits the final amount to the owning player's resource state; and
2. presentation reports the gain as a transient world label such as `+10` ([which number](#which-number-it-shows)).

For ordinary workers the label belongs to **deposit**, not extraction. A Peasant may leave a Gold Mine carrying ten gold without changing the player's gold total or creating a gain label. When it reaches a compatible drop-off, the income transaction commits and a label is spawned from the worker's position. Lumber follows the same rule. Direct-income paths such as the current Wisp and Blighted Gold Mine implementations emit at the source unit when their existing income transaction commits.

`G_CreditResourceIncome()` (`units/g_income.c`) is the common commit boundary of what workers bring. It takes [upkeep](food-and-upkeep.md#what-upkeep-takes) off, updates `playerState_t.stats`, and only then calls `G_ResourceGainEvent()` with the **net credited amount** and the actual credited player number. This keeps the visual number consistent with the resource bar under Low/High Upkeep. Existing `GAME_MSG_HARVEST_DEPOSIT_*` messages remain transition observations with `{type, actor, target}` and are not overloaded with presentation data.

## Which number it shows

Measured in 1.29.2 with pictures and the player's gold beside them (`tools/parity/probes/input-gain-text.j` and `.txt`,
#2139). Only what is gathered shows what upkeep leaves. The other gains show all of it, though upkeep takes its share:

| Gain | Text | Came in | Rises from |
|---|---|---|---|
| A Peasant's trip or a Haunted Gold Mine's beat, 10 gold at Low Upkeep | `+7` | 7 | the Peasant, the mine |
| A bounty of 60 or so at No, Low and High Upkeep | `+63`, `+60`, `+62` | 63, 42, 24 | the victim |
| Transmute at another player's Gnoll at Low Upkeep | `+84` | 59 | the target |
| Transmute at a creep's Gnoll at No Upkeep | `+89` and `+6` over each other | 95 | the target |
| Boots of Speed sold at Low Upkeep | `+125` | 88 | the seller, not the shop |
| Pillage, one hit or many | none | all of it, less upkeep | |

`G_CreditTaxedGain()` therefore shows nothing itself. `G_AwardKillBounty()`, `transmute_resolve()` and `G_ShopPawnItem()`
send the full amount after it. Until #2139 a sale had no text, Pillage had one, and Transmute's was what upkeep left.

Transmute's and a sale's text are styled as a bounty's (`BountyText*`), not as gathered gold's (`GoldText*`): "+125" still
had its full brightness 1.98 s after the sale, and "+89" was dimmed at 2.3 s and gone at 3.3 s. A bounty's text starts to
fade after 2 s and ends after 3, gathered gold's after 1 and 2. `G_BountyGainEvent()` sends all three. Whether they show
lumber was not measured. Here they do not, as [for a kill](#a-kills-payout-measured-in-1292).

## Where it stands

The text stands on its place as a [text tag](multiboard-and-texttag.md#text-tag-layout) does on its own, its lower left
corner on it at 4:3. That place is where the unit's model is drawn. Measured in 1.29.2 beside text tags whose place is
known, at 1024x768, 1440x900 and 1280x720 (`tools/parity/probes/input-gain-place.j` and `.txt`, #2139):

| Text | Place |
|---|---|
| A bounty's, gathered gold's, Mana Burn's "-50", Shadow Strike's "75!" | 16 west and 16 south of the position of an Ogre Lord, a Peasant or a Priest, no height added |
| Wind Walk's "40!" | on the position of the Blademaster, whose footprint is an odd number of cells wide |
| A Gryphon Rider's bounty | at the height it flies |
| A Wisp's "+5" lumber | 100 higher than the Wisp |
| "miss" | on the attacker's position itself |

The exe has one function for the place a unit is drawn at (0x693650, half a cell off for an even footprint). It serves
the bounty (0x67b300), what is gathered (0xb78c20), critical strikes (0xc00240), Wind Walk (0xc36d40), Shadow Strike
(0xc50230) and Mana Burn (0xc4b010). Only the Wisp's harvest (0xbbe710) hands over a height. The miss (0x6ee800) asks for
the plain position (0x690e70).

`G_UnitDrawPlace()` (`units/effect_attach.c`) is that place here, the one the art a unit wears already had. Until #2139
every text hung ten above the unit's position (Warsmash's lift), from its upper left corner.

## Server-selected presentation contract

`games/warcraft-3/game/hud/hud_resource_text.c` owns Warcraft data lookup and turns GOLD/LUMBER into resolved presentation values. The generic engine sees only `TE_FLOATING_TEXT` with this payload:

```text
POSITION world anchor
STRING   final text (for example "+7")
LONG     packed RGBA colour
SHORT    registered font index
LONG     lifetime in milliseconds
LONG     fade-start in milliseconds
FLOAT    horizontal velocity, share of the viewport's height per second
FLOAT    vertical velocity, the same; positive rises
```

There are deliberately no `TE_GOLD_TEXT` / `TE_LUMBER_TEXT` shared enums and no resource-name table in `client/`. This follows [server-selected-effects.md](../../architecture/server-selected-effects.md): game code resolves game-specific content, while shared/client code transports and renders generic resolved presentation.

Built-in gold/lumber harvesting-income and resource-item-pickup labels go to the **credited player plus eligible advanced-shared-control allies**. The server checks `G_CanViewTeamResources(viewer, recipient)` for each connected viewer: the viewer allies the owner, and the owner grants the viewer advanced shared control (`level.alliances[owner][viewer]`, see [Team Resources](team-resources.md)). Shared vision and basic control alone do not qualify, nor does a hostile player with a forged advanced-control bit. Each eligible viewer receives a separate `TE_FLOATING_TEXT` via `gi.unicast()`; no unfiltered multicast carries income coordinates. A computer/disconnected owner still receives gameplay resources, and connected advanced-control allies can still see the label. If no connected viewer is eligible, no `gi.Write` is performed, avoiding dangling event bytes in the shared message buffer. Bounty remains **recipient-only**, regardless of advanced control; general JASS-authored `texttag` visibility is independent of this built-in resource-label policy.

The writer itself, `G_MiscFloatingText`, is shared: its caller names the Misc key prefix, the words, the place and the
viewers. The attack's [miss text](attack-damage.md#miss-text) (`hud/hud_miss_text.c`, prefix `Miss`) is its second
user, with an audience of its own: every player who sees the attacker.

## Warcraft data and fallback rules

The active merged Misc cache already loads `UI\\MiscData.txt`, `UI\\MiscUI.txt`, and `war3mapMisc.txt`. `G_ResourceGainEvent()` reads:

```text
GoldTextColor / LumberTextColor
GoldTextLifetime / LumberTextLifetime
GoldTextFadeStart / LumberTextFadeStart
GoldTextHeight / LumberTextHeight
GoldTextVelocity / LumberTextVelocity
```

`*TextColor` is authored as `alpha,red,green,blue` and is converted to the engine's RGBA `COLOR32`. The label uses the active `MasterFont` skin entry, falling back to `Fonts\\FRIZQT__.TTF`.

When active data omits a field, the implementation has narrow stock-compatible fallbacks:

| Style | Colour (RGBA) | Lifetime | Fade start | Height |
|---|---:|---:|---:|---:|
| Gold | `255,220,0,255` | 2.0 s | 1.0 s | 0.024 UI |
| Lumber | `0,200,80,255` | 2.0 s | 1.0 s | 0.024 UI |

`*TextHeight` is a share of the viewport's height, as for JASS [text tags](multiboard-and-texttag.md#text-tag-layout).
The viewport is 0.6 UI units tall and fonts are registered in thousandths of a unit, so the stock 0.024 is
`0.024 * 600 = 14`. Measured at 1024x768 (`tools/parity/probes/input-gain-text.j`): 1.29.2's digits are 14 px tall and
"+125" is 32 px wide. Until #2139 the factor was 500, after Warsmash's `TextHeight * 0.5`, and ours were 11 and 27. The
[miss text](attack-damage.md#miss-text) has no height of its own and takes the gold text's.

`*TextVelocity` is `x,y,?`: x and y are the share of the viewport's height the text crosses in a second, so the rise
looks the same at every resolution; the third value, 100 in every stock key, is not measured and not read. A key that is
missing falls back to the stock `0,0.03`. Measured in 1.29.2 ([combat text velocity](attack-damage.md#combat-text-velocity)):
a bounty's gold text (`BountyTextVelocity=0,0.03,100`) rose 26 pixels a second in a 900-pixel viewport. Before issue
#591 every label rose at Warsmash's hard-coded 60 window pixels a second.

### A kill's payout measured in 1.29.2

`tools/parity/probes/bounty-effect.j` on a flat map, recorded with `--video`, then the same map with custom `ubba` and
`ulba` fields (#2903):

- Gold, lumber or both: the coins (`UI\Feedback\GoldCredit\GoldCredit.mdl`) rise from the victim at once, one set a kill.
- Gold shows "+N" right of the victim's position for 3 s, fading over the last one.
- Lumber is credited but shows no text. The exe reads `LumberBountyText*` without a default and no stock file sets
  them, so only a map's gameplay constants can bring the text up. The engine had a fallback that drew it over the gold.

## Client lifecycle

`client/cl_tent.c` owns a bounded pool of transient floating labels. A label captures its world anchor at spawn; it is not attached to the worker afterward. Therefore a Peasant can immediately walk back to the mine while the number continues rising from the deposit location.

Every frame after the 3D world is rendered:

1. `SCR_ProjectWorldPoint()` projects the stored world anchor through the active view-projection matrix.
2. If the projected point is outside the world scissor, the label is not drawn that frame.
3. Screen-space travel is applied: velocity times the canvas height (`UI_BASE_HEIGHT`) per second; positive vertical
   velocity moves upward.
4. Alpha remains at the authored value until fade start, then scales to zero over the remaining lifetime.
5. A small black shadow is drawn, then the resolved coloured label.
6. When lifetime expires, the pool slot is released.

An event's age is `CL_AgeAt(cl.time, start)` (`client/cl_clock.h`), never a plain difference. `CL_ParseFrame` sets
`cl.time` back to the server's time, so a text read before the frame in the same packet starts a few milliseconds in the
future. The unsigned difference wrapped there and the text ended before its first frame, which hid most "+N" texts
(#2903). Markers, indicators, client missiles, minimap pings and camera prediction use the same helper.

Multiple gains are independent objects. Two workers depositing ten gold at the same time produce two `+10` labels rather than an aggregated `+20`.

## Implemented income hooks

The common commit helper is used at the existing high-confidence income sites:

- normal Gold Mine worker deposit (`s_goldmine.c`);
- normal lumber worker deposit (`s_harvest_lumber.c`);
- Call to Arms' immediate carried-resource return (`s_militia.c`);
- the currently implemented Wisp direct lumber credit;
- Haunted Gold Mine direct gold credit driven by active Acolyte slots;
- Entangled Gold Mine direct gold credit driven by occupied Wisp cargo slots.

The event source is the entity that owns the current transaction. Normal worker deposits and militia conversion therefore originate at the worker. Current direct Wisp lumber income originates at the Wisp; Haunted and Entangled direct gold income originates at the racial mine overlay. All are presented to the player actually credited with resources and eligible advanced-control allies. Gold/lumber powerup item pickups pass the picker's owner as recipient and bypass worker-harvest upkeep.

## Deliberate non-goals / remaining parity gaps

This patch does **not** use floating text as a reason to redesign incomplete gameplay systems:

- Wisp harvesting uses persistent periodic direct income, attached TargetArt at the authored DataC height, and the authored looped harvest sound on the same effect lifecycle.
- Unit-kill bounty is implemented independently from worker mining. The victim's owner's `PLAYERSTATE_GIVES_BOUNTY` enables authored UnitBalance gold/lumber dice payouts, credited to the killing unit's owner. The death lifecycle guard prevents a second reward; illusions, friendly kills, self-kills and unattributed deaths do not grant bounty.
- Bounty labels use independent authored `BountyText*` / `LumberBountyText*` settings, anchor at the defeated unit, and are unicast only to the bounty recipient (never to advanced-control allies). The recipient is resolved before any `gi.Write`: computer players are never `connected`, so their bounty text is skipped entirely instead of being written into the shared multicast buffer, where an unsent payload would leak into the next message delivered to another client. Any payout, gold or lumber, spawns the GoldCredit model once as an owner-only effect. Missing Warcraft models do not invalidate gameplay credits.
- Upkeep taxes a bounty, but [its text](#which-number-it-shows) is the rolled gold. What the text says once the player's gold is at the resource cap is not measured. Ours still shows the full amount.
- JASS `texttag` natives publish keyed presentation updates through `TE_TEXT_TAG` (see [multiboard-and-texttag.md](multiboard-and-texttag.md)). `TE_FLOATING_TEXT` remains the one-shot resource-gain primitive.
- The resource label does not modify harvesting orders, carry state, camera, fog, selection, or HUD resource accounting.

## Regression coverage

`wc3_food.credited_gold_emits_net_resource_gain_world_text` checks the server-side contract without external Warcraft data. At 70% Gold Upkeep, gross income 10 must:

- credit exactly 7 gold;
- emit text `+7`, not `+10`;
- anchor where the source [is drawn](#where-it-stands), with no height added;
- select the generic `TE_FLOATING_TEXT` event;
- use the fallback gold colour/timing/font size/rise when Misc data is absent;
- unicast once per eligible connected viewer (credited player and advanced-control allies; never multicast); and
- skip networking entirely when no viewer is eligible, before serializing any payload.

`wc3_combat_text.a_text_stands_where_its_unit_is_drawn` and `a_wisps_lumber_rises_from_above_it` cover the place, and
`client_tent.a_floating_text_*` how it lies on the screen.

Runtime visual validation should additionally exercise ordinary gold and lumber deposits and gold/lumber item pickups in both ROC and TFT data modes; verify that only the credited player and allies with active advanced control see each label (including when the owner is disconnected). Shared-vision/basic-control allies and enemies must receive no event, even through fog. Confirm independent rising/fading labels while workers immediately resume their normal harvesting loop.
