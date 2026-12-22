PYTHON ?= $(shell command -v python3.13 || command -v python3)
DEV := .cic-dev
HOST := out/test_rows
CANDIDATE ?= out/candidate
.PHONY: help setup pin-sdk doctor probe test preview build package verify ci emulate
.NOTPARALLEL:

help:
	@echo "Offline: make test preview | IDEmu: make emulate"
	@echo "Target: make pin-sdk setup doctor probe build package verify | CI: make ci"

pin-sdk:
	$(PYTHON) $(DEV)/toolchain.py pin

setup doctor probe build:
	$(PYTHON) $(DEV)/toolchain.py $@

$(HOST): src/module.c src/readings.c src/readings.h tests/test_rows.c tests/host/cicfw/module.h Makefile
	@mkdir -p out
	$(CC) -std=c99 -Wall -Wextra -Werror -DHOST_TEST -Isrc -Itests/host src/module.c src/readings.c tests/test_rows.c -o $@

test: $(HOST)
	$(HOST)
	$(PYTHON) -m unittest discover -s tests -v

preview: $(HOST)
	$(PYTHON) $(DEV)/preview.py

package:
	@rm -rf out/candidate
	$(MAKE) test probe build
	CFW_SDK_SHA256="$$(cat out/target/sdk.sha256)" $(PYTHON) $(DEV)/package.py build out/target/cic_data_display.so

verify:
	$(PYTHON) $(DEV)/package.py verify "$(CANDIDATE)"

ci:
	@rm -rf out/candidate
	$(MAKE) preview package
	$(MAKE) verify CANDIDATE=out/candidate

emulate:
	$(PYTHON) $(DEV)/emulate.py
