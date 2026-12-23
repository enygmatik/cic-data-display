# Popup test

A separate small app for the car. It answers one question: can a BMW popup appear while another CIC screen, such as navigation, is open? If so, background alerts are possible. It does not read the engine. It has only been tested on a computer.

It goes around CFW, which only opens a popup right after a press in the app. An error could restart or freeze the CIC interface, so use it **parked only** and remove it afterwards.

## Build and install

1. Run `make popup-test`. The app is in `out/popup-test/plugins/cic-popup-test`.
2. Copy that folder into `plugins/` on a stick prepared as in the [installation guide](../docs/install.md), and install it from **Settings → CFW → Install and manage apps**. Restart the CIC when asked.
3. Set **Settings → CFW → Logging** to **On**.

## Test

1. Open **Vehicle information → CIC Popup Test**.
2. Choose **1. Show the popup here** and press **OK**. This also gives the popup its text.
3. Choose **2. Show it in 30 seconds**. Leave the app at once and open navigation. Wait a minute.
4. If the popup appears, press **OK** and note where you land. If it stays open, press Back.
5. Repeat steps 3 and 4, but close it with Back instead of OK.
6. Repeat with the radio, with the reversing camera on and the brake held, and during a phone call.

If the interface freezes, restart the CIC and stop testing.

## Write down

| Question | Navigation | Radio | Camera | Call |
| --- | --- | --- | --- | --- |
| Did the popup appear, and when? | | | | |
| Did the screen behind stay the same? | | | | |
| Where did OK lead? | | | | |
| Where did Back lead? | | | | |

Background alerts are only acceptable if the popup never hides the camera and both OK and Back return to the screen behind. Copy the CFW logs too, and look for `popup test:` in the app's log.

Remove the app under **Settings → CFW → Install and manage apps** when done.
