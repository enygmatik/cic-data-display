# Third-party notices

CIC Data Display is licensed under the PolyForm Noncommercial License 1.0.0, see `LICENSE.md`.

Required Notice: Copyright (c) 2026 Ion Manoil

It uses the work of others. Each part keeps its own license. When you share the app or the `stick/standard/` folder, this file and `LICENSE.md` must go with it.

## CIC Live Monitor

Required Notice: Copyright (c) 2026 josemalm32 (https://github.com/josemalm32)

- Project: https://github.com/josemalm32/cic-live-monitor
- Version: 0.5.7, commit 9366ddc1aa4a412f42cf3953f8c55cc4a1beb554
- License: PolyForm Noncommercial 1.0.0, https://polyformproject.org/licenses/noncommercial/1.0.0
- Used for: `n57-collect`, the program that reads the engine. It is compiled from the project's source without changes and includes its engine profiles. Our module is built with its `n57/core.h` header, and some solutions in our own code are inspired by the project.

## CIC Plugin Framework (CFW)

Required Notice: Copyright (c) 2026 josemalm32 (https://github.com/josemalm32)

- Project: https://github.com/josemalm32/cic-plugin-framework
- Version: 0.12.4, commit c1b1e943cc3ee6cfcff5b395adc7e88674e980bf
- License: PolyForm Noncommercial 1.0.0, https://polyformproject.org/licenses/noncommercial/1.0.0
- Used for: the installer in `CFW/` and `copie_scr.sh`, copied without changes, and the header our module is built with. The stick of `make usb-dashboard` has two changed files, `CFW/runtime.so` and `CFW/slot.xml`. They are built from the framework's source with our change, `cfw/hmi_dashboard.patch`, which adds the page `hmi_dashboard`. That patch is a new work based on the framework, under the same license. The framework contains LVGL under the MIT license, see `CFW/LVGL-LICENCE.txt`.

## What this means

PolyForm Noncommercial allows personal and other noncommercial use. Selling the app, or using it in a business, needs separate licenses from josemalm32 and from the author of this project. These projects are not affiliated with this one or with BMW.
