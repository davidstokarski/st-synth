#include "Harness.h"

/*  The editors that open over the window (ContentEditor.cpp, ClipEditor.cpp) with content that shows them. */

using namespace stsynth;

namespace
{
    void demo (StSynthProcessor& p) { p.presets.loadPreset (1); }

    /** Eight frames from a dull tone to a bright, hollow one. */
    juce::String drawing()
    {
        juce::StringArray frames;
        for (int f = 0; f < 8; ++f)
        {
            const float t = (float) f / 7.0f;
            juce::StringArray levels;
            for (int h = 1; h <= 32; ++h)
            {
                const float peak = (float) h - 3.0f - 16.0f * t, slope = std::pow ((float) h, -1.9f + 0.9f * t);
                levels.add (juce::String (juce::jlimit (0.0f, 1.0f, slope * (h % 2 == 0 ? 1.0f - 0.8f * t : 1.0f) + 0.45f * t * std::exp (-peak * peak / 7.0f)), 3));
            }
            frames.add (levels.joinIntoString (","));
        }
        return "drawn:" + frames.joinIntoString (";");
    }
    void draw (StSynthProcessor& p, int source)
    {
        auto c = p.patch.getContent (source);
        c.table = c.spectrum = drawing();
        p.patch.setContent (source, c);
    }
    void play (StSynthProcessor& p, int source, const juce::String& file)
    {
        auto c = p.patch.getContent (source);
        c.sample = file;
        p.patch.setContent (source, c);
    }
    /** Something like a plucked string, in a file with a long name. */
    juce::String recording()
    {
        const auto file = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("Second floor hallway, broken upright piano, take 14 (close pair).wav");
        std::vector<float> l, r;
        juce::Random random (4);
        float low = 0.0f;
        for (int i = 0; i < 3 * 44100; ++i)
        {
            const double t = i / 44100.0;
            low += 0.05f * (random.nextFloat() - 0.5f - low);
            const auto v = (float) ((1.0 - std::exp (-t * 500.0)) * std::exp (-t * 1.6) * (0.5 * std::sin (1382.3 * t) + 0.3 * std::sin (2771.0 * t) * std::exp (-t * 2.0) + 0.15 * std::sin (6911.5 * t) * std::exp (-t * 5.0)) + 0.3f * low);
            l.push_back (v);
            r.push_back (0.8f * v);
        }
        test::writeWav (file, l, r, 44100.0);
        return file.getFullPathName();
    }
    void song (StSynthProcessor& p)
    {
        demo (p);
        Clip c;
        c.bars = 2;
        auto add = [&c] (float start, float length, int step, float velocity) { c.notes[(size_t) c.count++] = { start, length, 60 + step, velocity }; };
        for (int bar = 0; bar < 2; ++bar)
        {
            const float at = 4.0f * (float) bar;
            const int root = bar == 0 ? 0 : -4;
            for (int n : { 0, 3, 7, 10 }) add (at, 1.4f, n, 0.45f);
            for (int i = 0; i < 8; ++i) add (at + 0.5f * (float) i, i % 2 ? 0.25f : 0.5f, root + (i % 4 == 3 ? 12 : i % 4 == 2 ? 7 : 0) - 5, 0.55f + 0.4f * (float) ((i * 5) % 8) / 8.0f);
            for (int i = 0; i < 6; ++i) add (at + 2.0f + (float) i / 3.0f, 0.3f, 12 + (i * 3 + bar) % 8, 0.35f + 0.1f * (float) i);
        }
        p.patch.setClip (0, c);
        c = {};
        c.count = 1;
        p.patch.setClip (2, c);
        test::set (p, ids::clipOn, 1);
    }
    juce::Component* find (juce::Component& root, const juce::String& id)
    {
        if (root.getComponentID() == id) return &root;
        for (auto* c : root.getChildren()) if (auto* found = find (*c, id)) return found;
        return nullptr;
    }
    void open (StSynthEditor& e, int source) { e.showContentEditor (source); }
    juce::MouseEvent mouse (juce::Component& c, juce::Point<float> at, juce::Point<float> from = {}, int mods = 0)
    {
        return { juce::Desktop::getInstance().getMainMouseSource(), at, juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | mods), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, juce::Time(), from, juce::Time(), 1, true };
    }
}

static test::Shot drawn ("editor-drawn", [] (StSynthProcessor& p) { demo (p); draw (p, 0); }, [] (StSynthEditor& e) { open (e, 0); });
static test::Shot drawnSmall ("editor-drawn75", [] (StSynthProcessor& p) { demo (p); draw (p, 0); }, [] (StSynthEditor& e) { open (e, 0); }, 0.75f);
static test::Shot spectral ("editor-spectral", demo, [] (StSynthEditor& e) { open (e, 1); });
static test::Shot granular ("editor-granular", [] (StSynthProcessor& p) { demo (p); test::set (p, "c_spray", 45); }, [] (StSynthEditor& e) { open (e, 2); });
static test::Shot looped ("editor-sample", [] (StSynthProcessor& p) { demo (p); test::set (p, "d_loop", 1); test::set (p, "d_pos", 4); test::set (p, "d_end", 96); }, [] (StSynthEditor& e) { open (e, 3); });
static test::Shot loopedSmall ("editor-sample75", [] (StSynthProcessor& p) { demo (p); test::set (p, "d_loop", 1); test::set (p, "d_pos", 4); test::set (p, "d_end", 96); }, [] (StSynthEditor& e) { open (e, 3); }, 0.75f);
static test::Shot longName ("editor-longname", [] (StSynthProcessor& p) { demo (p); play (p, 3, recording()); test::set (p, "d_loop", 2); }, [] (StSynthEditor& e)
{
    open (e, 3);
    if (auto* wave = find (e, "wave"))
        wave->mouseMagnify (mouse (*wave, { 160.0f, 60.0f }), 4.0f);
}, 1.0f, 90);
static test::Shot closeUp ("editor-closeup", [] (StSynthProcessor& p) { demo (p); play (p, 2, recording()); }, [] (StSynthEditor& e)
{
    open (e, 2);
    if (auto* wave = find (e, "wave"))
        wave->mouseMagnify (mouse (*wave, { 230.0f, 60.0f }), 150.0f);
}, 1.0f, 90);
static test::Shot missing ("editor-missing", [] (StSynthProcessor& p) { demo (p); play (p, 3, "/Volumes/Old Disk/Sessions/2019/Strings/viola harmonics slow vibrato 03.wav"); }, [] (StSynthEditor& e) { open (e, 3); });
static test::Shot clip ("editor-clip", song, [] (StSynthEditor& e) { e.showClip(); });
static test::Shot clipSmall ("editor-clip75", song, [] (StSynthEditor& e) { e.showClip(); }, 0.75f);
static test::Shot clipSelected ("editor-clipselected", song, [] (StSynthEditor& e)
{
    e.showClip();
    if (auto* roll = find (e, "roll")) { roll->keyPressed (juce::KeyPress ('a', juce::ModifierKeys::commandModifier, 0)); roll->keyPressed (juce::KeyPress ('d', juce::ModifierKeys::commandModifier, 0)); }
});
static test::Shot clipEmpty ("editor-clipempty", {}, [] (StSynthEditor& e) { e.showClip(); }, 1.0f, 60, true);
static test::Shot initial ("editor-init", {}, [] (StSynthEditor& e) { open (e, 0); }, 1.0f, 60, true);
// with the mouse at work
static test::Shot drawnHover ("editor-drawnhover", [] (StSynthProcessor& p) { demo (p); draw (p, 0); }, [] (StSynthEditor& e)
{
    open (e, 0);
    if (auto* row = find (e, "frames")) { row->mouseDown (mouse (*row, { 420.0f, 20.0f })); row->mouseDrag (mouse (*row, { 300.0f, 20.0f }, { 420.0f, 20.0f })); }
    if (auto* bars = find (e, "bars")) bars->mouseMove (mouse (*bars, { 160.0f, 60.0f }));
});
static test::Shot typed ("editor-typed", [] (StSynthProcessor& p) { demo (p); test::set (p, "d_loop", 1); test::set (p, "d_pos", 10); test::set (p, "d_end", 95); }, [] (StSynthEditor& e)
{
    open (e, 3);
    if (auto* wave = find (e, "wave")) { wave->mouseMove (mouse (*wave, { 300.0f, 195.0f })); wave->mouseDoubleClick (mouse (*wave, { 65.0f, 60.0f })); }
});
static test::Shot box ("editor-box", song, [] (StSynthEditor& e)
{
    e.showClip();
    if (auto* roll = find (e, "roll"))
    {
        const int shift = juce::ModifierKeys::shiftModifier;
        roll->mouseDown (mouse (*roll, { 200.0f, 60.0f }, { 200.0f, 60.0f }, shift));
        roll->mouseDrag (mouse (*roll, { 420.0f, 200.0f }, { 200.0f, 60.0f }, shift));
    }
});
static test::Shot longClip ("editor-longclip", [] (StSynthProcessor& p)
{
    Clip c;
    c.bars = 8;
    for (int i = 0; i < kMaxClipNotes; ++i) c.notes[(size_t) c.count++] = { 0.25f * (float) i, 0.22f, 36 + (i * 7) % 55, 0.3f + 0.7f * (float) (i % 5) / 4.0f };
    p.patch.setClip (0, c);
}, [] (StSynthEditor& e)
{
    e.showClip();
    if (auto* roll = find (e, "roll")) roll->mouseDown (mouse (*roll, { 700.0f, 20.0f }));
}, 1.0f, 60, true);
