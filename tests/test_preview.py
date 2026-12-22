from pathlib import Path
import sys
import unittest
from xml.etree import ElementTree as ET

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / ".cic-dev"))
import preview


class DialTests(unittest.TestCase):
    def test_scale_and_segment_count(self):
        group = ET.fromstring(preview.dial(124, "Boost", "bar", 0.5, 2))
        self.assertEqual([t.text for t in group.findall("text")],
                         ["0", "0.5", "1", "1.5", "2", "bar"])
        self.assertEqual(len(group.findall("path[@class='tick']")), 9)
        self.assertEqual(len(group.findall("path[@fill='url(#lit)']")), 12)
        self.assertEqual(group.find("g[@class='marker']").get("transform"), "rotate(210.000)")

    def test_clamp_offset_and_midpoint(self):
        for value, angle in [(30, 150), (60, 150), (100, 270), (140, 390), (150, 390)]:
            with self.subTest(value=value):
                group = ET.fromstring(preview.dial(0, "Coolant", "°C", value, 140, 60))
                self.assertEqual(group.find("g[@class='marker']").get("transform"),
                                 f"rotate({angle:.3f})")


class DashboardTests(unittest.TestCase):
    def test_car_unit_fixtures(self):
        import subprocess
        labels = []
        for args in ([], ["--fahrenheit"]):
            rows = subprocess.check_output([preview.OUT / "test_rows", *args], text=True)
            values = dict(line.split(": ", 1) for line in rows.splitlines())
            svg = ET.fromstring(preview.dashboard(values))
            self.assertEqual(svg.get("viewBox"), "0 0 1280 480")
            self.assertEqual(len(svg.findall(".//*[@class='marker']")), 1)
            descriptions = [node.get("aria-label") for node in svg.iter() if node.get("role") == "img"]
            self.assertEqual(len(descriptions), 8)
            self.assertEqual([d.split(":")[0] for d in descriptions[-5:]],
                             ["Battery", "Gearbox", "Engine", "Coolant", "Oil"])
            bottom = [node.get("aria-label").split(":")[0] for node in svg.iter()
                      if node.get("transform", "").endswith(" 436)")]
            self.assertEqual(bottom, ["Coolant", "Oil"])
            self.assertEqual(descriptions.count("Engine: 2450 RPM"), 1)
            self.assertEqual(descriptions[0], "Boost: 0.84 bar")
            self.assertEqual(set(descriptions), set(rows.splitlines()))
            visible = [t.text for t in svg.findall(".//{*}text")]
            self.assertFalse(set(values).intersection(visible))
            self.assertEqual(visible.count("2450"), 1)
            self.assertIn("0.84", visible)
            labels.append(set(descriptions))
        self.assertEqual(labels[0] - labels[1],
                         {"Exhaust: 328 °C", "Intake: 42 °C", "Gearbox: 78 °C", "Coolant: 92 °C", "Oil: 99 °C"})
        self.assertEqual(labels[1] - labels[0],
                         {"Exhaust: 622 °F", "Intake: 108 °F", "Gearbox: 172 °F", "Coolant: 198 °F", "Oil: 210 °F"})
