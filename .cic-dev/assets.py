"""Regenerate src/assets.h: sensor icons and two open fonts as plain outlines.

Needs fontTools. Fonts are pinned; both use the SIL Open Font License (licenses/).
  python3 .cic-dev/assets.py PT_Sans-Web-Regular.ttf 'Arimo[wght].ttf'
"""
import hashlib
from math import atan2, ceil, cos, hypot, pi, radians, sin, sqrt
from pathlib import Path
import re
import sys

from sensors import FILLS, ICONS
from snapshot import CATALOG

# google/fonts ofl/ptsans at 8b3f056a2e9e6099dbc5d2dbb6c8209662178525, ofl/arimo at 903d46673260c1f4c7f7ef67f5190fb03eab5042
PINS = ("9cc831490532009bae2b3ce0d39c62adfc889060beb421593bfd9d2396d0f10a",
        "e43898b143ec826ac8cb4034816458a7047fbe0836558de2a1f8c6223ae3e0ca")
CHARS = [chr(c) for c in range(32, 127)] + ["°"]
ARGS = dict(M=2, L=2, H=1, V=1, C=6, Q=4, T=2, A=7, Z=0)


def arc(p, rx, ry, turn, large, sweep, q):
    """SVG endpoint arc as points. Every icon arc is unrotated."""
    assert not turn
    dx, dy = (p[0] - q[0]) / 2, (p[1] - q[1]) / 2
    grow = max(1, sqrt((dx / rx) ** 2 + (dy / ry) ** 2))
    rx, ry = rx * grow, ry * grow
    k = max(0, (rx * ry) ** 2 / ((rx * dy) ** 2 + (ry * dx) ** 2) - 1) ** .5
    k *= -1 if large == sweep else 1
    cx, cy = k * rx * dy / ry, -k * ry * dx / rx
    a = atan2((dy - cy) / ry, (dx - cx) / rx)
    d = atan2((-dy - cy) / ry, (-dx - cx) / rx) - a
    if sweep and d < 0:
        d += 2 * pi
    if not sweep and d > 0:
        d -= 2 * pi
    x, y, n = cx + (p[0] + q[0]) / 2, cy + (p[1] + q[1]) / 2, max(3, ceil(abs(d) * 4))
    return [(x + rx * cos(a + d * i / n), y + ry * sin(a + d * i / n)) for i in range(1, n)] + [q]


def curve(points, n=7):
    out = []
    for i in range(1, n + 1):
        level, t = points, i / n
        while len(level) > 1:
            level = [(a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t) for a, b in zip(level, level[1:])]
        out.append(level[0])
    return out


def outline(path):
    """Flatten an SVG path to a list of (closed, points)."""
    shapes, pos, start, control, command = [], (0, 0), (0, 0), None, None
    tokens = re.findall(r"[A-Za-z]|-?(?:\d+\.?\d*|\.\d+)", path)
    while tokens:
        if tokens[0].isalpha():
            command = tokens.pop(0)
        kind, base = command.upper(), pos if command.islower() else (0, 0)
        v = [float(tokens.pop(0)) for _ in range(ARGS[kind])]
        if kind == "Z":
            shapes[-1][0] = 1
            pos = start
            continue
        if kind == "H":
            end = (base[0] + v[0], pos[1])
        elif kind == "V":
            end = (pos[0], base[1] + v[0])
        else:
            end = (base[0] + v[-2], base[1] + v[-1])
        if kind == "M":
            shapes.append([0, [end]])
            start = end
            command = "l" if command == "m" else "L"
        else:
            if len(shapes[-1][1]) > 1 and shapes[-1][0]:
                shapes.append([0, [pos]])
            line = shapes[-1][1]
            if kind in "QT":
                mid = (base[0] + v[0], base[1] + v[1]) if kind == "Q" else (
                    (2 * pos[0] - control[0], 2 * pos[1] - control[1]) if control else pos)
                line += curve([pos, mid, end])
                control = mid
            elif kind == "C":
                line += curve([pos, (base[0] + v[0], base[1] + v[1]), (base[0] + v[2], base[1] + v[3]), end])
            elif kind == "A":
                line += arc(pos, *v[:5], end)
            else:
                line.append(end)
        if kind not in "QT":
            control = None
        pos = end
    return shapes


def glyphs(path, weight=None):
    from fontTools.pens.recordingPen import DecomposingRecordingPen
    from fontTools.ttLib import TTFont
    from fontTools.varLib.instancer import instantiateVariableFont
    font = TTFont(path)
    if weight:
        font = instantiateVariableFont(font, {"wght": weight})
    names, table, scale = font.getBestCmap(), font.getGlyphSet(), 1000 / font["head"].unitsPerEm
    for char in CHARS:
        name = names[ord(char)]
        pen = DecomposingRecordingPen(table)
        table[name].draw(pen)
        shapes = []
        for op, pts in pen.value:
            if op == "moveTo":
                shapes.append([1, [pts[0]]])
            elif op == "lineTo":
                shapes[-1][1].append(pts[0])
            elif op == "qCurveTo":
                assert pts[-1] is not None
                pos, controls = shapes[-1][1][-1], pts[:-1]
                for i, c in enumerate(controls):
                    last = i == len(controls) - 1
                    end = pts[-1] if last else ((c[0] + controls[i+1][0]) / 2, (c[1] + controls[i+1][1]) / 2)
                    n = max(2, min(6, ceil(hypot(end[0] - pos[0], end[1] - pos[1]) * scale / 60)))
                    shapes[-1][1] += curve([pos, c, end], n)
                    pos = end
        yield table[name].width * scale, [
            (closed, [(x * scale, -y * scale) for x, y in line]) for closed, line in shapes]


def main():
    fonts = sys.argv[1:]
    for path, pin in zip(fonts, PINS, strict=True):
        if hashlib.sha256(Path(path).read_bytes()).hexdigest() != pin:
            raise SystemExit(f"Unexpected font: {path}")
    points, lines = [], []

    def add(shapes):
        first = len(lines)
        for closed, line in shapes:
            lines.append((len(points), len(line), closed))
            points.extend((round(x), round(y)) for x, y in line)
        return first, len(lines) - first

    icons = []
    for s in CATALOG:
        both = [add([(c, [(x * 20, y * 20) for x, y in p]) for c, p in outline(source)])
                for source in (ICONS[s.name], FILLS.get(s.name, ""))]
        icons.append((*both[0], *both[1]))
    tables = [[(round(width), *add(shapes)) for width, shapes in glyphs(path, weight)]
              for path, weight in zip(fonts, (None, 600))]

    def rows(items):
        text = [("{" + ",".join(map(str, i)) + "}") for i in items]
        return ",\n".join(",".join(text[i:i+10]) for i in range(0, len(text), 10))

    (Path(__file__).resolve().parents[1] / "src/assets.h").write_text(f"""/* Generated by .cic-dev/assets.py. Do not edit.
 * Outlines derived from PT Sans and Arimo, SIL Open Font License. See licenses/. */
static const short points[][2] = {{
{rows(points)}
}};
static const struct {{ unsigned short first, count, closed; }} lines[] = {{
{rows(lines)}
}};
/* Icon units are 1/20 pixel around a 48 pixel box: stroke lines, then solid lines. */
static const struct {{ unsigned short stroke, strokes, solid, solids; }} icons[] = {{
{rows(icons)}
}};
/* Font units are 1/1000 em. ASCII 32 to 126, then the degree sign. */
static const struct {{ unsigned short width, first, count; }} fonts[2][{len(CHARS)}] = {{
{{{rows(tables[0])}}},
{{{rows(tables[1])}}}
}};
""")
    print(len(points), "points", len(lines), "lines")


if __name__ == "__main__":
    main()
