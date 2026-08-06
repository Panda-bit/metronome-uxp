# Building metronome-addon.uxpaddon

The native addon supplies the two things UXP's JavaScript runtime cannot do:
decoding compressed audio (via the OS media stack) and Essentia beat tracking
(C++, replacing the CEP extension's Essentia.js/WASM build).

## Requirements

- **macOS**: Xcode command line tools, CMake ≥ 3.20, python3, `brew install eigen`
- **Windows**: Visual Studio 2022 (Desktop C++), CMake ≥ 3.20; Essentia must be
  built statically with MSVC (see Essentia docs) and passed via `-DESSENTIA_ROOT`
- Premiere Pro **26.2+** and UXP Developer Tool **2.2+** to load hybrid plugins

## macOS build

```bash
cd addon
./scripts/build-essentia-macos.sh          # one-time: static Essentia (KissFFT, no deps)
cmake -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=arm64
cmake --build build
```

The post-build step copies `metronome-addon.uxpaddon` into
`../plugin/mac/arm64/` (or `mac/x64/` when built with
`-DCMAKE_OSX_ARCHITECTURES=x86_64`). Apple Silicon Premiere only loads the
`arm64` binary; ship both folders to cover Intel Macs.

Note: build Essentia separately per architecture (`ARCH=x86_64` env var for the
script) — the addon and Essentia architectures must match.

## Windows build

```powershell
cd addon
cmake -B build -DESSENTIA_ROOT=C:/path/to/essentia-install
cmake --build build --config Release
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
