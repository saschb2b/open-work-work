ZIP_URL  := https://archive.org/download/warcraft-iii-installer-enus/Warcraft-III-1.29.2-enUS.zip
ZIP_FILE := Warcraft-III-1.29.2-enUS.zip
DATA_DIR := data

WC3DATA  := data/Warcraft\ III
DEMODATA := data/Warcraft3demo
MPQ      := $(WC3DATA)/War3.mpq
MAP      := Maps/Campaign/Human02.w3m

WC3_DIR := games/warcraft-3
WC3_JASS_DIR := $(WC3_DIR)/jass
WC3_SHEET_DIR := $(WC3_DIR)/sheet
WC3_TEST_DIR := $(WC3_DIR)/tests
WC3_GAME_DIR := $(WC3_DIR)/game

WC3_CFLAGS := $(CFLAGS) -I$(WC3_DIR) -I$(WC3_DIR)/common -I$(WC3_DIR)/game -I$(WC3_DIR)/game/api -I$(WC3_DIR)/game/skills -DWC3 -DUSE_FOGOFWAR -DBZ_GAME=\"warcraft-3\"

# EOS is proprietary and supplied by the developer; SDK-free builds remain supported.
EOS ?= 0
ifeq ($(filter $(EOS),0 1),)
$(error EOS must be 0 or 1)
endif
EOS_SDK_ROOT ?= data/eos/SDK
WC3_EOS_CFLAGS :=
WC3_EOS_LIBS :=
WC3_EOS_RUNTIME :=
EOS_CONFIG_FILE ?=
EOS_CODESIGN_IDENTITY ?= -
EOS_RUNTIME_SIGN :=
ifeq ($(EOS),1)
ifeq ($(wildcard $(EOS_SDK_ROOT)/Include/eos_sdk.h),)
$(error EOS=1 requires the C SDK at EOS_SDK_ROOT=$(EOS_SDK_ROOT))
endif
WC3_EOS_CFLAGS := -DBZ_EOS -I$(EOS_SDK_ROOT)/Include
ifeq ($(OS),Windows_NT)
EOS_RUNTIME_NAME := EOSSDK-Win64-Shipping.dll
EOS_RUNTIME_DIR := $(BIN_DIR)
WC3_EOS_LIBS := -L$(EOS_SDK_ROOT)/Bin -l:$(EOS_RUNTIME_NAME)
else ifeq ($(UNAME_S),Darwin)
EOS_RUNTIME_NAME := libEOSSDK-Mac-Shipping.dylib
EOS_RUNTIME_DIR := $(LIB_DIR)
WC3_EOS_LIBS := -L$(EOS_SDK_ROOT)/Bin -lEOSSDK-Mac-Shipping
WC3_EOS_LIBS += -framework CoreFoundation
# Sign the build copy; preserve the SDK archive and its original library.
EOS_RUNTIME_SIGN := codesign --force --sign '$(EOS_CODESIGN_IDENTITY)'
else ifeq ($(UNAME_S),Linux)
EOS_RUNTIME_DIR := $(LIB_DIR)
ifeq ($(shell uname -m),aarch64)
EOS_RUNTIME_NAME := libEOSSDK-LinuxArm64-Shipping.so
WC3_EOS_LIBS := -L$(EOS_SDK_ROOT)/Bin -lEOSSDK-LinuxArm64-Shipping
else
EOS_RUNTIME_NAME := libEOSSDK-Linux-Shipping.so
WC3_EOS_LIBS := -L$(EOS_SDK_ROOT)/Bin -lEOSSDK-Linux-Shipping
endif
else
$(error EOS=1 is supported on macOS, Linux and Windows x64)
endif
WC3_EOS_RUNTIME := $(EOS_RUNTIME_DIR)/$(EOS_RUNTIME_NAME)
$(WC3_EOS_RUNTIME): $(EOS_SDK_ROOT)/Bin/$(EOS_RUNTIME_NAME) | $(EOS_RUNTIME_DIR)
	@rm -f $@
	@$(if $(EOS_RUNTIME_SIGN),cat $< > $@,cp $< $@)
	@$(if $(EOS_RUNTIME_SIGN),$(EOS_RUNTIME_SIGN) $@,true)
endif

# Bundle a restricted player credential only when explicitly supplied by packaging.
.PHONY: install-eos-config
install-eos-config: install-share
ifeq ($(EOS),1)
ifneq ($(EOS_CONFIG_FILE),)
	@test -f '$(EOS_CONFIG_FILE)' || { echo 'EOS_CONFIG_FILE does not exist' >&2; exit 1; }
	@cp '$(EOS_CONFIG_FILE)' $(SHARE_INSTALL)/warcraft-3/eos.cfg
endif
endif

# Rebuild executables when changing SDK mode even when source timestamps are unchanged.
EOS_BUILD_CONFIG := $(BIN_DIR)/.eos-build-config
.PHONY: eos-build-config-force
$(EOS_BUILD_CONFIG): eos-build-config-force | $(BIN_DIR)
	@echo '$(EOS) $(abspath $(EOS_SDK_ROOT)) $(EOS_CODESIGN_IDENTITY)' > $@.tmp
	@cmp -s $@.tmp $@ || cp $@.tmp $@
	@rm -f $@.tmp
ifeq ($(EOS),1)
$(WC3_EOS_RUNTIME): $(EOS_BUILD_CONFIG)
endif

# A new OWW_VERSION rebuilds the executables that report it, even when no source changed.
VERSION_BUILD_CONFIG := $(BIN_DIR)/.version
.PHONY: version-build-config-force
$(VERSION_BUILD_CONFIG): version-build-config-force | $(BIN_DIR)
	@echo '$(OWW_VERSION)' > $@.tmp
	@cmp -s $@.tmp $@ || cp $@.tmp $@
	@rm -f $@.tmp

# Changing optional module flags must invalidate both normal and test libraries.
WC3_SC2API_BUILD_CONFIG := $(LIB_DIR)/.wc3-sc2api-build-config
.PHONY: wc3-sc2api-build-config-force
$(WC3_SC2API_BUILD_CONFIG): wc3-sc2api-build-config-force | $(LIB_DIR)
	@echo '$(SC2API) $(PROTOBUF) $(WC3_SC2API_CFLAGS) $(WC3_PROTOBUF_LIBS)' > $@.tmp
	@cmp -s $@.tmp $@ || cp $@.tmp $@
	@rm -f $@.tmp

# Optional long-form media support (pre-rendered movies and background music).
# Keep the dependency surface to the five FFmpeg libraries required for container
# demux, decode, pixel conversion and audio resampling.
# Windows builds enable it by default when the MSYS2 FFmpeg packages are present,
# so local builds keep movie/music playback; pass FFMPEG=0 to build without it.
FFMPEG_PKGS := libavformat libavcodec libavutil libswscale libswresample
ifeq ($(OS),Windows_NT)
FFMPEG ?= $(shell pkg-config --exists $(FFMPEG_PKGS) 2>/dev/null && echo 1 || echo 0)
else
FFMPEG ?= 0
endif
WC3_FFMPEG_LIBS :=
ifeq ($(FFMPEG),1)
ifeq ($(shell pkg-config --exists $(FFMPEG_PKGS) && echo yes),)
$(error FFMPEG=1 requires pkg-config packages: $(FFMPEG_PKGS). On MSYS2 install mingw-w64-x86_64-ffmpeg and mingw-w64-x86_64-pkgconf, or pass FFMPEG=0)
endif
WC3_CFLAGS += -DBZ_FFMPEG $(shell pkg-config --cflags $(FFMPEG_PKGS))
WC3_FFMPEG_LIBS := $(shell pkg-config --libs $(FFMPEG_PKGS))
else
# Without FFmpeg the menus' and the launcher's MP3 music streams through the vendored minimp3 (cl_music.c, as Android
# builds it; docs/games/warcraft-3/music.md). Movies still need FFmpeg.
WC3_CFLAGS += -DBZ_MUSIC_MP3
endif

# Optional SC2API compatibility core. This remains game-module-owned: enabling
# it must not add Warcraft-specific branches to the generic engine/server.
# Protobuf is an independent opt-in dependency: SC2API=1 builds the internal
# compatibility/adaptation and wire layers without requiring libprotobuf-c,
# while PROTOBUF=1 enables optional protobuf tooling/linkage.
# Default builds probe for neither feature nor dependency.
SC2API ?= 0
PROTOBUF ?= 0
SC2API_PROTO_DIR ?=
SC2API_PROTO_GEN_DIR := build/generated/wc3-sc2api/protocol
SC2API_C_GEN_DIR := build/generated/wc3-sc2api/c
PROTOC_C ?= protoc-c
WC3_SC2API_CFLAGS :=
WC3_PROTOBUF_LIBS :=

ifeq ($(filter $(SC2API),0 1),)
$(error SC2API must be 0 or 1)
endif
ifeq ($(filter $(PROTOBUF),0 1),)
$(error PROTOBUF must be 0 or 1)
endif
ifeq ($(SC2API),1)
WC3_SC2API_CFLAGS += -DWC3_SC2API
endif
ifeq ($(PROTOBUF),1)
PROTOBUF_PKG := libprotobuf-c
ifeq ($(shell pkg-config --exists $(PROTOBUF_PKG) && echo yes),)
$(error PROTOBUF=1 requires pkg-config package: $(PROTOBUF_PKG))
endif
WC3_SC2API_CFLAGS += -DWC3_PROTOBUF $(shell pkg-config --cflags $(PROTOBUF_PKG))
WC3_PROTOBUF_LIBS := $(shell pkg-config --libs $(PROTOBUF_PKG))
endif

ifeq ($(WC3_FOW_PACKED_MASK),1)
WC3_CFLAGS += -DWC3_FOW_PACKED_MASK
endif
ifeq ($(WC3_DEBUG_GLUE),1)
	WC3_CFLAGS += -DWC3_DEBUG_GLUE
endif
ifeq ($(WC3_DEBUG_ROUTING),1)
	WC3_CFLAGS += -DWC3_DEBUG_ROUTING
endif
ifeq ($(WC3_DEBUG_AI),1)
	WC3_CFLAGS += -DWC3_DEBUG_AI
endif
ifeq ($(WC3_TRACE_AI),1)
	WC3_CFLAGS += -DWC3_TRACE_AI
endif
ifeq ($(WC3_DEBUG_BUILD),1)
	WC3_CFLAGS += -DWC3_DEBUG_BUILD
endif
ifeq ($(WC3_DEBUG_BLIGHT),1)
	WC3_CFLAGS += -DWC3_DEBUG_BLIGHT
endif
ifeq ($(WC3_DEBUG_CANNIBALIZE),1)
	WC3_CFLAGS += -DWC3_DEBUG_CANNIBALIZE
endif
ifeq ($(WC3_DEBUG_TIMERDIALOG),1)
	WC3_CFLAGS += -DWC3_DEBUG_TIMERDIALOG
endif
WC3_FDF_CFLAGS := $(WC3_CFLAGS) -DSTB_FDF_IMPLEMENTATION -DSTB_FDF_GLOBALS
# A module's parallel shards compile stb_fdf's implementation in one unit of their own (Makefile, unity_shards).
UNITY_ONCE_DEFINES := -DSTB_FDF_IMPLEMENTATION -DSTB_FDF_GLOBALS
UNITY_ONCE_HEADER := $(WC3_DIR)/common/stb_fdf.h
# The executable includes no stb_fdf (its client draws what the modules author), so it builds with WC3_CFLAGS.
WC3_GAME_CFLAGS := $(WC3_FDF_CFLAGS) $(WC3_SC2API_CFLAGS)

JASS_LIB     := $(LIB_DIR)/libjass$(LIB_EXT)
SHEET_LIB    := $(LIB_DIR)/libsheet$(LIB_EXT)
RENDERER_LIB := $(LIB_DIR)/librenderer$(LIB_EXT)
GAME_LIB     := $(LIB_DIR)/libgame$(LIB_EXT)
MENU_LIB       := $(LIB_DIR)/libmenu$(LIB_EXT)
# The map editor (docs/editor.md): its own sources, Nuklear, and the map-file codecs libgame and libmenu also compile.
# It draws with desktop GL calls GLES lacks (glMapBuffer), so a GL_BACKEND=gles3 build has no editor.
EDITOR_LIB      := $(LIB_DIR)/libeditor$(LIB_EXT)
EDITOR_PLAT_DIR := editor
EDITOR_PLAT_SRCS := $(call CSRC,$(EDITOR_PLAT_DIR))
WC3_EDITOR_DIR  := $(WC3_DIR)/editor
EDITOR_SRCS     := $(EDITOR_PLAT_SRCS) $(call CSRC,$(WC3_EDITOR_DIR))
WC3_MAPDOC_SRCS := $(WC3_DIR)/common/w3_codec.c $(WC3_DIR)/common/w3_mapfiles.c $(WC3_DIR)/common/w3_mapdoc.c $(WC3_DIR)/common/w3_pathing.c \
                   $(WC3_DIR)/common/w3_placing.c $(WC3_DIR)/common/w3_props.c $(WC3_DIR)/common/w3_units.c \
                   $(WC3_DIR)/common/w3_regions.c $(WC3_DIR)/common/w3_shadow.c $(WC3_DIR)/common/w3_blp.c $(WC3_DIR)/common/w3_minimap.c \
                   $(WC3_DIR)/common/w3_models.c $(WC3_DIR)/common/w3_newmap.c $(WC3_DIR)/common/w3_objects.c \
                   $(WC3_DIR)/common/w3_jassgen.c $(WC3_DIR)/common/w3_scenario.c $(WC3_DIR)/common/w3_melee.c \
                   $(WC3_DIR)/common/w3_jassdata.c \
                   $(WC3_DIR)/common/w3_jassgen_places.c $(WC3_DIR)/common/w3_jassgen_units.c \
                   $(WC3_DIR)/common/w3_jassgen_tables.c $(WC3_DIR)/common/w3_jassgen_whole.c \
                   $(WC3_DIR)/common/w3_jassgen_nest.c \
                   $(WC3_DIR)/common/w3_triggers.c $(WC3_DIR)/common/w3_resize.c $(WC3_DIR)/common/w3_misc.c \
                   $(WC3_DIR)/common/w3_imports.c $(WC3_DIR)/common/w3_sounds.c $(WC3_DIR)/common/w3_jassgen_trig.c \
                   $(WC3_DIR)/common/w3_trigtext.c
WC3_EDITOR_TARGET := $(if $(filter gles3,$(GL_BACKEND)),,editor)
BINARY       := $(BIN_DIR)/openwarcraft3$(EXE_EXT)
MPQ_TEST     := $(BIN_DIR)/test_mpq_compat$(EXE_EXT)

# Windows: the exe's icon (also the window's and the taskbar's) and the name Windows shows for it
# (dist-scripts/windows/openwarcraft3.rc). The app link pipes C from stdin, so `-x none` lets gcc see an object again.
APP_RES :=
ifeq ($(OS),Windows_NT)
WINDRES ?= windres
APP_RES := $(BIN_DIR)/openwarcraft3-res.o
APP_RES_NUMS := $(shell printf '%s' '$(OWW_VERSION)' | sed -E 's/^([0-9]+)\.([0-9]+)\.([0-9]+).*/\1,\2,\3,0/;t;s/.*/0,0,0,0/')
$(APP_RES): dist-scripts/windows/openwarcraft3.rc dist-scripts/windows/open-work-work.ico \
            dist-scripts/windows/openwarcraft3.manifest $(VERSION_BUILD_CONFIG) | $(BIN_DIR)
	$(WINDRES) -I dist-scripts/windows -DBZ_VERSION_TOKEN=$(OWW_VERSION) -DBZ_VERSION_NUMS=$(APP_RES_NUMS) -O coff -i $< -o $@
endif

JASS_BIN := $(BIN_DIR)/jass$(EXE_EXT)

build: wc3-build
wc3-build: shared jass sheet renderer game menu $(WC3_EDITOR_TARGET) openwarcraft3 tools jass-tool
jass-tool: $(JASS_BIN)
jass:        $(JASS_LIB)
sheet:       $(SHEET_LIB)
renderer:    $(RENDERER_LIB)
game:        $(GAME_LIB)
menu:          $(MENU_LIB)
editor:        $(EDITOR_LIB)
openwarcraft3: $(BINARY) install-eos-config

run: $(BINARY) install-share
	$(BINARY) -data $(WC3DATA) -tft

run-roc: $(BINARY) install-share
	$(BINARY) -data $(WC3DATA)

run-demo: $(BINARY) install-share
	$(BINARY) -data $(DEMODATA)

run-map: $(BINARY) install-share
	$(BINARY) -data $(WC3DATA) +map "$(MAP)"

dump-wc3-jass: mpqtool
	@python3 tools/export_wc3_jass.py --mpq "$(subst \,,$(MPQ))" --mpqtool "$(BIN_DIR)/mpqtool$(EXE_EXT)" --output data/maps

WC3_AUDIT_ARGS ?=
audit-wc3-maps: $(BINARY) mpqtool
	python3 tools/wc3_map_audit.py --data "$(subst \,,$(WC3DATA))" --binary "$(BINARY)" --mpqtool "$(BIN_DIR)/mpqtool$(EXE_EXT)" --rerun-crashes $(WC3_AUDIT_ARGS)

test-wc3-map-audit:
	python3 tests/test_wc3_map_audit.py

WC3_CAMPAIGN_ARGS ?=
audit-wc3-campaign-complete: $(BINARY) mpqtool
	python3 tools/wc3_campaign_complete.py --data "$(subst \,,$(WC3DATA))" --binary "$(BINARY)" --mpqtool "$(BIN_DIR)/mpqtool$(EXE_EXT)" $(WC3_CAMPAIGN_ARGS)

test-wc3-campaign-complete:
	python3 tests/test_wc3_campaign_complete.py

WC3_HERO_SAVELOAD_ARGS ?=
audit-wc3-hero-saveload: $(BINARY) mpqtool
	python3 tools/wc3_hero_saveload_audit.py --data "$(subst \,,$(WC3DATA))" --binary "$(BINARY)" --mpqtool "$(BIN_DIR)/mpqtool$(EXE_EXT)" $(WC3_HERO_SAVELOAD_ARGS)

test-wc3-hero-saveload-audit:
	python3 tests/test_wc3_hero_saveload_audit.py

TRACE_FILE := build/profile-map.trace

profile-map: $(BINARY) xctraceprof
	xctrace record --template "Time Profiler" --time-limit 20s \
		--output $(TRACE_FILE) \
		--launch -- $(BINARY) -data $(WC3DATA) -tft +map "$(MAP)"
	xctrace export --input $(TRACE_FILE) \
		--xpath '/trace-toc/run[@number="1"]/data/table[@schema="time-profile"]' \
		> build/time-profile.xml
	$(BIN_DIR)/xctraceprof --window 3:20 --top 40 build/time-profile.xml

# Headless launcher, campaign catalog, and binding-generator checks.
test-render-harness: fdfbindgen mpqtool
	python3 tests/test_list_setup_mpq.py
	python3 tests/test_steam_controller.py
	python3 tests/test_check_wc3_ability_registry.py
	python3 tests/test_parity_launcher.py
	python3 tests/test_parity_maps.py
	python3 tests/test_route_probe.py
	python3 tests/test_route_probe_globals.py
	python3 tests/test_route_probe_life.py
	python3 tests/test_crowd_metrics.py
	python3 tests/test_parity_workflow.py
	python3 tests/test_oww_tower_bench.py
	python3 tests/test_oww_iteration.py
	python3 tests/test_fdfbindgen.py
	python3 tests/test_frida_weather_alpha.py
	python3 tests/test_frida_audio_trace.py

.PHONY: test-eos-release
test-eos-release:
	python3 tests/test_eos_acceptance_runner.py
	python3 tests/test_eos_rejoin.py
	python3 tests/test_eos_release.py
	python3 tests/test_eos_bundle.py
	python3 tests/test_ipad_bundle.py

.PHONY: test-linux-media-release
test-linux-media-release:
	python3 tests/test_linux_media_release.py
	python3 tests/test_ffmpeg_license.py

.PHONY: test-changelog
test-changelog:
	python3 tests/test_changelog.py

.PHONY: test-lint
test-lint:
	python3 tests/test_lint.py
	python3 tests/test_pr_description_check.py
	python3 tests/test_sanitizer_report.py
	python3 tests/test_sanitizer_logs.py

.PHONY: test-lan-pair
test-lan-pair:
	python3 tests/test_lan_pair.py
	python3 tests/test_lan_ally_plans.py
	python3 tests/test_lan_pair_rejoin_button.py
	python3 tests/test_lan_host_transfer.py
	python3 tests/test_broadcast.py

.PHONY: test-update-manifest
test-update-manifest:
	python3 tests/test_update_manifest.py
	python3 tests/test_launcher_notes.py

# The merge guard (tools/pr_merge.py), against a scripted gh.
.PHONY: test-pr-merge
test-pr-merge:
	python3 tests/test_pr_merge.py
	python3 tests/test_ci_policy.py
	python3 tests/test_release_merge.py
	python3 tests/test_release_macs.py

# The parallel unity shards' splitter (tools/unity_shards.awk), against made-up source lists.
.PHONY: test-unity-shards
test-unity-shards:
	python3 tests/test_unity_shards.py

# Retail runs under Wine (tools/oww_retail.py) leave no Xvfb or Wine process behind, against fake Xvfb and Wine.
.PHONY: test-oww-retail
test-oww-retail:
	python3 tests/test_oww_retail.py
	python3 tests/test_oww_retail_video.py

# One input script drives our engine and retail (tools/oww_input.py), against a fake game, Clicker and ffmpeg.
.PHONY: test-oww-input
test-oww-input:
	python3 tests/test_oww_input.py

# The clicks a probe map asks a retail run for are each done once, in order (tools/oww_clicks.py).
.PHONY: test-oww-clicks
test-oww-clicks:
	python3 tests/test_oww_clicks.py

# tools/oww.py data reads retail files in the engine's archive order, over made-up archives (tools/oww_data.py).
.PHONY: test-oww-data
test-oww-data: mpqtool blp2jpg
	python3 tests/test_oww_data.py

# `oww.py compare` measures and composes made-up pictures; `oww.py media` pushes them to pr-media in a local bare
# repository standing in for origin (tools/oww_compare.py, tools/oww_media.py).
.PHONY: test-oww-media
test-oww-media:
	python3 tests/test_oww_compare.py
	python3 tests/test_oww_retail_delta.py
	python3 tests/test_oww_media.py

# `oww.py clean` removes only finished worktrees, ended test runs' temp folders, old gcc temp files and idle agent
# scratch, in a made-up repository and temp folder (tools/oww_clean.py).
.PHONY: test-oww-clean
test-oww-clean:
	python3 tests/test_oww_clean.py

# The server tick benchmark's parsing, percentiles and budget (tools/oww_tick.py), on made-up engine lines, and its
# --profile's samples and report (tools/oww_tickprof.py), with one real run of tools/tickprof/tickprof.c on Linux, and
# --hash's comparison of two runs' state hashes (tools/oww_tickhash.py).
.PHONY: test-oww-tick
test-oww-tick:
	python3 tests/test_oww_tick.py
	python3 tests/test_oww_tickprof.py
	python3 tests/test_oww_tickhash.py

# `oww.py match`: the lobby it writes, what it reads of a game and how it counts (tools/oww_match.py), on made-up
# servers.
.PHONY: test-oww-match
test-oww-match:
	python3 tests/test_oww_match.py

# tools/oww.py test SUITE PATTERN builds what make test-<suite> builds first (tools/oww.py make_prerequisites), and
# tools/oww.py build hands make the data folder .wc3data names (tools/oww.py make_data_args).
.PHONY: test-oww-test
test-oww-test:
	python3 tests/test_oww_test.py
	python3 tests/test_oww_make_data.py

# The compiler cache: oww.py's decision (ccache present, absent, off) and tools/ccache_cc.py's commands, on fakes.
.PHONY: test-oww-ccache
test-oww-ccache:
	python3 tests/test_oww_ccache.py

# The docs site's hooks: its editor section, filled from docs/editor.md's Pages table (tools/mkdocs_editor_nav.py), and
# the pictures in raw HTML (tools/mkdocs_raw_paths.py).
.PHONY: test-mkdocs-editor-nav
test-mkdocs-editor-nav:
	python3 tests/test_mkdocs_editor_nav.py
	python3 tests/test_mkdocs_raw_paths.py

# The design system's checks (tools/design_system.py, `oww.py design`): on a small bundle, then on docs/design itself.
.PHONY: test-design-system
test-design-system:
	python3 tests/test_design_system.py

.PHONY: test-site
test-site:
	python3 tests/test_site.py
	python3 tests/test_site_design.py
	python3 tests/test_site_parity.py
	python3 tests/test_site_history.py
	python3 tests/test_site_release.py

.PHONY: test-windows-bundle
test-windows-bundle:
	python3 tests/test_windows_bundle.py

.PHONY: test-macos-packaging
test-macos-packaging:
	python3 tests/test_macos_packaging.py

.PHONY: test-android-build
test-android-build:
	python3 tests/test_android_build.py

.PHONY: test-replay-file-type
test-replay-file-type:
	python3 tests/test_replay_file_type.py

.PHONY: test-portmaster-build
test-portmaster-build:
	python3 tests/test_portmaster_build.py

# Golden-image render regression test (deterministic MDX renders vs committed
# references). Requires a display/GL, so it is opt-in and NOT part of `make test`
# (CI is headless). Run locally after renderer changes.
test-render-golden: mdxtool imgdiff
	@tools/parity/render_golden.sh --data "$(subst \,,$(WC3DATA))"

update-render-golden: mdxtool imgdiff
	@tools/parity/render_golden.sh --data "$(subst \,,$(WC3DATA))" --update

# jass — standalone JASS interpreter (no renderer/game/SDL2 needed)
$(JASS_BIN): tools/jass.c | $(BIN_DIR) $(SHARED_LIB) $(JASS_LIB) $(SHEET_LIB)
	@echo "[jass-tool]"
	@$(CC) $(WC3_CFLAGS) $(TOOL_DEPFLAGS) -DTOOL_COMMON_NO_MPQ -o $@ tools/jass.c \
		$(RPATH) $(LDFLAGS) -lsheet -lshared -ljass -lm

$(MPQ_TEST): $(WC3_TEST_DIR)/test_mpq_compat.c common/mpq.c common/mpq.h vendor/blast/blast.c vendor/blast/blast.h | $(BIN_DIR)
	@echo "[mpq-compat-test]"
	@$(CC) $(CFLAGS) -DMPQ_TEST_API -o $@ $(WC3_TEST_DIR)/test_mpq_compat.c common/mpq.c vendor/blast/blast.c -lm -lz

# The compiler tracks transitive includes per object, including JASS edict offsets, the menu's video option
# rows and the renderer's embedded shaders. Keep generated files explicit so parallel first builds see them.
$(eval $(call unity_lib_schema,$(JASS_LIB),$(SHARED_LIB),jass,$(WC3_JASS_DIR),,$(WC3_CFLAGS),,-lshared -lm))
$(eval $(call src_lib_schema,$(SHEET_LIB),,sheet,$(CFLAGS),$(WC3_SHEET_DIR)/parser.c $(WC3_SHEET_DIR)/sheet.c,))
include renderer/hdr.mk
include renderer/metal/metal.mk
$(eval $(call unity_lib_schema,$(RENDERER_LIB),$(SHARED_LIB) $(FONT_HEADER) $(HDR_BINDINGS) $(SHEET_LIB) $(METAL_OBJS),renderer,renderer $(WC3_DIR)/renderer,! -name r_hdr_wayland.c,$(WC3_CFLAGS) $(HDR_CFLAGS) $(METAL_CFLAGS),common/mpq.c renderer/r_hdr_wayland.c,$(RENDERER_SHARED_LIBS) -lsheet $(HDR_LIBS) $(METAL_LIBS)))
# Test-only helpers can be unguarded. Only libgame-wc3-test below includes game/tests/.
WC3_NO_GAME_TESTS := ! -path '*/game/tests/*'
GAME_DEPS := $(WC3_SC2API_BUILD_CONFIG) $(SHARED_LIB) $(JASS_LIB) $(SHEET_LIB)
$(eval $(call unity_lib_schema,$(GAME_LIB),$(GAME_DEPS),game,$(WC3_GAME_DIR) $(WC3_DIR)/common,! -name 'world_w3.c' $(WC3_NO_GAME_TESTS),$(WC3_GAME_CFLAGS),common/mpq.c,-lsheet -lshared -ljass $(LIBS) $(WC3_PROTOBUF_LIBS) -lm -lz))
$(eval $(call src_lib_schema,$(EDITOR_LIB),$(SHARED_LIB) $(SHEET_LIB) $(JASS_LIB) $(if $(METAL_OBJS),$(RENDERER_LIB)),editor,$(WC3_CFLAGS),$(EDITOR_SRCS) $(WC3_MAPDOC_SRCS) common/mpq.c,-lsheet -lshared -ljass $(if $(METAL_OBJS),-lrenderer) $(LIBS) -lm -lz))
$(eval $(call unity_lib_schema,$(MENU_LIB),$(SHARED_LIB),menu,$(WC3_DIR)/menu $(WC3_DIR)/common,! -name 'world_w3.c',$(WC3_FDF_CFLAGS),common/mpq.c,-lshared -lsheet -lm -lz))
# The remote client loads collision data before any game imports exist; compile its format reader into the engine.
$(eval $(call app_schema,$(BINARY),$(SHARED_LIB) $(JASS_LIB) $(SHEET_LIB) $(GAME_LIB) $(RENDERER_LIB) $(MENU_LIB) $(WC3_EOS_RUNTIME) $(EOS_BUILD_CONFIG) $(VERSION_BUILD_CONFIG) $(APP_RES),openwarcraft3,$(WC3_CFLAGS) $(WC3_EOS_CFLAGS) $(VERSION_CFLAGS) -DBZ_CLIENT_WORLD,$(if $(APP_RES),-x none $(APP_RES)) -lsheet -lshared -ljass -lgame -lrenderer -lmenu $(LIBS) $(WC3_FFMPEG_LIBS) $(WC3_EOS_LIBS) -lz,,$(WC3_DIR)/common/world_w3.c))

# ---------------------------------------------------------------------------
# In-engine tests (see CONTRIBUTING.md)
#
# The game module is rebuilt with -DBZ_TESTS so that TEST() blocks under
# games/warcraft-3/game/tests/ are compiled in and self-register.  A dedicated
# openwarcraft3-tests binary links that variant and boots headless:
#   openwarcraft3-tests -data <wc3data> +dedicated 1 +test '<pattern>'
# The test registry lives in libshared, so the game module's constructors and
# the engine's `test` command share one instance.  Production `make` never
# defines BZ_TESTS, so the shipped game module contains no test code.
# ---------------------------------------------------------------------------
GAME_WC3_TEST_LIB := $(LIB_DIR)/libgame-wc3-test$(LIB_EXT)
WC3_TEST_BINARY   := $(BIN_DIR)/openwarcraft3-tests$(EXE_EXT)
$(WC3_TEST_BINARY): tests/online_acceptance.h $(WC3_TEST_DIR)/online_gameplay.h
$(WC3_TEST_BINARY): $(WC3_TEST_DIR)/online_rejoin.inc

$(eval $(call unity_lib_schema,$(GAME_WC3_TEST_LIB),$(GAME_DEPS),game-wc3-test,$(WC3_GAME_DIR) $(WC3_DIR)/common,! -name 'world_w3.c',$(WC3_GAME_CFLAGS) -DBZ_TESTS,common/mpq.c,-lsheet -lshared -ljass $(LIBS) $(WC3_PROTOBUF_LIBS) -lm -lz))
WC3_APP_TESTS := $(WC3_TEST_DIR)/test_coordinates.c $(WC3_TEST_DIR)/test_map_launch.c $(WC3_TEST_DIR)/test_map_launch_generated.c $(WC3_TEST_DIR)/test_map_launch_sound.c $(WC3_TEST_DIR)/test_map_launch_weather.c $(WC3_TEST_DIR)/test_map_launch_options.c $(WC3_TEST_DIR)/test_map_launch_lan_loss.c $(WC3_TEST_DIR)/test_custom_campaign.c $(WC3_TEST_DIR)/test_map_launch_names.c $(WC3_TEST_DIR)/test_hud_multiboard.c $(WC3_TEST_DIR)/test_game_error.c $(WC3_TEST_DIR)/test_replay_edge_scroll.c tests/test_home.c
$(eval $(call app_schema,$(WC3_TEST_BINARY),$(SHARED_LIB) $(JASS_LIB) $(SHEET_LIB) $(GAME_WC3_TEST_LIB) $(RENDERER_LIB) $(MENU_LIB) $(WC3_EOS_RUNTIME) $(EOS_BUILD_CONFIG),openwarcraft3-tests,$(WC3_CFLAGS) $(WC3_EOS_CFLAGS) -DBZ_CLIENT_WORLD -DBZ_TESTS,-lsheet -lshared -ljass -lgame-wc3-test -lrenderer -lmenu $(LIBS) $(WC3_FFMPEG_LIBS) $(WC3_EOS_LIBS) -lz,$(WC3_APP_TESTS),$(WC3_DIR)/common/world_w3.c))

openwarcraft3-tests: $(WC3_TEST_BINARY)

test-jass-rawcodes: $(WC3_TEST_BINARY) test-assets
	python3 tests/test_jass_rawcodes.py
	$(WC3_TEST_BINARY) -data $(TESTS_DIR) +dedicated 1 +set jass_test Scripts/test_host_rawcodes.j +com_frame_limit 10

.PHONY: test-eos-service
ifeq ($(EOS),1)
test-eos-service: $(WC3_TEST_BINARY) test-assets
	$(WC3_TEST_BINARY) -data $(TESTS_DIR) +dedicated 1 +test 'online_service.*'
else
test-eos-service:
	@echo 'test-eos-service requires EOS=1 and EOS_SDK_ROOT pointing to the C SDK' >&2
	@exit 1
endif

WC3_PATTERN ?= *
# The engine suite runs once per data variant; each variant is split round-robin into
# WC3_TEST_SHARDS processes (TEST_SHARD=index/count) so the shards share the -j job slots.
WC3_TEST_SHARDS ?= 4
WC3_TEST_SHARD_IDS := $(wordlist 1,$(WC3_TEST_SHARDS),0 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15)
WC3_ENGINE_SHARDS := $(foreach v,classic tft,$(addprefix test-wc3-engine-$(v)-,$(WC3_TEST_SHARD_IDS)))
.PHONY: test-wc3-engine $(WC3_ENGINE_SHARDS)
test-wc3-engine: $(WC3_ENGINE_SHARDS)
$(WC3_ENGINE_SHARDS): test-wc3-engine-%: $(WC3_TEST_BINARY) test-assets | $(TEST_JUNIT_DIR)
	TEST_SHARD="$(lastword $(subst -, ,$*))/$(WC3_TEST_SHARDS)" TEST_JUNIT="$(TEST_JUNIT_DIR)/test-wc3-engine-$*.xml" TEST_JUNIT_SUITE="test-wc3-engine-$*" \
		$(WC3_TEST_BINARY) -data $(TESTS_DIR) $(if $(filter tft-%,$*),-tft) +dedicated 1 +test '$(WC3_PATTERN)'

.PHONY: test-client-camera
test-client-camera: $(WC3_TEST_BINARY) test-assets | $(TEST_JUNIT_DIR)
	TEST_JUNIT="$(TEST_JUNIT_DIR)/test-client-camera.xml" TEST_JUNIT_SUITE="test-client-camera" $(WC3_TEST_BINARY) -data $(TESTS_DIR) +dedicated 1 +test 'client_camera.*' +com_frame_limit 100

# com_exit_with_parent: hidden and test runs end with the process that started them (docs/architecture/runtime.md).
.PHONY: test-exit-with-parent
test-exit-with-parent: $(BINARY) $(WC3_TEST_BINARY) test-assets
	python3 tests/test_exit_with_parent.py --binary $(BINARY) --tests-binary $(WC3_TEST_BINARY) --data $(TESTS_DIR)
	python3 tests/test_oww_owned.py
	python3 tests/test_oww_editor.py
	python3 tests/test_oww_trace.py

# process_ suites load whole maps through SV_Map and own their process, so a
# `*` run skips them; each launch path runs in its own process here.
.PHONY: test-wc3-map-launch
test-wc3-map-launch: $(WC3_TEST_BINARY) test-assets | $(TEST_JUNIT_DIR)
	TEST_JUNIT="$(TEST_JUNIT_DIR)/test-wc3-map-launch-lobby.xml" TEST_JUNIT_SUITE="test-wc3-map-launch-lobby" $(WC3_TEST_BINARY) -data $(TESTS_DIR) +dedicated 1 +test 'process_map_launch.lobby*'
	TEST_JUNIT="$(TEST_JUNIT_DIR)/test-wc3-map-launch-random-race.xml" TEST_JUNIT_SUITE="test-wc3-map-launch-random-race" $(WC3_TEST_BINARY) -data $(TESTS_DIR) +dedicated 1 +test 'process_map_launch.random*'
	TEST_JUNIT="$(TEST_JUNIT_DIR)/test-wc3-map-launch-options.xml" TEST_JUNIT_SUITE="test-wc3-map-launch-options" $(WC3_TEST_BINARY) -data $(TESTS_DIR) +dedicated 1 +test 'process_map_launch.options*'
	TEST_JUNIT="$(TEST_JUNIT_DIR)/test-wc3-map-launch-names.xml" TEST_JUNIT_SUITE="test-wc3-map-launch-names" $(WC3_TEST_BINARY) -data $(TESTS_DIR) +dedicated 1 +test 'process_map_launch.names*'
	TEST_JUNIT="$(TEST_JUNIT_DIR)/test-wc3-map-launch-lan-one-loss.xml" TEST_JUNIT_SUITE="test-wc3-map-launch-lan-one-loss" $(WC3_TEST_BINARY) -data $(TESTS_DIR) +dedicated 1 +test 'process_map_launch.lan_start_survives_the*'
	TEST_JUNIT="$(TEST_JUNIT_DIR)/test-wc3-map-launch-lan-end.xml" TEST_JUNIT_SUITE="test-wc3-map-launch-lan-end" $(WC3_TEST_BINARY) -data $(TESTS_DIR) +dedicated 1 +test 'process_map_launch.lan_end*'
	TEST_JUNIT="$(TEST_JUNIT_DIR)/test-wc3-map-launch-lan-tenth-lost.xml" TEST_JUNIT_SUITE="test-wc3-map-launch-lan-tenth-lost" $(WC3_TEST_BINARY) -data $(TESTS_DIR) +dedicated 1 +test 'process_map_launch.lan_start_survives_a*'
	TEST_JUNIT="$(TEST_JUNIT_DIR)/test-wc3-map-launch-lan-order.xml" TEST_JUNIT_SUITE="test-wc3-map-launch-lan-order" $(WC3_TEST_BINARY) -data $(TESTS_DIR) +dedicated 1 +test 'process_map_launch.lan_order_*'
	TEST_JUNIT="$(TEST_JUNIT_DIR)/test-wc3-map-launch-lan-orders.xml" TEST_JUNIT_SUITE="test-wc3-map-launch-lan-orders" $(WC3_TEST_BINARY) -data $(TESTS_DIR) +dedicated 1 +test 'process_map_launch.lan_orders_*'
	TEST_JUNIT="$(TEST_JUNIT_DIR)/test-wc3-map-launch-lan-hud.xml" TEST_JUNIT_SUITE="test-wc3-map-launch-lan-hud" $(WC3_TEST_BINARY) -data $(TESTS_DIR) +dedicated 1 +test 'process_map_launch.lan_hud*'
	TEST_JUNIT="$(TEST_JUNIT_DIR)/test-wc3-map-launch-direct.xml" TEST_JUNIT_SUITE="test-wc3-map-launch-direct" $(WC3_TEST_BINARY) -data $(TESTS_DIR) +dedicated 1 +test 'process_map_launch.direct*'
	TEST_JUNIT="$(TEST_JUNIT_DIR)/test-wc3-map-launch-adjustable.xml" TEST_JUNIT_SUITE="test-wc3-map-launch-adjustable" $(WC3_TEST_BINARY) -data $(TESTS_DIR) +dedicated 1 +test 'process_map_launch.adjustable*'
	TEST_JUNIT="$(TEST_JUNIT_DIR)/test-wc3-map-launch-saved.xml" TEST_JUNIT_SUITE="test-wc3-map-launch-saved" $(WC3_TEST_BINARY) -data $(TESTS_DIR) +dedicated 1 +test 'process_map_launch.saved*'
	TEST_JUNIT="$(TEST_JUNIT_DIR)/test-wc3-map-launch-script.xml" TEST_JUNIT_SUITE="test-wc3-map-launch-script" $(WC3_TEST_BINARY) -data $(TESTS_DIR) +dedicated 1 +test 'process_map_launch.script*'
	TEST_JUNIT="$(TEST_JUNIT_DIR)/test-wc3-map-launch-props.xml" TEST_JUNIT_SUITE="test-wc3-map-launch-props" $(WC3_TEST_BINARY) -data $(TESTS_DIR) +dedicated 1 +test 'process_map_launch.props*'
	TEST_JUNIT="$(TEST_JUNIT_DIR)/test-wc3-map-launch-resized.xml" TEST_JUNIT_SUITE="test-wc3-map-launch-resized" $(WC3_TEST_BINARY) -data $(TESTS_DIR) +dedicated 1 +test 'process_map_launch.resized*'
	TEST_JUNIT="$(TEST_JUNIT_DIR)/test-wc3-map-launch-scenario.xml" TEST_JUNIT_SUITE="test-wc3-map-launch-scenario" $(WC3_TEST_BINARY) -data $(TESTS_DIR) +dedicated 1 +test 'process_map_launch.scenario*'
	TEST_JUNIT="$(TEST_JUNIT_DIR)/test-wc3-map-launch-regions.xml" TEST_JUNIT_SUITE="test-wc3-map-launch-regions" $(WC3_TEST_BINARY) -data $(TESTS_DIR) +dedicated 1 +test 'process_map_launch.regions*'
	TEST_JUNIT="$(TEST_JUNIT_DIR)/test-wc3-map-launch-placed.xml" TEST_JUNIT_SUITE="test-wc3-map-launch-placed" $(WC3_TEST_BINARY) -data $(TESTS_DIR) +dedicated 1 +test 'process_map_launch.placed*'
	TEST_JUNIT="$(TEST_JUNIT_DIR)/test-wc3-map-launch-units.xml" TEST_JUNIT_SUITE="test-wc3-map-launch-units" $(WC3_TEST_BINARY) -data $(TESTS_DIR) +dedicated 1 +test 'process_map_launch.units*'
	TEST_JUNIT="$(TEST_JUNIT_DIR)/test-wc3-map-launch-newmap-roc.xml" TEST_JUNIT_SUITE="test-wc3-map-launch-newmap-roc" $(WC3_TEST_BINARY) -data $(TESTS_DIR) +dedicated 1 +test 'process_map_launch.newmap_roc*'
	TEST_JUNIT="$(TEST_JUNIT_DIR)/test-wc3-map-launch-newmap-tft.xml" TEST_JUNIT_SUITE="test-wc3-map-launch-newmap-tft" $(WC3_TEST_BINARY) -data $(TESTS_DIR) +dedicated 1 +test 'process_map_launch.newmap_tft*'
	TEST_JUNIT="$(TEST_JUNIT_DIR)/test-wc3-map-launch-generated-roc.xml" TEST_JUNIT_SUITE="test-wc3-map-launch-generated-roc" $(WC3_TEST_BINARY) -data $(TESTS_DIR) +dedicated 1 +test 'process_map_launch.generated_roc*'
	TEST_JUNIT="$(TEST_JUNIT_DIR)/test-wc3-map-launch-generated-tft.xml" TEST_JUNIT_SUITE="test-wc3-map-launch-generated-tft" $(WC3_TEST_BINARY) -data $(TESTS_DIR) +dedicated 1 +test 'process_map_launch.generated_tft*'
	TEST_JUNIT="$(TEST_JUNIT_DIR)/test-wc3-map-launch-sound.xml" TEST_JUNIT_SUITE="test-wc3-map-launch-sound" $(WC3_TEST_BINARY) -data $(TESTS_DIR) +dedicated 1 +test 'process_map_launch.sound*'
	TEST_JUNIT="$(TEST_JUNIT_DIR)/test-wc3-map-launch-weather.xml" TEST_JUNIT_SUITE="test-wc3-map-launch-weather" $(WC3_TEST_BINARY) -data $(TESTS_DIR) +dedicated 1 +test 'process_map_launch.weather*'
	TEST_JUNIT="$(TEST_JUNIT_DIR)/test-wc3-map-launch-objects.xml" TEST_JUNIT_SUITE="test-wc3-map-launch-objects" $(WC3_TEST_BINARY) -data $(TESTS_DIR) +dedicated 1 +test 'process_map_launch.objects*'
	TEST_JUNIT="$(TEST_JUNIT_DIR)/test-wc3-custom-campaign.xml" TEST_JUNIT_SUITE="test-wc3-custom-campaign" $(WC3_TEST_BINARY) -data $(TESTS_DIR) +dedicated 1 +test 'process_custom_campaign.*'
	TEST_JUNIT="$(TEST_JUNIT_DIR)/test-wc3-map-launch-misc.xml" TEST_JUNIT_SUITE="test-wc3-map-launch-misc" $(WC3_TEST_BINARY) -data $(TESTS_DIR) +dedicated 1 +test 'process_map_launch.misc*'
	TEST_JUNIT="$(TEST_JUNIT_DIR)/test-wc3-host-disconnect.xml" TEST_JUNIT_SUITE="test-wc3-host-disconnect" $(WC3_TEST_BINARY) -data $(TESTS_DIR) +dedicated 1 +test 'process_client_session.host_disconnect*'
	TEST_JUNIT="$(TEST_JUNIT_DIR)/test-wc3-host-lobby-leave.xml" TEST_JUNIT_SUITE="test-wc3-host-lobby-leave" $(WC3_TEST_BINARY) -data $(TESTS_DIR) +dedicated 1 +test 'process_client_session.host_lobby*'
	TEST_JUNIT="$(TEST_JUNIT_DIR)/test-wc3-lan-expiry.xml" TEST_JUNIT_SUITE="test-wc3-lan-expiry" $(WC3_TEST_BINARY) -data $(TESTS_DIR) +dedicated 1 +test 'process_client_session.lan_expiry*'
	TEST_JUNIT="$(TEST_JUNIT_DIR)/test-wc3-quit-disconnect.xml" TEST_JUNIT_SUITE="test-wc3-quit-disconnect" $(WC3_TEST_BINARY) -data $(TESTS_DIR) +dedicated 1 +test 'process_client_session.quit*'
	TEST_JUNIT="$(TEST_JUNIT_DIR)/test-wc3-lan-broadcast.xml" TEST_JUNIT_SUITE="test-wc3-lan-broadcast" $(WC3_TEST_BINARY) -data $(TESTS_DIR) +dedicated 1 +test 'process_client_session.lan_broadcast*'
	TEST_JUNIT="$(TEST_JUNIT_DIR)/test-wc3-own-game-stall.xml" TEST_JUNIT_SUITE="test-wc3-own-game-stall" $(WC3_TEST_BINARY) -data $(TESTS_DIR) +dedicated 1 +test 'process_client_session.a_stall*'

.PHONY: test-jass-build
test-jass-build: $(JASS_LIB)
	@printf '%s\n' '#include "jass/jass.h"' '#ifdef g_local_h' '#error VM declarations depend on game internals' '#endif' | $(CC) $(WC3_CFLAGS) -Werror -fsyntax-only -x c -
	+@sh tests/test_jass_build.sh $(JASS_LIB)

# ---------------------------------------------------------------------------
# Standalone test binaries — tests that don't need the full game module.
# In-engine tests live in games/warcraft-3/game/tests/t_*.c and run via
# `+dedicated 1 +test 'wc3_*'` (see test-wc3-engine target).
# ---------------------------------------------------------------------------

# Common flags for standalone test binaries.
TEST_CFLAGS := $(WC3_CFLAGS) -DTOOL_COMMON_NO_MPQ -Itests -I$(WC3_TEST_DIR) -Ishared -Ishared/types -Iserver -Icommon -Iclient
TEST_MENU_CFLAGS := $(TEST_CFLAGS) -I$(WC3_DIR)/menu -DMPQ_TEST_API # the map pane test signs maps with a test key
ifeq ($(UNAME_S),Darwin)
TEST_GC_SECTIONS := -Wl,-dead_strip
else
TEST_GC_SECTIONS := -Wl,--gc-sections
endif

TEST_UI_SRCS := \
	$(WC3_TEST_DIR)/test_menu_advanced_options.c \
	$(WC3_TEST_DIR)/test_menu_after_game.c \
	$(WC3_TEST_DIR)/test_menu_campaign_ambient.c \
	$(WC3_TEST_DIR)/test_menu_campaign_host.c \
	$(WC3_TEST_DIR)/test_menu_custom_campaign.c \
	$(WC3_TEST_DIR)/test_menu_custom_campaign_ambient.c \
	$(WC3_TEST_DIR)/test_menu_custom_campaign_fog.c \
	$(WC3_TEST_DIR)/test_menu_custom_campaign_panel.c \
	$(WC3_TEST_DIR)/test_menu_custom_campaign_screen.c \
	$(WC3_TEST_DIR)/test_menu_dialog_height.c \
	$(WC3_TEST_DIR)/test_menu_fdf.c \
	$(WC3_TEST_DIR)/test_menu_fonts.c \
	$(WC3_TEST_DIR)/test_menu_host_saves.c \
	$(WC3_TEST_DIR)/test_menu_hotkeys.c \
	$(WC3_TEST_DIR)/test_menu_hotkeys_items.c \
	$(WC3_TEST_DIR)/test_menu_hotkeys_plate.c \
	$(WC3_TEST_DIR)/test_menu_hotkeys_quick_cast.c \
	$(WC3_TEST_DIR)/test_menu_join_in_progress.c \
	$(WC3_TEST_DIR)/test_menu_kern_pairs.c \
	$(WC3_TEST_DIR)/test_menu_observer_delay.c \
	$(WC3_TEST_DIR)/test_menu_lan_after_game.c $(WC3_TEST_DIR)/test_menu_lan_count.c $(WC3_TEST_DIR)/test_menu_lan_game_name.c $(WC3_TEST_DIR)/test_menu_lan_options.c $(WC3_TEST_DIR)/test_menu_lobby_chat.c $(WC3_TEST_DIR)/test_menu_lobby_open_rows.c \
	$(WC3_TEST_DIR)/test_menu_lan_details.c \
	$(WC3_TEST_DIR)/test_menu_lan_refresh_clock.c \
	$(WC3_TEST_DIR)/test_menu_lan_network.c \
	$(WC3_TEST_DIR)/test_menu_list_activation.c \
	$(WC3_TEST_DIR)/test_menu_lan_teardown.c \
	$(WC3_TEST_DIR)/test_menu_lan_version.c \
	$(WC3_TEST_DIR)/test_menu_map_browser_info.c \
	$(WC3_TEST_DIR)/test_menu_map_browser_search.c \
	$(WC3_TEST_DIR)/test_menu_lan_load.c \
	$(WC3_TEST_DIR)/test_menu_lobby_after_game.c \
	$(WC3_TEST_DIR)/test_menu_lobby_arrows.c \
	$(WC3_TEST_DIR)/test_menu_lobby_badge.c \
	$(WC3_TEST_DIR)/test_menu_lobby_computer.c \
	$(WC3_TEST_DIR)/test_menu_lobby_countdown.c \
	$(WC3_TEST_DIR)/test_menu_lobby_downloaded.c \
	$(WC3_TEST_DIR)/test_menu_lobby_fixed_cpu.c \
	$(WC3_TEST_DIR)/test_menu_lobby_force_header.c \
	$(WC3_TEST_DIR)/test_menu_lobby_handicap.c \
	$(WC3_TEST_DIR)/test_menu_lobby_host_options.c \
	$(WC3_TEST_DIR)/test_menu_lobby_join.c \
	$(WC3_TEST_DIR)/test_menu_lobby_observers.c \
	$(WC3_TEST_DIR)/test_menu_lobby_online_status.c \
	$(WC3_TEST_DIR)/test_menu_lobby_picks.c \
	$(WC3_TEST_DIR)/test_menu_lobby_races.c \
	$(WC3_TEST_DIR)/test_menu_lobby_seats.c \
	$(WC3_TEST_DIR)/test_menu_lobby_shared.c \
	$(WC3_TEST_DIR)/test_menu_lobby_start.c \
	$(WC3_TEST_DIR)/test_menu_lobby_summary.c \
	$(WC3_TEST_DIR)/test_menu_lobby_summary_defaults.c \
	$(WC3_TEST_DIR)/test_menu_lobby_team_popup.c \
	$(WC3_TEST_DIR)/test_menu_map_search.c \
	$(WC3_TEST_DIR)/test_menu_options_cancel.c \
	$(WC3_TEST_DIR)/test_menu_options_layout.c \
	$(WC3_TEST_DIR)/test_menu_oracle.c \
	$(WC3_TEST_DIR)/test_menu_reforged_mission.c \
	$(WC3_TEST_DIR)/test_menu_rejoin.c \
	$(WC3_TEST_DIR)/test_menu_replay_failed.c \
	$(WC3_TEST_DIR)/test_menu_replay_search.c \
	$(WC3_TEST_DIR)/test_menu_saved_games.c \
	$(WC3_TEST_DIR)/test_menu_shortcuts.c \
	$(WC3_TEST_DIR)/test_menu_edit_scroll.c \
	$(WC3_TEST_DIR)/test_menu_trigstr_lines.c \
	$(WC3_TEST_DIR)/test_menu_view_replay.c \
	$(WC3_TEST_DIR)/test_menu_view_replay_folders.c \
	$(WC3_TEST_DIR)/test_menu_widescreen.c \
	$(WC3_TEST_DIR)/test_online_list.c \
	$(WC3_TEST_DIR)/test_online_list_observe.c \
	$(WC3_TEST_DIR)/test_online_list_rejoin.c \
	$(WC3_TEST_DIR)/test_online_list_rejoin_host.c \
	$(WC3_TEST_DIR)/stb_fdf_impl.c \
	tests/test_tool_common.c

TEST_JOBS ?= 16

# Menu oracle tests invoke this executable even when fixture archives are warm.
test-menu: $(BIN_DIR)/mdxtool$(EXE_EXT)

# TODO: Re-enable test-browser in the default suite after a future PR validates it in CI.
TEST_BROWSER_SUITE := # test-browser
 test: $(SHARED_LIB) $(JASS_LIB) $(SHEET_LIB) | $(BIN_DIR) $(TEST_JUNIT_DIR)
	@rm -f $(TEST_JUNIT_DIR)/*.xml
	@# Run independent suites concurrently while preserving recursive-make failure propagation.
	@$(MAKE) -j$(TEST_JOBS) test-core test-update test-lan-share test-mapsite test-update-manifest test-changelog test-lint test-lan-pair test-pr-merge test-unity-shards test-oww-retail test-oww-clicks test-oww-input test-oww-media test-oww-clean test-oww-tick test-oww-match test-oww-test test-oww-ccache test-oww-data test-mkdocs-editor-nav test-design-system test-wc3-map-audit test-wc3-campaign-complete test-eos-release test-linux-media-release test-windows-bundle test-macos-packaging test-android-build test-replay-file-type test-portmaster-build test-menu-boundary test-game-abi-boundary test-wire-abi test-assets test-gl-shader test-commands test-jass-build test-test-build test-server-net test-sound test-music-mp3 test-wc3-iso-import \
		test-site $(TEST_BROWSER_SUITE) \
		test-renderer-model test-mdx-geoset test-mdx-ui test-mdx-texture test-renderer-view test-renderer-frame test-renderer-window test-renderer-font test-ui-canvas test-renderer-fow \
		test-menu test-wc3-engine test-wc3-map-launch test-exit-with-parent test-client-camera test-wc3-hero-saveload-audit test-jass-rawcodes test-render-harness test-mpq-compression

# The suites that build with CI's Windows flags (BUILD=release WERROR=1, MinGW) and pass there; the windows job in
# ci.yml runs this. docs/windows-build.md lists why each other suite is still missing. Add a suite once it is green.
.PHONY: test-windows
test-windows: test-core test-lan-share test-commands test-mpq-compression test-sound test-mdx-texture test-ui-canvas test-renderer-fow

# The suites that build with CI's macOS flags (BUILD=release WERROR=1, Apple Clang) and pass there; the macos job in
# ci.yml runs this. Add a suite once it is green.
.PHONY: test-macos
test-macos: test-core test-update test-lan-share test-mapsite test-commands test-mpq-compression test-sound test-mdx-texture test-ui-canvas test-renderer-fow test-macos-packaging

# Lossy 33.6 kbps modem simulation; kept off the default `make test` critical path (the `stress_` suites skip a `*` run).
.PHONY: test-stress
test-stress: $(BIN_DIR)/test_server_net$(EXE_EXT) test-assets | $(TEST_JUNIT_DIR)
	@TEST_JUNIT="$(TEST_JUNIT_DIR)/test-stress.xml" TEST_JUNIT_SUITE="test-stress" $(BIN_DIR)/test_server_net 'stress_net.*'

$(eval $(call test_schema,test-core,$(SHARED_LIB) $(SHEET_LIB),$(TEST_CFLAGS) -DBZ_TESTS,$(BIN_DIR)/test_openwarcraft3$(EXE_EXT),tests/test_runner.c tests/test_compat.c tests/test_fps.c tests/test_net.c tests/test_net_brief_tooltip.c tests/test_net_broadcast.c tests/test_net_count_box_order.c tests/test_net_loop_bounds.c tests/test_net_loop_volume.c tests/test_net_formation_word.c tests/test_net_frame_clock.c tests/test_net_peers.c tests/test_net_quick_cast.c tests/test_net_subgroup_order.c tests/test_net_tooltip_detail.c tests/test_net_traffic.c tests/test_net_view_blend_area.c tests/test_net_scene_fog.c tests/test_net_scene_fog_zoom.c $(wildcard tests/test_net_window_*.c) tests/test_net_minimap_ping_death.c tests/test_net_minimap_ping_tint.c tests/test_online_game.c tests/test_online_map.c tests/test_online_packet.c tests/test_online_watch.c tests/test_rect.c tests/test_temp_sweep.c tests/test_tool_common.c tests/test_tool_read.c $(WC3_TEST_DIR)/test_client_stubs.c $(WC3_TEST_DIR)/test_client_reset.c $(WC3_TEST_DIR)/test_client_hdr.c $(WC3_TEST_DIR)/test_client_drop.c $(WC3_TEST_DIR)/test_handover_stubs.c $(WC3_TEST_DIR)/test_client_handover.c $(WC3_TEST_DIR)/test_control_groups.c $(wildcard $(WC3_TEST_DIR)/test_client_canvas*.c) $(WC3_TEST_DIR)/test_client_blank_button_label.c $(WC3_TEST_DIR)/test_client_team_color.c $(wildcard $(WC3_TEST_DIR)/test_client_text*.c) $(WC3_TEST_DIR)/test_client_message_clip.c $(WC3_TEST_DIR)/test_client_ground_images.c $(wildcard $(WC3_TEST_DIR)/test_client_layer*.c) $(wildcard $(WC3_TEST_DIR)/test_client_window*.c) $(wildcard $(WC3_TEST_DIR)/test_client_replay*.c) $(wildcard $(WC3_TEST_DIR)/test_hotkeys*.c) $(WC3_DIR)/common/hotkeys.c $(WC3_TEST_DIR)/test_keys.c common/net.c common/net_interfaces.c common/msg.c common/online_game.c common/online_map.c common/online_packet.c common/replay.c common/replay_output.c common/replay_record.c client/cl_mapxfer.c client/cl_handover.c client/cl_startdata.c client/cl_replay_record.c client/keys.c client/cl_control_groups.c client/cl_parse.c client/cl_configstrings.c client/cl_quick_cast.c client/cl_scrn.c client/cl_scene_fog.c client/cl_fps.c client/cl_minimap.c client/cl_peers.c client/cl_ground_images.c client/cl_send.c client/cl_layout.c client/cl_window.c client/cl_canvas.c client/cl_replay.c client/cl_replay_open.c client/cl_replay_bar.c,-lsheet -lshared -lm -lz -lSDL2 $(NET_LIBS),))
# The updater's pure parts: versions, update.json, SHA-256, the archive readers and a staged release put in place.
$(eval $(call test_schema,test-mapsite,$(SHARED_LIB) common/mapsite.h common/update.h client/cl_http.h client/cl_mapsite.h client/cl_webp.h $(wildcard tests/resources/mapsite/*),$(filter-out -DBZ_FFMPEG,$(TEST_CFLAGS)) -DBZ_TESTS,$(BIN_DIR)/test_mapsite$(EXE_EXT),tests/test_runner.c tests/test_mapsite.c common/mapsite.c common/update.c client/cl_mapsite.c client/cl_webp.c,-lshared $(LIBS) -lm,))
$(eval $(call test_schema,test-update,$(SHARED_LIB) common/update.h,$(TEST_CFLAGS) -DBZ_TESTS,$(BIN_DIR)/test_update$(EXE_EXT),tests/test_runner.c tests/test_update.c tests/test_update_recomplauncher.c common/update.c common/update_apply.c,-lshared -lm -lz,))
# A launcher copying the game files from another over loopback (common/lan_share.c, docs/launcher-lan-share.md).
$(eval $(call test_schema,test-lan-share,$(SHARED_LIB) common/lan_share.h common/update.h common/wc3data.h,$(TEST_CFLAGS) -DBZ_TESTS,$(BIN_DIR)/test_lan_share$(EXE_EXT),tests/test_runner.c tests/test_lan_share.c common/lan_share.c common/update.c common/update_apply.c common/wc3data.c common/net_interfaces.c,-lshared -lm -lz -lSDL2 $(NET_LIBS),))
$(eval $(call test_schema,test-mpq-compression,$(SHARED_LIB),$(TEST_CFLAGS) -DMPQ_TEST_API -DBZ_TESTS,$(BIN_DIR)/test_mpq_compression$(EXE_EXT),tests/test_runner.c tests/test_mpq_compression.c tests/test_mpq_huffman.c tests/test_mpq_raw_sector.c common/mpq.c,-lshared -lm -lz,))

# The map editor's and launcher's tests: found by name, so a new one needs no line here. Tests run in source order;
# a test must not lean on what a test in another file left behind.
TEST_EDITOR_SRCS := $(sort $(wildcard $(WC3_TEST_DIR)/test_editor*.c))
TEST_LAUNCHER_SRCS := $(sort $(wildcard $(WC3_TEST_DIR)/test_launcher*.c)) client/cl_launcher_statistics.c client/cl_statistics.c
include $(WC3_DIR)/commands.mk
$(eval $(call test_schema,test-sound,tests/resources/sound-test.mp3,$(CFLAGS) -I$(WC3_DIR) -DBZ_TESTS -DTRUE=1 -DFALSE=0,$(BIN_DIR)/test_sound$(EXE_EXT),tests/test_runner.c tests/test_sound.c tests/test_sound_menu_ambient.c tests/test_sound_mix.c tests/test_sound_hidden.c $(wildcard tests/test_sound_loop*.c) client/cl_sound.c sound/s_sound.c sound/s_mp3.c sound/s_system.c shared/test.c,$(LIBS) -lm,))
# The MP3 fallback decoder is what this suite tests, so it builds without BZ_FFMPEG even when FFMPEG=1.
$(eval $(call test_schema,test-music-mp3,client/cl_music.c vendor/minimp3/minimp3.h tests/resources/sound-test.mp3,$(filter-out -DBZ_FFMPEG,$(TEST_CFLAGS)) -DBZ_TESTS -ffunction-sections -fdata-sections,$(BIN_DIR)/test_music_mp3$(EXE_EXT),tests/test_runner.c $(wildcard tests/test_music_*.c) sound/s_mp3.c shared/test.c,$(TEST_GC_SECTIONS) $(LIBS) -lm,))
$(eval $(call test_schema,test-server-net,$(SHARED_LIB) $(SHEET_LIB),$(TEST_CFLAGS),$(BIN_DIR)/test_server_net$(EXE_EXT),tests/test_runner.c $(WC3_TEST_DIR)/test_server_net.c $(WC3_TEST_DIR)/test_server_net_traffic.c $(WC3_TEST_DIR)/test_server_paused_frame.c $(WC3_TEST_DIR)/test_server_scenery_frame.c $(wildcard $(WC3_TEST_DIR)/test_server_sound_*.c) $(WC3_TEST_DIR)/test_server_unicast_quiet.c $(WC3_TEST_DIR)/test_server_lobby_commands.c $(WC3_TEST_DIR)/test_server_lobby_countdown.c $(WC3_TEST_DIR)/test_server_lobby_join.c $(WC3_TEST_DIR)/test_server_lobby_picks.c $(WC3_TEST_DIR)/test_server_lobby_seats.c $(WC3_TEST_DIR)/test_server_lobby_seat_cycle.c $(WC3_TEST_DIR)/test_server_lobby_observer_seats.c $(WC3_TEST_DIR)/test_server_lan_count.c $(WC3_TEST_DIR)/test_server_lan_host.c $(WC3_TEST_DIR)/test_server_lan_options.c $(WC3_TEST_DIR)/test_server_lan_session.c $(WC3_TEST_DIR)/test_server_lan_version.c $(WC3_TEST_DIR)/test_server_observer_eos.c $(WC3_TEST_DIR)/test_server_observer_join.c $(WC3_TEST_DIR)/test_server_observer_delay.c $(WC3_TEST_DIR)/test_server_observer_delay_leaks.c $(WC3_TEST_DIR)/test_server_rejoin_eos.c $(wildcard $(WC3_TEST_DIR)/test_server_replay*.c) $(WC3_TEST_DIR)/test_server_save_transfer.c $(WC3_TEST_DIR)/test_server_handover.c $(WC3_TEST_DIR)/test_server_takeover.c $(WC3_TEST_DIR)/test_handover_stubs.c $(WC3_TEST_DIR)/test_server_start_data.c $(WC3_TEST_DIR)/test_server_signon_baselines.c $(WC3_TEST_DIR)/test_server_user_text.c $(wildcard $(WC3_TEST_DIR)/test_server_client_local*.c) $(wildcard $(WC3_TEST_DIR)/test_server_shared_seat*.c) $(WC3_TEST_DIR)/test_client_stubs.c client/cl_canvas.c client/cl_mapxfer.c client/cl_handover.c client/cl_startdata.c server/sv_init.c server/sv_loading.c server/sv_reconnect.c server/sv_lan.c server/sv_observe.c server/sv_delay.c server/sv_savexfer.c server/sv_handover.c server/sv_takeover.c server/sv_startdata.c server/sv_xfer.c server/sv_lobby_load.c $(WC3_TEST_DIR)/test_server_lobby_load.c $(WC3_TEST_DIR)/test_server_lossy_start.c $(WC3_TEST_DIR)/test_server_media.c server/sv_main.c server/sv_media.c server/sv_lobby.c server/sv_lobby_countdown.c server/sv_lobby_picks.c server/sv_replay.c server/sv_send.c server/sv_ents.c server/sv_parse.c server/sv_user.c common/net.c common/net_interfaces.c common/msg.c common/online_packet.c common/replay.c common/replay_output.c common/replay_record.c client/cl_parse.c client/cl_replay_record.c client/cl_replay.c client/cl_replay_open.c client/cl_replay_bar.c client/cl_layout.c client/cl_quick_cast.c client/cl_scrn.c client/cl_window.c client/cl_minimap.c client/cl_peers.c client/cl_ground_images.c client/cl_send.c client/cl_scene_fog.c client/cl_fps.c client/keys.c client/cl_control_groups.c,-lsheet -lshared -lm -lz -lSDL2 $(NET_LIBS),,test-assets))
$(eval $(call test_schema,test-renderer-model,$(SHARED_LIB) $(SHEET_LIB),$(TEST_CFLAGS) -Wno-unused-function -DBZ_TESTS -DBZ_MDX_RIBBON_HEADLESS -ffunction-sections -fdata-sections,$(BIN_DIR)/test_renderer_model$(EXE_EXT),tests/test_runner.c tests/test_renderer_model.c tests/test_renderer_async.c tests/test_renderer_cursor_mode.c tests/test_renderer_forget.c tests/test_renderer_frame_clock.c tests/test_renderer_game.c tests/test_renderer_health_bars.c tests/test_renderer_player_colors.c tests/test_renderer_prem.c tests/test_renderer_reforged.c tests/test_renderer_socket.c tests/test_renderer_tile_layers.c tests/test_renderer_ui_mipmaps.c tests/test_renderer_view_blend_light.c common/mpq.c renderer/r_model.c renderer/r_async.c renderer/r_trail.c $(WC3_DIR)/renderer/mdx/r_mdx_aim.c $(WC3_DIR)/renderer/mdx/r_mdx_anim.c $(WC3_DIR)/renderer/mdx/r_mdx_clock.c $(WC3_DIR)/renderer/mdx/r_mdx_interpolation.c $(WC3_DIR)/renderer/mdx/r_mdx_light.c $(WC3_DIR)/renderer/mdx/r_mdx_particles.c $(WC3_DIR)/renderer/mdx/r_mdx_prem.c $(WC3_DIR)/renderer/mdx/r_mdx_ribbons.c $(WC3_DIR)/renderer/r_health_bars.c $(WC3_DIR)/renderer/r_reforged.c $(WC3_DIR)/renderer/r_socket.c $(WC3_DIR)/renderer/r_unit_slope.c $(WC3_DIR)/renderer/w3m/r_war3map_special.c,$(TEST_GC_SECTIONS) -lsheet -lshared -lm -lz $(LIBS) $(GL_LIBS),,test-assets))
$(eval $(call test_schema,test-mdx-geoset,$(SHARED_LIB) $(WC3_DIR)/renderer/mdx/r_mdx_geoset.c $(WC3_DIR)/renderer/mdx/r_mdx_instance.c $(WC3_DIR)/renderer/mdx/r_mdx_scene.c $(WC3_DIR)/renderer/mdx/r_mdx.h tests/test_mdx_layer_alpha.inc tests/test_mdx_fade_depth.inc tests/test_mdx_layer_cull.inc tests/test_mdx_additive.inc tests/test_mdx_instance_boundary.inc tests/test_mdx_scene_order.inc,$(TEST_CFLAGS) -Wno-unused-function -Wno-unused-variable -ffunction-sections -fdata-sections,$(BIN_DIR)/test_mdx_geoset$(EXE_EXT),tests/test_runner.c tests/test_mdx_geoset.c,$(TEST_GC_SECTIONS) -lshared -lm $(LIBS),))
$(eval $(call test_schema,test-mdx-texture,$(RENDERER_LIB) $(SHARED_LIB),$(TEST_CFLAGS),$(BIN_DIR)/test_mdx_texture$(EXE_EXT),tests/test_runner.c tests/test_mdx_texture.c,-lrenderer -lshared -lm $(LIBS),))
$(eval $(call test_schema,test-ui-canvas,$(RENDERER_LIB) $(SHARED_LIB),$(TEST_CFLAGS),$(BIN_DIR)/test_ui_canvas$(EXE_EXT),tests/test_runner.c tests/test_ui_canvas.c,-lrenderer -lshared -lm $(LIBS),))
$(eval $(call test_schema,test-renderer-fow,$(RENDERER_LIB) $(SHARED_LIB),$(TEST_CFLAGS),$(BIN_DIR)/test_renderer_fow$(EXE_EXT),tests/test_runner.c tests/test_renderer_fow.c tests/test_renderer_fog_dark_mask.c tests/test_renderer_fog_boundary.c tests/test_renderer_boundary_models.c tests/test_renderer_minimap_bounds.c tests/test_renderer_cursor_capture.c tests/test_renderer_picking.c tests/test_renderer_ground_trace.c,-lrenderer -lshared -lm $(LIBS),))
$(eval $(call test_schema,test-mdx-ui,$(SHARED_LIB) client/tr_public.h $(WC3_DIR)/renderer/mdx/r_mdx.h games/warcraft-3/renderer/mdx/r_mdx_render.c games/warcraft-3/renderer/r_weather.c games/warcraft-3/renderer/r_weather_cells.c games/warcraft-3/renderer/r_weather_cells.h games/warcraft-3/renderer/r_lightning.c tests/test_mdx_ui_lightning.inc tests/test_mdx_ui_weather_cells.inc tests/test_mdx_ui_weather_emitters.inc tests/test_mdx_ui_weather_size.inc tests/test_mdx_ui_particle_priority.inc tests/test_mdx_ui_particle_draw_order.inc tests/test_mdx_ui_particle_depth.inc tests/test_mdx_ui_particle_plane_zero.inc tests/test_mdx_ui_particle_tail_uv.inc games/warcraft-3/common/weather.h renderer/r_particles.c,$(TEST_CFLAGS) -Wno-unused-function -Wno-unused-variable,$(BIN_DIR)/test_mdx_ui$(EXE_EXT),tests/test_runner.c tests/test_mdx_ui.c,-lshared -lm $(LIBS),))
$(eval $(call test_schema,test-renderer-view,$(SHARED_LIB) renderer/r_view.c renderer/r_trace.c renderer/r_local.h renderer/r_profile.c renderer/r_profile.h,$(TEST_CFLAGS),$(BIN_DIR)/test_renderer_view$(EXE_EXT),tests/test_runner.c tests/test_renderer_view.c tests/test_renderer_view_fog.c tests/test_renderer_view_fog_boundary.c tests/test_renderer_fill_scissor.c tests/test_renderer_spinner.c tests/test_renderer_scene_light.c tests/test_renderer_trace.c tests/test_renderer_profile.c renderer/r_trace.c,-lshared -lm $(LIBS),))
$(eval $(call test_schema,test-renderer-frame,$(SHARED_LIB),$(TEST_CFLAGS) -Wno-unused-function -Wno-unused-variable -ffunction-sections -fdata-sections,$(BIN_DIR)/test_renderer_frame$(EXE_EXT),tests/test_runner.c tests/test_renderer_frame.c renderer/r_shader.c,$(TEST_GC_SECTIONS) -lshared -lm $(LIBS) $(GL_LIBS),))
$(eval $(call test_schema,test-renderer-window,$(SHARED_LIB),$(TEST_CFLAGS) -Wno-unused-function -Wno-unused-variable -ffunction-sections -fdata-sections,$(BIN_DIR)/test_renderer_window$(EXE_EXT),tests/test_runner.c tests/test_renderer_window.c,$(TEST_GC_SECTIONS) -lshared -lm $(LIBS),))
$(eval $(call test_schema,test-renderer-font,$(SHARED_LIB) renderer/r_font.c renderer/r_local.h renderer/stb/stb_truetype.h,$(TEST_CFLAGS) -Wno-unused-function -Wno-unused-variable -ffunction-sections -fdata-sections,$(BIN_DIR)/test_renderer_font$(EXE_EXT),tests/test_runner.c tests/test_renderer_font.c $(sort $(wildcard tests/test_renderer_font_*.c)),$(TEST_GC_SECTIONS) -lshared -lm $(LIBS),))
$(eval $(call test_schema,test-menu,$(SHARED_LIB) $(JASS_LIB) $(SHEET_LIB),$(TEST_MENU_CFLAGS),$(BIN_DIR)/test_openwarcraft3_ui$(EXE_EXT),tests/test_runner.c tests/test_home.c $(TEST_UI_SRCS) $(WC3_DIR)/common/campaign_progress.c $(WC3_DIR)/common/hotkeys.c $(WC3_DIR)/common/w3_campaign.c $(WC3_DIR)/common/w3_codec.c common/mpq.c common/cmd.c common/common.c common/casc.c common/reforged_files.c common/reforged_tables.c common/config_merge.c common/cvar.c common/msg.c common/net.c common/net_interfaces.c $(call CSRC,$(WC3_DIR)/menu),-lsheet -lshared -ljass -lm -lz $(NET_LIBS),,test-assets))

test-mpq-compat: mpqtool $(MPQ_TEST)
	@$(MPQ_TEST) -mpq=$(MPQ)

# ---------------------------------------------------------------------------
# test-assets — generate fixture resources and pack them into build/tests/tests.mpq
#
# Generated files (never committed):
#   build/tests/resources/TestUI/Textures/*.blp  — via blpgen
#   build/tests/resources/TestUI/Models/*.mdx    — via mdxgen
# Source-controlled fixtures ($(WC3_TEST_DIR)/resources-src/**/*) are packed directly.
# Recreate deterministically when fixture sources, tools, or recipes change.
# ---------------------------------------------------------------------------
TESTS_DIR     := build/tests
TESTS_MPQ     := $(TESTS_DIR)/tests.mpq
TESTS_RES_DIR := $(TESTS_DIR)/resources
TESTS_SRC_DIR := $(WC3_TEST_DIR)/resources-src
# The map editor's World Editor archives (War3.mpq ... War3xLocal.mpq), outside $(TESTS_DIR): the game mounts every
# .mpq below its data folder, and their strings would replace tests.mpq's in the engine tests.
EDITOR_DATA_DIR := build/editor-data

$(eval $(call test_fixture_schema,test-assets,$(TESTS_MPQ),$(TESTS_SRC_DIR),$(addprefix $(BIN_DIR)/,$(addsuffix $(EXE_EXT),blpgen mdxgen mpqtool maptool)),games/warcraft-3/game.mk Makefile tools/wc3terrainfixturegen.py tools/wc3fixturegen.py))

$(TESTS_MPQ): | $(TESTS_DIR)
	@rm -rf $(TESTS_RES_DIR)
	@echo "[test-assets] generating textures"
	@mkdir -p $(TESTS_RES_DIR)/TestUI/Textures
	@for tex in \
		"solid 1 1 ffffffff $(TESTS_RES_DIR)/TestUI/Textures/solid_white.blp" \
		"checker 8 8 2 $(TESTS_RES_DIR)/TestUI/Textures/checker_8x8.blp" \
		"alpha_ring 16 16 $(TESTS_RES_DIR)/TestUI/Textures/alpha_ring_16x16.blp" \
		"panel_border 32 32 2 $(TESTS_RES_DIR)/TestUI/Textures/panel_border_32x32.blp" \
		"paletted 8 8 2 $(TESTS_RES_DIR)/TestUI/Textures/paletted_checker_8x8.blp"; do \
		$(BIN_DIR)/blpgen$(EXE_EXT) $$tex; \
	done
	@mkdir -p $(TESTS_RES_DIR)/MapOverlay/Textures
	@$(BIN_DIR)/blpgen$(EXE_EXT) checker 8 8 2 $(TESTS_RES_DIR)/MapOverlay/Textures/minimap_hero.blp
	@echo "[test-assets] generating models"
	@mkdir -p $(TESTS_RES_DIR)/TestUI/Models $(TESTS_RES_DIR)/Units/Creeps/Medivh $(TESTS_RES_DIR)/Buildings/Other/ElvenFishVillageBuilding0 $(TESTS_RES_DIR)/Buildings/Other/ElvenFishVillageBuildingRuined2
	@for model in \
		"quad_sprite TestUI/Textures/checker_8x8.blp $(TESTS_RES_DIR)/TestUI/Models/quad_sprite.mdx" \
		"panel_sprite TestUI/Textures/solid_white.blp $(TESTS_RES_DIR)/TestUI/Models/panel_sprite.mdx" \
		"ui_panel TestUI/Textures/solid_white.blp $(TESTS_RES_DIR)/TestUI/Models/ui_panel.mdx" \
		"anim_pulse TestUI/Textures/alpha_ring_16x16.blp $(TESTS_RES_DIR)/TestUI/Models/anim_pulse.mdx" \
		"anim_projectile TestUI/Textures/alpha_ring_16x16.blp $(TESTS_RES_DIR)/TestUI/Models/anim_projectile.mdx" \
		"anim_oneshot TestUI/Textures/alpha_ring_16x16.blp $(TESTS_RES_DIR)/TestUI/Models/anim_oneshot.mdx" \
		"doodad_birth TestUI/Textures/solid_white.blp $(TESTS_RES_DIR)/Buildings/Other/ElvenFishVillageBuildingRuined2/ElvenFishVillageBuildingRuined2.mdx" \
		"doodad TestUI/Textures/solid_white.blp $(TESTS_RES_DIR)/Buildings/Other/ElvenFishVillageBuilding0/ElvenFishVillageBuilding0.mdx" \
		"morph TestUI/Textures/solid_white.blp $(TESTS_RES_DIR)/Units/Creeps/Medivh/Medivh.mdx"; do \
		$(BIN_DIR)/mdxgen$(EXE_EXT) $$model; \
	done
	@cp $(TESTS_RES_DIR)/TestUI/Models/anim_pulse.mdx $(TESTS_RES_DIR)/TestUI/Models/flame-strike-warning.mdx
	@cp $(TESTS_RES_DIR)/TestUI/Models/anim_oneshot.mdx $(TESTS_RES_DIR)/TestUI/Models/flame-strike-impact-1.mdx
	@cp $(TESTS_RES_DIR)/TestUI/Models/anim_oneshot.mdx $(TESTS_RES_DIR)/TestUI/Models/flame-strike-impact-2.mdx
	@cp $(TESTS_RES_DIR)/TestUI/Models/anim_oneshot.mdx $(TESTS_RES_DIR)/TestUI/Models/flame-strike-impact-3.mdx
	@cp $(TESTS_RES_DIR)/TestUI/Models/anim_pulse.mdx $(TESTS_RES_DIR)/TestUI/Models/flame-strike-damage.mdx
	@cp $(TESTS_RES_DIR)/TestUI/Models/anim_pulse.mdx $(TESTS_RES_DIR)/TestUI/Models/flame-strike-embers.mdx
	@echo "[test-assets] packing map-overlay fixture MPQ"
	@mkdir -p $(TESTS_RES_DIR)/Maps
	@$(BIN_DIR)/mpqtool$(EXE_EXT) -mpq $(TESTS_RES_DIR)/Maps/MapOverlay.w3x pack \
		$(TESTS_SRC_DIR)/MapOverlay/Units/CampaignUnitFunc.txt "Units\\CampaignUnitFunc.txt" \
		$(TESTS_SRC_DIR)/MapOverlay/war3mapMisc.txt war3mapMisc.txt \
		$(TESTS_SRC_DIR)/MapOverlay/war3mapSkin.txt war3mapSkin.txt \
		$(TESTS_SRC_DIR)/MapOverlay/war3map.w3a war3map.w3a \
		$(TESTS_SRC_DIR)/MapOverlay/war3map.w3b war3map.w3b \
		$(TESTS_SRC_DIR)/MapOverlay/Scripts/test_dataset.ai "Scripts\\test_dataset.ai" \
		$(TESTS_SRC_DIR)/MapOverlay/Scripts/test_dataset.ai "Scripts\\elf.ai" \
		$(TESTS_SRC_DIR)/MapOverlay/Scripts/test_dataset.ai "Melee_V1\\Scripts\\test_idle.ai" \
		$(TESTS_SRC_DIR)/MapOverlay/Scripts/empty.ai "Melee_V1\\Scripts\\test_placeholder.ai" \
		$(TESTS_RES_DIR)/MapOverlay/Textures/minimap_hero.blp "Textures\\minimap_hero.blp"
	@echo "[test-assets] packing tileset-archive fixture MPQ"
	@$(BIN_DIR)/mpqtool$(EXE_EXT) -mpq $(TESTS_RES_DIR)/O.mpq pack \
		$(TESTS_RES_DIR)/TestUI/Textures/checker_8x8.blp "ReplaceableTextures\\Cliff\\Cliff1.blp"
	@python3 tools/wc3terrainfixturegen.py $(TESTS_RES_DIR)/RampTerrain
	@mkdir -p $(TESTS_RES_DIR)/Maps/Campaign $(TESTS_RES_DIR)/Maps/FrozenThrone/Campaign
	@$(BIN_DIR)/mpqtool$(EXE_EXT) -mpq $(TESTS_RES_DIR)/Maps/Campaign/Human03.w3m pack \
		$(TESTS_RES_DIR)/RampTerrain/Human03/war3map.w3e war3map.w3e
	@$(BIN_DIR)/mpqtool$(EXE_EXT) -mpq $(TESTS_RES_DIR)/Maps/FrozenThrone/Campaign/NightElfX04.w3x pack \
		$(TESTS_RES_DIR)/RampTerrain/NightElfX04/war3map.w3e war3map.w3e
	@echo "[test-assets] packing tests.mpq"
	@python3 tools/wc3fixturegen.py $(TESTS_RES_DIR)/TransportMap
	@set --; for f in $(TESTS_RES_DIR)/TransportMap/*; do \
		set -- "$$@" "$$f" "$${f##*/}"; done; \
	$(BIN_DIR)/mpqtool$(EXE_EXT) -mpq $(TESTS_RES_DIR)/Maps/Transport.w3m pack "$$@"
	@python3 tools/wc3fixturegen.py $(TESTS_RES_DIR)/FixedMap fixed
	@set --; for f in $(TESTS_RES_DIR)/FixedMap/*; do \
		set -- "$$@" "$$f" "$${f##*/}"; done; \
	$(BIN_DIR)/mpqtool$(EXE_EXT) -mpq $(TESTS_RES_DIR)/Maps/FixedSettings.w3m pack "$$@"
	@$(BIN_DIR)/mpqtool$(EXE_EXT) -mpq $(TESTS_RES_DIR)/TestUI/RaceConfig.w3m pack \
		$(TESTS_RES_DIR)/FixedMap/war3map.w3i war3map.w3i $(TESTS_SRC_DIR)/TestUI/RaceConfig.j war3map.j
	@# The lobby's slot list: Forces.w3m names two forces over their slots, Plain.w3m has none (wc3fixturegen.py).
	@for kind in forces fixedcpu plain solo; do \
		python3 tools/wc3fixturegen.py $(TESTS_RES_DIR)/SlotListMap-$$kind $$kind || exit 1; \
		set --; for f in $(TESTS_RES_DIR)/SlotListMap-$$kind/*; do \
			set -- "$$@" "$$f" "$${f##*/}"; done; \
		$(BIN_DIR)/mpqtool$(EXE_EXT) -mpq $(TESTS_RES_DIR)/Maps/SlotList-$$kind.w3m pack "$$@" || exit 1; \
	done
	@for kind in lobby direct adjustable placed; do \
		python3 tools/wc3fixturegen.py $(TESTS_RES_DIR)/LaunchMap-$$kind $$kind || exit 1; \
		set --; for f in $(TESTS_RES_DIR)/LaunchMap-$$kind/*; do \
			set -- "$$@" "$$f" "$${f##*/}"; done; \
		$(BIN_DIR)/mpqtool$(EXE_EXT) -mpq $(TESTS_RES_DIR)/Maps/Launch-$$kind.w3m pack "$$@" || exit 1; \
	done
	@# A custom campaign (docs/games/warcraft-3/file-docs/w3n.md): its two maps packed into Campaigns/Duo.w3n beside its
	@# war3campaign files, outside tests.mpq as a player's Campaigns folder holds it (test_custom_campaign.c).
	@python3 tools/wc3fixturegen.py $(TESTS_RES_DIR)/LaunchMap-campaign campaign
	@for map in One Two; do \
		set --; for f in $(TESTS_RES_DIR)/LaunchMap-campaign/$$map/*; do set -- "$$@" "$$f" "$${f##*/}"; done; \
		$(BIN_DIR)/mpqtool$(EXE_EXT) -mpq $(TESTS_RES_DIR)/LaunchMap-campaign/Duo/$$map.w3m pack "$$@" || exit 1; \
	done
	@mkdir -p $(TESTS_DIR)/Campaigns
	@set --; for f in $(TESTS_RES_DIR)/LaunchMap-campaign/Duo/*; do set -- "$$@" "$$f" "$${f##*/}"; done; \
	$(BIN_DIR)/mpqtool$(EXE_EXT) -mpq $(TESTS_DIR)/Campaigns/Duo.w3n pack "$$@"
	@# A map saved through the map-file codecs (docs/editor.md): test-wc3-map-launch plays it like Launch-direct.
	@$(BIN_DIR)/maptool$(EXE_EXT) -roundtrip $(TESTS_RES_DIR)/Maps/Launch-direct.w3m -save $(TESTS_RES_DIR)/Maps/Launch-saved.w3m >/dev/null
	@# A map whose properties changed as the editor's Map Properties dialog changes them (docs/editor/map-properties.md):
	@# texts in war3map.w3i (it has no war3map.wts) and camera margins with the playable area and bounds after them.
	@$(BIN_DIR)/maptool$(EXE_EXT) -props $(TESTS_RES_DIR)/Maps/Launch-direct.w3m -set "name=Launch props" \
		-set "loadTitle=Changed title" -margins 3,5,2,4 -save $(TESTS_RES_DIR)/Maps/Launch-props.w3m >/dev/null
	@# A map with a region and a camera added as the editor's palettes add them (docs/editor/regions-and-cameras.md).
	@python3 tools/wc3fixturegen.py $(TESTS_RES_DIR)/LaunchMap-regions regions
	@set --; for f in $(TESTS_RES_DIR)/LaunchMap-regions/*; do set -- "$$@" "$$f" "$${f##*/}"; done; \
	$(BIN_DIR)/mpqtool$(EXE_EXT) -mpq $(TESTS_RES_DIR)/LaunchMap-regions.w3m pack "$$@"
	@$(BIN_DIR)/maptool$(EXE_EXT) -add $(TESTS_RES_DIR)/LaunchMap-regions.w3m -region -64,-64,64,64 -camera 0,0 \
		-save $(TESTS_RES_DIR)/Maps/Launch-regions.w3m >/dev/null
	@# Weather named by war3map.w3i, war3map.w3r and the script, as (2)EchoIsles.w3x names it: the game runs the script's.
	@python3 tools/wc3fixturegen.py $(TESTS_RES_DIR)/LaunchMap-weather weather
	@set --; for f in $(TESTS_RES_DIR)/LaunchMap-weather/*; do set -- "$$@" "$$f" "$${f##*/}"; done; \
	$(BIN_DIR)/mpqtool$(EXE_EXT) -mpq $(TESTS_RES_DIR)/Maps/Launch-weather.w3x pack "$$@"
	@mkdir -p $(TESTS_RES_DIR)/Maps/Codec
	@for map in $$(python3 tools/wc3fixturegen.py $(TESTS_RES_DIR) codec-list); do \
		python3 tools/wc3fixturegen.py $(TESTS_RES_DIR)/CodecMap-$${map%.*} codec-$${map%.*} || exit 1; \
		set --; for f in $$(find $(TESTS_RES_DIR)/CodecMap-$${map%.*} -type f | sort); do \
			set -- "$$@" "$$f" "$${f#$(TESTS_RES_DIR)/CodecMap-$${map%.*}/}"; done; \
		$(BIN_DIR)/mpqtool$(EXE_EXT) -mpq $(TESTS_RES_DIR)/Maps/Codec/$$map pack "$$@" || exit 1; \
	done
	@# The map editor's pathing map (docs/editor/pathing.md): the RoC codec map on terrain of its own, and the same map
	@# in The Frozen Throne's format for the Doodad palette (docs/editor/placement.md).
	@mkdir -p $(TESTS_RES_DIR)/Maps/Editor
	@for kind in pathing:w3m pathing-tft:w3x; do \
		dir=$(TESTS_RES_DIR)/PathingMap-$${kind#*:}; \
		python3 tools/wc3fixturegen.py $$dir $${kind%:*} || exit 1; \
		set --; for f in $$(find $$dir -type f | sort); do set -- "$$@" "$$f" "$${f#$$dir/}"; done; \
		$(BIN_DIR)/mpqtool$(EXE_EXT) -mpq $(TESTS_RES_DIR)/Maps/Editor/Pathing.$${kind#*:} pack "$$@" || exit 1; \
	done
	@# World Editor's UI files and the tables its pathing is built from as each edition's archives hold them, for the
	@# map editor's tests (docs/editor.md); gen holds the generated ones, such as War3.mpq's pathing textures.
	@rm -rf $(EDITOR_DATA_DIR) && mkdir -p $(EDITOR_DATA_DIR)
	@python3 tools/wc3fixturegen.py $(EDITOR_DATA_DIR)/gen/War3 pathtex
	@# War3x.mpq's Scripts\common.j is War3.mpq's with a native of its own (docs/editor/script.md).
	@mkdir -p $(EDITOR_DATA_DIR)/gen/War3x/Scripts
	@cat $(TESTS_SRC_DIR)/EditorData/War3/Scripts/common.j $(TESTS_SRC_DIR)/EditorData/War3x-common.j \
		> $(EDITOR_DATA_DIR)/gen/War3x/Scripts/common.j
	@for mpq in War3 War3Local War3x War3xLocal; do \
		set --; for root in $(TESTS_SRC_DIR)/EditorData $(EDITOR_DATA_DIR)/gen; do \
			[ -d $$root/$$mpq ] || continue; \
			for f in $$(find $$root/$$mpq -type f | sort); do set -- "$$@" "$$f" "$${f#$$root/$$mpq/}"; done; \
		done; \
		$(BIN_DIR)/mpqtool$(EXE_EXT) -mpq $(EDITOR_DATA_DIR)/$$mpq.mpq pack "$$@" || exit 1; \
	done
	@# A map whose players and forces changed as the editor's Scenario dialog changes them (docs/editor/scenario.md): a
	@# third player, a Computer, allied victory and Footman unavailable, war3map.j's World Editor parts rewritten.
	@python3 tools/wc3fixturegen.py $(TESTS_RES_DIR)/LaunchMap-scenario scenario
	@mkdir -p $(TESTS_RES_DIR)/LaunchMap-base && set --; for f in $(TESTS_RES_DIR)/LaunchMap-scenario/*; do \
		set -- "$$@" "$$f" "$${f##*/}"; done; \
	$(BIN_DIR)/mpqtool$(EXE_EXT) -mpq $(TESTS_RES_DIR)/LaunchMap-base/Launch-scenario.w3m pack "$$@"
	@$(BIN_DIR)/maptool$(EXE_EXT) -scenario $(TESTS_RES_DIR)/LaunchMap-base/Launch-scenario.w3m \
		-data $(EDITOR_DATA_DIR)/War3.mpq -data $(EDITOR_DATA_DIR)/War3Local.mpq -player 2,2,1 -force 0,3 \
		-unavailable hfoo -save $(TESTS_RES_DIR)/Maps/Launch-scenario.w3m >/dev/null
	@# Launch-placed's footman and gold mine with their owner and gold changed as the editor's Unit Properties dialog
	@# changes them (docs/editor/object-properties.md), with World Editor's tables from the editor's data.
	@$(BIN_DIR)/maptool$(EXE_EXT) -units $(TESTS_RES_DIR)/Maps/Launch-placed.w3m -data $(EDITOR_DATA_DIR)/War3.mpq \
		-set 0:owner=1 -set 1:gold=7777 -save $(TESTS_RES_DIR)/Maps/Launch-units.w3m >/dev/null
	@# Launch-direct with 32 tiles more at its left and other camera margins, as the editor's Map Size page with Modify
	@# Map Bounds resizes it (docs/editor/map-size.md), the added pathing from the editor data's tables.
	@$(BIN_DIR)/maptool$(EXE_EXT) -props $(TESTS_RES_DIR)/Maps/Launch-direct.w3m -data $(EDITOR_DATA_DIR)/War3.mpq \
		-resize 32,0,0,0 -margins 6,4,4,4 -save $(TESTS_RES_DIR)/Maps/Launch-resized.w3m >/dev/null
	@# Launch-direct with the trigger test_editor_script.c types, checked and saved as the map editor saves it
	@# (docs/editor/script.md): test-wc3-map-launch plays it, and the editor's own save must match it byte for byte.
	@python3 tools/wc3fixturegen.py $(EDITOR_DATA_DIR)/ScriptEdit script
	@$(BIN_DIR)/maptool$(EXE_EXT) -script $(TESTS_RES_DIR)/Maps/Launch-direct.w3m -data $(EDITOR_DATA_DIR)/War3.mpq \
		-j $(EDITOR_DATA_DIR)/ScriptEdit/war3map.j -save $(TESTS_RES_DIR)/Maps/Launch-script.w3m >/dev/null
	@# A map whose object data changed as the editor's Object Editor changes it (docs/editor/object-editor.md), with the
	@# editor data's metadata: the Footman's hit points, a custom Footman of 555, each placed as the Unit palette does,
	@# a custom upgrade of Rhme (R000) with five levels, its own gold and a name for its fourth level, and a custom
	@# ability of AHhb (A000) with five levels and a fifth level's Data A and mana cost, AHhb's second level changed.
	@$(BIN_DIR)/maptool$(EXE_EXT) -objects $(TESTS_RES_DIR)/Maps/Launch-direct.w3m -data $(EDITOR_DATA_DIR)/War3.mpq \
		-data $(EDITOR_DATA_DIR)/War3Local.mpq -obj hfoo.uhpm=777 -new hfoo -obj h000.uhpm=555 -place hfoo,0,0,0 -place h000,256,0,0 \
		-new Rhme -obj R000.glvl=5 -obj R000.gglb=110 -obj R000.gglm=30 -obj R000.gnam:1=Erste -obj R000.gnam:4=Vierte \
		-new AHhb -obj A000.alev=5 -obj A000.Hhb1:5=777 -obj A000.amcs:5=20 -obj AHhb.Hhb1:2=123 \
		-save $(TESTS_RES_DIR)/Maps/Launch-objects.w3m >/dev/null
	@# A map given a decay time and a gold icon of its own as the editor's Gameplay Constants and Game Interface give
	@# them (docs/editor/gameplay-constants.md), with the editor data's metadata: war3mapMisc.txt and war3mapSkin.txt.
	@$(BIN_DIR)/maptool$(EXE_EXT) -misc $(TESTS_RES_DIR)/Maps/Launch-direct.w3m -data $(EDITOR_DATA_DIR)/War3.mpq \
		-data $(EDITOR_DATA_DIR)/War3Local.mpq -set Misc.DecayTime=123.5 -set 'CustomSkin.GoldIcon=UI\Test\Gold.blp' \
		-save $(TESTS_RES_DIR)/Maps/Launch-misc.w3m >/dev/null
	@# The maps File > New Map makes from the editor's data in each edition (docs/editor/new-map.md), which read and
	@# write back byte for byte through the map-file codecs and are melee maps (maptool -melee), with tools/wc3fixturegen.py's NEWMAP_SCRIPT put
	@# in by maptool -script: test-wc3-map-launch plays them. Launch-generated is the new map with a Footman, a region
	@# and a camera put in as the palettes do and no script pasted: maptool -jassgen -save writes the script the editor's
	@# save writes from the map's files and its default triggers (docs/editor/map-script.md). Launch-sound is that map
	@# with a WAV imported as the Import Manager imports it and its sound made as the Sound Editor's Use As Sound,
	@# the region's ambient sound (maptool -imports; docs/editor/import-manager.md, docs/editor/sound-editor.md).
	@python3 tools/wc3fixturegen.py $(EDITOR_DATA_DIR)/NewMap newmap-script
	@for ext in w3m w3x; do \
		new=$(EDITOR_DATA_DIR)/NewMap/New.$$ext; set --; mpqs="War3 War3Local"; \
		if [ $$ext = w3x ]; then mpqs="$$mpqs War3x War3xLocal"; fi; \
		for mpq in $$mpqs; do set -- "$$@" -data $(EDITOR_DATA_DIR)/$$mpq.mpq; done; \
		{ $(BIN_DIR)/maptool$(EXE_EXT) -newmap "$$@" -save $$new && $(BIN_DIR)/maptool$(EXE_EXT) -roundtrip $$new && \
		  $(BIN_DIR)/maptool$(EXE_EXT) -melee $$new "$$@" && \
		  $(BIN_DIR)/maptool$(EXE_EXT) -script $$new "$$@" -j $(EDITOR_DATA_DIR)/NewMap/war3map.j \
			-save $(TESTS_RES_DIR)/Maps/Launch-newmap.$$ext; } > $(TESTS_DIR)/newmap.log 2>&1 || \
		{ cat $(TESTS_DIR)/newmap.log; exit 1; }; \
		gen=$(EDITOR_DATA_DIR)/NewMap/Gen; \
		{ $(BIN_DIR)/maptool$(EXE_EXT) -objects $$new "$$@" -place hfoo,128,-128,0 -save $$gen-placed.$$ext && \
		  $(BIN_DIR)/maptool$(EXE_EXT) -add $$gen-placed.$$ext -region -64,-64,64,64 -camera 0,0 -save $$gen-both.$$ext && \
		  $(BIN_DIR)/maptool$(EXE_EXT) -jassgen $$gen-both.$$ext "$$@" \
			-save $(TESTS_RES_DIR)/Maps/Launch-generated.$$ext; } > $(TESTS_DIR)/generated.log 2>&1 || \
		{ cat $(TESTS_DIR)/generated.log; exit 1; }; \
		{ $(BIN_DIR)/maptool$(EXE_EXT) -imports $$gen-both.$$ext -set file=$(EDITOR_DATA_DIR)/gen/War3/Sound/Fixture/Horn.wav \
			-set sound=1 -set region=0 -save $$gen-sound.$$ext && \
		  $(BIN_DIR)/maptool$(EXE_EXT) -jassgen $$gen-sound.$$ext "$$@" \
			-save $(TESTS_RES_DIR)/Maps/Launch-sound.$$ext; } > $(TESTS_DIR)/sound.log 2>&1 || \
		{ cat $(TESTS_DIR)/sound.log; exit 1; }; \
	done
	@# The pathing maps with imports, as the Import Manager imports them (docs/editor/imported-assets.md): Post.mdx
	@# under the custom path Doodads\Test\Flower.mdx, the model XNon's row names and the data lacks, and Horn.wav under
	@# war3mapImported\. The editor draws the one and plays the other from the map.
	@for ext in w3m w3x; do \
		{ $(BIN_DIR)/maptool$(EXE_EXT) -imports $(TESTS_RES_DIR)/Maps/Editor/Pathing.$$ext \
			-set file=$(EDITOR_DATA_DIR)/gen/War3/Doodads/Test/Post.mdx -set 'path=Doodads\Test\Flower.mdx' \
			-save $(EDITOR_DATA_DIR)/Imported-model.$$ext && \
		  $(BIN_DIR)/maptool$(EXE_EXT) -imports $(EDITOR_DATA_DIR)/Imported-model.$$ext \
			-set file=$(EDITOR_DATA_DIR)/gen/War3/Sound/Fixture/Horn.wav \
			-save $(TESTS_RES_DIR)/Maps/Editor/Imported.$$ext; } > $(TESTS_DIR)/imported.log 2>&1 || \
		{ cat $(TESTS_DIR)/imported.log; exit 1; }; \
	done
	@set --; \
	for f in $$(find $(TESTS_RES_DIR) -type f | sort); do \
		rel=$${f#$(TESTS_RES_DIR)/}; case "$$rel" in TransportMap/*|FixedMap/*|RampTerrain/*|LaunchMap-*/*|CodecMap-*/*|PathingMap-*/*) continue;; esac; set -- "$$@" "$$f" "$$rel"; \
	done; \
	for f in $$(find $(TESTS_SRC_DIR) -type f | sort); do \
		rel=$${f#$(TESTS_SRC_DIR)/}; arc=$$rel; \
		case "$$rel" in TestUI/FrameDef/*|TestUI/CampaignStrings*) arc=UI/$${rel#TestUI/};; \
		MapOverlay/*|EditorData/*) continue;; esac; \
		set -- "$$@" "$$f" "$$arc"; \
	done; \
	$(BIN_DIR)/mpqtool$(EXE_EXT) -mpq $(TESTS_MPQ) pack "$$@"

# install-share first: the editor's tests read build/share/warcraft-3 (UI\OpenWorkWorkEditStrings.txt), so a test run
# after a pull that added strings must not read the copy an older build installed (CI builds fresh and never saw it).
test-assets: install-share
	@echo "[test-assets] verifying archive"
	@$(BIN_DIR)/mpqtool$(EXE_EXT) -mpq $(TESTS_MPQ) ls | grep -q "TestUI/" && echo "  ls OK"
	@$(BIN_DIR)/mpqtool$(EXE_EXT) -mpq $(TESTS_MPQ) cat Maps/Campaign/Human02.w3m | grep -q "Human02" && echo "  cat map OK"
	@$(BIN_DIR)/mpqtool$(EXE_EXT) -mpq $(TESTS_MPQ) cat TestUI/Frames/basic_layout.fdf | grep -q "TestRootFrame" && echo "  cat FDF OK"
	@# Byte for byte: Windows' text-mode stdout once turned every 0x0a into 0x0d 0x0a.
	@test "$$($(BIN_DIR)/mpqtool$(EXE_EXT) -mpq $(TESTS_MPQ) cat TestUI/Frames/basic_layout.fdf | cksum)" = \
		"$$(cksum < $(TESTS_SRC_DIR)/TestUI/Frames/basic_layout.fdf)" && echo "  cat bytes OK"
	@$(BIN_DIR)/mpqtool$(EXE_EXT) -mpq $(TESTS_MPQ) cat TestUI/Textures/solid_white.blp | head -c4 | grep -q "BLP2" && echo "  cat BLP OK"
	@$(BIN_DIR)/mpqtool$(EXE_EXT) -mpq $(TESTS_MPQ) cat Units/ItemData.slk | \
		grep -q "Test Attack Item" && echo "  cat item SLK OK"
	@$(BIN_DIR)/mpqtool$(EXE_EXT) -mpq $(TESTS_MPQ) cat Units/AbilityData.slk | \
		grep -q "AInv" && echo "  cat ability SLK OK"
	@$(BIN_DIR)/mpqtool$(EXE_EXT) -mpq $(TESTS_MPQ) cat Splats/SpawnData.slk | \
		grep -q "TestSpawn" && echo "  cat spawn data OK"
	@$(BIN_DIR)/mpqtool$(EXE_EXT) -mpq $(TESTS_MPQ) cat Units/AbilityBuffData.slk | \
		grep -q "Biml" && echo "  cat ability buff SLK OK"
	@$(BIN_DIR)/mpqtool$(EXE_EXT) -mpq $(TESTS_MPQ) cat Units/UpgradeData.slk | \
		grep -q "Rhme" && echo "  cat upgrade SLK OK"
	@$(BIN_DIR)/mpqtool$(EXE_EXT) -mpq $(TESTS_MPQ) cat Units/ItemFunc.txt | \
		grep -q "spro" && echo "  cat item UI OK"
	@$(BIN_DIR)/mpqtool$(EXE_EXT) -mpq $(TESTS_MPQ) cat UI/war3skins.txt | \
		grep -q "ConsoleInventoryCoverTexture" && echo "  cat skin UI OK"
	@$(BIN_DIR)/mpqtool$(EXE_EXT) -mpq $(TESTS_MPQ) cat UI/SoundInfo/UISounds.slk | \
		grep -q "InterfaceError" && echo "  cat UI sound SLK OK"
	@$(BIN_DIR)/mpqtool$(EXE_EXT) -mpq $(TESTS_MPQ) cat UI/SoundInfo/AbilitySounds.slk | \
		grep -q "TestAbilitySound" && echo "  cat ability sound SLK OK"
	@$(BIN_DIR)/mpqtool$(EXE_EXT) -mpq $(TESTS_MPQ) cat UI/SoundInfo/Music.slk | \
		grep -q "TestMusic" && echo "  cat music SLK OK"
	@$(BIN_DIR)/mpqtool$(EXE_EXT) -mpq $(TESTS_MPQ) cat Units/UnitBalance.slk | grep -q "hpea" && echo "  cat unit SLK OK"
	@$(BIN_DIR)/mpqtool$(EXE_EXT) -mpq $(TESTS_MPQ) cat Scripts/common.j | \
		grep -q "playergameresult" && echo "  cat common.j OK"
	@echo "[test-assets] done — $(TESTS_MPQ)"

$(TESTS_DIR):
	@mkdir -p $@

download: $(ZIP_FILE)
	mkdir -p $(DATA_DIR)
	unzip -o $(ZIP_FILE) -d $(DATA_DIR)

$(ZIP_FILE):
	curl -L -o $(ZIP_FILE) $(ZIP_URL)

WC3_PHONY := wc3-build jass-tool jass sheet renderer game menu editor openwarcraft3 run run-demo run-map dump-wc3-jass wc3-sc2api-proto \
	audit-wc3-maps test-wc3-map-audit audit-wc3-campaign-complete test-wc3-campaign-complete audit-wc3-hero-saveload test-wc3-hero-saveload-audit test-jass-rawcodes test \
	test-gl-shader test-commands test-server-net test-renderer-model test-mdx-geoset test-mdx-ui test-mdx-texture test-renderer-view test-renderer-frame test-renderer-window test-renderer-font test-renderer-fow test-menu test-mpq-compat test-assets test-render-golden \
	update-render-golden openwarcraft3-tests test-wc3-engine download

.PHONY: test-menu-boundary test-game-import-boundary test-game-abi-boundary
test-game-import-boundary: test-game-abi-boundary

test-game-abi-boundary:
	@python3 tools/game_abi_audit.py
	@python3 -m unittest -q tests/test_game_abi_audit.py
	@# The engine-boundary audit's own matcher fixtures: nothing ran them, and one named a removed game's term.
	@python3 tools/engine_boundary_audit.py --self-test

test-menu-boundary:
	@python3 tools/menu_boundary_audit.py

# Payload structs cross the wire byte for byte, and a Windows build lays bitfields out by the Microsoft rules. shared.h
# pins their layouts with static asserts; compiling it under -mms-bitfields lets an x86 Linux run catch a struct whose
# layout only a Windows build would change (#461: every label's font index moved, so a Linux-Windows LAN drew no text).
.PHONY: test-wire-abi
test-wire-abi:
	@echo '#include "common/shared.h"' | $(CC) $(CFLAGS) -mms-bitfields -fsyntax-only -x c -
	@echo "[test-wire-abi] ok"

.PHONY: test-wc3-iso-import
test-wc3-iso-import: $(BIN_DIR)/isoextract$(EXE_EXT) $(BIN_DIR)/wc3setup$(EXE_EXT)
	@python3 tests/test_wc3setup_import.py $(BIN_DIR)/isoextract$(EXE_EXT) $(BIN_DIR)/wc3setup$(EXE_EXT)

.PHONY: test-browser
test-browser:
	node --test port/web/tests/*.test.cjs

# These tests include the terrain bakers directly; keep incremental regression runs current.
$(BIN_DIR)/test_renderer_model$(EXE_EXT): $(wildcard $(WC3_DIR)/renderer/w3m/*.[ch]) renderer/r_cliff.h
$(RENDERER_LIB): $(wildcard $(WC3_DIR)/renderer/w3m/*.h) renderer/r_cliff.h

$(RENDERER_LIB): $(WC3_DIR)/common/wc3_coords.h renderer/r_game.h

.PHONY: test-render-harness test-mpq-compression

$(BIN_DIR)/test_renderer_model$(EXE_EXT): $(wildcard vendor/gl_shader/*.[ch])

$(eval $(call test_schema,test-gl-shader,$(wildcard vendor/gl_shader/*.[ch]),$(TEST_CFLAGS),$(BIN_DIR)/test_gl_shader$(EXE_EXT),tests/test_runner.c tests/test_gl_shader.c shared/test.c,$(LIBS),))

# Prepare a local, generated copy of Blizzard's s2client-proto definitions and
# append Open Work Work's Warcraft III Race values. This target never downloads
# dependencies; SC2API_PROTO_DIR must name a local checkout/source export.
.PHONY: wc3-sc2api-proto
wc3-sc2api-proto:
	@if [ "$(PROTOBUF)" != "1" ]; then \
		echo "wc3-sc2api-proto requires PROTOBUF=1" >&2; exit 1; \
	fi
	@if [ -z "$(SC2API_PROTO_DIR)" ]; then \
		echo "set SC2API_PROTO_DIR to a local Blizzard s2client-proto checkout/export" >&2; exit 1; \
	fi
	@if ! command -v "$(PROTOC_C)" >/dev/null 2>&1; then \
		echo "wc3-sc2api-proto requires $(PROTOC_C)" >&2; exit 1; \
	fi
	@python3 tools/prepare_sc2api_proto.py --source "$(SC2API_PROTO_DIR)" --output "$(SC2API_PROTO_GEN_DIR)"
	@rm -rf "$(SC2API_C_GEN_DIR)"
	@mkdir -p "$(SC2API_C_GEN_DIR)"
	@"$(PROTOC_C)" --proto_path="$(SC2API_PROTO_GEN_DIR)" --c_out="$(SC2API_C_GEN_DIR)" \
		"$(SC2API_PROTO_GEN_DIR)"/s2clientprotocol/*.proto
	@echo "[wc3-sc2api-proto]"

.PHONY: test-sc2api-transport
ifeq ($(SC2API),1)
test-sc2api-transport: $(WC3_TEST_BINARY) test-assets
	@python3 tests/test_sc2api_transport.py --binary "$(WC3_TEST_BINARY)" --data "$(TESTS_DIR)"
else
test-sc2api-transport:
	@echo "test-sc2api-transport requires SC2API=1" >&2; exit 1
endif

# Driver-level shadow filtering regression; requires a GL display (hidden window).
.PHONY: test-renderer-shadow-pixels
$(eval $(call test_schema,test-renderer-shadow-pixels,$(RENDERER_LIB) $(SHARED_LIB),$(TEST_CFLAGS),$(BIN_DIR)/test_renderer_shadow_pixels$(EXE_EXT),tests/test_runner.c tests/test_renderer_shadow_pixels.c,-lrenderer -lshared -lm $(LIBS),))

.PHONY: test-test-build
test-test-build:
	@python3 tests/test_test_build.py
	@python3 tests/test_ci_throughput.py

# maptool -roundtrip includes the map-file codecs (games/warcraft-3/common/w3_*.c) directly, as tools include mpq.c.
$(BIN_DIR)/maptool$(EXE_EXT): $(wildcard $(WC3_DIR)/common/w3_*.[ch]) tools/maptool_minimap.inc tools/maptool_models.inc tools/maptool_script.inc tools/maptool_regions.inc tools/maptool_newmap.inc tools/maptool_mapscript.inc tools/maptool_jassgen.inc tools/maptool_objects.inc tools/maptool_props.inc tools/maptool_imports.inc tools/maptool_misc.inc tools/maptool_usage.inc
