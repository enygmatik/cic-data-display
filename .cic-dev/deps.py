"""What the app takes from outside, as dependencies.lock.json pins it: the CIC Plugin Framework
(its installer and its source, with our change to it), the engine reader of CIC Live Monitor and the compiler image.
Nothing else is downloaded."""
import argparse
import difflib
import hashlib
import io
import json
import os
from pathlib import Path, PurePosixPath
import re
import shutil
import subprocess
import tempfile
import urllib.request
import zipfile

ROOT = Path(__file__).resolve().parents[1]
LOCK_FILE = ROOT / "dependencies.lock.json"
LOCAL = ROOT / ".local"
SDK = LOCAL / "sdk"
READER = LOCAL / "reader"
READY = LOCAL / "ready"
CFW = LOCAL / "cfw"        # the source of CFW with our change
PATCH = ROOT / "cfw/hmi_dashboard.patch"
HEADER = "include/cicfw/module.h"
ABI = {"module_abi": (HEADER, "CICFW_MODULE_ABI_MAJOR"), "framework_abi": ("src/runtime/runtime.c", "CF_FRAMEWORK_ABI")}
RELEASES = "https://github.com/{project}/releases/download/v{version}/{file}"
LATEST = "https://api.github.com/repos/{project}/releases/latest"
COMMIT = "https://api.github.com/repos/{project}/commits/{ref}"
SOURCE = "https://codeload.github.com/{project}/zip/{commit}"


def sha(data):
    return hashlib.sha256(data).hexdigest()


def lock():
    return json.loads(LOCK_FILE.read_text())


def write_lock(pins):
    LOCK_FILE.write_text(json.dumps(pins, indent=2) + "\n")


def save(path, data):
    path.parent.mkdir(parents=True, exist_ok=True)
    partial = path.with_name(path.name + ".part")
    partial.write_bytes(data)
    os.replace(partial, path)


def number(version):
    if not re.fullmatch(r"[0-9]+(\.[0-9]+)*", version):
        raise ValueError(f"{version!r} is not a version such as 1.2.3")
    return tuple(int(part) for part in version.split("."))


def cached(version, file):
    return LOCAL / "upstream" / version / file


def download(url, accept="*/*"):
    with urllib.request.urlopen(urllib.request.Request(url, headers={"Accept": accept}), timeout=60) as response:
        return response.read()


def fetch_installer(cfw):
    entry = cfw["installer"]
    path = cached(cfw["version"], entry["file"])
    if not path.exists():
        data = download(entry["url"])
        if sha(data) != entry["sha256"]:
            raise ValueError(f"Downloaded {entry['file']} does not match its pinned SHA-256")
        save(path, data)
    elif sha(path.read_bytes()) != entry["sha256"]:
        raise ValueError(f"{path} does not match its pinned SHA-256")
    return path


def abi(source, name):
    found = re.search(rf"^#define\s+{name}\s+(\d+)u?\b", source.decode(), re.M)
    if not found:
        raise ValueError(f"CFW no longer defines {name}")
    return int(found[1])


def read_archive(pin, what):
    """Every file of a project at its commit, unchecked. GitHub makes the archive on request and its bytes
    may differ from one day to the next, so what is in it is pinned and the archive is not."""
    name = f"{pin['project'].split('/')[1]}-{pin['commit']}"
    path = LOCAL / "upstream" / f"{name}.zip"
    kept = path.exists()
    data = path.read_bytes() if kept else download(SOURCE.format(**pin))
    files = {}
    try:
        with zipfile.ZipFile(io.BytesIO(data)) as z:
            for member in z.infolist():
                if member.is_dir():
                    continue
                inside = PurePosixPath(member.filename)
                if inside.parts[0] != name or ".." in inside.parts:
                    raise ValueError(f"Unsafe path in the archive of {what}: {member.filename}")
                files[PurePosixPath(*inside.parts[1:]).as_posix()] = z.read(member)
    except zipfile.BadZipFile:
        path.unlink(missing_ok=True)
        raise ValueError(f"The archive of {what} at {pin['commit']} is not a zip file. Run this again "
                         "to download it again") from None
    if not kept:
        save(path, data)
    return files


def digest(files):
    """One SHA-256 for the names and contents of all files."""
    return sha("".join(f"{sha(files[name])}  {name}\n" for name in sorted(files)).encode())


def cfw_source(cfw):
    files = read_archive(cfw, "CFW")
    if digest(files) != cfw["source_sha256"]:
        raise ValueError("The source of CFW does not match dependencies.lock.json")
    for key, (name, constant) in ABI.items():
        if abi(files[name], constant) != cfw[key]:
            raise ValueError(f"{constant} is not the {key} in dependencies.lock.json")
    check_notice(files, cfw["commit"], "CFW")
    return files


def check_notice(files, commit, what):
    ours = (ROOT / "NOTICE.md").read_text(encoding="utf-8")
    required = [line.strip() for line in files["NOTICE.md"].decode().splitlines() if line.startswith("Required Notice:")]
    if not required or any(line not in ours for line in required) or commit not in ours:
        raise ValueError(f"NOTICE.md does not carry the notice and the commit of the pinned {what}")


def write_tree(folder, files):
    if folder.exists():
        shutil.rmtree(folder)
    for name, data in files.items():
        save(folder / name, data)


def apply_patch(folder):
    """Without the ceiling, git would take the paths from our own repository and skip them all."""
    done = subprocess.run(["git", "apply", "--whitespace=nowarn", str(PATCH)], cwd=folder, capture_output=True, text=True,
                          env={**os.environ, "GIT_CEILING_DIRECTORIES": str(folder.resolve().parent)})
    if done.returncode or b"CICFW_HOST_CAP_HMI_DASHBOARD" not in (folder / HEADER).read_bytes():
        raise ValueError(f"{PATCH.name} does not fit this source of CFW\n{done.stderr}".strip())


def sdk_headers():
    """The header of CFW our module is built with, by the name it is included with. After unpack()."""
    return {HEADER.removeprefix("include/"): (CFW / HEADER).read_bytes()}


def read_reader(reader):
    """The listed files of the reader at its commit, unchecked."""
    everything = read_archive(reader, "the reader")
    missing = sorted(set(reader["files"]) - set(everything))
    if missing:
        raise ValueError("The reader at this commit has no " + ", ".join(missing))
    return {name: everything[name] for name in reader["files"]}


def reader_version(files):
    found = re.search(r'^#define\s+N57_VERSION\s+"([^"]+)"', files["include/n57/core.h"].decode(), re.M)
    if not found:
        raise ValueError("The reader no longer defines N57_VERSION")
    return found[1]


def pinned_reader(reader):
    files = read_reader(reader)
    for name, digest in reader["files"].items():
        if sha(files[name]) != digest:
            raise ValueError(f"{name} of the reader does not match dependencies.lock.json")
    return files


def reader_files(reader):
    files = pinned_reader(reader)
    if reader_version(files) != reader["version"]:
        raise ValueError("The reader is not the version in dependencies.lock.json")
    check_notice(files, reader["commit"], "engine reader")
    if not (ROOT / "LICENSE.md").read_bytes().endswith(files["LICENSE.md"]):
        raise ValueError("The license of the engine reader has changed. Review it first")
    return files


def unpack():
    pins = lock()
    source, reader = cfw_source(pins["cfw"]), reader_files(pins["reader"])
    READY.unlink(missing_ok=True)
    write_tree(CFW, source)
    apply_patch(CFW)
    write_tree(SDK, {"include/" + name: data for name, data in sdk_headers().items()})
    write_tree(READER, reader)
    READY.touch()


def check():
    pins = lock()
    for label, key, pin in (("CFW", "CFW", pins["cfw"]), ("The engine reader", "READER", pins["reader"])):
        latest = json.loads(download(LATEST.format(**pin)))["tag_name"].lstrip("v")
        if number(latest) == number(pin["version"]):
            print(f"{label} {latest} is the newest release")
        elif number(latest) < number(pin["version"]):
            print(f"{label} {pin['version']} is pinned, ahead of the newest release {latest}")
        else:
            print(f"{label} {pin['version']} is pinned, {latest} is released. To move: make deps-bump {key}={latest}")


def changes(before, after, shown):
    for name in sorted(after):
        if name not in before:
            print(f"added: {name}")
            continue
        old, new = (side[name].decode(errors="replace").splitlines(True) for side in (before, after))
        if old == new:
            continue
        diff = list(difflib.unified_diff(old, new, "pinned/" + name, "new/" + name))
        added = sum(line.startswith("+") and not line.startswith("+++") for line in diff)
        removed = sum(line.startswith("-") and not line.startswith("---") for line in diff)
        print(f"changed: {name} (+{added} -{removed})")
        if name in shown:
            print("".join(diff), end="")


def bump_reader(ref):
    pins = lock()
    old = pins["reader"]
    if not re.fullmatch(r"[0-9a-f]{40}", ref):
        number(ref)
        ref = "v" + ref
    before = pinned_reader(dict(old, files={name: digest for name, digest in old["files"].items() if digest}))
    commit = commit_of(old["project"], ref)
    new = dict(old, commit=commit)
    after = read_reader(new)
    new["version"] = reader_version(after)
    new["files"] = {name: sha(after[name]) for name in sorted(after)}
    changes(before, after, {"include/n57/core.h", "NOTICE.md", "LICENSE.md", *old["sources"]})
    pins["reader"] = new
    write_lock(pins)
    print(f"dependencies.lock.json now pins the reader {new['version']} at {commit}. Review the changes above: "
          "include/n57/core.h carries the signal numbers and the messages our module relies on, and the sources are "
          "compiled and run by make test. If the reader is built from another file now, add it to sources and to "
          'files with "" as its SHA-256 and run this again. Update NOTICE.md and the documents, then run make test '
          "usb and the bench checks.")


def commit_of(project, ref):
    commit = download(COMMIT.format(project=project, ref=ref), "application/vnd.github.sha").decode().strip()
    if not re.fullmatch(r"[0-9a-f]{40}", commit):
        raise ValueError(f"No commit for {ref}")
    return commit


def bump(version):
    number(version)
    pins = lock()
    old = pins["cfw"]
    before = cfw_source(old)
    file = f"CFW-{version}-usb.zip"
    url = RELEASES.format(project=old["project"], version=version, file=file)
    data = download(url)
    save(cached(version, file), data)
    with zipfile.ZipFile(io.BytesIO(data)) as z:
        names = sorted(z.namelist())
    new = dict(old, version=version, commit=commit_of(old["project"], "v" + version),
               installer={"file": file, "url": url, "sha256": sha(data), "files": names})
    after = read_archive(new, "CFW")
    new["source_sha256"] = digest(after)
    for key, (name, constant) in ABI.items():
        new[key] = abi(after[name], constant)
    changes({HEADER: before[HEADER]}, {HEADER: after[HEADER]}, {HEADER})
    for change in sorted(set(old["installer"]["files"]) ^ set(names)):
        print(("installer adds " if change in names else "installer drops ") + change)
    for key in ABI:
        if new[key] != old[key]:
            print(f"{key} changes from {old[key]} to {new[key]}: check whether the app must be adapted")
    pins["cfw"] = new
    write_lock(pins)
    with tempfile.TemporaryDirectory() as tmp:
        write_tree(Path(tmp) / "cfw", after)
        try:
            apply_patch(Path(tmp) / "cfw")
        except ValueError as exc:
            print(f"Our change must be adapted: {exc}")
    print(f"dependencies.lock.json now pins CFW {version}. Review the changes above, update NOTICE.md and the "
          "documents, then run make test usb usb-dashboard and the bench checks.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=["unpack", "sources", "check", "bump"])
    parser.add_argument("--cfw", default="", help="the CFW release to move to, such as 0.12.4")
    parser.add_argument("--reader", default="", help="the reader's release or commit to move to, such as 0.5.10")
    args = parser.parse_args()
    try:
        if args.action == "unpack":
            unpack()
        elif args.action == "sources":
            print(" ".join(lock()["reader"]["sources"]))
        elif args.action == "check":
            check()
        elif not args.cfw and not args.reader:
            parser.error("bump needs --cfw or --reader")
        else:
            if args.cfw:
                bump(args.cfw.lstrip("v"))
            if args.reader:
                bump_reader(args.reader.lstrip("v"))
    except (ValueError, OSError, KeyError, zipfile.BadZipFile) as exc:
        parser.exit(1, f"dependencies: {exc}\n")
