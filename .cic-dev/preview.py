"""Render the engine readings as offline SVG."""
from html import escape
from math import cos, radians, sin
from pathlib import Path
import subprocess
from sensors import FILLS, ICONS

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "out"


def point(fraction, radius):
    angle = radians(150 + 240 * fraction)
    return f"{radius * cos(angle):.3f} {radius * sin(angle):.3f}"


def sector(start, end):
    return (f"M{point(start, 91)} A91 91 0 0 1 {point(end, 91)} "
            f"L{point(end, 79)} A79 79 0 0 0 {point(start, 79)} Z")


def dial(x, label, unit, value, maximum, minimum=0):
    fraction = max(0, min(1, (value - minimum) / (maximum - minimum)))
    parts = [f'<g transform="translate({x} 127)" role="img" '
             f'aria-label="{escape(label)}: {value:g} {escape(unit)}">']
    for i in range(48):
        start, end = (i + .08) / 48, (i + .92) / 48
        parts.append(f'<path fill="url(#off)" d="{sector(start, end)}"/>')
        if fraction > start:
            parts.append(f'<path fill="url(#lit)" d="{sector(start, min(end, fraction))}"/>')
    for i in range(9):
        pos = i / 8
        angle = 150 + 240 * pos
        parts.append(f'<path transform="rotate({angle})" d="M78 0H93" class="tick"/>')
        if i % 2 == 0:
            number = minimum + (maximum - minimum) * pos
            font = 15 if maximum >= 1000 else 20
            parts.append(f'<text transform="translate({point(pos, 60)})" font-size="{font}" '
                         f'y="{font / 3:g}">{number:g}</text>')
    parts.extend([
        f'<g transform="rotate({150 + 240 * fraction:.3f})" class="marker">',
        '<path stroke="#562126" stroke-width="7" d="M74 0H97"/>',
        '<path stroke="#ffe1d4" stroke-width="4" d="M74 0H97"/></g>',
        f'<text y="7" font-size="22">{escape(unit)}</text>',
        "</g>",
    ])
    return "\n".join(parts)


def screen(content, width):
    return f"""<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {width} 480">
<style>
text {{letter-spacing:-.5px}}
.tick {{stroke:#edf5ff;stroke-width:3.6}}
</style>
<defs>
<linearGradient id="divider">
<stop stop-color="#fb7d2b" stop-opacity="0"/>
<stop offset=".26" stop-color="#f7893b"/>
<stop offset=".5" stop-color="#ffac55"/>
<stop offset=".74" stop-color="#f7893b"/>
<stop offset="1" stop-color="#fb7d2b" stop-opacity="0"/>
</linearGradient>
<linearGradient id="surface" x2="1" y2=".3">
<stop stop-color="#202731"/><stop offset=".57" stop-color="#151b22"/><stop offset="1" stop-color="#0e1217"/>
</linearGradient>
<radialGradient id="lit" gradientUnits="userSpaceOnUse" cx="0" cy="0" r="91">
<stop offset=".86" stop-color="#fdc8cc"/><stop offset=".93" stop-color="#ed949e"/>
<stop offset="1" stop-color="#e8808e"/>
</radialGradient>
<radialGradient id="off" gradientUnits="userSpaceOnUse" cx="0" cy="0" r="91">
<stop offset=".86" stop-color="#101218"/><stop offset=".95" stop-color="#2d2227"/>
<stop offset="1" stop-color="#241b21"/>
</radialGradient>
</defs>
<rect width="{width}" height="480" fill="url(#surface)"/>
<g fill="#dfedfb" font-family="Helvetica Neue, Arial, sans-serif" font-weight="500" text-anchor="middle">
{content}
</g>
</svg>"""


def sensor(name, reading, x, y, width):
    value, unit = map(escape, reading.split())
    solid = f'<path d="{FILLS[name]}" fill="#e3eef7"/>' if name in FILLS else ""
    return f"""<g transform="translate({x} {y})" role="img" aria-label="{name}: {value} {unit}">
<g transform="translate(0 -24)">
<path d="{ICONS[name]}" fill="none" stroke="#e3eef7"
      stroke-width="{3.6 if solid or name == "Exhaust" else 2.8}" stroke-linejoin="round" stroke-linecap="round"/>
{solid}</g>
<text x="{width-77}" y="16" text-anchor="end" font-size="47">{value}</text>
<text x="{width-63}" y="10" text-anchor="start" font-size="28">{unit}</text>
</g>"""


def dashboard(readings):
    boost, unit = readings["Boost"].split()
    gauge = dial(0, "Boost", unit, float(boost), 2)
    parts = [f'<g transform="translate(320 57) scale(1.68)">{gauge}'
             f'<text y="178" font-size="26">{escape(boost)}</text></g>']
    for y in (86, 392):
        for x in (8, 648):
            parts.append(f'<rect x="{x}" y="{y}" width="624" height="3" fill="url(#divider)"/>')
    for name, x, y in (
        ("Exhaust", 174, 44), ("Intake", 814, 44),
        ("Battery", 814, 142), ("Gearbox", 814, 240), ("Engine", 814, 338),
        ("Coolant", 174, 436), ("Oil", 814, 436)
    ):
        parts.append(sensor(name, readings[name], x, y, 292))
    return screen("\n".join(parts), 1280)


def main():
    template = (ROOT / ".cic-dev/preview.html").read_text()
    for suffix, flags in (("", []), ("-f", ["--fahrenheit"])):
        rows = subprocess.check_output([OUT / "test_rows", *flags], encoding="utf-8")
        readings = dict(line.split(": ", 1) for line in rows.splitlines())
        engine = dashboard(readings)
        (OUT / f"engine{suffix}.svg").write_text(engine)
        page = template.replace("<!-- engine -->", engine)
        path = OUT / f"preview{suffix}.html"
        path.write_text(page)
        print(path)


if __name__ == "__main__":
    main()
