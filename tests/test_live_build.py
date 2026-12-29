import os
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch
import zipfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / ".cic-dev"))
import deps
import live_build

FILES = ["CFW/CFW.so", "CFW/runtime.so", "CFW/slot.xml", "copie_scr.sh"]


class UsbFolderTests(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(tempfile.TemporaryDirectory()))
        self.usb = self.root / "usb"
        built = self.root / "built"
        built.mkdir()
        for name in (live_build.toolchain.LIB, live_build.toolchain.COLLECTOR):
            (built / name).write_text("built")
        self.installer = self.root / "local/upstream/1.0/installer.zip"
        self.installer.parent.mkdir(parents=True)
        cfw = self.cfw = {"version": "1.0", "installer": {"file": "installer.zip", "url": "https://example.invalid/", "files": FILES}}
        self.pin({name: b"cfw" for name in FILES})
        self.enterContext(patch.object(deps, "lock", return_value={"cfw": cfw, "reader": {"sources": ["src/a.c"]}}))
        self.enterContext(patch.object(deps, "LOCAL", self.root / "local"))
        self.enterContext(patch.object(deps, "sdk_headers", return_value={"cicfw/module.h": b""}))
        self.enterContext(patch.object(deps, "unpack"))
        self.enterContext(patch.object(deps, "reader_files", return_value={"src/a.c": b""}))
        self.enterContext(patch.object(live_build, "DEST", self.usb))
        self.build = self.enterContext(patch.object(live_build.toolchain, "build", return_value=built))
        self.download = self.enterContext(patch.object(deps, "download", side_effect=OSError("offline")))

    def pin(self, files):
        with zipfile.ZipFile(self.installer, "w") as z:
            for name, data in files.items():
                z.writestr(name, data)
        self.cfw["installer"]["sha256"] = deps.sha(self.installer.read_bytes())

    def test_complete_folder(self):
        live_build.stage()
        app = self.usb / "plugins/cic-data-display"
        self.assertEqual({f.name for f in app.iterdir()}, {
            "plugin.ini", "cic_data_display.so", "n57-collect", "NOTICE.md", "LICENSE.md", *live_build.PICTURES})
        self.assertTrue((self.usb / "NOTICE.md").is_file())
        manifest = (app / "plugin.ini").read_text().splitlines()
        self.assertIn("id=cic-data-display", manifest)
        self.assertIn("name=Engine Data", manifest)
        self.assertIn("autostart=1", manifest)
        self.assertIn("min_framework=7", manifest)
        self.assertTrue(os.access(app / "n57-collect", os.X_OK))
        for name in FILES:
            self.assertTrue((self.usb / name).is_file())
        listed = dict(reversed(line.split("  ")) for line in (self.usb / "SHA256SUMS").read_text().splitlines())
        found = {p.relative_to(self.usb).as_posix() for p in self.usb.rglob("*") if p.is_file()}
        self.assertEqual(set(listed), found - {"SHA256SUMS"})
        live_build.stage()
        self.download.assert_not_called()
        self.build.assert_called_with({"cicfw/module.h": b""}, {"src/a.c": b""}, ["src/a.c"])

    def test_the_dashboard_stick_differs_in_two_files_of_cfw(self):
        dest, changed = self.root / "usb-dashboard", self.root / "changed"
        changed.mkdir()
        for name in live_build.CHANGED:
            (changed / name).write_text("ours")
        self.enterContext(patch.object(live_build, "DASHBOARD_DEST", dest))
        self.enterContext(patch.object(live_build.toolchain, "build_cfw", return_value=changed))
        live_build.stage()
        live_build.stage(dashboard=True)
        found = [{p.relative_to(root).as_posix(): p.read_bytes() for p in root.rglob("*") if p.is_file()} for root in (self.usb, dest)]
        self.assertEqual(set(found[0]), set(found[1]))
        self.assertEqual({n for n in found[0] if found[0][n] != found[1][n]}, {"CFW/runtime.so", "CFW/slot.xml", "SHA256SUMS"})

    def test_the_version_is_three_plain_numbers(self):
        """CFW updates an app by itself only from one plain number to a higher one."""
        self.assertRegex((live_build.deps.ROOT / "plugin.ini").read_text(), r"(?m)^version=\d+\.\d+\.\d+$")

    def test_changed_download_stops_before_the_build(self):
        self.installer.write_bytes(b"changed")
        with self.assertRaisesRegex(ValueError, "SHA-256"):
            live_build.stage()
        self.build.assert_not_called()
        self.assertFalse(self.usb.exists())

    def test_unexpected_upstream_contents(self):
        self.pin({"copie_scr.sh": b""})
        with self.assertRaisesRegex(ValueError, "CFW installer"):
            live_build.stage()
        self.assertFalse(self.usb.exists())

    def test_foreign_folder_is_kept(self):
        self.usb.mkdir()
        (self.usb / "mine.txt").write_text("keep")
        with self.assertRaisesRegex(ValueError, "not made by"):
            live_build.stage()
        self.assertEqual((self.usb / "mine.txt").read_text(), "keep")
