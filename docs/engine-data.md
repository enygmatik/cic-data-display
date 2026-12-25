# Engine data

How the app gets its readings. Our side has only run against a test double, not in a car. See [screens and controls](screens.md) for what the driver sees, and the [architecture](architecture.md) for the code.

## What runs where

- A worker in the CFW module starts the engine reader, `n57-collect`, while the app is on screen. It stops on an interruption, and one minute after the BMW menu appears. The reader handles identification, engine profile selection, read scheduling and diagnostic transport. No dashboard code opens a vehicle connection.
- The reader names the controller it found: `DDE / <controller> <family>` for a diesel and `DME / <controller> <family>` for a petrol engine. From that text the module takes the engine type, and with it the [group of sensors](../src/core/groups.def) for the dashboards, Session peaks and Alerts. A DDE is a diesel. A DME is a petrol turbo when its controller is `MSD80`, `DME_BX8`, `S55` or `N55_ALP`, or its name starts with `MEVD17`, `MSD85`, `MSD87`, `N63TU` or `S63TU`, and naturally aspirated otherwise. A controller that the reader names in neither way is a diesel when it provides the target rail pressure or the injection quantity. Until the reader has named a controller, the pages are those of a diesel, limited to signals 0 to 25, and Alerts offers no sensor.
- A different controller in the same run changes the group, shows the Engine page, and removes the limits of sensors that the new group does not show.
- The module starts with the Engine page. Until the reader names the controller, the request is a fixed one: RPM, coolant, oil, manifold and ambient pressure, intake and exhaust temperature. The app has no RPM reading and ignores it. Once the reader reports what the car supports, each PAGE request contains the inputs of the visible page and of enabled alerts, limited to supported signals. A changed request goes out on the next worker iteration, with a one-second heartbeat. No fault, recording or export commands are sent.
- [Telemetry](../src/adapters/reader/telemetry.c) accepts samples only for the raw IDs in the [signal definitions](../src/core/signals.def) and validates them against their ranges.
- Session peaks track valid samples received. Unrequested sensors may have gaps. Reset or a different controller identity clears them. Interruptions keep them. After a reset only readings acquired later count. Alert settings are saved in the file `limits` in the app's data folder whenever they change, and read when the app starts. The file names each sensor by the reader's number of its signal and holds the values as the app counts them, so the temperature unit does not matter. A limit that a different engine drops is removed from the file too. A file that cannot be read, or has a line the app does not understand, counts as no limits. Alerts evaluate current values even while viewing peaks.
- Boost in bar is the difference between manifold and atmospheric pressure in hPa divided by 1000. Missing either input removes boost. A reading stays for 6 s for fast values, 15 s for temperatures and atmospheric pressure, and 45 s for DPF values, because one round of requests can take seconds on a slow controller. A lost connection is reported at once.
- The CIC unit preference has no source yet. The app shows Celsius. Battery voltage and gearbox temperature have no source either, so the app has no sensor for them.
- A full screen takes about a second to send, and a busy renderer keeps the CIC's diagnosis service from answering. The renderer therefore sends only changed areas and rests as long as it worked.

## Engine coverage

The reader contains 85 E and F series engine profiles and picks one from the controller's identity. Our [offline table](vehicle-data.md#engine-coverage) is smaller and only used to inspect recordings. It does not restrict the app. Secondary-bank selection is not implemented.

All four M57 and M57N2 profiles are included. They have no regeneration status or distance since regeneration. Their conversions have not been compared with a real engine. That M57N2 controllers answer through the CIC of an E60 is also unconfirmed.

## Build

`make usb` compiles the app and the reader from pinned sources and packs CFW 0.9.2. The versions and digests are in `dependencies.lock.json`, see [dependencies](dependencies.md). Compare changes before moving a pin. Nothing downloaded is checked into this project, and `usb/` must not go through CI.

### Public and private builds of the reader

The [Live Monitor build guide](https://github.com/josemalm32/cic-live-monitor/blob/main/docs/building.md) describes a public package and a private one. We use the equivalent of the public one, with the same production flags.

- **Private package:** it adds `dde.profile`, the complete identity of one car's D73N57B0 controller (N57), and fault code texts made from BMW's own data file. It must not be distributed. We do not need it: the app shows no fault codes, and the reader has the live values of 85 engines built in.
- **`dde.profile` in general:** the reader uses it only for the exact controller it was made from. The public Live Monitor package also carries one from its author's car. We leave it out.
- **Other `.profile` files:** the 85 in the upstream package are identical to the built-in ones, so we do not copy them.

On 2026-12-23 the unmodified reader ran on a computer against a simulated diagnosis service that answered as the M57N2 controllers `4C53/0012`, `4C53/0050` and `4C52/0060`. It chose D62M57B0, D62M57A0 and D60M57A0, sent only `1A 80` and `2C 10` requests and returned all 23 readings. A value the controller refuses is switched off after two tries. Three readings in a row outside their plausible range make the reader reconnect.

## Credits

The engine reader `n57-collect` is the collector of [CIC Live Monitor](https://github.com/josemalm32/cic-live-monitor) 0.5.7 by josemalm32, compiled unchanged under the PolyForm Noncommercial License 1.0.0. The signal numbering, reading lifetimes and drawing load rules in our own code are inspired by the same project. Version 0.5.5 has read an E90 N57. See [NOTICE.md](../NOTICE.md).
