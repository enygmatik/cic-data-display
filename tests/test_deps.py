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

COMMIT = "c" * 40
CORE = b'#define N57_VERSION "2.0"\n'
NOTICE = b"Required Notice: Copyright (c) someone\n"
MODULE = b"#define CICFW_MODULE_ABI_MAJOR    1u\nint a;\nint b;\nint c;\nint d;\n"
RUNTIME = b"#define CF_FRAMEWORK_ABI 7u /* a note */\n"
CHANGE = """diff --git a/include/cicfw/module.h b/include/cicfw/module.h
--- a/include/cicfw/module.h
+++ b/include/cicfw/module.h
@@ -1,4 +1,5 @@
+#define CICFW_HOST_CAP_HMI_DASHBOARD 512u
 #define CICFW_MODULE_ABI_MAJOR    1u
 int a;
 int b;
 int c;
"""


class CfwTests(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(TemporaryDirectory()))
        for name, value in {"LOCAL": self.root / "local", "ROOT": self.root, "PATCH": self.root / "change.patch",
                            "CFW": self.root / "local/cfw"}.items():
            self.enterContext(patch.object(deps, name, value))
        self.enterContext(patch.object(deps, "download", side_effect=OSError("offline")))
        (self.root / "NOTICE.md").write_text(NOTICE.decode() + COMMIT)
        (self.root / "change.patch").write_text(CHANGE)
        self.files = {"include/cicfw/module.h": MODULE, "src/runtime/runtime.c": RUNTIME, "NOTICE.md": NOTICE}
        self.cfw = {"project": "someone/framework", "version": "1.0", "commit": COMMIT, "framework_abi": 7, "module_abi": 1,
                    "installer": {"file": "CFW-1.0-usb.zip", "url": "https://example.invalid/", "files": ["a", "b"]},
                    "source_sha256": deps.digest(self.files)}
        self.path = self.pack(COMMIT, self.files)

    def pack(self, commit, files):
        path = deps.LOCAL / f"upstream/framework-{commit}.zip"
        path.parent.mkdir(parents=True, exist_ok=True)
        with zipfile.ZipFile(path, "w") as z:
            for name, data in files.items():
                z.writestr(f"framework-{commit}/{name}", data)
        return path

    def blocked(self, message):
        with self.assertRaisesRegex(ValueError, message):
            deps.cfw_source(self.cfw)

    def test_the_pinned_source_with_our_change(self):
        deps.write_tree(deps.CFW, deps.cfw_source(self.cfw))
        deps.apply_patch(deps.CFW)
        self.assertEqual(deps.sdk_headers(), {"cicfw/module.h": b"#define CICFW_HOST_CAP_HMI_DASHBOARD 512u\n" + MODULE})
        self.assertEqual((deps.CFW / "src/runtime/runtime.c").read_bytes(), RUNTIME)

    def test_our_change_must_fit(self):
        deps.write_tree(deps.CFW, {**self.files, "include/cicfw/module.h": b"other\n"})
        with self.assertRaisesRegex(ValueError, "does not fit"):
            deps.apply_patch(deps.CFW)

    def test_a_changed_added_or_missing_file(self):
        for files in ({**self.files, "src/runtime/runtime.c": RUNTIME + b"int more;\n"}, {**self.files, "tools/new.py": b""},
                      {n: d for n, d in self.files.items() if n != "NOTICE.md"}):
            self.pack(COMMIT, files)
            self.blocked("source of CFW does not match")

    def test_changed_abi(self):
        for name, old, new, constant in (("include/cicfw/module.h", b"1u", b"2u", "CICFW_MODULE_ABI_MAJOR"),
                                         ("src/runtime/runtime.c", b"7u", b"8u", "CF_FRAMEWORK_ABI")):
            files = {**self.files, name: self.files[name].replace(old, new)}
            self.pack(COMMIT, files)
            self.cfw["source_sha256"] = deps.digest(files)
            self.blocked(constant)

    def test_unsafe_path(self):
        self.pack(COMMIT, {**self.files, "../../escaped.h": b""})
        self.blocked("Unsafe")

    def test_notice_must_be_ours_too(self):
        (self.root / "NOTICE.md").write_text(NOTICE.decode())
        self.blocked("notice and the commit")

    def test_changed_installer_is_not_kept(self):
        self.cfw["installer"]["sha256"] = deps.sha(b"installer")
        with patch.object(deps, "download", return_value=b"changed"):
            with self.assertRaisesRegex(ValueError, "SHA-256"):
                deps.fetch_installer(self.cfw)
        path = deps.cached("1.0", "CFW-1.0-usb.zip")
        self.assertFalse(path.exists())
        deps.save(path, b"changed")
        with self.assertRaisesRegex(ValueError, "SHA-256"):
            deps.fetch_installer(self.cfw)

    def bumped(self, header):
        newer = "d" * 40
        archive = self.pack(newer, {**self.files, "include/cicfw/module.h": header, "src/runtime/runtime.c": RUNTIME.replace(b"7", b"8")})
        source = archive.read_bytes()
        archive.unlink()
        installer = self.root / "installer.zip"
        with zipfile.ZipFile(installer, "w") as z:
            z.writestr("a", "")
            z.writestr("c", "")
        lock_file = self.root / "lock.json"
        lock_file.write_text(json.dumps({"cfw": self.cfw, "toolchain": {"image": "kept"}}))
        served = {"https://github.com/someone/framework/releases/download/v1.1/CFW-1.1-usb.zip": installer.read_bytes(),
                  "https://api.github.com/repos/someone/framework/commits/v1.1": newer.encode(),
                  "https://codeload.github.com/someone/framework/zip/" + newer: source}
        with patch.object(deps, "LOCK_FILE", lock_file), patch("builtins.print") as shown, \
                patch.object(deps, "download", side_effect=lambda url, accept="": served[url]):
            deps.bump("1.1")
            new = deps.lock()
            (self.root / "NOTICE.md").write_text(NOTICE.decode() + newer)
            self.assertEqual(deps.cfw_source(new["cfw"])["include/cicfw/module.h"], header)
        self.assertEqual((new["cfw"]["version"], new["cfw"]["commit"], new["cfw"]["framework_abi"]), ("1.1", newer, 8))
        self.assertEqual(new["cfw"]["installer"]["files"], ["a", "c"])
        self.assertEqual(new["cfw"]["installer"]["sha256"], deps.sha(installer.read_bytes()))
        self.assertEqual(new["toolchain"], {"image": "kept"})
        return "".join(str(call.args[0]) for call in shown.call_args_list)

    def test_bump_rewrites_the_lock(self):
        text = self.bumped(MODULE + b"/* added */\n")
        for expected in ("changed: include/cicfw/module.h (+1 -0)", "+/* added */", "installer adds c", "installer drops b",
                         "framework_abi changes from 7 to 8"):
            self.assertIn(expected, text)
        self.assertNotIn("must be adapted:", text)

    def test_bump_says_when_our_change_does_not_fit(self):
        self.assertIn("Our change must be adapted", self.bumped(MODULE.replace(b"    ", b" ")))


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

    def test_the_pinned_framework_takes_the_app(self):
        wanted = [line for line in (ROOT / "plugin.ini").read_text().splitlines() if line.startswith("min_framework=")]
        self.assertEqual(len(wanted), 1)
        self.assertLessEqual(int(wanted[0].split("=")[1]), self.cfw["framework_abi"])

    def test_notice_names_the_pinned_versions(self):
        notice = (ROOT / "NOTICE.md").read_text()
        self.assertIn(f"- Version: {self.cfw['version']}, commit {self.cfw['commit']}\n", notice)
        self.assertIn(f"- Version: {self.reader['version']}, commit {self.reader['commit']}\n", notice)

    def test_every_source_of_the_reader_is_pinned(self):
        self.assertLessEqual(set(self.reader["sources"]), set(self.reader["files"]))

    def test_nothing_else_is_downloaded(self):
        for path in (ROOT / ".cic-dev").glob("*"):
            if path.name != "deps.py" and path.suffix in (".py", ".sh"):
                self.assertNotRegex(path.read_text(), r"urllib|https?://|curl|wget", path.name)
