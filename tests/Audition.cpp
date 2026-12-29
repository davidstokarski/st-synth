#include "Harness.h"
#include <presets/Kit.h>

using namespace stsynth;

namespace test
{
namespace
{
    struct Note { double at, length; int note; float velocity; };
    using Phrase = std::vector<Note>;
    constexpr double kFs = 48000.0;

    Phrase phraseFor (const juce::String& category, double& seconds, double& wheelAt)
    {
        Phrase p;
        auto chord = [&p] (double at, double length, std::initializer_list<int> notes, float v) { for (int n : notes) p.push_back ({ at, length, n, v }); };
        wheelAt = -1.0;
        seconds = 10.0;
        if (category == "Basses")
        {
            double at = 0.0;
            for (auto [n, len] : { std::pair { 36, 0.4 }, { 36, 0.2 }, { 48, 0.2 }, { 39, 0.4 }, { 36, 0.2 }, { 43, 0.4 }, { 41, 0.2 }, { 36, 0.9 }, { 34, 0.9 }, { 29, 0.9 }, { 24, 1.8 } })
            { p.push_back ({ at, len, n, len > 0.3 ? 0.9f : 0.65f }); at += len + 0.05; }
            seconds = 9.0;
        }
        else if (category == "Guitar Layers")
        {
            // a riff in sixteenths: x = a palm mute, X = an accent, then power chords with mutes between them, and one that is held
            constexpr double step = 0.125;
            int k = 0;
            for (const char* c = "X.xxx.X.x.xXx.xxX.xxX.xxX.xxX.xx"; *c != 0; ++c, ++k)
                if (*c != '.') p.push_back ({ k * step, *c == 'X' ? 0.16 : 0.07, std::array { 32, 32, 32, 32, 32, 35, 37, 40 }[(size_t) k / 4], *c == 'X' ? 0.95f : 0.4f });
            for (int root : { 32, 32, 35, 37 })
            {
                chord (k * step, 0.22, { root, root + 7, root + 12 }, 0.95f);
                for (int mute : { 2, 3 }) p.push_back ({ (k + mute) * step, 0.07, 32, 0.4f });
                k += 4;
            }
            chord (6.0, 2.5, { 32, 39, 44 }, 0.95f);
        }
        else if (category == "Leads")
        {
            double at = 0.0;
            for (auto [n, len] : { std::pair { 69, 0.5 }, { 72, 0.25 }, { 76, 0.75 }, { 74, 0.25 }, { 72, 0.25 }, { 71, 0.5 }, { 67, 0.5 }, { 64, 1.0 }, { 81, 0.5 }, { 79, 0.5 }, { 76, 2.0 } })
            { p.push_back ({ at, len + 0.03, n, 0.8f }); at += len; }
            wheelAt = 6.0;
            seconds = 9.0;
        }
        else if (category == "Plucks")
            for (int bar = 0; bar < 4; ++bar)
                for (int k = 0; k < 8; ++k)
                    p.push_back ({ bar * 2.0 + k * 0.25, 0.2, std::array { 57, 64, 69, 72, 76, 72, 69, 64 }[(size_t) k] - std::array { 0, 4, 7, 2 }[(size_t) bar], k % 2 == 0 ? 0.9f : 0.6f });
        else if (category == "Keys")
        {
            chord (0.0, 1.8, { 45, 60, 64, 67 }, 0.8f); chord (2.0, 1.8, { 41, 57, 60, 64 }, 0.5f); chord (4.0, 0.4, { 48, 55, 60, 64 }, 1.0f); chord (4.5, 1.3, { 43, 55, 59, 62 }, 0.7f);
            for (int k = 0; k < 6; ++k) p.push_back ({ 6.0 + k * 0.25, 0.25, 72 + std::array { 0, 4, 7, 12, 7, 4 }[(size_t) k], 0.4f + 0.1f * (float) k });
        }
        else if (category == "Chords")
        {
            int k = 0;
            for (int n : { 57, 53, 48, 55, 57 }) p.push_back ({ 1.5 * k++, 1.35, n, 0.8f });
        }
        else if (category == "Sequences") { chord (0.0, 4.0, { 48 }, 0.8f); chord (4.0, 4.0, { 45 }, 0.8f); }
        else if (category == "Hits")
        {
            int k = 0;
            for (int n : { 36, 48, 60, 60, 72, 48 }) p.push_back ({ 1.5 * k++, 0.5, n, k % 2 == 0 ? 0.6f : 1.0f });
        }
        else { chord (0.0, 3.9, { 45, 57, 60, 64 }, 0.8f); chord (4.0, 3.9, { 41, 57, 60, 65 }, 0.8f); seconds = 12.0; }
        return p;
    }
    struct SongClock : juce::AudioPlayHead
    {
        double seconds = 0.0;
        juce::Optional<PositionInfo> getPosition() const override
        {
            PositionInfo i;
            i.setBpm (120.0); i.setTimeSignature (TimeSignature { 4, 4 }); i.setIsPlaying (true);
            i.setTimeInSeconds (seconds); i.setTimeInSamples ((juce::int64) std::llround (seconds * kFs)); i.setPpqPosition (seconds * 2.0);
            return i;
        }
    };
}

Take playPhrase (StSynthProcessor& p, const juce::String& category)
{
    double seconds = 0.0, wheelAt = 0.0;
    const auto phrase = phraseFor (category, seconds, wheelAt);
    Take take;
    take.notes = (int) phrase.size();
    SongClock clock;
    p.setPlayHead (&clock);
    constexpr int block = 256;
    juce::AudioBuffer<float> b (2, block);
    const double before = threadMs();
    for (int64_t at = 0; at < (int64_t) (seconds * kFs); at += block)
    {
        juce::MidiBuffer midi;
        auto add = [&] (double when, const juce::MidiMessage& m) { const auto s = (int64_t) std::llround (when * kFs); if (s >= at && s < at + block) midi.addEvent (m, (int) (s - at)); };
        add (0.0, juce::MidiMessage::controllerEvent (1, 1, 0));             // a reset leaves the wheel where the last phrase put it
        for (auto& n : phrase) { add (n.at + n.length, juce::MidiMessage::noteOff (1, n.note)); add (n.at, juce::MidiMessage::noteOn (1, n.note, n.velocity)); }
        if (wheelAt >= 0.0) for (int k = 0; k <= 16; ++k) add (wheelAt + k * 0.06, juce::MidiMessage::controllerEvent (1, 1, juce::jmin (127, k * 8)));
        clock.seconds = (double) at / kFs;
        p.processBlock (b, midi);
        take.left.insert (take.left.end(), b.getReadPointer (0), b.getReadPointer (0) + block);
        take.right.insert (take.right.end(), b.getReadPointer (1), b.getReadPointer (1) + block);
    }
    take.cpuPercent = (threadMs() - before) / (seconds * 10.0);
    p.setPlayHead (nullptr);
    return take;
}

float loudness (const std::vector<float>& left, const std::vector<float>& right)
{
    // blocks of 400 ms every 100 ms
    std::vector<double> power (left.size() / 4800, 0.0);
    for (auto* channel : { &left, &right })
    {
        struct Stage { double b0, b1, b2, a1, a2, x1 = 0, x2 = 0, y1 = 0, y2 = 0; double run (double x) { const double y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2; x2 = x1; x1 = x; y2 = y1; y1 = y; return y; } };
        Stage shelf { 1.53512485958697, -2.69169618940638, 1.19839281085285, -1.69065929318241, 0.73248077421585 }, high { 1.0, -2.0, 1.0, -1.99004745483398, 0.99007225036621 };
        for (size_t i = 0; i < power.size() * 4800; ++i) { const double y = high.run (shelf.run ((*channel)[i])); power[i / 4800] += y * y / 4800.0; }
    }
    std::vector<double> blocks;
    for (size_t i = 0; i + 4 <= power.size(); ++i) blocks.push_back (0.25 * (power[i] + power[i + 1] + power[i + 2] + power[i + 3]));
    auto lufs = [] (double p) { return p > 0.0 ? -0.691 + 10.0 * std::log10 (p) : -200.0; };
    auto mean = [&] (double gate) { double sum = 0.0; int n = 0; for (double p : blocks) if (lufs (p) > gate) { sum += p; ++n; } return n > 0 ? sum / n : 0.0; };
    return (float) lufs (mean (juce::jmax (-70.0, lufs (mean (-70.0)) - 10.0)));
}

void audition (const juce::File& dir, const juce::String& filter, const juce::StringArray& changes)
{
    dir.createDirectory();
    test::InitSynth names;
    const auto& all = names.presets.getPresets();
    for (int i = 0; i < (int) all.size(); ++i)
    {
        const auto& preset = all[(size_t) i];
        if (! preset.isFactory || ! (filter.isEmpty() || preset.name.containsIgnoreCase (filter) || preset.category.containsIgnoreCase (filter))) continue;
        test::InitSynth p;
        open (p);
        p.setNonRealtime (true);
        p.presets.loadPreset (i);
        for (const auto& c : changes) set (p, c.upToFirstOccurrenceOf ("=", false, false), c.fromFirstOccurrenceOf ("=", false, false).getFloatValue());
        pumpUntilReady (p);
        const auto take = playPhrase (p, preset.category);
        writeWav (dir.getChildFile (juce::File::createLegalFileName (preset.category + " - " + preset.name) + ".wav"), take.left, take.right, kFs);
        std::cout << preset.category << " / " << preset.name << ": " << juce::String (loudness (take.left, take.right), 1) << " LUFS, peak "
                  << juce::String (juce::Decibels::gainToDecibels (juce::jmax (peak (take.left), peak (take.right))), 1) << " dBFS, " << juce::String (take.cpuPercent, 1) << " % CPU" << std::endl;
    }
}
}
