"""Compare all three frames on the same pixel grid, even for scaled crops."""
from pathlib import Path
import tempfile
import unittest

from test_oww_compare import Image, oww_compare, picture


@unittest.skipIf(Image is None, "Pillow is not installed")
class RetailDelta(unittest.TestCase):
    def test_distance_to_reference_before_and_after(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            a = picture(root / "before.png")
            b = picture(root / "after.png", box=(50, 60, 149, 99))
            c = picture(root / "target.png", box=(50, 60, 149, 99))
            _, text = oww_compare.compose([a, b, c], ["A", "B", "Target"], crop=(25, 30, 150, 100),
                                          out=root / "sheet.jpg")
            self.assertIn("A vs B:", text)
            self.assertIn("vs Target", text)
            self.assertIn("4000 -> 0", text)
            self.assertIn("50,60,100,40", text)
            _, text = oww_compare.compose([b, a, c], out=root / "worse.jpg")
            self.assertIn("0 -> 4000", text)

    def test_resizing_disclosed_and_threshold_applied_to_both(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            a = picture(root / "a.png")
            b = picture(root / "b.png", size=(600, 450), box=(0, 0, 599, 449), colour=(40, 60, 90))
            c = picture(root / "c.png", size=(200, 150))
            _, text = oww_compare.compose([a, b, c], threshold=10, out=root / "sheet.jpg")
            self.assertIn("C was scaled to A", text)
            self.assertIn("0 -> 0", text)
            _, text = oww_compare.compose([a, b, c], threshold=9, out=root / "lower.jpg")
            self.assertIn("0 -> 120000", text)


if __name__ == "__main__":
    unittest.main()
