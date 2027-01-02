"""design_settings.py: every setting of the Options pages, read from the game's own tables.

docs/design/patterns/options-pages.md shows them as one table (tools/design_system.py). The sources are
common/options_controls.h, which has the controls, and common/options_pages.h, which says what stands on which page.
Retail's own words are in the player's language and in the player's data, so the C tables have a key for them or
nothing; their English comes from the two manual pages, which say what each setting does. settings() also reports where
the four disagree: a setting on two pages, one the manual leaves out or calls by another name.
"""
import re
from pathlib import Path

CONTROLS = "games/warcraft-3/common/options_controls.h"
PAGES = "games/warcraft-3/common/options_pages.h"
MANUAL = ("docs/gameplay-and-sound-options.md", "docs/video-and-graphics-options.md")
KEY = re.compile(r"[A-Z][A-Z0-9_]+")  # a GlobalStrings key such as COLON_PARTICLES or OFF

STRING = r'"((?:[^"\\]|\\.)*)"'
ENUM = re.compile(r"typedef enum \{((?:(?!typedef).)*)\} optionsControlId_t;", re.S)
SECTION = re.compile(r"\s*/\* ([^*:(]+?) ?(?:\*/|[:(])")
ENTRY = re.compile(r"\s*(OPTC_\w+),")
CONTROL = re.compile(rf"^ *\[(OPTC_\w+)\] = (?:OPT_POPUP\(|\{{ ){STRING}, (?:(OPT_\w+), )?([\d.]+)f?, "
                     rf"(?:NULL|{STRING})(?:, (\w+))?", re.M)
ITEMS = re.compile(r"optionsMenuItem_t const (\w+)\[\] = \{(.*?)\n\};", re.S)
ITEM = re.compile(rf"\{{ {STRING}, (-?\d+) \}}")
PAGE = re.compile(rf"^(?: *\[OPTP_\w+\]|static optionsPage_t const \w+) = (?:OPT_PAGE\(|\{{ ){STRING}, {STRING}"
                  rf"(?:, (?:NULL|{STRING}), (?:NULL|{STRING}), (\w+))?", re.M)
LINES = re.compile(r"optionsLine_t const (\w+)\[\] = \{(.*?)\n\};", re.S)
LINE = re.compile(rf"\{{ OPTL_HEADING, {STRING} \}}|OPT_LINE\((OPTC_\w+)")
MANUAL_ROW = re.compile(r"^\| ([^|]+?) \| ([^|]+?) \| `(\w+)`", re.M)
SPEED_ENDS = re.compile(r"#define OPTIONS_SCROLL_(?:SLOW|FAST) ([\d.]+)f")
OWN_LISTS = {  # the pop-ups the screen fills with names of the player's own machine: what they list, what a new player has
    "s_device": ("the computer's devices", "the system's"),
    "cl_muted_players": ("the players muted by name", "nobody"),
}


def line_of(text, at):
    return text.count("\n", 0, at) + 1


def words_of(label):
    """A label without its colon, a key's words where they are plain English ("OFF", "ALLIED_ONLY")."""
    label = re.sub(r"\\(.)", r"\1", label).removesuffix(":")
    return label.replace("_", " ").title() if KEY.fullmatch(label) else label


def sections(text):
    """[(OPTC_ name, page, line)] of the enum, whose comments name the pages."""
    match, found, page = ENUM.search(text), [], ""
    if not match:
        return found
    for i, row in enumerate(match[1].split("\n"), line_of(text, match.start(1))):
        if section := SECTION.match(row):
            page = section[1]
        if (entry := ENTRY.match(row)) and entry[1] != "OPTC_COUNT":
            found.append((entry[1], page, i))
    return found


def placed(text):
    """{OPTC_ name: [(page, the heading over it)]} by the pages' lists, and the pages that have a list. Retail's own
    page has none."""
    lines = {m[1]: LINE.findall(m[2]) for m in LINES.finditer(text)}
    found, listed = {}, set()
    for name, _, title, _, rows in (m.groups() for m in PAGE.finditer(text)):
        page, heading = title.removesuffix(" Options") if title else name, ""
        if rows:
            listed.add(page)
        for words, control in lines.get(rows, []):
            heading = words or heading
            if control:
                found.setdefault(control, []).append((page, heading))
    return found, listed


def control_words(kind, items, cvar):
    if kind in ("OPT_CHECK", "OPT_UNCHECK"):
        return "checkbox"
    if kind != "OPT_CHOICE":
        return "slider"
    return "pop-up: " + (", ".join(words for words, _ in items) if items else OWN_LISTS[cvar][0])


def start_words(kind, value, items, speeds, cvar):
    """What a new player has."""
    if kind in ("OPT_CHECK", "OPT_UNCHECK"):
        return "on" if (value != 0) == (kind == "OPT_CHECK") else "off"
    if kind == "OPT_CHOICE":
        return next((words for words, number in items if number == value), "") if items else OWN_LISTS[cvar][1]
    if kind == "OPT_SPEED":
        slow, fast = speeds
        return f"{(value - slow) / (fast - slow):.0%}"
    return f"{value:.0%}" if kind == "OPT_VOLUME" else f"{value:.1f}"


def settings(root):
    """([(page, words, control, start, cvar)] in the pages' order, [(path, line, what)] that is wrong). A checkbox under
    a heading finishes its sentence, so its words have the heading in front."""
    controls, pages = ((Path(root) / path).read_text(encoding="utf-8") for path in (CONTROLS, PAGES))
    items = {m[1]: [(words_of(words), int(value)) for words, value in ITEM.findall(m[2])] for m in ITEMS.finditer(controls)}
    speeds = [float(value) for value in SPEED_ENDS.findall(controls)]
    rows = {m[1]: m for m in CONTROL.finditer(controls)}
    manual = {}
    for path in MANUAL:
        text = (Path(root) / path).read_text(encoding="utf-8")
        for match in MANUAL_ROW.finditer(text):
            manual.setdefault(match[3], (match[1], match[2], path, line_of(text, match.start())))
    on, listed = placed(pages)
    found, wrong = [], []
    for name, page, line in sections(controls):
        if name not in rows:
            wrong.append((CONTROLS, line, f"{name} has no row in options_controls[]"))
            continue
        _, cvar, kind, value, label, choice = rows[name].groups()
        kind, choice = kind or "OPT_CHOICE", items.get(choice, [])
        stands = [where for where, _ in on.get(name, [])]
        if stands not in ([], [page]):
            wrong.append((CONTROLS, line, f"{name} is under {page} here and on {' and '.join(stands)} in {PAGES}"))
        elif not stands and label and page in listed:
            wrong.append((CONTROLS, line, f"{name} stands on no page of {PAGES}"))
        if kind == "OPT_CHOICE" and not choice and cvar not in OWN_LISTS:
            wrong.append((CONTROLS, line, f"{name} has no choices; say what it lists in OWN_LISTS of tools/design_settings.py"))
            continue
        told = manual.get(cvar)
        if not told:
            wrong.append((CONTROLS, line, f"{name}: neither {MANUAL[0]} nor {MANUAL[1]} has a row for `{cvar}`"))
            continue
        own = words_of(label) if label and not KEY.fullmatch(label) else told[1]
        if (page, own) != told[:2]:
            wrong.append((told[2], told[3], f"`{cvar}` is \"{own}\" on {page} in the game"))
        heading = on[name][0][1] if stands else ""
        found.append((page, f"{heading} {own}".strip(), control_words(kind, choice, cvar),
                      start_words(kind, float(value), choice, speeds, cvar), cvar))
    return found, wrong


def table(rows):
    """The settings as the Markdown table of the Options page."""
    head = ["| Page | Setting | Control | From the start | Cvar |", "|---|---|---|---|---|"]
    return "\n".join([*head, *(f"| {page} | {words} | {control} | {start} | `{cvar}` |"
                               for page, words, control, start, cvar in rows), ""])
