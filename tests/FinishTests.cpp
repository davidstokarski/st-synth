#include "Harness.h"
#include "dsp/Finish.h"
#include "dsp/Settings.h"

// The last stage on its own, with sounds whose balance is known.
using namespace stsynth;

namespace
{
using Sound = std::vector<float>;
constexpr double kPi = juce::MathConstants<double>::pi;
juce::String text (float x, int places = 1) { return juce::String (x, places); }
float dbOf (float x) { return 20.0f * std::log10 (std::abs (x) + 1.0e-12f); }

struct Rig
{
    Finish finish;
    double fs;
    float warmth = 0.35f, gain = 1.0f;                              // gain: the output knob between tone and peaks
    Sound l, r;

    explicit Rig (double rate = 48000.0, float w = 0.35f) : fs (rate), warmth (w) { finish.prepare (rate); }
    void play (const Sound& a, const Sound& b, std::vector<int> blocks = { 256 })
    {
        const size_t start = l.size();
        l.insert (l.end(), a.begin(), a.end());
        r.insert (r.end(), b.begin(), b.end());
        size_t k = 0;
        for (size_t i = start; i < l.size();)
        {
            const int n = (int) std::min ((size_t) blocks[k++ % blocks.size()], l.size() - i);
            finish.process (l.data() + i, r.data() + i, n, warmth);
            if (! juce::exactlyEqual (gain, 1.0f)) for (size_t j = i; j < i + (size_t) n; ++j) { l[j] *= gain; r[j] *= gain; }
            finish.round (l.data() + i, r.data() + i, n);
            i += (size_t) n;
        }
    }
    void play (const Sound& a) { play (a, a); }
    size_t at (double seconds) const { return (size_t) (seconds * fs); }
};

Sound sine (double hz, double seconds, double fs = 48000.0, float level = 0.25f, double from = 0.0)
{
    Sound x ((size_t) (seconds * fs));
    for (size_t i = 0; i < x.size(); ++i) x[i] = level * (float) std::sin (2.0 * kPi * (hz * (double) i / fs + from));
    return x;
}
Sound noise (double seconds, double fs, int seed)
{
    Sound x ((size_t) (seconds * fs));
    juce::Random rng (seed);
    for (auto& s : x) s = 2.0f * rng.nextFloat() - 1.0f;
    return x;
}
void filter (Sound& x, double fs, st::dsp::SvfMode mode, double hz, int times = 2)
{
    for (int k = 0; k < times; ++k) { st::dsp::Svf f; f.prepare (fs, 1); f.setParameters (mode, hz, 0.7071); for (auto& s : x) s = f.processSample (0, s); }
}
void scaleTo (Sound& x, float db) { const float g = std::pow (10.0f, 0.05f * (db - test::rmsDb (x))); for (auto& s : x) s *= g; }
Sound plus (Sound a, const Sound& b) { for (size_t i = 0; i < a.size(); ++i) a[i] += b[i]; return a; }
Sound minus (Sound a, const Sound& b) { for (size_t i = 0; i < a.size(); ++i) a[i] -= b[i]; return a; }
Sound part (const Sound& x, size_t from, size_t to = ~(size_t) 0) { return Sound (x.begin() + (long) std::min (from, x.size()), x.begin() + (long) std::min (to, x.size())); }

/** Highs over body, the "fizz": 6 to 16 kHz against 200 Hz to 3 kHz. */
float fizz (const Sound& x, double fs = 48000.0) { return test::bandDb (x, 6000.0, 16000.0, fs) - test::bandDb (x, 200.0, 3000.0, fs); }
/** A steady body at -18 dB rms, and steady highs `highsDb` above it. */
Sound buzz (double seconds, float highsDb, double fs = 48000.0, int seed = 1)
{
    auto body = noise (seconds, fs, seed), highs = noise (seconds, fs, seed + 1);
    filter (body, fs, st::dsp::SvfMode::highPass, 200.0, 1);
    filter (body, fs, st::dsp::SvfMode::lowPass, 1200.0, 2);
    filter (highs, fs, st::dsp::SvfMode::highPass, 6000.0, 2);
    filter (highs, fs, st::dsp::SvfMode::lowPass, 8000.0, 1);                       // as steep as those of most sounds
    scaleTo (body, -18.0f);
    scaleTo (highs, -18.0f + highsDb);
    return plus (body, highs);
}
/** Saws up to 0.42 fs. */
Sound saws (std::initializer_list<double> notes, double seconds, double fs, float db)
{
    Sound x ((size_t) (seconds * fs), 0.0f);
    juce::Random rng (2);
    for (double f : notes) for (double detune : { 0.997, 1.004 })
        for (int k = 1; k * f * detune < 0.42 * fs; ++k)
        {
            std::complex<double> z = std::polar (1.0 / k, 2.0 * kPi * rng.nextDouble()), w = std::polar (1.0, 2.0 * kPi * f * detune * k / fs);
            for (auto& s : x) { s += (float) z.imag(); z *= w; }
        }
    scaleTo (x, db);
    return x;
}
/** The loudest moment (2 ms) above 9 kHz, dB: with a low sine going in, that is a click. */
float clickDb (const Sound& x, double fs, size_t from)
{
    auto y = x;
    filter (y, fs, st::dsp::SvfMode::highPass, 9000.0, 4);
    float most = -200.0f;
    const auto window = (size_t) (0.002 * fs);
    for (size_t i = from; i + window <= y.size(); i += window / 2) most = std::max (most, test::rmsDb (y, i, i + window));
    return most;
}
}

//==============================================================================
static test::Suite absent ("finish: at 0 it is not there", []
{
    for (double fs : { 44100.0, 48000.0, 192000.0 })
    {
        Rig z (fs, 0.0f);
        auto a = noise (0.3, fs, 3), b = noise (0.3, fs, 4);
        for (auto& s : a) s *= 3.0f;
        z.play (a, b, { 512, 1, 77 });
        test::check (z.l == a && z.r == b && z.finish.isSilent(), "the same bits, however loud");
        // on and off again: the same bits from 40 ms on
        z.warmth = 1.0f;
        z.play (a, b);
        test::check (! z.finish.isSilent(), "at work");
        z.warmth = 0.0f;
        const size_t from = z.l.size();
        z.play (a, b);
        bool same = true;
        for (size_t i = (size_t) (0.04 * fs); i < a.size(); ++i) same = same && juce::exactlyEqual (z.l[from + i], a[i]) && juce::exactlyEqual (z.r[from + i], b[i]);
        test::check (same && z.finish.isSilent(), "turned down to 0: the same bits again");
    }
    Rig off (48000.0, 0.0f);
    auto x = noise (1.0, 48000.0, 5);
    double best = 1.0e9;
    for (int k = 0; k < 5; ++k)
    {
        const double t = test::threadMs();
        for (size_t i = 0; i + 256 <= x.size(); i += 256) { off.finish.process (x.data() + i, x.data() + i, 256, 0.0f); off.finish.round (x.data() + i, x.data() + i, 256); }
        best = std::min (best, test::threadMs() - t);
    }
    test::check (best * 1.0e6 / 48000.0 < 1.0, "and at no cost");
});

static test::Suite softens ("finish: highs that stand still come down, by how much too strong they are", []
{
    const double fs = 48000.0;
    const auto change = [&] (float highs, float warmth, float level = 0.0f, double rate = 48000.0)
    {
        auto x = buzz (2.5, highs, rate);
        for (auto& s : x) s *= std::pow (10.0f, 0.05f * level);
        Rig z (rate, warmth);
        z.play (x);
        return fizz (part (z.l, z.at (1.2)), rate) - fizz (part (x, z.at (1.2)), rate);
    };
    juce::String line;
    float last = 0.0f;
    for (float highs : { -45.0f, -30.0f, -24.0f, -18.0f, -12.0f, -6.0f, 0.0f })
    {
        const float d = change (highs, 0.35f);
        line << " " << text (highs, 0) << ": " << text (d);
        test::check (d <= last + 0.15f, "the stronger they are the more: at " + text (highs, 0) + " dB " + text (d));
        last = d;
        if (highs <= -30.0f) test::check (d > -1.6f, "what is soft already stays: " + text (d) + " dB");
        if (highs >= -6.0f) test::check (d < -5.0f && d > -10.0f, "what fizzes comes down: " + text (d) + " dB");
    }
    std::cout << "  highs over body, and the change at 35 % (dB):" << line << std::endl;
    line = {};
    last = 0.0f;
    for (float w : { 0.05f, 0.15f, 0.35f, 0.6f, 1.0f })
    {
        const float d = change (-6.0f, w);
        line << " " << text (100.0f * w, 0) << " %: " << text (d);
        test::check (d < last - 0.4f, "more with the amount: " + text (100.0f * w, 0) + " %, " + text (d));
        last = d;
    }
    std::cout << "  -6 dB, by the amount:" << line << std::endl;
    test::check (last > -20.0f, "never gone altogether");
    for (float level : { -40.0f, 12.0f }) test::check (std::abs (change (-6.0f, 0.35f, level) - change (-6.0f, 0.35f)) < 0.5f, "however loud: " + text (level, 0) + " dB");
    for (double rate : { 44100.0, 96000.0, 192000.0 })
        test::check (std::abs (change (-9.0f, 0.35f, 0.0f, rate) - change (-9.0f, 0.35f)) < 0.8f, "at " + juce::String (rate) + " Hz: " + text (change (-9.0f, 0.35f, 0.0f, rate)) + ", at 48 kHz " + text (change (-9.0f, 0.35f)));

    // it stands still when the sound does: no pumping, no flutter
    Rig z (fs, 0.35f);
    const auto x = buzz (4.0, -6.0f);
    float least = 0.0f, most = -100.0f;
    for (size_t i = 0; i + 256 <= x.size(); i += 256)
    {
        z.play (part (x, i, i + 256));
        if (i > (size_t) (1.5 * fs)) { least = std::min (least, z.finish.getHighsDb()); most = std::max (most, z.finish.getHighsDb()); }
    }
    std::cout << "  in a steady noise it holds between " << text (least, 2) << " and " << text (most, 2) << " dB" << std::endl;
    test::check (most - least < 1.0f && most < -2.0f, "steady: " + text (least, 2) + " .. " + text (most, 2) + " dB");

    // both sides alike: what fizzes on one side does not wander to the other
    Rig both (fs, 1.0f);
    auto quiet = buzz (2.5, -6.0f, fs, 9);
    for (auto& s : quiet) s *= 0.25f;
    const auto loud = buzz (2.5, -6.0f);
    both.play (loud, quiet);
    const size_t from = both.at (1.2);
    for (auto [lo, hi] : { std::pair { 300.0, 2000.0 }, { 7000.0, 14000.0 } })
    {
        const float before = test::bandDb (loud, lo, hi, fs, from) - test::bandDb (quiet, lo, hi, fs, from), after = test::bandDb (both.l, lo, hi, fs, from) - test::bandDb (both.r, lo, hi, fs, from);
        test::check (std::abs (after - before) < 0.4f, "left over right around " + text ((float) lo, 0) + " Hz: " + text (before, 2) + " dB before, " + text (after, 2) + " after");
    }
});

static test::Suite attacks ("finish: attacks pass", []
{
    // a body that lasts, and on top of it 15 ms of highs four times a second: the same highs all the time come down, these do not
    const double fs = 48000.0;
    auto body = buzz (4.0, -80.0f), highs = minus (buzz (4.0, 0.0f), body);
    auto picks = highs;
    for (size_t i = 0; i < picks.size(); ++i) picks[i] *= std::exp (-(float) (i % 12000) / (0.015f * 48000.0f));
    auto over = [&] (const Sound& x, float w, double lo, double hi, double seconds)
    {
        Rig z (fs, w);
        z.play (x);
        auto a = z.l;
        filter (a, fs, st::dsp::SvfMode::highPass, lo, 2);
        filter (a, fs, st::dsp::SvfMode::lowPass, hi, 1);
        double sum = 0.0;
        for (size_t k = 6; k < 16; ++k) for (size_t i = 0; i < (size_t) (seconds * fs); ++i) sum += (double) a[k * 12000 + i] * a[k * 12000 + i];
        return (float) (10.0 * std::log10 (sum + 1.0e-20));
    };
    const float pick = over (plus (body, picks), 0.35f, 6000.0, 12000.0, 0.03) - over (plus (body, picks), 0.0f, 6000.0, 12000.0, 0.03);
    const float held = over (plus (body, highs), 0.35f, 6000.0, 12000.0, 0.03) - over (plus (body, highs), 0.0f, 6000.0, 12000.0, 0.03);
    std::cout << "  6 to 12 kHz: a pick " << text (pick) << " dB, the same held " << text (held) << " dB" << std::endl;
    test::check (pick > -2.0f, "a pick stays a pick: " + text (pick) + " dB");
    test::check (held < pick - 3.0f, "the same highs without end do not: " + text (held) + " dB");
});

static test::Suite tops ("finish: a soft top, a little weight below, nothing in between", []
{
    // noise that falls steeply enough to leave the highs alone; what is left is the fixed part
    for (double fs : { 44100.0, 48000.0, 96000.0 })
    {
        auto x = noise (6.0, fs, 7);
        filter (x, fs, st::dsp::SvfMode::lowPass, 700.0, 1);
        scaleTo (x, -30.0f);
        auto shape = [&] (float w)
        {
            Rig z (fs, w);
            z.play (x);
            std::array<float, 6> out {};
            const std::array<std::pair<double, double>, 6> bands { { { 70.0, 110.0 }, { 180.0, 240.0 }, { 900.0, 1100.0 }, { 3500.0, 4500.0 }, { 7400.0, 8600.0 }, { 15000.0, 17000.0 } } };
            for (size_t b = 0; b < bands.size(); ++b)
            {
                float a = 0.0f, d = 0.0f;
                for (int k = 1; k < 7; ++k) { const auto from = (size_t) (0.75 * k * fs); a += test::bandDb (x, bands[b].first, bands[b].second, fs, from) / 6.0f; d += test::bandDb (z.l, bands[b].first, bands[b].second, fs, from) / 6.0f; }
                out[b] = d - a;
            }
            for (size_t b = 0; b < bands.size(); ++b) if (b != 2) out[b] -= out[2];
            return out;
        };
        const auto usual = shape (0.35f), full = shape (1.0f);
        std::cout << "  " << fs << " Hz, 35 % (100 %) against 1 kHz: 90 Hz " << text (usual[0], 2) << " (" << text (full[0], 2) << "), 200 Hz " << text (usual[1], 2) << " (" << text (full[1], 2) << "), 4 kHz " << text (usual[3], 2) << " (" << text (full[3], 2)
                  << "), 8 kHz " << text (usual[4], 2) << " (" << text (full[4], 2) << "), 16 kHz " << text (usual[5], 2) << " (" << text (full[5], 2) << ")" << std::endl;
        test::check (std::abs (usual[4] + 0.5f) < 0.3f && std::abs (usual[5] + 2.5f) < 0.6f, "35 %: " + text (usual[4], 2) + " dB at 8 kHz, " + text (usual[5], 2) + " at 16");
        test::check (full[4] < usual[4] - 0.5f && full[5] < usual[5] - 2.0f && full[5] > -9.0f, "100 %: " + text (full[4], 2) + " dB at 8 kHz, " + text (full[5], 2) + " at 16");
        test::check (usual[0] > 0.2f && usual[0] < 1.0f && full[0] > usual[0] + 0.4f && full[0] < 2.2f, "around 90 Hz " + text (usual[0], 2) + ", " + text (full[0], 2) + " dB");
        test::check (std::abs (usual[1]) < 0.4f && std::abs (usual[3]) < 0.4f && std::abs (full[3]) < 1.0f, "and nothing between");
    }
});

static test::Suite densities ("finish: density in the low mids, nothing above 8 kHz", []
{
    const double fs = 48000.0;
    auto distortion = [&] (double hz, float level, float w)
    {
        Rig z (fs, w);
        z.play (sine (hz, 2.0, fs, level));
        const size_t from = z.at (1.0);
        const float one = test::toneDb (z.l, hz, fs, from);
        double sum = 0.0;
        for (int k = 2; k * hz < 20000.0 && k < 12; ++k) sum += std::pow (10.0, 0.1 * (test::toneDb (z.l, k * hz, fs, from) - one));
        return 100.0f * (float) std::sqrt (sum);
    };
    juce::String line;
    for (double hz : { 60.0, 110.0, 220.0, 440.0, 1000.0, 3000.0 }) line << " " << hz << " Hz " << text (distortion (hz, 0.25f, 0.35f), 2) << " (" << text (distortion (hz, 0.25f, 1.0f), 2) << ")";
    std::cout << "  distortion of a sine at -12 dBFS, 35 % (100 %), in %:" << line << std::endl;
    for (double hz : { 220.0, 440.0 })
    {
        const float d = distortion (hz, 0.25f, 0.35f), full = distortion (hz, 0.25f, 1.0f), quiet = distortion (hz, 0.03f, 0.35f), loud = distortion (hz, 0.6f, 0.35f);
        test::check (d > 0.1f && d < 0.6f, "a touch: " + text (d, 2) + " %");
        test::check (full > 1.6f * d && full < 3.0f, "more with the amount: " + text (full, 2) + " %");
        test::check (quiet < 0.7f * d && loud > 1.3f * d && loud < 2.5f, "and with the level: " + text (quiet, 2) + ", " + text (d, 2) + ", " + text (loud, 2) + " %");
    }
    // a dense, loud sound that ends at 3 kHz stays one
    auto x = saws ({ 110.0, 164.8, 220.0 }, 1.5, fs, -9.0f);
    filter (x, fs, st::dsp::SvfMode::lowPass, 2500.0, 8);
    for (float w : { 0.35f, 1.0f })
    {
        Rig z (fs, w);
        z.gain = 0.4f;
        z.play (x);
        const float top = test::bandDb (z.l, 8000.0, 20000.0, fs, 24000) - test::bandDb (z.l, 100.0, 3000.0, fs, 24000);
        test::check (top < -88.0f, text (100.0f * w, 0) + " %: nothing new above 8 kHz, " + text (top) + " dB");
        std::cout << "  above 8 kHz, of a dense chord that ends at 3 kHz: " << text (top) << " dB" << std::endl;
        double mean = 0.0;
        for (size_t i = 24000; i < z.l.size(); ++i) mean += z.l[i] - 0.4 * x[i];
        mean /= (double) (z.l.size() - 24000);
        test::check (std::abs (mean) < 1.0e-4, "no direct current: " + juce::String (mean, 6));
    }
});

static test::Suite loudnesses ("finish: as loud as before at any amount", []
{
    const double fs = 48000.0;
    struct Case { const char* name; Sound x; };
    auto quietHiss = buzz (3.0, 3.0f);
    for (auto& s : quietHiss) s *= 0.3f;
    const Case cases[] = { { "saws", saws ({ 110.0, 164.8, 220.0, 277.2 }, 3.0, fs, -16.0f) }, { "buzz", buzz (3.0, -3.0f) }, { "hiss", quietHiss }, { "a bass", sine (55.0, 3.0, fs, 0.4f) },
                           { "a low chord", saws ({ 55.0, 82.4 }, 3.0, fs, -14.0f) }, { "a high tone", sine (2093.0, 3.0, fs, 0.2f) } };
    for (auto& c : cases)
    {
        const float before = test::loudness (c.x, c.x);
        juce::String line;
        for (float w : { 0.1f, 0.35f, 0.65f, 1.0f })
        {
            Rig z (fs, w);
            z.play (c.x);
            const float d = test::loudness (z.l, z.r) - before;
            line << " " << text (100.0f * w, 0) << " %: " << text (d, 2);
            test::check (std::abs (d) < 0.5f, juce::String (c.name) + " at " + text (100.0f * w, 0) + " %: " + text (d, 2) + " LU");
        }
        std::cout << "  " << c.name << ", LU:" << line << std::endl;
    }
    // a bass is not thinned
    for (double hz : { 32.7, 55.0, 98.0 })
    {
        Rig z (fs, 0.35f);
        const auto x = sine (hz, 2.0, fs, 0.4f);
        z.play (x);
        const float d = test::toneDb (z.l, hz, fs, 48000) - test::toneDb (x, hz, fs, 48000);
        test::check (d > -0.3f && d < 0.8f, text ((float) hz) + " Hz: " + text (d, 2) + " dB");
    }
});

static test::Suite peaks ("finish: peaks are rounded, not cut", []
{
    const double fs = 48000.0;
    for (float db : { -4.0f, 0.0f, 3.0f, 9.0f })
    {
        Rig z (fs, 0.35f);
        z.gain = std::pow (10.0f, 0.05f * db) / 0.05f;                              // so that only the peaks are loud, not what the tone gets
        const auto x = sine (220.0, 1.0, fs, 0.05f);
        z.play (x);
        const float top = test::peak (part (z.l, z.at (0.2))), one = test::toneDb (z.l, 220.0, fs, z.at (0.5));
        float third = test::toneDb (z.l, 660.0, fs, z.at (0.5)) - one, high = test::bandDb (z.l, 5000.0, 20000.0, fs, z.at (0.3)) - test::bandDb (z.l, 100.0, 3000.0, fs, z.at (0.3));
        std::cout << "  a sine of " << text (db, 0) << " dBFS: peaks at " << text (dbOf (top), 2) << ", third partial " << text (third) << " dB, above 5 kHz " << text (high) << " dB" << std::endl;
        test::check (test::peak (z.l) < 1.0f, "stays below full scale");
        if (db < -3.0f) test::check (std::abs (dbOf (top) - db) < 0.7f, "below -3 dBFS nothing happens");
        test::check (third < -34.0f && high < -60.0f, text (db, 0) + " dBFS: it is held, not bent");
    }
    // what a knob in the middle of it does, and that both sides go together
    Rig z (fs, 0.35f);
    z.gain = 2.0f / 0.05f;
    auto a = sine (220.0, 1.0, fs, 0.05f), b = sine (220.0, 1.0, fs, 0.01f);
    z.play (a, b);
    test::check (std::abs (test::rmsDb (z.l, 24000) - test::rmsDb (z.r, 24000) - dbOf (5.0f)) < 0.1f, "left and right keep their balance");
});

static test::Suite clicks ("finish: no clicks when the amount moves", []
{
    const double fs = 48000.0;
    for (float level : { 0.25f, 0.9f })
    {
        Rig z (fs, 0.35f);
        auto next = [&] (double seconds) { z.play (sine (110.0, seconds, fs, level, std::fmod (110.0 * (double) z.l.size() / fs, 1.0))); };
        next (0.5);
        for (float w : { 1.0f, 0.0f, 1.0f, 0.35f, 0.0f, 0.2f, 0.0f }) { z.warmth = w; next (0.2); }
        for (int k = 0; k < 20; ++k) { z.warmth = k % 2 == 0 ? 1.0f : 0.0f; next (0.007); }
        const float d = clickDb (z.l, fs, 6000);
        std::cout << "  a sine at " << text (dbOf (level)) << " dBFS: " << text (d) << " dB above 9 kHz at most" << std::endl;
        test::check (d < dbOf (level) - 78.0f, "from end to end: " + text (d) + " dB");
    }
});

static test::Suite sizes ("finish: the block size makes no difference", []
{
    const double fs = 48000.0;
    auto x = saws ({ 110.0, 164.8, 220.0 }, 1.0, fs, -8.0f);
    for (size_t i = 20000; i < 30000; ++i) x[i] = 0.0f;                              // it goes to sleep in between
    auto render = [&] (std::vector<int> blocks)
    {
        Rig z (fs, 0.35f);
        z.play (Sound (37, 0.0f), Sound (37, 0.0f), blocks);
        for (float w : { 0.35f, 1.0f, 0.0f, 0.7f }) { z.warmth = w; z.play (x, x, blocks); }
        return z.l;
    };
    const auto whole = render ({ 256 });
    for (auto& blocks : std::vector<std::vector<int>> { { 1 }, { 32 }, { 200, 7, 33, 1, 64 } }) {
        const auto other = render (blocks);
        size_t first = 0;
        while (first < whole.size() && juce::exactlyEqual (whole[first], other[first])) ++first;
        test::check (test::peak (minus (whole, other)) < 1.0e-7f, "blocks of " + juce::String (blocks[0]) + ": " + text (dbOf (test::peak (minus (whole, other)))) + " dB apart, from sample " + juce::String (first));
    }
});

static test::Suite gaps ("finish: a note right behind the rest is treated like any other", []
{
    const double fs = 48000.0;
    const auto note = saws ({ 110.0, 164.8 }, 0.05, fs, -12.0f);
    Rig one (fs, 0.35f);
    one.play (note, note, { 32 });
    int silence = 0;                                                                // until it falls asleep
    for (; ! one.finish.isSilent() && silence < 48000; ++silence) one.play (Sound (1, 0.0f), Sound (1, 0.0f), { 1 });
    test::check (one.finish.isSilent(), "it falls asleep");
    for (int more : { -40, -3, 0, 1, 5, 20, 31, 33, 60, 120, 250 })
    {
        Sound x = note;
        x.insert (x.end(), (size_t) (silence + more), 0.0f);
        x.insert (x.end(), note.begin(), note.end());
        Rig small (fs, 0.35f);
        small.play (x, x, { 32 });
        for (int block : { 64, 256, 512, 2048 })
        {
            Rig large (fs, 0.35f);
            large.play (x, x, { block });
            const float apart = dbOf (test::peak (minus (small.l, large.l)));
            test::check (apart < -120.0f, juce::String (more) + " samples behind it, blocks of " + juce::String (block) + ": " + text (apart) + " dB apart");
        }
    }
});

static test::Suite rests ("finish: rests when nothing sounds, and wakes as it was", []
{
    const double fs = 48000.0;
    Rig z (fs, 0.6f);
    test::check (z.finish.isSilent(), "before the first sound");
    const auto x = saws ({ 110.0, 220.0 }, 0.6, fs, -10.0f);
    z.play (x);
    test::check (! z.finish.isSilent(), "at work");
    z.play (Sound (12000, 0.0f));
    test::check (z.finish.isSilent(), "asleep after a quarter of a second");
    const size_t from = z.l.size();
    z.play (Sound (4800, 0.0f));
    test::check (test::peak (part (z.l, from)) <= 0.0f, "silence is silence");
    z.play (x);
    test::check (part (z.l, 0, x.size()) == part (z.l, from + 4800), "the same sound again sounds the same");
});

static test::Suite survives ("finish: survives anything, allocates nothing", []
{
    const float inf = std::numeric_limits<float>::infinity(), nan = std::numeric_limits<float>::quiet_NaN();
    for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        Rig z (fs, 0.35f);
        juce::Random rng ((int) fs);
        bool finite = true;
        int allocations = 0;
        for (int k = 0; k < 600; ++k)
        {
            if (rng.nextInt (4) == 0) z.warmth = rng.nextInt (3) == 0 ? (float) rng.nextInt (2) : rng.nextFloat();
            const float level = std::pow (10.0f, (float) rng.nextInt (8) - 4.0f);
            auto l = noise ((1 + rng.nextInt (512) + 0.5) / fs, fs, k), r = l;
            for (auto& s : l) s *= level;
            for (auto& s : r) s *= level * rng.nextFloat();
            test::startCounting();
            z.finish.process (l.data(), r.data(), (int) l.size(), z.warmth);
            z.finish.round (l.data(), r.data(), (int) l.size());
            allocations += test::stopCounting();
            finite = finite && test::allFinite (l) && test::allFinite (r);
        }
        test::check (finite && allocations == 0, juce::String (fs) + " Hz: finite, " + juce::String (allocations) + " allocations");
        // a number that is none must not be hidden: the engine starts afresh when it sees one, and then all is well
        for (float bad : { nan, inf, 1.0e30f })
        {
            Sound l (512, 0.1f), r (512, 0.1f);
            l[100] = bad;
            z.finish.process (l.data(), r.data(), 512, 0.5f);
            z.finish.reset();
            l = r = sine (220.0, 0.2, fs, 0.2f);
            z.finish.process (l.data(), r.data(), (int) l.size(), 0.5f);
            test::check (test::allFinite (l) && test::peak (l) > 0.1f, "sound again after a reset");
        }
        for (float w : { nan, -5.0f, 1.0e9f })
        {
            Sound l = sine (220.0, 0.1, fs, 0.2f), r = l;
            z.finish.process (l.data(), r.data(), (int) l.size(), w);
            test::check (test::allFinite (l), "an amount that is none");
        }
    }
});

static test::Suite costs ("finish: what it costs", []
{
    for (double fs : { 48000.0, 96000.0 })
    {
        Rig z (fs, 0.35f);
        const auto x = saws ({ 110.0, 164.8 }, 0.5, fs, -12.0f);
        z.play (x);
        double best = 1.0e9;
        for (int k = 0; k < 8; ++k)
        {
            auto l = x, r = x;
            const double t = test::threadMs();
            for (size_t i = 0; i + 256 <= l.size(); i += 256) { z.finish.process (l.data() + i, r.data() + i, 256, 0.35f); z.finish.round (l.data() + i, r.data() + i, 256); }
            best = std::min (best, test::threadMs() - t);
        }
        const double ns = best * 1.0e6 / (double) x.size();
        std::cout << "  " << fs << " Hz: " << text ((float) ns) << " ns per stereo sample, " << text ((float) (ns * fs * 1.0e-7), 2) << " % of a core" << std::endl;
        test::check (ns * fs * 1.0e-9 < (fs < 50000.0 ? 0.006 : 0.012), "it stays cheap");
    }
});

static test::Suite installed ("finish: a new instance has it, Init in these tests has not, and the engine comes to rest behind it", []
{
    test::check (std::abs (Settings::defaults().voice.warmth - 0.35f) < 1.0e-6f, "35 % unless a preset says otherwise");
    test::InitSynth p;
    test::check (test::get (p, ids::voice ("warmth")) <= 0.0f, "none where parts are measured");
    p.presets.loadPreset (1);
    test::check (test::get (p, ids::voice ("warmth")) > 0.0f, "a preset brings its own");
    p.presets.loadPreset (0);
    test::check (std::abs (test::get (p, ids::voice ("warmth")) - 35.0f) < 0.01f, "Init as anybody loads it has it, too");
    test::open (p);
    p.library.choose (0, SourceType::wavetable, "factory:Velvet Saw");
    test::set (p, ids::source (0, "pos"), 100.0f);
    test::set (p, ids::filter (0, "on"), 0.0f);
    test::pumpUntilReady (p);
    std::array<float, 2> highs {}, loud {};
    for (size_t k = 0; k < 2; ++k)
    {
        test::set (p, ids::voice ("warmth"), k == 0 ? 0.0f : 100.0f);
        p.reset();
        const auto x = test::play (p, { 45, 57, 64 }, 1.5);
        highs[k] = fizz (part (x, 24000));
        loud[k] = test::loudness (x, x);
        const auto after = test::play (p, {}, 6.0, 0.0);
        p.reset();
        const auto again = test::play (p, { 60 }, 0.2, 0.05), rest = test::play (p, {}, 3.0);
        test::check (test::peak (part (rest, rest.size() - 4800)) <= 0.0f && test::peak (again) > 0.01f && test::allFinite (after), "silence in the end, to the last bit");
    }
    std::cout << "  a bright saw chord through the whole synth: highs over body " << text (highs[0]) << " dB without, " << text (highs[1]) << " with all of it, " << text (loud[1] - loud[0], 2) << " LU louder" << std::endl;
    test::check (highs[1] < highs[0] - 2.0f && std::abs (loud[1] - loud[0]) < 0.5f, "softer highs, the same loudness");
});
