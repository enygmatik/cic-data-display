"""Prints the lists of the app, with test values or those of a recorded session, in both units."""
import argparse
import csv
from pathlib import Path
import subprocess
import tempfile

from engines import DIESEL, identity_arguments, selected
from snapshot import encode, snapshot

OUT = Path(__file__).resolve().parents[1] / "out"


def screens(flags, recording=None):
    """The lists as lines of text. The recording is the current values and the peaks."""
    with tempfile.TemporaryDirectory(dir=OUT) as folder:
        args = [OUT / "screens", *flags]
        for name, data in zip(("current", "peaks"), recording or ()):
            path = Path(folder) / name
            path.write_text(data)
            args.append(path)
        return subprocess.check_output(args, encoding="utf-8").splitlines()


def named(profile):
    return f"{'DDE' if profile.signals == DIESEL else 'DME'} / {profile.ecu} {profile.family}"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--log", type=Path)
    identity_arguments(parser)
    args = parser.parse_args()
    recording, engine, source = None, [], "Test values, not from a car"
    if args.log:
        try:
            identity = (args.protocol, args.address, args.variant, args.index)
            profile = selected(args) if any(identity) else None
            with args.log.open(encoding="utf-8-sig", newline="") as stream:
                peaks = {}
                current = snapshot(stream, profile, peaks)
        except (OSError, ValueError, csv.Error) as exc:
            parser.error(str(exc))
        recording = current, encode(peaks)
        source = f"Recorded data, {profile.family} / {profile.ecu}" if profile else "Recorded data, end of the log"
        engine = ["--engine", named(profile)] if profile else []
    for unit, flags in (("Celsius", []), ("Fahrenheit", ["--fahrenheit"])):
        print(f"{source}, {unit}", *screens(flags + engine, recording), "", sep="\n")


if __name__ == "__main__":
    main()
