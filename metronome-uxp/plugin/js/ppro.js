// Copyright (C) 2026 Lucas Ho
// SPDX-License-Identifier: AGPL-3.0-or-later

const ppro = require("premierepro");

const Ppro = {
  async getContext() {
    const project = await ppro.Project.getActiveProject();
    if (!project) throw new Error("No active project. Open a project first.");
    const sequence = await project.getActiveSequence();
    if (!sequence) throw new Error("No active sequence. Open a sequence in the timeline.");
    return { project, sequence };
  },

  async findSelectedAudioClip(sequence) {
    const trackCount = await sequence.getAudioTrackCount();
    for (let t = 0; t < trackCount; t++) {
      const track = await sequence.getAudioTrack(t);
      if (!track) continue;
      const items = await track.getTrackItems(ppro.Constants.TrackItemType.CLIP, false);
      for (const item of items) {
        const selected = await item.getIsSelected();
        if (!selected) continue;

        const projectItem = await item.getProjectItem();
        const clipProjectItem = ppro.ClipProjectItem.cast(projectItem);
        if (!clipProjectItem) {
          throw new Error("Selected clip has no usable project item.");
        }
        const mediaPath = await clipProjectItem.getMediaFilePath();
        const [inPoint, outPoint, start, end] = await Promise.all([
          item.getInPoint(),
          item.getOutPoint(),
          item.getStartTime(),
          item.getEndTime(),
        ]);
        return {
          trackItem: item,
          clipProjectItem,
          mediaPath,
          name: (await item.getName?.()) || "audio clip",
          inPointSec: inPoint.seconds,
          outPointSec: outPoint.seconds,
          startSec: start.seconds,
          endSec: end.seconds,
        };
      }
    }
    throw new Error("No audio clip selected. Select an audio clip in the timeline.");
  },

  async getPlayheadSec(sequence) {
    const pos = await sequence.getPlayerPosition();
    return pos.seconds;
  },

  async getSequenceEndSec(sequence) {
    const end = await sequence.getEndTime();
    return end.seconds;
  },

  async _getMarkersObject(target, ctx) {
    if (target === "clip") {
      if (!ctx.clipProjectItem) throw new Error("Clip markers need a selected audio clip.");
      return ppro.Markers.getMarkers(ctx.clipProjectItem);
    }
    return ppro.Markers.getMarkers(ctx.sequence);
  },

  async addMarkers(project, target, ctx, timesSec, label, firstMarkerComment) {
    const markers = await this._getMarkersObject(target, ctx);
    if (!markers) throw new Error("Could not access markers for the chosen target.");

    let count = 0;
    let firstAdded = false;
    project.lockedAccess(() => {
      project.executeTransaction((compoundAction) => {
        for (const t of timesSec) {
          if (!(t >= 0)) continue;
          const comment = !firstAdded && firstMarkerComment ? firstMarkerComment : label;
          firstAdded = true;
          const action = markers.createAddMarkerAction(
            "",
            ppro.Marker.MARKER_TYPE_COMMENT,
            ppro.TickTime.createWithSeconds(t),
            ppro.TickTime.TIME_ZERO,
            comment
          );
          compoundAction.addAction(action);
          count++;
        }
      }, `Metronome: add ${timesSec.length} beat markers`);
    });
    return count;
  },

  async clearMarkers(project, target, ctx) {
    const markers = await this._getMarkersObject(target, ctx);
    if (!markers) throw new Error("Could not access markers for the chosen target.");
    const existing = markers.getMarkers();
    if (!existing || existing.length === 0) return 0;

    project.lockedAccess(() => {
      project.executeTransaction((compoundAction) => {
        for (const m of existing) {
          compoundAction.addAction(markers.createRemoveMarkerAction(m));
        }
      }, "Metronome: clear markers");
    });
    return existing.length;
  },
};
