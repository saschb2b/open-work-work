#!/usr/bin/env python3
"""Merge a pull request into dev only when that cannot break dev.

  python3 tools/pr_merge.py N            check pull request N, then merge it
  python3 tools/pr_merge.py --check N    only say whether it could merge now, and what is missing

It refuses unless all of this holds, and says which part does not:

  - the pull request is open, not a draft, and targets dev;
  - its branch contains dev's current tip, so the commit CI tested is the tree dev will have. A branch that is
    behind is merged with dev again and pushed first (`git merge origin/dev`), and CI runs on the result;
  - every check on that head commit has finished and passed;
  - dev's own last CI run did not fail (--fixes-dev for the pull request that repairs it);
  - its description holds no open "Decision for the owner" (--owner-decided once the owner has answered).

Then it runs `gh pr merge N --merge --match-head-commit <sha>`: a merge commit, never squash, never --auto.

Why a script: on 2026-12-06 seven pull requests, each green on its own, were merged within seven minutes. One had
renamed a struct field another one used, and dev did not compile from then on, with CI red on every later merge
while more went in. The rule "update the next branch from dev before merging it" was written down; this enforces it.
"""

from __future__ import annotations

import argparse
import json
import re
import subprocess
import sys

BASE = "dev"
OWNER_QUESTION = re.compile(r"decision for the owner", re.I)
PASSED = {"SUCCESS", "SKIPPED", "NEUTRAL"}
PR_FIELDS = "number,title,state,isDraft,baseRefName,headRefName,headRefOid,body,statusCheckRollup"


def gh(*args: str) -> str:
    proc = subprocess.run(["gh", *args], capture_output=True, text=True, encoding="utf-8", errors="replace")
    if proc.returncode:
        raise SystemExit(f"gh {' '.join(args)}: {proc.stderr.strip() or proc.stdout.strip()}")
    return proc.stdout


def check_state(check: dict) -> str:
    """One entry of statusCheckRollup as passed, failed or pending."""
    if check.get("__typename") == "StatusContext":
        state = check.get("state", "")
        return "passed" if state == "SUCCESS" else "pending" if state in ("PENDING", "EXPECTED") else "failed"
    if check.get("status") != "COMPLETED":
        return "pending"
    return "passed" if check.get("conclusion") in PASSED else "failed"


def problems(number: int, run=gh, owner_decided: bool = False, fixes_dev: bool = False) -> tuple[list[str], dict]:
    """Why pull request `number` must not merge now (empty when it may), and the pull request as gh describes it."""
    pr = json.loads(run("pr", "view", str(number), "--json", PR_FIELDS))
    found = []
    if pr["state"] != "OPEN":
        return [f"#{number} is {pr['state'].lower()}"], pr
    if pr["isDraft"]:
        found.append(f"#{number} is a draft")
    if pr["baseRefName"] != BASE:
        found.append(f"#{number} targets {pr['baseRefName']}: every pull request targets {BASE}")
    if OWNER_QUESTION.search(pr.get("body") or "") and not owner_decided:
        found.append(f"#{number}'s description asks for a decision of the owner: it waits for the answer "
                     f"(--owner-decided once it is given)")
    compared = json.loads(run("api", f"repos/{{owner}}/{{repo}}/compare/{BASE}...{pr['headRefOid']}"))
    if compared.get("behind_by", 0):
        found.append(f"#{number} lacks {compared['behind_by']} commit(s) of {BASE}: in its branch run "
                     f"`git fetch origin && git merge origin/{BASE}`, push, and let CI run on the result")
    checks = [(c.get("name") or c.get("context") or "?", check_state(c)) for c in pr.get("statusCheckRollup") or []]
    failed = sorted(name for name, state in checks if state == "failed")
    pending = sorted(name for name, state in checks if state == "pending")
    if not checks:
        found.append(f"#{number} has no checks on {pr['headRefOid'][:8]} yet")
    if failed:
        found.append(f"#{number} has failing checks: {', '.join(failed)}")
    if pending:
        found.append(f"#{number} has checks still running: {', '.join(pending)}")
    runs = json.loads(run("run", "list", "--branch", BASE, "--workflow", "CI", "--limit", "1", "--json",
                          "conclusion,headSha,url"))
    if runs and runs[0].get("conclusion") == "failure" and not fixes_dev:
        found.append(f"{BASE} is red at {runs[0]['headSha'][:8]} ({runs[0].get('url', '')}): repair {BASE} first, "
                     f"and merge only that repair onto it (--fixes-dev). Look for an open repair before writing "
                     f"one (`gh pr list --base {BASE} --search \"Fix {BASE} in:title\"`), and title yours \"Fix {BASE}: ...\"")
    return found, pr


def merge(number: int, run=gh, **allow) -> tuple[bool, str]:
    found, pr = problems(number, run, **allow)
    if found:
        return False, "\n".join(found)
    run("pr", "merge", str(number), "--merge", "--match-head-commit", pr["headRefOid"])
    return True, f"#{number} merged into {BASE} at {pr['headRefOid'][:8]}: {pr['title']}"


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("number", type=int, help="the pull request")
    ap.add_argument("--check", action="store_true", help="only report; merge nothing")
    ap.add_argument("--owner-decided", action="store_true", help="the owner answered the description's question")
    ap.add_argument("--fixes-dev", action="store_true", help="this pull request repairs a red dev")
    args = ap.parse_args()
    allow = {"owner_decided": args.owner_decided, "fixes_dev": args.fixes_dev}
    if args.check:
        found, pr = problems(args.number, **allow)
        print("\n".join(found) if found else f"#{args.number} can merge: {pr['title']}")
        return 1 if found else 0
    ok, text = merge(args.number, **allow)
    print(text)
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
