SDK ?= $(HOME)/opt/mcp-sdk-gcc-15.2.0-linux-x86_64
BUILD_DIR ?= build
CFLAGS ?= -O2 -g
MCP_BYTECODE ?= 1

CC := $(SDK)/bin/m68k-elf-gcc
PGZ := $(SDK)/bin/elf2pgz
LANGUAGE_REFERENCE := output/pdf/MMBasic-Language-Reference-Foenix-MCP.pdf
MANUAL_DIR := references/manual
MANUAL_WORK := $(BUILD_DIR)/manual
# Use the native 32-bit integer instructions common to the 68040 and 68060,
# tuned for the dual-issue 68LC060 pipeline while remaining valid on 68LC040+.
MCP_ARCH := -m68020-60 -mtune=68060 -msoft-float
# BASIC stores token bytes in char buffers and uses legacy type punning.
# SDK integer-only printf handles diagnostics; BASIC formats its numbers itself.
MCP_CFLAGS := $(MCP_ARCH) -std=gnu11 -funsigned-char -fno-strict-aliasing \
              -ffunction-sections -fdata-sections -MMD -MP -DMCP \
              -Dsnprintf=sniprintf -Dsprintf=siprintf $(if $(filter 1,$(MCP_BYTECODE)),-DMCP_BYTECODE)
COMMON := MMBasic/MMBasic.c MMBasic/VM.c MMBasic/Bytecode.c MMBasic/Commands.c MMBasic/Functions.c \
          MMBasic/Operators.c DOS/Source/Memory.c mcp/FileIO.c mcp/Directory.c \
          mcp/Editor.c mcp/EditorScreen.c mcp/ScreenInput.c mcp/Keyboard.c mcp/FileManager.c \
          mcp/RTC.c mcp/Poke.c mcp/Font.c mcp/Conversion.c mcp/Wav.c mcp/Module.c mcp/hxcmod.c \
          mcp/Graphics.c mcp/GraphicsDraw.c mcp/GraphicsAssets.c mcp/PngDecode.c \
          mcp/Tick.c mcp/IntegerFast.c mcp/FloatMath.c mcp/SoftFloat.c mcp/FloatFormat.c mcp/FloatParse.c mcp/Serial.c mcp/Network.c mcp/Utilities.c mcp/Records.c mcp/Arrays.c mcp/LongString.c

.DEFAULT_GOAL := all
.PHONY: all mcp-gen1 mcp-gen2 manual test-mcp test-mcp-pcm test-mcp-graphics test-mcp-compat test-mcp-audio test-mcp-mp3 test-mcp-network clean
all: mcp-gen1 mcp-gen2

PORTS := mcp-gen1 mcp-gen2
MAIN_OBJECTS := $(PORTS:mcp-%=$(BUILD_DIR)/mcp/Main-%.o)
AUDIO_OBJECTS := $(PORTS:mcp-%=$(BUILD_DIR)/mcp/Audio-%.o)
GFX_OBJECTS := $(PORTS:mcp-%=$(BUILD_DIR)/mcp/GraphicsHW-%.o)
MP3_OBJECT := $(BUILD_DIR)/mcp/mcp/Mp3.o
AUDIO_CACHE := $(BUILD_DIR)/mcp/AudioCache.o
INTEGER_MATH := $(BUILD_DIR)/mcp/IntegerMath.o
NETWORK_TRAP := $(BUILD_DIR)/mcp/NetworkTrap.o
INTEGER_WRAPS := -Wl,--wrap=__muldi3,--wrap=__divdi3,--wrap=__moddi3,--wrap=__udivdi3,--wrap=__umoddi3
FLOAT_WRAPS := -Wl,--wrap=__floatsisf,--wrap=__floatunsisf,--wrap=__fixsfsi,--wrap=__fixunssfsi,--wrap=__unordsf2
AUDIO_LINK := $(BUILD_DIR)/mcp/audio-link/mcp.ld
mcp_empty :=
mcp_space := $(mcp_empty) $(mcp_empty)
SDK_LINK_SCRIPT := $(SDK)/m68k-elf/lib/mcp.ld
ELF_FILES := $(PORTS:%=$(BUILD_DIR)/%.elf)
PGZ_FILES := $(PORTS:%=$(BUILD_DIR)/%/basic.pgz)
ZIP_FILES := $(PORTS:%=$(BUILD_DIR)/mmbasic-%.zip)
SAMPLE_FILES := $(shell find samples -type f ! -path '*/__pycache__/*' ! -name '*.pyc' | sort)

COMMON_OBJECTS := $(COMMON:%.c=$(BUILD_DIR)/mcp/%.o)
$(PORTS): %: $(BUILD_DIR)/mmbasic-%.zip

test-mcp: $(PGZ_FILES)
	unshare -Urn sh -c 'ip link set lo up && exec python3 tests/mcp/run.py "$$@"' sh "$(BUILD_DIR)"

test-mcp-graphics: $(PGZ_FILES)
	PYTHONDONTWRITEBYTECODE=1 unshare -Urn sh -c 'ip link set lo up && exec python3 tests/mcp/graphics.py "$$@"' sh "$(BUILD_DIR)"

test-mcp-compat: $(PGZ_FILES)
	PYTHONDONTWRITEBYTECODE=1 unshare -Urn sh -c 'ip link set lo up && exec python3 tests/mcp/compat.py "$$@"' sh "$(BUILD_DIR)"

test-mcp-pcm:
	PYTHONDONTWRITEBYTECODE=1 unshare -Urn sh -c 'ip link set lo up && exec python3 tests/mcp/pcm_probe.py "$$@"' sh "$(BUILD_DIR)" "$(SDK)"

test-mcp-audio test-mcp-mp3: $(PGZ_FILES)
	PYTHONDONTWRITEBYTECODE=1 unshare -Urn sh -c 'ip link set lo up && exec python3 tests/mcp/audio.py "$$@"' sh "$(BUILD_DIR)" $(if $(filter test-mcp-mp3,$@),--mp3)

test-mcp-network: $(PGZ_FILES)
	PYTHONDONTWRITEBYTECODE=1 python3 tests/mcp/network.py "$(BUILD_DIR)"

$(BUILD_DIR)/mcp/%.o: %.c Makefile
	@mkdir -p "$(@D)"
	"$(CC)" $(CPPFLAGS) $(CFLAGS) $(MCP_CFLAGS) -c "$<" -o "$@"

$(MAIN_OBJECTS): $(BUILD_DIR)/mcp/Main-%.o: mcp/Main.c Makefile
	@mkdir -p "$(@D)"
	"$(CC)" $(CPPFLAGS) $(CFLAGS) $(MCP_CFLAGS) -DMCP_PORT='"mcp-$*"' -DMCP_GENERATION=$(patsubst gen%,%,$*) -c "$<" -o "$@"

$(AUDIO_OBJECTS): $(BUILD_DIR)/mcp/Audio-%.o: mcp/Audio.c Makefile
	@mkdir -p "$(@D)"
	"$(CC)" $(CPPFLAGS) $(CFLAGS) $(MCP_CFLAGS) -DMCP_GENERATION=$(patsubst gen%,%,$*) -c "$<" -o "$@"

$(GFX_OBJECTS): $(BUILD_DIR)/mcp/GraphicsHW-%.o: mcp/GraphicsHW.c Makefile
	@mkdir -p "$(@D)"
	"$(CC)" $(CPPFLAGS) $(CFLAGS) $(MCP_CFLAGS) -DMCP_GENERATION=$(patsubst gen%,%,$*) -c "$<" -o "$@"

$(INTEGER_MATH): mcp/IntegerMath.S Makefile
	@mkdir -p "$(@D)"
	"$(CC)" -m68040 -c "$<" -o "$@"

$(AUDIO_CACHE): mcp/AudioCache.S Makefile
	@mkdir -p "$(@D)"
	"$(CC)" -m68040 -c "$<" -o "$@"

$(NETWORK_TRAP): mcp/NetworkTrap.S Makefile
	@mkdir -p "$(@D)"
	"$(CC)" -m68040 -c "$<" -o "$@"

$(AUDIO_LINK): scripts/pcm_link.py $(subst $(mcp_space),\ ,$(SDK_LINK_SCRIPT))
	@mkdir -p "$(@D)"
	python3 "$<" "$(SDK_LINK_SCRIPT)" "$@"

$(BUILD_DIR)/mcp/graphics-link-gen1/mcp.ld: scripts/graphics_link.py $(subst $(mcp_space),\ ,$(SDK_LINK_SCRIPT))
	@mkdir -p "$(@D)"
	python3 "$<" "$(SDK_LINK_SCRIPT)" "$@" 1

$(BUILD_DIR)/mcp/graphics-link-gen2/mcp.ld: scripts/graphics_link.py $(AUDIO_LINK)
	@mkdir -p "$(@D)"
	python3 "$<" "$(AUDIO_LINK)" "$@" 2

manual:
	node scripts/build-reference.cjs --src "$(MANUAL_DIR)" --work "$(MANUAL_WORK)" "$(LANGUAGE_REFERENCE)"

$(BUILD_DIR)/mcp-gen2.elf: $(MP3_OBJECT)
$(PGZ_FILES): MCP_PGZ_FLAGS := --address-bits 32

$(ELF_FILES): $(BUILD_DIR)/mcp-%.elf: $(BUILD_DIR)/mcp/Main-%.o $(BUILD_DIR)/mcp/Audio-%.o $(AUDIO_CACHE) $(INTEGER_MATH) $(NETWORK_TRAP) $(BUILD_DIR)/mcp/GraphicsHW-%.o $(BUILD_DIR)/mcp/graphics-link-%/mcp.ld $(COMMON_OBJECTS) Makefile
	"$(CC)" $(MCP_ARCH) --specs="$(SDK)/m68k-elf/lib/mcp.specs" \
	    -B "$(abspath $(BUILD_DIR)/mcp/graphics-link-$*)/" $(LDFLAGS) $(INTEGER_WRAPS) $(FLOAT_WRAPS) -Wl,-Map,"$(@:.elf=.map)" -o "$@" $(filter %.o,$^) -lm

$(PGZ_FILES): $(BUILD_DIR)/%/basic.pgz: $(BUILD_DIR)/%.elf
	@mkdir -p "$(@D)"
	"$(PGZ)" $(MCP_PGZ_FLAGS) "$<" "$@"

$(ZIP_FILES): $(BUILD_DIR)/mmbasic-%.zip: $(BUILD_DIR)/%/basic.pgz $(LANGUAGE_REFERENCE) LICENSE $(SAMPLE_FILES) Makefile
	@set -e; \
	dir=$$(mktemp -d "$(@D)/.mmbasic-zip.XXXXXX"); \
	trap 'rm -rf "$$dir"' EXIT; \
	python3 -c 'import os, sys, zipfile; out, pgz, pdf, *files = sys.argv[1:]; z = zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED); z.write(pgz, os.path.basename(pgz)); z.write(pdf, os.path.basename(pdf)); [z.write(f, f) for f in files]; z.close()' "$$dir/$(@F)" "$<" "$(LANGUAGE_REFERENCE)" LICENSE $(SAMPLE_FILES); \
	mv "$$dir/$(@F)" "$@"

-include $(COMMON_OBJECTS:.o=.d) $(MAIN_OBJECTS:.o=.d) $(AUDIO_OBJECTS:.o=.d) $(MP3_OBJECT:.o=.d) $(GFX_OBJECTS:.o=.d)

clean:
	$(RM) -r "$(BUILD_DIR)/mcp"
	$(RM) $(foreach file,$(ELF_FILES) $(ELF_FILES:.elf=.map) $(PGZ_FILES) $(ZIP_FILES),"$(file)")
