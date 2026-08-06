#!/bin/bash
# Build a lightweight static Essentia for the Metronome addon (macOS).
#
# "Lightweight" = KissFFT instead of FFTW, no Gaia/TensorFlow/libsamplerate —
# RhythmExtractor2013 and its dependencies compile fine in this configuration
# and the result has no third-party dylib dependencies (safe to link into a
# .uxpaddon). See https://essentia.upf.edu/FAQ.html ("lightweight" builds).
#
# Prereqs: Xcode command line tools, python3, and eigen:
#   brew install eigen
#
# Usage:
#   ./build-essentia-macos.sh            # builds for the current arch
#   ARCH=x86_64 ./build-essentia-macos.sh  # cross-build for Intel
set -euo pipefail

cd "$(dirname "$0")/.."
ARCH="${ARCH:-$(uname -m)}"
PREFIX="$(pwd)/third_party/essentia-install"
SRC="$(pwd)/third_party/essentia"

mkdir -p third_party
if [ ! -d "$SRC" ]; then
  git clone --depth 1 https://github.com/MTG/essentia.git "$SRC"
fi

cd "$SRC"
export CFLAGS="-arch $ARCH"
export CXXFLAGS="-arch $ARCH"
export LINKFLAGS="-arch $ARCH"

python3 waf configure \
  --build-static \
  --lightweight= \
  --fft=KISS \
  --prefix="$PREFIX"

python3 waf -j"$(sysctl -n hw.ncpu)"
python3 waf install

echo
echo "Essentia installed to: $PREFIX"
echo "Now build the addon:"
echo "  cd \"$(dirname "$PREFIX")/..\""
echo "  cmake -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=$ARCH"
echo "  cmake --build build"
