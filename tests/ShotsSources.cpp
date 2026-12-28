#include "Harness.h"

/*  States of the source panels and of SourceDisplay: every type in every size, flat and deep, off, and with the longest texts. */

using namespace stsynth;

namespace
{
    void demo (StSynthProcessor& p) { p.presets.loadPreset (1); }
    void setTypes (StSynthProcessor& p, std::initializer_list<SourceType> types) { int s = 0; for (auto t : types) test::set (p, ids::source (s++, "type"), (float) (int) t); }
    void flatten (StSynthEditor& e) { for (int s = 0; s < 4; ++s) e.setShown (ids::source (s, "flat"), 1); }
    void looped (StSynthProcessor& p)
    {
        demo (p);
        setTypes (p, { SourceType::sample, SourceType::sample, SourceType::sample, SourceType::granular });
        test::set (p, "a_pos", 18.0f); test::set (p, "a_end", 82.0f); test::set (p, "a_loop", 1.0f); test::set (p, "a_lstart", 36.0f); test::set (p, "a_lend", 71.0f);
        p.patch.setRoute ({ srcLfo + 1, target::source (0, target::coarse), 0.1f, true, true });
        p.patch.setRoute ({ srcLfo + 2, target::source (1, target::fine), 0.1f, true, true });
        test::set (p, "b_loop", 2.0f); test::set (p, "b_reverse", 1.0f); test::set (p, "d_pos", 40.0f);
    }
    /** The longest texts there are. */
    void longTexts (StSynthProcessor& p)
    {
        demo (p);
        setTypes (p, { SourceType::wavetable, SourceType::spectral, SourceType::granular, SourceType::wavetable });
        for (int s = 0; s < 4; ++s)
            for (auto [id, v] : { std::pair<const char*, float> { "oct", -4 }, { "semi", -12 }, { "fine", -100 }, { "coarse", -47.52f }, { "unison", 16 }, { "grains", 32 }, { "route", 2 }, { "w1t", (float) (int) Warp::ringSub }, { "w2t", (float) (int) Warp::quantise }, { "level", 0 }, { "pan", -100 }, { "size", 500 } })
                test::set (p, ids::source (s, id), v);
        test::set (p, "sub_oct", -3.0f);
        test::set (p, "sub_route", 2.0f);
        auto c = p.patch.getContent (0);
        c.table = "/nowhere/A very long name of a recording that was made in the garden, take 12 (final).wav";
        c.sample = c.table;
        for (int s = 0; s < 4; ++s) p.patch.setContent (s, c);
    }
    void off (StSynthProcessor& p) { demo (p); for (int s = 0; s < 4; ++s) test::set (p, ids::source (s, "on"), 0.0f); }

    /** Every kind of display side by side: rows = large, card, strip; each source shows a type of its own. */
    struct AllDisplays : st::Popover, Ticking
    {
        std::vector<std::unique_ptr<SourceDisplay>> all;
        explicit AllDisplays (Services& s) : Popover ("Displays")
        {
            for (auto kind : { SourceDisplay::Kind::card, SourceDisplay::Kind::strip })
                for (int i = 0; i < 4; ++i) addAndMakeVisible (*all.emplace_back (std::make_unique<SourceDisplay> (s, i, kind)));
        }
        void tick (double dt) override { for (auto& d : all) d->tick (dt); }
        void layoutContent (juce::Rectangle<int> r) override
        {
            for (int i = 0; i < 8; ++i) all[(size_t) i]->setBounds (r.getX() + (i % 4) * 136, r.getY() + (i / 4) * 113, i < 4 ? 126 : 108, i < 4 ? 103 : 52);
        }
    };
    void showAll (StSynthEditor& e) { e.openPopover ("displays", std::make_unique<AllDisplays> (e), { 300, 360, 580, 240 }); }
    juce::Component* find (juce::Component& root, const juce::String& id)
    {
        if (root.getComponentID() == id) return &root;
        for (auto* c : root.getChildren()) if (auto* f = find (*c, id)) return f;
        return nullptr;
    }
    void openLarge (StSynthEditor& e)
    {
        if (auto* c = find (e, "d_open"))
        {
            const auto now = juce::Time::getCurrentTime();
            const juce::Point<float> at (5.0f, 5.0f);
            c->mouseUp ({ juce::Desktop::getInstance().getMainMouseSource(), at, juce::ModifierKeys::leftButtonModifier, 0, 0, 0, 0, 0, c, c, now, at, now, 1, false });
        }
    }
}

static test::Shot flat ("sources-flat", demo, [] (StSynthEditor& e) { flatten (e); showAll (e); });
static test::Shot deep ("sources-cards", demo, showAll);
static test::Shot deepSmall ("sources-cards75", demo, showAll, 0.75f);
static test::Shot loops ("sources-samples", looped, showAll);
static test::Shot longest ("sources-wide", longTexts);
static test::Shot longestSmall ("sources-wide75", longTexts, {}, 0.75f);
/** Phase moved by an LFO beside the sign of chance: lit, off, and in D's large panel. */
static void moved (StSynthProcessor& p)
{
    demo (p);
    setTypes (p, { SourceType::wavetable, SourceType::spectral, SourceType::granular, SourceType::wavetable });
    for (int s : { 0, 1, 3 }) p.patch.setRoute ({ srcLfo + s, target::source (s, target::phase), 0.2f, true, true });
    test::set (p, "b_random", 0.0f);
    test::set (p, "d_random", 40.0f);
}
static test::Shot chance ("sources-chance", moved, openLarge);
static test::Shot chanceSmall ("sources-chance75", moved, openLarge, 0.75f);
/** Every key plays the same note: on Home, in D's large panel, and where it is set. */
static void fixedPitch (StSynthProcessor& p) { demo (p); for (int s = 0; s < 4; ++s) test::set (p, ids::source (s, "keys"), 0.0f); test::set (p, ids::source (1, "root"), 57.0f); }
static test::Shot fixedAll ("sources-fixed", fixedPitch);
static test::Shot fixedSmall ("sources-fixed75", fixedPitch, {}, 0.75f);
static test::Shot fixedLarge ("sources-fixedlarge", fixedPitch, openLarge);
static test::Shot fixedEditor ("sources-fixededitor", fixedPitch, [] (StSynthEditor& e) { e.showContentEditor (1); });
static test::Shot allOff ("sources-off", off, showAll, 1.0f, 40, true);
static test::Shot large ("sources-large", demo, openLarge);
static test::Shot largeSmall ("sources-large75", demo, openLarge, 0.75f);
