.SUFFIXES:				# ignore builtin rules

TARGET ?= configure_build
TYPE ?= debug #release
PRJ_MACROS ?=
COMPONENTS := transmitter_btl transmitter_app receiver

# Single source of truth for the pinned Simplicity SDK version. Consumed by
# the per-project sub-make and (via COPY) by the Dockerfile.
ifeq ($(filter-out 1 2 3,$(firstword $(subst ., ,$(MAKE_VERSION)))),)
  ifeq ($(OS)/$(shell echo $$OS),Windows_NT/$$OS)
    read_version_file = $(strip $(shell type $(1) 2>nul)) # Windows and cmd.exe
  else
    read_version_file = $(strip $(shell cat $(1) 2>/dev/null)) # POSIX shell
  endif
else
  read_version_file = $(strip $(file <$(1))) # GNU make >= 4.x
endif

SISDK_VERSION := $(call read_version_file,sisdk.version)
ifeq ($(SISDK_VERSION),)
$(error sisdk.version is missing or empty at repo root)
endif

# Single source of truth for the pinned AIML extension version. Used by the
# SLC generation path and the container / CI setup that installs the package.
AIML_VERSION := $(call read_version_file,aiml.version)
ifeq ($(AIML_VERSION),)
$(error aiml.version is missing or empty at repo root)
endif

.PHONY: all generate clean distclean $(COMPONENTS) $(addprefix generate_,$(COMPONENTS)) \
        $(addprefix clean-,$(COMPONENTS)) $(addprefix distclean-,$(COMPONENTS)) \
        receiver_on_host venv documentation docker_image docker_build docker_run

# Default goal must be declared before any other rule.
all: $(COMPONENTS)

# Run only the `slc generate` step for every component (no compilation).
generate: $(addprefix generate_,$(COMPONENTS))

# ---- Transmitter MCU selection ----------------------------------------------
# HW_VERSION is a *symbolic* revision name. The numeric value lives only in
# projects/common/src/sl_transmitter_hw_config.h; the C preprocessor resolves
# HW_CNF_HW_VERSION_<NAME> to its integer at compile time. To add a new revision:
#   1. Add `#define HW_CNF_HW_VERSION_<NAME> <number>` to sl_transmitter_hw_config.h
#   2. Add `TRANSMITTER_MCU_<NAME> ?= <part-number>` below.
TRANSMITTER_MCU_THUNDERBOARD       ?= EFR32BG22C224F512IM40
TRANSMITTER_MCU_REMOTE_V1          ?= EFR32BG22C224F512IM40
TRANSMITTER_MCU_REMOTE_V2          ?= EFR32BG22C224F512IM40
TRANSMITTER_MCU_REMOTE_ADVANCED_V1 ?= EFR32MG24B210F1536IM48

HW_VERSION      ?= REMOTE_ADVANCED_V1
TRANSMITTER_MCU ?= $(TRANSMITTER_MCU_$(HW_VERSION))
ifeq ($(TRANSMITTER_MCU),)
$(error Unknown HW_VERSION=$(HW_VERSION); add TRANSMITTER_MCU_$(HW_VERSION) in Makefile)
endif

# Pass the symbolic name to the preprocessor; the C header expands it to the integer.
# `override` is required so we can still append when the user supplies PRJ_MACROS on
# the command line (which would otherwise win over a plain assignment).
# $(strip) avoids a leading space when PRJ_MACROS was previously empty.
override PRJ_MACROS := $(strip $(PRJ_MACROS) -D_HW_CNF_HW_VERSION=HW_CNF_HW_VERSION_$(HW_VERSION))

# ---- Per-project MCU map -----------------------------------------------------
# Empty value means: use the part/board pinned in the project's .slcp
# (no --with passed to `slc generate`).
MCU_transmitter_app := $(TRANSMITTER_MCU)
MCU_transmitter_btl := $(TRANSMITTER_MCU)
MCU_receiver        :=

# ---- Build targets -----------------------------------------------------------
# Each component is generated (slc) before being built (cmake).
$(COMPONENTS): %: generate_%
	@echo 'Building $@...'
	$(MAKE) -C projects -f sisdk_project_make.mak $(TARGET) TYPE=$(TYPE) CMAKELIST_DIR=$@/cmake_gcc $(if $(PRJ_MACROS),'PRJ_MACROS=$(PRJ_MACROS)')

$(addprefix generate_,$(COMPONENTS)): generate_%:
	@echo 'Generating $@...'
	$(MAKE) -C projects -f sisdk_project_generate_make.mak generate PROJECT_NAME=$* MCU=$(MCU_$*) SISDK_VERSION=$(SISDK_VERSION) AIML_VERSION=$(AIML_VERSION)

clean: $(addprefix clean-,$(COMPONENTS))
$(addprefix clean-,$(COMPONENTS)): clean-%:
	@echo 'Cleaning $*...'
	$(MAKE) -C projects -f sisdk_project_make.mak clean TYPE=$(TYPE) CMAKELIST_DIR=$*/cmake_gcc

distclean: $(addprefix distclean-,$(COMPONENTS)) clean
$(addprefix distclean-,$(COMPONENTS)): distclean-%: clean-%
	@echo 'Removing generated SDK + autogen + stamps for $*...'
	$(MAKE) -C projects -f sisdk_project_generate_make.mak distclean PROJECT_NAME=$* SISDK_VERSION=$(SISDK_VERSION) AIML_VERSION=$(AIML_VERSION)

# ---- Python virtual environment ----------------------------------------------
# Call the venv interpreter directly so the recipe runs unchanged under bash,
# zsh, cmd.exe and PowerShell (no `activate` shim required).
PY_VIRTUAL_ENV_LOC ?= projects/receiver_on_host/.venv
ifeq ($(OS),Windows_NT)
PY_CMD      ?= python
PY_VENV_EXE := $(PY_VIRTUAL_ENV_LOC)/Scripts/python.exe
else
PY_CMD      ?= python3
PY_VENV_EXE := $(PY_VIRTUAL_ENV_LOC)/bin/python
endif

receiver_on_host: venv
	@echo 'Starting application!'
	cd projects/receiver_on_host && $(CURDIR)/$(PY_VENV_EXE) main.py
venv: $(PY_VIRTUAL_ENV_LOC)/.touchfile
$(PY_VIRTUAL_ENV_LOC)/.touchfile: projects/receiver_on_host/requirements.txt
	@echo 'Creating Python virtual environment...!'
	$(PY_CMD) -m venv --clear $(PY_VIRTUAL_ENV_LOC)
	$(PY_VENV_EXE) -m pip install -r projects/receiver_on_host/requirements.txt
	cmake -E touch $@

# ---- Doxygen documentation ---------------------------------------------------
DOXYGEN_PATH ?= doxygen
# BUILD_PDF: set to 0 / NO / no to skip the pdflatex stage and build HTML only.
BUILD_PDF ?= 1

documentation:
	@echo 'Creating Doxygen documentation...'
	cmake -E remove_directory documentation
	$(DOXYGEN_PATH) Doxyfile
ifeq ($(filter 0 NO no,$(BUILD_PDF)),)
	$(MAKE) -C documentation/latex pdf
	cmake -E copy documentation/latex/refman.pdf documentation/BleRemoteDoc.pdf
else
	@echo "BUILD_PDF=$(BUILD_PDF): skipping PDF generation (HTML only)."
endif

# ---- Docker image build and run ----------------------------------------------
DOCKER_IMAGE_VERSION ?= latest
DOCKER_IMAGE_NAME ?= devs-refd-ble-remote-build-env:$(DOCKER_IMAGE_VERSION)
DOCKER_WORKSPACE ?= /home/ble-remote
# slt currently only supports x86_64
DOCKER_ARCH ?= x86_64
DOCKER_RUN_COMMON_ARGS := --platform linux/$(DOCKER_ARCH) --rm -v $(CURDIR):$(DOCKER_WORKSPACE) -w $(DOCKER_WORKSPACE) $(DOCKER_IMAGE_NAME)

docker_image:
	@echo 'Building Docker Image...!'
	docker build $(CURDIR) -t $(DOCKER_IMAGE_NAME) --platform linux/$(DOCKER_ARCH) --build-arg ARCH=$(DOCKER_ARCH)
docker_build:
	@echo 'Building project with the Docker Image...!'
	docker run $(DOCKER_RUN_COMMON_ARGS) /bin/sh -c "make all"
docker_run:
	@echo 'Running project interactively with the Docker Image...!'
	docker run -it $(DOCKER_RUN_COMMON_ARGS)

# ---- Host unit tests ---------------------------------------------------------
# Unit-test targets live in tests/test.mk.
ifneq ($(wildcard tests/test.mk),)
include tests/test.mk
endif
