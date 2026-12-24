PYTHON ?= $(shell command -v python3.13 || command -v python3)
DEV := .cic-dev
.PHONY: help setup test preview demo usb snapshot identify engines
.NOTPARALLEL:

help:
	@echo "For the car: make setup (once), then make usb"
	@echo "On the computer: make test preview demo | make snapshot LOG=session.csv | make engines"

# Downloads the compiler image.
setup:
	$(PYTHON) $(DEV)/toolchain.py setup

HOST_FLAGS = -Wall -Wextra -Werror -DHOST_TEST -Isrc -Itests/host -Itests
HEADERS = $(wildcard src/*.h src/*.def tests/host/*.h tests/host/*/*.h) Makefile
SHARED = src/ui.c src/readings.c
DRAWING = src/draw.c src/gauges.c src/widgets.c src/canvas.c
BINARIES = out/test_rows out/test_ui out/test_widgets out/test_draw out/test_app out/test_live out/frame out/screens

out/%:
	@mkdir -p out
	$(CC) -std=gnu11 -O1 -g $(HOST_FLAGS) $(FLAGS) $(filter %.c,$^) $(LIBS) -o $@

out/test_rows: tests/test_rows.c src/readings.c $(HEADERS)
out/frame: tests/host/frame.c src/readings.c $(HEADERS)
out/test_ui: tests/test_ui.c $(SHARED) $(HEADERS)
out/test_widgets: tests/test_widgets.c src/widgets.c src/canvas.c src/readings.c $(HEADERS)
out/test_draw: tests/test_draw.c $(DRAWING) $(SHARED) $(HEADERS)
out/screens: tests/host/screens.c $(DRAWING) $(SHARED) $(HEADERS)
out/test_app: tests/test_app.c src/app.c tests/host/source.c $(SHARED) $(HEADERS)
out/test_live: tests/test_live.c src/app.c src/live.c src/telemetry.c $(SHARED) $(HEADERS)
out/host-renderer: src/renderer.c $(DRAWING) $(SHARED) $(HEADERS)
out/host-gfx.so: tests/host/gfx.c $(HEADERS)
out/test_widgets out/test_draw out/screens: LIBS = -lm
out/host-renderer: LIBS = -lm -ldl
out/test_app out/test_live: LIBS = -pthread
out/test_rows out/test_ui out/test_widgets out/test_draw out/test_app out/test_live: FLAGS = -fsanitize=address,undefined
out/host-gfx.so: FLAGS = -shared -fPIC
out/test_app out/test_live: out/host-renderer out/host-gfx.so

ECU_ARGS = --protocol "$(PROTOCOL)" --address "$(ADDRESS)" --variant "$(VARIANT)" --index "$(INDEX)"

snapshot: out/frame out/screens
	$(PYTHON) $(DEV)/preview.py --log "$(LOG)" $(ECU_ARGS)

test: $(BINARIES)
	out/test_rows
	out/test_ui
	out/test_widgets
	out/test_draw
	out/test_app
	out/test_live
	$(PYTHON) -m unittest discover -s tests -v

preview: out/frame out/screens
	$(PYTHON) $(DEV)/preview.py

# The browser demo must behave like the app and use its texts. Needs Node.js.
# The native components page must list every component of the framework.
demo:
	node tests/ui_demo.js
	node tests/native_components.js

identify:
	$(PYTHON) $(DEV)/engines.py $(ECU_ARGS)

engines:
	$(PYTHON) $(DEV)/engines.py --list

# The app and the CFW installer, ready to copy to a stick. See docs/install.md.
usb: test
	$(PYTHON) $(DEV)/live_build.py
