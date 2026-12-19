"""1.29.2's video settings in a Wine prefix (docs/retail-measurement.md, issue #3027).

Without its registry section 1.29.2 plays at High except for the models, which it draws at Medium: 195 stock models
under the same names as the High ones, with other geometry, collision shapes, attachment points and some other
sequence times. Once the section exists every quality value missing from it counts as Medium, so it is written whole.
"""

from __future__ import annotations

from pathlib import Path
import re
import time

SECTION = "[Software\\\\Blizzard Entertainment\\\\Warcraft III\\\\Video]"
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


def prepare(prefix: Path, size: str) -> str:
    """Give the prefix the section at High if it has none, and the run's screen size either way. Only while no
    wineserver runs in the prefix: it would write its own copy of the registry over this one. Returns what a reader
    of the run should know, or nothing: a section that asks for other models is kept, for a run that measures them."""
    reg = prefix / "user.reg"
    if not reg.exists():
        return f"no {reg}, so 1.29.2 draws its models at Medium detail"
    text = reg.read_text(encoding="utf-8", errors="surrogateescape")
    width, height = (int(n) for n in size.split("x")[:2])
    at = text.find(SECTION)
    if at < 0:
        values = {**SETTINGS, "reswidth": width, "resheight": height}
        rows = "".join(f'"{name}"=dword:{values[name]:08x}\n' for name in sorted(values))
        text = f"{text.rstrip()}\n\n{SECTION} {int(time.time())}\n{rows}"
        section = rows
    else:
        end = text.find("\n\n", at)
        head, section, tail = text[:at], text[at:end] if end >= 0 else text[at:], text[end:] if end >= 0 else ""
        for name, value in (("reswidth", width), ("resheight", height)):
            row = f'"{name}"=dword:{value:08x}'
            section, found = re.subn(rf'^"{name}"=.*$', row, section, flags=re.M)
            section += "" if found else f"\n{row}"
        text = head + section + tail
    reg.write_text(text, encoding="utf-8", errors="surrogateescape", newline="\n")
    detail = re.search(r'^"modeldetail"=dword:([0-9a-f]+)$', section, re.M)
    level = int(detail.group(1), 16) if detail else 1
    name = DETAIL[level] if level < len(DETAIL) else str(level)
    return "" if level == HIGH else f"{prefix} draws 1.29.2's models at {name} detail, ours are the High ones"
