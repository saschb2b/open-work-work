#!/usr/bin/env python3
"""Guard both sides of the flat, typed game module ABI against silent growth."""
from pathlib import Path
import re
import sys

HEADER = Path(__file__).resolve().parents[1] / "server/game.h"
# The export table also exposes the engine's existing view of the entity array.
# Allow only these exact data fields, not arbitrary pointers or nested APIs.
EXPORT_DATA = {
    "edict_t *edicts",
    "int num_edicts",
    "int max_edicts",
    "int max_clients",
    "int edict_size",
}
FORBIDDEN_IMPORTS = {
    "MenuAction", "QueueMovie", "QueueModelCinematic", "LoadingFrame",
    "SaveLocalClientState",
}


def single_parameter_list(params):
    # The closing parenthesis of the outer list must end the declaration.
    # In particular, reject "(*A)(void), (*B)(void)" as one counted slot.
    depth = 0
    for index, char in enumerate(params):
        if char == "(":
            depth += 1
        elif char == ")":
            depth -= 1
            if depth == 0:
                return index == len(params) - 1
    return False


def audit(source, table, budget, data=(), forbidden=()):
    body = re.search(rf"\bstruct {table}\s*\{{(.*?)\n\}};", source, re.S)
    if not body:
        raise ValueError(f"{table}: declaration not found")

    entries = []
    for decl in body[1].split(";"):
        decl = " ".join(decl.split())
        if not decl or decl in data:
            continue
        # One trailing __attribute__((...)) is allowed: gi.error is declared noreturn with a printf format.
        decl = re.sub(r"\s*__attribute__\s*\(\((?:[^()]|\([^()]*\))*\)\)$", "", decl)
        field = re.fullmatch(r"[^#{}()]+\(\*([A-Za-z_]\w*)\)\s*(\([^#{}]*\))", decl)
        if not field or not single_parameter_list(field[2]):
            raise ValueError(f"{table}: expected a flat typed callback: {decl}")
        entries.append(field[1])

    wrong = set(forbidden).intersection(entries)
    if wrong or len(entries) > budget:
        raise ValueError(f"{table}: {len(entries)}/{budget} callbacks; "
                         f"forbidden callbacks: {', '.join(sorted(wrong)) or 'none'}")
    return len(entries)


def main():
    source = re.sub(r"/\*.*?\*/|//[^\n]*", "", HEADER.read_text(), flags=re.S)
    for table, budget, data, forbidden in (
        # 31: ClientIsLocal, whether a player plays at this machine (a multiplayer save's copy on it).
        # 32: SendStorage, a multiplayer save copied to the guests' machines, as 1.29.2 wrote the host's on each.
        # 33: FinishReplay, the replay ended once the score screen is sent, so Save Replay keeps it whole as 1.29.2's.
        # 34: UnicastView, what follows one machine's selection or camera sent to that machine of a shared seat (#1318).
        # 35: ViewName, the person at one machine of a shared seat, so a chat line it types names it (#1322).
        # 36: MovePlayerToTeam, a Test Map slot's team seated by the lobby's own team move (#549).
        ("game_import", 36, (), FORBIDDEN_IMPORTS),
        # 29: PlayerConnection (LAN rejoin), one export for the lost/returned/gone family, as Checkpoint is for saves.
        # 30: GetSaveLobby, a multiplayer save's players read for the lobby that loads it, as 1.29.2's load lobby.
        # 31: ClientUserText, a player's own CustomKeys.txt from its client, as 1.29.2 read each machine's own.
        # 32: PausedFrame, the real time a paused game stands still, so its text messages time out as 1.29.2's do.
        # 33: ClientStorageReady, the receipt that lets a guest keep a named copy of this game's replay.
        # 34: RecordPlayer, a computer's fog sent to its entity while a replay records its perspective (#638).
        # 35: WritePlayerState, what a player's view holds written again into a replay's STATE record (#639).
        # 36: ObserverSeat, whether a free map player may take a late observer, and seating it (server/sv_observe.c),
        #     with the host's broadcast delay for it (server/sv_delay.c, #1261).
        # 37: ClientView, which machine of a shared seat the server acts for, each with its own camera and selection.
        # 38: CanSeePoint, whether a player sees a world point, so a sound there reaches only who sees it (#2203).
        # 39: CanHost, whether a player's machine may hold the whole game and go on with it (#2936): no observer, no map
        #     with Host Keeps Saves.
        # 40: CopyGame, the running game written for another machine: a save without the flush to disk or a save's traces.
        # 41: HostTransfer, one export for the news of a host that leaves, stays or is followed by another.
        # 42: RecallEntity, what a player remembers of an entity out of its sight, which a replay's full view must not
        #     show (#3249).
        # 43: SaveIsForeign, whether another version of the game wrote a save, for the Load list to say so (#2968).
        ("game_export", 43, EXPORT_DATA, ()),
    ):
        try:
            print(f"game-abi-audit: {table} {audit(source, table, budget, data, forbidden)}/{budget} callbacks")
        except ValueError as error:
            sys.exit(f"game-abi-audit: {error}")


if __name__ == "__main__":
    main()
