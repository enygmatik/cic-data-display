"""Generate an offline layout study using the host callback output."""
from html import escape
from pathlib import Path
import subprocess

root = Path(__file__).resolve().parents[1]
out = root / "out"
readings = subprocess.check_output([out / "test_rows"], encoding="utf-8").splitlines()
items = []
for line in readings:
    label, value = map(escape, line.split(": ", 1))
    items.append(f"<li><span>{label}</span><strong>{value}</strong></li>")
page = (root / ".cic-dev/preview.html").read_text()
path = out / "preview.html"
path.write_text(page.replace("<!-- readings -->", "\n".join(items)))
print(path)
