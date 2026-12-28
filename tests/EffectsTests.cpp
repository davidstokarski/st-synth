#include "Harness.h"
#include "dsp/Effects.h"

// The effects chain on its own: what comes out is measured, nothing is asked about how it is done.
using namespace stsynth;
using namespace target;

namespace
{
using Sound = std::vector<float>;
const char* const driveNames[] = { "tube", "tape", "transformer", "diode", "soft", "fold", "crush" };

struct Rig
{
    Effects fx;
    Settings s;
    Values v;
    Transport t;
    double fs;
    Sound l, r;                                                     // what has come out so far

    explicit Rig (double rate = 48000.0) : s (defaults()), v (s.base), fs (rate) { fx.prepare (rate, 512); }
    static const Settings& defaults() { static const Settings d = Settings::defaults(); return d; }
    float& operator[] (FxT k) { return v[(size_t) target::fx (k)]; }
    Rig& on (Fx f, bool yes = true) { s.fxOn[(size_t) f] = yes; return *this; }
    size_t size() const { return l.size(); }
    /** In blocks of the sizes given, over and over. */
    void play (const Sound& a, const Sound& b, std::vector<int> blocks = { 512 })
    {
        const size_t start = l.size();
        l.insert (l.end(), a.begin(), a.end());
        r.insert (r.end(), b.begin(), b.end());
        size_t k = 0;
        for (size_t i = start; i < l.size();)
        {
            const int n = (int) std::min ((size_t) blocks[k++ % blocks.size()], l.size() - i);
            fx.process (l.data() + i, r.data() + i, n, s, v, t);
            i += (size_t) n;
        }
    }
    void play (const Sound& a) { play (a, a); }
    void silence (double seconds) { play (Sound ((size_t) (seconds * fs), 0.0f)); }
};

Sound sine (double hz, double seconds, double fs, float level = 0.25f, double from = 0.0)
{
    Sound x ((size_t) (seconds * fs));
    for (size_t i = 0; i < x.size(); ++i) x[i] = level * (float) std::sin (juce::MathConstants<double>::twoPi * (hz * (double) i / fs + from));
    return x;
}
Sound noise (double seconds, double fs, float level = 0.1f, int seed = 1)
{
    Sound x ((size_t) (seconds * fs));
    juce::Random rng (seed);
    for (auto& s : x) s = level * (2.0f * rng.nextFloat() - 1.0f);
    return x;
}
/** Saws without a partial above 0.42 fs, a little detuned, at `db` rms. */
Sound chord (std::initializer_list<double> notes, double seconds, double fs, float db)
{
    Sound x ((size_t) (seconds * fs), 0.0f);
    juce::Random rng (2);
    for (double f : notes) for (double detune : { 0.997, 1.004 })
        for (int k = 1; k * f * detune < 0.42 * fs; ++k)
        {
            std::complex<double> z = std::polar (1.0 / k, juce::MathConstants<double>::twoPi * rng.nextDouble()), w = std::polar (1.0, juce::MathConstants<double>::twoPi * f * detune * k / fs);
            for (auto& s : x) { s += (float) z.imag(); z *= w; }
        }
    const float g = juce::Decibels::decibelsToGain (db - test::rmsDb (x));
    for (auto& s : x) s *= g;
    return x;
}
Sound minus (const Sound& a, const Sound& b) { Sound d (std::min (a.size(), b.size())); for (size_t i = 0; i < d.size(); ++i) d[i] = a[i] - b[i]; return d; }
float dbOf (float x) { return 20.0f * std::log10 (std::abs (x) + 1.0e-12f); }
juce::String text (float x, int places = 1) { return juce::String (x, places); }

/** Loudness as broadcasters weight it, both sides. */
float loudness (const Sound& l, const Sound& r, double fs, size_t from)
{
    double sum = 0.0;
    for (auto* c : { &l, &r })
    {
        st::dsp::Biquad a, b;
        a.prepare (1);
        b.prepare (1);
        a.setParameters (st::dsp::BiquadType::highShelf, fs, 1681.97, 0.7072, 4.0);
        b.setParameters (st::dsp::BiquadType::highPass, fs, 38.135, 0.5003);
        for (size_t i = 0; i < c->size(); ++i) { const float y = b.processSample (0, a.processSample (0, (*c)[i])); if (i >= from) sum += (double) y * y; }
    }
    return (float) (10.0 * std::log10 (sum / (double) (l.size() - from) + 1.0e-20));
}
/** The loudest moment (2 ms) above 9 kHz, in dB: with a low sine going in, that is a click. */
float clickDb (const Sound& x, double fs, size_t from)
{
    std::array<st::dsp::Svf, 4> high;
    for (size_t k = 0; k < high.size(); ++k) { high[k].prepare (fs, 1); high[k].setParameters (st::dsp::SvfMode::highPass, 9000.0, 0.7); }
    const auto window = (size_t) (0.002 * fs);
    double most = 0.0, sum = 0.0;
    std::vector<double> held (window, 0.0);
    for (size_t i = 0; i < x.size(); ++i)
    {
        float y = x[i];
        for (auto& f : high) y = f.processSample (0, y);
        const double e = (double) y * y;
        sum += e - held[i % window];
        held[i % window] = e;
        if (i > from) most = std::max (most, sum / (double) window);
    }
    return (float) (10.0 * std::log10 (most + 1.0e-20));
}
/** Magnitude of out / in at a frequency, dB, from noise: averaged spectra. */
struct Response
{
    static constexpr int order = 13, size = 1 << order;
    std::vector<double> in, out;
    double fs;
    Response (const Sound& a, const Sound& b, double rate, size_t from) : in ((size_t) size / 2), out ((size_t) size / 2), fs (rate) { add (a, in, from); add (b, out, from); }
    static void add (const Sound& x, std::vector<double>& to, size_t from)
    {
        juce::dsp::FFT fft (order);
        for (size_t at = from; at + (size_t) size <= x.size(); at += (size_t) size / 2)
        {
            std::vector<float> d ((size_t) (2 * size), 0.0f);
            for (size_t i = 0; i < (size_t) size; ++i) d[i] = x[at + i] * (float) (0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * (double) i / size));
            fft.performFrequencyOnlyForwardTransform (d.data());
            for (size_t k = 0; k < to.size(); ++k) to[k] += (double) d[k] * d[k];
        }
    }
    float at (double hz, double octaves = 0.1) const
    {
        double a = 0.0, b = 0.0;
        for (int k = juce::jmax (1, (int) (hz * std::exp2 (-octaves) * size / fs)); k <= juce::jmin (size / 2 - 1, 1 + (int) (hz * std::exp2 (octaves) * size / fs)); ++k) { a += in[(size_t) k]; b += out[(size_t) k]; }
        return (float) (10.0 * std::log10 (b / a));
    }
};
size_t loudestAt (const Sound& x, size_t from, size_t to) { size_t best = from; for (size_t i = from; i < std::min (to, x.size()); ++i) if (std::abs (x[i]) > std::abs (x[best])) best = i; return best; }
/** Samples between the input and the drive's output. */
int driveLatency (double fs)
{
    Rig z (fs);
    z.on (Fx::drive)[driveMix] = 0.0f;
    Sound x (2048, 0.0f);
    x[700] = 0.5f;
    z.play (x);
    return (int) loudestAt (z.l, 0, 2048) - 700;
}
void everythingOn (Rig& z) { for (int f = 0; f < kNumFx; ++f) z.on ((Fx) f); }
void shake (Rig& z, juce::Random& rng)
{
    const auto& ranges = TargetRanges::get();
    for (int k = 0; k < numFxT; ++k) if (rng.nextInt (3) == 0) z.v[(size_t) (firstFx + k)] = ranges.toPlain (firstFx + k, rng.nextInt (4) == 0 ? (float) rng.nextInt (2) : rng.nextFloat());
}
}

//==============================================================================
static test::Suite transparent ("effects: what does nothing changes nothing", []
{
    for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        const auto a = noise (0.4, fs, 0.5f, 3), b = noise (0.4, fs, 0.5f, 4);
        Rig off (fs);
        off.play (a, b, { 512, 1, 77 });
        test::check (off.l == a && off.r == b, "all off: the same bits");
        test::check (off.fx.isSilent(), "all off: nothing rings");

        Rig none (fs);
        for (Fx f : { Fx::chorus, Fx::phaser, Fx::delay, Fx::reverb, Fx::eq, Fx::comp }) none.on (f);
        none[chorusMix] = none[phaserMix] = none[delayMix] = none[reverbMix] = none[compMix] = 0.0f;
        none.play (a, b, { 512, 1, 77 });
        test::check (none.l == a && none.r == b, "on with a mix of 0 and a flat EQ: the same bits");

        Rig drive (fs);
        drive.on (Fx::drive)[driveMix] = 0.0f;
        drive[driveAmount] = 100.0f;
        drive.play (a, b);
        const int late = driveLatency (fs);
        bool same = true;
        for (size_t i = (size_t) late; i < a.size(); ++i) same = same && juce::exactlyEqual (drive.l[i], a[i - (size_t) late]) && juce::exactlyEqual (drive.r[i], b[i - (size_t) late]);
        test::check (same, "drive with a mix of 0: the same bits, later");
        std::cout << "  drive latency at " << fs << ": " << late << " samples (" << 1000.0 * late / fs << " ms)" << std::endl;
        test::check (late >= 0 && late < 0.0015 * fs, "the drive is less than 1.5 ms late");
    }
    // comes back to the same bits after everything has been on and off again
    Rig z;
    everythingOn (z);
    const auto x = noise (0.3, 48000.0);
    z.play (x);
    for (int f = 0; f < kNumFx; ++f) z.on ((Fx) f, false);
    z.play (x);
    bool same = true;
    for (size_t i = x.size() + 1024; i < z.size(); ++i) same = same && juce::exactlyEqual (z.l[i], x[i - x.size()]);
    test::check (same && z.fx.isSilent(), "switched off: the same bits after 20 ms");
});

static test::Suite aligned ("effects: the dry sound and the driven one are in step", []
{
    for (double fs : { 44100.0, 48000.0, 96000.0 })
        for (auto type : { DriveType::tube, DriveType::tape, DriveType::transformer, DriveType::diode, DriveType::soft, DriveType::fold })
        {
            // quiet, so that every curve is a straight line: half and half must not be a comb
            Rig z (fs);
            z.on (Fx::drive).s.driveType = type;
            z[driveAmount] = 0.0f;
            z[driveMix] = 50.0f;
            const auto x = noise (1.0, fs, 0.004f);
            z.play (x);
            const Response h (x, z.l, fs, 8192);
            float worst = 0.0f;
            const float middle = h.at (1000.0);
            for (double hz : { 60.0, 200.0, 3000.0, 6000.0, 9000.0, 12000.0, 15000.0 }) worst = std::max (worst, std::abs (h.at (hz) - middle));
            test::check (worst < 0.6f && std::abs (middle) < 0.6f, juce::String (driveNames[(int) type]) + " at " + juce::String (fs) + ": " + text (worst, 2) + " dB from flat, " + text (middle, 2) + " dB at 1 kHz");
        }
});

static test::Suite drives ("effects: the drive is dense, clean at the top and as loud as before", []
{
    const double fs = 48000.0;
    const auto x = chord ({ 110.0, 164.8, 220.0, 277.2 }, 1.2, fs, -15.0f);
    for (int k = 0; k < 7; ++k)
    {
        juce::String line = juce::String (driveNames[k]) + ": loudness";
        for (float amount : { 0.0f, 35.0f, 70.0f, 100.0f })
        {
            Rig z;
            z.on (Fx::drive).s.driveType = (DriveType) k;
            z[driveAmount] = amount;
            z.play (x);
            const float more = loudness (z.l, z.r, fs, 24000) - loudness (x, x, fs, 24000);
            line << " " << text (more);
            test::check (std::abs (more) < 1.6f, juce::String (driveNames[k]) + " " + text (amount, 0) + " %: " + text (more) + " dB louder");
            double mean = 0.0;
            for (size_t i = 24000; i < z.size(); ++i) mean += z.l[i];
            test::check (std::abs (mean / (double) (z.size() - 24000)) < 0.003, juce::String (driveNames[k]) + ": no direct current");
        }
        // single notes and chords as an instrument has them: neither comes out louder or softer than it went in
        line << ", a note";
        for (auto [level, notes] : { std::pair { -21.0f, 1 }, { -18.0f, 1 }, { -13.0f, 4 }, { -10.0f, 4 } })
            for (float amount : { 50.0f, 100.0f })
            {
                Rig z;
                z.on (Fx::drive).s.driveType = (DriveType) k;
                z[driveAmount] = amount;
                const auto y = notes == 1 ? chord ({ 220.0 }, 1.2, fs, level) : chord ({ 130.8, 196.0, 261.6, 329.6 }, 1.2, fs, level);
                z.play (y);
                const float more = loudness (z.l, z.r, fs, 24000) - loudness (y, y, fs, 24000);
                line << " " << text (more);
                test::check (std::abs (more) < 2.8f, juce::String (driveNames[k]) + " " + text (amount, 0) + " %, " + juce::String (notes) + " notes at " + text (level, 0) + ": " + text (more) + " dB louder");
            }
        // a high sine at a good level: whatever isn't a partial has folded back
        if (k == (int) DriveType::crush) { std::cout << "  " << line << std::endl; continue; }
        const double hz = 4987.0;
        Rig z;
        z.on (Fx::drive).s.driveType = (DriveType) k;
        z[driveAmount] = 60.0f;
        z.play (sine (hz, 1.0, fs, 0.35f));
        const float tone = test::toneDb (z.l, hz, fs, 16000);
        float alias = -200.0f;
        for (int p = 5; p < 14; ++p)
        {
            const double folded = std::abs (std::fmod (p * hz + 0.5 * fs, fs) - 0.5 * fs);
            if (folded < 16000.0) alias = std::max (alias, test::toneDb (z.l, folded, fs, 16000) - tone);
        }
        line << ", folded back " << text (alias) << " dB";
        test::check (alias < (k == (int) DriveType::fold ? -50.0f : -62.0f), juce::String (driveNames[k]) + ": aliases at " + text (alias) + " dB");
        std::cout << "  " << line << std::endl;
    }
    // more drive, more partials; lopsided ones make even partials, too
    auto partial = [&] (DriveType type, float amount, int p)
    {
        Rig z;
        z.on (Fx::drive).s.driveType = type;
        z[driveAmount] = amount;
        z.play (sine (300.0, 1.0, fs, 0.25f));
        return test::toneDb (z.l, 300.0 * p, fs, 16000) - test::toneDb (z.l, 300.0, fs, 16000);
    };
    for (auto type : { DriveType::tube, DriveType::tape, DriveType::transformer, DriveType::diode, DriveType::soft, DriveType::fold })
        test::check (partial (type, 60.0f, 3) > partial (type, 10.0f, 3) + 8.0f, juce::String (driveNames[(int) type]) + ": more amount, more partials");
    test::check (partial (DriveType::tube, 40.0f, 2) > -40.0f, "the tube makes a second partial");
    test::check (partial (DriveType::soft, 40.0f, 2) < -80.0f, "the soft curve is even on both sides");

    // a note that fades is held up by the drive all the same, and the next one after a rest is as loud as the first
    {
        Rig z;
        z.on (Fx::drive).s.driveType = DriveType::tube;
        z[driveAmount] = 80.0f;
        auto note = chord ({ 220.0 }, 1.5, fs, -16.0f);
        for (size_t i = 0; i < note.size(); ++i) note[i] *= (float) std::exp2 (-3.0 * (double) i / fs);                 // 18 dB a second
        z.play (note);
        const float first = test::rmsDb (z.l, 960, 4800), fallen = first - test::rmsDb (z.l, 52800, 57600);
        test::check (fallen < 13.0f && fallen > 3.0f, "19 dB of a fading note become " + text (fallen));
        z.silence (2.0);
        const size_t from = z.size();
        z.play (note);
        test::check (std::abs (test::rmsDb (z.l, from + 960, from + 4800) - first) < 1.5f, "the next note: " + text (test::rmsDb (z.l, from + 960, from + 4800)) + " after " + text (first));
    }

    // tone: a tilt around the middle
    const auto n = noise (1.0, fs, 0.01f);
    for (float tone : { -100.0f, 100.0f })
    {
        Rig z;
        z.on (Fx::drive).s.driveType = DriveType::soft;
        z[driveAmount] = 0.0f;
        z[driveTone] = tone;
        z.play (n);
        const Response h (n, z.l, fs, 8192);
        const float sign = tone > 0.0f ? 1.0f : -1.0f;
        test::check (std::abs (sign * h.at (10000.0) - 9.0f) < 1.0f && std::abs (sign * h.at (80.0) + 9.0f) < 1.0f && std::abs (h.at (900.0)) < 0.7f, "tone " + text (tone, 0) + ": " + text (h.at (80.0)) + " / " + text (h.at (900.0)) + " / " + text (h.at (10000.0)) + " dB");
    }
    for (int k = 0; k < 7; ++k)
        for (float amount : { 0.0f, 0.3f, 1.0f })
        {
            float most = 0.0f;
            bool fine = true;
            for (int i = -50; i <= 50; ++i) { const float y = Effects::driveCurve ((DriveType) k, amount, (float) i / 50.0f); fine = fine && std::isfinite (y) && std::abs (y) <= 1.0f; most = std::max (most, std::abs (y)); }
            test::check (fine && most > 0.5f && std::abs (Effects::driveCurve ((DriveType) k, amount, 0.0f)) < 1.0e-6f, juce::String (driveNames[k]) + ": the picture's curve fits its box");
        }
});

//==============================================================================
static test::Suite clicks ("effects: no clicks when anything changes", []
{
    const double fs = 48000.0;
    auto x = sine (110.0, 0.5, fs, 0.25f);
    // what a real click measures: the sine cut off
    Sound cut = x;
    for (size_t i = 12000 + 109; i < cut.size(); ++i) cut[i] = 0.0f;
    std::cout << "  a cut in the sine measures " << text (clickDb (cut, fs, 2000)) << " dB" << std::endl;

    // (its own beginning comes back from delays: it has to be smooth)
    auto begin = [] (Sound& s) { for (size_t i = 0; i < 2400; ++i) s[i] *= 0.5f - 0.5f * (float) std::cos (juce::MathConstants<double>::pi * (double) i / 2400.0); };
    begin (x);
    auto gentle = [] (Rig& z) { z[driveAmount] = 10.0f; z.s.driveType = DriveType::soft; z[phaserFeedback] = 30.0f; };
    float worst = -200.0f;
    juce::String where;
    auto measure = [&] (const juce::String& what, Rig& z, size_t from)
    {
        const float d = std::max (clickDb (z.l, fs, from), clickDb (z.r, fs, from));
        if (d > worst) { worst = d; where = what; }
        test::check (d < -78.0f, what + ": " + text (d) + " dB");
    };
    for (int f = 0; f < kNumFx; ++f)
    {
        Rig z;
        gentle (z);
        z.play (x);
        for (int k = 0; k < 3; ++k) { z.on ((Fx) f, k != 1); z.play (sine (110.0, 0.37, fs, 0.25f, std::fmod (110.0 * (double) z.size() / fs, 1.0))); }
        measure (fxNames()[f] + " on, off and on", z, 4000);
    }
    auto next = [&] (Rig& z, double seconds)
    {
        auto s = sine (110.0, seconds, fs, 0.25f, std::fmod (110.0 * (double) z.size() / fs, 1.0));
        if (z.size() == 0) begin (s);
        z.play (s);
    };
    {
        // every order it can be dragged to, everything on but the drive's and the reverb's noise floor kept low
        Rig z;
        gentle (z);
        everythingOn (z);
        juce::Random rng (8);
        next (z, 0.5);
        for (int k = 0; k < 12; ++k)
        {
            auto& o = z.s.patch.fxOrder;
            const int a = rng.nextInt (8), b = rng.nextInt (8);
            if (a < b) std::rotate (o.begin() + a, o.begin() + a + 1, o.begin() + b + 1); else std::rotate (o.begin() + b, o.begin() + a, o.begin() + a + 1);
            next (z, k % 3 == 0 ? 0.005 : 0.15);
        }
        for (int k = 0; k < 9; ++k) { std::swap (z.s.patch.fxOrder[1], z.s.patch.fxOrder[5]); next (z, k % 2 == 0 ? 0.004 : 0.05); }     // there and back in a hurry
        measure ("another order", z, 8000);
    }
    {
        Rig z;
        z.on (Fx::drive);
        z[driveAmount] = 5.0f;
        next (z, 0.1);
        for (int k = 0; k < 13; ++k) { z.s.driveType = (DriveType) (k % 6); next (z, k % 4 == 3 ? 0.006 : 0.12); }
        measure ("another drive type", z, 4000);
    }
    {
        Rig z;
        z.on (Fx::reverb);
        z[reverbMix] = 60.0f;
        for (int k = 0; k < 16; ++k) { z.s.reverbType = k % 8; next (z, 0.2); }
        measure ("another reverb type", z, 4000);
    }
    // every value from one end to the other at once
    const auto& ranges = TargetRanges::get();
    for (int k = 0; k < numFxT; ++k)
    {
        const bool drive = k <= driveMix, chorus = k >= chorusRate && k <= chorusMix, phaser = k >= phaserRate && k <= phaserMix, delay = k >= delayTime && k <= delayMix,
                   reverb = k >= reverbDecay && k <= reverbMix, eq = k >= eqLowGain && k <= eqHighFreq, comp = k >= compAmount && k <= compMix;
        Rig z;
        gentle (z);
        z.on (drive ? Fx::drive : chorus ? Fx::chorus : phaser ? Fx::phaser : delay ? Fx::delay : reverb ? Fx::reverb : eq ? Fx::eq : comp ? Fx::comp : Fx::width);
        z.s.delaySync = false;
        if (delay) z[delayMix] = 50.0f;
        if (eq) { z[eqLowGain] = 6.0f; z[eqMidGain] = 6.0f; z[eqHighGain] = 6.0f; }
        if (comp) { z[compAmount] = 60.0f; z[compAttack] = 20.0f; }
        next (z, 0.4);
        const float before = z.v[(size_t) (firstFx + k)];
        // (the drive all the way up is a square wave and full of highs: up to a third there)
        for (float to : { 1.0f, 0.0f, 1.0f })
        {
            if (k == driveAmount) to *= 0.3f;
            if (k == compAttack) to = 0.35f + 0.65f * to;
            z.v[(size_t) (firstFx + k)] = ranges.toPlain (firstFx + k, to);
            next (z, 0.3);
        }
        z.v[(size_t) (firstFx + k)] = before;
        next (z, 0.3);
        measure (target::id (firstFx + k) + " from end to end", z, 8000);
    }
    std::cout << "  the worst: " << where << " at " << text (worst) << " dB" << std::endl;
});

static test::Suite blocks ("effects: the block size makes no difference", []
{
    const double fs = 48000.0;
    const auto a = chord ({ 110.0, 164.8, 220.0 }, 12013.5 / fs, fs, -14.0f), b = chord ({ 82.4, 164.8, 330.0 }, 12013.5 / fs, fs, -14.0f);
    auto render = [&] (std::vector<int> sizes)
    {
        Rig z;
        everythingOn (z);
        juce::Random rng (4);
        for (int part = 0; part < 8; ++part)            // 12013 samples each: the changes come in the middle of cells
        {
            if (part == 2) z.on (Fx::phaser, false);
            if (part == 3) std::swap (z.s.patch.fxOrder[1], z.s.patch.fxOrder[4]);
            if (part == 4) z.s.driveType = DriveType::tape;
            if (part == 5) { z.on (Fx::phaser); z.s.reverbType = 2; }
            if (part > 0) shake (z, rng);
            z[delayFeedback] = std::min (z[delayFeedback], 80.0f);
            z.play (a, b, sizes);
        }
        return std::pair (z.l, z.r);
    };
    const auto whole = render ({ 512 });
    for (auto& sizes : std::vector<std::vector<int>> { { 1 }, { 32 }, { 480 }, { 7, 100, 333, 1, 512, 64 } })
    {
        const auto other = render (sizes);
        const float d = std::max (dbOf (test::peak (minus (whole.first, other.first))), dbOf (test::peak (minus (whole.second, other.second))));
        std::cout << "  blocks of " << sizes[0] << (sizes.size() > 1 ? ", ..." : "") << ": " << text (d) << " dB apart" << std::endl;
        test::check (d < -80.0f, "blocks of " + juce::String (sizes[0]) + ": " + text (d) + " dB apart");
    }
});

static test::Suite extremes ("effects: survives anything", []
{
    const float inf = std::numeric_limits<float>::infinity(), nan = std::numeric_limits<float>::quiet_NaN();
    for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        Rig z (fs);
        everythingOn (z);
        juce::Random rng ((int) fs);
        bool finite = true;
        for (int k = 0; k < 500; ++k)
        {
            shake (z, rng);
            if (rng.nextInt (4) == 0) z.on ((Fx) rng.nextInt (8), rng.nextInt (3) > 0);
            if (rng.nextInt (6) == 0) { z.s.driveType = (DriveType) rng.nextInt (7); z.s.reverbType = rng.nextInt (8); z.s.delaySync = rng.nextBool(); z.s.delayDivision = rng.nextInt (18); }
            if (rng.nextInt (6) == 0) std::swap (z.s.patch.fxOrder[(size_t) rng.nextInt (8)], z.s.patch.fxOrder[(size_t) rng.nextInt (8)]);
            if (rng.nextInt (20) == 0) z.v[(size_t) (firstFx + rng.nextInt (numFxT))] = rng.nextBool() ? nan : 1.0e30f;
            z.t.bpm = rng.nextInt (10) == 0 ? 0.0 : 20.0 + 300.0 * rng.nextDouble();
            const int n = 1 + rng.nextInt (512);
            const float level = std::pow (10.0f, (float) rng.nextInt (7) - 3.0f);
            Sound l = noise ((n + 0.5) / fs, fs, level, k), r = l;
            if (rng.nextInt (10) == 0) l[0] = nan;
            if (rng.nextInt (10) == 0) r[l.size() / 2] = inf;
            if (rng.nextInt (10) == 0) l[l.size() / 2] = -1.0e30f;
            if (rng.nextInt (10) == 0) std::fill (l.begin(), l.end(), 1.0e-39f);
            bool any = false;                           // (with all of them off nothing is touched, and nothing is mended)
            for (bool o : z.s.fxOn) any = any || o;
            z.fx.process (l.data(), r.data(), (int) l.size(), z.s, z.v, z.t);
            finite = finite && (! any || (test::allFinite (l) && test::allFinite (r)));
        }
        test::check (finite, "finite at " + juce::String (fs));
        // and it plays on as if nothing had been
        z.v = z.s.base;
        everythingOn (z);
        z.play (sine (220.0, 1.0, fs, 0.2f));
        const float level = test::rmsDb (z.l, z.size() - (size_t) (0.2 * fs));
        test::check (test::allFinite (z.l) && level > -40.0f && level < 12.0f, "sound again at " + juce::String (fs) + ": " + text (level) + " dB");
    }
    // as the engine may call it: never while silent, with whatever has changed meanwhile
    {
        Rig z;
        everythingOn (z);
        z[delayFeedback] = 0.0f;
        z[reverbDecay] = 0.2f;
        z.play (sine (220.0, 0.1, 48000.0));
        for (int k = 0; k < 200 && ! z.fx.isSilent(); ++k) z.silence (0.05);
        for (auto& m : z.fx.level) test::check (m.load() < 0.002f, "the meters are down when it says it is silent");
        z.on (Fx::reverb, false).on (Fx::delay, false).on (Fx::drive, false);
        std::swap (z.s.patch.fxOrder[1], z.s.patch.fxOrder[6]);
        z[eqLowGain] = 12.0f;
        const size_t from = z.size();
        z.play (sine (60.0, 0.2, 48000.0));
        test::check (test::allFinite (z.l) && test::peak (Sound (z.l.begin() + (long) from, z.l.end())) > 0.2f, "sounds at once with new settings");
    }
    // the loop turned all the way up stays where it is
    Rig z;
    z.on (Fx::delay);
    z.s.delaySync = false;
    z[delayTime] = 20.0f;
    z[delayFeedback] = 100.0f;
    z[delayMix] = 100.0f;
    for (float tone : { 0.0f, -100.0f, 100.0f }) { z[delayTone] = tone; z.play (noise (3.0, 48000.0, 1.0f)); }
    test::check (test::peak (z.l) < 8.0f, "feedback of 100 %: " + text (test::peak (z.l), 2) + " at most");
});

static test::Suite silent ("effects: falls silent, and costs nothing then", []
{
    const double fs = 48000.0;
    for (int f = 0; f <= kNumFx; ++f)
    {
        Rig z;
        if (f < kNumFx) z.on ((Fx) f); else everythingOn (z);
        z[reverbDecay] = 1.0f;
        test::check (z.fx.isSilent(), "silent before the first note");
        z.play (chord ({ 110.0, 220.0 }, 0.3, fs, -12.0f));
        test::check (! z.fx.isSilent(), "rings with a note");
        const double tail = z.fx.getTailSeconds (z.s);
        double took = 0.0;
        while (! z.fx.isSilent() && took < 30.0) { z.silence (0.05); took += 0.05; }
        const auto name = f < kNumFx ? fxNames()[f] : juce::String ("all");
        std::cout << "  " << name << ": silent after " << text ((float) took, 2) << " s, tail said to be " << text ((float) tail, 2) << " s" << std::endl;
        // the tail is counted to -60 dB, silence is -90 or -120
        test::check (z.fx.isSilent() && took < 2.6 * tail + 1.6, name + " falls silent");
        const size_t from = z.size();
        z.silence (0.1);
        test::check (test::peak (Sound (z.l.begin() + (long) from, z.l.end())) < 1.0e-6f, name + ": silence is silence");
        // and it sounds the next time as it did the first
        z.play (sine (220.0, 0.1, fs));
        test::check (! z.fx.isSilent() && test::rmsDb (z.l, z.size() - 2400) > -30.0f, name + " wakes up");
    }
    Rig z;
    everythingOn (z);
    z[reverbDecay] = 0.3f;
    z[delayFeedback] = 0.0f;
    z.play (sine (220.0, 0.1, fs));
    z.silence (6.0);
    test::check (z.fx.isSilent(), "all silent");
    const Sound none (48000, 0.0f);
    const double before = test::threadMs();
    z.play (none);
    const double ns = (test::threadMs() - before) * 1.0e6 / 48000.0;
    std::cout << "  all on, asleep: " << text ((float) ns) << " ns per sample" << std::endl;
    test::check (ns < 60.0, "asleep it costs next to nothing");
});

//==============================================================================
static test::Suite delays ("effects: the delay keeps time to the sample", []
{
    auto echoes = [] (Rig& z, double seconds) { Sound x ((size_t) (seconds * z.fs), 0.0f); x[100] = 0.5f; z.play (x); };
    for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        struct Case { bool sync; const char* division; double bpm; float ms; double expected; };
        for (auto& c : { Case { true, "1/8 D", 120.0, 0.0f, 0.375 }, Case { true, "1/4 T", 93.0, 0.0f, 60.0 / 93.0 * 2.0 / 3.0 }, Case { false, "1/4", 120.0, 300.0f, 0.3 },
                         Case { false, "1/4", 120.0, 1.0f, 0.001 }, Case { false, "1/4", 120.0, 2000.0f, 2.0 },
                         Case { true, "2 bars", 120.0, 0.0f, 4.0 }, Case { true, "4 bars", 120.0, 0.0f, 8.0 }, Case { true, "8 bars", 110.0, 0.0f, 32.0 * 60.0 / 110.0 }, Case { true, "8 bars", 60.0, 0.0f, 32.0 },
                         Case { true, "8 bars", 45.0, 0.0f, 32.0 }, Case { true, "4 bars", 25.0, 0.0f, 32.0 } })        // what does not fit is held at the longest, not halved
        {
            if (c.expected > 5.0 && (fs > 100000.0 || fs < 48000.0)) continue;          // (a minute of sound each)
            Rig z (fs);
            z.on (Fx::delay);
            z.s.delaySync = c.sync;
            z.s.delayDivision = divisionIndex (c.division);
            z.t.bpm = c.bpm;
            z[delayTime] = c.ms;
            z[delayWidth] = z[delayTone] = 0.0f;
            z[delayMix] = 100.0f;
            z[delayFeedback] = 50.0f;
            echoes (z, 2.3 * c.expected + 0.05);
            const double wanted = c.expected * fs;
            const auto found = loudestAt (z.l, 101, z.size());
            // between two samples: the centre of the echo
            double moment = 0.0, sum = 0.0;
            for (size_t i = found - 6; i <= found + 6; ++i) { moment += (double) i * z.l[i]; sum += z.l[i]; }
            const double at = moment / sum - 100.0;
            test::check (std::abs (at - wanted) < 0.04, juce::String (fs) + " " + c.division + ": " + juce::String (at, 3) + " samples instead of " + juce::String (wanted, 3));
            const auto second = loudestAt (z.l, found + 7, z.size());
            const double ratio = (double) z.l[second] / z.l[found];
            if (std::abs (wanted - std::round (wanted)) < 1.0e-6)
                test::check (std::abs ((double) second - 100.0 - 2.0 * wanted) < 1.5 && ratio > 0.4 && ratio < 0.52, juce::String (fs) + ": the second echo in time, at " + juce::String (ratio, 2));
        }
    }
    // from one side to the other
    {
        Rig z;
        z.on (Fx::delay);
        z.s.delaySync = false;
        z[delayTime] = 100.0f;
        z[delayWidth] = 100.0f;
        z[delayMix] = 100.0f;
        z[delayTone] = 0.0f;
        z[delayFeedback] = 70.0f;
        echoes (z, 0.5);
        for (int k = 1; k <= 4; ++k)
        {
            const auto i = (size_t) (100 + 4800 * k);
            const float left = std::abs (z.l[i]), right = std::abs (z.r[i]);
            test::check (k % 2 == 1 ? left > 0.05f && right < 0.001f : right > 0.05f && left < 0.001f, "echo " + juce::String (k) + " on its side: " + text (left, 3) + " / " + text (right, 3));
        }
    }
    // each round goes through the tone filter
    for (float tone : { -60.0f, 60.0f })
    {
        Rig z;
        z.on (Fx::delay);
        z.s.delaySync = false;
        z[delayTime] = 200.0f;
        z[delayWidth] = 0.0f;
        z[delayMix] = 100.0f;
        z[delayTone] = tone;
        z[delayFeedback] = 80.0f;
        Sound x = noise (0.2, 48000.0, 0.1f);
        x.resize (48000, 0.0f);
        z.play (x);
        auto band = [&] (int k, bool high) { const Sound part (z.l.begin() + 9600 * k, z.l.begin() + 9600 * (k + 1)); return high ? test::bandDb (part, 5000.0, 15000.0, 48000.0) : test::bandDb (part, 40.0, 200.0, 48000.0); };
        const float first = band (1, true) - band (1, false), third = band (3, true) - band (3, false);
        test::check (tone < 0.0f ? third < first - 6.0f : third > first + 6.0f, "tone " + text (tone, 0) + ": the third echo differs by " + text (third - first) + " dB");
    }
    // another time: the pitch bends as on tape, and lands
    {
        Rig z;
        z.on (Fx::delay);
        z.s.delaySync = false;
        z[delayTime] = 200.0f;
        z[delayMix] = 100.0f;
        z[delayFeedback] = 0.0f;
        z.play (sine (440.0, 1.0, 48000.0));
        const size_t from = z.size();
        z[delayTime] = 500.0f;
        z.play (sine (440.0, 1.5, 48000.0, 0.25f, std::fmod (440.0 * (double) from / 48000.0, 1.0)));
        test::check (test::largestStep (z.l, from) < 0.04f, "no jump: " + text (test::largestStep (z.l, from), 4));
        auto pitch = [&] (size_t at) { int crossings = 0; for (size_t i = at; i < at + 9600; ++i) crossings += z.l[i - 1] < 0.0f && z.l[i] >= 0.0f; return crossings * 5.0; };
        test::check (pitch (from + 4800) < 300.0 && std::abs (pitch (z.size() - 12000) - 440.0) < 6.0, "bends down to " + text ((float) pitch (from + 4800), 0) + " Hz and back to " + text ((float) pitch (z.size() - 12000), 0));
        z[delayTime] = 200.0f;
        Sound x (48000, 0.0f);
        z.play (x);
        x[100] = 0.5f;
        const size_t start = z.size();
        z.play (x);
        test::check (loudestAt (z.l, start, z.size()) == start + 100 + 9600, "exact again afterwards");
    }
    // from a short time to one of many seconds and back: the head is lifted, nobody hears the tape run for half a minute, nothing clicks
    {
        Rig z;
        z.on (Fx::delay);
        z.s.delayDivision = divisionIndex ("1/4");
        z[delayMix] = 100.0f;
        z[delayFeedback] = 0.0f;
        z[delayWidth] = 0.0f;
        auto tone = [&] (double seconds) { z.play (sine (440.0, seconds, 48000.0, 0.25f, std::fmod (440.0 * (double) z.size() / 48000.0, 1.0))); };
        tone (1.5);
        size_t from = z.size();
        z.s.delayDivision = divisionIndex ("2 bars");
        tone (3.8);
        test::check (test::rmsDb (z.l, from + 4800, from + 96000) < -100.0f, "nothing was played four seconds ago: " + text (test::rmsDb (z.l, from + 4800, from + 96000)));
        test::check (std::abs (test::rmsDb (z.l, z.size() - 4800) + 15.05f) < 0.3f, "then it is there: " + text (test::rmsDb (z.l, z.size() - 4800)));
        z.s.delayDivision = divisionIndex ("1/4");
        tone (0.5);
        test::check (std::abs (test::rmsDb (z.l, z.size() - 4800) + 15.05f) < 0.3f, "and at once with the short time: " + text (test::rmsDb (z.l, z.size() - 4800)));
        const float click = clickDb (Sound (z.l.begin() + (long) from, z.l.end()), 48000.0, 480);
        test::check (click < -70.0f, "the head comes down softly: " + text (click) + " dB");
    }
    test::check (std::abs (Rig().fx.getTailSeconds (Rig::defaults())) < 1.0e-9, "nothing on, no tail");
});

static test::Suite choruses ("effects: the chorus is wide, smooth and does not ring", []
{
    const double fs = 48000.0;
    const auto x = noise (6.0, fs, 0.1f);
    for (float ms : { 3.0f, 8.0f, 20.0f })
    {
        Rig z;
        z.on (Fx::chorus);
        z[chorusMix] = 100.0f;
        z[chorusDelay] = ms;
        z.play (x);
        const Response h (x, z.l, fs, 16000);
        float lowest = 100.0f, highest = -100.0f;
        for (double hz = 300.0; hz < 15000.0; hz *= 1.19) { const float d = h.at (hz, 0.12); lowest = std::min (lowest, d); highest = std::max (highest, d); }
        double lr = 0.0, ll = 0.0, rr = 0.0;
        for (size_t i = 16000; i < z.size(); ++i) { lr += (double) z.l[i] * z.r[i]; ll += (double) z.l[i] * z.l[i]; rr += (double) z.r[i] * z.r[i]; }
        const double same = lr / std::sqrt (ll * rr);
        std::cout << "  " << ms << " ms: " << text (lowest) << " .. " << text (highest) << " dB between 300 Hz and 15 kHz, sides alike " << text ((float) same, 2) << ", 50 Hz " << text (h.at (50.0)) << " dB" << std::endl;
        test::check (highest - lowest < 7.0f && highest < 4.0f, "no peak stands out: " + text (highest) + " dB");
        test::check (same < 0.45, "wide from a mono sound: " + text ((float) same, 2));
        test::check (std::abs (h.at (50.0)) < 1.5f, "the lows stay: " + text (h.at (50.0)) + " dB");
    }
    // the copies bend the pitch a little, and not further when they turn faster
    for (float rate : { 0.5f, 5.0f })
    {
        Rig z;
        z.on (Fx::chorus);
        z[chorusMix] = 100.0f;
        z[chorusDepth] = 100.0f;
        z[chorusRate] = rate;
        z.play (sine (2000.0, 4.0, fs));
        const float around = test::bandDb (z.l, 1950.0, 2050.0, fs, 32000), outside = std::max (test::bandDb (z.l, 1000.0, 1880.0, fs, 32000), test::bandDb (z.l, 2120.0, 4000.0, fs, 32000));
        test::check (outside < around - 26.0f, "at " + text (rate) + " Hz the sound stays within a semitone: " + text (outside - around) + " dB outside");
        const float dirt = test::bandDb (z.l, 5000.0, 20000.0, fs, 32000) - around;
        test::check (dirt < -80.0f, "the interpolation is clean: " + text (dirt) + " dB");
    }
});

static test::Suite phasers ("effects: the phaser sweeps, sings and stays in bounds", []
{
    const double fs = 48000.0;
    const auto x = noise (3.0, fs, 0.1f);
    auto still = [&] (float feedback, float mix) { Rig z; z.on (Fx::phaser); z[phaserDepth] = 0.0f; z[phaserFeedback] = feedback; z[phaserMix] = mix; z[phaserCentre] = 1000.0f; z.play (x); return z.l; };
    {
        const Response h (x, still (0.0f, 50.0f), fs, 16000);
        // four holes where eight stages turn by 180, 540, 900 and 1260 degrees
        for (double at : { 0.1989, 0.6682, 1.4966, 5.0273 })
        {
            const double w = std::tan (juce::MathConstants<double>::pi * 1000.0 / fs) * at, hz = std::atan (w) * fs / juce::MathConstants<double>::pi;
            test::check (h.at (hz, 0.012) < -14.0f, "a hole at " + text ((float) hz, 0) + " Hz: " + text (h.at (hz, 0.012)) + " dB");
        }
        test::check (h.at (414.0, 0.02) > 1.5f && h.at (2400.0, 0.02) > 1.5f, "and hills between them");
    }
    for (float feedback : { -100.0f, 100.0f })
    {
        const Response h (x, still (feedback, 100.0f), fs, 16000);
        float highest = -100.0f, where = 0.0f;
        for (double hz = 100.0; hz < 12000.0; hz *= 1.01) if (h.at (hz, 0.01) > highest) { highest = h.at (hz, 0.01); where = (float) hz; }
        std::cout << "  feedback " << feedback << " %: +" << text (highest) << " dB at " << text (where, 0) << " Hz, 30 Hz " << text (h.at (30.0)) << " dB, 18 kHz " << text (h.at (18000.0)) << " dB" << std::endl;
        test::check (highest > 5.0f && highest < 22.0f && h.at (30.0) < 3.0f && h.at (18000.0) < 6.0f, "it sings in the middle only");
    }
    {
        Rig z;
        z.on (Fx::phaser);
        z[phaserRate] = 1.0f;
        z[phaserDepth] = 100.0f;
        z.play (x);
        double lr = 0.0, ll = 0.0, rr = 0.0;
        for (size_t i = 0; i < z.size(); ++i) { lr += (double) z.l[i] * z.r[i]; ll += (double) z.l[i] * z.l[i]; rr += (double) z.r[i] * z.r[i]; }
        test::check (lr / std::sqrt (ll * rr) < 0.85, "the sides sweep apart");
    }
});

static test::Suite reverbs ("effects: every reverb rings as long as it says, after its pre-delay", []
{
    const double fs = 48000.0;
    for (int type = 0; type < st::dsp::Reverb::kNumTypes; ++type)
    {
        Rig z;
        z.on (Fx::reverb).s.reverbType = type;
        z[reverbDecay] = 2.0f;
        z[reverbMix] = 100.0f;
        z[reverbPredelay] = 100.0f;
        Sound x = noise (0.02, fs, 0.5f);
        x.resize ((size_t) (3.0 * fs), 0.0f);
        z.play (x);
        const auto name = st::dsp::Reverb::getTypeNames()[type];
        test::check (test::peak (Sound (z.l.begin(), z.l.begin() + (long) (0.0995 * fs))) < 1.0e-5f, name + ": nothing before the pre-delay");
        test::check (test::rmsDb (z.l, (size_t) (0.1 * fs), (size_t) (0.4 * fs)) > -60.0f, name + ": sounds after it");
        const float early = test::rmsDb (z.l, (size_t) (0.6 * fs), (size_t) (0.9 * fs)), late = test::rmsDb (z.l, (size_t) (1.6 * fs), (size_t) (1.9 * fs));
        test::check (std::abs ((early - late) - 30.0f) < 9.0f, name + ": falls by " + text (early - late) + " dB in a second of 30");
    }
});

static test::Suite eqs ("effects: the EQ does what its curve shows", []
{
    juce::Random rng (12);
    for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
        for (int k = 0; k < 4; ++k)
        {
            Rig z (fs);
            z.on (Fx::eq);
            const auto& ranges = TargetRanges::get();
            for (int e = eqLowGain; e <= eqHighFreq; ++e) z.v[(size_t) (firstFx + e)] = ranges.toPlain (firstFx + e, k == 0 ? 1.0f : rng.nextFloat());
            // a soft click in, its spectrum out (a loud one, 18 dB louder at the top, is not as drawn: see below)
            Sound x ((size_t) (0.5 * fs), 0.0f);
            x[0] = 0.01f;
            z.play (x);
            float worst = 0.0f;
            for (double hz = 25.0; hz < std::min (20000.0, 0.47 * fs); hz *= 1.3)
            {
                std::complex<double> sum;
                for (size_t i = 0; i < x.size(); ++i) sum += (double) z.l[i] * std::polar (1.0, -juce::MathConstants<double>::twoPi * hz * (double) i / fs);
                worst = std::max (worst, std::abs ((float) (20.0 * std::log10 (100.0 * std::abs (sum))) - Effects::eqResponseDb (z.v, (float) hz, fs)));
            }
            test::check (worst < 0.05f, "at " + juce::String (fs) + ": " + text (worst, 3) + " dB from the picture");
        }
    Rig z;
    z[eqLowGain] = 12.0f; z[eqLowFreq] = 200.0f; z[eqMidGain] = -9.0f; z[eqMidFreq] = 2000.0f; z[eqMidQ] = 4.0f; z[eqHighGain] = 6.0f; z[eqHighFreq] = 9000.0f;
    test::check (std::abs (Effects::eqResponseDb (z.v, 20.0f, 48000.0) - 12.0f) < 0.4f && std::abs (Effects::eqResponseDb (z.v, 2000.0f, 48000.0) + 9.0f) < 0.4f
                 && std::abs (Effects::eqResponseDb (z.v, 20000.0f, 48000.0) - 6.0f) < 0.8f, "and that is what its knobs say");
    test::check (std::abs (Effects::eqResponseDb (z.v, 15000.0f, 48000.0) - Effects::eqResponseDb (z.v, 15000.0f, 192000.0)) < 0.4f, "at any sample rate");
});

static test::Suite silks ("effects: a boosted top gives way where it would be harsh, and only there", []
{
    for (double fs : { 44100.0, 48000.0, 96000.0 })
    {
        const auto dense = noise (2.0, fs, 0.2f, 21), saws = chord ({ 110.0, 164.8, 220.0, 277.2 }, 2.0, fs, -15.0f);
        Sound soft = dense, ticks (dense.size());
        for (auto& e : soft) e *= 0.005f;
        for (size_t i = 0; i < ticks.size(); ++i) ticks[i] = dense[i] * (float) std::exp (-std::fmod ((double) i / fs, 0.25) / 0.006);
        // how far the sound ends up from the picture
        auto off = [&] (const Sound& x, float gain, double hz, float low = 0.0f)
        {
            Rig z (fs);
            z.on (Fx::eq);
            z[eqHighGain] = gain;
            z[eqHighFreq] = 6000.0f;
            z[eqLowGain] = low;
            z.play (x);
            return Response (x, z.l, fs, (size_t) (0.6 * fs)).at (hz) - Effects::eqResponseDb (z.v, (float) hz, fs);
        };
        juce::String line = juce::String (fs) + " Hz, 12 kHz against the picture: dense noise";
        for (float gain : { 3.0f, 6.0f, 9.0f, 18.0f })
        {
            const float d = off (dense, gain, 12000.0);
            line << " " << text (d);
            test::check (d < -0.25f * std::min (gain, 9.0f) && d > -0.5f * gain - 0.2f && d > -5.2f, "+" + text (gain, 0) + " dB on dense highs: " + text (d) + " dB");
        }
        const float saw = off (saws, 9.0f, 12000.0), quiet = off (soft, 9.0f, 12000.0), brief = off (ticks, 9.0f, 12000.0);
        line << ", saws " << text (saw) << ", at -60 dBFS " << text (quiet, 2) << ", ticks " << text (brief);
        std::cout << "  " << line << std::endl;
        test::check (saw < -1.0f && saw > -4.0f, "a chord of saws: " + text (saw) + " dB");
        test::check (std::abs (quiet) < 0.1f, "at a low level it is as drawn: " + text (quiet, 2) + " dB");
        test::check (std::abs (brief) < 1.2f && brief > off (dense, 9.0f, 12000.0) + 1.5f, "what is over at once keeps its air: " + text (brief) + " dB");
        test::check (std::abs (off (dense, 9.0f, 300.0, 6.0f)) < 0.1f, "the mids stay out of it");
        test::check (std::abs (off (dense, -9.0f, 12000.0)) < 0.1f && std::abs (off (dense, 0.0f, 12000.0, 9.0f)) < 0.1f, "a cut and a flat top are as drawn, however dense");
    }
});

static test::Suite comps ("effects: the compressor makes denser, not louder", []
{
    const double fs = 48000.0;
    const auto x = chord ({ 110.0, 164.8, 220.0, 277.2 }, 1.5, fs, -15.0f);
    // loud and soft notes in turn
    Sound steps (96000);
    for (size_t i = 0; i < steps.size(); ++i) steps[i] = x[i % x.size()] * ((i / 24000) % 2 == 0 ? 1.4f : 0.25f);
    const float spreadIn = test::rmsDb (steps, 48000 + 12000, 72000) - test::rmsDb (steps, 72000 + 12000, 96000);
    float spreadBefore = 1000.0f;
    for (float amount : { 0.0f, 25.0f, 50.0f, 75.0f, 100.0f })
    {
        Rig z;
        z.on (Fx::comp);
        z[compAmount] = amount;
        z.play (x);
        const float more = loudness (z.l, z.r, fs, 24000) - loudness (x, x, fs, 24000);
        Rig y;
        y.on (Fx::comp);
        y[compAmount] = amount;
        y.play (steps);
        const float spread = test::rmsDb (y.l, 48000 + 12000, 72000) - test::rmsDb (y.l, 72000 + 12000, 96000);
        std::cout << "  " << amount << " %: " << text (more) << " dB louder, " << text (z.fx.compGainDb.load()) << " dB shown, " << text (spreadIn) << " dB between two notes become " << text (spread) << std::endl;
        test::check (std::abs (more) < 1.0f, "as loud at " + text (amount, 0) + " %: " + text (more));
        test::check (spread < spreadBefore - 0.8f, "and closer together: " + text (spread) + " dB");
        spreadBefore = spread;
        if (amount <= 0.0f) test::check (std::abs (spread - spreadIn) < 0.001f && std::abs (z.fx.compGainDb.load()) < 0.01f, "nothing at 0 %");
        else test::check (z.fx.compGainDb.load() < -0.5f, "the picture shows it");
    }
    // attack and release: how long the gain takes for most of its way after a step of 20 dB
    for (float attack : { 1.0f, 30.0f })
        for (float release : { 50.0f, 400.0f })
        {
            Rig z;
            z.on (Fx::comp);
            z[compAmount] = 80.0f;
            z[compAttack] = attack;
            z[compRelease] = release;
            Sound s = sine (3000.0, 2.0, fs, 0.5f);
            for (size_t i = 0; i < s.size(); ++i) if (i < 24000 || i > 48000) s[i] *= 0.05f;
            z.play (s);
            auto gain = [&] (size_t at) { float a = 0.0f, b = 0.0f; for (size_t i = at; i < at + 16; ++i) { a += z.l[i] * z.l[i]; b += s[i] * s[i]; } return 10.0f * std::log10 (a / b); };
            auto time = [&] (size_t from, size_t to) { const float g0 = gain (from + 1), g1 = gain (to); for (size_t i = from + 1; i < to; i += 8) if (std::abs (gain (i) - g0) > 0.632f * std::abs (g1 - g0)) return 1000.0f * (float) (i - from) / (float) fs; return 1.0e9f; };
            const float a = time (24000, 47900), r = time (48001, 95000);
            std::cout << "  attack " << attack << " ms: " << text (a) << ", release " << release << " ms: " << text (r) << std::endl;
            test::check (a > 0.6f * attack && a < 1.7f * attack + 0.5f && r > 0.7f * release && r < 1.8f * release, "attack and release take as long as they say");
        }
    // both sides move together
    Rig z;
    z.on (Fx::comp);
    z[compAmount] = 90.0f;
    Sound quiet = x;
    for (auto& s : quiet) s *= 0.2f;
    z.play (x, quiet);
    const float apart = test::rmsDb (z.l, 24000) - test::rmsDb (z.r, 24000);
    test::check (std::abs (apart - 13.98f) < 0.1f, "the image stays (but for the colour of the louder side): " + text (apart, 2) + " dB apart");
});

static test::Suite glues ("effects: the compressor holds a bass without crackling, lets the rest be, and has a colour", []
{
    const double fs = 48000.0;
    auto played = [&] (const Sound& x, float amount, float attack, float release)
    {
        Rig z;
        z.on (Fx::comp);
        z[compAmount] = amount;
        z[compAttack] = attack;
        z[compRelease] = release;
        z.play (x);
        return std::pair (z.l, z.fx.compGainDb.load());
    };
    // the fastest there is, all the way in: a bass note gets the second and third partial of the iron and nothing else
    for (double hz : { 35.0, 50.0, 80.0 })
    {
        const auto [y, held] = played (sine (hz, 2.0, fs, 0.5f), 100.0f, 0.1f, 5.0f);
        const float tone = test::toneDb (y, hz, fs, 48000), second = test::toneDb (y, 2.0 * hz, fs, 48000) - tone, third = test::toneDb (y, 3.0 * hz, fs, 48000) - tone;
        const float fifth = test::toneDb (y, 5.0 * hz, fs, 48000) - tone, above = test::bandDb (y, 1000.0, 20000.0, fs, 48000) - tone;
        std::cout << "  " << hz << " Hz held down by " << text (-held) << " dB: second partial " << text (second) << ", third " << text (third) << ", fifth " << text (fifth) << ", above 1 kHz " << text (above) << " dB" << std::endl;
        test::check (held < -8.0f && second < -30.0f && third < -30.0f && fifth < -50.0f && above < -90.0f, text ((float) hz, 0) + " Hz stays a sine");
    }
    // a deep saw is as bright afterwards: its gain does not follow its swings
    {
        const auto x = chord ({ 41.2 }, 2.0, fs, -12.0f);
        const auto y = played (x, 60.0f, 0.1f, 5.0f).first;
        const Response h (x, y, fs, 48000);
        test::check (std::abs (h.at (8000.0) - h.at (250.0)) < 0.4f, "a saw at 41 Hz: " + text (h.at (8000.0) - h.at (250.0), 2) + " dB brighter");
    }
    // thumps at 50 Hz under a held chord
    {
        auto high = chord ({ 880.0, 1108.7, 1318.5 }, 3.0, fs, -24.0f), x = high;
        for (size_t i = 0; i < x.size(); ++i)
        {
            const double at = std::fmod ((double) i / fs, 0.5);
            x[i] += 0.7f * (float) (std::sin (juce::MathConstants<double>::twoPi * 50.0 * at) * std::exp (-at / 0.12));
        }
        const auto y = played (x, 45.0f, 1.0f, 100.0f).first;
        float least = 100.0f, most = -100.0f;
        for (long i = 48000; i + 4800 <= (long) x.size(); i += 1200)
        {
            const float g = test::bandDb (Sound (y.begin() + i, y.begin() + i + 4800), 800.0, 12000.0, fs) - test::bandDb (Sound (high.begin() + i, high.begin() + i + 4800), 800.0, 12000.0, fs);
            least = std::min (least, g);
            most = std::max (most, g);
        }
        std::cout << "  a chord over thumps moves by " << text (most - least) << " dB" << std::endl;
        test::check (most - least < 5.0f, "the bass does not pump the rest: " + text (most - least) + " dB");
    }
    // the colour: of the low mids, more of it the more is held, and nothing where there was nothing
    {
        auto partial = [&] (double hz, float amount) { const auto y = played (sine (hz, 1.0, fs, 0.35f), amount, 10.0f, 100.0f).first; return test::toneDb (y, 2.0 * hz, fs, 24000) - test::toneDb (y, hz, fs, 24000); };
        const float little = partial (150.0, 25.0f), much = partial (150.0, 90.0f);
        test::check (much > -48.0f && much < -30.0f && much > little + 6.0f, "it warms as it works: " + text (little) + " and " + text (much) + " dB");
        test::check (partial (3000.0, 90.0f) < -65.0f, "it leaves the highs alone: " + text (partial (3000.0, 90.0f)) + " dB");
    }
    // a slow attack lets the beginning through
    {
        Sound x = sine (1000.0, 0.6, fs, 0.5f);
        for (size_t i = 0; i < 9600; ++i) x[i] = 0.0f;
        const auto slow = played (x, 70.0f, 30.0f, 100.0f).first, fast = played (x, 70.0f, 0.3f, 100.0f).first;
        const float through = test::rmsDb (slow, 9600, 9600 + 144) - test::rmsDb (slow, 24000), caught = test::rmsDb (fast, 9600 + 96, 9600 + 240) - test::rmsDb (fast, 24000);
        test::check (through > 6.0f && std::abs (caught) < 1.0f, "a beginning stands out by " + text (through) + " dB after 30 ms, " + text (caught) + " dB after 0.3 ms");
    }
    // a short peak is forgotten at once, a long passage is not
    {
        auto left = [&] (double seconds)
        {
            Rig z;
            z.on (Fx::comp);
            z[compAmount] = 70.0f;
            z[compAttack] = 1.0f;
            z[compRelease] = 60.0f;
            z.play (sine (500.0, seconds, fs, 0.5f));
            const float full = z.fx.compGainDb.load();
            z.play (sine (500.0, 0.25, fs, 0.005f));
            return z.fx.compGainDb.load() / full;
        };
        const float peak = left (0.05), passage = left (3.0);
        std::cout << "  after four releases " << text (100.0f * peak, 0) << " % of a peak are left, " << text (100.0f * passage, 0) << " % of a passage" << std::endl;
        test::check (peak < 0.1f && passage > 0.2f && passage < 0.5f, "it lets go in two stages");
    }
});

static test::Suite widths ("effects: the width moves the sides, not the middle, and keeps the bass in it", []
{
    const double fs = 48000.0;
    const auto m = noise (2.0, fs, 0.1f, 5), s = noise (2.0, fs, 0.1f, 6);
    Sound l (m.size()), r (m.size());
    for (size_t i = 0; i < m.size(); ++i) { l[i] = m[i] + s[i]; r[i] = m[i] - s[i]; }
    for (float width : { 0.0f, 100.0f, 200.0f })
    {
        Rig z;
        z.on (Fx::width);
        z[widthWidth] = width;
        z[widthMono] = 150.0f;
        z.play (l, r);
        Sound mid (m.size()), side (m.size());
        for (size_t i = 0; i < m.size(); ++i) { mid[i] = 0.5f * (z.l[i] + z.r[i]); side[i] = 0.5f * (z.l[i] - z.r[i]); }
        const Response hm (m, mid, fs, 8192), hs (s, side, fs, 8192);
        for (double hz : { 40.0, 150.0, 400.0, 3000.0, 15000.0 }) test::check (std::abs (hm.at (hz)) < 0.1f, "the middle at " + text ((float) hz, 0) + " Hz: " + text (hm.at (hz), 2) + " dB");
        if (width <= 0.0f) { test::check (test::peak (side) < 1.0e-7f, "0 %: mono"); continue; }
        const float wanted = dbOf (width * 0.01f);
        test::check (std::abs (hs.at (1000.0) - wanted) < 0.1f && std::abs (hs.at (10000.0) - wanted) < 0.1f, text (width, 0) + " %: sides at " + text (hs.at (1000.0), 2) + " dB");
        test::check (hs.at (40.0) < wanted - 35.0f, "no sides at 40 Hz: " + text (hs.at (40.0)) + " dB");
        if (width < 101.0f)
        {
            // what was on one side is still there: the other one stays empty above the bass
            Rig one;
            one.on (Fx::width);
            one[widthWidth] = width;
            one[widthMono] = 150.0f;
            one.play (m, Sound (m.size(), 0.0f));
            const Response left (m, one.l, fs, 8192), right (m, one.r, fs, 8192);
            test::check (std::abs (left.at (800.0)) < 0.05f && right.at (800.0) < -35.0f && right.at (5000.0) < -60.0f, "100 %: a sound on the left stays there: " + text (right.at (800.0)) + " dB on the right");
        }
    }
});

static test::Suite blooms ("effects: the width opens what is nearly mono, and in mono it is gone", []
{
    for (double fs : { 44100.0, 48000.0, 96000.0 })
    {
        const auto x = chord ({ 130.8, 196.0, 261.6, 329.6 }, 2.0, fs, -15.0f);
        auto wide = [&] (const Sound& l, const Sound& r, float width) { Rig z (fs); z.on (Fx::width); z[widthWidth] = width; z[widthMono] = 120.0f; z.play (l, r); return std::pair (z.l, z.r); };
        auto middle = [] (const std::pair<Sound, Sound>& y) { Sound m (y.first.size()); for (size_t i = 0; i < m.size(); ++i) m[i] = 0.5f * (y.first[i] + y.second[i]); return m; };
        auto sides = [] (const std::pair<Sound, Sound>& y) { Sound s (y.first.size()); for (size_t i = 0; i < s.size(); ++i) s[i] = 0.5f * (y.first[i] - y.second[i]); return s; };
        const size_t from = (size_t) (0.5 * fs);
        const auto narrow = wide (x, x, 100.0f);
        test::check (narrow.first == narrow.second, "100 %: what is mono stays it");
        const auto alone = middle (narrow);
        juce::String line = juce::String (fs) + " Hz, sides of a mono chord:";
        float before = -200.0f;
        for (float width : { 110.0f, 125.0f, 150.0f, 200.0f })
        {
            const auto y = wide (x, x, width);
            const auto m = middle (y), s = sides (y);
            const Response h (x, s, fs, from);
            const float mids = h.at (1500.0, 0.8), top = h.at (12000.0, 0.3), bass = test::bandDb (s, 20.0, 150.0, fs, from) - test::bandDb (x, 20.0, 150.0, fs, from), lean = test::rmsDb (y.first, from) - test::rmsDb (y.second, from);
            line << " " << text (width, 0) << " %: " << text (mids) << " dB, top " << text (top) << ", bass " << text (bass) << ", lean " << text (lean) << ";";
            test::check (test::peak (minus (m, alone)) < 1.0e-6f, "the two sides together are the middle, untouched");
            test::check (mids > before + 2.0f && mids < -3.0f, "wider and wider: " + text (mids) + " dB");
            test::check (top < mids - 3.0f && top > mids - 14.0f, "the top opens less: " + text (top) + " dB");
            test::check (bass < mids - 15.0f, "the bass does not: " + text (bass) + " dB");
            test::check (std::abs (lean) < 0.8f, "neither side is louder: " + text (lean) + " dB");
            before = mids;
        }
        std::cout << "  " << line << std::endl;
        test::check (before > -7.0f, "200 %: as wide as a pair of voices");
        // hardly more than a sine: it must not jump from side to side with the notes
        float most = 0.0f;
        for (int note = 48; note < 96; note += 5) { const auto y = sine (440.0 * std::exp2 ((note - 69) / 12.0), 1.0, fs); const auto z = wide (y, y, 150.0f); most = std::max (most, std::abs (test::rmsDb (z.first, from) - test::rmsDb (z.second, from))); }
        test::check (most < 2.0f, "a pure tone leans by " + text (most) + " dB at most");
        // a transient stays one
        Sound click ((size_t) (0.4 * fs), 0.0f);
        const auto at = (size_t) (0.2 * fs);
        click[at] = 0.5f;
        const auto s = sides (wide (click, click, 200.0f));
        test::check (test::rmsDb (s, at + (size_t) (0.004 * fs), at + (size_t) (0.05 * fs)) + 10.0f * std::log10 (46.0f / 4.0f) < test::rmsDb (s, at, at + (size_t) (0.004 * fs)) - 18.0f, "its sides are over within 4 ms");
        test::check (test::rmsDb (s) < test::rmsDb (click) - 6.0f, "and smaller than itself");
        // what is wide already only gets the louder sides it asks for
        const auto a = chord ({ 131.2, 195.4, 262.3, 329.1 }, 2.0, fs, -15.0f);
        const auto once = sides (wide (x, a, 100.0f)), twice = sides (wide (x, a, 200.0f));
        test::check (std::abs (test::rmsDb (twice, from) - test::rmsDb (once, from) - 6.02f) < 0.3f, "two voices left and right: " + text (test::rmsDb (twice, from) - test::rmsDb (once, from), 2) + " dB more side at 200 %");
        // what is to be mono is, also where that reaches far up
        {
            Rig z (fs);
            z.on (Fx::width);
            z[widthWidth] = 200.0f;
            z[widthMono] = 500.0f;
            z.play (x, x);
            const auto held = sides ({ z.l, z.r });
            test::check (test::bandDb (held, 20.0, 340.0, fs, from) < test::bandDb (x, 20.0, 340.0, fs, from) - 22.0f, "mono below 500 Hz: " + text (test::bandDb (held, 20.0, 340.0, fs, from) - test::bandDb (x, 20.0, 340.0, fs, from)) + " dB of the lows in the sides");
        }
        // it opens and closes without a click, and is smaller while a note begins
        Rig z (fs);
        z.on (Fx::width);
        double phase = 0.0;
        for (float width : { 100.0f, 200.0f, 130.0f, 100.0f, 180.0f, 0.0f, 200.0f })
        {
            z[widthWidth] = width;
            auto tone = sine (440.0, 0.15, fs, 0.25f, phase);
            if (z.size() == 0) for (size_t i = 0; i < 2400; ++i) tone[i] *= 0.5f - 0.5f * (float) std::cos (juce::MathConstants<double>::pi * (double) i / 2400.0);
            phase = std::fmod (phase + 440.0 * (double) tone.size() / fs, 1.0);
            z.play (tone);
        }
        const float jump = std::max (clickDb (z.l, fs, 2400), clickDb (z.r, fs, 2400));
        test::check (jump < -78.0f, "no click on the way: " + text (jump) + " dB");
        Sound late = x;
        for (size_t i = 0; i < from; ++i) late[i] = 0.0f;
        const auto opened = wide (late, late, 200.0f);
        const auto inside = middle (opened), outside = sides (opened);
        auto spread = [&] (double begin, double end) { const size_t first = from + (size_t) (begin * fs), last = from + (size_t) (end * fs); return test::rmsDb (outside, first, last) - test::rmsDb (inside, first, last); };
        test::check (spread (0.002, 0.012) < spread (0.3, 0.6) - 3.0f, "a note begins in the middle and opens: " + text (spread (0.002, 0.012)) + ", then " + text (spread (0.3, 0.6)) + " dB");
    }
});

//==============================================================================
static test::Suite orders ("effects: the order counts, and tails outlive its change", []
{
    const double fs = 48000.0;
    auto render = [&] (bool turned)
    {
        Rig z;
        z.on (Fx::drive).on (Fx::width);
        z[driveAmount] = 70.0f;
        z[widthWidth] = 0.0f;
        if (turned) std::swap (z.s.patch.fxOrder[0], z.s.patch.fxOrder[7]);
        z.play (sine (200.0, 0.5, fs), sine (310.0, 0.5, fs));
        return z.l;
    };
    // mono before the drive: the two tones meet in it (110 Hz between them); after it: they don't
    test::check (test::toneDb (render (true), 90.0, fs, 8000) > test::toneDb (render (false), 90.0, fs, 8000) + 25.0f, "what comes first makes a difference");
    Rig z;
    z.on (Fx::reverb).on (Fx::eq);
    z.s.reverbType = 3;
    z.play (chord ({ 220.0, 330.0 }, 0.5, fs, -12.0f));
    z.silence (0.1);
    const float before = test::rmsDb (z.l, z.size() - 2400);
    std::swap (z.s.patch.fxOrder[4], z.s.patch.fxOrder[5]);
    z.silence (0.15);
    test::check (test::rmsDb (z.l, z.size() - 2400) > before - 12.0f, "the reverb rings on while the EQ moves in front of it");
    auto broken = z.s.patch.fxOrder;
    broken[3] = 77;
    z.s.patch.fxOrder = broken;
    z.play (sine (220.0, 0.1, fs));
    test::check (test::allFinite (z.l), "an order that is none is ignored");
});

static test::Suite meters ("effects: a level behind each one", []
{
    Rig z;
    z.on (Fx::eq).on (Fx::comp);
    z[eqLowGain] = 6.0f;
    z[compAmount] = 0.0f;
    z.play (sine (50.0, 0.5, 48000.0, 0.2f));
    test::check (std::abs (z.fx.level[(size_t) Fx::eq].load() - 0.2f * 1.95f) < 0.03f, "the EQ's: " + text (z.fx.level[(size_t) Fx::eq].load(), 3));
    test::check (z.fx.level[(size_t) Fx::delay].load() <= 0.0f, "none behind one that is off");
    z.silence (0.3);
    const float later = dbOf (z.fx.level[(size_t) Fx::eq].load() / 0.39f);
    test::check (later < -14.0f && later > -30.0f, "falls by " + text (-later) + " dB in 0.3 s");
});

static test::Suite allocates ("effects: allocates nothing", []
{
    for (double fs : { 48000.0, 192000.0 })
    {
        Rig z (fs);
        juce::Random rng (9);
        Sound l (512), r (512);
        int total = 0;
        float sum = 0.0f;
        for (int k = 0; k < 600; ++k)
        {
            shake (z, rng);
            if (k % 3 == 0) z.on ((Fx) rng.nextInt (8), rng.nextInt (3) > 0);
            if (k % 5 == 0) { z.s.driveType = (DriveType) rng.nextInt (7); z.s.reverbType = rng.nextInt (8); z.s.delayDivision = rng.nextInt (18); }
            if (k % 7 == 0) std::swap (z.s.patch.fxOrder[(size_t) rng.nextInt (8)], z.s.patch.fxOrder[(size_t) rng.nextInt (8)]);
            for (auto* x : { &l, &r }) for (auto& e : *x) e = rng.nextFloat() - 0.5f;
            test::startCounting();
            z.fx.process (l.data(), r.data(), 1 + rng.nextInt (512), z.s, z.v, z.t);
            if (k % 100 == 99) z.fx.reset();
            sum += Effects::eqResponseDb (z.v, 1000.0f, fs) + Effects::driveCurve (z.s.driveType, 0.5f, 0.3f) + (float) z.fx.getTailSeconds (z.s) + (z.fx.isSilent() ? 1.0f : 0.0f);
            total += test::stopCounting();
        }
        test::check (total == 0 && std::isfinite (sum), juce::String (total) + " allocations");
    }
});

static test::Suite costs ("effects: what they cost", []
{
    for (double fs : { 48000.0, 96000.0 })
    {
        const auto x = chord ({ 110.0, 164.8 }, 0.4, fs, -15.0f);
        auto cost = [&] (Rig& z)
        {
            z.play (x);
            Sound l, r;
            double best = 1.0e9;
            for (int k = 0; k < 6; ++k)
            {
                l = r = x;
                const double t = test::threadMs();
                for (size_t i = 0; i + 256 <= l.size(); i += 256) z.fx.process (l.data() + i, r.data() + i, 256, z.s, z.v, z.t);
                best = std::min (best, test::threadMs() - t);
            }
            return (float) (best * 1.0e6 / (double) x.size());
        };
        juce::String line = juce::String (fs) + " Hz, ns per stereo sample:";
        for (int f = 0; f < kNumFx; ++f)
        {
            Rig z (fs);
            z.on ((Fx) f);
            line << " " << fxNames()[f] << " " << text (cost (z));
        }
        Rig all (fs), off (fs);
        everythingOn (all);
        const float a = cost (all), o = cost (off);
        line << ", all " << text (a) << " (" << text ((float) (a * fs * 1.0e-7), 2) << " % of a core), off " << text (o);
        std::cout << "  " << line << std::endl;
        test::check (a * fs * 1.0e-9 < 0.08, "all of them stay under 8 % of a core");
        test::check (o < 10.0f, "off costs nothing");
    }
});
