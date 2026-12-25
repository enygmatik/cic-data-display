"""What the app takes from outside, as dependencies.lock.json pins it: the CIC Plugin Framework
(its installer and its SDK), the engine reader of CIC Live Monitor and the compiler image.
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
import urllib.request
import zipfile

ROOT = Path(__file__).resolve().parents[1]
LOCK_FILE = ROOT / "dependencies.lock.json"
LOCAL = ROOT / ".local"
SDK = LOCAL / "sdk"
READER = LOCAL / "reader"
READY = LOCAL / "ready"
ABI = {"module_abi": ("cicfw/module.h", "CICFW_MODULE_ABI_MAJOR"), "gfx_abi": ("cicfw/gfx.h", "CICFW_GFX_ABI_MAJOR")}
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


def fetch(part, cfw):
    entry = cfw[part]
    path = cached(cfw["version"], entry["file"])
    if not path.exists():
        data = download(entry["url"])
        if sha(data) != entry["sha256"]:
            raise ValueError(f"Downloaded {entry['file']} does not match its pinned SHA-256")
        save(path, data)
    elif sha(path.read_bytes()) != entry["sha256"]:
        raise ValueError(f"{path} does not match its pinned SHA-256")
    return path


def abi(header, name):
    found = re.search(rf"^#define\s+{name}\s+(\d+)u?\s*$", header.decode(), re.M)
    if not found:
        raise ValueError(f"The SDK no longer defines {name}")
    return int(found[1])


def describe_sdk(path):
    with zipfile.ZipFile(path) as kit:
        inventories = [n for n in kit.namelist() if PurePosixPath(n).name == "sdk.json"]
        if len(inventories) != 1:
            raise ValueError("Expected one sdk.json in the SDK")
        about = json.loads(kit.read(inventories[0]))
        headers = {}
        for member in kit.infolist():
            name = PurePosixPath(member.filename)
            if name.suffix != ".h" or "include" not in name.parts:
                continue
            if name.is_absolute() or ".." in name.parts:
                raise ValueError("Unsafe SDK path")
            rel = PurePosixPath(*name.parts[name.parts.index("include") + 1:]).as_posix()
            if rel in headers:
                raise ValueError(f"Duplicate SDK header: {rel}")
            headers[rel] = kit.read(member)
    return about, headers


def sdk_headers(cfw):
    about, headers = describe_sdk(fetch("sdk", cfw))
    if about.get("framework_version") != cfw["version"] or about.get("revision") != cfw["revision"]:
        raise ValueError("The SDK is not the version and revision in dependencies.lock.json")
    used = {}
    for name, digest in cfw["sdk"]["headers"].items():
        if name not in headers:
            raise ValueError(f"SDK missing include/{name}")
        if sha(headers[name]) != digest:
            raise ValueError(f"include/{name} does not match dependencies.lock.json")
        used[name] = headers[name]
    for key, (name, constant) in ABI.items():
        if abi(used[name], constant) != cfw[key]:
            raise ValueError(f"{constant} is not the {key} in dependencies.lock.json")
    return used


def read_reader(reader):
    """The listed files of the reader at its commit, unchecked. GitHub makes the archive on request and
    its bytes may differ from one day to the next, so the files are pinned and the archive is not."""
    name = f"{reader['project'].split('/')[1]}-{reader['commit']}"
    path = LOCAL / "upstream" / f"{name}.zip"
    kept = path.exists()
    data = path.read_bytes() if kept else download(SOURCE.format(**reader))
    try:
        archive = zipfile.ZipFile(io.BytesIO(data))
    except zipfile.BadZipFile:
        path.unlink(missing_ok=True)
        raise ValueError(f"The archive of the reader at {reader['commit']} is not a zip file. Run this again "
                         "to download it again") from None
    with archive as z:
        missing = sorted(set(reader["files"]) - {n.removeprefix(name + "/") for n in z.namelist()})
        if missing:
            raise ValueError("The reader at this commit has no " + ", ".join(missing))
        files = {n: z.read(f"{name}/{n}") for n in reader["files"]}
    if not kept:
        save(path, data)
    return files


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
    ours = (ROOT / "NOTICE.md").read_text(encoding="utf-8")
    required = [line.strip() for line in files["NOTICE.md"].decode().splitlines() if line.startswith("Required Notice:")]
    if not required or any(line not in ours for line in required) or reader["commit"] not in ours:
        raise ValueError("NOTICE.md does not carry the notice and the commit of the pinned engine reader")
    if not (ROOT / "LICENSE.md").read_bytes().endswith(files["LICENSE.md"]):
        raise ValueError("The license of the engine reader has changed. Review it first")
    return files


def unpack():
    pins = lock()
    trees = {SDK: {"include/" + name: data for name, data in sdk_headers(pins["cfw"]).items()},
             READER: reader_files(pins["reader"])}
    READY.unlink(missing_ok=True)
    for folder, files in trees.items():
        if folder.exists():
            shutil.rmtree(folder)
        for name, data in files.items():
            save(folder / name, data)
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
    commit = download(COMMIT.format(project=old["project"], ref=ref), "application/vnd.github.sha").decode().strip()
    if not re.fullmatch(r"[0-9a-f]{40}", commit):
        raise ValueError(f"No commit for {ref}")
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


def bump(version):
    number(version)
    pins = lock()
    old = pins["cfw"]
    before = sdk_headers(old)
    new = dict(old, version=version, installer=dict(old["installer"]), sdk=dict(old["sdk"]))
    new["installer"]["file"] = f"CFW-{version}-usb.zip"
    for part in ("installer", "sdk"):
        new[part]["url"] = RELEASES.format(project=new["project"], version=version, file=new[part]["file"])
        data = download(new[part]["url"])
        new[part]["sha256"] = sha(data)
        save(cached(version, new[part]["file"]), data)
    with zipfile.ZipFile(fetch("installer", new)) as z:
        new["installer"]["files"] = sorted(z.namelist())
    about, headers = describe_sdk(fetch("sdk", new))
    if about.get("framework_version") != version:
        raise ValueError(f"The SDK of release {version} says it is {about.get('framework_version')}")
    new["revision"] = about["revision"]
    new["sdk"]["headers"] = {name: sha(headers[name]) for name in sorted(old["sdk"]["headers"])}
    for key, (name, constant) in ABI.items():
        new[key] = abi(headers[name], constant)
    changes(before, {name: headers[name] for name in before}, set(before))
    for change in sorted(set(old["installer"]["files"]) ^ set(new["installer"]["files"])):
        print(("installer adds " if change in new["installer"]["files"] else "installer drops ") + change)
    for key in ABI:
        if new[key] != old[key]:
            print(f"{key} changes from {old[key]} to {new[key]}: the app must be adapted")
    pins["cfw"] = new
    write_lock(pins)
    print(f"dependencies.lock.json now pins CFW {version}. Review the changes above, set framework_abi and "
          "min_framework by hand if the app needs a newer framework, update NOTICE.md and the documents, "
          "then run make test usb and the bench checks.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=["unpack", "sources", "check", "bump"])
    parser.add_argument("--cfw", default="", help="the CFW release to move to, such as 0.9.5")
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
