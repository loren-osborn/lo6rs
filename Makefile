# GNU Make launcher. CMake owns all compilation and dependency tracking.
.DEFAULT_GOAL := all
CMAKE ?= cmake
CTEST ?= ctest
BUILD_DIR ?= build
CONFIG ?= Debug
JOBS ?= 2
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
	$(CTEST) --test-dir "$(BUILD_DIR)" -C "$(CONFIG)" --output-on-failure $(CTEST_ARGS)

list-tests: configure
	$(CTEST) --test-dir "$(BUILD_DIR)" -C "$(CONFIG)" -N

clean: check-build-dir
	@if test -f "$(BUILD_DIR)/CMakeCache.txt"; then $(CMAKE) --build "$(BUILD_DIR)" --config "$(CONFIG)" --target clean; fi

install: build
	$(CMAKE) --install "$(BUILD_DIR)" --config "$(CONFIG)" --prefix "$(PREFIX)"

alife format format-check install-hooks uninstall-hooks: configure
	+$(CMAKE) --build "$(BUILD_DIR)" --config "$(CONFIG)" --target $@

help:
	@printf '%s\n' 'make [all|configure|build|test|list-tests|clean|install|format|format-check|install-hooks|uninstall-hooks|alife]' \
	  'BUILD_DIR=build[/profile] CONFIG=Debug JOBS=2' \
	  'CMAKE_ARGS="-DOPTION=VALUE ..." CTEST_ARGS="-R pattern" PREFIX=...'
