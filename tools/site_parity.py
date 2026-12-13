"""Static evidence for the homepage and the Warcraft III comparison page."""
import json
import re
from datetime import datetime, timezone
from urllib.parse import quote

from site_history import history

ISSUES = "https://github.com/saschb2b/open-work-work/issues?q="
AREAS = {"gameplay": "Gameplay", "ui": "Interface", "ai": "Computer players",
         "jass": "Map scripts", "network": "Multiplayer", "sound": "Sound", "renderer": "Rendering"}


def search(*labels):
    terms = "".join(f' label:"{label}"' if ":" in label else f" label:{label}" for label in labels if label)
    return ISSUES + quote("is:issue is:open label:parity" + terms)


def timeline(issues):
    """Reconstruct cumulative counts from creation and latest closure times."""
    opened = sorted(datetime.fromisoformat(i["created_at"].replace("Z", "+00:00")) for i in issues)
    closed = sorted(datetime.fromisoformat(i["closed_at"].replace("Z", "+00:00"))
                    for i in issues if i["closed_at"])
    if not opened:
        return "<p>No parity reports in this snapshot.</p>"
    start = opened[0]
    end = max(opened[-1], closed[-1] if closed else start)
    span = max(1, (end - start).total_seconds())

    def line(events):
        steps = ["M0 160"]
        for count, event in enumerate(events, 1):
            x = 600 * (event - start).total_seconds() / span
            y = 160 - 160 * count / len(opened)
            steps.append(f"H{x:.2f}V{y:.2f}")
        return " ".join(steps) + " H600"

    dates = "%d %b %Y" if span >= 86400 else "%d %b %H:%M"
    return f"""
    <div class="plot-key"><b>{len(opened)} filed</b><b>{len(closed)} closed</b></div>
    <svg class="plot" viewBox="0 -4 600 168" preserveAspectRatio="none" role="img"
         aria-label="Cumulative reports from {start:{dates}} to {end:{dates}} UTC">
      <path d="{line(opened)}"/><path d="{line(closed)}"/>
    </svg>
    <div class="plot-dates"><span>{start:{dates}}</span> UTC <span>{end:{dates}}</span></div>
    """


def reports(pages):
    for page in pages:
        if isinstance(page, list):
            # Existing offline snapshots are paginated REST responses.
            yield from (i for i in page if "pull_request" not in i)
            continue
        repo = page["data"]["repository"]
        for issue in repo["issues"]["nodes"]:
            events = issue["timelineItems"]["nodes"]
            closer = events[-1]["closer"] if events and issue["closed_at"] else None
            if (closer and closer.get("mergedAt") and closer["baseRefName"] == "dev"
                    and closer["repository"]["nameWithOwner"] == repo["nameWithOwner"]):
                issue["closing_pr"] = closer
            yield dict(issue, labels=issue["labels"]["nodes"])


def snapshot(path):
    if path is None:
        link = f'<a href="{search()}">View open reports on GitHub →</a>'
        return link, "<p>This build has no GitHub snapshot.</p>", "", []
    pages = json.loads(path.read_text(encoding="utf-8"))
    issues = list(reports(pages))
    active = [{label["name"] for label in i["labels"]} for i in issues if not i["closed_at"]]

    def count(*labels):
        return sum(all(label in tags for label in labels if label) for tags in active)

    metrics = [("", "Open reports"), ("priority:high", "High priority"),
               ("needs-measurement", "Need measurement")]
    links = "".join(f'<a href="{search(key)}"><strong>{count(key)}</strong>{title}</a>'
                    for key, title in metrics)
    date = datetime.now(timezone.utc).strftime("%d %b %Y")
    summary = f'<div class="report-counts">{links}</div><small>GitHub snapshot · {date} UTC</small>'
    rows = []
    scale = max(1, max(count(key) for key in AREAS))
    for key, name in sorted(AREAS.items(), key=lambda item: -count(item[0])):
        cells = []
        for label, title in metrics:
            value = count(key, label)
            width = 100 * value / scale
            cells.append(f'<td><a href="{search(key, label)}" style="--share:{width:.1f}%" '
                         f'aria-label="{name}, {title}, {value}">{value}</a></td>')
        rows.append(f'<tr><th scope="row">{name}</th>{"".join(cells)}</tr>')
    matrix = f"""
    <table class="report-areas">
      <thead><tr><th>Area</th><th>Open</th><th>High priority</th><th>To measure</th></tr></thead>
      <tbody>{"".join(rows)}</tbody>
    </table>
    <p class="fine">Select a count to see the reports. All bars use the same scale.
      One report can cover several areas.</p>
    """
    return summary, timeline(issues), matrix, issues


def fragments(root, path):
    summary, graph, areas, issues = snapshot(path)
    audit = (root / "docs/games/warcraft-3/map-audit.md").read_text(encoding="utf-8")
    table = audit.split("## Completion results", 1)[1].split("| Mission | Result | Notes |")[-1]
    rows = re.findall(r"^\| [^|]+ \| ([^|]+?) \|", table.split("\n\n")[0], re.MULTILINE)
    if not rows or set(rows) - {"finished", "finished, scripted win"}:
        raise ValueError("Review campaign outcomes in map-audit.md before publishing")
    own = rows.count("finished")
    game = root / "games/warcraft-3/game"
    guesses = sum(source.read_text(encoding="utf-8").count("BZ_COMPAT_GUESS:")
                  for source in game.rglob("*.c") if "tests" not in source.relative_to(game).parts)
    return {"__REPORTS__": summary, "__TIMELINE__": graph, "__AREAS__": areas,
            "__FINISHED__": str(len(rows)), "__OWN__": str(own), "__SCRIPTED__": str(len(rows) - own),
            "__GUESSES__": str(guesses), **history(root, issues, AREAS)}
