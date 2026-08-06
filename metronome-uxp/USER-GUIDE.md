# Metronome — Beat Markers · User Guide

Metronome places markers on your Premiere Pro timeline in time with music — either by **detecting the beats** of a selected audio clip (Essentia multifeature beat tracking), or by laying down a **fixed grid** from a BPM value or millisecond interval.

**Requirements:** Premiere Pro 26.2 or newer. Beat detection and *Detect BPM* need the native analysis engine (`metronome-addon.uxpaddon`); the fixed-interval modes work without it. The panel scrolls when it is smaller than its content.

---

## The engine badge (top right)

Shows the state of the native analysis engine:

| Badge | Meaning |
|---|---|
| `engine: loading…` | The engine is still starting — wait a moment. |
| `engine: native` | Beat detection and Detect BPM are ready. |
| `engine: missing` | The addon isn't installed for your platform. Hover the badge for the reason. Fixed BPM/ms modes still work. |

---

## Global controls

### Mode
Chooses how marker positions are generated.

- **Intelligent (beat detection)** — analyzes the selected audio clip and puts a marker on every musical beat.
- **Fixed BPM interval** — evenly spaced markers computed from a BPM value (120 BPM → every 500 ms).
- **Fixed millisecond interval** — evenly spaced markers at an exact millisecond spacing.

> **Example:** cutting a montage to a song → *Intelligent*. Building a 1-second review grid over an interview → *Fixed millisecond interval* at 1000 ms.

### Add markers to
Chooses where markers are written.

- **Clip (source) markers** — attached to the clip's source media (visible on the clip and in the Source Monitor). Requires an audio clip to be selected in the timeline.
- **Sequence markers** — placed on the timeline ruler itself.

> **Example:** you plan to reuse the song in another sequence → choose *Clip (source) markers* so the beats travel with the media.

### Add Markers
Runs the current mode and places the markers. A progress bar tracks the analysis, and a summary appears when done (marker count, detected BPM, confidence). All changes are undoable with **Cmd/Ctrl+Z**.

> **Example:** select the music clip, leave *Intelligent* mode on, press **Add Markers** → "Added 214 clip markers. Detected BPM: 128.0. Beat confidence: 87%."

### Clear Markers
Removes **all** markers from the chosen target — the selected clip's source (target = clip) or the sequence ruler (target = sequence).

> ⚠️ It clears every marker on that target, not only ones Metronome created. Undo with **Cmd/Ctrl+Z** if needed.

---

## Intelligent mode (beat detection)

Select **one audio clip** in the timeline first. Only the part between the clip's in and out points is analyzed, using Essentia's multifeature tracker — the most accurate method, and the reason a confidence score is reported with every run.

### Min tempo / Max tempo (BPM)
Constrain the tempo range the detector may report (40–180 / 60–250). Narrowing the range prevents "half-time / double-time" mistakes.

> **Example:** a 174 BPM drum & bass track keeps detecting as 87 → raise *Min tempo* to 120.

### Marker post-processing (collapsible section)
Click the **▸ MARKER POST-PROCESSING** header to expand or collapse the fine-tuning controls below. They start collapsed to keep the panel compact — beat detection works fine without touching them.

#### Beat timing — Half / Normal / Double
Re-interprets the detected grid **before** any other processing:
- **Half** — keep every other beat (half as many markers).
- **Normal** — exactly the detected beats.
- **Double** — insert a marker halfway between each pair of beats (twice as many).

> **Example:** slow ballad at 68 BPM feels too sparse for cutting → *Double* gives a cut point every ~440 ms.

#### Keep every Nth beat (1–8)
Keeps only every Nth beat of the (timing-adjusted) grid. `1` keeps all.

> **Example:** in a 4/4 song, set to `4` to mark only the downbeat of every bar.

#### Beat offset (ms) (−500 … +500)
Shifts **all** markers earlier (negative) or later (positive).

> **Example:** cuts feel late because they sit on the drum transient → set `−40` so edits land just before the hit.

#### Minimum interval (ms) (0–2000)
After the steps above, drops any beat closer than this to the previously kept one. `0` disables.

> **Example:** a busy double-time section creates marker clusters → set `300` to guarantee at least 0.3 s between markers.

Processing order: **timing → Nth → offset → minimum interval.**

---

## Fixed BPM / Fixed millisecond mode

Markers start at the **current playhead position** and repeat at the chosen interval.

### BPM · Interval (ms)
The spacing value. BPM accepts 10–999 (interval = 60 / BPM). Milliseconds accepts 10–60000.

> **Example:** `120` BPM → a marker every 500 ms; `2000` ms → a marker every 2 seconds.

### Detect BPM
Analyzes the selected audio clip and shows its tempo; in BPM mode it also fills the BPM field for you. Needs the native engine.

> **Example:** you don't know the track's tempo → select the clip, press **Detect BPM** → "Detected BPM: 95.1" appears and the field updates.

### Place markers from playhead until
The end boundary of the grid:
- **Selected clip end** — stops at the selected clip's end (playhead must be before it).
- **Sequence end** — fills to the end of the sequence.
- **Custom duration** — reveals a **Duration (seconds)** field (0.1–36000); grid covers playhead + duration.

> **Example:** mark a 30-second teaser section → park the playhead at its start, choose *Custom duration*, enter `30`.

**Note:** with *Add markers to = Clip*, only grid positions that fall inside the selected clip are written (converted to source time).

---

## Troubleshooting

| Message | What to do |
|---|---|
| "Native analysis engine not loaded…" | Build/install `metronome-addon.uxpaddon` into `mac/<arch>/` or `win/x64/` (see `addon/README-BUILD.md`), then fully restart Premiere. |
| "No beats detected in this clip." | Widen the tempo range. Ambient/beatless material may have no detectable pulse. |
| "All detected beats were filtered out…" | Relax post-processing — lower *Minimum interval*, set *Keep every Nth* back to 1. |
| "Playhead is at or past the … end." | Move the playhead before the chosen end boundary. |
| "Select an audio clip …" | Click exactly one audio clip in the timeline before running clip-based actions. |

Markers are named `Beat` (Intelligent), `BPM`, or `Interval` (fixed modes), so you can spot them in marker lists.
