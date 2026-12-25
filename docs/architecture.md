# Architecture

The app follows **ports and adapters**. A core holds the logic and does no I/O. Each outside system has one adapter, and the adapters meet the core and each other only through the core's functions and two small port headers. The two adapters in the module also share the helpers of `adapters/os`. The outside systems are the CIC Plugin Framework (CFW), the engine reader and the screen.

The app is two programs. The plugin module runs inside the head unit's software and holds the state. The renderer is a separate program that draws what the module sends it.

See [development](development.md) for the build, the tests and the tools, and [engine data](engine-data.md) for what the reader adapter does with the car.

## Layers

An arrow means "may include".

```mermaid
flowchart TB
  subgraph module [Plugin module: cic_data_display.so]
    cfw[adapters/cfw<br/>CFW callbacks, the two workers]
    reader[adapters/reader<br/>starts the engine reader,<br/>checks its readings]
  end
  subgraph rendererprog [Renderer program]
    rend[adapters/renderer<br/>snapshot in, CFW graphics out]
    drawing[drawing<br/>canvas, widgets, draw]
  end
  os[adapters/os<br/>time, child processes, channels]
  ports[ports<br/>source.h, transport.h]
  core[core<br/>readings, ui]

  cfw --> ports
  cfw --> os
  cfw --> core
  reader --> ports
  reader --> os
  reader --> core
  rend --> ports
  rend --> drawing
  rend --> core
  drawing --> core
  ports --> core
```

| Folder | What it holds | May include |
| --- | --- | --- |
| `src/core/` | Every sensor, the pages of each engine type, navigation, peaks, limits and alerts | core, `<stdint.h>`, `<stddef.h>` |
| `src/drawing/` | The screens, drawn into a buffer in memory | core, drawing, `<math.h>`, `<stdlib.h>`, `<string.h>`, `<stdint.h>`, `<stddef.h>` |
| `src/ports/` | What two sides ask of each other | core, `<stdint.h>`, `<stddef.h>`, `<sys/types.h>` |
| `src/adapters/os/` | Time, child processes and channels | its own header, system headers |
| `src/adapters/cfw/` | The module CFW loads | core, ports, OS helpers, `<cicfw/module.h>`, system headers |
| `src/adapters/reader/` | The engine reader's side of the module | core, ports, OS helpers, `<n57/core.h>`, system headers |
| `src/adapters/renderer/` | The renderer program's `main` | core, drawing, ports, `<cicfw/gfx.h>`, system headers |

Every include of a project file is written from `src/`, such as `#include "core/ui.h"`, so the layer shows at the include.

`<cicfw/…>` and `<n57/core.h>` come from the SDK and the engine reader that `dependencies.lock.json` pins, see [dependencies](dependencies.md). The tests on the computer use the same headers.

`tests/test_layers.py` holds this table and fails `make test`, with the file and line, when an include breaks it or a file sits outside these folders. `make test` also compiles the core with `src/` as its only include path, which fails if the core needs a header of CFW or of the engine reader.

## The core

`src/core/ui.c` is a state machine over `struct Ui`. An adapter hands it an event: a key, a chosen row, an answer, a frame of readings. It changes the state and returns. It never calls an adapter. `struct Ui` is plain data, and the module sends it whole to the renderer.

`src/core/readings.c` has the table of sensors from `signals.def` and writes a reading as text. `signals.def` gives every sensor its name, the reader's number for it, its unit, range and lifetime. `src/core/groups.def` has the sensors of each engine type, page by page, and the page titles.

## The drawing

`src/drawing/` draws into a buffer in memory and knows nothing of CFW. `draw.c` has the screens, which place components, and the scale of each dial. `widgets.c` has the components, which draw what they are handed: the dial, a sensor's reading, the knob. `canvas.c` has shapes, text and icons, and the rasterizer under them.

Text uses [PT Sans](../licenses/PTSans-OFL.txt) and [Arimo](../licenses/Arimo-OFL.txt), stored as outlines in `assets.h` by `.cic-dev/assets.py`. The screens follow the [UI demo](ui/ui-demo.html), see [development](development.md#ui-demo).

## The ports

A port is a header of functions. Each has one implementation per program, chosen when the program is linked. The tests link `tests/host/source.c` in place of the reader adapter.

- `src/ports/source.h` is between the CFW adapter and the reader adapter. The reader asks what to read (`app_need`) and hands over readings (`app_publish`, `app_link`). The module starts a reading session (`source_session`).
- `src/ports/transport.h` is the message from the module to the renderer: one datagram with the whole `struct Ui`. Change `SCREEN_VERSION` whenever the layout of `struct Ui` changes; the header fails to compile when its size does. It also names the two sockets and the arguments the renderer is started with.

## The adapters

| Adapter | Talks to | Files |
| --- | --- | --- |
| `adapters/cfw` | CFW: its callbacks, list screens and popups | `module.c` has the callbacks. `session.c` has the state the workers share and the worker that runs the engine reader. That worker also keeps Service mode and the alert limits in the app's data folder. `screen.c` has the worker that runs the renderer. `app.h` is private to the folder |
| `adapters/reader` | The engine reader, a child process, over a local socket | `live.c` starts it and tells it what to read. `telemetry.c` checks its readings and calculates boost |
| `adapters/renderer` | CFW's graphics library and the module's socket | `renderer.c` |
| `adapters/os` | The operating system | `os.c` |

One lock guards everything in `struct App` that changes after `start`. What `start` copies from CFW (its folders, the graphics library and CFW's functions) never changes and is read without it. A worker never holds it while it calls CFW's `refresh`, because CFW then asks for the rows on that same thread.

The module is built with hidden visibility and exports one function, `cicfw_module_query`.

## Where a change goes

- **A new sensor:** `src/core/signals.def`, then the page it appears on in `src/core/groups.def`, then its icon through `.cic-dev/assets.py`.
- **A new screen or component:** the state in `src/core/ui.c`, the picture in `src/drawing/`. The renderer skips a snapshot when `draw_inputs` in `src/drawing/draw.c` gives the same result as for the last one drawn, so a screen that shows readings must keep them there. Draw the screen in `tests/test_draw.c`, which fails when `draw_inputs` clears a reading the screen shows.
- **A new outside system:** a new folder under `src/adapters/`, a port header if another adapter must reach it, and a row in the table of `tests/test_layers.py`. If it has an SDK, add the SDK's folder to `SDK` in that test, or every adapter may include its headers. Add the new sources to the lists in `Makefile` and `.cic-dev/compile.sh`.

## Known exception

The core knows three things about the engine reader's wire format:

- `src/core/signals.def` carries the reader's number for each signal.
- `src/core/ui.c` tells the engine type from the reader's identity text.
- `struct Ui.capabilities` and `ui_requested` use the reader's bit mask.

Moving the first and the last to the reader adapter changes `struct Ui` and with it the message to the renderer, so it has not been done. The engine type could move without that, but it is tested where it is and moving it adds to the port.
