# Bench checks still to do

What only a CIC can confirm, in the order to do it. The functions of the app have worked in a car: readings, limits and Session peaks. New and open are the warnings in BMW's line, with reading in the background. Test with the car parked first, and record the CFW version and firmware with each result. The [installation guide](install.md) covers the first test, and [screens and controls](screens.md) what each screen should do.

## Warnings and reading in the background

Set **Settings → CFW → Logging** to **On** first.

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
| Update from an earlier 0.4 with a minimum and a maximum set | The maximum is still there and the minimum is gone |

## Finding the unit setting

The framework delivers the CIC unit setting as `mmi.units` (model 239), but its encoding is undocumented. The app writes each new value to its CFW log and keeps showing Celsius.

1. Set **Settings → CFW → Logging** to **On**. Open the app once, then set the temperature unit in the CIC settings to °F and back to °C. Change nothing else.
2. Repeat with the distance unit, so the two can be told apart.
3. Export the CFW logs and look for `mmi.units size=… bytes=…` in the app's log. Note which setting each line belongs to.

CFW 0.8.12 or newer is needed. If no line appears, that HMI version does not provide the setting.
