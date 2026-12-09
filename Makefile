# =============================================================================
#  Generic Vulkan C++23 build system (Makefile) — modeled after C-Template
# =============================================================================
#  You normally do NOT need to edit this file:
#    - project settings live in config.mk
#    - source files go into src/, headers into include/
#    - GLSL shaders go into shaders/ (auto-compiled to SPIR-V with glslc)
#    - third-party libraries go into lib/, runtime DLLs/shared libs into bin/
#    - unit tests go into tests/ (test_*.cpp)
#
#  Works on Windows (MSYS2 / MinGW-w64, from a POSIX shell OR plain cmd.exe),
#  Linux and macOS with GNU Make. Run `make help` for the available targets.
# =============================================================================

# --- Helpers -----------------------------------------------------------------

empty :=
space := $(empty) $(empty)
comma := ,
define newline


endef

# Recursive wildcard: $(call rwildcard,<dir>,<pattern>)
rwildcard = $(foreach d,$(wildcard $(1:=/*)),$(call rwildcard,$d,$2) $(filter $(subst *,%,$2),$d))

# Recursive directory finder: $(call find_dirs,<dir>) returns <dir> and all subdirectories
find_dirs = $(sort $(patsubst %/,%,$1 $(dir $(wildcard $1/*/) $(call rwildcard,$1,*))))

# Folder name of the project (spaces replaced by underscores).
PROJECT_DIR_NAME := $(subst ?,_,$(notdir $(subst $(space),?,$(CURDIR))))

# --- Configuration (with fallbacks if config.mk is untouched or missing) -----

-include config.mk

PROJECT              ?= $(PROJECT_DIR_NAME)
VERSION              ?= 0.1.0
PROJECT_TYPE         ?= executable
BUILD                ?= debug
ifeq ($(origin CXX),default)
CXX                  := g++
endif
CXX_STANDARD         ?= c++23
WARNINGS             ?= -Wall -Wextra -Wpedantic -Wshadow -Wformat=2 -Wundef \
                        -Wnon-virtual-dtor -Woverloaded-virtual -Wno-missing-field-initializers
WERROR               ?= 0
DEBUG_CXXFLAGS       ?= -g3 -O0 -DDEBUG
RELEASE_CXXFLAGS     ?= -O2 -DNDEBUG
DEBUG_LDFLAGS        ?=
RELEASE_LDFLAGS      ?= -s
DEBUG_SHADER_FLAGS   ?= -g
RELEASE_SHADER_FLAGS ?= -O
SANITIZE             ?=
EXTRA_CPPFLAGS       ?=
EXTRA_CXXFLAGS       ?=
EXTRA_LDFLAGS        ?=
EXTRA_SHADER_FLAGS   ?=
LDLIBS               ?=
FALLBACK_LDLIBS      ?=
PKG_CONFIG_PACKAGES  ?= vulkan glfw3
SRC_DIR              ?= src
INC_DIR              ?= include
SHADER_DIR           ?= shaders
LIB_DIR              ?= lib
BIN_DIR              ?= bin
TEST_DIR             ?= tests
BUILD_DIR            ?= build
LSAN_SUPPRESSIONS    ?= $(TEST_DIR)/lsan.supp
AUTO_LINK            ?= 1
AUTO_LINK_EXCLUDE    ?=
FORMAT_EXCLUDE       ?= $(INC_DIR)/vendor/%
MAIN_SRC             ?= $(SRC_DIR)/main.cpp
COMPILE_COMMANDS     ?= 1
CLANG_FORMAT         ?= clang-format
CLANG_TIDY           ?= clang-tidy
PKG_CONFIG           ?= pkg-config
GLSLC                ?= glslc
ARGS                 ?=

.DEFAULT_GOAL := all

# `make release <goals>` / `make debug <goals>` select the build mode.
ifneq ($(filter release,$(MAKECMDGOALS)),)
override BUILD := release
endif
ifneq ($(filter debug,$(MAKECMDGOALS)),)
override BUILD := debug
endif

# --- Host / shell detection --------------------------------------------------

# Which shell runs the recipes? On Windows, GNU Make uses sh.exe when it is on
# PATH (MSYS2, Git for Windows, w64devkit) and falls back to cmd.exe otherwise.
ifeq ($(OS),Windows_NT)
  ifeq ($(shell echo "q"),"q")
    SHELL_TYPE := cmd
  else
    SHELL_TYPE := sh
  endif
else
  SHELL_TYPE := sh
endif

# Target platform (override with PLATFORM=windows|linux|macos when cross-compiling).
ifndef PLATFORM
  ifeq ($(OS),Windows_NT)
    PLATFORM := windows
  else ifeq ($(shell uname -s 2>/dev/null),Darwin)
    PLATFORM := macos
  else
    PLATFORM := linux
  endif
endif

# GNU Make >= 4 (needed for $(file) and for setting -j from inside the makefile).
MAKE_4 := $(if $(filter 4,$(firstword $(sort $(MAKE_VERSION) 4))),1,)

# --- Shell abstraction -------------------------------------------------------

ifeq ($(SHELL_TYPE),cmd)
  native_path = $(subst /,\,$1)
  DEV_NULL := nul
  MKDIR    = if not exist "$(call native_path,$1)" mkdir "$(call native_path,$1)"
  RMDIR    = if exist "$(call native_path,$1)" rmdir /s /q "$(call native_path,$1)"
  RMFILE   = if exist "$(call native_path,$1)" del /q "$(call native_path,$1)"
  COPY     = copy /y "$(call native_path,$1)" "$(call native_path,$2)" >nul
  RUN      = $(call native_path,$1)
  LOGLINE  = @echo   $1	$2
else
  DEV_NULL := /dev/null
  MKDIR    = mkdir -p "$1"
  RMDIR    = rm -rf "$1"
  RMFILE   = rm -f "$1"
  COPY     = cp -f "$1" "$2"
  RUN      = $(if $(filter /%,$1),$1,./$1)
  LOGLINE  = @printf '  %-6s %s\n' '$1' '$2'
endif

# Quiet output by default; `make V=1` prints the full commands.
ifeq ($(V),1)
  Q :=
  LOG =
else
  Q := @
  LOG = $(LOGLINE)
endif

# Parallel build by default (override with `make -jN` or JOBS=N).
ifeq ($(MAKE_4),1)
  ifeq ($(filter -j%,$(MAKEFLAGS)),)
    ifeq ($(OS),Windows_NT)
      JOBS ?= $(if $(NUMBER_OF_PROCESSORS),$(NUMBER_OF_PROCESSORS),4)
    else
      JOBS ?= $(shell nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 1)
    endif
    MAKEFLAGS += -j$(JOBS)
  endif
endif

# `make clean all` must not run clean in parallel with the build.
ifneq ($(filter clean rebuild,$(MAKECMDGOALS)),)
.NOTPARALLEL:
endif

# --- Build mode --------------------------------------------------------------

ifeq ($(BUILD),debug)
  MODE_CXXFLAGS     := $(DEBUG_CXXFLAGS)
  MODE_LDFLAGS      := $(DEBUG_LDFLAGS)
  MODE_SHADER_FLAGS := $(DEBUG_SHADER_FLAGS)
else ifeq ($(BUILD),release)
  MODE_CXXFLAGS     := $(RELEASE_CXXFLAGS)
  MODE_LDFLAGS      := $(RELEASE_LDFLAGS)
  MODE_SHADER_FLAGS := $(RELEASE_SHADER_FLAGS)
else
  $(error BUILD must be 'debug' or 'release', got '$(BUILD)')
endif

OUT_DIR     := $(BUILD_DIR)/$(BUILD)
OBJ_DIR     := $(OUT_DIR)/obj
OUT_BIN_DIR := $(OUT_DIR)/bin

# --- Platform specifics ------------------------------------------------------

ifeq ($(PLATFORM),windows)
  EXE           := .exe
  SHARED_NAME   := $(PROJECT).dll
  LINK_LIB_GLOB := *.a *.lib
  RUNTIME_GLOB  := *.dll
  RPATH         :=
  LINK_GROUP    := 1
else ifeq ($(PLATFORM),macos)
  EXE           :=
  SHARED_NAME   := lib$(PROJECT).dylib
  LINK_LIB_GLOB := *.a *.dylib
  RUNTIME_GLOB  := *.dylib
  RPATH         := -Wl,-rpath,@executable_path -Wl,-rpath,/opt/homebrew/lib -Wl,-rpath,/usr/local/lib
  LINK_GROUP    :=
  MODE_LDFLAGS  := $(filter-out -s,$(MODE_LDFLAGS))
else
  EXE           :=
  SHARED_NAME   := lib$(PROJECT).so
  LINK_LIB_GLOB := *.a *.so
  RUNTIME_GLOB  := *.so *.so.*
  RPATH         := -Wl,-rpath,'$$ORIGIN'
  LINK_GROUP    := 1
endif

# Apply LeakSanitizer suppressions for third-party Vulkan/Mesa drivers on Linux
# when running with `SANITIZE=address,...`, unless the caller already supplied
# `suppressions=` in LSAN_OPTIONS.
ifeq ($(PLATFORM),linux)
  ifneq ($(findstring address,$(SANITIZE)),)
    ifneq ($(wildcard $(LSAN_SUPPRESSIONS)),)
      ifeq ($(findstring suppressions=,$(LSAN_OPTIONS)),)
        TEST_ENV := LSAN_OPTIONS="$(if $(strip $(LSAN_OPTIONS)),$(LSAN_OPTIONS):,)suppressions=$(LSAN_SUPPRESSIONS)"
      endif
    endif
  endif
endif

# --- Sources -----------------------------------------------------------------

CPP_EXTS     := cpp cxx cc
SOURCES      := $(sort $(foreach ext,$(CPP_EXTS),$(call rwildcard,$(SRC_DIR),*.$(ext))))
LIB_SOURCES  := $(filter-out $(MAIN_SRC),$(SOURCES))
TEST_MAINS   := $(sort $(foreach ext,$(CPP_EXTS),$(wildcard $(TEST_DIR)/test_*.$(ext))))
TEST_SUPPORT := $(filter-out $(TEST_MAINS),$(sort $(foreach ext,$(CPP_EXTS),$(call rwildcard,$(TEST_DIR),*.$(ext)))))
ALL_SOURCES  := $(SOURCES) $(TEST_MAINS) $(TEST_SUPPORT)

to_obj = $(patsubst %.cpp,$(OBJ_DIR)/%.o,$(patsubst %.cxx,$(OBJ_DIR)/%.o,$(patsubst %.cc,$(OBJ_DIR)/%.o,$1)))

OBJECTS              := $(call to_obj,$(SOURCES))
LIB_OBJECTS          := $(call to_obj,$(LIB_SOURCES))
TEST_SUPPORT_OBJECTS := $(call to_obj,$(TEST_SUPPORT))
ALL_OBJECTS          := $(call to_obj,$(ALL_SOURCES))

FORMAT_FILES := $(sort $(foreach d,$(SRC_DIR) $(INC_DIR) $(TEST_DIR), \
                       $(call rwildcard,$d,*.cpp) $(call rwildcard,$d,*.cxx) $(call rwildcard,$d,*.cc) \
                       $(call rwildcard,$d,*.hpp) $(call rwildcard,$d,*.h)))
FORMAT_FILES := $(filter-out $(FORMAT_EXCLUDE),$(FORMAT_FILES))

# --- Shaders (Vulkan SPIR-V) -------------------------------------------------

SHADER_EXTS := vert frag comp geom tesc tese mesh task rgen rchit rmiss rahit rint rcall
SHADERS     := $(sort $(foreach ext,$(SHADER_EXTS),$(call rwildcard,$(SHADER_DIR),*.$(ext))))
SPV_FILES   := $(patsubst $(SHADER_DIR)/%,$(OUT_BIN_DIR)/shaders/%.spv,$(SHADERS))
SPV_DEPS    := $(patsubst $(SHADER_DIR)/%,$(OBJ_DIR)/shaders/%.d,$(SHADERS))
SPV_DEP_DIRS := $(sort $(patsubst %/,%,$(dir $(SPV_DEPS))))

# --- Recursive Include, Library, and Runtime Discovery -----------------------
#  - include/ and src/ (plus all nested subdirectories) are added to include paths
#  - lib/ (plus all nested subdirectories) are scanned for static/import libraries
#  - bin/ and lib/ (plus all nested subdirectories) are scanned for runtime DLLs/.so/.dylib

ALL_INC_DIRS := $(call find_dirs,$(INC_DIR)) $(call find_dirs,$(SRC_DIR))
ALL_LIB_DIRS := $(filter-out %/cmake %/pkgconfig,$(call find_dirs,$(LIB_DIR)))
ALL_BIN_DIRS := $(call find_dirs,$(BIN_DIR))

LIB_FILES := $(sort $(foreach p,$(LINK_LIB_GLOB),$(call rwildcard,$(LIB_DIR),$p)))
# When a library exists both as shared/import and static, prefer the shared one
# (static libraries often need extra system libraries to link).
LIB_FILES := $(filter-out $(patsubst %.dll.a,%.a,$(filter %.dll.a,$(LIB_FILES))) \
                          $(patsubst %.so,%.a,$(filter %.so,$(LIB_FILES))) \
                          $(patsubst %.dylib,%.a,$(filter %.dylib,$(LIB_FILES))),$(LIB_FILES))
LIB_FILES := $(filter-out $(addprefix %/,$(AUTO_LINK_EXCLUDE)) $(AUTO_LINK_EXCLUDE),$(LIB_FILES))

ifeq ($(AUTO_LINK),1)
  ifeq ($(PLATFORM),linux)
    # -l:<file> records the bare file name in the executable (not the path).
    AUTO_LIBS := $(addprefix -l:,$(notdir $(LIB_FILES)))
  else
    AUTO_LIBS := $(LIB_FILES)
  endif
endif

# Runtime files (DLLs / shared objects) in bin/ or lib/ copied next to the binaries.
RUNTIME_FILES  := $(sort $(foreach d,$(BIN_DIR) $(LIB_DIR),$(foreach p,$(RUNTIME_GLOB),$(call rwildcard,$d,$p))))
RUNTIME_COPIES := $(sort $(addprefix $(OUT_BIN_DIR)/,$(notdir $(RUNTIME_FILES))))

# --- pkg-config --------------------------------------------------------------

ifneq ($(strip $(PKG_CONFIG_PACKAGES)),)
  PKG_CFLAGS := $(shell $(PKG_CONFIG) --cflags $(PKG_CONFIG_PACKAGES) 2>$(DEV_NULL))
  PKG_LIBS   := $(shell $(PKG_CONFIG) --libs $(PKG_CONFIG_PACKAGES) 2>$(DEV_NULL))
endif

# --- Final flags -------------------------------------------------------------

ifeq ($(PROJECT_TYPE),shared)
  ifneq ($(PLATFORM),windows)
    PIC_FLAGS := -fPIC
  endif
endif

SANITIZE_FLAGS := $(if $(strip $(SANITIZE)),-fsanitize=$(SANITIZE) -fno-omit-frame-pointer)

ALL_CPPFLAGS := $(addprefix -I,$(ALL_INC_DIRS)) \
                -DPROJECT_NAME=\"$(PROJECT)\" -DPROJECT_VERSION=\"$(VERSION)\" \
                -DSHADER_OUT_DIR=\"$(OUT_BIN_DIR)/shaders\" \
                $(PKG_CFLAGS) $(EXTRA_CPPFLAGS) $(CPPFLAGS)
ALL_CXXFLAGS := -std=$(CXX_STANDARD) $(WARNINGS) $(if $(filter 1,$(WERROR)),-Werror) \
                $(MODE_CXXFLAGS) $(SANITIZE_FLAGS) $(PIC_FLAGS) $(EXTRA_CXXFLAGS) $(CXXFLAGS)
ALL_LDFLAGS  := $(MODE_LDFLAGS) $(SANITIZE_FLAGS) $(addprefix -L,$(ALL_LIB_DIRS)) \
                $(RPATH) $(EXTRA_LDFLAGS) $(LDFLAGS)
ALL_LDLIBS   := $(if $(LINK_GROUP),-Wl$(comma)--as-needed) \
                $(if $(AUTO_LIBS),$(if $(LINK_GROUP),-Wl$(comma)--start-group) $(AUTO_LIBS) $(if $(LINK_GROUP),-Wl$(comma)--end-group)) \
                $(if $(strip $(PKG_LIBS)),$(PKG_LIBS),$(FALLBACK_LDLIBS)) $(LDLIBS)
DEPFLAGS     := -MMD -MP

# Rebuild everything when the build configuration changes.
BUILD_FILES := Makefile $(wildcard config.mk)

# --- Outputs -----------------------------------------------------------------

ifeq ($(PROJECT_TYPE),executable)
  TARGET := $(OUT_BIN_DIR)/$(PROJECT)$(EXE)
else ifeq ($(PROJECT_TYPE),static)
  TARGET := $(OUT_BIN_DIR)/lib$(PROJECT).a
else ifeq ($(PROJECT_TYPE),shared)
  TARGET := $(OUT_BIN_DIR)/$(SHARED_NAME)
else
  $(error PROJECT_TYPE must be 'executable', 'static' or 'shared', got '$(PROJECT_TYPE)')
endif

TEST_NAMES := $(basename $(notdir $(TEST_MAINS)))
TEST_BINS  := $(addprefix $(OUT_BIN_DIR)/,$(addsuffix $(EXE),$(TEST_NAMES)))
TEST_RUNS  := $(addprefix run-,$(TEST_NAMES))

# Every directory that must exist.
ALL_DIRS := $(sort $(OUT_BIN_DIR) \
                   $(if $(SPV_FILES),$(sort $(patsubst %/,%,$(dir $(SPV_FILES))))) \
                   $(SPV_DEP_DIRS) \
                   $(patsubst %/,%,$(dir $(ALL_OBJECTS))))

# --- compile_commands.json (clangd, clang-tidy) ------------------------------
#  Rewritten whenever the list of sources or the flags change.

ifeq ($(COMPILE_COMMANDS)$(MAKE_4),11)
  ifeq ($(SHELL_TYPE),cmd)
    CXX_PATH := $(subst \,/,$(firstword $(shell where $(CXX) 2>nul)))
  else ifeq ($(OS),Windows_NT)
    CXX_PATH := $(shell p=$$(command -v $(CXX) 2>/dev/null) && { cygpath -m "$$p" 2>/dev/null || echo "$$p"; })
  else
    CXX_PATH := $(shell command -v $(CXX) 2>/dev/null)
  endif
  CXX_PATH := $(if $(CXX_PATH),$(CXX_PATH),$(CXX))

  json_escape  = $(subst ",\",$(subst \,\\,$1))
  compdb_entry = {$(newline)  "directory": "$(subst \,/,$(CURDIR))",$(newline)  "file": "$1",$(newline)  "command": "$(call json_escape,$(strip $(CXX_PATH) $(ALL_CPPFLAGS) $(ALL_CXXFLAGS) -c $1 -o $(call to_obj,$1)))"$(newline)}
  COMPDB_JSON := [$(newline)$(subst }$(space){,}$(comma)$(newline){,$(foreach s,$(ALL_SOURCES),$(call compdb_entry,$s)))$(newline)]

  ifneq ($(COMPDB_JSON),$(file <compile_commands.json))
    $(file >compile_commands.json,$(COMPDB_JSON))
  endif
endif

# =============================================================================
#  Targets
# =============================================================================

.PHONY: all debug release run test clean rebuild format format-check tidy info help shaders $(TEST_RUNS)

# Keep object files that are only needed by the test executables.
.SECONDARY:

all: $(TARGET) $(RUNTIME_COPIES) $(SPV_FILES)

debug release: all

# --- Compile C++ Sources -----------------------------------------------------

.SECONDEXPANSION:

$(OBJ_DIR)/%.o: %.cpp $(BUILD_FILES) | $$(@D)
	$(call LOG,CXX,$<)
	$(Q)$(CXX) $(ALL_CPPFLAGS) $(ALL_CXXFLAGS) $(DEPFLAGS) -c $< -o $@

$(OBJ_DIR)/%.o: %.cxx $(BUILD_FILES) | $$(@D)
	$(call LOG,CXX,$<)
	$(Q)$(CXX) $(ALL_CPPFLAGS) $(ALL_CXXFLAGS) $(DEPFLAGS) -c $< -o $@

$(OBJ_DIR)/%.o: %.cc $(BUILD_FILES) | $$(@D)
	$(call LOG,CXX,$<)
	$(Q)$(CXX) $(ALL_CPPFLAGS) $(ALL_CXXFLAGS) $(DEPFLAGS) -c $< -o $@

-include $(ALL_OBJECTS:.o=.d)

# --- Compile Shaders ---------------------------------------------------------

shaders: $(SPV_FILES)

$(OUT_BIN_DIR)/shaders/%.spv: $(SHADER_DIR)/% $(BUILD_FILES) | $$(@D) $(SPV_DEP_DIRS)
	$(call LOG,GLSLC,$<)
	$(Q)$(GLSLC) $(MODE_SHADER_FLAGS) $(EXTRA_SHADER_FLAGS) -MD -MF $(OBJ_DIR)/shaders/$*.d $< -o $@

-include $(SPV_DEPS)

# --- Link --------------------------------------------------------------------

ifeq ($(PROJECT_TYPE),executable)
$(TARGET): $(OBJECTS) $(LIB_FILES) | $(OUT_BIN_DIR)
	$(call LOG,LINK,$@)
	$(Q)$(CXX) $(ALL_LDFLAGS) $(OBJECTS) $(ALL_LDLIBS) -o $@
endif

ifeq ($(PROJECT_TYPE),static)
$(TARGET): $(LIB_OBJECTS) | $(OUT_BIN_DIR)
	$(call LOG,AR,$@)
	$(Q)$(call RMFILE,$@)
	$(Q)$(AR) rcs $@ $(LIB_OBJECTS)
endif

ifeq ($(PROJECT_TYPE),shared)
  ifeq ($(PLATFORM),windows)
    SHARED_LDFLAGS := -shared -Wl,--out-implib,$(OUT_BIN_DIR)/lib$(PROJECT).dll.a
  else ifeq ($(PLATFORM),macos)
    SHARED_LDFLAGS := -dynamiclib -install_name @rpath/$(SHARED_NAME)
  else
    SHARED_LDFLAGS := -shared -Wl,-soname,$(SHARED_NAME)
  endif
$(TARGET): $(LIB_OBJECTS) $(LIB_FILES) | $(OUT_BIN_DIR)
	$(call LOG,LINK,$@)
	$(Q)$(CXX) $(SHARED_LDFLAGS) $(ALL_LDFLAGS) $(LIB_OBJECTS) $(ALL_LDLIBS) -o $@
endif

# Test executables: tests/test_<name>.cpp + tests/ helpers + project code (minus main).
$(OUT_BIN_DIR)/test_%$(EXE): $(OBJ_DIR)/$(TEST_DIR)/test_%.o $(TEST_SUPPORT_OBJECTS) $(LIB_OBJECTS) $(LIB_FILES) $(SPV_FILES) | $(OUT_BIN_DIR)
	$(call LOG,LINK,$@)
	$(Q)$(CXX) $(ALL_LDFLAGS) $(filter %.o,$^) $(ALL_LDLIBS) -o $@

# --- Runtime files -----------------------------------------------------------

define COPY_RULE
$(OUT_BIN_DIR)/$(notdir $1): $1 | $(OUT_BIN_DIR)
	$$(call LOG,COPY,$$@)
	$$(Q)$$(call COPY,$$<,$$@)
endef
$(foreach f,$(RUNTIME_FILES),$(eval $(call COPY_RULE,$f)))

# --- Directories -------------------------------------------------------------
#  Each directory depends on its listed ancestors so that parallel builds
#  never race while creating them.

$(foreach d,$(ALL_DIRS),$(eval $d: | $(foreach a,$(ALL_DIRS),$(if $(filter $a/%,$d),$a))))
$(ALL_DIRS):
	$(Q)$(call MKDIR,$@)

# --- Run / test --------------------------------------------------------------

run: all
ifeq ($(PROJECT_TYPE),executable)
	$(Q)$(call RUN,$(TARGET)) $(ARGS)
else
	$(error make run needs PROJECT_TYPE=executable)
endif

test: $(TEST_RUNS)
ifeq ($(strip $(TEST_NAMES)),)
	@echo No tests found: add $(TEST_DIR)/test_NAME.cpp files.
else
	@echo All tests passed: $(TEST_NAMES)
endif

$(TEST_RUNS): run-%: $(OUT_BIN_DIR)/%$(EXE) $(RUNTIME_COPIES) $(SPV_FILES)
	$(call LOG,TEST,$*)
	$(Q)$(TEST_ENV) $(call RUN,$<)

# --- Housekeeping ------------------------------------------------------------

clean:
	$(call LOG,CLEAN,$(BUILD_DIR))
	$(Q)$(call RMDIR,$(BUILD_DIR))

rebuild:
	$(Q)$(MAKE) --no-print-directory clean
	$(Q)$(MAKE) --no-print-directory all BUILD=$(BUILD)

format:
	$(Q)$(CLANG_FORMAT) -i $(FORMAT_FILES)

format-check:
	$(Q)$(CLANG_FORMAT) --dry-run --Werror $(FORMAT_FILES)

tidy:
	$(Q)$(CLANG_TIDY) -p . --quiet $(ALL_SOURCES)

info:
	$(info Project        : $(PROJECT) $(VERSION), $(PROJECT_TYPE), $(BUILD))
	$(info Platform/shell : $(PLATFORM) / $(SHELL_TYPE), GNU Make $(MAKE_VERSION))
	$(info Compiler (CXX) : $(CXX))
	$(info Output         : $(TARGET))
	$(info Sources        : $(SOURCES))
	$(info Shaders        : $(SHADERS))
	$(info Shader compiler: $(GLSLC) $(strip $(MODE_SHADER_FLAGS) $(EXTRA_SHADER_FLAGS)))
	$(info Tests          : $(TEST_NAMES))
	$(info Include dirs   : $(ALL_INC_DIRS))
	$(info Library dirs   : $(ALL_LIB_DIRS))
	$(info Auto-linked    : $(AUTO_LIBS))
	$(info Runtime files  : $(RUNTIME_FILES))
	$(info pkg-config     : $(PKG_CONFIG_PACKAGES))
	$(info Fallback libs  : $(if $(strip $(PKG_LIBS)),(not used; pkg-config succeeded),$(FALLBACK_LDLIBS)))
	$(info CPPFLAGS       : $(strip $(ALL_CPPFLAGS)))
	$(info CXXFLAGS       : $(strip $(ALL_CXXFLAGS)))
	$(info LDFLAGS        : $(strip $(ALL_LDFLAGS)))
	$(info LDLIBS         : $(strip $(ALL_LDLIBS)))
	$(info )
	@cd .

help:
	$(info Usage: make [target...] [VARIABLE=value...])
	$(info )
	$(info Targets:)
	$(info $(space) all            Build the Vulkan application and compile all shaders)
	$(info $(space) release        Optimized build without validation layers: make release run)
	$(info $(space) shaders        Compile GLSL shaders in $(SHADER_DIR)/ to SPIR-V bytecode)
	$(info $(space) run            Build and run the program; pass arguments with ARGS="a b")
	$(info $(space) test           Build and run every $(TEST_DIR)/test_NAME.cpp)
	$(info $(space) clean          Delete the $(BUILD_DIR) directory)
	$(info $(space) rebuild        clean + all)
	$(info $(space) format         Format the sources with clang-format)
	$(info $(space) format-check   Fail if a source file is not formatted)
	$(info $(space) tidy           Run clang-tidy static analysis)
	$(info $(space) info           Show the detected configuration and libraries)
	$(info )
	$(info Variables:)
	$(info $(space) BUILD=debug|release   V=1 (verbose)   WERROR=1   SANITIZE=address,undefined)
	$(info )
	$(info Project settings live in config.mk; drop headers in $(INC_DIR)/, shaders in $(SHADER_DIR)/, libs in $(LIB_DIR)/, DLLs in $(BIN_DIR)/.)
	@cd .
