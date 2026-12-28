# PSP build: invokes PSPSDK's build.mak from an isolated build directory.

.PHONY: psp psp-check

psp-check:
	@$(PYTHON) $(ROOT)/tools/scripts/doctor.py --require psp

psp: psp-check
	@mkdir -p $(PSP_BUILD)
	@$(MAKE) --no-print-directory -C $(PSP_BUILD) -f $(ROOT)/mk/psp_app.mk \
		ROOT=$(ROOT) BUILD=$(PSP_BUILD) PSP_SOURCES="$(PSP_SOURCES)" all
