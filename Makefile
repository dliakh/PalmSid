SHELL := /bin/sh

PILRC ?= pilrc
M68K_CC ?= m68k-palmos-gcc
OBJ_RES ?= m68k-palmos-obj-res
BUILD_PRC ?= build-prc
PYTHON ?= python3
HOST_CC ?= cc
EMULATOR ?= pose64
ROM_IMAGE ?=
EMU_ARGS ?=
PILOT_XFER ?= pilot-xfer
PILOT_PORT ?= usb:
PILOT_INSTALL_ARGS ?=

# PALMOS_SDK may be set explicitly; otherwise find the installed SDK.
ifndef PALMOS_SDK
PALMOS_SDK := $(shell $(PYTHON) tools/find_palmos_sdk.py --cc "$(M68K_CC)")
endif

APP_VERSION := $(strip $(shell cat VERSION 2>/dev/null))

APP_NAME := PalmSid
APP_CREATOR := PlmS
BUILD_DIR := out
PRC := $(BUILD_DIR)/$(APP_NAME).prc
ELF := $(BUILD_DIR)/$(APP_NAME)
RESOURCE_STAMP := $(BUILD_DIR)/.resources.stamp
RESOURCE_IDS := $(BUILD_DIR)/resource_ids.h
# Launcher icon bitmaps referenced by src/app.rcp (ICONFAMILYEX/
# SMALLICONFAMILYEX). Regenerate with tools/generate_palmsid_icons.py.
ICON_SOURCES := resources/icons/icon_lg_1bpp.pbm resources/icons/icon_sm_1bpp.pbm \
	resources/icons/icon_lg_8bpp_d144.ppm resources/icons/icon_sm_8bpp_d144.ppm

SOURCES := src/db.c src/engine.c src/lifecycle.c src/alerts.c src/navigation.c src/find.c src/navstate.c src/linkcursor.c src/uistate.c src/uihelp.c src/notesession.c src/noteform.c src/mainform.c src/navfocus.c src/navinput.c src/listnav.c src/notecursor.c src/modallist.c src/appstate.c
HEADERS := src/app.h src/ps_types.h src/schema.h src/ui.h src/errors.h src/navkeys.h src/nav_ids.h src/db.h src/engine.h src/find.h src/navstate.h src/linkcursor.h src/uistate.h src/uihelp.h src/notesession.h src/noteform.h src/mainform.h src/navfocus.h src/navinput.h src/listnav.h src/notecursor.h src/modallist.h src/appstate.h
OBJECTS := $(patsubst src/%.c,$(BUILD_DIR)/%.o,$(SOURCES))

SDK_INCLUDES := -isystem $(PALMOS_SDK)/include \
	-isystem $(PALMOS_SDK)/include/Libraries \
	-isystem $(PALMOS_SDK)/include/Libraries/INet \
	-isystem $(PALMOS_SDK)/include/Libraries/PalmOSGlue \
	-isystem $(PALMOS_SDK)/include/Core \
	-isystem $(PALMOS_SDK)/include/Core/Hardware \
	-isystem $(PALMOS_SDK)/include/Core/UI \
	-isystem $(PALMOS_SDK)/include/Core/System \
	-isystem $(PALMOS_SDK)/include/Core/System/Unix \
	-isystem $(PALMOS_SDK)/include/Dynamic

# SDK 4.0 and later hide list internals; the UI uses the public list API only.
CFLAGS := -O2 -m68000 -Wall -Werror -Wstrict-prototypes -Wmissing-prototypes \
	-palmos-none -nostdinc \
	-D__palmos__ -D__m68000__ -D__mc68000__ -D__m68k__ \
	-Dm68000 -Dmc68000 -Dm68k -DERROR_CHECK_LEVEL=1 \
	$(SDK_INCLUDES) -I$(BUILD_DIR) $(CFLAGS_EXTRA)
LDFLAGS := -palmos-none -L$(PALMOS_SDK)/lib/m68k-palmos-coff $(LDFLAGS_EXTRA)

.PHONY: all build resources emulate run install check-layout check-tools check-emulator check-pilot-xfer test sync-test check clean check-version print-version

all: build

build: check-layout $(PRC)

resources: check-layout $(RESOURCE_STAMP)

check: build test sync-test

install: build check-pilot-xfer
	"$(PILOT_XFER)" -p "$(PILOT_PORT)" $(PILOT_INSTALL_ARGS) -i "$(abspath $(PRC))"

test: $(BUILD_DIR)/test_engine $(BUILD_DIR)/test_db $(BUILD_DIR)/test_alerts $(BUILD_DIR)/test_navigation $(BUILD_DIR)/test_find $(BUILD_DIR)/test_navstate $(BUILD_DIR)/test_linkcursor $(BUILD_DIR)/test_navinput $(BUILD_DIR)/test_listnav $(BUILD_DIR)/test_notecursor $(BUILD_DIR)/test_appstate
	./$(BUILD_DIR)/test_engine tests/contract/canonical_cases.tsv
	./$(BUILD_DIR)/test_db
	./$(BUILD_DIR)/test_appstate
	./$(BUILD_DIR)/test_alerts
	./$(BUILD_DIR)/test_navigation
	./$(BUILD_DIR)/test_find
	./$(BUILD_DIR)/test_navstate
	./$(BUILD_DIR)/test_linkcursor
	./$(BUILD_DIR)/test_navinput
	./$(BUILD_DIR)/test_listnav
	./$(BUILD_DIR)/test_notecursor
	$(PYTHON) -m unittest discover -s tools -p 'test_*.py'

sync-test:
	$(PYTHON) -m unittest discover -s sync -p 'test_*.py'

check-version:
	@test -n "$(APP_VERSION)" || { echo "missing VERSION" >&2; exit 1; }
	@printf '%s\n' "$(APP_VERSION)" | grep -Eq '^[0-9]+\.[0-9]+\.[0-9]+$$' || { echo "invalid VERSION: $(APP_VERSION) (expected MAJOR.MINOR.PATCH)" >&2; exit 1; }
	@echo "PalmSid version: $(APP_VERSION)"

print-version:
	@printf '%s\n' "$(APP_VERSION)"

check-tools: check-version
	@test -n "$(PALMOS_SDK)" || { echo "Palm OS SDK not found; install prc-tools and run palmdev-prep, or set PALMOS_SDK=/path/to/sdk" >&2; exit 1; }
	@test -f "$(PALMOS_SDK)/include/PalmOS.h" || { echo "missing Palm OS SDK headers: $(PALMOS_SDK)" >&2; exit 1; }
	@test -d "$(PALMOS_SDK)/lib/m68k-palmos-coff" || { echo "missing Palm OS SDK 68k libraries: $(PALMOS_SDK)" >&2; exit 1; }
	@echo "Palm OS SDK: $(PALMOS_SDK)"
	@command -v "$(M68K_CC)" >/dev/null 2>&1 || { echo "missing 68k toolchain: $(M68K_CC)" >&2; exit 1; }
	@command -v "$(OBJ_RES)" >/dev/null 2>&1 || { echo "missing resource splitter: $(OBJ_RES)" >&2; exit 1; }
	@command -v "$(BUILD_PRC)" >/dev/null 2>&1 || { echo "missing PRC builder: $(BUILD_PRC)" >&2; exit 1; }
	@command -v "$(PILRC)" >/dev/null 2>&1 || { echo "missing resource compiler: $(PILRC)" >&2; exit 1; }

check-layout:
	@command -v "$(PYTHON)" >/dev/null 2>&1 || { echo "missing Python interpreter: $(PYTHON)" >&2; exit 1; }
	$(PYTHON) tools/check_layout.py

check-emulator:
	@command -v "$(EMULATOR)" >/dev/null 2>&1 || { echo "missing emulator: $(EMULATOR)" >&2; exit 1; }
	@test -z "$(ROM_IMAGE)" || test -f "$(ROM_IMAGE)" || { echo "missing ROM image: $(ROM_IMAGE)" >&2; exit 1; }

check-pilot-xfer:
	@command -v "$(PILOT_XFER)" >/dev/null 2>&1 || { echo "missing pilot-xfer: $(PILOT_XFER)" >&2; exit 1; }

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

$(BUILD_DIR)/version.rcp: VERSION | $(BUILD_DIR)
	printf 'VERSION ID 1000 "%s"\n' "$(APP_VERSION)" > $@

$(BUILD_DIR)/app_all.rcp: src/app.rcp $(BUILD_DIR)/version.rcp | $(BUILD_DIR)
	cat src/app.rcp $(BUILD_DIR)/version.rcp > $@

$(RESOURCE_STAMP): $(BUILD_DIR)/app_all.rcp src/app.h src/nav_ids.h tools/check_layout.py $(ICON_SOURCES) | $(BUILD_DIR) check-tools
	@rm -f $(BUILD_DIR)/*.bin $(RESOURCE_IDS)
	@"$(PILRC)" -I src -H $(RESOURCE_IDS) -o $(BUILD_DIR) $(BUILD_DIR)/app_all.rcp > $(BUILD_DIR)/pilrc.log 2>&1 || { cat $(BUILD_DIR)/pilrc.log >&2; exit 1; }
	@if grep -Ei 'warning|error' $(BUILD_DIR)/pilrc.log >/dev/null; then cat $(BUILD_DIR)/pilrc.log >&2; echo "resource compiler warnings are fatal" >&2; exit 1; fi
	@touch $@

$(BUILD_DIR)/%.o: src/%.c $(RESOURCE_STAMP) $(HEADERS) | $(BUILD_DIR) check-tools
	$(M68K_CC) $(CFLAGS) -c $< -o $@

$(ELF): $(OBJECTS) | check-tools
	$(M68K_CC) $(LDFLAGS) -o $@ $(OBJECTS)

$(PRC): $(ELF) $(RESOURCE_STAMP) | check-tools
	@rm -f $(BUILD_DIR)/*.grc
	cd $(BUILD_DIR) && "$(OBJ_RES)" $(APP_NAME)
	cd $(BUILD_DIR) && "$(BUILD_PRC)" $(APP_NAME).prc "$(APP_NAME)" $(APP_CREATOR) *.grc *.bin
	@test -f $@

$(BUILD_DIR)/test_engine: tests/host/test_engine.c tests/host/PalmOS.h src/engine.c src/engine.h src/app.h src/ps_types.h src/nav_ids.h src/db.h | $(BUILD_DIR)
	$(HOST_CC) -std=c89 -Wall -Werror -Wno-multichar -Itests/host -Isrc $< src/engine.c -o $@

$(BUILD_DIR)/test_db: tests/host/test_db.c tests/host/fake_dm.c tests/host/fake_dm.h tests/host/PalmOS.h src/db.c src/engine.c src/db.h src/engine.h src/app.h src/ps_types.h src/nav_ids.h | $(BUILD_DIR)
	$(HOST_CC) -std=c89 -Wall -Werror -Wno-multichar -Itests/host -Isrc tests/host/test_db.c tests/host/fake_dm.c src/db.c src/engine.c -o $@

$(BUILD_DIR)/test_appstate: tests/host/test_appstate.c tests/host/PalmOS.h src/appstate.c src/appstate.h src/app.h src/ps_types.h src/schema.h src/nav_ids.h | $(BUILD_DIR)
	$(HOST_CC) -std=c89 -Wall -Werror -Wno-multichar -Itests/host -Isrc tests/host/test_appstate.c src/appstate.c -o $@

$(BUILD_DIR)/test_alerts: tests/host/test_alerts.c src/alerts.c src/alerts.h src/app.h src/ps_types.h src/nav_ids.h | $(BUILD_DIR)
	$(HOST_CC) -std=c89 -Wall -Werror -Wno-multichar -Itests/host -Isrc tests/host/test_alerts.c src/alerts.c -o $@

$(BUILD_DIR)/test_navigation: tests/host/test_navigation.c src/navigation.c src/navigation.h src/app.h src/ps_types.h src/nav_ids.h | $(BUILD_DIR)
	$(HOST_CC) -std=c89 -Wall -Werror -Wno-multichar -Itests/host -Isrc tests/host/test_navigation.c src/navigation.c -o $@

$(BUILD_DIR)/test_find: tests/host/test_find.c tests/host/fake_dm.c tests/host/fake_dm.h tests/host/PalmOS.h src/find.c src/find.h src/db.c src/db.h src/engine.c src/engine.h src/app.h src/ps_types.h src/nav_ids.h | $(BUILD_DIR)
	$(HOST_CC) -std=c89 -Wall -Werror -Wno-multichar -Itests/host -Isrc tests/host/test_find.c tests/host/fake_dm.c src/find.c src/db.c src/engine.c -o $@
$(BUILD_DIR)/test_navstate: tests/host/test_navstate.c tests/host/PalmOS.h src/navstate.c src/navstate.h src/engine.c src/engine.h src/app.h src/ps_types.h src/nav_ids.h src/db.h | $(BUILD_DIR)
	$(HOST_CC) -std=c89 -Wall -Werror -Wno-multichar -Itests/host -Isrc tests/host/test_navstate.c src/navstate.c src/engine.c -o $@

$(BUILD_DIR)/test_linkcursor: tests/host/test_linkcursor.c src/linkcursor.c src/linkcursor.h src/engine.h src/app.h src/ps_types.h src/nav_ids.h | $(BUILD_DIR)
	$(HOST_CC) -std=c89 -Wall -Werror -Wno-multichar -Itests/host -Isrc $< src/linkcursor.c -o $@

$(BUILD_DIR)/test_navinput: tests/host/test_navinput.c src/navinput.c src/navinput.h src/app.h src/ps_types.h src/nav_ids.h | $(BUILD_DIR)
	$(HOST_CC) -std=c89 -Wall -Werror -Wno-multichar -Itests/host -Isrc $< src/navinput.c -o $@

$(BUILD_DIR)/test_listnav: tests/host/test_listnav.c src/listnav.c src/listnav.h src/app.h src/ps_types.h src/nav_ids.h | $(BUILD_DIR)
	$(HOST_CC) -std=c89 -Wall -Werror -Wno-multichar -Itests/host -Isrc $< src/listnav.c -o $@

$(BUILD_DIR)/test_notecursor: tests/host/test_notecursor.c src/notecursor.c src/notecursor.h src/app.h src/ps_types.h src/nav_ids.h | $(BUILD_DIR)
	$(HOST_CC) -std=c89 -Wall -Werror -Wno-multichar -Itests/host -Isrc $< src/notecursor.c -o $@

emulate run: build check-emulator
	"$(EMULATOR)" $(EMU_ARGS) $(if $(ROM_IMAGE),-rom "$(ROM_IMAGE)",) -load_apps "$(abspath $(PRC))" -run_app "$(APP_NAME)"

clean:
	rm -rf $(BUILD_DIR)
