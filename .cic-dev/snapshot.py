"""Extract a single end-of-log snapshot from a recorded CSV."""
import csv
from decimal import Decimal, ROUND_HALF_UP

from pathlib import Path
from typing import NamedTuple


class Signal(NamedTuple):
    name: str
    wire: int
    page: int
    unit: str
    decimals: int
    low: int
    high: int
    lifetime: int


def definitions():
    for line in (Path(__file__).resolve().parents[1] / "src/signals.def").read_text().splitlines():
        if line.startswith("S("):
            _, name, wire, page, unit, digits, low, high, ttl = next(
                csv.reader([line[2:-1]], skipinitialspace=True))
            yield Signal(name, int(wire), int(page), unit, int(digits), int(low), int(high), int(ttl))


CATALOG = list(definitions())
SIGNALS = {item.wire: index for index, item in enumerate(CATALOG) if item.wire >= 0}
COLUMNS = ["time_ms", "signal", "value", "unit", "source", "quality"]


def normalize(signal, value, unit):
    spec = CATALOG[SIGNALS[signal]]
    unit = unit.strip().lower()
    if signal == 32 and unit == "bar":
        pass
    elif signal in (3, 4, 6, 14, 32, 34, 35):
        if unit not in ("hpa", "mbar"):
            raise ValueError("expected pressure in hPa or mbar, or relative boost in bar")
        if signal == 32:
            value /= 1000
    elif signal == 0:
        if unit not in ("rpm", "1/min", "u/min"):
            raise ValueError("invalid RPM unit")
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
            if signal not in SIGNALS or (profile and output in (0, 1, 2, 9, 12, 32) and output not in profile.signals):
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
    result = {}
    for a, b, key in ((3, 4, 32), (0, 5, 33)):
        if a not in values or b not in values:
            continue
        t, x, source = values[a]
        u, y, other = values[b]
        if not source or source != other or now - t > 2000:
            continue
        if key == 32 and now - u <= 5000 and -1000 <= x - y <= 4000:
            result[key] = (t, (x - y) / 1000, source)
        if key == 33 and abs(t - u) <= 200 and now - u <= 2000:
            power = x * y * Decimal("0.00010471975511966")
            if -200 <= power <= 600:
                result[key] = (t, power, source)
    return result
