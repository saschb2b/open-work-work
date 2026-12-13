#!/usr/bin/env python3
"""tools/oww_clicks.py: a retail run clicks each request a probe map writes once, in order (docs/retail-measurement.md).
The click is a fake that records its calls, so CI needs no X display. make test-oww-clicks runs this."""
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "tools"))
import oww_clicks  # noqa: E402


def preload(*lines: str) -> str:
    """A PreloadGenEnd file as 1.29.2 writes it."""
    return "function PreloadFiles takes nothing returns nothing\n\n" + \
        "".join(f'\tcall Preload( "PROBE t=1.00 p1 {line}" )\n' for line in lines) + \
        "\tcall PreloadEnd( 0.0 )\n\nendfunction\n\n"


class Requests(unittest.TestCase):
    def test_parses_numbered_requests_in_order(self):
        text = preload("CLICK 2 3 512 384", "P f0 1.0 2.0", "CLICK 1 1 10 20", "CLICK 3 2 5 5")
        self.assertEqual(oww_clicks.requests(text, 0), [(1, 1, 10, 20), (2, 3, 512, 384)])
        self.assertEqual(oww_clicks.requests(text, 1), [(2, 3, 512, 384)])

    def test_each_request_is_clicked_once_across_polls(self):
        with tempfile.TemporaryDirectory() as tmp:
            path, done = Path(tmp) / "clicks.txt", []
            asks = oww_clicks.Requests(lambda: [path] if path.exists() else [], lambda *a: done.append(a))
            asks.poll()
            path.write_text(preload("CLICK 1 3 512 384"), encoding="utf-8", newline="\n")
            asks.poll()
            asks.poll()
            path.write_text(preload("CLICK 1 3 512 384", "CLICK 2 3 600 300"), encoding="utf-8", newline="\n")
            asks.poll()
            self.assertEqual(done, [(3, 512, 384), (3, 600, 300)])
            self.assertEqual(asks.done, 2)


if __name__ == "__main__":
    unittest.main()
