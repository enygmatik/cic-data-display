import json
import os
from pathlib import Path
import struct
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch
import warnings
import zipfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / ".cic-dev"))
import package


class CandidateTests(unittest.TestCase):
    def setUp(self):
        temporary = TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name)
        self.enterContext(patch.object(package, "ROOT", self.root))
        self.enterContext(patch.object(package, "revision", return_value="uncommitted"))
        self.enterContext(patch.dict(os.environ, CFW_SDK_SHA256="a" * 64))
        (self.root / ".cic-dev").mkdir()
        (self.root / ".cic-dev/image.txt").write_text("compiler")
        self.manifest = self.root / "plugin.ini"
        self.manifest.write_bytes((Path(__file__).resolve().parents[1] / "plugin.ini").read_bytes())
        self.lib = self.root / package.LIB
        header = bytearray(52)
        header[:7] = b"\x7fELF\x01\x01\x01"
        struct.pack_into("<HHI", header, 16, 3, 42, 1)
        struct.pack_into("<H", header, 40, 52)
        self.lib.write_bytes(header)

    def test_round_trip_and_altered_zip(self):
        folder = package.build(self.lib)
        self.assertEqual(package.verify(folder)["revision"], "uncommitted")
        archive = folder / package.ZIP
        with zipfile.ZipFile(archive) as z:
            self.assertEqual(z.read(package.PREFIX + package.LIB), self.lib.read_bytes())
        archive.write_bytes(archive.read_bytes() + b"changed")
        with self.assertRaisesRegex(ValueError, "checksum"):
            package.verify(folder)

    def test_reject_extra_entries_even_with_updated_checksums(self):
        for name in ("../foo", "firmware", package.PREFIX + package.LIB):
            with self.subTest(name=name):
                folder = package.build(self.lib)
                archive = folder / package.ZIP
                with warnings.catch_warnings(), zipfile.ZipFile(archive, "a") as z:
                    warnings.filterwarnings("ignore", message="Duplicate name")
                    z.writestr(name, "unexpected")
                sha = package.digest(archive)
                (folder / "SHA256SUMS").write_text(f"{sha}  {archive.name}\n")
                path = folder / "metadata.json"
                path.write_text(json.dumps(dict(json.loads(path.read_text()), sha256=sha)))
                with self.assertRaisesRegex(ValueError, "USB path"):
                    package.verify(folder)

    def test_manifest_failures(self):
        self.manifest.write_text(self.manifest.read_text().replace(package.LIB, "other.so"))
        with self.assertRaisesRegex(ValueError, "plugin.ini"):
            package.build(self.lib)
        self.manifest.unlink()
        with self.assertRaises(FileNotFoundError):
            package.build(self.lib)

    def test_failed_rebuild_removes_previous_output(self):
        folder = package.build(self.lib)
        header = bytearray(self.lib.read_bytes())
        struct.pack_into("<H", header, 18, 62)  # EM_X86_64 instead of EM_SH
        self.lib.write_bytes(header)
        with self.assertRaisesRegex(ValueError, "ELF32"):
            package.build(self.lib)
        self.assertFalse(folder.exists())
