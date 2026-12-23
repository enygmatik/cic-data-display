import os
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch
import zipfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / ".cic-dev"))
import live_build
from toolchain import sha


class UsbFolderTests(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(tempfile.TemporaryDirectory()))
        self.usb = self.root / "usb"
        self.upstream = self.root / "local/upstream"
        self.upstream.mkdir(parents=True)
        built = self.root / "built"
        built.mkdir()
        for name in (live_build.toolchain.LIB, live_build.toolchain.RENDERER, live_build.toolchain.COLLECTOR):
            (built / name).write_text("built")
        pinned = {name: ("https://example.invalid/" + name, "") for name in live_build.PINNED}
        self.enterContext(patch.object(live_build, "PINNED", pinned))
        self.enterContext(patch.object(live_build, "DEST", self.usb))
        self.enterContext(patch.object(live_build.toolchain, "LOCAL", self.root / "local"))
        self.build = self.enterContext(patch.object(live_build.toolchain, "build", return_value=built))
        self.download = self.enterContext(patch.object(live_build.urllib.request, "urlopen", side_effect=OSError("offline")))
        for name in pinned:
            self.pin(name, b"text")
        self.pin(live_build.CFW, self.archive({name: b"cfw" for name in live_build.CFW_FILES}))
        top = f"cic-live-monitor-{live_build.COMMIT}/"
        root = live_build.toolchain.ROOT
        self.source = {top + name: b"upstream" for name in (
            "src/collector.c", "include/n57/core.h", "profiles/ef.inc", "profiles/candidates/dde.profile", "tools/build.py")}
        self.source[top + "NOTICE.md"] = b"Required Notice: Copyright (c) 2026 josemalm32 (https://github.com/josemalm32)\n"
        self.source[top + "LICENSE.md"] = (root / "LICENSE.md").read_bytes().split(b"---\n\n", 1)[1]
        self.top = top
        self.pin(live_build.MONITOR, self.archive(self.source))

    def archive(self, files):
        path = self.root / "scratch.zip"
        with zipfile.ZipFile(path, "w") as z:
            for name, data in files.items():
                z.writestr(name, data)
        return path.read_bytes()

    def pin(self, name, data):
        (self.upstream / name).write_bytes(data)
        live_build.PINNED[name] = (live_build.PINNED[name][0], sha(data))

    def test_complete_folder(self):
        live_build.stage()
        app = self.usb / "plugins/cic-data-display"
        self.assertEqual({f.name for f in app.iterdir()}, {
            "plugin.ini", "cic_data_display.so", "renderer", "n57-collect", "PTSans-OFL.txt", "Arimo-OFL.txt",
            "NOTICE.md", "LICENSE.md"})
        self.assertTrue((self.usb / "NOTICE.md").is_file())
        manifest = (app / "plugin.ini").read_text().splitlines()
        self.assertIn("id=cic-data-display", manifest)
        self.assertIn("name=CIC Data Display", manifest)
        self.assertIn("min_framework=4", manifest)
        for name in ("n57-collect", "renderer"):
            self.assertTrue(os.access(app / name, os.X_OK))
        for name in live_build.CFW_FILES:
            self.assertTrue((self.usb / name).is_file())
        listed = dict(reversed(line.split("  ")) for line in (self.usb / "SHA256SUMS").read_text().splitlines())
        found = {p.relative_to(self.usb).as_posix() for p in self.usb.rglob("*") if p.is_file()}
        self.assertEqual(set(listed), found - {"SHA256SUMS"})
        live_build.stage()      # its own output may be replaced
        self.download.assert_not_called()

    def test_changed_download_stops_before_the_build(self):
        (self.upstream / live_build.CFW).write_bytes(b"changed")
        with self.assertRaisesRegex(ValueError, "SHA-256"):
            live_build.stage()
        self.build.assert_not_called()
        self.assertFalse(self.usb.exists())

    def test_unexpected_upstream_contents(self):
        self.pin(live_build.CFW, self.archive({"copie_scr.sh": b""}))
        with self.assertRaisesRegex(ValueError, "CFW installer"):
            live_build.stage()
        self.assertFalse(self.usb.exists())

    def test_changed_terms_stop_the_build(self):
        for name in ("NOTICE.md", "LICENSE.md"):
            with self.subTest(name):
                self.pin(live_build.MONITOR, self.archive({**self.source, self.top + name: b"Required Notice: other\n"}))
                with self.assertRaisesRegex(ValueError, "notice|license"):
                    live_build.stage()
        self.build.assert_not_called()

    def test_foreign_folder_is_kept(self):
        self.usb.mkdir()
        (self.usb / "mine.txt").write_text("keep")
        with self.assertRaisesRegex(ValueError, "not made by"):
            live_build.stage()
        self.assertEqual((self.usb / "mine.txt").read_text(), "keep")
