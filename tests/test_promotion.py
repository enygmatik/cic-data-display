import hashlib
import json
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / ".cic-dev"))
from promote import validate


class PromotionTest(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.directory = Path(temp.name)
        self.archive = self.directory / "cic-data-display-0.1.0.zip"
        self.archive.write_bytes(b"tested")
        digest = hashlib.sha256(b"tested").hexdigest()
        revision = "a" * 40
        self.approval = dict(passed=True, record="bench-1", version="0.1.0",
                             revision=revision, digest=digest, run_id="5", artifact_id="6")
        self.run = dict(path=".github/workflows/ci.yml", event="push", conclusion="success",
                        head_branch="main", head_repository={"full_name": "user/app"},
                        head_sha=revision, id=5)
        self.artifact = dict(name="candidate", expired=False, id=6, workflow_run={"id": 5})
        (self.directory / "metadata.json").write_text(json.dumps(
            dict(revision=revision, version="0.1.0", sha256=digest)))

    def check(self):
        return validate(self.directory, self.approval, self.run, self.artifact,
                        "user/app", "main", "0.1.0")

    def test_matching_candidate(self):
        self.assertEqual(self.check(), self.archive)

    def test_mismatches(self):
        for source, key, value in [
                (self.approval, "passed", False), (self.approval, "record", ""),
                (self.run, "event", "pull_request"), (self.run, "head_sha", "b" * 40),
                (self.run, "conclusion", "failure"), (self.run, "head_branch", "dev"),
                (self.artifact, "expired", True), (self.artifact, "id", 8),
                (self.artifact, "workflow_run", {"id": 9})]:
            with self.subTest(key=key):
                previous, source[key] = source[key], value
                with self.assertRaises(ValueError):
                    self.check()
                source[key] = previous

    def test_rebuilt_archive(self):
        self.archive.write_bytes(b"rebuilt")
        with self.assertRaises(ValueError):
            self.check()
