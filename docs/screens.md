# Screens and controls

What the app shows and what the controller does on each screen. See the [installation guide](install.md) to put it on the car, and [engine data](engine-data.md) for how the readings are obtained.

Every screen is made of BMW's own elements, drawn by the CIC: lists and a question window. Turn the controller to move the selection and push to choose a row. **Back leads from every list to the app's menu**, because CFW does it that way. The app needs CFW 0.12 or newer.

| Screen | BMW element | Planned |
| --- | --- | --- |
| The app's menu | CFW's menu of the app | Stays |
| Live Data, Session peaks | List screen (`hmi_screen`) | A page with a picture in version 0.5.0, on the branch [feat/dashboard-page](https://github.com/enygmatik/cic-data-display/tree/feat/dashboard-page) |
| Alerts and its values, Settings | List screen (`hmi_screen`) | Stays |
| [A warning](#warnings) | BMW's line for messages on its main menu (`hmi_notice`) | Stays |
| The question about Service mode | Question window (`hmi_popup`) | Stays |

The app opens on its menu: **Live Data**, **Session peaks**, **Alerts** and **Settings**.

![The menu of the app](images/menu.png)

## Live Data

![Live Data on a diesel](images/dashboard.png)

**Live Data** shows the seven readings that tell you how the engine is doing. You do not choose them: the app finds the engine and uses the group for its type. Values change by themselves, at most once a second.

| Diesel | Petrol turbo | Petrol, naturally aspirated |
| --- | --- | --- |
| Coolant | Coolant | Coolant |
| Oil | Oil | Oil |
| Intake | Intake | Ignition |
| Exhaust | Exhaust | Airflow |
| Boost | Boost | Manifold |
| Lambda 1 | Lambda 1 | Lambda 1 |
| Rail | Ignition | Fuel supply |

- The first row says *Engine data OK*, or why there is no engine data, such as *No answer. Ignition on?*. The installation guide [explains each message](install.md#4-first-test-parked). The rows never move.
- A reading above your maximum stands out: *!- Coolant (HIGH): 118 °C*.

![Live Data with coolant above its maximum](images/alert-reading.png)

- A reading that your engine does not provide keeps its row and shows `--`. No diesel controller reports lambda today, so a diesel shows `--` there.
- The app tells the engine type from the controller that answers, by the rule in [engine data](engine-data.md#what-runs-where). N53 and N54 share the MSD80, so an N53 gets the turbo sensors, with `--` for boost readings it does not have. Until the engine is recognized, the sensors are those of a diesel, with `--`.
- Pushing a sensor does nothing.
- Temperatures are in Celsius. The CIC's unit setting [cannot be read yet](bench.md#finding-the-unit-setting).

The app has more sensors, such as soot and target pressures. They are neither shown nor read in this version.

## Session peaks

![Session peaks as a list](images/session-peaks.png)

**Session peaks** shows the highest value of each sensor on Live Data. The last row, **Reset peaks**, resets them at once. Peaks last until the head unit restarts.

## Alerts

**Alerts** lists the sensors on Live Data that your engine provides, with the maximum you set for each:

![Alerts with a maximum for coolant and exhaust](images/alert-setup.png)

Push a sensor to choose its maximum:

![Choosing a maximum for coolant](images/alert-values.png)

- The list starts around the maximum, or around the current reading when there is none. **Lower values** and **Higher values** lead to the rest of the sensor's range, and **Off** removes the alert.
- A value counts as soon as you push it, and the list of sensors returns.
- **Back to Alerts** leads there without a change.

All alerts start off. They are your own choices, not vehicle recommendations. They are still set after the head unit restarts. If one cannot be saved, the menu says *Alerts could not be saved*, and it works until the head unit restarts. An alert is dropped, for good, if a different engine is found for which Live Data does not show that sensor.

Earlier versions also had a minimum. An update removes saved minimums and keeps saved maximums.

### Warnings

![A warning in the line of BMW's main menu](images/alert-warning.png)

While a reading is above its maximum, BMW's own line for messages shows the sensor, its value and your maximum, also when the app is closed. **BMW shows this line only on the main menu of the CIC**, not in navigation or another screen, and without a sound. Messages of the car go over it, and it comes back afterwards.

- You need not confirm it. It goes away when the reading is at your maximum or lower, when you set the alert to **Off**, or when there is no engine data.
- With several readings too high, the line keeps the one it shows until that one drops, and then shows the next.
- The line exists on the CIC software of the E9x, the E60 LCI and the F30 that CFW knows. Elsewhere, *(HIGH)* on Live Data is the only sign.

## Settings and Service mode

**Settings → Service mode** stops the engine reader completely, so an OBD scanner can work without this app in the way. It stays on after a restart. While it is on, **Live Data**, **Session peaks** and **Alerts** only ask whether to turn it off. After **Turn off** you are on the menu again and choose the screen once more.

## When the engine is read

| Situation | An alert is set | No alert is set |
| --- | --- | --- |
| The CIC starts | Reading starts by itself | Nothing is read until you open the app |
| A list of the app is open | The engine is read | The engine is read |
| You leave the app, or its menu is open | Reading goes on, without a time limit | Reading stops after a minute |
| No engine data for a minute, for example with the ignition off | Reading stops. The app then checks once a minute whether the engine answers, and goes on when it does. | Reading stops until you push a row or open the app again |
| Service mode is on | Nothing is read | Nothing is read |

To stop reading while an alert is set, turn on **Service mode**, or set the alert to **Off**. Do that before you connect an OBD scanner. With an alert set, Session peaks cover the whole drive.

When reading has stopped, the first row of Live Data says *No answer. Ignition on?* while the app keeps checking, and *Stopped. Reopen app* when it does not.

The pictures on this page come from the [UI demo](ui/ui-demo.html), with test values. They are not from a CIC. See [development](development.md#ui-demo) to try it yourself.
