# Bench checks still to do

What only a CIC can confirm, in the order to do it. The functions of the app have worked in a car: readings, limits and Session peaks. Two things are new and open: warnings in BMW's line with reading in the background, and the page for Live Data and Session peaks with its speed. Test with the car parked first, and record the CFW version and firmware with each result. The [installation guide](install.md) covers the first test, and [screens and controls](screens.md) what each screen should do.

## Warnings and reading in the background

This works with either stick. Set **Settings → CFW → Logging** to **On** first.

| Check | Expected |
| --- | --- |
| Set a maximum for coolant below its value and go to the CIC's main menu | The line shows the sensor, its value and the maximum. Take a photo, and note whether the text is cut and whether the icon suits a warning. |
| Open navigation, then return to the main menu | The line is back, with the current value |
| Set the alert to **Off** | The text goes away |
| Set it again, restart the CIC and do not open the app | The warning appears by itself |
| Use the radio, navigation and the phone for ten minutes with the alert set | They respond as quickly as without it |
| Switch the ignition off for five minutes with the CIC on, then start the engine | The text goes away within about a minute. It returns within about a minute and a half after the start. |
| Turn on **Service mode** during a warning | The text goes away, and an OBD scanner works |
| `framework.log` | A line `notice: ready`. `off: no row for this HmiMain build` means that this CIC has no line. |

### Does the car go to sleep?

With an alert set, the app looks for the engine once a minute after the ignition is off. That must not keep the car awake. Lock the car and keep the key well away from it.

| Step | What to do | Good | Bad |
| --- | --- | --- | --- |
| 1. Log | Set an alert, switch the ignition off, lock the car and wait at least an hour. Then switch the ignition on and [bring back the logs](install.md#5-bring-back-the-logs). | The lines `check 1, ...`, `check 2, ...` in `plugin.log` end after some minutes, because the CIC switched off | They go on for the whole hour |
| 2. Lights | Watch the light of the gear selector or of the START button through the window, once with Service mode on and once with an alert set | It goes out after about the same time | It stays on longer with the alert |
| 3. Current with Service mode on | Put a DC clamp meter that shows tens of milliamperes around the negative battery cable. Do not disconnect the cable. If the compartment must stay open, close its latch by hand, and keep the key where you can reach it. | Note the time until the current drops, and its value | |
| 4. Current with an alert set | The same with Service mode off | About the time and the value of step 3 | It stays higher, or rises every minute |

The log only shows that the CIC switched off. Step 4 decides about the whole car. **Until this is done, turn on Service mode before you park for days.** If the test fails, the app will stop after ten checks.

## Live Data with icons and a picture

This is the page we want, built with [our change to CFW](dependencies.md#our-change-to-cfw). It also shows how the CIC copes with a list that keeps changing. Do it parked, with the engine running. It takes about 30 minutes.

**The risk:** our build of CFW's main program runs inside BMW's software and has never been in a car. If the display restarts, or anything of BMW's looks or works differently, insert the stick with `stick/standard/`: it brings the released files back. Prepare that stick before you start.

### Install it

1. Prepare two sticks as in the [installation guide](install.md#1-prepare-the-stick): one with what is inside `stick/standard/`, one with what is inside `stick/dashboard/`.
2. Insert the `stick/standard/` stick first. It moves CFW to 0.12.4 as released. Coming from 0.9 this writes the flash memory once, with the author's own files. An installed app with a lower version is updated by itself. If 0.5.0 or a prerelease is installed, choose **Settings → CFW → Install and manage apps → Engine Data → Update to 0.4.4**.
3. In **Settings → CFW**, set **Logging** to **On**. Open the app and **Live Data**: it is a plain list. Check that values change and that BMW's own screens are as before.
4. Remove that stick and insert the `stick/dashboard/` one. It changes two files and the pages of the apps, all on the hard disk, and the CIC restarts by itself. `APP_KEPT` in `CFWINSTALL.TXT` is right, because CFW does not install a prerelease by itself: choose **Settings → CFW → Install and manage apps → Engine Data → Update to 0.5.0-rc.1**.
5. Open the app from **Vehicle information**. From the menu of CFW it has the plain list.

### Look at the page

Take a photo of each category.

| Check | Expected |
| --- | --- |
| Open the app the first time after a restart | Note how long it takes, compared with the `stick/standard/` stick |
| Open **Live Data** a few times | A title, three icons, the engine and the list, about as fast as BMW's own lists. Nothing is cut off or overlaps. Note how much room is left at the right. |
| Turn the controller | The selection moves through all rows |
| The two columns | Names on the left, values lined up on the right. Note a name or a value that is cut, also one above its maximum, such as *!- Coolant (HIGH)*. |
| Tilt to the icons and back | The selection moves there and back. Note whether tilting or turning does it, and where it starts. |
| Turn to an icon | Its name appears: *Engine*, *Air and fuel*, *Filter* |
| Push an icon | The title and the list change, without a flash of the menu. Note where the selection is afterwards. |
| Watch for five minutes, and blip the throttle | Values change about once a second. No flicker, no scrolling, and the selection stays. |
| Change the volume and the radio station meanwhile | They respond as quickly as without the app |
| Set a maximum for coolant below its value, then open **Live Data** | The engine and the icon of *Engine* turn red, also in another category. The first row stays *Engine data OK*. |
| Remove the maximum | They turn back |
| Reverse gear, then back to park. If you can, also take a phone call. | The camera covers the page at once. The page returns with its pictures and its category, and values change again. |
| Back | The app's menu. The page opens again with *Engine*. |
| MENU, wait two minutes, open the app again | The app's menu, and Live Data works |
| **Session peaks** | A gauge on the left, two columns on the right and no icons. Note whether the bar of the icons leaves a gap. **Reset peaks** works. |
| **Alerts**, **Settings** | Plain lists, as before |
| BMW's radio, navigation and vehicle information | As before |

Restart the CIC, open Live Data once more, then [bring back the logs](install.md#5-bring-back-the-logs).

### In the logs

- `framework.log` has a line with `dashboard refused` and the reason when CFW could not show the page.
- `plugin.log` says why Live Data or Session peaks stayed a plain list, in a line that starts with `dashboard:`.
- `plugin.log` has a line about every ten seconds, such as `list: 10012 ms, refreshes 9, longest 14 ms, ..., Boost 38/410 ms, ...`. It means nine updates of the list, the slowest took 14 ms, and boost arrived 38 times with at most 410 ms between two values. This tells a slow engine controller apart from a slow screen.
- Three lines that start with `pictures:` list the files of BMW's car models. The app only looks for their names. We need them to show the picture of your car later.

These lines are there for this test and will be removed afterwards.

### What the result decides

| Result | Next |
| --- | --- |
| It works | We propose the change to the author of CFW. Then comes the picture of your car. |
| The list is empty, or has only the names | Photos and `framework.log` show whether the table or the column settings are the reason |
| Something is cut, or the page is not wide | Other positions in the page file |
| The icons are empty or do not react | The categories need another way, such as the last row *Next page* |
| It is slow or flickers, or BMW's own screens change | Insert the `stick/standard/` stick. Live Data stays a list. |

## Engine and storage

| Check | Expected |
| --- | --- |
| Live Data in the first seconds, before the engine is recognized | The sensors of a diesel with `--`. On a petrol engine, note whether the change is disturbing. |
| An engine that lacks one of its seven sensors | The row stays and shows `--`, and Alerts has no row for it |
| Coolant and rail pressure compared with INPA or ISTA, one tool at a time | Same values, units and signs |
| Reader processes (`n57-collect`), also with other apps of CFW 0.12 that use the engine closed | Without an alert: one while a list is open, and none a minute after the menu appears. With an alert: one for the whole drive. |
| Leave a list open for ten minutes | The values still change |
| Open Alerts on several starts, cold and warm | The same sensors every time. If one is missing on one start, its limit is gone for good: note the controller name from the CFW log. |
| Set a limit, restart the CIC and open Alerts | The row shows the same limit. Repeat after a night with the car locked. |
| Set a limit and switch the ignition off at once | After the next start the row shows the new limit or the one before, never *Off* by mistake and never another value |
| Update from version 0.2.0 with limits set | The limits of the sensors that are still shown are there |
| Update from version 0.4 with a minimum and a maximum set | The maximum is still there and the minimum is gone |

## Finding the unit setting

The framework delivers the CIC unit setting as `mmi.units` (model 239), but its encoding is undocumented. The app writes each new value to its CFW log and keeps showing Celsius.

1. Set **Settings → CFW → Logging** to **On**. Open the app once, then set the temperature unit in the CIC settings to °F and back to °C. Change nothing else.
2. Repeat with the distance unit, so the two can be told apart.
3. Export the CFW logs and look for `mmi.units size=… bytes=…` in the app's log. Note which setting each line belongs to.

CFW 0.8.12 or newer is needed. If no line appears, that HMI version does not provide the setting.
