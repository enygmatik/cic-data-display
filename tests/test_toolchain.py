import os
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch
import zipfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / ".cic-dev"))
import toolchain


class SDKTests(unittest.TestCase):
    def setUp(self):
        folder = TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.path = Path(folder.name) / "sdk.zip"
        self.enterContext(patch.object(toolchain, "LOCK", self.path.with_suffix(".json")))
        self.enterContext(patch.dict(os.environ, CFW_SDK=str(self.path)))
        with zipfile.ZipFile(self.path, "w") as kit:
            kit.writestr("kit/sdk.json", '{"version":"fixture"}')
            kit.writestr("kit/include/cicfw/module.h", "fixture")
        os.environ["CFW_SDK_SHA256"] = toolchain.sha(self.path.read_bytes())

    def test_lock_and_reuse(self):
        headers, digest = toolchain.sdk(pin=True)
        self.assertEqual(headers[Path("cicfw/module.h")], b"fixture")
        del os.environ["CFW_SDK_SHA256"]
        self.assertEqual(toolchain.sdk()[1], digest)
        self.path.write_bytes(b"changed")
        with self.assertRaisesRegex(ValueError, "SHA-256"):
            toolchain.sdk()

    def test_conflicting_pin(self):
        toolchain.sdk(pin=True)
        os.environ["CFW_SDK_SHA256"] = "0" * 64
        with self.assertRaisesRegex(ValueError, "differs"):
            toolchain.sdk()

    def test_invalid_headers(self):
        with zipfile.ZipFile(self.path, "a") as kit:
            kit.writestr("include/../escaped.h", "")
        with self.assertRaisesRegex(ValueError, "Unsafe"):
            toolchain.read_sdk(self.path, toolchain.sha(self.path.read_bytes()))
