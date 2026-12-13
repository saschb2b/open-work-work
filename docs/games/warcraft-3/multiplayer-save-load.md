# Saving and loading a multiplayer game

Retail 1.29.2 lets the players of a LAN game save it and load it into a new lobby. Open Work Work does not yet: its
game menu offers Save and Load in single player only (`MenuConfigureMainSaveLoad` in
`games/warcraft-3/game/hud/hud_menu.c`). This page holds what 1.29.2 does, measured, for the parts of issue
[#554](https://github.com/saschb2b/open-work-work/issues/554) still to come. Pausing a LAN game is done:
[Multiplayer pause](pause-and-modal-ui.md#multiplayer-pause).

## What 1.29.2 does

Measured 2026-12-13 with two 1.29.2 instances under Wine (host "ahosty", guest "aguesty", Booty Bay, no computers).

| What | 1.29.2 |
|---|---|
| Save Game in the game menu | enabled for every player (host and guest); a referee's too; an observer's disabled |
| The Save panel | lists only multiplayer saves (empty at first), an empty name box; the game runs on while it is open |
| Saving | every screen dims for a moment under a "Saving Game..." box (`SAVING_GAME`): white text for the saver, green for the others |
| The file | `<user>/Saved Games/Warcraft III/Multiplayer/<name>.w3z` |
| Where it lands | the host's save was written on both machines (1380113 and 1377777 bytes); a guest's save only on the guest's |
| How often | after one save that player's Save Game stayed disabled (still four minutes later) |
| Load Game in the game menu | disabled in a multiplayer game |
| Load on the LAN screen | "Load Game" beside Create Game opens "Load Multiplayer Saved Game" (`LOAD_MULTIPLAYER_SAVED_GAME`): the saves with their map's preview, Load Game and Back |
| The lobby a save makes | the saved rows, every popup locked: the host's own row, the other saved player's row "Open" |
| On the LAN list | "Local Game (ahosty) (1/2)", no tag |
| Start with a saved player missing | allowed: the countdown runs, the save loads, the missing player "has left the game." (the host won the melee at once) |

Not measured: a guest joining a loaded game's lobby. Under Wine the guest joined and left at once every time ("aguesty
has joined the game. / aguesty has left the game." in the host's lobby), also with the host's save file copied over its
own. Whether the guest's own copy matters, how a row is matched to a player (by name?) and whether pause timeouts
survive a load are open.

## How to measure it again

Two retail instances on one machine, each with its own Wine prefix, network namespace and Xvfb display (the method in
[lobby picks](../../architecture/lobby-picks.md#what-retail-does)): both enter Local Area Network, the host creates a
game, the guest joins, the host starts. In game: Menu (F10), then Save Game, a name, Save. After the game: the LAN screen's Load Game.
