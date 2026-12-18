### Build environment image for the BLE remote firmware.

FROM ubuntu:24.04

ENV TZ=Europe/Budapest
ENV DEBIAN_FRONTEND=noninteractive

ARG ARCH=x86_64
ENV ARCH=$ARCH

# Silicon Labs tooling. slt is the canonical headless installer; it pulls
# slc-cli (with Java 21) and the Simplicity SDK at build time. Only linux-x64
# is published, so this layer is skipped on aarch64 image builds.
# https://www.silabs.com/software-and-tools/simplicity-studio/silicon-labs-tool
ARG SLT_VERSION="1.1.2"
ARG SLT_URL="https://www.silabs.com/documents/public/software/slt-cli-${SLT_VERSION}-linux-x64.zip"
ARG INSTALL_DOXYGEN=NO

# Minimal apt packages: only what slt does NOT provide. cmake, ninja, the
# Arm GCC toolchain, java21 and python come from slt as transitive deps of
# slc-cli + simplicity-sdk.
# Note: libgl1 is needed by slt's Simplicity Commander binary even in CLI
# mode (it's a Qt5 GUI build that links libGL.so.1 unconditionally; the
# postbuild conversion step fails to start without it).
# Note: ruby is needed by the host unit-test build (tests/) to run CMock and
# generate mocks from clean internal C headers. No gems are required because
# CMock is vendored as a git submodule under tests/third_party/cmock.
RUN apt-get update \
    && apt-get install --no-install-recommends -y \
    build-essential \
    ca-certificates \
    curl \
    git \
    jq \
    libdbus-1-3 \
    libgl1 \
    libglib2.0-0 \
    libpcre2-dev \
    make \
    python3 \
    python3-pip \
    python3-venv \
    ruby \
    unzip \
    wget \
    zip \
    && rm -rf /var/lib/apt/lists/*

# Optionally install Doxygen and TeX Live for the documentation target.
RUN if [ "$INSTALL_DOXYGEN" = "YES" ]; then \
      apt-get update \
      && apt-get install --no-install-recommends -y doxygen texlive-full \
      && rm -rf /var/lib/apt/lists/*; \
    fi

# Install slt, then use slt to install slc-cli, simplicity-sdk and commander.
WORKDIR /tmp
COPY sisdk.version /tmp/sisdk.version
COPY aiml.version /tmp/aiml.version
RUN if [ "$ARCH" != "x86_64" ]; then \
      echo "WARNING: slt-cli has no linux-${ARCH} build; skipping slt + SDK install."; \
      echo "         Build with --build-arg ARCH=x86_64 (or docker buildx --platform linux/amd64) for a functional image."; \
    else \
      set -e; \
      SISDK_VERSION="$(cat /tmp/sisdk.version)"; \
      AIML_VERSION="$(cat /tmp/aiml.version)"; \
      [ -n "$SISDK_VERSION" ] || { echo "ERROR: /tmp/sisdk.version is empty"; exit 1; }; \
      [ -n "$AIML_VERSION" ] || { echo "ERROR: /tmp/aiml.version is empty"; exit 1; }; \
      curl --proto '=https' -fsSL "$SLT_URL" -o /tmp/slt.zip; \
      unzip -q /tmp/slt.zip -d /opt/slt; \
      chmod +x /opt/slt/slt; \
      ln -sf /opt/slt/slt /usr/local/bin/slt; \
      rm -f /tmp/slt.zip; \
      slt update --self; \
      slt install slc-cli; \
      slt install "simplicity-sdk/${SISDK_VERSION}"; \
      slt install "aiml/${AIML_VERSION}"; \
      slt install commander; \
      printf '#!/bin/sh\nexec "%s/slc" "$@"\n' "$(slt where slc-cli)" > /usr/local/bin/slc; \
      chmod +x /usr/local/bin/slc; \
      ln -sf "$(slt where java21)/bin/java" /usr/local/bin/java; \
      ln -sf "$(slt where cmake)/bin/cmake" /usr/local/bin/cmake; \
      ln -sf "$(slt where cmake)/bin/ctest" /usr/local/bin/ctest; \
    fi

WORKDIR /home
