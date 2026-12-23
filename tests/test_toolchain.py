from pathlib import Path, PurePosixPath
import sys
from tempfile import TemporaryDirectory
import unittest
import zipfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / ".cic-dev"))
import toolchain


class SDKTests(unittest.TestCase):
    def setUp(self):
        self.path = Path(self.enterContext(TemporaryDirectory())) / "sdk.zip"
        with zipfile.ZipFile(self.path, "w") as kit:
            kit.writestr("kit/sdk.json", '{"version":"fixture"}')
            kit.writestr("kit/include/cicfw/module.h", "fixture")
            kit.writestr("kit/include/cicfw/gfx.h", "fixture")

    def digest(self):
        return toolchain.sha(self.path.read_bytes())

    def test_headers_and_changed_archive(self):
        digest = self.digest()
        self.assertEqual(toolchain.read_sdk(self.path, digest)[PurePosixPath("cicfw/module.h")], b"fixture")
        self.path.write_bytes(b"changed")
        with self.assertRaisesRegex(ValueError, "SHA-256"):
            toolchain.read_sdk(self.path, digest)

    def test_unsafe_header_path(self):
        with zipfile.ZipFile(self.path, "a") as kit:
            kit.writestr("include/../escaped.h", "")
        with self.assertRaisesRegex(ValueError, "Unsafe"):
            toolchain.read_sdk(self.path, self.digest())
