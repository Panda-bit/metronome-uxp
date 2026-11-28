// Copyright (C) 2026 Lucas Ho
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "BeatAnalyzer.h"

#include <algorithm>
#include <memory>
#include <mutex>
#include <stdexcept>

#include <essentia/algorithmfactory.h>
#include <essentia/essentia.h>

namespace metronome {

namespace {

std::once_flag gEssentiaInit;

void ensureEssentiaInit() {
    std::call_once(gEssentiaInit, [] { essentia::init(); });
}

}

BeatResult analyzeBeats(const std::vector<float>& mono44k, const BeatParams& params) {
    if (mono44k.size() < 44100) {
        throw std::runtime_error("Clip is too short for beat analysis (need at least 1 second).");
    }

    ensureEssentiaInit();

    using essentia::Real;
    using essentia::standard::Algorithm;
    using essentia::standard::AlgorithmFactory;

    const std::string method =
        (params.method == "degara") ? "degara" : "multifeature";
    const int minTempo = std::clamp(params.minTempo, 40, 180);
    const int maxTempo = std::clamp(params.maxTempo, 60, 250);
    if (minTempo >= maxTempo) {
        throw std::runtime_error("Invalid tempo range: min tempo must be lower than max tempo.");
    }

    AlgorithmFactory& factory = AlgorithmFactory::instance();
    std::unique_ptr<Algorithm> rhythm(factory.create("RhythmExtractor2013",
                                                     "method", method,
                                                     "minTempo", minTempo,
                                                     "maxTempo", maxTempo));

    std::vector<Real> signal(mono44k.begin(), mono44k.end());

    Real bpm = 0;
    Real confidence = 0;
    std::vector<Real> ticks;
    std::vector<Real> estimates;
    std::vector<Real> bpmIntervals;

    rhythm->input("signal").set(signal);
    rhythm->output("bpm").set(bpm);
    rhythm->output("ticks").set(ticks);
    rhythm->output("confidence").set(confidence);
    rhythm->output("estimates").set(estimates);
    rhythm->output("bpmIntervals").set(bpmIntervals);

    try {
        rhythm->compute();
    } catch (const std::exception& e) {
        throw std::runtime_error(std::string("Essentia beat analysis failed: ") + e.what());
    }

    BeatResult result;
    result.bpm = bpm;
    result.confidence = confidence;
    result.ticks.assign(ticks.begin(), ticks.end());
    return result;
}

}
