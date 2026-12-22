#!/usr/bin/env python3
"""tools/oww_retail_video.py: the video settings a retail run's Wine prefix gets (docs/retail-measurement.md).
make test-oww-retail runs this."""
from pathlib import Path
import sys
import tempfile
import unittest

TOOLS = Path(__file__).resolve().parent.parent / "tools"
sys.path.insert(0, str(TOOLS))
import oww_retail_video  # noqa: E402

OTHER = '[Software\\\\Blizzard Entertainment\\\\Warcraft III] 1\n"Preferred Game Version"=dword:00000001'
LAST = '[Volatile Environment] 1\n"name"="caf\udce9"'


class VideoSettingsTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory(prefix="oww-retail-video-")
        self.prefix = Path(self.tmp.name)
        self.reg = self.prefix / "user.reg"

    def tearDown(self):
        self.tmp.cleanup()

    def write(self, *blocks):
        text = "\n\n".join(["WINE REGISTRY Version 2", *blocks]) + "\n"
        self.reg.write_text(text, encoding="utf-8", errors="surrogateescape", newline="\n")

    def blocks(self):
        text = self.reg.read_text(encoding="utf-8", errors="surrogateescape")
        return [block.strip("\n") for block in text.split("\n\n") if block.strip()]

    def section(self):
        found = [block for block in self.blocks() if block.startswith(oww_retail_video.SECTION)]
        self.assertEqual(len(found), 1)
        return dict(line.split("=dword:") for line in found[0].splitlines()[1:])

    def test_a_prefix_without_the_section_gets_it_whole_at_high(self):
        self.write(OTHER, LAST)
        self.assertEqual(oww_retail_video.prepare(self.prefix, "1920x1080"), "")
        values = self.section()
        # A quality value that is missing counts as Medium once the section exists.
        for name in ("modeldetail", "animquality", "texquality", "particles", "lights", "spellfilter"):
            self.assertEqual(values[f'"{name}"'], "00000002", name)
        self.assertEqual((values['"reswidth"'], values['"resheight"']), ("00000780", "00000438"))
        self.assertEqual(self.blocks()[1:3], [OTHER, LAST])

    def test_a_second_run_changes_the_size_alone(self):
        self.write(OTHER, LAST)
        oww_retail_video.prepare(self.prefix, "1024x768")
        before = self.section()
        self.assertEqual(oww_retail_video.prepare(self.prefix, "1280x720"), "")
        self.assertEqual(self.section(), {**before, '"reswidth"': "00000500", '"resheight"': "000002d0"})

    def test_chosen_detail_is_kept_and_named(self):
        for level, name in ((0, "Low"), (1, "Medium")):
            self.write(f'{oww_retail_video.SECTION} 5\n"modeldetail"=dword:{level:08x}', LAST)
            self.assertIn(f"at {name} detail", oww_retail_video.prepare(self.prefix, "800x600"))
            self.assertEqual(self.section(), {'"modeldetail"': f"{level:08x}", '"reswidth"': "00000320",
                                              '"resheight"': "00000258"})
            self.assertEqual(self.blocks()[-1], LAST)

    def test_a_section_without_the_value_means_medium(self):
        self.write(f'{oww_retail_video.SECTION} 5\n"gamma"=dword:0000001e')
        self.assertIn("at Medium detail", oww_retail_video.prepare(self.prefix, "800x600"))

    def test_a_new_prefix_has_seen_the_intro(self):
        """1.29.2 plays it before the map otherwise: 189 seconds where Wine has the decoder, past most time limits."""
        self.write(OTHER, LAST)
        oww_retail_video.prepare(self.prefix, "1024x768")
        seen = f'{oww_retail_video.MISC} '
        self.assertEqual([block.split("\n")[1:] for block in self.blocks() if block.startswith(seen)],
                         [['"seenintromovie"=dword:00000001']])
        before = self.blocks()
        oww_retail_video.prepare(self.prefix, "1024x768")
        self.assertEqual(self.blocks(), before)

    def test_other_values_beside_the_seen_intro_are_kept(self):
        self.write(f'{oww_retail_video.MISC} 5\n"seenintromovie"=dword:00000000\n"hd"=dword:00000001', LAST)
        oww_retail_video.prepare(self.prefix, "1024x768")
        self.assertEqual(self.blocks()[1].split("\n")[1:], ['"seenintromovie"=dword:00000001', '"hd"=dword:00000001'])
        self.assertIn(LAST, self.blocks())

    def test_a_prefix_without_a_registry_says_so(self):
        self.assertIn("user.reg", oww_retail_video.prepare(self.prefix, "800x600"))


if __name__ == "__main__":
    unittest.main()
