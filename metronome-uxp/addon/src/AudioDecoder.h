// Copyright (C) 2026 Lucas Ho
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <string>
#include <vector>

namespace metronome {

constexpr double kAnalysisSampleRate = 44100.0;

std::vector<float> decodeAudioSegment(const std::string& path, double startSec, double endSec);

}
