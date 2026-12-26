from pathlib import Path
import struct
import sys
import unittest
import zlib

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / ".cic-dev"))
import engines
import preview


def decode(image):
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
        (celsius, rows), (fahrenheit, warm) = preview.screens([]), preview.screens(["--fahrenheit"])
        captions = [caption for caption, _ in celsius]
        self.assertEqual(captions, [caption for caption, _ in fahrenheit])
        self.assertEqual(rows[:9], [
            "Dashboards, diesel:", "  Engine data OK", "  Boost: 0.84 bar", "  Exhaust: 328 °C", "  Coolant: 92 °C",
            "  Intake: 42 °C", "  Lambda 1: 1.01", "  Rail: 1210 bar", "  Oil: 99 °C"])
        self.assertEqual(warm[4], "  Coolant: 198 °F")
        for part in ("Coolant: 72 °C LOW", "! Coolant 101 °C, limit 100 °C", "Coolant: 101 °C HIGH", "No answer. Ignition on?"):
            self.assertIn("  " + part, rows)
        after = rows.index("Dashboards, after confirming the warning:")
        self.assertEqual((rows[after + 1], rows[after + 4]), ("  Engine data OK", "  Coolant: 101 °C HIGH"))
        self.assertEqual(len(set(captions)), len(captions))
        for part in ("Session peaks", "Options", "Alert setup", "warning"):
            self.assertTrue(any(part in caption for caption in captions), part)
        size, pixels = decode(celsius[0][1])
        self.assertEqual(size, (1280, 480))
        self.assertNotEqual(pixels, decode(fahrenheit[0][1])[1])

    def test_recording(self):
        shots, rows = preview.screens([], ("3 92\n", "3 105\n4 95\n"))
        self.assertEqual([caption for caption, _ in shots], ["Session peaks: Engine"])
        self.assertEqual((rows[4], rows[8]), ("  Coolant: 92 °C", "  Oil: --"))
        again, same = preview.screens([], ("3 92\n", "3 105\n4 96\n"))
        self.assertEqual(rows, same)
        self.assertNotEqual(shots[0][1], again[0][1])

    def test_recording_of_a_known_engine(self):
        recording = ("3 92\n18 145\n", "3 105\n")

        def rows(protocol, variant, index):
            profile = engines.lookup(protocol, "12", variant, index)
            return [row.split(":")[0].strip() for row in preview.screens(["--engine", preview.named(profile)], recording)[1]]
        self.assertEqual(preview.named(engines.lookup("UDS", "12", "", "0F13F0")), "DME / MEVD172 N55")
        turbo = ["Boost", "Exhaust", "Coolant", "Intake", "Lambda 1", "Ignition", "Oil"]
        self.assertEqual(rows("KWP", "5744", "0010")[2:], ["Boost", "Exhaust", "Coolant", "Intake", "Lambda 1", "Rail", "Oil"])
        self.assertEqual(rows("UDS", "", "0F13F0")[2:], turbo)
        self.assertEqual(rows("KWP", "3334", "0000")[2:], ["Ignition", "Airflow", "Coolant", "Manifold", "Lambda 1", "Fuel supply", "Oil"])
        self.assertEqual(rows("KWP", "3333", "0000")[2:], turbo)

    def test_malformed_image(self):
        with self.assertRaises(ValueError):
            preview.png(b"P6 2 2 255\nshort")
