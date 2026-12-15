# GNU Make launcher. CMake owns all compilation and dependency tracking.
.DEFAULT_GOAL := all

# User-overridable tools and build profile (make VARIABLE=value).
CMAKE ?= cmake
CTEST ?= ctest
GIT ?= git

# CMake owns the cache and compiler selection. Extra arguments are shell lists.
# Explicit BUILD_DIR or CONFIG retains the legacy direct-CMake workflow.
# Otherwise use the same named preset as IDEs and native CMake.
ifeq ($(origin BUILD_DIR)$(origin CONFIG),undefinedundefined)
  ifeq ($(shell uname -s),Darwin)
    PRESET ?= ninja-appleclang-debug-err_as_val_only-rtti
  else
    PRESET ?= ninja-gcc-debug-err_as_val_only-rtti
  endif
endif
ifneq ($(strip $(PRESET)),)
  BUILD_DIR ?= build/$(PRESET)
  ifneq ($(BUILD_DIR),build/$(PRESET))
    $(error PRESET and BUILD_DIR disagree; select one workflow)
  endif
  # Single-config presets encode their configuration. Multi-config users
  # choose CONFIG=Release explicitly, or use native build/test presets.
  CONFIG ?= $(if $(findstring -release-,$(PRESET)),Release,Debug)
  ifneq ($(findstring -debug-,$(PRESET)),)
    ifneq ($(CONFIG),Debug)
      $(error CONFIG disagrees with the single-config PRESET)
    endif
  endif
  ifneq ($(findstring -release-,$(PRESET)),)
    ifneq ($(CONFIG),Release)
      $(error CONFIG disagrees with the single-config PRESET)
    endif
  endif
  CONFIGURE_ARGS = --preset "$(PRESET)"
else
  BUILD_DIR ?= build/legacy-$(CONFIG)
  CONFIG ?= Debug
  CONFIGURE_ARGS = -S . -B "$(BUILD_DIR)" -DCMAKE_BUILD_TYPE="$(CONFIG)"
endif
JOBS ?= 2
TEST_JOBS ?= 1
CMAKE_ARGS ?=
CTEST_ARGS ?=
PREFIX ?= $(HOME)/.local

# All maintenance tasks delegate to a CMake target with the same name.
MAINTENANCE_TARGETS := alife format format-check install-hooks uninstall-hooks \
                       doxygen doxygen-markdown

.PHONY: all configure build test list-tests install clean distclean \
        distclean-preview help check-build-dir check-clean-checkout \
        $(MAINTENANCE_TARGETS)
all: build

# Restrict the launcher to the repository's build tree; native CMake remains
# available to applications with their own build layout.
check-build-dir:
	@case " $(CMAKE_ARGS) " in *" -B"*|*" -S"*|*" --preset"*) echo 'Use BUILD_DIR or PRESET, not a source/build/preset override in CMAKE_ARGS.' >&2; exit 1;; esac
	@case "$(BUILD_DIR)" in build|build/*) ;; *) echo 'BUILD_DIR must be build or a path beneath build/' >&2; exit 1;; esac; \
	case "/$(BUILD_DIR)/" in */../*) echo 'BUILD_DIR must not contain .. components' >&2; exit 1;; esac


# Configure before invoking native build targets so changed options take effect.
configure: check-build-dir
	"$(CMAKE)" $(CONFIGURE_ARGS) $(CMAKE_ARGS)

build: configure
	+"$(CMAKE)" --build "$(BUILD_DIR)" --config "$(CONFIG)" --parallel $(JOBS)


# CTest owns the test inventory. Print the configured SDK hints only after a
# successful run; an actual test failure must retain its nonzero exit status.
test: build
	CMAKE_BUILD_PARALLEL_LEVEL="$(JOBS)" "$(CTEST)" --test-dir "$(BUILD_DIR)" -C "$(CONFIG)" --output-on-failure --parallel $(TEST_JOBS) $(CTEST_ARGS)
	@for status in lo6rs-scripting-status.txt lo6rs-physfs-status.txt; do \
	  if test -s "$(BUILD_DIR)/$$status"; then \
	    "$(CMAKE)" -E cat "$(BUILD_DIR)/$$status" || exit $$?; \
	  fi; \
	done

list-tests: configure
	"$(CTEST)" --test-dir "$(BUILD_DIR)" -C "$(CONFIG)" -N $(CTEST_ARGS)


# Do not configure a new tree just to clean it; keep an existing CMake cache.
clean: check-build-dir
	@if test -f "$(BUILD_DIR)/CMakeCache.txt"; then "$(CMAKE)" --build "$(BUILD_DIR)" --config "$(CONFIG)" --target clean; fi

# Never clean a parent checkout or an exported source archive. Git's ignore
# rules are the cleanup inventory; one force flag protects nested repositories.
check-clean-checkout:
	@test "$$("$(GIT)" rev-parse --is-inside-work-tree 2>/dev/null)" = true && \
	  test -z "$$("$(GIT)" rev-parse --show-prefix)" || \
	  { echo 'distclean requires Git and must run from the checkout root.' >&2; exit 1; }

distclean-preview: check-clean-checkout
	"$(GIT)" clean -ndX

distclean: check-clean-checkout
	@echo 'Removing ignored, untracked artifacts (including any ignored bundles inside this checkout).'
	"$(GIT)" clean -fdX

install: build
	"$(CMAKE)" --install "$(BUILD_DIR)" --config "$(CONFIG)" --prefix "$(PREFIX)"

$(MAINTENANCE_TARGETS): configure
	+"$(CMAKE)" --build "$(BUILD_DIR)" --config "$(CONFIG)" --target $@

help:
	@printf '%s\n' \
	  'LO6RS GNU Make launcher' \
	  '' \
	  'This Makefile is a thin wrapper around CMake for common repository tasks.' \
	  'Ordinary application builds still use CMake directly when appropriate.' \
	  '' \
	  'Common targets:' \
	  '  make / make all       Configure, then build the default target.' \
	  '  make configure       Configure the selected build directory only.' \
	  '  make build            Configure, then build the default target.' \
	  '  make test             Build, then run the full CTest suite (scripting SDKs auto-detected).' \
	  '  make list-tests       Configure and list registered CTest entries.' \
	  '  make install          Build and install under PREFIX.' \
	  '  make clean            Clean the configured build tree (keep CMake cache).' \
	  '  make distclean        Remove all ignored untracked files, including builds and bundles.' \
	  '  make distclean-preview  Preview distclean without deleting files.' \
	  '' \
	  'Repository-specific helper targets:' \
	  '  make alife            Build the ALife example target.' \
	  '  make format           Reformat until stable (at most five rewrite passes).' \
	  '  make format-check     Check formatting without modifying files.' \
	  '  make install-hooks    Install the repository pre-commit hook.' \
	  '  make uninstall-hooks  Remove the repository pre-commit hook.' \
	  '  make doxygen          Generate optional local API/source reference docs.' \
	  '  make doxygen-markdown Regenerate GitHub-readable reference in docs/api.' \
	  '' \
	  'Useful variables:' \
	  '  PRESET=name              Shared CMake configure preset (default Ninja err_as_val_only-rtti).' \
	  '  BUILD_DIR=build[/name]   Build directory (must stay under build/).' \
	  '  CONFIG=Debug|Release     CMake build type. Default: Debug.' \
	  '  JOBS=N                   Parallel build jobs, including nested CTest builds. Default: 2.' \
	  '  TEST_JOBS=N              Parallel CTest jobs. Default: 1 (serial).' \
	  '  PREFIX=/path             Install prefix. Default: $$HOME/.local.' \
	  '  CMAKE_ARGS="..."         Extra arguments forwarded to CMake configure.' \
	  '  CTEST_ARGS="..."         Extra arguments forwarded to CTest.' \
	  '  GIT=git                  Git executable for distclean targets.' \
	  '' \
	  'Examples:' \
	  '  make build' \
	  '  make test BUILD_DIR=build/gcc-release CONFIG=Release JOBS=8 TEST_JOBS=8' \
	  '  make test CMAKE_ARGS="-DLO6RS_WITH_DUKTAPE=AUTO -DLO6RS_WITH_NODE=AUTO -DLO6RS_WITH_LUA=AUTO"' \
	  '  make test CMAKE_ARGS="-DLO6RS_WITH_DUKTAPE=ON -DLO6RS_WITH_NODE=ON -DLO6RS_WITH_LUA=ON -DLO6RS_REQUIRE_SCRIPT_ENGINES=ON"' \
	  '  make list-tests CTEST_ARGS="-R alife"' \
	  '  make format-check' \
	  '  make install PREFIX=$$HOME/.local' \
	  '' \
	  'For lower-level control, you can always call CMake and CTest directly.'
