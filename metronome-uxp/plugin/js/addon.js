// Copyright (C) 2026 Lucas Ho
// SPDX-License-Identifier: AGPL-3.0-or-later

const AddonBridge = (() => {
  let addon = null;
  let loadError = null;

  const ready = Promise.resolve()
    .then(() => require("metronome-addon.uxpaddon"))
    .then((mod) => {
      if (!mod || typeof mod.analyze_beats !== "function") {
        throw new Error(
          "addon loaded but analyze_beats missing; exports: [" +
            (mod ? Object.keys(mod).join(", ") : "") +
            "]"
        );
      }
      addon = mod;
      console.log(
        "[Metronome] native addon ready, version:",
        typeof mod.get_version === "function" ? mod.get_version() : "?"
      );
      return true;
    })
    .catch((e) => {
      loadError = e;
      console.log("[Metronome] native addon unavailable:", e && e.message);
      return false;
    });

  return {
    ready,

    isAvailable() {
      return addon !== null;
    },

    unavailableReason() {
      if (addon) return null;
      return (
        "Native analysis engine not loaded" +
        (loadError && loadError.message ? ` (${loadError.message})` : "") +
        ". Build metronome-addon.uxpaddon and place it in mac/<arch>/ or win/x64/ " +
        "inside the plugin folder — see addon/README-BUILD.md."
      );
    },

    async analyze(filePath, startSec, endSec, tuning) {
      await ready;
      if (!addon) throw new Error(this.unavailableReason());
      const result = await addon.analyze_beats({
        path: filePath,
        startSec: Number(startSec) || 0,
        endSec: Number(endSec) || 0,
        method: tuning.method || "multifeature",
        minTempo: Number(tuning.minTempo) || 40,
        maxTempo: Number(tuning.maxTempo) || 208,
      });
      if (!result || !Array.isArray(result.ticks)) {
        throw new Error("Native engine returned an unexpected result.");
      }
      return {
        bpm: Number(result.bpm) || 0,
        confidence: Number(result.confidence) || 0,
        ticks: result.ticks.map(Number),
      };
    },
  };
})();
