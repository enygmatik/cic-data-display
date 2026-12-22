import io
import runpy
import tempfile
import unittest
from contextlib import redirect_stdout
from pathlib import Path
from unittest.mock import patch

emu = runpy.run_path(str(Path(__file__).resolve().parents[1] / ".cic-dev/emulate.py"))


class EmulatorTest(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name).resolve()

    def check(self, *args):
        self.output = io.StringIO()
        with redirect_stdout(self.output):
            return emu["main"](["--root", str(self.root), *args])

    def install(self):
        for name in emu["TOOLS"]:
            path = self.root / name
            path.parent.mkdir(exist_ok=True)
            path.touch(mode=0o755)

    @patch("subprocess.run")
    def test_launch_only_on_explicit_request_with_tools(self, run):
        self.assertEqual(self.check("--launch"), 1)
        self.install()
        self.assertEqual(self.check(), 1)
        run.assert_not_called()
        run.return_value.returncode = 0
        self.assertEqual(self.check("--launch"), 0)
        run.assert_called_once_with([str(self.root / "IDEmu.command")], cwd=self.root)

    def test_images_are_not_proof_of_boot(self):
        self.install()
        cic = self.root / "cic"
        cic.mkdir()
        for image in emu["IMAGES"]:
            (cic / image).write_text("fixture")
        self.assertEqual(self.check(), 1)
        (cic / "build.json").write_text('{"version":"008_090_002"}')
        self.assertEqual(self.check(), 0)
        self.assertIn("untested", self.output.getvalue())
        (cic / "ifs.bin").write_bytes(b"")
        self.assertEqual(self.check(), 1)
