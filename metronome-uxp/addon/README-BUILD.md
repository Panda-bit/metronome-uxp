# Building metronome-addon.uxpaddon

The native addon supplies the two things UXP's JavaScript runtime cannot do:
decoding compressed audio (via the OS media stack) and Essentia beat tracking
(C++, replacing the CEP extension's Essentia.js/WASM build).

## Requirements

- **macOS**: Xcode command line tools, CMake ≥ 3.20, python3, `brew install cmake eigen pkgconf`
- **Windows**: Visual Studio 2022 (Desktop C++), CMake ≥ 3.20; Essentia must be
  built statically with MSVC (see Essentia docs) and passed via `-DESSENTIA_ROOT`
- Premiere Pro **26.2+** and UXP Developer Tool **2.2+** to load hybrid plugins

## Pinned Essentia revision (license requirement)

All shipped binaries must be built from **one** Essentia revision:
`f6db1f605c72afc889cf0ac82048277a7c75a455` (`ESSENTIA_COMMIT` in
`scripts/build-essentia-macos.sh`). Essentia is AGPL-3.0-or-later, so each
released binary must correspond to published source — see the License section
of `../README.md`. The macOS script fetches this commit and refuses to build
from any other revision or from a modified checkout.

## macOS build

Targets **macOS 14.0** (Premiere Pro 26.x minimum) for both Essentia and the
addon; `otool -l <addon> | grep minos` must print `14.0`.

```bash
cd addon
./scripts/build-essentia-macos.sh          # static Essentia (KissFFT, no deps) → third_party/essentia-install-arm64
cmake -B build-arm64 -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=arm64
cmake --build build-arm64

ARCH=x86_64 ./scripts/build-essentia-macos.sh   # → third_party/essentia-install-x86_64
cmake -B build-x86_64 -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=x86_64
cmake --build build-x86_64
```

The post-build step copies `metronome-addon.uxpaddon` into
`../plugin/mac/arm64/` (or `mac/x64/` when built with
`-DCMAKE_OSX_ARCHITECTURES=x86_64`). Apple Silicon Premiere only loads the
`arm64` binary; ship both folders to cover Intel Macs.

Essentia is built separately per architecture into its own prefix, and CMake
picks the matching `third_party/essentia-install-<arch>` automatically.

### Signing and notarization

Adobe's Marketplace requires the macOS `.uxpaddon` files to be signed with a
Developer ID Application certificate and notarized:

```bash
# one-time: store notary credentials (app-specific password) in the keychain
xcrun notarytool store-credentials metronome-notary --apple-id <apple-id> --team-id A26WYGVKQC

./scripts/sign-notarize-macos.sh
```

The script signs both slices (hardened runtime + timestamp), submits them to
Apple, waits for the result, and verifies with `spctl` that Gatekeeper reports
`source=Notarized Developer ID`. Re-run it after **every** rebuild.

## Windows build

Essentia's waf build cannot target MSVC (its `win32` branch hardcodes MinGW),
so Windows compiles the **same pinned, unmodified** Essentia sources with
`essentia-msvc/CMakeLists.txt`. Its inputs are captured from the macOS build
and committed:

- `essentia-msvc/sources.txt`: every file waf compiled
- `essentia-msvc/essentia_algorithms_reg.cpp`: the algorithm registry waf generated
- `essentia-msvc/version.h`: the version header waf generated (embeds the SHA)

Regenerate them with `./scripts/gen-essentia-msvc-inputs.sh` after
`./scripts/build-essentia-macos.sh` whenever the pin or configure flags change.

**CI (no Windows PC needed):** `.github/workflows/build-windows.yml` builds
Eigen 5.0.1, Essentia and the addon on a GitHub-hosted `windows-2022` runner,
checks that the binary embeds the pinned Essentia SHA (and not `-dirty`), and
uploads `metronome-addon-win-x64` as an artifact. Copy it into
`plugin/win/x64/`.

**Locally on Windows** (VS 2022, CMake ≥ 3.20, Git Bash):

```bash
git clone https://github.com/MTG/essentia.git essentia
git -C essentia checkout f6db1f605c72afc889cf0ac82048277a7c75a455
cmake -S addon/essentia-msvc -B build-essentia -A x64 \
      -DESSENTIA_SRC="$PWD/essentia" -DCMAKE_PREFIX_PATH=<eigen-install>
cmake --build build-essentia --config Release
cmake --install build-essentia --config Release --prefix addon/third_party/essentia-install
cd addon
cmake -B build-win -A x64 -DCMAKE_PREFIX_PATH=<eigen-install>
cmake --build build-win --config Release
```

Output is copied to `..\plugin\win\x64\`.

## SDK headers note

`src/api/` and `src/utilities/` are Adobe's UXP hybrid addon glue
(UxpAddonTypes.h, UxpAddonShared.h, Task/Value helpers), as shipped in Adobe's
hybrid plugin samples (vendored here via the MIT-licensed bolt-uxp template;
the files carry Adobe's own permissive sample license). If Adobe updates the
hybrid SDK on the [Adobe Developer Console](https://developer.adobe.com/console)
you can drop replacement headers into `src/api/` unchanged.

## Verifying the load

1. Open UXP Developer Tool → Add Plugin → select `plugin/manifest.json` → Load.
2. The panel header badge should read **engine: native**.
3. From UDT's Debug console: `require("metronome-addon.uxpaddon").get_version()`
   should return `2.0.0`.

If the badge reads **engine: missing**, the manifest loaded but the binary for
your platform/arch folder is absent or unsigned (macOS Gatekeeper: run
`xattr -dr com.apple.quarantine <plugin folder>` on unsigned local builds).
