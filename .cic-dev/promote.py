"""Validate the manually tested candidate against GitHub's run and artifact records."""
import configparser
import hashlib
import json
import os
import re
import subprocess
from pathlib import Path


def validate(directory, approval, run, artifact, repository, branch, version):
    def require(condition, reason):
        if not condition:
            raise ValueError(reason)

    require(approval["passed"] is True and approval["record"].strip(), "Missing hardware approval")
    require(re.fullmatch(r"[0-9a-f]{40}", approval["revision"]), "Invalid revision")
    require(re.fullmatch(r"\d+\.\d+\.\d+", version) and approval["version"] == version,
            "Unexpected version")
    require(run["path"] == ".github/workflows/ci.yml" and run["event"] == "push"
            and run["conclusion"] == "success" and run["head_branch"] == branch
            and run["head_repository"]["full_name"] == repository
            and run["head_sha"] == approval["revision"]
            and str(run["id"]) == approval["run_id"], "Ineligible CI run")
    require(artifact["name"] == "candidate" and artifact["expired"] is False
            and str(artifact["id"]) == approval["artifact_id"]
            and artifact["workflow_run"]["id"] == run["id"], "Invalid or expired artifact")
    meta = json.loads((directory / "metadata.json").read_text())
    archive = directory / f"cic-data-display-{version}.zip"
    require(meta["version"] == version and meta["revision"] == run["head_sha"],
            "Candidate metadata mismatch")
    require(hashlib.sha256(archive.read_bytes()).hexdigest() == approval["digest"]
            == meta["sha256"], "Candidate checksum mismatch")
    return archive


def main():
    approval = json.loads(os.environ["APPROVAL"])
    repo = os.environ["GITHUB_REPOSITORY"]

    def fetch(resource, key):
        value = approval[key]
        if not re.fullmatch(r"[1-9][0-9]*", value):
            raise ValueError(f"Invalid {key}")
        return json.loads(subprocess.check_output(
            ["gh", "api", f"repos/{repo}/actions/{resource}/{value}"]))

    manifest = configparser.ConfigParser()
    manifest.read("plugin.ini")
    archive = validate(Path("candidate"), approval, fetch("runs", "run_id"),
                       fetch("artifacts", "artifact_id"), repo, os.environ["DEFAULT_BRANCH"],
                       manifest["plugin"]["version"])
    with open(os.environ["GITHUB_OUTPUT"], "a") as output:
        print(f"archive={archive.name}", file=output)
    print(f"Verified {archive.name} for {approval['revision']}")


if __name__ == "__main__":
    main()
