# TRASH (.psyn) for Polyend Tracker Community Edition.
#
#   make              build build/TRASH.psyn  (needs Arm GNU 10.3; GCC 15 breaks the SDK bridge)
#   make host-test    build + run the native macOS harness (renders WAVs to build/host/)
#   make probe        native tuning probe for all 24 models at 44.1 kHz
#   make install      copy TRASH.psyn to the mounted Tracker SD card
#
# Override paths with CE=<tracker-ce checkout> TOOLCHAIN=<prefix> SD=<mount point>.

ROOT       := $(abspath $(dir $(lastword $(MAKEFILE_LIST))))
CE         ?= $(ROOT)/vendor/tracker-ce
TOOLCHAIN  ?= $(ROOT)/vendor/agt-10.3/bin/arm-none-eabi-
SD         ?= /Volumes/TRACKER_P
BUILD      := $(ROOT)/build
MI         := $(ROOT)/third_party/mi
SDK        := $(CE)/synth-plugin-sdk

CXX        := $(TOOLCHAIN)g++
SIZE       := $(TOOLCHAIN)size
PYTHON     ?= python3

PLAITS_DEFS := -DPLAITS_SAMPLE_RATE=44100.0f -DPLAITS_SAMPLE_RATE_IS_EXACT

SDK_INCLUDES := -I$(SDK)/include -I$(CE)/synth/include -I$(CE)/synth/config \
                -I$(CE)/util/include -I$(CE)/util/3rdparty \
                -I$(CE)/thirdparty/boost/include -I$(CE)/thirdparty/enum_util/include

# Same code-generation flags as synth-plugin-sdk/Makefile (v1.1.1).
ARCH_FLAGS := -mcpu=cortex-m7 -mthumb -mfloat-abi=hard -mfpu=fpv5-sp-d16 \
              -mfp16-format=ieee -mword-relocations
COMMON     := -std=gnu++20 -includecstdint -felide-constructors -Wno-psabi \
              -fno-exceptions -fno-rtti -fno-use-cxa-atexit -fno-threadsafe-statics \
              -fcheck-new -fno-builtin -fno-common \
              -ffunction-sections -fdata-sections -ffreestanding \
              -fsingle-precision-constant -ffast-math -O3 -DNDEBUG -MP \
              $(ARCH_FLAGS) -DPRODUCT=WAVE -DPRODUCT_WAVE $(PLAITS_DEFS)

# gnu++20, not c++20: newlib only defines M_PI (used throughout Plaits) outside strict ANSI.
# Plaits headers are -isystem for the engine so their warnings do not bury ours.
# Dependency files: -MD for the engine, because -MMD drops headers found via -isystem, which
# is every Plaits header the engine inlines. Missing those once shipped a stale binary.
ENGINE_FLAGS := $(COMMON) -MD -Wall -Wextra -isystem $(MI) $(SDK_INCLUDES)
MI_FLAGS     := $(COMMON) -MMD -I$(MI) -w

LDFLAGS    := -nostartfiles --specs=nano.specs -T$(SDK)/tools/psyn.ld \
              -Wl,--gc-sections -Wl,--emit-relocs \
              -Wl,--wrap=malloc -Wl,--wrap=free -Wl,--wrap=calloc \
              -Wl,--wrap=_malloc_r -Wl,--wrap=_free_r -Wl,--wrap=_calloc_r \
              -Wl,-Map=$(BUILD)/TRASH.map

MI_SRCS    := $(shell find $(MI) -name '*.cc' | sort)
MI_HDRS    := $(shell find $(MI) -name '*.h' | sort)
MI_OBJS    := $(patsubst $(MI)/%.cc,$(BUILD)/arm/mi/%.o,$(MI_SRCS))
ENGINE_OBJ := $(BUILD)/arm/macro_osc.o

all: $(BUILD)/TRASH.psyn

# Every object also depends on the headers it includes (-MMD .d files) and on this Makefile.
-include $(MI_OBJS:.o=.d) $(ENGINE_OBJ:.o=.d)

$(BUILD)/arm/mi/%.o: $(MI)/%.cc $(ROOT)/Makefile
	@mkdir -p $(dir $@)
	$(CXX) $(MI_FLAGS) -c $< -o $@

$(ENGINE_OBJ): $(ROOT)/engines/macro_osc.cpp $(SDK)/include/psyn/psyn_cpp_bridge.h $(ROOT)/Makefile
	@mkdir -p $(dir $@)
	$(CXX) $(ENGINE_FLAGS) -c $< -o $@

# The engine object goes first so .text.psyn_plugin_entry sits at the image start.
$(BUILD)/TRASH.elf: $(ENGINE_OBJ) $(MI_OBJS) $(SDK)/tools/psyn.ld
	$(CXX) $(ARCH_FLAGS) $(ENGINE_OBJ) $(MI_OBJS) $(LDFLAGS) -o $@
	$(SIZE) $@

# Fixed instrument type ID. With 0 the loader numbers plugins 100, 101, ... in filename
# order, so installing or removing any .psyn that sorts earlier renumbers this one, and
# this plugin would renumber others that sort after it. Saved patches and projects store
# the ID. Factory engines use 1-12. 700 is far from the dynamic counter, which also skips
# registered IDs. Never change it once patches exist.
TYPE_ID    := 700

$(BUILD)/TRASH.psyn: $(BUILD)/TRASH.elf $(SDK)/tools/psyn_builder.py $(ROOT)/Makefile
	$(PYTHON) $(SDK)/tools/psyn_builder.py \
		--elf $< \
		--out $@ \
		--code-name "TRASH" \
		--display-name "TRASH" \
		--patch-folder "TRASH" \
		--type-id-wave $(TYPE_ID) \
		--type-id-play-tracker $(TYPE_ID) \
		--default-voices 4 \
		--max-voices 8 \
		--output-channels 2 \
		--renders-aux 0 \
		--has-sample-slots 0 \
		--supports-idle-sleep 1 \
		--has-voice-tick-idle 0 \
		--has-randomize-patch 1

# ---- Native macOS harness ----------------------------------------------------
HOST_CXX   ?= clang++
HOST_FLAGS := -std=c++20 -O2 -DTEST -DPRODUCT=WAVE -DPRODUCT_WAVE -DTINY_OPTIONAL_x64 \
              '-D_GLIBCXX_THROW_OR_ABORT(x)=throw x' $(PLAITS_DEFS) -I$(MI) $(SDK_INCLUDES)

# The plugin and Plaits compiled once for the host; the tests and the preset tool link against it.
ENGINE_HDRS := $(wildcard $(ROOT)/engines/*.h) $(ROOT)/third_party/polyend/wt_envelopes.h
HOST_MI_OBJS := $(patsubst $(MI)/%.cc,$(BUILD)/host/mi/%.o,$(MI_SRCS))

$(BUILD)/host/mi/%.o: $(MI)/%.cc $(MI_HDRS) $(ROOT)/Makefile
	@mkdir -p $(dir $@)
	$(HOST_CXX) $(HOST_FLAGS) -w -c $< -o $@

$(BUILD)/host/macro_osc.o: $(ROOT)/engines/macro_osc.cpp $(ENGINE_HDRS) $(MI_HDRS) $(ROOT)/Makefile
	@mkdir -p $(dir $@)
	$(HOST_CXX) $(HOST_FLAGS) -w -c $< -o $@

HOST_PLUGIN := $(BUILD)/host/macro_osc.o $(HOST_MI_OBJS)

$(BUILD)/host/host_test.o: $(ROOT)/host-test/host_test.cpp $(ROOT)/host-test/harness.h $(ROOT)/Makefile
	@mkdir -p $(dir $@)
	$(HOST_CXX) $(HOST_FLAGS) -w -c $< -o $@

$(BUILD)/host/macro_host_test: $(BUILD)/host/host_test.o $(HOST_PLUGIN)
	$(HOST_CXX) $^ -o $@

# Breaks the engine one way at a time and confirms the tests notice (see tools/mutate.py).
mutate: $(BUILD)/host/host_test.o $(HOST_MI_OBJS)
	MUTATE_FLAGS="$(HOST_FLAGS)" $(PYTHON) $(ROOT)/tools/mutate.py $(BUILD)/host/host_test.o $(HOST_MI_OBJS)

$(BUILD)/host/macro_tool: $(ROOT)/tools/macro_tool.cpp $(ROOT)/host-test/harness.h $(HOST_PLUGIN)
	$(HOST_CXX) $(HOST_FLAGS) -w -I$(ROOT)/host-test $< $(HOST_PLUGIN) -o $@

host-test: $(BUILD)/host/macro_host_test
	cd $(BUILD)/host && ./macro_host_test

$(BUILD)/host/tuning_probe: $(ROOT)/host-test/tuning_probe.cpp $(MI_SRCS) $(MI_HDRS) $(ROOT)/Makefile
	@mkdir -p $(dir $@)
	$(HOST_CXX) -std=c++17 -O2 -DTEST $(PLAITS_DEFS) -I$(MI) -w $(ROOT)/host-test/tuning_probe.cpp $(MI_SRCS) -o $@

probe: $(BUILD)/host/tuning_probe
	$(BUILD)/host/tuning_probe

# Install always ships a clean build: make 3.81 compares timestamps to the second, so an
# edit landing in the same second as a build can be missed by an incremental build.
# Parity of the ported Tracker wavetable shapes with the firmware's own code (see tools/).
FW_WT := $(CE)/core/source/mtWavetableEnvelopes.cpp
$(BUILD)/host/firmware_wt.inc: $(FW_WT) $(ROOT)/Makefile
	@mkdir -p $(dir $@)
	sed -n '/^static constexpr float kPi/,/^}/p;/^AUDIO_CORE_FLASH int8_t unpackWarp/,/^}/p;/^AUDIO_CORE_FLASH uint8_t packWarpXY/,/^}/p;/^void initWavetableEnvelopes/,/^}/p;/^AUDIO_CORE_FLASH float evalWavetableEnvelopeFloat/,/^}/p' $(FW_WT) > $@
	@grep -q 'void initWavetableEnvelopes' $@ && grep -q 'evalWavetableEnvelopeFloat' $@ || { echo "extraction failed"; exit 1; }

$(BUILD)/host/wt_parity: $(ROOT)/tools/wt_parity.cpp $(ROOT)/third_party/polyend/wt_envelopes.h $(BUILD)/host/firmware_wt.inc
	$(HOST_CXX) -std=c++17 -O1 -I$(BUILD)/host -I$(ROOT)/third_party/polyend -I$(SDK)/include $(ROOT)/tools/wt_parity.cpp -o $@

parity: $(BUILD)/host/wt_parity
	$(BUILD)/host/wt_parity

check: host-test probe parity

# Factory presets: encoded by tools/presets.py, checked with the firmware's own patch decoder
# (Patch.pb.c + nanopb from vendor/tracker-ce), rendered from the decoded values.
NANOPB := $(CE)/util/3rdparty/nanopb
$(BUILD)/host/patch_decode: $(ROOT)/tools/patch_decode.c
	@mkdir -p $(dir $@)
	clang -std=c11 -O1 -w -I$(NANOPB) -I$(CE)/synth -I$(CE)/synth/source $< $(NANOPB)/pb_decode.c $(NANOPB)/pb_common.c \
		$(CE)/synth/source/patch/Patch.pb.c $(CE)/synth/source/sequencer/Sequence.pb.c -o $@

presets: $(BUILD)/host/macro_tool $(BUILD)/host/patch_decode
	rm -rf $(BUILD)/presets
	$(PYTHON) $(ROOT)/tools/presets.py

# Tracker+ firmware with the wavetable tile icons: firmware/wt-icons.patch applied to the
# tracker-ce v1.1.1 source in vendor/, built with the same toolchain. Flashing it is a separate,
# manual step (see docs/build.md, "Wavetable tile icons").
FW_SRC := $(BUILD)/firmware/tracker-ce
FW_NAME := TrackerPlus_CE_1.1.1_wticons.ptf
firmware:
	git -C $(CE) worktree remove --force $(FW_SRC) 2>/dev/null; rm -rf $(FW_SRC)
	@mkdir -p $(BUILD)/firmware
	git -C $(CE) worktree add --detach $(FW_SRC) HEAD
	git -C $(FW_SRC) apply $(ROOT)/firmware/wt-icons.patch
	$(MAKE) -C $(FW_SRC) plus TOOLCHAIN=$(TOOLCHAIN) PLUS_POSTFIX=CE_1.1.1_wticons
	/bin/cp $(FW_SRC)/build/$(FW_NAME) $(BUILD)/firmware/$(FW_NAME)
	@echo "Built $(BUILD)/firmware/$(FW_NAME)"

install:
	@test -d "$(SD)/System/Synths" || { echo "No $(SD)/System/Synths - is the Tracker SD card mounted?"; exit 1; }
	@test ! -e "$(SD)/System/Synths/MACRO.psyn" || { echo "Back up and remove MACRO.psyn first. It shares instrument ID 700 with TRASH."; exit 1; }
	$(MAKE) clean
	$(MAKE) all
	$(MAKE) presets
	/bin/cp -X $(BUILD)/TRASH.psyn "$(SD)/System/Synths/TRASH.psyn"
	cmp $(BUILD)/TRASH.psyn "$(SD)/System/Synths/TRASH.psyn" && echo "Installed and verified $(SD)/System/Synths/TRASH.psyn"
	mkdir -p "$(SD)/System/Synths/Patches/TRASH"
	rsync -r --delete --exclude '._*' $(BUILD)/presets/TRASH/ "$(SD)/System/Synths/Patches/TRASH/"
	# macOS writes ._<name> AppleDouble files on FAT; the Tracker would list them as patches.
	dot_clean -m "$(SD)/System/Synths" || true
	find "$(SD)/System/Synths/Patches/TRASH" -name '._*' -delete
	@test "$$(find "$(SD)/System/Synths/Patches/TRASH" -name '._*' | wc -l | tr -d ' ')" = 0 || { echo "AppleDouble files remain on the card"; exit 1; }
	diff -r -x '._*' $(BUILD)/presets/TRASH "$(SD)/System/Synths/Patches/TRASH" && echo "Installed and verified $$(find $(BUILD)/presets/TRASH -name '*.patch' | wc -l | tr -d ' ') presets"

# Keeps build/firmware: the patched firmware takes minutes to build and install runs clean.
clean:
	@mkdir -p $(BUILD)
	find $(BUILD) -mindepth 1 -maxdepth 1 ! -name firmware -exec rm -rf {} +

.PHONY: all host-test probe parity check mutate presets firmware install clean
