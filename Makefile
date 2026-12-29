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
include $(DEVKITARM)/3ds_rules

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
# Top-level targets
#---------------------------------------------------------------------------------
.PHONY: all clean dirs

all: dirs $(OUT_3DSX) $(OUT_3DS) $(OUT_CIA)
	@echo "=========================================="
	@echo "BUILD COMPLETE:"
	@ls -lh $(OUT_3DSX) $(OUT_3DS) $(OUT_CIA)
	@echo "=========================================="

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

clean:
	@rm -rf $(BUILD) $(OUTPUT_DIR)
	@echo "[CLEAN] Removed $(BUILD) and $(OUTPUT_DIR)"
