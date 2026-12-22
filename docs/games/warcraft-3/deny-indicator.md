# Deny Indicator

An Interface option beyond 1.29.2, after Reforged 2.0's
([patch 2.0.0](https://news.blizzard.com/en-us/article/24167122/warcraft-iii-reforged-patch-notes-patch-2-0-0)):
when a unit dies to its owner's or an ally's attack, a floating **Denied** shows over it for every player who sees
the death (issue [#566](https://github.com/saschb2b/open-work-work/issues/566)). It is on until a player turns it off
for themselves, as the [owner decided](../../project-decisions.md#beyond-retail) for such additions.

**Not measured against Reforged.** There is no Reforged install here, so its marker (icon or text, colour, timing)
is unknown. The look below is this project's own, chosen with the `game-design` skill (its interface page's
readability floor and accessibility page's rule never to carry information on colour alone).

## The option

| Row | Cvar | Values |
|---|---|---|
| Deny Indicator (Options, Interface, both screens) | `cl_deny_indicator` | OFF (0) or ON (1, the default); each player's own |

It is a popup row in `gameplay_rows` (`games/warcraft-3/common/video_options.h`), below Game Timer, so the main
menu and the Esc dialog both show it ([Gameplay and Sound options](../../gameplay-and-sound-options.md)).

## What decides a deny

`G_DenyEvent` (`games/warcraft-3/game/hud/hud_deny_text.c`), called where damage takes a unit's last hit point
(`attack_hit_reacts`, `skills/s_attack.c`), whether an attack's, a spell's or a script's:

- the killer exists and is not the victim itself;
- the victim is on the killer's side, as the word `friend` in a target list means it (`S_SharesSpells`): the player's own
  unit, or one of an ally the player shares spells with, as every ally of a team is. An enemy's kill is no deny;
- the victim does not come back by Reincarnation or an Ankh.

Two groups of units were marked at first, which nobody noticed while the option was off:

- **Critters and units waiting for their rescue.** Every player is passive to them, and `ALLIANCE_PASSIVE` alone counted
  as an ally, so the word stood over each sheep a player killed.
- **Units that a spell gives up without damage:** Dark Ritual, Death Pact, Unsummon Building, the wolves a new Feral
  Spirit replaces and the oldest skeletons once Raise Dead is at its limit. `unit_die` asked for every death with a
  killer.

## Who is told, who sees it

- **Fog.** The text goes to every connected player who sees the dying unit (`G_UnitTextViewers`, as a miss text
  does), the enemy included: a deny is news for the side that lost the experience. A player who does not see the
  unit gets nothing, not even its position. Nor does one in a cutscene, whose script may let its units kill each other.
- **The option.** The text is `UI_TEXT_OPTION` + `cl_deny_indicator` + `UI_TEXT_OPTION` + `Denied`
  (`common/shared.h`). The client's `CL_OptionText` (`client/cl_scrn.c`) shows the word only while that player's
  cvar is on; with it off the message takes no floating-text slot (`client/cl_tent.c`). The server needs no client
  preference, so a LAN guest's choice works without the host knowing it, as with Enhanced Tooltips.
- **Wire.** An ordinary `TE_FLOATING_TEXT`; the marker is bytes inside its string. No message layout or snapshot
  field changed, so `BZ_PROTOCOL_VERSION` stays.

## How it looks

| Property | Value | Why |
|---|---|---|
| Text | `Denied` | a word, not colour alone; a bare `!` reads like a critical strike's `123!` |
| Colour | 230, 230, 255 | cool white: not the bounty's yellow, not damage's red |
| Lifetime, fade start | 1.5 s, 0.75 s | a confirmation, shorter than a critical strike's 5 s |
| Rise | 0.03 of the view's height a second | the bounty text's stock rise |
| Height | 0.024 UI units | the gold text's size |

A map may restyle it with `DenyTextColor`, `DenyTextLifetime`, `DenyTextFadeStart`, `DenyTextHeight` and
`DenyTextVelocity` in its `UI\MiscData.txt` (`G_MiscFloatingText` reads `<name>Text*`); stock data has none.

## Tests

- `games/warcraft-3/game/tests/t_deny_indicator.c`: an owner's and an ally's kill tell every player who sees it, an
  enemy's kill tells nobody, nor does a critter's death, a sacrifice or a unit that comes back, and fog and a cutscene
  hide it (`tools/oww.py test wc3-engine 'wc3_deny_indicator.*'`).
- `games/warcraft-3/tests/test_client_text_option.c`: the option off shows nothing (`tools/oww.py test core
  'client_screen.option_text*'`).
