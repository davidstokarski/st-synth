#include "FxParts.h"

/*  Reverb. */

namespace stsynth::fx
{
namespace
{
/** The shared reverb works on whole cells, so what it gives is one cell late: that much is taken off its pre-delay. */
class Reverb : public Unit
{
public:
    void prepare (double r) override
    {
        fs = r;
        reverb.prepare (r, r < 70000.0 ? 1 : r < 140000.0 ? 2 : 4, kCell);
        fresh = true;
        clearCell();
    }
    void reset() noexcept override
    {
        if (! fresh) reverb.reset();
        fresh = true;
        clearCell();
    }
    void aim (const Scene& s, bool jump) noexcept override
    {
        sd::Reverb::Params p;
        p.type = s.reverbType == (int) ReverbType::halo ? sd::Reverb::Type::hall : s.reverbType == (int) ReverbType::nebula ? sd::Reverb::Type::bloom : (sd::Reverb::Type) s.reverbType;
        p.decaySeconds = s.goal[(size_t) target::reverbDecay];
        p.size = s.goal[(size_t) target::reverbSize] * 0.01f;
        p.predelayMs = std::max (0.0f, s.goal[(size_t) target::reverbPredelay] - (float) (1000.0 * kCell / fs));
        p.tone = s.goal[(size_t) target::reverbTone] * 0.01f;
        p.width = 1.0f;
        p.modulation = 0.4f;
        const std::array<float, 5> wanted { (float) (int) p.type, p.decaySeconds, p.size, p.predelayMs, p.tone };
        if (wanted != given)
        {
            given = wanted;
            reverb.setParams (p);
            stale = jump && fresh;
        }
        mix.aim (s.unit (target::reverbMix), jump);
    }
    void run (float* l, float* r, int at, int n) noexcept override
    {
        if (fresh && stale) reverb.reset();                     // nothing has sounded yet: takes the settings over at once
        fresh = stale = false;
        std::copy (l, l + n, in[0] + at);
        std::copy (r, r + n, in[1] + at);
        for (int i = 0; i < n; ++i)
        {
            const float dry = mix.dry.at (at + i), wet = mix.wet.at (at + i);
            l[i] = dry * l[i] + wet * loudness * out[0][at + i];
            r[i] = dry * r[i] + wet * loudness * out[1][at + i];
        }
        if (at + n < kCell) return;
        reverb.process (in[0], in[1], out[0], out[1], kCell);
        quiet = reverb.isSilent() ? quiet + 1 : 0;
    }
    int memory() const noexcept override { return quiet > 1 ? 2 * kCell : std::numeric_limits<int>::max(); }

private:
    static constexpr float loudness = 0.8f;                     // chords ring up to about 2 dB above themselves, whatever the type
    void clearCell() noexcept
    {
        for (auto* x : { in[0], in[1], out[0], out[1] }) std::fill (x, x + kCell, 0.0f);
        quiet = 0;
    }
    double fs = 48000.0;
    sd::Reverb reverb;
    std::array<float, 5> given {};
    float in[2][kCell] {}, out[2][kCell] {};
    Mix mix;
    int quiet = 0;                                              // cells since it has fallen silent
    bool stale = false, fresh = true;                           // fresh: nothing has gone in since the last reset
};
}

std::unique_ptr<Unit> makeReverb() { return std::make_unique<Reverb>(); }
}
