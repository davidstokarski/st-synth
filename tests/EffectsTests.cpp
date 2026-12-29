#include "Harness.h"
#include "dsp/Effects.h"

// The effects chain on its own: what comes out is measured, nothing is asked about how it is done.
using namespace stsynth;
using namespace target;

namespace
{
using Sound = std::vector<float>;
const char* const driveNames[] = { "tube", "tape", "transformer", "diode", "soft", "fold", "crush" };
const char* const delayNames[] = { "tape", "bucket", "clean", "cloud" };
constexpr DelayType allDelays[] = { DelayType::tape, DelayType::bucket, DelayType::clean, DelayType::cloud };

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
Sound chord (std::initializer_list<double> notes, double seconds, double fs, float db, std::initializer_list<double> detunes = { 0.997, 1.004 })
{
    Sound x ((size_t) (seconds * fs), 0.0f);
    juce::Random rng (2);
    for (double f : notes) for (double detune : detunes)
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
/** Where the power of a steady sound is: one long window that hides nothing 90 dB below a partial. */
struct Lines
{
    static constexpr int order = 16, size = 1 << order;
    std::vector<double> power;
    double bin;
    Lines (const Sound& x, double fs) : power ((size_t) size / 2), bin (fs / size)
    {
        std::vector<float> d ((size_t) (2 * size), 0.0f);
        for (size_t i = 0; i < (size_t) size; ++i)
        {
            const double a = juce::MathConstants<double>::twoPi * (double) i / size;
            d[i] = x[x.size() - (size_t) size + i] * (float) (0.35875 - 0.48829 * std::cos (a) + 0.14128 * std::cos (2.0 * a) - 0.01168 * std::cos (3.0 * a));
        }
        juce::dsp::FFT (order).performFrequencyOnlyForwardTransform (d.data());
        for (size_t k = 0; k < power.size(); ++k) power[k] = (double) d[k] * d[k];
    }
    double between (double from, double to) const
    {
        double sum = 0.0;
        for (auto k = (size_t) (from / bin); k < std::min (power.size(), (size_t) (to / bin)); ++k) sum += power[k];
        return sum;
    }
    /** What is no partial of any of the notes, in dB below everything. */
    float foreign (std::initializer_list<double> notes) const
    {
        auto left = power;
        for (double f : notes)
            for (int p = 1; p * f < bin * size / 2; ++p)
                for (int k = -7; k <= 7; ++k) left[(size_t) juce::jlimit (0, size / 2 - 1, (int) std::lround (p * f / bin) + k)] = 0.0;
        double sum = 0.0;
        for (auto k = (size_t) (15.0 / bin); k < (size_t) (16000.0 / bin); ++k) sum += left[k];
        return (float) (10.0 * std::log10 (sum / between (15.0, 16000.0) + 1.0e-20));
    }
    /** The octave and a half where a sound gets cheap, against its body. */
    float fizz() const { return (float) (10.0 * std::log10 (between (6000.0, 16000.0) / between (200.0, 3000.0) + 1.0e-20)); }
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
/** What comes out of the drive, left side. */
Sound driven (const Sound& x, DriveType type, float amount, double fs = 48000.0, float mix = 100.0f)
{
    Rig z (fs);
    z.on (Fx::drive).s.driveType = type;
    z[driveAmount] = amount;
    z[driveMix] = mix;
    z.play (x);
    return z.l;
}
/** How far the sine at `hz` in x has turned, in turns, every millisecond. */
std::vector<double> turning (const Sound& x, double hz, double fs)
{
    std::vector<double> all;
    const auto step = (size_t) (0.001 * fs), size = (size_t) std::round (std::ceil (0.008 * hz) * fs / hz);
    for (size_t at = 0; at + size <= x.size(); at += step)
    {
        std::complex<double> sum;
        for (size_t i = 0; i < size; ++i) sum += (double) x[at + i] * (0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * ((double) i + 0.5) / (double) size)) * std::polar (1.0, -juce::MathConstants<double>::twoPi * hz * (double) (at + i) / fs);
        double t = std::arg (sum) / juce::MathConstants<double>::twoPi;
        if (! all.empty()) t += std::round (all.back() - t);
        all.push_back (t);
    }
    return all;
}
/** Seconds from one way up through the middle to the next. */
std::vector<double> rounds (const std::vector<double>& v)
{
    const auto [lo, hi] = std::minmax_element (v.begin(), v.end());
    const double middle = 0.5 * (*lo + *hi), quarter = 0.25 * (*hi - *lo);
    std::vector<double> found;
    double last = -1.0;
    bool armed = false;
    for (size_t i = 1; i < v.size(); ++i)
    {
        if (v[i] < middle - quarter) armed = true;
        if (! armed || v[i] < middle) continue;
        armed = false;
        const double at = 0.001 * ((double) i - (v[i] - middle) / (v[i] - v[i - 1]));
        if (last >= 0.0) found.push_back (at - last);
        last = at;
    }
    return found;
}
double alike (const Sound& a, const Sound& b, size_t from = 0)
{
    double ab = 0.0, aa = 0.0, bb = 0.0;
    for (size_t i = from; i < a.size(); ++i) { ab += (double) a[i] * b[i]; aa += (double) a[i] * a[i]; bb += (double) b[i] * b[i]; }
    return ab / std::sqrt (aa * bb);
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
            // quiet, so that every curve is a straight line: what is left is the gear's own top, and half and half is halfway to it, not a comb
            const auto x = noise (1.0, fs, 0.004f);
            const Response wet (x, driven (x, type, 0.0f, fs), fs, 8192), half (x, driven (x, type, 0.0f, fs, 50.0f), fs, 8192);
            float comb = 0.0f, middle = 0.0f, before = 1.0f;
            bool falls = true;
            for (double hz : { 60.0, 120.0, 200.0, 500.0, 1000.0, 3000.0, 6000.0, 9000.0, 12000.0, 15000.0 })
            {
                const float h = half.at (hz), between = dbOf (0.5f + 0.5f * juce::Decibels::decibelsToGain (wet.at (hz)));
                comb = std::max (comb, std::abs (h - between));
                if (hz < 5000.0) { middle = std::max (middle, std::abs (h)); continue; }
                falls = falls && h < before;
                before = h;
            }
            const juce::String who = juce::String (driveNames[(int) type]) + " at " + juce::String (fs);
            test::check (comb < 0.6f, who + ": half and half is " + text (comb, 2) + " dB away from halfway");
            test::check (middle < 0.7f, who + ": " + text (middle, 2) + " dB from flat up to 3 kHz");
            test::check (falls && before > -2.5f && wet.at (15000.0) > -4.5f, who + ": the top falls gently, half " + text (before, 2) + ", all " + text (wet.at (15000.0), 2) + " dB at 15 kHz");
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
    // (the transformer is one for the lows)
    auto partial = [&] (DriveType type, float amount, int p)
    {
        const double hz = type == DriveType::transformer ? 60.0 : 300.0;
        const auto y = driven (sine (hz, 1.0, fs, 0.25f), type, amount);
        return test::toneDb (y, hz * p, fs, 16000) - test::toneDb (y, hz, fs, 16000);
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

    // tone: a tilt around the middle, on top of what the gear does anyway
    const auto n = noise (1.0, fs, 0.01f);
    const Response level (n, driven (n, DriveType::soft, 0.0f), fs, 8192);
    for (float tone : { -100.0f, 100.0f })
    {
        Rig z;
        z.on (Fx::drive).s.driveType = DriveType::soft;
        z[driveAmount] = 0.0f;
        z[driveTone] = tone;
        z.play (n);
        const Response h (n, z.l, fs, 8192);
        const float sign = tone > 0.0f ? 1.0f : -1.0f, low = h.at (80.0) - level.at (80.0), high = h.at (10000.0) - level.at (10000.0);
        test::check (std::abs (sign * high - 9.0f) < 1.0f && std::abs (sign * low + 9.0f) < 1.0f && std::abs (h.at (900.0)) < 0.7f, "tone " + text (tone, 0) + ": " + text (low) + " / " + text (h.at (900.0)) + " / " + text (high) + " dB");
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

static test::Suite gear ("effects: the drive thickens lows, softens highs and keeps chords apart", []
{
    const double fs = 48000.0;
    const auto two = { 196.0, 293.0 }, four = { 131.0, 196.0, 262.0, 330.0 };
    const auto fifth = chord (two, 2.0, fs, -16.0f, { 1.0 }), full = chord (four, 2.0, fs, -13.0f, { 1.0 });
    const float bright = Lines (full, fs).fizz();

    /** With 30 and 60 %: what may be there that is in none of the notes, of a fifth and of a full chord; and how bright the chord may be. dB. */
    struct Most { float fifth[2], full[2], fizz[2]; };
    const Most most[] = {
        { { -24.0f, -14.0f }, { -24.0f, -15.0f }, { -19.0f, -22.0f } },         // tube
        { { -27.0f, -20.0f }, { -27.0f, -21.0f }, { -21.0f, -26.0f } },         // tape
        { { -29.0f, -22.0f }, { -29.0f, -23.0f }, { -18.5f, -20.0f } },         // transformer
        { { -24.0f, -15.0f }, { -22.0f, -15.0f }, { -21.0f, -25.0f } },         // diode
        { { -30.0f, -22.0f }, { -29.0f, -21.0f }, { -18.5f, -20.0f } },         // soft
        { { -27.0f, -19.0f }, { -27.0f, -18.0f }, { -20.0f, -23.5f } },         // fold
        { { -21.0f, -13.5f }, { -22.0f, -15.5f }, { -22.0f, -31.0f } } };       // crush
    for (int k = 0; k < 7; ++k)
    {
        const auto type = (DriveType) k;
        const juce::String who = driveNames[k];
        juce::String line = who + ": beside the notes";
        for (int i : { 0, 1 })
        {
            const float amount = i == 0 ? 30.0f : 60.0f;
            const float a = Lines (driven (fifth, type, amount), fs).foreign (two);
            const Lines all (driven (full, type, amount), fs);
            const float b = all.foreign (four), c = all.fizz();
            line << " " << text (a) << " / " << text (b) << " dB, fizz " << text (c) << (i == 0 ? "," : " dB of ") << (i == 0 ? "" : text (bright));
            test::check (a < most[k].fifth[i] && b < most[k].full[i], who + " " + text (amount, 0) + " %: a fifth and a chord stay clear, " + text (a) + " / " + text (b) + " dB");
            test::check (c < most[k].fizz[i], who + " " + text (amount, 0) + " %: no fizz, " + text (c) + " dB");
        }
        for (float amount : { 0.0f, 100.0f }) test::check (Lines (driven (full, type, amount), fs).fizz() < bright - 0.5f, who + ": never brighter than what goes in");

        // a bass must not rattle a high note
        auto x = sine (50.0, 2.0, fs, 0.28f);
        const auto high = sine (1000.0, 2.0, fs, 0.05f);
        for (size_t i = 0; i < x.size(); ++i) x[i] += high[i];
        const auto y = driven (x, type, 50.0f);
        float rattle = -200.0f;
        for (double away : { -100.0, -50.0, 50.0, 100.0 }) rattle = std::max (rattle, test::toneDb (y, 1000.0 + away, fs, 48000) - test::toneDb (y, 1000.0, fs, 48000));
        line << ", a bass in a high note " << text (rattle) << " dB";
        test::check (rattle < -22.0f, who + ": a bass rattles a high note by " + text (rattle) + " dB");

        // two sides of one machine: hardly apart, and the lows not at all
        Rig z, low;
        for (auto* r : { &z, &low }) { r->on (Fx::drive).s.driveType = type; (*r)[driveAmount] = 70.0f; }
        z.play (full);
        low.play (sine (45.0, 2.0, fs, 0.25f));
        const float apart = test::rmsDb (minus (z.l, z.r), 48000) - test::rmsDb (z.l, 48000), lowApart = test::rmsDb (minus (low.l, low.r), 48000) - test::rmsDb (low.l, 48000);
        line << ", sides apart " << text (apart) << " dB, lows " << text (lowApart) << " dB";
        test::check (apart < -40.0f && lowApart < -50.0f, who + ": one sound on both sides stays one, " + text (apart) + " / " + text (lowApart) + " dB");

        // the stroke gets through before anything gives way
        auto chordFromRest = chord ({ 110.0, 165.0, 220.0 }, 1.5, fs, -12.0f, { 1.0 });
        std::fill (chordFromRest.begin(), chordFromRest.begin() + 12000, 0.0f);
        const auto struck = driven (chordFromRest, type, 60.0f);
        auto gain = [&] (size_t from, size_t to) { return test::rmsDb (struck, 12000 + from, 12000 + to) - test::rmsDb (chordFromRest, 12000 + from, 12000 + to); };
        const float stroke = gain (480, 1440) - gain (24000, 48000);
        line << ", stroke " << text (stroke) << " dB";
        test::check (stroke > -0.6f, who + ": the stroke is " + text (stroke) + " dB against what follows");

        // the same gear at every rate
        for (double rate : { 44100.0, 96000.0 })
        {
            const auto in = chord (four, 2.0, rate, -13.0f, { 1.0 }), out = driven (in, type, 50.0f, rate), here = driven (full, type, 50.0f);
            const float more = (loudness (out, out, rate, 48000) - loudness (in, in, rate, 48000)) - (loudness (here, here, fs, 48000) - loudness (full, full, fs, 48000));
            const float other = (Lines (out, rate).fizz() - Lines (in, rate).fizz()) - (Lines (here, fs).fizz() - bright);
            test::check (std::abs (more) < 0.6f && std::abs (other) < 1.5f, who + " at " + juce::String (rate) + ": " + text (more, 2) + " dB louder, " + text (other, 2) + " dB brighter than at 48 kHz");
        }
        std::cout << "  " << line << std::endl;
    }

    // partials of a sine, in dB against it
    auto partial = [&] (DriveType type, double hz, float db, float amount, int p)
    {
        const auto y = driven (sine (hz, 1.5, fs, juce::Decibels::decibelsToGain (db + 3.0f)), type, amount);
        return test::toneDb (y, hz * p, fs, 24000) - test::toneDb (y, hz, fs, 24000);
    };
    for (auto type : { DriveType::tube, DriveType::tape, DriveType::transformer, DriveType::diode, DriveType::fold })
    {
        const float trace = std::max (partial (type, 250.0, -15.0f, 0.0f, 2), partial (type, 250.0, -15.0f, 0.0f, 3));
        test::check (trace > -62.0f && trace < -25.0f, juce::String (driveNames[(int) type]) + ": a trace of warmth without any amount, " + text (trace) + " dB");
    }
    const float soft2 = partial (DriveType::tube, 250.0, -30.0f, 40.0f, 2), loud2 = partial (DriveType::tube, 250.0, -12.0f, 40.0f, 2), loud3 = partial (DriveType::tube, 250.0, -12.0f, 40.0f, 3);
    test::check (loud2 > soft2 + 5.0f && loud2 > loud3 + 10.0f, "tube: the octave blooms with the level, " + text (soft2) + " to " + text (loud2) + " dB, and stays ahead of the fifth above it (" + text (loud3) + ")");
    const float iron = partial (DriveType::transformer, 60.0, -14.0f, 40.0f, 3), clear = partial (DriveType::transformer, 1000.0, -14.0f, 40.0f, 3);
    test::check (iron > clear + 6.0f, "transformer: the lows bend, the middle hardly, " + text (iron) + " and " + text (clear) + " dB");

    // tape: a bump in the lows, and a top that comes down with the amount and with the level, against 1 kHz
    auto tape = [&] (float amount, float level)
    {
        const auto n = noise (1.5, fs, level);
        const Response h (n, driven (n, DriveType::tape, amount), fs, 36000);
        return std::pair { h.at (80.0) - h.at (1000.0), h.at (10000.0) - h.at (1000.0) };
    };
    const auto idle = tape (0.0f, 0.1f), half = tape (50.0f, 0.1f), hot = tape (50.0f, 0.4f);
    std::cout << "  tape at 80 Hz / 10 kHz: " << text (idle.first) << " / " << text (idle.second) << ", with 50 % " << text (half.first) << " / " << text (half.second) << ", loud " << text (hot.first) << " / " << text (hot.second) << " dB" << std::endl;
    test::check (hot.first > 0.5f, "tape: a bump in the lows");
    test::check (half.second < idle.second - 1.5f && hot.second < half.second - 2.0f, "tape: the top comes down with the amount and the level");

    // a supply that takes its time to come back: what follows a loud chord grows into its place
    {
        auto x = chord ({ 220.0, 277.0 }, 3.0, fs, -30.0f);
        const auto loud = chord ({ 110.0, 165.0, 220.0 }, 1.0, fs, -12.0f);
        for (size_t i = 0; i < loud.size(); ++i) x[24000 + i] += loud[i];
        const auto y = driven (x, DriveType::tube, 60.0f);
        auto gain = [&] (size_t from, size_t to) { return test::rmsDb (y, 72000 + from, 72000 + to) - test::rmsDb (x, 72000 + from, 72000 + to); };
        const float at = gain (1440, 3840), after = gain (28800, 67200);
        test::check (after > at + 2.0f && after < 9.0f, "after a loud chord a soft one comes back from " + text (at) + " to " + text (after) + " dB");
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
        z.on (Fx::delay);
        z[delayMix] = 50.0f;
        z[delayFeedback] = 70.0f;
        next (z, 0.6);
        // from each to each, also in a hurry
        for (int k : { 1, 2, 3, 0, 2, 0, 3, 1, 3, 2, 1, 0 }) { z.s.delayType = (DelayType) k; next (z, 0.5); }
        for (int k = 0; k < 16; ++k) { z.s.delayType = (DelayType) (k % 4); next (z, k % 3 == 0 ? 0.004 : 0.03); }
        next (z, 0.6);
        measure ("another delay type", z, 4000);
    }
    for (auto type : allDelays)
    {
        Rig z;
        z.on (Fx::delay).s.delayType = type;
        z.s.delaySync = false;
        z[delayMix] = 50.0f;
        z[delayDuck] = 60.0f;
        next (z, 0.4);
        for (float ms : { 20.0f, 700.0f, 3.0f, 90.0f, 1.0f, 2000.0f, 60.0f }) { z[delayTime] = ms; next (z, 0.3); }
        for (float width : { 0.0f, 100.0f, 20.0f }) { z[delayWidth] = width; next (z, 0.2); }
        z[delayDuck] = 0.0f;
        for (float tone : { 100.0f, -100.0f, 0.0f }) { z[delayTone] = tone; next (z, 0.2); }
        measure (juce::String (delayNames[(int) type]) + " delay, everything turned", z, 4000);
    }
    {
        Rig z;
        z.on (Fx::reverb);
        z[reverbMix] = 60.0f;
        for (int k = 0; k < 24; ++k) { z.s.reverbType = k % (int) ReverbType::count; next (z, 0.2); }
        measure ("another reverb type", z, 4000);
    }
    {
        Rig z;
        z.on (Fx::chorus);
        z[chorusMix] = 100.0f;
        z[chorusDepth] = 100.0f;
        next (z, 0.2);
        for (int k = 0; k < 16; ++k) { z.s.chorusType = (ChorusType) (k % 3); next (z, k % 4 == 3 ? 0.006 : 0.12); }
        measure ("another chorus type", z, 4000);
    }
    // every value from one end to the other at once
    const auto& ranges = TargetRanges::get();
    for (int k = 0; k < numFxT; ++k)
    {
        const bool drive = k <= driveMix, chorus = k >= chorusRate && k <= chorusMix, phaser = k >= phaserRate && k <= phaserMix, delay = k >= delayTime && k <= delayMix,
                   reverb = k >= reverbDecay && k <= reverbDuck, eq = k >= eqLowGain && k <= eqHighFreq, comp = k >= compAmount && k <= compMix;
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
            if (part == 4) { z.s.driveType = DriveType::tape; z.s.chorusType = ChorusType::dimension; }
            if (part >= 3) z.s.delayType = allDelays[(size_t) (part % 4)];
            if (part == 5) { z.on (Fx::phaser); z.s.reverbType = 2; }
            if (part == 6) z.s.chorusType = ChorusType::vintage;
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
            if (rng.nextInt (6) == 0) { z.s.driveType = (DriveType) rng.nextInt (7); z.s.reverbType = rng.nextInt ((int) ReverbType::count); z.s.delaySync = rng.nextBool(); z.s.delayDivision = rng.nextInt (18); z.s.chorusType = (ChorusType) rng.nextInt (4); z.s.delayType = (DelayType) rng.nextInt (4); }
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
    for (auto type : allDelays)
    {
        Rig z;
        z.on (Fx::delay).s.delayType = type;
        z.s.delaySync = false;
        z[delayTime] = 20.0f;
        z[delayFeedback] = 100.0f;
        z[delayMix] = 100.0f;
        for (float tone : { 0.0f, -100.0f, 100.0f }) { z[delayTone] = tone; z.play (noise (3.0, 48000.0, 1.0f)); }
        test::check (test::peak (z.l) < 8.0f, juce::String (delayNames[(int) type]) + ", feedback of 100 %: " + text (test::peak (z.l), 2) + " at most");
    }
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
    double ns = 1.0e9;
    for (int k = 0; k < 5; ++k)
    {
        const double before = test::threadMs();
        z.play (none);
        ns = std::min (ns, (test::threadMs() - before) * 1.0e6 / 48000.0);
    }
    std::cout << "  all on, asleep: " << text ((float) ns) << " ns per sample" << std::endl;
    test::check (ns < 60.0, "asleep it costs next to nothing");
});

//==============================================================================
static test::Suite delays ("effects: the delay keeps time to the sample", []
{
    // (the clean one, that is; how the others keep it is asked further down)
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
            z.on (Fx::delay).s.delayType = DelayType::clean;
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
    // from one side to the other, but the bass of it in the middle
    {
        Rig z;
        z.on (Fx::delay).s.delayType = DelayType::clean;
        z.s.delaySync = false;
        z[delayTime] = 100.0f;
        z[delayWidth] = 100.0f;
        z[delayMix] = 100.0f;
        z[delayTone] = 0.0f;
        z[delayFeedback] = 70.0f;
        echoes (z, 0.5);
        for (int k = 1; k <= 4; ++k)
        {
            auto part = [&] (const Sound& x, double low, double high) { return test::bandDb (Sound (x.begin() + 4800 * k - 2300, x.begin() + 4800 * k + 2500), low, high, 48000.0); };
            const float side = (k % 2 == 1 ? 1.0f : -1.0f) * (part (z.l, 500.0, 16000.0) - part (z.r, 500.0, 16000.0)), low = part (z.l, 20.0, 60.0) - part (z.r, 20.0, 60.0);
            test::check (side > 12.0f, "echo " + juce::String (k) + " on its side, by " + text (side) + " dB");
            test::check (std::abs (low) < 4.0f, "echo " + juce::String (k) + ": its lows in the middle, within " + text (low) + " dB");
        }
    }
    // each round goes through the tone filter
    for (float tone : { -60.0f, 60.0f })
    {
        Rig z;
        z.on (Fx::delay).s.delayType = DelayType::clean;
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
    for (auto type : allDelays)
    {
        const juce::String name = juce::String (delayNames[(int) type]) + ": ";
        Rig z;
        z.on (Fx::delay).s.delayType = type;
        z.s.delaySync = false;
        z[delayTime] = 200.0f;
        z[delayMix] = 100.0f;
        z[delayFeedback] = 0.0f;
        z.play (sine (440.0, 1.0, 48000.0));
        const size_t from = z.size();
        z[delayTime] = 500.0f;
        z.play (sine (440.0, 1.5, 48000.0, 0.25f, std::fmod (440.0 * (double) from / 48000.0, 1.0)));
        test::check (test::largestStep (z.l, from) < 0.04f, name + "no jump: " + text (test::largestStep (z.l, from), 4));
        auto pitch = [&] (size_t at) { int crossings = 0; for (size_t i = at; i < at + 9600; ++i) crossings += z.l[i - 1] < 0.0f && z.l[i] >= 0.0f; return crossings * 5.0; };
        test::check (pitch (from + 4800) < 300.0 && std::abs (pitch (z.size() - 12000) - 440.0) < 6.0, name + "bends down to " + text ((float) pitch (from + 4800), 0) + " Hz and back to " + text ((float) pitch (z.size() - 12000), 0));
        z[delayTime] = 200.0f;
        Sound x (48000, 0.0f);
        z.play (x);
        x[100] = 0.5f;
        const size_t start = z.size();
        z.play (x);
        const double off = (double) loudestAt (z.l, start, z.size()) - (double) (start + 100 + 9600);
        test::check (std::abs (off) < (type == DelayType::clean ? 0.5 : 48.0), name + "in time again afterwards: " + text ((float) off, 0) + " samples off");
    }
    // from a short time to one of many seconds and back: the head is lifted, nobody hears the tape run for half a minute, nothing clicks
    for (auto type : allDelays)
    {
        const juce::String name = juce::String (delayNames[(int) type]) + ": ";
        const float close = type == DelayType::clean ? 0.3f : 1.5f;
        Rig z;
        z.on (Fx::delay).s.delayType = type;
        z.s.delayDivision = divisionIndex ("1/4");
        z[delayMix] = 100.0f;
        z[delayFeedback] = 0.0f;
        z[delayWidth] = 0.0f;
        auto tone = [&] (double seconds) { z.play (sine (440.0, seconds, 48000.0, 0.25f, std::fmod (440.0 * (double) z.size() / 48000.0, 1.0))); };
        tone (1.5);
        size_t from = z.size();
        z.s.delayDivision = divisionIndex ("2 bars");
        tone (3.8);
        test::check (test::rmsDb (z.l, from + 4800, from + 96000) < (type == DelayType::clean ? -100.0f : -80.0f), name + "nothing was played four seconds ago: " + text (test::rmsDb (z.l, from + 4800, from + 96000)));
        test::check (std::abs (test::rmsDb (z.l, z.size() - 4800) + 15.05f) < close, name + "then it is there: " + text (test::rmsDb (z.l, z.size() - 4800)));
        z.s.delayDivision = divisionIndex ("1/4");
        tone (0.5);
        test::check (std::abs (test::rmsDb (z.l, z.size() - 4800) + 15.05f) < close, name + "and at once with the short time: " + text (test::rmsDb (z.l, z.size() - 4800)));
        const float click = clickDb (Sound (z.l.begin() + (long) from, z.l.end()), 48000.0, 480);
        test::check (click < -70.0f, name + "the head comes down softly: " + text (click) + " dB");
    }
    test::check (std::abs (Rig().fx.getTailSeconds (Rig::defaults())) < 1.0e-9, "nothing on, no tail");
});

namespace
{
/** Nothing but the delay's echoes. */
void onlyEchoes (Rig& z, DelayType type, float ms, float feedback, float width = 0.0f, float tone = 0.0f)
{
    z.on (Fx::delay).s.delayType = type;
    z.s.delaySync = false;
    z[delayTime] = ms;
    z[delayFeedback] = feedback;
    z[delayWidth] = width;
    z[delayTone] = tone;
    z[delayMix] = 100.0f;
}
/** A chord of a quarter of a second and nothing after it. */
Sound shortChord (double seconds, double fs, std::initializer_list<double> notes = { 110.0, 164.8, 220.0, 277.2 })
{
    auto x = chord (notes, 0.25, fs, -15.0f);
    for (size_t i = 0; i < 480; ++i) { x[i] *= (float) i / 480.0f; x[x.size() - 1 - i] *= (float) i / 480.0f; }
    x.resize ((size_t) (seconds * fs), 0.0f);
    return x;
}
Sound piece (const Sound& x, double from, double to, double fs) { return Sound (x.begin() + (long) (from * fs), x.begin() + (long) (to * fs)); }
/** Between two frequencies, the piece of 0.35 s that begins at `from`, in dB. */
float pieceDb (const Sound& x, double from, double low, double high, double fs)
{
    Sound y (32768, 0.0f);                                          // as long as what bandDb() looks at, the piece in the middle of it
    const auto n = (size_t) (0.35 * fs), at = (y.size() - n) / 2;
    for (size_t i = 0; i < n; ++i) { const auto k = (std::int64_t) (from * fs) + (std::int64_t) i; if (k >= 0 && k < (std::int64_t) x.size()) y[at + i] = x[(size_t) k]; }
    return test::bandDb (y, low, high, fs);
}
}

static test::Suite echoesInTime ("effects: tape, buckets and cloud run unevenly and still keep time", []
{
    for (double fs : { 44100.0, 48000.0, 96000.0 })
        for (auto type : { DelayType::tape, DelayType::bucket, DelayType::cloud })
        {
            const juce::String kind = delayNames[(int) type];
            juce::String line = kind + " at " + juce::String (fs) + ", ms off on average / at most / between the sides:";
            double before = 0.0;
            for (float ms : { 30.0f, 125.0f, 375.0f, 1900.0f })
            {
                if (fs > 50000.0 && ms > 200.0f) continue;
                // forty soft pulses; where each comes out, by the middle of its power (in the cloud by its loudest moment)
                constexpr int pulses = 40, half = 24;
                Rig z (fs);
                onlyEchoes (z, type, ms, 0.0f, 60.0f);
                Sound x ((size_t) ((pulses * 0.7 + 0.001 * ms + 0.1) * fs), 0.0f);
                auto place = [&] (int k) { return (int) std::llround ((0.05 + 0.7 * k) * fs); };
                for (int k = 0; k < pulses; ++k) for (int i = -half; i <= half; ++i) x[(size_t) (place (k) + i)] = 0.1f + 0.1f * (float) std::cos (juce::MathConstants<double>::pi * i / (half + 1));
                z.play (x);
                double sum = 0.0, most = 0.0, apart = 0.0;
                for (int k = 0; k < pulses; ++k)
                {
                    const double due = place (k) + 0.001 * ms * fs;
                    double at[2] {};
                    for (int c = 0; c < 2; ++c)
                    {
                        const auto& y = c == 0 ? z.l : z.r;
                        const auto from = (size_t) (due - 0.003 * fs), to = (size_t) (due + 0.003 * fs);
                        double moment = 0.0, power = 0.0;
                        for (size_t i = from; i < to; ++i) { moment += (double) i * y[i] * y[i]; power += (double) y[i] * y[i]; }
                        at[c] = 1000.0 * ((type == DelayType::cloud ? (double) loudestAt (y, from, to) : moment / power) - due) / fs;
                        most = std::max (most, std::abs (at[c]));
                    }
                    sum += 0.5 * (at[0] + at[1]) / pulses;
                    apart = std::max (apart, std::abs (at[0] - at[1]));
                }
                line << "  " << text (ms, 0) << " ms " << text ((float) sum, 2) << "/" << text ((float) most, 2) << "/" << text ((float) apart, 2);
                const auto name = kind + ", " + text (ms, 0) + " ms at " + juce::String (fs) + ": ";
                // (the stages of the cloud cannot get shorter than about a millisecond)
                test::check (most < (type == DelayType::cloud && ms < 100.0f ? 1.3 : 1.0), name + "each within a millisecond, " + text ((float) most, 2));
                if (type != DelayType::cloud || ms > 100.0f) test::check (std::abs (sum) < 0.2, name + "in time on average, " + text ((float) sum, 3));
                test::check (apart > 0.004, name + "not the same on both sides");
                if (type != DelayType::cloud && ms < 1000.0f) test::check (most > before, name + "less even with a longer time");
                before = most;
            }
            std::cout << "  " << line << std::endl;
        }
});

static test::Suite echoCharacter ("effects: every echo is softer than the last, and none of them hisses", []
{
    const double fs = 48000.0, time = 0.375;
    const auto x = shortChord (3.0, fs);
    auto part = [&] (const Sound& y, int k, double low, double high) { return pieceDb (y, time * k - 0.05, low, high, fs); };
    float firstTop[4] {}, thirdTop[4] {};
    for (int t = 0; t < 4; ++t)
    {
        const juce::String name = juce::String (delayNames[t]) + ": ";
        auto play = [&] (float tone) { Rig z; onlyEchoes (z, allDelays[t], (float) (1000.0 * time), 65.0f, 0.0f, tone); z.play (x); return z.l; };
        const auto y = play (0.0f), dark = play (-50.0f), bright = play (50.0f);
        auto top = [&] (const Sound& s, int k) { return part (s, k, 4000.0, 16000.0) - part (s, k, 200.0, 2000.0); };
        firstTop[t] = top (y, 1);
        thirdTop[t] = top (y, 3);
        const float body = part (y, 3, 200.0, 2000.0) - part (y, 1, 200.0, 2000.0), loud = part (y, 1, 60.0, 16000.0) - part (x, 0, 60.0, 16000.0);
        std::cout << "  " << name << "above 4 kHz " << text (firstTop[t]) << " dB in the first echo, " << text (top (y, 2)) << " in the second, " << text (thirdTop[t]) << " in the third; the body falls by " << text (-body)
                  << ", the first is " << text (loud) << " dB as loud as the chord" << std::endl;
        const float step = allDelays[t] == DelayType::clean ? 0.3f : 1.5f;
        test::check (top (y, 2) < firstTop[t] - step && thirdTop[t] < top (y, 2) - step, name + "each one darker than the one before");
        test::check (body < -6.0f && body > -11.0f, name + "the body of the sound falls as the feedback says: " + text (body));
        test::check (std::abs (loud) < 1.6f, name + "the first echo is as loud as the sound: " + text (loud));
        // the knob still means what it says, around the character
        test::check (top (dark, 3) < thirdTop[t] - 6.0f, name + "a dark tone makes them darker still: " + text (top (dark, 3) - thirdTop[t]));
        const auto thin = part (bright, 3, 60.0, 300.0) - part (bright, 3, 1000.0, 4000.0) - (part (y, 3, 60.0, 300.0) - part (y, 3, 1000.0, 4000.0));
        test::check (thin < -4.0f && top (bright, 3) > thirdTop[t] + 1.0f, name + "a bright one thinner and brighter: " + text (thin) + ", " + text (top (bright, 3) - thirdTop[t]));
    }
    const float plain = part (x, 0, 4000.0, 16000.0) - part (x, 0, 200.0, 2000.0);
    test::check (firstTop[2] > plain - 1.0f, "the clean one leaves the first echo nearly as it was: " + text (firstTop[2] - plain));
    test::check (thirdTop[0] < plain - 8.0f && thirdTop[3] < plain - 6.0f, "the third from tape has lost " + text (plain - thirdTop[0]) + " dB, in the cloud " + text (plain - thirdTop[3]));
    test::check (firstTop[1] < firstTop[0] - 3.0f, "buckets are darker than tape");

    // buckets: the longer the time, the narrower
    auto edge = [&] (float ms)
    {
        Rig z;
        onlyEchoes (z, DelayType::bucket, ms, 0.0f);
        const auto n = noise (4.0, fs, 0.02f);
        z.play (n);
        const Response h (n, z.l, fs, 60000);
        const float middle = h.at (600.0);
        double hz = 700.0;
        while (hz < 16000.0 && h.at (hz) > middle - 6.0f) hz *= 1.03;
        return (float) hz;
    };
    const float shortEdge = edge (60.0f), longEdge = edge (900.0f);
    std::cout << "  buckets reach up to " << text (shortEdge, 0) << " Hz at 60 ms, " << text (longEdge, 0) << " Hz at 900" << std::endl;
    test::check (shortEdge > 1.8f * longEdge && longEdge > 2000.0f && shortEdge < 10000.0f, "the bandwidth narrows as the time gets longer");

    // a sine: warmth from its own partials, nothing between them and nothing folded back; and louder ones are held together
    for (auto type : { DelayType::tape, DelayType::bucket })
    {
        const juce::String name = juce::String (delayNames[(int) type]) + ": ";
        auto tone = [&] (double hz, float level) { Rig z; onlyEchoes (z, type, 100.0f, 0.0f); z.play (sine (hz, 2.0, fs, level)); return z.l; };
        const auto soft = tone (440.0, 0.05f), hard = tone (440.0, 0.6f), high = tone (4987.0, 0.4f);
        const float third = test::toneDb (hard, 1320.0, fs, 48000) - test::toneDb (hard, 440.0, fs, 48000), softThird = test::toneDb (soft, 1320.0, fs, 48000) - test::toneDb (soft, 440.0, fs, 48000);
        test::check (third > -42.0f && third < -20.0f && softThird < third - 12.0f, name + "a third partial of " + text (third) + " dB when loud, " + text (softThird) + " when soft");
        test::check (test::rmsDb (hard, 48000) - test::rmsDb (soft, 48000) < 21.0f, name + "21.6 dB between soft and loud become " + text (test::rmsDb (hard, 48000) - test::rmsDb (soft, 48000)));
        float between = -200.0f, folded = -200.0f;
        for (double hz : { 100.0, 660.0, 1100.0, 1540.0, 3300.0, 9000.0 }) between = std::max (between, test::toneDb (hard, hz, fs, 48000) - test::toneDb (hard, 440.0, fs, 48000));
        for (int p = 5; p < 14; ++p) { const double hz = std::abs (std::fmod (p * 4987.0 + 0.5 * fs, fs) - 0.5 * fs); if (hz < 16000.0) folded = std::max (folded, test::toneDb (high, hz, fs, 48000) - test::toneDb (high, 4987.0, fs, 48000)); }
        std::cout << "  " << name << "third partial " << text (third) << " dB, between the partials " << text (between) << ", folded back " << text (folded) << std::endl;
        test::check (between < -70.0f && folded < -80.0f, name + "nothing that does not belong there: " + text (between) + ", " + text (folded) + " dB");
    }
});

static test::Suite echoWidth ("effects: the echoes get wider, their bass does not, and mono keeps them", []
{
    const double fs = 48000.0, time = 0.375;
    // power of the sides against that of the middle in the first, third and fifth echo, on average over notes that find the machine elsewhere
    auto wide = [&] (DelayType type, std::initializer_list<double> notes, double low, double high)
    {
        std::array<float, 3> found {};
        const auto x = shortChord (2.3, fs, notes);
        for (double rest : { 0.1, 0.9, 1.7, 2.6, 3.3, 4.5 })
        {
            Rig z;
            onlyEchoes (z, type, (float) (1000.0 * time), 65.0f, 60.0f);
            z.silence (rest);
            z.play (x);
            Sound mid (z.size()), side (z.size());
            for (size_t i = 0; i < mid.size(); ++i) { mid[i] = 0.5f * (z.l[i] + z.r[i]); side[i] = 0.5f * (z.l[i] - z.r[i]); }
            for (size_t k = 0; k < 3; ++k) { const double at = rest + time * (double) (2 * k + 1) - 0.05; found[k] += (pieceDb (side, at, low, high, fs) - pieceDb (mid, at, low, high, fs)) / 6.0f; }
        }
        return found;
    };
    for (auto type : allDelays)
    {
        const juce::String name = juce::String (delayNames[(int) type]) + ": ";
        const auto body = wide (type, { 110.0, 164.8, 220.0, 277.2 }, 300.0, 3000.0), bass = wide (type, { 60.0 }, 50.0, 70.0);
        std::cout << "  " << name << "sides against the middle " << text (body[0]) << ", " << text (body[1]) << ", " << text (body[2]) << " dB in the first, third and fifth echo; at 60 Hz " << text (bass[0]) << ", " << text (bass[1]) << ", " << text (bass[2]) << std::endl;
        if (type == DelayType::cloud) test::check (body[0] > -3.0f && body[2] > -3.0f, name + "wide from the first one on");
        else test::check (body[1] > body[0] + 0.7f && body[2] > body[1] + 0.7f, name + "wider from pass to pass: " + text (body[0]) + ", " + text (body[1]) + ", " + text (body[2]));
        test::check (body[2] < 3.0f, name + "but not hollow in mono: " + text (body[2]));
        test::check (std::max ({ bass[0], bass[1], bass[2] }) < -14.0f, name + "the bass stays in the middle");
        // with no width a mono sound stays (nearly) mono
        Rig none;
        onlyEchoes (none, type, 375.0f, 65.0f);
        none.play (shortChord (2.3, fs));
        double lr = 0.0, ll = 0.0, rr = 0.0;
        for (size_t i = 0; i < none.size(); ++i) { lr += (double) none.l[i] * none.r[i]; ll += (double) none.l[i] * none.l[i]; rr += (double) none.r[i] * none.r[i]; }
        test::check (lr / std::sqrt (ll * rr) > 0.95, name + "without width both sides are alike: " + text ((float) (lr / std::sqrt (ll * rr)), 3));
    }
});

static test::Suite echoCloud ("effects: the cloud melts from pass to pass and does not ring", []
{
    const double fs = 48000.0;
    // how much of an echo's power lies further than 25 ms from where it is due
    auto spread = [&] (DelayType type, int k)
    {
        Rig z;
        onlyEchoes (z, type, 375.0f, 75.0f, 60.0f);
        Sound x ((size_t) (2.6 * fs), 0.0f);
        const auto click = noise (0.004, fs, 0.4f);
        std::copy (click.begin(), click.end(), x.begin() + 2000);
        z.play (x);
        const double due = 2096.0 + 0.375 * fs * k;
        double near = 0.0, all = 0.0;
        for (auto i = (size_t) (due - 0.1875 * fs); i < (size_t) (due + 0.1875 * fs); ++i)
        {
            const double e = (double) z.l[i] * z.l[i] + (double) z.r[i] * z.r[i];
            all += e;
            if (std::abs ((double) i - due) < 0.025 * fs) near += e;
        }
        return (float) (1.0 - near / all);
    };
    const float first = spread (DelayType::cloud, 1), second = spread (DelayType::cloud, 2), fourth = spread (DelayType::cloud, 4), tape = spread (DelayType::tape, 4);
    std::cout << "  outside 25 ms: " << text (100.0f * first, 0) << " % of the first echo, " << text (100.0f * second, 0) << " % of the second, " << text (100.0f * fourth, 0) << " % of the fourth; on tape " << text (100.0f * tape, 0) << " %" << std::endl;
    test::check (first < 0.1f && second > first + 0.15f && fourth > second + 0.1f && fourth > 0.6f, "each pass in more pieces");
    test::check (tape < 0.02f, "tape keeps them in one");
    // no frequency stands out of the wash
    Rig z;
    onlyEchoes (z, DelayType::cloud, 375.0f, 85.0f, 60.0f);
    Sound x = noise (0.2, fs, 0.2f);
    x.resize ((size_t) (8.0 * fs), 0.0f);
    z.play (x);
    float highest = -200.0f, mean = 0.0f;
    int n = 0;
    std::vector<double> power ((size_t) Response::size / 2);
    Response::add (z.l, power, (size_t) (1.5 * fs));
    std::vector<float> bands;
    for (double hz = 300.0; hz < 3000.0; hz *= 1.03)
    {
        double e = 0.0;
        const int low = (int) (hz * Response::size / fs), high = std::max (low + 1, (int) (1.03 * hz * Response::size / fs));
        for (int k = low; k < high; ++k) e += power[(size_t) k];
        bands.push_back ((float) (10.0 * std::log10 (e / (high - low))));
    }
    for (size_t k = 4; k + 4 < bands.size(); ++k) { float around = 0.0f; for (size_t j = k - 4; j <= k + 4; ++j) around += bands[j] / 9.0f; highest = std::max (highest, bands[k] - around); mean += bands[k]; ++n; }
    std::cout << "  the highest peak in the wash: " << text (highest) << " dB above its surroundings" << std::endl;
    test::check (highest < 5.0f && std::isfinite (mean / (float) n), "nothing rings: " + text (highest));
});

static test::Suite echoLoop ("effects: all the way up a delay sings and stays in the room", []
{
    const double fs = 48000.0;
    const auto x = shortChord (24.0, fs);
    for (float ms : { 90.0f, 375.0f })
        for (auto type : allDelays)
        {
            const juce::String name = juce::String (delayNames[(int) type]) + ", " + text (ms, 0) + " ms: ";
            Rig z;
            onlyEchoes (z, type, ms, 100.0f, 60.0f);
            z.play (x);
            const auto end = piece (z.l, 20.0, 24.0, fs), other = piece (z.r, 20.0, 24.0, fs);
            const float level = test::rmsDb (end), low = test::bandDb (end, 20.0, 80.0, fs), body = test::bandDb (end, 120.0, 1500.0, fs), high = test::bandDb (end, 4000.0, 20000.0, fs);
            double mean = 0.0;
            for (float s : end) mean += s;
            std::cout << "  " << name << text (level) << " dB after 20 s (" << text (test::rmsDb (piece (z.l, 1.0, 5.0, fs))) << " at first), lows " << text (low - body) << ", highs " << text (high - body) << std::endl;
            const bool sings = type == DelayType::tape || type == DelayType::bucket;
            test::check (level < -9.0f && level > (sings ? -30.0f : -60.0f) && test::rmsDb (other) < -9.0f, name + "it holds its level: " + text (level));
            test::check (low < body - 12.0f && high < body - 20.0f, name + "in the middle of the spectrum");
            test::check (std::abs (mean / (double) end.size()) < 0.002, name + "no direct current");
            // a little less than that and it goes away
            Rig less;
            onlyEchoes (less, type, ms, 95.0f, 60.0f);
            less.play (x);
            test::check (test::rmsDb (piece (less.l, 20.0, 24.0, fs)) < test::rmsDb (piece (less.l, 1.0, 5.0, fs)) - 15.0f, name + "at 95 % it fades");
        }
});

static test::Suite echoDuck ("effects: the echoes step back while there is something in front of them", []
{
    const double fs = 48000.0;
    for (float db : { -12.0f, -30.0f })
        for (auto type : allDelays)
        {
            // a chord for a second, silence for one: what comes out besides the dry sound
            auto x = chord ({ 220.0, 277.2, 329.6 }, 1.5, fs, db);
            for (size_t i = 0; i < 240; ++i) x[i] *= (float) i / 240.0f;
            x.resize ((size_t) (3.5 * fs), 0.0f);
            auto wet = [&] (float duck) { Rig z; onlyEchoes (z, type, 250.0f, 85.0f); z[delayDuck] = duck; z.play (x); return z.l; };
            const auto none = wet (0.0f), half = wet (50.0f), full = wet (100.0f);
            auto less = [&] (const Sound& y, double from, double to) { return test::rmsDb (piece (none, from, to, fs)) - test::rmsDb (piece (y, from, to, fs)); };
            const auto name = juce::String (delayNames[(int) type]) + " at " + text (db, 0) + ": ";
            const float held = less (full, 0.6, 1.4), middle = less (half, 0.6, 1.4), soon = less (full, 1.5, 1.55), later = less (full, 1.8, 1.9), gone = less (full, 2.6, 3.0);
            if (type == DelayType::tape) std::cout << "  " << name << text (held) << " dB back under the chord, " << text (soon) << " right after it, " << text (later) << " after 0.35 s, " << text (gone) << " after a second" << std::endl;
            test::check (std::abs (held - 14.0f) < 1.0f && std::abs (middle - 7.0f) < 0.7f, name + "14 dB at 100 %, 7 at 50: " + text (held) + ", " + text (middle));
            test::check (soon > 9.0f && later < 8.0f && later > 1.0f && gone < 1.0f, name + "comes forward again within half a second: " + text (soon) + ", " + text (later) + ", " + text (gone));
        }
    // quick enough for a note that comes out of nothing
    Rig z, plain;
    for (auto* r : { &z, &plain }) { onlyEchoes (*r, DelayType::clean, 100.0f, 95.0f); r->play (chord ({ 220.0 }, 0.3, fs, -15.0f)); }
    for (auto* r : { &z, &plain }) r->silence (1.0);
    z[delayDuck] = 100.0f;
    for (auto* r : { &z, &plain }) r->play (chord ({ 440.0 }, 0.1, fs, -15.0f));
    const size_t from = z.size() - 4800;
    const float after = test::rmsDb (plain.l, from + 1200, from + 2400) - test::rmsDb (z.l, from + 1200, from + 2400);
    test::check (after > 8.0f, "after 25 ms it has gone back by " + text (after) + " dB");
});

static test::Suite echoTypes ("effects: echoes outlive another type of delay", []
{
    const double fs = 48000.0;
    for (int a = 0; a < 4; ++a)
        for (int b = 0; b < 4; ++b)
        {
            if (a == b) continue;
            Rig z, still;
            for (auto* r : { &z, &still }) { onlyEchoes (*r, allDelays[a], 300.0f, 80.0f, 40.0f); r->play (shortChord (0.7, fs)); }
            z.s.delayType = allDelays[b];
            for (auto* r : { &z, &still }) r->silence (1.2);
            float most = 0.0f;
            for (double t = 0.7; t < 1.7; t += 0.3) most = std::max (most, std::abs (test::rmsDb (piece (z.l, t, t + 0.3, fs)) - test::rmsDb (piece (still.l, t, t + 0.3, fs))));
            test::check (most < 4.5f, juce::String (delayNames[a]) + " to " + delayNames[b] + ": within " + text (most) + " dB of what would have been");
        }
});

static test::Suite choruses ("effects: every chorus is wide, soft and does not ring", []
{
    const double fs = 48000.0;
    const auto x = noise (6.0, fs, 0.1f);
    auto set = [] (Rig& z, int type, float mix = 100.0f) { z.on (Fx::chorus).s.chorusType = (ChorusType) type; z[chorusMix] = mix; };
    for (int type = 0; type < (int) ChorusType::count; ++type)
    {
        const auto name = chorusTypeNames()[type];
        const bool dimension = type == (int) ChorusType::dimension;
        for (float ms : { 3.0f, 8.0f, 20.0f })
        {
            Rig z;
            set (z, type);
            z[chorusDelay] = ms;
            z.play (x);
            const Response h (x, z.l, fs, 16000);
            float lowest = 100.0f, highest = -100.0f;
            for (double hz = 300.0; hz < 4200.0; hz *= 1.19) { const float d = h.at (hz, 0.12); lowest = std::min (lowest, d); highest = std::max (highest, d); }
            const double same = alike (z.l, z.r, 16000);
            std::cout << "  " << name << ", " << ms << " ms: " << text (lowest) << " .. " << text (highest) << " dB between 300 Hz and 4 kHz, " << text (h.at (11000.0)) << " dB at 11 kHz, sides alike "
                      << text ((float) same, 2) << ", 50 Hz " << text (h.at (50.0)) << " dB" << std::endl;
            test::check (highest - lowest < 7.0f && highest < 4.0f, name + ": no peak stands out: " + text (highest) + " dB");
            test::check (same < (dimension ? 0.6 : 0.3), name + ": wide from a mono sound: " + text ((float) same, 2));
            test::check (std::abs (h.at (50.0)) < 1.5f, name + ": the lows stay: " + text (h.at (50.0)) + " dB");
            // the copies have no highs: only what is left of the dry sound does
            test::check (h.at (11000.0) < (dimension ? -1.8f : -14.0f), name + ": soft at the top: " + text (h.at (11000.0)) + " dB");
        }
        // the copies bend the pitch a little, and not further when they turn faster
        for (float rate : { 0.5f, 5.0f })
        {
            Rig z;
            set (z, type);
            z[chorusDepth] = 100.0f;
            z[chorusRate] = rate;
            z.play (sine (2000.0, 4.0, fs));
            const double near = dimension ? 1.013 : 1.026;
            const float around = test::bandDb (z.l, 2000.0 / near, 2000.0 * near, fs, 32000), outside = std::max (test::bandDb (z.l, 1000.0, 1880.0 * 1.026 / near, fs, 32000), test::bandDb (z.l, 2120.0 / 1.026 * near, 3600.0, fs, 32000));
            test::check (outside < around - 26.0f, name + ": at " + text (rate) + " Hz the sound stays within " + (dimension ? "a quarter" : "a semi") + "tone: " + text (outside - around) + " dB outside");
            // what they add are harmonics, softly; between those is nothing
            const float bent = std::max (test::bandDb (z.l, 3850.0, 4150.0, fs, 32000), test::bandDb (z.l, 5800.0, 6200.0, fs, 32000)) - around;
            const float dirt = std::max (test::bandDb (z.l, 2500.0, 3500.0, fs, 32000), test::bandDb (z.l, 4500.0, 5500.0, fs, 32000)) - around;
            const float far = std::max ({ test::bandDb (z.l, 8500.0, 9500.0, fs, 32000), test::bandDb (z.l, 10500.0, 11500.0, fs, 32000), test::bandDb (z.l, 14500.0, 20000.0, fs, 32000) }) - around;
            std::cout << "    a sine at " << text (rate) << " Hz: harmonics " << text (bent) << " dB, between them " << text (dirt) << " dB, above " << text (far) << " dB" << std::endl;
            test::check (bent < -36.0f && bent > -90.0f, name + ": the lines bend softly: " + text (bent) + " dB");
            test::check (dirt < -64.0f && far < -85.0f, name + ": and add nothing else: " + text (dirt) + ", " + text (far) + " dB");
        }
        // as loud as the dry sound
        const auto notes = chord ({ 220.0, 277.2, 329.6 }, 4.0, fs, -18.0f);
        for (float mix : { 40.0f, 100.0f })
        {
            Rig z;
            set (z, type, mix);
            z.play (notes);
            const float louder = loudness (z.l, z.r, fs, 24000) - loudness (notes, notes, fs, 24000);
            test::check (std::abs (louder) < 1.2f, name + ": as loud as before at " + text (mix, 0) + " %: " + text (louder) + " dB");
        }
    }
    {
        // Dimension: whatever the copies do, both sides together are the same sound
        const auto a = chord ({ 220.0, 330.0 }, 2.0, fs, -15.0f), b = chord ({ 262.0, 392.0 }, 2.0, fs, -15.0f);
        Rig y, z;
        for (auto* each : { &y, &z }) set (*each, (int) ChorusType::dimension);
        y[chorusDepth] = 0.0f;
        z[chorusDepth] = 100.0f;
        z[chorusDelay] = 17.0f;
        z[chorusRate] = 3.0f;
        y.play (a, b);
        z.play (a, b);
        Sound mono = y.l, other = z.l;
        for (size_t i = 0; i < mono.size(); ++i) { mono[i] += y.r[i]; other[i] += z.r[i]; }
        const float left = test::rmsDb (minus (y.l, z.l)) - test::rmsDb (y.l), both = test::rmsDb (minus (mono, other)) - test::rmsDb (mono);
        test::check (left > -10.0f && both < -90.0f, "Dimension: the copies are heard (" + text (left) + " dB) and vanish in mono (" + text (both) + " dB)");
    }
    {
        // Vintage: one copy a side, so its way can be followed. No two rounds are quite as long
        Rig z;
        set (z, (int) ChorusType::vintage);
        z[chorusRate] = 1.0f;
        z[chorusDepth] = 60.0f;
        z.play (sine (500.0, 16.0, fs));
        auto l = turning (z.l, 500.0, fs), r = turning (z.r, 500.0, fs);
        l.erase (l.begin(), l.begin() + 100);
        r.erase (r.begin(), r.begin() + 100);
        const auto turns = rounds (l);
        const auto [shortest, longest] = std::minmax_element (turns.begin(), turns.end());
        test::check (turns.size() > 12 && *longest < 1.12 && *shortest > 0.9 && *longest - *shortest > 0.02, "Vintage goes round in " + text ((float) *shortest, 3) + " to " + text ((float) *longest, 3) + " s");
        double lr = 0.0, ll = 0.0, rr = 0.0, ml = 0.0, mr = 0.0;
        for (size_t i = 0; i < l.size(); ++i) { ml += l[i] / (double) l.size(); mr += r[i] / (double) l.size(); }
        for (size_t i = 0; i < l.size(); ++i) { lr += (l[i] - ml) * (r[i] - mr); ll += (l[i] - ml) * (l[i] - ml); rr += (r[i] - mr) * (r[i] - mr); }
        test::check (lr / std::sqrt (ll * rr) < -0.85, "and one side comes when the other goes: " + text ((float) (lr / std::sqrt (ll * rr)), 2));
    }
});

static test::Suite phasers ("effects: the phaser sweeps, sings and stays in bounds", []
{
    const double fs = 48000.0;
    const auto x = noise (3.0, fs, 0.1f);
    auto still = [&] (float feedback, float mix, float level = 1.0f)
    {
        Rig z;
        z.on (Fx::phaser);
        z[phaserDepth] = 0.0f; z[phaserFeedback] = feedback; z[phaserMix] = mix; z[phaserCentre] = 1000.0f;
        Sound in = x;
        for (auto& s : in) s *= level;
        z.play (in);
        for (auto* c : { &z.l, &z.r }) for (auto& s : *c) s /= level;
        return std::pair (z.l, z.r);
    };
    {
        const auto z = still (0.0f, 50.0f);
        const Response h (x, z.first, fs, 16000), other (x, z.second, fs, 16000);
        // four holes near where eight equal stages turn by 180, 540, 900 and 1260 degrees, and not at the same places on both sides
        float apart = 0.0f;
        for (double at : { 0.1989, 0.6682, 1.4966, 5.0273 })
        {
            const double w = std::tan (juce::MathConstants<double>::pi * 1000.0 / fs) * at, hz = std::atan (w) * fs / juce::MathConstants<double>::pi;
            double hole = hz, hole2 = hz;
            for (double k = hz / 1.25; k < hz * 1.25; k *= 1.01) { if (h.at (k, 0.012) < h.at (hole, 0.012)) hole = k; if (other.at (k, 0.012) < other.at (hole2, 0.012)) hole2 = k; }
            test::check (h.at (hole, 0.012) < (hz > 4000.0 ? -8.0f : -14.0f), "a hole near " + text ((float) hz, 0) + " Hz: " + text (h.at (hole, 0.012)) + " dB at " + text ((float) hole, 0));
            apart = std::max (apart, (float) std::abs (std::log2 (hole / hole2)));
        }
        test::check (apart > 0.02f, "the sides are not quite alike: " + text (apart, 2) + " octaves");
        test::check (h.at (414.0, 0.02) > 1.5f && h.at (2400.0, 0.02) > 1.0f, "and hills between them");
    }
    for (float feedback : { -100.0f, 100.0f })
    {
        auto top = [&] (const Response& h, float& where) { float highest = -100.0f; for (double hz = 100.0; hz < 12000.0; hz *= 1.01) if (h.at (hz, 0.01) > highest) { highest = h.at (hz, 0.01); where = (float) hz; } return highest; };
        const Response h (x, still (feedback, 100.0f, 0.1f).first, fs, 16000), loud (x, still (feedback, 100.0f, 8.0f).first, fs, 16000);
        float where = 0.0f, there = 0.0f;
        const float highest = top (h, where), high = top (loud, there);
        std::cout << "  feedback " << feedback << " %: +" << text (highest) << " dB at " << text (where, 0) << " Hz, +" << text (high) << " when it is loud, 30 Hz " << text (h.at (30.0)) << " dB, 18 kHz " << text (h.at (18000.0)) << " dB" << std::endl;
        test::check (highest > 5.0f && highest < 22.0f && h.at (30.0) < 3.0f && h.at (18000.0) < -12.0f, "it sings in the middle only");
        test::check (high < highest - 3.0f && high > 2.0f, "and rounder the louder it gets: +" + text (high) + " dB");
    }
    {
        Rig z;
        z.on (Fx::phaser);
        z[phaserRate] = 1.0f;
        z[phaserDepth] = 100.0f;
        z.play (x);
        test::check (alike (z.l, z.r) < 0.85, "the sides sweep apart");
    }
    {
        // the way of the stages, from how far they turn a sine
        Rig z;
        z.on (Fx::phaser);
        z[phaserRate] = 1.0f; z[phaserDepth] = 60.0f; z[phaserFeedback] = 0.0f; z[phaserMix] = 100.0f; z[phaserCentre] = 1000.0f;
        z.play (sine (1000.0, 16.0, fs));
        auto way = turning (z.l, 1000.0, fs);
        way.erase (way.begin(), way.begin() + 200);
        const auto turns = rounds (way);
        const auto [shortest, longest] = std::minmax_element (turns.begin(), turns.end());
        test::check (turns.size() > 12 && *longest < 1.12 && *shortest > 0.88 && *longest - *shortest > 0.02, "no two sweeps are as long: " + text ((float) *shortest, 3) + " to " + text ((float) *longest, 3) + " s");
        const auto [lo, hi] = std::minmax_element (way.begin(), way.end());
        // (at 1 kHz equal steps in turns are nearly equal steps in octaves around the centre)
        const auto under = std::count_if (way.begin(), way.end(), [m = 0.5 * (*lo + *hi)] (double v) { return v < m; });
        test::check ((double) under > 0.55 * (double) way.size(), "it stays longest at the bottom: " + text (100.0f * (float) under / (float) way.size(), 0) + " % of the time in the lower half");
    }
});

//==============================================================================
namespace
{
juce::String kindName (int type) { return reverbTypeNames()[type]; }
/** The reverb alone, all of it wet. */
struct Wet : Rig
{
    Wet (int type, float decay, double rate = 48000.0) : Rig (rate)
    {
        on (Fx::reverb).s.reverbType = type;
        (*this)[reverbDecay] = decay;
        (*this)[reverbMix] = 100.0f;
        (*this)[reverbPredelay] = 0.0f;
    }
};
Sound click (double seconds, double fs) { Sound x ((size_t) (seconds * fs), 0.0f); x[0] = 1.0f; return x; }
/** What is left of a sound around a frequency, some two thirds of an octave wide. */
Sound around (const Sound& x, double hz, double fs)
{
    std::array<st::dsp::Svf, 3> f;
    for (auto& e : f) { e.prepare (fs, 1); e.setParameters (st::dsp::SvfMode::bandPass, hz, 1.2); }
    Sound y = x;
    for (auto& s : y) for (auto& e : f) s = e.processSample (0, s);
    return y;
}
float bandDb (const Sound& x, double hz, double fs, double from, double to) { return test::rmsDb (around (x, hz, fs), (size_t) (from * fs), (size_t) (to * fs)); }
/** 1: the same on both sides, 0: nothing to do with each other. */
double likeness (const Sound& l, const Sound& r, size_t from = 0)
{
    double lr = 0.0, ll = 0.0, rr = 0.0;
    for (size_t i = from; i < l.size(); ++i) { lr += (double) l[i] * r[i]; ll += (double) l[i] * l[i]; rr += (double) r[i] * r[i]; }
    return lr / std::sqrt (ll * rr + 1.0e-30);
}
/** Cents by which a tone strays, where it is loud enough to be heard: the root of the mean square over 10 ms windows. */
float strays (const Sound& x, double hz, double fs, size_t from)
{
    const auto y = around (x, hz, fs);
    const auto window = (size_t) (0.01 * fs);
    std::vector<std::complex<double>> z;
    for (size_t i = from; i + window <= y.size(); i += window)
    {
        std::complex<double> sum;
        for (size_t k = 0; k < window; ++k) sum += (double) y[i + k] * std::polar (0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * (double) k / (double) window), -juce::MathConstants<double>::twoPi * hz * (double) (i + k) / fs);
        z.push_back (sum);
    }
    double sum = 0.0, weight = 0.0;
    for (size_t i = 1; i < z.size(); ++i)
    {
        const double off = std::arg (z[i] * std::conj (z[i - 1])) / juce::MathConstants<double>::twoPi / 0.01, cents = 1200.0 * std::log2 (1.0 + off / hz), w = std::abs (z[i]) * std::abs (z[i - 1]);
        sum += w * cents * cents;
        weight += w;
    }
    return (float) std::sqrt (sum / weight);
}
}

static test::Suite reverbs ("effects: every reverb rings as long as it says, after its pre-delay, and gets darker as it rings", []
{
    for (double fs : { 48000.0, 96000.0 })
        for (int type = 0; type < (int) ReverbType::count; ++type)
        {
            Wet z (type, 2.0f, fs);
            z[reverbPredelay] = 100.0f;
            Sound x = noise (0.02, fs, 0.5f);
            x.resize ((size_t) (3.0 * fs), 0.0f);
            z.play (x);
            const auto name = kindName (type) + " at " + juce::String (fs);
            test::check (test::peak (Sound (z.l.begin(), z.l.begin() + (long) (0.0995 * fs))) < 1.0e-5f, name + ": nothing before the pre-delay");
            test::check (test::rmsDb (z.l, (size_t) (0.1 * fs), (size_t) (0.4 * fs)) > -60.0f, name + ": sounds after it");
            auto falls = [&] (double hz) { return bandDb (z.l, hz, fs, 0.9, 1.2) - bandDb (z.l, hz, fs, 1.9, 2.2); };
            const float middle = falls (1000.0), high = falls (6000.0);
            std::cout << "  " << name << ": 1 kHz falls by " << text (middle) << " dB in a second, 6 kHz by " << text (high) << std::endl;
            test::check (std::abs (middle - 30.0f) < (type == (int) ReverbType::halo ? 5.0f : 3.0f), name + ": 1 kHz falls by " + text (middle) + " dB in a second of 30");
            test::check (type == (int) ReverbType::halo ? high > middle - 6.0f : high > middle + 8.0f, name + ": the highs go sooner, by " + text (high) + " dB");
        }
});

static test::Suite reverbDecays ("effects: a reverb's decay holds from short to long, at every rate, and as loud", []
{
    for (int type = 0; type < (int) ReverbType::count; ++type)
    {
        float level48 = 0.0f;
        for (double fs : { 48000.0, 44100.0, 88200.0, 192000.0 })
        {
            Wet z (type, 1.5f, fs);
            z.play (chord ({ 110.0, 164.8, 220.0, 277.2 }, 1.5, fs, -15.0f));
            const float level = loudness (z.l, z.r, fs, (size_t) (0.4 * fs));
            if (fs < 48001.0 && fs > 47999.0) level48 = level;
            test::check (std::abs (level - level48) < 2.0f, kindName (type) + " at " + juce::String (fs) + ": " + text (level - level48) + " dB from what it is at 48 kHz");
        }
        test::check (std::abs (level48 + 15.0f) < 5.0f, kindName (type) + ": a chord of -15 dB rings at " + text (level48) + " LUFS");
        for (float decay : { 0.6f, 6.0f })
        {
            Wet z (type, decay);
            z.play (click (0.3 + 0.75 * decay, 48000.0));
            // (from after it has built up: the clouds take their time)
            const double a = 0.2 + 0.2 * decay, b = a + 0.4 * decay, w = 0.08 * decay;
            const float fell = bandDb (z.l, 1000.0, 48000.0, a, a + w) - bandDb (z.l, 1000.0, 48000.0, b, b + w);
            if (type < (int) ReverbType::bloom || decay > 1.0f)
                test::check (std::abs (fell - 24.0f) < 5.0f, kindName (type) + ", " + text (decay) + " s: falls by " + text (fell) + " dB in 0.4 of it, of 24");
        }
    }
});

static test::Suite reverbTops ("effects: a reverb has a soft top, a tight bottom and wide sides", []
{
    const double fs = 48000.0;
    for (int type = 0; type < (int) ReverbType::count; ++type)
    {
        Wet z (type, 2.5f);
        const auto x = noise (6.0, fs, 0.2f, 5);
        z.play (x);
        const Response both (x, z.l, fs, 48000);
        const auto name = kindName (type);
        const float top = both.at (15000.0) - both.at (1500.0, 0.5), bottom = both.at (35.0, 0.2) - both.at (300.0, 0.5);
        const double low = likeness (around (z.l, 70.0, fs), around (z.r, 70.0, fs), 48000), middle = likeness (around (z.l, 800.0, fs), around (z.r, 800.0, fs), 48000),
                     high = likeness (around (z.l, 4000.0, fs), around (z.r, 4000.0, fs), 48000);
        std::cout << "  " << name << ": 15 kHz " << text (top) << " dB, 35 Hz " << text (bottom) << " dB, sides alike " << text ((float) low, 2) << " / " << text ((float) middle, 2) << " / " << text ((float) high, 2) << std::endl;
        test::check (top < -12.0f, name + ": 15 kHz is " + text (top) + " dB under the middle");
        test::check (bottom < -9.0f, name + ": 35 Hz is " + text (bottom) + " dB under 300 Hz");
        test::check (low > 0.7, name + ": the lows are in the middle: " + text ((float) low, 2));
        test::check (std::abs (middle) < 0.45 && std::abs (high) < 0.35, name + ": the rest is wide: " + text ((float) middle, 2) + ", " + text ((float) high, 2));
        Sound mono = z.l;
        for (size_t i = 0; i < mono.size(); ++i) mono[i] = 0.5f * (z.l[i] + z.r[i]);
        const float lost = loudness (z.l, z.r, fs, 48000) - 3.0103f - loudness (mono, Sound (mono.size(), 0.0f), fs, 48000);
        test::check (lost < 4.0f, name + ": in mono it loses " + text (lost) + " dB");
    }
});

static test::Suite reverbTails ("effects: a reverb is dense, keeps the pitch and never stands still", []
{
    const double fs = 48000.0;
    for (int type = 0; type < (int) ReverbType::count; ++type)
    {
        const auto name = kindName (type);
        {
            // of samples that fall like noise a third is above their own root mean square; of single echoes hardly any
            Wet z (type, 2.5f);
            z.play (click (0.9, fs));
            float least = 1.0f;
            for (double at : { 0.25, 0.4, 0.6 })
            {
                const auto from = (size_t) (at * fs), n = (size_t) (0.03 * fs);
                const float rms = juce::Decibels::decibelsToGain (test::rmsDb (z.l, from, from + n));
                int above = 0;
                for (size_t i = from; i < from + n; ++i) above += std::abs (z.l[i]) > rms ? 1 : 0;
                least = std::min (least, (float) above / (float) n / 0.3173f);
            }
            test::check (least > 0.7f, name + ": as dense as noise is 1: " + text (least, 2));
        }
        Wet z (type, 4.0f);
        z.play (sine (440.0, 7.0, fs, 0.2f));
        const float off = strays (z.l, 440.0, fs, (size_t) (2.0 * fs));
        std::cout << "  " << name << ": a held tone strays by " << text (off, 2) << " cents" << std::endl;
        test::check (off < 6.0f, name + ": a held tone strays by " + text (off, 2) + " cents");
        // the same second again is not the same
        if (type != (int) ReverbType::spring && type != (int) ReverbType::room && type != (int) ReverbType::ambience)
        {
            const auto y = around (z.l, 440.0, fs);
            const size_t second = (size_t) (440.0 * fs / 440.0);
            Sound a (y.end() - (long) (3 * second), y.end() - (long) (2 * second)), b (y.end() - (long) second, y.end());
            test::check (likeness (a, b) < 0.98, name + ": moves under a held tone");
        }
    }
});

static test::Suite reverbHalo ("effects: Halo climbs, Nebula comes slowly", []
{
    const double fs = 48000.0;
    auto x = sine (330.0, 1.2, fs, 0.2f);
    for (size_t i = 0; i < 960; ++i) { x[i] *= (float) i / 960.0f; x[x.size() - 1 - i] *= (float) i / 960.0f; }
    x.resize ((size_t) (4.2 * fs), 0.0f);
    auto above = [&] (int type, double hz, double from) { Wet z (type, 5.0f); z.play (x); return bandDb (z.l, hz, fs, from, from + 0.6) - bandDb (z.l, 330.0, fs, from, from + 0.6); };
    const int halo = (int) ReverbType::halo;
    const float early = above (halo, 660.0, 0.6), late = above (halo, 660.0, 3.4), second = above (halo, 1320.0, 3.4), twelfth = above (halo, 990.0, 0.6), glass = above (halo, 9000.0, 3.4), hall = above ((int) ReverbType::hall, 660.0, 3.4);
    std::cout << "  the octave over the tone: " << text (early) << " dB, two seconds after it " << text (late) << " dB (a hall: " << text (hall) << "); two octaves " << text (second) << ", 9 kHz " << text (glass) << std::endl;
    test::check (early > -20.0f && early < 0.0f, "the octave joins in softly: " + text (early) + " dB");
    test::check (late > early + 5.0f && late > hall + 15.0f, "and takes over in the tail: " + text (late) + " dB");
    test::check (second > -25.0f, "the next octave follows: " + text (second) + " dB");
    test::check (twelfth < early - 2.0f && twelfth > hall - 60.0f, "a little of the fifth: " + text (twelfth) + " dB");
    test::check (glass < std::max (late, second) - 28.0f, "but it is never glassy: 9 kHz at " + text (glass) + " dB");
    // held for long it stays where it is
    Wet held (halo, 20.0f);
    held[reverbTone] = 100.0f;
    held.play (chord ({ 220.0, 330.0 }, 12.0, fs, -12.0f));
    test::check (test::rmsDb (held.l, held.size() - 48000) < -2.0f, "it does not run away: " + text (test::rmsDb (held.l, held.size() - 48000)) + " dB");

    auto swells = [&] (int type) { Wet z (type, 6.0f); z.play (click (1.5, fs)); return test::rmsDb (z.l, (size_t) (0.4 * fs), (size_t) (0.7 * fs)) - test::rmsDb (z.l, 0, (size_t) (0.08 * fs)); };
    const float cloud = swells ((int) ReverbType::nebula), walls = swells ((int) ReverbType::hall);
    test::check (cloud > 9.0f && walls < 3.0f, "Nebula after half a second is " + text (cloud) + " dB above its beginning, a hall " + text (walls));
});

static test::Suite reverbDucks ("effects: a ducked reverb makes room for the notes and comes back in the gaps", []
{
    const double fs = 48000.0;
    auto x = chord ({ 196.0, 293.7, 392.0 }, 1.0, fs, -15.0f);
    x.resize ((size_t) (2.6 * fs), 0.0f);
    for (float level : { 1.0f, 0.1f })                          // what is loud is a matter of what else there is
    {
        auto y = x;
        for (auto& s : y) s *= level;
        auto play = [&] (float duck) { Wet z ((int) ReverbType::hall, 3.0f); z[reverbDuck] = duck; z.play (y); return z.l; };
        const auto open = play (0.0f), half = play (50.0f), full = play (100.0f);
        auto down = [&] (const Sound& a, double from, double to) { return test::rmsDb (a, (size_t) (from * fs), (size_t) (to * fs)) - test::rmsDb (open, (size_t) (from * fs), (size_t) (to * fs)); };
        test::check (std::abs (down (full, 0.1, 0.95) + 12.0f) < 0.7f, "100 % takes it back by " + text (-down (full, 0.1, 0.95)) + " dB");
        test::check (std::abs (down (half, 0.1, 0.95) + 6.0f) < 0.5f, "50 % by " + text (-down (half, 0.1, 0.95)));
        test::check (down (full, 0.03, 0.045) < -9.0f, "within some 30 ms: " + text (down (full, 0.03, 0.045)));
        const float soon = down (full, 1.25, 1.35), later = down (full, 1.7, 1.8), back = down (full, 2.2, 2.4);
        test::check (soon < -5.0f && later > -4.5f && later < -0.5f && back > -1.0f, "in the gap it swells: " + text (soon) + ", " + text (later) + ", " + text (back) + " dB");
    }
});

static test::Suite reverbLoud ("effects: a reverb bends when it is hit hard, and only then", []
{
    const double fs = 48000.0;
    for (int type : { (int) ReverbType::plate, (int) ReverbType::hall, (int) ReverbType::spring, (int) ReverbType::nebula })
    {
        auto gain = [&] (float level) { Wet z (type, 2.0f); z.play (sine (330.0, 3.0, fs, level)); return test::rmsDb (z.l, (size_t) fs) - dbOf (level); };
        const float soft = gain (0.02f), usual = gain (0.2f), hard = gain (4.0f);
        test::check (std::abs (usual - soft) < 0.4f, kindName (type) + ": as loud as any synth is, it is straight: " + text (usual - soft, 2) + " dB");
        test::check (hard < soft - (type == (int) ReverbType::spring ? 1.5f : 4.0f), kindName (type) + ": far too loud it gives by " + text (soft - hard) + " dB");
    }
});

static test::Suite reverbMoves ("effects: nothing clicks in any reverb, whatever is turned", []
{
    const double fs = 48000.0;
    float worst = -200.0f;
    for (int type = 0; type < (int) ReverbType::count; ++type)
        for (auto k : { reverbDecay, reverbSize, reverbPredelay, reverbTone, reverbDuck })
        {
            Wet z (type, 2.0f);
            auto next = [&] (double seconds)
            {
                auto s = sine (110.0, seconds, fs, 0.25f, std::fmod (110.0 * (double) z.size() / fs, 1.0));
                if (z.size() == 0) for (size_t i = 0; i < 2400; ++i) s[i] *= 0.5f - 0.5f * (float) std::cos (juce::MathConstants<double>::pi * (double) i / 2400.0);
                z.play (s);
            };
            next (0.6);
            for (float to : { 1.0f, 0.0f, 0.6f }) { z[k] = TargetRanges::get().toPlain (target::fx (k), to); next (0.25); }
            const float d = std::max (clickDb (z.l, fs, 8000), clickDb (z.r, fs, 8000));
            worst = std::max (worst, d);
            test::check (d < -78.0f, kindName (type) + ", " + target::id (target::fx (k)) + ": " + text (d) + " dB");
        }
    std::cout << "  the worst: " << text (worst) << " dB" << std::endl;
});

static test::Suite reverbEnds ("effects: a reverb's tail is as long as the host is told", []
{
    const double fs = 48000.0;
    for (int type = 0; type < (int) ReverbType::count; ++type)
        for (float decay : { 0.1f, 1.0f, 4.0f })
        {
            Wet z (type, decay);
            z[reverbSize] = 100.0f;
            z.s.base = z.v;
            z.play (chord ({ 110.0, 220.0, 277.2 }, 1.0, fs, -12.0f));
            const float loud = test::rmsDb (z.l, (size_t) (0.6 * fs));
            const double tail = z.fx.getTailSeconds (z.s);
            z.silence (tail + 0.1);
            const float after = test::rmsDb (z.l, z.size() - (size_t) (0.1 * fs));
            test::check (after < loud - 57.0f && tail < 1.2 * decay + 1.5, kindName (type) + ", " + text (decay) + " s: " + text (after - loud) + " dB after " + text ((float) tail, 2) + " s");
        }
});

static test::Suite reverbCosts ("effects: what every reverb costs", []
{
    for (double fs : { 48000.0, 96000.0 })
    {
        juce::String line = "  " + juce::String (fs) + " Hz, % of a core:";
        const auto x = noise (0.3, fs, 0.1f);
        float most = 0.0f;
        for (int type = 0; type < (int) ReverbType::count; ++type)
        {
            Wet z (type, 3.0f, fs);
            z.play (x);
            double best = 1.0e9;
            for (int k = 0; k < 5; ++k) { const double t = test::threadMs(); z.play (x); best = std::min (best, test::threadMs() - t); }
            const float percent = (float) (best / 3.0);
            most = std::max (most, percent);
            line << " " << kindName (type) << " " << text (percent, 2);
        }
        std::cout << line << std::endl;
        test::check (most < (fs < 50000.0 ? 1.5f : 3.0f), "the dearest takes " + text (most, 2) + " %");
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

static test::Suite awake ("effects: a short sound is not slept over, however wet the effect", []
{
    for (int f = 0; f < kNumFx; ++f)
        for (float late : { 0.0f, 100.0f })
        {
            Rig z;
            z.on ((Fx) f);
            for (auto t : { driveMix, chorusMix, phaserMix, delayMix, reverbMix, compMix }) z[t] = 100.0f;
            z.s.delaySync = false;
            z[delayTime] = late > 0.0f ? 1900.0f : 40.0f;
            z[delayFeedback] = 0.0f;
            z[chorusDelay] = late > 0.0f ? 30.0f : 2.0f;
            z[reverbPredelay] = 2.0f * late;
            z.silence (8.0);                                        // long asleep
            Sound x (3 * 48000, 0.0f);
            for (size_t i = 0; i < 480; ++i) x[i] = 0.3f * (float) std::sin (0.06 * (double) i);
            z.play (x);
            const float level = test::peak (z.l);
            test::check (level > 0.02f, "effect " + juce::String (f) + (late > 0.0f ? ", late" : "") + ": a tick of 10 ms comes out with a peak of " + juce::String (level, 3));
        }
});

static test::Suite rested ("effects: what was played before a rest is forgotten by the next note", []
{
    const double fs = 48000.0;
    Sound tick (96000, 0.0f);
    for (size_t i = 0; i < 240; ++i) tick[i] = 0.001f * (float) std::sin (0.06 * (double) i);
    const auto loud = chord ({ 110.0, 164.8, 220.0 }, 2.0, fs, -12.0f);
    using Turn = std::function<void (Rig&)>;
    /** What the next sound gives, with and without something loud before the rest, and what is turned in the rest. */
    auto next = [&] (const Turn& before, const Turn& meanwhile, const Sound& x, bool played)
    {
        auto z = std::make_unique<Rig>();
        before (*z);
        z->play (played ? loud : Sound (loud.size(), 0.0f));
        for (int k = 0; k < 400 && ! z->fx.isSilent(); ++k) z->silence (0.1);
        test::check (z->fx.isSilent(), "at rest");
        meanwhile (*z);
        const size_t from = z->size();
        z->play (x);
        return Sound (z->l.begin() + (long) from, z->l.end());
    };
    auto same = [&] (const juce::String& what, const Turn& before, const Turn& meanwhile, const Sound& x)
    {
        const float with = dbOf (test::peak (next (before, meanwhile, x, true))), without = dbOf (test::peak (next (before, meanwhile, x, false)));
        test::check (std::abs (with - without) < 1.0f, what + ": " + text (with) + " dB with something before the rest, " + text (without) + " without");
    };
    for (auto type : allDelays)
        same (juce::String ("echoes on a ") + delayNames[(int) type] + " that was not in the mix",
              [type] (Rig& z) { z.on (Fx::delay); z.s.delayType = type; z.s.delaySync = false; z[delayTime] = 375.0f; z[delayFeedback] = 40.0f; z[delayMix] = 0.0f; },
              [] (Rig& z) { z[delayMix] = 45.0f; }, tick);
    same ("a room that has become Bloom",
          [] (Rig& z) { z.on (Fx::reverb); z.s.reverbType = (int) ReverbType::room; z[reverbDecay] = 0.3f; z[reverbMix] = 40.0f; },
          [] (Rig& z) { z.s.reverbType = (int) ReverbType::bloom; z[reverbDecay] = 3.0f; z[reverbSize] = 100.0f; }, tick);

    // what follows the loudness: 23 dB softer than before
    const auto soft = sine (220.0, 1.0, fs, 0.02f);
    auto follows = [&] (const juce::String& what, const Turn& before)
    {
        const float with = test::rmsDb (next (before, [] (Rig&) {}, soft, true)), without = test::rmsDb (next (before, [] (Rig&) {}, soft, false));
        test::check (std::abs (with - without) < 0.5f, what + ": " + text (with) + " dB after something loud, " + text (without) + " without");
    };
    follows ("a ducked reverb", [] (Rig& z) { z.on (Fx::reverb); z[reverbMix] = 100.0f; z[reverbDecay] = 1.0f; z[reverbDuck] = 100.0f; });
    for (float release : { 100.0f, 250.0f })
    {
        Rig z;
        z.on (Fx::comp);
        z[compAmount] = 100.0f;
        z[compRelease] = release;
        z.play (loud);
        test::check (z.fx.compGainDb.load() < -2.0f, "the compressor holds the chord");
        while (! z.fx.isSilent()) z.silence (0.01);
        test::check (juce::exactlyEqual (z.fx.compGainDb.load(), 0.0f), "at rest it takes nothing away: " + text (z.fx.compGainDb.load(), 2) + " dB");
    }
});

static test::Suite wakes ("effects: nothing ticks when it wakes", []
{
    for (double fs : { 44100.0, 48000.0, 192000.0 })
        for (float mix : { 25.0f, 100.0f })
        {
            Rig z (fs);
            z.on (Fx::delay).s.delayType = DelayType::bucket;
            z[delayMix] = mix;
            z.play (noise (0.5, fs, 2.0e-5f));
            test::check (test::peak (z.l) < 1.0e-4f, "a bucket delay at " + text ((float) fs, 0) + " Hz, mix " + text (mix, 0) + ": " + text (dbOf (test::peak (z.l))) + " dB");
        }
    for (int type = 0; type < 7; ++type)
        for (float amount : { 0.0f, 35.0f, 100.0f })
            for (bool played : { false, true })
            {
                Rig z;
                z.on (Fx::drive).s.driveType = (DriveType) type;
                z[driveAmount] = amount;
                if (played) z.play (chord ({ 110.0, 164.8 }, 0.5, z.fs, -12.0f));
                z.silence (3.0);
                const size_t from = z.size();
                z.play (sine (220.0, 0.2, z.fs, 1.0e-5f));
                const float top = dbOf (test::peak (Sound (z.l.begin() + (long) from, z.l.end())));
                test::check (top < -72.0f, juce::String (driveNames[type]) + " at " + text (amount, 0) + (played ? " after a chord: " : ": ") + text (top) + " dB");
            }
});

static test::Suite cloudTail ("effects: the cloud is over when it says so", []
{
    for (float time : { 375.0f, 1500.0f })
    {
        Rig z;
        z.on (Fx::delay).s.delayType = DelayType::cloud;
        z.s.delaySync = false;
        z[delayTime] = time;
        z[delayFeedback] = 0.0f;
        z[delayMix] = 45.0f;
        z.s.base = z.v;                                             // the tail is told from the knobs
        z.play (chord ({ 220.0, 330.0 }, 2.0, z.fs, -20.0f));
        z.silence (z.fx.getTailSeconds (z.s));
        const size_t from = z.size();
        z.silence (2.0);
        const float left = dbOf (test::peak (Sound (z.l.begin() + (long) from, z.l.end())));
        test::check (left < -80.0f, text (time, 0) + " ms: " + text (left) + " dB behind the tail");
    }
});

static test::Suite slowRates ("effects: every effect works at the rates a host may only test with", []
{
    for (double fs : { 8000.0, 11025.0, 16000.0, 22050.0 })
        for (int f = 0; f < kNumFx; ++f)
        {
            Rig z (fs);
            z.on ((Fx) f);
            z[widthWidth] = 160.0f;
            z.play (chord ({ 220.0, 330.0 }, 1.0, fs, -14.0f));
            float sum = 0.0f;
            for (float x : z.l) sum += std::abs (x);
            test::check (std::isfinite (sum) && test::peak (z.l) < 4.0f, fxNames()[f] + " at " + text ((float) fs, 0) + " Hz");
        }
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
            if (k % 5 == 0) { z.s.driveType = (DriveType) rng.nextInt (7); z.s.reverbType = rng.nextInt ((int) ReverbType::count); z.s.delayDivision = rng.nextInt (18); z.s.chorusType = (ChorusType) rng.nextInt (4); z.s.delayType = (DelayType) rng.nextInt (4); }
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
            const float c = cost (z);
            line << " " << fxNames()[f] << " " << text (c);
            if ((Fx) f == Fx::drive && fs < 50000.0) test::check (c * fs * 1.0e-7 < 0.8, "the drive takes less than 0.8 % of a core");
        }
        Rig all (fs), off (fs);
        everythingOn (all);
        const float a = cost (all), o = cost (off);
        line << ", all " << text (a) << " (" << text ((float) (a * fs * 1.0e-7), 2) << " % of a core), off " << text (o);
        std::cout << "  " << line << std::endl;
        juce::String kinds = "the delay:";
        for (auto type : allDelays)
        {
            Rig z (fs);
            z.on (Fx::delay).s.delayType = type;
            const float ns = cost (z);
            kinds << " " << delayNames[(int) type] << " " << text (ns);
            test::check (ns * fs * 1.0e-9 < 0.012 * (fs / 48000.0), juce::String (delayNames[(int) type]) + " delay: " + text ((float) (ns * fs * 1.0e-7), 2) + " % of a core");
        }
        std::cout << "  " << kinds << std::endl;
        test::check (a * fs * 1.0e-9 < 0.08, "all of them stay under 8 % of a core");
        test::check (o < 10.0f, "off costs nothing");
    }
});
