---
type: Color
title: Color
description: Colors by what they mean. Retail's in the game and the menu, ours in the launcher, the editor and the website.
tags: [color, tokens, game, menu, launcher, editor, website]
applies_to: [game, menu, launcher, editor, website]
tokens:
  colors:
    label: "#fcd312"
    value: "#ffffff"
    hotkey: "#ffffff"
    disabled: "#808080"
    shadow: "rgb(0 0 0 / 90%)"
    denied: "#e6e6ff"
  bars:
    own: "#20e020"
    ally: "#1ce6b9"
    neutral: "#ffe600"
    enemy: "#ff0303"
  bars-safe:
    own: "#3d9bff"
    ally: "#ffffff"
    neutral: "#909090"
    enemy: "#ff8000"
  launcher:
    page: "#12141a"
    bar: "#0b0d11"
    text: "#f4f6fa"
    text-muted: "#949ba8"
    text-disabled: "#5a5f68"
    attention: "#ffce4a"
    error: "#ff6a5c"
    healthy: "#3ed698"
    focus: "#c4e0ff"
  editor-dark:
    chrome: "#0d0f14"
    surface: "#14171e"
    raised: "#242a36"
    border: "#363d4e"
    text: "#ecf0f7"
    text-muted: "#949cac"
    accent: "#2d82f6"
    success: "#48c78e"
    warning: "#faca4a"
    danger: "#f4665c"
  editor-light:
    chrome: "#eceff5"
    surface: "#f7f8fb"
    raised: "#e1e6f0"
    border: "#c2cad8"
    text: "#181c24"
    text-muted: "#5c6576"
    accent: "#1e70e2"
    success: "#229a66"
    warning: "#c48612"
    danger: "#d23e36"
  website:
    page: "#101317"
    elevated: "#181c21"
    text: "#f4f4f1"
    text-body: "#c4c8ce"
    text-muted: "#9da4ae"
    gold: "#e3c180"
    accent: "#91c9ef"
    accent-ink: "#0b1922"
code:
  games/warcraft-3/game/hud/hud_deny_text.c:
    colors.denied: fallback_color
  games/warcraft-3/common/health_bar_colors.h:
    bars.own: BARS_OWN
    bars.ally: BARS_ALLY
    bars.neutral: BARS_NEUTRAL
    bars.enemy: BARS_ENEMY
    bars-safe.own: BARS_SAFE_OWN
    bars-safe.ally: BARS_SAFE_ALLY
    bars-safe.neutral: BARS_SAFE_NEUTRAL
    bars-safe.enemy: BARS_SAFE_ENEMY
  client/cl_launcher_draw.c:
    launcher.page: SETUP_PAGE
    launcher.bar: SETUP_BAR
    launcher.text: SETUP_WHITE
    launcher.text-muted: SETUP_GREY
    launcher.text-disabled: SETUP_OFF
    launcher.attention: SETUP_YELLOW
    launcher.error: SETUP_RED
    launcher.focus: LD_FOCUS
  client/cl_launcher.c:
    launcher.healthy: LN_OK_DOT
  editor/edp_theme.c:
    editor-dark.chrome: EDP_THEME_DARK.chrome
    editor-dark.surface: EDP_THEME_DARK.surface
    editor-dark.raised: EDP_THEME_DARK.raised
    editor-dark.border: EDP_THEME_DARK.border
    editor-dark.text: EDP_THEME_DARK.text
    editor-dark.text-muted: EDP_THEME_DARK.text_muted
    editor-dark.accent: EDP_THEME_DARK.accent
    editor-dark.success: EDP_THEME_DARK.success
    editor-dark.warning: EDP_THEME_DARK.warning
    editor-dark.danger: EDP_THEME_DARK.danger
    editor-light.chrome: EDP_THEME_LIGHT.chrome
    editor-light.surface: EDP_THEME_LIGHT.surface
    editor-light.raised: EDP_THEME_LIGHT.raised
    editor-light.border: EDP_THEME_LIGHT.border
    editor-light.text: EDP_THEME_LIGHT.text
    editor-light.text-muted: EDP_THEME_LIGHT.text_muted
    editor-light.accent: EDP_THEME_LIGHT.accent
    editor-light.success: EDP_THEME_LIGHT.success
    editor-light.warning: EDP_THEME_LIGHT.warning
    editor-light.danger: EDP_THEME_LIGHT.danger
  web/assets/site.css:
    website.page: --bg-page
    website.elevated: --bg-elevated
    website.text: --text
    website.text-body: --text-body
    website.text-muted: --text-muted
    website.gold: --gold
    website.accent: --accent-bright
    website.accent-ink: --accent-ink
sources:
  - resource: UI/FrameDef/UI/EscMenuTemplates.fdf
    title: Warcraft III 1.29.2, the in-game menu's text templates
generated: { by: claude-code/claude-opus-5-6, at: "2026-12-22" }
---

# Color

A color stands for a meaning. Choose the meaning, then take the color that has it on your surface.

## Game and main menu

| Token | Means |
|---|---|
| `{colors.label}` | gold: something with a name. Labels, headings, the words of a checkbox and of a button |
| `{colors.value}` | white: how it is. Titles, a pop-up's chosen name, a value, a note |
| `{colors.hotkey}` | white inside gold: the key that does it |
| `{colors.disabled}` | grey: the words of a button that can't be pressed now |
| `{colors.shadow}` | under every text, 0.002 to the right and down |
| `{colors.denied}` | the word over a denied unit. Cool white, since gold's yellow and damage's red are taken |

These are retail's own, from its templates. A frame copied from retail has them already. Write a color code
(`|cffRRGGBB`) only for a part of a text, as the hotkey is.

A checkbox, pop-up or slider that can't be changed now goes grey itself, with retail's grey art. Its label stays gold and
its value stays white, so the player can still read what it is and how it stands.

Player colors belong to the players. A mark in a player's color always means that player, so nothing else on the
battlefield may use one ([team colors](../../games/warcraft-3/team-colors.md)).

Whose unit it is has four colors of its own, for the bars over units when the player asks for them
([health bar colors](../../games/warcraft-3/health-bar-colors.md)). The second set stays apart for every kind of color
blindness.

| Side | By side | Blue and orange |
|---|---|---|
| Own | `{bars.own}` | `{bars-safe.own}` |
| Ally | `{bars.ally}` | `{bars-safe.ally}` |
| Neutral, creeps too | `{bars.neutral}` | `{bars-safe.neutral}` |
| Enemy | `{bars.enemy}` | `{bars-safe.enemy}` |

## Launcher, World Editor and website

| Means | Launcher | Editor | Website |
|---|---|---|---|
| Background | `{launcher.page}` | `{editor-dark.surface}`, `{editor-light.surface}` | `{website.page}` |
| Text | `{launcher.text}` | `{editor-dark.text}`, `{editor-light.text}` | `{website.text}` |
| Second text | `{launcher.text-muted}` | `{editor-dark.text-muted}`, `{editor-light.text-muted}` | `{website.text-muted}` |
| Look here | `{launcher.attention}` | `{editor-dark.warning}`, `{editor-light.warning}` | `{website.gold}` |
| Wrong | `{launcher.error}` | `{editor-dark.danger}`, `{editor-light.danger}` | |
| Good | `{launcher.healthy}` | `{editor-dark.success}`, `{editor-light.success}` | |
| What you can press | the edition's accent | `{editor-dark.accent}`, `{editor-light.accent}` | `{website.accent}` with `{website.accent-ink}` on it |

An accent is for what can be pressed or is chosen, never for decoration. The launcher's and the website's change with
the edition, ice blue for The Frozen Throne and gold for Reign of Chaos.

## Do

- Name the token in code. The launcher has `SETUP_*` and `LD_*`, the editor `Edp_Theme()`, the website CSS variables.
- Say it a second way: a tick, a word, a shape ([accessibility](../guidelines/accessibility.md)).

## Don't

- Don't write a new RGB value beside the palette. If a meaning is missing, add it to the palette and to this page.
  `oww design` compares this page with the code and fails when they differ.

## Related

- [Type](type.md)
- [Surfaces](surfaces.md)
