# Host build: engine logic library and native tests.

HOST_LIB := $(HOST_BUILD)/libtactica_core.a
HOST_ENGINE_OBJS := $(addprefix $(HOST_BUILD)/obj/,$(ENGINE_CORE_SOURCES:.c=.o))
HOST_TEST_OBJS := $(addprefix $(HOST_BUILD)/obj/,$(HOST_TEST_SOURCES:.c=.o))
HOST_TEST_BINS := $(addprefix $(HOST_BUILD)/,$(basename $(notdir $(HOST_TEST_SOURCES))))

.PHONY: host test

host: $(HOST_LIB)

$(HOST_LIB): $(HOST_ENGINE_OBJS)
	@mkdir -p $(dir $@)
	$(AR) rcs $@ $^

$(HOST_BUILD)/obj/%.o: $(ROOT)/%.c
	@mkdir -p $(dir $@)
	$(HOST_CC) $(HOST_CFLAGS) -I$(ENGINE_INCLUDE) -MMD -MP -c $< -o $@

$(HOST_BUILD)/test_%: $(HOST_BUILD)/obj/tests/host/test_%.o $(HOST_LIB)
	@mkdir -p $(dir $@)
	$(HOST_CC) $(HOST_CFLAGS) $^ -o $@

test: $(HOST_TEST_BINS)
	@for test_bin in $(HOST_TEST_BINS); do \
		"$$test_bin" || exit 1; \
	done

-include $(HOST_ENGINE_OBJS:.o=.d) $(HOST_TEST_OBJS:.o=.d)
