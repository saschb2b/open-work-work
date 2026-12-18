"""Verify a full CI run on one dev commit before promotion and again before packaging."""

import json
import re
import subprocess

from pr_merge import gh


REQUIRED = {
    "scripts (shellcheck, actionlint)", "lint (make lint)", "docs (mkdocs --strict)",
    "build and test (Linux)", "browser (WebAssembly)", "release build (Linux)",
    "release build (Windows)", "release build (macOS)", "release build (Android)",
    "release build (PortMaster)",
}


def verify(sha, query=gh):
    """A green push or a successful workflow with skipped jobs is insufficient."""
    if not re.fullmatch("[0-9a-f]{40}", sha):
        raise SystemExit("Pass the full 40-character commit SHA of the release candidate.")
    runs = json.loads(query("run", "list", "--workflow", "ci.yml", "--branch", "dev", "--commit", sha,
                            "--json", "databaseId,event,headSha,headBranch,conclusion"))
    latest = next((run for run in runs if run["event"] in ("schedule", "workflow_dispatch")
                   and run["headBranch"] == "dev" and run["headSha"] == sha), None)
    if not latest or latest["conclusion"] != "success":
        raise SystemExit(f"No passing full CI run for {sha}. Check Actions or run gh workflow run ci.yml --ref dev.")
    run_id = str(latest["databaseId"])
    jobs = json.loads(query("run", "view", run_id, "--json", "jobs"))["jobs"]
    missing = REQUIRED - {job["name"] for job in jobs if job["conclusion"] == "success"}
    if missing:
        raise SystemExit(f"CI run {run_id} lacks passing jobs: {', '.join(sorted(missing))}")
    print(f"Full CI run {run_id} passed for {sha}")


def promote(sha, version):
    """Use one pinned commit even if dev advances while the platform builds run."""
    if not re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+", version):
        raise SystemExit("Expected a release version X.Y.Z")
    verify(sha)
    subprocess.run(["git", "fetch", "origin", "main", "dev"], check=True)
    subprocess.run(["git", "merge-base", "--is-ancestor", "origin/main", sha], check=True)
    subprocess.run(["git", "merge-base", "--is-ancestor", sha, "origin/dev"], check=True)
    tag = f"v{version}"
    subprocess.run(["git", "tag", "-a", tag, "-m", f"Open Work Work {version}", sha], check=True)
    subprocess.run(["git", "push", "--atomic", "origin", f"{sha}:refs/heads/main", f"refs/tags/{tag}"], check=True)
