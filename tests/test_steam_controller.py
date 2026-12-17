"""Check the shipped Steam Input layouts, including duplicate Valve KeyValues group entries."""

import shlex
import unittest
from pathlib import Path

SHARE = Path(__file__).resolve().parents[1] / "games" / "warcraft-3" / "share"


def layout(filename):
    tokens = iter(shlex.split((SHARE / filename).read_text(encoding="utf-8")))
    groups = {}

    def block():
        fields = {}
        for key in tokens:
            if key == "}":
                return fields
            value = next(tokens)
            if value == "{":
                value = block()
            if key == "group":
                key = value["id"]
                if key in groups:
                    raise ValueError(f"duplicate group {key}")
                groups[key] = value
            elif key in fields:
                raise ValueError(f"duplicate field {key}")
            else:
                fields[key] = value
        raise ValueError("unclosed block")

    if (next(tokens), next(tokens)) != ("controller_mappings", "{"):
        raise ValueError("missing controller_mappings")
    root = block()
    sources = root["preset"]["group_source_bindings"]
    if list(tokens) or groups.keys() != sources.keys() or len(set(sources.values())) != len(groups):
        raise ValueError("unexpected data or conflicting controller inputs")
    return root["controller_type"], {source: groups[key] for key, source in sources.items()}


def outputs(group):
    return {key: next(iter(value["activators"].values()))["bindings"]["binding"]
            for key, value in group["inputs"].items()}


class SteamController(unittest.TestCase):
    def test_templates(self):
        models = {"2015": "controller_steamcontroller_gordon", "2026": "controller_triton"}
        for year, model in models.items():
            with self.subTest(model=model):
                name, groups = layout(f"oww_steam_{year}.vdf")
                self.assertEqual(name, model)
                self.assertEqual(groups["right_trackpad active"]["mode"], "absolute_mouse")
                self.assertEqual(outputs(groups["joystick active"])["click"], "xinput_button JOYSTICK_LEFT")
                self.assertEqual(groups["left_trigger active"]["settings"]["output_trigger"], "1")
                self.assertEqual(groups["right_trigger active"]["settings"]["output_trigger"], "2")
                self.assertEqual(groups["left_trackpad active"]["settings"]["requires_click"], "1")
                self.assertEqual(groups["left_trackpad active"]["mode"], "dpad")
                self.assertEqual(groups["gyro inactive"]["mode"], "gyro_to_mouse")
                grips = outputs(groups["switch active"])
                rear = "button_back_left", "button_back_right"
                upper = "_upper" if year == "2026" else ""
                self.assertEqual([grips[key + upper] for key in rear], ["xinput_button X", "xinput_button A"])
                left = outputs(groups["left_trackpad active"])
                if year == "2026":
                    self.assertEqual(left, {"dpad_west": "key_press F1", "dpad_north": "key_press F2",
                                            "dpad_east": "key_press F3", "dpad_south": "key_press F8"})
                    self.assertEqual([grips[key] for key in rear], ["xinput_button Y", "xinput_button B"])
                    self.assertEqual(outputs(groups["right_trackpad active"])["click"], "mouse_button LEFT")
                    left = outputs(groups["dpad active"])
                self.assertEqual(left, {"dpad_west": "xinput_button dpad_left", "dpad_north": "xinput_button dpad_up",
                                        "dpad_east": "xinput_button dpad_right", "dpad_south": "xinput_button dpad_down"})
                stick = "right_joystick active" if year == "2026" else "right_trackpad active"
                self.assertEqual(outputs(groups[stick])["click"], "xinput_button JOYSTICK_RIGHT")


if __name__ == "__main__":
    unittest.main()
