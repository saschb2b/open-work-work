"""Which expressions 1.29.2's JASS compiler takes, and what each one means (issue #3036).

A script that does not compile costs a whole map, so each expression goes into a preload file of its own. `Preloader`
compiles and runs that file apart from the map's script: a file that compiles writes its value for every row of
operands, a file that does not compile writes nothing. Three control files show that the method tells the two apart: a
plain sum, a wrong type and a wrong word. 1.29.2 reads preload files from the prefix's CustomMapData alone, not from
the map, and only with `Allow Local Files` in the registry, so the script writes both into a prefix of its own.

usage: python3 tools/parity/probes/jass-grammar.py [--roc] [--prefix DIR] [--out FILE]
  --roc plays the map with `-classic`. 1.29.2 keeps the edition in its prefix, so each edition has one.
Run it from the repository's root. The accepted expressions are replayed in both engines by jass-precedence.j."""
import argparse
import re
import sys
import tempfile
from itertools import product
from pathlib import Path

sys.path[:0] = ["tools", "tools/parity"]
import oww  # noqa: E402
import oww_parity  # noqa: E402
import oww_retail  # noqa: E402

BOOLS = ("false", "true")


def logic(n):
    """Every combination of n booleans, the first operand changing slowest."""
    return list(product(BOOLS, repeat=n))


AB, ABC, ABCD = "boolean a, boolean b", "boolean a, boolean b, boolean c", "boolean a, boolean b, boolean c, boolean d"
IJ, IJK = "integer i, integer j", "integer i, integer j, integer k"
IJA = "integer i, integer j, boolean a"
NUMS, TRIPLES = [("7", "2"), ("2", "7"), ("3", "3")], [("17", "5", "3"), ("3", "5", "17"), ("5", "5", "5")]
MIXED = [(*n, b) for n in NUMS for b in BOOLS]
LOW = [("0x80000000", "2")]  # the sign of the lowest integer does not turn, so -i / j tells its two readings apart
WORDS = [('"x"', '"y"', '"xy"'), ('"xy"', '"x"', '"y"')]

# Expression, its operands, its type, the rows of operand values.
CASES = [
    # Controls: compiles, wrong type, wrong word.
    ("i + j", IJ, "integer", NUMS),
    ("i + a", IJA, "integer", MIXED[:1]),
    ("i plus j", IJ, "integer", NUMS[:1]),
    # and, or, not
    ("a and b or c", ABC, "boolean", logic(3)),
    ("a or b and c", ABC, "boolean", logic(3)),
    ("a and b or c and d", ABCD, "boolean", logic(4)),
    ("a or b and c or d", ABCD, "boolean", logic(4)),
    ("a and b and c or d", ABCD, "boolean", logic(4)),
    ("a or b or c and d", ABCD, "boolean", logic(4)),
    ("not a and b", AB, "boolean", logic(2)),
    ("not a or b", AB, "boolean", logic(2)),
    ("not a and b or c", ABC, "boolean", logic(3)),
    ("a and not b or c", ABC, "boolean", logic(3)),
    ("a or not b and c", ABC, "boolean", logic(3)),
    ("not not a", "boolean a", "boolean", logic(1)),
    # Comparisons against and, or, not
    ("a == b and c", ABC, "boolean", logic(3)),
    ("a == b or c", ABC, "boolean", logic(3)),
    ("a and b == c", ABC, "boolean", logic(3)),
    ("a or b == c", ABC, "boolean", logic(3)),
    ("a != b and c", ABC, "boolean", logic(3)),
    ("a or b != c", ABC, "boolean", logic(3)),
    ("a and b == c or d", ABCD, "boolean", logic(4)),
    ("not i == j", IJ, "boolean", NUMS),
    ("not i != j", IJ, "boolean", NUMS),
    ("not i < j", IJ, "boolean", NUMS),
    ("not i == j and a", IJA, "boolean", MIXED),
    ("not i == j or a", IJA, "boolean", MIXED),
    ("a and not i == j", IJA, "boolean", MIXED),
    ("not i + j == k", IJK, "boolean", TRIPLES + [("2", "3", "5")]),
    ("a == not b", AB, "boolean", logic(2)),
    ("a == not b and c", ABC, "boolean", logic(3)),
    ("a == not i == j", IJA, "boolean", MIXED),
    ("not a == b", AB, "boolean", logic(2)),
    # Chains of comparisons
    ("a == b == c", ABC, "boolean", logic(3)),
    ("a == b != c", ABC, "boolean", logic(3)),
    ("i < j == a", IJA, "boolean", MIXED),
    ("a == i < j", IJA, "boolean", MIXED),
    ("i == j == a", IJA, "boolean", MIXED),
    ("a == i == j", IJA, "boolean", MIXED),
    ("i == j != a", IJA, "boolean", MIXED),
    ("a != i == j", IJA, "boolean", MIXED),
    ("a == b != c == d", ABCD, "boolean", logic(4)),
    ("i < j != a", IJA, "boolean", MIXED),
    ("i <= j == a", IJA, "boolean", MIXED),
    ("i < j == i > k", IJK, "boolean", TRIPLES),
    ("i < j < k", IJK, "boolean", TRIPLES),
    # Arithmetic
    ("i - j - k", IJK, "integer", TRIPLES),
    ("i - j + k", IJK, "integer", TRIPLES),
    ("i + j - k", IJK, "integer", TRIPLES),
    ("i / j * k", IJK, "integer", TRIPLES),
    ("i * j / k", IJK, "integer", TRIPLES),
    ("i / j / k", IJK, "integer", [("100", "7", "3")]),
    ("i - j * k", IJK, "integer", TRIPLES),
    ("i * j - k", IJK, "integer", TRIPLES),
    ("i - j / k", IJK, "integer", TRIPLES),
    ("i / j - k", IJK, "integer", TRIPLES),
    ("i + j < k", IJK, "boolean", TRIPLES),
    ("i < j + k", IJK, "boolean", TRIPLES),
    ("i - j == k", IJK, "boolean", TRIPLES + [("8", "3", "5")]),
    ("s + t == u", "string s, string t, string u", "boolean", WORDS),
    ("s == t + u", "string s, string t, string u", "boolean", WORDS),
    # The sign
    ("-i + j", IJ, "integer", NUMS),
    ("-i - j", IJ, "integer", NUMS),
    ("-i * j", IJ, "integer", NUMS),
    ("-i / j", IJ, "integer", NUMS + LOW),
    ("i - -j", IJ, "integer", NUMS),
    ("i--j", IJ, "integer", NUMS),
    ("i * -j", IJ, "integer", NUMS),
    ("i * -j + i", IJ, "integer", NUMS),
    ("- -i", "integer i", "integer", [("7",)]),
    ("--i", "integer i", "integer", [("7",)]),
    ("-i == j", IJ, "boolean", NUMS + [("7", "-7")]),
    ("i < -j", IJ, "boolean", NUMS + [("-9", "7")]),
    ("+i", "integer i", "integer", [("7",)]),
    ("i + +j", IJ, "integer", NUMS),
    ("-x / y", "real x, real y", "real", [("7.", "2.")]),
    ("not -i == j", IJ, "boolean", NUMS + [("7", "-7")]),
    # Words and signs of other languages
    ("i % j", IJ, "integer", [("17", "5"), ("-17", "5"), ("17", "-5"), ("-17", "-5")]),
    ("i%j", IJ, "integer", [("17", "5")]),
    ("i % j * k", IJK, "integer", [("17", "5", "3")]),
    ("i * j % k", IJK, "integer", [("17", "5", "3")]),
    ("i / j % k", IJK, "integer", [("17", "5", "2")]),
    ("i % j % k", IJK, "integer", [("100", "17", "4")]),
    ("i - j % k", IJK, "integer", [("17", "5", "3")]),
    ("i % j == k", IJK, "boolean", [("17", "5", "2")]),
    ("x % y", "real x, real y", "real", [("7.5", "2.")]),
    ("x % i", "real x, integer i", "real", [("7.5", "2")]),
    ("a && b", AB, "boolean", logic(2)),
    ("a || b", AB, "boolean", logic(2)),
    ("!a", "boolean a", "boolean", logic(1)),
    ("i & j", IJ, "integer", NUMS),
    ("i | j", IJ, "integer", NUMS),
    ("i ^ j", IJ, "integer", NUMS),
    ("i << j", IJ, "integer", NUMS),
    ("i >> j", IJ, "integer", NUMS),
    ("~i", "integer i", "integer", [("7",)]),
    ("i = j", IJ, "boolean", NUMS),
    ("i <> j", IJ, "boolean", NUMS),
]
# A string from a native names another text inside a preload file, so N spells a number from literals of its own.
SHOW = {"integer": "N(E({}))", "real": "N(R2I(E({}) * 1000.0))", "boolean": "B(E({}))"}
DIGITS = "".join(f'        {"else" * (d > 0)}if i - i / 10 * 10 == {d} then\n            set s = "{d}" + s\n'
                 for d in range(10))


def preload_file(n, case):
    """One expression as a preload file: its own functions, then PreloadFiles writes a value for each row."""
    expression, operands, kind, rows = case
    body = "".join(f'    set s = s + " " + {SHOW[kind].format(", ".join(row))}\n' for row in rows)
    return f"""function B takes boolean v returns string
    if v then
        return "1"
    endif
    return "0"
endfunction
function N takes integer i returns string
    local string s = ""
    local boolean minus = i < 0
    if minus then
        set i = 0 - i
    endif
    loop
{DIGITS}        endif
        set i = i / 10
        exitwhen i == 0
    endloop
    if minus then
        set s = "-" + s
    endif
    return s
endfunction
function E takes {operands} returns {kind}
    return {expression}
endfunction
function PreloadFiles takes nothing returns nothing
    local string s = ""
{body}    call Preload("PROBE {n:02d} =" + s)
endfunction
"""


def probe(count):
    calls = "".join(f'    call Preload("PROBE {n:02d} load")\n    call Preloader("grammar\\\\c{n:02d}.txt")\n'
                    for n in range(count))
    return f"""// globals
//     integer probe_unused = 0
// endglobals
function Probe_Go takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
{calls}    call Preload("PROBE done S end")
    call PreloadGenEnd("jass-grammar.txt")
endfunction
function Probe_Start takes nothing returns nothing
    call TimerStart(CreateTimer(), 1.0, false, function Probe_Go)
endfunction
"""


def allow_local_files(prefix):
    """Set the registry value that lets `Preloader` read CustomMapData; False while 1.29.2 has not run in the prefix."""
    reg = prefix / "user.reg"
    section = "[Software\\\\Blizzard Entertainment\\\\Warcraft III]"
    text = reg.read_text(encoding="utf-8", errors="surrogateescape") if reg.exists() else ""
    if section not in text:
        return False
    if '"Allow Local Files"' not in text:
        at = text.index("\n\n", text.index(section))
        reg.write_text(text[:at] + '\n"Allow Local Files"=dword:00000001' + text[at:], encoding="utf-8",
                       errors="surrogateescape", newline="\n")
    return True


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--roc", action="store_true")
    parser.add_argument("--prefix", default="")
    parser.add_argument("--out", default="build/jass/jass-grammar.txt")
    parser.add_argument("--timeout", type=float, default=300)
    args = parser.parse_args()
    data, out = oww.data_dir().resolve(), Path(args.out)
    prefix = Path(args.prefix or f"build/retail/wine-grammar{'-roc' * args.roc}")
    out.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=out.parent) as tmp:
        work = Path(tmp)
        target = oww_parity.prepare(work, data, data / "Maps/(4)LostTemple.w3m", probe(len(CASES)))

        def play():
            ok, text = oww_retail.run(str(target), result="jass-grammar.txt", out=str(work / "rows.txt"),
                                      timeout=args.timeout, prefix=str(prefix), game_args=["-classic"] * args.roc)
            print(text)
            return ok

        if not allow_local_files(prefix) and not (play() and allow_local_files(prefix)):
            return 1
        folder = oww_retail.result_files(prefix, "jass-grammar.txt")[0].parent / "grammar"
        folder.mkdir(exist_ok=True)
        for n, case in enumerate(CASES):
            (folder / f"c{n:02d}.txt").write_text(preload_file(n, case), encoding="utf-8", newline="\r\n")
        if not play():
            return 1
        rows = (work / "rows.txt").read_text(encoding="utf-8", errors="replace")
    values = dict(re.findall(r'Preload\( "PROBE (\d\d) = ([^"]*)"', rows))
    lines = [f"{case[0]:24} {values.get(f'{n:02d}', 'does not compile')}" for n, case in enumerate(CASES)]
    out.write_text("\n".join(lines) + "\n", encoding="utf-8")
    print("\n".join(lines))
    return 0


if __name__ == "__main__":
    sys.exit(main())
