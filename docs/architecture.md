# Architecture

The app follows **ports and adapters**. A core holds the logic and does no I/O. Each outside system has one adapter, and the adapters meet the core and each other only through the core's functions and one small port header. Both adapters share the helpers of `adapters/os`. The outside systems are the CIC Plugin Framework (CFW) and the engine reader.

The app is a plugin module that runs inside the head unit's software. It draws nothing, and that is a rule: every screen is made of BMW's own elements. The full-screen drawing of earlier versions was too slow and is not coming back. The module gives CFW a title, rows of text and a few pictures, and the CIC shows them with its own elements. The engine reader is a separate program that the module starts.

See [development](development.md) for the build, the tests and the tools, and [engine data](engine-data.md) for what the reader adapter does with the car.

## Layers

An arrow means "may include".

```mermaid
flowchart TB
  subgraph module [Plugin module: cic_data_display.so]
    cfw[adapters/cfw<br/>CFW callbacks, the worker]
    reader[adapters/reader<br/>starts the engine reader,<br/>checks its readings]
  end
  os[adapters/os<br/>time, child processes, channels]
  ports[ports<br/>source.h]
  core[core<br/>readings, ui]

  cfw --> ports
  cfw --> os
  cfw --> core
  reader --> ports
  reader --> os
  reader --> core
  ports --> core
```

| Folder | What it holds | May include |
| --- | --- | --- |
| `src/core/` | Every sensor, the pages of each engine type, the rows of every list, peaks, limits and alerts | core, `<stdint.h>`, `<stddef.h>` |
| `src/ports/` | What two sides ask of each other | core, `<stdint.h>`, `<stddef.h>`, `<sys/types.h>` |
| `src/adapters/os/` | Time, child processes and channels | its own header, system headers |
| `src/adapters/cfw/` | The module CFW loads | core, ports, OS helpers, `<cicfw/module.h>`, system headers |
| `src/adapters/reader/` | The engine reader's side of the module | core, ports, OS helpers, `<n57/core.h>`, system headers |

Every include of a project file is written from `src/`, such as `#include "core/ui.h"`, so the layer shows at the include.

`<cicfw/…>` and `<n57/core.h>` come from CFW and the engine reader that `dependencies.lock.json` pins, see [dependencies](dependencies.md). The tests on the computer use the same headers.

`tests/test_layers.py` holds this table and fails `make test`, with the file and line, when an include breaks it or a file sits outside these folders. `make test` also compiles the core with `src/` as its only include path, which fails if the core needs a header of CFW or of the engine reader.

## The core

`src/core/ui.c` is a state machine over `struct Ui`. An adapter hands it an event: a chosen row, an answer, a frame of readings. It changes the state and returns. It never calls an adapter. Every screen is a list: `ui_title` and `ui_rows` give its text and `ui_select` takes a push. `struct Ui` is plain data.

`src/core/readings.c` has the table of sensors from `signals.def` and writes a reading as text. `signals.def` gives every sensor its name, the reader's number for it, its unit, range and lifetime. `src/core/groups.def` has the sensors of each engine type, page by page, and the page titles. On a CFW without icons for them the app shows only the first page: `PAGES_SHOWN` in `ui.h` says how many. The sensors of the other pages are then neither shown nor read, and `make test` runs the core with all pages so that they keep working.

## The ports

A port is a header of functions, whose implementation is chosen when the module is linked. The tests link `tests/host/source.c` in place of the reader adapter.

`src/ports/source.h` is between the CFW adapter and the reader adapter. The reader asks what to read (`app_need`) and hands over readings (`app_publish`, `app_link`). The module starts a reading session (`source_session`).

## The adapters

| Adapter | Talks to | Files |
| --- | --- | --- |
| `adapters/cfw` | CFW: its callbacks, lists, the page of Live Data, popups and BMW's line for messages | `module.c` has the callbacks. `dashboard.c` opens Live Data on the page with categories and a picture, if CFW has it. `session.c` has the worker that runs the engine reader, refreshes the open list, sends warnings, decides when the engine is read, and keeps Service mode and the alert limits in the app's data folder. `app.h` is private to the folder |
| `adapters/reader` | The engine reader, a child process, over a local socket | `live.c` starts it and tells it what to read. `telemetry.c` checks its readings and calculates boost |
| `adapters/os` | The operating system | `os.c` |

One lock guards everything in `struct App` that changes after `start`. What `start` copies from CFW (its folders and functions) never changes and is read without it. The worker never holds it while it calls CFW's `refresh`, because CFW then asks for the rows on that same thread. It does hold it for `hmi_notice`, which only stores the text and never calls back. So `stop` can remove the text and be sure that the worker does not send another.

### The page with categories

`dashboard.c` opens Live Data and Session peaks on [`hmi_dashboard`](hmi-dashboard.md) when CFW offers it. Session peaks has a gauge and no icons. If CFW does not have the page, does not offer it where the app was opened, or refuses it, both are plain lists. The app itself calls no function of BMW: that is CFW's part.

`ui.table` says that the open screen is on that page. `ui_rows` then puts a tab between the name and the value. `ui.categories` says that this CFW has the page at all. The core then has all pages of the engine type instead of `PAGES_SHOWN`, also where Live Data is a plain list, so that a limit is not dropped because the app was opened from another menu.

The pictures in `assets/` are our own. The app reads them on its worker, and sends one from `rows` only when it is another one than before. A picture that is due asks for a refresh like a changed row does. BMW's pictures must never be checked in or put on a stick: the app is to read them in the car.

With the `CFW.so` of a released CFW, the app does not hear that the page was covered or left with MENU. `unseen` in `session.c` therefore ends reading half an hour after the last push. It does not apply when CFW reports it, or while an alert is set.

### Refreshing a list

CFW sends a whole list to the CIC on every refresh. The worker therefore composes the rows after each reading, compares them with the rows CFW has, and asks for a refresh only when they differ, at most once a second. A change that comes too early is sent when the second has passed, also when no reading follows it. Only the worker asks for these refreshes: a call of `rows` from any other thread counts as the driver opening the app.

Recognizing the engine can add or remove a row. When a refresh does that to the open list, pushes do not count for a second, so that one meant for the row before does not hit another.

### Warnings

`ui_warning` gives the text for BMW's line, or an empty one. The worker sends it with `hmi_notice` as a fixed text when it differs from the last one that CFW took. CFW has one fixed text for all apps, so the app removes only its own.

### When the engine is read

`wanted` in `session.c` is the only place that decides it. CFW loads the app when the CIC starts (`autostart=1` in `plugin.ini`), and an alert is then enough to start a session.

A session ends after a minute in which no newer reading came. A reading that is only repeated does not count. With an alert set, the worker starts a session again a minute later. This check ends after 20 seconds without a reading, and the first reading turns it into normal reading. Between two checks no reader process runs. Each check is a line in the app's log.

A reader that ended by an error is treated in the same way. Any push, and opening the app, starts a session at once.

The module is built with hidden visibility and exports one function, `cicfw_module_query`.

## Where a change goes

- **A new sensor:** `src/core/signals.def`, then the page it appears on in `src/core/groups.def`.
- **A new screen:** a value of `enum UiScreen`, then its title, rows and pushes in `src/core/ui.c`. Do the same in the [UI demo](ui/ui-demo.html).
- **A new outside system:** a new folder under `src/adapters/`, a port header if another adapter must reach it, and a row in the table of `tests/test_layers.py`. If it has an SDK, add the SDK's folder to `SDK` in that test, or every adapter may include its headers. Add the new sources to the lists in `Makefile` and `.cic-dev/compile.sh`.

## Known exception

The core knows three things about the engine reader's wire format:

- `src/core/signals.def` carries the reader's number for each signal.
- `src/core/ui.c` tells the engine type from the reader's identity text.
- `struct Ui.capabilities` and `ui_requested` use the reader's bit mask.

They could move to the reader adapter, but they are tested where they are and moving them adds to the port.
