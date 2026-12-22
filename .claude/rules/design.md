---
paths:
  - "docs/design/**"
  - "docs/options-pages.md"
  - "games/warcraft-3/common/options_*.h"
  - "games/warcraft-3/menu/**"
  - "games/warcraft-3/game/hud/**"
  - "client/cl_launcher*"
  - "client/cl_peers*"
  - "editor/**"
  - "games/warcraft-3/editor/**"
  - "web/**"
---

# Design system

[docs/design](../../docs/design/index.md) is the one place for how things look and behave: which control,
what a page of Options holds, words, colors, type, spacing, marks over the battlefield. Its first table goes
from your task to the page. Read that page before you change what a player sees. Search the folder for a
function or file name to find the page about it.

- Retail 1.29.2 first: its frame, place, color and word. The design system says what retail leaves open.
- Two states are a checkbox, three to eight named choices a pop-up, a range a slider. Never a list of On and
  Off ([choosing a control](../../docs/design/guidelines/choosing-a-control.md)).
- A setting is a row in `common/options_controls.h` and a line in `common/options_pages.h`. Both Options
  screens make it from there, so never build a row in one of them. Follow
  [adding a setting](../../docs/design/patterns/adding-a-setting.md).
- What we add to 1.29.2 is on from the start with one switch, unless it changes what a key does, how the whole
  game looks or costs frames ([additions are opt-out](../../docs/design/guidelines/additions-are-opt-out.md)).
- Use the named color, size and distance. A new one gets a name in `docs/design/foundations/` first.

## Changing a rule

- Change the page, its example and the code in one PR. Say in the page why the rule is so, and what was
  measured. A page's header names its surfaces (`applies_to`), code (`symbols`), values (`tokens`) and
  drawings (`examples`).
- `python3 tools/oww.py design` checks links, names, values, examples and the table of every setting. With
  `--write` it brings that table and `styles/tokens.css` up to date.
- Look at the pictures: both Options screens at 1280x720, or `docs/design/` on the
  [design site](../../docs/website.md#the-design-pages).
