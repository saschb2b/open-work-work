#!/usr/bin/env python3
"""Generate redistributable Warcraft III integration maps.

    wc3fixturegen.py <dir>                 two-player transport map
    wc3fixturegen.py <dir> fixed           the transport map with Fixed Player Settings, an Orc and a Night Elf
    wc3fixturegen.py <dir> forces          four players in two named forces, two users and two computers
    wc3fixturegen.py <dir> fixedcpu        two users against two computers under Fixed Player Settings
    wc3fixturegen.py <dir> plain           the transport map without Use Custom Forces
    wc3fixturegen.py <dir> solo            one user against a computer under Fixed Player Settings, a mission's shape
    wc3fixturegen.py <dir> lobby|direct|adjustable    five-player map launch fixture
    wc3fixturegen.py <dir> scenario        two-player map whose war3map.j is in World Editor's form, for maptool -scenario
    wc3fixturegen.py <dir> regions         the direct launch map with an empty war3map.w3r and war3map.w3c
    wc3fixturegen.py <dir> weather         the direct launch map in TFT's format with weather in war3map.w3i, in
                                           war3map.w3r and in its script, as (2)EchoIsles.w3x has it
    wc3fixturegen.py <dir> script          <dir>/war3map.j: the direct launch's script with a timer trigger typed in,
                                           which maptool -script puts in Maps/Launch-script.w3m (docs/editor.md)
    wc3fixturegen.py <dir> newmap-script   <dir>/war3map.j: the script pasted into a map New Map makes, which
                                           maptool -script puts in Maps/Launch-newmap.w3m and .w3x (docs/editor.md)
    wc3fixturegen.py <dir> codec-<name>    every map file the codecs read, in one of the CODEC_MAPS formats
    wc3fixturegen.py <dir> pathing         the map editor's pathing map: the RoC codec map on its own terrain
    wc3fixturegen.py <dir> pathing-tft     the same map in The Frozen Throne's format (.w3x, war3map.doo version 8)
    wc3fixturegen.py <dir> pathtex         the PathTextures\\*.tga its doodads stamp, the models its shadows are
                                           baked from and the minimap's textures, for the editor's War3.mpq

A codec map is a folder of files named as in the archive (war3mapImported/Readme.txt is war3mapImported\\Readme.txt);
games/warcraft-3/game.mk packs each into Maps/Codec/<name>.w3m or .w3x.
"""

from pathlib import Path
import math
import struct
import sys

TRANSPORT_SCRIPT = (
    "function config takes nothing returns nothing\nendfunction\n"
    "function main takes nothing returns nothing\n"
    "call FogMaskEnable(false)\ncall FogEnable(false)\n"
    "call CreateUnit(Player(0), 'hfoo', -768.0, 0.0, 0.0)\n"
    "call CreateUnit(Player(1), 'hfoo', 768.0, 0.0, 0.0)\nendfunction\n")

# Map launch fixture: W3I players 0-3 are User slots and player 4 is Neutral.
# config() repeats WorldEdit's InitCustomPlayerSlots for the User slots and
# deliberately disagrees with the W3I for player 4 (Neutral vs. Creep).
LAUNCH_CONFIG = (
    "function config takes nothing returns nothing\n"
    "call SetPlayerController(Player(0), MAP_CONTROL_USER)\n"
    "call SetPlayerController(Player(1), MAP_CONTROL_USER)\n"
    "call SetPlayerController(Player(2), MAP_CONTROL_USER)\n"
    "call SetPlayerController(Player(3), MAP_CONTROL_USER)\n"
    "call SetPlayerController(Player(4), MAP_CONTROL_CREEP)\n"
    "endfunction\n")

# What main() must see. The lobby launch uses slots Human (occupied),
# Computer, Closed and Open (unoccupied) for players 0-3 and offers no slot
# for the Neutral player 4. On direct launch, fixed settings keep the other User
# slots empty. Without that bit, Test Map seats one Normal computer.
LAUNCH_EXPECT = {
    "lobby": (("USER", "PLAYING"), ("COMPUTER", "PLAYING"), ("NONE", "EMPTY"),
              ("NONE", "EMPTY"), ("CREEP", "EMPTY")),
    "direct": (("USER", "PLAYING"), ("USER", "EMPTY"), ("USER", "EMPTY"),
               ("USER", "EMPTY"), ("CREEP", "EMPTY")),
    "adjustable": (("USER", "PLAYING"), ("COMPUTER", "PLAYING"), ("USER", "EMPTY"),
                   ("USER", "EMPTY"), ("CREEP", "EMPTY")),
}

pack = lambda fmt, *values: struct.pack("<" + fmt, *values)
string = lambda value: value.encode() + b"\0"
fourcc = lambda code: struct.unpack("<I", code.encode())[0]


# The scenario launch fixture's war3map.j: World Editor's parts empty (its globals, its Players
# section, config, the player and team functions, main starting with the camera bounds) for maptool -scenario to fill
# as the editor's Scenario dialog does (docs/editor/map-script.md). InitCustomTriggers, which main calls
# and the generator leaves alone, asserts what that edit makes: a third player, a Computer, every player
# in one force with allied victory, and Footman unavailable to each.
SCENARIO_RULE = "//" + "*" * 75 + "\n"
SCENARIO_ASSERTS = (
    ("GetPlayerController(Player(0)) == MAP_CONTROL_USER", "scenario controller 0"),
    ("GetPlayerController(Player(1)) == MAP_CONTROL_USER", "scenario controller 1"),
    ("GetPlayerController(Player(2)) == MAP_CONTROL_COMPUTER", "scenario controller 2"),
    ("GetPlayerState(Player(2), PLAYER_STATE_ALLIED_VICTORY) == 1", "scenario allied victory 2"),
    ("GetPlayerAlliance(Player(0), Player(2), ALLIANCE_PASSIVE)", "scenario alliance 0 2"),
    ("GetPlayerAlliance(Player(2), Player(1), ALLIANCE_PASSIVE)", "scenario alliance 2 1"),
    ("GetPlayerTechMaxAllowed(Player(0), 'hfoo') == 0", "scenario footman 0"),
    ("GetPlayerTechMaxAllowed(Player(2), 'hfoo') == 0", "scenario footman 2"),
)


def scenario_section(title):
    return SCENARIO_RULE + "//*\n//*  " + title + "\n//*\n" + SCENARIO_RULE + "\n"


def scenario_script():
    script = scenario_section("Global Variables") + "globals\n    // Generated\nendglobals\n\n"
    script += "function InitGlobals takes nothing returns nothing\nendfunction\n\n"
    script += scenario_section("Triggers") + "function InitCustomTriggers takes nothing returns nothing\n"
    for test, message in SCENARIO_ASSERTS:
        script += f"    call BJassAssert({test}, \"{message}\")\n"
    script += "    call MeleeStartingAI()\nendfunction\n\n"
    script += scenario_section("Players")
    script += "function InitCustomPlayerSlots takes nothing returns nothing\nendfunction\n\n"
    script += "function InitCustomTeams takes nothing returns nothing\nendfunction\n\n"
    script += scenario_section("Main Initialization") + "function main takes nothing returns nothing\n"
    script += "    call SetCameraBounds( 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0 )\n    call InitBlizzard(  )\nendfunction\n\n"
    return script + scenario_section("Map Configuration") + "function config takes nothing returns nothing\nendfunction\n"



def launch_script(kind):
    script = LAUNCH_CONFIG + "function main takes nothing returns nothing\n"
    for number, (control, slot) in enumerate(LAUNCH_EXPECT[kind]):
        script += (f"call BJassAssert(GetPlayerController(Player({number})) == MAP_CONTROL_{control}, "
                   f"\"{kind} main controller {number}\")\n"
                   f"call BJassAssert(GetPlayerSlotState(Player({number})) == PLAYER_SLOT_STATE_{slot}, "
                   f"\"{kind} main slot state {number}\")\n")
    return script + "call MeleeStartingAI()\nendfunction\n"


# The map editor's script test (docs/editor/script.md): what test_editor_script.c types into Launch-direct's script, a
# timer trigger before config() and its registration at main()'s end. Its gold, 3217, is no game's start value.
SCRIPT_TRIGGER = (
    "function ScriptGold takes nothing returns nothing\n"
    "call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 3217)\n"
    "endfunction\n"
    "function ScriptInit takes nothing returns nothing\n"
    "local trigger t = CreateTrigger()\n"
    "call TriggerRegisterTimerEvent(t, 0.5, false)\n"
    "call TriggerAddAction(t, function ScriptGold)\n"
    "endfunction\n")
SCRIPT_CALL = "call ScriptInit()\n"


def edited_script():
    script = launch_script("direct")
    end = script.rindex("endfunction\n")
    return SCRIPT_TRIGGER + script[:end] + SCRIPT_CALL + script[end:]


# The weather launch fixture (docs/games/warcraft-3/weather.md): stock (2)EchoIsles.w3x's shape. war3map.w3i names the
# global weather RAlr and war3map.w3r's region RLlr, and the script creates each as World Editor writes it: the global
# one over the whole map at the start of main(), the region's in CreateRegions.
WEATHER_REGION = (-512, -256, -256, 256)
WEATHER_SCRIPT = (
    "globals\nrect gg_rct_Rain = null\nendglobals\n"
    "function CreateRegions takes nothing returns nothing\n"
    "local weathereffect we\n"
    "set gg_rct_Rain = Rect( {:.1f}, {:.1f}, {:.1f}, {:.1f} )\n".format(*WEATHER_REGION) +
    "set we = AddWeatherEffect( gg_rct_Rain, 'RLlr' )\n"
    "call EnableWeatherEffect( we, true )\n"
    "endfunction\n")
WEATHER_MAIN = (
    "local weathereffect we\n"
    "set we = AddWeatherEffect( Rect(-2048.0,-2048.0,2048.0,2048.0), 'RAlr' )\n"
    "call EnableWeatherEffect( we, true )\n"
    "call CreateRegions(  )\n")


def generate_weather(directory):
    main = "function main takes nothing returns nothing\n"
    script = WEATHER_SCRIPT + launch_script("direct").replace(main, main + WEATHER_MAIN)
    generate(directory, "Map launch fixture (weather)", (1, 1, 1, 1, 3), script, flags=0x60, weather="RAlr")
    region = pack("4f", *WEATHER_REGION) + string("Rain") + pack("2I", 0, fourcc("RLlr")) + string("")
    write_files(directory, {"war3map.w3r": pack("2I", 5, 1) + region + pack("4B", 255, 255, 255, 255)})


# What test_editor_newmap.c pastes into the map File > New Map makes (docs/editor/new-map.md), which has no script:
# config() sets up its one player, main() checks it. maptool -script -j puts the same into Launch-newmap.
NEWMAP_SCRIPT = (
    "function config takes nothing returns nothing\n"
    "call SetPlayerController(Player(0), MAP_CONTROL_USER)\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "call BJassAssert(GetPlayerController(Player(0)) == MAP_CONTROL_USER, \"newmap main controller 0\")\n"
    "call BJassAssert(GetPlayerSlotState(Player(0)) == PLAYER_SLOT_STATE_PLAYING, \"newmap main slot state 0\")\n"
    "endfunction\n")


def generate(directory, name, players, script, flags=0x40, races=None, force=3, teams=None, weather=None,
             player_flags=None):
    directory.mkdir(parents=True, exist_ok=True)
    # ROC W3I v18, 32x32 tiles, one team holding every player. flags 0x40 is Use Custom Forces; races default to Human;
    # force is the team's flags (3: allied, allied victory). weather writes TFT's format 25 instead, whose global
    # weather is that rawcode, with no loading or prologue model, fog, sound or light environment or water tint.
    # player_flags are each player's W3I flags (1: fixed start position, 2: race selectable); 1 for all without it.
    tft = weather is not None
    info = pack("3I", 25 if tft else 18, 1, 6072 if tft else 6060)
    for value in (name, "Open Work Work", "Generated test map", str(len(players))):
        info += string(value)
    info += pack("8f4i2IIcI", -1536, -1536, -1536, 1536, 1536, 1536, 1536, -1536,
                 4, 4, 4, 4, 24, 24, flags, b"L", 0xFFFFFFFF)
    model = b"\0" if tft else b""
    info += model + b"\0" * 3 + pack("I", 0) + model + b"\0" * 3
    if tft:
        info += pack("I3f4BI", 0, 0, 0, 0, 0, 0, 0, 0, fourcc(weather)) + b"\0\0" + pack("4B", 0, 0, 0, 0)
    info += pack("I", len(players))
    for number, player_type in enumerate(players):
        info += pack("4I", number, player_type, races[number] if races else 1,
                     player_flags[number] if player_flags else 1) + string(f"Player {number + 1}")
        info += pack("2f2I", -256 + number * 512, 0, 0, 0)
    mask = (1 << len(players)) - 1
    # Format 18 ends with the upgrade, tech and random unit tables: no random item tables (that count is 25+). An
    # extra zero here was a 4-byte tail every RoC reader skipped; the map codecs keep tails, so it is gone.
    # teams names each force with its player mask; without it one "Team 1" holds every player.
    teams = teams or (("Team 1", mask),)
    info += pack("I", len(teams)) + b"".join(pack("2I", force, players_in) + string(team) for team, players_in in teams)
    info += pack("3I", 0, 0, 0) + (pack("I", 0) if tft else b"")  # 25 adds the random item tables' count
    (directory / "war3map.w3i").write_bytes(info)
    terrain = b"W3E!" + pack("IcI", 11, b"L", 0)
    terrain += pack("I", 1) + b"Ldrt" + pack("I", 0)
    terrain += pack("2I2f", 33, 33, -2048, -2048)
    terrain += pack("2H3B", 0x2000, 0x2000, 0, 0, 2) * (33 * 33)
    (directory / "war3map.w3e").write_bytes(terrain)
    for file_name in ("war3map.doo", "war3mapUnits.doo"):
        data = b"W3do" + pack("3I", 8, 11, 0)
        if file_name == "war3map.doo":
            data += pack("2I", 0, 0)
        (directory / file_name).write_bytes(data)
    (directory / "war3map.wpm").write_bytes(b"MP3W" + pack("3I", 0, 128, 128) + bytes(128 * 128))
    (directory / "war3map.j").write_bytes(script.encode())  # \n on every system, as the map editor types it


# The direct launch map with war3mapUnits.doo holding what a World Editor 1.29.2 click places (w3_units.c): a footman
# of player 0 and a gold mine of Neutral Passive, 27 in the w3i's 1.29 numbering, with 12500 gold. maptool -units
# -set changes them as the Unit Properties dialog does (docs/editor/object-properties.md); test-wc3-map-launch plays
# both maps with wc3_load_units_from_map_data 1, as its script creates no units.
def generate_placed(directory):
    generate(directory, "Map launch fixture (placed)", (1, 1, 1, 1, 3), launch_script("direct"), flags=0x60)
    data = b"W3do" + pack("3I", 8, 11, 2)
    for n, (code, player, x, angle) in enumerate((("hfoo", 0, -256, 1.0), ("ngol", 27, 320, 4.712389))):
        data += pack("2I3ff3f", fourcc(code), 0, x, 128, 0, angle, 1, 1, 1) + pack("BI2B", 2, player, 0, 0)
        data += pack("3i", -1, -1, -1) + drop_sets([]) + pack("If", 12500, -1.0) + pack("4I", 1, 0, 0, 0)
        data += pack("2I", 0, 0) + pack("2I", 0, 1) + pack("2i", -1, -1) + pack("I", n)
    (directory / "war3mapUnits.doo").write_bytes(data)


# Codec maps: one per war3map.w3i format the codecs keep. game is the version of the game that saved the map (w3i
# format 28+), which selects placement skins (1.32+) and camera local rotations (1.31+). doo is the placement version
# and subversion, obj the object data version, w3e the terrain version.
CODEC_MAPS = {
    "RoC": dict(ext="w3m", w3i=18, game=None, doo=(7, 9), obj=1, w3e=11),
    "TFT": dict(ext="w3x", w3i=25, game=None, doo=(8, 11), obj=2, w3e=11),
    "F28": dict(ext="w3x", w3i=28, game=(1, 31, 1, 12164), doo=(8, 11), obj=2, w3e=11),
    "F31": dict(ext="w3x", w3i=31, game=(1, 32, 10, 18820), doo=(8, 11), obj=3, w3e=11),
    "F32": dict(ext="w3x", w3i=32, game=(1, 36, 0, 20257), doo=(8, 11), obj=3, w3e=11),
    "F33": dict(ext="w3x", w3i=33, game=(2, 0, 0, 22104), doo=(8, 11), obj=3, w3e=12),
}


def drop_sets(sets):
    return pack("I", len(sets)) + b"".join(pack("I", len(s)) + b"".join(pack("2I", *d) for d in s) for s in sets)


def codec_w3i(m, name):
    f = m["w3i"]
    data = pack("3I", f, 12, 6072 if f >= 25 else 6052) + (pack("4I", *m["game"]) if f >= 28 else b"")
    data += string(name) + string("TRIGSTR_002") + string("Codec fixture with every field set") + string("2-4")
    data += pack("8f4i3Ic", -2304, -2240, 2304, 2240, -2304, 2240, 2304, -2240, 2, 2, 1, 3, 36, 36, 0x8C04, b"Y")
    data += pack("I", 3 if f >= 25 else 2)
    data += (string("Objects\\LoadingScreen.mdx") if f >= 25 else b"") + string("Loading text") + string("Title")
    data += string("Subtitle") + pack("I", 1)
    data += (string("Objects\\Prologue.mdx") if f >= 25 else b"") + string("Prologue") + string("") + string("Sub")
    if f >= 25:
        data += pack("I3f4BI", 1, 1000.5, 5000.25, 0.75, 10, 20, 30, 255, fourcc("RAhr"))
        data += string("Lordaeron") + b"Y" + pack("4B", 40, 80, 160, 255)
    data += pack("I", 0) if f >= 28 else b""
    data += pack("2I", 3, 2) if f >= 31 else b""
    data += pack("2I", 3000, 5000) if f >= 32 else b""
    data += pack("I", 1000) if f >= 33 else b""
    data += pack("I", 3)
    for number, (kind, race) in enumerate(((1, 1), (2, 2), (1, 4))):
        data += pack("4I", number * 2, kind, race, number & 1) + string(f"TRIGSTR_{10 + number:03d}")
        data += pack("2f2I", -1600 + number * 1600, 1200 - number * 600, 0x2 << number, 0)
        data += pack("2I", 0x5, 0x10) if f >= 31 else b""
    data += pack("I", 2) + pack("2I", 0x6, 0x5) + string("Force 1") + pack("2I", 0x1C, 0x2) + string("Force 2")
    if f == 28:
        return data  # some maps end after the forces; the codec records which tables follow
    data += pack("I", 2) + pack("4I", 0x1, fourcc("Rhme"), 1, 0) + pack("4I", 0x4, fourcc("Rhar"), 2, 1)
    data += pack("I", 1) + pack("2I", 0x5, fourcc("hfoo"))
    data += pack("I", 1) + pack("I", 0) + string("Random group") + pack("I", 2) + pack("2I", 0, 2)
    data += pack("I", 2) + pack("3I", 60, fourcc("hfoo"), fourcc("ratc")) + pack("3I", 40, fourcc("hkni"), 0)
    if f >= 25:
        data += pack("I", 1) + pack("I", 0) + string("Item table") + pack("I", 2)
        data += pack("I", 2) + pack("4I", 50, fourcc("ratc"), 50, fourcc("rde1")) + pack("I", 0)
    return data


def codec_w3e(m):
    width = height = 5
    data = b"W3E!" + pack("IcI", m["w3e"], b"L", 0) + pack("I", 2) + b"LdrtLgrs" + pack("I", 1) + b"CLdi"
    data += pack("2I2f", width, height, -256, -256)
    for i in range(width * height):
        if m["w3e"] >= 12:
            data += pack("3H2B", 0x2000 + i * 4, 0x1E00, 0x40 | i % 2, i % 16, 0x20 | i % 3)
        else:
            data += pack("2H3B", 0x2000 + i * 4, 0x1E00 | (0x4000 if i % 7 == 0 else 0), 0x10 | i % 2, i % 16, i % 3)
    return data


def codec_doo(m):
    version, sub = m["doo"]
    skin = m["game"] is not None and m["game"][:2] >= (1, 32)
    data = b"W3do" + pack("3I", version, sub, 3)
    for n, code in enumerate(("LTlt", "ATtr", "LOtz")):
        data += pack("2I3ff3f", fourcc(code), n, -300 + n * 200, 100.5, 16, 4.71, 1, 1.25, 1)
        data += pack("I", fourcc(code)) if skin else b""
        data += pack("2B", 2 if n else 0, 100 - n * 10)
        if version >= 8:
            sets = [((fourcc("ratc"), 30), (fourcc("rde1"), 70))] if n == 1 else []
            data += pack("i", -1 if n != 2 else 0)
            data += drop_sets(sets)
        data += pack("I", 100 + n)
    return data + pack("2I", 0, 2) + pack("4I", fourcc("D000"), 0, 3, 2) + pack("4I", fourcc("D001"), 0, 1, 4)


def codec_unit(m, n, code, player, random, skin):
    sub = m["doo"][1]
    data = pack("2I3ff3f", fourcc(code), 0, -500 + n * 150, 300 - n * 40, 0, 1.57, 1, 1, 1)
    data += (pack("I", fourcc(code)) if skin else b"") + pack("BI2B", 2, player, 0, 0) + pack("2i", -1, 75 if n else -1)
    data += pack("i", 1 if n == 1 else -1) if sub >= 11 else b""
    drops = [((fourcc("ratc"), 100),), ((fourcc("rde1"), 40), (fourcc("rde2"), 60))] if n == 1 else []
    data += drop_sets(drops)
    data += pack("If", 12500 if code == "ngol" else 0, -1.0 if n else 500.0)
    data += pack("I", 3 if n == 0 else 1) + (pack("3I", 18, 14, 22) if sub >= 11 else b"")
    items = [(0, fourcc("ratc")), (3, fourcc("rde1"))] if n == 0 else []
    data += pack("I", len(items)) + b"".join(pack("2I", *it) for it in items)
    abilities = [(fourcc("AHbz"), 1, 2), (fourcc("AHab"), 0, 1)] if n == 0 else []
    data += pack("I", len(abilities)) + b"".join(pack("3I", *a) for a in abilities)
    data += pack("I", random & 0xFFFFFFFF)
    if random == 0:
        data += pack("I", 0x02000005)
    elif random == 1:
        data += pack("2I", 0, 1)
    elif random == 2:
        data += pack("I", 2) + pack("4I", fourcc("hfoo"), 70, fourcc("hkni"), 30)
    return data + pack("2i", -1 if n else 2, -1) + pack("I", 200 + n)


def codec_units(m):
    version, sub = m["doo"]
    skin = m["game"] is not None and m["game"][:2] >= (1, 32)
    # Random flags 0 to 2 carry their data; -1 (not random) and other values carry none, such as the 641 the retail
    # (4)Roundabout gives its gold mines and start locations after its first units.
    units = (("Hpal", 0, -1), ("hfoo", 0, 0), ("nfod", 12, 1), ("nmrl", 12, 2), ("ngol", 15, 641), ("sloc", 1, 641))
    data = b"W3do" + pack("3I", version, sub, len(units))
    return data + b"".join(codec_unit(m, n, *u, skin) for n, u in enumerate(units))


# An object file of two records and a custom one without modifications. upgrades: war3map.w3q's, whose modifications
# have level 0, or the level (1 on) for a field with a value per level, and no data pointer, as World Editor writes
# them (docs/editor/upgrades.md); else unit-shaped ones, level 1 and pointer 2 in an extended file. last: the base and
# the modification sets of the second custom one, h001, where a map gives it some (the pathing maps' war3map.w3u).
def codec_object(m, ext, strings, upgrades=False, last=("hpea", [(0, [])]), records=None):
    version = m["obj"]

    def mods(entries):
        out = pack("I", len(entries))
        for code, kind, value, *level in entries:
            out += pack("2I", fourcc(code), kind) + (pack("2I", *(level or (1, 2))) if ext else b"")
            out += string(value) if kind == 3 else pack("f" if kind in (1, 2) else "i", value)
            out += pack("I", 0)
        return out

    def record(base, new, sets):
        out = pack("2I", fourcc(base), fourcc(new) if new else 0)
        if version >= 3:
            return out + pack("I", len(sets)) + b"".join(pack("I", flag) + mods(s) for flag, s in sets)
        return out + mods(sets[0][1])

    if records:  # the file's changed standard objects and its custom ones, each (base, id, sets)
        return pack("I", version) + b"".join(pack("I", len(part)) + b"".join(record(*r) for r in part)
                                             for part in records)
    first = [(0, [("unam", 3, strings[0]), ("uhpm", 0, 500), ("uaen", 1, 1.5)])]
    second = [(0, [("unam", 3, strings[1]), ("ucol", 2, 0.25)])]
    second += [(1, [("unam", 3, "Set 2")])] if version >= 3 else []
    if upgrades:
        first = [(0, [("glvl", 0, 4, 0, 0), ("gglb", 0, 110, 0, 0), ("gnam", 3, strings[0], 1, 0),
                      ("gnam", 3, "Stufe vier", 4, 0), ("gba1", 2, 2.5, 0, 0)])]
        second = [(0, [("gnam", 3, strings[1], 1, 0), ("gar1", 3, "ReplaceableTextures\\CommandButtons\\BTNCodec.blp",
                                                       2, 0), ("gglm", 0, 60, 0, 0), ("gef1", 3, "", 0, 0)])]
        return (pack("I", version) + pack("I", 1) + record("Rhme", None, first) + pack("I", 2)
                + record("Rhme", "R000", second) + record("Rhme", "R001", [(0, [])]))
    return (pack("I", version) + pack("I", 1) + record("hfoo", None, first) + pack("I", 2)
            + record("hkni", "h000", second) + record(last[0], "h001", last[1]))


def codec_wts(m):
    newline = "\r\n" if m["w3i"] >= 25 else "\n"
    lines = ["STRING 1", "{", "Codec fixture", "}", "", "STRING 2", "// author", "{", "Open Work Work", "}", "",
             "STRING 10", "{", "First line", "second line", "}", "STRING 11", "{", "", "}", "STRING 12", "{", "Red",
             "}", ""]
    return ("﻿" if m["w3i"] >= 25 else "") + newline.join(lines)


def codec_files(m, name):
    skin = m["game"] is not None and m["game"][:2] >= (1, 32)
    local = m["game"] is not None and m["game"][:2] >= (1, 31)
    camera = pack("10f", 128, -256, 0, 90, 304, 1650, 0, 70, 5000, 100) + (pack("3f", 1, 2, 3) if local else b"")
    sound = (string("gg_snd_Rain") + string("Sound\\Ambient\\Rain.wav") + string("DefaultEAXON")
             + pack("4I2f2I5fi3f", 0x5, 10, 10, 100, 1.0, 0.0, 0, 1, 600, 10000, 3000, 0, 0, 127, 0, 0, 0))
    region = lambda n, weather: (pack("4f", -512 + n * 256, -256, -256 + n * 256, 256) + string(f"Region {n:03d}")
                                 + pack("2I", n, fourcc(weather) if weather else 0) + string("" if n else "gg_snd_Rain")
                                 + pack("4B", 255, 64 * n, 0, 255))
    objects = {
        "war3map.w3u": False, "war3map.w3t": False, "war3map.w3b": False, "war3map.w3a": True,
    }
    if m["w3i"] >= 25:
        objects.update({"war3map.w3h": False, "war3map.w3q": True})
    if skin:
        objects["war3mapSkin.w3u"] = False
    files = {
        "war3map.w3i": codec_w3i(m, name),
        "war3map.w3e": codec_w3e(m),
        "war3map.doo": codec_doo(m),
        "war3mapUnits.doo": codec_units(m),
        "war3map.w3r": pack("2I", 5, 2) + region(0, None) + region(1, "RAhr"),
        "war3map.w3c": pack("2I", 0, 2) + camera + string("Camera 001") + camera + string("Camera 002"),
        "war3map.w3s": pack("2I", 1, 1) + sound,
        "war3map.wts": codec_wts(m).encode(),
        "war3map.j": b"function main takes nothing returns nothing\r\nendfunction\r\n",
        "war3map.wpm": b"MP3W" + pack("3I", 0, 8, 8) + bytes((i * 7) & 0xCE for i in range(64)),
        "war3map.shd": bytes((i * 13) & 0xFF for i in range(4 * 4 * 16)),
        "war3map.w3d": codec_object(m, m["obj"] >= 2, ("Tree", "Tower")),
        "war3map.imp": pack("2I", 1, 2) + b"\x05" + string("Readme.txt") + b"\x0d" + string("Sounds\\Custom.txt"),
        "war3map.mmp": pack("2I3I4B3I4B", 0, 2, 0, 32, 32, 255, 0, 0, 255, 2, 200, 96, 0, 0, 255, 0),
        "war3mapImported\\Readme.txt": b"An imported file kept byte for byte.\n",
        "Sounds\\Custom.txt": b"Imported with its own path.\n",
        "war3map.wtg": bytes(range(64)),
        "war3map.wct": bytes(range(64, 96)),
        "war3mapMisc.txt": b"[Misc]\r\nGoldMineMaxGold=12500\r\n",
        "war3mapSkin.txt": b"[FrameDef]\r\nGOLD=TRIGSTR_012\r\n",
    }
    files.update({file: codec_object(m, ext, ("TRIGSTR_012" if file == "war3map.w3q" else "TRIGSTR_010", "Knight"),
                                     file == "war3map.w3q")
                  for file, ext in objects.items()})
    return files


def write_files(directory, files):
    for path, data in files.items():
        target = directory.joinpath(*path.split("\\"))
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(data)


def generate_codec(directory, name):
    write_files(directory, codec_files(CODEC_MAPS[name], f"Codec fixture ({name})"))


# The map editor's pathing map (games/warcraft-3/tests/test_editor_pathing.c): 9 by 9 vertices of tileset L, corner at
# -512, -512, all at ground zero on layer 2 with cliff type 0 (of CLdi and CLgr), the dry ones under water level
# 0x1E00 (layer 1's ground). Column 0 is boundary and row 0 map edge; Lgrs covers x 1-4 of rows 1 and
# 2; (3, 3) is blighted; (2, 6) is a layer up, a cliff; x and y 5-8 are under water PATHING_WATER high. Its war3map.wpm
# and war3map.shd hold 0x01, a value no rule builds or bakes, in every cell, so a test sees which cells an edit
# rebuilt.
PATHING_SIDE = 9
PATHING_WATER = 0x2000 + 4 * 124  # 60 over the ground with the fixture's ROC LSha -0.5 (deep), 28 with TFT's -0.75
# Placed in this order, facing 270 degrees: a 4 by 4 wall, a bridge over the water, a destructable that is no bridge,
# an id no table lists and a doodad whose pathTex is "_" (resources-src/EditorData/War3).
PATHING_DOODADS = (("XTst", 0, -64), ("XBrg", 256, 256), ("XBar", -320, -320), ("Zzzz", 100, 100),
                   ("XNon", -320, 128))


def pathing_w3e():
    data = b"W3E!" + pack("IcI", 11, b"L", 0) + pack("I", 2) + b"LdrtLgrs" + pack("I", 2) + b"CLdiCLgr"
    data += pack("2I2f", PATHING_SIDE, PATHING_SIDE, -512, -512)
    for y in range(PATHING_SIDE):
        for x in range(PATHING_SIDE):
            wet = x >= 5 and y >= 5
            water = (PATHING_WATER if wet else 0x1E00) | (0x4000 if y == 0 and x else 0)
            flags = (0x80 if x == 0 else 0) | (0x20 if (x, y) == (3, 3) else 0) | (0x40 if wet else 0)
            ground = 1 if y in (1, 2) and 1 <= x <= 4 else 0
            data += pack("2H3B", 0x2000, water, flags | ground, 0, 3 if (x, y) == (2, 6) else 2)
    return data


def pathing_doo(m):
    version, sub = m["doo"]
    data = b"W3do" + pack("3I", version, sub, len(PATHING_DOODADS))
    for n, (code, x, y) in enumerate(PATHING_DOODADS):
        data += pack("2I3ff3f", fourcc(code), 0, x, y, 0, 1.5 * math.pi, 1, 1, 1) + pack("2B", 2, 100)
        data += (pack("i", -1) + drop_sets([]) if version >= 8 else b"") + pack("I", n)
    return data + pack("2I", 0, 0)


# The pathing map in an edition's format: "RoC" a .w3m with war3map.doo version 7, "TFT" a .w3x with version 8, whose
# Doodad palette also lists The Frozen Throne's rows (docs/editor/placement.md). Its custom unit h001 is of the editor
# fixture's Footman hXft, with a name and an icon of its own per edition that no table holds, so the Unit palette can
# only show them from the map's object data (docs/editor/object-find.md).
def generate_pathing(directory, name):
    cells = (PATHING_SIDE - 1) * 4
    m, tag = CODEC_MAPS[name], "R" if name == "RoC" else "X"
    files = codec_files(m, "Pathing fixture")
    del files["war3mapSkin.txt"]  # no game interface of its own: the editor's tests give it one
    guard = [("unam", 3, f"Wache-{tag}"), ("uico", 3, f"ReplaceableTextures\\CommandButtons\\BTNWache-{tag}.blp")]
    files["war3map.w3u"] = codec_object(m, False, ("TRIGSTR_010", "Knight"), last=("hXft", [(0, guard)]))
    # The Abilities and Buffs/Effects tabs' data (docs/editor/abilities.md), each modification with its level and its
    # data pointer as World Editor writes them: AXhb's second level costs 33 mana and its first heals 123 (Data A),
    # the custom A000 of AXhh has five levels and a fifth level's Data A, A001 changes nothing. The Frozen Throne's
    # map has buffs too: BXhb's tooltip and the custom B000 of it, named.
    files["war3map.w3a"] = codec_object(m, True, None, records=(
        [("AXhb", None, [(0, [("amcs", 0, 33, 2, 0), ("Xhb1", 0, 123, 1, 1), ("anam", 3, f"Karten-Heilen-{tag}", 0, 0)])])],
        [("AXhh", "A000", [(0, [("alev", 0, 5, 0, 0), ("Xhh1", 2, 2.5, 5, 1)])]), ("AXhh", "A001", [(0, [])])]))
    if "war3map.w3h" in files:
        files["war3map.w3h"] = codec_object(m, False, None, records=(
            [("BXhb", None, [(0, [("ftip", 3, f"Karte geheilt-{tag}")])])],
            [("BXhb", "B000", [(0, [("fnam", 3, f"Karten-Zauber-{tag}")])])]))
    files.update({"war3map.w3e": pathing_w3e(), "war3map.doo": pathing_doo(CODEC_MAPS[name]),
                  "war3map.shd": bytes([0x01]) * (cells * cells),
                  "war3map.wpm": b"MP3W" + pack("3I", 0, cells, cells) + bytes([0x01]) * (cells * cells),
                  # A minimap no editor drew: 4 by 4 of one colour, which a rebuilt one replaces.
                  "war3mapMap.blp": blp1(4, 4, [(1, 2, 3)] * 16)})
    write_files(directory, files)


# A paletted BLP1 without alpha, as the game's small textures are: pixels are (r, g, b) rows from the top.
def blp1(w, h, pixels):
    palette = sorted(set(pixels))
    head = pack("4s6I", b"BLP1", 1, 0, w, h, 5, 0) + pack("16I", 156 + 1024, *[0] * 15) + pack("16I", w * h, *[0] * 15)
    colors = b"".join(pack("4B", b, g, r, 0) for r, g, b in palette) + bytes(4 * (256 - len(palette)))
    return head + colors + bytes(palette.index(c) for c in pixels)


# The minimap's textures (games/warcraft-3/tests/test_editor_minimap.c), in colours no retail texture has. A ground
# tile's is twice as wide as it is high, its left square of one colour and its right of another, so only an average of
# the base cells gives the first; a cliff's upper-left quarter differs from the rest; a team colour is solid.
MINIMAP_TILES = {
    "Lords_Dirt": ((150, 110, 60), (250, 250, 250)),
    "Lords_Grass": ((40, 170, 50), (250, 0, 250)),
    "Lords_Grass-X": ((60, 140, 210), (250, 0, 250)),  # War3x.mpq's Terrain.slk names this one for Lgrs
}
MINIMAP_CLIFFS = {"TestCliff0": ((120, 90, 200), (0, 255, 0)), "TestCliff1": ((90, 60, 30), (0, 255, 0))}
MINIMAP_TEAMS = [(10 + 20 * i, 200 - 10 * i, 30 + 15 * i) for i in range(12)]


def minimap_textures():
    files = {}
    for name, (base, rest) in MINIMAP_TILES.items():
        pixels = [base if x < 4 else rest for y in range(4) for x in range(8)]
        files["TerrainArt\\LordaeronSummer\\" + name + ".blp"] = blp1(8, 4, pixels)
    for name, (quarter, rest) in MINIMAP_CLIFFS.items():
        pixels = [quarter if x < 2 and y < 2 else rest for y in range(4) for x in range(4)]
        files["ReplaceableTextures\\Cliff\\" + name + ".blp"] = blp1(4, 4, pixels)
    for i, color in enumerate(MINIMAP_TEAMS):
        files[f"ReplaceableTextures\\TeamColor\\TeamColor{i:02d}.blp"] = blp1(2, 2, [color] * 4)
    return files


# An MDX model of one geoset as the game's are: VRTX, NRMS, a triangle list (PTYP 4), GNDX, MTGC, MATS with its
# extent and one more, and a texture coordinate set, so the shadows' reader walks every chunk a retail geoset has.
def mdx(verts, tris):
    n = len(verts)
    lo, hi = [min(v[i] for v in verts) for i in range(3)], [max(v[i] for v in verts) for i in range(3)]
    extent = pack("7f", max(hi[i] - lo[i] for i in range(3)), *lo, *hi)
    geoset = (b"VRTX" + pack("I", n) + b"".join(pack("3f", *v) for v in verts) + b"NRMS" + pack("I", n) +
              pack("3f", 0, 0, 1) * n + b"PTYP" + pack("2I", 1, 4) + b"PCNT" + pack("2I", 1, 3 * len(tris)) +
              b"PVTX" + pack("I", 3 * len(tris)) + b"".join(pack("3H", *t) for t in tris) + b"GNDX" + pack("I", n) +
              bytes(n) + b"MTGC" + pack("2I", 1, 1) + b"MATS" + pack("2I", 1, 0) + pack("3I", 0, 0, 0) + extent +
              pack("I", 1) + extent + b"UVAS" + pack("I", 1) + b"UVBS" + pack("I", n) + pack("2f", 0, 0) * n)
    geos = pack("I", 4 + len(geoset)) + geoset
    return b"MDLX" + b"VERS" + pack("2I", 4, 800) + b"GEOS" + pack("I", len(geos)) + geos


# A box from lo to hi, twelve triangles.
def mdx_box(lo, hi):
    verts = [(hi[0] if i & 1 else lo[0], hi[1] if i & 2 else lo[1], hi[2] if i & 4 else lo[2]) for i in range(8)]
    quads = ((0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3))
    return mdx(verts, [t for a, b, c, d in quads for t in ((a, b, c), (a, c, d))])


# The models of the pathing map's one cliff, CLdi's (CliffTypes.slk cliffModelDir TCliff in resources-src/EditorData):
# the four tiles around the raised vertex (2, 6), named by their corners north-west, north-east, south-east,
# south-west. Each is its tile's quad with the B corner a layer up, in model space as the game's: x from -128 (north)
# to 0 (south), y from 0 (west) to 128 (east).
CLIFF_CORNERS = ((-128, 0), (-128, 128), (0, 128), (0, 0))


def cliff_model(cfg):
    return mdx([(x, y, 128 if c == "B" else 0) for (x, y), c in zip(CLIFF_CORNERS, cfg)], [(0, 1, 2), (0, 2, 3)])


# Pathing textures as the game's are: uncompressed 24-bit TGAs stored from the bottom row; red is a wall. XOdd is 2
# cells wide and 6 high, so a quarter turn moves its corner off the grid unless the placement turns it too; the Unit
# palette's building hXbl takes it as its pathTex. XLoc is the start locations' StartLocPathingTexture, 2 by 2
# cells. And the models the shadows are baked from (Doodads.slk's shadow 1): XTst's wall, its variation 0 of numVar
# 2, a box 64 wide and 128 high; XFix's post, a box 56 wide and 96 high that its defScale 1.3 widens to 72.8; and the
# cliff's. The minimap's textures (minimap_textures) come with them. And the viewport's
# (docs/editor/models.md): XBrg's bridge, the units' of UnitUI.slk but nfod's, and World Editor's own
# of [WorldEditArt] but The Frozen Throne's InvalidObject.
def generate_pathtex(directory):
    tga = lambda w, h: pack("3B2HB4H2B", 0, 0, 2, 0, 0, 0, 0, 0, w, h, 24, 0) + bytes((0, 0, 255)) * (w * h)
    files = {**minimap_textures(), "PathTextures\\XTst.tga": tga(4, 4), "PathTextures\\XBrg.tga": tga(4, 4),
             "PathTextures\\XOdd.tga": tga(2, 6), "PathTextures\\XLoc.tga": tga(2, 2),
             "Doodads\\Test\\Wall0.mdx": mdx_box((-32, -32, 0), (32, 32, 128)),
             "Doodads\\Test\\Post.mdx": mdx_box((-28, -28, 0), (28, 28, 96))}
    for cfg in ("ABAA", "BAAA", "AABA", "AAAB"):
        files[f"Doodads\\Terrain\\TCliff\\TCliff{cfg}0.mdx"] = cliff_model(cfg)
    # Only TFT has the named shadow. A missing one must not project the placeholder onto the terrain.
    files["ReplaceableTextures\\Shadows\\TestShadeX.blp"] = blp1(4, 4, [(40, 40, 40)] * 16)
    # Test editor views resolve these model handles from WorldEditData.txt. The stand-in only checks file presence.
    for kind in ("Terrain", "Unit"):
        stem = f"DNCLordaeron{kind}"
        for edition in ("R", "X"):
            files[f"Environment\\DNC\\DNCLordaeron\\{stem}\\{stem}-{edition}.mdx"] = mdx_box((0, 0, 0), (1, 1, 1))
        files[f"Environment\\DNC\\Test{kind}-N.mdx"] = mdx_box((0, 0, 0), (1, 1, 1))
    for name in ("Doodads\\Test\\Bridge", "Units\\Test\\Paladin", "Units\\Test\\Footman", "Units\\Test\\GoldMine",
                 "Objects\\Test\\StartLocation", "Objects\\Test\\InvalidObject", "Objects\\Test\\InvalidModel",
                 "Objects\\Test\\RandomObject"):
        files[name + ".mdx"] = mdx_box((-16, -16, 0), (16, 16, 32))
    # The Sound Editor's sound files (docs/editor/sound-editor.md): half a second and a quarter, in two folders.
    files["Sound\\Fixture\\Horn.wav"] = fixture_wav(4000)
    files["Sound\\Fixture\\Deep\\Drum.wav"] = fixture_wav(2000)
    # The Object Editor's icon picker's game data (docs/editor/asset-picker.md): two command buttons no object names,
    # and for its categories the icons the fixture's Footman, item iXpm, ability AXhb, buff BXhb and upgrade RXhw (its
    # second level) name in each edition's profile files.
    for name, color in (("BTNTestKnight", (200, 40, 40)), ("BTNTestArcher", (40, 200, 40))):
        files[f"ReplaceableTextures\\CommandButtons\\{name}.blp"] = blp1(4, 4, [color] * 16)
    for name in ("hXft-R", "hXft-X", "iXpm-R", "iXpm-X", "AXhb-R", "BXhb-R", "RXhw2-R", "RXhw2-X"):
        files[f"ReplaceableTextures\\CommandButtons\\BTNTest{name}.blp"] = blp1(4, 4, [(40, 40, 200)] * 16)
    write_files(directory, files)


# The custom campaign fixture (docs/games/warcraft-3/file-docs/w3n.md, test_custom_campaign.c): what goes into
# Campaigns/Duo.w3n. war3campaign.w3f lists two buttons, the first shown and the second hidden until a script shows
# it, and the maps One.w3m and Two.w3m; war3campaign.w3u gives the Footman 444 hit points and a name from
# war3campaign.wts, as are the campaign's name and the first button's title (the menu shows them,
# test_menu_custom_campaign.c). One places a Footman, reads both buttons, shows the second, puts what it saw into
# player 0's gold (1000, +1 button 0 shown, +2 button 1 shown, +4 button 1 shown after the call) and names "Two.w3m"
# as its next level; Two puts what it sees into the gold (2000, +1 button 0, +2 button 1).
def campaign_buttons_seen(base, after=False):
    script = f"local integer seen = {base}\n"
    for button, add in ((0, 1), (1, 2)):
        script += f"if GetCustomCampaignButtonVisible({button}) then\nset seen = seen + {add}\nendif\n"
    if after:
        script += "call SetCustomCampaignButtonVisible(1, true)\n"
        script += "if GetCustomCampaignButtonVisible(1) then\nset seen = seen + 4\nendif\n"
    return script + "call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, seen)\n"


def generate_campaign(directory):
    main = "function main takes nothing returns nothing\n"
    one = campaign_buttons_seen(1000, True) + "call ChangeLevel(\"Two.w3m\", false)\n"
    generate_placed(directory / "One")
    (directory / "One" / "war3map.j").write_bytes((LAUNCH_CONFIG + main + one + "endfunction\n").encode())
    two = LAUNCH_CONFIG + main + campaign_buttons_seen(2000) + "endfunction\n"
    generate(directory / "Two", "Campaign map two", (1, 1, 1, 1, 3), two)
    info = pack("3I", 1, 1, 6060) + b"".join(string(v) for v in ("TRIGSTR_002", "Normal", "Open Work Work", "Two maps"))
    info += pack("2I", 0, 0xFFFFFFFF) + string("") + string("") + pack("I", 0xFFFFFFFF) + string("")
    info += pack("I3f4BI", 0, 0, 0, 0, 0, 0, 0, 255, 0)
    buttons = ((1, "Chapter One", "TRIGSTR_003", "One.w3m"), (0, "Chapter Two", "Second", "Two.w3m"))
    info += pack("I", len(buttons))
    info += b"".join(pack("I", shown) + string(c) + string(t) + string(m) for shown, c, t, m in buttons)
    info += pack("I", 2) + string("") + string("One.w3m") + string("") + string("Two.w3m")
    footman = [(0, [("uhpm", 0, 444), ("unam", 3, "TRIGSTR_001")])]
    units = codec_object(dict(obj=1), "", None, records=([("hfoo", None, footman)], []))
    write_files(directory / "Duo", {"war3campaign.w3f": info, "war3campaign.w3u": units,
                                    "war3campaign.wts": b"STRING 1\n{\nDuo Footman\n}\n\nSTRING 2\n{\nDuo Campaign\n}\n\nSTRING 3\n{\nFirst Map\n}\n"})


# A WAV of 8-bit mono samples at 8000 a second: a square wave, so the mixer has something to play.
def fixture_wav(samples):
    data = bytes(96 if i // 16 % 2 else 160 for i in range(samples))
    fmt = pack("2H2I2H", 1, 1, 8000, 8000, 1, 8)
    return b"RIFF" + pack("I", 36 + len(data)) + b"WAVEfmt " + pack("I", len(fmt)) + fmt + b"data" + pack("I", len(data)) + data


if __name__ == "__main__":
    target = Path(sys.argv[1])
    kind = sys.argv[2] if len(sys.argv) > 2 else "transport"
    if kind == "transport":
        generate(target, "Two-player transport fixture", (1, 1), TRANSPORT_SCRIPT)
    elif kind == "fixed":
        # The transport map under Fixed Player Settings (0x20): the lobby must keep the W3I races, Orc and Night Elf;
        # the Orc player is race selectable (flag 2), so its race stays the player's pick.
        generate(target, "Fixed player settings fixture", (1, 1), TRANSPORT_SCRIPT, 0x60, (2, 4), player_flags=(3, 1))
    elif kind == "fixedcpu":
        # WarChasers shape, plus a computer whose script locks the race its W3I leaves open.
        script = ("function InitCustomPlayerSlots takes nothing returns nothing\n"
                  "    call SetPlayerRaceSelectable( Player(2), true )\n"
                  "    call SetPlayerRaceSelectable( Player(3), false )\nendfunction\n"
                  "function config takes nothing returns nothing\n    call InitCustomPlayerSlots(  )\n"
                  "    call SetPlayerRaceSelectable(Player(0), true)\nendfunction\n"
                  "function main takes nothing returns nothing\n"
                  "    call SetPlayerRaceSelectable(Player(3), true)\nendfunction\n")
        generate(target, "Fixed computer", (1, 1, 2, 2), script, 0x60, (1, 2, 4, 3),
                 teams=(("Heroes", 3), ("Denizens", 12)), player_flags=(1, 1, 1, 3))
    elif kind == "solo":
        # A campaign mission's shape: one User slot and a computer under Fixed Player Settings, so a network lobby
        # offers the row that shares the User player (co-op campaign, docs/games/warcraft-3/coop-campaign.md).
        generate(target, "One user fixture", (1, 2), TRANSPORT_SCRIPT, 0x60, (1, 2), teams=(("Alliance", 1), ("Horde", 2)))
    elif kind == "forces":
        # Two User slots in the force "Defenders" and two Computer slots (W3I type 2) in "Spawns", for the lobby's
        # slot list, which names each force over its slots.
        generate(target, "Two forces fixture", (1, 1, 2, 2), TRANSPORT_SCRIPT, teams=(("Defenders", 3), ("Spawns", 12)))
    elif kind == "plain":
        # The transport map without Use Custom Forces: the lobby lists its slots plainly and each picks a team.
        generate(target, "No forces fixture", (1, 1), TRANSPORT_SCRIPT, 0)
    elif kind in LAUNCH_EXPECT:
        # W3I player types: 1 human (User slot), 3 neutral.
        generate(target, f"Map launch fixture ({kind})", (1, 1, 1, 1, 3), launch_script(kind),
                 flags=0x60 if kind == "direct" else 0x40)
    elif kind == "scenario":
        # Fixed players so the computer added by maptool -scenario keeps its authored slot at launch.
        generate(target, "Scenario launch fixture", (1, 1), scenario_script(), 0x60, None, 0)
    elif kind == "regions":
        # The direct launch map with war3map.w3r and war3map.w3c, empty as World Editor saves a map without regions or
        # cameras: games/warcraft-3/game.mk adds one of each with maptool -add (docs/editor/regions-and-cameras.md).
        generate(target, "Map launch fixture (regions)", (1, 1, 1, 1, 3), launch_script("direct"), flags=0x60)
        write_files(target, {"war3map.w3r": pack("2I", 5, 0), "war3map.w3c": pack("2I", 0, 0)})
    elif kind == "placed":
        generate_placed(target)
    elif kind == "weather":
        generate_weather(target)
    elif kind == "campaign":
        generate_campaign(target)
    elif kind == "script":
        target.mkdir(parents=True, exist_ok=True)
        (target / "war3map.j").write_bytes(edited_script().encode())
    elif kind == "newmap-script":
        target.mkdir(parents=True, exist_ok=True)
        (target / "war3map.j").write_bytes(NEWMAP_SCRIPT.encode())
    elif kind.startswith("codec-") and kind[6:] in CODEC_MAPS:
        generate_codec(target, kind[6:])
    elif kind == "pathing":
        generate_pathing(target, "RoC")
    elif kind == "pathing-tft":
        generate_pathing(target, "TFT")
    elif kind == "pathtex":
        generate_pathtex(target)
    elif kind == "codec-list":
        print(" ".join(f"{name}.{m['ext']}" for name, m in CODEC_MAPS.items()))
    else:
        sys.exit(f"unknown fixture {kind}")
