from io import StringIO
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / ".cic-dev"))
import preview
from snapshot import CATALOG, SIGNALS, encode, snapshot

HEADER = "time_ms,signal,value,unit,source,quality\n"


class Dashboards(unittest.TestCase):
    def test_all_signals_are_formatted(self):
        self.assertEqual(set(SIGNALS), set(range(34)))
        values = preview.formatted("", [])
        self.assertEqual(list(values), [s.name for s in CATALOG])
        self.assertEqual([sum(s.page == p for s in CATALOG) for p in range(3)], [6, 10, 18])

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
        current = preview.formatted(data, ["--fahrenheit"])
        highest = preview.formatted(encode(peaks), [])
        self.assertEqual(highest["Power"], "62.8 kW")
        self.assertEqual(highest["Cylinder 1"], "-0.35 mg/cyc")
        self.assertEqual(current["Cylinder 1"], "--")
        self.assertEqual(current["Power"], "--")
        self.assertFalse({"Filtered delta", "Raw delta", "Battery", "Gearbox"} & set(current))     # signals the app cannot receive
        self.assertEqual(current["Fuel supply"], "4.55 bar")
        self.assertEqual(current["Lambda 1"], "1.01")
        self.assertEqual(current["DPF inlet"], "752 °F")

    def test_unpaired_power_and_invalid_units(self):
        for torque in ("201,5,300,Nm,s,1", "0,5,300,Nm,b,1"):
            data = snapshot(StringIO(HEADER + "0,0,2000,rpm,s,1\n" + torque))
            self.assertEqual(preview.formatted(data, [])["Power"], "--")
        with self.assertRaises(ValueError):
            snapshot(StringIO(HEADER + "0,31,3,hPa,s,1"))
