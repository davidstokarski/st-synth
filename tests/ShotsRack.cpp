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
static test::Shot extremes ("rack-extremes", [] (StSynthProcessor& p)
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
});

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
