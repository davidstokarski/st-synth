#pragma once
#include "SpaceParts.h"

namespace stsynth::fx
{
/*  What makes the Halo climb: takes what comes out of the lines, plays it an octave higher, and a little of it an octave and a fifth higher,
    in long grains that fade into each other, and hands it to the diffuser again. Each time round it is an octave higher still and has lost
    more of its highs, until nothing is left of it: that is why it can't run away. Two of everything, so that the sides stay apart. */
class Rise
{
public:
    void prepare (double r)
    {
        rate = r;
        int size = 1;
        while (size < (int) (0.55 * r)) size <<= 1;
        for (auto& p : past) p.assign ((size_t) size, 0.0f);
    }
    void clear (std::uint32_t seed) noexcept
    {
        now = 0;
        dice = Dice (seed + 6);
        source.reset();
        rest.reset();
        source.set ({ 220.0f, 220.0f, 220.0f, 220.0f }, 0.7f, rate);
        top.reset();
        top.set ({ 2700.0f, 2700.0f, 2700.0f, 2700.0f }, 0.6f, rate);
        rest.set ({ 4200.0f, 4200.0f, 4200.0f, 4200.0f }, 0.6f, rate);
        for (size_t v = 0; v < voices.size(); ++v)
        {
            static constexpr double seconds[4] { 0.151, 0.167, 0.139, 0.173 };
            auto& voice = voices[v];
            voice.side = (int) v & 1;
            voice.speed = v < 2 ? 2 : 3;
            voice.gain = v < 2 ? 0.92f : 0.28f;
            voice.length = (int) (seconds[v] * rate) / kGrains * kGrains;
            for (int g = 0; g < kGrains; ++g) { voice.grain[g].at = voice.length / kGrains * g; draw (voice, voice.grain[g]); }
        }
    }
    /** x: the 16 lines; adds to l and r. */
    template <int Rows>
    void run (const float (&x)[Rows][kRow], float gain, float* l, float* r, int n) noexcept
    {
        const int mask = (int) past[0].size() - 1;
        alignas (16) float in[2][kRow], out[2][kRow] {};
        for (int side = 0; side < 2; ++side)
            for (int s = 0; s < n; s += 4)
            {
                Float4 sum = four (0.0f);
                for (int i = 0; i < Rows; ++i) sum += four (0.25f * spreadSign (side == 0 ? 6 : 11, i)) * load4 (x[i] + s);
                store4 (in[side] + s, sum);
            }
        Slope a = source, b = top, c = rest;
        for (int s = 0; s < n; ++s)
        {
            const Float4 y = b.low (a.high (Float4 { in[0][s], in[1][s], 0.0f, 0.0f }));
            for (int side = 0; side < 2; ++side) past[(size_t) side][(size_t) ((now + s) & mask)] = sd::lane (y, side);
        }
        for (auto& v : voices)
            for (auto& g : v.grain)
                for (int done = 0; done < n;)
                {
                    const int m = std::min (n - done, v.length - g.at);
                    const float* from = past[(size_t) v.side].data();
                    const float per = 1.0f / (float) v.length;
                    float* to = out[v.side] + done;
                    for (int s = 0; s < m; ++s)
                    {
                        const float p = (float) (g.at + s) * per, q = 4.0f * p * (1.0f - p), half = q * (0.775f + 0.225f * q);      // sin (pi p), near enough
                        const std::int64_t place = g.start + v.speed * (std::int64_t) (g.at + s);
                        to[s] += place < 0 ? 0.0f : v.gain * half * half * from[(size_t) (place & mask)];
                    }
                    done += m;
                    if ((g.at += m) >= v.length) { g.at = 0; draw (v, g, now + done); }
                }
        for (int s = 0; s < n; ++s)
        {
            const Float4 y = c.low (Float4 { out[0][s], out[1][s], 0.0f, 0.0f });
            l[s] += gain * sd::lane (y, 0);
            r[s] += gain * sd::lane (y, 1);
        }
        source = a; top = b; rest = c;
        now += n;
    }
private:
    static constexpr int kGrains = 3;
    struct Grain { int at = 0; std::int64_t start = 0; };      // samples into the grain; where in the past it began
    struct Voice { int side = 0, speed = 2, length = 1; float gain = 0.0f; Grain grain[kGrains]; };
    /** It begins so far back that it never overtakes the present, and never at the same distance twice. */
    void draw (const Voice& v, Grain& g, std::int64_t born = 0) noexcept
    {
        g.start = born - g.at - (std::int64_t) (v.speed - 1) * v.length - (std::int64_t) (0.06 * rate * dice.next()) - 1;
    }
    double rate = 48000.0;
    std::array<std::vector<float>, 2> past;
    std::int64_t now = 0;
    std::array<Voice, 4> voices;
    Slope source, top, rest;
    Dice dice;
};
}
