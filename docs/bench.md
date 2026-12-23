# Bench checks still to do

No part of the graphical app has run on a head unit. These points come from reading the framework source or from our own choices, and only a CIC can confirm them. Test with the car parked first. Record the CFW version, firmware and screen size with each result.

| Check | Expected |
| --- | --- |
| Open the app from Vehicle Information, leave it with Back and repeat several times | The menu with Dash first, every time. No screen opens by itself. |
| Choose Dash right after opening | The Engine dashboard. CIC Live Monitor once saw a black screen here in a car. Note whether another push brings the picture. |
| Push, then each menu row, then Back | The BMW list keeps its focus. Back from the list leaves the app. |
| Leave the menu with Back and open the app again | The menu, with peaks and limits kept |
| Press MENU on a dashboard, then open the app again | Same as above |
| Reverse camera, PDC and a phone call over each screen | The overlay disappears at once and returns to the same place |
| Turn quickly and hold | No lost or doubled steps. The drawing speed on SH4 is unknown. The CFW log has a `screen:` line with drawing and sending times every five seconds. |
| Tilt right on Session peaks | Options opens |
| Clock in the panel header | Matches the head unit. It uses the system time zone and shows `--:--` before the clock is set. |
| Kill the `renderer` process | The BMW screen returns and the BMW status label reports a display failure. Dash starts it again. |
| Restart the interface with a dashboard open | No leftover overlay |
| Execute permission of `renderer` after USB installation | Kept by the app manager |
| Fonts and colors at arm's length, by day and night | Legible |
| A real warning on the menu, on a dashboard and during setup | A menu row, or the full-screen warning with a live reading. It is legible at arm's length and opens without a visible delay. The setup draft survives. |
| Coolant, rail pressure and cylinder corrections compared with INPA or ISTA, one tool at a time | Same values, units and signs |
| Reader processes (`n57-collect`) | One while reading. None after an interruption, or one minute after the menu appears. Opening the menu again starts it. |
| Turn on Service mode, then look for `n57-collect` | Gone within a few seconds, and *Engine reading is stopped* appears |
| Restart the CIC with Service mode on and open the app | *Service mode is on* above or below the menu. No `n57-collect`. Dash asks whether to turn it off. |
| Use an OBD scanner with Service mode on | Connects and reads as it does without the app |

## Finding the unit setting

The framework delivers the CIC unit setting as `mmi.units` (model 239), but its encoding is undocumented. The app writes each new value to its CFW log and keeps showing Celsius.

1. Set **Settings → CFW → Logging** to **On**. Open the app once, then set the temperature unit in the CIC settings to °F and back to °C. Change nothing else.
2. Repeat with the distance unit, so the two can be told apart.
3. Export the CFW logs and look for `mmi.units size=… bytes=…` in the app's log. Note which setting each line belongs to.

CFW 0.8.12 or newer is needed. If no line appears, that HMI version does not provide the setting.
