# Install on the car

You install two things from one USB stick: first the CIC Plugin Framework (CFW), then this app. The zip of a [release](https://github.com/enygmatik/cic-data-display/releases/latest) has everything for the stick. To build it yourself, `make usb` prepares the same in the `stick/standard/` folder. Git ignores that folder. `make usb-dashboard` fills `stick/dashboard/` instead, with the new page for Live Data and Session peaks, which has not been in a car yet: read the bench checks first.

## Before you start

The [bench checks](https://github.com/enygmatik/cic-data-display/blob/main/docs/bench.md) list what is still to be confirmed in a car.

CFW writes a small file set to the CIC's flash memory. It saves the previous files on the stick first. A failure there can leave the menus broken, so only continue if you accept that risk.

You need:

- A **CIC High** head unit, the version with a hard disk.
- **`REMOTE_HMI=aktiv` coded in the CIC's HMI.** CFW cannot set it. Without it no plugin menu appears. Use your usual BMW coding tool, or ask whoever codes your car. If a plugin such as Android Auto already shows in your CIC menus, it is probably active.
- A USB stick formatted as **FAT32**. On a Mac, Disk Utility calls this *MS-DOS (FAT)*, with the scheme *Master Boot Record*.
- The car parked outside or in a ventilated place, with a battery charger connected if possible. The CIC must not lose power during step 2.

## 1. Prepare the stick

1. If the stick was used for CFW before, delete its old `CFW` and `plugins` folders.
2. Copy everything **inside** the unzipped release, `stick/standard/` or `stick/dashboard/` to the root of the stick. `copie_scr.sh` must be at the top level, not inside another folder.
3. On a Mac, remove its hidden extra files and check the copy. Replace `STICK` with the name of your stick:

   ```sh
   dot_clean -m /Volumes/STICK
   cd /Volumes/STICK && shasum -a 256 -c SHA256SUMS
   ```

   Every line must end in `OK`. Then run `cd ~` and eject the stick.

The stick now contains:

```text
copie_scr.sh, LEEME.TXT, CFW/     the framework installer
plugins/cic-data-display/         this app
INSTALL.md, SHA256SUMS            this guide and the checksums
NOTICE.md                         whose work is included, and the license terms
```

## 2. Install the framework

1. Switch the ignition on and wait until the CIC has fully started.
2. Insert the stick. A progress screen appears.
3. Wait. **Do not remove the stick or switch off the ignition.** The CIC restarts by itself.
4. After the restart, open **Settings**. There is a new entry, **CFW**.

The installer writes `CFWINSTALL.TXT` on the stick. It is normal that it lists `APP_NOT_INSTALLED` for this app: new apps are installed by hand in the next step. Keep that file and the `CFWBACKUP` folder.

| If this happens | Do this |
| --- | --- |
| Nothing happens when you insert the stick | Check FAT32 and that `copie_scr.sh` is at the top level. Try another stick. |
| No CFW entry in Settings | Check `REMOTE_HMI=aktiv`, then read `CFWINSTALL.TXT`. |
| `CFWINSTALL.TXT` contains `FAIL`, `FULL` or `PLUGIN_WRITE_FAILED` | Stop here, keep the stick as it is and look at the report first. |

## 3. Install the app

1. With the stick inserted, open **Settings → CFW** and set **Logging** to **On**. The logs are needed if anything goes wrong.
2. Open **Install and manage apps**.
3. Select **+ Engine Data**. The row shows *Working...* until it finishes.
4. Go back and choose **Restart CIC (apply changes)**, then press again to confirm.
5. After the restart, remove the stick.

## 4. First test, parked

1. Start the engine and wait until the CIC is ready.
2. Open **Vehicle information → Engine Data**. The menu appears. Push the controller on **Live Data**.
3. Wait up to a minute. The app has to find the engine controller first. The first row says what it is doing:

   | First row | Meaning |
   | --- | --- |
   | Engine data OK | The app reads the engine |
   | Finding the engine... | Normal at the start |
   | No answer. Ignition on? | The CIC works, the engine controller does not answer. The app keeps trying for a minute, and with an alert set once a minute after that. With an alert set, this also shows when the reading program ended: send the log if it stays with the engine running. |
   | Diagnosis not available | The CIC's own diagnosis service does not respond. It keeps trying. Restart the CIC if it stays. |
   | Lost. Reconnecting... | It had data and is reconnecting |
   | Engine not supported | No reading profile fits this engine. Send the log. |
   | Stopped. Reopen app | No alert is set, and there was no engine data for a minute or the reading program ended. Open Live Data again. Send the log if it repeats with the engine running. |

   *Engine data OK* and still `--`: that reading does not exist on your engine.

4. Compare coolant with the instrument cluster. Blip the throttle and watch boost.
5. The app chooses the sensors for your engine, so pushing one does nothing. Press Back for the menu, then try **Session peaks** and **Alerts**.
6. Select reverse gear with the brake held. The camera or parking view must cover the app at once, and the list must come back afterwards.
7. Continue with the checks in `docs/bench.md` of the project.

Use only one app that reads the engine at a time. Close other engine monitors, BMW Diagnostics and any OBD tool first. To use an OBD scanner, turn on **Settings → Service mode** in the app and wait for *Engine reading is stopped* before connecting it. This only stops our reader, not other apps. It stays on until you turn it off. With an alert set the app reads the engine even when it is closed, so do not skip this. While driving, let a passenger operate it.

Temperatures are in °C.

The app only reads. It does not code, clear faults or change settings in the car.

## 5. Bring back the logs

1. On the computer, create an empty file named `logs_only` in the stick's `CFW` folder:

   ```sh
   touch /Volumes/STICK/CFW/logs_only
   ```

2. Insert the stick with the CIC running and wait a minute. Nothing is installed.
3. The `CFWLOGS` folder on the stick now holds `framework.log` and `cic-data-display/plugin.log`. Copy it to the computer. Logs can contain personal data.
4. Delete `logs_only` before using the stick to install again.

## Update or remove

- **Update CFW:** insert a stick with the newer CFW, as in step 2. It replaces its files and keeps your apps and their data. Coming from CFW 0.9 it also writes the flash memory once, so do not switch off the ignition.
- **Update the app:** download the newer release, or run `make usb` with a higher `version` in `plugin.ini`. Then prepare the stick again and insert it. CFW updates installed apps by itself. It does so only when both versions are plain numbers and the one on the stick is higher. For any other version, such as the prerelease `0.5.0-rc.1`, choose **Settings → CFW → Install and manage apps → Engine Data → Update to …**, also to go back to an older one.
- **Remove the app:** **Settings → CFW → Install and manage apps → Engine Data → Remove**.
- **Remove CFW:** create an empty file `CFW/uninstall` on the stick and insert it. To delete the apps and their data too, also create an empty `CFW/uninstall_apps`. The names have no extension.
- **The CIC restarts again and again:** this app starts by itself about ten seconds after the CIC. After two short starts in a row CFW no longer starts it. To prevent it at once, create an empty file `cicfw-noautostart` at the top level of a stick and leave it inserted. Then remove the app from the CFW menu, or remove CFW as above.

More: [installing CFW](https://github.com/josemalm32/cic-plugin-framework/blob/main/docs/user/install.md) and [using CFW](https://github.com/josemalm32/cic-plugin-framework/blob/main/docs/user/using-cfw.md).
