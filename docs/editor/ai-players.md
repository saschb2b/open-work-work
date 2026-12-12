# Players and map texts for the AI bridge

Part of the [map editor](../editor.md), for the [live AI bridge](ai-bridge.md).

The bridge could sculpt, place and script a map but not say who plays it: a new map has player 1 alone, `ed_spawn`
refused every other owner, and the map kept World Editor's placeholder name. `ed_player` and `ed_mapinfo` do what
the Scenario dialog's Players page and Map Properties' Description page do ([scenario](scenario.md),
[map properties](map-properties.md)).

| Command | Arguments | What it does |
|---|---|---|
| `ed_player` | `<number> <user\|computer\|neutral\|rescuable\|none> [selectable\|human\|orc\|undead\|nightelf] [name...]` | A player slot's controller, race and name. An empty slot given a controller becomes a player with a start location placed beside the others, Human and named "Player n" (`WESTRING_PLAYER`) unless a race and a name are given; `none` takes the player and its start locations out. Numbers count from 0, as `ed_spawn`'s owner. Replies `player N control= race= name="..." start=x,y` |
| `ed_mapinfo` | `[<name\|author\|desc\|players> <text...>]` | One of Map Properties' texts: the map's name, author, description and suggested players, each a `war3map.wts` entry. Without arguments it lists the four (`mapinfo name="..."`) |

Each change is one undoable edit of the dialogs' own kind (`CMD_PROPS` through `Ed_WorkOpen` and `Ed_WorkOK`):
`war3map.j`'s World Editor parts are written again from the new `war3map.w3i`, and the melee rule judges the map
again ([melee maps](melee.md)). A name or text may be quoted whole or given as words. A start location placed for a
new player is moved with `ed_move_obj units <index> <x> <y>`, and the player's start follows it. `ed_info`'s
`players` line now gives each player's name, not its `TRIGSTR_` key.

A two-player melee map from a new one:

```text
ed_newmap 96 96 L
ed_player 1 user
ed_mapinfo name Twin Rivers
ed_mapinfo players 1v1
ed_list units                    // the two start locations, to move with ed_move_obj
```

| File | Role |
|---|---|
| `games/warcraft-3/editor/ed_ai_scen.c` | `ed_player`, `ed_mapinfo`, `Ed_AIWts` |
| `games/warcraft-3/common/w3_scenario.c` | `W3_AddPlayer`, `W3_RemovePlayer`: the Players page's own player and start location rules |

- **Checks:** `editor_ai_players.ed_player_and_ed_mapinfo_edit_players_and_texts_undoably`
  (`games/warcraft-3/tests/test_editor_ai_players.c`, `make test-commands`) turns an empty slot on with a controller,
  race and name, sets the four texts, undoes and redoes the five edits, turns the player off with its start location,
  refuses bad words and slots, and reads the saved map back through the game's codecs, in both editions.
- **Not yet:** forces, ally priorities and the techtree have no command; the Scenario dialog edits them.
