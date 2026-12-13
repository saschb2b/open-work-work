"""A dead Peasant also reports order zero. Keep it out of the arrival comparison (#1098)."""
import contextlib
import io
from pathlib import Path
import tempfile
from types import SimpleNamespace
import unittest

from test_route_probe import probe


class RouteLife(unittest.TestCase):
    def test_dead_walker_invalidates_the_comparison(self):
        trace = ("PROBE t=1 s4 P water 1600 -6400\n"
                 "PROBE t=2 s4 O water 3728 -7024\n"
                 "PROBE t=32 s4 E water 2118 -7217 0 ")
        with tempfile.TemporaryDirectory() as tmp:
            args = SimpleNamespace(retail=Path(tmp) / "retail", oww=Path(tmp) / "oww")
            for source in ("retail", "oww", None):
                with self.subTest(source=source):
                    for side, path in vars(args).items():
                        path.write_text(trace + ("0" if side == source else "220"), encoding="utf-8")
                    out = io.StringIO()
                    with contextlib.redirect_stdout(out):
                        status = probe.compare(args)
                    self.assertEqual(status, int(source is not None))
                    if source:
                        self.assertRegex(out.getvalue(), rf"s4\s+water\s+dead in {source}")
                    else:
                        self.assertIn("2118", out.getvalue())


if __name__ == "__main__":
    unittest.main()
