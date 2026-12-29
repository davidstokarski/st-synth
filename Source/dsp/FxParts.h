#pragma once
#include "Effects.h"

/*  What the eight effects have in common, for Effects.cpp and the Fx*.cpp; the window takes delaySeconds() from here.

    Time runs in cells of 32 samples, counted from the first sample ever, whatever blocks the host sends: settings are read and
    coefficients worked out at the start of a cell, and what they set moves in a straight line to its end. So the sound does not
    depend on the block size. */

namespace stsynth::fx
{
namespace sd = st::dsp;
using sd::Double2;

constexpr int kCell = 32;
constexpr float kQuiet = 1.0e-6f;                               // -120 dBFS: nobody hears it any more

/** What the effects are told at the start of a cell. */
struct Scene
{
    using All = std::array<float, (size_t) target::numFxT>;     // by target::FxT, plain units
    All now {}, goal {};                                        // where the gliding value is at the end of this cell; where it is going
    DriveType driveType = DriveType::tube;
    ChorusType chorusType = ChorusType::ensemble;
    DelayType delayType = DelayType::tape;
    int reverbType = 0;
    bool delaySync = true;
    double delayBeats = 0.75, bpm = 120.0;

    float operator[] (target::FxT t) const noexcept { return now[(size_t) t]; }
    float unit (target::FxT t) const noexcept       { return now[(size_t) t] * 0.01f; }
};

/** One effect. Everything but prepare() runs on the audio thread. */
class Unit
{
public:
    virtual ~Unit() = default;
    virtual void prepare (double sampleRate) = 0;
    /** Forgets the sound, before it is switched on. */
    virtual void reset() noexcept = 0;
    /** Start of a cell. `jump`: nothing sounds yet, take the values over at once. */
    virtual void aim (const Scene&, bool jump) noexcept = 0;
    /** In place: samples at .. at + n - 1 of the cell. */
    virtual void run (float* left, float* right, int at, int n) noexcept = 0;
    /** The same with silence in and nobody listening: only what turns on its own goes on turning. */
    virtual void skip (int) noexcept {}
    /** It has fallen asleep: what the next sound must not hear is to be forgotten. */
    virtual void sleep() noexcept {}
    /** Samples for which a sound can be inside without being heard: it is over when in and out have been quiet for longer. */
    virtual int memory() const noexcept = 0;
};
std::unique_ptr<Unit> makeDrive(), makeChorus(), makePhaser(), makeDelay(), makeReverb(), makeEq(), makeWidth();
std::unique_ptr<Unit> makeComp (std::atomic<float>& gainDb);

/** Seconds the delay takes from one echo to the next. A division that takes longer than kMaxDelay (8 bars below 60 bpm, 4 bars below 30)
    is held there. */
constexpr double kMaxDelay = 32.0;
double delaySeconds (bool sync, double beats, double bpm, double ms) noexcept;

//==============================================================================
/** A value on its way through a cell. */
struct Ramp
{
    float from = 0.0f, to = 0.0f, step = 0.0f;
    void aim (float target, bool jump) noexcept { from = jump ? target : to; to = target; step = (to - from) / (float) kCell; }
    float at (int i) const noexcept { return from + step * (float) (i + 1); }
    bool still() const noexcept     { return juce::exactlyEqual (from, to); }
};

/** Dry and wet as loud together as the dry alone, for a wet sound that has little to do with the dry one sample by sample. */
struct Mix
{
    Ramp dry, wet;
    void aim (float mix, bool jump) noexcept
    {
        const float a = juce::jlimit (0.0f, 1.0f, mix) * juce::MathConstants<float>::halfPi;
        dry.aim (mix >= 1.0f ? 0.0f : std::cos (a), jump);
        wet.aim (mix <= 0.0f ? 0.0f : std::sin (a), jump);
    }
};

/** A biquad for two channels (or two different ones, one per lane) whose coefficients move in a straight line through the cell:
    between two stable filters there are only stable ones. */
struct Section
{
    struct Set
    {
        Double2 b0 = sd::pair (1.0), b1 = sd::pair (0.0), b2 = sd::pair (0.0), a1 = sd::pair (0.0), a2 = sd::pair (0.0);
        static Set both (const sd::BiquadCoeffs& c) noexcept { return { sd::pair (c.b0), sd::pair (c.b1), sd::pair (c.b2), sd::pair (c.a1), sd::pair (c.a2) }; }
        static Set each (const sd::BiquadCoeffs& l, const sd::BiquadCoeffs& r) noexcept
        {
            return { sd::pair (l.b0, r.b0), sd::pair (l.b1, r.b1), sd::pair (l.b2, r.b2), sd::pair (l.a1, r.a1), sd::pair (l.a2, r.a2) };
        }
    };
    Set c, to, step;                                            // now, at the end of the cell, per sample
    Double2 z1 = sd::pair (0.0), z2 = sd::pair (0.0);
    bool moving = false;

    void reset() noexcept { z1 = z2 = sd::pair (0.0); }
    /** Same design as before: call this instead of aim(). */
    void hold() noexcept { c = to; moving = false; }
    void aim (const Set& s, bool jump) noexcept
    {
        c = jump ? s : to;
        to = s;
        moving = ! jump;
        const Double2 k = sd::pair (1.0 / kCell);
        step = { (to.b0 - c.b0) * k, (to.b1 - c.b1) * k, (to.b2 - c.b2) * k, (to.a1 - c.a1) * k, (to.a2 - c.a2) * k };
    }
    Double2 tick (Double2 x) noexcept
    {
        const Double2 y = c.b0 * x + z1;
        z1 = (c.b1 * x + z2) - c.a1 * y;
        z2 = c.b2 * x - c.a2 * y;
        return y;
    }
    void move() noexcept { c.b0 += step.b0; c.b1 += step.b1; c.b2 += step.b2; c.a1 += step.a1; c.a2 += step.a2; }

    /** One after the other, side by side: they wait for each other, not for the whole block. */
    template <size_t N>
    static void run (std::array<Section, N>& sections, Double2* x, int n) noexcept
    {
        auto s = sections;                                      // (so that the compiler keeps them in registers)
        bool any = false;
        for (auto& e : s) any = any || e.moving;
        if (any)
            for (int i = 0; i < n; ++i) for (auto& e : s) { if (e.moving) e.move(); x[i] = e.tick (x[i]); }
        else
            for (int i = 0; i < n; ++i) for (auto& e : s) x[i] = e.tick (x[i]);
        sections = s;
    }
};

inline void toPairs (const float* l, const float* r, Double2* x, int n) noexcept   { for (int i = 0; i < n; ++i) x[i] = sd::pair ((double) l[i], (double) r[i]); }
inline void fromPairs (const Double2* x, float* l, float* r, int n) noexcept       { for (int i = 0; i < n; ++i) { l[i] = (float) sd::first (x[i]); r[i] = (float) sd::second (x[i]); } }

//==============================================================================
/** Values between two samples: a windowed sinc over eight of them, flat within 0.04 dB to 14 kHz at 48 kHz. On a sample it is that sample. */
struct Between
{
    static constexpr int taps = 8, places = 256, before = 3;     // before: how many of the eight come earlier than the sample itself
    std::array<float, (size_t) ((places + 1) * taps)> table {};
    Between() noexcept
    {
        auto bessel = [] (double x) { double s = 1.0, t = 1.0; for (int k = 1; k < 30; ++k) { t *= x * x / (4.0 * k * k); s += t; } return s; };
        for (int p = 0; p <= places; ++p)
        {
            double c[taps], total = 0.0;
            for (int k = 0; k < taps; ++k)
            {
                const double x = (double) (k - before) - (double) p / places, w = x / (0.5 * taps);
                const double sinc = std::abs (x) < 1.0e-9 ? 1.0 : (p == 0 || p == places) ? 0.0 : std::sin (sd::kPi * x) / (sd::kPi * x);
                total += c[k] = sinc * bessel (5.0 * std::sqrt (std::max (0.0, 1.0 - w * w)));
            }
            for (int k = 0; k < taps; ++k) table[(size_t) (p * taps + k)] = (float) (c[k] / total);
        }
    }
    static const Between& get() noexcept { static const Between b; return b; }
    /** The weights for `fraction` (0..1) of the way from a sample to the next. */
    void weights (float fraction, sd::Float4& a, sd::Float4& b) const noexcept
    {
        const float p = fraction * (float) places;
        const int i = std::min ((int) p, places - 1);
        const sd::Float4 f = sd::four (p - (float) i);
        const float* t = table.data() + i * taps;
        a = sd::load4 (t);      a = a + f * (sd::load4 (t + 8) - a);
        b = sd::load4 (t + 4);  b = b + f * (sd::load4 (t + 12) - b);
    }
};

/** One channel of a delay line that can be read between its samples. The first few samples are kept once more behind the end. */
class Line
{
public:
    void prepare (int longest)
    {
        size = 1;
        while (size < longest + 2 * kCell + Between::taps) size <<= 1;
        data.assign ((size_t) (size + Between::taps), 0.0f);
        clear();
    }
    /** What was written before counts as silence from now on. */
    void clear() noexcept
    {
        std::fill (data.begin(), data.begin() + Between::taps, 0.0f);
        std::fill (data.end() - Between::taps, data.end(), 0.0f);
        written = Between::taps;
    }
    void write (const float* x, int n) noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            const int p = (int) ((written + i) & (size - 1));
            data[(size_t) p] = x[i];
            if (p < Between::taps) data[(size_t) (size + p)] = x[i];
        }
        written += n;
    }
    /** Eight samples around the one at `position` (counted like getWritten()), or null where there was nothing yet. */
    const float* around (std::int64_t position) const noexcept
    {
        const auto p = position - Between::before;
        return p < 0 ? nullptr : data.data() + (p & (size - 1));
    }
    std::int64_t getWritten() const noexcept { return written; }
private:
    std::vector<float> data;
    std::int64_t written = 0;
    int size = 1;
};

} // namespace stsynth::fx
