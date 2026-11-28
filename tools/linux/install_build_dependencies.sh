#!/usr/bin/env bash
# Ubuntu 22.04 build image/runner. Installs system development packages only.
set -euo pipefail
apt-get update
DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
  build-essential cmake ninja-build python3 python3-pip pkg-config git ca-certificates \
  curl tar gzip xz-utils zlib1g-dev libexpat1-dev libraw-dev \
  qt6-base-dev libqt6svg6-dev qt6-image-formats-plugins qt6-wayland qt6-translations-l10n \
  libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxi-dev libxss-dev \
  libxfixes-dev libxtst-dev libxkbcommon-dev libwayland-dev wayland-protocols \
  libegl1-mesa-dev libgl1-mesa-dev libdrm-dev libgbm-dev libudev-dev libasound2-dev \
  libpulse-dev libdecor-0-dev dbus-x11 libxcb-cursor0 xauth xvfb patchelf \
  desktop-file-utils fonts-dejavu-core file unzip

