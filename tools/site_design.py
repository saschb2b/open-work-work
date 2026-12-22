"""site_design.py: the website's design pages (/design/), made from docs/design/.

build_site.py calls build() after it has copied web/. web/design/index.html is the frame. This fills its two marks: the
list of pages at the side, and one <article> for each page of the bundle, with the examples drawn beside the rules. The
bundle is published next to it, so every page has an address as Markdown as well: design/components/checkbox.md.

The writer below knows the Markdown the pages use and stops at anything else with its file and line. A rule that is
missing on the site without a word would be worse than a build that fails. Tests: tests/test_site_design.py.
"""
import posixpath
import re
import shutil
from html import escape

from design_system import COMMENT, DIR, LINK, TOKEN, Bundle, slug

REPO = "https://github.com/saschb2b/open-work-work"
TOPICS = "<!-- design:topics -->"
ARTICLES = "<!-- design:articles -->"
SURFACES = {"game": "Game", "menu": "Main menu", "launcher": "Launcher", "editor": "World Editor", "website": "Website"}
# Sections that stand side by side, each with its own example (`x.do.html`, `x.dont.html`) above the words.
PAIRS = {"Do": "Don't", "Say": "Don't say"}

ITEM = re.compile(r"(- |\d+\. )(.*)")
SPAN = re.compile(r"`([^`]+)`|(?<!!)\[([^\]]*)\]\(([^)\s]+)\)|\*\*(.+?)\*\*")
PICTURE = re.compile(r"!\[([^\]]+)\]\(([^)\s]+)\)")
ENTRY = re.compile(r"\[([^\]]+)\]\(([^)\s]+\.md)\): (.+)")
CELL = re.compile(r"(?<!\\)\|")
# What is left of Markdown the writer does not know, once code, links and bold type are taken out.
LEFT = re.compile(r"`|\*|\]\(|!\[|<[a-z/!]|(?<!\w)_[^\s_]")


class Guide:
    """The bundle as HTML. `images` is build_site.py's list of the pictures it publishes, `site` the website's address."""

    def __init__(self, bundle, images, site):
        self.bundle, self.tokens, self.site = bundle, bundle.tokens(), site
        self.images = {f"docs/images/{source}": name for name, source in images.items()}
        self.groups = self.contents()

    @staticmethod
    def fail(page, line, what):
        raise SystemExit(f"{page.path}:{line}: {what}")

    # ---- Addresses ----

    @staticmethod
    def key(name):
        """A page's id on the site: components/checkbox, and overview for the index."""
        return "overview" if name == "index.md" else name.removesuffix(".md")

    def address(self, page, target, line=1):
        """Where a link of `page` leads from /design/: to an article, to an example beside it, to a picture or the wiki."""
        if re.match(r"[a-z]+:", target):
            return target
        path, _, anchor = target.partition("#")
        path = posixpath.normpath(posixpath.join(DIR, posixpath.dirname(page.name), path)) if path else page.path
        name = path.removeprefix(DIR + "/")
        if name in self.bundle.pages:
            return "#" + self.key(name) + (f"/{anchor}" if anchor else "")
        if name != path:
            return name
        if path in self.images:
            return "../images/" + self.images[path]
        if not path.endswith(".md"):
            self.fail(page, line, f"{target} is not published; a picture needs its line in tools/build_site.py's IMAGES")
        wiki = re.sub(r"/index$", "", path.removesuffix(".md"))
        return f"../{wiki}/" + (f"#{anchor}" if anchor else "")

    # ---- Words ----

    @staticmethod
    def swatch(value):
        return f'<i style="background:{value}"></i>' if value.startswith(("#", "rgb(")) else ""

    def span(self, page, line, text):
        """Words with their code, links and bold type. A `{token}` stands there with its value."""
        out, plain, at = [], [], 0
        for match in SPAN.finditer(text):
            code, words, target, bold = match.groups()
            plain.append(text[at:match.start()])
            out.append(escape(plain[-1], quote=False))
            at = match.end()
            if token := TOKEN.fullmatch(code or ""):
                value = self.tokens[token[1]]
                out.append(f'<span class="token">{self.swatch(value)}<code>{token[1]}</code> {value}</span>')
            elif code is not None:
                out.append(f"<code>{escape(code, quote=False)}</code>")
            elif target is not None:
                out.append(f'<a href="{escape(self.address(page, target, line))}">{self.span(page, line, words)}</a>')
            else:
                out.append(f"<strong>{self.span(page, line, bold)}</strong>")
        plain.append(text[at:])
        out.append(escape(plain[-1], quote=False))
        if left := LEFT.search("\n".join(plain)):
            self.fail(page, line, f"the site does not know the `{left[0]}` in: {text}")
        return "".join(out)

    def table(self, page, rows):
        cells = [[cell.strip().replace("\\|", "|") for cell in CELL.split(text.strip().strip("|"))] for _, text in rows]
        if len(rows) < 3 or not all(re.fullmatch(r":?-+:?", cell) for cell in cells[1]):
            self.fail(page, rows[0][0], "a table is a head, a line of dashes and rows")
        lines = []
        for (line, _), row in zip(rows, cells):
            if len(row) != len(cells[0]):
                self.fail(page, line, f"this row has {len(row)} cells and the head {len(cells[0])}")
            tag = "td" if lines else "th"
            lines.append("<tr>" + "".join(f"<{tag}>{self.span(page, line, cell)}</{tag}>" for cell in row) + "</tr>")
        return f'<div class="table"><table><thead>{lines[0]}</thead><tbody>{"".join(lines[2:])}</tbody></table></div>'

    def items(self, page, rows):
        """[(line, text)] of a list, a point's further lines joined to it."""
        found = []
        for line, text in rows:
            if match := ITEM.match(text):
                found.append((line, match[2]))
            elif ITEM.match(text.strip()):
                self.fail(page, line, "the site does not know a list in a list")
            else:
                found[-1] = (found[-1][0], f"{found[-1][1]} {text.strip()}")
        return found

    def pictures(self, page, line, text):
        if PICTURE.sub("", text).strip():
            self.fail(page, line, "a picture stands on a line of its own")
        shots = [(self.span(page, line, words), self.address(page, target, line)) for words, target in PICTURE.findall(text)]
        return '<div class="shots">' + "".join(
            f'<figure><a href="{file}" aria-label="Open the picture"><img src="{file}" alt="" loading="lazy"></a>'
            f"<figcaption>{words}</figcaption></figure>" for words, file in shots) + "</div>"

    @staticmethod
    def kind(text):
        """What a line belongs to."""
        starts = {"```": "code", "|": "table", "![": "pictures"}
        return ("empty" if not text.strip() else "list" if ITEM.match(text) else
                next((kind for start, kind in starts.items() if text.startswith(start)), None) or
                ("unknown" if text[0] in " <>#" or re.fullmatch(r"[-*_]{3,}", text) else "words"))

    def blocks(self, page, rows):
        """The HTML of some lines: code, tables, lists, pictures and paragraphs."""
        out, at = [], 0
        while at < len(rows):
            (line, text), end = rows[at], at + 1
            kind = self.kind(text)
            while end < len(rows) and (not rows[end][1].startswith("```") if kind == "code" else
                                       self.kind(rows[end][1]) == kind or kind == "list" and rows[end][1].startswith("  ")):
                end += 1
            part, at = rows[at:end], end
            words = " ".join(t.strip() for _, t in part)
            if kind == "code":
                code, at = "\n".join(t for _, t in part[1:]), end + 1
                out.append(f"<pre><code>{escape(code, quote=False)}</code></pre>")
            elif kind == "table":
                out.append(self.table(page, part))
            elif kind == "list":
                tag = "ul" if text.startswith("- ") else "ol"
                points = "".join(f"<li>{self.span(page, start, item)}</li>" for start, item in self.items(page, part))
                out.append(f"<{tag}>{points}</{tag}>")
            elif kind == "pictures":
                out.append(self.pictures(page, line, words))
            elif kind == "words":
                out.append(f"<p>{self.span(page, line, words)}</p>")
            elif kind == "unknown":
                self.fail(page, line, f"the site does not know: {text}")
        return out

    # ---- Pages ----

    @staticmethod
    def sections(page):
        """[(heading, its line, [(line, text)])] of a page. What stands before the first `##` is under None."""
        first = page.text.count("\n", 0, len(page.text) - len(page.body)) + 1
        body = COMMENT.sub(lambda m: re.sub(r"[^\n]", "", m[0]), page.body)
        found, fence = [(None, first, [])], False
        for line, text in enumerate(body.rstrip("\n").split("\n"), first):
            fence ^= text.startswith("```")
            if not fence and text.startswith("## "):
                found.append((text[3:].strip(), line, []))
            elif fence or not text.startswith("# "):  # that one is the title, which the article has already
                found[-1][2].append((line, text))
        return found

    def example(self, name):
        html = self.bundle.read(f"{DIR}/{name}")
        body = re.search(r"<body[^>]*>(.*)</body>", html, re.S)[1].strip()
        title = re.search(r"<title>(.*?)</title>", html, re.S)[1]
        return (f'<figure class="example"><div class="specimen">\n{body}\n</div>'
                f'<figcaption>{title} <a href="{name}">Open it alone</a></figcaption></figure>')

    def heading(self, page, title):
        return f'<h3 id="{self.key(page.name)}/{slug(title)}">{self.span(page, 1, title)}</h3>'

    def values(self, page):
        """Every named value of a page, a color with its own look."""
        groups = page.header.get("tokens", {})
        lists = ["".join(f"<li>{self.swatch(value)}<code>{group}.{name}</code> <b>{value}</b></li>"
                         for name, value in names.items()) for group, names in groups.items()]
        return [self.heading(page, "Every value"), *(f'<ul class="values">{items}</ul>' for items in lists)] if groups else []

    def facts(self, page):
        """What the page's header says, for whoever looks for the code or wants to change the page."""
        head = page.header
        rows = [("Used in", ", ".join(SURFACES[name] for name in head["applies_to"]))]
        if head.get("symbols"):
            rows.append(("Code", "<br>".join(
                f'<a href="{REPO}/blob/dev/{path}">{posixpath.basename(path)}</a> '
                + " ".join(f"<code>{escape(name)}</code>" for name in names) for path, names in head["symbols"].items())))
        if head.get("sources"):
            rows.append(("Source", "<br>".join(
                f'<a href="{escape(s["resource"])}">{escape(s["title"])}</a>' if "://" in s["resource"] else
                f'{escape(s["title"])} <code>{escape(s["resource"])}</code>' for s in head["sources"])))
        rows.append(("This page", f'<a href="{page.name}">Markdown</a> · <a href="{REPO}/edit/dev/{page.path}">Change it on '
                                  f'GitHub</a> · {head["generated"]["at"]}'))
        return '<dl class="facts">' + "".join(f"<dt>{name}</dt><dd>{words}</dd>" for name, words in rows) + "</dl>"

    def article(self, group, page):
        examples = page.examples()
        owed, partner = {name for name in examples if name.endswith((".do.html", ".dont.html"))}, None
        parts = [self.example(name) for name in examples if name not in owed]
        for title, line, rows in self.sections(page):
            blocks = self.blocks(page, rows)
            if partner and title != partner:
                self.fail(page, line, f"`## {partner}` has to follow the section before this one")
            if title in PAIRS or partner:
                kind = "dont" if partner else "do"
                beside = [name for name in examples if name.endswith(f".{kind}.html")]
                owed -= set(beside)
                parts.append(f'<div class="{kind}">{self.heading(page, title)}'
                             f'{"".join(map(self.example, beside))}{"".join(blocks)}</div>')
                if partner:
                    parts[-2:] = [f'<div class="rules">{parts[-2]}{parts[-1]}</div>']
                partner = PAIRS.get(title)
                continue
            if title == "Related":
                parts += self.values(page)
            parts += [*([self.heading(page, title)] if title else []), *blocks]
        if owed or partner:
            self.fail(page, 1, f"no section for {min(owed)}" if owed else f"no `## {partner}`")
        badges = "".join(f"<li>{SURFACES[name]}</li>" for name in page.header["applies_to"])
        head = (f'<p class="group">{group}</p><h2 tabindex="-1">{escape(page.title)}</h2>'
                f'<p class="lead">{self.span(page, 1, page.header["description"])}</p><ul class="surfaces">{badges}</ul>')
        # The search finds a page by its tags too: whoever looks for a dropdown gets the pop-up.
        tags = escape(" ".join(page.header.get("tags", [])))
        return (f'<article id="{self.key(page.name)}" data-tags="{tags}">{head}\n' + "\n".join(parts)
                + f"\n{self.facts(page)}\n</article>")

    # ---- The index ----

    def contents(self):
        """[(group, [(page, words)])] in the order of the index: its sections that are lists of pages and nothing else."""
        index, found = self.bundle.pages["index.md"], []
        for title, _, rows in self.sections(index):
            rows = [row for row in rows if row[1].strip()]
            if title and all(ITEM.match(text) or text.startswith("  ") for _, text in rows):
                entries = [ENTRY.fullmatch(text) for _, text in self.items(index, rows)]
                if all(entries):
                    found.append((title, [(self.bundle.pages[entry[2]], entry[3]) for entry in entries]))
        listed = {"index.md", *(page.name for _, pages in found for page, _ in pages)}
        if missing := sorted(self.bundle.pages.keys() - listed):
            self.fail(index, 1, f"no group has {missing[0]}")
        return found

    def tiles(self, index, pages):
        """A group on the overview: a card for each page, with its example in small if all of them have one."""
        shown, cards = all(page.examples() for page, _ in pages), []
        for page, words in pages:
            small = re.search(r'<div class="specimen">.*</div>', self.example(page.examples()[0]), re.S)[0] if shown else ""
            cards.append((f'<li><div class="small" aria-hidden="true" inert>{small}</div>' if small else "<li>") +
                         f'<a href="#{self.key(page.name)}">{escape(page.title)}</a>'
                         f"<span>{self.span(index, 1, words[0].upper() + words[1:])}</span></li>")
        return f'<ul class="tiles{" tiles--shown" if shown else ""}">{"".join(cards)}</ul>'

    def overview(self):
        page, groups = self.bundle.pages["index.md"], dict(self.groups)
        parts = []
        for title, _, rows in self.sections(page):
            blocks = [self.tiles(page, groups[title])] if title in groups else self.blocks(page, rows)
            # The index tells its readers in the repository where this site is. Here they have found it.
            blocks = [block for block in blocks if f'href="{self.site}design/"' not in block]
            parts += [*([self.heading(page, title)] if title else []), *blocks]
        return '<article id="overview"><h2 tabindex="-1">Overview</h2>\n' + "\n".join(parts) + "\n</article>"

    def topics(self):
        return "\n".join(['<a href="#overview">Overview</a>', *(
            f"<div><h2>{title}</h2>" + "".join(f'<a href="#{self.key(page.name)}">{escape(page.title)}</a>' for page, _ in pages)
            + "</div>" for title, pages in self.groups)])

    def articles(self):
        return "\n".join([self.overview(), *(self.article(group, page) for group, pages in self.groups for page, _ in pages)])

    def export(self, folder):
        """The bundle itself. Its links to the wiki and to pictures get a whole address: those are not beside it here."""
        for file in sorted(p for p in self.bundle.folder.rglob("*") if p.is_file()):
            name = file.relative_to(self.bundle.folder).as_posix()
            page, target = self.bundle.pages.get(name), folder / name
            target.parent.mkdir(parents=True, exist_ok=True)
            if not page:
                shutil.copyfile(file, target)
                continue

            def whole(match):
                address = self.address(page, match[1])
                return match[0].replace(f"({match[1]})", f"({self.site}{address[3:]})") if address.startswith("../") else match[0]
            target.write_text(LINK.sub(whole, page.text), encoding="utf-8", newline="\n")


def build(folder, site, images, bundle=None):
    """Fills folder/design/index.html and puts the bundle beside it. `site` is the address the website has."""
    guide = Guide(bundle or Bundle(), images, site)
    page = folder / "design/index.html"
    text = page.read_text(encoding="utf-8")
    for mark, html in ((TOPICS, guide.topics()), (ARTICLES, guide.articles())):
        if text.count(mark) != 1:
            raise SystemExit(f"web/design/index.html: needs {mark} once")
        text = text.replace(mark, html)
    page.write_text(text, encoding="utf-8", newline="\n")
    guide.export(folder / "design")
