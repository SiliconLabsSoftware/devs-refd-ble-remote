.SUFFIXES:				# ignore builtin rules
.PHONY: generate distclean

ifndef PROJECT_NAME
$(error PROJECT_NAME is not set)
endif
ifndef SISDK_VERSION
$(error SISDK_VERSION is not set; invoke via the top-level Makefile or pass SISDK_VERSION=$$(cat sisdk.version))
endif
ifndef AIML_VERSION
$(error AIML_VERSION is not set; invoke via the top-level Makefile or pass AIML_VERSION=$$(cat aiml.version))
endif

# Shell-portable bits: cmd.exe has no `python3` alias, and bare `slc` resolves
# to the extensionless Unix launcher
ifeq ($(OS),Windows_NT)
PY_CMD      ?= python
SLC_DEFAULT := slc.bat
else
PY_CMD      ?= python3
SLC_DEFAULT := slc
endif
SLT         ?= $(or $(SLT_EXE),slt)
slc_launcher = $(if $(1),$(1)/$(SLC_DEFAULT),$(SLC_DEFAULT))
SLC         ?= $(call slc_launcher,$(shell "$(SLT)" where slc-cli))
# `make_utils.py` provides cross-platform replacements for the sh utilities
# (sed/tr/rm/touch/test) the recipe below used to rely on.
MAK_UTILS   := $(PY_CMD) make_utils.py
PROJECT_DIR ?= $(PROJECT_NAME)
# MCU is optional: if empty, the part/board pinned in the project's .slcp is used.
MCU         ?=
# SISDK_PATH is auto-discovered but can be overridden on the command line (e.g. CI: SISDK_PATH=/path).
SISDK_PATH  ?= $(shell "$(SLT)" where simplicity-sdk/$(SISDK_VERSION))
AIML_PATH   ?= $(shell "$(SLT)" where aiml/$(AIML_VERSION))

SLCP    := $(PROJECT_DIR)/$(PROJECT_NAME).slcp
SLPS    := $(PROJECT_DIR)/$(PROJECT_NAME).slps
MCU_TAG := $(or $(MCU),default)
STAMP   := $(PROJECT_DIR)/.slc_generated_$(MCU_TAG)_$(SISDK_VERSION)_$(AIML_VERSION).stamp

GEN_DEPS := $(SLCP) \
            $(wildcard $(PROJECT_DIR)/simplicity_sdk_ext/tflite/*.tflite) \
            $(wildcard $(PROJECT_DIR)/simplicity_sdk_ext/tflite/*.mlconf) \
            $(wildcard $(PROJECT_DIR)/config/btconf/*.btconf) \
            $(wildcard $(PROJECT_DIR)/config/btconf/*.xml) \
            ../sisdk.version \
            ../aiml.version

# Files/dirs produced by `slc generate`; shared between distclean and the
# auto-clean that runs before every regeneration.
GEN_ARTIFACTS := $(PROJECT_DIR)/simplicity_sdk_2* \
                 $(PROJECT_DIR)/aiml_* \
                 $(PROJECT_DIR)/autogen \
                 $(PROJECT_DIR)/cmake_gcc/$(PROJECT_NAME).cmake \
                 $(PROJECT_DIR)/$(PROJECT_NAME).pintool \
                 $(PROJECT_DIR)/.slc_generated_*.stamp \
                 $(PROJECT_DIR)/config/*.h \
                 $(PROJECT_DIR)/config/tflite \
                 $(PROJECT_DIR)/config/btconf/slc_args.json \
                 $(PROJECT_DIR)/config/btconf/in_place_ota_dfu.xml

generate: $(STAMP)

# Re-runs whenever GEN_DEPS change or when the MCU/SDK in the stamp filename
# differs from any previous build (the prior stamp is wiped by the rm below).
$(STAMP): $(GEN_DEPS)
	$(if $(strip $(SISDK_PATH)),,$(error ERROR: SISDK_PATH is empty. Install via 'slt install simplicity-sdk/$(SISDK_VERSION)' or pass SISDK_PATH=/path.))
	@echo 'Generating $(PROJECT_NAME) for MCU=$(MCU_TAG) SDK=$(SISDK_VERSION) (import mode: copy)...'
	-cmake -E rm -rf $(wildcard $(GEN_ARTIFACTS))
	$(MAK_UTILS) patch-slcp --slcp $(SLCP) --sdk-version $(SISDK_VERSION) --aiml-version $(AIML_VERSION) $(if $(MCU),--mcu $(MCU))
	$(MAK_UTILS) patch-slps --slps $(SLPS) --sdk-version $(SISDK_VERSION) $(if $(MCU),--mcu $(MCU))
	"$(SLC)" generate -p $(SLCP) -d $(PROJECT_DIR) \
	         --sdk-package-path "$(SISDK_PATH)" \
	         $(if $(AIML_PATH),--sdk-package-path "$(AIML_PATH)",) \
	         $(if $(MCU),--with $(MCU)) \
	         --toolchain gcc --output-type cmake --copy-sources
	cmake -E touch $@

distclean:
	@echo 'Removing generated $(PROJECT_NAME) SDK + autogen + stamps + config...'
	-cmake -E rm -rf $(wildcard $(GEN_ARTIFACTS))
