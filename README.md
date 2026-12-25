# cic-data-display

A read-only display of engine data for BMW CIC High, using the [CIC Plugin Framework](https://github.com/josemalm32/cic-plugin-framework). It appears as **Vehicle information → Engine Data Display**. The readings come from the car's engine controller, see [engine data](docs/engine-data.md). The app has not run on a head unit yet.

## Put it on the car

```sh
make setup    # once, downloads the compiler image
make usb
```

This needs Docker with Linux ARM64 support. `make usb` tests and builds the app, downloads CFW 0.9.2, its SDK and the engine reader's source if needed, checks them against [`dependencies.lock.json`](dependencies.lock.json) and fills `usb/` with everything for the stick. Compilation runs in a container without network access. Follow the [installation guide](docs/install.md). Git ignores the folder. If you share it, keep the notices in it, see [Licenses](#licenses).

## Try it locally

Use a C11 compiler (GCC or Clang), POSIX threads, Unix sockets, Make and Python 3.13. On macOS the Apple command line tools provide the compiler and Make. Override Python with `make PYTHON=/path/to/python3.13 test`. The first `make test` downloads the framework's SDK and the engine reader once, for their headers and the reader's own tests.

```sh
make test preview
open out/preview.html
```

### Screens

The app opens on its BMW menu with **Dashboards** first, so one push shows the dashboard. There, tilt the controller left or right to change pages, and press Back for the menu.

- **Dashboards** shows the readings that tell you how the engine is doing. You do not choose them: the app has one group of sensors for a diesel, one for a petrol engine with a turbocharger and one for a petrol engine without, and uses the group of the engine it finds. Every reading has its icon with the value right beside it.

  | Page | Diesel | Petrol turbo | Petrol, naturally aspirated |
  | --- | --- | --- | --- |
  | Engine | Boost on the dial, exhaust, intake, lambda 1, rail pressure, coolant, oil | Boost on the dial, exhaust, intake, lambda 1, ignition, coolant, oil | Ignition on the dial, airflow, manifold pressure, lambda 1, fuel supply, coolant, oil |
  | Air and fuel | Manifold pressure, target manifold pressure, target rail pressure, airflow, injection | Manifold pressure, lambda 2, target manifold pressure, wastegate, fuel supply, rail pressure, airflow | Lambda 2 |
  | Filter | Particulate filter inlet temperature and pressure difference, soot, ash, regeneration, distance since the last one | | |

- *Engine* always has the same seven places. The top row has exhaust and intake temperature (airflow and manifold pressure without a turbocharger, where intake temperature is not shown), the bottom row has coolant and oil temperature, and lambda 1 is in the middle on the right. A reading that your engine does not provide keeps its place and shows `--`. No diesel controller reports lambda today, so a diesel shows `--` there.
- The other pages show only what your engine provides, up to six readings, so they can have fewer than the table. A page with nothing to show is left out, and the page hint counts the pages you have, such as `1/2`.
- *Alerts* offers only the readings your engine provides.
- The dial shows boost from 0 to 3.5 bar, or ignition timing from -20° to 60° on an engine without a turbocharger. An engine that does not provide the reading for its dial shows `--` under it.
- The app tells the engine type from the controller that answers. A petrol controller counts as turbocharged when it is an MSD80, MSD85, MSD87, MEVD17 or DME_BX8, the N55 of Alpina, or the controller of an S55, N63TU or S63TU. N53 and N54 share the MSD80, so an N53 gets the turbo pages, with `--` for boost readings it does not have. Until the engine is recognized, the pages are those of a diesel, with `--`.
- Turning and pushing the controller do nothing on a dashboard. The app does not read RPM, torque, power, pedal, throttle or the cylinder corrections. It reads ambient pressure only to calculate boost.
- While there is no engine data, a small box at the bottom of **Dashboards** says why: *Finding the engine...*, *No answer. Ignition on?*, *Diagnosis not available*, *Lost. Reconnecting...*, *Engine not supported* or *Stopped. Reopen app*.
- **Session peaks** shows the highest value of each reading on the same pages. The sensor of the dial is a reading like the others there. Tilt to change pages, and push for **Options → Reset peaks**, which resets them at once.
- **Alerts** lists the same sensors, page by page, with their limits. Limits are saved and are still set after the head unit restarts. A limit on a sensor is dropped, for good, if a different engine is found that does not show it. Push one to set a maximum and a minimum by turning the controller. Saving or leaving the setup ends on the main menu. A reading above its maximum turns red and one below its minimum turns blue. With **Alert above maximum** on, a warning also fills the screen, over any drawn screen of the app, with the live reading and your limit. Push or Back confirms it and returns to where you were. On the menu, **Alerts** and **Settings** it is the first row instead: push it to see the warning. It returns only after the reading has dropped to the maximum or lower and risen again.

- **Settings → Service mode** stops the engine reader completely, so an OBD scanner can work without this app in the way. It stays on after a restart. While it is on, **Dashboards**, **Session peaks** and **Alerts** only ask whether to turn it off. After **Turn off** you are on the menu again and choose the screen once more.

Each time the menu opens, the app reads the engine for up to a minute, so a warning can appear there. Reading then stops until you open a screen or the menu again.

All limits start off. They are your own choices, not vehicle recommendations. If a limit cannot be saved, the menu says *Alerts could not be saved*, and the limit works until the head unit restarts. A warning you confirmed appears again after a restart if the reading is still above its maximum. Peaks last until the head unit restarts.

The menu, **Alerts** and **Settings** are BMW lists, and the service mode question is a BMW popup. These come from CFW 0.9.1 or newer; an older CFW shows *This screen needs a newer CFW*. A separate program draws the other screens in the CIC style, following the [UI demo](docs/ui/ui-demo.html). `out/preview.html` and `out/preview-f.html` show every screen, drawn by the same C code as the head unit, in Celsius and Fahrenheit. Their numbers are fixed test values from `tests/`, which are not part of the app. Text uses [PT Sans](licenses/PTSans-OFL.txt) and [Arimo](licenses/Arimo-OFL.txt), stored as outlines in `src/drawing/assets.h` by `.cic-dev/assets.py`.

### UI demo

Open `docs/ui/ui-demo.html` in a browser to try the screens and the app logic without a car: the controller, alerts, missing engine data, Service mode, the one-minute limit and a restart of the CIC. It is a separate copy of the logic, in JavaScript, so change it together with the app. New ideas can be tried there first. Its **Engine** buttons switch between the three engine types. `make demo` checks its behavior, and that its texts, sensors and sensor groups match the C code. It also builds the preview and checks that its pages can be stepped through.

The app currently shows Celsius. Behavior on the head unit is unverified. See the [bench checks](docs/bench.md).

The code follows ports and adapters: a core without I/O, and one adapter for each outside system. See the [architecture](docs/architecture.md).

| Source in `src/` | Role |
| --- | --- |
| `core/signals.def`, `core/readings.c` | Every sensor: its name, the reader's number for it, unit, range and lifetime, and how a reading is written |
| `core/groups.def` | The sensors of each engine type, page by page, and the page titles |
| `core/ui.c` | Navigation, engine type, pages, peaks, limits and alerts, without I/O |
| `ports/source.h` | What the module and the reader of engine data ask of each other |
| `ports/transport.h` | What the module and the drawing program send each other |
| `adapters/cfw/module.c` | The CFW callbacks |
| `adapters/cfw/session.c`, `adapters/cfw/screen.c` | The two workers: one runs the engine reader, one runs the drawing program |
| `adapters/reader/live.c`, `adapters/reader/telemetry.c` | Starts the engine reader and tells it what to read; checks its readings and calculates boost |
| `adapters/os/os.c` | Time, child processes and channels |
| `adapters/renderer/renderer.c`, `drawing/draw.c` | Separate drawing program: the screens, which place components, and the scale of each dial |
| `drawing/widgets.c` | Components that draw what they are handed: the dial, a sensor's reading, the knob |
| `drawing/canvas.c` | Shapes, text and icons, and the rasterizer under them |

| Tool in `.cic-dev/` | Role |
| --- | --- |
| `deps.py` | Downloads and checks what `dependencies.lock.json` pins, and moves a pin to another release |
| `toolchain.py`, `compile.sh` | The build for the CIC inside the pinned compiler image |
| `live_build.py` | `make usb`: builds and fills `usb/` |
| `preview.py`, `preview.html` | `make preview` and `make snapshot`: the screens as a page for the browser |
| `snapshot.py`, `engines.py` | Reads a recorded session, and the offline list of engine controllers |
| `assets.py`, `sensors.py` | Writes `src/drawing/assets.h` from the sensor icons and the two fonts |

`tests/` has the tests, and in `tests/host/` the stand-ins for the CFW runtime, the graphics library and the engine reader that let the app run on a computer. They are compiled with the pinned headers of the SDK and of the reader.

### Native components

Open [docs/ui/cic-native-components.html](docs/ui/cic-native-components.html) in a browser to see the screens and controls BMW's own CIC software is built from, as the CFW framework lists them. Each entry shows a preview, what BMW uses the part for, and whether an app can use it today, was only seen in the emulator, or is only known from the firmware. The previews are drawings, not pictures from a CIC. The page is a copy of the framework's list at one commit, and `make demo` checks that no component is missing.

## Dependencies

[`dependencies.lock.json`](dependencies.lock.json) lists everything the build takes from outside, and nothing else is downloaded:

| Dependency | What we take | Pinned by |
| --- | --- | --- |
| CIC Plugin Framework, installer | The files in `usb/CFW/` and `copie_scr.sh`, copied unchanged | Release, SHA-256, list of files |
| CIC Plugin Framework, SDK | `cicfw/module.h` and `cicfw/gfx.h`, for the build and the tests | Release, revision, SHA-256 of the archive and of both headers, the two ABI numbers |
| CIC Live Monitor, engine reader | The 16 files `n57-collect` is compiled from, unchanged, `n57/core.h` for our module, its notice and license, and two of its tests | Version, commit, SHA-256 of every file |
| QNX SH4 compiler image | The cross compiler | Image digest |

`plugin.ini` asks for the framework generation in `framework_abi`, and `make test` fails when the two differ.

```sh
make deps-check                 # is there a newer release of CFW or of the reader?
make deps-bump CFW=0.9.5        # move the lock, and show what changed in the headers and the installer
make deps-bump READER=0.5.10    # the same for the reader: a release, or a full commit
```

After a bump, review the printed changes, update `NOTICE.md` and the documents that name the version, run `make test usb`, and repeat the [bench checks](docs/bench.md) on a head unit. The installer and the SDK always move together. Nothing is updated automatically.

The reader is pinned file by file, because GitHub makes the archive of a commit on request and its bytes can change. `sources` in the lock lists what `n57-collect` is compiled from. When a newer reader is built from another file, add it to `sources` and to `files` with `""` as its SHA-256 and run the bump again; the bump fills in the digest. The bump prints what changed in `include/n57/core.h` and in the sources. The build stops when the reader's license differs from ours or `NOTICE.md` lacks its notice and commit.

The app has no other dependency. The tools use only Python's standard library, the tests use Node without packages, and the fonts are stored as outlines in `src/drawing/assets.h`.

## Checks

GitHub Actions runs the tests, for which it downloads the pinned SDK and reader, and uploads the screen preview. It does not build for the CIC. No Make target writes to a device or publishes anything.

The build requires ELF32 little-endian SuperH, an exported module query and only QNX system libraries. This cannot prove that the app works on the head unit.

## Releases

Releases are not made in this repository, because GitHub adds the source code to every release of the repository it is made in. The stick files go to [cic-data-display-releases](https://github.com/enygmatik/cic-data-display-releases), which holds only a README and the notices. Here a version gets a tag and nothing else.

```sh
make usb                                        # tests, then builds usb/ from the current commit
V=$(sed -n 's/^version=//p' plugin.ini)
(cd usb && zip -q -r -X "../out/cic-data-display-$V-usb.zip" . -x '*.DS_Store')
git tag -a "v$V" -m "Engine Data Display $V" && git push origin "v$V"
gh release create "v$V" "out/cic-data-display-$V-usb.zip" --repo enygmatik/cic-data-display-releases --title "Engine Data Display $V" --notes "..."
```

When `NOTICE.md` or `LICENSE.md` changes, copy it to that repository too.

## Vehicle data

Run `make engines` to list the 78 primary controller identities and their potential dashboard readings. The [offline ECU lookup](docs/vehicle-data.md#engine-coverage) covers selected diesel and petrol profiles, including M57N2. It does not require a VIN or a connection to the car.

```sh
make identify PROTOCOL=KWP ADDRESS=12 VARIANT=4C53 INDEX=0012
make identify PROTOCOL=UDS ADDRESS=12 INDEX=0F13F0
make snapshot LOG="/path/to/session.csv" PROTOCOL=UDS ADDRESS=12 INDEX=0F13F0
```

These examples use separate ECU identities. Match the identity to the actual recording. Omitting all identity arguments preserves unfiltered CSV import. See [signal coverage and limits](docs/vehicle-data.md). The offline catalog does not restrict the app. No hardware compatibility has been verified.

## Licenses

CIC Data Display is licensed under the [PolyForm Noncommercial License 1.0.0](LICENSE.md): free for personal and other noncommercial use.

The program that reads the engine is the collector of [CIC Live Monitor](https://github.com/josemalm32/cic-live-monitor), and the app runs on the [CIC Plugin Framework](https://github.com/josemalm32/cic-plugin-framework). Both are by josemalm32 under the same license. Neither is checked into this repository: `make usb` downloads them. The fonts use the SIL Open Font License. [NOTICE.md](NOTICE.md) has the required notices, and `make usb` copies it to the stick with the license texts.
