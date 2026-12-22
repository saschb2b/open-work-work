"""1.29.2's video settings in a Wine prefix (docs/retail-measurement.md, issue #3027).

Without its registry section 1.29.2 plays at High except for the models, which it draws at Medium: 195 stock models
under the same names as the High ones, with other geometry, collision shapes, attachment points and some other
sequence times. Once the section exists every quality value missing from it counts as Medium, so it is written whole.

The prefix is also told that the player has seen the intro. 1.29.2 plays it before the first map otherwise, 189
seconds that end most runs without a result.
"""

from __future__ import annotations

from pathlib import Path
import re
import time

SECTION = "[Software\\\\Blizzard Entertainment\\\\Warcraft III\\\\Video]"
MISC = "[Software\\\\Blizzard Entertainment\\\\Warcraft III\\\\Misc]"  # holds seenintromovie
HIGH = 2          # modeldetail, animquality, texquality, particles, lights, spellfilter: 0 Low, 1 Medium, 2 High
DETAIL = ("Low", "Medium", "High")
COLOR_BITS = 32   # bits; the depth 1.29.2 picks without the section, and the only one Xvfb offers

# The rest as 1.29.2 writes the section when its Video page is confirmed.
SETTINGS = {
    "adapter": 0, "animquality": HIGH, "cinematicbpp": COLOR_BITS, "cinematicheight": 600, "cinematicoverrides": 0,
    "cinematicrefresh": 75, "cinematicwidth": 800, "colordepth": COLOR_BITS, "fixedaspect": 1, "gamma": 30,
    "lights": HIGH, "lockfb": 0, "maxfps": 200, "miplevel": 0, "modeldetail": HIGH, "occlusion": 1,
    "particles": HIGH, "refreshrate": 0, "spellfilter": HIGH, "texcolordepth": COLOR_BITS, "texquality": HIGH,
    "unitshadows": 1,
}


def with_values(text: str, name: str, values: dict[str, int]) -> tuple[str, str]:
    """The registry text with these numbers in its section of that name, and the section. Its other values stay."""
    at = text.index(name)
    end = text.find("\n\n", at)
    end = end if end >= 0 else len(text.rstrip("\n"))
    section = text[at:end]
    for key, value in values.items():
        row = f'"{key}"=dword:{value:08x}'
        section, found = re.subn(rf'^"{key}"=.*$', row, section, flags=re.M)
        section += "" if found else f"\n{row}"
    return text[:at] + section + text[end:], section


def prepare(prefix: Path, size: str) -> str:
    """Give the prefix the section at High if it has none, the run's screen size and the seen intro either way. Only
    while no wineserver runs in the prefix: it would write its own copy of the registry over this one. Returns what a
    reader of the run should know, or nothing: a section that asks for other models is kept, for a run that measures
    them."""
    reg = prefix / "user.reg"
    if not reg.exists():
        return f"no {reg}, so 1.29.2 draws its models at Medium detail"
    text, now = reg.read_text(encoding="utf-8", errors="surrogateescape"), int(time.time())
    width, height = (int(n) for n in size.split("x")[:2])
    values = {"reswidth": width, "resheight": height}
    if SECTION not in text:
        text, values = f"{text.rstrip()}\n\n{SECTION} {now}\n", {**SETTINGS, **values}
    if MISC not in text:
        text = text.replace(SECTION, f"{MISC} {now}\n\n{SECTION}", 1)
    text, _ = with_values(text, MISC, {"seenintromovie": 1})
    text, section = with_values(text, SECTION, values)
    reg.write_text(text, encoding="utf-8", errors="surrogateescape", newline="\n")
    detail = re.search(r'^"modeldetail"=dword:([0-9a-f]+)$', section, re.M)
    level = int(detail.group(1), 16) if detail else 1
    name = DETAIL[level] if level < len(DETAIL) else str(level)
    return "" if level == HIGH else f"{prefix} draws 1.29.2's models at {name} detail, ours are the High ones"
