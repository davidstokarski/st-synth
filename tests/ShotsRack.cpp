#include "Harness.h"
#include <st_shell/testing/st_gestures.h>

/*  The bottom row of Home: the settings of every effect, and the panels in states the demo preset does not have. */

using namespace stsynth;

namespace
{
void demo (StSynthProcessor& p) { p.presets.loadPreset (1); }
juce::Component* find (juce::Component& root, const juce::String& id)
{
    if (root.getComponentID() == id) return &root;
    for (auto* c : root.getChildren()) if (auto* f = find (*c, id)) return f;
    return nullptr;
}
struct FxShots
{
    std::vector<std::unique_ptr<test::Shot>> shots;
    std::vector<juce::String> names;
    FxShots()
    {
        static constexpr const char* const id[] = { "rack-drive", "rack-chorus", "rack-phaser", "rack-delay", "rack-reverb", "rack-eq", "rack-comp", "rack-width" };
        for (int f = 0; f < kNumFx; ++f)
            shots.push_back (std::make_unique<test::Shot> (id[f], demo, [f] (StSynthEditor& e) { if (auto* t = find (e, "fxTile" + juce::String (f))) e.showEffect ((Fx) f, *t); }, 1.0f, 90));
    }
};
}

static FxShots effects;
/** The types that look different, in the settings and in the tile. */
struct TypeShots
{
    std::vector<std::unique_ptr<test::Shot>> shots;
    TypeShots()
    {
        auto add = [this] (const char* id, Fx f, int type, std::vector<std::pair<const char*, float>> values, float scale = 1.0f)
        {
            shots.push_back (std::make_unique<test::Shot> (id, [f, type, values] (StSynthProcessor& p)
            {
                demo (p);
                test::set (p, ids::fx (f, "on"), 1);
                test::set (p, ids::fx (f, "type"), (float) type);
                for (auto& [what, v] : values) test::set (p, ids::fx (f, what), v);
            }, [f] (StSynthEditor& e) { if (auto* t = find (e, "fxTile" + juce::String ((int) f))) e.showEffect (f, *t); }, scale, 90));
        };
        add ("rack-type-dimension", Fx::chorus, (int) ChorusType::dimension, { { "mix", 60 }, { "depth", 50 } });
        add ("rack-type-vintage75", Fx::chorus, (int) ChorusType::vintage, { { "mix", 60 }, { "depth", 60 } }, 0.75f);
        add ("rack-type-bucket75", Fx::delay, (int) DelayType::bucket, { { "mix", 100 }, { "feedback", 70 }, { "duck", 100 } }, 0.75f);
        add ("rack-type-clean", Fx::delay, (int) DelayType::clean, { { "feedback", 70 } });
        add ("rack-type-cloud", Fx::delay, (int) DelayType::cloud, { { "feedback", 75 }, { "width", 40 } });
        add ("rack-type-halo", Fx::reverb, (int) ReverbType::halo, { { "decay", 5 }, { "size", 70 } });
        add ("rack-type-nebula75", Fx::reverb, (int) ReverbType::nebula, { { "decay", 12 }, { "size", 90 }, { "duck", 60 } }, 0.75f);
    }
};
static TypeShots types;
static test::Shot effectSmall ("rack-eq75", demo, [] (StSynthEditor& e) { if (auto* t = find (e, "fxTile5")) e.showEffect (Fx::eq, *t); }, 0.75f, 90);
static test::Shot freeDelay ("rack-freetime", [] (StSynthProcessor& p)
{
    demo (p);
    test::set (p, ids::fx (Fx::delay, "sync"), 0);
    test::set (p, ids::fx (Fx::delay, "time"), 1250);
    test::set (p, ids::fx (Fx::delay, "feedback"), 95);
}, [] (StSynthEditor& e) { if (auto* t = find (e, "fxTile3")) e.showEffect (Fx::delay, *t); });

static test::Shot longDelay ("rack-longdelay", [] (StSynthProcessor& p)
{
    struct Slow : juce::AudioPlayHead { juce::Optional<PositionInfo> getPosition() const override { PositionInfo i; i.setBpm (20.0); return i; } };
    static Slow slow;
    demo (p);
    p.setPlayHead (&slow);
    test::set (p, ids::fx (Fx::delay, "div"), 0);
    test::set (p, ids::fx (Fx::delay, "feedback"), 70);
}, [] (StSynthEditor& e) { if (auto* t = find (e, "fxTile3")) e.showEffect (Fx::delay, *t); });

static void manyRoutes (StSynthProcessor& p)
{
    demo (p);
    for (int s = 0; s < kNumModSources; ++s) for (int k = 0; k < 4; ++k)
        p.patch.setRoute ({ s, (s * 7 + k * 23) % target::count, (float) ((s * 13 + k * 31) % 200 - 100) * 0.01f, k == 1, k != 2 });
}
static test::Shot matrixEmpty ("rack-matrix-empty", {}, [] (StSynthEditor& e) { e.showMatrix(); });
static test::Shot matrixFull ("rack-matrix-full", manyRoutes, [] (StSynthEditor& e) { e.showMatrix(); });
static test::Shot matrixSorted ("rack-matrix-sorted75", manyRoutes, [] (StSynthEditor& e) { e.setShown ("matrixSort", 2); e.showMatrix(); }, 0.75f);

/** The longest texts, all sixteen voices, every effect on at its ends. */
static void atTheEnds (StSynthProcessor& p)
{
    demo (p);
    for (int m = 0; m < kNumMacros; ++m)
    {
        p.patch.setMacroName (m, m % 2 == 0 ? "Filter and reverb" : "Wobble");
        test::set (p, ids::macro (m), 100);
        p.patch.setRoute ({ srcMacro + m, target::fx (target::driveAmount), 0.3f, false, true });
    }
    test::set (p, ids::voice ("voices"), 16);
    test::set (p, ids::voice ("curve"), -100);
    test::set (p, ids::voice ("legato"), 1);
    for (int f = 0; f < kNumFx; ++f) test::set (p, ids::fx ((Fx) f, "on"), 1);
    for (auto fx : { Fx::drive, Fx::chorus, Fx::phaser, Fx::delay, Fx::reverb, Fx::comp }) test::set (p, ids::fx (fx, "mix"), 100);
    for (auto* id : { "glide", "bend", "warmth" }) test::set (p, ids::voice (id), 1.0e6f);
    test::set (p, ids::voice ("tuning"), 443.3f);
    test::set (p, ids::outGain, -12.5f);
    test::set (p, ids::fx (Fx::drive, "amount"), 100);
    test::set (p, ids::fx (Fx::chorus, "depth"), 100);
    test::set (p, ids::fx (Fx::phaser, "depth"), 100);
    test::set (p, ids::fx (Fx::delay, "feedback"), 90);
    test::set (p, ids::fx (Fx::reverb, "decay"), 12);
    test::set (p, ids::fx (Fx::reverb, "size"), 100);
    test::set (p, ids::fx (Fx::eq, "lowgain"), 18);
    test::set (p, ids::fx (Fx::eq, "highgain"), -18);
    test::set (p, ids::fx (Fx::comp, "amount"), 100);
    test::set (p, ids::fx (Fx::width, "width"), 200);
}
static test::Shot extremes ("rack-extremes", atTheEnds);
static test::Shot extremesSmall ("rack-extremes75", atTheEnds, {}, 0.75f);

/** A tile and a bar in the hand. */
static test::Shot held ("rack-held", demo, [] (StSynthEditor& e)
{
    auto pull = [&e] (const char* id, juce::Point<float> from, float by)
    {
        auto* c = find (e, id);
        if (c == nullptr) return;
        c->mouseDown (st::testing::mouseEvent (*c, from));
        const auto now = juce::Time::getCurrentTime();
        c->mouseDrag ({ juce::Desktop::getInstance().getMainMouseSource(), from.translated (by, 0.0f), juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, c, c, now, from, now, 1, true });
    };
    pull ("fxTile1", { 40.0f, 36.0f }, 143.0f);
    pull ("fxBar4", { 10.0f, 5.0f }, 20.0f);
    pull ("velocityCurve", { 20.0f, 20.0f }, 0.0f);
});
