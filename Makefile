# GNU Make launcher. CMake owns all compilation and dependency tracking.
.DEFAULT_GOAL := all
CMAKE ?= cmake
CTEST ?= ctest
BUILD_DIR ?= build
CONFIG ?= Debug
JOBS ?= 2
TEST_JOBS ?= 1
CMAKE_ARGS ?=
CTEST_ARGS ?=
PREFIX ?= $(HOME)/.local

.PHONY: all configure build test list-tests clean install help check-build-dir format format-check install-hooks uninstall-hooks alife
all: build

# Restrict the launcher to the repository's build tree; native CMake remains
# available to applications with their own build layout.
check-build-dir:
	@case "$(BUILD_DIR)" in build|build/*) ;; *) echo 'BUILD_DIR must be build or a path beneath build/' >&2; exit 1;; esac; \
	case "/$(BUILD_DIR)/" in */../*) echo 'BUILD_DIR must not contain .. components' >&2; exit 1;; esac

configure: check-build-dir
	$(CMAKE) -S . -B "$(BUILD_DIR)" -DCMAKE_BUILD_TYPE="$(CONFIG)" $(CMAKE_ARGS)

build: configure
	+$(CMAKE) --build "$(BUILD_DIR)" --config "$(CONFIG)" --parallel $(JOBS)

test: build
	$(CTEST) --test-dir "$(BUILD_DIR)" -C "$(CONFIG)" --output-on-failure --parallel $(TEST_JOBS) $(CTEST_ARGS)
	@if test -s "$(BUILD_DIR)/lo6rs-scripting-status.txt"; then $(CMAKE) -E cat "$(BUILD_DIR)/lo6rs-scripting-status.txt"; fi

list-tests: configure
	$(CTEST) --test-dir "$(BUILD_DIR)" -C "$(CONFIG)" -N $(CTEST_ARGS)

clean: check-build-dir
	@if test -f "$(BUILD_DIR)/CMakeCache.txt"; then $(CMAKE) --build "$(BUILD_DIR)" --config "$(CONFIG)" --target clean; fi

install: build
	$(CMAKE) --install "$(BUILD_DIR)" --config "$(CONFIG)" --prefix "$(PREFIX)"

alife format format-check install-hooks uninstall-hooks: configure
	+$(CMAKE) --build "$(BUILD_DIR)" --config "$(CONFIG)" --target $@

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
	  '  make clean            Clean the configured build tree.' \
	  '' \
	  'Repository-specific helper targets:' \
	  '  make alife            Build the ALife example target.' \
	  '  make format           Reformat supported source files in place.' \
	  '  make format-check     Check formatting without modifying files.' \
	  '  make install-hooks    Install the repository pre-commit hook.' \
	  '  make uninstall-hooks  Remove the repository pre-commit hook.' \
	  '' \
	  'Useful variables:' \
	  '  BUILD_DIR=build[/name]   Build directory (must stay under build/).' \
	  '  CONFIG=Debug|Release     CMake build type. Default: Debug.' \
	  '  JOBS=N                   Parallel build jobs. Default: 2.' \
	  '  TEST_JOBS=N              Parallel CTest jobs. Default: 1 (serial).' \
	  '  PREFIX=/path             Install prefix. Default: $$HOME/.local.' \
	  '  CMAKE_ARGS="..."         Extra arguments forwarded to CMake configure.' \
	  '  CTEST_ARGS="..."         Extra arguments forwarded to CTest.' \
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
