#include "Harness.h"
#include "Library.h"
#include "dsp/SourceParts.h"
#include <st_shell/testing/st_test_app.h>
#include <thread>

using namespace stsynth;

namespace
{
constexpr double kTau = juce::MathConstants<double>::twoPi;

/** Levels (dB, strongest = 0) of the harmonics 1..count of a cycle. */
std::vector<float> harmonicsOf (const float* cycle, int count)
{
    st::dsp::RealFft fft (11);
    std::vector<float> re (1024), im (1024);
    fft.forward (cycle, re.data(), im.data());
    std::vector<float> d;
    float top = 1.0e-9f;
    for (int k = 1; k <= count; ++k) { d.push_back (std::hypot (re[(size_t) k], im[(size_t) k])); top = juce::jmax (top, d.back()); }
    for (auto& v : d) v = juce::Decibels::gainToDecibels (v / top, -120.0f);
    return d;
}
float likeness (const float* a, const float* b, int n)
{
    double ab = 0, aa = 1.0e-12, bb = 1.0e-12;
    for (int i = 0; i < n; ++i) { ab += (double) a[i] * b[i]; aa += (double) a[i] * a[i]; bb += (double) b[i] * b[i]; }
    return (float) (ab / std::sqrt (aa * bb));
}
/** Level (dB) half way between two frames of equal loudness. */
float between (const Wavetable& t, int f)
{
    const float *a = t.cycle (f, 0), *b = t.cycle (f + 1, 0);
    double sum = 0.0;
    for (int i = 0; i < Wavetable::kSize; ++i) sum += juce::square (0.5 * (a[i] / t.rms[(size_t) f] + b[i] / t.rms[(size_t) f + 1]));
    return (float) (10.0 * std::log10 (sum / Wavetable::kSize + 1.0e-12));
}
/** How far the middle of what sounds around hz is from it, in cents. */
double centsFrom (const std::vector<float>& x, double hz, double fs)
{
    double sum = 0.0, power = 0.0;
    for (double cents = -40.0; cents <= 40.0; cents += 1.0)
    {
        const double p = std::pow (10.0, 0.1 * test::toneDb (x, hz * std::exp2 (cents / 1200.0), fs));
        sum += p * cents;
        power += p;
    }
    return sum / power;
}
juce::AudioBuffer<float> mono (const std::vector<float>& x) { juce::AudioBuffer<float> b (1, (int) x.size()); if (! x.empty()) b.copyFrom (0, 0, x.data(), (int) x.size()); return b; }
/** A voice for tests: harmonics k at level (k, seconds) of a fundamental hz (seconds). */
template <typename Hz, typename Level> std::vector<float> tone (double fs, double seconds, int harmonics, Hz&& hz, Level&& level)
{
    std::vector<float> x ((size_t) (seconds * fs));
    double phase = 0.0;
    for (size_t i = 0; i < x.size(); ++i)
    {
        const double s = (double) i / fs, f = hz (s);
        phase += kTau * f / fs;
        double v = 0.0;
        for (int k = 1; k <= harmonics && k * f < 0.48 * fs; ++k) v += level (k, s) * std::sin (k * phase + 0.7 * k);
        x[i] = (float) (0.2 * v);
    }
    return x;
}
struct Folder
{
    juce::File dir = juce::File::createTempFile ("content");
    Folder() { dir.createDirectory(); }
    ~Folder() { dir.deleteRecursively(); }
    juce::File write (const juce::String& name, const juce::AudioBuffer<float>& b, double fs)
    {
        const auto f = dir.getChildFile (name);
        std::unique_ptr<juce::AudioFormat> format;
        if (name.endsWith (".aif")) format = std::make_unique<juce::AiffAudioFormat>();
        else if (name.endsWith (".flac")) format = std::make_unique<juce::FlacAudioFormat>();
        else format = std::make_unique<juce::WavAudioFormat>();
        f.deleteFile();
        std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::FileOutputStream> (f);
        if (auto w = format->createWriterFor (stream, juce::AudioFormatWriterOptions().withSampleRate (fs).withNumChannels (b.getNumChannels()).withBitsPerSample (24)))
            w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
        return f;
    }
};
bool pumpUntil (const std::function<bool()>& done, double seconds = 5.0)
{
    const auto end = juce::Time::getMillisecondCounterHiRes() + 1000.0 * seconds;
    while (! done()) { if (juce::Time::getMillisecondCounterHiRes() > end) return false; st::pumpMessages (0.01); }
    return true;
}
struct Counter : juce::ChangeListener { int n = 0; void changeListenerCallback (juce::ChangeBroadcaster*) override { ++n; } };
}

//==============================================================================
static test::Suite factoryTables ("content: factory tables", []
{
    const auto names = factory::tableNames();
    test::check (names.size() >= 20 && names[0] == "Basic Shapes" && names.contains ("Vowel Fold"), "at least 20 tables, Basic Shapes first");
    std::vector<std::vector<float>> colours;
    double slowest = 0.0, most = 0.0;                           // ms and millions of instructions of the table that takes longest to make
    for (auto& name : names)
    {
        const double done = test::millionInstructions(), ms = test::threadMs();
        const auto t = factory::table (name);
        slowest = juce::jmax (slowest, test::threadMs() - ms);
        most = juce::jmax (most, test::millionInstructions() - done);
        test::check (t != nullptr && t->name == name && t->numFrames >= 32 && t->numFrames <= 64, name + ": 32..64 frames");
        test::check (t == factory::table (name), name + ": made once");
        bool sound = true;
        float worstLike = 1.0f, worstStep = 0.0f, worstMid = 0.0f;
        for (int f = 0; f < t->numFrames; ++f)
        {
            const float* c = t->cycle (f, 0);
            float peak = 0.0f;
            double dc = 0.0;
            for (int i = 0; i < Wavetable::kSize; ++i) { sound = sound && std::isfinite (c[i]); peak = juce::jmax (peak, std::abs (c[i])); dc += c[i]; }
            sound = sound && std::abs (peak - 1.0f) < 0.001f && std::abs (dc / Wavetable::kSize) < 0.0005 && t->rms[(size_t) f] > 0.1f;
            if (f + 1 == t->numFrames) break;
            worstLike = juce::jmin (worstLike, likeness (c, t->cycle (f + 1, 0), Wavetable::kSize));
            worstStep = juce::jmax (worstStep, std::abs (juce::Decibels::gainToDecibels (t->rms[(size_t) f + 1] / t->rms[(size_t) f])));
            worstMid = juce::jmin (worstMid, between (*t, f));
        }
        test::check (sound, name + ": peak 1, no DC, no spikes");
        test::check (worstLike > 0.8f, name + ": neighbours are alike, " + juce::String (worstLike, 3));
        test::check (worstStep < 1.5f, name + ": level steps " + juce::String (worstStep, 2) + " dB");
        test::check (worstMid > -0.5f, name + ": half way between frames it drops " + juce::String (worstMid, 2) + " dB");

        std::vector<float> colour;
        for (int at = 0; at < 4; ++at) for (float d : harmonicsOf (t->cycle (at * (t->numFrames - 1) / 3, 0), 40)) colour.push_back (juce::jmax (-50.0f, d));
        for (size_t o = 0; o < colours.size(); ++o)
        {
            float apart = 0.0f;
            for (size_t i = 0; i < colour.size(); ++i) apart += std::abs (colour[i] - colours[o][i]) / (float) colour.size();
            test::check (apart > 3.0f, name + " and " + names[(int) o] + " differ by " + juce::String (apart, 1) + " dB");
        }
        colours.push_back (colour);
    }
    std::cout << "  the slowest table takes " << juce::String (slowest, 1) << " ms, " << juce::String (most, 1) << " million instructions" << std::endl;
    test::check (test::isCheap (slowest, most, 60.0, 350.0), "the slowest table takes " + juce::String (slowest, 1) + " ms, " + juce::String (most, 1) + " million instructions");
    test::check (factory::table ("no such thing") == factory::table (names[0]), "an unknown name gives the first");

    // the first table is what it says
    const auto t = factory::table ("Basic Shapes");
    const auto sine = harmonicsOf (t->cycle (0, 0), 8), triangle = harmonicsOf (t->cycle (21, 0), 8), saw = harmonicsOf (t->cycle (42, 0), 8), square = harmonicsOf (t->cycle (63, 0), 8);
    test::check (sine[1] < -90.0f && sine[2] < -90.0f, "sine");
    test::check (std::abs (triangle[2] + 19.1f) < 0.3f && triangle[1] < -60.0f, "triangle");
    test::check (std::abs (saw[1] + 6.02f) < 0.1f && std::abs (saw[7] + 18.06f) < 0.1f, "saw");
    test::check (std::abs (square[2] + 9.54f) < 0.1f && square[1] < -60.0f, "square");
});

static test::Suite leaningSine ("content: Leaning Sine begins at zero", []
{
    // with Random at 0 every note begins with the first sample of the cycle
    const auto t = factory::table ("Leaning Sine");
    float most = 0.0f;
    bool rises = true;
    for (int f = 0; f < t->numFrames; ++f) { const float* c = t->cycle (f, 0); most = juce::jmax (most, std::abs (c[0])); rises = rises && c[8] > c[0]; }
    test::check (most < 0.03f && rises, "first sample at most " + juce::String (most, 3) + ", then up");
});

static test::Suite factorySpectra ("content: factory spectra", []
{
    const auto names = factory::spectrumNames();
    test::check (names.size() >= 12 && names[0] == "Glass Choir", "at least 12 spectra, Glass Choir first");
    for (auto& name : names)
    {
        const auto s = factory::spectrum (name);
        test::check (s->numFrames >= 32 && s->numFrames <= 128 && s->magnitude.size() == (size_t) (s->numFrames * Spectrum::kPartials) && s->noise.size() == s->magnitude.size(), name + ": size");
        bool sound = true;
        float worst = 1.0f, moved = 1.0f;
        for (int f = 0; f < s->numFrames; ++f)
        {
            double power = 0.0;
            for (int k = 0; k < Spectrum::kPartials; ++k)
            {
                const float m = s->frame (f)[k], b = s->breath (f)[k];
                sound = sound && std::isfinite (m) && m >= 0.0f && std::isfinite (b) && b >= 0.0f && b <= 1.0f;
                power += (double) m * m;
            }
            sound = sound && std::abs (power - 1.0) < 0.001;
            if (f > 0) worst = juce::jmin (worst, likeness (s->frame (f - 1), s->frame (f), Spectrum::kPartials));
            moved = juce::jmin (moved, likeness (s->frame (0), s->frame (f), Spectrum::kPartials));
        }
        test::check (sound, name + ": power 1, breath 0..1");
        test::check (worst > 0.93f, name + ": evolves smoothly, " + juce::String (worst, 3));
        test::check (moved < 0.985f, name + ": evolves at all, " + juce::String (moved, 3));
    }
});

static test::Suite factorySamples ("content: factory samples", []
{
    const auto names = factory::sampleNames();
    test::check (names.size() >= 12 && names[0] == "Felt Room" && names.contains ("Dust"), "at least 12 samples, Felt Room first");
    const juce::StringArray tuned { "Felt Room", "Tape Strings", "Night Flute", "Nylon Garden", "Thumb Piano", "Deep Current", "Amber Keys", "Temple Bells", "Singing Bowl" };
    double slowest = 0.0;
    for (auto& name : names)
    {
        const double ms = test::threadMs();
        const auto s = factory::sample (name);
        slowest = juce::jmax (slowest, test::threadMs() - ms);
        const int n = s->length();
        test::check (s->audio.getNumChannels() == 2 && juce::exactlyEqual (s->sampleRate, 48000.0) && n >= 96000 && n <= 288000 && s->name == name, name + ": stereo, 48 kHz, 2..6 s");
        std::vector<float> l (s->audio.getReadPointer (0), s->audio.getReadPointer (0) + n), r (s->audio.getReadPointer (1), s->audio.getReadPointer (1) + n), side;
        for (size_t i = 0; i < l.size(); ++i) side.push_back (l[i] - r[i]);
        test::check (test::allFinite (l) && test::allFinite (r), name + ": finite");
        const float peak = juce::Decibels::gainToDecibels (juce::jmax (test::peak (l), test::peak (r)));
        test::check (std::abs (peak + 3.0f) < 0.1f, name + ": peak " + juce::String (peak, 2) + " dB");
        test::check (test::rmsDb (l) > -28.0f, name + ": rms " + juce::String (test::rmsDb (l), 1) + " dB");
        const double dc = std::accumulate (l.begin(), l.end(), 0.0) / n;
        test::check (std::abs (dc) < 1.0e-4, name + ": DC " + juce::String (dc, 6));
        test::check (std::abs (l.front()) < 0.001f && std::abs (l.back()) < 0.001f && test::rmsDb (l, l.size() - 64) < -50.0f, name + ": ends in silence");
        test::check (test::rmsDb (side) > test::rmsDb (l) - 25.0f, name + ": is wide");
        if (tuned.contains (name))
        {
            const double hz = 440.0 * std::exp2 ((s->root - 69) / 12.0), cents = centsFrom (l, hz, 48000.0);
            test::check (std::abs (cents) < 4.0, name + ": " + juce::String (cents, 1) + " cents from its root");
        }
    }
    test::check (slowest < 250.0, "the slowest sample takes " + juce::String (slowest, 0) + " ms");
});

static test::Suite factoryTop ("content: nothing that is built in hisses", []
{
    // 6..16 kHz against 200 Hz..3 kHz, played at the A below middle C as the oscillators do it. Half of a sound may open up, not all of it.
    constexpr double hz = 220.0;
    auto against = [] (const std::function<double (double)>& power, double step)
    {
        double high = 1.0e-20, low = 1.0e-20;
        for (double f = step; f < 16000.0; f += step) (f >= 6000.0 ? high : low) += f >= 6000.0 || (f >= 200.0 && f <= 3000.0) ? power (f) : 0.0;
        return 10.0 * std::log10 (high / low);
    };
    auto middle = [] (std::vector<double> v) { std::sort (v.begin(), v.end()); return v[v.size() / 2]; };
    double table = -200.0, spectrum = -200.0, recording = -200.0;
    for (auto& name : factory::tableNames())
    {
        const auto t = factory::table (name);
        std::vector<double> all;
        for (int f = 0; f < t->numFrames; ++f)
        {
            const auto h = harmonicsOf (t->cycle (f, 0), 80);
            all.push_back (against ([&] (double at) { return juce::square (std::pow (10.0, 0.05 * h[(size_t) std::lround (at / hz) - 1]) * source::topOf ((float) at)); }, hz));
        }
        const double x = middle (all);
        table = juce::jmax (table, x);
        test::check (x < -18.0, name + ": " + juce::String (x, 1) + " dB");
    }
    for (auto& name : factory::spectrumNames())
    {
        const auto s = factory::spectrum (name);
        std::vector<double> all;
        for (int f = 0; f < s->numFrames; ++f) all.push_back (against ([&] (double at) { return juce::square ((double) s->frame (f)[(size_t) std::lround (at / hz) - 1] * source::topOf ((float) at)); }, hz));
        const double x = middle (all);
        spectrum = juce::jmax (spectrum, x);
        test::check (x < -15.0, name + ": " + juce::String (x, 1) + " dB");
    }
    constexpr int size = 4096;
    st::dsp::RealFft fft (12);
    for (auto& name : factory::sampleNames())
    {
        const auto s = factory::sample (name);
        std::vector<float> x ((size_t) size), re ((size_t) size / 2), im (re.size());
        std::vector<double> power (re.size(), 0.0);
        for (int from = 0; from + size <= s->length(); from += size / 2)
            for (int c = 0; c < 2; ++c)
            {
                for (int i = 0; i < size; ++i) x[(size_t) i] = s->audio.getSample (c, from + i) * (float) (0.5 - 0.5 * std::cos (kTau * i / size));
                fft.forward (x.data(), re.data(), im.data());
                for (size_t k = 1; k < re.size(); ++k) power[k] += (double) re[k] * re[k] + (double) im[k] * im[k];
            }
        const double step = s->sampleRate / size, y = against ([&] (double at) { return power[(size_t) std::lround (at / step)]; }, step);
        recording = juce::jmax (recording, y);
        test::check (y < -14.0, name + ": " + juce::String (y, 1) + " dB");
    }
    std::cout << "  the brightest table " << juce::String (table, 1) << " dB, spectrum " << juce::String (spectrum, 1) << ", recording " << juce::String (recording, 1) << std::endl;
});

static test::Suite factoryThreads ("content: many ask at once", []
{
    std::vector<std::thread> threads;
    std::array<std::shared_ptr<const Wavetable>, 8> t;
    std::array<std::shared_ptr<const SampleData>, 8> s;
    for (size_t i = 0; i < 8; ++i) threads.emplace_back ([&, i] { t[i] = factory::table ("Ring Sheet"); s[i] = factory::sample ("Rain Glass"); });
    for (auto& x : threads) x.join();
    bool same = true;
    for (size_t i = 0; i < 8; ++i) same = same && t[i] != nullptr && t[i] == t[0] && s[i] != nullptr && s[i] == s[0];
    test::check (same, "all get the same one");
});

//==============================================================================
static test::Suite tableFromAudio ("content: table from audio", []
{
    // a table as it is saved: frame after frame of 2048 samples
    const auto source = factory::table ("Pulse Width");
    std::vector<float> x;
    for (int f = 0; f < 32; ++f) x.insert (x.end(), source->cycle (2 * f, 0), source->cycle (2 * f, 0) + 2048);
    auto t = convert::tableFromAudio ("saved", mono (x), 44100.0);
    float worst = 1.0f;
    for (int f = 0; f < juce::jmin (32, t->numFrames); ++f) worst = juce::jmin (worst, likeness (t->cycle (f, 0), source->cycle (2 * f, 0), 2048));
    test::check (t->numFrames == 32 && worst > 0.9999f, "a saved table comes back: " + juce::String (t->numFrames) + " frames, " + juce::String (worst, 5));

    // a voice with vibrato whose harmonics fade: levels per harmonic, wherever it is cut
    for (double fs : { 44100.0, 96000.0 })
    {
        auto level = [] (int k, double s) { return std::exp (-0.35 * s * (k - 1)) / k; };
        const auto voice = tone (fs, 2.5, 30, [] (double s) { return 146.8 * (1.0 + 0.012 * std::sin (kTau * 5.0 * s)); }, level);
        t = convert::tableFromAudio ("voice", mono (voice), fs);
        test::check (t->numFrames >= 64, "a recording gives many frames: " + juce::String (t->numFrames));
        float error = 0.0f, like = 1.0f, above = -120.0f;
        for (int f = 0; f < t->numFrames; ++f)
        {
            const double period = 1.0 / 146.8, s = period + (2.5 - 2.0 * period) * f / (t->numFrames - 1);
            const auto h = harmonicsOf (t->cycle (f, 0), 200);
            for (int k = 1; k <= 12; ++k) if (const double want = juce::Decibels::gainToDecibels (level (k, s)); want > -45.0) error = juce::jmax (error, (float) std::abs (h[(size_t) k - 1] - want));
            for (int k = 40; k <= 200; ++k) above = juce::jmax (above, h[(size_t) k - 1]);
            if (f > 0) like = juce::jmin (like, likeness (t->cycle (f - 1, 0), t->cycle (f, 0), 2048));
        }
        test::check (error < 1.5f, "harmonics of the voice within " + juce::String (error, 2) + " dB");
        test::check (above < -55.0f, "nothing where the voice has nothing: " + juce::String (above, 1) + " dB");
        test::check (like > 0.98f, "its frames lie on each other: " + juce::String (like, 3));
    }

    // one cycle, any length; cycles of a given length
    std::vector<float> one;
    for (int i = 0; i < 600; ++i) one.push_back ((float) (std::sin (kTau * i / 600.0) + 0.5 * std::sin (3.0 * kTau * i / 600.0)));
    t = convert::tableFromAudio ("one", mono (one), 44100.0);
    auto h = harmonicsOf (t->cycle (0, 0), 6);
    test::check (t->numFrames == 1 && std::abs (h[2] + 6.02f) < 0.1f && h[1] < -60.0f, "a single cycle of 600 samples");
    std::vector<float> many;
    for (int f = 0; f < 10; ++f) for (int i = 0; i < 700; ++i) many.push_back ((float) (std::sin (kTau * i / 700.0) + 0.1 * f * std::sin (2.0 * kTau * i / 700.0)));
    t = convert::tableFromAudio ("many", mono (many), 44100.0, 700);
    h = harmonicsOf (t->cycle (9, 0), 6);
    test::check (t->numFrames == 10 && std::abs (h[1] + 0.92f) < 0.1f, "ten cycles of 700 samples");

    // sides that cancel, noise, nothing, rubbish
    const auto voice = tone (48000.0, 0.7, 10, [] (double) { return 220.0; }, [] (int k, double) { return 1.0 / k; });
    juce::AudioBuffer<float> apart (2, (int) voice.size());
    for (int i = 0; i < apart.getNumSamples(); ++i) { apart.setSample (0, i, voice[(size_t) i]); apart.setSample (1, i, -voice[(size_t) i]); }
    h = harmonicsOf (convert::tableFromAudio ("apart", apart, 48000.0)->cycle (3, 0), 4);
    test::check (std::abs (h[1] + 6.02f) < 0.5f, "sides that cancel each other are still heard");
    juce::Random rng (5);
    std::vector<float> noise (50001);
    for (auto& v : noise) v = rng.nextFloat() - 0.5f;
    t = convert::tableFromAudio ("noise", mono (noise), 48000.0);
    test::check (t->numFrames > 8 && t->rms[4] > 0.05f, "noise gives frames of noise");
    for (int n : { 0, 1, 2, 3, 2047, 2049, 5000 })
    {
        std::vector<float> bad ((size_t) n, 0.0f);
        test::check (convert::tableFromAudio ("silent", mono (bad), 48000.0)->numFrames >= 1 && convert::spectrumFromAudio ("silent", mono (bad), 48000.0)->numFrames >= 1, "silence of " + juce::String (n));
        for (auto& v : bad) v = std::numeric_limits<float>::quiet_NaN();
        t = convert::tableFromAudio ("bad", mono (bad), 48000.0);
        const auto s = convert::spectrumFromAudio ("bad", mono (bad), 48000.0);
        test::check (test::allFinite (t->data) && test::allFinite (s->magnitude) && test::allFinite (s->noise), "no numbers: " + juce::String (n));
    }
});

static test::Suite spectrumFromAudio ("content: spectrum from audio", []
{
    // even harmonics come in on the way; the pitch glides by a tone
    auto level = [] (int k, double s) { return (k % 2 == 1 ? 1.0 : juce::jlimit (0.0, 1.0, s / 2.0)) / k; };
    const auto x = tone (48000.0, 2.0, 40, [] (double s) { return 110.0 * std::exp2 (s / 12.0); }, level);
    auto s = convert::spectrumFromAudio ("tone", mono (x), 48000.0);
    test::check (s->numFrames >= 32, juce::String (s->numFrames) + " frames");
    float error = 0.0f, breath = 0.0f;
    bool one = true;
    for (int f = 2; f < s->numFrames - 2; ++f)
    {
        const double at = 2.0 * (f + 0.5) / s->numFrames;
        double power = 0.0;
        for (int k = 0; k < Spectrum::kPartials; ++k) power += juce::square ((double) s->frame (f)[k]);
        one = one && std::abs (power - 1.0) < 0.001;
        for (int k = 1; k <= 16; ++k)
        {
            const double want = juce::Decibels::gainToDecibels (level (k, at)), have = juce::Decibels::gainToDecibels (s->frame (f)[k - 1] / s->frame (f)[0]);
            if (want > -35.0) { error = juce::jmax (error, (float) std::abs (want - have)); breath = juce::jmax (breath, s->breath (f)[k - 1]); }
        }
    }
    test::check (one, "power 1");
    test::check (error < 1.5f, "partials within " + juce::String (error, 2) + " dB");
    test::check (breath < 0.15f, "a tone has no breath: " + juce::String (breath, 2));

    juce::Random rng (9);
    std::vector<float> noise (96000), both = tone (48000.0, 2.0, 6, [] (double) { return 220.0; }, [] (int, double) { return 0.5; });
    st::dsp::Biquad high;
    high.prepare (1);
    high.setParameters (st::dsp::BiquadType::highPass, 48000.0, 3000.0, 0.7);
    for (auto& v : noise) v = 0.3f * (rng.nextFloat() - 0.5f);
    s = convert::spectrumFromAudio ("noise", mono (noise), 48000.0);
    double mean = 0.0;
    for (int k = 20; k < 200; ++k) mean += s->breath (s->numFrames / 2)[k] / 180.0;
    test::check (mean > 0.75, "noise is breath: " + juce::String (mean, 2));
    for (size_t i = 0; i < both.size(); ++i) both[i] += high.processSample (0, noise[i]);
    s = convert::spectrumFromAudio ("both", mono (both), 48000.0);
    float low = 0.0f, air = 0.0f;
    for (int k = 0; k < 6; ++k) low = juce::jmax (low, s->breath (s->numFrames / 2)[k]);
    for (int k = 20; k < 60; ++k) air += s->breath (s->numFrames / 2)[k] / 40.0f;
    test::check (low < 0.1f && air > 0.7f, "tone below, breath above: " + juce::String (low, 2) + ", " + juce::String (air, 2));
});

static test::Suite fromHarmonics ("content: drawn harmonics", []
{
    const auto t = convert::tableFromHarmonics ("0.9,0.2,0.1;1,0,0.3");
    const auto a = harmonicsOf (t->cycle (0, 0), 6), b = harmonicsOf (t->cycle (1, 0), 6);
    test::check (t->numFrames == 2 && std::abs (a[1] - juce::Decibels::gainToDecibels (0.2f / 0.9f)) < 0.05f && a[3] < -80.0f && b[1] < -80.0f && std::abs (b[2] + 10.46f) < 0.05f, "levels as drawn");
    const auto s = convert::spectrumFromHarmonics ("0.9,0.2,0.1;1,0,0.3");
    test::check (s->numFrames == 2 && std::abs (s->frame (0)[1] / s->frame (0)[0] - 0.2222f) < 0.001f && s->frame (1)[1] <= 0.0f, "the same as a spectrum");
    for (auto* text : { "", ";;;", "x,y", "0,0,0", "nan,inf", "1e9,-4", ",,,;,", "1;1;1;1;1;1;1;1;1;1;1" })
    {
        const auto w = convert::tableFromHarmonics (text);
        const auto p = convert::spectrumFromHarmonics (text);
        test::check (w->numFrames >= 1 && w->numFrames <= 8 && p->numFrames == w->numFrames && test::allFinite (w->data) && test::allFinite (p->magnitude), "odd text: " + juce::String (text));
    }
});

//==============================================================================
static test::Suite libraryBuiltIn ("library: built-in sounds are there at once", []
{
    test::InitSynth p;
    auto& lib = p.library;
    test::check (lib.isReady() && lib.waitUntilReady (0), "ready after construction");
    for (int s = 0; s < kNumSources; ++s) { const auto d = lib.get (s); test::check (d.table != nullptr && d.spectrum != nullptr && d.sample != nullptr, "source " + letter (s) + " has all three"); }
    test::check (lib.describe (1, SourceType::wavetable) == "Vowel Fold" && lib.describe (2, SourceType::granular) == "Dust" && lib.describe (0, SourceType::sample) == "Felt Room", "names");

    lib.choose (0, SourceType::wavetable, "drawn:1,0.5;0.2,1");
    test::check (lib.get (0).table->numFrames == 2 && lib.describe (0, SourceType::wavetable) == "Drawn", "drawn at once");
    const auto before = lib.get (0);
    lib.choose (0, SourceType::spectral, "factory:Prism");
    test::check (lib.get (0).spectrum == factory::spectrum ("Prism") && lib.get (0).table == before.table && lib.get (0).sample == before.sample, "only what changed is new");
    p.undoLastStep();
    test::check (p.patch.getContent (0).spectrum != "factory:Prism" && p.patch.getContent (0).table.startsWith ("drawn:"), "one undo step takes back one choice");
    test::check (pumpUntil ([&] { return lib.get (0).spectrum == factory::spectrum ("Glass Choir"); }), "undo brings the sound back as well");

    lib.choose (0, SourceType::wavetable, "factory:" + factory::tableNames()[0]);
    lib.step (0, SourceType::wavetable, 1);
    test::check (lib.describe (0, SourceType::wavetable) == factory::tableNames()[1], "one further");
    lib.step (0, SourceType::wavetable, -1);
    lib.step (0, SourceType::wavetable, -1);
    test::check (lib.describe (0, SourceType::wavetable) == factory::tableNames()[factory::tableNames().size() - 1], "round the end");
    lib.choose (0, SourceType::sample, "factory:nobody knows");
    test::check (lib.get (0).sample == factory::sample ("Felt Room") && lib.describe (0, SourceType::sample) == "Felt Room" && lib.getProblem (0, SourceType::sample).isEmpty(), "an unknown name plays the first");
});

static test::Suite libraryFiles ("library: files", []
{
    Folder folder;
    const auto a3 = tone (44100.0, 1.0, 8, [] (double) { return 220.0; }, [] (int k, double) { return 1.0 / k; });
    juce::AudioBuffer<float> stereo (2, (int) a3.size());
    stereo.copyFrom (0, 0, a3.data(), (int) a3.size());
    stereo.copyFrom (1, 0, a3.data(), (int) a3.size(), 0.5f);
    const auto wav = folder.write ("take 2.wav", stereo, 44100.0), aif = folder.write ("take 10.aif", mono (a3), 44100.0), flac = folder.write ("Take 1.flac", stereo, 44100.0);
    folder.dir.getChildFile ("take 3.txt").replaceWithText ("no sound");
    folder.dir.getChildFile (".take 4.wav").replaceWithText ("hidden");
    test::check (Library::isAudioFile (wav) && Library::isAudioFile (aif) && Library::isAudioFile (flac) && ! Library::isAudioFile (folder.dir.getChildFile ("take 3.txt")) && ! Library::isAudioFile (folder.dir), "what an audio file is");
    const auto patterns = juce::StringArray::fromTokens (Library::wildcard(), ";", "");
    test::check (patterns.contains ("*.wav") && patterns.contains ("*.flac"), "a file dialog shows them: " + Library::wildcard());
   #if JUCE_MAC
    test::check (patterns.contains ("*.m4a"), "with those only macOS can read");
   #else
    test::check (! patterns.contains ("*.m4a"), "without those only macOS can read");
   #endif

    test::InitSynth p;
    auto& lib = p.library;
    Counter told;
    lib.addChangeListener (&told);
    st::pumpMessages (0.05);
    told.n = 0;
    p.undoManager.clearUndoHistory();
    lib.choose (0, SourceType::granular, wav.getFullPathName());
    test::check (lib.waitUntilReady (5000) && lib.isReady(), "waiting on the message thread ends");
    auto d = lib.get (0);
    test::check (d.sample != nullptr && d.sample->audio.getNumChannels() == 2 && d.sample->length() == 44100 && juce::exactlyEqual (d.sample->sampleRate, 44100.0) && d.sample->name == "take 2.wav", "the file is there");
    if (d.sample == nullptr) return;
    float off = 0.0f;
    for (int i = 0; i < 44100; ++i) off = juce::jmax (off, std::abs (d.sample->audio.getSample (0, i) - a3[(size_t) i]));
    test::check (off < 1.0e-5f, "as it was written");
    test::check (d.sample->root == 57, "its root is heard: " + juce::String (d.sample->root));
    test::check (lib.describe (0, SourceType::sample) == "take 2.wav" && lib.getProblem (0, SourceType::sample).isEmpty(), "its name");
    test::check (pumpUntil ([&] { return told.n > 0; }), "listeners are told");

    // the same file as something else, and for another source
    lib.choose (0, SourceType::wavetable, wav.getFullPathName());
    lib.choose (1, SourceType::spectral, wav.getFullPathName());
    lib.choose (1, SourceType::sample, wav.getFullPathName());
    test::check (lib.waitUntilReady (5000), "three more");
    test::check (lib.get (1).sample == d.sample, "one file is read once");
    test::check (lib.get (0).table != nullptr && lib.get (0).table->numFrames > 32 && lib.get (1).spectrum != nullptr && std::abs (lib.get (1).spectrum->frame (20)[1] / lib.get (1).spectrum->frame (20)[0] - 0.5f) < 0.05f, "a table and a spectrum of it");
    test::InitSynth other;
    other.library.choose (3, SourceType::sample, wav.getFullPathName());
    test::check (other.library.waitUntilReady (5000) && other.library.get (3).sample == d.sample, "another instance shares it");

    // through the folder, 1 2 10
    lib.step (0, SourceType::sample, 1);
    test::check (lib.describe (0, SourceType::sample) == "take 10.aif", "after 2 comes 10: " + lib.describe (0, SourceType::sample));
    lib.step (0, SourceType::sample, 1);
    test::check (lib.describe (0, SourceType::sample) == "Take 1.flac", "round to 1: " + lib.describe (0, SourceType::sample));
    lib.step (0, SourceType::sample, -1);
    test::check (lib.waitUntilReady (5000) && lib.get (0).sample != nullptr && lib.get (0).sample->name == "take 10.aif", "and back");

    // gone, back again, and no sound at all
    const auto gone = folder.dir.getChildFile ("take 5.wav");
    lib.choose (2, SourceType::granular, gone.getFullPathName());
    test::check (lib.waitUntilReady (5000) && lib.get (2).sample == nullptr && lib.getProblem (2, SourceType::granular).contains ("take 5.wav"), "a missing file: " + lib.getProblem (2, SourceType::granular));
    test::check (p.patch.getContent (2).sample == gone.getFullPathName() && lib.get (2).table != nullptr, "the patch keeps its place");
    test::open (p);
    test::check (test::allFinite (test::play (p, { 60 }, 0.2)), "and the rest goes on");
    folder.write ("take 5.wav", mono (a3), 44100.0);
    lib.refresh (p.apvts.copyState());
    test::check (lib.waitUntilReady (5000) && lib.get (2).sample != nullptr && lib.getProblem (2, SourceType::granular).isEmpty(), "it is found when it is back");
    const auto broken = folder.dir.getChildFile ("broken.wav");
    broken.replaceWithText ("RIFFnothing of the kind");
    lib.choose (2, SourceType::granular, broken.getFullPathName());
    test::check (lib.waitUntilReady (5000) && lib.get (2).sample == nullptr && lib.getProblem (2, SourceType::granular).isNotEmpty(), "a broken one: " + lib.getProblem (2, SourceType::granular));
    lib.choose (2, SourceType::granular, "C:\\Sounds\\kick.wav");
    test::check (lib.waitUntilReady (5000) && lib.getProblem (2, SourceType::granular).startsWith ("kick.wav") && lib.describe (2, SourceType::granular) == "kick.wav", "a path from elsewhere");

    // no more than a minute
    juce::AudioBuffer<float> longOne (1, 8000 * 75);
    for (int i = 0; i < longOne.getNumSamples(); ++i) longOne.setSample (0, i, (float) (0.3 * std::sin (0.05 * i)));
    lib.choose (3, SourceType::sample, folder.write ("long.wav", longOne, 8000.0).getFullPathName());
    test::check (lib.waitUntilReady (8000) && lib.get (3).sample != nullptr && lib.get (3).sample->length() == 60 * 8000, "at most 60 s");
    lib.removeChangeListener (&told);
});

static test::Suite libraryDamaged ("library: damaged files", []
{
    Folder folder;
    auto write = [&] (const juce::String& name, const std::vector<float>& x, double rate)       // 32-bit floats
    {
        const auto f = folder.dir.getChildFile (name);
        std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::FileOutputStream> (f);
        if (auto w = juce::WavAudioFormat().createWriterFor (stream, juce::AudioFormatWriterOptions().withSampleRate (rate).withNumChannels (1).withBitsPerSample (32)
                                                                 .withSampleFormat (juce::AudioFormatWriterOptions::SampleFormat::floatingPoint)))
            w->writeFromAudioSampleBuffer (mono (x), 0, (int) x.size());
        return f.getFullPathName();
    };
    const auto clean = tone (48000.0, 1.0, 4, [] (double) { return 220.0; }, [] (int k, double) { return 1.0 / k; });
    auto times = [&] (float g) { auto x = clean; for (auto& v : x) v *= g; return x; };
    auto spiked = clean;
    for (size_t i = 5000; i < spiked.size(); i += 9000) { spiked[i] = 2.0e33f; spiked[i + 1] = -std::numeric_limits<float>::infinity(); spiked[i + 2] = std::numeric_limits<float>::quiet_NaN(); }
    struct Case { const char* name; std::vector<float> x; float louder; };
    const float usual = [&]
    {
        test::InitSynth p;
        test::open (p);
        test::set (p, ids::source (0, "type"), (float) (int) SourceType::sample);
        p.library.choose (0, SourceType::sample, write ("clean.wav", clean, 48000.0));
        p.library.waitUntilReady (5000);
        return test::rmsDb (test::play (p, { 57 }, 0.6), 4800);
    }();
    for (auto& c : { Case { "whole numbers of 32 bits.wav", times (2.0e9f), 1.0f }, Case { "1e30.wav", times (1.0e30f), 4.0f }, Case { "3e38.wav", times (3.0e38f), 4.0f }, Case { "spikes.wav", spiked, 1.0f } })
        for (auto type : { SourceType::sample, SourceType::granular, SourceType::wavetable })
        {
            test::InitSynth p;
            test::open (p);
            test::set (p, ids::source (0, "type"), (float) (int) type);
            p.library.choose (0, type, write (c.name, c.x, 48000.0));
            test::check (p.library.waitUntilReady (5000), "read");
            const auto y = test::play (p, { 57 }, 0.6);
            const auto what = juce::String (c.name) + " as " + sourceTypeNames()[(int) type];
            test::check (test::allFinite (y) && p.engine.feedback.restarts.load() == 0 && test::peak (y) < 0.6f, what + ": peak " + juce::String (test::peak (y), 2) + ", " + juce::String (p.engine.feedback.restarts.load()) + " restarts");
            if (type == SourceType::sample) test::check (std::abs (test::rmsDb (y, 4800) - usual) < c.louder, what + ": " + juce::String (test::rmsDb (y, 4800), 1) + " dB instead of " + juce::String (usual, 1));
        }

    // rates nobody records at: a header that is broken
    for (double rate : { 300.0, 2.0e6, 5.0e7, 4.0e9 })
    {
        test::InitSynth p;
        const auto path = write ("rate " + juce::String (rate, 0) + ".wav", clean, rate);
        const double before = juce::Time::getMillisecondCounterHiRes();
        p.library.choose (0, SourceType::sample, path);
        test::check (p.library.waitUntilReady (5000) && p.library.get (0).sample == nullptr && p.library.getProblem (0, SourceType::sample).contains ("could not be read"), juce::String (rate, 0) + " Hz is refused: " + p.library.getProblem (0, SourceType::sample));
        test::check (juce::Time::getMillisecondCounterHiRes() - before < 500.0, "at once");
    }
    for (double rate : { 1000.0, 768000.0 })
    {
        test::InitSynth p;
        p.library.choose (0, SourceType::sample, write ("rate " + juce::String (rate, 0) + ".wav", clean, rate));
        test::check (p.library.waitUntilReady (5000) && p.library.get (0).sample != nullptr && juce::exactlyEqual (p.library.get (0).sample->sampleRate, rate), juce::String (rate, 0) + " Hz is not");
    }
});

static test::Suite librarySession ("library: a session on the host's thread", []
{
    Folder folder;
    const auto file = folder.write ("loop.wav", mono (tone (48000.0, 0.5, 4, [] (double) { return 330.0; }, [] (int, double) { return 0.5; })), 48000.0);
    juce::MemoryBlock saved;
    {
        test::InitSynth p;
        p.library.choose (0, SourceType::wavetable, "factory:Low Growl");
        p.library.choose (2, SourceType::granular, file.getFullPathName());
        p.getStateInformation (saved);
    }
    test::InitSynth p;
    test::open (p);
    p.setNonRealtime (true);
    bool table = false, sample = false, heard = false;
    std::thread host ([&]
    {
        p.setStateInformation (saved.getData(), (int) saved.getSize());
        table = p.library.get (0).table == factory::table ("Low Growl");
        juce::AudioBuffer<float> b (2, 512);
        juce::MidiBuffer none;
        p.processBlock (b, none);                               // offline: waits for the file
        sample = p.library.isReady() && p.library.get (2).sample != nullptr && p.library.get (2).sample->name == "loop.wav";
        heard = p.library.take() == nullptr;                    // the block has taken it
    });
    host.join();
    test::check (table, "built-in sounds are there when it returns");
    test::check (sample, "the first block has the file");
    test::check (heard, "and the engine got it");
    st::pumpMessages (0.2);
    test::check (p.patch.getContent (0).table == "factory:Low Growl" && p.library.get (0).table == factory::table ("Low Growl") && p.library.get (2).sample != nullptr, "the message thread changes nothing about it");
});

static test::Suite libraryHandover ("library: handover to the audio thread", []
{
    test::InitSynth p;
    auto& lib = p.library;
    const ContentSet* set = lib.take();
    test::check (set != nullptr && lib.take() == nullptr, "a set is handed over once");

    // what is replaced stays while the audio thread may still use it, and goes when that has moved on
    lib.choose (0, SourceType::wavetable, "drawn:1,1");
    std::weak_ptr<const Wavetable> old = lib.get (0).table;
    test::startCounting();
    set = lib.take();
    int allocations = test::stopCounting();
    test::check (set != nullptr && set->sources[0].table == old.lock(), "the new one is what was chosen");
    lib.choose (0, SourceType::wavetable, "drawn:1,0,1");
    test::startCounting();
    set = lib.take();
    allocations += test::stopCounting();
    test::check (allocations == 0, "take() allocates nothing: " + juce::String (allocations));
    st::pumpMessages (3.2);
    test::check (! old.expired(), "the audio thread stands still: nothing is freed");
    const auto end = juce::Time::getMillisecondCounterHiRes() + 6000.0;
    while (! old.expired() && juce::Time::getMillisecondCounterHiRes() < end) { lib.take(); st::pumpMessages (0.02); }
    test::check (old.expired(), "it runs on: the old set is freed");

    // both at once, for a while
    std::atomic<bool> stop { false };
    std::atomic<int> sets { 0 }, wrong { 0 };
    std::thread audio ([&]
    {
        const ContentSet* now = nullptr;
        while (! stop.load())
        {
            if (const auto* next = lib.take()) { now = next; ++sets; }
            if (now != nullptr)
                for (auto& s : now->sources)
                {
                    if (s.table == nullptr || s.spectrum == nullptr || s.sample == nullptr || std::abs (s.table->cycle (s.table->numFrames - 1, 0)[700]) > 1.01f) ++wrong;
                }
            std::this_thread::sleep_for (std::chrono::microseconds (200));
        }
    });
    for (int i = 0; i < 300; ++i) { lib.choose (i % 4, i % 3 == 0 ? SourceType::spectral : SourceType::wavetable, "drawn:1," + juce::String (i / 300.0, 3)); if (i % 10 == 0) st::pumpMessages (0.005); }
    stop = true;
    audio.join();
    test::check (sets > 20 && wrong == 0, juce::String (sets.load()) + " sets arrived whole");
});
