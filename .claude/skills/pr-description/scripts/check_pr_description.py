#!/usr/bin/env python3
"""Validate an Open Work Work PR description for human readability, hierarchy, proof, and word budget.

Usage:
  python3 .claude/skills/pr-description/scripts/check_pr_description.py [--title TITLE] [--no-proof] <file.md>
  gh pr view N --json title,body ... | python3 ... -
"""

from __future__ import annotations

import argparse
import re
import subprocess
import sys
from pathlib import Path

TITLE_MAX_CHARS = 80
TLDR_MIN_WORDS = 8
TLDR_MAX_WORDS = 50
TOTAL_TARGET_WORDS = 220
TOTAL_MAX_WORDS = 300
PARA_MAX_WORDS = 60
MAX_WHAT_CHANGED_BULLETS = 6

VISUAL_DIR_PREFIXES = (
    "renderer/",
    "games/warcraft-3/renderer/",
    "games/warcraft-3/game/hud/",
    "games/warcraft-3/menu/",
    "games/warcraft-3/editor/",
    "editor/",
)
VISUAL_EXACT_PATHS = frozenset(
    {
        "client/cl_scrn.c",
        "client/cl_view.c",
        "client/cl_ents.c",
        "client/cl_fx.c",
        "client/cl_tent.c",
        "client/cl_launcher.c",
        "games/warcraft-3/game/units/build_preview.c",
        "games/warcraft-3/game/units/g_stock.c",
    }
)

FENCED_CODE = re.compile(r"```.*?```", re.DOTALL)
HTML_COMMENT = re.compile(r"<!--.*?-->", re.DOTALL)
MD_IMAGE = re.compile(r"!\[[^\]]*\]\(([^)]+)\)")
MD_LINK = re.compile(r"\[([^\]]+)\]\([^)]+\)")
INLINE_CODE = re.compile(r"`[^`\n]+`")
RAW_URL = re.compile(r"https?://\S+")
HEADING = re.compile(r"^##\s+(.+?)\s*$", re.MULTILINE)
BAD_CLOSING = re.compile(r"\b(?:fix(?:es|ed)?|close[sd]?|resolve[sd]?)\s+#\d+\s+(?:and|&)\s+#\d+", re.IGNORECASE)
PR_MEDIA_RAW = re.compile(
    r"^https://raw\.githubusercontent\.com/saschb2b/open-work-work/([0-9a-f]{40})/pr-\d+/[^/\s]+$"
)
PR_MEDIA_LOOSE = re.compile(r"pr-media|raw\.githubusercontent\.com/saschb2b/open-work-work/", re.IGNORECASE)
TABLE_SEP = re.compile(r"^\s*\|?(?:\s*:?-{3,}:?\s*\|)+\s*:?-{3,}:?\s*\|?\s*$", re.MULTILINE)


def prose_words(text: str) -> list[str]:
    """Count human prose words, ignoring code blocks, comments, URLs, images, and table rules."""
    cleaned = HTML_COMMENT.sub(" ", text)
    cleaned = FENCED_CODE.sub(" ", cleaned)
    lines = []
    for line in cleaned.splitlines():
        if TABLE_SEP.match(line):
            continue
        # Drop pure image-table rows so screenshot galleries do not eat the prose budget.
        if "|" in line and MD_IMAGE.search(line) and not re.sub(r"[|\s]", "", MD_IMAGE.sub("", line)):
            continue
        lines.append(line)
    cleaned = "\n".join(lines)
    cleaned = MD_IMAGE.sub(" ", cleaned)
    cleaned = MD_LINK.sub(r"\1", cleaned)
    cleaned = RAW_URL.sub(" ", cleaned)
    cleaned = INLINE_CODE.sub(" code ", cleaned)
    return re.findall(r"[A-Za-z0-9]+(?:['’-][A-Za-z0-9]+)*", cleaned)


def split_sections(text: str) -> tuple[str, dict[str, str]]:
    """Return (preamble_before_first_h2, {lowercase_heading: body})."""
    cleaned = HTML_COMMENT.sub("", text).strip()
    matches = list(HEADING.finditer(cleaned))
    if not matches:
        return cleaned, {}
    preamble = cleaned[:matches[0].start()].strip()
    sections: dict[str, str] = {}
    for i, m in enumerate(matches):
        end = matches[i + 1].start() if i + 1 < len(matches) else len(cleaned)
        sections[m.group(1).strip().lower()] = cleaned[m.end():end].strip()
    return preamble, sections


def visual_changed_files(paths: list[str]) -> list[str]:
    """Return repo-relative paths from `paths` that affect rendered UI, HUD, menus, or visuals."""
    matched: list[str] = []
    for raw in paths:
        norm = raw.replace("\\", "/").lstrip("./")
        if not norm:
            continue
        if norm.startswith(("tests/", "docs/")) or "/tests/" in norm:
            continue
        base = norm.rsplit("/", 1)[-1]
        if base.startswith(("t_", "test_")) or base.endswith(("_test.c", "_test.h")):
            continue
        if norm in VISUAL_EXACT_PATHS or norm.startswith(VISUAL_DIR_PREFIXES):
            matched.append(norm)
    return matched


def is_perf_table(proof_body: str) -> bool:
    """Return True if `proof_body` contains a measured Metric / Before / After / Delta table."""
    lines = proof_body.splitlines()
    for i, line in enumerate(lines):
        if i == 0 or not TABLE_SEP.match(line):
            continue
        header_cells = [c.strip().lower() for c in lines[i - 1].strip().strip("|").split("|")]
        has_delta = any("delta" in c for c in header_cells)
        has_baseline = any("before" in c or "after" in c or "metric" in c for c in header_cells)
        if has_delta and has_baseline:
            return True
    return False


def detect_git_changed_files(git_base: str) -> list[str]:
    """Return files changed between `git_base` and HEAD, or [] outside a repo/branch."""
    try:
        proc = subprocess.run(
            ["git", "diff", "--name-only", f"{git_base}...HEAD"],
            capture_output=True,
            text=True,
            check=False,
        )
    except OSError:
        return []
    if proc.returncode != 0:
        return []
    return [ln.strip() for ln in proc.stdout.splitlines() if ln.strip()]


def check_description(
    text: str,
    title: str | None = None,
    require_proof: bool = True,
    max_words: int = TOTAL_MAX_WORDS,
    require_media: bool = False,
    changed_files: list[str] | None = None,
    nonvisual_reason: str | None = None,
) -> tuple[list[str], list[str], dict[str, int]]:
    """Return (errors, warnings, stats) for a PR description."""
    errors: list[str] = []
    warnings: list[str] = []

    if title is not None:
        t = title.strip()
        if not t:
            errors.append("title: empty")
        elif len(t) > TITLE_MAX_CHARS:
            errors.append(f"title: {len(t)} chars, over {TITLE_MAX_CHARS} ({t!r})")

    preamble, sections = split_sections(text)
    tldr_count = len(prose_words(preamble))
    total_count = len(prose_words(text))
    stats = {"tldr_words": tldr_count, "total_words": total_count}

    if tldr_count == 0:
        errors.append("upfront TL;DR missing: open with 1-2 short sentences before the first `##` heading")
    elif tldr_count < TLDR_MIN_WORDS:
        warnings.append(f"upfront TL;DR is very short ({tldr_count} words); state both the issue and outcome")
    elif tldr_count > TLDR_MAX_WORDS:
        errors.append(f"upfront TL;DR is {tldr_count} words, over {TLDR_MAX_WORDS}; keep the opening to 1-2 crisp lines")

    if total_count > max_words:
        errors.append(f"prose is {total_count} words, over budget of {max_words}; trim filler or link to docs/")
    elif total_count > TOTAL_TARGET_WORDS:
        warnings.append(f"prose is {total_count} words (target <= {TOTAL_TARGET_WORDS}, cap {max_words})")

    if "what changed" not in sections:
        errors.append("missing `## What changed` section with concise, scannable bullets")
    else:
        bullets = [ln for ln in sections["what changed"].splitlines() if re.match(r"^\s*[-*]\s+", ln)]
        if not bullets:
            errors.append("`## What changed`: use concise bullet points (`- **Lead:** ...`) for scannability")
        elif len(bullets) > MAX_WHAT_CHANGED_BULLETS:
            warnings.append(
                f"`## What changed` has {len(bullets)} bullets (recommended <= {MAX_WHAT_CHANGED_BULLETS}); "
                "group by user-facing theme instead of listing every file"
            )

    if require_proof:
        proof_body = sections.get("proof")
        if proof_body is None:
            errors.append(
                "missing `## Proof` section (Before/After screenshot table on `pr-media`, perf table, or behavior proof; "
                "pass `--no-proof` only for trivial doc/chore PRs)"
            )
        else:
            proof_clean = HTML_COMMENT.sub("", proof_body)
            has_table = bool(TABLE_SEP.search(proof_clean))
            proof_images = [m.group(1).strip() for m in MD_IMAGE.finditer(proof_clean)]
            has_image = bool(proof_images)
            has_code = bool(FENCED_CODE.search(proof_clean))
            if not (has_table or has_image or has_code):
                errors.append(
                    "`## Proof` must contain concrete evidence: a Before/After screenshot table on `pr-media`, "
                    "measured perf table, or command output"
                )
            else:
                reason = (nonvisual_reason or "").strip()
                visual_files = visual_changed_files(changed_files or [])
                if (require_media or visual_files) and not has_image and not reason:
                    if visual_files:
                        shown = ", ".join(visual_files[:3])
                        if len(visual_files) > 3:
                            shown += f", +{len(visual_files) - 3} more"
                        errors.append(
                            f"`## Proof` must include Before/After screenshot(s) or a GIF on `pr-media` "
                            f"(not a text table) because visual/UI files changed ({shown}); "
                            "pass `--nonvisual-reason` only for genuinely non-visual changes"
                        )
                    else:
                        errors.append(
                            "`## Proof` must include Before/After screenshot(s) or a GIF on `pr-media` "
                            "(not a text table)"
                        )
                elif has_table and not has_image and not is_perf_table(proof_clean) and not reason:
                    warnings.append(
                        "`## Proof` uses a text table without screenshots; if players can see this change on screen "
                        "(HUD, menus, units, animations, projectiles, VFX), capture Before/After frames via "
                        "`oww shot --base` and `oww media` instead (or pass `--nonvisual-reason` if genuinely non-visual)"
                    )
                if len(proof_images) == 1 and not proof_images[0].lower().endswith(".gif"):
                    warnings.append(
                        "`## Proof` has only one static screenshot; prefer a Before | After (| Retail 1.29.2) "
                        "pair or a GIF for motion"
                    )

    checked_body = sections.get("checked")
    if checked_body is None:
        errors.append("missing `## Checked` section with ticked verification items")
    elif not re.search(r"^\s*-\s*\[[xX]\]\s+\S+", checked_body, re.MULTILINE):
        errors.append("`## Checked` needs at least one completed checkbox (`- [x] ...`)")

    if not re.search(r"^\*\*Network and saves:\*\*\s*\S+", text, re.MULTILINE):
        errors.append("missing `**Network and saves:** <unchanged | ...>` line")

    for m in BAD_CLOSING.finditer(HTML_COMMENT.sub("", text)):
        errors.append(f"GitHub only closes the first issue in `{m.group(0)}`; repeat the keyword (e.g. `Fixes #1, fixes #2`)")

    for m in MD_IMAGE.finditer(HTML_COMMENT.sub("", text)):
        url = m.group(1).strip()
        if not url.startswith(("http://", "https://")):
            errors.append(f"image `{url}` is a local path; push shots to `pr-media` and embed by pinned raw URL")
        elif PR_MEDIA_LOOSE.search(url) and not PR_MEDIA_RAW.match(url):
            errors.append(
                f"image `{url}` must pin a 40-char commit SHA under `pr-N/` "
                "(https://raw.githubusercontent.com/saschb2b/open-work-work/<40-char-sha>/pr-N/<file>)"
            )

    # Check for dense prose walls (paragraphs over PARA_MAX_WORDS outside code blocks and tables).
    stripped = FENCED_CODE.sub("", HTML_COMMENT.sub("", text))
    para: list[str] = []

    def flush_para() -> None:
        if not para:
            return
        block = " ".join(para)
        n = len(prose_words(block))
        if n > PARA_MAX_WORDS:
            snippet = block[:50].strip()
            warnings.append(f"paragraph has {n} words (over {PARA_MAX_WORDS}): `{snippet}...` - split or use bullets")
        para.clear()

    for line in stripped.splitlines():
        s = line.strip()
        if not s or s.startswith(("#", "|", "-", "*", ">", "**Network and saves:**", "**Follow-ups:**")):
            flush_para()
        else:
            para.append(s)
    flush_para()

    return errors, warnings, stats


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("path", help="Path to PR description Markdown file, or `-` for stdin")
    ap.add_argument("--title", help="Optional PR title to check (<= 80 chars)")
    ap.add_argument("--no-proof", action="store_true", help="Allow omitting `## Proof` (trivial docs/chore PRs only)")
    ap.add_argument("--max-words", type=int, default=TOTAL_MAX_WORDS, help=f"Hard prose word cap (default {TOTAL_MAX_WORDS})")
    ap.add_argument(
        "--require-media",
        action="store_true",
        help="Require `pr-media` screenshot(s) or a GIF in `## Proof` (do not accept a text table alone)",
    )
    ap.add_argument(
        "--changed-files",
        nargs="*",
        default=None,
        help="Explicit repo-relative changed files (overrides `git diff <git-base>...HEAD` visual-path detection)",
    )
    ap.add_argument(
        "--git-base",
        default="origin/dev",
        help="Git base ref for automatic visual-path detection (default: origin/dev)",
    )
    ap.add_argument(
        "--no-git",
        action="store_true",
        help="Skip automatic `git diff` visual-path detection",
    )
    ap.add_argument(
        "--nonvisual-reason",
        default=None,
        help="Short reason why a PR touching visual/UI files or using a text table has no screenshots",
    )
    args = ap.parse_args(argv)

    changed_files: list[str]
    if args.changed_files is not None:
        changed_files = args.changed_files
    elif args.no_git or args.no_proof:
        changed_files = []
    else:
        changed_files = detect_git_changed_files(args.git_base)

    text = sys.stdin.read() if args.path == "-" else Path(args.path).read_text(encoding="utf-8")
    errors, warnings, stats = check_description(
        text,
        title=args.title,
        require_proof=not args.no_proof,
        max_words=args.max_words,
        require_media=args.require_media,
        changed_files=changed_files,
        nonvisual_reason=args.nonvisual_reason,
    )

    for w in warnings:
        print(f"warn: {w}")
    for e in errors:
        print(f"error: {e}")
    status = "FAIL" if errors else "OK"
    print(f"{status}: {stats['total_words']}/{args.max_words} prose words (TL;DR: {stats['tldr_words']}/{TLDR_MAX_WORDS})")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
