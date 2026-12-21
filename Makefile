SHELL := /bin/bash

# Disable built-in rules and variables
MAKEFLAGS += --no-builtin-rules
MAKEFLAGS += --no-builtin-variables

NETWORK := local

# The identity we deploy with and run the tests as. It is named explicitly and
# passed to every icp command, so the machine-wide active identity
# (`icp identity default`) is never read and never changed - running the tests
# cannot disturb the identity you use for mainnet work.
ICPP_PRO_TEST_IDENTITY ?= icpp-demos-testing
export ICPP_PRO_TEST_IDENTITY

###########################################################################
# OS we're running on
ifeq ($(OS),Windows_NT)
	detected_OS := Windows
else
	detected_OS := $(shell sh -c 'uname 2>/dev/null || echo Unknown')
endif

ifeq ($(detected_OS),Darwin)	  # Mac OS X  (Intel)
	OS += macos
	DIDC += didc-macos
endif
ifeq ($(detected_OS),Linux)		  # Ubuntu
	OS += linux
	DIDC += didc-linux64 
endif

ifeq ($(detected_OS),Windows_NT)  # Windows (icpp supports it but you cannot run this Makefile)
	OS += windows_cannot_run_make
endif
ifeq ($(detected_OS),Unknown)     # Unknown
	OS += unknown
endif

###########################################################################
# latest release of didc
VERSION_DIDC := $(shell curl --silent "https://api.github.com/repos/dfinity/candid/releases/latest" | grep -e '"tag_name"' | cut -c 16-25)
# version to install for clang
VERSION_CLANG := $(shell cat version_clang.txt)

###########################################################################
# Use some clang tools that come with wasi-sdk
WASI_SDK_COMPILER_ROOT := $(HOME)/.icpp/wasi-sdk/wasi-sdk-25.0
CLANG_FORMAT = $(WASI_SDK_COMPILER_ROOT)/bin/clang-format
CLANG_TIDY = $(WASI_SDK_COMPILER_ROOT)/bin/clang-tidy

.PHONY: summary
summary:
	@echo "-------------------------------------------------------------"
	@echo OS=$(OS)
	@echo VERSION_DIDC=$(VERSION_DIDC)
	@echo VERSION_CLANG=$(VERSION_CLANG)
	@echo WASI_SDK_COMPILER_VERSION=$(WASI_SDK_COMPILER_VERSION)
	@echo WASI_SDK_COMPILER_ROOT=$(WASI_SDK_COMPILER_ROOT)
	@echo CLANG_FORMAT=$(CLANG_FORMAT)
	@echo CLANG_TIDY=$(CLANG_TIDY)
	@echo "-------------------------------------------------------------"

###########################################################################
# CI/CD - Phony Makefile targets
#
.PHONY: all-tests
all-tests: all-static all-canister-native all-canister-deploy-local-pytest

.PHONY: all-canister-deploy-local-pytest
# JOBS controls how many canisters are built & tested concurrently.
# Each canister gets its own local network on an ephemeral port, so they do
# not collide. Use JOBS=1 for a simple, serial log when debugging one canister.
# Without JOBS, a quarter of the cores (CI passes JOBS explicitly).
# CANISTERS = only these canisters (space separated); default: all.
JOBS ?=
CANISTERS ?=
all-canister-deploy-local-pytest: icpp-demos-test-identity
	@python -m scripts.all_canister_deploy_local_pytest $(if $(JOBS),--jobs $(JOBS),) $(foreach c,$(CANISTERS),--canister $(c))

# Creates $(ICPP_PRO_TEST_IDENTITY) if it does not exist yet. It is never
# switched to: `icp identity default <name>` would rewrite the machine-wide
# identity permanently and never restore it.
# `icp identity principal` exits non-zero for an unknown name, which is an exact
# check - unlike grepping `icp identity list`.
# `icp identity new` prints the seed phrase on stdout, which would land in the
# public CI logs: drop stdout and keep stderr (warnings and errors).
.PHONY: icpp-demos-test-identity
icpp-demos-test-identity:
	@icp identity principal --identity "$(ICPP_PRO_TEST_IDENTITY)" >/dev/null 2>&1 || \
	  icp identity new "$(ICPP_PRO_TEST_IDENTITY)" --storage plaintext >/dev/null

# The identity to deploy to mainnet as. It must control the api_reference canister.
# Read from `.icp-identity`, which is per developer and never committed. Override
# with `make api-reference-deploy-ic IDENTITY=foo`. This is NOT the test identity above.
# ("\043" is octal for the comment character: a literal one here would start
#  a Makefile comment and swallow the rest of the $(shell ...) call.)
IDENTITY ?= $(shell awk 'NF && substr($$1,1,1) != "\043" {print $$1; exit}' .icp-identity 2>/dev/null)

# Fail early and clearly rather than letting `icp deploy --identity ""` run.
.PHONY: require-identity
require-identity:
	@test -n "$(IDENTITY)" || { \
	  echo "ERROR: no deploy identity configured."; \
	  echo "Put the name of your IC identity on a line in .icp-identity"; \
	  echo "(the file is git-ignored). Your identities:"; \
	  icp identity list 2>/dev/null | sed 's/^/    /'; \
	  exit 1; }

# WASM = a demo.wasm that CI built, with its demo.wasm.sha256 next to it (the
# `api-reference-wasm` artifact of verify-dev; see README-release-guide.md in
# icpp-pro). It is deployed after its sha256 is checked, and the canister must
# then run exactly that wasm. The script is icpp-pro's, from the clone next to
# this repo. Without WASM, the wasm is built here.
WASM ?=
SIBLING_ICPP_PRO ?= ../icpp-pro
.PHONY: api-reference-deploy-ic
api-reference-deploy-ic: require-identity
ifneq ($(WASM),)
	python "$(SIBLING_ICPP_PRO)/scripts/deploy_wasm.py" --canister-dir canisters/api_reference --canister demo --wasm "$(WASM)" --environment ic --identity "$(IDENTITY)"
else
	cd canisters/api_reference && icpp build-wasm && icp deploy --environment ic --yes --identity $(IDENTITY)
endif

.PHONY: all-canister-native
# The native tests run under a memory guard (icpp run-native): a bug that
# allocates without limit fails the run with an ERROR, instead of filling the
# host's memory. A healthy run of the files canister peaks at 5 MiB on arm64
# macOS (2026-12-18), and each canister at about 51 MiB on ubuntu in CI
# (2026-12-20).
NATIVE_MAX_GB ?= 0.5

# CANISTERS = only these canisters (space separated); default: all.
all-canister-native:
	@python -m scripts.all_canister_native --max-gb $(NATIVE_MAX_GB) $(foreach c,$(CANISTERS),--canister $(c))

.PHONY: all-static
all-static: \
	cpp-format cpp-lint \
	python-format python-lint python-type
	
CPP_AND_H_FILES = $(shell ls \
canisters/*/src/*.cpp canisters/*/src/*.h \
canisters/*/native/*.cpp canisters/*/native/*.h)

.PHONY: cpp-format
cpp-format:
	@echo "---"
	@echo "cpp-format"
	$(CLANG_FORMAT) --style=file --verbose -i $(CPP_AND_H_FILES)

.PHONY: cpp-lint
cpp-lint:
	@echo "---"
	@echo "cpp-lint"
	@echo "TO IMPLEMENT with clang-tidy"

# Removes the disposable icp-cli caches. NEVER remove `.icp` itself:
# `.icp/data/mappings/` holds the mainnet canister ids.
.PHONY: clean-icp
clean-icp:
	rm -rf $(shell find . -type d -path '*/.icp/cache')

.PHONY: clean-build
clean-build:
	rm -rf build build-native build-native-unit
	rm -rf $(shell find ./src -name 'build' -type d)
	rm -rf $(shell find ./tests -name 'build' -type d)
	
.PHONY: python-clean
python-clean:
	find . -name '*.pyc' -exec rm -f {} +
	find . -name '*.pyo' -exec rm -f {} +
	find . -name '*~' -exec rm -f  {} +

PYTHON_DIRS ?= canisters scripts

.PHONY: python-format
python-format:
	@echo "---"
	@echo "python-format"
	python -m black $(PYTHON_DIRS)

.PHONY: python-lint
python-lint:
	@echo "---"
	@echo "python-lint"
	python -m pylint --jobs=0 --rcfile=.pylintrc $(PYTHON_DIRS)

.PHONY: python-type
python-type:
	@echo "---"
	@echo "python-type"
	python -m mypy --config-file .mypy.ini --show-column-numbers --strict --explicit-package-bases $(PYTHON_DIRS)
