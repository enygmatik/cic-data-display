from io import StringIO
from pathlib import Path
import subprocess
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / ".cic-dev"))
import preview
from snapshot import CATALOG, SIGNALS, encode, snapshot
from engines import lookup, PROFILES

HEADER = "time_ms,signal,value,unit,source,quality\n"


MAIN = ("Exhaust", "Intake", "Boost", "Engine", "Coolant", "Oil")


def formatted(data, *flags):
    output = subprocess.check_output([preview.OUT / "frame", *flags], text=True, input=data)
    return dict(line.split(": ", 1) for line in output.splitlines())


def render(log, *flags, profile=None):
    return formatted(snapshot(StringIO(HEADER + log), profile), *flags)


class SnapshotTests(unittest.TestCase):
    def test_end_to_end_recorded_units(self):
        log = """0,0,1850,rpm,ecu,1
0,1,80,C,ecu,1
0,2,101,°C,ecu,1
0,9,-12,C,ecu,1
0,12,450,C,ecu,1
0,32,845,hPa,derived,1
20,0,1900,rpm,ecu,1
"""
        values = render(log)
        self.assertEqual({name: values[name] for name in MAIN}, {
            "Engine": "1900 RPM", "Boost": "0.85 bar", "Coolant": "80 °C",
            "Exhaust": "450 °C", "Intake": "-12 °C", "Oil": "101 °C",
        })
        self.assertEqual(render(log, "--fahrenheit")["Intake"], "10 °F")

    def test_invalid_expired_and_absolute_values_never_replace_missing_data(self):
        values = render("""0,0,1500,rpm,ecu,1
100,32,650,hPa,derived,1
110,32,,hPa,derived,0
2500,3,1700,hPa,ecu,1
2500,6,1800,hPa,ecu,1
""")
        self.assertEqual({values[name] for name in MAIN}, {"--"})

    def test_zero_and_small_boost_are_valid(self):
        for pressure, expected in [(0, "0.00"), (10, "0.01"), (-120, "-0.12"), (1500, "1.50")]:
            values = render(f"0,32,{pressure},mbar,derived,1\n0,0,0,rpm,ecu,1\n")
            self.assertEqual(values["Boost"], expected + " bar")
            self.assertEqual(values["Engine"], "0 RPM")

    def test_relative_boost_units_and_inputs(self):
        pressures = "0,4,990,hPa,ecu,1\n100,3,1880,hPa,ecu,1\n"
        self.assertEqual(render(pressures)["Boost"], "0.89 bar")
        self.assertEqual(render(pressures + "100,32,0.72,bar,derived,1\n")["Boost"], "0.72 bar")
        self.assertEqual(render(pressures.replace("990,hPa,ecu", "990,hPa,other"))["Boost"], "--")
        self.assertEqual(render(pressures.replace("100,3", "5001,3"))["Boost"], "--")
        self.assertEqual(render("0,3,1780,hPa,ecu,1\n")["Boost"], "--")

    def test_temperatures_outlast_fast_readings(self):
        data = render("0,0,880,rpm,s,1\n0,1,83,C,s,1\n3000,9,30,C,s,1\n")
        self.assertEqual(data["Engine"], "--")
        self.assertEqual(data["Coolant"], "83 °C")

    def test_reject_wrong_units_and_broken_sessions(self):
        for log in ("", "0,1,32,F,s,1", "0,32,5,bar,s,1", "0,0,nan,rpm,s,1", "0,31,3,hPa,s,1",
                    "2,1,82,C,s,1\n1,1,80,C,s,1", "0,1,40"):
            with self.subTest(log=log), self.assertRaises(ValueError):
                render(log)

    def test_all_signals_are_formatted(self):
        self.assertEqual(set(SIGNALS), set(range(34)))
        self.assertEqual(list(formatted("")), [s.name for s in CATALOG])

    def test_history_and_expiry(self):
        peaks = {}
        data = snapshot(StringIO(HEADER + """0,0,2000,rpm,s,1
0,5,300,Nm,s,1
0,13,400,C,s,1
0,20,-0.35,mg/ciclo,s,1
0,34,21.4,hPa,s,1
0,35,19.2,hPa,s,1
2100,0,1200,rpm,s,1
2100,31,4.55,bar,s,1
2100,27,1.01,,s,1
"""), peaks=peaks)
        current = formatted(data, "--fahrenheit")
        highest = formatted(encode(peaks))
        self.assertEqual(highest["Power"], "62.8 kW")
        self.assertEqual(highest["Cylinder 1"], "-0.35 mg/cyc")
        self.assertEqual(current["Cylinder 1"], "--")
        self.assertEqual(current["Power"], "--")
        self.assertEqual(current["Fuel supply"], "4.55 bar")
        self.assertEqual(current["Lambda 1"], "1.01")
        self.assertEqual(current["DPF inlet"], "752 °F")

    def test_unpaired_power(self):
        for torque in ("201,5,300,Nm,s,1", "0,5,300,Nm,b,1"):
            self.assertEqual(render("0,0,2000,rpm,s,1\n" + torque)["Power"], "--")


class EngineTests(unittest.TestCase):
    def test_controller_identity(self):
        def candidate(*identity):
            match = lookup(*identity)
            return match.ecu if match else None

        for index in ["0010", "0011", "0012", "0020", "0030"]:
            self.assertEqual(candidate("KWP", "12", "4c53", index), "D62M57B0")
        self.assertEqual(candidate("KWP", "12", "4C53", "0050"), "D62M57A0")
        self.assertEqual(candidate("KWP", "12", "4C52", "0060"), "D60M57A0")
        self.assertIsNone(candidate("KWP", "12", "4C52", "0050"))
        self.assertIsNone(candidate("KWP", "18", "4C53", "0012"))
        self.assertIsNone(candidate("UDS", "12", "4C53", "0012"))
        with self.assertRaises(ValueError):
            candidate("KWP", "12", "4C53", "12")

    def test_catalog_roundtrip(self):
        for key, profile in PROFILES.items():
            with self.subTest(key=key):
                self.assertEqual(lookup(*key), profile)
                self.assertIn(0, profile.signals)
                self.assertTrue(profile.signals <= {0, 1, 2, 9, 12, 32})

    def test_protocol_and_index_disambiguate(self):
        self.assertEqual(lookup("uds", "12", "", "0f17b4").family, "N47")
        self.assertEqual(lookup("UDS", "12", "", "0F17B0").family, "N57")
        self.assertEqual(lookup("KWP", "12", "5744", "0030").family, "M57TUE2US")
        self.assertEqual(lookup("KWP", "12", "4D56", "0001").ecu, "MEVD17KW")
        self.assertEqual(lookup("KWP", "12", "4D56", "0002").ecu, "MEVD176K")
        self.assertIsNone(lookup("UDS", "12", "4D56", "0F13F0"))
        self.assertIsNone(lookup("UDS", "13", "", "0F13F0"))
        self.assertIsNone(lookup("UDS", "12", "", "0F13FF"))

    def test_recorded_values_are_filtered_by_profile(self):
        log = """0,0,1850,rpm,ecu,1
0,1,80,C,ecu,1
0,12,450,C,ecu,1
0,32,850,hPa,derived,1
"""
        for profile, coolant, exhaust, boost in [
            (lookup("KWP", "12", "5742", "0010"), "80 °C", "450 °C", "0.85 bar"),
            (lookup("UDS", "12", "", "0F13F0"), "80 °C", "--", "0.85 bar"),
            (lookup("KWP", "12", "3333", "0000"), "80 °C", "--", "--"),
            (lookup("KWP", "12", "4A5A", "0000"), "--", "--", "--"),
        ]:
            with self.subTest(profile=profile):
                self.assertIsNotNone(profile)
                result = render(log, profile=profile)
                self.assertEqual(result["Engine"], "1850 RPM")
                self.assertEqual(result["Coolant"], coolant)
                self.assertEqual(result["Exhaust"], exhaust)
                self.assertEqual(result["Boost"], boost)
