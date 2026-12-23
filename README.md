# cic-data-display

A read-only display of engine data for BMW CIC High, using the [CIC Plugin Framework](https://github.com/josemalm32/cic-plugin-framework). It appears as **Vehicle information → CIC Data Display**. The readings come from the car's engine controller, see [engine data](docs/engine-data.md). The app has not run on a head unit yet.

## Put it on the car

```sh
make setup    # once, downloads the compiler image
make usb
```

This needs Docker with Linux ARM64 support. `make usb` tests and builds the app, downloads the pinned sources and CFW 0.9.2 if needed, checks their digests and fills `usb/` with everything for the stick. Compilation runs in a container without network access. Follow the [installation guide](docs/install.md). Git ignores the folder. If you share it, keep the notices in it, see [Licenses](#licenses).

## Try it locally

Use a C99 compiler, POSIX threads, Unix sockets, Make and Python 3.13. On macOS the Apple command line tools provide the compiler and Make. Override Python with `make PYTHON=/path/to/python3.13 test`.

```sh
make test preview
open out/preview.html
```

### Screens

The app opens on its BMW menu with **Dashboards** first, so one push shows the dashboard. There, tilt the controller left or right to change pages, and press Back for the menu.

- **Dashboards** has three pages. *Engine* has seven places: the only dial, boost pressure from 0 to 2 bar, with exhaust, coolant, intake, RPM, oil and torque around it. *Performance* and *Diagnostics* have six places each. As delivered, *Performance* shows torque, estimated power, pedal, airflow, manifold pressure and rail pressure, and *Diagnostics* shows the particulate filter's inlet temperature and pressure difference, soot, ash, regeneration and the distance since the last one. Every reading has its icon with the value right beside it.
- Every reading sits in a place that you can fill yourself. Turn the controller to move the orange frame to a place and push. A list opens with all the sensors this engine provides, including the cylinder corrections, ignition, lambda and fuel supply that are on no page as delivered, under *Engine*, *Performance* and *Diagnostics*, with a tick beside the one shown now. Turn to a sensor and push to show it there, or press Back to leave the place as it is. **Empty** leaves a faint box that you can fill again later, and **Reset this page** puts the page back as delivered. The same sensor can be in several places. While the list is open, the dashboard behind it holds still, and a warning waits until you close the list.
- The dial takes boost, RPM, torque, power, pedal or rail pressure, and its scale follows the sensor. It cannot be emptied.
- The arrangement is saved as soon as you change it, in the file `dashboards` of the app's data folder, and survives restarts and updates. If it cannot be saved, the menu says *Dashboards could not be saved*.
- A sensor your engine does not provide leaves its place as an empty box, which you can fill with another sensor. Until the engine is recognized, every place shows its sensor with `--`.
- While there is no engine data, a small box at the bottom of **Dashboards** says why: *Finding the engine...*, *No answer. Ignition on?*, *Diagnosis not available*, *Lost. Reconnecting...*, *Engine not supported* or *Stopped. Reopen app*.
- **Session peaks** shows the highest value of each reading on the same three pages, arranged as you arranged **Dashboards**, without emptied places. Tilt to change pages, and push for **Options → Reset peaks**, which resets them at once. A reading that is on no page and has no limit is not read, so it collects no peak.
- **Alerts** lists the sensors with their limits. Push one to set a maximum and a minimum by turning the controller. Saving or leaving the setup ends on the main menu. A reading above its maximum turns red and one below its minimum turns blue. With **Alert above maximum** on, a warning also fills the screen, over any drawn screen of the app, with the live reading and your limit. Push or Back confirms it and returns to where you were. On the menu, **Alerts** and **Settings** it is the first row instead: push it to see the warning. It returns only after the reading has dropped to the maximum or lower and risen again.

- **Settings → Service mode** stops the engine reader completely, so an OBD scanner can work without this app in the way. It stays on after a restart. While it is on, **Dashboards**, **Session peaks** and **Alerts** only ask whether to turn it off. After **Turn off** you are on the menu again and choose the screen once more.

Each time the menu opens, the app reads the engine for up to a minute, so a warning can appear there. Reading then stops until you open a screen or the menu again.

All limits start off. They are your own choices, not vehicle recommendations. Peaks and limits last until the head unit restarts. The arrangement of the dashboards is kept.

The menu, **Alerts** and **Settings** are BMW lists, and the service mode question is a BMW popup. These come from CFW 0.9.1 or newer; an older CFW shows *This screen needs a newer CFW*. A separate program draws the other screens in the CIC style, following the [UI demo](docs/ui/ui-demo.html). `out/preview.html` and `out/preview-f.html` show every screen, drawn by the same C code as the head unit, in Celsius and Fahrenheit. Their numbers are fixed test values from `tests/`, which are not part of the app. Text uses [PT Sans](licenses/PTSans-OFL.txt) and [Arimo](licenses/Arimo-OFL.txt), stored as outlines in `src/assets.h` by `.cic-dev/assets.py`.

### UI demo

Open `docs/ui/ui-demo.html` in a browser to try the screens and the app logic without a car: the controller, alerts, missing engine data, Service mode, the one-minute limit and a restart of the CIC. It is a separate copy of the logic, in JavaScript, so change it together with the app. New ideas can be tried there first. `make demo` checks its behavior, and that its texts and sensors match the C code.

The app currently shows Celsius. Behavior on the head unit is unverified. See the [bench checks](docs/bench.md).

| Source | Role |
| --- | --- |
| `src/ui.c` | Navigation, dashboard places, peaks, limits and alerts, without I/O |
| `src/app.c` | CFW module adapter and worker threads |
| `src/live.c`, `src/telemetry.c` | Starts the engine reader and checks its readings |
| `src/renderer.c`, `src/draw.c` | Separate drawing program |

### Native components

Open [docs/ui/cic-native-components.html](docs/ui/cic-native-components.html) in a browser to see the screens and controls BMW's own CIC software is built from, as the CFW framework lists them. Each entry shows a preview, what BMW uses the part for, and whether an app can use it today, was only seen in the emulator, or is only known from the firmware. The previews are drawings, not pictures from a CIC. The page is a copy of the framework's list at one commit, and `make demo` checks that no component is missing.

## Checks

GitHub Actions runs the tests and uploads the screen preview. It does not build for the CIC. No Make target writes to a device or publishes anything.

The build requires ELF32 little-endian SuperH, an exported module query and only QNX system libraries. This cannot prove that the app works on the head unit.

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
