from pathlib import Path
import struct
import sys
import unittest
import zlib

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / ".cic-dev"))
import preview


def decode(image):
    """Rows of raw RGB from the generator's unfiltered PNG."""
    at, data, size = 8, b"", None
    while at < len(image):
        length, kind = struct.unpack_from(">I4s", image, at)
        body = image[at + 8:at + 8 + length]
        if kind == b"IHDR":
            size = struct.unpack_from(">II", body)
        elif kind == b"IDAT":
            data += body
        at += 12 + length
    raw, stride = zlib.decompress(data), size[0] * 3 + 1
    return size, [raw[i + 1:i + stride] for i in range(0, len(raw), stride)]


class PreviewTests(unittest.TestCase):
    def test_tour_in_both_units(self):
        celsius, fahrenheit = preview.screens([]), preview.screens(["--fahrenheit"])
        captions = [caption for caption, _ in celsius]
        self.assertEqual(captions, [caption for caption, _ in fahrenheit])
        self.assertEqual(captions[0], "Dash: Engine")
        self.assertEqual(len(set(captions)), len(captions))
        for part in ("moves the frame", "sensors for the framed place", "next eight rows", "emptied place",
                     "short list", "dial with Engine", "Session peaks", "Options", "Alert setup", "minimum", "warning"):
            self.assertTrue(any(part in caption for caption in captions), part)
        shots = dict(celsius)
        for part, color in (("Below", (0x2a, 0x74, 0xd8)), ("After OK", (0xc4, 0x28, 0x1a))):
            image = next(shots[c] for c in captions if c.startswith(part))
            self.assertEqual(tuple(decode(image)[1][415][750:753]), color, part)
        size, rows = decode(celsius[0][1])
        self.assertEqual(size, (1280, 480))
        other = decode(fahrenheit[0][1])[1]
        changed = {y for y in range(480) if rows[y] != other[y]}
        self.assertTrue(changed)
        dial_top_and_rpm_rows = range(100, 200)
        self.assertFalse(changed.intersection(dial_top_and_rpm_rows))

    def test_recording(self):
        shots = preview.screens([], ("3 1200\n", "3 4000\n6 95\n"))
        self.assertEqual(len(shots), 6)
        self.assertNotEqual(shots[0][1], shots[3][1])
        again = preview.screens([], ("3 1200\n", "3 4000\n6 96\n"))
        self.assertEqual(shots[0][1], again[0][1])      # maxima never reach the live page
        self.assertNotEqual(shots[3][1], again[3][1])

    def test_malformed_image(self):
        with self.assertRaises(ValueError):
            preview.png(b"P6 2 2 255\nshort")
