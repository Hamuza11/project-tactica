# Inner makefile for the PSP build. The current directory is build/psp.
# ROOT is the project root and BUILD is build/psp, passed by mk/psp.mk.
# PSPSDK's build.mak emits tactica.elf and EBOOT.PBP in this directory.

PSPSDK := $(shell psp-config --pspsdk-path)

TARGET := tactica
OBJS := $(addprefix $(BUILD)/obj/,$(PSP_SOURCES:.c=.o))

CFLAGS := -std=c11 -O2 -G0 -Wall -Wextra -Werror -I$(ROOT)/engine/include -I$(ROOT)/game/include
LIBS := -lpspgu -lpsprtc

EXTRA_TARGETS := EBOOT.PBP
PSP_EBOOT_TITLE := Project Tactica
PSP_FW_VERSION := 600

# The PSP-1000 has 32 MB of RAM. Never request the 64 MB layout.
PSP_LARGE_MEMORY := 0

include $(PSPSDK)/lib/build.mak

$(BUILD)/obj/%.o: $(ROOT)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -MMD -MP -c $< -o $@

-include $(OBJS:.o=.d)
