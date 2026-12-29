# Development

How to build, test and release the app. The [architecture](architecture.md) describes the code, and [dependencies](dependencies.md) what the build takes from outside.

## Build for the car

```sh
make setup    # once, downloads the compiler image
make usb
```

This needs Docker with Linux ARM64 support. `make usb` tests and builds the app, downloads the pinned CFW, its source and the engine reader's source if needed, checks them against [`dependencies.lock.json`](../dependencies.lock.json) and fills `usb/` with everything for the stick. Compilation runs in a container without network access. Git ignores the folder. If you share it, keep the notices in it, see [NOTICE.md](../NOTICE.md).

The [installation guide](install.md) continues from there. `make usb` copies it to the stick as `INSTALL.md`, so it must read well without the other documents.

`make usb-dashboard` fills `usb-dashboard/` with the same app and a CFW that has [our change](dependencies.md#our-change-to-cfw). Only there do Monitoring and Session peaks have a picture and two columns, and Monitoring its icons.

CFW updates an app by itself only when both versions are plain numbers and the new one is higher, so the version in `plugin.ini` is three plain numbers. Raise it when you put another build on the car. Both sticks of one build have the same app and the same version, and only CFW's files differ.

## Run it on a computer

Use a C11 compiler (GCC or Clang), POSIX threads, Unix sockets, Make and Python 3.13. On macOS the Apple command line tools provide the compiler and Make. Override Python with `make PYTHON=/path/to/python3.13 test`. The first `make test` downloads the source of the framework and of the engine reader once, for their headers and their tests.

```sh
make test preview
```

`make preview` prints every list of the app as text, by the same C code as the head unit, in Celsius and Fahrenheit. The numbers are fixed test values from `tests/`, which are not part of the app.

`make snapshot` prints Monitoring and Session peaks of a recorded session, see [vehicle data](vehicle-data.md#inspect-a-recorded-session).

## UI demo

Open [`docs/ui/ui-demo.html`](ui/ui-demo.html) in a browser to try the app without a car: the controller, alerts, missing engine data, Service mode, the one-minute limit and a restart of the CIC. The look of the list is a sketch. The rows and what a push does are those of the app. It is a separate copy of the logic, in JavaScript, so change it together with the app. New ideas can be tried there first. Its **Engine** buttons switch between the three engine types. The pictures in `docs/images/` are taken from it: replace them when a screen changes. Its **CFW** buttons switch between a CFW with [our page](hmi-dashboard.md) and a released one. The pictures in `assets/` are those the app sends to the CIC: the engine and the gauge are 290 × 300, an icon 50 × 50.

`make demo` checks its behavior, that its texts, sensors and sensor groups match the C code, and that its lists of limits have the same rows as those of `make preview`.

## Native components

Open [`docs/ui/cic-native-components.html`](ui/cic-native-components.html) in a browser to see the screens and controls BMW's own CIC software is built from, as the CFW framework lists them. Each entry shows a preview, what BMW uses the part for, and whether an app can use it today, was only seen in the emulator, or is only known from the firmware. The previews are drawings, not pictures from a CIC. The page is a copy of the framework's list at one commit, and `make demo` checks that no component is missing.

## Tools and tests

The source in `src/` is described in the [architecture](architecture.md).

| Tool in `.cic-dev/` | Role |
| --- | --- |
| `deps.py` | Downloads and checks what `dependencies.lock.json` pins, and moves a pin to another release |
| `toolchain.py`, `compile.sh` | The build for the CIC inside the pinned compiler image |
| `compile-cfw.sh` | The build of CFW's main program with our change |
| `live_build.py` | `make usb` and `make usb-dashboard`: builds and fills `usb/` or `usb-dashboard/` |
| `preview.py` | `make preview` and `make snapshot`: the lists as text |
| `snapshot.py`, `engines.py` | Reads a recorded session, and the offline list of engine controllers |

`tests/` has the tests, and in `tests/host/` the stand-ins for the CFW runtime and the engine reader that let the app run on a computer. They are compiled with the pinned headers of CFW and of the reader.

## Checks

GitHub Actions runs the tests and the checks of the demo, for which it downloads the pinned source of CFW and the reader. It does not build for the CIC. No Make target writes to a device or publishes anything.

The build requires ELF32 little-endian SuperH, an exported module query and only QNX system libraries. This cannot prove that the app works on the head unit. The [bench checks](bench.md) list what only a CIC can confirm.

## Releases

A release holds the source code, which GitHub adds by itself, and the stick files as `cic-data-display-<version>-usb.zip`.

```sh
make usb                                        # tests, then builds usb/ from the current commit
V=$(sed -n 's/^version=//p' plugin.ini)
(cd usb && zip -q -r -X "../out/cic-data-display-$V-usb.zip" . -x '*.DS_Store')
git tag -a "v$V" -m "Engine Data Display $V" && git push origin "v$V"
gh release create "v$V" "out/cic-data-display-$V-usb.zip" --verify-tag --title "Engine Data Display $V" --notes "..."
```
