"""tools/parity/route_probe.py without retail data: the splice into a map script, the trace reader, the comparison."""
import contextlib
import importlib.util
import io
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("route_probe", ROOT / "tools/parity/route_probe.py")
probe = importlib.util.module_from_spec(spec)
spec.loader.exec_module(probe)

MAP = """globals
    integer udg_x = 0
endglobals

function InitCustomTriggers takes nothing returns nothing
endfunction

function main takes nothing returns nothing
    call CreateAllUnits(  )
    call InitBlizzard(  )
    call InitCustomTriggers(  )
    call RunInitializationTriggers(  )
endfunction

function config takes nothing returns nothing
endfunction
"""

PROBE = """// header
// globals
//         timer route_clock = null
//         integer route_n = 0
// endglobals
function Route_Start takes string map returns nothing
endfunction
"""

RETAIL = """function PreloadFiles takes nothing returns nothing
\tcall Preload( "PROBE t=1.00 s1 S start" )\r
\tcall Preload( "PROBE t=1.00 s1 P f0 0.0 0.0" )\r
\tcall Preload( "PROBE t=2.00 s1 O f0 300.0 400.0" )\r
\tcall Preload( "PROBE t=2.10 s1 P f0 30.0 40.0" )\r
\tcall Preload( "PROBE t=4.00 s1 P f0 300.0 400.0" )\r
\tcall Preload( "Splats\\\\SplatData.slk" )\r
\tcall Preload( "PROBE t=9.00 s1 E f0 300.0 400.0 0" )\r
\tcall PreloadEnd( 9.2 )\r
"""

OWW = RETAIL.replace("t=4.00 s1 P f0 300.0 400.0", "t=5.00 s1 P f0 300.0 400.0").replace(
    "t=2.10 s1 P f0 30.0 40.0", "t=2.10 s1 P f0 0.0 100.0")


class RouteProbe(unittest.TestCase):
    def test_splice_moves_globals_and_replaces_melee_start(self):
        out = probe.splice(MAP, PROBE, "lt")
        self.assertIn("    integer udg_x = 0\ntimer route_clock = null\ninteger route_n = 0\nendglobals", out)
        self.assertLess(out.index("function Route_Start"), out.index("function main"))
        main = out[out.index("function main"):out.index("function config")]
        self.assertNotIn("InitCustomTriggers", main)
        self.assertNotIn("RunInitializationTriggers", main)
        self.assertIn('    call Route_Start("lt")\nendfunction', main)
        self.assertIn("call CreateAllUnits", main)

    def test_splice_with_melee_keeps_the_maps_own_game(self):
        out = probe.splice(MAP, PROBE, melee=True)
        main = out[out.index("function main"):out.index("function config")]
        self.assertIn("call InitCustomTriggers(  )\n    call RunInitializationTriggers(  )\n    call Probe_Start()\n", main)

    def test_parse_reads_only_probe_lines(self):
        scenes = probe.parse_text(RETAIL)
        unit = scenes["s1"]["f0"]
        self.assertEqual(unit["orders"], [(2.0, 300.0, 400.0)])
        self.assertEqual(unit["end"], (300.0, 400.0, 0))
        self.assertEqual(len(unit["pos"]), 3)

    def test_each_order_is_a_leg_from_where_the_unit_stood(self):
        text = RETAIL.replace('\tcall PreloadEnd', '\tcall Preload( "PROBE t=6.00 s1 O f0 0.0 0.0" )\r\n'
                              '\tcall Preload( "PROBE t=7.50 s1 P f0 0.0 0.0" )\r\n\tcall PreloadEnd')
        out, back = probe.legs(probe.parse_text(text)["s1"]["f0"])
        self.assertEqual((out["arrive"], out["length"], out["end"][:2]), (2.0, 500.0, (300.0, 400.0)))
        self.assertEqual((back["arrive"], back["length"], back["near"]), (1.5, 500.0, 1.5))

    def test_compare_reports_arrival_length_and_gap(self):
        with tempfile.TemporaryDirectory() as tmp:
            r, o = Path(tmp) / "r.txt", Path(tmp) / "o.txt"
            r.write_text(RETAIL, encoding="utf-8")
            o.write_text(OWW, encoding="utf-8")
            text = io.StringIO()
            with contextlib.redirect_stdout(text):
                probe.compare(type("A", (), {"retail": str(r), "oww": str(o)}))
        row = [line for line in text.getvalue().splitlines() if line.startswith("s1")][0].split()
        self.assertEqual(row[2], "2.0/3.0")  # near: within 300 of the point first at the goal itself
        self.assertEqual(row[3], "2.0/3.0")  # arrival: 4.0 - 2.0 in retail, 5.0 - 2.0 here
        self.assertEqual(row[4], "500/524")  # retail walked straight, 500 units; here 100 up, then 424
        self.assertEqual(row[-1], "60")  # here it bent to (0, 100): 60 units off retail's line at its widest


if __name__ == "__main__":
    unittest.main()
