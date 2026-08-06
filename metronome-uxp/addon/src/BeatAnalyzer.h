#pragma once

#include <string>
#include <vector>

namespace metronome {

struct BeatResult {
    double bpm = 0.0;
    double confidence = 0.0;
    std::vector<float> ticks;
};

struct BeatParams {
    std::string method = "multifeature";
    int minTempo = 40;
    int maxTempo = 208;
};

BeatResult analyzeBeats(const std::vector<float>& mono44k, const BeatParams& params);

}
