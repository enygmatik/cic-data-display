# Test the USB candidate

Use a stationary CIC High unit with a compatible, working CFW installation and access to its app manager. This archive contains only the demo app. A native module runs in the HMI process, so an incompatible build can restart the interface.

1. Run `make verify CANDIDATE=out/candidate` on the exact candidate directory. Keep its metadata and checksum for the test record. Compare the ZIP digest against the original build record separately. Local verification checks consistency, not provenance or runtime compatibility.
2. Extract the verified ZIP to the root of a clean FAT32 USB stick. Confirm that `plugins/cic-data-display/` contains only `plugin.ini` and `cic_data_display.so`. Leave the metadata and checksum on the computer.
3. In **Settings → CFW → Install and manage apps**, select the demo and wait for installation confirmation. If the app is missing or CFW reports incompatibility, stop and record the runtime version and message.
4. Open **Vehicle Information → CIC Data Display (Demo)**. Check the three simulated readings, units and clipping. Test controller rotation, selection, Back and reopening.
5. To remove the demo, select only `cic-data-display` in the CFW app manager and confirm removal. Verify that the entry disappears and the other apps remain available.

See the [framework plugin guide](https://github.com/josemalm32/cic-plugin-framework/blob/main/docs/develop/plugins.md) for supported installation behavior. Never use a framework installer to remove this demo.
