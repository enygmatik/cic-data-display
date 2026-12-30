# Screens and controls

What the app shows and what the controller does on each screen. See the [installation guide](install.md) to put it on the car, and [engine data](engine-data.md) for how the readings are obtained.

Every screen is made of BMW's own elements, drawn by the CIC: lists, a question window, and a page with a picture. Turn the controller to move the selection and push to choose a row. **Back leads from every list to the app's menu**, because CFW does it that way. The app needs CFW 0.12 or newer.

| Screen | BMW element | Planned |
| --- | --- | --- |
| The app's menu | CFW's menu of the app | Stays |
| Live Data | [Page with categories and a picture](#live-data-with-categories-and-a-picture) (`hmi_dashboard`), or a list screen (`hmi_screen`) on a released CFW | BMW's own picture of your car |
| Session peaks | The same page with a gauge and no icons (`hmi_dashboard`), or a list screen (`hmi_screen`) on a released CFW | Stays |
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

The app has more sensors, such as soot and target pressures. They only appear on the page with categories, below. Without it they are neither shown nor read.

### Live Data with categories and a picture

![Live Data with three icons, an engine and a list with two columns](images/dashboard-page.png)

From version 0.5.0, with [our change to CFW](dependencies.md#our-change-to-cfw), Live Data opens on a wider BMW page. The CIC draws all of it. **It has not been in a car yet**, so the picture is a sketch.

- **Categories:** *Engine*, *Air and fuel* and *Filter* on a diesel, *Engine* and *Air and fuel* on a petrol engine. Tilt the controller to the icons, turn to choose one and push. The title says which category is open.
- **Icons** are white, and red while a reading of the category is above its maximum. If the app opens before it knows your engine, the third icon can stay until you push an icon.
- **List:** the names on the left and the values lined up on the right. A reading above your maximum shows as *!- Coolant (HIGH)*, with its value on the right. The first row of each category is the status.
- **Picture:** our drawing of an engine, red while any reading is above its maximum. The CIC's own picture of your car is planned, read from the car itself.
- **Alerts** then lists the sensors of all categories, up to 17 on a diesel. **Session peaks** keeps the sensors of *Engine*.

![A reading above its maximum while Air and fuel is open: the engine and the icon of its category are red](images/dashboard-page-warning.png)

Open the app from **Vehicle information**. From the menu of CFW, Live Data is a plain list, and its last row leads to the next category.

## Session peaks

![Session peaks with a gauge beside the list](images/session-peaks-page.png)

**Session peaks** shows the highest value of each sensor on Live Data. The last row, **Reset peaks**, resets them at once. Peaks last until the head unit restarts. The gauge is a fixed picture: it does not move with the values.

On a released CFW it is a plain list:

![Session peaks as a plain list](images/session-peaks.png)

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
- The line exists on the CIC software of the E9x, the E60 LCI and the F30 that CFW knows. Elsewhere, *(HIGH)* and the red pictures on Live Data are the only signs.

## Settings and Service mode

**Settings → Service mode** stops the engine reader completely, so an OBD scanner can work without this app in the way. It stays on after a restart. While it is on, **Live Data**, **Session peaks** and **Alerts** only ask whether to turn it off. After **Turn off** you are on the menu again and choose the screen once more.

## When the engine is read

| Situation | An alert is set | No alert is set |
| --- | --- | --- |
| The CIC starts | Reading starts by itself | Nothing is read until you open the app |
| A list of the app is open | The engine is read | The engine is read |
| You leave the app, or its menu is open | Reading goes on, without a time limit | Reading stops after a minute |
| Live Data or Session peaks with a picture, where CFW cannot tell that you left | Reading goes on | Reading stops half an hour after your last push |
| No engine data for a minute, for example with the ignition off | Reading stops. The app then checks once a minute whether the engine answers, and goes on when it does. | Reading stops until you push a row or open the app again |
| Service mode is on | Nothing is read | Nothing is read |

To stop reading while an alert is set, turn on **Service mode**, or set the alert to **Off**. Do that before you connect an OBD scanner. With an alert set, Session peaks cover the whole drive.

When reading has stopped, the first row of Live Data says *No answer. Ignition on?* while the app keeps checking, and *Stopped. Reopen app* when it does not.

The pictures on this page come from the [UI demo](ui/ui-demo.html), with test values. They are not from a CIC. See [development](development.md#ui-demo) to try it yourself.
