#!/usr/bin/env python3
"""tools/lint.py: agent-rules checks keep .claude/ rules and skills synced with .agents/ for Antigravity."""
import os
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
import lint  # noqa: E402


class AgentRulesLintTest(unittest.TestCase):
    def check(self, files):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            for rel, text in files.items():
                p = root / rel
                p.parent.mkdir(parents=True, exist_ok=True)
                p.write_text(text, encoding="utf-8", newline="\n")
            old_root = lint.ROOT
            lint.ROOT = root
            lint.read_text.cache_clear()
            try:
                return sorted(lint.check_agent_rules(sorted(files)))
            finally:
                lint.ROOT = old_root
                lint.read_text.cache_clear()

    def base_repo(self):
        return {
            "AGENTS.md": "# Guide\n- [foo](.claude/rules/foo.md)\n",
            "src/a.c": "int x;\n",
            ".claude/rules/foo.md": '---\npaths:\n  - "src/**"\n  - "**/*.c"\n---\n\n# Foo\n',
            ".agents/rules/foo.md": (
                '---\ntrigger: glob\nglobs: "**/src/**, **/*.c"\n---\n\n'
                "@[foo](../../.claude/rules/foo.md)\n"
            ),
            ".claude/skills/rel/SKILL.md": "---\nname: rel\ndescription: Cut a release.\n---\n\n# Rel\n",
            ".agents/skills.json": '{\n  "entries": [\n    { "path": ".claude/skills" }\n  ]\n}\n',
        }

    def test_valid_rules_and_skills_pass(self):
        self.assertEqual(self.check(self.base_repo()), [])

    def test_missing_wrapper_is_reported(self):
        repo = self.base_repo()
        del repo[".agents/rules/foo.md"]
        self.assertEqual(self.check(repo), [".agents/rules/foo.md: missing Antigravity wrapper for .claude/rules/foo.md"])

    def test_mismatched_globs_and_missing_include_are_reported(self):
        repo = self.base_repo()
        repo[".agents/rules/foo.md"] = '---\ntrigger: glob\nglobs: "src/**"\n---\n\nCopied text.\n'
        self.assertEqual(self.check(repo), [
            ".agents/rules/foo.md: `globs:` is 'src/**', expected '**/src/**, **/*.c'",
            ".agents/rules/foo.md: missing `@[label](../../.claude/rules/foo.md)` include",
        ])

    def test_orphan_antigravity_wrapper_is_reported(self):
        repo = self.base_repo()
        repo[".agents/rules/stale.md"] = '---\ntrigger: glob\nglobs: "**/src/**"\n---\n'
        self.assertEqual(self.check(repo), [".agents/rules/stale.md: no matching .claude/rules/stale.md"])

    def test_missing_or_broken_skills_json_is_reported(self):
        repo = self.base_repo()
        del repo[".agents/skills.json"]
        self.assertEqual(self.check(repo), [".agents/skills.json: missing Antigravity skills registry for .claude/skills/"])
        repo[".agents/skills.json"] = '{"entries": []}\n'
        self.assertEqual(self.check(repo), [".agents/skills.json: entries must include `.claude/skills`"])

    def test_skill_frontmatter_requires_matching_name_and_description(self):
        repo = self.base_repo()
        repo[".claude/skills/rel/SKILL.md"] = "---\nname: other\ndescription: >-\n---\n\n# Rel\n"
        self.assertEqual(self.check(repo), [
            ".claude/skills/rel/SKILL.md: frontmatter `description` must be non-empty",
            ".claude/skills/rel/SKILL.md: frontmatter `name` must match folder `rel`",
        ])

    def test_multiline_folded_skill_description_passes(self):
        repo = self.base_repo()
        repo[".claude/skills/rel/SKILL.md"] = "---\nname: rel\ndescription: >-\n  Cut a release.\n---\n\n# Rel\n"
        self.assertEqual(self.check(repo), [])

    def test_oversized_rule_is_reported(self):
        repo = self.base_repo()
        repo[".claude/rules/foo.md"] += "x" * lint.AGENTS_MAX_BYTES
        findings = self.check(repo)
        self.assertEqual(len(findings), 1)
        self.assertIn(".claude/rules/foo.md:", findings[0])
        self.assertIn(f"over {lint.AGENTS_MAX_BYTES}", findings[0])


class DocPathsVendoredSkillTest(unittest.TestCase):
    def test_vendored_skill_links_are_skipped_and_others_reported(self):
        vendored = lint.VENDORED_SKILLS[0] + "references/templates.md"
        files = {vendored: "[vision](vision.md)\n", "docs/page.md": "[gone](gone.md)\n"}
        with tempfile.TemporaryDirectory() as tmp:
            for rel, text in files.items():
                p = Path(tmp) / rel
                p.parent.mkdir(parents=True, exist_ok=True)
                p.write_text(text, encoding="utf-8", newline="\n")
            old_root, lint.ROOT = lint.ROOT, Path(tmp)
            lint.read_text.cache_clear()
            try:
                findings = list(lint.check_doc_paths(sorted(files)))
            finally:
                lint.ROOT = old_root
                lint.read_text.cache_clear()
        self.assertEqual(findings, ["docs/page.md: broken link gone.md"])


class GameLayoutTest(unittest.TestCase):
    MAP = ("| Folder | Owns | Sources |\n|---|---|---|\n"
           "| `ai/` | Computer players | `g_bot.c`, `g_bot_site.c` |\n"
           "| `core/` | The frame loop | `g_main.c` |\n")

    def findings(self, sources):
        with tempfile.TemporaryDirectory() as tmp:
            files = [lint.GAME_LAYOUT_DOC, *(lint.GAME_DIR + s for s in sources)]
            for rel in files:
                p = Path(tmp) / rel
                p.parent.mkdir(parents=True, exist_ok=True)
                p.write_text(self.MAP if rel == lint.GAME_LAYOUT_DOC else "", encoding="utf-8", newline="\n")
            old_root, lint.ROOT = lint.ROOT, Path(tmp)
            lint.read_text.cache_clear()
            try:
                return list(lint.check_game_layout(files))
            finally:
                lint.ROOT = old_root
                lint.read_text.cache_clear()

    def test_mapped_sources_pass_at_top_level_or_in_their_folder(self):
        self.assertEqual(self.findings(["g_main.c", "ai/g_bot.c", "g_bot_site.c", "ai/g_new_ai.c",
                                        "skills/s_move.c", "tests/t_x.c"]), [])

    def test_new_top_level_source_is_reported(self):
        self.assertEqual(self.findings(["g_new.c"]),
                         [f"{lint.GAME_DIR}g_new.c: new top-level source; put it in its domain folder"])

    def test_source_in_the_wrong_folder_is_reported(self):
        self.assertEqual(self.findings(["core/g_bot.c"]),
                         [f"{lint.GAME_DIR}core/g_bot.c: the domain map puts g_bot.c in ai/"])


class FunctionSizeTest(unittest.TestCase):
    LONG = lint.FUNCTION_LIMIT + 1

    def findings(self, text):
        with tempfile.TemporaryDirectory() as tmp:
            (Path(tmp) / "a.c").write_text(text, encoding="utf-8", newline="\n")
            old_root, lint.ROOT = lint.ROOT, Path(tmp)
            lint.read_text.cache_clear()
            try:
                return list(lint.check_function_size(["a.c"]))
            finally:
                lint.ROOT = old_root
                lint.read_text.cache_clear()

    def test_a_long_body_is_reported(self):
        body, finding = "    x++;\n" * self.LONG, f"a.c: f() over {lint.FUNCTION_LIMIT} lines"
        self.assertEqual(self.findings(f"void f(void) {{\n{body}}}\n"), [finding])
        self.assertEqual(self.findings(f"void f(int a,\n       int b) {{\n{body}}}\n"), [finding])

    def test_a_table_is_not_the_body_of_the_one_line_function_above_it(self):
        rows = '    { "f", f },\n' * self.LONG
        self.assertEqual(self.findings(f"void f(void) {{ x++; }}\n\ncommand_t table[] = {{\n{rows}}};\n"), [])
        self.assertEqual(self.findings(f"void f(int a,\n       int b) {{ x++; }}\n\ncommand_t table[] = {{\n{rows}}};\n"), [])


class ClientTablesTest(unittest.TestCase):
    def findings(self, path, line):
        with tempfile.TemporaryDirectory() as tmp:
            p = Path(tmp) / path
            p.parent.mkdir(parents=True)
            p.write_text(f"/* a line above */\n{line}\n", encoding="utf-8", newline="\n")
            old_root, lint.ROOT = lint.ROOT, Path(tmp)
            lint.read_text.cache_clear()
            try:
                return list(lint.check_client_tables([path]))
            finally:
                lint.ROOT = old_root
                lint.read_text.cache_clear()

    def test_a_number_that_is_not_written_there_is_reported(self):
        for read in ("cl.pics[frame->tex.index]", "cl.models[i]", "cl.portraits[model]", "cl.fonts[MAX_FONTSTYLES]"):
            self.assertEqual(self.findings("client/cl_new.c", f"    re.Draw({read});"),
                             ["client/cl_new.c:2: reads one of the client's tables without a check of the number"])

    def test_the_header_the_sources_that_fill_the_tables_and_tests_may_read_them(self):
        for path in (*lint.CLIENT_TABLE_OWNERS, "client/cl_new_test.inc", "server/sv_new.c"):
            self.assertEqual(self.findings(path, "cl.pics[i] = tex;"), [])
        for line in ("cl.pics[0]", "CL_Pic(i)", ".icons = cl.pics,", "cl.pics_loaded[i]"):
            self.assertEqual(self.findings("client/cl_new.c", line), [])


if __name__ == "__main__":
    unittest.main()
