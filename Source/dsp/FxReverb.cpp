#include "Space.h"

/*  Reverb: the room (Space.cpp) with what is around it. It runs at 44.1 to 70 kHz whatever the host's rate is, since nothing above 13 kHz
    goes into it. A cell is worked out once it is there, so it comes one cell late: that much is taken off the pre-delay. */

namespace stsynth::fx
{
namespace
{
/** Eighth-order low-pass on the way down to the room's rate, and again on the way up. */
class Rates
{
public:
    void prepare (double fs, int factor)
    {
        static constexpr double q[4] { 0.50979558, 0.60134489, 0.89997622, 2.56291545 };
        for (size_t i = 0; i < 4; ++i)
        {
            const auto c = Section::Set::both (sd::BiquadCoeffs::design (sd::BiquadType::lowPass, fs, 0.36 * fs / factor, q[i]));
            for (auto* s : { &down[i], &up[i] }) { s->aim (c, true); s->hold(); }
        }
        reset();
    }
    void reset() noexcept { for (auto* s : { &down, &up }) for (auto& e : *s) e.reset(); }
    std::array<Section, 4> down, up;
};

/** Takes the reverb back while the sound is loud and lets it come up in the gaps. Loud is what is loud for this player and this sound:
    it is measured against the loudest of the last seconds. */
class Duck
{
public:
    static constexpr float mostDb = 12.0f;
    void prepare (double fs) noexcept
    {
        for (auto [c, seconds] : { std::pair { &attack, 0.006 }, { &fall, 0.07 }, { &forget, 6.0 }, { &tire, 0.5 } }) *c = share (seconds, fs);
        rate = fs;
        reset();
    }
    void reset() noexcept { level = loudest = held = db = 0.0f; gain.aim (1.0f, true); }
    /** After a cell: `peak` is the loudest of what has gone in. */
    void aim (float peak, float amount) noexcept
    {
        level = peak > level ? peak : level + (peak - level) * fall;
        loudest = std::max (level, loudest - loudest * forget);
        const float below = sd::fastGainToDb (level / std::max (loudest, 1.0e-3f));     // (nothing is loud below -60 dBFS)
        const float x = juce::jlimit (0.0f, 1.0f, (below + 21.0f) / 16.0f), wanted = x * x * (3.0f - 2.0f * x);
        held += (wanted - held) * tire;
        // after a short note it is back in a quarter of a second, after a long one it takes its time
        db += (wanted - db) * (wanted > db ? attack : share (0.2 + 0.16 * (double) held, rate));
        gain.aim (sd::fastDbToGain (-mostDb * juce::jlimit (0.0f, 1.0f, amount) * db), false);
    }
    Ramp gain;
private:
    static float share (double seconds, double fs) noexcept { return (float) (1.0 - std::exp (-kCell / (seconds * fs))); }
    float level = 0.0f, loudest = 0.0f, held = 0.0f, db = 0.0f;
    float attack = 0.0f, fall = 0.0f, forget = 0.0f, tire = 0.0f;
    double rate = 48000.0;
};

class Reverb : public Unit
{
public:
    void prepare (double r) override
    {
        fs = r;
        factor = r < 70000.0 ? 1 : r < 140000.0 ? 2 : r < 280000.0 ? 4 : 8;
        space.prepare (r / factor, kCell / r);
        rates.prepare (r, factor);
        duck.prepare (r);
        reset();
    }
    void reset() noexcept override
    {
        space.reset();
        rates.reset();
        duck.reset();
        for (auto* x : { in[0], in[1], out[0], out[1] }) std::fill (x, x + kCell, 0.0f);
        quiet = 0;
    }
    void sleep() noexcept override { reset(); }
    void aim (const Scene& s, bool jump) noexcept override
    {
        auto goal = [&s] (target::FxT t) { return s.goal[(size_t) t]; };
        Space::Wish w;
        w.kind = s.reverbType;
        w.decay = goal (target::reverbDecay);
        w.size = goal (target::reverbSize) * 0.01f;
        w.predelay = std::max (0.0f, goal (target::reverbPredelay) * 0.001f - (float) (kCell / fs));
        w.tone = goal (target::reverbTone) * 0.01f;
        space.aim (w, jump);
        amount = s.unit (target::reverbDuck);
        mix.aim (s.unit (target::reverbMix), jump);
    }
    void run (float* l, float* r, int at, int n) noexcept override
    {
        std::copy (l, l + n, in[0] + at);
        std::copy (r, r + n, in[1] + at);
        for (int i = 0; i < n; ++i)
        {
            const float dry = mix.dry.at (at + i), wet = mix.wet.at (at + i);
            l[i] = dry * l[i] + wet * out[0][at + i];
            r[i] = dry * r[i] + wet * out[1][at + i];
        }
        if (at + n == kCell) cell();
    }
    int memory() const noexcept override { return quiet > 1 ? 2 * kCell : std::numeric_limits<int>::max(); }

private:
    void cell() noexcept
    {
        duck.aim (std::max (sd::peakOf (in[0], kCell), sd::peakOf (in[1], kCell)), amount);
        if (factor == 1) space.run (in[0], in[1], out[0], out[1], kCell);
        else
        {
            const int n = kCell / factor;
            Double2 x[kCell];
            float a[2][kCell], b[2][kCell];
            toPairs (in[0], in[1], x, kCell);
            Section::run (rates.down, x, kCell);
            for (int i = 0; i < n; ++i) { a[0][i] = (float) sd::first (x[i * factor]); a[1][i] = (float) sd::second (x[i * factor]); }
            space.run (a[0], a[1], b[0], b[1], n);
            std::fill (x, x + kCell, sd::pair (0.0));
            for (int i = 0; i < n; ++i) x[i * factor] = sd::pair ((double) factor) * sd::pair ((double) b[0][i], (double) b[1][i]);
            Section::run (rates.up, x, kCell);
            fromPairs (x, out[0], out[1], kCell);
        }
        for (int i = 0; i < kCell; ++i) { const float g = duck.gain.at (i); out[0][i] *= g; out[1][i] *= g; }
        quiet = space.isSilent() ? quiet + 1 : 0;
    }
    double fs = 48000.0;
    int factor = 1;
    Space space;
    Rates rates;
    Duck duck;
    float in[2][kCell] {}, out[2][kCell] {};
    float amount = 0.0f;
    Mix mix;
    int quiet = 0;                                              // cells since it has fallen silent
};
}

std::unique_ptr<Unit> makeReverb() { return std::make_unique<Reverb>(); }
}
