"""The layers of src/ and what each may include. docs/architecture.md describes them."""
from pathlib import Path
import re
from tempfile import TemporaryDirectory
import unittest

SRC = Path(__file__).resolve().parents[1] / "src"
SDK = ("cicfw/", "n57/")
ANY = None      # every system header that is not from an SDK
# folder: (project folders, system headers, SDK headers)
LAYERS = {
    "core": (("core",), {"stdint.h", "stddef.h"}, ()),
    "drawing": (("core", "drawing"), {"math.h", "stdlib.h", "string.h", "stdint.h", "stddef.h"}, ()),
    "ports": (("core",), {"stdint.h", "stddef.h", "sys/types.h"}, ()),
    "adapters/os": (("adapters/os",), ANY, ()),
    "adapters/cfw": (("core", "ports", "adapters/os", "adapters/cfw"), ANY, ("cicfw/module.h",)),
    "adapters/reader": (("core", "ports", "adapters/os", "adapters/reader"), ANY, ("n57/core.h",)),
    "adapters/renderer": (("core", "drawing", "ports", "adapters/renderer"), ANY, ("cicfw/gfx.h",)),
}
INCLUDE = re.compile(r'^\s*#\s*include\s*([<"])([^>"]+)[>"]', re.M)


def violations(root):
    found = []
    for path in sorted(p for p in root.rglob("*") if p.suffix in (".c", ".h", ".def")):
        name = path.relative_to(root).as_posix()
        folder = path.parent.relative_to(root).as_posix()
        if folder not in LAYERS:
            found.append(f"{name}: not in the folder of a layer")
            continue
        folders, system, sdk = LAYERS[folder]
        text = path.read_text()
        for match in INCLUDE.finditer(text):
            bracket, header = match.groups()
            if bracket == '"':
                allowed = header.rsplit("/", 1)[0] in folders and (root / header).is_file()
            elif (root / header).is_file():
                allowed = False     # a project file is included in quotes, where its folder is checked
            elif header.startswith(SDK):
                allowed = header in sdk
            else:
                allowed = system is ANY or header in system
            if not allowed:
                line = text.count("\n", 0, match.start()) + 1
                found.append(f"{name}:{line}: may not include {header}")
    return found


class LayerTests(unittest.TestCase):
    def tree(self, files):
        root = Path(self.enterContext(TemporaryDirectory()))
        for name, text in {"core/ui.h": "", "adapters/os/os.h": "", "adapters/cfw/app.h": "",
                           "ports/transport.h": "", **files}.items():
            (root / name).parent.mkdir(parents=True, exist_ok=True)
            (root / name).write_text(text)
        return violations(root)

    def test_the_app_keeps_its_layers(self):
        self.assertEqual(violations(SRC), [])

    def test_core_takes_no_framework_adapter_or_extra_system_header(self):
        self.assertEqual(self.tree({"core/ui.h": "#include <stdint.h>\n#include <cicfw/module.h>\n"}),
                         ["core/ui.h:2: may not include cicfw/module.h"])
        self.assertEqual(self.tree({"core/ui.c": '#include "core/ui.h"\n#include "adapters/os/os.h"\n'}),
                         ["core/ui.c:2: may not include adapters/os/os.h"])
        self.assertEqual(self.tree({"core/readings.c": "#include <stdio.h>\n"}),
                         ["core/readings.c:1: may not include stdio.h"])

    def test_drawing_does_not_know_the_message_to_the_renderer(self):
        self.assertEqual(self.tree({"drawing/draw.c": '#include "core/ui.h"\n#include "ports/transport.h"\n'}),
                         ["drawing/draw.c:2: may not include ports/transport.h"])

    def test_an_adapter_reaches_no_other_adapter_but_the_os_helpers(self):
        self.assertEqual(self.tree({"adapters/reader/live.c": '#include "adapters/os/os.h"\n#include <n57/core.h>\n'
                                                              '#include <unistd.h>\n#include "adapters/cfw/app.h"\n'}),
                         ["adapters/reader/live.c:4: may not include adapters/cfw/app.h"])
        self.assertEqual(self.tree({"adapters/reader/live.c": "#include <cicfw/module.h>\n"}),
                         ["adapters/reader/live.c:1: may not include cicfw/module.h"])
        self.assertEqual(self.tree({"adapters/reader/live.c": "#include <adapters/cfw/app.h>\n"}),
                         ["adapters/reader/live.c:1: may not include adapters/cfw/app.h"])

    def test_a_file_outside_the_layers_and_an_include_not_from_src(self):
        self.assertEqual(self.tree({"extra.c": ""}), ["extra.c: not in the folder of a layer"])
        self.assertEqual(self.tree({"core/ui.c": '#include "ui.h"\n'}), ["core/ui.c:1: may not include ui.h"])


if __name__ == "__main__":
    unittest.main()
