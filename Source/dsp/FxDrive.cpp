#include "FxParts.h"

/*  Drive: seven pieces of gear that run out of room, as loud with much of it as with little.

    None of them is one curve over everything. The sound is taken apart into the lows, the voices above them and the air above those, and
    each part gives way in its own manner: the lows on their own, so that a bass does not tear at a chord; the voices through the curve
    that gives a type its name, resting off its middle the more the louder it is; the air is held back by its level instead of being
    bent, so that highs get softer and never turn into fizz. What a curve adds is dulled on its own (guard), and everything leaves through
    an output with a top of its own (roof). The parts add up to the sound that came in for as long as none of them gives way, so half dry
    and half driven is no comb.

        dry - emphasis -+- lows (what the voices leave) + what the low curve adds ------------ wait -+- de-emphasis - body - rail - wet
                        |                                                                            |
                        `- voices - up -+- low-pass - curve - guard -+- roof - down - clear of lows -'
                                        `- the rest: air, held back -'                                                                  */

namespace stsynth::fx
{
namespace
{
using sd::analog::Bend;
using sd::analog::Curve;
constexpr int kNumDrives = 7;
constexpr float kFoldLean = 0.18f;                              // off the middle, so that a folded sound has even partials, too

/** A setting that goes with the amount: `none` at 0 %, `more` on top of it at 100 %. */
struct Span
{
    float none, more;
    float at (float amount) const noexcept { return none + more * amount; }
};
/** The same for a corner, by ratio: from `none` to `all`. */
struct Corner
{
    float none, all;
    float at (float amount) const noexcept { return none * std::pow (all / none, amount); }
};

/** What makes a type. dB, Hz. */
struct Voicing
{
    float lowHz, airHz;                                         // where the voices begin and end
    Span lows, voices;                                          // gain in front of their curves
    float sag;                                                  // how much of it a loud sound loses, per dB above a soft note
    float lean, bloom;                                          // where the curve of the voices rests; how far it goes from there with a loud sound
    float hold;                                                 // what the air gives way for every dB it is too loud
    Corner guard, roof;                                         // of two poles each
    float lift, liftHz;                                         // emphasis: a bell, or from liftHz up if negative
    float bodyHz, bodyQ;
    Span body;
    float trim;                                                 // with everything: what moving parts and new partials do to the ear, measured with
};                                                              // chords, single notes and a bass
const Voicing& voicing (DriveType t) noexcept
{
    static constexpr Voicing all[kNumDrives] =
    {
        // tube: second harmonics that grow with a note, behind a transformer
        { 95, 3800,   { 4.0f, 26.0f },  { 0.5f, 29.5f },  0.55f,  -0.10f, -0.28f,     0.35f,  { 13000, 8000 },  { 27000, 15500 },  2.5f, 350,    130, 0.5f,  { 0.6f, 1.2f },  -2.1f },
        // tape: little harm, a bump in the lows, a top that comes down with the level on the tape
        { 70, 5000,   { 2.0f, 22.0f },  { 2.0f, 28.0f },  0.50f,  0.06f, 0.08f,       0.50f,  { 13000, 8000 },  { 25000, 12000 },  -5.0f, 3000,  78, 0.8f,   { 0.6f, 1.6f },  -0.8f },
        // transformer: iron, magnetised by the lows
        { 190, 4200,  { 5.0f, 21.0f },  { -1.0f, 22.0f }, 0.45f,  0.06f, 0.10f,       0.25f,  { 14000, 10000 }, { 27000, 18000 },  0.0f, 1000,   85, 0.7f,   { 0.5f, 1.3f },  -1.0f },
        // diode: straight until it bites, tight lows, forward in the middle
        { 130, 3200,  { 0.0f, 22.0f },  { 1.0f, 30.0f },  0.55f,  0.06f, 0.12f,       0.45f,  { 11000, 7500 },  { 24000, 13000 },  4.0f, 850,    1000, 0.6f, { 0.2f, 1.8f },  -1.7f },
        // soft: glue, the same on both sides
        { 80, 4000,   { 2.0f, 20.0f },  { 0.0f, 22.0f },  0.55f,  0.0f, 0.0f,         0.30f,  { 16000, 12000 }, { 32000, 24000 },  0.0f, 1000,   1000, 0.7f, { 0.0f, 0.0f },  -0.5f },
        // fold: nearly as deep for a chord as for a note
        { 110, 3200,  { -4.0f, 20.0f }, { 4.0f, 25.0f },  0.70f,  kFoldLean, 0.25f,   0.45f,  { 10000, 7000 },  { 24000, 13000 },  0.0f, 1000,   1000, 0.7f, { 0.0f, 0.0f },  -1.4f },
        // crush: no parts, the converter gets all of it; the guard stands on both sides of the clock
        { 2, 0,       { -8.0f, 8.0f },  { 0.0f, 0.0f },   0.0f,   0.0f, 0.0f,         0.0f,   { 50000, 8000 },  { 30000, 14000 },  -6.0f, 2500,  1700, 0.5f, { 0.0f, 3.0f },  -0.3f },
    };
    return all[(size_t) t];
}

struct Curves
{
    std::array<Curve, kNumDrives> voices, lows;
    Curve rail = sd::analog::pushPull();                        // straight for long, then a firm knee: it takes peaks and leaves the rest alone
    Curves() noexcept
    {
        using namespace sd::analog;
        voices = { triode (0.0f, 0.58f), gentle (0.0f, 0.8f), soft(), diodes (0.6f), soft(), soft(), soft() };
        lows = { mellowTriode (-0.15f, 0.8f), gentle (0.08f, 0.8f), soft (0.12f), soft (0.1f), soft(), soft (0.1f), soft() };
    }
    static const Curves& get() noexcept { static const Curves c; return c; }
};

/** An old converter: a slow clock and few steps, finer towards silence, so that a fading note crumbles late. The lower the clock, the
    larger the part of a tick it takes to glide to the next step: a jump mirrors the sound around the clock, and one would hear that as a
    spray of highs. */
struct CrushSetting
{
    float clockHz, steps, glide;
    explicit CrushSetting (float amount) noexcept
        : clockHz (40000.0f * std::exp2 (-3.4f * amount)), steps (std::exp2 (11.0f - 8.6f * std::sqrt (amount))), glide (juce::jlimit (0.05f, 1.0f, 40000.0f / clockHz - 1.0f)) {}
};
float quantise (float x, float steps) noexcept
{
    const float v = std::sqrt (std::abs (x)) * steps, q = std::floor (v + 0.5f) / steps;
    return x < 0.0f ? -q * q : q * q;
}

/** sin (x) for sample loops, any x below 1e5 or so. */
inline float sine (float x) noexcept
{
    constexpr float shift = 12582912.0f;
    const float n = (x * 0.31830988618f + shift) - shift;                   // half turns
    const float r = (x - n * 3.140625f) - n * 9.67653589793e-4f, z = r * r;
    const float y = r + r * z * (-1.66666571e-1f + z * (8.33301766e-3f + z * (-1.98066411e-4f + z * 2.60011076e-6f)));
    const float half = n * 0.5f, odd = half - ((half + shift) - shift);     // 0 or +-0.5
    return odd * odd > 0.1f ? -y : y;
}

/** The curve that gives a type its name. */
float curveAt (DriveType t, float x) noexcept
{
    return t == DriveType::fold ? std::sin (x) : t == DriveType::crush ? x : Curves::get().voices[(size_t) t].at (x);
}

/** What keeps the loudness: how loud each curve is behind something whose samples are spread like a bell, by the level that is pushed into
    it. */
struct Levels
{
    static constexpr int places = 32;
    static constexpr float lowest = -30.0f, step = 2.0f;        // dB rms
    using Table = std::array<float, places>;
    std::array<Table, kNumDrives> voices, lows;
    Levels() noexcept
    {
        for (size_t t = 0; t < kNumDrives; ++t)
        {
            const auto type = (DriveType) t;
            fill (voices[t], [type] (float x) { return curveAt (type, x + voicing (type).lean); });
            fill (lows[t], [t] (float x) { return Curves::get().lows[t].at (x); });
        }
    }
    template <typename Bent> static void fill (Table& db, Bent&& curve) noexcept
    {
        for (int p = 0; p < places; ++p)
        {
            const float in = lowest + step * (float) p;
            double weight = 0.0, mean = 0.0, power = 0.0;
            for (int i = -100; i <= 100; ++i)
            {
                const double x = i * 0.04, w = std::exp (-0.5 * x * x), y = curve ((float) x * sd::dbToGain (in));
                weight += w; mean += w * y; power += w * y * y;
            }
            db[(size_t) p] = (float) (10.0 * std::log10 (std::max (1.0e-12, power / weight - mean * mean / (weight * weight))));
        }
    }
    static const Levels& get() noexcept { static const Levels l; return l; }
    /** Gain in dB behind the curve for a sound of `level` dB rms with `push` dB in front of it. */
    static float behind (const Table& db, float push, float level) noexcept
    {
        const float pushed = level + push, p = juce::jlimit (0.0f, (float) (places - 1), (pushed - lowest) / step);
        const int i = std::min ((int) p, places - 2);
        const float out = db[(size_t) i] + (p - (float) i) * (db[(size_t) i + 1] - db[(size_t) i]);
        return level - out - std::min (0.0f, pushed - lowest);  // (a straight line further down)
    }
};

//==============================================================================
/** How loud it is in front of the curves, for both sides together. run() adds up powers, next() makes dB rms of them for a cell. */
struct Hearing
{
    /** Rises at once, falls slowly and holds in silence. */
    struct Held
    {
        float sum = 0.0f, fast = 0.0f, held = 0.0f;
        float db() const noexcept { return 10.0f * std::log10 (std::max (held, 1.0e-10f)); }
    };
    Held all, lows, voices;
    float air = 0.0f;                                           // a sum like the others'

    // for what keeps the loudness: a single note and a chord come out as loud as they went in, but it goes only two thirds of the way
    // from the middle to what it finds, so that a note that fades is still held up by the drive
    float lowLevel = 0.0f, voiceLevel = 0.0f;
    float found = 0.0f;                                         // the whole sound as it is
    float load = 0.0f;                                          // the same for the supply, which gives way behind the stroke
    float glow = 0.0f;                                          // and for the bias, which needs a fraction of a second
    float airLevel = 0.0f;

    void prepare (double fs) noexcept
    {
        auto share = [fs] (double seconds) { return (float) (1.0 - std::exp (-kCell / (seconds * fs))); };
        smooth = share (0.012); rise = share (0.004); fall = share (1.2);
        draw = share (0.03);    recover = share (0.16);
        warm = share (0.15);    cool = share (0.35);
        soften = share (0.002); open = share (0.07);
        reset();
    }
    void reset() noexcept
    {
        all = lows = voices = {};
        all.held = 0.0126f;                                     // -19 dB: a note at its usual level
        voices.held = 0.008f;
        lows.held = 0.004f;
        air = airFast = airSlow = 0.0f;
        drawn = heat = 0.004f;
        work();
    }
    void next() noexcept
    {
        constexpr float mean = 0.5f / (float) kCell;
        const float now = all.sum * mean;
        drawn += (now > drawn ? draw : recover) * (now - drawn);
        heat += (now > heat ? warm : cool) * (now - heat);
        airFast += soften * (air * mean - airFast);
        airSlow += (airFast > airSlow ? soften : open) * (airFast - airSlow);
        air = 0.0f;
        for (auto* h : { &all, &lows, &voices })
        {
            h->fast += smooth * (h->sum * mean - h->fast);
            h->sum = 0.0f;
            if (all.fast > 1.0e-7f) h->held += (h->fast > h->held ? rise : fall) * (h->fast - h->held);
        }
        work();
    }
    /** dB to make up for the air that is held back to `gain` of itself: next to nothing for a chord, a lot for cymbals. */
    float lost (float gain) const noexcept { return 10.0f * std::log10 ((voices.held + airSlow + 1.0e-7f) / (voices.held + airSlow * gain * gain + 1.0e-7f)); }
private:
    float drawn = 0.0f, heat = 0.0f, airFast = 0.0f, airSlow = 0.0f;                                            // powers
    float smooth = 0.0f, rise = 0.0f, fall = 0.0f, draw = 0.0f, recover = 0.0f, warm = 0.0f, cool = 0.0f, soften = 0.0f, open = 0.0f;    // shares per cell
    void work() noexcept
    {
        constexpr float middle = -15.0f;
        found = all.db();
        const float off = juce::jlimit (-5.0f, 6.0f, 0.33f * (middle - found));
        lowLevel = lows.db() + off;
        voiceLevel = voices.db() + off;
        load = 10.0f * std::log10 (std::max (drawn, 1.0e-6f));
        glow = 10.0f * std::log10 (std::max (heat, 1.0e-6f));
        airLevel = 10.0f * std::log10 (std::max (airSlow, 1.0e-9f));
    }
};

/** Nothing with a heater or a motor in it stands still: a slow walk between -1 and 1, the same one after every reset(). */
struct Wander
{
    std::uint32_t seed = 1;
    float goal = 0.0f, half = 0.0f, now = 0.0f, share = 0.001f;
    int left = 0, often = 600;                                  // cells
    void prepare (double fs) noexcept
    {
        share = (float) (1.0 - std::exp (-kCell / (0.5 * fs)));
        often = (int) (0.4 * fs / kCell);
    }
    void reset (std::uint32_t s) noexcept { seed = s; goal = half = now = 0.0f; left = 0; }
    float next() noexcept
    {
        if (--left <= 0)
        {
            seed = seed * 196314165u + 907633515u;
            goal = (float) (std::int32_t) seed * 4.6566129e-10f;
            left = often + (int) ((seed >> 8) % (std::uint32_t) often);
        }
        half += (goal - half) * share;
        now += (half - now) * share;
        return now;
    }
};

//==============================================================================
/** One type at work, from the dry sound to the driven one. */
class Gear
{
public:
    DriveType type = DriveType::tube;
    int latency = 0;

    void prepare (double r)
    {
        fs = r;
        const int index = r < 70000.0 ? 2 : 1;                  // 4x, 2x from 88.2 kHz on
        factor = 1 << index;
        over.prepare (r, kCell, 2, index);
        over.setFactorIndex (index);
        latency = over.getLatencySamples();
        lowLine.prepare (2, latency);
        lowLine.setDelay (latency);
        lowGuard.share = poleShare (2200.0, r);
        railGuard.share = poleShare (7000.0, r);
        reset (type);
    }
    void reset (DriveType t) noexcept
    {
        type = t;
        const auto& v = voicing (t);
        const auto& curves = Curves::get();
        over.reset();
        lowLine.reset();
        for (int c = 0; c < 2; ++c)
        {
            bend[c].reset (curves.voices[(size_t) t]);
            lowBend[c].reset (curves.lows[(size_t) t]);
            railBend[c].reset (curves.rail);
            restore[c] = {};
            last[c] = t == DriveType::fold ? v.lean : 0.0f;
            held[c] = 0.0f;
        }
        clock = 0.0f;
        for (auto* p : { &split, &split2, &guard, &guard2, &roof, &roof2, &lowGuard.held, &lowGuard2, &railGuard.held }) *p = sd::pair (0.0);
        if (t != DriveType::crush) splitShare = poleShare (v.airHz, fs * factor);

        using T = sd::BiquadType;
        auto set = [] (Section& s, const sd::BiquadCoeffs& c) { s.reset(); s.aim (Section::Set::both (c), true); };
        const bool shelf = v.lift < 0.0f;
        const auto up = std::abs (v.lift) > 0.0f ? sd::BiquadCoeffs::design (shelf ? T::highShelf : T::peak, fs, v.liftHz, shelf ? 0.6 : 0.45, std::abs (v.lift)) : sd::BiquadCoeffs();
        set (emphasis, up);
        set (back[0], { 1.0 / up.b0, up.a1 / up.b0, up.a2 / up.b0, up.b1 / up.b0, up.b2 / up.b0 });     // exactly the other way round
        set (back[1], {});
        set (above, sd::BiquadCoeffs::design (T::highPass, fs, v.lowHz, 0.62));
        const auto clear = sd::BiquadCoeffs::design (T::highPass, fs, 0.8 * v.lowHz, 0.55);
        set (cleared, clear);
        set (clearedDry, clear);
        set (below, sd::BiquadCoeffs::design (T::lowPass, fs, 1.2 * v.lowHz, 0.6));
        bodyFor = -1.0f;
    }

    /** Start of a cell. `drift`: of each side, -1..1. */
    void aim (float amount, const Hearing& h, const float (&drift)[2], bool jump) noexcept
    {
        const auto& v = voicing (type);
        const auto& tables = Levels::get();
        const auto t = (size_t) type;
        auto strain = [&v] (float db) { return v.sag * juce::jlimit (-6.0f, 16.0f, db + 24.0f); };
        const float sag = strain (h.load), felt = (0.05f + 0.3f * amount) * (strain (h.found) - sag);    // what is heard of it: the rest is made up for
        const float glow = v.bloom * (0.35f + 0.65f * amount) * juce::jlimit (0.0f, 1.3f, (h.glow + 34.0f) / 20.0f);

        const float lows = v.lows.at (amount) - 0.6f * sag;
        lowPush.aim (sd::dbToGain (lows), jump);
        lowLevel.aim (sd::dbToGain (Levels::behind (tables.lows[t], lows, h.lowLevel) + 0.6f * felt), jump);
        for (int c = 0; c < 2; ++c)
        {
            const float voices = v.voices.at (amount) - sag + 0.4f * drift[c] * std::min (1.0f, 4.0f * amount), resting = v.lean + glow * (1.0f + 0.2f * drift[c]);
            push[c].aim (sd::dbToGain (voices), jump);
            lean[c].aim (resting, jump);
            if (jump)                                           // it rests there already
            {
                bend[c].run (Curves::get().voices[t], resting);
                bend[c].restore.held = restore[c].held = curveAt (type, resting);
                if (type == DriveType::fold) last[c] = resting;
            }
            rest[c].aim (curveAt (type, resting), jump);
            level[c].aim (sd::dbToGain (Levels::behind (tables.voices[t], voices, h.voiceLevel) + felt), jump);
            roofShare[c].aim ((float) poleShare (v.roof.at (amount) * (1.0f + 0.05f * drift[c]), fs * factor), jump);
        }
        guardShare.aim ((float) poleShare (v.guard.at (amount), fs * factor), jump);

        const float loud = h.airLevel + 31.0f + 10.0f * amount, tooLoud = loud > 6.0f ? loud : loud > -6.0f ? (loud + 6.0f) * (loud + 6.0f) / 24.0f : 0.0f;
        const float air = type == DriveType::crush ? 0.0f : sd::dbToGain (-std::min (10.0f, v.hold * std::min (1.0f, 0.1f + 1.5f * amount) * tooLoud));
        airGain.aim (air, jump);

        // the last stage has peaks to lose, not more: it stands well above the sound, but never above full scale
        rail.aim (sd::dbToGain (juce::jlimit (-1.0f - 7.0f * amount, -0.5f, h.found + 13.0f - 7.5f * amount)), jump);
        out.aim (sd::dbToGain (v.trim * amount * amount + (type == DriveType::crush ? 0.0f : h.lost (air))), jump);
        if (jump || ! juce::exactlyEqual (amount, bodyFor))
            back[1].aim (Section::Set::both (sd::BiquadCoeffs::design (sd::BiquadType::peak, fs, v.bodyHz, v.bodyQ, v.body.at (amount))), jump);
        else back[1].hold();
        bodyFor = amount;

        if (type != DriveType::crush) return;
        const CrushSetting s (amount);
        steps.aim (s.steps, jump);
        hurry.aim (1.0f / s.glide, jump);
        speed.aim ((float) std::min (1.0, s.clockHz * (1.0f + 0.004f * drift[0]) / (fs * factor)), jump);
    }

    /** x: the dry sound; wet: the driven one, `latency` samples later. */
    void run (const Double2* x, Double2* wet, Hearing& hear, int at, int n) noexcept
    {
        Double2 voices[kCell], lows[kCell], deep[kCell];
        for (int i = 0; i < n; ++i)
        {
            const Double2 dry = emphasis.tick (x[i]);
            voices[i] = above.tick (dry);
            lows[i] = dry - clearedDry.tick (voices[i]);
            deep[i] = below.tick (dry);
        }
        float v[2][kCell], low[2][kCell];
        fromPairs (voices, v[0], v[1], n);
        runVoices (v, hear, at, n);
        runLows (lows, deep, low, hear, at, n);
        for (int i = 0; i < n; ++i) wet[i] = cleared.tick (sd::pair ((double) v[0][i], (double) v[1][i])) + sd::pair ((double) low[0][i], (double) low[1][i]);
        Section::run (back, wet, n);

        fromPairs (wet, v[0], v[1], n);
        for (int c = 0; c < 2; ++c)
        {
            for (int i = 0; i < n; ++i) v[c][i] /= rail.at (at + i);
            railBend[c].run (Curves::get().rail, v[c], n);
            for (int i = 0; i < n; ++i) v[c][i] *= rail.at (at + i);
        }
        for (int i = 0; i < n; ++i)
            wet[i] = (wet[i] + railGuard.run (sd::pair ((double) v[0][i], (double) v[1][i]) - wet[i])) * sd::pair ((double) out.at (at + i));
    }

private:
    struct Pole
    {
        Double2 held = sd::pair (0.0);
        double share = 0.1;
        Double2 run (Double2 x) noexcept { return held += sd::pair (share) * (x - held); }
    };
    static double poleShare (double hz, double rate) noexcept { return 1.0 - std::exp (-2.0 * sd::kPi * hz / rate); }

    /** low: the lows and what the curve adds to the deepest of them, as late as the voices. */
    void runLows (const Double2* lows, const Double2* deep, float (&low)[2][kCell], Hearing& hear, int at, int n) noexcept
    {
        fromPairs (deep, low[0], low[1], n);
        for (auto& x : low)
        {
            for (int i = 0; i < n; ++i) hear.lows.sum += x[i] * x[i];
            for (int i = 0; i < n; ++i) x[i] *= lowPush.at (at + i);
            lowBend[&x - low].run (Curves::get().lows[(size_t) type], x, n);
            for (int i = 0; i < n; ++i) x[i] *= lowLevel.at (at + i);
        }
        for (int i = 0; i < n; ++i)
        {
            const Double2 added = lowGuard.run (sd::pair ((double) low[0][i], (double) low[1][i]) - deep[i]);
            lowGuard2 += sd::pair (lowGuard.share) * (added - lowGuard2);
            const Double2 y = lows[i] + lowGuard2;
            low[0][i] = (float) sd::first (y);
            low[1][i] = (float) sd::second (y);
        }
        for (int c = 0; c < 2; ++c) lowLine.processChannel (c, low[c], n);
        lowLine.advance (n);
    }

    /** Voices and air, there and back again. */
    void runVoices (float (&v)[2][kCell], Hearing& hear, int at, int n) noexcept
    {
        constexpr int most = kCell * kMaxFactor;
        float* const w[2] = { v[0], v[1] };
        const float* const in[2] = { v[0], v[1] };
        auto high = over.processUp (juce::dsp::AudioBlock<const float> (in, 2, (size_t) n));
        float* const x[2] = { high.getChannelPointer (0), high.getChannelPointer (1) };
        const int m = n * factor;
        const float per = 1.0f / (float) factor;

        float straight[2][most], bent[2][most];
        Double2 all[most];
        toPairs (x[0], x[1], all, m);
        splitVoices (all, straight, at, m);
        float voicePower = 0.0f, airPower = 0.0f;
        for (int c = 0; c < 2; ++c)
        {
            for (int i = 0; i < m; ++i) voicePower += straight[c][i] * straight[c][i];
            for (int i = 0; i < m; ++i) airPower += (x[c][i] - straight[c][i]) * (x[c][i] - straight[c][i]);
        }
        hear.voices.sum += voicePower * per;
        hear.air += airPower * per;
        if (type == DriveType::crush) crush (straight, bent, at, m);
        else for (int c = 0; c < 2; ++c) curve (c, straight[c], bent[c], at, m);

        // everything held back like the air, plus what the voices have become instead: the guard sees the difference only
        Double2 g = guard, g2 = guard2, r = roof, r2 = roof2;
        const Double2 roofFrom = sd::pair (roofShare[0].from, roofShare[1].from), roofStep = sd::pair (roofShare[0].step, roofShare[1].step);
        for (int i = 0; i < m; ++i)
        {
            const double t = (double) at + (double) per * (i + 1);
            const Double2 a = sd::pair (airGain.from + airGain.step * t), k = sd::pair (guardShare.from + guardShare.step * t), q = roofFrom + roofStep * sd::pair (t);
            g += k * (sd::pair ((double) bent[0][i], (double) bent[1][i]) - a * sd::pair ((double) straight[0][i], (double) straight[1][i]) - g);
            g2 += k * (g - g2);
            r += q * (a * all[i] + g2 - r);
            r2 += q * (r - r2);
            x[0][i] = (float) sd::first (r2);
            x[1][i] = (float) sd::second (r2);
        }
        guard = g; guard2 = g2; roof = r; roof2 = r2;

        juce::dsp::AudioBlock<float> down (w, 2, (size_t) n);
        over.processDown (down);
    }

    /** What goes into the curve. The converter has two poles in front of its clock instead, which let some of the grit through. */
    void splitVoices (const Double2* all, float (&voices)[2][kCell * kMaxFactor], int at, int m) noexcept
    {
        Double2 s = split, s2 = split2;
        const double per = 1.0 / factor;
        const bool converter = type == DriveType::crush;
        for (int i = 0; i < m; ++i)
        {
            const Double2 k = sd::pair (converter ? guardShare.from + guardShare.step * (at + (i + 1) * per) : splitShare);
            s += k * (all[i] - s);
            s2 += k * (s - s2);
            const Double2 y = converter ? s2 : s;
            voices[0][i] = (float) sd::first (y);
            voices[1][i] = (float) sd::second (y);
        }
        split = s;
        split2 = s2;
    }

    void crush (const float (&in)[2][kCell * kMaxFactor], float (&x)[2][kCell * kMaxFactor], int at, int m) noexcept
    {
        const float per = 1.0f / (float) factor;
        for (int i = 0; i < m; ++i)
        {
            const float t = (float) at + (float) (i + 1) * per;
            clock += speed.from + speed.step * t;
            const bool tick = clock >= 1.0f;
            if (tick) clock -= 1.0f;
            const float way = std::min (1.0f, clock * (hurry.from + hurry.step * t));
            for (int c = 0; c < 2; ++c)
            {
                if (tick)
                {
                    last[c] = held[c];
                    held[c] = quantise (in[c][i], steps.from + steps.step * t);
                }
                x[c][i] = last[c] + way * (held[c] - last[c]);
            }
        }
    }

    void curve (int c, const float* in, float* x, int at, int m) noexcept
    {
        const float per = 1.0f / (float) factor;
        auto along = [&] (const Ramp& r, auto&& use)
        {
            const float from = r.from + r.step * ((float) at + per), step = r.step * per;
            for (int i = 0; i < m; ++i) use (i, from + step * (float) i);
        };
        along (push[c], [&] (int i, float g) { x[i] = in[i] * g; });
        along (lean[c], [&] (int i, float b) { x[i] += b; });
        if (type == DriveType::fold) fold (c, x, m); else bend[c].run (Curves::get().voices[(size_t) type], x, m);
        along (rest[c], [&] (int i, float b) { x[i] -= b; });
        along (level[c], [&] (int i, float g) { x[i] *= g; });
    }

    /** The mean of the sine on the way from one sample to the next, which has an exact and harmless form: sin (middle) * sin (half) / half.
        Nothing folds back that need not. */
    void fold (int c, float* x, int m) noexcept
    {
        float middle[kCell * kMaxFactor], half[kCell * kMaxFactor];
        for (int i = 0; i < m; ++i) x[i] = juce::jlimit (-3.0e4f, 3.0e4f, x[i]);
        middle[0] = 0.5f * (x[0] + last[c]);
        half[0] = 0.5f * (x[0] - last[c]);
        for (int i = 1; i < m; ++i) { middle[i] = 0.5f * (x[i] + x[i - 1]); half[i] = 0.5f * (x[i] - x[i - 1]); }
        last[c] = x[m - 1];
        for (int i = 0; i < m; ++i)
        {
            const float h = half[i], big = h * h > 1.0e-2f ? h : 1.0f, flat = 1.0f - h * h * (1.0f / 6.0f - h * h * (1.0f / 120.0f));
            x[i] = sine (middle[i]) * (h * h > 1.0e-2f ? sine (h) / big : flat);
        }
        int i = 0;
        for (; i + 4 <= m; i += 4) sd::store4 (x + i, restore[c].run (sd::load4 (x + i)));
        for (; i < m; ++i) x[i] = restore[c].run (x[i]);
    }

    double fs = 48000.0;
    int factor = 4;
    sd::Oversampler over;
    sd::DelayLine lowLine;
    Section emphasis, above, below;
    Section cleared, clearedDry;                                // behind the curve, where the difference tones of a chord go; and the same for what the lows are
    std::array<Section, 2> back;                                // de-emphasis, body
    Bend bend[2], lowBend[2], railBend[2];
    sd::analog::Restore restore[2];
    float last[2] {}, held[2] {}, clock = 0.0f;                 // fold: the sample before; crush: this step and the one before
    Double2 split {}, split2 {}, guard {}, guard2 {}, roof {}, roof2 {}, lowGuard2 {};
    Pole lowGuard, railGuard;
    double splitShare = 0.1;
    Ramp lowPush, lowLevel, push[2], lean[2], rest[2], level[2], airGain, rail, out;
    Ramp guardShare, roofShare[2], steps, speed, hurry;                // speed: ticks per sample of the high rate
    float bodyFor = -1.0f;
};

//==============================================================================
class Drive : public Unit
{
public:
    void prepare (double r) override
    {
        fs = r;
        Levels::get();
        for (auto& g : gears) g.prepare (r);
        dryLine.prepare (2, gears[0].latency);
        dryLine.setDelay (gears[0].latency);
        hearing.prepare (r);
        for (auto& w : wander) w.prepare (r);
        reset();
    }
    void reset() noexcept override
    {
        for (auto& g : gears) g.reset (g.type);
        dryLine.reset();
        for (auto& s : after) s.reset();
        hearing.reset();
        wander[0].reset (11);
        wander[1].reset (47);
        share.aim (1.0f, true);
        waiting = 0;
    }
    void aim (const Scene& s, bool jump) noexcept override
    {
        const float amount = juce::jlimit (0.0f, 1.0f, s.unit (target::driveAmount)), tone = juce::jlimit (-1.0f, 1.0f, s.unit (target::driveTone));
        const float drift[2] = { wander[0].next(), wander[1].next() };
        hearing.next();

        const bool fresh = gears[current].type != s.driveType && (jump || share.to >= 1.0f);
        if (fresh)
        {
            if (! jump) current = 1 - current;
            gears[current].reset (s.driveType);
            waiting = (int) std::ceil (0.008 * fs / kCell);     // the new one hears the sound for a moment before it is heard
        }
        if (jump) { waiting = 0; share.aim (1.0f, true); }
        else if (waiting > 0) { --waiting; share.aim (0.0f, true); }
        else share.aim (std::min (1.0f, share.to + (float) (kCell / (0.016 * fs))), false);
        changing = share.from < 1.0f;
        gears[current].aim (amount, hearing, drift, jump || fresh);
        if (changing) gears[1 - current].aim (amount, hearing, drift, false);

        if (jump || ! juce::exactlyEqual (tone, lastTone))
        {
            after[0].aim (Section::Set::both (lowCut (fs)), true);
            after[1].aim (Section::Set::both (tilt (tone, fs)), jump);
        }
        else after[1].hold();
        lastTone = tone;
        mix.aim (juce::jlimit (0.0f, 1.0f, s.unit (target::driveMix)), jump);
    }
    void run (float* l, float* r, int at, int n) noexcept override
    {
        Double2 dry[kCell], wet[kCell];
        toPairs (l, r, dry, n);
        for (int i = 0; i < n; ++i) hearing.all.sum += l[i] * l[i] + r[i] * r[i];
        gears[current].run (dry, wet, hearing, at, n);
        if (changing)
        {
            Double2 other[kCell];
            Hearing unheard;
            gears[1 - current].run (dry, other, unheard, at, n);
            for (int i = 0; i < n; ++i) wet[i] = other[i] + sd::pair ((double) share.at (at + i)) * (wet[i] - other[i]);
        }
        Section::run (after, wet, n);

        float w[2][kCell];
        fromPairs (wet, w[0], w[1], n);
        float* const x[2] = { l, r };
        for (int c = 0; c < 2; ++c)
        {
            dryLine.processChannel (c, x[c], n);
            for (int i = 0; i < n; ++i) x[c][i] += mix.at (at + i) * (w[c][i] - x[c][i]);
        }
        dryLine.advance (n);
    }
    int memory() const noexcept override { return 2 * gears[0].latency + (int) (0.03 * fs); }

private:
    /** Lopsided curves leave a direct current behind. */
    static sd::BiquadCoeffs lowCut (double fs) noexcept
    {
        const double g = std::tan (sd::kPi * 6.0 / fs), a = 1.0 / (1.0 + g);
        return { a, -a, 0.0, (g - 1.0) * a, 0.0 };
    }
    /** Up to 9 dB up on one side of 900 Hz and down on the other. */
    static sd::BiquadCoeffs tilt (float tone, double fs) noexcept
    {
        const double top = std::pow (10.0, tone * 9.0 / 20.0), bottom = 1.0 / top;
        const double g = std::tan (sd::kPi * 900.0 * top / fs), part = g / (1.0 + g);
        return { top + (bottom - top) * part, -top * (1.0 - 2.0 * part) + (bottom - top) * part, 0.0, 2.0 * part - 1.0, 0.0 };
    }

    double fs = 48000.0;
    Gear gears[2];                                              // the one that is not `current` is on its way out, or at rest
    int current = 0, waiting = 0;                               // waiting: cells
    bool changing = false;
    Hearing hearing;
    Wander wander[2];
    sd::DelayLine dryLine;
    Ramp share, mix;                                            // share: of the current gear
    std::array<Section, 2> after;
    float lastTone = 0.0f;
};
}

std::unique_ptr<Unit> makeDrive() { return std::make_unique<Drive>(); }
}

float stsynth::Effects::driveCurve (DriveType type, float amount, float x) noexcept
{
    using namespace fx;
    amount = juce::jlimit (0.0f, 1.0f, amount);
    if (type == DriveType::crush)
    {
        const float steps = std::round (std::exp2 (5.0f - 3.4f * amount));   // fewer than there are: a thousand steps are a straight line to the eye
        return std::floor (x * steps + 0.5f) / steps;
    }
    const auto& v = voicing (type);
    const float g = sd::dbToGain (v.voices.at (amount));
    auto y = [&] (float in) { return curveAt (type, g * in + v.lean) - curveAt (type, v.lean); };
    const float most = type == DriveType::fold ? 1.0f + std::sin (kFoldLean) : std::max (std::abs (y (1.0f)), std::abs (y (-1.0f)));
    return juce::jlimit (-1.0f, 1.0f, y (x) / most);
}
