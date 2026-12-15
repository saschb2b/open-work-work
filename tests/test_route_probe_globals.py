"""Generated JASS can mark library boundaries inside the map's globals."""
import unittest

from test_route_probe import MAP, PROBE, probe


class ProbeGlobals(unittest.TestCase):
    def test_library_marker_is_not_a_terminator(self):
        script = MAP.replace("endglobals", "//endglobals from Library\n    endglobals // map")
        out = probe.splice(script, PROBE, "lt")
        self.assertIn("//endglobals from Library\ntimer route_clock = null\n"
                      "integer route_n = 0\n    endglobals // map", out)

    def test_missing_terminator(self):
        with self.assertRaises(SystemExit):
            probe.splice(MAP.replace("endglobals", "//endglobals from Library"), PROBE, "lt")


if __name__ == "__main__":
    unittest.main()
