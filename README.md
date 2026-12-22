# cic-data-display

A read-only demo for BMW CIC High using the [CIC Plugin Framework](https://github.com/josemalm32/cic-plugin-framework). Open **Vehicle Information → CIC Data Display (Demo)** to see eight simulated readings. The plugin never queries the car. There is no validated vehicle build yet.

## Try it locally

Use a C99 compiler, Make and Python 3.13. On macOS the Apple command line tools provide the compiler and Make. Override Python with `make PYTHON=/path/to/python3.13 test`.

```sh
make test preview
open out/preview.html
```

### Main dashboard

The first of up to three dashboards displays boost pressure on a segmented 0–2 bar dial. Exhaust and intake temperatures sit above it. The right column shows battery voltage, gearbox temperature and digital RPM using icons, values and units. The lower band shows coolant and oil temperatures. Only this dashboard is available.

Open `out/preview.html` for the Celsius fixture or `out/preview-f.html` for the Fahrenheit fixture. The standalone 1280 × 480 drawings are `out/engine.svg` and `out/engine-f.svg`. The preview approximates CIC typography using local system fonts.

All five temperature values use a single unit preference per frame. The preview simulates the car setting. There is no in-app unit switch. The native demo currently defaults to Celsius until a verified car preference source can supply the unit. The SH4 module exposes the same data as text rows. Graphical rendering and controller behavior on the head unit remain unverified. See [IDEmu setup](docs/idemu.md).

## Prepare a target build

1. Obtain `CFW-sdk.zip` from the [framework build](https://github.com/josemalm32/cic-plugin-framework#build) matching your runtime. The USB installer is a different archive. Record the source revision and review the kit's `AGENTS.md` and [SDK instructions](https://github.com/josemalm32/cic-plugin-framework/blob/main/docs/develop/agent-sdk.md). This native list uses the module header directly. It does not require an LVGL renderer.
2. Use a trusted archive digest. Compare `shasum -a 256 "$CFW_SDK"` with your approved build record. For an authorized hosted archive set `CFW_SDK_URL` instead of `CFW_SDK`. No SDK or compiler is redistributed by this project.
3. Start Docker with Linux ARM64 support and run the following from this directory. Replace the example values with the actual archive and 64-character digest.

```sh
export CFW_SDK="$HOME/Downloads/CFW-sdk.zip"
export CFW_SDK_SHA256="<approved archive SHA-256>"
make pin-sdk
make setup
make doctor
make ci
```

`pin-sdk` writes a project-specific `sdk.lock.json` with the archive and inventory hashes. Review that file with the source change. Run this target only for the first pin or an intentional SDK update. Later checkouts can use the lock and an archive path or URL. Local file paths stay outside the lock. Setup verifies the SDK and pulls the pinned ubis ARM64 toolchain. It requires network access for the image pull. Compilation uses a separate container without networking or writable source mounts.

| Command | Result |
| --- | --- |
| `make doctor` | Check host compiler, SDK, Docker and image architecture |
| `make probe` | Link a minimal module and inspect it in `out/probe/` |
| `make build` | Build the real library and ELF report under `out/target/` |
| `make package` | Test, probe, rebuild and package in `out/candidate/` |
| `make verify CANDIDATE=out/candidate` | Recheck archive layout, ELF header, metadata and checksum |
| `make ci` | Generate preview, run the package pipeline and verify the fresh candidate |
| `make emulate` | Check the local IDEmu installation and firmware images |

The cross-compiler differs from upstream Momentics. The target build requires ELF32 little-endian SuperH, an exported module query and no external runtime imports. Static checks cannot establish HMI compatibility. If the probe fails, retain the compiler output and compare with the official QNX toolchain before proceeding.

## Delivery

[Installation](docs/install.md) · [Hardware approval and releases](docs/release.md) · [Implementation plan](docs/plans/2026-12-22-1204-feat-cic-data-display-plan.md)

GitHub Actions runs host checks and uploads the preview before requiring target dependencies. Configure an authorized SDK source and digest as described in the release guide. A missing SDK fails target CI. Uncommitted local packages are marked `uncommitted` and cannot be promoted. No Make target writes to a device or publishes a release.
