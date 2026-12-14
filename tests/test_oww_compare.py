#!/usr/bin/env python3
"""tools/oww_compare.py: `oww.py compare` composes a labelled side-by-side picture and measures what changed, on
made-up pictures. make test-oww-media runs this."""
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "tools"))
import oww_compare  # noqa: E402

try:
    from PIL import Image, ImageDraw
except ImportError:  # CI installs python3-pil (tools/ci/apt-packages.txt)
    Image = None


def picture(path: Path, size=(400, 300), box=None, colour=(200, 40, 40)) -> Path:
    image = Image.new("RGB", size, (30, 60, 90))
    if box:
        ImageDraw.Draw(image).rectangle(box, fill=colour)
    image.save(path)
    return path


class ParseTests(unittest.TestCase):
    def test_crop(self):
        self.assertEqual(oww_compare.parse_crop("10,20,30,40"), (10, 20, 30, 40))
        for bad in ("10,20,30", "a,b,c,d", "0,0,0,5", "-1,0,5,5"):
            with self.assertRaises(SystemExit):
                oww_compare.parse_crop(bad)

    def test_crop_box_scales_to_another_size(self):
        self.assertEqual(oww_compare.crop_box((100, 50, 200, 100), (1000, 500), (500, 250)), (50, 25, 150, 75))
        with self.assertRaises(SystemExit):
            oww_compare.crop_box((900, 0, 200, 10), (1000, 500), (1000, 500))


@unittest.skipIf(Image is None, "Pillow is not installed")
class ComposeTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.dir = Path(tmp.name)

    def test_measures_the_changed_box(self):
        a = picture(self.dir / "a.png")
        b = picture(self.dir / "b.png", box=(50, 60, 149, 99))  # 100x40 pixels
        out, text = oww_compare.compose([a, b], out=self.dir / "c.jpg")
        self.assertTrue(out.exists())
        self.assertIn("Before vs After:", text)
        self.assertIn("4000 pixels", text)
        self.assertIn("in 50,60,100,40 (x,y,w,h)", text)

    def test_identical_and_labels(self):
        a = picture(self.dir / "a.png")
        b = picture(self.dir / "b.png")
        c = picture(self.dir / "c.png", box=(0, 0, 10, 10))
        out, text = oww_compare.compose([a, b, c], ["Old", "New", "Retail"], out=self.dir / "s.jpg")
        self.assertIn("Old vs New: identical", text)
        with Image.open(out) as sheet:  # three 400 px panels and two gaps, under 1280: not scaled
            self.assertEqual(sheet.size, (3 * 400 + 2 * oww_compare.GAP, 300 + oww_compare.STRIP))

    def test_wide_result_is_shrunk_to_width(self):
        a = picture(self.dir / "a.png", size=(1920, 1080))
        b = picture(self.dir / "b.png", size=(1920, 1080))
        out, _ = oww_compare.compose([a, b], out=self.dir / "w.jpg")
        with Image.open(out) as sheet:
            self.assertLessEqual(sheet.width, oww_compare.WIDTH)
            self.assertGreaterEqual(sheet.width, oww_compare.WIDTH - 2)

    def test_crop_and_zoom_report_full_image_coordinates(self):
        a = picture(self.dir / "a.png")
        b = picture(self.dir / "b.png", box=(110, 120, 119, 129))
        out, text = oww_compare.compose([a, b], crop=(100, 100, 50, 50), zoom=4, out=self.dir / "z.jpg")
        self.assertIn("in 110,120,10,10 (x,y,w,h)", text)
        with Image.open(out) as sheet:
            self.assertEqual(sheet.height, 200 + oww_compare.STRIP)

    def test_other_size_is_scaled_to_measure(self):
        a = picture(self.dir / "a.png", size=(400, 300))
        b = picture(self.dir / "b.png", size=(200, 150))
        _, text = oww_compare.compose([a, b], out=self.dir / "o.jpg")
        self.assertIn("B was scaled to A", text)

    def test_refuses_wrong_counts(self):
        a = picture(self.dir / "a.png")
        with self.assertRaises(SystemExit):
            oww_compare.compose([a])
        with self.assertRaises(SystemExit):
            oww_compare.compose([a, a], ["Only one"])


class StartTests(unittest.TestCase):
    """`shot editor:MAP` starts the map editor on the map, which `shot --base --do` drives on both builds."""

    def test_editor_start(self):
        import oww
        self.assertEqual(oww.start_args("editor:Maps\\Scratch\\Meadows.w3x"), ["-editor", "Maps\\Scratch\\Meadows.w3x"])
        self.assertEqual(oww.start_args("Maps\\Scratch\\Meadows.w3x"), ["+map", "Maps\\Scratch\\Meadows.w3x"])
        with self.assertRaises(SystemExit):
            oww.start_args("Maps\\Scratch\\Meadows.txt")


if __name__ == "__main__":
    unittest.main()
