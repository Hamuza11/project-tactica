# Converter tool checks and specification validation.

EXAMPLES_DIR ?= docs/examples

.PHONY: doctor examples tools-check

doctor:
	@$(PYTHON) $(ROOT)/tools/scripts/doctor.py

examples:
	@$(PYTHON) $(ROOT)/tools/scripts/validate_examples.py $(ROOT)/$(EXAMPLES_DIR)

tools-check:
	@$(PYTHON) $(ROOT)/tools/scripts/doctor.py --require tools
