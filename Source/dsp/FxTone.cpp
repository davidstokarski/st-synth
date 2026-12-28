#include "FxParts.h"

/*  EQ, compressor and width. */

namespace stsynth::fx
{
namespace
{
/** The three bands as the ear knows them from analogue gear, up to the top at any sample rate. */
struct Bands
{
    std::array<sd::BiquadCoeffs, 3> c;
    std::array<std::array<float, 3>, 3> key {};                 // gain, frequency, Q they were made for
    double rate = 0.0;
    /** Works out what has changed; bit k set: band k has. */
    int aim (float lowGain, float lowHz, float midGain, float midHz, float midQ, float highGain, float highHz, double fs) noexcept
    {
        const std::array<std::array<float, 3>, 3> wanted { { { lowGain, lowHz, 0.7071f }, { midGain, midHz, midQ }, { highGain, highHz, 0.7071f } } };
        static constexpr sd::EqShape shapes[] = { sd::EqShape::lowShelf, sd::EqShape::bell, sd::EqShape::highShelf };
        int changed = 0;
        const bool all = ! juce::exactlyEqual (rate, fs);
        rate = fs;
        for (size_t k = 0; k < 3; ++k)
        {
            if (! all && wanted[k] == key[k]) continue;
            key[k] = wanted[k];
            sd::EqBandSpec s;
            s.shape = shapes[k];
            s.gainDb = juce::jlimit (-24.0, 24.0, (double) wanted[k][0]);
            s.freq = juce::jlimit (10.0, 22000.0, (double) wanted[k][1]);
            s.q = juce::jlimit (0.1, 20.0, (double) wanted[k][2]);
            c[k] = std::abs (s.gainDb) < 1.0e-3 ? sd::BiquadCoeffs() : sd::eq::designDigital (s, fs).sections[0];
            changed |= 1 << k;
        }
        return changed;
    }
};

class Eq : public Unit
{
public:
    void prepare (double r) override { fs = r; reset(); }
    void reset() noexcept override { for (auto& s : sections) s.reset(); }
    void aim (const Scene& s, bool jump) noexcept override
    {
        const int changed = bands.aim (s[target::eqLowGain], s[target::eqLowFreq], s[target::eqMidGain], s[target::eqMidFreq], s[target::eqMidQ],
                                       s[target::eqHighGain], s[target::eqHighFreq], fs);
        for (size_t k = 0; k < 3; ++k)
            if (jump || (changed & (1 << k)) != 0) sections[k].aim (Section::Set::both (bands.c[k]), jump);
            else sections[k].hold();
    }
    void run (float* l, float* r, int, int n) noexcept override
    {
        Double2 x[kCell];
        toPairs (l, r, x, n);
        Section::run (sections, x, n);
        fromPairs (x, l, r, n);
    }
    int memory() const noexcept override { return (int) (0.05 * fs); }
private:
    double fs = 48000.0;
    Bands bands;
    std::array<Section, 3> sections;
};

//==============================================================================
/** One knob: it pulls the threshold down, the ratio up and the level back to where it was, for a chord at -15 dBFS. Both sides
    move together. What has been held down for long comes back slower, so that it breathes instead of pumping. */
class Comp : public Unit
{
public:
    explicit Comp (std::atomic<float>& shown) : gainDb (shown) {}
    void prepare (double r) override
    {
        fs = r;
        const double cell = kCell / r;
        longRate = (float) (1.0 - std::exp (-cell / 0.6));
        reset();
    }
    void reset() noexcept override { power = reduction = held = 0.0f; gainDb.store (0.0f, std::memory_order_relaxed); }
    void aim (const Scene& s, bool jump) noexcept override
    {
        const float a = juce::jlimit (0.0f, 1.0f, s.unit (target::compAmount));
        threshold = -8.0f - 19.0f * a;
        slope = 1.0f - 1.0f / (1.0f + 6.5f * std::pow (a, 1.4f));
        knee = 14.0f - 6.0f * a;
        makeup.aim (over (reference), jump);
        const float attack = juce::jlimit (0.05f, 500.0f, s[target::compAttack]), release = juce::jlimit (1.0f, 5000.0f, s[target::compRelease]);
        if (jump || ! juce::exactlyEqual (attack, lastAttack) || ! juce::exactlyEqual (release, lastRelease))
        {
            attackShare = sd::onePoleCoeff (attack, fs);
            releaseShare = sd::onePoleCoeff (release, fs);
            powerShare = sd::onePoleCoeff (juce::jlimit (0.05f, 4.0f, 0.3f * attack), fs);
            lastAttack = attack;
            lastRelease = release;
        }
        held += (reduction - held) * longRate;
        mix.aim (juce::jlimit (0.0f, 1.0f, s.unit (target::compMix)), jump);
        gainDb.store (-reduction, std::memory_order_relaxed);
    }
    void run (float* l, float* r, int at, int n) noexcept override
    {
        float x[kCell];
        for (int i = 0; i < n; ++i) x[i] = std::max (l[i] * l[i], r[i] * r[i]);
        float p = power;
        for (int i = 0; i < n; ++i) { p += (x[i] - p) * powerShare; x[i] = p; }
        power = p;
        // a sine reads as its peak
        for (int i = 0; i < n; ++i) x[i] = over (0.5f * sd::quickGainToDb (2.0f * x[i] + 1.0e-12f));
        float now = reduction;
        const float floor = 0.35f * held;
        for (int i = 0; i < n; ++i)
        {
            const float goal = x[i];
            now += goal > now ? (goal - now) * attackShare : (std::max (goal, std::min (now, floor)) - now) * releaseShare;
            x[i] = now;
        }
        reduction = now;
        for (int i = 0; i < n; ++i)
        {
            const float g = 1.0f + mix.at (at + i) * (sd::quickDbToGain (makeup.at (at + i) - x[i]) - 1.0f);
            l[i] *= g;
            r[i] *= g;
        }
    }
    void skip (int n) noexcept override { const float left = 1.0f - std::min (1.0f, 0.5f * releaseShare * (float) n); reduction *= left; held *= left; }
    int memory() const noexcept override { return (int) ((0.05 + 0.006 * lastRelease) * fs); }

private:
    static constexpr float reference = -11.4f;       // as this detector reads that chord
    /** How many dB have to go at this level. */
    float over (float db) const noexcept
    {
        const float t = std::min (std::max (db - threshold + 0.5f * knee, 0.0f), knee);
        return slope * (t * t / (2.0f * knee) + std::max (db - threshold - 0.5f * knee, 0.0f));
    }
    std::atomic<float>& gainDb;
    double fs = 48000.0;
    float threshold = -8.0f, slope = 0.0f, knee = 14.0f, attackShare = 0.01f, releaseShare = 0.001f, powerShare = 0.01f, longRate = 0.001f;
    float lastAttack = 0.0f, lastRelease = 100.0f;
    float power = 0.0f, reduction = 0.0f, held = 0.0f;          // reduction: dB, above 0; held: its average over a longer time
    Ramp makeup, mix;
};

//==============================================================================
/** The sides louder or softer, and none of them below a frequency (24 dB per octave). The middle turns its phase just as the sides'
    filter does, so that both stay together: at 100 % everything above that frequency is where and as loud as it was. */
class Width : public Unit
{
public:
    void prepare (double r) override { fs = r; reset(); }
    void reset() noexcept override { for (auto& s : sections) s.reset(); }
    void aim (const Scene& s, bool jump) noexcept override
    {
        const float hz = juce::jlimit (10.0f, 1000.0f, s[target::widthMono]);
        if (jump || ! juce::exactlyEqual (hz, lastHz))
        {
            const auto high = sd::BiquadCoeffs::design (sd::BiquadType::highPass, fs, hz, 0.70710678118654752);
            const auto turned = sd::BiquadCoeffs::design (sd::BiquadType::allPass, fs, hz, 0.70710678118654752);
            sections[0].aim (Section::Set::each (turned, high), jump);
            sections[1].aim (Section::Set::each ({}, high), jump);
        }
        else for (auto& x : sections) x.hold();
        lastHz = hz;
        width.aim (juce::jlimit (0.0f, 2.0f, s.unit (target::widthWidth)), jump);
    }
    void run (float* l, float* r, int at, int n) noexcept override
    {
        Double2 x[kCell];
        for (int i = 0; i < n; ++i) x[i] = sd::pair (0.5 * ((double) l[i] + (double) r[i]), 0.5 * ((double) l[i] - (double) r[i]));
        Section::run (sections, x, n);
        for (int i = 0; i < n; ++i)
        {
            const double m = sd::first (x[i]), side = sd::second (x[i]) * (double) width.at (at + i);
            l[i] = (float) (m + side);
            r[i] = (float) (m - side);
        }
    }
    int memory() const noexcept override { return (int) (0.05 * fs); }
private:
    double fs = 48000.0;
    float lastHz = 0.0f;
    Ramp width;
    std::array<Section, 2> sections;
};
}

std::unique_ptr<Unit> makeEq()    { return std::make_unique<Eq>(); }
std::unique_ptr<Unit> makeWidth() { return std::make_unique<Width>(); }
std::unique_ptr<Unit> makeComp (std::atomic<float>& gainDb) { return std::make_unique<Comp> (gainDb); }
}

float stsynth::Effects::eqResponseDb (const Values& v, float hz, double fs) noexcept
{
    using namespace target;
    static thread_local fx::Bands bands;                        // a curve asks a few hundred times for the same settings
    auto at = [&v] (FxT t) { return v[(size_t) target::fx (t)]; };
    bands.aim (at (eqLowGain), at (eqLowFreq), at (eqMidGain), at (eqMidFreq), at (eqMidQ), at (eqHighGain), at (eqHighFreq), fs);
    double m = 1.0;
    for (auto& c : bands.c) m *= c.magnitude (std::min ((double) hz, 0.4999 * fs), fs);
    return (float) (20.0 * std::log10 (std::max (1.0e-6, m)));
}
