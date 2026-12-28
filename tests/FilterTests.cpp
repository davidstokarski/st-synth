#include "Harness.h"
#include "dsp/VoiceFilter.h"

using namespace stsynth;
using P = VoiceFilter::Params;

namespace
{
constexpr int kinds = (int) FilterType::count;
constexpr double twoPi = juce::MathConstants<double>::twoPi;
using Sound = std::vector<float>;

juce::String name (int t) { return filterTypeNames()[t]; }
juce::String num (double x, int places = 2) { return juce::String (x, places); }

void run (VoiceFilter& f, const P& p, Sound& l, Sound& r, int chunk = 64)
{
    for (int i = 0; i < (int) l.size(); i += chunk) f.process (p, l.data() + i, r.data() + i, juce::jmin (chunk, (int) l.size() - i));
}
/** Left side of a new filter's answer. */
Sound through (const P& p, Sound l, double fs, int chunk = 64)
{
    auto r = l;
    VoiceFilter f;
    f.prepare (fs);
    run (f, p, l, r, chunk);
    return l;
}
Sound sine (double hz, double amp, double fs, int n)
{
    Sound x ((size_t) n);
    for (int i = 0; i < n; ++i) x[(size_t) i] = (float) (amp * std::sin (twoPi * std::fmod (hz * i / fs, 1.0)));
    return x;
}
/** Band-limited to 20 kHz. */
Sound saw (double hz, double amp, double fs, int n)
{
    Sound x ((size_t) n);
    const int top = (int) (20000.0 / hz);
    for (int k = 1; k <= top; ++k)
    {
        const auto step = std::polar (1.0, twoPi * hz * k / fs);
        std::complex<double> z = 1.0;
        for (auto& v : x) { v += (float) (amp * 2.0 / juce::MathConstants<double>::pi / k * z.imag()); z *= step; }
    }
    return x;
}
/** What the filter does to a very small click, as a spectrum of 2^order points. */
std::vector<std::complex<float>> clickSpectrum (const P& p, double fs, int order)
{
    const int n = 1 << order;
    Sound x ((size_t) n, 0.0f);
    x[0] = 1.0e-4f;
    x = through (p, x, fs, kMaxChunk);
    juce::dsp::FFT fft (order);
    Sound d ((size_t) (2 * n), 0.0f);
    std::copy (x.begin(), x.end(), d.begin());
    fft.performRealOnlyForwardTransform (d.data());
    std::vector<std::complex<float>> h;
    for (int k = 0; k < n / 2; ++k) h.push_back ({ d[(size_t) (2 * k)] * 1.0e4f, d[(size_t) (2 * k + 1)] * 1.0e4f });
    return h;
}
/** Frequency of the strongest partial between two others, exact to a small part of a bin. */
double strongest (const Sound& x, double lo, double hi, double fs, size_t from = 0)
{
    double best = -999.0, at = lo;
    for (double hz = lo; hz <= hi; hz += juce::jmax (0.2, fs / (double) (x.size() - from) * 0.5)) if (const double l = test::toneDb (x, hz, fs, from); l > best) { best = l; at = hz; }
    for (double step = fs / (double) (x.size() - from) * 0.25; step > 0.001; step *= 0.5)
        for (double hz : { at - step, at + step }) if (const double l = test::toneDb (x, hz, fs, from); l > best) { best = l; at = hz; }
    return at;
}
double cents (double hz, double of) { return 1200.0 * std::log2 (hz / of); }
}

static test::Suite response ("filter: the drawn curve is the measured one", []
{
    struct Case { double fs, top, limit; };
    for (const auto c : { Case { 96000.0, 20000.0, 0.5 }, Case { 48000.0, 5000.0, 1.0 }, Case { 192000.0, 10000.0, 1.0 } })
        for (int t = 0; t < kinds; ++t)
            for (const P q : { P { {}, 250.0f, 0.3f, 0.0f, 1.0f }, P { {}, 1000.0f, 0.0f, 0.0f, 1.0f }, P { {}, 1000.0f, 0.7f, 0.0f, 1.0f }, P { {}, 2500.0f, 0.5f, 0.0f, 1.0f },
                               P { {}, 9000.0f, 0.4f, 0.0f, 1.0f }, P { {}, 700.0f, 0.4f, 0.0f, 0.5f } })
            {
                auto p = q;
                p.type = (FilterType) t;
                if (c.fs < 90000.0 && p.cutoffHz > 5000.0f) continue;       // one times: the top is allowed to differ from the picture
                constexpr int order = 16;
                const auto h = clickSpectrum (p, c.fs, order);
                double worst = 0.0, where = 0.0;
                for (double hz = 25.0; hz < c.top; hz *= 1.06)
                {
                    const auto k = (size_t) std::lround (hz * (1 << order) / c.fs);
                    const float f = (float) ((double) k * c.fs / (1 << order));
                    if (VoiceFilter::responseDb (p.type, p.cutoffHz, p.resonance, p.mix, f) < -60.0f) continue;
                    // notches go down to nothing: how deep they are is no matter
                    const double least = p.mix < 1.0f ? -20.0 : p.type == FilterType::notch || p.type == FilterType::phase ? -40.0 : -70.0;
                    const double got = juce::jmax (least, 20.0 * std::log10 (std::abs (h[k]) + 1.0e-9));
                    double off = 99.0;                                      // beside a notch 3 % of frequency are many dB
                    for (int near = -12; near <= 12 && off > 0.3; ++near) off = juce::jmin (off, std::abs (got - juce::jmax (least, (double) VoiceFilter::responseDb (p.type, p.cutoffHz, p.resonance, p.mix, f * (1.0f + 0.0025f * (float) near)))));
                    if (off > worst) { worst = off; where = f; }
                }
                const double limit = p.type == FilterType::phase && c.fs != 96000.0 ? 1.2 : c.limit;
                test::check (worst < limit, name (t) + " at " + num (p.cutoffHz, 0) + " Hz, resonance " + num (p.resonance) + ", mix " + num (p.mix) + ", rate " + num (c.fs, 0)
                                                + ": " + num (worst) + " dB off at " + num (where, 0) + " Hz");
            }
});

static test::Suite survives ("filter: nothing blows up, whatever is turned", []
{
    juce::Random rng (11);
    for (double fs : { 44100.0, 96000.0, 192000.0, 768000.0 })
        for (int t = 0; t <= kinds; ++t)                                    // the last round changes kinds too
        {
            VoiceFilter f;
            f.prepare (fs);
            float top = 0.0f;
            bool finite = true;
            for (int k = 0; k < 1500; ++k)
            {
                const int n = k % 5 == 0 ? 1 : 1 + rng.nextInt (kMaxChunk);
                float l[kMaxChunk], r[kMaxChunk];
                const float size = k % 200 < 20 ? 4.0f : 1.0f;
                for (int i = 0; i < n; ++i) { l[i] = size * (2.0f * rng.nextFloat() - 1.0f); r[i] = k & 32 ? size : -l[i]; }
                auto wild = [&] { const float x = rng.nextFloat(); return x < 0.3f ? 0.0f : x > 0.7f ? 1.0f : (x - 0.3f) * 2.5f; };
                f.process ({ t < kinds ? (FilterType) t : (FilterType) rng.nextInt (kinds), 20.0f * std::pow (1000.0f, wild()), wild(), wild(), wild() }, l, r, n);
                for (int i = 0; i < n; ++i) { finite = finite && std::isfinite (l[i]) && std::isfinite (r[i]); top = juce::jmax (top, std::abs (l[i]), std::abs (r[i])); }
            }
            test::check (finite && top < 40.0f, (t < kinds ? name (t) : juce::String ("changing kinds")) + " at " + num (fs, 0) + ": peak " + num (top));
        }
});

static test::Suite broken ("filter: a broken sample does not stay", []
{
    for (int t = 0; t < kinds; ++t)
    {
        VoiceFilter f;
        f.prepare (96000.0);
        const P p { (FilterType) t, 800.0f, 0.5f, 0.4f, 1.0f };
        auto l = sine (220.0, 0.5, 96000.0, 64 * 400), r = l;
        l[1000] = std::numeric_limits<float>::quiet_NaN();
        r[5000] = std::numeric_limits<float>::infinity();
        run (f, p, l, r);
        test::check (test::allFinite (l) && test::allFinite (r) && test::rmsDb (l, 12800) > -60.0f, name (t) + " after a NaN: " + num (test::rmsDb (l, 12800)) + " dB");
        f.process ({ (FilterType) t, std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::quiet_NaN(), 0.0f, 1.0f }, l.data(), r.data(), 64);
        test::check (std::isfinite (l[63]), name (t) + " with NaN as a setting");
    }
});

static test::Suite jumps ("filter: jumps of the cutoff, the kind and all else do not click", []
{
    constexpr double fs = 96000.0;
    const auto in = sine (110.0, 0.5, fs, 64 * 600), usual = sine (110.0, 0.2, fs, 64 * 600);
    for (int t = 0; t < kinds; ++t)
    {
        auto l = in, r = in;
        VoiceFilter f;
        f.prepare (fs);
        for (int k = 0; k < 600; ++k)                                       // stays for 20 chunks, then jumps by ten octaves
            f.process ({ (FilterType) t, k / 20 % 2 == 0 ? 20.0f : 20000.0f, 0.3f, 0.0f, 1.0f }, l.data() + 64 * k, r.data() + 64 * k, 64);
        // the sound itself moves by 0.0036 per sample; from nothing to all of it at once would be 0.5
        test::check (test::largestStep (l, 640) < ((FilterType) t == FilterType::band24 || (FilterType) t == FilterType::phase ? 0.09f : 0.05f) && test::peak (l) < 1.3f, name (t) + ": step " + num (test::largestStep (l, 640), 4) + ", peak " + num (test::peak (l)));

        l = r = usual;                                                      // (the drive is as loud as without it at this level only)
        VoiceFilter g;
        g.prepare (fs);
        for (int k = 0; k < 600; ++k)
            g.process ({ (FilterType) (k / 15 % 2 == 0 ? t : (t + 1 + k / 30) % kinds), 900.0f, 0.4f, k / 7 % 2 == 0 ? 0.0f : 0.6f, 1.0f }, l.data() + 64 * k, r.data() + 64 * k, 64);
        test::check (test::largestStep (l, 640) < 0.016f, name (t) + " to others and drive: step " + num (test::largestStep (l, 640), 4));
    }
});

static test::Suite sweeps ("filter: a moving cutoff leaves no steps in the sound", []
{
    // The cutoff follows a 3 Hz wave, read once per 32 samples at 1x: whatever is heard at the reading rate around the tone is zipper noise.
    constexpr double fs = 96000.0;
    for (int t = 0; t < kinds; ++t)
    {
        auto l = sine (1000.0, 0.5, fs, 64 * 1500), r = l;
        VoiceFilter f;
        f.prepare (fs);
        for (int k = 0; k < 1500; ++k)
            f.process ({ (FilterType) t, 1200.0f * (float) std::pow (2.0, 1.5 * std::sin (twoPi * 3.0 * k * 64 / fs)), 0.4f, 0.0f, 1.0f }, l.data() + 64 * k, r.data() + 64 * k, 64);
        const float tone = test::bandDb (l, 900.0, 1100.0, fs, 9600), noise = test::bandDb (l, 2450.0, 2550.0, fs, 9600);
        test::check (noise < tone - 68.0f, name (t) + ": " + num (noise - tone, 1) + " dB at the rate of the chunks");
    }
});

static test::Suite sizes ("filter: the size of the chunks changes nothing", []
{
    constexpr double fs = 96000.0;
    const auto in = saw (110.0, 0.5, fs, 9600);
    for (int t = 0; t < kinds; ++t)
    {
        const P p { (FilterType) t, 700.0f, 0.6f, 0.3f, 0.8f };
        const auto whole = through (p, in, fs, kMaxChunk);
        for (int chunk : { 1, 7, 32 })
        {
            const auto other = through (p, in, fs, chunk);
            float off = 0.0f;
            for (size_t i = 0; i < in.size(); ++i) off = juce::jmax (off, std::abs (whole[i] - other[i]));
            test::check (off < 2.0e-5f, name (t) + " in chunks of " + juce::String (chunk) + ": " + juce::String (off, 7) + " apart");
        }
    }
});

static test::Suite quiet ("filter: silence stays silent, nothing is allocated", []
{
    int made = 0;
    for (int t = 0; t < kinds; ++t)
    {
        const auto still = through ({ (FilterType) t, 500.0f, 0.7f, 0.5f, 1.0f }, Sound (4800, 0.0f), 96000.0);
        test::check (test::peak (still) == 0.0f, name (t) + " makes " + num (test::peak (still), 6) + " out of nothing");

        VoiceFilter f;
        f.prepare (192000.0);
        float l[kMaxChunk] {}, r[kMaxChunk] {};
        test::startCounting();
        for (int k = 0; k < 200; ++k) { if (k % 50 == 0) f.reset(); l[3] = 0.5f; f.process ({ (FilterType) ((t + k / 20) % kinds), 20.0f + 90.0f * (float) k, 0.5f, 0.01f * (float) (k % 100), 0.5f }, l, r, 1 + k % kMaxChunk); }
        made += test::stopCounting();
    }
    test::check (made == 0, juce::String (made) + " allocations");
});

static test::Suite sings ("filter: the ladder sings in tune", []
{
    for (double fs : { 48000.0, 96000.0, 192000.0 })
        for (float reso : { 0.95f, 1.0f })
            for (float hz : { 110.0f, 440.0f, 1760.0f, 5000.0f })
            {
                const auto x = through ({ FilterType::ladder, hz, reso, 0.0f, 1.0f }, Sound ((size_t) (1.6 * fs), 0.0f), fs);
                const auto from = (size_t) (1.2 * fs);
                const double got = strongest (x, hz * 0.95, hz * 1.05, fs, from);
                const float level = test::rmsDb (x, from);
                if (hz > 200.0f || reso > 0.99f)
                    test::check (std::abs (cents (got, hz)) < 10.0 && level > -20.0f && level < -6.0f, "at " + num (hz, 0) + " Hz, resonance " + num (reso) + ", rate " + num (fs, 0) + ": "
                                                                                                        + num (cents (got, hz), 1) + " cents, " + num (level, 1) + " dB");
            }
    // everybody else rings but comes to rest
    for (int t = 0; t < kinds; ++t)
    {
        if ((FilterType) t == FilterType::ladder) continue;
        Sound x (96000 * 3, 0.0f);
        x[0] = 1.0f;
        x = through ({ (FilterType) t, 300.0f, 1.0f, 0.0f, 1.0f }, x, 96000.0);
        test::check (test::rmsDb (x, 96000 * 3 - 9600) < test::rmsDb (x, 0, 9600) - 12.0f, name (t) + " does not die away");
    }
});

static test::Suite combs ("filter: the combs play in tune", []
{
    for (auto type : { FilterType::combPlus, FilterType::combMinus })
        for (double fs : { 48000.0, 96000.0, 192000.0 })
            for (float hz : { 55.0f, 220.0f, 880.0f, 3520.0f })
            {
                Sound x ((size_t) fs, 0.0f);
                x[0] = 0.5f;
                x = through ({ type, hz, 0.9f, 0.0f, 1.0f }, x, fs);
                const auto from = (size_t) (0.02 * fs);
                const double got = strongest (Sound (x.begin(), x.begin() + (long) (0.6 * fs)), hz * 0.94, hz * 1.06, fs, from);
                test::check (std::abs (cents (got, hz)) < 4.0, name ((int) type) + " at " + num (hz, 0) + " Hz, rate " + num (fs, 0) + ": " + num (cents (got, hz), 1) + " cents");
                if (hz < 500.0f)
                {
                    const float second = test::toneDb (x, 2.0 * hz, fs, from) - test::toneDb (x, hz, fs, from);
                    test::check (type == FilterType::combPlus ? second > -12.0f : second < -20.0f, name ((int) type) + " second partial " + num (second, 1) + " dB");
                }
            }
});

static test::Suite resonance ("filter: resonance is loud when it is quiet and stays in the room when it is loud", []
{
    constexpr double fs = 96000.0;
    for (auto type : { FilterType::low12, FilterType::low24, FilterType::ladder, FilterType::acid, FilterType::high12, FilterType::high24, FilterType::band12, FilterType::band24, FilterType::peak,
                       FilterType::combPlus, FilterType::combMinus, FilterType::phase })
    {
        // the fundamental sits on the resonance: as bad as it gets
        const auto small = through ({ type, 220.0f, 0.88f, 0.0f, 1.0f }, saw (220.0, 0.002, fs, 96000), fs), large = through ({ type, 220.0f, 1.0f, 0.0f, 1.0f }, saw (220.0, 0.7, fs, 96000), fs);
        const float gain = test::toneDb (small, 220.0, fs, 48000) - test::toneDb (saw (220.0, 0.002, fs, 96000), 220.0, fs, 48000);
        test::check (gain > (type == FilterType::phase ? 5.0f : 14.0f), name ((int) type) + ": peak of only " + num (gain, 1) + " dB");
        test::check (test::peak (large) < 2.2f, name ((int) type) + ": " + num (test::peak (large)) + " out of 0.7");
        // none without resonance
        float most = -99.0f;
        for (float hz = 20.0f; hz < 20000.0f; hz *= 1.05f) most = juce::jmax (most, VoiceFilter::responseDb (type, 1000.0f, 0.0f, 1.0f, hz));
        test::check (most < (type == FilterType::band12 || type == FilterType::band24 || type == FilterType::phase ? 2.5f : 0.5f), name ((int) type) + ": " + num (most) + " dB without resonance");
    }
    // the lows stay
    for (auto type : { FilterType::low12, FilterType::low24, FilterType::ladder, FilterType::acid })
        for (float reso : { 0.0f, 0.5f, 1.0f })
        {
            const auto in = saw (55.0, 0.5, fs, 96000), out = through ({ type, 1500.0f, reso, 0.0f, 1.0f }, in, fs);
            const float change = test::toneDb (out, 55.0, fs, 48000) - test::toneDb (in, 55.0, fs, 48000);
            test::check (std::abs (change) < 4.0f, name ((int) type) + " at resonance " + num (reso) + ": lows " + num (change, 1) + " dB");
        }
});

static test::Suite drives ("filter: drive colours, does not get louder and hardly folds back", []
{
    constexpr double fs = 96000.0;
    const auto in = saw (110.0, 0.245, fs, 48000);              // -17 dBFS rms: a source at its default level
    for (auto type : { FilterType::low24, FilterType::ladder, FilterType::acid, FilterType::band12 })
    {
        const float clean = test::rmsDb (through ({ type, 1500.0f, 0.3f, 0.0f, 1.0f }, in, fs), 24000);
        for (float d : { 0.1f, 0.3f, 0.6f, 1.0f })
        {
            const float level = test::rmsDb (through ({ type, 1500.0f, 0.3f, d, 1.0f }, in, fs), 24000);
            test::check (std::abs (level - clean) < (type == FilterType::band12 ? 4.0f : 1.6f), name ((int) type) + " with drive " + num (d) + ": " + num (level - clean, 1) + " dB louder");
        }
    }
    float before = -200.0f;
    for (float d : { 0.0f, 0.15f, 0.4f, 0.8f })
    {
        const auto y = through ({ FilterType::low24, 18000.0f, 0.0f, d, 1.0f }, sine (375.0, 0.4, fs, 48000), fs);
        float over = 0.0f;
        for (int h = 2; h < 12; ++h) over += std::pow (10.0f, 0.1f * test::toneDb (y, 375.0 * h, fs, 24000));
        const float share = 10.0f * std::log10 (over + 1.0e-20f) - test::toneDb (y, 375.0, fs, 24000);
        test::check (share > before + 3.0f, "drive " + num (d) + ": harmonics " + num (share, 1) + " dB after " + num (before, 1));
        if (d > 0.0f) test::check (test::toneDb (y, 750.0, fs, 24000) - test::toneDb (y, 375.0, fs, 24000) > -32.0f, "drive " + num (d) + " keeps the octave");
        before = share;
    }
    // 4687.5 Hz: harmonics fold to multiples of 1500 Hz + ..., all others are what the curve made of the rate
    const auto y = through ({ FilterType::low24, 20000.0f, 0.0f, 0.6f, 1.0f }, sine (4100.0, 0.4, fs, 96000), fs);
    double folded = 0.0;
    for (int h = 20; h < 60; ++h)
    {
        const double at = std::abs (std::remainder (4100.0 * h, fs));
        if (at < 18000.0) folded += std::pow (10.0, 0.1 * (double) test::toneDb (y, at, fs, 48000));
    }
    const double rest = 10.0 * std::log10 (folded + 1.0e-20) - (double) test::toneDb (y, 4100.0, fs, 48000);
    test::check (rest < -55.0, "folded back: " + num (rest, 1) + " dB");
});

static test::Suite vowels ("filter: the vowels are where a voice has them", []
{
    // first two formants (Hz) of a, e, i, o, u; the cutoff goes through them on a logarithmic scale
    const float formants[5][2] = { { 750, 1150 }, { 430, 2000 }, { 290, 2250 }, { 450, 850 }, { 320, 720 } };
    float loud[5];
    for (int v = 0; v < 5; ++v)
    {
        const float cutoff = 20.0f * std::pow (1000.0f, 0.25f * (float) v);
        const auto y = through ({ FilterType::vowel, cutoff, 0.6f, 0.0f, 1.0f }, saw (55.0, 0.5, 96000.0, 96000), 96000.0);
        auto around = [&] (float hz) { return test::bandDb (y, hz * 0.88, hz * 1.12, 96000.0, 24000) + 20.0f * std::log10 (hz); };     // a saw falls by 6 dB per octave
        const float one = formants[v][0], two = formants[v][1], valley = std::sqrt (one * two);
        if (two > 1.7f * one) test::check (around (one) > around (valley) + 1.5f && around (two) > around (valley) + 1.5f, "vowel " + juce::String (v) + ": " + num (around (one), 1) + " / " + num (around (valley), 1) + " / " + num (around (two), 1));
        test::check (around (one) > around (one * 0.6f) + 3.0f, "vowel " + juce::String (v) + " has its first formant");
        loud[v] = test::rmsDb (y, 24000);
    }
    const auto range = std::minmax_element (loud, loud + 5);
    test::check (*range.second - *range.first < 6.0f, "vowels differ by " + num (*range.second - *range.first, 1) + " dB");
});

static test::Suite mixing ("filter: the direct sound stays in step with the filtered one", []
{
    constexpr double fs = 96000.0;
    // far inside the band of a filter, half and half must be the sound itself, with and without the tube in front
    for (const auto [type, cutoff, hz] : { std::tuple { FilterType::low24, 16000.0f, 1000.0 }, { FilterType::ladder, 16000.0f, 1000.0 }, { FilterType::high24, 40.0f, 4000.0 }, { FilterType::notch, 100.0f, 4000.0 } })
        for (float d : { 0.0f, 0.08f })
        {
            const auto in = sine (hz, 0.05, fs, 48000), wet = through ({ type, cutoff, 0.0f, d, 1.0f }, in, fs), half = through ({ type, cutoff, 0.0f, d, 0.5f }, in, fs);
            const double sum = 0.5 * std::pow (10.0, 0.05 * (double) test::toneDb (wet, hz, fs, 24000)) + 0.5 * std::pow (10.0, 0.05 * (double) test::toneDb (in, hz, fs, 24000));
            const double lost = 20.0 * std::log10 (sum) - (double) test::toneDb (half, hz, fs, 24000);
            test::check (lost < 0.6, name ((int) type) + " with drive " + num (d) + ": " + num (lost) + " dB lost in the mix");
        }
    const auto in = saw (220.0, 0.5, fs, 4800), none = through ({ FilterType::acid, 300.0f, 1.0f, 1.0f, 0.0f }, in, fs);
    test::check (none == in, "mix 0 is the sound itself");
});

static test::Suite sides ("filter: left and right with settings of their own", []
{
    juce::Random rng (5);
    Sound left (12000), right (12000);
    for (size_t i = 0; i < left.size(); ++i) { left[i] = rng.nextFloat() - 0.5f; right[i] = rng.nextFloat() - 0.5f; }
    double worst = -300.0;
    for (int t = 0; t < kinds; ++t)
    {
        // one filter with two settings against two filters with one each; both move, the left one also stands still for a while
        VoiceFilter both, a, b;
        for (auto* f : { &both, &a, &b }) f->prepare (96000.0);
        double error = 0.0, power = 0.0;
        for (int k = 0; k * 40 + 40 <= (int) left.size(); ++k)
        {
            const float turn = std::sin (0.05f * (float) k);
            const VoiceFilter::Params onLeft { (FilterType) t, k % 60 < 30 ? 500.0f : 500.0f + 10.0f * (float) (k % 60 - 30), 0.5f, 0.3f, 1.0f };
            const VoiceFilter::Params onRight { (FilterType) t, 1800.0f + 900.0f * turn, 0.3f + 0.2f * turn, k % 100 < 50 ? 0.0f : 0.6f, 0.8f + 0.2f * turn };
            float l[40], r[40], l1[40], r1[40], spare[40];
            std::copy_n (left.data() + k * 40, 40, l); std::copy_n (right.data() + k * 40, 40, r);
            std::copy_n (l, 40, l1); std::copy_n (r, 40, r1);
            both.process (onLeft, onRight, l, r, 40);
            std::copy_n (l1, 40, spare); a.process (onLeft, l1, spare, 40);
            std::copy_n (r1, 40, spare); b.process (onRight, spare, r1, 40);
            for (int i = 0; i < 40; ++i) { error += juce::square ((double) l[i] - l1[i]) + juce::square ((double) r[i] - r1[i]); power += juce::square ((double) l1[i]) + juce::square ((double) r1[i]); }
        }
        const double db = 10.0 * std::log10 ((error + 1.0e-30) / (power + 1.0e-20));
        worst = juce::jmax (worst, db);
        test::check (db < -100.0, name (t) + ": " + num (db, 1) + " dB from two filters");
    }
    std::cout << "  one filter with two settings against two filters: " << num (worst, 1) << " dB" << std::endl;
});

static test::Suite speed ("filter: speed", []
{
    juce::Random rng (1);
    Sound noise (8192);
    for (auto& x : noise) x = rng.nextFloat() - 0.5f;
    juce::String line;
    for (int t = 0; t < kinds; ++t)
    {
        double best[2] { 1.0e9, 1.0e9 };
        for (int moving = 0; moving < 2; ++moving)
        {
            VoiceFilter f;
            f.prepare (96000.0);
            for (int rep = 0; rep < 8; ++rep)
            {
                const double start = test::threadMs();
                for (int k = 0; k < 1500; ++k)
                {
                    float l[64], r[64];
                    std::copy_n (noise.data() + (k % 60) * 64, 64, l);
                    std::copy_n (noise.data() + (k % 60 + 60) * 64, 64, r);
                    f.process ({ (FilterType) t, 1000.0f + (moving != 0 ? 5.0f * (float) (k % 100) : 0.0f), 0.6f, 0.0f, 1.0f }, l, r, 64);
                }
                best[moving] = juce::jmin (best[moving], (test::threadMs() - start) * 1.0e6 / (1500.0 * 64.0));
            }
        }
        line << name (t) << " " << num (best[0], 1) << "/" << num (best[1], 1) << (t + 1 < kinds ? ", " : "");
        test::check (best[1] < 120.0, name (t) + " takes " + num (best[1], 1) + " ns");        // far above what it is: only a mistake gets there
    }
    std::cout << "  ns per stereo sample, still/moving: " << line << std::endl;
});
