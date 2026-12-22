#!/usr/bin/env python3
"""design_system.py: docs/design/ checked against the code it describes, and what is made from it.

  python3 tools/oww.py design             # every finding with its file and line; exit 1 when there is one
  python3 tools/oww.py design --write     # first brings styles/tokens.css and the table of settings up to date

The pages are in the Open Design System Format (https://github.com/saschb2b/Open-Design-System-Format): Markdown with
a header of YAML, of which parse_header reads the part the pages use. What a header says is compared, not believed:
`symbols` names what must still stand in a source, `code` where a token's value comes from, `examples` the HTML files
beside the page. The table of settings comes from the game's own (tools/design_settings.py).

`make lint` reports the same findings, so a pull request that changes a source and not its page does not pass.
tools/site_design.py makes the design site from the same Bundle. Tests: tests/test_design_system.py.
"""
import re
import sys
from html.parser import HTMLParser
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))  # lint.py runs with -I
import design_settings  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
DIR = "docs/design"
TOKENS_CSS = "styles/tokens.css"
COMPONENTS_CSS = "styles/components.css"
SETTINGS_PAGE = "patterns/options-pages.md"
SETTINGS = re.compile(r"(<!-- settings:begin -->\n).*?(<!-- settings:end -->)", re.S)
# What `applies_to` may name: the places a player meets (foundations/surfaces.md).
SURFACES = ("game", "menu", "launcher", "editor", "website")
REQUIRED = ("type", "title", "description", "applies_to", "generated")

HEADER = re.compile(r"---\n(.*?)\n---\n", re.S)
CODE = re.compile(r"^```.*?^```|`[^`\n]*`", re.S | re.M)
COMMENT = re.compile(r"<!--.*?-->", re.S)
HEADING = re.compile(r"^(#{1,6}) +(.+?) *$", re.M)
LINK = re.compile(r"\[[^\]]*\]\(([^)\s]+)\)")
TOKEN = re.compile(r"\{([a-z][a-z0-9-]*\.[a-z][a-z0-9-]*)\}")
RGB = re.compile(r"\b(\d{1,3})\s*,\s*(\d{1,3})\s*,\s*(\d{1,3})\b\s*(?:,\s*(\d{1,3})\b)?")
NUMBER = re.compile(r"\(?\s*(-?\d+(?:\.\d+)?)f?\b")


# ---- Reading a page ----

class HeaderError(ValueError):
    """What parse_header can't read, with its line in the file."""

    def __init__(self, line, what):
        super().__init__(what)
        self.line = line


def split_flow(text):
    """The parts of a `[list]` or `{ map }`, cut at its own commas."""
    parts, part, depth, quote = [], "", 0, ""
    for c in text:
        if quote:
            quote = "" if c == quote else quote
        elif c in "\"'" and part.rstrip()[-1:] in ("", ":", "[", "{"):  # an apostrophe inside a word is one
            quote = c
        elif c in "[{":
            depth += 1
        elif c in "]}":
            depth -= 1
        elif c == "," and not depth:
            parts.append(part)
            part = ""
            continue
        part += c
    return [p.strip() for p in [*parts, part] if p.strip()]


def parse_value(text, line):
    """A string, a `[list]` or a `{ map }`. A number stays the string it is written as."""
    if text[0] in "[{":
        if text[-1] != "]}"["[{".index(text[0])]:
            raise HeaderError(line, f"`{text}` does not end on its line")
        parts = split_flow(text[1:-1])
        return [parse_value(p, line) for p in parts] if text[0] == "[" else dict(parse_pair(p, line) for p in parts)
    if text[0] in "\"'":
        if len(text) < 2 or text[-1] != text[0]:
            raise HeaderError(line, f"{text} has no closing quote")
        return text[1:-1]
    if ": " in text or " #" in text:
        raise HeaderError(line, "a value with `: ` or ` #` in it needs quotes")
    return text


def parse_pair(text, line):
    """`key: value`; the value is None where it follows on the next lines."""
    key, colon, value = text.partition(": ")
    if colon and value.strip():
        return key, parse_value(value.strip(), line)
    if not text.endswith(":"):
        raise HeaderError(line, f"`{text}` is neither `key: value` nor `- value`")
    return text[:-1], None


def parse_block(rows, at, indent):
    """The map or list at `indent`, and the row after it. rows: [(line, indent, text)]."""
    found = [] if rows[at][2].startswith("- ") else {}
    while at < len(rows) and rows[at][1] == indent:
        line, _, text = rows[at]
        if text.startswith("- ") != isinstance(found, list):
            raise HeaderError(line, "a list and a map stand at one depth")
        if isinstance(found, list):
            item = text[2:].strip()
            if item[0] not in "\"'[{" and (": " in item or item.endswith(":")):
                rows[at] = (line, indent + 2, item)  # a map whose first key stands behind the dash
                value, at = parse_block(rows, at, indent + 2)
            else:
                value, at = parse_value(item, line), at + 1
            found.append(value)
            continue
        key, value = parse_pair(text, line)
        at += 1
        if value is None:
            if at == len(rows) or rows[at][1] <= indent:
                raise HeaderError(line, f"`{key}` has no value")
            value, at = parse_block(rows, at, rows[at][1])
        if key in found:
            raise HeaderError(line, f"`{key}` stands here twice")
        found[key] = value
    if at < len(rows) and rows[at][1] > indent:
        raise HeaderError(rows[at][0], "stands further right than the line above allows")
    return found, at


def parse_header(text):
    """The header of a page as maps, lists and strings: the part of YAML these pages use."""
    match = HEADER.match(text)
    if not match:
        raise HeaderError(1, "no header between two lines of `---`")
    rows = [(i, len(row) - len(row.lstrip(" ")), row.strip()) for i, row in enumerate(match[1].split("\n"), 2)
            if row.strip() and not row.lstrip().startswith("#")]
    found, at = parse_block(rows, 0, rows[0][1]) if rows else ({}, 0)
    if at < len(rows) or not isinstance(found, dict):
        raise HeaderError(rows[min(at, len(rows) - 1)][0], "the header is not one map")
    return found


def slug(words):
    """A heading's anchor as MkDocs and GitHub write it, which is the same for letters, digits and spaces."""
    return re.sub(r"[^\w\- ]", "", words.lower()).strip().replace(" ", "-")


def prose(text):
    """The text with code and comments blanked, its lines kept."""
    return CODE.sub(lambda m: re.sub(r"[^\n]", " ", m[0]), COMMENT.sub(lambda m: re.sub(r"[^\n]", " ", m[0]), text))


class Page:
    """One Markdown file of the bundle. `name` counts from docs/design/, `path` from the repository."""

    def __init__(self, name, text):
        self.name, self.path, self.text = name, f"{DIR}/{name}", text
        match = HEADER.match(text)
        self.body = text[match.end():] if match else text
        self.header, self.error = {}, None
        try:
            self.header = parse_header(text)
        except HeaderError as error:
            self.error = error

    @property
    def title(self):
        match = HEADING.search(prose(self.body))
        return self.header.get("title") or (match[2] if match else self.name)

    def line(self, words):
        """The line `words` first stand on, for a finding."""
        return self.text.count("\n", 0, max(self.text.find(words), 0)) + 1

    def examples(self):
        """The examples' names counted from docs/design/."""
        folder = self.name.rpartition("/")[0]
        return [f"{folder}/{name}" if folder else name for name in self.header.get("examples", [])]


class Bundle:
    """docs/design/ of a repository: its pages by name, and the files beside them."""

    def __init__(self, root=ROOT):
        self.root = Path(root)
        self.folder = self.root / DIR
        names = sorted(p.relative_to(self.folder).as_posix() for p in self.folder.rglob("*.md"))
        self.pages = {name: Page(name, self.read(f"{DIR}/{name}")) for name in names}

    def read(self, path):
        """A file of the repository, None where there is none."""
        file = self.root / path
        return file.read_text(encoding="utf-8") if file.is_file() else None

    def tokens(self):
        """{group.name: value} of every page. The value of a name defined twice is the last one; check_tokens says so."""
        return {f"{group}.{name}": value for page in self.pages.values()
                for group, names in page.header.get("tokens", {}).items() for name, value in names.items()}


# ---- What a source says ----

def source_value(text, name):
    """What the source gives `name`: a color as CSS writes it, or a number. None where it has neither.
    Names: a C constant or macro, `.field` of one designated entry as `ENTRY.field`, or a CSS variable `--name`."""
    entry, _, member = name.rpartition(".")
    if entry:
        text = text.partition(f"[{entry}]")[2]
    if name.startswith("--"):
        match = re.search(rf"(?<![\w-]){re.escape(name)}\s*:\s*([^;]+);", text)
        return match[1].strip().lower() if match else None
    word = re.escape(member)
    match = re.search(rf"#define\s+{word}\s+(.+)|(?<!\w){word}\s*=\s*(.+)", text)
    if not match:
        return None
    value = match[1] or match[2]
    if rgb := RGB.search(value):
        red, green, blue = (int(rgb[i]) for i in (1, 2, 3))
        alpha = int(rgb[4] or 255)
        return f"#{red:02x}{green:02x}{blue:02x}" if alpha == 255 else f"rgb({red} {green} {blue} / {alpha / 2.55:.0f}%)"
    number = NUMBER.match(value)
    return number[1] if number else None


def same_value(token, source):
    """A token against its source: 13px is the C constant 13.0f."""
    if source is None:
        return False
    try:
        return float(token.removesuffix("px")) == float(source)
    except ValueError:
        return token.lower() == source


# ---- What is made from the pages ----

def css_name(token):
    return "--" + token.replace(".", "-")


def tokens_css(bundle):
    """styles/tokens.css: every token as a CSS variable, for the examples and the site."""
    rows = [f"  {css_name(token)}: {value};" for token, value in bundle.tokens().items()]
    return "\n".join(["/* The `tokens` of the pages in docs/design/, written by `python3 tools/oww.py design --write`. */",
                      ":root {", *rows, "}", ""])


def with_settings(bundle, page):
    """The Options page's text with its table as the game has it now."""
    table = design_settings.table(design_settings.settings(bundle.root)[0])
    return SETTINGS.sub(lambda m: m[1] + table + m[2], page.text)


def made(bundle):
    """[(path, text)] of the files that are made, or hold something that is."""
    found = [(f"{DIR}/{TOKENS_CSS}", tokens_css(bundle))]
    page = bundle.pages.get(SETTINGS_PAGE)
    return found + [(page.path, with_settings(bundle, page))] if page else found


def update(root=ROOT):
    """Writes what is made and returns the paths that changed: none while a header can't be read, or its tokens would go."""
    bundle, changed = Bundle(root), []
    if any(page.error for page in bundle.pages.values()):
        return changed
    for path, text in made(bundle):
        if bundle.read(path) != text:
            file = bundle.root / path
            file.parent.mkdir(parents=True, exist_ok=True)
            file.write_text(text, encoding="utf-8", newline="\n")
            changed.append(path)
    return changed


# ---- The checks: each yields (path, line, what) ----

def check_headers(bundle):
    for page in bundle.pages.values():
        if page.name == "index.md":
            for key in ("okf_version", "odsf_version"):
                if not page.header.get(key):
                    yield page.path, 1, f"the header has no `{key}`"
            continue
        for key in REQUIRED:
            if not page.header.get(key):
                yield page.path, 1, f"the header has no `{key}`"
        for surface in page.header.get("applies_to", []):
            if surface not in SURFACES:
                yield page.path, page.line("applies_to:"), f"`{surface}` is no surface; there are {', '.join(SURFACES)}"
        heading = HEADING.search(prose(page.body))
        if not heading or heading[1] != "#" or heading[2] != page.header.get("title"):
            yield page.path, page.line("\n# ") + 1, "the page's first heading is not its title"
        if not re.fullmatch(r"\d{4}-\d{2}-\d{2}", (page.header.get("generated") or {}).get("at", "")):
            yield page.path, page.line("generated:"), "`generated` needs `by` and the day in `at`"
        for source in page.header.get("sources", []):
            if not source.get("resource") or not source.get("title"):
                yield page.path, page.line("sources:"), "a source needs its `resource` and a `title`"


def check_links(bundle):
    """Links that stay in docs/ name a page and a heading that are there, and the index has every page."""
    listed = set()
    for page in bundle.pages.values():
        for match in LINK.finditer(prose(page.text)):
            target, _, anchor = match[1].partition("#")
            if re.match(r"[a-z]+:", match[1]):
                continue
            line = page.text.count("\n", 0, match.start()) + 1
            file = (bundle.folder / page.name).parent / target if target else bundle.folder / page.name
            if not file.is_file():
                yield page.path, line, f"no file at {target}"
                continue
            if page.name == "index.md":
                listed.add(file.resolve())
            if anchor and file.suffix == ".md":
                headings = HEADING.finditer(prose(file.read_text(encoding="utf-8")))
                if anchor not in {slug(heading[2]) for heading in headings}:
                    yield page.path, line, f"{target or page.name} has no heading #{anchor}"
    for page in bundle.pages.values():
        if page.name != "index.md" and (bundle.folder / page.name).resolve() not in listed:
            yield f"{DIR}/index.md", 1, f"{page.name} is not listed"


def check_symbols(bundle):
    for page in bundle.pages.values():
        for path, names in page.header.get("symbols", {}).items():
            text = bundle.read(path)
            if text is None:
                yield page.path, page.line(path), f"{path} is gone"
                continue
            for name in names:
                if not re.search(rf"(?<!\w){re.escape(name)}(?!\w)", text):
                    yield page.path, page.line(name), f"`{name}` is no longer in {path}"


def check_tokens(bundle):
    """One value for a name, the one the source has, and no reference to a name nobody defines."""
    known, owner = bundle.tokens(), {}
    for page in bundle.pages.values():
        for group, names in page.header.get("tokens", {}).items():
            for name in names:
                token = f"{group}.{name}"
                if token in owner:
                    yield page.path, page.line(f"{name}:"), f"{token} is defined in {owner[token]} as well"
                owner.setdefault(token, page.name)
        for match in TOKEN.finditer(page.body):
            if match[1] not in known:
                yield page.path, page.line(match[0]), f"{match[0]} is no token"
        for path, names in page.header.get("code", {}).items():
            text = bundle.read(path)
            if text is None:
                yield page.path, page.line(path), f"{path} is gone"
                continue
            for token, name in names.items():
                value = source_value(text, name)
                if token not in known:
                    yield page.path, page.line(f"{token}:"), f"{token} is no token"
                elif not same_value(known[token], value):
                    yield (page.path, page.line(f"{token}:"),
                           f"{token} is {known[token]} here and {value or 'nothing'} in {path} ({name})")


class Example(HTMLParser):
    """What an example uses, and the tags it leaves open."""

    VOID = {"meta", "link", "br", "hr", "img", "input", "wbr"}

    def __init__(self, text):
        super().__init__()
        self.linked, self.classes, self.open, self.wrong = set(), {}, [], []
        self.lang = self.titled = False
        self.feed(text)
        self.close()
        self.wrong += [(line, f"<{tag}> is not closed") for tag, line in self.open]

    def handle_starttag(self, tag, attrs):
        line, attrs = self.getpos()[0], dict(attrs)
        if tag == "script" or any(name.startswith("on") for name in attrs):
            self.wrong.append((line, "an example has no script"))
        if tag == "html":
            self.lang = bool(attrs.get("lang"))
        for name in ("href", "src"):
            if re.match(r"[a-z]+:|//", attrs.get(name) or ""):
                self.wrong.append((line, f"loads {attrs[name]}; an example has all it needs beside it"))
        if tag == "link":
            self.linked.add(attrs.get("href"))
        for name in (attrs.get("class") or "").split():
            self.classes.setdefault(name, line)
        if tag not in self.VOID:
            self.open.append((tag, line))

    def handle_endtag(self, tag):
        if tag not in [name for name, _ in self.open]:
            self.wrong.append((self.getpos()[0], f"</{tag}> closes nothing that is open"))
            return
        while self.open[-1][0] != tag:
            self.wrong.append((self.open[-1][1], f"<{self.open.pop()[0]}> is not closed"))
        self.open.pop()

    def handle_data(self, data):
        self.titled |= bool(self.open) and self.open[-1][0] == "title" and bool(data.strip())


def check_examples(bundle):
    """Every example belongs to a page, stands alone in a browser and draws with the shared classes only."""
    css = bundle.read(f"{DIR}/{COMPONENTS_CSS}") or ""
    styled = set(re.findall(r"\.([a-z][\w-]*)", re.sub(r"/\*.*?\*/", "", css, flags=re.S)))
    owner, used = {name: page for page in bundle.pages.values() for name in page.examples()}, set()
    files = {p.relative_to(bundle.folder).as_posix() for p in bundle.folder.rglob("*.html")}
    for name, page in owner.items():
        if name not in files:
            yield page.path, page.line("examples:"), f"no file at {name}"
    for name in sorted(files):
        path, text = f"{DIR}/{name}", bundle.read(f"{DIR}/{name}")
        if name not in owner:
            yield path, 1, "no page has it in its `examples`"
        example, up = Example(text), "../" * name.count("/")
        if not text.lower().startswith("<!doctype html>") or not example.lang or not example.titled:
            yield path, 1, "an example is a whole page: a doctype, `lang` and a title"
        for sheet in (TOKENS_CSS, COMPONENTS_CSS):
            if up + sheet not in example.linked:
                yield path, 1, f"does not load {up}{sheet}"
        for line, what in example.wrong:
            yield path, line, what
        for word, line in example.classes.items():
            if word not in styled:
                yield path, line, f"{COMPONENTS_CSS} has no class {word}"
        used |= set(example.classes)
    known = set(re.findall(r"(--[\w-]+)\s*:", css)) | {css_name(token) for token in bundle.tokens()}
    for line, row in enumerate(css.split("\n"), 1):
        for name in re.findall(r"var\((--[\w-]+)", row):
            if name not in known:
                yield f"{DIR}/{COMPONENTS_CSS}", line, f"{name} is no token and has no value here"
    for name in sorted(styled - used):
        yield f"{DIR}/{COMPONENTS_CSS}", css[:css.find("." + name)].count("\n") + 1, f"no example uses .{name}"


def check_made(bundle):
    """The files that are made are up to date, and the game's own tables agree with each other and with the manual."""
    if SETTINGS_PAGE in bundle.pages:
        yield from design_settings.settings(bundle.root)[1]
    for path, text in made(bundle):
        old = bundle.read(path)
        if old != text:
            old, new = (old or "").split("\n"), text.split("\n")
            line = next((i for i, (a, b) in enumerate(zip(old, new), 1) if a != b), min(len(old), len(new)))
            yield path, line, "out of date; run `python3 tools/oww.py design --write`"


CHECKS = (check_headers, check_links, check_symbols, check_tokens, check_examples, check_made)


def problems(root=ROOT):
    """Every finding as `path:line: what`, in the order of the files. A header nobody can read comes first and alone:
    what the other checks would say follows from it."""
    bundle = Bundle(root)
    found = {(page.path, page.error.line, str(page.error)) for page in bundle.pages.values() if page.error}
    found = found or {finding for check in CHECKS for finding in check(bundle)}
    return [f"{path}:{line}: {what}" for path, line, what in sorted(found)]


def run(write=False, root=ROOT):
    """(ok, text) for `oww design`."""
    wrote = [f"wrote {path}" for path in update(root)] if write else []
    bundle, found = Bundle(root), problems(root)
    examples = sum(len(page.examples()) for page in bundle.pages.values())
    counts = f"{len(bundle.pages)} pages, {len(bundle.tokens())} tokens, {examples} examples"
    return not found, "\n".join([*wrote, f"{DIR}: {counts}: {f'{len(found)} finding(s)' if found else 'ok'}", *found])
