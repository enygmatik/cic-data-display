from pathlib import Path
import subprocess
import unittest

SCREENS = Path(__file__).resolve().parents[1] / "out/screens"


def screens(*flags):
    return subprocess.check_output([SCREENS, *flags], encoding="utf-8").splitlines()


def rows(lines, heading):
    """The rows of the list with this heading."""
    at = lines.index(heading + ":") + 1
    end = next((i for i in range(at, len(lines)) if not lines[i].startswith("  ")), len(lines))
    return [line.strip() for line in lines[at:end]]


class PreviewTests(unittest.TestCase):
    def test_every_list_in_both_units(self):
        celsius, fahrenheit = screens(), screens("--fahrenheit")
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
