# Portrait hit points

The hit points and mana under the selected unit's portrait (`WritePortraitStats` in
`games/warcraft-3/game/hud/hud_infopanel.c`), as Warcraft III 1.29.2 draws them.

Current life rounds up in both the initial label and the live player stat. Mana drops the fraction.
On Lost Temple in TFT 1.29.2, set a Farm's life every three seconds, read it back before the next change
and capture the portrait halfway through each interval. The stable values 30, 30.25, 30.75, 30.99, 31.01
and 31 displayed as 30, 31, 31, 31, 32 and 31. A paused Archmage with the same mana values showed
30, 30, 30, 30, 31 and 31 mana.

Remove neutral fountains before measuring regeneration. With a paused Archmage released from repeated
life writes at 31, samples about 1.5, 4.5, 7.5 and 10.5 seconds later read 31.377, 32.127, 32.877 and
33.627 life. The corresponding frames showed 32, 33, 33 and 34. A script reading just below 32 cannot
establish that a later frame still had less than 32 life. Run `tools/oww.py test wc3-engine 'wc3_portrait_fraction.*'`.

## Which units show them

| Unit | 1.29.2 |
| --- | --- |
| A unit, invulnerable or not (a Footman with `Avul` or `SetUnitInvulnerable`, Element TD 3.0's Builder) | shown, `420 / 420` |
| A building (a Farm, a Circle of Power without `Avul`) | shown, `500 / 500` |
| An invulnerable building: a Farm with `Avul` or `SetUnitInvulnerable`, the Circle of Power, a Goblin Merchant, the Fountain of Health | none |
| A Gold Mine (an invulnerable building) | none |
| A Farm or a Footman that holds gold (`Agld`) | shown |

`SetUnitInvulnerable(u, true)` adds `Avul` in 1.29.2 (`GetUnitAbilityLevel(u, 'Avul')` reads 1), so the two are one
case. Ours adds it too (#3267). The game leaves the health string out for a structure that `S_UnitInvulnerable` reports.
It did so for every type with `Agld` too, until `tools/parity/probes/info-panel-gold.j` showed the Farm's and the
Footman's.
Before issue #732 an invulnerable building showed its hit points, and DotA's Circle of Power its `150000 / 150000`.

## Text too wide for the portrait

A hit point or mana text wider than the portrait's text bar is not drawn at all; a shorter one is. The bar is 98
pixels of a 1024-wide screen in 1.29.2 and here (x 275 to 372), 0.0765625 of the 0.8-wide UI.

| Shown | Not drawn |
| --- | --- |
| `10000 / 10000`, `11111 / 11111`, `19999 / 19999`, `33333 / 33333`, `65535 / 65535`, `65536 / 65536`, `111111 / 111111`, `24 / 99999` | `20000 / 20000`, `50000 / 50000`, `88888 / 88888`, `99999 / 99999`, `100000 / 100000`, `150000 / 150000` |
| mana `19747 / 19999` | mana `20000 / 20000`, `99999 / 99999` |

It is the width that counts, not the number, and 1.29.2 measures it its own way. `Fonts\FRIZQT__.TTF` gives every
digit the same advance (640 of 1000 units), yet 1.29.2 draws `11111 / 11111` 54 pixels wide and `10000 / 10000` 92:
it spaces glyphs by their ink box. Summed that way, every shown text above is at most 6117 units and every dropped
one at least 6417, so the rule is exact. `19999 / 19999` reaches 93 of the bar's 98 pixels.

The game sets `UILABEL_HIDE_OVERFLOW` on both portrait labels, and the client (`SCR_LayoutDrawString` in
`client/cl_scrn.c`) skips such a label when its one-line width is more than its frame's. Before issue #732 the client
drew it centred and cut at both ends, in a frame 0.0835 wide. The flag is protocol 57.

The renderer spaces glyphs by their ink box too ([text glyph spacing](../../text-glyph-spacing.md)). Before
[issue #953](https://github.com/saschb2b/open-work-work/issues/953) it spaced them by their advance, so every
`NNNNN / NNNNN` was as wide as every other (87 pixels) and every `NNNNNN / NNNNNN` 103: it showed all five-digit pairs,
`20000 / 20000` too, and dropped all six-digit ones, `111111 / 111111` too. Now `111111 / 111111` shows and the
other six-digit texts drop, as in 1.29.2.

## The text's size

The portrait texts are 0.011 of the UI height (`HUD_PORTRAIT_FONT_SIZE` in `games/warcraft-3/game/hud/hud_local.h`),
larger than the 0.010 of the rest of the HUD. That is 14 pixels to the em at 1024x768. No FDF names this text in
1.29.2. The size comes from its frames: each glyph's step, from one glyph's left ink edge to the next, at 1024x768:

| Pair | 1.29.2 | 0.010 (before) | 0.011 (now) |
| --- | --- | --- | --- |
| `00`, `65`, `99` | 9 | 8 | 9 |
| `33`, `35`, `36` | 8 | 8 | 8 |
| `53`, `55` | 7 | 8 | 7 |

Digits are 10 pixels tall in 1.29.2 and 9 to 10 here. At 0.010, `20000 / 20000` was 91 pixels, so `20000 / 20000`, `50000 / 50000`,
`88888 / 88888` and `99999 / 99999` showed where 1.29.2 drops them
([#1035](https://github.com/saschb2b/open-work-work/issues/1035)). Now they drop. `10000 / 10000` is 90 pixels
(1.29.2 92), `19999 / 19999` 89 and `33333 / 33333` 91 (1.29.2 93).

The [glyph rounding](../../text-glyph-spacing.md) matters at both edges of `5`
([#1083](https://github.com/saschb2b/open-work-work/issues/1083)). Its 71..570 box at 14.08 pixels per em
spans 0.99968..8.0256, nine pixels rounded out. At a 14-pixel em the edges are 0.994 and 7.98.
Rounding them to 1/64 pixel first gives 1 and 7.984375, seven pixels rounded out. This also predicts the
8-pixel step of `3` and the 9-pixel steps of `0`, `6` and `9`. At 1600×900 the measured steps of
`2`, `3`, `4`, `5`, `6`, `8`, `9` are 11, 9, 11, 9, 11, 11, 11, as at 17 pixels per em.
In the 1024×768 retail frames the green ink above half intensity spans x 279..367 for `65535 / 65535`
and 277..369 for `65536 / 65536`. Both fit. `50000 / 50000` still exceeds the 98-pixel bar.

## How it was measured

`tools/parity/probes/portrait-hp.j` on a flat map selects 35 units, one every 3 s, and
`tools/parity/probes/step-shots-driver.py` takes a frame of each:

```sh
D=$(python3 -c "import sys; sys.path.insert(0,'tools'); import oww; print(oww.data_dir())")
build/bin/maptool -newmap -data "$D/War3.mpq" -data "$D/War3x.mpq" -data "$D/War3xLocal.mpq" -save flat.w3x
build/bin/maptool -script flat.w3x -data "$D/War3.mpq" -data "$D/War3x.mpq" -j tools/parity/probes/portrait-hp.j -save portrait-hp.w3x
STEP_SHOTS=shots STEP_READY=portrait-ready.txt STEP_SECONDS=3 STEP_COUNT=35 python3 tools/oww.py retail portrait-hp.w3x \
    --result portrait-hp.txt --fullscreen --driver "python3 tools/parity/probes/step-shots-driver.py"
```

Tests: `wc3_portrait_invulnerable_health.*`, `wc3_portrait_building_health.*` and
`client_layout.hide_overflow_drops_a_text_wider_than_its_frame`.
