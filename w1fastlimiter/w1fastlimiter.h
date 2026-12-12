// SPDX-License-Identifier: MIT
// Copyright (c) 2002-2026 George Yohng
//
// Single-header W1 look-ahead limiter: stereo 32-bit float audio with 64 samples of latency.

#pragma once

#include <algorithm>
#include <cmath>
#include <cstring>

class W1FastLimiter final {
public:
    static constexpr int LATENCY = 64; // in samples, independent of sample rate

    // Values calculated by update(); set them yourself when supplying external limiter control.
    float ingain = 1.0f, outgain = 1.0f, coeff = 0.0f;

    W1FastLimiter() noexcept {
        update(1.0, 1.0, 0.2, 44100.0);
        reset();
    }

    void reset() noexcept {
        memset(box1, 0, sizeof(box1));
        memset(box2, 0, sizeof(box2));
        memset(delay0, 0, sizeof(delay0));
        memset(delay1, 0, sizeof(delay1));
        std::fill_n(hold, SIZE, 1.0f);

        sum1 = sum2 = check1 = check2 = 0.0f;
        env = 1.0f;
        pos = 0;
        ingainNow = outgainNow = -1.0f; // begin the next block at the requested gains, without a glide
    }

    // Linear threshold and ceiling, where 1.0 is full scale; release is the seconds taken to recover by 20 dB.
    void update(double threshold, double ceiling, double release, double sampleRate) noexcept {
        ingain = float(1.0 / threshold);
        outgain = float(ceiling / (BOX1 * BOX2 * threshold));
        coeff = float(pow(0.1, 1.0 / (release * sampleRate)));
    }

    // Each process call returns its smallest applied gain, with 1.0 indicating no limiting.
    // Input and output may share a buffer. For mono, supply the same buffer for both channels.

    float process(const float *inL, const float *inR, float *outL, float *outR, int nsamples) noexcept {
        return dispatch<1, false>(inL, inR, outL, outR, nullptr, nullptr, nullptr, nullptr, nsamples);
    }

    float processInterleaved(const float *in, float *out, int nframes) noexcept {
        return dispatch<2, false>(in, in + 1, out, out + 1, nullptr, nullptr, nullptr, nullptr, nframes);
    }

    // Also returns delayed dry audio and per-sample gain with its reciprocal for custom mixing or metering.
    // The output is not clipped.
    float processDetailed(const float *inL, const float *inR, float *outL, float *outR,
                          float *dryL, float *dryR, float *gain, float *invGain, int nsamples) noexcept {
        return dispatch<1, true>(inL, inR, outL, outR, dryL, dryR, gain, invGain, nsamples);
    }

private:
    static constexpr int SIZE = 64, MASK = SIZE - 1;
    static constexpr int BOX1 = 38, BOX2 = 27; // cascaded moving averages smooth the gain: 38 + 27 - 1 = 64
    static constexpr float NORM = 1.0f / (BOX1 * BOX2);
    static constexpr float CLIP = 0.99996f;
    static constexpr float SMOOTHING = 0.001f, SETTLED = 0.0001f;

    template<int STEP, bool DETAILED>
    float dispatch(const float *in0, const float *in1, float *out0, float *out1,
                   float *dry0, float *dry1, float *gains, float *invGains, int nsamples) noexcept {
        if (ingainNow < 0.0f) {
            ingainNow = ingain;
            outgainNow = outgain;
        }

        if (ingainNow == ingain && outgainNow == outgain)
            return run<STEP, DETAILED, false>(in0, in1, out0, out1, dry0, dry1, gains, invGains, nsamples);

        return run<STEP, DETAILED, true>(in0, in1, out0, out1, dry0, dry1, gains, invGains, nsamples);
    }

    template<int STEP, bool DETAILED, bool SMOOTH>
    float run(const float *in0, const float *in1, float *out0, float *out1,
              float *dry0, float *dry1, float *gains, float *invGains, int nsamples) noexcept {
        // Audio pointers cannot use __restrict because input and output buffers may alias.
        float *__restrict hold = this->hold, *__restrict box1 = this->box1, *__restrict box2 = this->box2;
        float *__restrict delay0 = this->delay0, *__restrict delay1 = this->delay1;

        const float ingainTarget = this->ingain, outgainTarget = this->outgain, coeff = this->coeff;
        float ingain = SMOOTH ? this->ingainNow : ingainTarget, outgain = SMOOTH ? this->outgainNow : outgainTarget;
        float sum1 = this->sum1, sum2 = this->sum2, check1 = this->check1, check2 = this->check2, env = this->env;
        float lowest = 1.0f;
        int pos = this->pos;

        for (int i = 0; i < nsamples; i++) {
            if constexpr (SMOOTH) {
                ingain += (ingainTarget - ingain) * SMOOTHING;
                outgain += (outgainTarget - outgain) * SMOOTHING;
            }

            const float l = in0[i * STEP], r = in1[i * STEP];
            float g = std::max(std::max(fabsf(l), fabsf(r)) * ingain, 1.0f);

            // Look-ahead peak hold: delays of 1, 2, 4 ... 32 samples, with each stage retaining the larger value.
            for (int j = 0; j < 6; j++) {
                const int mask = (1 << j) - 1, slot = mask + (pos & mask);
                const float last = hold[slot];
                hold[slot] = g;
                g = std::max(g, last);
            }

            g = 1.0f / g;
            env = env >= g ? g : g + (env - g) * coeff; // immediate attack, gradual release

            if (!pos) check1 = check2 = 0.0f;

            const float gain = sum2 * outgain;

            sum1 -= box1[(pos - BOX1) & MASK];
            sum1 += env;
            check1 += env;
            box1[pos] = env;
            if (pos == BOX1 - 1) sum1 = check1; // refresh once per cycle so rounding error cannot accumulate

            sum2 -= box2[(pos - BOX2) & MASK];
            sum2 += sum1;
            check2 += sum1;
            box2[pos] = sum1;
            if (pos == BOX2 - 1) sum2 = check2;

            const float d0 = delay0[pos], d1 = delay1[pos];
            delay0[pos] = l;
            delay1[pos] = r;

            if constexpr (DETAILED) {
                out0[i] = d0 * gain;
                out1[i] = d1 * gain;
                dry0[i] = d0;
                dry1[i] = d1;
                gains[i] = gain;
                invGains[i] = 1.0f / gain;
            } else {
                out0[i * STEP] = std::clamp(d0 * gain, -CLIP, CLIP);
                out1[i * STEP] = std::clamp(d1 * gain, -CLIP, CLIP);
            }

            pos = (pos + 1) & MASK;
            lowest = std::min(lowest, sum2 * NORM);
        }

        if constexpr (SMOOTH) {
            this->ingainNow = fabsf(ingain - ingainTarget) < SETTLED * ingainTarget ? ingainTarget : ingain;
            this->outgainNow = fabsf(outgain - outgainTarget) < SETTLED * outgainTarget ? outgainTarget : outgain;
        }

        this->sum1 = sum1;
        this->sum2 = sum2;
        this->check1 = check1;
        this->check2 = check2;
        this->env = env;
        this->pos = pos;
        return lowest;
    } // run

private:
    float hold[SIZE];
    float box1[SIZE], box2[SIZE];
    float delay0[SIZE], delay1[SIZE];

    float sum1, sum2, check1, check2, env;
    float ingainNow, outgainNow;
    int pos;
}; // class W1FastLimiter
