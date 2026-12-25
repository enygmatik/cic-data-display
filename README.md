# CIC Data Display

Live engine data on the screen of a BMW CIC High.

![The Engine dashboard of a diesel: boost on the dial, with exhaust, intake, lambda, rail pressure, coolant and oil](docs/images/dashboard-engine.png)

A read-only app for the [CIC Plugin Framework](https://github.com/josemalm32/cic-plugin-framework) (CFW). It appears as **Vehicle information → Engine Data Display** and shows what the car's engine controller reports. It does not code, clear faults or change settings in the car.

> **Status:** the app has not run on a head unit yet. The pictures here are drawn on a computer by the app's own code, with test values. See the [bench checks](docs/bench.md) still to do.

## What it does

- **Dashboards** show the readings that tell you how the engine is doing. The app finds the engine and picks the pages for it: a diesel, a petrol engine with a turbocharger or one without.
- **Session peaks** keep the highest value of each reading, until you reset them or the head unit restarts.
- **Alerts** let you set your own maximum and minimum for a reading. A reading outside its limits changes color, and a warning can fill the screen.
- **Service mode** stops the app's engine reader, so an OBD scanner can work without the app in the way.

<table>
  <tr>
    <td><img src="docs/images/dashboard-filter.png" alt="The Filter page of a diesel"><br><sub>Particulate filter of a diesel</sub></td>
    <td><img src="docs/images/session-peaks.png" alt="Session peaks"><br><sub>Session peaks</sub></td>
  </tr>
  <tr>
    <td><img src="docs/images/alert-setup.png" alt="Setting the limits of a reading"><br><sub>Setting your limits for coolant</sub></td>
    <td><img src="docs/images/alert-warning.png" alt="A warning above the maximum"><br><sub>A reading above your maximum</sub></td>
  </tr>
</table>

[Screens and controls](docs/screens.md) describes every screen and the readings of each engine type.

## Put it on the car

You need a CIC High with `REMOTE_HMI=aktiv` coded, a FAT32 USB stick and Docker with Linux ARM64 support.

```sh
make setup    # once, downloads the compiler image
make usb      # tests, builds and fills usb/
```

Then follow the [installation guide](docs/install.md). Read its warnings first: this is a first test.

## Try it without a car

```sh
make test preview
open out/preview.html
```

The preview shows every drawn screen. [docs/ui/ui-demo.html](docs/ui/ui-demo.html) opens in a browser and lets you use the app with the controller, alerts and Service mode. See [development](docs/development.md) for what you need.

## Documentation

| For the driver | |
| --- | --- |
| [Screens and controls](docs/screens.md) | Every screen, the readings of each engine type, alerts and Service mode |
| [Install on the car](docs/install.md) | The USB stick, the framework, the app, the first test, logs and removal |

| For the developer | |
| --- | --- |
| [Development](docs/development.md) | Build, tests, preview, UI demo, tools, CI checks and releases |
| [Architecture](docs/architecture.md) | Ports and adapters, the two programs, and where a change goes |
| [Dependencies](docs/dependencies.md) | What the build downloads, how it is pinned and how to move a pin |
| [Engine data](docs/engine-data.md) | How the app reads the car, engine types and coverage |
| [Vehicle data](docs/vehicle-data.md) | Signals and units, recorded sessions and the offline controller lookup |
| [Bench checks](docs/bench.md) | What only a head unit can confirm |

## Licenses

CIC Data Display is licensed under the [PolyForm Noncommercial License 1.0.0](LICENSE.md): free for personal and other noncommercial use.

The program that reads the engine is the collector of [CIC Live Monitor](https://github.com/josemalm32/cic-live-monitor), and the app runs on the [CIC Plugin Framework](https://github.com/josemalm32/cic-plugin-framework). Both are by josemalm32 under the same license. Neither is checked into this repository: `make usb` downloads them. The fonts use the SIL Open Font License. [NOTICE.md](NOTICE.md) has the required notices, and `make usb` copies it to the stick with the license texts. If you share `usb/`, keep them in it.
