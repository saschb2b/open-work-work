#!/usr/bin/env python3
"""At which alpha each filter mode drops a texel (#3162): a map of strips whose picture is a ramp of alpha.

    alpha-cuts.py build DIR        DIR/alpha-cuts.w3x, for input-alpha-cuts.j

A strip's alpha goes from 0 at one end to 255 at the other. Its colour is white or the same ramp, so that the dimmest
texel that shows tells the cut-off. Particles, geoset layers and ribbons, every filter mode at full, half and a quarter
of the emitter's, the layer's, the geoset's or the ribbon's own alpha (CASES). 1.29.2 keeps only sixteen steps of such
a texture, so small squares with an opaque texture and an alpha of their own (FINE) tell the value itself. What
multiplies the ground lies over grey. docs/games/warcraft-3/mdx-materials.md holds the result.
"""
import importlib
import os
from pathlib import Path
import struct
import sys
import typing

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
frame = importlib.import_module("portrait-frame")
light = importlib.import_module("layer-light")
shore = importlib.import_module("shore-waves")
spread = importlib.import_module("emitter-spread")
weather = importlib.import_module("weather-rows")
quads = importlib.import_module("xy-quads")
tag, text = frame.tag, frame.text

LONG, WIDE, HIGH, UNDER = 400.0, 32.0, 60.0, 128  # a strip and its height above the ground; the grey under modulated ones
STEP, ASIDE = 44.0, 440.0  # from one strip to the next, and from one column to the next
SMALL, NEXT = 30.0, 44.0  # a square of FINE, and from one to the next
LIFE = 2.0  # seconds a ribbon's strip lives, in which its node crosses the place
UNSHADED, TWO_SIDED = 1, 16
TEXTURES = {"ramp": (None, False), "white": (255, False), "under": (UNDER, True), "opaque": (255, True), "black": (0, True)}
PARTICLES = ("Blend", "Additive", "Modulate", "Modulate2x", "AlphaKey")
LAYERS = ("None", "Transparent", "Blend", "Additive", "AddAlpha", "Modulate", "Modulate2x")


class Case(typing.NamedTuple):
    kind: str  # particle, layer, ribbon, geoset: a layer whose geoset has the alpha, faded: the script fades the effect
    mode: int
    alpha: float
    fine: bool = False

    def name(self) -> str:
        return (PARTICLES if self.kind == "particle" else LAYERS)[self.mode]

    def weighed(self) -> bool:
        """Its colour is weighed by its alpha."""
        return self.name() in ("Blend", "AddAlpha") or (self.kind, self.name()) == ("particle", "Additive")


CASES = tuple([Case("particle", m, a) for m in range(5) for a in (1.0, 0.5, 0.25)] if kind == "particle" else
              [Case(kind, m, a) for m in range(7) for a in (1.0, 0.5)] for kind in ("particle", "layer", "ribbon", "geoset", "faded"))
# Rows of squares by kind and mode, columns by their alpha in 255ths:
LOW, MIDDLE = (0, 1, 2, 3, 4, 5, 6, 8, 10), (186, 188, 190, 191, 192, 193, 194, 196, 198)
FINE = tuple(tuple(Case(kind, m, a / 255, True) for a in (MIDDLE if names[m] in ("AlphaKey", "Transparent") else LOW))
             for kind, names in (("particle", PARTICLES), ("layer", LAYERS)) for m in range(len(names)))


def texture(case: Case) -> int:
    """White where the colour is weighed by the alpha, the ramp elsewhere: added, multiplied or put there as it is."""
    if case.fine:
        return list(TEXTURES).index("black" if "Modulate" in case.name() else "opaque")
    return list(TEXTURES).index("white" if case.weighed() else "ramp")


def material(mode: int, skin: int, alpha: float) -> bytes:
    data = struct.pack("<iI", 0, 0) + b"LAYS" + struct.pack("<I", 1)
    data += struct.pack("<IIIIiIf", 28, mode, UNSHADED | TWO_SIDED, skin, -1, 0, alpha)
    return struct.pack("<I", len(data) + 4) + data


def geoset(high: float, long: float, wide: float) -> bytes:
    x, y = long / 2, wide / 2
    corners, uvs = ((-x, -y), (x, -y), (x, y), (-x, y)), ((0, 1), (1, 1), (1, 0), (0, 0))
    extent = struct.pack("<7f", 300, -x, -y, 0, x, y, 100)
    body = b"VRTX" + struct.pack("<I12f", 4, *(v for a, b in corners for v in (a, b, high)))
    body += b"NRMS" + struct.pack("<I12f", 4, *(0, 0, 1) * 4)
    body += b"PTYP" + struct.pack("<2I", 1, 4) + b"PCNT" + struct.pack("<2I", 1, 6)
    body += b"PVTX" + struct.pack("<I6H", 6, 0, 1, 2, 0, 2, 3) + b"GNDX" + struct.pack("<I4B", 4, 0, 0, 0, 0)
    body += b"MTGC" + struct.pack("<2I", 1, 1) + b"MATS" + struct.pack("<2I", 1, 0) + struct.pack("<3I", 0, 0, 0) + extent
    body += struct.pack("<I", 1) + extent + b"UVAS" + struct.pack("<I", 1)
    body += b"UVBS" + struct.pack("<I8f", 4, *(v for uv in uvs for v in uv))
    return struct.pack("<I", len(body) + 4) + body


def emitter(case: Case) -> bytes:
    """Tails as long as a strip that creep along x: the same strip, ten times in the same place, as faint ones add up."""
    speed, long, wide = 1.0, *((SMALL, SMALL) if case.fine else (LONG, WIDE))
    track = b"KGRT" + struct.pack("<IIi", 1, 0, -1) + struct.pack("<i4f", 0, *quads.turn((1, 90)))
    node = text("Strip", 80) + struct.pack("<3I", 1, 0xffffffff, 0x1000 | 0x8000) + track
    node = struct.pack("<I", len(node) + 4) + node
    rate = 1.0 if case.name() == "AlphaKey" else 10.0  # one alone, as it may be blended as well as cut
    body = struct.pack("<8f", speed, 0, 0, 0, 1.0, rate, 0, 0)
    body += struct.pack("<4I", case.mode, 1, 1, 1) + struct.pack("<2f", long / speed, 0.5)  # tails alone
    body += struct.pack("<9f", *(1.0,) * 9) + bytes((int(255 * case.alpha + 0.5),)) * 3 + struct.pack("<3f", *(wide / 2,) * 3)
    body += struct.pack("<12I", *(0, 0, 1) * 4) + struct.pack("<iIiI", texture(case), 0, 0, 0)
    return struct.pack("<I", len(node) + len(body) + 4) + node + body


def ribbon(case: Case) -> bytes:
    """The node crosses the place in LIFE and comes back at once; what it left behind shows the whole ramp."""
    track = b"KGTR" + struct.pack("<IIi", 2, 1, -1)
    track += struct.pack("<i3fi3f", 0, -LONG, 0, 0, int(2000 * LIFE), LONG, 0, 0)
    node = text("Ribbon", 80) + struct.pack("<3I", 1, 0xffffffff, 0x4000) + track
    node = struct.pack("<I", len(node) + 4) + node
    body = struct.pack("<6ff", WIDE / 2, WIDE / 2, case.alpha, 1, 1, 1, LIFE) + struct.pack("<5If", 0, 30, 1, 1, 0, 0)
    return struct.pack("<I", len(node) + len(body) + 4) + node + body


def model(case: Case | None) -> bytes:
    kind = case.kind if case else "under"
    skin = texture(case) if case else list(TEXTURES).index("under")
    extent = struct.pack("<7f", 600, -LONG, -100, 0, LONG, 100, 200)
    long, wide = (SMALL, SMALL) if case and case.fine else (LONG, WIDE)
    pivots = struct.pack("<6f", 0, 0, 0, long / 2 if kind == "particle" else 0, 0, HIGH)
    chunks = [tag("VERS", struct.pack("<I", 800)),
              tag("MODL", text("alpha-cuts", 80) + bytes(260) + extent + struct.pack("<I", 0)),
              tag("SEQS", text("Stand", 80) + struct.pack("<2IfIfI", 0, int(2000 * LIFE), 0, 0, 0, 0) + extent)]
    if kind != "particle":
        mode, alpha = (case.mode, case.alpha) if case else (0, 1.0)
        chunks.append(tag("MTLS", material(mode, skin, 1.0 if kind in ("ribbon", "geoset") else alpha)))
    chunks.append(tag("TEXS", b"".join(struct.pack("<I", 0) + text(f"war3mapImported\\{n}.blp", 260) + struct.pack("<I", 3)
                                       for n in TEXTURES)))
    if kind in ("layer", "under", "geoset", "faded"):
        chunks += [tag("GEOS", geoset(HIGH if case else HIGH / 2, long, wide)),
                   tag("GEOA", struct.pack("<IfI3fI", 28, case.alpha if kind == "geoset" else 1.0, 0, 1, 1, 1, 0))]
    chunks += [tag("BONE", light.bone("Root", 0, -1, 0, light.ONE)), tag("PIVT", pivots)]
    if kind == "particle":
        chunks.append(tag("PRE2", emitter(case)))
    if kind == "ribbon":
        chunks.append(tag("RIBB", ribbon(case)))
    return b"MDLX" + b"".join(chunks)


def build(out: Path) -> None:
    files = {f"ac{c}_{r}.mdx": model(case) for c, cases in enumerate(CASES) for r, case in enumerate(cases)}
    files |= {f"af{r}_{c}.mdx": model(case) for r, cases in enumerate(FINE) for c, case in enumerate(cases)}
    files["under.mdx"] = model(None)
    files |= {f"war3mapImported\\{n}.blp": weather.picture(grey, flat) for n, (grey, flat) in TEXTURES.items()}
    layers = importlib.import_module("world-layers")
    files |= {f"TerrainArt\\LordaeronSummer\\Lords_{tile}.blp": shore.plain(0, 0, 0) for tile in layers.GROUND}
    light.pack(out / "alpha-cuts.w3x", files)


def main() -> None:
    if len(sys.argv) != 3 or sys.argv[1] != "build":
        sys.exit(__doc__)
    build(Path(sys.argv[2]))


if __name__ == "__main__":
    main()
