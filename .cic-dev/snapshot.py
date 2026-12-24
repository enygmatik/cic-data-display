import csv
from decimal import Decimal, ROUND_HALF_UP

from pathlib import Path
from typing import NamedTuple

from engines import NAMES


class Signal(NamedTuple):
    name: str
    wire: int
    unit: str
    decimals: int
    low: int
    high: int
    lifetime: int


def definitions():
    for line in (Path(__file__).resolve().parents[1] / "src/core/signals.def").read_text().splitlines():
        if line.startswith("S("):
            _, name, wire, unit, digits, low, high, ttl = next(
                csv.reader([line[2:-1]], skipinitialspace=True))
            yield Signal(name, int(wire), unit, int(digits), int(low), int(high), int(ttl))


CATALOG = list(definitions())
SIGNALS = {item.wire: index for index, item in enumerate(CATALOG)}
COLUMNS = ["time_ms", "signal", "value", "unit", "source", "quality"]


def normalize(signal, value, unit):
    spec = CATALOG[SIGNALS[signal]]
    unit = unit.strip().lower()
    if signal == 32 and unit == "bar":
        pass
    elif signal in (3, 4, 6, 14, 32):
        if unit not in ("hpa", "mbar"):
            raise ValueError("expected pressure in hPa or mbar, or relative boost in bar")
        if signal == 32:
            value /= 1000
    elif spec.unit != "°C":
        expected = {"mg/cyc": ("mg/cyc", "mg/ciclo"), "°": ("deg", "°")}
        if unit not in expected.get(spec.unit, (spec.unit.lower(),)):
            raise ValueError(f"invalid unit for {spec.name}")
    elif unit not in ("c", "°c"):
        raise ValueError("temperature inputs must be Celsius")
    low, high = spec.low, spec.high
    if not low <= value <= high:
        raise ValueError(f"out-of-range signal {signal}")
    return value


def rounded(value):
    return int(value.to_integral_value(rounding=ROUND_HALF_UP))


def snapshot(stream, profile=None, peaks=None):
    reader = csv.reader(stream, strict=True)
    if next(reader, None) != COLUMNS:
        raise ValueError("unexpected CSV header, see docs/vehicle-data.md")
    latest = {}

    def record(signal, value):
        if peaks is not None:
            peaks[signal] = max(value, peaks.get(signal, value))
    end = -1
    for row in reader:
        if not row:
            continue
        try:
            time, signal, raw, unit, source, quality = row
            time, signal = int(time), int(signal)
            if time < 0 or time < end:
                raise ValueError("expected one session in timestamp order")
            end = time
            output = 32 if signal in (3, 4) else signal
            if signal not in SIGNALS or (profile and output in NAMES and output not in profile.signals):
                continue
            if not raw.strip() or int(quality) <= 0:
                latest.pop(signal, None)
                continue
            value = Decimal(raw)
            if not value.is_finite() or abs(value) > 100000:
                raise ValueError("invalid sensor value")
            value = normalize(signal, value, unit)
            latest[signal] = (time, value, source)
            record(signal, value)
            for key, calculated in derived(latest, time).items():
                if key not in latest or time - latest[key][0] > 2000:
                    record(key, calculated[1])
        except (ValueError, ArithmeticError) as error:
            raise ValueError(f"CSV line {reader.line_num}: {error}") from error
    if end < 0:
        raise ValueError("empty session")
    fresh = {k: v for k, v in latest.items() if end - v[0] <= CATALOG[SIGNALS[k]].lifetime}
    for key, calculated in derived(fresh, end).items():
        fresh.setdefault(key, calculated)
    return encode({k: v[1] for k, v in fresh.items()})


def encode(values):
    return "".join(f"{SIGNALS[k]} {rounded(v * 10 ** CATALOG[SIGNALS[k]].decimals)}\n"
                   for k, v in values.items())


def derived(values, now):
    if 3 not in values or 4 not in values:
        return {}
    t, x, source = values[3]
    u, y, other = values[4]
    if not source or source != other or now - t > 2000 or now - u > 5000 or not -1000 <= x - y <= 4000:
        return {}
    return {32: (t, (x - y) / 1000, source)}
