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

# Source lists for the Milestone 0 build smoke.
# Engine modules are shared C. tests/host holds host-only test programs.
# Milestones add files here; new engine modules must build on host and PSP.
ENGINE_CORE_SOURCES := engine/src/core/version.c
HOST_TEST_SOURCES := tests/host/test_version.c
PSP_GAME_SOURCES := game/src/main_psp.c
PSP_PLATFORM_SOURCES :=
PSP_ENGINE_SOURCES := $(ENGINE_CORE_SOURCES) $(PSP_PLATFORM_SOURCES)
PSP_SOURCES := $(PSP_GAME_SOURCES) $(PSP_ENGINE_SOURCES)
