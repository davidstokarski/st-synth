#include "Harness.h"
#include <presets/Kit.h>

using namespace stsynth;
using test::check;

/** The peak (dBFS) of chords high and low with every key at full velocity. Without the finish: it holds everything below full scale, and a
    preset has to leave that room by itself. */
static float hardest (StSynthProcessor& p)
{
    float most = 0.0f;
    const float warmth = test::get (p, ids::voice ("warmth"));
    test::set (p, ids::voice ("warmth"), 0.0f);
    for (const auto& keys : { std::initializer_list<int> { 55, 60, 64, 67, 71, 74 }, { 48, 52, 55, 60, 64, 67 }, { 43, 50, 55, 59, 62, 67 }, { 36, 48, 55, 60, 64 }, { 60, 64, 67, 72 }, { 41, 45, 48, 53, 57, 60 }, { 57, 64, 69, 73, 76, 81 } })
    {
        p.reset();
        most = juce::jmax (most, test::peak (test::play (p, keys, 1.5, 1.0e9, 1.0f)));
    }
    test::set (p, ids::voice ("warmth"), warmth);
    return juce::Decibels::gainToDecibels (most);
}

static test::Suite presetsSuite ("Presets", []
{
    test::InitSynth p;
    const auto& all = p.presets.getPresets();
    juce::StringArray names;
    int category = 0;
    for (auto& preset : all)
        if (preset.isFactory)
        {
            check (! names.contains (preset.name, true), preset.name + " is there once");
            names.add (preset.name);
            if (names.size() <= 2) continue;            // Init and the preset of the design come before the categories
            const int here = presets::kCategories.indexOf (preset.category);
            check (here >= category, preset.name + ": \"" + preset.category + "\" is a category and in its place");
            category = juce::jmax (category, here);
        }
    check (names[0] == "Init" && names[1] == "Velvet Engine", "Init, then the preset the design shows");

    p.presets.loadPreset (1);
    check (juce::approximatelyEqual (test::get (p, "a_pos"), 55.0f), "a preset sets parameters");
    check (p.patch.getRoutes().size() == 16 && ! p.patch.getRoutesFrom (srcWheel).empty(), "and routes, one of them from the wheel");
    check (p.patch.getMacroName (0) == "Open" && p.patch.getChords().size() == 7, "and names and chords");
    test::open (p);
    p.setNonRealtime (true);
    test::pumpUntilReady (p);
    for (const char* without : { "", "fx_drive_on" })                       // (the drive's latency hides how the first samples begin)
    {
        if (*without != 0) test::set (p, without, 0.0f);
        test::set (p, "fx_width_on", 1.0f);
        test::set (p, "fx_width_width", 160.0f);
        std::vector<test::Take> takes;
        for (int k = 0; k < 3; ++k) { p.reset(); takes.push_back (test::playPhrase (p, "Pads")); }
        for (size_t k = 1; k < takes.size(); ++k)
            check (takes[0].left == takes[k].left && takes[0].right == takes[k].right, "after a reset the same notes sound the same to the bit: a bounce is one that can be made again");
    }

    p.presets.loadPreset (0);
    check (p.patch.getRoutes().empty() && p.patch.getChords().empty(), "Init takes them away again");
    test::pumpUntilReady (p);
    check (hardest (p) <= 0.0f, "Init with six keys struck hard peaks at " + juce::String (hardest (p), 1) + " dBFS");
});

/** How far two takes of a phrase are from each other: levels in octave bands, window by window to the end, so that a tail or an echo counts
    as much as an attack; the band that differs most, averaged over the windows in which it is heard. Phases differ from take to take:
    the same free-running sound twice is up to 2 dB apart, seldom more. */
static float apart (const std::vector<float>& a, const std::vector<float>& b)
{
    constexpr int order = 14, size = 1 << order, bands = 9;
    static juce::dsp::FFT fft (order);
    using Levels = std::array<float, bands>;
    auto levels = [] (const std::vector<float>& x, size_t from)
    {
        static std::vector<float> d;
        d.assign ((size_t) (2 * size), 0.0f);
        for (int i = 0; i < size; ++i) d[(size_t) i] = x[from + (size_t) i] * (float) (0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * i / size));
        fft.performFrequencyOnlyForwardTransform (d.data());
        Levels out;
        for (int k = 0; k < bands; ++k)
        {
            double sum = 0.0;
            for (int bin = (int) (40.0 * (1 << k) * size / 48000.0); bin < juce::jmin (size / 2, (int) (80.0 * (1 << k) * size / 48000.0)); ++bin) sum += (double) d[(size_t) bin] * d[(size_t) bin];
            out[(size_t) k] = juce::jmax (-70.0f, (float) (10.0 * std::log10 (sum * 16.0 / 3.0 / ((double) size * size) + 1.0e-20)));
        }
        return out;
    };
    std::array<double, bands> sum {};
    std::array<int, bands> heard {};
    for (size_t at = 0; at + size <= juce::jmin (a.size(), b.size()); at += size)
    {
        const auto u = levels (a, at), v = levels (b, at);
        for (size_t k = 0; k < bands; ++k)
            if (juce::jmax (u[k], v[k]) > -60.0f) { sum[k] += std::abs (u[k] - v[k]); ++heard[k]; }
    }
    double most = 0.0;
    for (size_t k = 0; k < bands; ++k) if (heard[k] > 0) most = juce::jmax (most, sum[k] / heard[k]);
    return (float) most;
}

/** Plays every preset of a category: loud enough, not too loud, room for a chord played hard, every named macro heard, everything it names there. */
static void playAll (const juce::String& category)
{
    test::InitSynth list;
    const auto& all = list.presets.getPresets();
    for (int i = 1; i < (int) all.size(); ++i)
    {
        const auto& preset = all[(size_t) i];
        if (! preset.isFactory || preset.category != category) continue;
        test::InitSynth p;
        test::open (p);
        p.setNonRealtime (true);
        auto take = [&]
        {
            p.reset();
            return test::playPhrase (p, category);
        };
        p.presets.loadPreset (i);
        test::pumpUntilReady (p);
        const auto plain = take();
        const float lufs = test::loudness (plain.left, plain.right), top = juce::Decibels::gainToDecibels (juce::jmax (test::peak (plain.left), test::peak (plain.right)));
        const auto n = category + " / " + preset.name + ": ";
        check (test::allFinite (plain.left) && test::allFinite (plain.right) && p.engine.feedback.restarts.load() == 0, n + "finite");
        check (lufs >= presets::kQuietest && lufs <= presets::kLoudest, n + "loudness " + juce::String (lufs, 1) + " LUFS");
        check (top <= 0.0f, n + "peak " + juce::String (top, 1) + " dBFS");
        check (plain.cpuPercent < 30.0, n + "costs " + juce::String (plain.cpuPercent, 1) + " % of a core");
        for (int s = 0; s < kNumSources; ++s)
        {
            if (! p.isOn (ids::source (s, "on"))) continue;
            const auto c = p.patch.getContent (s);
            const int type = juce::roundToInt (test::get (p, ids::source (s, "type")));
            const auto& reference = type == 0 ? c.table : type == 1 ? c.spectrum : c.sample;
            const auto known = type == 0 ? factory::tableNames() : type == 1 ? factory::spectrumNames() : factory::sampleNames();
            check (reference.startsWith ("factory:") && known.contains (reference.substring (8)), n + letter (s) + " plays \"" + reference + "\"");
            if (type >= 2) check (juce::roundToInt (test::get (p, ids::source (s, "root"))) == factory::sample (reference.substring (8))->root, n + letter (s) + " has the root of its recording");
        }
        int named = 0;
        for (int m = 0; m < kNumMacros; ++m)
        {
            const bool used = ! p.patch.getRoutesFrom (srcMacro + m).empty();
            const bool hasName = p.patch.getMacroName (m) != "Macro " + juce::String (m + 1);
            check (used == hasName, n + "macro " + juce::String (m + 1) + " has a name exactly if it moves something");
            if (! used) continue;
            ++named;
            const float before = test::get (p, ids::macro (m));
            test::set (p, ids::macro (m), 0.0f);
            const auto low = take();
            test::set (p, ids::macro (m), 100.0f);
            const auto high = take();
            test::set (p, ids::macro (m), before);
            const float difference = apart (low.left, high.left);
            const float wide = std::abs (test::rmsDb (low.right) - test::rmsDb (low.left) - test::rmsDb (high.right) + test::rmsDb (high.left));
            check (juce::jmax (difference, wide) > 1.5f, n + p.patch.getMacroName (m) + " is heard (" + juce::String (difference, 1) + " dB in the band it changes most)");
            check (test::loudness (high.left, high.right) < presets::kLoudest + 5.0f, n + p.patch.getMacroName (m) + " at 100 % is not much too loud: " + juce::String (test::loudness (high.left, high.right), 1) + " LUFS");
        }
        check (named >= 4, n + juce::String (named) + " macros");
        const float hard = hardest (p);
        check (hard <= 0.5f, n + "chords struck as hard as they go peak at " + juce::String (hard, 1) + " dBFS");     // half a dB for noise and free phases
    }
}
static std::vector<std::unique_ptr<test::Suite>> played = []
{
    static const juce::StringArray names = [] { juce::StringArray n; for (auto& c : presets::kCategories) n.add ("Preset sounds: " + c); return n; }();
    std::vector<std::unique_ptr<test::Suite>> v;
    for (int i = 0; i < names.size(); ++i) v.push_back (std::make_unique<test::Suite> (names[i].toRawUTF8(), [i] { playAll (presets::kCategories[i]); }));
    return v;
}();
