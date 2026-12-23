# Bench checks still to do

No part of the graphical app has run on a head unit. These points come from reading the framework source or from our own choices, and only a CIC can confirm them. Test with the car parked first. Record the CFW version, firmware and screen size with each result.

| Check | Expected |
| --- | --- |
| Open the app from Vehicle Information, leave it with Back and repeat several times | The menu with Dashboards first, every time. No screen opens by itself. |
| Choose Dashboards right after opening | The Engine dashboard. CIC Live Monitor once saw a black screen here in a car. Note whether another push brings the picture. |
| Back on a dashboard, then each menu row, then Back | The BMW list keeps its focus. Back from the list leaves the app. |
| Leave the menu with Back and open the app again | The menu, with peaks and limits kept |
| Press MENU on a dashboard, then open the app again | Same as above |
| Reverse camera, PDC and a phone call over each screen | The overlay disappears at once and returns to the same place |
| Tilt right and tilt left on a dashboard and on Session peaks | The next and the previous page, going round. **Tilt left has never been handled by this app.** If it does not arrive, note it: tilt right alone still reaches every page. |
| Turn quickly on a dashboard and hold | The orange frame moves one place per click, with no lost or doubled steps, and the rest of the screen does not flicker. The drawing speed on SH4 is unknown. The CFW log has a `screen:` line with drawing and sending times every five seconds: note them. |
| Push on a place, and Back | The list of sensors opens on the sensor shown there, and closes again. Note the `screen:` times for opening and for closing. Above half a second for opening, a smaller list would be worth building. |
| Turn quickly in the list of sensors, across several groups | One row per click. Within eight rows only the two rows change. Every eighth row the list is replaced: note whether that is felt as a pause. |
| Put Oil on the Performance page, and Rail pressure on the Engine page | Both show live values that keep changing, without `--` in between. The engine reader is told whether the Engine page or another page is shown, and may read the two at different rates. |
| An engine that lacks a sensor of a page as delivered, such as exhaust temperature on a petrol engine | Its place is an empty box, without an icon or `--`. Push on it: the list opens on **Empty**, and a chosen sensor shows there. Before the engine is recognized, the place shows its icon with `--`. |
| Each of the three pages at arm's length | Seven places on Engine and six on the other two. Every value is read together with its icon, and no reading touches the page hint or the status box. |
| Put RPM on the dial and rev the engine | The dial follows on its 0 to 8 scale |
| Change a place, switch the ignition off within a second, and start again | The change is there |
| Reverse camera over an open list of sensors | The list returns as it was, on the same row |
| Push on Session peaks | Options opens. Turning does nothing there. |
| Clock in the panel header | Matches the head unit. It uses the system time zone and shows `--:--` before the clock is set. |
| Kill the `renderer` process | The BMW screen returns and the BMW status label reports a display failure. Dashboards starts it again. |
| Restart the interface with a dashboard open | No leftover overlay |
| Execute permission of `renderer` after USB installation | Kept by the app manager |
| Fonts and colors at arm's length, by day and night | Legible |
| A real warning on the menu, in Alerts, in Settings, on a dashboard and during setup | The first row of the BMW list, or the full-screen warning with a live reading. It is legible at arm's length and opens without a visible delay. The setup draft survives. Pushing the row in Alerts or Settings opens the warning, and OK leads to the menu. |
| Coolant, rail pressure and cylinder corrections compared with INPA or ISTA, one tool at a time | Same values, units and signs |
| Reader processes (`n57-collect`) | One while reading. None after an interruption, or one minute after the menu appears. Opening the menu again starts it. |
| Turn on Service mode, then look for `n57-collect` | Gone within a few seconds, and the row changes from *Stopping engine reading...* to *Engine reading is stopped* by itself |
| Restart the CIC with Service mode on and open the app | *Service mode is on* above or below the menu. No `n57-collect`. Dashboards asks whether to turn it off, in a BMW popup. |
| Use an OBD scanner with Service mode on | Connects and reads as it does without the app |

## BMW screens for Settings, Alerts and the service question

These three are no longer drawn by the app. They use the list screen and the popup of CFW 0.9.1, and have only run on a computer, against a stand-in written from the CFW 0.9.2 source. Check each point on the CIC.

| Check | Expected |
| --- | --- |
| Open **Settings** | A BMW list titled *Settings*, with one row. No picture of ours over it. |
| Push **Service mode** several times | The row changes between Off and On each time, and the focus stays on it |
| Back from Settings or Alerts | The app's menu, with its focus kept. No extra back row in the lists. |
| Open **Alerts** | A BMW list titled *Alerts*, one row per sensor of this engine, such as *Coolant: Off*. Note where long rows are cut. |
| An engine with more than 32 sensors | The last row is *More sensors*, and pushing it shows the rest with *First sensors* at the end |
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
