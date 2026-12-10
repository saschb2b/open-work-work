#!/usr/bin/env python3
"""Validate an Open Work Work PR description for human readability, hierarchy, proof, and word budget.

Usage:
  python3 .claude/skills/pr-description/scripts/check_pr_description.py [--title TITLE] [--no-proof] <file.md>
  gh pr view N --json title,body ... | python3 ... -
"""

from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

TITLE_MAX_CHARS = 80
TLDR_MIN_WORDS = 8
TLDR_MAX_WORDS = 50
TOTAL_TARGET_WORDS = 220
TOTAL_MAX_WORDS = 300
PARA_MAX_WORDS = 60
MAX_WHAT_CHANGED_BULLETS = 6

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


def check_description(
    text: str,
    title: str | None = None,
    require_proof: bool = True,
    max_words: int = TOTAL_MAX_WORDS,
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
            has_table = bool(TABLE_SEP.search(proof_body))
            has_image = bool(MD_IMAGE.search(proof_body))
            has_code = bool(FENCED_CODE.search(proof_body))
            if not (has_table or has_image or has_code):
                errors.append(
                    "`## Proof` must contain concrete evidence: a Before/After table, `pr-media` image(s), or command output"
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
    args = ap.parse_args(argv)

    text = sys.stdin.read() if args.path == "-" else Path(args.path).read_text(encoding="utf-8")
    errors, warnings, stats = check_description(
        text, title=args.title, require_proof=not args.no_proof, max_words=args.max_words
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
