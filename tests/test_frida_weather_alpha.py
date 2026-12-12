#!/usr/bin/env python3
"""The weather alpha probe's controller checks its row filter without Frida or retail assets."""
import importlib.util
from pathlib import Path
import unittest

spec = importlib.util.spec_from_file_location(
    'weather_alpha', Path(__file__).resolve().parents[1] / 'tools/frida/trace_wc3_weather_alpha.py')
probe = importlib.util.module_from_spec(spec)
spec.loader.exec_module(probe)


class WeatherAlphaProbeTests(unittest.TestCase):
    def test_default_filter_is_prologue01_rain(self):
        self.assertEqual(probe.probe_config('32x16', '255,255,255,150'),
                         {'width': 32, 'height': 16, 'color': [255, 255, 255, 150]})

    def test_rgb_without_alpha_matches_any_alpha(self):
        self.assertEqual(probe.probe_config('64X64', '255,255,255'),
                         {'width': 64, 'height': 64, 'color': [255, 255, 255, None]})

    def test_bad_filters_are_refused(self):
        for texture, color in (('64', '255,255,255'), ('0x64', '255,255,255'), ('64x64', '255,255'),
                               ('64x64', '256,0,0'), ('64x64', '1,2,3,4,5')):
            with self.assertRaises(ValueError, msg=(texture, color)):
                probe.probe_config(texture, color)


if __name__ == '__main__':
    unittest.main()
