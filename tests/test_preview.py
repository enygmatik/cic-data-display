from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / ".cic-dev"))
import engines
import preview


def rows(lines, heading):
    """The rows of the list with this heading."""
    at = lines.index(heading + ":") + 1
    end = next((i for i in range(at, len(lines)) if not lines[i].startswith("  ")), len(lines))
    return [line.strip() for line in lines[at:end]]


class PreviewTests(unittest.TestCase):
    def test_every_list_in_both_units(self):
        celsius, fahrenheit = preview.screens([]), preview.screens(["--fahrenheit"])
        headings = [line for line in celsius if not line.startswith("  ")]
        self.assertEqual(headings, [line for line in fahrenheit if not line.startswith("  ")])
        self.assertEqual(rows(celsius, "Engine, diesel"), [
            "Engine data OK", "Coolant: 92 °C", "Oil: 99 °C", "Intake: 42 °C", "Exhaust: 328 °C",
            "Boost: 0.84 bar", "Lambda 1: 1.01", "Rail: 1210 bar"])
        self.assertEqual(rows(fahrenheit, "Engine, diesel")[1], "Coolant: 198 °F")
        self.assertEqual(rows(celsius, "Session peaks, after a drive"), [
            "Coolant: 92 °C", "Oil: 99 °C", "Intake: 42 °C", "Exhaust: 612 °C", "Boost: 0.84 bar",
            "Lambda 1: 1.01", "Rail: 1210 bar", "Reset peaks"])
        self.assertEqual(rows(celsius, "Coolant, all set"), [
            "Maximum: 100 °C", "Minimum: 80 °C", "Back to Alerts"])
        self.assertEqual(rows(fahrenheit, "Coolant, all set")[:2], ["Maximum: 212 °F", "Minimum: 176 °F"])
        self.assertIn("Coolant: 72 °C LOW", rows(celsius, "Engine, below the minimum"))
        self.assertEqual(rows(celsius, "Engine, above the maximum")[0], "! Coolant 101 °C, limit 100 °C")
        after = rows(celsius, "Engine, after confirming the warning")
        self.assertEqual((after[0], after[1]), ("Engine data OK", "Coolant: 101 °C HIGH"))
        self.assertEqual(rows(celsius, "Engine, the engine does not answer")[0], "No answer. Ignition on?")

    def test_recording(self):
        lines = preview.screens([], ("3 92\n", "3 105\n4 95\n"))
        self.assertEqual([line for line in lines if not line.startswith("  ")],
                         ["Engine, recorded:", "Session peaks, recorded:"])
        now, peaks = rows(lines, "Engine, recorded"), rows(lines, "Session peaks, recorded")
        self.assertEqual((now[1], now[2]), ("Coolant: 92 °C", "Oil: --"))
        self.assertEqual((len(peaks), peaks[0], peaks[1]), (8, "Coolant: 105 °C", "Oil: 95 °C"))

    def test_recording_of_a_known_engine(self):
        recording = ("3 92\n18 145\n", "3 105\n")

        def names(protocol, variant, index):
            name = preview.named(engines.lookup(protocol, "12", variant, index))
            lines = preview.screens(["--engine", name], recording)
            return [row.split(":")[0] for row in rows(lines, f"Engine, {name}")[1:]]
        self.assertEqual(preview.named(engines.lookup("UDS", "12", "", "0F13F0")), "DME / MEVD172 N55")
        turbo = ["Coolant", "Oil", "Intake", "Exhaust", "Boost", "Lambda 1", "Ignition"]
        self.assertEqual(names("KWP", "5744", "0010"), ["Coolant", "Oil", "Intake", "Exhaust", "Boost", "Lambda 1", "Rail"])
        self.assertEqual(names("UDS", "", "0F13F0"), turbo)
        self.assertEqual(names("KWP", "3334", "0000"), ["Coolant", "Oil", "Ignition", "Airflow", "Manifold", "Lambda 1", "Fuel supply"])
        self.assertEqual(names("KWP", "3333", "0000"), turbo)
