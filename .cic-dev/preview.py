"""Show screens drawn by the firmware renderer in a self-contained page."""
import argparse
import base64
import csv
from html import escape
import json
from pathlib import Path
import struct
import subprocess
import tempfile
import zlib

from engines import DIESEL, identity_arguments, selected
from snapshot import encode, snapshot

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "out"


def png(ppm):
    """Lossless PNG from a binary PPM, standard library only."""
    header, pixels = ppm.split(b"\n", 1)
    magic, width, height, depth = header.split()
    width, height = int(width), int(height)
    if magic != b"P6" or depth != b"255" or len(pixels) != width * height * 3:
        raise ValueError("unexpected image")
    stride = width * 3
    rows = b"".join(b"\0" + pixels[i:i + stride] for i in range(0, len(pixels), stride))

    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(rows, 6)) + chunk(b"IEND", b""))


def screens(flags, recording=None):
    """Return (caption, PNG) pairs. recording holds encoded current values and maxima."""
    with tempfile.TemporaryDirectory(dir=OUT) as folder:
        args = [OUT / "screens", *flags, folder]
        for name, data in zip(("current", "peaks"), recording or ()):
            path = Path(folder) / name
            path.write_text(data)
            args.append(path)
        lines = subprocess.check_output(args, encoding="utf-8").splitlines()
        return [(caption, png((Path(folder) / name).read_bytes()))
                for name, caption in (line.split("\t") for line in lines)]


def named(profile):
    """The engine as the reader names it. The app chooses the pages from this text."""
    return f"{'DDE' if profile.signals == DIESEL else 'DME'} / {profile.ecu} {profile.family}"


def formatted(data, flags):
    rows = subprocess.check_output([OUT / "frame", "--all", *flags], input=data, encoding="utf-8")
    return dict(line.split(": ", 1) for line in rows.splitlines())


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--log", type=Path)
    identity_arguments(parser)
    args = parser.parse_args()
    recording, prefix, source = None, "preview", "Screen check · Test values, not from a car"
    engine = []
    if args.log:
        try:
            identity = (args.protocol, args.address, args.variant, args.index)
            profile = selected(args) if any(identity) else None
            with args.log.open(encoding="utf-8-sig", newline="") as stream:
                peaks = {}
                current = snapshot(stream, profile, peaks)
        except (OSError, ValueError, csv.Error) as exc:
            parser.error(str(exc))
        recording, prefix = (current, encode(peaks)), "snapshot"
        source = f"Recorded data · {profile.family} / {profile.ecu}" if profile else "Recorded data · End of log"
        engine = ["--engine", named(profile)] if profile else []
    template = (ROOT / ".cic-dev/preview.html").read_text()
    for suffix, flags in (("", []), ("-f", ["--fahrenheit"])):
        data = [dict(caption=caption, image="data:image/png;base64," + base64.b64encode(image).decode())
                for caption, image in screens(flags + engine, recording)]
        path = OUT / f"{prefix}{suffix}.html"
        path.write_text(template.replace("<!-- source -->", escape(source))
                        .replace("/*DATA*/", json.dumps(data).replace("<", "\\u003c")))
        print(path)


if __name__ == "__main__":
    main()
