# Health Bar Colors

An Interface option beyond 1.29.2 ([#2967](https://github.com/saschb2b/open-work-work/issues/2967)). In 1.29.2 a bar over
a unit goes from green to red as life drops, for friend and enemy alike. That stays the default. A player can color the
bars by whose unit it is instead.

## The option

The pop-up **Health Bars** under Options, Interface, "Appearance:" sets `r_health_bar_colors`, in the main menu and in the
Esc dialog alike. It is each player's own: it is never sent to the server and saves do not store it. A change shows from
the next frame.

| Choice | Value | Own | Ally | Neutral | Enemy |
|---|---|---|---|---|---|
| By life left | 0 | green to red | green to red | green to red | green to red |
| By side | 1 | `20E020` green | `1CE6B9` teal | `FFE600` yellow | `FF0303` red |
| Blue and orange | 2 | `3D9BFF` blue | `FFFFFF` white | `909090` gray | `FF8000` orange |

- **Where.** The bars over units: under the pointer, with a health bar key held and with "Always show Health Bars". The
  bars of the HUD, under Hero buttons, in the group panel and beside passengers, keep the life's colors. There every unit
  is the player's own or an ally's, and the question is who is hurt.
- **Whose.** The flags each player's copy of a unit carries (`EF_HOSTILE`, `EF_ALLIED`, `EF_NEUTRAL`) and its owner decide.
  A treaty made or broken during the game changes them in the next snapshot. Creeps count as neutral, as in
  [Ally Color Mode](team-colors.md#ally-color-mode-in-the-world), so that they stand apart from the army beside them.
- **Teal and red** are the ally and enemy of Ally Color Mode (Alt+A), so the two never say different things.
- **Blue and orange** is by side as well, in colors that every kind of color blindness keeps apart.
- **Low life.** By side the life is the bar's length alone. The part that is lost is drawn in a quarter of the side's color
  instead of black, so an almost empty bar still says whose it is.

## Why these colors

The numbers are contrasts after WCAG 2 and CIE76 distances, with the sight of players without red, green or blue cones
after Machado, Oliveira and Fernandes (2009). WCAG asks for 3 to 1 of a graphic that carries meaning.

| | By side | Blue and orange |
|---|---|---|
| Life left against life lost, least | 4.3 to 1 (red) | 4.9 to 1 (gray) |
| Least distance of two sides, full sight | 66 | 40 |
| Without red cones | 10 (own and neutral) | 40 |
| Without green cones | 16 (own and enemy) | 40 |
| Without blue cones | 8 (own and ally) | 38 |

A distance of 2.3 is just visible side by side. Bars are met one at a time, so the tests ask for 35.

Left out: bars only on damaged or selected units, which the issue names as optional.

## In the engine

The client asks the renderer for the bar's color (`re.HealthBarColor`, `SCR_HealthBar` in `client/cl_health_bar.h`), as
it asks `re.TeamColor`. `R_HealthBarColor` (`games/warcraft-3/renderer/r_health_bars.c`) reads the cvar. The rule and the
colors are in `games/warcraft-3/common/health_bar_colors.h`. Nothing new goes over the network.

Tests: `tests/test_renderer_health_bars.c` (each choice and side, contrast and distances),
`client_layout.a_bar_over_a_unit_takes_its_sides_colour` (`client/cl_health_bar_test.inc`) and
`games/warcraft-3/game/tests/t_health_bar_sides.c` (a treaty during the game, creeps, gates).
