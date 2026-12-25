# Development

How to build, test and release the app. The [architecture](architecture.md) describes the code, and [dependencies](dependencies.md) what the build takes from outside.

## Build for the car

```sh
make setup    # once, downloads the compiler image
make usb
```

This needs Docker with Linux ARM64 support. `make usb` tests and builds the app, downloads the pinned CFW, its SDK and the engine reader's source if needed, checks them against [`dependencies.lock.json`](../dependencies.lock.json) and fills `usb/` with everything for the stick. Compilation runs in a container without network access. Git ignores the folder. If you share it, keep the notices in it, see [NOTICE.md](../NOTICE.md).

The [installation guide](install.md) continues from there. `make usb` copies it to the stick as `INSTALL.md`, so it must read well without the other documents.

## Run it on a computer

Use a C11 compiler (GCC or Clang), POSIX threads, Unix sockets, Make and Python 3.13. On macOS the Apple command line tools provide the compiler and Make. Override Python with `make PYTHON=/path/to/python3.13 test`. The first `make test` downloads the framework's SDK and the engine reader once, for their headers and the reader's own tests.

```sh
make test preview
open out/preview.html
```

`out/preview.html` and `out/preview-f.html` show every drawn screen, by the same C code as the head unit, in Celsius and Fahrenheit. Their numbers are fixed test values from `tests/`, which are not part of the app. The pictures in `docs/images/` are screens of this preview: replace them when a screen changes.

`make snapshot` draws the same screens from a recorded session, see [vehicle data](vehicle-data.md#inspect-a-recorded-session).

## UI demo

Open [`docs/ui/ui-demo.html`](ui/ui-demo.html) in a browser to try the screens and the app logic without a car: the controller, alerts, missing engine data, Service mode, the one-minute limit and a restart of the CIC. It is a separate copy of the logic, in JavaScript, so change it together with the app. New ideas can be tried there first. Its **Engine** buttons switch between the three engine types. The drawn screens of the app follow it.

`make demo` checks its behavior, and that its texts, sensors and sensor groups match the C code. It also builds the preview and checks that its pages can be stepped through.

## Native components

Open [`docs/ui/cic-native-components.html`](ui/cic-native-components.html) in a browser to see the screens and controls BMW's own CIC software is built from, as the CFW framework lists them. Each entry shows a preview, what BMW uses the part for, and whether an app can use it today, was only seen in the emulator, or is only known from the firmware. The previews are drawings, not pictures from a CIC. The page is a copy of the framework's list at one commit, and `make demo` checks that no component is missing.

## Tools and tests

The source in `src/` is described in the [architecture](architecture.md).

| Tool in `.cic-dev/` | Role |
| --- | --- |
| `deps.py` | Downloads and checks what `dependencies.lock.json` pins, and moves a pin to another release |
| `toolchain.py`, `compile.sh` | The build for the CIC inside the pinned compiler image |
| `live_build.py` | `make usb`: builds and fills `usb/` |
| `preview.py`, `preview.html` | `make preview` and `make snapshot`: the screens as a page for the browser |
| `snapshot.py`, `engines.py` | Reads a recorded session, and the offline list of engine controllers |
| `assets.py`, `sensors.py` | Writes `src/drawing/assets.h` from the sensor icons and the two fonts |

`tests/` has the tests, and in `tests/host/` the stand-ins for the CFW runtime, the graphics library and the engine reader that let the app run on a computer. They are compiled with the pinned headers of the SDK and of the reader.

## Checks

GitHub Actions runs the tests, for which it downloads the pinned SDK and reader, and uploads the screen preview. It does not build for the CIC. No Make target writes to a device or publishes anything.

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
