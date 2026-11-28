// Copyright (C) 2026 Lucas Ho
// SPDX-License-Identifier: AGPL-3.0-or-later

function postProcessBeats(ticks, opts) {
  let beats = ticks.slice().sort((a, b) => a - b);

  if (opts.timing === "half") {
    beats = beats.filter((_, i) => i % 2 === 0);
  } else if (opts.timing === "double") {
    const doubled = [];
    for (let i = 0; i < beats.length; i++) {
      doubled.push(beats[i]);
      if (i + 1 < beats.length) doubled.push((beats[i] + beats[i + 1]) / 2);
    }
    beats = doubled;
  }

  const nth = Math.max(1, Math.round(opts.keepNth || 1));
  if (nth > 1) beats = beats.filter((_, i) => i % nth === 0);

  const offset = (opts.offsetMs || 0) / 1000;
  if (offset !== 0) beats = beats.map((t) => t + offset);

  const maxTime = typeof opts.maxTime === "number" ? opts.maxTime : Infinity;
  beats = beats.filter((t) => t >= 0 && t <= maxTime);

  const minGap = (opts.minGapMs || 0) / 1000;
  if (minGap > 0) {
    const kept = [];
    let last = -Infinity;
    for (const t of beats) {
      if (t - last >= minGap) {
        kept.push(t);
        last = t;
      }
    }
    beats = kept;
  }

  return beats;
}

function generateIntervalGrid(startSec, endSec, intervalSec, maxMarkers) {
  const out = [];
  if (!(intervalSec > 0) || endSec <= startSec) return out;
  const cap = maxMarkers || 5000;
  for (let t = startSec, i = 0; t <= endSec + 1e-9 && i < cap; t += intervalSec, i++) {
    out.push(t);
  }
  return out;
}

function validateNumber(raw, { min, max, name, integer = false }) {
  const value = parseFloat(String(raw).trim());
  if (!isFinite(value)) return { ok: false, message: `${name} must be a number.` };
  if (integer && Math.round(value) !== value)
    return { ok: false, message: `${name} must be a whole number.` };
  if (value < min || value > max)
    return { ok: false, message: `${name} must be between ${min} and ${max}.` };
  return { ok: true, value };
}
