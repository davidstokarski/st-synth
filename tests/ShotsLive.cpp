#include "Harness.h"

/*  Sounds for looking at the sources' pictures while they play: --film <dir> --phrase <text> --shot "live ..."; and the window without any. */

using namespace stsynth;

namespace
{
    using test::set;
    void flatten (StSynthEditor& e) { for (int s = 0; s < kNumSources; ++s) e.setShown (ids::source (s, "flat"), 1); }
    void plain (StSynthProcessor& p, int s, SourceType type, float position)
    {
        for (auto [id, v] : { std::pair<const char*, float> { "on", 1.0f }, { "type", (float) (int) type }, { "pos", position }, { "unison", 1.0f }, { "random", 0.0f }, { "level", 80.0f }, { "w1t", 0.0f }, { "w2t", 0.0f } })
            set (p, ids::source (s, id), v);
    }
    /** All four play a table, nothing else moves. */
    void tables (StSynthProcessor& p, std::initializer_list<std::pair<const char*, float>> which)
    {
        p.presets.loadPreset (0);
        int s = 0;
        for (auto [name, position] : which)
        {
            auto c = p.patch.getContent (s);
            c.table = juce::String ("factory:") + name;
            p.patch.setContent (s, c);
            plain (p, s++, SourceType::wavetable, position);
        }
    }
    void level (StSynthProcessor& p, float v) { for (int s = 0; s < kNumSources; ++s) set (p, ids::source (s, "level"), v); }
    void amp (StSynthProcessor& p, float a, float d, float s, float r) { set (p, ids::env (0, "a"), a); set (p, ids::env (0, "d"), d); set (p, ids::env (0, "s"), s); set (p, ids::env (0, "r"), r); }
    void three (StSynthProcessor& p) { tables (p, { { "Vowel Fold", 55.0f }, { "Velvet Saw", 60.0f }, { "Basic Shapes", 66.7f }, { "Harmonic Climb", 60.0f } }); }
    void corners (StSynthProcessor& p) { tables (p, { { "Harmonic Climb", 100.0f }, { "Paper Fold", 0.0f }, { "Comb Stack", 97.0f }, { "Bit Ladder", 50.0f } }); }
    void warps (StSynthProcessor& p)
    {
        tables (p, { { "Vowel Fold", 55.0f }, { "Basic Shapes", 0.0f }, { "Glass Ratio", 50.0f }, { "Iron Bell", 30.0f } });
        set (p, "a_w1t", (float) (int) Warp::sync); set (p, "a_w1", 60.0f);
        set (p, "b_w1t", (float) (int) Warp::fmC);  set (p, "b_w1", 45.0f);
        set (p, "c_w1t", (float) (int) Warp::fold); set (p, "c_w1", 60.0f);
        set (p, "d_w1t", (float) (int) Warp::fmA);  set (p, "d_w1", 30.0f);
    }
    /** One of each type, equally loud. */
    void family (StSynthProcessor& p)
    {
        const auto& all = p.presets.getPresets();
        const auto found = std::find_if (all.begin(), all.end(), [] (const auto& x) { return x.isFactory && x.name == "Velvet Engine"; });
        if (found != all.end()) p.presets.loadPreset ((int) (found - all.begin()));
        set (p, ids::blend ("on"), 0.0f);
        set (p, ids::strum ("time"), 0.0f);
        for (int s = 0; s < kNumSources; ++s) set (p, ids::source (s, "level"), 75.0f);
        set (p, ids::source (3, "level"), 100.0f);
    }

    void velvet (StSynthProcessor& p) { p.presets.loadPreset (1); }
    template <ViewKind view> void show (StSynthEditor& e) { e.showView (view); }

    /** The window in silence, and with notes held. */
    const test::Shot windows[] {
        { "rest-home",    velvet, {}, 1.0f, 60, true },
        { "rest-home75",  velvet, {}, 0.75f, 60, true },
        { "rest-chord",   velvet, show<ViewKind::chord>, 1.0f, 60, true },
        { "rest-chord75", velvet, show<ViewKind::chord>, 0.75f, 60, true },
        { "rest-blend",   velvet, show<ViewKind::blend>, 1.0f, 60, true },
        { "rest-blend75", velvet, show<ViewKind::blend>, 0.75f, 60, true },
        { "blend-notes75", velvet, show<ViewKind::blend>, 0.75f, 150 },
    };
    const test::Shot all[] {
        { "live tables",       three },
        { "live tables flat",  three, flatten },
        { "live pluck",        [] (auto& p) { three (p); amp (p, 0.0f, 700.0f, 0.0f, 200.0f); } },
        { "live pluck flat",   [] (auto& p) { three (p); amp (p, 0.0f, 700.0f, 0.0f, 200.0f); }, flatten },
        { "live warps",        warps },
        { "live warps flat",   warps, flatten },
        { "live corners",      corners },
        { "live quiet",        [] (auto& p) { three (p); level (p, 14.0f); } },
        { "live loud",         [] (auto& p) { three (p); level (p, 100.0f); } },
        { "live family",       family },
        { "live family flat",  family, flatten },
        { "live family pluck", [] (auto& p) { family (p); amp (p, 0.0f, 700.0f, 0.0f, 200.0f); } },
    };
}
