#pragma once

#include <string>
#include <vector>

namespace metronome {

constexpr double kAnalysisSampleRate = 44100.0;

std::vector<float> decodeAudioSegment(const std::string& path, double startSec, double endSec);

}
