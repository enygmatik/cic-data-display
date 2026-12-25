import copy
import json
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch
import zipfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / ".cic-dev"))
import deps

MODULE = b"#define CICFW_MODULE_ABI_MAJOR    1u\n"
GFX = b"#define CICFW_GFX_ABI_MAJOR 1u\n"


class SdkTests(unittest.TestCase):
    def setUp(self):
        self.enterContext(patch.object(deps, "LOCAL", Path(self.enterContext(TemporaryDirectory()))))
        self.enterContext(patch.object(deps, "download", side_effect=OSError("offline")))
        self.path = deps.LOCAL / "upstream/1.0/sdk.zip"
        self.path.parent.mkdir(parents=True)
        self.cfw = {"version": "1.0", "revision": "abc", "module_abi": 1, "gfx_abi": 1, "sdk": {
            "file": "sdk.zip", "url": "https://example.invalid/",
            "headers": {"cicfw/module.h": deps.sha(MODULE), "cicfw/gfx.h": deps.sha(GFX)}}}
        self.pack({})

    def pack(self, extra, about='{"framework_version":"1.0","revision":"abc"}'):
        with zipfile.ZipFile(self.path, "w") as kit:
            for name, data in {"sdk.json": about, "include/cicfw/module.h": MODULE, "include/cicfw/gfx.h": GFX,
                               "include/cicfw/ui.h": b"unused", **extra}.items():
                kit.writestr(name, data)
        self.cfw["sdk"]["sha256"] = deps.sha(self.path.read_bytes())

    def blocked(self, message):
        with self.assertRaisesRegex(ValueError, message):
            deps.sdk_headers(self.cfw)

    def test_only_the_pinned_headers(self):
        self.assertEqual(deps.sdk_headers(self.cfw), {"cicfw/module.h": MODULE, "cicfw/gfx.h": GFX})

    def test_changed_archive(self):
        self.path.write_bytes(b"changed")
        self.blocked("SHA-256")

    def test_changed_download_is_not_kept(self):
        self.path.unlink()
        with patch.object(deps, "download", return_value=b"changed"):
            self.blocked("SHA-256")
        self.assertFalse(self.path.exists())

    def test_another_revision(self):
        self.pack({}, '{"framework_version":"1.0","revision":"other"}')
        self.blocked("version and revision")

    def test_changed_header(self):
        self.pack({"include/cicfw/gfx.h": GFX + b"int more;\n"})
        self.blocked("gfx.h does not match")

    def test_changed_abi(self):
        changed = MODULE.replace(b"1u", b"2u")
        self.pack({"include/cicfw/module.h": changed})
        self.cfw["sdk"]["headers"]["cicfw/module.h"] = deps.sha(changed)
        self.blocked("CICFW_MODULE_ABI_MAJOR")

    def test_unsafe_header_path(self):
        self.pack({"include/../escaped.h": b""})
        self.blocked("Unsafe")

    def test_bump_rewrites_the_lock(self):
        old = copy.deepcopy(self.cfw)
        old.update(project="someone/framework", installer={"file": "CFW-1.0-usb.zip", "files": ["a", "b"]})
        lock_file = deps.LOCAL / "lock.json"
        lock_file.write_text(json.dumps({"cfw": old, "toolchain": {"image": "kept"}}))
        newer = MODULE + b"/* added */\n"
        self.pack({"include/cicfw/module.h": newer}, '{"framework_version":"1.1","revision":"def"}')
        sdk = self.path.read_bytes()
        self.pack({})
        installer = deps.LOCAL / "installer.zip"
        with zipfile.ZipFile(installer, "w") as z:
            z.writestr("a", "")
            z.writestr("c", "")
        served = {"https://github.com/someone/framework/releases/download/v1.1/CFW-1.1-usb.zip": installer.read_bytes(),
                  "https://github.com/someone/framework/releases/download/v1.1/sdk.zip": sdk}
        with patch.object(deps, "LOCK_FILE", lock_file), patch.object(deps, "download", side_effect=lambda url, accept="": served[url]), \
                patch("builtins.print") as shown:
            deps.bump("1.1")
            new = deps.lock()
            self.assertEqual(deps.sdk_headers(new["cfw"])["cicfw/module.h"], newer)
        self.assertEqual((new["cfw"]["version"], new["cfw"]["revision"]), ("1.1", "def"))
        self.assertEqual(new["cfw"]["installer"]["files"], ["a", "c"])
        self.assertEqual(new["cfw"]["installer"]["sha256"], deps.sha(served[new["cfw"]["installer"]["url"]]))
        self.assertEqual(new["toolchain"], {"image": "kept"})
        text = "".join(str(call.args[0]) for call in shown.call_args_list)
        for expected in ("changed: cicfw/module.h (+1 -0)", "+/* added */", "installer adds c", "installer drops b"):
            self.assertIn(expected, text)


COMMIT = "c" * 40
CORE = b'#define N57_VERSION "2.0"\n'
NOTICE = b"Required Notice: Copyright (c) someone\n"


class ReaderTests(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(TemporaryDirectory()))
        self.enterContext(patch.object(deps, "LOCAL", self.root / "local"))
        self.enterContext(patch.object(deps, "ROOT", self.root))
        self.download = self.enterContext(patch.object(deps, "download", side_effect=OSError("offline")))
        (self.root / "NOTICE.md").write_text(NOTICE.decode() + COMMIT)
        (self.root / "LICENSE.md").write_text("ours\n---\n\nterms\n")
        self.files = {"include/n57/core.h": CORE, "src/a.c": b"int a;\n", "NOTICE.md": NOTICE, "LICENSE.md": b"terms\n"}
        self.reader = {"project": "someone/reader", "version": "2.0", "commit": COMMIT, "sources": ["src/a.c"],
                       "files": {name: deps.sha(data) for name, data in self.files.items()}}
        self.pack(COMMIT, self.files)

    def pack(self, commit, files):
        path = deps.LOCAL / f"upstream/reader-{commit}.zip"
        path.parent.mkdir(parents=True, exist_ok=True)
        with zipfile.ZipFile(path, "w") as z:
            for name, data in {**files, "tools/unused.py": b""}.items():
                z.writestr(f"reader-{commit}/{name}", data)
        return path

    def blocked(self, message):
        with self.assertRaisesRegex(ValueError, message):
            deps.reader_files(self.reader)

    def test_only_the_pinned_files(self):
        self.assertEqual(deps.reader_files(self.reader), self.files)
        self.download.assert_not_called()

    def test_changed_file(self):
        self.pack(COMMIT, {**self.files, "src/a.c": b"int b;\n"})
        self.blocked("src/a.c of the reader does not match")

    def test_missing_file(self):
        self.reader["files"]["src/gone.c"] = ""
        self.blocked("has no src/gone.c")

    def test_another_version(self):
        self.reader["version"] = "1.0"
        self.blocked("not the version")

    def test_notice_and_license_must_be_ours_too(self):
        for incomplete in (NOTICE.decode(), COMMIT):
            (self.root / "NOTICE.md").write_text(incomplete)
            self.blocked("notice and the commit")
        (self.root / "NOTICE.md").write_text(NOTICE.decode() + COMMIT)
        (self.root / "LICENSE.md").write_text("ours\n---\n\ndifferent\n")
        self.blocked("license")

    def test_bump_rewrites_the_lock(self):
        newer = "d" * 40
        archive = self.pack(newer, {**self.files, "include/n57/core.h": b'#define N57_VERSION "2.1"\n', "src/a.c": b"int a2;\n"})
        data = archive.read_bytes()
        archive.unlink()
        lock_file = self.root / "lock.json"
        lock_file.write_text(json.dumps({"cfw": {"kept": 1}, "reader": self.reader}))
        served = {"https://api.github.com/repos/someone/reader/commits/v2.1": newer.encode() + b"\n",
                  "https://codeload.github.com/someone/reader/zip/" + newer: data}
        with patch.object(deps, "LOCK_FILE", lock_file), patch("builtins.print") as shown, \
                patch.object(deps, "download", side_effect=lambda url, accept="": served[url]):
            deps.bump_reader("2.1")
            new = deps.lock()
        self.assertEqual((new["reader"]["version"], new["reader"]["commit"]), ("2.1", newer))
        self.assertEqual(new["reader"]["files"]["src/a.c"], deps.sha(b"int a2;\n"))
        self.assertEqual(new["reader"]["sources"], ["src/a.c"])
        self.assertEqual(new["cfw"], {"kept": 1})
        text = "".join(str(call.args[0]) for call in shown.call_args_list)
        for expected in ("changed: src/a.c (+1 -1)", "+int a2;", '+#define N57_VERSION "2.1"'):
            self.assertIn(expected, text)

    def bumped(self, ref, files, served_ref=None):
        newer = "d" * 40
        archive = self.pack(newer, files)
        data = archive.read_bytes()
        archive.unlink()
        lock_file = self.root / "lock.json"
        lock_file.write_text(json.dumps({"reader": self.reader}))
        served = {"https://api.github.com/repos/someone/reader/commits/" + (served_ref or ref): newer.encode(),
                  "https://codeload.github.com/someone/reader/zip/" + newer: data}
        with patch.object(deps, "LOCK_FILE", lock_file), patch("builtins.print") as shown, \
                patch.object(deps, "download", side_effect=lambda url, accept="": served[url]):
            deps.bump_reader(ref)
            return deps.lock()["reader"], "".join(str(call.args[0]) for call in shown.call_args_list)

    def test_bump_pins_a_file_listed_with_an_empty_digest(self):
        self.reader["files"]["src/b.c"] = ""
        self.reader["sources"].append("src/b.c")
        new, text = self.bumped("2.0", {**self.files, "src/b.c": b"int b;\n"}, "v2.0")
        self.assertEqual(new["files"]["src/b.c"], deps.sha(b"int b;\n"))
        self.assertIn("added: src/b.c", text)

    def test_empty_digest_is_never_built(self):
        self.reader["files"]["src/a.c"] = ""
        self.blocked("src/a.c of the reader does not match")

    def test_bump_to_a_commit(self):
        new, _ = self.bumped("d" * 40, self.files)
        self.assertEqual(new["commit"], "d" * 40)

    def test_bump_refuses_what_is_no_version_and_no_commit(self):
        for ref in ("2.1;id", "main"):
            with self.assertRaisesRegex(ValueError, "not a version"):
                deps.bump_reader(ref)
        with self.assertRaisesRegex(ValueError, "not a version"):
            deps.bump("1.1/../x")
        self.download.assert_not_called()

    def test_bad_archive_is_not_kept(self):
        path = deps.LOCAL / f"upstream/reader-{COMMIT}.zip"
        good = path.read_bytes()
        path.write_bytes(good[:20])
        self.blocked("not a zip file")
        self.assertFalse(path.exists())
        with patch.object(deps, "download", return_value=b"an error page"):
            self.blocked("not a zip file")
        self.assertFalse(path.exists())
        with patch.object(deps, "download", return_value=good):
            self.assertEqual(deps.reader_files(self.reader), self.files)
        self.assertEqual(path.read_bytes(), good)
        self.assertEqual(list(path.parent.glob("*.part")), [])


class CheckTests(unittest.TestCase):
    def told(self, cfw, reader):
        tags = {"https://api.github.com/repos/a/cfw/releases/latest": cfw,
                "https://api.github.com/repos/a/reader/releases/latest": reader}
        pins = {"cfw": {"project": "a/cfw", "version": "1.2"}, "reader": {"project": "a/reader", "version": "0.5.7"}}
        with patch.object(deps, "lock", return_value=pins), patch("builtins.print") as shown, \
                patch.object(deps, "download", side_effect=lambda url, accept="": json.dumps({"tag_name": tags[url]})):
            deps.check()
        return [call.args[0] for call in shown.call_args_list]

    def test_newest_and_newer(self):
        self.assertEqual(self.told("v1.2", "v0.5.10"), [
            "CFW 1.2 is the newest release",
            "The engine reader 0.5.7 is pinned, 0.5.10 is released. To move: make deps-bump READER=0.5.10"])

    def test_older_release_is_not_offered(self):
        self.assertEqual(self.told("v1.2", "v0.5.5")[1], "The engine reader 0.5.7 is pinned, ahead of the newest release 0.5.5")

    def test_tag_that_is_no_version(self):
        with self.assertRaisesRegex(ValueError, "not a version"):
            self.told("v1.3;id", "v0.5.7")


class RepositoryTests(unittest.TestCase):
    pins = deps.lock()
    cfw, reader = pins["cfw"], pins["reader"]

    def test_manifest_asks_for_the_pinned_framework(self):
        self.assertIn(f"min_framework={self.cfw['framework_abi']}", (ROOT / "plugin.ini").read_text().splitlines())

    def test_notice_names_the_pinned_versions(self):
        notice = (ROOT / "NOTICE.md").read_text()
        self.assertIn(f"- Version: {self.cfw['version']}\n", notice)
        self.assertIn(f"- Version: {self.reader['version']}, commit {self.reader['commit']}\n", notice)

    def test_every_source_of_the_reader_is_pinned(self):
        self.assertLessEqual(set(self.reader["sources"]), set(self.reader["files"]))

    def test_nothing_else_is_downloaded(self):
        for path in (ROOT / ".cic-dev").glob("*"):
            if path.name != "deps.py" and path.suffix in (".py", ".sh"):
                self.assertNotRegex(path.read_text(), r"urllib|https?://|curl|wget", path.name)
