#!/usr/bin/env python3
"""tools/oww_data.py (tools/oww.py data): the engine's archive order and edition filter, SLK rows with their profile
sections, string keys and pictures, over made-up archives packed into a temporary data folder with mpqtool.
make test-oww-data runs this."""
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest
import zlib

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "tools"))
import oww  # noqa: E402
import oww_data  # noqa: E402

SLK_ROC = 'ID;PWXL;N;E\nC;X1;Y1;K"unitID"\nC;X2;K"race"\nC;X3;K"prio"\nC;X1;Y2;K"hfoo"\nC;X2;K"human"\nC;X3;K5\nE\n'
SLK_TFT = SLK_ROC.replace("K5", "K6")
FONT = "Fonts\\FRIZQT__.TTF"


def tga(width: int, height: int, rgb: tuple[int, int, int]) -> bytes:
    """An uncompressed 24-bit TGA of one colour."""
    head = struct.pack("<BBBHHBHHHHBB", 0, 0, 2, 0, 0, 0, 0, 0, width, height, 24, 0)
    return head + bytes([rgb[2], rgb[1], rgb[0]]) * (width * height)


def blp1_paletted(width: int, height: int, bgra: tuple[int, int, int, int]) -> bytes:
    """A BLP1 with a palette and 8-bit alpha, every pixel palette entry 7."""
    palette = bytearray(1024)
    palette[28:32] = bytes(bgra[:3]) + b"\0"
    count = width * height
    offsets = [156 + 1024] + [0] * 15
    lengths = [count * 2] + [0] * 15
    head = struct.pack("<4s6I16I16I", b"BLP1", 1, 8, width, height, 5, 0, *offsets, *lengths)
    return head + bytes(palette) + bytes([7]) * count + bytes([bgra[3]]) * count


def blp1_jpeg(jpeg: bytes, width: int, height: int, split: int) -> bytes:
    """A BLP1 JPEG whose shared header is the JPEG's first `split` bytes and whose mip 0 is the rest."""
    offsets = [156 + 4 + split] + [0] * 15
    lengths = [len(jpeg) - split] + [0] * 15
    head = struct.pack("<4s6I16I16I", b"BLP1", 0, 0, width, height, 5, 0, *offsets, *lengths)
    return head + struct.pack("<I", split) + jpeg


def png_pixels(path: Path) -> tuple[int, int, list[tuple[int, ...]]]:
    """(width, height, RGBA pixels) of an 8-bit RGBA PNG, every row filter undone."""
    data = path.read_bytes()
    pos, idat, width = 8, b"", 0
    while pos < len(data):
        size, kind = struct.unpack(">I4s", data[pos:pos + 8])
        body = data[pos + 8:pos + 8 + size]
        if kind == b"IHDR":
            width, height = struct.unpack(">II", body[:8])
        elif kind == b"IDAT":
            idat += body
        pos += 12 + size
    raw, stride, rows, prev = zlib.decompress(idat), width * 4, [], bytearray(width * 4)
    for y in range(height):
        kind, line = raw[y * (stride + 1)], bytearray(raw[y * (stride + 1) + 1:(y + 1) * (stride + 1)])
        for i in range(stride):
            a, b, c = line[i - 4] if i >= 4 else 0, prev[i], prev[i - 4] if i >= 4 else 0
            p = a + b - c
            pred = [0, a, b, (a + b) // 2,
                    a if abs(p - a) <= abs(p - b) and abs(p - a) <= abs(p - c) else b if abs(p - b) <= abs(p - c) else c]
            line[i] = (line[i] + pred[kind]) & 0xFF
        rows.append(line)
        prev = line
    pixels = [tuple(row[i:i + 4]) for row in rows for i in range(0, stride, 4)]
    return width, height, pixels


class Archives(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        oww_data.ensure_built(oww.MPQTOOL, oww_data.BLP2JPG)
        cls.tmp = tempfile.TemporaryDirectory()
        root = Path(cls.tmp.name)
        cls.data, src = root / "data", root / "src"
        (cls.data / "Movies").mkdir(parents=True)
        src.mkdir()
        jpg = root / "src" / "red.jpg"
        (src / "red.tga").write_bytes(tga(4, 4, (200, 30, 30)))
        run = lambda *a: subprocess.run([str(a[0]), *a[1:]], check=True, capture_output=True, env=oww.tool_env())
        run(oww_data.BLP2JPG, "-o", str(jpg), str(src / "red.tga"))
        files = {
            "War3.mpq": {"Units\\UnitData.slk": SLK_ROC, "Units\\HumanUnitStrings.txt": "[hfoo]\nName=Footman\n",
                         "UI\\FrameDef\\GlobalStrings.fdf": 'StringList {\n    GAMEOVER_DEFEAT "Defeat!",\n}\n',
                         "Scripts\\human.ai": "// roc ai\n", "Textures\\Paletted.blp": blp1_paletted(2, 2, (10, 20, 250, 128)),
                         "Readme.txt": "roc only\n"},
            "War3x.mpq": {"Units\\UnitData.slk": SLK_TFT, "Custom_V1\\Units\\UnitData.slk": SLK_TFT,
                          "Units\\HumanUnitFunc.txt": "[hfoo]\nArt=BTNFootman.blp\nArt = BTNFootman2.blp\n",
                          "Textures\\Expansion.blp": blp1_jpeg(jpg.read_bytes(), 4, 4, 20)},
            "War3Local.mpq": {"Scripts\\human.ai": "// tft ai of a patched install\n"},
            "War3xLocal.mpq": {FONT: "tft font", "UI\\WorldEditStrings.txt": "[WorldEditStrings]\nWESTRING_HI=Hello\n",
                               "Units\\HumanUnitStrings.txt": "[hfoo]\nName=Footman TFT\nHotkey=F\n"},
            "Movies/Intro.mpq": {"Readme.txt": "movie archive, below War3.mpq\n"},
            "Test.w3m": {"Units\\UnitData.slk": SLK_TFT.replace("K6", "K9"),
                         "war3map.wts": "﻿STRING 3\r\n{\r\nAmy Diane\r\n}\r\n"},
        }
        for archive, members in files.items():
            pairs = []
            for i, (name, body) in enumerate(members.items()):
                path = src / f"{Path(archive).stem}-{i}"
                path.write_bytes(body if isinstance(body, bytes) else body.encode("utf-8"))
                pairs += [str(path), name]
            run(oww.MPQTOOL, "-mpq", str(cls.data / archive), "pack", *pairs)

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def data_cmd(self, *args: str) -> subprocess.CompletedProcess:
        return subprocess.run([sys.executable, str(oww.ROOT / "tools" / "oww.py"), "data", *args, "--data",
                               str(self.data)], capture_output=True, text=True, encoding="utf-8", errors="replace",
                              env=oww.tool_env())

    def test_search_order_is_the_engines(self):
        view = oww_data.View(self.data)
        # Sorted by file name, the last mounted first; a map is no .mpq and is only searched with --map.
        self.assertEqual([a.label for a in view.archives],
                         ["War3xLocal.mpq", "War3x.mpq", "War3Local.mpq", "War3.mpq", "Movies/Intro.mpq"])

    def test_cat_reads_the_expansion_copy_and_names_it(self):
        proc = self.data_cmd("cat", "Units/UnitData.slk")
        self.assertEqual(proc.returncode, 0, proc.stderr)
        self.assertIn("K6", proc.stdout)
        self.assertIn("War3x.mpq", proc.stderr)

    def test_roc_hides_the_expansion_and_tft_ai(self):
        self.assertIn("K5", self.data_cmd("cat", "Units\\UnitData.slk", "--roc").stdout)
        self.assertIn("roc ai", self.data_cmd("cat", "Scripts\\human.ai", "--roc").stdout)
        self.assertIn("tft ai", self.data_cmd("cat", "Scripts\\human.ai").stdout)
        self.assertIn("tft font", self.data_cmd("cat", FONT, "--roc").stdout)  # War3xLocal's fonts stay
        proc = self.data_cmd("cat", "Textures\\Expansion.blp", "--roc")  # a hidden .blp still loads
        self.assertEqual(proc.returncode, 0, proc.stderr)
        self.assertIn("hidden by the edition", proc.stderr)

    def test_all_marks_the_copy_read_and_the_hidden_ones(self):
        out = self.data_cmd("cat", "Units\\UnitData.slk", "--all", "--roc").stdout
        self.assertIn("War3x.mpq  <- hidden", out)
        self.assertIn("War3.mpq  <- reads", out)

    def test_map_comes_first(self):
        self.assertIn("K9", self.data_cmd("cat", "Units\\UnitData.slk", "--map", "Test.w3m").stdout)

    def test_missing_file_fails_clearly(self):
        proc = self.data_cmd("cat", "No\\Such.txt")
        self.assertEqual(proc.returncode, 1)
        self.assertIn("No\\Such.txt: in none of the", proc.stderr)

    def test_ls_find_grep_show_the_winning_archive(self):
        self.assertIn("UnitData.slk  [War3x.mpq]", self.data_cmd("ls", "Units").stdout)
        self.assertIn("Custom_V1/", self.data_cmd("ls").stdout)
        found = self.data_cmd("find", "*.blp").stdout.splitlines()
        self.assertEqual(found, ["Textures\\Expansion.blp  [War3x.mpq]", "Textures\\Paletted.blp  [War3.mpq]"])
        hits = self.data_cmd("grep", "Footman", "Units").stdout
        self.assertIn("Name=Footman TFT  [War3xLocal.mpq]", hits)
        self.assertNotIn("[War3.mpq]", hits)  # War3.mpq's copy is shadowed
        self.assertIn("War3.mpq", self.data_cmd("grep", "roc only").stdout)  # not Movies/Intro.mpq's
        self.assertEqual(self.data_cmd("find", "nothing*").returncode, 1)

    def test_slk_row_with_profile_section(self):
        proc = self.data_cmd("slk", "UnitData", "hfoo")
        self.assertEqual(proc.returncode, 0, proc.stderr)
        lines = proc.stdout.splitlines()
        self.assertEqual(lines[0], "Units\\UnitData.slk [War3x.mpq] row hfoo")  # not Custom_V1's
        self.assertIn("  prio=6", lines)
        self.assertIn("  Art=BTNFootman2.blp", lines)  # the last assignment of a section wins
        self.assertIn("  Name=Footman TFT", lines)
        self.assertIn("  prio=5", self.data_cmd("slk", "UnitData", "hfoo", "--roc").stdout.splitlines())
        picked = self.data_cmd("slk", "UnitData", "hfoo", "prio", "Hotkey", "bogus")
        self.assertEqual(picked.returncode, 1)
        self.assertIn("  Hotkey=F", picked.stdout.splitlines())
        self.assertNotIn("race", picked.stdout)
        self.assertIn("not in the row nor its profile section: bogus", picked.stdout)

    def test_strings(self):
        self.assertIn(": Defeat!", self.data_cmd("str", "GAMEOVER_DEFEAT").stdout)
        self.assertIn(": Hello", self.data_cmd("str", "WESTRING_HI").stdout)
        self.assertIn("Amy Diane", self.data_cmd("str", "TRIGSTR_003", "--map", "Test.w3m").stdout)
        self.assertEqual(self.data_cmd("str", "NO_SUCH_KEY").returncode, 1)

    def test_img_decodes_blp1_paletted_and_jpeg(self):
        out = Path(self.tmp.name) / "out"
        proc = self.data_cmd("img", "Textures\\Paletted.blp", "-o", str(out / "p.png"))
        self.assertEqual(proc.returncode, 0, proc.stderr)
        self.assertEqual(png_pixels(out / "p.png"), (2, 2, [(250, 20, 10, 128)] * 4))
        proc = self.data_cmd("img", "Textures\\Expansion.blp", "-o", str(out / "j.png"))
        self.assertEqual(proc.returncode, 0, proc.stderr)
        width, height, pixels = png_pixels(out / "j.png")
        self.assertEqual((width, height), (4, 4))
        self.assertTrue(all(abs(p[0] - 200) < 12 and p[1] < 50 and p[2] < 50 for p in pixels), pixels[:2])


class Parsers(unittest.TestCase):
    def test_slk_quotes_carry_over_and_repeated_rows(self):
        text = ('C;X1;Y1;K"id"\nC;X2;K"name"\nC;X3;K"cost"\nC;Y2;X1;K"a"\nC;X2;K"say ""hi"";ok"\n'
                'C;X1;Y3;K"a"\nC;X2;K"other"\nC;X3;K7\n')
        self.assertEqual(oww_data.slk_row(text, "a"), [("id", "a"), ("name", 'say "hi";ok'), ("cost", "7")])
        self.assertEqual(oww_data.slk_row(text, "b"), [])

    def test_profile_files_follow_the_game(self):
        files = oww_data.profile_files()
        self.assertIn("Units\\HumanUnitFunc.txt", files)
        self.assertLess(files.index("Units\\HumanUnitFunc.txt"), files.index("Units\\HumanUnitStrings.txt"))
        self.assertEqual(len(files), len(set(files)))


if __name__ == "__main__":
    unittest.main()
