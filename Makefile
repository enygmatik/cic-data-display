PYTHON ?= $(shell command -v python3.13 || command -v python3)
DEV := .cic-dev
.PHONY: help setup test preview demo usb snapshot identify engines deps-check deps-bump
.NOTPARALLEL:

help:
	@echo "For the car: make setup (once), then make usb"
	@echo "On the computer: make test preview demo | make snapshot LOG=session.csv | make engines"
	@echo "Dependencies: make deps-check | make deps-bump CFW=0.9.5 | make deps-bump READER=0.5.10"

setup:
	$(PYTHON) $(DEV)/toolchain.py setup

SDK = .local/sdk
READER_DIR = .local/reader
READY = .local/ready
$(READY): dependencies.lock.json NOTICE.md $(DEV)/deps.py
	$(PYTHON) $(DEV)/deps.py unpack
$(READER_DIR)/%: $(READY) ;

HOST_FLAGS = -Wall -Wextra -Werror -DHOST_TEST -Isrc -Itests/host -isystem $(READER_DIR)/include -isystem $(SDK)/include
HEADERS := $(shell find src tests/host -name '*.h' -o -name '*.def') $(READY) Makefile
SHARED = src/core/ui.c src/core/readings.c
MODULE = src/adapters/cfw/module.c src/adapters/cfw/session.c src/adapters/cfw/screen.c
DRAWING = src/drawing/draw.c src/drawing/widgets.c src/drawing/canvas.c
READER_SOURCES = $(addprefix $(READER_DIR)/,$(shell $(PYTHON) $(DEV)/deps.py sources))
BINARIES = out/test_rows out/test_ui out/test_ui_pages out/test_widgets out/test_draw out/test_app out/test_live out/frame out/screens \
	out/reader_control out/reader_engines out/reader_collect

out/reader_%:
	@mkdir -p out
	$(CC) -std=gnu99 -Os -I$(READER_DIR)/include -DN57_PRODUCTION $(filter %.c,$^) $(EXTRA) -lm -o $@

out/reader_control: $(addprefix $(READER_DIR)/,tests/test_control.c src/control.c) $(HEADERS)
out/reader_engines: $(addprefix $(READER_DIR)/,tests/test_engines.c src/profile.c src/core.c) $(HEADERS)
out/reader_collect: EXTRA = $(READER_SOURCES)
out/reader_collect: $(HEADERS)

out/%:
	@mkdir -p out
	$(CC) -std=gnu11 -O1 -g $(HOST_FLAGS) $(FLAGS) $(EXTRA_FLAGS) $(filter %.c,$^) $(LIBS) -o $@

out/test_rows: tests/test_rows.c src/core/readings.c $(HEADERS)
out/frame: tests/host/frame.c src/core/readings.c $(HEADERS)
out/test_ui out/test_ui_pages: tests/test_ui.c $(SHARED) $(HEADERS)
out/test_widgets: tests/test_widgets.c src/drawing/widgets.c src/drawing/canvas.c src/core/readings.c $(HEADERS)
out/test_draw: tests/test_draw.c $(DRAWING) $(SHARED) $(HEADERS)
out/screens: tests/host/screens.c $(DRAWING) $(SHARED) $(HEADERS)
out/test_app: tests/test_app.c $(MODULE) src/adapters/os/os.c tests/host/source.c $(SHARED) $(HEADERS)
out/test_live: tests/test_live.c $(MODULE) src/adapters/os/os.c src/adapters/reader/live.c src/adapters/reader/telemetry.c $(SHARED) $(HEADERS)
out/host-renderer: src/adapters/renderer/renderer.c $(DRAWING) $(SHARED) $(HEADERS)
out/host-gfx.so: tests/host/gfx.c $(HEADERS)
out/test_widgets out/test_draw out/screens: LIBS = -lm
out/host-renderer: LIBS = -lm -ldl
# The pages behind the first are switched off in the app. These keep them working.
out/test_ui_pages out/test_draw: EXTRA_FLAGS = -DPAGES_SHOWN=3
out/test_app out/test_live: LIBS = -pthread
out/test_rows out/test_ui out/test_ui_pages out/test_widgets out/test_draw out/test_app out/test_live: FLAGS = -fsanitize=address,undefined
out/host-gfx.so: FLAGS = -shared -fPIC
out/test_app out/test_live: out/host-renderer out/host-gfx.so

ECU_ARGS = --protocol "$(PROTOCOL)" --address "$(ADDRESS)" --variant "$(VARIANT)" --index "$(INDEX)"

snapshot: out/screens
	$(PYTHON) $(DEV)/preview.py --log "$(LOG)" $(ECU_ARGS)

test: $(BINARIES)
	$(CC) -std=gnu11 -Wall -Wextra -Werror -fsyntax-only -Isrc src/core/*.c
	out/test_rows
	out/test_ui
	out/test_ui_pages
	out/test_widgets
	out/test_draw
	out/test_app
	out/test_app list
	out/test_live
	out/reader_control
	out/reader_engines
	out/reader_collect; test $$? -eq 64
	$(PYTHON) -m unittest discover -s tests -v

preview: out/screens
	$(PYTHON) $(DEV)/preview.py

demo: preview $(READY)
	node tests/ui_demo.js
	node tests/native_components.js
	node tests/navigation.js out/preview.html
	node tests/navigation.js out/preview-f.html

identify:
	$(PYTHON) $(DEV)/engines.py $(ECU_ARGS)

engines:
	$(PYTHON) $(DEV)/engines.py --list

usb: test
	$(PYTHON) $(DEV)/live_build.py

deps-check:
	$(PYTHON) $(DEV)/deps.py check

deps-bump:
	$(PYTHON) $(DEV)/deps.py bump --cfw "$(CFW)" --reader "$(READER)"
