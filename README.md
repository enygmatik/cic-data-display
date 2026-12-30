# CIC Data Display

Live engine data on the screen of a BMW CIC High.

![Live Data on a diesel: a BMW list with a status row, then coolant, oil, intake, exhaust, boost, lambda and rail pressure](docs/images/dashboard.png)

A read-only app for the [CIC Plugin Framework](https://github.com/josemalm32/cic-plugin-framework) (CFW). It appears as **Vehicle information → Engine Data** and shows what the car's engine controller reports. It does not code, clear faults or change settings in the car.

**[Download the latest release](https://github.com/enygmatik/cic-data-display/releases/latest)**, ready for a USB stick.

Every screen is made of BMW's own elements, which the CIC draws itself. The pictures here come from the [UI demo](docs/ui/ui-demo.html), not from a CIC. The [bench checks](docs/bench.md) list what is still to be confirmed in a car.

**In the works, for version 0.5.0:** a [page with a picture](docs/screens.md#live-data-with-categories-and-a-picture) for Live Data and Session peaks, also drawn by the CIC. It needs [our change to CFW](docs/hmi-dashboard.md), and is built and waits for its first test in a car.

![Live Data with three icons, an engine and a list with two columns](docs/images/dashboard-page.png)

## What it does

- **Live Data** shows the readings that tell you how the engine is doing. The app finds the engine and picks seven sensors for it: a diesel, a petrol engine with a turbocharger or one without.
- **Session peaks** keep the highest value of each reading, until you reset them or the head unit restarts.
- **Alerts** let you set your own maximum for a reading. The app then reads the engine in the background, and BMW's own line on the main menu warns you while the reading is too high.
- **Service mode** stops the app's engine reader, so an OBD scanner can work without the app in the way.

<table>
  <tr>
    <td><img src="docs/images/menu.png" alt="The menu of the app: Live Data, Session peaks, Alerts and Settings"><br><sub>The app's menu</sub></td>
    <td><img src="docs/images/alert-reading.png" alt="Live Data with coolant marked as too high"><br><sub>A reading above your maximum</sub></td>
  </tr>
  <tr>
    <td><img src="docs/images/session-peaks.png" alt="Session peaks"><br><sub>Session peaks</sub></td>
    <td><img src="docs/images/alert-warning.png" alt="A warning in the line of BMW's main menu"><br><sub>A warning on BMW's main menu</sub></td>
  </tr>
  <tr>
    <td><img src="docs/images/alert-setup.png" alt="Alerts with a maximum for coolant and exhaust"><br><sub>Your alerts</sub></td>
    <td><img src="docs/images/alert-values.png" alt="A list of values for the maximum of coolant"><br><sub>Choosing a maximum</sub></td>
  </tr>
</table>

[Screens and controls](docs/screens.md) describes every screen and the readings of each engine type.

## Put it on the car

You need a CIC High with `REMOTE_HMI=aktiv` coded and a FAT32 USB stick. Download the zip of the [latest release](https://github.com/enygmatik/cic-data-display/releases/latest), copy everything inside it to the root of the stick and follow the [installation guide](docs/install.md). Read its warnings first.

To build it yourself you also need Docker with Linux ARM64 support:

```sh
make setup    # once, downloads the compiler image
make usb      # tests, builds and fills stick/standard/

make usb-dashboard   # the same with the new page, in stick/dashboard/: read docs/bench.md first
```

| Folder | Version | What it is |
| --- | --- | --- |
| `stick/standard/` | 0.4.4 | The release: every screen is a BMW list, and CFW is as its author released it |
| `stick/dashboard/` | 0.5.0-rc.1 | The next version, with the picture page and our change to CFW. Not tested in a car yet |

## Try it without a car

Open [docs/ui/ui-demo.html](docs/ui/ui-demo.html) in a browser to use the app with the controller, alerts and Service mode. `make test preview` runs the tests and prints every list of the app. See [development](docs/development.md) for what you need.

## Documentation

| For the driver | |
| --- | --- |
| [Screens and controls](docs/screens.md) | Every screen, the readings of each engine type, alerts and Service mode |
| [Install on the car](docs/install.md) | The USB stick, the framework, the app, the first test, logs and removal |

| For the developer | |
| --- | --- |
| [Development](docs/development.md) | Build, tests, preview, UI demo, tools, CI checks and releases |
| [Architecture](docs/architecture.md) | Ports and adapters, and where a change goes |
| [hmi_dashboard](docs/hmi-dashboard.md) | The page we add to CFW: parts, functions and limits |
| [Dependencies](docs/dependencies.md) | What the build downloads, how it is pinned and how to move a pin |
| [Engine data](docs/engine-data.md) | How the app reads the car, engine types and coverage |
| [Bench checks](docs/bench.md) | What only a head unit can confirm |

## Licenses

CIC Data Display is licensed under the [PolyForm Noncommercial License 1.0.0](LICENSE.md): free for personal and other noncommercial use.

The program that reads the engine is the collector of [CIC Live Monitor](https://github.com/josemalm32/cic-live-monitor), and the app runs on the [CIC Plugin Framework](https://github.com/josemalm32/cic-plugin-framework). Both are by josemalm32 under the same license. Neither is checked into this repository: `make usb` downloads them. [NOTICE.md](NOTICE.md) has the required notices, and `make usb` copies it to the stick with the license texts. If you share `stick/standard/`, keep them in it.
