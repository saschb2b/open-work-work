# Angle brackets in text

What the text renderer does with `<` and `>`, and where a tooltip's `<ABCD,Field>` reference is resolved instead.
Before [#522](https://github.com/saschb2b/open-work-work/issues/522) the renderer skipped everything from a `<` to the
next `>` and ended the text at a `<` with no `>` after it, so Troll And Elves 9.0 VN's loading text
`-givegold <amount> (-gg)` drew as `-givegold (-gg)`.

## What 1.29.2 draws

1.29.2 has no tags in its text: it draws every `<` and `>` as a character. A probe map's
`DisplayTimedTextToPlayer` lines showed each of these as written:

| Message | Drawn |
|---|---|
| `-givegold <amount> (-gg)` | as written |
| `empty <> pair`, `unclosed < bracket`, `a > b and <<x>>`, `<Ic> short <I>` | as written |
| `<Icon,1> icon tag` | as written: no icon |
| `<hpea,Name> tooltip ref` | as written: a message's reference is not resolved |
| `\|cffff0000red <word>\|r after`, `\|cff00ff00<\|r split > here` | as written, the brackets in the code's colour |

The probe is a copy of `Maps/(2)BootyBay.w3m` whose `main` starts a two-second timer that calls
`DisplayTimedTextToPlayer` with each line, run as the [word-wrap probe](text-line-breaking.md) is (a private
Wine prefix, a hidden Xvfb).

## In the engine

`renderer/r_font.c` consumes one tag of its own, `<Icon,N>`, and only in text drawn with an icon table
(`drawText_t.icons`): the game writes it into a tooltip's cost line (`hud_commands.c`), and it draws as image N, one
line height square. Every other `<` and `>` is a glyph, drawn, measured for centring (`measure_line_width`) and wrapped
(`will_word_fit`) like any letter. `icon_tag_len` is the one place that recognises the tag; `renderer_font_tags.*`
tests it.

Since protocol 61, the client supplies the icon table only when the game sets `UILABEL_ICONS` on a label.
`UI_WriteTooltipFrame` sets it on the shared tooltip presentation so cost images survive in both tooltip modes.
The flag covers the whole tooltip. Ordinary messages, quests, loading text and list rows leave it clear.
Previously `SCR_GetDrawText` and the separate list row draw path always passed `cl.pics`, making the probe's
`<Icon,1>` a placeholder square ([#534](https://github.com/saschb2b/open-work-work/issues/534)).
Tests include `client_layout.literal_icon*` and `wc3_tooltip_icons.*`.

## Tooltip references

A tooltip's `<ABCD,Field>`, `<ABCD,Field,%>` names a column of an object's data row: `<AHbz,DataA1>`,
`<hfoo,realHP>`, the Sentry Wards' `Contains <wswd,uses> charges.`, the Spiked Barricades'
`Deals <Rosp,base1> damage per attack.` The game replaces it before the text reaches the renderer
(`G_ProcessTooltipString` in `game/hud/hud_unit.c`), reading the column through the table's SLK schema: an ability
(`G_AbilityDataText`), an item or an upgrade (`G_ItemUpgradeDataText`), else a unit (`G_UnitDataText`: UnitBalance,
then UnitWeapons). Only command-button, research and inventory tooltips go through it; a message's reference stays as
written, as in 1.29.2. A reference no table has reaches the renderer and draws as written, so a column the schemas
lack shows instead of vanishing. `wc3_tooltip_object_refs.*` tests the item and upgrade columns.

The columns 1.29.2's own strings reference: `DataA1`–`DataF4`, `Dur1`–`Dur4`, `HeroDur1`, `Cool1`–`Cool3`,
`Cost1`–`Cost4`, `Cast1`–`Cast3` (AbilityData), `realHP`, `regenHP`, `mindmg1`, `maxdmg1`, `mindmg2`, `maxdmg2`
(units), `uses` (ItemData), `base1`, `base2`, `mod1` (UpgradeData). Every one is in its table's schema (columns match
regardless of case, as `<ndr1,RealHP>` needs). To list them again:
`tools/oww.py data grep , Units` (the whole answer lands in `build/logs/data-grep.log`) and collect the `<ABCD,Field>` forms.
