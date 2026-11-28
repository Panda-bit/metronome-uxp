#!/bin/bash
# Copyright (C) 2026 Lucas Ho
# SPDX-License-Identifier: AGPL-3.0-or-later
#
# Build a lightweight static Essentia for the Metronome addon (macOS).
#
# "Lightweight" = KissFFT instead of FFTW, no Gaia/TensorFlow/libsamplerate —
# RhythmExtractor2013 and its dependencies compile fine in this configuration
# and the result has no third-party dylib dependencies (safe to link into a
# .uxpaddon). See https://essentia.upf.edu/FAQ.html ("lightweight" builds).
#
# Essentia is pinned to ESSENTIA_COMMIT so every shipped binary maps to one
# exact, published source revision (AGPL-3.0 "Corresponding Source"). Change
# the pin only together with THIRD_PARTY_NOTICES.md and a rebuild of ALL
# platform binaries (mac arm64, mac x64, win x64).
#
# Prereqs: Xcode command line tools, python3, and eigen:
#   brew install eigen pkgconf
#
# Usage:
#   ./build-essentia-macos.sh            # builds for the current arch
#   ARCH=x86_64 ./build-essentia-macos.sh  # cross-build for Intel
set -euo pipefail

ESSENTIA_REPO="https://github.com/MTG/essentia.git"
ESSENTIA_COMMIT="f6db1f605c72afc889cf0ac82048277a7c75a455"
# Oldest macOS the addon must load on (Premiere Pro 26.x minimum).
export MACOSX_DEPLOYMENT_TARGET="${MACOSX_DEPLOYMENT_TARGET:-14.0}"

cd "$(dirname "$0")/.."
ARCH="${ARCH:-$(uname -m)}"
PREFIX="$(pwd)/third_party/essentia-install-$ARCH"
SRC="$(pwd)/third_party/essentia"

mkdir -p third_party
if [ ! -d "$SRC/.git" ]; then
  git init -q "$SRC"
  git -C "$SRC" remote add origin "$ESSENTIA_REPO"
  git -C "$SRC" fetch -q --depth 1 origin "$ESSENTIA_COMMIT"
  git -C "$SRC" checkout -q --detach FETCH_HEAD
fi

HEAD_COMMIT="$(git -C "$SRC" rev-parse HEAD)"
if [ "$HEAD_COMMIT" != "$ESSENTIA_COMMIT" ]; then
  echo "error: $SRC is at $HEAD_COMMIT, expected pinned $ESSENTIA_COMMIT." >&2
  echo "Delete third_party/essentia and re-run to fetch the pinned revision." >&2
  exit 1
fi
if [ -n "$(git -C "$SRC" status --porcelain --untracked-files=no)" ]; then
  echo "error: $SRC has local modifications; the build must use pristine sources." >&2
  exit 1
fi

cd "$SRC"
export CFLAGS="-arch $ARCH -mmacosx-version-min=$MACOSX_DEPLOYMENT_TARGET"
export CXXFLAGS="-arch $ARCH -mmacosx-version-min=$MACOSX_DEPLOYMENT_TARGET"
export LINKFLAGS="-arch $ARCH -mmacosx-version-min=$MACOSX_DEPLOYMENT_TARGET"

# Start from a clean tree so objects from another arch are never reused.
python3 waf distclean >/dev/null 2>&1 || true

python3 waf configure \
  --build-static \
  --lightweight= \
  --fft=KISS \
  --prefix="$PREFIX"

python3 waf -j"$(sysctl -n hw.ncpu)"
python3 waf install

echo
echo "Essentia $ESSENTIA_COMMIT ($ARCH, macOS >= $MACOSX_DEPLOYMENT_TARGET) installed to: $PREFIX"
echo "Now build the addon:"
echo "  cd \"$(dirname "$PREFIX")/..\""
echo "  cmake -B build-$ARCH -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=$ARCH"
echo "  cmake --build build-$ARCH"
