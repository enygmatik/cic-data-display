# Local CIC High validation

Run `make emulate` to check for the Apple Silicon IDEmu launcher, SH4 emulator, three nonempty CIC image files and firmware version metadata. The default location is `~/Downloads/IDEmu-macos-arm64`. Set `IDEMU_HOME` to use another extracted installation. The check exits nonzero for missing prerequisites. It never starts a VM or installs an app.

## Prepare a disposable environment

1. Use the [Apple Silicon release](https://github.com/herrbimmer/IDEmu/releases) under its noncommercial license. Follow the release instructions for Python 3 and Homebrew dependencies (`brew install glib pixman gnutls libpng libslirp zstd`).
2. Use a separate local copy for testing. IDEmu shares its CIC images across environments. Keep firmware, images, logs and screenshots outside this repository and release artifacts.
3. Run `python3 .cic-dev/emulate.py --launch` to open IDEmu even before building images. This command returns the launcher's exit status. In New environment choose CIC High and point the assistant at your own firmware. The inspected distribution requests PSdZData SWFL packages `000003a6` and `00000417`, both version `008_090_002`. Follow the installed assistant if the version differs.
4. Build the image and repeat `make emulate`. Start CIC from IDEmu and wait for the BMW main menu. Follow the [CIC notes](https://github.com/herrbimmer/IDEmu/blob/main/docs/CIC.md) for emulator limitations.

## Manual test record

Record the date, IDEmu release, firmware, CFW version, candidate digest and language locally. Mark each step passed, failed or untested. Record the first failure and leave dependent steps untested.

| Stage | Evidence to record |
| --- | --- |
| Boot | BMW main menu appears and responds to the rotor. |
| Framework | Confirm required CFW storage, REMOTE_HMI configuration and CFW app manager are available in the disposable guest. |
| Installation | Confirm IDEmu supports a documented way to present the verified USB tree to CFW. Stop here if unavailable. Install through the guest app manager only. |
| Rendering | Open the demo under Vehicle Information. Compare all eight readings with `make preview`. When car settings are connected, switch units in the CIC and verify all five temperatures change together. Check the demo label, °C glyph, voltage decimal and clipping. |
| Interaction | Rotate, press, go Back and reopen. Readings remain stable and the HMI stays responsive. |

No step demonstrates live vehicle data or replaces the physical head unit check. If the emulator cannot load CFW, keep using offline preview and perform the remaining checks on hardware.
