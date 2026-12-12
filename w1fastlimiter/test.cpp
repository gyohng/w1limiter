// Self-consistency checks on the limiter: every entry point must give the same bits, and the
// detailed outputs must line up with the audio.
// c++ -std=c++17 -O2 test.cpp -o test && ./test

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "w1fastlimiter.h"

constexpr int FRAMES = 1 << 16, HALF = FRAMES / 2;
constexpr int LATENCY = W1FastLimiter::LATENCY;
static float in[FRAMES * 2], a[FRAMES * 2], b[FRAMES * 2];
static float mix[FRAMES], raw[FRAMES], dry[2][HALF], gain[HALF], inv[HALF];

// Bursts of noise at different levels keep the limiter attacking and releasing
static void fillInput() {
    unsigned s = 1;
    for (int i = 0; i < FRAMES * 2; i++) {
        s = s * 1664525u + 1013904223u;
        float amp = 0.05f + 1.9f * float((i >> 12) % 5) / 4.0f;
        in[i] = amp * (float(s >> 8) / float(1 << 23) - 1.0f);
    }
}

struct Case {
    const char *name;
    double threshold, ceiling, release, sampleRate;
    int block;
};

static const Case CASES[] = {
    {"default settings", 1.0,  1.0,  0.2,   44100, 512},
    {"heavy limiting",   0.1,  0.9,  0.05,  48000, 64},
    {"odd block sizes",  0.5,  1.0,  0.001, 44100, 37},
    {"long release",     0.25, 0.5,  5.0,   96000, 1},
};

int main() {
    fillInput();
    int failures = 0;

    for (int i = 0; i < HALF; i++) {
        mix[i * 2] = in[i];
        mix[i * 2 + 1] = in[HALF + i];
    }

    for (const auto &c: CASES) {
        W1FastLimiter planar, interleaved, detailed;
        for (auto *l: {&planar, &interleaved, &detailed})
            l->update(c.threshold, c.ceiling, c.release, c.sampleRate);

        float lowPlanar = 1.0f, lowDetailed = 1.0f;
        for (int pos = 0; pos < HALF; pos += c.block) {
            int n = c.block < HALF - pos ? c.block : HALF - pos;

            lowPlanar = fminf(lowPlanar, planar.process(in + pos, in + HALF + pos, a + pos, a + HALF + pos, n));
            lowDetailed = fminf(lowDetailed,
                                detailed.processDetailed(in + pos, in + HALF + pos, raw + pos, raw + HALF + pos,
                                                         dry[0] + pos, dry[1] + pos, gain + pos, inv + pos, n));
        }

        // One call for the whole buffer, so the block size cannot matter here
        float lowInterleaved = interleaved.processInterleaved(mix, b, HALF);

        bool same = lowPlanar == lowInterleaved && lowPlanar == lowDetailed;
        bool consistent = true;
        float peak = 0.0f;

        for (int i = 0; i < HALF; i++) {
            const float l = i < LATENCY ? 0.0f : in[i - LATENCY];
            const float r = i < LATENCY ? 0.0f : in[HALF + i - LATENCY];
            const float outL = raw[i], outR = raw[HALF + i];

            same = same && a[i] == b[i * 2] && a[HALF + i] == b[i * 2 + 1];

            // Away from full scale, the plain output must match the detailed one
            same = same && (fabsf(outL) > 0.9999f || a[i] == outL) &&
                   (fabsf(outR) > 0.9999f || a[HALF + i] == outR);

            consistent = consistent && dry[0][i] == l && dry[1][i] == r && outL == l * gain[i] &&
                         outR == r * gain[i] && inv[i] == 1.0f / gain[i];

            peak = fmaxf(peak, fmaxf(fabsf(outL), fabsf(outR)));
        }

        static const char *CHECKS[] = {"entry points match", "detailed outputs add up", "peak under the ceiling"};
        const bool results[] = {same, consistent, peak <= float(c.ceiling) * 1.0001f};

        for (int i = 0; i < 3; i++) {
            printf("%-4s %s, %s\n", results[i] ? "pass" : "fail", c.name, CHECKS[i]);
            failures += !results[i];
        }
    }

    // A control change glides to its new value before settling on it exactly
    W1FastLimiter smooth, direct;
    smooth.process(in, in, a, a, 256);
    smooth.update(0.25, 1.0, 0.2, 44100.0);
    direct.update(0.25, 1.0, 0.2, 44100.0);

    for (int pos = 0; pos < FRAMES / 2; pos += 512) {
        smooth.process(in + pos, in + pos, a + pos, a + pos, 512);
        direct.process(in + pos, in + pos, b + pos, b + pos, 512);
    }

    bool settled = !memcmp(a + FRAMES / 2 - 4096, b + FRAMES / 2 - 4096, sizeof(float) * 4096);
    printf("%-4s smoothed controls settle\n", settled ? "pass" : "fail");
    failures += !settled;

    return failures != 0;
}
