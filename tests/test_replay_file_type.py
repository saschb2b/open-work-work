#!/usr/bin/env python3
"""The replay's file type in the packages of the three systems (docs/architecture/replays.md#opening-a-file).

A double click on a .owr file starts the game with its path, or on macOS hands it to the game that runs. No package can
be installed here, so the tests read what each one tells its system: the extension and the first bytes of common/replay.h,
the program that opens the file, and that the file's path is handed over.
"""

import plistlib
import re
import shutil
import subprocess
import tempfile
import unittest
import xml.etree.ElementTree as ET
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DIST = ROOT / "dist-scripts"
APP = "io.github.saschb2b.OpenWorkWork"
MIME = "application/x-open-work-work-replay"
NS = "{http://www.freedesktop.org/standards/shared-mime-info}"


def replay_header():
    """(extension without its dot, magic) as the game writes them."""
    text = (ROOT / "common/replay.h").read_text(encoding="utf-8")
    extension = re.search(r'#define BZ_REPLAY_EXTENSION "\.(\w+)"', text).group(1)
    magic = "".join(re.search(r"#define BZ_REPLAY_MAGIC MAKEFOURCC\((.*?)\)", text).group(1).split("'")[1::2])
    return extension, magic


def desktop_entry(path):
    """The keys of a .desktop file's first group."""
    group = path.read_text(encoding="utf-8").split("\n[", 1)[0]
    return dict(line.split("=", 1) for line in group.splitlines() if "=" in line)


class ReplayFileTypeTests(unittest.TestCase):
    def setUp(self):
        self.extension, self.magic = replay_header()
        self.assertEqual((self.extension, self.magic), ("owr", "OWRP"))

    def test_the_linux_desktop_knows_a_replay_by_its_name_and_its_first_bytes(self):
        kinds = {icon: ET.parse(path).getroot().find(f"{NS}mime-type")
                 for icon, path in (("open-work-work", DIST / "linux/open-work-work-replay.xml"),
                                    (APP, DIST / f"flathub/{APP}.xml"))}
        for icon, kind in kinds.items():
            with self.subTest(icon=icon):
                self.assertEqual(kind.get("type"), MIME)
                self.assertEqual(kind.find(f"{NS}glob").get("pattern"), f"*.{self.extension}")
                self.assertEqual(kind.find(f"{NS}icon").get("name"), icon)
        match = kinds["open-work-work"].find(f"{NS}magic/{NS}match")
        self.assertEqual((match.get("type"), match.get("offset"), match.get("value")), ("string", "0", self.magic))
        # Flatpak takes this rule out of what it exports, with a warning (flatpak-dir.c, rewrite_mime_xml).
        self.assertIsNone(kinds[APP].find(f"{NS}magic"))

    def test_the_linux_menu_entries_take_the_files_path(self):
        for path, program in ((DIST / "linux/open-work-work.desktop", "openwarcraft3"),
                              (DIST / f"flathub/{APP}.desktop", "open-work-work-start")):
            with self.subTest(path=path.name):
                entry = desktop_entry(path)
                self.assertEqual(entry["Exec"], f"{program} %f")
                self.assertEqual(entry["MimeType"], f"{MIME};")

    def test_the_linux_packages_install_the_type(self):
        package = (DIST / "linux/package.sh").read_text(encoding="utf-8")
        self.assertIn('"$here/open-work-work-replay.xml" "$appdir/usr/share/mime/packages/', package)
        manifest = (DIST / f"flathub/{APP}.yml").read_text(encoding="utf-8")
        self.assertIn(f"dist-scripts/flathub/{APP}.xml /app/share/mime/packages/{APP}.xml", manifest)
        metainfo = ET.parse(DIST / f"flathub/{APP}.metainfo.xml").getroot()
        self.assertEqual(metainfo.findtext("provides/mediatype"), MIME)

    @unittest.skipUnless(shutil.which("update-mime-database"), "update-mime-database is not installed")
    def test_the_desktops_own_tool_accepts_the_type(self):
        with tempfile.TemporaryDirectory() as folder:
            packages = Path(folder) / "packages"
            packages.mkdir()
            shutil.copy(DIST / "linux/open-work-work-replay.xml", packages)
            done = subprocess.run(["update-mime-database", folder], capture_output=True, text=True)
            self.assertEqual(done.returncode, 0, done.stderr)
            globs = (Path(folder) / "globs").read_text(encoding="utf-8").splitlines()
            self.assertIn(f"{MIME}:*.{self.extension}", globs)

    def test_the_macos_bundle_owns_the_extension(self):
        plist = (DIST / "macos/Info.plist").read_text(encoding="utf-8")
        for name in ("VERSION", "SHORT_VERSION", "MACOS_MIN"):
            plist = plist.replace(f"@{name}@", "13.0")
        data = plistlib.loads(plist.encode("utf-8"))
        exported, = data["UTExportedTypeDeclarations"]
        self.assertEqual(exported["UTTypeTagSpecification"]["public.filename-extension"], [self.extension])
        opened, = data["CFBundleDocumentTypes"]
        self.assertEqual(opened["LSItemContentTypes"], [exported["UTTypeIdentifier"]])
        self.assertEqual((opened["CFBundleTypeRole"], opened["LSHandlerRank"]), ("Viewer", "Owner"))
        self.assertEqual(opened["CFBundleTypeIconFile"], data["CFBundleIconFile"])

    def test_the_windows_installer_writes_the_type_and_takes_back_its_own(self):
        script = (DIST / "windows/installer.nsi").read_text(encoding="utf-8")
        defines = re.findall(r'^!define (\w+) "(.*)"$', script, re.MULTILINE)
        for name, value in defines + defines:  # twice: one holds another
            script = script.replace("${" + name + "}", value)
        install, uninstall = script.split('Section "Uninstall"')
        kind = r"Software\Classes\OpenWorkWork.Replay"
        self.assertIn(rf'WriteRegStr HKCU "Software\Classes\.{self.extension}" "" "OpenWorkWork.Replay"', install)
        self.assertIn(rf'''WriteRegStr HKCU "{kind}\shell\open\command" "" '"$INSTDIR\openwarcraft3.exe" "%1"' ''' .strip(),
                      install)
        self.assertIn(rf'''WriteRegStr HKCU "{kind}\DefaultIcon" "" '"$INSTDIR\openwarcraft3.exe",0' '''.strip(), install)
        self.assertIn(f'DeleteRegKey HKCU "{kind}"', uninstall)
        # The extension is taken back only while it is still the game's.
        guarded = uninstall.split('${If} $0 == "OpenWorkWork.Replay"', 1)[1].split("${EndIf}", 1)[0]
        self.assertIn(rf'DeleteRegValue HKCU "Software\Classes\.{self.extension}" ""', guarded)
        self.assertEqual(uninstall.count(rf'HKCU "Software\Classes\.{self.extension}" ""'), 2)  # the read and that one
        self.assertIn(rf'DeleteRegKey /ifempty HKCU "Software\Classes\.{self.extension}"', uninstall)


if __name__ == "__main__":
    unittest.main()
