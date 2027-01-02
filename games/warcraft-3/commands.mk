# The commands program links the editor and launcher. Keep source order for test registration,
# but compile each translation unit once and let make schedule the work across its existing slots.
COMMAND_SRCS := tests/test_runner.c tests/test_home.c tests/test_sys_log.c tests/test_wc3prepare.c \
	tests/test_map_data_path.c tests/test_ui_clock.c $(WC3_TEST_DIR)/test_commands.c $(WC3_TEST_DIR)/test_cbuf_now.c \
	$(WC3_TEST_DIR)/test_cmdline_session.c $(WC3_TEST_DIR)/test_config_merge.c $(WC3_TEST_DIR)/test_casc.c \
	$(WC3_TEST_DIR)/test_reforged_files.c \
	$(WC3_TEST_DIR)/test_startup.c $(WC3_TEST_DIR)/test_gameplay_options_cvars.c \
	$(WC3_TEST_DIR)/test_argv_limit.c $(WC3_TEST_DIR)/test_com_error.c $(WC3_TEST_DIR)/test_threads.c \
	$(WC3_TEST_DIR)/test_user_maps.c $(WC3_TEST_DIR)/test_utf8_map_paths.c $(WC3_TEST_DIR)/test_nested_map_lookup.c $(WC3_TEST_DIR)/test_replay_list.c $(WC3_TEST_DIR)/test_replay_folders.c \
	$(WC3_TEST_DIR)/test_replay_transfer_path.c $(WC3_TEST_DIR)/test_part_file.c \
	$(WC3_TEST_DIR)/test_wc3data.c $(TEST_LAUNCHER_SRCS) $(TEST_EDITOR_SRCS) \
	$(WC3_TEST_DIR)/test_pathing.c $(WC3_TEST_DIR)/test_shadows.c common/wc3data.c common/wc3prepare.c \
	client/cl_screenshot.c client/cl_launcher.c client/cl_launcher_draw.c client/cl_launcher_news.c client/cl_launcher_pad.c \
	client/cl_launcher_size.c client/cl_launcher_minimized.c common/config_merge.c client/cl_launcher_skin.c client/cl_editor.c client/cl_editor_input.c client/cl_editor_bridge.c \
	common/sys_parent.c common/sys_log.c $(filter-out %/ed_gl.c,$(EDITOR_SRCS)) $(WC3_MAPDOC_SRCS) \
	client/cl_setup.c client/cl_launcher_share.c common/lan_share.c \
	client/cl_update.c common/update.c common/update_apply.c common/common.c common/casc.c common/reforged_files.c \
	common/cmd.c common/cvar.c common/msg.c common/net.c common/net_interfaces.c common/mpq.c
COMMAND_BIN := $(BIN_DIR)/test_commands$(EXE_EXT)
COMMAND_DIR := $(dir $(BIN_DIR))obj/commands
COMMAND_OBJS := $(addprefix $(COMMAND_DIR)/,$(COMMAND_SRCS:.c=.o))
COMMAND_DEPS := $(COMMAND_OBJS:.o=.d)
COMMAND_RECIPES := Makefile $(WC3_DIR)/game.mk $(WC3_DIR)/commands.mk
ifeq ($(origin CCACHE),undefined)
CCACHE := $(shell command -v ccache >/dev/null 2>&1 && echo ccache)
endif

# Substitute a clock only in the test copies of the UI loops. Worker threads still use SDL's real timers.
$(COMMAND_DIR)/client/cl_editor.o $(COMMAND_DIR)/client/cl_editor_input.o \
$(COMMAND_DIR)/client/cl_launcher.o $(COMMAND_DIR)/client/cl_launcher_skin.o \
$(COMMAND_DIR)/client/cl_launcher_pad.o: UI_CLOCK := -include tests/test_ui_clock.h
# The updater's test copy and the tests that drive it keep their BZ_TESTS hooks (CL_UpdateTestState): a dev build
# never finds a newer release, so the launcher's tests put the updater where a release build's look leaves it. A test
# can also let the updater's thread finish first (tests/test_thread_first.h).
$(COMMAND_DIR)/client/cl_update.o: TEST_HOOKS := -DBZ_TESTS -include tests/test_thread_first.h
$(COMMAND_DIR)/$(WC3_TEST_DIR)/test_launcher_update_fast_fail.o \
$(COMMAND_DIR)/$(WC3_TEST_DIR)/test_launcher_chooser_update.o: TEST_HOOKS := -DBZ_TESTS

$(COMMAND_OBJS): $(COMMAND_DIR)/%.o: %.c $(COMMAND_RECIPES)
	@mkdir -p $(@D)
	@$(CCACHE) $(CC) $(TEST_CFLAGS) $(UI_CLOCK) $(TEST_HOOKS) -MMD -MP -MF $(@:.o=.d) -c $< -o $@

# A missing dependency file invalidates its own object, even on an otherwise warm build.
.PHONY: commands-missing-deps
$(filter-out $(patsubst %.d,%.o,$(wildcard $(COMMAND_DEPS))),$(COMMAND_OBJS)): commands-missing-deps
-include $(wildcard $(COMMAND_DEPS))

# A removed wildcard source must relink too. Keep the 300+ object paths off the Windows linker command line.
.PHONY: commands-inputs
$(COMMAND_DIR)/link.rsp: commands-inputs
	@mkdir -p $(@D)
	@printf '%s\n' $(COMMAND_OBJS) > $@.tmp
	@if cmp -s $@.tmp $@; then rm $@.tmp; else mv $@.tmp $@; fi

$(COMMAND_BIN): $(COMMAND_DIR)/link.rsp $(COMMAND_OBJS) $(SHARED_LIB) $(SHEET_LIB) $(JASS_LIB) | $(BIN_DIR)
	@$(CC) $(TEST_CFLAGS) -o $@ @$< $(RPATH) $(LDFLAGS) -lsheet -lshared -ljass -lm -lz $(NET_LIBS) $(LIBS)

# Explicit shards and order diagnostics keep the original single-process entry point.
ifneq ($(strip $(TEST_ORDER)$(TEST_SHARD)),)
test-commands: $(COMMAND_BIN) test-assets | $(TEST_JUNIT_DIR)
	@TEST_JUNIT="$(TEST_JUNIT_DIR)/$@.xml" TEST_JUNIT_SUITE="$@" $(COMMAND_BIN)
else
COMMAND_SHARDS := test-commands-0 test-commands-1 test-commands-2 test-commands-3
.PHONY: $(COMMAND_SHARDS)
test-commands: $(COMMAND_SHARDS)
$(COMMAND_SHARDS): test-commands-%: $(COMMAND_BIN) test-assets | $(TEST_JUNIT_DIR)
	@TEST_SHARD="$*/4" TEST_JUNIT="$(TEST_JUNIT_DIR)/$@.xml" TEST_JUNIT_SUITE="$@" $(COMMAND_BIN)
endif
