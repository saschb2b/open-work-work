#!/usr/bin/env python3
"""Unit tests for .claude/skills/pr-description/scripts/check_pr_description.py."""
import os
import sys
import unittest

sys.path.insert(
    0,
    os.path.join(
        os.path.dirname(os.path.abspath(__file__)),
        "..",
        ".claude",
        "skills",
        "pr-description",
        "scripts",
    ),
)
import check_pr_description as checker  # noqa: E402

SHA = "0123456789abcdef0123456789abcdef01234567"

GOOD_VISUAL_PR = f"""\
Hero auras stopped refreshing on illusions after a map reload, leaving them without glow or speed bonuses. Fixes #41, fixes #42.

## What changed

- **Illusion aura refresh:** Re-apply active aura buffs to mirror images after snapshot restore ([auras](docs/games/warcraft-3/aura-targets-and-overlays.md)).
- **Regression coverage:** Add an in-engine ROC/TFT test covering save/load with active hero illusions.

## Proof

`Maps/(2)PlunderIsle.w3m`, TFT, 1280x720, frame 400:

| Before | After | Retail 1.29.2 |
| --- | --- | --- |
| ![before](https://raw.githubusercontent.com/saschb2b/open-work-work/{SHA}/pr-99/before.jpg) | ![after](https://raw.githubusercontent.com/saschb2b/open-work-work/{SHA}/pr-99/after.jpg) | ![retail](https://raw.githubusercontent.com/saschb2b/open-work-work/{SHA}/pr-99/retail.jpg) |

The Blademaster's Mirror Images now show the Endurance Aura ring and move at boosted speed.

## Checked

- [x] `tools/oww.py test wc3-engine 'wc3_aura.illusion_reload'` failed before the fix, passes now
- [x] `make test-wc3-engine`: 412/412
- [x] `make lint`
- [x] Shots above in ROC and TFT

**Network and saves:** unchanged.
"""

GOOD_PERF_PR = """\
Terrain chunk culling rebuilt every tile index buffer each frame, causing stutters on large melee maps.

## What changed

- **Dirty-chunk uploads:** Rebuild terrain index buffers only when visibility or cliff deformation marks a chunk dirty.
- **Frustum culling:** Skip off-screen terrain chunks before issuing GL draw calls.

## Proof

`BUILD=release`, `Maps/(4)TwistedMeadows.w3x`, 1920x1080, 1000 frames:

| Metric | Before | After | Delta |
| --- | ---: | ---: | ---: |
| Frame time (p95) | 18.4 ms | 10.6 ms | -42% |
| Terrain draw calls | 412 | 188 | -54% |

## Checked

- [x] `make test-renderer-frame`: 24/24
- [x] `make lint`

**Network and saves:** unchanged.
"""


class PrDescriptionCheckTest(unittest.TestCase):
    def test_good_visual_and_perf_prs_pass_cleanly(self):
        errors, warnings, stats = checker.check_description(GOOD_VISUAL_PR, title="Refresh hero auras on illusions after reload")
        self.assertEqual(errors, [])
        self.assertEqual(warnings, [])
        self.assertLessEqual(stats["tldr_words"], checker.TLDR_MAX_WORDS)
        self.assertLessEqual(stats["total_words"], checker.TOTAL_TARGET_WORDS)

        errors, warnings, _ = checker.check_description(GOOD_PERF_PR, title="Cache terrain index buffers and cull off-screen chunks")
        self.assertEqual(errors, [])
        self.assertEqual(warnings, [])

    def test_word_budget_and_tldr_limits_are_enforced(self):
        long_tldr = " ".join(["word"] * 55) + ".\n\n## What changed\n\n- **One:** item.\n\n## Proof\n\n```text\nok\n```\n\n## Checked\n\n- [x] ok\n\n**Network and saves:** unchanged.\n"
        errors, _, _ = checker.check_description(long_tldr)
        self.assertTrue(any("upfront TL;DR" in e for e in errors))

        bloated = (
            "Short upfront summary of the fix.\n\n## What changed\n\n- **One:** "
            + " ".join(["detail"] * 310)
            + "\n\n## Proof\n\n```text\nok\n```\n\n## Checked\n\n- [x] ok\n\n**Network and saves:** unchanged.\n"
        )
        errors, _, _ = checker.check_description(bloated)
        self.assertTrue(any("over budget" in e for e in errors))

    def test_unpinned_or_local_pr_media_images_are_rejected(self):
        floating = GOOD_VISUAL_PR.replace(SHA, "pr-media")
        errors, _, _ = checker.check_description(floating)
        self.assertTrue(any("40-char commit SHA" in e for e in errors))

        local = GOOD_VISUAL_PR.replace(
            f"https://raw.githubusercontent.com/saschb2b/open-work-work/{SHA}/pr-99/before.jpg",
            "screenshots/before.jpg",
        )
        errors, _, _ = checker.check_description(local)
        self.assertTrue(any("local path" in e for e in errors))

    def test_broken_closing_keyword_and_missing_sections_are_rejected(self):
        bad = "Fixed lighting issues. Fixes #41 and #42.\n"
        errors, _, _ = checker.check_description(bad, title="x" * 85)
        self.assertTrue(any("title:" in e for e in errors))
        self.assertTrue(any("`## What changed`" in e for e in errors))
        self.assertTrue(any("`## Proof`" in e for e in errors))
        self.assertTrue(any("`## Checked`" in e for e in errors))
        self.assertTrue(any("Network and saves" in e for e in errors))
        self.assertTrue(any("Fixes #41 and #42" in e for e in errors))

    def test_no_proof_flag_allows_doc_only_pr(self):
        doc_pr = (
            "Clarify the Windows build prerequisites for MSYS2 so new contributors avoid missing-DLL errors.\n\n"
            "## What changed\n\n"
            "- **MSYS2 packages:** Document the exact `pacman` packages needed for FFmpeg.\n\n"
            "## Checked\n\n"
            "- [x] `make lint`\n"
            "- [x] `tools/oww.py docs`\n\n"
            "**Network and saves:** unchanged.\n"
        )
        errors, _, _ = checker.check_description(doc_pr, require_proof=True)
        self.assertTrue(any("`## Proof`" in e for e in errors))

        errors, warnings, _ = checker.check_description(doc_pr, require_proof=False)
        self.assertEqual(errors, [])
        self.assertEqual(warnings, [])


if __name__ == "__main__":
    unittest.main()
