# =============================================================================
#  Project configuration (config.mk) — Vulkan C++23 Starter Template
# =============================================================================
#  This is the ONLY build file you normally need to edit. The Makefile next to
#  it contains the generic build machinery (modeled after C-Template) and reads
#  every setting below.
#
#  Every variable uses `?=` so it can also be overridden from the command line:
#      make PROJECT=my-engine BUILD=release WERROR=1
# =============================================================================

# --- Identity ----------------------------------------------------------------

# Name of the produced binary. Defaults to the name of the project folder, so
# renaming the folder renames the program (and VS Code's launch.json follows
# automatically). Spaces in the folder name are converted to underscores.
PROJECT ?= $(PROJECT_DIR_NAME)

# Exposed to the code as the PROJECT_VERSION string macro.
VERSION ?= 0.1.0

# What to build:
#   executable - a Vulkan program              (build/<mode>/bin/<name>[.exe])
#   static     - a static library              (build/<mode>/bin/lib<name>.a)
#   shared     - a shared library / DLL        (build/<mode>/bin/<name>.dll, lib<name>.so, lib<name>.dylib)
PROJECT_TYPE ?= executable

# Default build mode: debug or release (`make release` is a shortcut).
#   debug   -> -g3 -O0 -DDEBUG (enables Vulkan validation layers & shader debug info)
#   release -> -O2 -DNDEBUG    (disables validation layers & optimizes SPIR-V shaders)
BUILD ?= debug

# --- Toolchain ---------------------------------------------------------------

# Any GCC-compatible C++ compiler works: g++, clang++, x86_64-w64-mingw32-g++, ...
# (make has a built-in default of `g++`, hence the origin check: CXX set in the
# environment or on the command line still wins.)
ifeq ($(origin CXX),default)
CXX := g++
endif

# --- Language and warnings ---------------------------------------------------

# C++ standard: c++23, c++20, c++17, ...
CXX_STANDARD ?= c++23

# Note: -Wno-missing-field-initializers allows concise C++20/23 designated
# initializers for large Vulkan structs (where omitted fields zero-initialize).
WARNINGS ?= -Wall -Wextra -Wpedantic -Wshadow -Wformat=2 -Wundef \
            -Wnon-virtual-dtor -Woverloaded-virtual -Wno-missing-field-initializers

# Set to 1 to turn every warning into an error (recommended for CI).
WERROR ?= 0

# --- Per-mode flags ----------------------------------------------------------

DEBUG_CXXFLAGS   ?= -g3 -O0 -DDEBUG
RELEASE_CXXFLAGS ?= -O2 -DNDEBUG

DEBUG_LDFLAGS   ?=
RELEASE_LDFLAGS ?= -s

# Shader compiler flags per build mode (`-g` embeds source debug info for RenderDoc).
DEBUG_SHADER_FLAGS   ?= -g
RELEASE_SHADER_FLAGS ?= -O

# Sanitizers, e.g. `make SANITIZE=address,undefined`.
# Supported on Linux/macOS. MinGW only supports a subset (or none) of them.
SANITIZE ?=

# --- Extra flags (appended to the defaults computed by the Makefile) ---------

# If the LunarG Vulkan SDK environment variable is present, add its headers/libs.
ifneq ($(strip $(VULKAN_SDK)),)
  ifeq ($(OS),Windows_NT)
    EXTRA_CPPFLAGS += -I"$(VULKAN_SDK)/Include"
    EXTRA_LDFLAGS  += -L"$(VULKAN_SDK)/Lib"
  else
    EXTRA_CPPFLAGS += -I"$(VULKAN_SDK)/include"
    EXTRA_LDFLAGS  += -L"$(VULKAN_SDK)/lib"
  endif
endif

# macOS Homebrew include and library paths.
ifneq ($(OS),Windows_NT)
ifeq ($(shell uname -s 2>/dev/null),Darwin)
  EXTRA_CPPFLAGS += -I/opt/homebrew/include -I/usr/local/include
  EXTRA_LDFLAGS  += -L/opt/homebrew/lib -L/usr/local/lib
endif
endif

# Preprocessor flags.
# Tip for GLM (when you add GLM from chapter "Uniform buffers" of vulkan-tutorial.com):
#   EXTRA_CPPFLAGS += -DGLM_FORCE_RADIANS -DGLM_FORCE_DEPTH_ZERO_TO_ONE
EXTRA_CPPFLAGS ?=
# Compiler flags, e.g. -march=native
EXTRA_CXXFLAGS ?=
# Linker flags, e.g. -mwindows (GUI app without a console on Windows)
EXTRA_LDFLAGS ?=
# Extra glslc shader compiler flags, e.g. --target-env=vulkan1.3 -Ishaders/include
EXTRA_SHADER_FLAGS ?=

# pkg-config packages to compile and link against (Vulkan and GLFW by default).
# Add `glm` here if installed via system package manager, or drop GLM into include/vendor/glm/.
PKG_CONFIG_PACKAGES ?= vulkan glfw3

# System libraries ALWAYS linked (even when pkg-config succeeds).
# Examples: -lws2_32 -lwinmm (Windows), -lpthread -lm (Linux).
LDLIBS ?=

# Platform fallback libraries used ONLY if pkg-config finds nothing for PKG_CONFIG_PACKAGES.
ifeq ($(OS),Windows_NT)
  FALLBACK_LDLIBS ?= -lvulkan-1 -lglfw3 -lgdi32
else ifeq ($(shell uname -s 2>/dev/null),Darwin)
  FALLBACK_LDLIBS ?= -lvulkan -lglfw -framework Cocoa -framework IOKit -framework CoreVideo
else
  FALLBACK_LDLIBS ?= -lvulkan -lglfw -ldl -lpthread -lX11 -lXxf86vm -lXrandr -lXi
endif

# --- Drop-in libraries & layout ----------------------------------------------

# Project directories (all scanned recursively by the Makefile):
#   src/     -> C++ source files (.cpp) and internal headers (.hpp/.h)
#   include/ -> Public & third-party header files (.hpp/.h); put 3rd-party code in include/vendor/
#   shaders/ -> GLSL shaders (.vert, .frag, .comp, ...) compiled by glslc to SPIR-V
#   lib/     -> Third-party static & import libraries (.a, .lib, .dll.a, .so, .dylib)
#   bin/     -> Third-party runtime shared libraries (.dll, .so, .dylib) copied to build/<mode>/bin/
#   tests/   -> Unit tests (test_*.cpp)
SRC_DIR    ?= src
INC_DIR    ?= include
SHADER_DIR ?= shaders
LIB_DIR    ?= lib
BIN_DIR    ?= bin
TEST_DIR   ?= tests
BUILD_DIR  ?= build

# Libraries found in lib/ are linked automatically when AUTO_LINK is 1.
# Set to 0 to list them manually in LDLIBS.
AUTO_LINK ?= 1

# File names (patterns allowed) in lib/ that must NOT be linked automatically,
# e.g. libglfw3_debug.a or %_static.lib
AUTO_LINK_EXCLUDE ?=

# Patterns excluded from `make format` and `make format-check` (e.g. vendored 3rd-party headers).
FORMAT_EXCLUDE ?= $(INC_DIR)/vendor/%

# The source file holding main(). It is left out when linking the test
# executables (each test has its own main()) and for library projects.
MAIN_SRC ?= $(SRC_DIR)/main.cpp

# --- Tooling -----------------------------------------------------------------

# Shader compiler (glslc ships with the LunarG Vulkan SDK and MSYS2 shaderc).
GLSLC ?= glslc

# Generate compile_commands.json for clangd / clang-tidy on every make run.
COMPILE_COMMANDS ?= 1

CLANG_FORMAT ?= clang-format
CLANG_TIDY   ?= clang-tidy
PKG_CONFIG   ?= pkg-config

# Arguments passed to the program by `make run`, e.g. make run ARGS="--width 1280 --height 720"
ARGS ?=
