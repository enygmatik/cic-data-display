# Screens and controls

What the app shows and what the controller does on each screen. See the [installation guide](install.md) to put it on the car, and [engine data](engine-data.md) for how the readings are obtained.

Every screen is made of BMW's own elements, drawn by the CIC: lists, a question window, and a page with a picture. Turn the controller to move the selection and push to choose a row. **Back leads from every list to the app's menu**, because CFW does it that way. The lists need CFW 0.9.1 or newer. An older CFW shows *This screen needs a newer CFW*.

| Screen | BMW element | Planned |
| --- | --- | --- |
| The app's menu | CFW's menu of the app | Stays |
| Monitoring | [Page with categories and a picture](#monitoring-with-categories-and-a-picture) (`hmi_dashboard`), or a list screen (`hmi_screen`) on a released CFW | BMW's own picture of your car |
| Session peaks | The same page with a gauge and no icons (`hmi_dashboard`), or a list screen (`hmi_screen`) on a released CFW | Stays |
| Alerts and its lists, Settings | List screen (`hmi_screen`) | Stays |
| The question about Service mode | Question window (`hmi_popup`) | Stays |

The app opens on its menu: **Monitoring**, **Session peaks**, **Alerts** and **Settings**.

## Monitoring

![Monitoring on a diesel](images/dashboard.png)

**Monitoring** shows the seven readings that tell you how the engine is doing. You do not choose them: the app finds the engine and uses the group for its type. Values change by themselves, at most once a second.

| Diesel | Petrol turbo | Petrol, naturally aspirated |
| --- | --- | --- |
| Coolant | Coolant | Coolant |
| Oil | Oil | Oil |
| Intake | Intake | Ignition |
| Exhaust | Exhaust | Airflow |
| Boost | Boost | Manifold |
| Lambda 1 | Lambda 1 | Lambda 1 |
| Rail | Ignition | Fuel supply |

- The first row says *Engine data OK*, or why there is no engine data, such as *No answer. Ignition on?*. The installation guide [explains each message](install.md#4-first-test-parked). A warning takes its place. The rows below it never move.
- A reading above its maximum ends with *HIGH* and one below its minimum with *LOW*.
- A reading that your engine does not provide keeps its row and shows `--`. No diesel controller reports lambda today, so a diesel shows `--` there.
- The app tells the engine type from the controller that answers, by the rule in [engine data](engine-data.md#what-runs-where). N53 and N54 share the MSD80, so an N53 gets the turbo sensors, with `--` for boost readings it does not have. Until the engine is recognized, the sensors are those of a diesel, with `--`.
- Pushing a sensor does nothing.
- Temperatures are in Celsius. The CIC's unit setting [cannot be read yet](bench.md#finding-the-unit-setting).

The app has more sensors, such as soot and target pressures. They only appear on the page with categories, below. Without it they are neither shown nor read.

### Monitoring with categories and a picture

![Monitoring with three icons, an engine and a list with two columns](images/dashboard-page.png)

With [our change to CFW](dependencies.md#our-change-to-cfw), Monitoring opens on a wider BMW page. The CIC draws all of it. **It has not been in a car yet**, so the picture is a sketch.

- **Categories:** *Engine*, *Air and fuel* and *Filter* on a diesel, *Engine* and *Air and fuel* on a petrol engine. Tilt the controller to the icons, turn to choose one and push. The title says which category is open.
- **Icons** are white, and red while a reading of the category is above its maximum. If the app opens before it knows your engine, the third icon can stay until you push an icon.
- **List:** the names on the left and the values lined up on the right. *HIGH* and *LOW* are beside the name. The first row of each category is the status or the warning. Your limit is not in that row.
- **Picture:** our drawing of an engine, red while any reading is above its maximum. The CIC's own picture of your car is planned, read from the car itself.
- **Alerts** then lists the sensors of all categories, up to 17 on a diesel. **Session peaks** keeps the sensors of *Engine*.

![A warning while Air and fuel is open: the engine and the icon of its category are red](images/dashboard-page-warning.png)

Open the app from **Vehicle information**. From the menu of CFW, Monitoring is a plain list, and its last row leads to the next category.

## Session peaks

![Session peaks with a gauge beside the list](images/session-peaks-page.png)

**Session peaks** shows the highest value of each sensor on Monitoring. The last row, **Reset peaks**, resets them at once. Peaks last until the head unit restarts. The gauge is a fixed picture: it does not move with the values.

On a released CFW it is a plain list:

![Session peaks as a plain list](images/session-peaks.png)

## Alerts

**Alerts** lists the sensors on Monitoring that your engine provides, with their limits. Push a sensor to set them:

![The limits of coolant](images/alert-setup.png)

- **Maximum** and **Minimum** open a list of values. It starts around the limit, or around the current reading when there is none. **Lower values** and **Higher values** lead to the rest of the sensor's range, and **Off** removes the limit.
- A value counts as soon as you push it, and the list of the sensor returns. A maximum at or below the minimum is not offered, and the other way round.
- A maximum always warns. To stop its warnings, set it to **Off**. A minimum never warns: the reading is only marked *LOW*.
- **Back to Alerts** leads to the other sensors.

![Choosing a maximum for coolant](images/alert-values.png)

All limits start off. They are your own choices, not vehicle recommendations. They are still set after the head unit restarts. If a limit cannot be saved, the menu says *Alerts could not be saved*, and the limit works until the head unit restarts. A limit is dropped, for good, if a different engine is found for which Monitoring does not show that sensor.

### Warnings

![A warning on Monitoring](images/alert-warning.png)

A reading above its maximum is the first row of whichever list of the app is open, with the live value and your limit. Push that row to confirm it. The warning returns only after the reading has dropped to the maximum or lower and risen again. One that you confirmed appears again after a restart if the reading is still above its maximum.

Except on Monitoring, a warning moves the rows below it. For a second after it appears or goes away a push does nothing, so that you do not hit a row you did not mean.

## Settings and Service mode

**Settings → Service mode** stops the engine reader completely, so an OBD scanner can work without this app in the way. It stays on after a restart. While it is on, **Monitoring**, **Session peaks** and **Alerts** only ask whether to turn it off. After **Turn off** you are on the menu again and choose the screen once more.

## When the engine is read

The app reads the engine for as long as one of its lists is open, and for up to a minute after its menu opens, so that a warning can appear there. On Monitoring and Session peaks with a picture it stops half an hour after your last push, and the first row then says *Reopen app* and *Stopped*: push an icon to go on, or open the screen again. Reading then stops until you open a list or the menu again.

The pictures on this page come from the [UI demo](ui/ui-demo.html), with test values. They are not from a CIC. See [development](development.md#ui-demo) to try it yourself.
