// Copyright (C) 2026 Lucas Ho
// SPDX-License-Identifier: AGPL-3.0-or-later

const $ = (id) => document.getElementById(id);

let currentTiming = "normal";

const UI = {
  running: false,

  setStatus(text) {
    $("status").textContent = text || "";
  },

  showError(message) {
    const box = $("errorBox");
    box.textContent = message;
    box.classList.remove("hidden");
  },

  showResult(lines) {
    const box = $("resultBox");
    box.innerHTML = "";
    for (const line of lines) {
      const div = document.createElement("div");
      div.textContent = line;
      box.appendChild(div);
    }
    box.classList.remove("hidden");
  },

  clearMessages() {
    $("errorBox").classList.add("hidden");
    $("resultBox").classList.add("hidden");
    this.setStatus("");
  },

  progress(percent, text) {
    $("progressContainer").classList.remove("hidden");
    const bar = $("progressBar");
    bar.style.width = `${percent}%`;
    bar.classList.toggle("done", percent >= 100);
    $("progressText").textContent = text || "";
  },

  hideProgress() {
    $("progressContainer").classList.add("hidden");
    $("progressBar").style.width = "0%";
    $("progressBar").classList.remove("done");
  },

  setBusy(busy) {
    this.running = busy;
    $("runBtn").disabled = busy;
    $("clearBtn").disabled = busy;
    $("detectBpmBtn").disabled = busy;
  },

  startTicker(from, to, text) {
    let p = from;
    this.progress(p, text);
    const timer = setInterval(() => {
      p = Math.min(to, p + 2);
      this.progress(p, text);
    }, 250);
    return () => clearInterval(timer);
  },
};

function readTuning() {
  const minTempo = validateNumber($("minTempoNum").value, { min: 40, max: 180, name: "Min tempo", integer: true });
  if (!minTempo.ok) throw new Error(minTempo.message);
  const maxTempo = validateNumber($("maxTempoNum").value, { min: 60, max: 250, name: "Max tempo", integer: true });
  if (!maxTempo.ok) throw new Error(maxTempo.message);
  if (minTempo.value >= maxTempo.value) {
    throw new Error("Min tempo must be lower than max tempo.");
  }
  return {
    method: "multifeature",
    minTempo: minTempo.value,
    maxTempo: maxTempo.value,
  };
}

function readPostProcessing() {
  const nth = parseFloat($("nthNum").value) || 1;
  const offset = parseFloat($("offsetNum").value) || 0;
  const minGap = parseFloat($("minGapNum").value) || 0;

  return {
    timing: currentTiming,
    keepNth: nth,
    offsetMs: offset,
    minGapMs: minGap,
  };
}

async function runIntelligent(target) {
  const tuning = readTuning();
  const post = readPostProcessing();

  UI.progress(10, "Reading selected clip…");
  const { project, sequence } = await Ppro.getContext();
  const clip = await Ppro.findSelectedAudioClip(sequence);
  if (!clip.mediaPath) throw new Error("Could not resolve the clip's media file path.");

  const segmentDuration = clip.outPointSec - clip.inPointSec;
  const stopTicker = UI.startTicker(20, 85, "Decoding & detecting beats (Essentia)…");
  let analysis;
  try {
    analysis = await AddonBridge.analyze(clip.mediaPath, clip.inPointSec, clip.outPointSec, tuning);
  } finally {
    stopTicker();
  }

  if (!analysis.ticks.length) {
    throw new Error("No beats detected in this clip. Try widening the tempo range.");
  }

  UI.progress(88, "Post-processing beats…");
  post.maxTime = segmentDuration;
  const beats = postProcessBeats(analysis.ticks, post);
  if (!beats.length) {
    throw new Error("All detected beats were filtered out — relax the post-processing settings.");
  }

  UI.progress(92, "Placing markers…");
  const base = target === "clip" ? clip.inPointSec : clip.startSec;
  const times = beats.map((t) => base + t);

  const confidencePct = (analysis.confidence * 100 / 5.32).toFixed(0);
  const changeNote =
    beats.length !== analysis.ticks.length
      ? `${analysis.ticks.length} beats detected → ${beats.length} kept after post-processing`
      : `${beats.length} beats detected, all kept`;
  const firstMarkerComment =
    `Metronome: ${times.length} markers | Mode: Intelligent (Essentia.js) | ` +
    `Target: ${target === "clip" ? "clip" : "sequence"} markers\n` +
    `BPM ${analysis.bpm.toFixed(1)} | Beat confidence ${confidencePct}% | ${changeNote}\n` +
    `Tuning: tempo range ${tuning.minTempo}-${tuning.maxTempo} BPM, beat timing ${post.timing}, ` +
    `keep every ${post.keepNth} beat(s), offset ${post.offsetMs}ms, minimum interval ${post.minGapMs}ms`;

  const count = await Ppro.addMarkers(
    project,
    target,
    { sequence, clipProjectItem: clip.clipProjectItem },
    times,
    "Beat",
    firstMarkerComment
  );

  UI.progress(100, "Done");
  const lines = [
    `Added ${count} ${target === "clip" ? "clip" : "sequence"} markers.`,
    `Detected BPM: ${analysis.bpm.toFixed(1)}`,
  ];
  if (beats.length !== analysis.ticks.length) {
    lines.push(`${analysis.ticks.length} beats detected → ${beats.length} kept after post-processing.`);
  }
  UI.showResult(lines);
}

async function runInterval(mode, target) {
  const isBpm = mode === "bpm";
  const check = validateNumber(
    $("intervalValue").value,
    isBpm ? { min: 10, max: 999, name: "BPM" } : { min: 10, max: 60000, name: "Interval (ms)" }
  );
  if (!check.ok) throw new Error(check.message);
  const intervalSec = isBpm ? 60 / check.value : check.value / 1000;

  UI.progress(15, "Reading timeline…");
  const { project, sequence } = await Ppro.getContext();
  const playhead = await Ppro.getPlayheadSec(sequence);

  const endChoice = $("endPicker").value || "clip";
  let clip = null;
  if (endChoice === "clip" || target === "clip") {
    clip = await Ppro.findSelectedAudioClip(sequence);
  }

  let endSec;
  if (endChoice === "clip") {
    endSec = clip.endSec;
    if (playhead >= endSec) {
      throw new Error("Playhead is at or past the selected clip's end. Move it before the clip end, or choose another end boundary.");
    }
  } else if (endChoice === "sequence") {
    endSec = await Ppro.getSequenceEndSec(sequence);
    if (playhead >= endSec) throw new Error("Playhead is at or past the sequence end.");
  } else {
    const dur = validateNumber($("customDuration").value, { min: 0.1, max: 36000, name: "Duration" });
    if (!dur.ok) throw new Error(dur.message);
    endSec = playhead + dur.value;
  }

  UI.progress(50, "Generating interval grid…");
  let times = generateIntervalGrid(playhead, endSec, intervalSec, 5000);

  if (target === "clip") {
    times = times
      .filter((t) => t >= clip.startSec && t <= clip.endSec)
      .map((t) => clip.inPointSec + (t - clip.startSec));
    if (!times.length) {
      throw new Error("No marker positions fall inside the selected clip. Move the playhead inside the clip.");
    }
  }

  UI.progress(80, "Placing markers…");
  const endLabel =
    endChoice === "clip" ? "selected clip end" : endChoice === "sequence" ? "sequence end" : "custom duration";
  const firstMarkerComment =
    `Metronome: ${times.length} markers | Mode: ${isBpm ? "Fixed BPM interval" : "Fixed millisecond interval"} | ` +
    `Target: ${target === "clip" ? "clip" : "sequence"} markers\n` +
    `${isBpm ? `${check.value} BPM` : `${check.value} ms interval`} (${(intervalSec * 1000).toFixed(0)}ms per marker)\n` +
    `Range: playhead ${playhead.toFixed(2)}s → ${endSec.toFixed(2)}s, end boundary: ${endLabel}`;
  const count = await Ppro.addMarkers(
    project,
    target,
    { sequence, clipProjectItem: clip && clip.clipProjectItem },
    times,
    isBpm ? "BPM" : "Interval",
    firstMarkerComment
  );

  UI.progress(100, "Done");
  UI.showResult([
    `Added ${count} ${target === "clip" ? "clip" : "sequence"} markers ` +
      `every ${isBpm ? `beat @ ${check.value} BPM (${(intervalSec * 1000).toFixed(0)} ms)` : `${check.value} ms`}.`,
    `Range: playhead ${playhead.toFixed(2)}s → ${endSec.toFixed(2)}s.`,
  ]);
}

async function detectBpm() {
  await AddonBridge.ready;
  if (!AddonBridge.isAvailable()) throw new Error(AddonBridge.unavailableReason());
  UI.progress(10, "Reading selected clip…");
  const { sequence } = await Ppro.getContext();
  const clip = await Ppro.findSelectedAudioClip(sequence);
  const stopTicker = UI.startTicker(20, 85, "Detecting BPM (Essentia)…");
  let analysis;
  try {
    analysis = await AddonBridge.analyze(clip.mediaPath, clip.inPointSec, clip.outPointSec, {
      method: "multifeature",
      minTempo: 40,
      maxTempo: 250,
    });
  } finally {
    stopTicker();
  }
  UI.progress(100, "Done");
  const bpm = analysis.bpm;
  if ($("modePicker").value === "bpm" && bpm > 0) {
    $("intervalValue").value = bpm.toFixed(1);
  }
  UI.showResult([`Detected BPM: ${bpm.toFixed(1)}`]);
}

async function clearMarkers() {
  const target = $("targetPicker").value || "clip";
  UI.progress(30, "Clearing markers…");
  const { project, sequence } = await Ppro.getContext();
  const ctx = { sequence };
  if (target === "clip") {
    const clip = await Ppro.findSelectedAudioClip(sequence);
    ctx.clipProjectItem = clip.clipProjectItem;
  }
  const count = await Ppro.clearMarkers(project, target, ctx);
  UI.progress(100, "Done");
  UI.showResult([
    count > 0
      ? `Cleared ${count} ${target === "clip" ? "clip" : "sequence"} markers.`
      : "No markers to clear.",
  ]);
}

function guarded(fn) {
  return async () => {
    if (UI.running) return;
    UI.clearMessages();
    UI.setBusy(true);
    try {
      await fn();
    } catch (e) {
      UI.hideProgress();
      UI.showError(e && e.message ? e.message : String(e));
    } finally {
      UI.setBusy(false);
      setTimeout(() => UI.hideProgress(), 1500);
    }
  };
}

function bindNumField(numId, min, max) {
  const num = $(numId);
  num.addEventListener("change", () => {
    const v = parseFloat(num.value);
    const ok = isFinite(v) && v >= min && v <= max;
    num.classList.toggle("invalid", !ok);
  });
}

function refreshModeUI() {
  const mode = $("modePicker").value || "intelligent";
  $("intelligentSection").classList.toggle("hidden", mode !== "intelligent");
  $("intervalSection").classList.toggle("hidden", mode === "intelligent");
  if (mode !== "intelligent") {
    const isBpm = mode === "bpm";
    $("intervalValueLabel").textContent = isBpm ? "BPM" : "Interval (ms)";
    const cur = parseFloat($("intervalValue").value);
    if (isBpm && (!isFinite(cur) || cur > 400)) $("intervalValue").value = "120";
    if (!isBpm && (!isFinite(cur) || cur < 10)) $("intervalValue").value = "500";
    $("detectBpmBtn").classList.toggle("hidden", !AddonBridge.isAvailable());
  }
  UI.clearMessages();
  if (mode === "intelligent" && !AddonBridge.isAvailable()) {
    UI.showError(AddonBridge.unavailableReason());
  }
}

function refreshEndUI() {
  $("customDurationField").classList.toggle("hidden", $("endPicker").value !== "custom");
}

window.addEventListener("load", () => {
  const badge = $("engineBadge");
  badge.className = "engine-dot engine-loading";
  badge.title = "Native analysis engine: checking…";
  AddonBridge.ready.then(() => {
    if (AddonBridge.isAvailable()) {
      badge.className = "engine-dot engine-active";
      badge.title = "Native analysis engine: available";
    } else {
      badge.className = "engine-dot engine-missing";
      badge.title = AddonBridge.unavailableReason();
    }
    refreshModeUI();
  });

  bindNumField("minTempoNum", 40, 180);
  bindNumField("maxTempoNum", 60, 250);

  $("postToggle").addEventListener("click", () => {
    const body = $("postBody");
    const collapsed = body.classList.toggle("hidden");
    $("postToggle").setAttribute("aria-expanded", String(!collapsed));
  });

  $("timingGroup").addEventListener("change", (e) => {
    if (e.target && e.target.value) currentTiming = e.target.value;
  });
  $("modePicker").addEventListener("change", refreshModeUI);
  $("endPicker").addEventListener("change", refreshEndUI);

  $("runBtn").addEventListener(
    "click",
    guarded(async () => {
      const mode = $("modePicker").value || "intelligent";
      const target = $("targetPicker").value || "clip";
      if (mode === "intelligent") await runIntelligent(target);
      else await runInterval(mode, target);
    })
  );
  $("clearBtn").addEventListener("click", guarded(clearMarkers));
  $("detectBpmBtn").addEventListener("click", guarded(detectBpm));

  refreshModeUI();
  refreshEndUI();
});
