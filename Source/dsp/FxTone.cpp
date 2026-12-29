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

/** The three bands as drawn, and silk: once the highs of a boosted top stand dense and steady against the mids, its shelf gives way by a
    few dB, and comes back as they thin out. What is flat or cut, soft, or over in a moment is as drawn. */
class Eq : public Unit
{
public:
    void prepare (double r) override
    {
        fs = r;
        const double cell = kCell / r;
        airShare = (float) (1.0 - std::exp (-cell / 0.1));
        midShare = (float) (1.0 - std::exp (-cell / 0.15));
        airBand[0].aim (Section::Set::both (sd::BiquadCoeffs::design (sd::BiquadType::bandPass, fs, 8400.0, 0.9)), true);
        midBand[0].aim (Section::Set::both (sd::BiquadCoeffs::design (sd::BiquadType::bandPass, fs, 800.0, 0.4)), true);
        reset();
    }
    void reset() noexcept override
    {
        for (auto& s : lower) s.reset();
        shelf[0].reset();
        forget();
        give.aim (0.0f, true);
    }
    void aim (const Scene& s, bool jump) noexcept override
    {
        const int changed = bands.aim (s[target::eqLowGain], s[target::eqLowFreq], s[target::eqMidGain], s[target::eqMidFreq], s[target::eqMidQ],
                                       s[target::eqHighGain], s[target::eqHighFreq], fs);
        for (size_t k = 0; k < 3; ++k)
        {
            auto& section = k < 2 ? lower[k] : shelf[0];
            if (jump || (changed & (1 << k)) != 0) section.aim (Section::Set::both (bands.c[k]), jump);
            else section.hold();
        }
        const float boost = juce::jlimit (0.0f, 24.0f, s[target::eqHighGain]);
        const bool listens = boost > 0.1f;
        if (listening && ! listens) forget();
        listening = listens;
        give.aim (listening ? share (boost) : 0.0f, jump);
    }
    void run (float* l, float* r, int at, int n) noexcept override
    {
        Double2 x[kCell];
        toPairs (l, r, x, n);
        Section::run (lower, x, n);
        if (! listening && give.still() && give.to <= 0.0f) Section::run (shelf, x, n);
        else
        {
            Double2 y[kCell], high[kCell], low[kCell];
            std::copy (x, x + n, y);
            Section::run (shelf, y, n);
            std::copy (y, y + n, high);
            std::copy (y, y + n, low);
            Section::run (airBand, high, n);
            Section::run (midBand, low, n);
            Double2 a = sd::pair (0.0), m = a;
            for (int i = 0; i < n; ++i) { a += high[i] * high[i]; m += low[i] * low[i]; }
            airSum += (float) (sd::first (a) + sd::second (a));
            midSum += (float) (sd::first (m) + sd::second (m));
            for (int i = 0; i < n; ++i) x[i] = y[i] - sd::pair ((double) give.at (at + i)) * (y[i] - x[i]);
        }
        fromPairs (x, l, r, n);
    }
    int memory() const noexcept override { return (int) (0.05 * fs); }
private:
    void forget() noexcept { airBand[0].reset(); midBand[0].reset(); air = mid = airSum = midSum = 0.0f; }
    /** How much of what the shelf adds has to go: with the same poles, what is left is a shelf again, only lower. */
    float share (float boost) noexcept
    {
        // the average height of the highs, but the power of the mids: a tick that is over at once is all power and hardly any average
        air += (std::sqrt (airSum / (float) (2 * kCell)) - air) * airShare;
        mid += (midSum / (float) (2 * kCell) - mid) * midShare;
        airSum = midSum = 0.0f;
        const float a = sd::quickGainToDb (air, -120.0f), m = 0.5f * sd::quickGainToDb (mid, -240.0f);
        const float over = a - std::max (m - 17.0f, -54.0f) + 0.5f * bend;
        const float t = juce::jlimit (0.0f, bend, over), wanted = 0.55f * (t * t / (2.0f * bend) + std::max (over - bend, 0.0f));
        const float most = std::min (5.0f, 0.5f * boost), db = most * wanted / (most + wanted);
        const float top = sd::quickDbToGain (boost);
        return top * (1.0f - sd::quickDbToGain (-db)) / (top - 1.0f);
    }
    static constexpr float bend = 8.0f;
    double fs = 48000.0;
    Bands bands;
    std::array<Section, 2> lower;
    std::array<Section, 1> shelf, airBand, midBand;
    Ramp give;
    bool listening = false;
    float airShare = 0.01f, midShare = 0.01f, air = 0.0f, mid = 0.0f, airSum = 0.0f, midSum = 0.0f;     // the sums: powers of this cell so far
};

//==============================================================================
/** Two signals a quarter turn apart (within 3 degrees from 25 Hz to 5 kHz) for each side: their squares together are the envelope itself,
    without the ripple at twice the frequency that lets a fast compressor crackle on a bass note. The bass counts less in it, 5 dB at
    50 Hz: it is held down with the rest, but hardly holds the rest down. */
class Envelope
{
public:
    void prepare (double fs) noexcept
    {
        static constexpr double one[] = { 14.82, 202.46, 1933.3 }, other[] = { 64.66, 617.39, 8435.24 };
        auto turn = [fs] (double hz) { const double t = std::tan (sd::kPi * std::min (hz, 0.45 * fs) / fs); return (float) ((t - 1.0) / (t + 1.0)); };
        for (size_t k = 0; k < turns.size(); ++k) { const float a = turn (one[k]), b = turn (other[k]); const float c[] = { a, a, b, b }; turns[k] = sd::load4 (c); }
        const double low = std::tan (sd::kPi * 35.0 / fs), high = std::tan (sd::kPi * 95.0 / fs);
        in = (float) ((1.0 + low) / (1.0 + high));
        before = (float) ((low - 1.0) / (1.0 + high));
        back = (float) ((high - 1.0) / (1.0 + high));
        reset();
    }
    void reset() noexcept { for (auto& z : state) z = sd::four (0.0f); cut = whole = kept = sd::four (0.0f); }
    /** Squares of the louder side's envelope. The turns come late for a beginning, by half a
        millisecond: until then the sound itself counts. */
    void run (const float* l, const float* r, float* power, int n) noexcept
    {
        auto z = state;
        const auto t = turns;
        sd::Float4 c = cut;
        const sd::Float4 b0 = sd::four (in), b1 = sd::four (before), a1 = sd::four (back);
        sd::Float4 xx = whole, yy = kept;
        for (int i = 0; i < n; ++i)
        {
            const float both[] = { l[i], r[i], l[i], r[i] };
            const sd::Float4 x = sd::load4 (both);
            sd::Float4 y = b0 * x + c;
            c = b1 * x - a1 * y;
            xx += x * x;
            const sd::Float4 now = y * y;
            yy += now;
            for (size_t k = 0; k < t.size(); ++k) { const sd::Float4 q = t[k] * y + z[k]; z[k] = y - t[k] * q; y = q; }
            y = y * y;
            y = sd::larger (now, y + sd::swapHalves (y));
            power[i] = std::max (sd::lane (y, 0), sd::lane (y, 1));
        }
        state = z;
        cut = c;
        whole = xx;
        kept = yy;
    }
    /** How much of the sound since the last call was bass: 0 .. 1. */
    float bass() noexcept
    {
        const float x = sd::sum (whole), y = sd::sum (kept);
        whole = kept = sd::four (0.0f);
        return x > 1.0e-9f ? std::max (0.0f, 1.0f - y / x) : 0.0f;
    }
private:
    std::array<sd::Float4, 3> turns {}, state {};
    sd::Float4 cut {}, whole {}, kept {};
    float in = 1.0f, before = 0.0f, back = 0.0f;
};

/** One knob: it pulls the threshold down, the ratio up and the level back to where it was, for a chord at -15 dBFS. Both sides
    move together. It lets go in two stages, quickly after a peak, slowly after a dense passage, and never between two swings of a bass
    note. While it holds, its transformer adds second and third partials of the low mids, and nothing above them. */
class Comp : public Unit
{
public:
    explicit Comp (std::atomic<float>& shown) : gainDb (shown) {}
    void prepare (double r) override
    {
        fs = r;
        const double cell = kCell / r;
        heldRise = (float) (1.0 - std::exp (-cell / 0.4));
        heldFall = (float) (1.0 - std::exp (-cell / 0.9));
        bassShare = (float) (1.0 - std::exp (-cell / 0.03));
        envelope.prepare (r);
        core[0].aim (Section::Set::both (sd::BiquadCoeffs::design (sd::BiquadType::lowPass, fs, 520.0, 0.6)), true);
        ring[0].aim (Section::Set::both (sd::BiquadCoeffs::design (sd::BiquadType::highPass, fs, 45.0, 0.6)), true);
        ring[1].aim (Section::Set::both (sd::BiquadCoeffs::design (sd::BiquadType::lowPass, fs, 1500.0, 0.6)), true);
        reset();
    }
    void reset() noexcept override
    {
        power = reduction = held = bass = 0.0f;
        waits = 0;
        envelope.reset();
        core[0].reset();
        for (auto& s : ring) s.reset();
        gainDb.store (0.0f, std::memory_order_relaxed);
    }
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
            releaseShare = sd::onePoleCoeff (0.8f * release, fs);
            powerShare = sd::onePoleCoeff (juce::jlimit (0.05f, 4.0f, 0.3f * attack), fs);
            patience = std::min (12.0f, 3.0f + 0.05f * release);
            hurry = 0.06f * juce::jlimit (0.0f, 1.0f, 0.25f * (5.0f - attack));
            lastAttack = attack;
            lastRelease = release;
        }
        held += (reduction - held) * (reduction > held ? heldRise : heldFall);
        bass += (envelope.bass() - bass) * bassShare;
        waitsFor = (int) (0.001 * fs * (double) std::max (patience, std::min (30.0f, 90.0f * bass)));
        const float m = juce::jlimit (0.0f, 1.0f, s.unit (target::compMix));
        mix.aim (m, jump);
        colour.aim (m * std::min (1.0f, 0.1f * reduction), jump);
        gainDb.store (-reduction, std::memory_order_relaxed);
    }
    void run (float* l, float* r, int at, int n) noexcept override
    {
        float x[kCell];
        envelope.run (l, r, x, n);
        float p = power;
        for (int i = 0; i < n; ++i) { p += (x[i] - p) * powerShare; x[i] = p; }
        power = p;
        for (int i = 0; i < n; ++i) x[i] = over (0.5f * sd::quickGainToDb (x[i] + 1.0e-12f));
        float now = reduction;
        int wait = waits;
        const float floor = 0.45f * held;
        for (int i = 0; i < n; ++i)
        {
            const float goal = x[i];
            if (goal > now - 0.25f) wait = waitsFor;
            if (goal > now) now += (goal - now) * std::min (1.0f, attackShare * (1.0f + hurry * (goal - now)));
            else if (wait > 0) --wait;
            else now += (std::max (goal, std::min (now, floor)) - now) * releaseShare;
            x[i] = now;
        }
        reduction = now;
        waits = wait;
        for (int i = 0; i < n; ++i)
        {
            const float g = 1.0f + mix.at (at + i) * (sd::quickDbToGain (makeup.at (at + i) - x[i]) - 1.0f);
            l[i] *= g;
            r[i] *= g;
        }
        if (colour.from > 0.0f || colour.to > 0.0f) addColour (l, r, at, n);
    }
    void sleep() noexcept override { reduction = held = 0.0f; gainDb.store (0.0f, std::memory_order_relaxed); }
    int memory() const noexcept override { return (int) ((0.05 + 0.006 * lastRelease) * fs); }

private:
    static constexpr float reference = -11.0f;       // as this detector reads that chord
    /** How many dB have to go at this level. */
    float over (float db) const noexcept
    {
        const float t = std::min (std::max (db - threshold + 0.5f * knee, 0.0f), knee);
        return slope * (t * t / (2.0f * knee) + std::max (db - threshold - 0.5f * knee, 0.0f));
    }
    /** The iron: hardly there at -20 dBFS, a few per cent when it is driven. Its curve works on a band that ends at 520 Hz, and what comes of
        it ends at 1.5 kHz, so there is nothing to fold back. */
    void addColour (float* l, float* r, int at, int n) noexcept
    {
        Double2 x[kCell];
        toPairs (l, r, x, n);
        Section::run (core, x, n);
        for (int i = 0; i < n; ++i)
        {
            const float a = sd::quickTanh ((float) sd::first (x[i])), b = sd::quickTanh ((float) sd::second (x[i])), g = colour.at (at + i);
            x[i] = sd::pair ((double) (g * a * a * (0.10f - 0.35f * a)), (double) (g * b * b * (0.10f - 0.35f * b)));
        }
        Section::run (ring, x, n);
        for (int i = 0; i < n; ++i) { l[i] += (float) sd::first (x[i]); r[i] += (float) sd::second (x[i]); }
    }
    std::atomic<float>& gainDb;
    double fs = 48000.0;
    float threshold = -8.0f, slope = 0.0f, knee = 14.0f, attackShare = 0.01f, releaseShare = 0.001f, powerShare = 0.01f, heldRise = 0.001f, heldFall = 0.001f;
    float lastAttack = 0.0f, lastRelease = 100.0f;
    float power = 0.0f, reduction = 0.0f, held = 0.0f;          // reduction: dB, above 0; held: its average over a longer time
    float hurry = 0.0f;                                         // a fast attack is faster still where much is to be held, a slow one is not
    float patience = 3.0f, bass = 0.0f, bassShare = 0.01f;      // ms it stays where it is before it lets go; a bass note's swing is longer
    int waitsFor = 0, waits = 0;                                // the same in samples, and what is left of them
    Envelope envelope;
    std::array<Section, 1> core;
    std::array<Section, 2> ring;
    Ramp makeup, mix, colour;
};

//==============================================================================
/** Sides made out of the middle: one side gets what the other gives, a little of every partial, so that together they are still the middle.
    Above 300 Hz (and what else is kept mono), most of it up to 6 kHz. Its turns lie an octave apart and are over within 4 ms, so a transient stays one; they
    wander slowly, each on its own. What is still in step with the middle is taken out again: a sound of many partials has them left and
    right, but one that is hardly more than a sine would step to one side with this note and to the other with the next. */
class Bloom
{
public:
    void prepare (double sampleRate) noexcept
    {
        fs = sampleRate;
        rate = kCell / fs;
        share = 1.0 - std::exp (-kCell / (0.06 * fs));
        for (size_t k = 0; k < numTurns; ++k) places[k] = std::tan (sd::kPi * std::min (420.0 * std::exp2 ((double) k), 0.45 * fs) / fs);
        top = sd::BiquadCoeffs::design (sd::BiquadType::highShelf, fs, std::min (6000.0, 0.45 * fs), 0.6, -7.0);
        lastCorner = 0.0;
        begin();
    }
    /** From the very beginning, the wandering too. */
    void begin() noexcept
    {
        for (size_t k = 0; k < numTurns; ++k) phases[k] = 0.37 * (double) k;
        reset();
    }
    void reset() noexcept
    {
        for (auto& z : state) z = {};
        for (auto& s : low) s.reset();
        sums = heard = {};
        inStep.aim (0.0f, true);
    }
    /** The middle above the bass, its power in the cell that is over. */
    float power() const noexcept { return (float) (sums.plain / kCell); }
    void aim (double mono, bool jump) noexcept
    {
        const double corner = std::max (320.0, 1.25 * mono);
        if (jump || ! juce::exactlyEqual (corner, lastCorner))
        {
            auto high = [&] (double hz, double q) { return sd::BiquadCoeffs::design (sd::BiquadType::highPass, fs, hz, q); };
            low[0].aim (Section::Set::each (high (corner, 0.6), high (0.69 * corner, 0.7)), jump);
            low[1].aim (Section::Set::each (high (corner, 1.1), {}), jump);
        }
        else for (auto& s : low) s.hold();
        lastCorner = corner;
        for (size_t k = 0; k < numTurns; ++k)
        {
            phases[k] += rate * (0.061 + 0.017 * (double) k);
            if (phases[k] > 1000.0) phases[k] -= 1000.0;
            const double t = places[k] * (1.0 + 0.08 * sd::quickSine (phases[k]) + 0.05 * sd::quickSine (1.618 * phases[k])), tt = t * t, norm = 1.0 / (1.0 + t + tt);
            const Turn next { (1.0 - t + tt) * norm, 2.0 * (tt - 1.0) * norm };
            now[k] = jump ? next : to[k];
            to[k] = next;
        }
        heard.turned += (sums.turned - heard.turned) * share;
        heard.straight += (sums.straight - heard.straight) * share;
        heard.whole += (sums.whole - heard.whole) * share;
        heard.plain += (sums.plain - heard.plain) * share;
        sums = {};
        const double size = heard.straight * heard.straight + 0.05 * heard.whole * heard.plain;
        inStep.aim (size > 1.0e-20 ? (float) juce::jlimit (-1.0, 1.0, heard.turned * heard.straight / size) : 0.0f, jump);
    }
    /** x: the middle; y: what one side gets and the other gives. */
    void run (const double* x, double* y, int at, int n) noexcept
    {
        Double2 both[kCell];
        for (int i = 0; i < n; ++i) both[i] = sd::pair (x[i]);
        Section::run (low, both, n);
        auto z = state;
        Sums s = sums;
        std::array<Turn, numTurns> c, step;
        for (size_t k = 0; k < numTurns; ++k)
        {
            step[k] = { (to[k].a - now[k].a) / kCell, (to[k].b - now[k].b) / kCell };
            c[k] = { now[k].a + step[k].a * at, now[k].b + step[k].b * at };
        }
        for (int i = 0; i < n; ++i)
        {
            const double in = sd::first (both[i]), plain = sd::second (both[i]);
            double v = top.b0 * in + z[numTurns].a;
            z[numTurns].a = (top.b1 * in + z[numTurns].b) - top.a1 * v;
            z[numTurns].b = top.b2 * in - top.a2 * v;
            for (size_t k = 0; k < numTurns; ++k)
            {
                c[k].a += step[k].a;
                c[k].b += step[k].b;
                auto& m = z[k];
                const double out = c[k].a * v + m.a;
                m.a = (v - out) * c[k].b + m.b;
                m.b = v - c[k].a * out;
                v = out;
            }
            s.turned += x[i] * v;
            s.straight += x[i] * plain;
            s.whole += x[i] * x[i];
            s.plain += plain * plain;
            y[i] = v - (double) inStep.at (at + i) * plain;
        }
        state = z;
        sums = s;
    }
private:
    static constexpr size_t numTurns = 5;
    struct Turn { double a = 0.0, b = 0.0; };                   // an all-pass (a + b z + zz) / (1 + b z + a zz); or two states
    /** The middle times the turned one, and times itself without the bass; the squares of the middle, with and without it. */
    struct Sums { double turned = 0.0, straight = 0.0, whole = 0.0, plain = 0.0; };
    std::array<Turn, numTurns> now {}, to {};
    std::array<Section, 2> low;                                 // the edge of what is turned; beside it that of the middle it is compared with
    sd::BiquadCoeffs top;
    std::array<Turn, numTurns + 1> state {};                    // the last: of the top's shelf
    std::array<double, numTurns> places {}, phases {};
    Sums sums, heard;                                           // of this cell so far; over 60 ms
    Ramp inStep;
    double fs = 48000.0, rate = 0.0, share = 0.01, lastCorner = 0.0;
};

/** The sides louder or softer, and none of them below a frequency (24 dB per octave). The middle turns its phase just as the sides'
    filter does, so that both stay together: at 100 % everything above that frequency is where and as loud as it was. Above 100 % the
    middle blooms into sides of its own, less where there are enough of them already, and after the beginning of a note. */
class Width : public Unit
{
public:
    void prepare (double r) override
    {
        fs = r;
        auto share = [r] (double seconds) { return (float) (1.0 - std::exp (-kCell / (r * seconds))); };
        quick = share (0.005);
        slow = share (0.12);
        closing = share (0.002);
        opening = share (0.05);
        bloom.prepare (r);
        reset();
    }
    void reset() noexcept override
    {
        for (auto& s : sections) s.reset();
        bloom.begin();
        blooms = false;
        extra.aim (0.0f, true);
    }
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
        const float w = juce::jlimit (0.0f, 2.0f, s.unit (target::widthWidth));
        width.aim (w, jump);

        const bool wanted = w > 1.0f;
        if (wanted && ! blooms)
        {
            bloom.reset();
            midNow = midLong = sideLong = sideSum = 0.0f;
            open = least;
        }
        extra.aim (wanted ? amount (w) : 0.0f, ! blooms && ! wanted);
        if (wanted || extra.from > 0.0f) bloom.aim ((double) hz, ! blooms);
        blooms = wanted || extra.from > 0.0f;
    }
    void run (float* l, float* r, int at, int n) noexcept override
    {
        Double2 x[kCell];
        for (int i = 0; i < n; ++i) x[i] = sd::pair (0.5 * ((double) l[i] + (double) r[i]), 0.5 * ((double) l[i] - (double) r[i]));
        Section::run (sections, x, n);
        double more[kCell] {};
        if (blooms)
        {
            double m[kCell], sum = 0.0;
            for (int i = 0; i < n; ++i) { m[i] = sd::first (x[i]); sum += sd::second (x[i]) * sd::second (x[i]); }
            bloom.run (m, more, at, n);
            sideSum += (float) sum;
            for (int i = 0; i < n; ++i) more[i] *= (double) extra.at (at + i);
        }
        for (int i = 0; i < n; ++i)
        {
            const double m = sd::first (x[i]), side = sd::second (x[i]) * (double) width.at (at + i) + more[i];
            l[i] = (float) (m + side);
            r[i] = (float) (m - side);
        }
    }
    int memory() const noexcept override { return (int) (0.05 * fs); }
private:
    /** How much of the middle goes into the sides. */
    float amount (float w) noexcept
    {
        const float mid = bloom.power(), side = sideSum / kCell;
        sideSum = 0.0f;
        midNow += (mid - midNow) * quick;
        const float onset = midNow < 1.0e-9f ? 1.0f : juce::jlimit (0.0f, 1.0f, (midNow - 4.0f * midLong) / (4.0f * midLong + 1.0e-9f));      // (a rest: before one)
        midLong += (mid - midLong) * slow;
        sideLong += (side - sideLong) * slow;
        const float goal = 1.0f - (1.0f - least) * onset;
        open += (goal - open) * (goal < open ? closing : opening);
        const float there = w * w * sideLong / (midLong + 1.0e-9f), left = 2.0f - w;
        return 0.62f * (1.0f - left * std::sqrt (left)) * open / (1.0f + 2.5f * there);
    }
    static constexpr float least = 0.3f;                        // of it at the beginning of a note
    double fs = 48000.0;
    float lastHz = 0.0f;
    Ramp width, extra;
    std::array<Section, 2> sections;
    Bloom bloom;
    bool blooms = false;
    float quick = 0.1f, slow = 0.01f, closing = 0.3f, opening = 0.01f, open = least;
    float midNow = 0.0f, midLong = 0.0f, sideLong = 0.0f, sideSum = 0.0f;         // powers; the sum: of this cell so far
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
