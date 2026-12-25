# Makefile for TemplateBuild
#
# Requires: GNU Make (MSYS2 / Git Bash on Windows, make on Linux/macOS),
#           CMake 3.21+, Qt6 6.6+
#
# Usage: make <target>
# Help:   make help

# ----------------------------------------------------------------
# Variables (overridable: make CMAKE_BUILD_TYPE=Release cmake-build)
# ----------------------------------------------------------------
BUILD_DIR   := build
DIST_DIR    := dist
CMAKE_BUILD_TYPE ?= Release

ifeq ($(OS),Windows_NT)
    EXE   := .exe
    NULL  := /dev/null
else
    EXE   :=
    NULL  := /dev/null
endif

RM := rm -rf

.PHONY: all help clean clean-build distclean \
        cmake cmake-configure cmake-build cmake-run cmake-clean

# ----------------------------------------------------------------
# Default target
# ----------------------------------------------------------------
all: help

help: ## Show this help
	@echo "TemplateBuild - Makefile"
	@echo ""
	@echo "Available targets:"
	@echo ""
	@echo "  C++ / Qt6 (CMake):"
	@echo "    make cmake          Configure and build C++ version in build/"
	@echo "    make cmake-run      Run build/TemplateBuild$(EXE)"
	@echo "    make cmake-clean    Remove build/ directory"
	@echo ""
	@echo "  Clean:"
	@echo "    make clean          Remove build/ and dist/ (alias for clean-build)"
	@echo "    make clean-build    Remove build/ and dist/"
	@echo "    make distclean      Full cleanup (build, dist)"
	@echo ""
	@echo "Example (MSYS2 / Git Bash): make cmake && make cmake-run"

# ----------------------------------------------------------------
# C++ / Qt6 (CMake)
# ----------------------------------------------------------------
cmake: cmake-build ## Configure and build C++ version

cmake-configure:
	cmake -S . -B $(BUILD_DIR) -DCMAKE_BUILD_TYPE=$(CMAKE_BUILD_TYPE)

cmake-build: cmake-configure
	cmake --build $(BUILD_DIR) --config $(CMAKE_BUILD_TYPE)
	@echo "Done: $(BUILD_DIR)/TemplateBuild$(EXE)"

cmake-run: ## Run the built C++ version
	./$(BUILD_DIR)/TemplateBuild$(EXE)

cmake-clean: ## Remove the build directory
	$(RM) $(BUILD_DIR) 2>$(NULL) || true

# ----------------------------------------------------------------
# Clean
# ----------------------------------------------------------------
clean: clean-build ## Remove build/ and dist/

clean-build: ## Remove build/ and dist/
	$(RM) $(BUILD_DIR) $(DIST_DIR) 2>$(NULL) || true
	@echo "$(BUILD_DIR)/$(DIST_DIR) removed"

distclean: clean-build ## Full project cleanup
	@echo "Full cleanup complete"
