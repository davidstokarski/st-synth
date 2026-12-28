#pragma once
#include "SpaceParts.h"

namespace stsynth::fx
{
/*  Three coils that shake each other. In each the highs travel slower than the lows, up to a corner near 4 kHz where they pile up: that is
    the drip. A chain of allpasses does it, each of them `hop` samples long, which puts the corner at half the rate over `hop`. */
class Spring
{
public:
    void prepare (double r, double cellSeconds)
    {
        rate = r;
        cell = cellSeconds;
        hop = juce::jlimit (1, kMost, (int) std::lround (r / 8600.0));
        lanes.prepare (std::vector<int> (kCoils, (int) std::ceil (0.07 * r)));
        for (int i = 0; i < kCoils; ++i) knotAt[i] = std::max (kCell + 1, (int) std::lround ((5.1 + 2.3 * i) * 0.001 * r));
        knots.prepare ({ knotAt[0], knotAt[1], knotAt[2] });
    }
    void clear (std::uint32_t seed) noexcept
    {
        lanes.clear();
        knots.clear();
        for (auto& c : held) for (auto& section : c) std::fill (std::begin (section), std::end (section), 0.0f);
        for (auto* z : { damped, lows, s1, s2 }) std::fill (z, z + kCoils, 0.0f);
        drift.start (seed + 5, 1.6f, cell);
        fresh = true;
    }
    /** Seconds at 1 kHz; the share of them that the highs get above dampHz. Returns the level that makes it as loud as what goes in. */
    float design (float seconds, float scale, float highShare, float dampHz, float shortestMs, float longestMs) noexcept
    {
        const double w = sd::kTwoPi * 1000.0 / rate, g = std::tan (sd::kPi * std::min ((double) dampHz, 0.4 * rate) / rate);
        dampPole = (float) (g / (1.0 + g));
        const double corner = std::tan (sd::kPi * std::min (1.05 * rate / (2.0 * hop), 0.45 * rate) / rate), k = 1.4142135623730951;
        a1 = (float) (1.0 / (1.0 + corner * (corner + k)));
        a2 = (float) corner * a1;
        a3 = (float) corner * a2;
        const double x = std::tan (0.5 * w) / corner, lowOne = 1.0 / std::abs (std::complex<double> (1.0 - x * x, k * x));
        const auto z = std::polar (1.0, -w);
        const auto damp = g * (1.0 + z) / ((1.0 + g) + (g - 1.0) * z);
        const double bass = std::tan (sd::kPi * 300.0 / rate);
        const auto lowPass = bass * (1.0 + z) / ((1.0 + bass) + (bass - 1.0) * z);
        lowPole = (float) (bass / (1.0 + bass));
        double total = 0.0;
        for (int i = 0; i < kCoils; ++i)
        {
            const double a = stiff[i], chain = kSections * hop * (1.0 - a * a) / (1.0 + 2.0 * a * std::cos (w * hop) + a * a);
            goal[i] = (shortestMs + (longestMs - shortestMs) * (float) i / (kCoils - 1.0f)) * 0.001 * rate * scale;
            const double round = goal[i] + chain + knotAt[i];
            total += round;
            const float wanted = sd::fastExp2 ((float) (-9.965784285 * round / (seconds * rate)));
            if (i == 0) high = std::min (1.0f, sd::fastExp2 ((float) (-9.965784285 * round * (1.0 / highShare - 1.0) / (seconds * rate))));
            // and the lows no longer than the middle: a shelf takes what the other two leave them too much
            const double others = std::abs ((double) high + (1.0 - high) * damp) * lowOne;
            double shelf = others, atOne = 1.0;
            for (int again = 0; again < 3; ++again) { atOne = std::abs (1.0 + (shelf - 1.0) * lowPass); shelf = std::min (1.0, others * atOne * std::pow ((double) wanted, 0.2)); }
            lowLess[i] = (float) (1.0 - shelf);
            back[i] = (float) std::min (0.9995 / shelf, wanted / std::max (1.0e-6, others * atOne));
        }
        reach = (float) total;
        return (float) std::sqrt (total / kCoils / (0.05 * rate));
    }
    float reach = 0.0f;                                         // samples until everything has been round once, about

    void run (const float* inL, const float* inR, const Ramp& into, float* outL, float* outR, int n) noexcept
    {
        drift.step();
        alignas (16) float y[kCoils][kRow];
        const double most = 0.04 * n;
        for (int i = 0; i < kCoils; ++i)
        {
            if (fresh) length[i] = goal[i];
            length[i] += juce::jlimit (-most, most, goal[i] - length[i]);
            const double next = length[i] + 0.00004 * rate * drift.now[(size_t) i];
            if (fresh) place[i] = next;
            readBetween (lanes, i, place[i], next, y[i], n);
            place[i] = next;
        }
        fresh = false;
        for (int s = 0; s < n; ++s)
        {
            const float all = (2.0f / 3.0f) * (y[0][s] + y[1][s] + y[2][s]);
            for (auto& coil : y) coil[s] -= all;
        }
        // where they are held the shake scatters: every time round it comes back softer
        for (int i = 0; i < kCoils; ++i) smear (knots, i, knotAt[i], 0.42f, y[i], n);
        knots.advance (n);
        const float step = into.step * (float) kCell / (float) n;
        for (int s = 0; s < n; ++s)
        {
            const float level = 0.55f * (into.from + step * (float) (s + 1));
            const float in[kCoils] { level * inL[s], level * inR[s], level * 0.5f * (inL[s] + inR[s]) };
            for (int i = 0; i < kCoils; ++i)
            {
                const float b = (y[i][s] - lows[i]) * lowPole, x = y[i][s] - lowLess[i] * (b + lows[i]);
                lows[i] += b + b;
                const float d = (x - damped[i]) * dampPole, low = d + damped[i];
                damped[i] = low + d;
                const float v3 = low + high * (x - low) - s2[i], v1 = a1 * s1[i] + a2 * v3, v2 = s2[i] + a2 * s1[i] + a3 * v3;
                s1[i] = v1 + v1 - s1[i];
                s2[i] = v2 + v2 - s2[i];
                const float u = juce::jlimit (-1.8f, 1.8f, in[i] + back[i] * v2);
                y[i][s] = u - (4.0f / 27.0f / 1.44f) * u * u * u;                  // the coil gives when it is hit
            }
        }
        for (int i = 0; i < kCoils; ++i)
        {
            for (int done = 0; done < n; done += hop) disperse (i, y[i] + done, std::min (hop, n - done));
            lanes.write (i, y[i], n);
        }
        lanes.advance (n);
        for (int s = 0; s < n; ++s)
        {
            outL[s] = 0.84f * y[0][s] + 0.42f * y[2][s];
            outR[s] = 0.84f * y[1][s] - 0.42f * y[2][s];
        }
    }
private:
    static constexpr int kCoils = 3, kSections = 48, kMost = 8;
    void disperse (int coil, float* x, int m) noexcept
    {
        const Float4 a = four (stiff[coil]);
        alignas (16) float t[kMost + 4] {};
        std::copy_n (x, m, t);
        Float4 x0 = load4 (t), x1 = load4 (t + 4);
        for (auto& past : held[coil])                           // the last `hop` samples in each, the oldest first
        {
            const Float4 d0 = load4 (past), d1 = load4 (past + 4), w0 = x0 - a * d0, w1 = x1 - a * d1;
            if (m < hop) std::copy (past + m, past + hop, past);
            alignas (16) float w[8];
            store4 (w, w0);
            store4 (w + 4, w1);
            std::copy_n (w, m, past + hop - m);
            x0 = a * w0 + d0;
            x1 = a * w1 + d1;
        }
        store4 (t, x0);
        store4 (t + 4, x1);
        std::copy_n (t, m, x);
    }
    double rate = 48000.0, cell = 0.0;
    int hop = 6;
    static constexpr float stiff[kCoils] { 0.66f, 0.70f, 0.74f };
    Lanes lanes, knots;
    int knotAt[kCoils] {};
    float held[kCoils][kSections][kMost + 4] {};
    double goal[kCoils] {}, length[kCoils] {}, place[kCoils] {};
    float back[kCoils] {}, lowLess[kCoils] {}, lows[kCoils] {}, damped[kCoils] {}, s1[kCoils] {}, s2[kCoils] {};
    float high = 1.0f, dampPole = 0.1f, lowPole = 0.01f, a1 = 1.0f, a2 = 0.0f, a3 = 0.0f;
    Drift<4> drift;
    bool fresh = true;
};
}
