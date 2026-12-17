"""Generate a small TFT firing range and compare combat measurements by case and field."""
from collections import defaultdict
import csv
from dataclasses import dataclass
from itertools import product
from pathlib import Path
import shutil
import tempfile

import oww
import oww_parity as parity
from wc3fixturegen import codec_object

# ConvertAttackType uses 0 for spell damage and 1 for the editor's Normal attack.
ATTACKS = ("spells", "normal", "pierce", "siege", "magic", "chaos", "hero")
DEFENSES = ("small", "medium", "large", "fort", "hero", "divine", "none")
DAMAGE = {0: "unknown", 4: "normal", 5: "enhanced", **dict(enumerate(
    "fire cold lightning poison disease divine magic sonic acid force death mind plant defensive demolition "
    "slow_poison spirit_link shadow_strike universal".split(), 8))}
WEAPONS = ("normal", "instant", "missile", "msplash", "mbounce", "mline", "artillery", "aline")
EFFECTS = {"frost": "Afra", "breath": "Afrb", "poison": "Apoi", "slow_poison": "Aspo", "venom": "ACvs",
           "feedback": "Afbk", "incinerate": "ANia", "orb_fire": "AIfb", "orb_frost": "AIob",
           "orb_venom": "AIpb", "corruption": "AIcb"}
FIELDS = ("starts", "hits", "first_x100", "events_x100", "lost_x100", "at64_x100", "at160_x100",
          "at256_x100", "at384_x100", "speed", "armor", "debuffs", "magic_and_physical",
          "Bfro", "Bspo", "Bpoi", "BIcb", "mana")


@dataclass(frozen=True)
class Lane:
    name: str
    attack: str = "chaos"
    defense: str = "medium"
    weapon: str = "missile"
    armor: int = 0
    targets: str = "ground,air,structure"
    ability: str = ""
    area: bool = False
    point: bool = False
    dual: bool = False
    cooldown: float = 10.


def lanes():
    cases = [Lane(f"attack.{a}.{d}", a, d) for a, d in product(ATTACKS, DEFENSES)]
    cases.extend(Lane(f"armor.{a}.{n}", a, armor=n) for a, n in product(ATTACKS, (-4, 4)))
    cases.extend(Lane(f"weapon.{w}", weapon=w, area=True) for w in WEAPONS)
    cases.extend(Lane(f"point.{w}", weapon=w, area=True, point=True) for w in ("artillery", "aline"))
    for w, (key, code) in product(WEAPONS, EFFECTS.items()):
        cases.append(Lane(f"effect.{w}.{key}", weapon=w, ability=code, area=True))
    for mask, target in product(("ground", "air", "structure"), ("medium", "flyer", "building")):
        cases.append(Lane(f"target.{mask}.{target}", targets=mask, defense=target))
    for target in ("medium", "flyer"):
        cases.append(Lane(f"dual.{target}", targets="ground", defense=target, dual=True))
    for attack in ("magic", "pierce", "chaos"):
        cases.append(Lane(f"immune.{attack}", attack, "immune"))
    cases.append(Lane("rate.fast", cooldown=.3))
    cases.append(Lane("rate.slow", cooldown=1.5))
    return cases


def weapon(lane):
    # 99 + 1d1 gives 100 before modifiers, even when the engines roll differently.
    fields = dict(uaen=3 if lane.dual else 1, ua1b=99, ua1d=1, ua1s=1, ua1c=lane.cooldown,
                  ua1w=lane.weapon, ua1t=lane.attack, ua1g=lane.targets, uabi=lane.ability, upgr="")
    if lane.dual:
        fields.update(ua2b=39, ua2d=1, ua2s=1, ua2c=10., ua2w="missile", ua2t="chaos", ua2g="air",
                      ua2r=700, ua2z=900, udp2=.3)
    if lane.weapon in ("msplash", "artillery", "aline"):
        fields.update(ua1f=96, ua1h=192, ua1q=320, uhd1=.5, uqd1=.25, ua1p="ground,enemies")
    if lane.weapon in ("mline", "aline"):
        fields.update(usd1=320., usr1=48., ua1p="ground,enemies")
    if lane.weapon == "mbounce":
        fields.update(utc1=3, udl1=.5, ua1f=200, ua1p="ground,enemies")
    return fields


def object_row(base, code, fields):
    # All real fields in these profiles are UnitMetaData "unreal" values.
    kinds = {int: 0, float: 2, str: 3}
    return base, code, [(0, [(field, kinds[type(value)], value) for field, value in fields.items()])]


def fixture():
    objects, setup, schema, dummies = [], [], {}, {}
    for i, attack in enumerate(ATTACKS):
        setup.append(f'set tbAttack[{i}] = "{attack}"')
    for i, damage in DAMAGE.items():
        setup.append(f'set tbType[{i}] = "{damage}"')
    for i, defense in enumerate((*DEFENSES, "flyer", "building", "immune")):
        code = dummies[defense] = f"zD{i:02}"
        base = {"flyer": "hgry", "building": "hwtw"}.get(defense, "hfoo")
        fields = dict(uaen=0, uabi="Amim" if defense == "immune" else "", ufle=0, uhpm=4096, uhpr=0.,
                      udef=0, udty=defense if defense in DEFENSES else "medium", ucol=0., upgr="",
                      umpm=100, umpi=100, umpr=0.)
        objects.append(object_row(base, code, fields))
        if defense in DEFENSES:
            setup.extend([f'set tbDefense[{i}] = "{defense}"', f"set tbDummy[{i}] = '{code}'"])
            for attack, damage in product(ATTACKS, DAMAGE.values()):
                schema[f"script.{attack}.{damage}.{defense}"] = ("lost_x100",)
    for i, lane in enumerate(lanes()):
        code = f"zT{i:02X}"
        x, y = ((k*2 - 13)*768 for k in (i % 14, i // 14))
        objects.append(object_row("hgtw", code, weapon(lane)))
        args = f"'{code}', '{dummies[lane.defense]}', {x}., {y}., {lane.armor}."
        flags = f"{lane.area}, {lane.point}".lower()
        setup.append(f'call TB_Lane("{lane.name}", {args}, {flags})')
        schema[lane.name] = FIELDS
    schema["invalid"] = ("count",)
    script = Path(__file__).with_name("parity").joinpath("tower_bench.j").read_text(encoding="utf-8")
    script = script.replace("// BENCH_SETUP", "\n    ".join(setup))
    return script, codec_object({"obj": 2}, False, (), records=([], objects)), schema


def prepare(work, data, misc):
    script, units, schema = fixture()
    flat, arena = work / "flat.w3x", work / "arena.w3x"
    source, objects = work / "benchmark.j", work / "war3map.w3u"
    source.write_text(script, encoding="utf-8", newline="\n")
    objects.write_bytes(units)
    archives = ["-data", data / "War3.mpq", "-data", data / "War3x.mpq"]
    parity.invoke("tower-flat", [oww.MAPTOOL, "-newmap", *archives, "-save", flat], 60)
    parity.invoke("tower-arena", [oww.MAPTOOL, "-props", flat, *archives, "-resize", "64,64,64,64", "-save", arena], 60)
    imports = [("war3map.w3u", objects)]
    if misc:
        imports.extend(parity.import_specs([f"war3mapMisc.txt={misc}"]))
    return parity.install(work, data, arena, source, imports), schema


def decode(schema, rows):
    values = {}
    for line, row in enumerate(rows, 1):
        parts = row.split()
        if not parts or parts[0] in values or parts[0] not in schema or len(parts) != len(schema[parts[0]]) + 1:
            raise ValueError(f"invalid or duplicate observation on line {line}: {row}")
        try:
            values[parts[0]] = tuple(map(int, parts[1:]))
        except ValueError as error:
            raise ValueError(f"invalid value on line {line}: {row}") from error
    missing = schema.keys() - values.keys()
    if missing:
        raise ValueError(f"missing {len(missing)} observations, first: {min(missing)}")
    if values.get("invalid", (0,))[0]:
        raise ValueError(f"{values['invalid'][0]} missing units or hits from outside their lane")
    return values


def compare(path, schema, retail, native):
    expected, actual = decode(schema, retail), decode(schema, native)
    differences = []
    with path.open("w", encoding="utf-8", newline="") as out:
        writer = csv.writer(out, lineterminator="\n")
        writer.writerow(["case", "field", "retail", "native", "delta"])
        for case, fields in schema.items():
            for field, a, b in zip(fields, expected[case], actual[case]):
                writer.writerow([case, field, a, b, b-a])
                if a != b:
                    differences.append((case, field, a, b))
    return differences


def summary(count, differences):
    cases = defaultdict(dict)
    for case, field, a, b in differences:
        if field.endswith("_x100"):
            field, a, b = field.removesuffix("_x100"), f"{a/100:.2f}", f"{b/100:.2f}"
        cases[case][field] = f"{a} / {b}"
    # Show each weapon's shared failure once, with the unmodified shot first.
    groups = defaultdict(list)
    for case, fields in cases.items():
        kind, _, variant = case.partition(".")
        family = variant.split(".")[0] if kind in ("weapon", "effect") else kind
        groups[family, tuple(fields)].append(case)
    lines = [f"{len(cases)}/{count} cases differ, {len(differences)} fields (retail / native)"]
    for names in list(groups.values())[:12]:
        name = names[0]
        prefix = f"{len(names)} cases, e.g. " if len(names) > 1 else ""
        fields = ", ".join(f"{key} {value}" for key, value in cases[name].items())
        lines.append(f"  {prefix}{name}  {fields}")
    if len(groups) > 12:
        lines.append(f"  ... {len(groups)-12} more groups in the report")
    return "\n".join(lines)


def run(args):
    root = oww.ROOT / "build" / "tower-bench"
    if args.misc:
        root /= "custom"
    root.mkdir(exist_ok=True, parents=True)
    csv_path, report = root / "comparison.csv", root / "comparison.json"
    for path in (csv_path, report):
        path.unlink(missing_ok=True)
    ok, text = oww.run_make("build")
    if not ok:
        raise ValueError(text)
    data = oww.data_dir().resolve()
    with tempfile.TemporaryDirectory(dir=root) as tmp:
        work = Path(tmp)
        target, schema = prepare(work, data, args.misc)
        shutil.copyfile(target, root / "tower-bench.w3x")
        key, reference, recorded, retail, native = parity.measure(
            work, data, target, "tower-bench.txt", args, args.ensure, validate=lambda rows: decode(schema, rows))
    differences = compare(csv_path, schema, retail, native)
    parity.write(report, dict(key=key, reference=str(reference), rows=native, differences=differences))
    print("recorded" if recorded else "replay", oww.display_path(csv_path))
    print(summary(len(schema)-1, differences))
    return int(bool(differences))
