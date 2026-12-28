# Host build: engine logic library and native tests.

HOST_LIB := $(HOST_BUILD)/libtactica_core.a
HOST_ENGINE_OBJS := $(addprefix $(HOST_BUILD)/obj/,$(ENGINE_CORE_SOURCES:.c=.o))
HOST_TEST_OBJS := $(addprefix $(HOST_BUILD)/obj/,$(HOST_TEST_SOURCES:.c=.o))

.PHONY: host test

host: $(HOST_LIB)

$(HOST_LIB): $(HOST_ENGINE_OBJS)
	@mkdir -p $(dir $@)
	$(AR) rcs $@ $^

$(HOST_BUILD)/obj/%.o: $(ROOT)/%.c
	@mkdir -p $(dir $@)
	$(HOST_CC) $(HOST_CFLAGS) -I$(ENGINE_INCLUDE) -MMD -MP -c $< -o $@

$(HOST_BUILD)/test_version: $(HOST_TEST_OBJS) $(HOST_LIB)
	@mkdir -p $(dir $@)
	$(HOST_CC) $(HOST_CFLAGS) $^ -o $@

test: $(HOST_BUILD)/test_version
	@$(HOST_BUILD)/test_version

-include $(HOST_ENGINE_OBJS:.o=.d) $(HOST_TEST_OBJS:.o=.d)
