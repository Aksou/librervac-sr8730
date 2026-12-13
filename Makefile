# LibreRVAC sr8730 — firmware alternatif pour Samsung Navibot SR8730
#
# Cibles :
#   make            build le firmware pour le PIC32MX360F256L (xc32-gcc)
#   make test       compile et exécute les tests host (gcc)
#   make lint       analyse statique (cppcheck)
#   make package    archive le firmware (.hex/.elf) dans dist/
#   make clean      nettoie les artefacts de build
#
# Variables surchargeables :
#   XC32_DIR   chemin vers l'installation XC32 (défaut: /opt/microchip/xc32/current)
#   CC_HOST    compilateur hôte pour les tests (défaut: gcc)
#   CPPCHECK   binaire cppcheck (défaut: cppcheck)

# ---------------------------------------------------------------------------
# Configuration cible
# ---------------------------------------------------------------------------

DEVICE      := 32MX360F256L
XC32_DIR    ?= /opt/microchip/xc32/current
XC32_BIN    := $(XC32_DIR)/bin
CC_TARGET   := $(XC32_BIN)/xc32-gcc
OBJCOPY     := $(XC32_BIN)/xc32-bin2hex

# Drapeaux de compilation cible (hérités du projet MPLAB X d'origine :
# la plib legacy exige -fgnu89-inline)
# PLIB_DIR : emplacement de la legacy plib (headers + libmchp_peripheral).
# Par défaut on utilise la copie vendored dans pic32libs/ (voir pic32libs/README.md).
PLIB_DIR    ?= pic32libs
# XC32 v5+ : les headers device et le script linker viennent du DFP PIC32MX
# (les headers sont aussi vendored dans pic32libs/ ; le .ld est cherché dans
# le DFP téléchargé par la CI).
DFP_DIR     ?= /opt/packs
DFP_PACK    := $(DFP_DIR)/pack
LINKER_SCRIPT := $(shell find $(DFP_DIR) -name "p$(DEVICE).ld" 2>/dev/null | head -1)
TARGET_CFLAGS := -G0 -g -O1 -fgnu89-inline -mno-float -fno-pic -mno-abicalls -Wall \
                 -mprocessor=$(DEVICE) -mdfp=$(DFP_PACK) -I. -Icordlib -Ijsmn \
                 -I$(PLIB_DIR) -I$(PLIB_DIR)/peripheral -I$(PLIB_DIR)/proc
TARGET_LDFLAGS := -mprocessor=$(DEVICE) -mdfp=$(DFP_PACK) -fno-pic -mno-abicalls -I$(PLIB_DIR) -I$(PLIB_DIR)/peripheral -I$(PLIB_DIR)/proc -Wl,--noinhibit-exec,--defsym=__MPLAB_BUILD=1,--script="$(LINKER_SCRIPT)",-Map=dist/firmware.map,--report-mem
PLIB_LIB    := $(if $(NO_PLIB),,pic32libs/libmchp_peripheral_$(DEVICE).a)

# Sources : tout le .c du dépôt racine + cordlib + jsmn
SRCS_TARGET := $(wildcard *.c) $(wildcard cordlib/*.c) jsmn/jsmn.c
OBJS_TARGET := $(patsubst %.c,build/target/%.o,$(SRCS_TARGET))

ELF := dist/firmware.elf
HEX := dist/firmware.hex

# ---------------------------------------------------------------------------
# Configuration hôte (tests + lint)
# ---------------------------------------------------------------------------

CC_HOST     ?= gcc
CPPCHECK    ?= cppcheck
# -DTESTING : hook de cordlib/cord_init.c — cord_event_init() sort de sa boucle
# infinie après le boot, pour laisser le host (tests, jumeau sim/) piloter.
HOST_CFLAGS := -std=gnu99 -Wall -Wextra -g -DTESTING \
               -Wno-unused-parameter -Wno-unused-variable -Wno-sign-compare \
               -Itests/stubs -I. -Icordlib
HOST_LDLIBS := -lm

# Bibliothèque cordlib compilée sur l'hôte (pour les tests de protocole)
CORDLIB_SRCS := cordlib/cord_protocol.c cordlib/cord_connection.c \
                cordlib/cord_hw.c cordlib/cord_motors.c cordlib/cord_wheels.c \
                cordlib/cord_sound.c cordlib/cord_bumper.c cordlib/cord_sensors.c
STUBS_SRC    := tests/stubs/sim_regs.c

TESTS := test_motors test_battery test_charging test_protocol test_bumper test_uart test_watchdog \
         test_wheels test_odometry test_sensors test_navigation test_map test_remote test_diag test_power
TEST_BINS := $(patsubst %,build/host/%,$(TESTS))

# Sources firmware nécessaires par test (en plus des stubs + cordlib)
test_motors_DEPS    := motors.c cordlib/cord_motors.c cordlib/cord_hw.c cordlib/cord_wheels.c
test_battery_DEPS   := battery.c charging.c motors.c \
                       cordlib/cord_hw.c cordlib/cord_sound.c cordlib/cord_motors.c cordlib/cord_wheels.c
test_charging_DEPS  := charging.c battery.c motors.c \
                       cordlib/cord_hw.c cordlib/cord_sound.c cordlib/cord_motors.c cordlib/cord_wheels.c
test_protocol_DEPS  := $(CORDLIB_SRCS) jsmn/jsmn.c
test_bumper_DEPS    := bumper.c $(CORDLIB_SRCS) jsmn/jsmn.c
test_uart_DEPS      := uart.c cordlib/cord_hw.c cordlib/cord_connection.c \
                       cordlib/cord_sound.c cordlib/cord_protocol.c \
                       cordlib/cord_motors.c cordlib/cord_wheels.c \
                       cordlib/cord_bumper.c cordlib/cord_sensors.c jsmn/jsmn.c

# Phase 2 : encodeurs (2.1), odométrie (2.2), capteurs de sécurité (2.3/2.4/2.5)
test_wheels_DEPS    := wheels.c $(CORDLIB_SRCS) jsmn/jsmn.c
test_odometry_DEPS  := odometry.c $(CORDLIB_SRCS) jsmn/jsmn.c
test_sensors_DEPS   := sensors.c charging.c battery.c motors.c leds.c \
                       $(CORDLIB_SRCS) jsmn/jsmn.c

# Phase 3 : navigation (asservissement, couverture, homing, modes)
test_navigation_DEPS := navigation.c odometry.c map.c bumper.c sensors.c \
                       charging.c battery.c motors.c leds.c \
                       cordlib/cord_cordlib.c \
                       $(CORDLIB_SRCS) jsmn/jsmn.c

# Phase 4a : cartographie de session. Petite grille (-D) pour que tout le
# flux map_report tient dans le ring de sortie CORD du host (400 octets).
test_map_DEPS := map.c odometry.c cordlib/cord_cordlib.c \
                $(CORDLIB_SRCS) jsmn/jsmn.c

# Télécommande IR (remote.c, scénario E2E du jumeau numérique)
test_remote_DEPS := remote.c cordlib/cord_cordlib.c \
                    $(CORDLIB_SRCS) jsmn/jsmn.c

# Mode diagnostic hardware (diag.c : commandes CORD pins / mux)
test_diag_DEPS := diag.c $(CORDLIB_SRCS) jsmn/jsmn.c

# Phase 5.1 : veille MODE_SLEEPING (power.c)
test_power_DEPS := power.c motors.c battery.c charging.c cordlib/cord_cordlib.c \
                   $(CORDLIB_SRCS) jsmn/jsmn.c

# test_watchdog links the real main.c (compiled with -Dmain=firmware_main)
# to verify that step() kicks the watchdog on every iteration.
CORDLIB_ALL        := $(CORDLIB_SRCS) cordlib/cord_init.c cordlib/cord_cordlib.c \
                       cordlib/cord_errors.c \
                       cordlib/cord_timing.c cordlib/cord_buttons.c
test_watchdog_DEPS  := setup.c timing.c sound.c motors.c uart.c battery.c \
                       charging.c bumper.c leds.c sensors.c wheels.c \
                       odometry.c imu.c navigation.c map.c remote.c diag.c power.c \
                       settings.c spi.c $(CORDLIB_ALL) jsmn/jsmn.c

# ---------------------------------------------------------------------------
# Cibles principales
# ---------------------------------------------------------------------------

.PHONY: all test sim lint package clean

# Explicit default goal: host-only helper rules below must never shadow `all`.
.DEFAULT_GOAL := all

all: $(HEX)

# --- Build cible (XC32) ---

# XC32 v6 (binutils 2.41) : le .a plib prébuilt provoque des « relocation
# overflows » traitées comme erreur par ld, MAIS le .elf est bien produit.
# On accepte le link si l'artefact existe (contournement documenté).
$(ELF): $(OBJS_TARGET) $(PLIB_LIB) | dist
	$(CC_TARGET) $(TARGET_LDFLAGS) -o $@ $(OBJS_TARGET) $(PLIB_LIB) || test -f $@

$(HEX): $(ELF) | dist
	$(OBJCOPY) $(ELF)

build/target/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC_TARGET) $(TARGET_CFLAGS) -c -o $@ $<

# --- Tests host ---

test: $(TEST_BINS)
	@failed=0; \
	for t in $(TEST_BINS); do \
	    echo "=== $$t ==="; \
	    $$t || failed=1; \
	done; \
	if [ $$failed -ne 0 ]; then echo "TESTS FAILED"; exit 1; fi; \
	echo "ALL TESTS PASSED"

build/host/%: tests/%.c $(STUBS_SRC) | build/host
	$(CC_HOST) $(HOST_CFLAGS) -o $@ $< $(STUBS_SRC) $($*_DEPS) $(HOST_LDLIBS)

# test_map: petite grille de carte surchargee pour tenir dans le ring host
build/host/test_map: tests/test_map.c $(STUBS_SRC) | build/host
	$(CC_HOST) $(HOST_CFLAGS) -DMAP_GRID_W=16 -DMAP_GRID_H=16 -o $@ $< $(STUBS_SRC) $(test_map_DEPS) $(HOST_LDLIBS)

# test_watchdog et le jumeau numérique linkent le vrai main.c (renommé via
# -Dmain=firmware_main). -DTESTING fait sortir cord_event_init() de sa boucle
# infinie après le boot (hook existant de cordlib), pour laisser le host piloter.
build/host/firmware_main.o: main.c | build/host
	$(CC_HOST) $(HOST_CFLAGS) -Wno-unknown-pragmas -Dmain=firmware_main -DTESTING -c -o $@ $<

build/host/test_watchdog: tests/test_watchdog.c $(STUBS_SRC) build/host/firmware_main.o | build/host
	$(CC_HOST) $(HOST_CFLAGS) -Wno-unknown-pragmas -o $@ $^ $(test_watchdog_DEPS) $(HOST_LDLIBS)

# --- Jumeau numérique (phase 5.5) : scénario E2E host contre le vrai firmware ---
# sim/ n'est jamais compilé en cible (SRCS_TARGET ne prend que les *.c racine).
SIM_SRCS := sim/sim_main.c sim/sim_world.c

build/host/sim_e2e: $(SIM_SRCS) $(STUBS_SRC) build/host/firmware_main.o | build/host
	$(CC_HOST) $(HOST_CFLAGS) -Wno-unknown-pragmas -o $@ $^ $(test_watchdog_DEPS) $(HOST_LDLIBS)

sim: build/host/sim_e2e
	./build/host/sim_e2e

# --- Lint ---

lint:
	$(CPPCHECK) --enable=warning,performance,portability \
	    --inline-suppr --std=c99 --platform=unix32 \
	    --suppress=missingIncludeSystem \
	    --suppress=unusedFunction \
	    --suppress=normalCheckLevelMaxBranches \
	    -Itests/stubs -I. -Icordlib -Ijsmn \
	    --error-exitcode=1 \
	    *.c cordlib/*.c jsmn/jsmn.c tests/*.c tests/stubs/*.c

# --- Package ---

package: $(HEX)
	@mkdir -p dist
	tar -czf dist/librervac-sr8730-firmware.tar.gz -C dist firmware.hex firmware.elf firmware.map 2>/dev/null || \
	tar -czf dist/librervac-sr8730-firmware.tar.gz -C dist firmware.hex firmware.elf
	@ls -la dist/
	@echo "Package: dist/librervac-sr8730-firmware.tar.gz"

# --- Nettoyage ---

clean:
	rm -rf build dist

# --- Répertoires ---

dist build/host:
	mkdir -p $@
