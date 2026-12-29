#include "Harness.h"
#include "dsp/SourceParts.h"

// What the sources play, measured: pitch, level, what folds back, clicks, and that they survive anything.
using namespace stsynth;

namespace
{
constexpr double kPi = juce::MathConstants<double>::pi;
using Sound = std::vector<float>;

std::shared_ptr<const Wavetable> makeTable (const std::function<float (int frame, float phase)>& f, int frames)
{
    std::vector<std::vector<float>> c ((size_t) frames, std::vector<float> (2048));
    for (int k = 0; k < frames; ++k) for (size_t i = 0; i < 2048; ++i) c[(size_t) k][i] = f (k, (float) i / 2048.0f);
    return Wavetable::build ("Test", c);
}
/** sine, saw, square, narrow pulse, every harmonic exactly as strong as it should be */
std::shared_ptr<const Wavetable> shapes()
{
    static const auto t = []
    {
        std::vector<std::vector<float>> c (4, std::vector<float> (2048));
        juce::dsp::FFT fft (11);
        for (int k = 0; k < 4; ++k)
        {
            std::vector<float> d (4096, 0.0f);
            for (int h = 1; h < 1024; ++h)
                d[(size_t) (2 * h + 1)] = k == 0 ? (h == 1 ? 1.0f : 0.0f) : k == 1 ? 1.0f / (float) h : k == 2 ? (h % 2 == 1 ? 1.0f / (float) h : 0.0f) : (float) std::sin (0.1 * kPi * h) / (float) h;
            fft.performRealOnlyInverseTransform (d.data());
            for (size_t i = 0; i < 2048; ++i) c[(size_t) k][i] = d[i] * 1000.0f;
        }
        return Wavetable::build ("Shapes", c);
    }();
    return t;
}
std::shared_ptr<Spectrum> makeSpectrum (const std::function<float (int partial)>& level, float noise = 0.0f)
{
    auto s = std::make_shared<Spectrum>();
    s->numFrames = 1;
    s->magnitude.assign (Spectrum::kPartials, 0.0f);
    s->noise.assign (Spectrum::kPartials, noise);
    float power = 0.0f;
    for (int k = 0; k < Spectrum::kPartials; ++k) { const float m = level (k + 1); s->magnitude[(size_t) k] = m; power += m * m; }
    for (auto& m : s->magnitude) m /= std::sqrt (power);
    return s;
}
/** A sum of sines at C4 (the root) with the given levels, stereo. */
std::shared_ptr<SampleData> makeSample (const std::function<float (int harmonic)>& level, double seconds = 2.0, double fs = 48000.0, double hz = 261.6255653)
{
    auto s = std::make_shared<SampleData>();
    s->sampleRate = fs;
    s->audio.setSize (2, (int) (seconds * fs));
    s->audio.clear();
    for (int h = 1; h * hz < 0.45 * fs; ++h)
        if (const float g = level (h); g != 0.0f)
            for (int i = 0; i < s->length(); ++i) for (int ch = 0; ch < 2; ++ch) s->audio.addSample (ch, i, 0.3f * g * (float) std::sin (2.0 * kPi * std::fmod (hz * h * i / fs, 1.0)));
    s->measure();
    return s;
}
float saw (int k) { return 1.0f / (float) k; }
float one (int k) { return k == 1 ? 1.0f : 0.0f; }

/** A voice with everything around it. Change `b`, `fixed`, `data`, then play on. */
struct Rig
{
    static const SourceData& usual() { static const SourceData d { shapes(), makeSpectrum (saw), makeSample (saw) }; return d; }
    SourceData data = usual();
    Settings::Source fixed;
    SourceBlock b;
    SourceVoice voice;
    double fs;
    int chunk = 64;
    Sound left, right;
    std::vector<float> carrier;                 // for warps with another source; at least as long as what is played

    explicit Rig (SourceType type = SourceType::wavetable, double hz = 440.0, double rate = 96000.0) : fs (rate)
    {
        fixed.on = true;
        fixed.type = b.type = type;
        b.data = &data;
        b.fixed = &fixed;
        b.hz = hz;
        b.spray = 0.2f;
        b.detune = 0.25f;
        voice.prepare (rate);
    }
    void warp (Warp w, float amount) { fixed.warp1 = w; b.warp1 = amount; }
    void start (std::uint32_t seed = 1, bool legato = false) { voice.start (b, seed, legato); }
    /** Plays on; `move` sets where the values shall be at the end of a chunk (0..1 of this stretch). */
    Rig& play (double seconds, const std::function<void (float)>& move = {})
    {
        const auto from = left.size(), n = (size_t) (seconds * fs);
        left.resize (from + n);
        right.resize (from + n);
        for (size_t i = 0; i < n;)
        {
            const int m = (int) juce::jmin ((size_t) chunk, n - i);
            if (move) move ((float) (i + (size_t) m) / (float) n);
            if (! carrier.empty()) b.carrier1 = b.carrier2 = carrier.data() + from + i;
            voice.render (b, left.data() + from + i, right.data() + from + i, m);
            i += (size_t) m;
        }
        return *this;
    }
};

/** Magnitudes (1 = a sine of amplitude 1) under a window whose own skirts are below -140 dB. */
struct Analysis
{
    static constexpr int kOrder = 16, kSize = 1 << kOrder;
    double fs, spread = 1.0;                            // bins a sine is spread over
    std::vector<float> bins;
    Analysis (const Sound& x, double rate, size_t from = 0) : fs (rate)
    {
        static const auto window = []
        {
            std::vector<float> w ((size_t) kSize);
            juce::dsp::WindowingFunction<float>::fillWindowingTables (w.data(), (size_t) kSize, juce::dsp::WindowingFunction<float>::kaiser, true, 18.0f);
            return w;                       // normalised to a mean of 1
        }();
        static const double wide = [] { double square = 0.0, sum = 0.0; for (float w : window) { square += (double) w * w; sum += w; } return square * kSize / (sum * sum); }();
        spread = wide;
        static juce::dsp::FFT fft (kOrder);
        std::vector<float> d ((size_t) (2 * kSize), 0.0f);
        for (size_t i = 0; i < (size_t) kSize && from + i < x.size(); ++i) d[i] = x[from + i] * window[i];
        fft.performFrequencyOnlyForwardTransform (d.data());
        bins.assign (d.begin(), d.begin() + kSize / 2);
        for (auto& v : bins) v *= 2.0f / (float) kSize;
    }
    double hzPerBin() const { return fs / kSize; }
    float at (double hz) const                          // how strong the sine at a frequency is: the power under the window's peak
    {
        double p = 0.0;
        const int c = (int) std::lround (hz / hzPerBin());
        for (int k = juce::jmax (0, c - 7); k <= juce::jmin (kSize / 2 - 1, c + 7); ++k) p += juce::square ((double) bins[(size_t) k]);
        return (float) std::sqrt (p / spread);
    }
    /** The largest thing below `top` that is not near a multiple of hz, in dB of the fundamental (or of the strongest harmonic). */
    float worstBetween (double hz, double top) const
    {
        float m = 1.0e-9f, best = 1.0e-9f;
        for (int k = 10; k * hzPerBin() < top; ++k)
        {
            const double f = k * hzPerBin(), h = std::round (f / hz), d = std::abs (f - h * hz);
            if (h >= 1.0 && d <= 9.0 * hzPerBin()) best = juce::jmax (best, bins[(size_t) k]); else m = juce::jmax (m, bins[(size_t) k]);
        }
        return 20.0f * std::log10 (m / best);
    }
    float power (double lo, double hi) const
    {
        double s = 1.0e-20;
        for (int k = juce::jmax (1, (int) (lo / hzPerBin())); k < juce::jmin (kSize / 2, (int) (hi / hzPerBin())); ++k) s += (double) bins[(size_t) k] * bins[(size_t) k];
        return (float) (10.0 * std::log10 (s));
    }
};
float dB (float g) { return 20.0f * std::log10 (juce::jmax (1.0e-9f, g)); }

/** Frequency of the component near hz, from the turn of its phase between two stretches. */
double measureHz (const Sound& x, double hz, double fs)
{
    const size_t n = juce::jmin (x.size() / 2, (size_t) (0.25 * fs)), gap = n / 2;
    auto phase = [&] (size_t from)
    {
        std::complex<double> s;
        for (size_t i = 0; i < n; ++i) s += (0.5 - 0.5 * std::cos (2.0 * kPi * (double) i / (double) n)) * (double) x[from + i] * std::polar (1.0, -2.0 * kPi * hz * (double) (from + i) / fs);
        return std::arg (s);
    };
    double turn = phase (gap) - phase (0);
    while (turn > kPi) turn -= 2.0 * kPi;
    while (turn < -kPi) turn += 2.0 * kPi;
    return hz + turn / (2.0 * kPi) * fs / (double) gap;
}
double cents (double a, double b) { return 1200.0 * std::log2 (a / b); }
/** Loudest 2 ms of what is above `corner` between two times: a click in something that has nothing up there. dB, 0 = rms 1. */
float burstDb (const Sound& x, double corner, double fs, size_t from, size_t to)
{
    juce::dsp::IIR::Filter<double> f[3];
    for (auto& s : f) s.coefficients = juce::dsp::IIR::Coefficients<double>::makeHighPass (fs, corner);
    const size_t part = (size_t) (0.002 * fs), warm = juce::jmin (from, (size_t) (0.02 * fs));
    double sum = 0.0, most = 0.0;
    size_t count = 0;
    for (size_t i = from - warm; i < juce::jmin (to, x.size()); ++i)
    {
        double y = x[i];
        for (auto& s : f) y = s.processSample (y);
        if (i < from) continue;
        sum += y * y;
        if (++count == part) { most = juce::jmax (most, sum / (double) part); sum = 0.0; count = 0; }
    }
    return (float) (10.0 * std::log10 (most + 1.0e-20));
}
float difference (const Sound& a, const Sound& b, size_t from = 0)          // dB of the difference against a
{
    double d = 0.0, s = 0.0;
    for (size_t i = from; i < juce::jmin (a.size(), b.size()); ++i) { d += juce::square ((double) a[i] - b[i]); s += juce::square ((double) a[i]); }
    return (float) (10.0 * std::log10 ((d + 1.0e-20) / (s + 1.0e-20)));
}
juce::String text (double v, int decimals = 1) { return juce::String (v, decimals); }
constexpr SourceType kTypes[] = { SourceType::wavetable, SourceType::spectral, SourceType::granular, SourceType::sample };
const char* const kTypeNames[] = { "wavetable", "spectral", "granular", "sample" };
}

//==============================================================================
static test::Suite sourceClean ("sources: a wavetable saw folds nothing back", []
{
    float worst = -200.0f, worstAtOnce = -200.0f;
    for (int key = 21; key <= 108; key += 3)
    {
        const double hz = 440.0 * std::pow (2.0, (key - 69 + 0.13) / 12.0);
        Rig r (SourceType::wavetable, hz);
        r.b.position = 1.0f / 3.0f;
        r.start();
        r.play (0.75);
        const Analysis a (r.left, r.fs, 4096);
        const float w = a.worstBetween (hz, 22000.0);
        if (w > worst) worst = w;
        test::check (w < -90.0f, "key " + juce::String (key) + ": the loudest alias is at " + text (w) + " dB");
        for (int h = 2; h * hz < 18000.0; h *= 2)           // 1 / h, and the soft top of every oscillator
            if (const float off = dB (a.at (h * hz) / a.at (hz) * (float) h * source::topOf ((float) hz) / source::topOf ((float) (h * hz))); std::abs (off) > 0.5f) { test::check (false, "key " + juce::String (key) + ": harmonic " + juce::String (h) + " is off by " + text (off) + " dB"); break; }
        Rig base (SourceType::wavetable, hz, 48000.0);          // without oversampling: still clean
        base.b.position = 1.0f / 3.0f;
        base.start();
        base.play (1.5);
        worstAtOnce = juce::jmax (worstAtOnce, Analysis (base.left, 48000.0, 4096).worstBetween (hz, 20000.0));
    }
    test::check (worstAtOnce < -80.0f, "at 48 kHz the loudest alias is at " + text (worstAtOnce) + " dB");
    std::cout << "  loudest alias: " << text (worst) << " dB at 96 kHz, " << text (worstAtOnce) << " dB at 48 kHz" << std::endl;
});

static test::Suite sourceTop ("sources: the top is soft, by the frequency and not by the harmonic", []
{
    test::check (std::abs (dB (source::topOf (6000.0f)) + 1.0f) < 0.1f && std::abs (dB (source::topOf (12000.0f)) + 3.3f) < 0.1f && std::abs (dB (source::topOf (18000.0f)) + 6.0f) < 0.1f, "-1, -3 and -6 dB at 6, 12 and 18 kHz");
    // whatever makes a saw: its harmonics near a frequency, next to 1 / k
    enum What { table, warped, spectrum, sub };
    static constexpr const char* names[] = { "a table", "a table with a warp", "a spectrum", "the sub" };
    for (int what = table; what <= sub; ++what)
        for (double hz : { 82.3, 217.7, 885.1, 2903.0 })
            for (double rate : { 96000.0, 192000.0 })
            {
                if (what == sub && hz > 1000.0) continue;       // it lies an octave or two below the key
                Sound x;
                if (what == sub)
                {
                    SubVoice voice;
                    voice.prepare (rate);
                    voice.start (false);
                    x.resize ((size_t) (0.8 * rate));
                    for (size_t i = 0; i + 64 <= x.size(); i += 64) voice.render (SubShape::saw, hz, x.data() + i, 64);
                }
                else
                {
                    Rig r (what == spectrum ? SourceType::spectral : SourceType::wavetable, hz, rate);
                    r.b.position = 1.0f / 3.0f;
                    if (what == warped) r.warp (Warp::bend, 1.0e-4f);
                    r.start();
                    x = r.play (0.8).left;
                }
                const Analysis a (x, rate, 4096);
                for (double near : { 6000.0, 12000.0, 18000.0 })
                {
                    const int h = (int) std::lround (near / hz);
                    if (h < 2 || (what == spectrum && h > 250)) continue;
                    const float off = dB (a.at (h * hz) / a.at (hz) * (float) h * source::topOf ((float) hz) / source::topOf ((float) (h * hz)));
                    test::check (std::abs (off) < (what == sub ? 1.0f : 0.5f), juce::String (names[what]) + " at " + text (hz) + " Hz, rate " + text (rate, 0) + ": " + text (h * hz, 0) + " Hz is " + text (off, 2) + " dB off");
                }
            }
});

static test::Suite sourceEdges ("sources: a sync tears without spraying", []
{
    // a sine that starts over jumps, and a hard jump falls by 6 dB an octave only: what is left of it above 8 kHz
    for (auto [w, name] : { std::pair<Warp, const char*> { Warp::sync, "sync" }, { Warp::fold, "fold" } })
        for (double hz : { 55.0, 110.0, 440.0 })
            for (float amount : { 0.2f, 0.45f, 0.7f })
            {
                Rig r (SourceType::wavetable, hz);
                r.warp (w, amount);
                r.start();
                r.play (0.8);
                const Analysis a (r.left, r.fs, 4096);
                const float bite = a.power (1500.0, 5000.0) - a.power (20.0, 1500.0), spray = a.power (8000.0, 20000.0) - a.power (1500.0, 5000.0);
                const auto what = juce::String (name) + " " + text (amount, 2) + " at " + text (hz, 0) + " Hz: ";
                test::check (bite > -50.0f, what + "1.5 to 5 kHz at " + text (bite) + " dB of what is below");
                test::check (spray < -20.0f, what + "above 8 kHz " + text (spray) + " dB of that, a hard edge has -11");
            }
});

static test::Suite sourceWarpsClean ("sources: bent cycles stay clean and start from nothing", []
{
    const std::pair<Warp, const char*> warps[] = { { Warp::bend, "bend" }, { Warp::sync, "sync" }, { Warp::mirror, "mirror" }, { Warp::squeeze, "squeeze" }, { Warp::quantise, "quantise" }, { Warp::fold, "fold" }, { Warp::drive, "drive" } };
    for (auto [w, name] : warps)
    {
        for (float position : { 0.0f, 1.0f / 3.0f })
            for (double hz : { 55.7, 443.3, 1777.7 })
                for (float amount : { 0.37f, 1.0f })
                {
                    Rig r (SourceType::wavetable, hz);
                    r.b.position = position;
                    r.warp (w, amount);
                    r.start();
                    r.play (0.75);
                    const float alias = Analysis (r.left, r.fs, 4096).worstBetween (hz, 22000.0), level = test::rmsDb (r.left);
                    test::check (alias < -80.0f, juce::String (name) + " " + text (amount, 2) + " at " + text (hz) + " Hz: alias at " + text (alias) + " dB");
                    const bool beyond = w == Warp::squeeze && amount * hz > 1700.0;      // most of it lies above 20 kHz then
                    test::check (level > (beyond ? -17.0f : -13.5f) && level < -10.5f, juce::String (name) + " " + text (amount, 2) + " at " + text (hz) + " Hz: " + text (level) + " dB rms");
                }
        // continuous from 0 on
        auto harmonics = [w = w] (float amount)
        {
            Rig r (SourceType::wavetable, 300.0);
            r.fixed.randomPhase = 0.0f;
            r.warp (w, amount);
            r.start();
            return r.play (0.3).left;
        };
        const auto none = harmonics (0.0f), little = harmonics (0.003f), more = harmonics (0.3f);
        Rig plain (SourceType::wavetable, 300.0);
        plain.fixed.randomPhase = 0.0f;
        plain.start();
        plain.play (0.3);
        test::check (difference (plain.left, none) < -80.0f, juce::String (name) + " at 0 changes nothing: " + text (difference (plain.left, none)) + " dB");
        test::check (difference (none, little) < -20.0f, juce::String (name) + " at 0.3 % is close to nothing: " + text (difference (none, little)) + " dB");
        test::check (difference (none, more) > -26.0f, juce::String (name) + " at 30 % is heard: " + text (difference (none, more)) + " dB");
    }
});

static test::Suite sourceTuning ("sources: in tune", []
{
    for (int t = 0; t < 4; ++t)
        for (double rate : { 48000.0, 88200.0, 96000.0, 384000.0 })
            for (double hz : { 65.41, 261.63, 1318.51 })
            {
                if (kTypes[t] == SourceType::granular) continue;            // grains have no phase to measure; their pitch is below
                Rig r (kTypes[t], hz, rate);
                r.data.sample = makeSample (one, 3.0);
                r.start();
                r.play (kTypes[t] == SourceType::sample ? juce::jmin (0.5, 2.5 * 261.63 / hz) : 0.5);
                const double off = cents (measureHz (r.left, hz, rate), hz);
                test::check (std::abs (off) < 0.05, juce::String (kTypeNames[t]) + " at " + text (hz) + " Hz, rate " + text (rate, 0) + ": " + text (off, 3) + " cents");
            }
    // a glide ends where it should, and passes the middle on the way
    for (int t = 0; t < 2; ++t)
    {
        Rig r (kTypes[t], 200.0);
        r.start();
        r.play (0.25, [&] (float x) { r.b.hz = 200.0 * std::pow (2.0, (double) x); });
        r.left.clear();
        r.right.clear();
        r.play (0.5);
        test::check (std::abs (cents (measureHz (r.left, 400.0, r.fs), 400.0)) < 0.05, juce::String (kTypeNames[t]) + " after a glide: " + text (cents (measureHz (r.left, 400.0, r.fs), 400.0), 3) + " cents");
    }
    // grains: the strongest partial of a long stretch
    Rig g (SourceType::granular, 392.0);
    g.data.sample = makeSample (one, 3.0);
    g.b.position = 0.5f;
    g.b.sizeMs = 200.0f;
    g.b.spray = 0.1f;
    g.b.detune = 0.0f;
    g.start();
    g.play (1.0);
    const Analysis a (g.left, g.fs, 8192);
    double sum = 0.0, weight = 0.0;
    for (int k = (int) (330.0 / a.hzPerBin()); k < (int) (460.0 / a.hzPerBin()); ++k) { const double p = juce::square ((double) a.bins[(size_t) k]); sum += p * k * a.hzPerBin(); weight += p; }
    test::check (std::abs (cents (sum / weight, 392.0)) < 8.0, "granular: middle of the power at " + text (sum / weight, 2) + " Hz instead of 392");

    Rig s (SourceType::sample, 261.6255653);
    s.data.sample = makeSample (one, 3.0);
    s.start();
    s.play (0.5);
    test::check (std::abs (cents (measureHz (s.left, 261.6255653, s.fs), 261.6255653)) < 0.05, "a recording played at its root keeps its pitch");
    s.fixed.root = 48;                                  // played an octave above its root
    s.start();
    s.left.clear();
    s.right.clear();
    s.play (0.5);
    test::check (std::abs (cents (measureHz (s.left, 523.251, s.fs), 523.251)) < 0.05, "the root note moves it");
});

static test::Suite sourceLoudness ("sources: a steady tone is -12 dB whatever plays it", []
{
    auto level = [] (Rig& r, double seconds, std::uint32_t seed = 7)       // of both channels, dB
    {
        r.start (seed);
        r.play (seconds);
        return 10.0f * std::log10 (0.5f * (std::pow (10.0f, 0.1f * test::rmsDb (r.left)) + std::pow (10.0f, 0.1f * test::rmsDb (r.right))));
    };
    for (int t = 0; t < 4; ++t)
        for (int unison : { 1, 2, 3, 5, 8, 16 })
            for (float detune : { 0.0f, 0.25f, 0.6f, 1.0f })
                for (float random : { 0.0f, 1.0f })
                {
                    float sum = 0.0f;
                    constexpr int kNotes = 6;
                    for (int note = 0; note < kNotes; ++note)
                    {
                        Rig r (kTypes[t], 220.0 * std::pow (2.0, note / 6.0));
                        r.chunk = 128;
                        r.b.position = kTypes[t] == SourceType::wavetable ? 1.0f / 3.0f : 0.2f;
                        r.fixed.unison = unison;
                        r.fixed.randomPhase = random;
                        r.b.detune = detune;
                        sum += std::pow (10.0f, 0.1f * level (r, 0.35, (std::uint32_t) (note * 31 + 5))) / (float) kNotes;
                    }
                    const float dbs = 10.0f * std::log10 (sum) + (kTypes[t] == SourceType::granular ? 4.2f : 0.0f);      // grains are softer on purpose
                    // many copies that begin together are apart after a moment and only meet again much later: softer in between
                    test::check (std::abs (dbs + 12.0f) < (unison >= 8 && random == 0.0f && kTypes[t] != SourceType::granular ? 3.9f : 2.0f), juce::String (kTypeNames[t]) + ", " + juce::String (unison) + " copies, detune " + text (detune, 2) + ", random " + text (random, 0) + ": " + text (dbs) + " dB");
                }
    for (float position : { 0.0f, 0.17f, 0.33f, 0.5f, 0.67f, 0.83f, 1.0f })
        for (double hz : { 40.0, 200.0, 2000.0 })
        {
            Rig r (SourceType::wavetable, hz);
            r.b.position = position;
            const float dbs = level (r, 0.3);
            test::check (std::abs (dbs + 12.0f) < 0.6f, "table position " + text (position, 2) + " at " + text (hz, 0) + " Hz: " + text (dbs) + " dB");
        }
    const std::pair<Warp, const char*> warps[] = { { Warp::smear, "smear" }, { Warp::stretch, "stretch" }, { Warp::shift, "shift" }, { Warp::comb, "comb" } };
    for (auto [w, name] : warps)
        for (float amount : { 0.3f, 1.0f })
        {
            Rig r (SourceType::spectral, 150.0);
            r.warp (w, amount);
            const float dbs = level (r, 1.0);
            test::check (std::abs (dbs + 12.0f) < 1.5f, juce::String (name) + " " + text (amount) + ": " + text (dbs) + " dB");
        }
    for (int t = 0; t < 4; ++t)
        for (auto [w, name] : { std::pair<Warp, const char*> { Warp::drive, "drive" }, { Warp::crush, "crush" }, { Warp::fmB, "FM" }, { Warp::ringB, "ring" } })
            for (float amount : { 0.3f, 1.0f })
            {
                Rig r (kTypes[t], 220.0);
                r.b.position = 0.3f;
                r.warp (w, amount);
                r.carrier.resize (96000);
                for (size_t i = 0; i < r.carrier.size(); ++i) r.carrier[i] = 0.3552f * (float) std::sin (2.0 * kPi * 330.7 * (double) i / r.fs);
                const float dbs = level (r, 0.8) + (kTypes[t] == SourceType::granular ? 4.2f : 0.0f);
                test::check (std::abs (dbs + 12.0f) < 3.0f, juce::String (kTypeNames[t]) + " with " + name + " " + text (amount) + ": " + text (dbs) + " dB");
            }
});

static test::Suite sourceBlocks ("sources: the same in chunks of any size", []
{
    for (int t = 0; t < 4; ++t)
        for (int warp = 0; warp < 3; ++warp)
        {
            auto play = [&] (int chunk)
            {
                Rig r (kTypes[t], 330.0);
                r.chunk = chunk;
                r.b.position = 0.4f;
                r.fixed.unison = 3;
                r.fixed.loop = Loop::forward;
                if (warp == 1) r.warp (t == 1 ? Warp::smear : Warp::sync, 0.5f);
                if (warp == 1) { r.fixed.warp2 = Warp::crush; r.b.warp2 = 0.4f; }
                if (warp == 2) { r.warp (Warp::highCut, 0.5f); r.fixed.warp2 = Warp::drive; r.b.warp2 = 0.5f; }
                r.start (9);
                return r.play (0.12).left;
            };
            const auto a = play (64);
            for (int chunk : { 1, 7, 32, 128 })
            {
                const float d = difference (a, play (chunk));
                test::check (d < -60.0f, juce::String (kTypeNames[t]) + (warp == 0 ? "" : warp == 1 ? " warped" : " filtered") + ", chunks of " + juce::String (chunk) + ": differs by " + text (d) + " dB");
            }
        }
    // and moving values: the same line in other steps
    auto move = [] (int chunk)
    {
        Rig r (SourceType::wavetable, 110.0);
        r.chunk = chunk;
        r.fixed.unison = 4;
        r.start (3);
        return r.play (0.2, [&] (float x) { r.b.position = x; r.b.hz = 110.0 + 100.0 * (double) x; r.b.detune = 0.5f * x; }).left;
    };
    const float d = difference (move (64), move (16));
    test::check (d < -30.0f, "moving values in chunks of 16 and 64 differ by " + text (d) + " dB");
});

static test::Suite sourceClicks ("sources: nothing clicks", []
{
    // Everything is made of one sine, so whatever is up high for a moment is a click. A step of this size would be at about -35 dB.
    auto prepare = [] (Rig& r)
    {
        r.data.table = makeTable ([] (int, float p) { return std::sin (2.0f * (float) kPi * p); }, 2);
        r.data.spectrum = makeSpectrum (one);
        r.data.sample = makeSample (one, 3.0);
        r.b.position = 0.3f;
        r.b.spray = 0.3f;
        r.fixed.loop = Loop::forward;
        r.fixed.loopStart = 0.1f;
        r.fixed.loopEnd = 0.9f;
    };
    SourceData other { makeTable ([] (int, float p) { return std::sin (2.0f * (float) kPi * p) * 0.9f + 0.1f * std::sin (4.0f * (float) kPi * p); }, 3), makeSpectrum ([] (int k) { return k < 3 ? 1.0f : 0.0f; }),
                       makeSample ([] (int k) { return k < 3 ? 1.0f : 0.0f; }, 1.0) };
    struct Change { const char* name; std::function<void (Rig&)> run; };
    const Change changes[] = {
        { "another content", [&] (Rig& r) { r.b.data = &other; } },
        { "no content", [] (Rig& r) { r.b.data = nullptr; } },
        { "type wavetable", [] (Rig& r) { r.b.type = SourceType::wavetable; } },
        { "type spectral", [] (Rig& r) { r.b.type = SourceType::spectral; } },
        { "type granular", [] (Rig& r) { r.b.type = SourceType::granular; } },
        { "type sample", [] (Rig& r) { r.b.type = SourceType::sample; } },
        { "five copies", [] (Rig& r) { r.fixed.unison = 5; } },
        { "a warp", [] (Rig& r) { r.fixed.warp1 = Warp::highCut; r.b.warp1 = 0.7f; } },
        { "reverse", [] (Rig& r) { r.fixed.reverse = true; } },
        { "another loop", [] (Rig& r) { r.fixed.loopStart = 0.2f; r.fixed.loopEnd = 0.25f; } },
        { "more grains", [] (Rig& r) { r.fixed.grains = 32; } },
    };
    float worst = -200.0f;
    for (int t = 0; t < 4; ++t)
        for (auto& change : changes)
            for (std::uint32_t seed : { 1u, 2u, 3u })
            {
                Rig r (kTypes[t], 220.0);
                prepare (r);
                r.start (seed);
                r.play (0.15 + 0.0007 * seed);
                const auto at = r.left.size();
                change.run (r);
                r.play (0.15);
                const float before = burstDb (r.left, 6000.0, r.fs, (size_t) (0.05 * r.fs), at - 200), after = burstDb (r.left, 6000.0, r.fs, at - 200, at + (size_t) (0.1 * r.fs));
                worst = juce::jmax (worst, after);
                test::check (after < juce::jmax (-68.0f, before + 6.0f), juce::String (kTypeNames[t]) + ", then " + change.name + ": " + text (after) + " dB up high, " + text (before) + " before");
                test::check (test::peak (r.left) < 1.5f, juce::String (kTypeNames[t]) + ", then " + change.name + ": peak " + text (test::peak (r.left), 2));
            }
    std::cout << "  loudest moment above 6 kHz after a change: " << text (worst) << " dB" << std::endl;

    // values that jump from one chunk to the next glide inside the chunk (0.67 ms)
    for (int t = 0; t < 4; ++t)
    {
        Rig r (kTypes[t], 220.0);
        prepare (r);
        r.fixed.unison = 3;
        r.start (4);
        juce::Random rng (5);
        r.play (0.1);
        for (int k = 0; k < 20; ++k)
        {
            r.b.position = rng.nextFloat();
            r.b.detune = rng.nextFloat();
            r.b.blend = rng.nextFloat();
            r.b.spray = rng.nextFloat();
            r.b.sizeMs = 5.0f + 200.0f * rng.nextFloat();
            r.play (0.02);
        }
        const float burst = burstDb (r.left, 10000.0, r.fs, (size_t) (0.05 * r.fs), r.left.size());
        test::check (burst < (kTypes[t] == SourceType::granular ? -50.0f : -60.0f), juce::String (kTypeNames[t]) + ", values jumping: " + text (burst) + " dB up high");
    }
    // starting: nothing at first, or a sine from its beginning
    for (int t = 1; t < 4; ++t)
    {
        Rig r (kTypes[t], 220.0);
        prepare (r);
        r.start (6);
        r.play (0.1);
        r.left.insert (r.left.begin(), 4800, 0.0f);
        test::check (burstDb (r.left, 10000.0, r.fs, 4000, r.left.size()) < -50.0f, juce::String (kTypeNames[t]) + " starts with " + text (burstDb (r.left, 10000.0, r.fs, 4000, r.left.size())) + " dB up high");
        test::check (test::rmsDb (r.left, 4800 + 300, 4800 + 1500) > -20.0f, juce::String (kTypeNames[t]) + " is there after 3 ms: " + text (test::rmsDb (r.left, 5100, 6300)) + " dB");
    }
});

static test::Suite sourceGlides ("sources: a glide through the levels of a table has no steps", []
{
    // What lies between 5 and 20 kHz, every 50 ms, next to what a saw of the frequency of that moment has there.
    constexpr double seconds = 3.0;
    Rig r (SourceType::wavetable, 80.0);
    r.b.position = 1.0f / 3.0f;
    r.start();
    r.play (seconds, [&] (float x) { r.b.hz = 80.0 * std::pow (2.0, 3.0 * (double) x); });
    juce::dsp::IIR::Filter<double> f[4];
    for (int k = 0; k < 4; ++k) f[k].coefficients = k < 2 ? juce::dsp::IIR::Coefficients<double>::makeHighPass (r.fs, 5000.0) : juce::dsp::IIR::Coefficients<double>::makeLowPass (r.fs, 20000.0);
    double sum = 0.0, recent[4] {};
    float off = 0.0f;
    constexpr size_t part = 4800;
    for (size_t i = 0; i < r.left.size(); ++i)
    {
        double y = r.left[i];
        for (auto& s : f) y = s.processSample (y);
        sum += y * y;
        if ((i + 1) % part != 0) continue;
        double wanted = 0.0;
        for (int look = 0; look < 32; ++look)
        {
            const double hz = 80.0 * std::pow (2.0, 3.0 * ((double) (i + 1 - part) + (look + 0.5) / 32.0 * (double) part) / (double) r.left.size());
            double seen = 0.0, all = 0.0;
            for (int h = 1; h * hz < 47000.0; ++h)
            {
                double g = (double) source::topOf ((float) (h * hz)) / h;
                all += g * g;
                for (auto& s : f) g *= s.coefficients->getMagnitudeForFrequency (h * hz, r.fs);
                seen += g * g;
            }
            wanted += 0.2511886 * 0.2511886 * seen / all / 32.0;                            // -12 dB rms in all
        }
        // a part holds four cycles or five, so it takes a few to tell
        recent[(i / part) % 4] = 10.0 * std::log10 (sum / (double) part / wanted);
        if (i > 4 * part) off = juce::jmax (off, (float) std::abs (recent[0] + recent[1] + recent[2] + recent[3]) * 0.25f);
        sum = 0.0;
    }
    test::check (off < 0.4f, "the highs are up to " + text (off, 2) + " dB off on the way");      // 0.2 of them are the filter that rounds the top
    test::check (std::abs (test::rmsDb (r.left) + 12.0f) < 0.5f, "level over the glide: " + text (test::rmsDb (r.left)));
});

static test::Suite sourceFm ("sources: FM and ring put their sidebands where they belong", []
{
    // sine by sine: Bessel functions of the depth
    Rig r (SourceType::wavetable, 1000.0);
    r.fixed.randomPhase = 0.0f;
    const float amount = 0.3f;
    r.warp (Warp::fmB, amount);
    r.carrier.resize (96000);
    for (size_t i = 0; i < r.carrier.size(); ++i) r.carrier[i] = 0.3552f * (float) std::sin (2.0 * kPi * 170.0 * (double) i / r.fs);
    r.start();
    r.play (0.9);
    const double depth = 2.0 * kPi * 3.0 * amount * amount;
    const Analysis a (r.left, r.fs, 4096);
    for (int k = 0; k <= 4; ++k)
    {
        double bessel = 0.0;
        for (int i = 0; i < 2000; ++i) bessel += std::cos (k * kPi * (i + 0.5) / 2000.0 - depth * std::sin (kPi * (i + 0.5) / 2000.0)) / 2000.0;
        const float wanted = (float) std::abs (bessel) * 0.3552f;
        for (int side : { -1, 1 })
            test::check (std::abs (a.at (1000.0 + side * k * 170.0) - wanted) < 0.004f, "sideband " + juce::String (side * k) + ": " + text (a.at (1000.0 + side * k * 170.0), 4) + " instead of " + text (wanted, 4));
    }
    // the same depth in cycles for the other types, as far as their reach goes
    for (int t : { 1, 3 })
    {
        Rig s (kTypes[t], 1000.0);
        s.data.spectrum = makeSpectrum (one);
        s.data.sample = makeSample (one, 6.0);
        s.fixed.randomPhase = 0.0f;
        s.warp (Warp::fmB, amount);
        s.carrier = r.carrier;
        s.start();
        s.play (0.9);
        const Analysis q (s.left, s.fs, 4096);
        for (int k = 0; k <= 3; ++k)
            test::check (std::abs (dB (q.at (1000.0 + k * 170.0) / a.at (1000.0 + k * 170.0))) < 0.5f, juce::String (kTypeNames[t]) + ", sideband " + juce::String (k) + ": " + text (dB (q.at (1000.0 + k * 170.0) / a.at (1000.0 + k * 170.0)), 2) + " dB off");
    }
    Rig ring (SourceType::wavetable, 1000.0);
    ring.warp (Warp::ringB, 1.0f);
    ring.carrier = r.carrier;
    ring.start();
    ring.play (0.9);
    const Analysis b (ring.left, ring.fs, 4096);
    test::check (dB (b.at (1000.0) / b.at (1170.0)) < -90.0f, "ring: the tone itself is gone");
    test::check (std::abs (dB (b.at (830.0) / b.at (1170.0))) < 0.1f, "ring: two sidebands alike");
    Rig silent (SourceType::wavetable, 1000.0);                 // no carrier = silence as the carrier
    silent.warp (Warp::ringC, 1.0f);
    silent.start();
    silent.play (0.1);
    test::check (test::peak (silent.left) == 0.0f, "ring with nothing is silent");
    silent.warp (Warp::fmC, 1.0f);
    silent.play (0.2);
    test::check (test::rmsDb (silent.left, 14400) > -13.0f, "FM by nothing changes nothing");
});

static test::Suite sourceCuts ("sources: cuts, drive and crush", []
{
    auto spectrumOf = [] (Warp w, float amount)
    {
        Rig r (SourceType::wavetable, 100.0);
        r.b.position = 1.0f / 3.0f;
        r.warp (w, amount);
        r.start();
        r.play (0.8);
        return Analysis (r.left, r.fs, 4096);
    };
    const auto plain = spectrumOf (Warp::off, 0.0f);
    float last = 0.0f;
    for (float amount : { 0.25f, 0.5f, 0.75f, 1.0f })
    {
        const auto cut = spectrumOf (Warp::highCut, amount);
        const float corner = 20000.0f * std::pow (60.0f / 20000.0f, amount);
        test::check (std::abs (dB (cut.at (100.0) / plain.at (100.0)) + 10.0f * std::log10 (1.0f + std::pow (100.0f / corner, 4.0f))) < 0.3f, "high cut " + text (amount, 2) + " leaves what is below");
        const float high = dB (cut.at (8000.0) / plain.at (8000.0));
        test::check (high < last, "high cut " + text (amount, 2) + ": 8 kHz at " + text (high) + " dB");
        last = high;
    }
    test::check (std::abs ((dB (spectrumOf (Warp::highCut, 0.8f).at (4000.0) / plain.at (4000.0))) - dB (spectrumOf (Warp::highCut, 0.8f).at (8000.0) / plain.at (8000.0)) - 12.0f) < 0.6f, "12 dB per octave");
    test::check (dB (spectrumOf (Warp::lowCut, 0.6f).at (100.0) / plain.at (100.0)) < -20.0f, "low cut takes the fundamental");
    test::check (std::abs (dB (spectrumOf (Warp::lowCut, 0.3f).at (8000.0) / plain.at (8000.0))) < 0.3f, "low cut leaves the highs");

    // drive on something that is not a table: harmonics, but nothing in between
    Rig s (SourceType::sample, 523.2511306);
    s.data.sample = makeSample (one, 4.0);
    s.warp (Warp::drive, 0.7f);
    s.start();
    s.play (0.8);
    const Analysis a (s.left, s.fs, 4096);
    test::check (dB (a.at (3.0 * 523.2511306) / a.at (523.2511306)) > -20.0f, "drive makes a third harmonic");
    test::check (a.worstBetween (523.2511306, 20000.0) < -70.0f, "drive folds back at " + text (a.worstBetween (523.2511306, 20000.0)) + " dB");
    Rig c (SourceType::wavetable, 440.0);
    c.warp (Warp::crush, 0.8f);
    c.start();
    c.play (0.8);
    test::check (Analysis (c.left, c.fs, 4096).worstBetween (440.0, 20000.0) > -40.0f, "crush is heard");
});

static test::Suite sourceSpectrum ("sources: partials are where the picture shows them", []
{
    const std::tuple<Warp, float, const char*> warps[] = { { Warp::off, 0.0f, "plain" }, { Warp::stretch, 0.4f, "stretch" }, { Warp::shift, 0.35f, "shift" }, { Warp::comb, 0.7f, "comb" }, { Warp::stretch, 1.0f, "stretch" } };
    for (auto [w, amount, name] : warps)
    {
        Rig r (SourceType::spectral, 200.0);
        r.warp (w, amount);
        r.start();
        r.play (0.8);
        const Analysis a (r.left, r.fs, 4096);
        float ratio[256], level[256];
        const int n = drawPartials (*r.data.spectrum, 0.0f, w, amount, Warp::off, 0.0f, ratio, level, 256);
        float first = 0.0f, off = 0.0f;
        for (int k = 0; k < n && 200.0f * ratio[k] < 18000.0f; ++k)
        {
            const float heard = a.at (200.0 * (double) ratio[k]) / source::topOf (200.0f * ratio[k]);      // the picture knows no key, and so nothing of the soft top
            if (k == 0) first = heard / level[0];
            if (level[k] > 0.003f) off = juce::jmax (off, std::abs (dB (heard / (first * level[k]))));
        }
        test::check (n > 20 && off < 0.6f, juce::String (name) + " " + text (amount) + ": up to " + text (off, 2) + " dB between sound and picture");
    }
    // one partial, any frequency: a sine and nothing else, steady
    for (double hz : { 31.3, 444.4, 5003.1, 16001.7 })
    {
        Rig r (SourceType::spectral, hz);
        r.data.spectrum = makeSpectrum (one);
        r.start();
        r.play (0.8);
        const Analysis a (r.left, r.fs, 4096);
        test::check (a.worstBetween (hz, 40000.0) < -78.0f, text (hz) + " Hz: the largest other thing is at " + text (a.worstBetween (hz, 40000.0)) + " dB");
        test::check (std::abs (dB (a.at (hz)) - dB (0.3552f)) < 0.2f, text (hz) + " Hz: level " + text (dB (a.at (hz)), 2));
    }
    // breath: noise around the partial, about as loud as the tone would be
    Rig n (SourceType::spectral, 1000.0);
    n.data.spectrum = makeSpectrum (one, 1.0f);
    n.start();
    n.play (0.8);
    const Analysis b (n.left, n.fs, 4096);
    test::check (std::abs (test::rmsDb (n.left) + 12.0f) < 2.5f, "breath at " + text (test::rmsDb (n.left)) + " dB");
    test::check (b.power (900.0, 1100.0) - b.power (980.0, 1020.0) > 1.0f, "breath is wider than a tone");
    test::check (b.power (100.0, 700.0) - b.power (800.0, 1200.0) < -40.0f, "and stays around it: " + text (b.power (100.0, 700.0) - b.power (800.0, 1200.0)));
    // smear widens the picture as well: left and right part
    Rig s (SourceType::spectral, 220.0);
    s.warp (Warp::smear, 0.8f);
    s.start();
    s.play (0.5);
    test::check (difference (s.left, s.right) > -10.0f, "smear is stereo");
});

static test::Suite sourceRoam ("sources: with drift the partials of a spectrum swell and lean by themselves", []
{
    // harmonic by harmonic every 100 ms: level of the middle, and left against right
    auto listen = [] (float drift)
    {
        Rig r (SourceType::spectral, 220.0);
        r.data.spectrum = makeSpectrum ([] (int k) { return k <= 24 ? 1.0f / (float) k : 0.0f; });
        r.b.drift = drift;
        r.start (4);
        r.play (6.0);
        struct Harmonic { double swing = 0.0, lean = 0.0; };
        std::vector<Harmonic> h;
        for (int k : { 1, 2, 4, 6, 9, 13, 18 })
        {
            double sum = 0.0, square = 0.0, lean = 0.0;
            int n = 0;
            for (double at = 0.3; at < 5.7; at += 0.1, ++n)
            {
                auto tone = [&] (const Sound& x) { std::complex<double> s; for (int i = 0; i < 9600; ++i) s += (0.5 - 0.5 * std::cos (2.0 * kPi * i / 9600.0)) * (double) x[(size_t) (at * r.fs) + (size_t) i] * std::polar (1.0, -2.0 * kPi * 220.0 * k * i / r.fs); return std::abs (s); };
                const double l = tone (r.left), q = tone (r.right), y = 10.0 * std::log10 (l * l + q * q), side = 20.0 * std::log10 (q / l);
                sum += y; square += y * y; lean += side * side;
            }
            h.push_back ({ std::sqrt (juce::jmax (0.0, square / n - juce::square (sum / n))), std::sqrt (lean / n) });
        }
        test::check (std::abs (test::rmsDb (r.left) + 12.0f) < 0.5f + 0.5f * drift && std::abs (test::rmsDb (r.right) + 12.0f) < 0.5f + 0.5f * drift, "drift " + text (drift) + ": as loud on both sides, " + text (test::rmsDb (r.left)) + " / " + text (test::rmsDb (r.right)) + " dB");
        return h;
    };
    const auto still = listen (0.0f), some = listen (0.2f), much = listen (1.0f);
    double rest = 0.0, a = 0.0, b = 0.0, wide = 0.0;
    for (size_t k = 0; k < still.size(); ++k) { rest = juce::jmax (rest, still[k].swing, still[k].lean); a += some[k].swing / 7.0; b += much[k].swing / 7.0; if (k > 2) wide += some[k].lean / 4.0; }
    std::cout << "  a harmonic swings by " << text (a, 2) << " dB at drift 20 %, by " << text (b, 2) << " dB at 100 %; at 20 % the upper ones lean by " << text (wide, 2) << " dB, the first by " << text (some[0].lean, 2) << std::endl;
    test::check (rest < 0.01, "without drift nothing moves: " + text (rest, 4) + " dB");
    test::check (a > 0.2 && a < 1.0 && b > a && b < 3.0, "a little with some: " + text (a, 2) + ", more with much: " + text (b, 2) + " dB");
    test::check (wide > 0.5 && wide < 4.0 && some[0].lean < 0.3 * wide, "the upper ones spread, the low ones stay: " + text (wide, 2) + ", " + text (some[0].lean, 2) + " dB");
});

static test::Suite sourceGrains ("sources: grains", []
{
    Rig r (SourceType::granular, 261.63);
    r.b.position = 0.5f;
    r.fixed.grains = 12;
    r.start();
    float places[64], loudness[64];
    test::check (r.voice.getGrains (places, loudness, 64) == 12, "twelve grains at once from the start: " + juce::String (r.voice.getGrains (places, loudness, 64)));
    double sum = 0.0;
    float lo = 1.0f, hi = 0.0f;
    int looks = 0;
    for (int k = 0; k < 200; ++k)
    {
        r.play (0.005);
        const int n = r.voice.getGrains (places, loudness, 64);
        sum += n;
        ++looks;
        for (int i = 0; i < n; ++i) { lo = juce::jmin (lo, places[i]); hi = juce::jmax (hi, places[i]); test::check (loudness[i] >= 0.0f && loudness[i] <= 1.0f, "loudness 0..1"); }
    }
    test::check (std::abs (sum / looks - 12.0) < 1.5, "about twelve all the time: " + text (sum / looks));
    test::check (lo > 0.44f && lo < 0.495f && hi < 0.58f && hi > 0.505f, "around the place, with spray: " + text (lo, 3) + " .. " + text (hi, 3));
    r.b.spray = 1.0f;
    r.play (1.0);
    lo = 1.0f;
    hi = 0.0f;
    for (int k = 0; k < 100; ++k) { r.play (0.02); const int n = r.voice.getGrains (places, loudness, 64); for (int i = 0; i < n; ++i) { lo = juce::jmin (lo, places[i]); hi = juce::jmax (hi, places[i]); } }
    test::check (lo < 0.2f && hi > 0.8f, "spray reaches far");
    test::check (test::allFinite (r.left), "finite");
    // more copies are more grains, up to 64
    r.fixed.unison = 16;
    r.fixed.grains = 32;
    r.play (0.5);
    test::check (r.voice.getGrains (places, loudness, 64) > 50, "at most 64 grains: " + juce::String (r.voice.getGrains (places, loudness, 64)));
    // a recording shorter than a grain
    Rig tiny (SourceType::granular, 261.63);
    tiny.data.sample = makeSample (saw, 0.004);
    tiny.b.sizeMs = 500.0f;
    tiny.start();
    tiny.play (0.3);
    test::check (test::allFinite (tiny.left) && test::rmsDb (tiny.left) > -30.0f, "a tiny recording still sounds: " + text (test::rmsDb (tiny.left)));
});

static test::Suite sourceGrainTone ("sources: grains of a tone are a tone, not a flutter", []
{
    // harmonics up to 5 kHz, at places all over the recording
    auto tone = makeSample ([] (int k) { return k <= 20 ? 1.0f / (float) k : 0.0f; }, 4.0);
    auto play = [&] (int grains, float ms, float spray, double hz, bool reverse = false, int unison = 1)
    {
        Rig r (SourceType::granular, hz);
        r.data.sample = tone;
        r.b.position = 0.4f;
        r.b.sizeMs = ms;
        r.b.spray = spray;
        r.b.detune = 0.1f;
        r.fixed.grains = grains;
        r.fixed.reverse = reverse;
        r.fixed.unison = unison;
        r.start (3);
        r.play (2.0);
        return r.left;
    };
    float least = 200.0f, most = 0.0f, lo = 0.0f, hi = -100.0f;
    for (int grains : { 3, 6, 12, 32 })
        for (float ms : { 60.0f, 200.0f })
            for (float spray : { 0.1f, 0.4f })
                for (double hz : { 130.8128, 261.6255653, 392.0 })
                    for (bool reverse : { false, true })
                    {
                        const auto x = play (grains, ms, spray, hz, reverse);
                        const auto what = juce::String (grains) + " grains of " + text (ms, 0) + " ms, spray " + text (spray) + ", " + text (hz, 0) + " Hz" + (reverse ? " backwards" : "") + ": ";
                        // the level from 20 ms to 20 ms: strangers would swing by 3 dB and more
                        double sum = 0.0, square = 0.0;
                        int count = 0;
                        for (size_t at = 9600; at + 1920 <= x.size(); at += 1920, ++count) { const double y = test::rmsDb (x, at, at + 1920); sum += y; square += y * y; }
                        const auto swing = (float) std::sqrt (juce::jmax (0.0, square / count - juce::square (sum / count)));
                        most = juce::jmax (most, swing);
                        test::check (swing < (grains < 6 ? 2.5f : 1.2f), what + "the level swings by " + text (swing, 2) + " dB");
                        const float level = test::rmsDb (x, 9600);
                        lo = juce::jmin (lo, level);
                        hi = juce::jmax (hi, level);
                        if (grains < 6) continue;
                        const Analysis a (x, 96000.0, 20000);
                        double on = 0.0, beside = 1.0e-20;
                        for (int k = (int) (0.5 * hz / a.hzPerBin()); k * a.hzPerBin() < 6000.0; ++k)
                        {
                            const double f = k * a.hzPerBin(), away = std::abs (f - hz * std::round (f / hz)), p = juce::square ((double) a.bins[(size_t) k]);
                            (away < 12.0 ? on : beside) += p;
                        }
                        const auto clean = (float) (10.0 * std::log10 (on / beside));
                        least = juce::jmin (least, clean);
                        test::check (clean > 14.0f, what + "what lies between the harmonics is only " + text (clean) + " dB below them");
                    }
    test::check (hi - lo < 1.5f, "as loud with any number of grains, of any size and spray: " + text (lo) + " .. " + text (hi) + " dB");
    // the pitch is the recording's own, not what its root says; and noise has none
    {
        Rig r (SourceType::granular, 392.0);
        r.data.sample = tone;
        r.fixed.root = 67;                                                  // 392 Hz: plays as it was recorded, at C
        r.b.position = 0.4f;
        r.b.sizeMs = 150.0f;
        r.b.spray = 0.2f;
        r.start (3);
        r.play (2.0);
        const Analysis a (r.left, 96000.0, 20000);
        double on = 0.0, beside = 1.0e-20;
        for (int k = (int) (130.0 / a.hzPerBin()); k * a.hzPerBin() < 6000.0; ++k)
        {
            const double f = k * a.hzPerBin(), away = std::abs (f - 261.6255653 * std::round (f / 261.6255653)), p = juce::square ((double) a.bins[(size_t) k]);
            (away < 12.0 ? on : beside) += p;
        }
        test::check (10.0 * std::log10 (on / beside) > 14.0, "with a wrong root it is still a tone: " + text (10.0 * std::log10 (on / beside)) + " dB");
        test::check (std::abs (tone->period - 48000.0 / 261.6255653) < 0.02, "the period is measured: " + text (tone->period, 3) + " frames");
        SampleData noise;
        noise.audio.setSize (1, 96000);
        juce::Random random (5);
        for (int i = 0; i < 96000; ++i) noise.audio.setSample (0, i, random.nextFloat() - 0.5f);
        noise.measure();
        test::check (noise.period == 0.0, "noise has none: " + text (noise.period, 3));
    }
    // copies beside each other still beat: only the grains of one copy are held together
    const auto copies = play (6, 120.0f, 0.1f, 261.6255653, false, 5);
    test::check (std::abs (test::rmsDb (copies, 9600) + 16.2f) < 1.5f, "five copies: " + text (test::rmsDb (copies, 9600)) + " dB");
    std::cout << "  level swings by at most " << text (most, 2) << " dB, harmonics at least " << text (least) << " dB above what is between them, " << text (lo) << " .. " << text (hi) << " dB" << std::endl;
});

static test::Suite sourceSample ("sources: recordings start, loop, turn round and end", []
{
    auto ramp = std::make_shared<SampleData>();                 // tells where it is read: a slow sweep of level on a tone
    ramp->audio.setSize (1, 48000);
    for (int i = 0; i < 48000; ++i) ramp->audio.setSample (0, i, 0.5f * (float) std::sin (2.0 * kPi * 500.0 * i / 48000.0) * (float) i / 48000.0f);
    ramp->measure();

    Rig r (SourceType::sample, 261.6255653);
    r.data.sample = ramp;
    r.b.position = 0.25f;
    r.fixed.end = 0.75f;
    r.start();
    test::check (std::abs (r.voice.getReadPosition() - 0.25f) < 0.001f, "starts where it is told");
    r.play (0.25);
    test::check (std::abs (r.voice.getReadPosition() - 0.5f) < 0.002f, "half way after a quarter of a second: " + text (r.voice.getReadPosition(), 4));
    test::check (! r.voice.isFinished(), "still going");
    r.play (0.249);
    test::check (! r.voice.isFinished(), "still going just before the end");
    r.play (0.01);
    test::check (r.voice.isFinished(), "finished at its end");
    test::check (std::abs (r.left[r.left.size() - 1]) == 0.0f, "silent then");
    test::check (burstDb (r.left, 8000.0, r.fs, 9600, r.left.size()) < -60.0f, "no click at the end: " + text (burstDb (r.left, 8000.0, r.fs, 9600, r.left.size())));
    r.start (2, true);
    r.play (0.01);
    test::check (! r.voice.isFinished(), "a legato note starts it again");

    Rig back (SourceType::sample, 261.6255653);
    back.data.sample = ramp;
    back.fixed.reverse = true;
    back.b.position = 0.2f;
    back.start();
    back.play (0.4);
    test::check (test::rmsDb (back.left, 4800, 9600) > test::rmsDb (back.left, 33600, 38400) + 3.0f, "backwards gets softer");
    test::check (std::abs (back.voice.getReadPosition() - 0.6f) < 0.002f, "backwards from the end: " + text (back.voice.getReadPosition(), 4));
    back.play (0.41);
    test::check (back.voice.isFinished(), "ends at the start point");

    // loops of a sine whose length does not fit: the crossfade hides the seam
    auto tone = makeSample (one, 1.0);
    for (Loop loop : { Loop::forward, Loop::pingPong })
        for (bool reverse : { false, true })
            for (auto [from, to] : { std::pair<float, float> { 0.3f, 0.5123f }, { 0.0f, 0.4567f }, { 0.4f, 1.0f }, { 0.5f, 0.5f } })
            {
                Rig l (SourceType::sample, 261.6255653);
                l.data.sample = tone;
                l.fixed.loop = loop;
                l.fixed.reverse = reverse;
                l.fixed.loopStart = from;
                l.fixed.loopEnd = to;
                l.start();
                l.play (3.0);
                const auto what = juce::String (loop == Loop::forward ? "loop" : "ping-pong") + (reverse ? " backwards " : " ") + text (from, 2) + " .. " + text (to, 2);
                test::check (! l.voice.isFinished(), what + " goes on");
                if (to - from > 0.1f)
                {
                    const float burst = burstDb (l.left, 6000.0, l.fs, 9600, l.left.size());
                    test::check (burst < -66.0f, what + ": " + text (burst) + " dB up high");
                    test::check (test::rmsDb (l.left, 192000) > -15.0f, what + ": level " + text (test::rmsDb (l.left, 192000)));
                }
                const float at = l.voice.getReadPosition();
                test::check (at >= juce::jmin (from, to) - 0.01f && at <= to + 0.02f, what + " stays inside: " + text (at, 3));
            }

    // played higher, what does not fit is taken out before it folds back
    for (double octaves : { 1.0, 2.0 })
        for (double rate : { 48000.0, 96000.0 })
        {
            const double hz = 261.6255653 * std::pow (2.0, octaves);
            Rig u (SourceType::sample, hz, rate);
            u.data.sample = makeSample (saw, 6.0);
            u.start();
            u.play (0.75 * 96000.0 / rate);
            const Analysis a (u.left, rate, 4096);
            const float alias = a.worstBetween (hz, 20000.0);
            test::check (alias < (rate > 50000.0 ? -68.0f : -55.0f), text (octaves, 0) + " octaves up at " + text (rate, 0) + ": alias at " + text (alias) + " dB");
        }
    const Analysis flat = [] { Rig u (SourceType::sample, 261.6255653); u.start(); u.play (0.8); return Analysis (u.left, u.fs, 4096); }();
    test::check (std::abs (dB (flat.at (60 * 261.6255653) / flat.at (261.6255653) * 60.0f)) < 0.5f, "flat to 15.7 kHz: " + text (dB (flat.at (60 * 261.6255653) / flat.at (261.6255653) * 60.0f), 2));
});

static test::Suite sourceTables ("sources: between two frames of a recording", []
{
    // 5 - 1e-9 is 1 - 1e-9 behind frame 4, which is 1 as a float
    float rest = 0.0f;
    for (double way : { 0.0, 0.25, 0.999, 1.0 - 1.0e-7, 1.0 - 1.0e-9, 1.0 })
    {
        const int row = source::rowOf ((float) way, 256, rest);
        test::check (row >= 0 && row <= 255 && rest >= 0.0f && rest <= 1.0f && std::abs ((row + (double) rest) / 256.0 - way) < 1.0e-6, juce::String (way, 9) + ": row " + juce::String (row) + " and " + text (rest, 3));
    }
});

static test::Suite sourceMeasured ("sources: a recording is measured as a whole and along the way", []
{
    // 1 s at 0.5, 1 s 40 dB below it, 1 s of a noise floor at -80 dB; one spike
    auto s = std::make_shared<SampleData>();
    s->audio.setSize (1, 144000);
    juce::Random rng (3);
    for (int i = 0; i < 144000; ++i)
        s->audio.setSample (0, i, i < 96000 ? (i < 48000 ? 0.5f : 0.005f) * (float) std::sin (2.0 * kPi * 261.6255653 * i / 48000.0) : 0.0001f * (2.0f * rng.nextFloat() - 1.0f));
    s->audio.setSample (0, 30000, 0.9f);
    s->measure();
    test::check (std::abs (s->loudness.loudest - 0.3536f) < 0.001f && juce::exactlyEqual (s->loudness.peak, 0.9f), "loudest " + text (s->loudness.loudest, 4) + ", peak " + text (s->loudness.peak, 3));
    const double part = (s->loudness.upTo (90000.0) - s->loudness.upTo (60000.0)) / 30000.0;
    test::check (std::abs (part / (0.5 * 0.005 * 0.005) - 1.0) < 0.01, "the soft part: " + text (10.0 * std::log10 (part)) + " dB");
    test::check (s->loudness.upTo (-5.0) == 0.0 && juce::exactlyEqual (s->loudness.upTo (1.0e9), s->loudness.power.back()), "nothing before it, nothing after it");

    auto grains = [&] (float position)
    {
        Rig r (SourceType::granular, 261.6255653);
        r.data.sample = s;
        r.b.position = position;
        r.b.spray = 0.1f;
        r.start (3);
        r.play (1.0);
        return test::rmsDb (r.left);
    };
    const float loud = grains (0.16f), soft = grains (0.5f), floor = grains (0.85f);
    test::check (std::abs (loud + 16.2f) < 1.5f, "grains of the loud part: " + text (loud));
    test::check (soft > loud - 7.0f && soft < loud - 3.0f, "of the part 40 dB below it: " + text (soft));
    test::check (floor < loud - 34.0f, "the noise floor is not blown up: " + text (floor));

    // turned through all of it several times: what is up high is the tone's own grains, not steps
    Rig still (SourceType::granular, 261.6255653), moving (SourceType::granular, 261.6255653);
    auto fading = std::make_shared<SampleData>();
    fading->audio.setSize (1, 144000);
    for (int i = 0; i < 144000; ++i) fading->audio.setSample (0, i, 0.5f * (float) std::exp (-i / 30000.0) * (float) std::sin (2.0 * kPi * 261.6255653 * i / 48000.0));
    fading->measure();
    for (auto* r : { &still, &moving }) { r->data.sample = fading; r->b.position = 0.1f; r->start (5); r->play (0.1); }
    still.play (2.0);
    moving.play (2.0, [&] (float t) { moving.b.position = 0.5f - 0.4f * std::cos (6.2831853f * 6.0f * t); });
    const float calm = burstDb (still.left, 6000.0, still.fs, 9600, still.left.size()), turned = burstDb (moving.left, 6000.0, moving.fs, 9600, moving.left.size());
    test::check (turned < juce::jmax (-60.0f, calm + 6.0f), "the position moves: " + text (turned) + " dB up high, " + text (calm) + " at rest");
    test::check (std::abs (test::rmsDb (moving.left, 19200) - test::rmsDb (still.left, 19200)) < 2.0f, "and as loud: " + text (test::rmsDb (moving.left, 19200)) + " / " + text (test::rmsDb (still.left, 19200)));
    std::cout << "  grains of a loud part " << text (loud) << ", 40 dB below it " << text (soft) << ", of the noise floor " << text (floor) << " dB; moving " << text (turned) << " dB above 6 kHz, still " << text (calm) << std::endl;

    // struck: loud for a moment, soft after it. The peak decides, not the rms
    auto struck = std::make_shared<SampleData>();
    struck->audio.setSize (1, 48000);
    for (int i = 0; i < 48000; ++i) struck->audio.setSample (0, i, 0.02f * (float) (std::exp (-i / 60.0) * 49.0 + std::exp (-i / 20000.0)) * (float) std::sin (2.0 * kPi * 261.6255653 * i / 48000.0));
    struck->measure();
    Rig hit (SourceType::sample, 261.6255653);
    hit.data.sample = struck;
    hit.start();
    hit.play (0.5);
    test::check (test::peak (hit.left) < 0.7f, "something struck peaks at " + text (dB (test::peak (hit.left))) + " dBFS");
});

static test::Suite sourceUnison ("sources: copies", []
{
    auto peakBetween = [] (float a, float b, float c) { const float x = std::log (a), y = std::log (b), z = std::log (c); return 0.5 * (double) ((x - z) / (x - 2.0f * y + z)); };     // -0.5..0.5 bins
    // detune 100 % = a semitone to each side, square law; no two beats alike
    for (auto [detune, wanted] : { std::pair<float, double> { 1.0f, 100.0 }, { 0.5f, 25.0 } })
    {
        Rig r (SourceType::wavetable, 1000.0);
        r.fixed.unison = 7;
        r.b.detune = detune;
        r.b.blend = 0.75f;
        r.start();
        r.play (0.75);
        Sound mono (r.left.size());
        for (size_t i = 0; i < mono.size(); ++i) mono[i] = r.left[i] + r.right[i];
        const Analysis a (mono, r.fs, 4096);
        std::vector<double> found;
        for (int k = (int) (900.0 / a.hzPerBin()); k < (int) (1100.0 / a.hzPerBin()); ++k)
            if (a.bins[(size_t) k] > 0.02f && a.bins[(size_t) k] >= a.bins[(size_t) k - 1] && a.bins[(size_t) k] > a.bins[(size_t) k + 1]) found.push_back ((k + peakBetween (a.bins[(size_t) k - 1], a.bins[(size_t) k], a.bins[(size_t) k + 1])) * a.hzPerBin());
        test::check (! found.empty() && std::abs (juce::jmax (cents (found.back(), 1000.0), -cents (found.front(), 1000.0)) - wanted) < 0.5 && juce::jmin (cents (found.back(), 1000.0), -cents (found.front(), 1000.0)) > 0.9 * wanted,
                     "detune " + text (detune) + ": from " + text (found.empty() ? 0.0 : cents (found.front(), 1000.0)) + " to " + text (found.empty() ? 0.0 : cents (found.back(), 1000.0)) + " cents");
        if (detune > 0.9f)
        {
            test::check (found.size() == 7, "seven lines: " + juce::String ((int) found.size()));
            float closest = 1000.0f;
            for (size_t i = 2; i < found.size(); ++i) for (size_t j = 1; j < i; ++j) closest = juce::jmin (closest, (float) std::abs ((found[i] - found[i - 1]) - (found[j] - found[j - 1])));
            test::check (closest > 0.15f, "no two gaps alike: " + text (closest, 2) + " Hz");
        }
    }
    // the balance: only the middle at 0, more sides at 1; both channels alike
    auto middle = [] (float blend)
    {
        Rig r (SourceType::wavetable, 1000.0);
        r.fixed.unison = 5;
        r.b.detune = 1.0f;
        r.b.blend = blend;
        r.start();
        r.play (0.75);
        const Analysis a (r.left, r.fs, 4096);
        test::check (std::abs (test::rmsDb (r.left) - test::rmsDb (r.right)) < 0.6f, "left and right alike at " + text (blend, 2) + ": " + text (test::rmsDb (r.left) - test::rmsDb (r.right), 2));
        double near = 0.0, all = 0.0;
        for (int k = (int) (900.0 / a.hzPerBin()); k < (int) (1100.0 / a.hzPerBin()); ++k) { const double p = juce::square ((double) a.bins[(size_t) k]); all += p; if (std::abs (cents (k * a.hzPerBin(), 1000.0)) < 14.0) near += p; }
        return near / all;
    };
    test::check (middle (0.0f) > 0.999, "blend 0: only the middle");
    test::check (std::abs (middle (0.75f) - 0.2) < 0.06, "blend 75 %: a fifth is the middle: " + text (middle (0.75f), 3));
    test::check (middle (1.0f) < 0.12, "blend 100 %: hardly any middle: " + text (middle (1.0f), 3));
    // notes differ, the same seed does not
    auto note = [] (std::uint32_t seed) { Rig r; r.fixed.unison = 4; r.start (seed); return r.play (0.02).left; };
    test::check (difference (note (1), note (1)) < -150.0f && difference (note (1), note (2)) > -10.0f, "the seed decides the phases");
    // legato keeps the phases
    Rig l;
    l.start (1);
    l.play (0.05);
    l.start (2, true);
    l.play (0.05);
    test::check (burstDb (l.left, 5000.0, l.fs, 4000, 6000) < -80.0f, "legato goes on without a seam");
});

static test::Suite sourceWander ("sources: copies wander, each by itself, and only with drift", []
{
    using namespace source;
    constexpr double fs = 96000.0;
    constexpr int kChunkNow = 64, steps = (int) (60.0 * fs) / kChunkNow, copies = 7;
    auto walk = [&] (std::uint32_t seed, float drift, float detune, int chunk)
    {
        Wander w;
        w.prepare (fs);
        w.start (seed);
        Unison u;
        u.arrange (copies);
        std::vector<std::array<float, 3 * copies>> path;
        for (int i = 0; i < steps * kChunkNow / chunk; ++i)
        {
            w.advance (chunk, copies);
            u.stray (w, drift, detune);
            if ((i + 1) * chunk % (kChunkNow * 8) != 0) continue;
            auto& p = path.emplace_back();
            for (size_t k = 0; k < copies; ++k) { p[k] = 1200.0f * u.strayed[k]; p[copies + k] = dB (std::sqrt (u.strayLeft[k] * u.strayRight[k])); p[2 * copies + k] = dB (u.strayRight[k] / u.strayLeft[k]); }
        }
        return path;
    };
    auto rms = [] (const auto& p, size_t k) { double s = 0.0; for (auto& x : p) s += (double) x[k] * x[k]; return std::sqrt (s / (double) p.size()); };
    auto alike = [&] (const auto& p, size_t j, const auto& q, size_t k) { double s = 0.0; for (size_t i = 0; i < p.size(); ++i) s += (double) p[i][j] * q[i][k]; return s / (double) p.size() / (rms (p, j) * rms (q, k)); };

    const auto a = walk (1, 0.5f, 0.35f, kChunkNow), b = walk (2, 0.5f, 0.35f, kChunkNow), loose = walk (1, 1.0f, 1.0f, kChunkNow), close = walk (1, 0.5f, 0.05f, kChunkNow);
    double pitch = 0.0, level = 0.0, side = 0.0, wide = 0.0, narrow = 0.0, most = 0.0, quickest = 0.0;
    for (size_t k = 0; k < copies; ++k)
    {
        pitch += rms (a, k) / copies; level += rms (a, copies + k) / copies; side += rms (a, 2 * copies + k) / copies; wide += rms (loose, k) / copies; narrow += rms (close, k) / copies;
        for (size_t j = 0; j < k; ++j) most = juce::jmax (most, std::abs (alike (a, j, a, k)));
        most = juce::jmax (most, std::abs (alike (a, k, b, k)), std::abs (alike (a, k, a, copies + k)));
        for (size_t i = 1; i < loose.size(); ++i) quickest = juce::jmax (quickest, (double) std::abs (loose[i][k] - loose[i - 1][k]) * fs / (8.0 * kChunkNow));
    }
    std::cout << "  at drift 50 %, detune 35 %: " << text (pitch, 2) << " cents, " << text (level, 2) << " dB, " << text (side, 2) << " dB to a side (rms); full: " << text (wide, 2) << " cents, at most " << text (quickest, 1) << " cents a second" << std::endl;
    test::check (pitch > 0.7 && pitch < 2.0 && wide > pitch && wide < 4.5, "a cent or two: " + text (pitch, 2) + ", all the way " + text (wide, 2));
    test::check (narrow > 0.0 && narrow < 0.15, "copies that are close together stay close: " + text (narrow, 3) + " cents");
    test::check (level > 0.1 && level < 0.8 && side > 0.2 && side < 2.0, "a little in level and place: " + text (level, 2) + ", " + text (side, 2) + " dB");
    test::check (most < 0.45, "no two go together: " + text (most, 2));
    test::check (quickest < 60.0, "slowly: " + text (quickest, 1) + " cents a second");
    bool still = true;
    auto atRest = [&] (const auto& path) { for (auto& p : path) for (float x : p) still = still && x == 0.0f; };
    atRest (walk (1, 0.0f, 1.0f, kChunkNow));
    atRest (walk (1, 1.0f, 0.0f, kChunkNow));
    test::check (still, "exactly in place without drift or without detune");
    const auto fine = walk (1, 0.5f, 0.35f, 16);
    double apart = 0.0;
    for (size_t i = 0; i < a.size(); ++i) for (size_t k = 0; k < copies; ++k) apart = juce::jmax (apart, (double) std::abs (a[i][k] - fine[i][k]));
    test::check (apart < 1.0e-3, "the same whatever the size of the chunks: " + text (apart, 5) + " cents");

    // as it is heard: the upper of two copies, second by second
    for (int t = 0; t < 4; ++t)
        for (float drift : { 0.0f, 0.5f })
        {
            if (kTypes[t] == SourceType::granular) continue;        // every grain has a pitch of its own
            Rig r (kTypes[t], 1000.0);
            r.data = { shapes(), makeSpectrum (one), makeSample (one, 40.0, 24000.0) };
            r.fixed.unison = 2;
            r.b.detune = 0.5f;
            r.b.drift = drift;
            r.chunk = 128;
            r.start (5);
            r.play (8.0);
            const double hz = 1000.0 * std::exp2 (0.25 / 12.0);
            double lo = 1.0e9, hi = -1.0e9;
            for (int k = 0; k < 7; ++k)
            {
                const auto from = r.left.begin() + (std::ptrdiff_t) ((0.5 + k) * r.fs);
                const double off = cents (measureHz (Sound (from, from + (std::ptrdiff_t) (0.5 * r.fs)), hz, r.fs), hz);
                lo = juce::jmin (lo, off);
                hi = juce::jmax (hi, off);
            }
            const auto what = juce::String (kTypeNames[t]) + ", drift " + text (drift) + ": the upper copy is " + text (lo, 2) + " .. " + text (hi, 2) + " cents from its place";
            if (drift > 0.0f) test::check (hi - lo > 1.0 && hi < 5.0 && lo > -5.0, what); else test::check (hi - lo < 0.1 && std::abs (hi) < 0.1, what);
        }
});

static test::Suite sourceSub ("sources: the sub", []
{
    const std::pair<SubShape, const char*> shapes4[] = { { SubShape::sine, "sine" }, { SubShape::triangle, "triangle" }, { SubShape::saw, "saw" }, { SubShape::square, "square" } };
    float worst = -200.0f;
    for (auto [shape, name] : shapes4)
        for (double rate : { 48000.0, 96000.0 })
            for (double hz : { 27.5, 110.7, 523.9, 1501.3 })
            {
                SubVoice sub;
                sub.prepare (rate);
                sub.start (false);
                Sound x (70000);
                for (size_t i = 0; i < x.size(); i += 32) sub.render (shape, hz, x.data() + i, (int) juce::jmin ((size_t) 32, x.size() - i));
                const auto what = juce::String (name) + " " + text (hz) + " Hz at " + text (rate, 0);
                test::check (std::abs (test::rmsDb (x) + 12.0f) < (hz < rate / 200.0 ? 0.15f : 0.6f), what + ": " + text (test::rmsDb (x), 2) + " dB");
                test::check (std::abs (cents (measureHz (x, hz, rate), hz)) < 0.05, what + " is in tune");
                const float alias = Analysis (x, rate, 2048).worstBetween (hz, juce::jmin (20000.0, 0.21 * rate));
                worst = juce::jmax (worst, alias);
                test::check (alias < (rate > 50000.0 ? -75.0f : -65.0f), what + ": alias at " + text (alias));
            }
    std::cout << "  loudest alias: " << text (worst) << " dB" << std::endl;
    // from one shape to another, and a jump of the pitch, without a click
    SubVoice sub;
    sub.prepare (96000.0);
    sub.start (false);
    Sound x (9600);
    for (size_t i = 0; i < x.size(); i += 32) sub.render (i < 4000 ? SubShape::sine : i < 7000 ? SubShape::triangle : SubShape::sine, i < 5000 ? 60.0 : 120.0, x.data() + i, 32);
    test::check (burstDb (x, 6000.0, 96000.0, 2000, x.size()) < -60.0f, "changes are smooth: " + text (burstDb (x, 6000.0, 96000.0, 2000, x.size())));
    for (double hz : { 0.0, 1.0e6, -5.0 }) { sub.render (SubShape::square, hz, x.data(), 128); test::check (test::allFinite (x) && test::peak (x) < 2.0f, "survives " + text (hz) + " Hz"); }
});

static test::Suite sourcePictures ("sources: the drawn cycle is what sounds", []
{
    for (auto [w, amount] : { std::pair<Warp, float> { Warp::off, 0.0f }, { Warp::bend, 0.4f }, { Warp::sync, 0.3f }, { Warp::squeeze, 0.5f }, { Warp::fold, 0.6f }, { Warp::drive, 0.7f } })
    {
        constexpr int n = 2049;
        std::vector<float> drawn ((size_t) n);
        drawCycle (*shapes(), 0.33f, w, amount, Warp::mirror, 0.25f, drawn.data(), n);
        const float top = test::peak (drawn);
        test::check (test::allFinite (drawn) && top <= 1.0f && top > 0.4f, "a picture of -1..1: " + text (top, 2));
        const double hz = 96000.0 / 512.0;                      // a whole number of samples per cycle
        Rig r (SourceType::wavetable, hz);
        r.fixed.randomPhase = 0.0f;
        r.b.position = 0.33f;
        r.warp (w, amount);
        r.fixed.warp2 = Warp::mirror;
        r.b.warp2 = 0.25f;
        r.start();
        r.play (0.1);
        double xy = 0.0, xx = 0.0, yy = 0.0;
        for (size_t i = 0; i < 512; ++i) { const double a = drawn[4 * i], b = r.left[5120 + i]; xy += a * b; xx += a * a; yy += b * b; }
        test::check (xy / std::sqrt (xx * yy) > 0.985, "warp " + juce::String ((int) w) + ": picture and sound agree by " + text (xy / std::sqrt (xx * yy), 4));
    }
    float few[3];
    drawCycle (*shapes(), 0.5f, Warp::highCut, 0.6f, Warp::crush, 0.5f, few, 3);
    test::check (std::isfinite (few[0]) && std::isfinite (few[2]), "three points");
});

static test::Suite sourceStorm ("sources: survive anything, without allocating", []
{
    juce::Random rng (11);
    SourceData full { shapes(), makeSpectrum (saw, 0.3f), makeSample (saw, 0.5) }, tiny { makeTable ([] (int, float p) { return p; }, 1), makeSpectrum (one), makeSample (one, 0.0005) }, empty;
    auto monoSample = std::make_shared<SampleData>();
    monoSample->audio.setSize (1, 1);
    monoSample->audio.clear();
    monoSample->measure();
    SourceData odd { nullptr, std::make_shared<Spectrum>(), monoSample };
    const SourceData* const contents[] = { &full, &tiny, &empty, &odd, nullptr };
    std::vector<float> l (kMaxChunk), r (kMaxChunk), carrier (kMaxChunk);
    float loudest = 0.0f;
    int allocations = 0;
    bool finite = true;
    for (double rate : { 44100.0, 96000.0, 192000.0, 768000.0 })
    {
        SourceVoice voice;
        SubVoice sub;
        voice.prepare (rate);
        sub.prepare (rate);
        Settings::Source fixed;
        SourceBlock b;
        b.fixed = &fixed;
        b.data = &full;
        test::startCounting();
        for (int k = 0; k < 6000; ++k)
        {
            if (k % 5 == 0)
            {
                auto unit = [&] { const float x = rng.nextFloat(); return x < 0.1f ? 0.0f : x > 0.9f ? 1.0f : rng.nextFloat(); };
                b.hz = 8.0 * std::pow (2.0, 11.0 * rng.nextDouble());
                b.position = unit(); b.detune = unit(); b.blend = unit(); b.phase = unit(); b.spray = unit(); b.warp1 = unit(); b.warp2 = unit();
                b.sizeMs = 5.0f + 495.0f * unit();
            }
            if (rng.nextInt (12) == 0)
            {
                fixed.unison = 1 + rng.nextInt (16); fixed.grains = 1 + rng.nextInt (32); fixed.root = rng.nextInt (128); fixed.randomPhase = rng.nextFloat();
                fixed.end = rng.nextFloat(); fixed.loopStart = rng.nextFloat(); fixed.loopEnd = rng.nextFloat(); fixed.loop = (Loop) rng.nextInt (3);
                fixed.reverse = rng.nextBool(); fixed.warp1 = (Warp) rng.nextInt ((int) Warp::count); fixed.warp2 = (Warp) rng.nextInt ((int) Warp::count);
            }
            if (rng.nextInt (30) == 0) b.type = (SourceType) rng.nextInt (4);
            if (rng.nextInt (30) == 0) b.data = contents[rng.nextInt (5)];
            if (rng.nextInt (40) == 0) voice.start (b, (std::uint32_t) rng.nextInt(), rng.nextBool());
            for (auto& x : carrier) x = 2.0f * rng.nextFloat() - 1.0f;
            b.carrier1 = rng.nextInt (4) == 0 ? nullptr : carrier.data();
            b.carrier2 = rng.nextInt (4) == 0 ? nullptr : carrier.data();
            const int n = rng.nextInt (6) == 0 ? 1 : 1 + rng.nextInt (kMaxChunk);
            voice.render (b, l.data(), r.data(), n);
            for (int i = 0; i < n; ++i) { finite = finite && std::isfinite (l[(size_t) i]) && std::isfinite (r[(size_t) i]); loudest = juce::jmax (loudest, std::abs (l[(size_t) i]), std::abs (r[(size_t) i])); }
            voice.isFinished();
            float places[8], loudness[8];
            voice.getGrains (places, loudness, 8);
            finite = finite && std::isfinite (voice.getReadPosition());
            sub.render ((SubShape) rng.nextInt (4), b.hz, l.data(), n);
            for (int i = 0; i < n; ++i) finite = finite && std::isfinite (l[(size_t) i]) && std::abs (l[(size_t) i]) < 2.0f;
            if (! finite) break;
        }
        allocations += test::stopCounting();
    }
    test::check (finite, "always finite");
    test::check (allocations == 0, juce::String (allocations) + " allocations");
    test::check (loudest < 8.0f, "never louder than " + text (loudest, 2));
});

static test::Suite sourceCost ("sources: what they cost", []
{
    // printed, and only checked against several times the usual figure: other things run on this machine too
    struct Case { const char* name; SourceType type; int unison; Warp warp; bool move; double most; float drift = 0.0f; };
    const Case cases[] = { { "wavetable", SourceType::wavetable, 1, Warp::off, false, 30 }, { "wavetable, 5 copies", SourceType::wavetable, 5, Warp::off, false, 60 }, { "wavetable, 5 copies, position moving", SourceType::wavetable, 5, Warp::off, true, 200 },
                           { "wavetable, 5 copies, sync moving", SourceType::wavetable, 5, Warp::sync, true, 500 }, { "wavetable, 16 copies", SourceType::wavetable, 16, Warp::off, false, 150 }, { "wavetable, 16 copies that wander", SourceType::wavetable, 16, Warp::off, false, 160, 0.3f },
                           { "spectral", SourceType::spectral, 1, Warp::off, false, 100 }, { "spectral, 5 copies", SourceType::spectral, 5, Warp::off, false, 200 }, { "spectral, 5 copies, with drift", SourceType::spectral, 5, Warp::off, false, 220, 0.3f }, { "granular, 12 grains", SourceType::granular, 1, Warp::off, false, 200 },
                           { "granular, 60 grains", SourceType::granular, 5, Warp::off, false, 900 }, { "sample", SourceType::sample, 1, Warp::off, false, 60 }, { "sample, 5 copies", SourceType::sample, 5, Warp::off, false, 300 } };
    for (auto& c : cases)
    {
        double best = 1.0e9;
        for (int go = 0; go < 4; ++go)
        {
            Rig r (c.type, 220.0);
            r.data.sample = makeSample (one, 2.0);
            r.fixed.unison = c.unison;
            r.b.position = 0.4f;
            r.b.drift = c.drift;
            r.warp (c.warp, 0.3f);
            r.start();
            r.play (0.02);
            r.left.reserve (100000);
            r.right.reserve (100000);
            const double t0 = test::threadMs();
            if (c.move) r.play (0.2, [&] (float x) { r.b.position = x; r.b.warp1 = x; }); else r.play (0.2);
            best = juce::jmin (best, (test::threadMs() - t0) * 1.0e6 / (0.2 * r.fs));
        }
        std::cout << "  " << c.name << ": " << text (best) << " ns per sample at 96 kHz = " << text (best * 96000.0 * 1.0e-7, 2) << " % of a core" << std::endl;
        test::check (best < c.most, juce::String (c.name) + " costs " + text (best) + " ns");
    }
});
