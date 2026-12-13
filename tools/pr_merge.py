#!/usr/bin/env python3
"""Merge a pull request into dev, after the checks docs/pull-requests.md ("Merging") asks for.

  python3 tools/pr_merge.py --arm N      right after opening N: GitHub merges it once its required checks pass
  python3 tools/pr_merge.py N            check pull request N, then merge it now
  python3 tools/pr_merge.py --check N    only say whether it could merge now, and what is missing

--arm is the normal way. dev's ruleset names the required CI jobs, so GitHub's auto-merge waits for
the checks of the last push, however late it comes; nobody has to stay to press merge. --arm refuses a closed
pull request, a draft, another base, an open "Decision for the owner" and a red dev, then runs
`gh pr merge N --auto --merge`. A conflict does not block arming: the pull request merges once the conflict is
resolved and the checks of that push pass.

Merging now refuses unless all of this holds, and says which part does not:

  - the pull request is open, not a draft, and targets dev;
  - GitHub reports no conflict with dev, and dev has not since changed a file the branch changes. With either, the
    branch merges origin/dev in once (never a rebase), the suites for those files run, and CI runs on the push. A
    branch that is only behind merges as it is: dev moving is not an event;
  - every check on the head commit has finished and passed. A push starts them again; the run of the commit before
    says nothing about this one;
  - dev's own last CI run did not fail (--fixes-dev for the pull request that repairs it);
  - its description holds no open "Decision for the owner" (--owner-decided once the owner has answered).

Then it runs `gh pr merge N --merge --match-head-commit <sha>`: a merge commit, never squash.

Why a script: on 2026-12-06 dev broke twice in two hours, both times by a merge made before the checks of the head
commit had finished. #79 was merged eight seconds after the push that merged dev into it, and all three builds of
that commit then failed; #92 was merged two minutes before its Linux tests failed. The steps were written down
both times; this runs them.
"""

from __future__ import annotations

import argparse
import json
import re
import subprocess
import sys
import time

BASE = "dev"
OWNER_QUESTION = re.compile(r"decision for the owner", re.I)
PASSED = {"SUCCESS", "SKIPPED", "NEUTRAL"}
PR_FIELDS = "number,title,state,isDraft,baseRefName,headRefName,headRefOid,body,mergeable,statusCheckRollup"
SHOWN = 8  # files named in a refusal; the rest are counted
MERGEABLE_TRIES, MERGEABLE_WAIT = 6, 2.0  # asks and seconds between them while GitHub answers UNKNOWN


def gh(*args: str) -> str:
    proc = subprocess.run(["gh", *args], capture_output=True, text=True, encoding="utf-8", errors="replace")
    if proc.returncode:
        raise SystemExit(f"gh {' '.join(args)}: {proc.stderr.strip() or proc.stdout.strip()}")
    return proc.stdout


def both_changed(head: str) -> list[str]:
    """The files dev has changed since the branch left it that the branch changes too."""
    def git(*args: str) -> set[str]:
        proc = subprocess.run(["git", *args], capture_output=True, text=True, encoding="utf-8", errors="replace")
        if proc.returncode:
            raise SystemExit(f"git {' '.join(args)}: {proc.stderr.strip()}")
        return set(proc.stdout.split("\n")) - {""}
    git("fetch", "--quiet", "origin", BASE, head)
    branch = git("diff", "--name-only", f"origin/{BASE}...{head}")  # since the commit the two last shared
    return sorted(branch & git("diff", "--name-only", f"{head}...origin/{BASE}"))


def check_state(check: dict) -> str:
    """One entry of statusCheckRollup as passed, failed or pending."""
    if check.get("__typename") == "StatusContext":
        state = check.get("state", "")
        return "passed" if state == "SUCCESS" else "pending" if state in ("PENDING", "EXPECTED") else "failed"
    if check.get("status") != "COMPLETED":
        return "pending"
    return "passed" if check.get("conclusion") in PASSED else "failed"


def problems(number: int, run=gh, overlap=both_changed, owner_decided: bool = False,
             fixes_dev: bool = False, arming: bool = False) -> tuple[list[str], dict]:
    """Why pull request `number` must not merge now (empty when it may), and the pull request as gh describes it.
    With `arming`, only what must stop auto-merge: GitHub itself waits for the checks and for a resolved conflict."""
    for _ in range(MERGEABLE_TRIES):  # GitHub works a conflict out when first asked, and answers UNKNOWN meanwhile
        pr = json.loads(run("pr", "view", str(number), "--json", PR_FIELDS))
        if pr.get("mergeable") != "UNKNOWN" or pr["state"] != "OPEN":
            break
        time.sleep(MERGEABLE_WAIT)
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
    if arming:
        return found + red_dev(run, fixes_dev), pr
    again = f"in its branch run `git fetch origin {BASE} && git merge origin/{BASE}` (once, never a rebase), run " \
            f"the suites for those files, push, and let CI run on the result"
    shared = overlap(pr["headRefOid"])
    if pr.get("mergeable") == "CONFLICTING":
        found.append(f"#{number} conflicts with {BASE}: {again}")
    elif pr.get("mergeable") == "UNKNOWN":
        found.append(f"GitHub has not worked out yet whether #{number} conflicts with {BASE}: run this again in a moment")
    elif shared:
        more = f" and {len(shared) - SHOWN} more" if len(shared) > SHOWN else ""
        found.append(f"{BASE} has since changed {len(shared)} file(s) #{number} changes ({', '.join(shared[:SHOWN])}"
                     f"{more}): {again}")
    checks = [(c.get("name") or c.get("context") or "?", check_state(c)) for c in pr.get("statusCheckRollup") or []]
    failed = sorted(name for name, state in checks if state == "failed")
    pending = sorted(name for name, state in checks if state == "pending")
    if not checks:
        found.append(f"#{number} has no checks on {pr['headRefOid'][:8]} yet: a push starts them again, and the run "
                     f"of the commit before says nothing about this one")
    if failed:
        found.append(f"#{number} has failing checks: {', '.join(failed)}")
    if pending:
        found.append(f"#{number} has checks still running: {', '.join(pending)}")
    return found + red_dev(run, fixes_dev), pr


def red_dev(run, fixes_dev: bool) -> list[str]:
    """Why nothing may merge onto dev now: its last CI run failed and this is not the fix."""
    runs = json.loads(run("run", "list", "--branch", BASE, "--workflow", "CI", "--event", "push", "--limit", "1", "--json",
                          "conclusion,headSha,url"))
    if runs and runs[0].get("conclusion") == "failure" and not fixes_dev:
        return [f"{BASE} is red at {runs[0]['headSha'][:8]} ({runs[0].get('url', '')}): nothing merges onto it "
                f"but its fix (--fixes-dev), which the pull request that merged last writes"]
    return []


def arm(number: int, run=gh, **allow) -> tuple[bool, str]:
    found, pr = problems(number, run, arming=True, **allow)
    if found:
        return False, "\n".join(found)
    run("pr", "merge", str(number), "--auto", "--merge")
    conflict = " It conflicts with dev now: merge origin/dev in once and push." \
        if pr.get("mergeable") == "CONFLICTING" else ""
    return True, (f"#{number} merges into {BASE} by itself once the required checks of its head commit pass: "
                  f"{pr['title']}.{conflict}")


def merge(number: int, run=gh, overlap=both_changed, **allow) -> tuple[bool, str]:
    found, pr = problems(number, run, overlap, **allow)
    if found:
        return False, "\n".join(found)
    run("pr", "merge", str(number), "--merge", "--match-head-commit", pr["headRefOid"])
    return True, (f"#{number} merged into {BASE} at {pr['headRefOid'][:8]}: {pr['title']}\n"
                  f"Watch {BASE}'s run (`gh run list --branch {BASE} --event push --workflow CI --limit 1`): if it "
                  f"goes red, fix forward at once")


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("number", type=int, help="the pull request")
    ap.add_argument("--arm", action="store_true", help="turn on auto-merge: GitHub merges once the checks pass")
    ap.add_argument("--check", action="store_true", help="only report; merge nothing")
    ap.add_argument("--owner-decided", action="store_true", help="the owner answered the description's question")
    ap.add_argument("--fixes-dev", action="store_true", help="this pull request repairs a red dev")
    args = ap.parse_args()
    allow = {"owner_decided": args.owner_decided, "fixes_dev": args.fixes_dev}
    if args.check:
        found, pr = problems(args.number, **allow)
        print("\n".join(found) if found else f"#{args.number} can merge: {pr['title']}")
        return 1 if found else 0
    ok, text = (arm if args.arm else merge)(args.number, **allow)
    print(text)
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
