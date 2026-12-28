.DEFAULT_GOAL := help
SHELL := /bin/sh

include mk/config.mk
include mk/host.mk
include mk/tools.mk
include mk/psp.mk

.PHONY: help check clean

help:
	@echo "Project Tactica - Milestone 2 build targets"
	@echo "  make doctor       Show host, converter and PSP toolchain status"
	@echo "  make host         Build the host engine library"
	@echo "  make test         Build and run host tests (version, memory, input, battlefield, map, combat, battle, ai, ui)"
	@echo "  make examples     Validate the JSON specification examples"
	@echo "  make check        Run host tests and example validation"
	@echo "  make psp-check    Check that the PSP toolchain is usable"
	@echo "  make psp          Build the PSP battle demo EBOOT (needs PSPDEV)"
	@echo "  make tools-check  Check Python, Tkinter and Pillow for the converter"
	@echo "  make clean        Remove build output"

check: test examples

clean:
	rm -rf $(BUILD_DIR)
