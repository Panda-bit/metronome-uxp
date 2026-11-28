# Metronome 2.0 — Premiere Pro UXP Beat-Marker Plugin

Modern UXP port of the legacy CEP "Metronome" extension (v1.0.4). Analyzes a
selected audio clip and places beat markers on the clip (source) or the
sequence, with Essentia-powered intelligent beat detection plus fixed BPM and
fixed millisecond-interval modes.

---

## 1. Feasibility audit (July 2026, official Adobe Premiere UXP docs)

**Verdict: a Hybrid UXP plugin with a native C++ `.uxpaddon` is required — but
only for Intelligent beat detection and the optional "Detect BPM" helper. The
fixed BPM/ms modes, all marker operations, and the whole panel run in plain
UXP JavaScript.**

Per-capability findings:

| CEP capability | UXP status | Consequence |
|---|---|---|
| Panel UI (HTML/CSS/JS) | ✅ UXP panels with Spectrum UXP widgets (`sp-picker`, `sp-slider`, `sp-button`, …) | Direct port |
| ExtendScript DOM (`$.evalFile`, `evalScript`) | ✅ Replaced by the [Premiere UXP DOM](https://developer.adobe.com/premiere-pro/uxp/ppro-reference/): `require("premierepro")`, `Markers.getMarkers(sequence \| clipProjectItem)`, `createAddMarkerAction`, `Sequence.getSelection/getPlayerPosition/getEndTime`, `ClipProjectItem.getMediaFilePath`, `TickTime` | Direct port; mutations go through `project.lockedAccess()` + `project.executeTransaction()` (single undo step — an upgrade over CEP) |
| Filesystem read of media (`require('fs')`) | ✅ Available in UXP (`localFileSystem` permission) | **Not** a reason for Hybrid — and in this port the panel never reads media itself; the native addon takes a path |
| `AudioContext.decodeAudioData` (MP3/WAV/AAC decode) | ❌ No Web Audio API in UXP | Must decode natively → **Hybrid required** |
| Essentia.js WASM (`RhythmExtractor2013`) | ❌ WebAssembly is **not officially supported** in the UXP JS runtime (community workarounds crash newer hosts — see [forum report](https://forums.creativeclouddeveloper.com/t/when-my-uxp-plugin-uses-wasm-photoshop-2025-crashes/8619)) | Run Essentia **C++** in the addon → **Hybrid required** |
| Performance (minutes of PCM analysis) | ⚠️ UXP scripting thread would block the panel | Addon runs analysis on a worker thread, returns a Promise |
| Hybrid plugins in Premiere | ✅ [Officially supported](https://developer.adobe.com/premiere-pro/uxp/plugins/hybrid-plugins/): manifest v6, `"addon"` entry + `enableAddon` permission, **Premiere Pro ≥ 26.2**, UDT ≥ 2.2 | Threading rules honored (worker spawn from main thread, promise resolution on scripting thread) |

Key doc sources: [Premiere UXP overview](https://developer.adobe.com/premiere-pro/uxp/) ·
[Markers class](https://developer.adobe.com/premiere-pro/uxp/ppro-reference/classes/markers) ·
[Hybrid plugin build guide](https://developer.adobe.com/premiere-pro/uxp/plugins/hybrid-plugins/build) ·
[AdobeDocs/uxp-premiere-pro-samples](https://github.com/AdobeDocs/uxp-premiere-pro-samples)

---

## 2. Layout

```
metronome-uxp/
├── plugin/                  ← load this folder's manifest.json in UXP Developer Tool
│   ├── manifest.json        manifest v6, hybrid addon declaration
│   ├── index.html           Spectrum UXP panel
│   ├── styles.css
│   ├── LICENSE              AGPL-3.0 (ships inside the .ccx)
│   ├── THIRD_PARTY_NOTICES.md  Essentia, Kiss FFT, Eigen, … notices
│   ├── licenses/            MPL-2.0, LGPL-3.0, GPL-3.0 texts
│   ├── js/
│   │   ├── main.js          UI controller, workflows, progress, validation
│   │   ├── ppro.js          all Premiere DOM access (markers, selection, playhead)
│   │   ├── beats.js         pure post-processing + interval math (unit-tested)
│   │   └── addon.js         native engine bridge (graceful when missing)
│   ├── mac/{arm64,x64}/     metronome-addon.uxpaddon goes here (built)
│   └── win/x64/
├── addon/                   ← C++ hybrid addon source
│   ├── src/module.cpp       UXP glue: analyze_beats() → Promise
│   ├── src/AudioDecoder.*   AudioToolbox (macOS) / Media Foundation (Windows)
│   ├── src/BeatAnalyzer.*   Essentia RhythmExtractor2013 wrapper
│   ├── src/{api,utilities}/ Adobe hybrid SDK glue (vendored)
│   ├── CMakeLists.txt
│   ├── scripts/build-essentia-macos.sh
│   └── README-BUILD.md      ← build instructions
└── README.md
```

## 3. Install & run

1. Build the addon (`addon/README-BUILD.md`) — required for Intelligent mode.
2. Open **UXP Developer Tool 2.2+** → *Add Plugin* → `plugin/manifest.json` → *Load*.
   Requires **Premiere Pro 26.2+**.
3. The panel appears under Window ▸ Plugins ▸ Metronome. The header badge shows
   **engine: native** when the addon loaded; without it the fixed BPM/ms modes
   still work fully.

## 4. Modes

### Intelligent (Essentia beat detection)
Select an audio clip in the timeline → **Add Markers**. The addon decodes the
clip's in/out segment (any format Premiere imports) and runs
`RhythmExtractor2013`. Detection tuning (all real algorithm parameters):

- **Tracker** — *Multifeature* (accurate, reports 0–5.32 confidence) or *Degara* (≈3× faster)
- **Min / Max tempo** — constrain the tempo search range (40–180 / 60–250 BPM);
  tightening the range around the song's real tempo is the single most
  effective accuracy lever (e.g. 80–160 for pop/EDM)

Marker post-processing (applied to detected beats, in this order):

- **Beat timing** — half (every 2nd beat), normal, or double (adds midpoints)
- **Keep every Nth beat** — e.g. 4 marks only downbeats in 4/4
- **Beat offset (ms)** — global shift; negative values compensate markers landing late on soft transients
- **Minimum interval (ms)** — drops beats that crowd the previous kept one
- **Marker density cap** — hard maximum; thins evenly rather than truncating

### Fixed BPM / Fixed millisecond interval
No Essentia involved. Markers start at the **playhead** and repeat every beat
(60/BPM) or every N ms until a user-chosen end boundary: **selected clip end**,
**sequence end**, or **custom duration**. In BPM mode, **Detect BPM** (optional,
needs the addon + a selected clip) fills the field with the song's measured BPM.

### Targets & clearing
Markers can go to the **clip (source)** — appears in the source monitor and
ripples with the clip — or to the **sequence** timeline. **Clear Markers**
removes all markers from the chosen target in one undoable step. Every
"Add Markers" run is likewise a single Edit ▸ Undo step.

## 5. Differences from the CEP version

- Audio decoding moved from Web Audio to the OS media stack — AAC/M4A now work
  even where browser codecs were missing, and analysis no longer blocks the UI.
- Marker writes are transactional (one undo step) instead of N separate steps.
- The volume-keyframe action from CEP (`addKeyframesToClip`) was intentionally
  left out of this port's scope; the UXP DOM supports keyframes
  (`ComponentParam.createAddKeyframeAction`), so it can be added later.
- No `localFileSystem` permission needed — least-privilege manifest.

---

## 6. Rebuilding from a fresh git clone

The repository intentionally **excludes** the vendored Essentia source and all
build outputs (they total ~326 MB and are fully reproducible). The following
paths are gitignored:

- `addon/third_party/essentia/` — Essentia source (fetched at the pinned commit on build)
- `addon/third_party/essentia-install-<arch>/` — static Essentia build products
- `addon/build-<arch>/` — CMake build directories

The two shipped Mac binaries **are** committed
(`plugin/mac/arm64/` + `plugin/mac/x64/metronome-addon.uxpaddon`), signed with
a Developer ID certificate and notarized, so a fresh clone can be loaded in UXP
Developer Tool and run **without rebuilding** on macOS 14 or later. Rebuild
only if you change the C++ addon.

To rebuild on macOS (targets macOS 14.0, Premiere Pro 26.x's minimum):

```bash
brew install cmake eigen pkgconf          # one-time prerequisites
cd metronome-uxp/addon

# Fetches Essentia at the pinned commit into third_party/essentia if missing
# (and refuses to build from any other revision):
./scripts/build-essentia-macos.sh                 # arm64 (Apple Silicon)
cmake -B build-arm64 -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=arm64
cmake --build build-arm64

# Intel slice (cross-compiled from Apple Silicon):
ARCH=x86_64 ./scripts/build-essentia-macos.sh
cmake -B build-x86_64 -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=x86_64
cmake --build build-x86_64

# Sign (Developer ID, hardened runtime) + notarize both slices:
./scripts/sign-notarize-macos.sh
```

Each `cmake --build` copies the resulting `.uxpaddon` into the matching
`plugin/mac/<arch>/` folder. On an unsigned local build, clear Gatekeeper
quarantine once: `xattr -dr com.apple.quarantine plugin/`.

> **Windows** (`plugin/win/x64/`) is built by GitHub Actions
> (`.github/workflows/build-windows.yml`) on a clean Windows runner, from the
> same pinned Essentia sources, and smoke-tested there (decode + beat tracking
> on a generated 120 BPM click track). Download the `metronome-addon-win-x64`
> artifact into `plugin/win/x64/`. See `addon/README-BUILD.md` for details and
> local Windows steps.

Full build reference: [`addon/README-BUILD.md`](addon/README-BUILD.md).

---

## 7. License

Copyright (C) 2026 Lucas Ho.

Metronome is free software: you can redistribute it and/or modify it under the
terms of the **GNU Affero General Public License** as published by the Free
Software Foundation, either **version 3** of the License, or (at your option)
any later version. It is distributed in the hope that it will be useful, but
**WITHOUT ANY WARRANTY**; without even the implied warranty of MERCHANTABILITY
or FITNESS FOR A PARTICULAR PURPOSE. See [`LICENSE`](../LICENSE) for the full
text.

Why AGPL: the native engine statically links
[Essentia](https://github.com/MTG/essentia), which is licensed under
AGPL-3.0-or-later. The whole plugin (panel JavaScript + native addon) is
therefore distributed under the same license, and Metronome is released as
non-commercial open source.

- Project-owned source files carry an `SPDX-License-Identifier: AGPL-3.0-or-later`
  header. The vendored Adobe hybrid-addon glue (`addon/src/api/`,
  `addon/src/utilities/`) keeps Adobe's own terms and is **not** relicensed.
- Third-party components, versions and license texts:
  [`plugin/THIRD_PARTY_NOTICES.md`](plugin/THIRD_PARTY_NOTICES.md) and
  [`plugin/licenses/`](plugin/licenses/).
- `plugin/LICENSE`, `plugin/THIRD_PARTY_NOTICES.md` and `plugin/licenses/` sit
  inside the plugin folder so they ship in every `.ccx`. The panel footer shows
  the copyright, license, no-warranty statement and source location (AGPL §5(d)
  "Appropriate Legal Notices").

### Corresponding source (AGPL §6)

Every distributed build (`.ccx`, Marketplace listing, or loose plugin folder)
must be matched by publicly available Corresponding Source:

- **This repository**, public at <https://github.com/Panda-bit/metronome-uxp>,
  tagged with the plugin version of each release (e.g. `v2.0.0`). The tag must
  contain the exact sources and build scripts used for the shipped binaries.
- **Essentia**, pinned to commit `f6db1f605c72afc889cf0ac82048277a7c75a455`
  (`ESSENTIA_COMMIT` in `addon/scripts/build-essentia-macos.sh`), built
  unmodified as a static lightweight library (`--lightweight= --fft=KISS`).
- **Build scripts** (`addon/CMakeLists.txt`, `addon/scripts/`,
  `addon/essentia-msvc/`, `.github/workflows/build-windows.yml`) are part of
  the Corresponding Source; the steps in §6 reproduce the macOS binaries and
  the workflow reproduces the Windows binary (Eigen 5.0.1, Visual Studio 2022
  ClangCL toolset).

Changing the Essentia pin requires rebuilding **all three** binaries (mac
arm64, mac x64, win x64) and updating `THIRD_PARTY_NOTICES.md`.

### Release checklist (licensing)

- [x] Repository is **public** and the release tag is pushed before the plugin
      is distributed anywhere.
- [x] `plugin/win/x64/metronome-addon.uxpaddon` rebuilt from the pinned
      Essentia commit by the Windows workflow (binary embeds `f6db1f6`).
- [ ] Marketplace listing description states the license and links the source.
