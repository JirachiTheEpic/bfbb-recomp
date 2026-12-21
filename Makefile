# Battle for Bikini Bottom (GameCube, NTSC-U) static recompilation project.
# Drives DolRecomp (PowerPC to C) and ModernGekko (GameCube runtime).
# SHELL is left unset so Windows make can find sh.exe from Git Bash or MSYS2.
# On Linux and macOS, make uses /bin/sh by default.

DOLRECOMP_DIR     := lib/DolRecomp
MODERNGEKKO_DIR   := lib/ModernGekko
DOLRECOMP_BUILD   := $(DOLRECOMP_DIR)/build
MODERNGEKKO_BUILD := $(MODERNGEKKO_DIR)/build

DOLRECOMP_BIN        := $(DOLRECOMP_BUILD)/dolrecomp
MODERNGEKKO_PORT_BIN := $(MODERNGEKKO_BUILD)/moderngekko-port

GAME_TITLE   := SpongeBob SquarePants: Battle for Bikini Bottom
GAME_ID      := GQPE78
EXTRACTED_ROOT := extracted
EXTRACTED_DIR  := $(EXTRACTED_ROOT)/$(GAME_ID)
MODULES_DIR    := build/modules

JOBS ?= $(shell nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 4)
CMAKE_BUILD_TYPE ?= Release
BUILD_TESTING ?= OFF
PYTHON ?= python3

# On Windows, load the Visual Studio x64 environment so CMake uses MSVC even
# when another compiler such as Clang or GCC is also on PATH.
ifeq ($(OS),Windows_NT)
MSVC_RUN := sh scripts/run-with-msvc.sh
MSVC_CMAKE_FLAGS := -DCMAKE_C_COMPILER=cl -DCMAKE_CXX_COMPILER=cl
else
MSVC_RUN :=
MSVC_CMAKE_FLAGS :=
endif

# Generated-code backend: portable C or native LLVM objects.
BACKEND ?= c
LLVM_DIR ?=
ifneq ($(filter $(BACKEND),c llvm),$(BACKEND))
$(error BACKEND must be c or llvm)
endif
DOLRECOMP_ENABLE_LLVM = $(if $(filter llvm,$(BACKEND)),ON,OFF)
LLVM_CMAKE_ARG = $(if $(and $(filter llvm,$(BACKEND)),$(LLVM_DIR)),-DLLVM_DIR="$(LLVM_DIR)")

# Compiler for the generated game module: auto, clang, gcc, or msvc.
TOOLCHAIN ?= auto
OPT_LEVEL ?=

# Use O(1) chunk lookup for indirect branches in the generated C module.
DOLRECOMP_DISPATCH_LOOKUP ?= indexed
export DOLRECOMP_DISPATCH_LOOKUP

# Extra flags for moderngekko-run. Examples:
#   RUN_ARGS="--graphics OpenGL"
#   RUN_ARGS="--graphics Vulkan"
#   RUN_ARGS="--headless"
RUN_ARGS ?=

# Set to 1 to replace an existing keyboard input profile.
FORCE_INPUT_PROFILE ?= 0

# ModernGekko settings for this release. The runtime refuses other disc IDs,
# uses GameCube controller profiles, and receives the game settings override.
MODERNGEKKO_CMAKE_FLAGS := \
	-DMODERNGEKKO_FRONTEND_NAME="Battle for Bikini Bottom Recomp" \
	-DMODERNGEKKO_DEFAULT_WINDOW_TITLE="$(GAME_TITLE)" \
	-DMODERNGEKKO_USER_DIRECTORY_NAME="bfbb-recomp" \
	-DMODERNGEKKO_GAMECUBE_CONTROLLERS=ON \
	-DMODERNGEKKO_REQUIRED_DISC_ID="$(GAME_ID)" \
	-DMODERNGEKKO_GAME_SETTINGS_OVERRIDE="$(CURDIR)/config/GQPE78.ini"

.DEFAULT_GOAL := help

.PHONY: help all check submodules patches tools dolrecomp moderngekko \
	extract verify recompile run llvm llvm-run input-profile launcher \
	clean clean-extracted clean-tools

help:
	@echo "Battle for Bikini Bottom (GameCube, NTSC-U, $(GAME_ID)) recompilation"
	@echo ""
	@echo "You must supply your own legally owned GameCube disc image."
	@echo "No ROM, disc image, or game data is included in this repository."
	@echo ""
	@echo "  make check                    Check build tools and compilers (FETCH=1 fetches sources)"
	@echo "  make tools                    Build DolRecomp and ModernGekko"
	@echo "  make run ISO=path/to.iso      Extract, verify, recompile, and play (ISO or CISO)"
	@echo "  make run                      Play again after the first extraction"
	@echo "  make extract ISO=path/to.iso  Extract and verify only"
	@echo "  make recompile ISO=path/to.iso  Build the game module without launching"
	@echo "  make verify                   Re-check the extracted game files"
	@echo "  make input-profile            Install the default keyboard profile if missing"
	@echo "  make launcher                 Build launcher.exe (Windows)"
	@echo "  make llvm ISO=path/to.iso     Build with the LLVM backend (LLVM 19 or 20)"
	@echo "  make clean                    Remove build output and extracted game files"
	@echo ""
	@echo "Drop your disc image at iso/bfbb.iso or iso/bfbb.ciso (ignored by git) for a short path:"
	@echo "  make run ISO=iso/bfbb.iso"
	@echo "  make run ISO=iso/bfbb.ciso"
	@echo ""
	@echo "Options: JOBS, BACKEND=c|llvm, LLVM_DIR, TOOLCHAIN=auto|clang|gcc|msvc,"
	@echo "         OPT_LEVEL=0-3, RUN_ARGS=\"...\", FORCE_INPUT_PROFILE=1"

all: tools

# --- Requirements and dependencies -------------------------------------------

check:
	@$(MSVC_RUN) sh scripts/check-build.sh $(if $(filter 1 yes true,$(FETCH)),--fetch) \
		$(if $(filter llvm,$(BACKEND)),--llvm)

submodules:
	@if [ -f "$(DOLRECOMP_DIR)/CMakeLists.txt" ] && \
	    [ -f "$(MODERNGEKKO_DIR)/CMakeLists.txt" ] && \
	    [ -f "$(MODERNGEKKO_DIR)/vendor/dolphin/CMakeLists.txt" ]; then \
		echo "DolRecomp and ModernGekko sources are present."; \
	else \
		git submodule sync --recursive; \
		git submodule update --init --recursive; \
	fi

patches: submodules
	@sh scripts/apply-patches.sh

# --- Tools -------------------------------------------------------------------

dolrecomp: submodules
	$(MSVC_RUN) cmake -S $(DOLRECOMP_DIR) -B $(DOLRECOMP_BUILD) -G Ninja \
		-DCMAKE_BUILD_TYPE=$(CMAKE_BUILD_TYPE) \
		-DBUILD_TESTING=$(BUILD_TESTING) \
		-DDOLRECOMP_ENABLE_LLVM=$(DOLRECOMP_ENABLE_LLVM) $(LLVM_CMAKE_ARG) \
		$(MSVC_CMAKE_FLAGS)
	$(MSVC_RUN) cmake --build $(DOLRECOMP_BUILD) --target dolrecomp -j$(JOBS)

moderngekko: patches
	$(MSVC_RUN) cmake -S $(MODERNGEKKO_DIR) -B $(MODERNGEKKO_BUILD) -G Ninja \
		-DCMAKE_BUILD_TYPE=$(CMAKE_BUILD_TYPE) \
		-DBUILD_TESTING=$(BUILD_TESTING) \
		-DDOLRECOMP_ENABLE_LLVM=$(DOLRECOMP_ENABLE_LLVM) $(LLVM_CMAKE_ARG) \
		$(MSVC_CMAKE_FLAGS) \
		$(MODERNGEKKO_CMAKE_FLAGS)
	$(MSVC_RUN) cmake --build $(MODERNGEKKO_BUILD) --target moderngekko-port -j$(JOBS)

tools: dolrecomp moderngekko

# --- Game extraction and verification ----------------------------------------

extract: dolrecomp
	@DOLRECOMP="$(DOLRECOMP_BIN)" PYTHON="$(PYTHON)" \
		sh scripts/extract-game.sh "$(ISO)" "$(EXTRACTED_DIR)"

verify:
	@$(PYTHON) scripts/verify_game.py "$(EXTRACTED_DIR)"

# --- Recompile and play ------------------------------------------------------

recompile: moderngekko extract
	@$(PYTHON) scripts/verify_game.py "$(EXTRACTED_DIR)"
	$(MSVC_RUN) $(MODERNGEKKO_PORT_BIN) build "$(EXTRACTED_DIR)" \
		--backend "$(BACKEND)" --toolchain "$(TOOLCHAIN)" \
		$(if $(OPT_LEVEL),--opt-level "$(OPT_LEVEL)") \
		--output "$(MODULES_DIR)"

run: moderngekko extract
	@$(PYTHON) scripts/verify_game.py "$(EXTRACTED_DIR)"
	@$(PYTHON) scripts/install_input_profile.py
	$(MSVC_RUN) $(MODERNGEKKO_PORT_BIN) run "$(EXTRACTED_DIR)" \
		--backend "$(BACKEND)" --toolchain "$(TOOLCHAIN)" \
		$(if $(OPT_LEVEL),--opt-level "$(OPT_LEVEL)") \
		--output "$(MODULES_DIR)" -- $(RUN_ARGS)

llvm: BACKEND=llvm
llvm: recompile

llvm-run: BACKEND=llvm
llvm-run: run

input-profile:
	@$(PYTHON) scripts/install_input_profile.py \
		$(if $(filter 1 yes true,$(FORCE_INPUT_PROFILE)),--force)

# --- Windows launcher --------------------------------------------------------

launcher:
	$(MSVC_RUN) cl -nologo -O2 -W4 -DUNICODE -D_UNICODE \
		-Fo:launcher.obj -Fe:launcher.exe launcher/launcher.c \
		user32.lib gdi32.lib comdlg32.lib shell32.lib advapi32.lib \
		-link -SUBSYSTEM:WINDOWS
	@rm -f launcher.obj

# --- Cleanup -----------------------------------------------------------------

clean-extracted:
	rm -rf "$(EXTRACTED_ROOT)" generated "$(MODULES_DIR)"

clean-tools:
	rm -rf "$(DOLRECOMP_BUILD)" "$(MODERNGEKKO_BUILD)"

clean: clean-extracted clean-tools
