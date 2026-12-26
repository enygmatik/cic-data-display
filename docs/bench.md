# Bench checks still to do

No part of the graphical app has run on a head unit. These points come from reading the framework source or from our own choices, and only a CIC can confirm them. Test with the car parked first. Record the CFW version, firmware and screen size with each result. The [installation guide](install.md) covers the first test, and [screens and controls](screens.md) what each screen should do.

## Do this first: Dashboards as a BMW list (version 0.3.0)

Dashboards is now a list that the CIC draws itself. The other drawn screens follow only if this test passes. Do it with the engine running and the car parked. It takes about 15 minutes.

Before you start, set **Settings → CFW → Logging** to **On**.

| Do | It passes when | Also note |
| --- | --- | --- |
| Open the app and push **Dashboards**. Repeat a few times, and compare with opening one of BMW's own lists. | A list titled *Engine* opens about as fast as BMW's own. The first row is *Engine data OK*, then come seven sensors. | Which row is selected when it opens |
| Move the selection to *Coolant* and watch for five minutes. Blip the throttle now and then. | Values change by themselves about once a second. The list does not flicker, scroll or lose the selection. | How long boost takes to follow the throttle |
| During those five minutes, change the volume and the radio station. | They respond as quickly as without the app. | |
| Set a maximum for coolant below its current value in **Alerts**, with **Alert above maximum** on. Then open Dashboards. | The first row is the warning, and the coolant row ends with *HIGH*. Pushing the first row brings back *Engine data OK*. No other row moves. | |
| Push a sensor row. | Nothing happens. | |
| Press MENU while Dashboards is open. Wait two minutes, then open the app again. | The app's menu opens and Dashboards works. | The time you pressed MENU. `framework.log` should then have a `visibility` line with `id=0`. |
| With Dashboards open, select reverse gear, then go back to park. If you can, also take a phone call. | The list returns and its values change again. | Whether they only change after a push |
| Go back to the menu, open **Session peaks** and leave it with Back. | It is still a drawn screen and works as before. | |

Then [bring back the logs](install.md#5-bring-back-the-logs). `plugin.log` has a line about every ten seconds from Dashboards:

`list: 10012 ms, refreshes 9, longest 14 ms, Boost 38/410 ms, ...`

It means nine updates of the list in ten seconds, the slowest took 14 ms, and boost arrived 38 times with at most 410 ms between two values. This tells a slow engine controller apart from a slow screen. The line appears only when a value changes.

**If the list flickers, jumps or slows the CIC down, stop here** and report it. The other screens then stay as they are.

## All checks

Some rows below still describe Dashboards as a drawn screen. They are rewritten once the test above has decided how the screens stay.

| Check | Expected |
| --- | --- |
| Open the app from Vehicle Information, leave it with Back and repeat several times | The menu with Dashboards first, every time. No screen opens by itself. |
| Choose Dashboards right after opening | The Engine dashboard. CIC Live Monitor once saw a black screen here in a car. Note whether another push brings the picture. |
| Back on a dashboard, then each menu row, then Back | The BMW list keeps its focus. Back from the list leaves the app. |
| Leave the menu with Back and open the app again | The menu, with peaks and limits kept |
| Press MENU on a dashboard, then open the app again | Same as above |
| Reverse camera, PDC and a phone call over each screen | The overlay disappears at once and returns to the same place |
| Tilt right and tilt left on a dashboard and on Session peaks | The next and the previous page, going round. **Tilt left has never been handled by this app.** If it does not arrive, note it: tilt right alone still reaches every page. |
| The first dashboard, once the engine is recognized | The pages of this engine type, as in the [table of dashboards](screens.md#dashboards): boost on the dial for a diesel or a petrol turbo, ignition for a petrol engine without one. Note the controller name from the CFW log if the pages are those of another type. |
| The first dashboard in the seconds before the engine is recognized | The pages of a diesel with `--`, then the pages of this engine. On a petrol engine, note whether the change is disturbing. |
| Turn and push on a dashboard | Nothing changes, and nothing flickers. The CFW log has a `screen:` line with drawing and sending times every five seconds: note them. |
| A petrol engine: tilt right until the first page returns | Two pages, or one, and the hint counts them: `1/2`, `2/2`. With one page the hint has no arrows. |
| An engine that lacks a sensor of its Engine page, such as airflow on an N52 or exhaust temperature on a petrol turbo | The place stays where it is and shows `--`. The top and bottom rows stay aligned, and Alerts has no row for that sensor. |
| An engine without the reading of its dial, such as boost on an N63 | The dial stays, with `--` under it and no pointer |
| Each page at arm's length | Seven readings on Engine and up to six on the others. Every value is read together with its icon, and no reading touches the page hint or the status box. |
| The boost dial under full load, on an engine that passes 2 bar | The lit part and the pointer follow the value up to 3.5 bar, and the value under the dial is the same number. Note the highest boost seen. |
| The ignition dial while driving | It follows the timing, and a negative value stays between -20 and 0. Note whether the value is steady enough to read. |
| Open Alerts and compare with the dashboards | The same sensors, page by page, the dial's sensor first. |
| Push on Session peaks | Options opens. Turning does nothing there. |
| Clock in the panel header | Matches the head unit. It uses the system time zone and shows `--:--` before the clock is set. |
| Kill the `renderer` process | The BMW screen returns and the BMW status label reports a display failure. Dashboards starts it again. |
| Restart the interface with a dashboard open | No leftover overlay |
| Execute permission of `renderer` after USB installation | Kept by the app manager |
| Fonts and colors at arm's length, by day and night | Legible |
| A real warning on the menu, in Alerts, in Settings, on a dashboard and during setup | The first row of the BMW list, or the full-screen warning with a live reading. It is legible at arm's length and opens without a visible delay. The setup draft survives. Pushing the row in Alerts or Settings opens the warning, and OK leads to the menu. |
| Coolant and rail pressure compared with INPA or ISTA, one tool at a time | Same values, units and signs |
| Reader processes (`n57-collect`) | One while reading. None after an interruption, or one minute after the menu appears. Opening the menu again starts it. |
| Turn on Service mode, then look for `n57-collect` | Gone within a few seconds, and the row changes from *Stopping engine reading...* to *Engine reading is stopped* by itself |
| Restart the CIC with Service mode on and open the app | *Service mode is on* above or below the menu. No `n57-collect`. Dashboards asks whether to turn it off, in a BMW popup. |
| Use an OBD scanner with Service mode on | Connects and reads as it does without the app |
| Set a limit in Alerts, restart the CIC and open Alerts | The row shows the same limit. Repeat after a night with the car locked. |
| Set a maximum below the current reading with **Alert above maximum** on, restart the CIC and open the app | The warning is the first row of the menu within a few seconds, without opening Alerts |
| Open Alerts on several starts, cold and warm | The same rows every time. If a sensor is missing on one start, its limit is gone for good: note the controller name from the CFW log. |
| Save a limit and switch the ignition off at once | After the next start the row shows the new limit or the one before, never *Off* by mistake and never another value |

## BMW screens for Settings, Alerts and the service question

These three are no longer drawn by the app. They use the list screen and the popup of CFW 0.9.1, and have only run on a computer, against a stand-in written from the CFW 0.9.2 source. Check each point on the CIC.

| Check | Expected |
| --- | --- |
| Open **Settings** | A BMW list titled *Settings*, with one row. No picture of ours over it. |
| Push **Service mode** several times | The row changes between Off and On each time, and the focus stays on it |
| Back from Settings or Alerts | The app's menu, with its focus kept. No extra back row in the lists. |
| Open **Alerts** | A BMW list titled *Alerts*, one row per sensor of this engine, such as *Coolant: Off*. Note where long rows are cut. |
| The number of rows in **Alerts** | Every sensor of the engine has a row, 17 on a diesel. If the CIC takes fewer rows, the last row is *More sensors*, and pushing it shows the rest with *First sensors* at the end. |
| Push a sensor in Alerts | The list closes and the drawn setup opens. **This is the least certain step:** CFW shows nothing drawn over its list, so the app closes the list first and asks for the drawn screen when the menu reports back. Note a flash of the menu, a black screen, or a setup that never opens. |
| Save, Cancel or Back in the setup | The app's menu. Open Alerts again: the new limits are in the row. |
| With service mode on, choose Dashboards | A BMW popup *Service mode is on. Turn it off?* with **Turn off** and **Keep on**. Note which button has the focus. |
| Answer **Keep on**, then again with Back | The menu, and service mode stays on |
| Answer **Turn off** | The menu, without *Service mode is on*. Dashboards then opens with one more push. |
| Open the popup, then press MENU and open the app again | The menu. Every row still works. |
| Reverse camera or PDC over Settings and over Alerts | The list returns in the same place, and nothing of ours is drawn over it |
| Install on a CFW older than 0.9.1 | Dashboards and Session peaks work. Alerts, Settings and the service question show *This screen needs a newer CFW*. |

## Finding the unit setting

The framework delivers the CIC unit setting as `mmi.units` (model 239), but its encoding is undocumented. The app writes each new value to its CFW log and keeps showing Celsius.

1. Set **Settings → CFW → Logging** to **On**. Open the app once, then set the temperature unit in the CIC settings to °F and back to °C. Change nothing else.
2. Repeat with the distance unit, so the two can be told apart.
3. Export the CFW logs and look for `mmi.units size=… bytes=…` in the app's log. Note which setting each line belongs to.

CFW 0.8.12 or newer is needed. If no line appears, that HMI version does not provide the setting.
