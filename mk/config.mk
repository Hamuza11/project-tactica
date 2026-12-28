# Shared make settings. Included first by the top-level Makefile.

ROOT := $(abspath $(dir $(lastword $(MAKEFILE_LIST)))/..)
BUILD_DIR ?= $(ROOT)/build
HOST_BUILD := $(BUILD_DIR)/host
PSP_BUILD := $(BUILD_DIR)/psp

PYTHON ?= python3
HOST_CC ?= cc
AR ?= ar
HOST_CFLAGS ?= -std=c11 -O2 -g -Wall -Wextra -Werror -pedantic
ENGINE_INCLUDE := $(ROOT)/engine/include

# Explicit source lists. No wildcards.
# Engine modules are shared C. tests/host holds host-only test programs.
# Milestones add files here; new engine modules must build on host and PSP.
ENGINE_CORE_SOURCES := \
	engine/src/core/version.c \
	engine/src/core/memory.c \
	engine/src/core/engine.c \
	engine/src/input/input.c \
	engine/src/map/map.c \
	engine/src/units/units.c \
	engine/src/battle/battle.c \
	engine/src/combat/combat.c \
	engine/src/ai/ai.c \
	engine/src/ui/ui.c \
	engine/src/battlefield/battlefield.c \
	engine/src/layout/layout.c \
	engine/src/graphics/graphics.c

HOST_TEST_SOURCES := \
	tests/host/test_version.c \
	tests/host/test_memory.c \
	tests/host/test_input.c \
	tests/host/test_battlefield.c \
	tests/host/test_map.c \
	tests/host/test_combat.c \
	tests/host/test_battle.c \
	tests/host/test_ai.c \
	tests/host/test_ui.c

PSP_GAME_SOURCES := \
	game/src/main_psp.c \
	game/src/demo_app.c \
	game/src/demo_assets.c

PSP_PLATFORM_SOURCES := \
	engine/src/platform/psp/psp_gfx.c \
	engine/src/platform/psp/psp_input.c \
	engine/src/platform/psp/psp_system.c

PSP_ENGINE_SOURCES := $(ENGINE_CORE_SOURCES) $(PSP_PLATFORM_SOURCES)
PSP_SOURCES := $(PSP_GAME_SOURCES) $(PSP_ENGINE_SOURCES)
