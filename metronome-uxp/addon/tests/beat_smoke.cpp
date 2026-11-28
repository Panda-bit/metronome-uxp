// Copyright (C) 2026 Lucas Ho
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// End-to-end smoke test of the native engine without Premiere: writes a
// 48 kHz click track at a known tempo, decodes it with the platform decoder
// (resampling to 44.1 kHz), runs the Essentia beat tracker, and checks the
// tempo and tick spacing. Run in CI so the Windows build is exercised even
// without a Windows machine to test on.

#include "AudioDecoder.h"
#include "BeatAnalyzer.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

#include <essentia/roguevector.h>

namespace {

int failures = 0;

void check(bool ok, const std::string& what) {
    std::printf("%s %s\n", ok ? "PASS" : "FAIL", what.c_str());
    if (!ok) ++failures;
}

void put16(std::ofstream& f, uint16_t v) { f.put(char(v & 0xff)); f.put(char(v >> 8)); }
void put32(std::ofstream& f, uint32_t v) { put16(f, uint16_t(v & 0xffff)); put16(f, uint16_t(v >> 16)); }

void writeClickTrack(const std::string& path, double bpm, double seconds, int rate) {
    const size_t n = size_t(seconds * rate);
    std::vector<int16_t> pcm(n, 0);
    const double period = 60.0 / bpm;
    const double kPi = 3.14159265358979323846;
    for (double t = 0.25; t < seconds; t += period) {
        const size_t start = size_t(t * rate);
        for (size_t i = 0; i < size_t(0.03 * rate) && start + i < n; ++i) {
            const double env = std::exp(-double(i) / (0.006 * rate));
            pcm[start + i] = int16_t(20000.0 * env * std::sin(2 * kPi * 1000.0 * double(i) / rate));
        }
    }
    std::ofstream f(path, std::ios::binary);
    f.write("RIFF", 4); put32(f, uint32_t(36 + n * 2)); f.write("WAVE", 4);
    f.write("fmt ", 4); put32(f, 16); put16(f, 1); put16(f, 1);
    put32(f, uint32_t(rate)); put32(f, uint32_t(rate * 2)); put16(f, 2); put16(f, 16);
    f.write("data", 4); put32(f, uint32_t(n * 2));
    f.write(reinterpret_cast<const char*>(pcm.data()), std::streamsize(n * 2));
}

}  // namespace

int main(int argc, char** argv) {
    // RogueVector pokes at std::vector internals in a compiler-specific way;
    // make sure that holds for this toolchain / standard library.
    {
        float buf[5] = {1, 2, 3, 4, 5};
        essentia::RogueVector<float> v(buf, 5);
        check(v.data() == buf && v.size() == 5 && v.capacity() == 5 && v[4] == 5.0f,
              "RogueVector wraps external memory");
    }

    const std::string path = argc > 1 ? argv[1] : "beat_smoke_120bpm.wav";
    const double bpm = 120.0, seconds = 20.0;
    writeClickTrack(path, bpm, seconds, 48000);

    try {
        const std::vector<float> mono = metronome::decodeAudioSegment(path, 0.0, seconds);
        const double decodedSec = double(mono.size()) / metronome::kAnalysisSampleRate;
        check(std::fabs(decodedSec - seconds) < 0.1,
              "decoded " + std::to_string(decodedSec) + " s at 44.1 kHz");

        for (const char* method : {"multifeature", "degara"}) {
            metronome::BeatParams params;
            params.method = method;
            const metronome::BeatResult r = metronome::analyzeBeats(mono, params);
            std::printf("  %s: bpm=%.2f confidence=%.2f ticks=%zu\n",
                        method, r.bpm, r.confidence, r.ticks.size());
            check(std::fabs(r.bpm - bpm) < 1.5, std::string(method) + " tempo ~120 BPM");
            check(r.ticks.size() >= 30, std::string(method) + " found ticks");
            if (r.ticks.size() >= 10) {
                const double spacing = (r.ticks.back() - r.ticks[r.ticks.size() / 2]) /
                                       double(r.ticks.size() - 1 - r.ticks.size() / 2);
                check(std::fabs(spacing - 0.5) < 0.02,
                      std::string(method) + " tick spacing " + std::to_string(spacing) + " s");
            }
        }
    } catch (const std::exception& e) {
        check(false, std::string("exception: ") + e.what());
    }

    std::printf("%s\n", failures ? "SMOKE TEST FAILED" : "SMOKE TEST PASSED");
    return failures ? 1 : 0;
}
