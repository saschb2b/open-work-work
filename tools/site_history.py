"""Reconstruct the dated behavior sample separately from the live report queue."""
import csv
import re
from collections import Counter
from datetime import date
from html import escape
from itertools import accumulate

REPO = "https://github.com/saschb2b/open-work-work"
FORK = "2026-12-01"
MIGRATION = "2026-12-12"
FIELDS = "documented area behavior source issue gap merged change matched proof".split()
SERIES = {"recorded": "Cases recorded", "gap": "Reported gaps",
          "changed": "Changes merged", "matched": "Retail matches"}


def reviewed(folder):
    seen = set()
    for path in sorted(folder.glob("*.csv")):
        with path.open(encoding="utf-8", newline="") as stream:
            reader = csv.DictReader(stream)
            if reader.fieldnames != FIELDS:
                raise ValueError(f"{path}: expected {FIELDS}")
            for row in reader:
                key = row["area"], row["behavior"]
                if key in seen or not all(key) or None in row or None in row.values():
                    raise ValueError(f"{path}:{reader.line_num}: duplicate or incomplete case {key}")
                seen.add(key)
                source = row["source"]
                if not re.fullmatch(r"[PI][1-9]\d*", source):
                    raise ValueError(f"{path}:{reader.line_num}: invalid source {source}")
                for field in ("issue", "change", "proof"):
                    if row[field] and not re.fullmatch(r"[1-9]\d*", row[field]):
                        raise ValueError(f"{path}:{reader.line_num}: invalid {field}")
                for day, pr in (("merged", "change"), ("matched", "proof")):
                    if bool(row[day]) != bool(row[pr]):
                        raise ValueError(f"{path}:{reader.line_num}: missing {day} date or PR")
                if not row["documented"] or (source.startswith("I") and source[1:] != row["issue"]):
                    raise ValueError(f"{path}:{reader.line_num}: missing date or inconsistent issue")
                for day in (row["documented"], row["gap"], row["merged"], row["matched"]):
                    if day and not FORK <= row["documented"] <= date.fromisoformat(day).isoformat():
                        raise ValueError(f"{path}:{reader.line_num}: invalid date order")
                yield row


def records(folder, issues, areas):
    rows = list(reviewed(folder))
    if not rows:
        raise ValueError("Missing parity history")
    linked = {r["issue"]: r for r in rows if r["issue"]}
    for issue in issues:
        number = str(int(issue["number"]))
        if number not in linked:
            tags = {label["name"] for label in issue["labels"]}
            area = next((name for tag, name in areas.items() if tag in tags), "Other")
            linked[number] = dict(documented=issue["created_at"][:10], area=area,
                                  behavior=issue["title"], source="I" + number, issue=number,
                                  gap="", merged="", change="", matched="", proof="")
            rows.append(linked[number])
        row = linked[number]
        pr = issue.get("closing_pr")
        if pr and not (row["merged"] or row["matched"]) and any(runtime(f["path"]) for f in pr["files"]["nodes"]):
            row.update(merged=pr["mergedAt"][:10], change=str(int(pr["number"])))
    return sorted(rows, key=lambda row: row["documented"], reverse=True)


def runtime(path):
    roots = ("client/", "server/", "common/", "shared/", "renderer/", "sound/",
             "games/warcraft-3/game/", "games/warcraft-3/jass/", "games/warcraft-3/renderer/",
             "games/warcraft-3/menu/", "games/warcraft-3/ui/")
    return path.startswith(roots) and "/tests/" not in path and path.endswith((".c", ".h"))


def events(row):
    yield "recorded", row["documented"]
    if row["gap"]:
        yield "gap", row["gap"]
    if row["change"]:
        yield "changed", row["merged"]
    if row["proof"]:
        yield "matched", row["matched"]


def chart(rows, changelog):
    counts = {name: Counter() for name in SERIES}
    for row in rows:
        for name, day in events(row):
            counts[name][day] += 1
    releases = re.findall(r"^## (\d+\.\d+\.\d+) \((\d{4}-\d\d-\d\d)\)$", changelog, re.M)
    dates = sorted({FORK, MIGRATION, *(day for _, day in releases),
                    *(day for series in counts.values() for day in series)})
    start = date.fromisoformat(FORK)
    span = (date.fromisoformat(dates[-1]) - start).days + 1

    def x(day):
        return 1000 * ((date.fromisoformat(day) - start).days + 0.5) / span

    marks = "".join(f'<path class="release-line" d="M{x(day):.2f} 0v200"/>'
                    for day in sorted({day for _, day in releases}))
    shade = x(MIGRATION) - 500 / span
    lines = []
    legend = []
    daily = []
    for key, series in counts.items():
        totals = list(accumulate(series[day] for day in dates))
        steps = "".join(f"H{x(day):.2f}V{200 - 200 * n / len(rows):.2f}"
                        for day, n in zip(dates, totals))
        daily.append(totals)
        lines.append(f'<path class="{key}" d="M0 200{steps}H1000"/>')
        legend.append(f'<span class="{key}"><b>{totals[-1]}</b> {SERIES[key]}</span>')
    days = []
    for day, totals in zip(dates, zip(*daily)):
        links = " ".join(f'<a href="{REPO}/releases/tag/v{version}">v{version}</a>'
                         for version, released in reversed(releases) if day == released)
        cells = "".join(f'<td>{value}</td>' for value in totals)
        days.append(f'<tr><th scope="row">{day}</th>{cells}<td>{links}</td></tr>')
    return f"""
    <div class="history-key">{"".join(legend)}</div>
    <svg id="history-chart" viewBox="0 -5 1000 210" preserveAspectRatio="none" role="img"
         aria-label="Cumulative cases since the fork. The shaded period precedes issue tracking.">
      <rect width="{shade:.2f}" height="200" fill="var(--accent-wash)"/>
      {marks}{"".join(lines)}
    </svg>
    <div class="plot-dates"><span>{FORK}</span><span>{dates[-1]}</span></div>
    <details class="release-dates"><summary>Daily totals and release markers</summary>
      <div class="case-scroll" tabindex="0" role="region" aria-label="Cumulative history by date">
        <table><thead><tr><th>Date</th><th>Recorded</th><th>Gaps</th><th>Changed</th>
          <th>Matched</th><th>Releases</th></tr></thead><tbody>{"".join(days)}</tbody></table>
      </div>
    </details>
    """


def link(number, kind="pull"):
    return f'<a href="{REPO}/{kind}/{number}">#{number}</a>'


def entry(row):
    source = row["source"]
    refs = [link(source[1:], "issues" if source.startswith("I") else "pull")]
    if row["issue"] and source != "I" + row["issue"]:
        refs.append(link(row["issue"], "issues"))
    for pr in dict.fromkeys((row["change"], row["proof"])):
        if pr and source != "P" + pr:
            refs.append(link(pr))
    stage = list(events(row))[-1][0]
    return f"""<tr data-issue="{row['issue']}" data-stage="{stage}">
      <td>{escape(row['area'])}</td><th scope="row">{escape(row['behavior'])}</th>
      <td>{row['documented']}</td><td>{row['gap'] or '—'}</td>
      <td>{row['merged'] if row['change'] else '—'}</td>
      <td>{row['matched'] or '—'}</td><td>{" ".join(refs)}</td></tr>"""


def history(root, issues, areas):
    rows = records(root / "web/parity/history", issues, areas)
    changelog = (root / "CHANGELOG.md").read_text(encoding="utf-8")
    return {"__HISTORY__": chart(rows, changelog), "__CASES__": "\n".join(map(entry, rows)),
            "__CASE_COUNT__": str(len(rows))}
