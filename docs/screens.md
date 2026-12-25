# Screens and controls

What the app shows and how the controller works on each screen. See the [installation guide](install.md) to put it on the car, and [engine data](engine-data.md) for how the readings are obtained.

The app opens on its BMW menu with **Dashboards** first, so one push shows the dashboard. The other rows are **Session peaks**, **Alerts** and **Settings**.

## Dashboards

![The Engine dashboard of a diesel](images/dashboard-engine.png)

**Dashboards** shows the readings that tell you how the engine is doing. You do not choose them: the app has one group of sensors for a diesel, one for a petrol engine with a turbocharger and one for a petrol engine without, and uses the group of the engine it finds. Every reading has its icon with the value right beside it.

Tilt the controller left or right to change pages, and press Back for the menu. Turning and pushing the controller do nothing on a dashboard.

| Page | Diesel | Petrol turbo | Petrol, naturally aspirated |
| --- | --- | --- | --- |
| Engine | Boost on the dial, exhaust, intake, lambda 1, rail pressure, coolant, oil | Boost on the dial, exhaust, intake, lambda 1, ignition, coolant, oil | Ignition on the dial, airflow, manifold pressure, lambda 1, fuel supply, coolant, oil |
| Air and fuel | Manifold pressure, target manifold pressure, target rail pressure, airflow, injection | Manifold pressure, lambda 2, target manifold pressure, wastegate, fuel supply, rail pressure, airflow | Lambda 2 |
| Filter | Particulate filter inlet temperature and pressure difference, soot, ash, regeneration, distance since the last one | | |

- *Engine* always has the same seven places. The top row has exhaust and intake temperature (airflow and manifold pressure without a turbocharger, where intake temperature is not shown), the bottom row has coolant and oil temperature, and lambda 1 is in the middle on the right. A reading that your engine does not provide keeps its place and shows `--`. No diesel controller reports lambda today, so a diesel shows `--` there.
- The other pages show only what your engine provides, up to six readings, so they can have fewer than the table. A page with nothing to show is left out, and the page hint counts the pages you have, such as `1/2`.
- The dial shows boost from 0 to 3.5 bar, or ignition timing from -20° to 60° on an engine without a turbocharger. An engine that does not provide the reading for its dial shows `--` under it.
- The app tells the engine type from the controller that answers, by the rule in [engine data](engine-data.md#what-runs-where). N53 and N54 share the MSD80, so an N53 gets the turbo pages, with `--` for boost readings it does not have. Until the engine is recognized, the pages are those of a diesel, with `--`.
- The app does not read RPM, torque, power, pedal, throttle or the cylinder corrections. It reads ambient pressure only to calculate boost.
- While there is no engine data, a small box at the bottom says why, such as *Finding the engine...* or *No answer. Ignition on?*. The installation guide [explains each message](install.md#4-first-test-parked).
- Temperatures are in Celsius. The CIC's unit setting [cannot be read yet](bench.md#finding-the-unit-setting).

## Session peaks

![Session peaks of a diesel](images/session-peaks.png)

**Session peaks** shows the highest value of each reading on the same pages. The sensor of the dial is a reading like the others there. Tilt to change pages, and push for **Options → Reset peaks**, which resets them at once. Peaks last until the head unit restarts.

## Alerts

![Setting the limits of coolant](images/alert-setup.png)

**Alerts** lists the same sensors as the dashboards, page by page, with their limits. It offers only the readings your engine provides.

- Push a sensor to set a maximum and a minimum by turning the controller. Saving or leaving the setup ends on the main menu.
- A reading above its maximum turns red and one below its minimum turns blue.
- All limits start off. They are your own choices, not vehicle recommendations.
- Limits are saved and are still set after the head unit restarts. If a limit cannot be saved, the menu says *Alerts could not be saved*, and the limit works until the head unit restarts.
- A limit on a sensor is dropped, for good, if a different engine is found that does not show it.

![A warning above the maximum](images/alert-warning.png)

With **Alert above maximum** on, a warning also fills the screen, over any drawn screen of the app, with the live reading and your limit. Push or Back confirms it and returns to where you were. On the menu, **Alerts** and **Settings** it is the first row instead: push it to see the warning. It returns only after the reading has dropped to the maximum or lower and risen again. A warning you confirmed appears again after a restart if the reading is still above its maximum.

## Settings and Service mode

**Settings → Service mode** stops the engine reader completely, so an OBD scanner can work without this app in the way. It stays on after a restart. While it is on, **Dashboards**, **Session peaks** and **Alerts** only ask whether to turn it off. After **Turn off** you are on the menu again and choose the screen once more.

## When the engine is read

Each time the menu opens, the app reads the engine for up to a minute, so a warning can appear there. Reading then stops until you open a screen or the menu again.

## BMW screens and drawn screens

The menu, **Alerts** and **Settings** are BMW lists, and the service mode question is a BMW popup. These come from CFW 0.9.1 or newer; an older CFW shows *This screen needs a newer CFW*. A separate program draws the other screens in the CIC style, see the [architecture](architecture.md).

The pictures on this page are drawn screens from `make preview`, with test values. To try the screens yourself, see [development](development.md#run-it-on-a-computer).
