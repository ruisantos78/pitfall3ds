#---------------------------------------------------------------------------------
.SUFFIXES:
#---------------------------------------------------------------------------------

DEVKITPRO ?= /opt/devkitpro
DEVKITARM ?= $(DEVKITPRO)/devkitARM
export DEVKITPRO
export DEVKITARM
export PATH := $(DEVKITPRO)/tools/bin:$(DEVKITARM)/bin:$(PATH)

ifeq ($(strip $(DEVKITARM)),)
$(error "Please set DEVKITARM in your environment. export DEVKITARM=<path to>devkitARM")
endif

TOPDIR ?= $(CURDIR)
ifneq ($(wildcard $(DEVKITARM)/3ds_rules),)
include $(DEVKITARM)/3ds_rules
endif

#---------------------------------------------------------------------------------
# Project configuration
#---------------------------------------------------------------------------------
TARGET          := pitfall3d
BUILD           := build
OUTPUT_DIR      := output
SOURCES         := source
GRAPHICS        := gfx
META            := meta
INCLUDES        := source

APP_TITLE       := Pitfall 3DS
APP_DESCRIPTION := First-Person Retro Voxel Port for Nintendo 3DS
APP_AUTHOR      := ruisantos / cortana-ai
ICON_PNG        := $(CURDIR)/$(META)/icon.png
BANNER_PNG      := $(CURDIR)/$(META)/banner.png
BANNER_WAV      := $(CURDIR)/$(META)/banner.wav
RSF_FILE        := $(CURDIR)/pitfall3d.rsf

#---------------------------------------------------------------------------------
# Compiler & linker options (ARM11 MPCore / PICA200)
#---------------------------------------------------------------------------------
ARCH     := -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft

CFLAGS   := -O2 -Wall -Wextra -Wno-unused-parameter -mword-relocations \
            -ffunction-sections -fdata-sections $(ARCH) -D__3DS__ \
            -I$(CTRULIB)/include -I$(CURDIR)/$(BUILD) -I$(CURDIR)/$(INCLUDES)

CXXFLAGS := $(CFLAGS) -std=gnu++17 -fno-rtti -fno-exceptions
ASFLAGS  := $(ARCH)
LDFLAGS  := -specs=3dsx.specs $(ARCH) -Wl,--gc-sections -Wl,-Map,$(CURDIR)/$(BUILD)/$(TARGET).map
LIBPATHS := -L$(CTRULIB)/lib
LIBS     := -lcitro2d -lcitro3d -lctru -lm

#---------------------------------------------------------------------------------
# Source discovery
#---------------------------------------------------------------------------------
CPPFILES  := $(wildcard $(SOURCES)/*.cpp)
PICAFILES := $(wildcard $(SOURCES)/*.v.pica)
T3SFILES  := $(wildcard $(GRAPHICS)/*.t3s)

OBJ_CPP   := $(patsubst $(SOURCES)/%.cpp,$(BUILD)/%.o,$(CPPFILES))
SHBINS    := $(patsubst $(SOURCES)/%.v.pica,$(BUILD)/%.shbin,$(PICAFILES))
OBJ_SHBIN := $(patsubst $(BUILD)/%.shbin,$(BUILD)/%_shbin.o,$(SHBINS))
HDR_SHBIN := $(patsubst $(BUILD)/%.shbin,$(BUILD)/%_shbin.h,$(SHBINS))

T3XS      := $(patsubst $(GRAPHICS)/%.t3s,$(BUILD)/%.t3x,$(T3SFILES))
OBJ_T3X   := $(patsubst $(BUILD)/%.t3x,$(BUILD)/%_t3x.o,$(T3XS))
HDR_T3X   := $(patsubst $(BUILD)/%.t3x,$(BUILD)/%_t3x.h,$(T3XS))

ALL_OBJS  := $(OBJ_CPP) $(OBJ_SHBIN) $(OBJ_T3X)

OUT_ELF   := $(BUILD)/$(TARGET).elf
OUT_SMDH  := $(BUILD)/$(TARGET).smdh
OUT_BNR   := $(BUILD)/banner.bnr
OUT_3DSX  := $(OUTPUT_DIR)/$(TARGET).3dsx
OUT_3DS   := $(OUTPUT_DIR)/$(TARGET).3ds
OUT_CIA   := $(OUTPUT_DIR)/$(TARGET).cia

#---------------------------------------------------------------------------------
# Top-level targets (3DS + WebAssembly)
#---------------------------------------------------------------------------------
EMSDK_LOCAL     := /Volumes/Users/ruisantos/Sandboxes/.tools/emsdk
EMXX            ?= $(shell command -v em++ 2>/dev/null || echo $(EMSDK_LOCAL)/upstream/emscripten/em++)
WEB_DIST        := web/dist
WEB_PORT        ?= 8080
WEB_CORE_CPPS   := $(SOURCES)/world.cpp $(SOURCES)/player.cpp $(SOURCES)/voxel_mesh.cpp \
                   $(SOURCES)/models.cpp $(SOURCES)/scene_renderer.cpp
WEB_PLAT_CPPS   := web/gfx_webgl2.cpp web/audio_web.cpp web/main_web.cpp
WEB_HEADERS     := $(wildcard $(SOURCES)/*.hpp)
WEB_FLAGS       := -O2 -std=gnu++17 -fno-rtti -fno-exceptions -Wall -Wextra -Wno-unused-parameter -I$(CURDIR)/$(INCLUDES) \
                   -sUSE_WEBGL2=1 -sFULL_ES3=1 -sALLOW_MEMORY_GROWTH=1 -sENVIRONMENT=web \
                   -sEXPORTED_RUNTIME_METHODS='["cwrap"]'

.PHONY: all 3ds web run clean clean-3ds clean-web dirs

all: 3ds

3ds:
	@if [ ! -f "$(DEVKITARM)/3ds_rules" ]; then \
		echo "Error: devkitARM not found at $(DEVKITARM). Set DEVKITPRO/DEVKITARM to build 3DS targets."; \
		exit 1; \
	fi
	@$(MAKE) --no-print-directory dirs $(OUT_3DSX) $(OUT_3DS) $(OUT_CIA)
	@echo "=========================================="
	@echo "3DS BUILD COMPLETE:"
	@ls -lh $(OUT_3DSX) $(OUT_3DS) $(OUT_CIA)
	@echo "=========================================="

web: $(WEB_CORE_CPPS) $(WEB_PLAT_CPPS) $(WEB_HEADERS) web/index.html web/style.css web/app.js web/favicon.svg
	@mkdir -p $(WEB_DIST)
	@echo "[WASM] Compiling unified C++17 engine + WebGL2 + WebAudio -> $(WEB_DIST)/pitfall3d.js"
	@if [ -d "$(EMSDK_LOCAL)" ]; then \
		mkdir -p /Volumes/Users/ruisantos/Sandboxes/.tools/tmp /Volumes/Users/ruisantos/Sandboxes/.tools/em_cache; \
		TMPDIR=$${TMPDIR:-/Volumes/Users/ruisantos/Sandboxes/.tools/tmp} \
		EM_CACHE=$${EM_CACHE:-/Volumes/Users/ruisantos/Sandboxes/.tools/em_cache} \
		$(EMXX) $(WEB_FLAGS) $(WEB_CORE_CPPS) $(WEB_PLAT_CPPS) -o $(WEB_DIST)/pitfall3d.js; \
	else \
		$(EMXX) $(WEB_FLAGS) $(WEB_CORE_CPPS) $(WEB_PLAT_CPPS) -o $(WEB_DIST)/pitfall3d.js; \
	fi
	@cp web/index.html web/style.css web/app.js web/favicon.svg $(WEB_DIST)/
	@echo "=========================================="
	@echo "WEB WASM BUILD COMPLETE:"
	@ls -lh $(WEB_DIST)/
	@echo "=========================================="

run: web
	@echo "Serving Pitfall 3DS WebAssembly at http://localhost:$(WEB_PORT) (Ctrl+C to stop)"
	@python3 -m http.server -d $(WEB_DIST) $(WEB_PORT)

dirs:
	@mkdir -p $(BUILD) $(OUTPUT_DIR)

# 1. PICA200 Vertex Shader compilation (picasso -> bin2s)
.PRECIOUS: $(BUILD)/%.shbin $(BUILD)/%.t3x

$(BUILD)/%.shbin: $(SOURCES)/%.v.pica | dirs
	@echo "[PICA] $< -> $@"
	@picasso -o $@ $<

$(BUILD)/%_shbin.o $(BUILD)/%_shbin.h: $(BUILD)/%.shbin
	@echo "[BIN2S] $<"
	@(cd $(BUILD) && bin2s -H $*_shbin.h $*.shbin > $*_shbin.s)
	@$(CC) $(ASFLAGS) -c -o $(BUILD)/$*_shbin.o $(BUILD)/$*_shbin.s

# 2. Power-of-two texture conversion (tex3ds -> bin2s)
$(BUILD)/%.t3x: $(GRAPHICS)/%.t3s | dirs
	@echo "[TEX3DS] $< -> $@"
	@(cd $(GRAPHICS) && tex3ds -i $*.t3s -o $(CURDIR)/$@)

$(BUILD)/%_t3x.o $(BUILD)/%_t3x.h: $(BUILD)/%.t3x
	@echo "[BIN2S] $<"
	@(cd $(BUILD) && bin2s -H $*_t3x.h $*.t3x > $*_t3x.s)
	@$(CC) $(ASFLAGS) -c -o $(BUILD)/$*_t3x.o $(BUILD)/$*_t3x.s

# 3. C++17 compilation (depends on generated shader & texture headers)
$(BUILD)/%.o: $(SOURCES)/%.cpp $(wildcard $(SOURCES)/*.hpp) $(HDR_SHBIN) $(HDR_T3X) | dirs
	@echo "[CXX] $<"
	@$(CXX) $(CXXFLAGS) -c $< -o $@

# 4. Link ELF
$(OUT_ELF): $(ALL_OBJS)
	@echo "[LINK] $@"
	@$(CXX) $(LDFLAGS) $(ALL_OBJS) $(LIBPATHS) $(LIBS) -o $@
	@arm-none-eabi-size $@

# 5. Homebrew SMDH & Banner (bannertool)
$(OUT_SMDH): $(ICON_PNG) | dirs
	@echo "[BANNERTOOL] makesmdh -> $@"
	@bannertool makesmdh -s "$(APP_TITLE)" -l "$(APP_DESCRIPTION)" -p "$(APP_AUTHOR)" -i $(ICON_PNG) -o $@ -f visible,allow3d,recordusage

$(OUT_BNR): $(BANNER_PNG) $(BANNER_WAV) | dirs
	@echo "[BANNERTOOL] makebanner -> $@"
	@bannertool makebanner -i $(BANNER_PNG) -a $(BANNER_WAV) -o $@

# 6. Homebrew Launcher executable (.3dsx)
$(OUT_3DSX): $(OUT_ELF) $(OUT_SMDH)
	@echo "[3DSXTOOL] $@"
	@3dsxtool $(OUT_ELF) $@ --smdh=$(OUT_SMDH)

# 7. Flashcart CCI ROM (.3ds via makerom)
$(OUT_3DS): $(OUT_ELF) $(OUT_SMDH) $(OUT_BNR) $(RSF_FILE)
	@echo "[MAKEROM] $@"
	@makerom -f cci -o $@ -rsf $(RSF_FILE) -elf $(OUT_ELF) -icon $(OUT_SMDH) -banner $(OUT_BNR)

# 8. Installable CIA package (.cia via makerom)
$(OUT_CIA): $(OUT_ELF) $(OUT_SMDH) $(OUT_BNR) $(RSF_FILE)
	@echo "[MAKEROM-CIA] $@"
	@makerom -f cia -o $@ -rsf $(RSF_FILE) -elf $(OUT_ELF) -icon $(OUT_SMDH) -banner $(OUT_BNR)

clean-3ds:
	@rm -rf $(BUILD) $(OUTPUT_DIR)
	@echo "[CLEAN-3DS] Removed $(BUILD) and $(OUTPUT_DIR)"

clean-web:
	@rm -rf $(WEB_DIST)
	@echo "[CLEAN-WEB] Removed $(WEB_DIST)"

clean: clean-3ds clean-web
