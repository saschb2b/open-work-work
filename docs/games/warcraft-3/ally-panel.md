# The Panel Of Another Player's Unit

What the info panel shows for a unit or building that the player does not own
([#2947](https://github.com/saschb2b/open-work-work/issues/2947)). Measured in 1.29.2 at 1024x768 with
`tools/parity/probes/input-ally-panel.j`, stages 1 to 15.

| Selected | Panel |
|---|---|
| Any building of an ally who shares vision: Town Hall, Farm, Guard Tower, Barracks | the ally's name in yellow, gold, lumber, food used and cap, and the upkeep in its colour, in place of the food the building makes |
| The same with shared control too | the same |
| A Barracks of that ally that trains | the same, without the queue |
| A building of an ally without shared vision, of a player at peace, an enemy or a neutral player | what the player's own shows |
| A unit or a Hero, whoever owns it | no resources |
| A Hero the player owns or controls | `Level 3 Paladin` in the experience bar |
| Any other Hero | the same words without the bar |

A Guard Tower shows the ally's resources beside its damage and armor.

## In ours

- `HUD_WriteAllyResources` (`games/warcraft-3/game/hud/hud_ally_panel.c`) fills `SimpleInfoPanelIconAlly` of
  `SimpleInfoPanel.fdf`. No layout file places that block. Its gold icon lies at (0.4034, 0.5262) in 1.29.2 and is 0.014
  square.
- The panel goes out anew when the ally's gold, lumber or food changes (`HUD_AllyResourcesKey`), and only to a player
  the ally shares vision with, so nobody else's client learns the numbers.
- `HeroLevelBarShown` (`hud/hud_infopanel.c`) gives the bar to a Hero the player controls. An observer sees it for every
  Hero, which was not measured.

Ours drew the bar round every Hero's level and showed the food a building makes for an ally's too. The ally's resources
stood in [Team Resources](multiboard-and-texttag.md) alone. Tests: `wc3_ally_panel.*`. The scene, whose later stages measure
[which unit is active](selection-and-control.md#which-unit-is-active-as-the-selection-changes):

```bash
python3 tools/parity/probes/input-probe.py tools/parity/probes/input-ally-panel.j \
  tools/parity/probes/input-ally-panel.txt --size 1024x768 --timeout 300
```
