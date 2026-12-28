#include "Harness.h"
#include <st_shell/testing/st_gestures.h>

/*  States of the envelopes and LFOs. The engine may not tell where the notes are: `voices` puts them where the design has them. */

using namespace stsynth;

static void voices (StSynthEditor& e)
{
    auto& f = e.getProcessor().engine.feedback;
    static constexpr float phases[] = { 0.2f, 0.33f, 0.46f, 0.6f };
    for (size_t i = 0; i < 4; ++i)
    {
        auto& v = f.voices[i];
        v.sounding = true;
        for (auto& p : v.lfoPhase) p = phases[i];
        for (size_t k = 0; k < (size_t) kNumEnvs; ++k) { v.envStage[k] = i == 3 ? 3 : 4; v.envPlace[k] = 0.15f; v.env[k] = i == 3 ? 0.77f : 0.5f; }
    }
    f.newest = 3;
}
static void shape (StSynthProcessor& p, int kind) { p.presets.loadPreset (1); test::set (p, ids::lfo (0, "shape"), (float) kind); }

static test::Shot design ("mod-design", [] (StSynthProcessor& p) { p.presets.loadPreset (1); p.uiState.setProperty ("shown_env", 1, nullptr); }, voices);
static test::Shot small ("mod-small", [] (StSynthProcessor& p) { p.presets.loadPreset (1); p.uiState.setProperty ("shown_env", 1, nullptr); }, voices, 0.75f);
static test::Shot plain ("mod-init", {}, voices);
static test::Shot others ("mod-others", [] (StSynthProcessor& p)
{
    p.presets.loadPreset (1);
    p.uiState.setProperty ("shown_env", 3, nullptr);
    p.uiState.setProperty ("shown_lfo", 7, nullptr);
    p.uiState.setProperty ("shown_lfogrid", 12, nullptr);
    test::set (p, ids::env (3, "a"), 12345.0f); test::set (p, ids::env (3, "h"), 4870.0f); test::set (p, ids::env (3, "d"), 18760.0f); test::set (p, ids::env (3, "s"), 1.2f); test::set (p, ids::env (3, "r"), 9990.0f);
    test::set (p, ids::env (3, "ac"), 60.0f);
    test::set (p, ids::lfo (7, "sync"), 0); test::set (p, ids::lfo (7, "rate"), 12.35f); test::set (p, ids::lfo (7, "rise"), 9870.0f); test::set (p, ids::lfo (7, "phase"), 360.0f);
    test::set (p, ids::lfo (7, "smooth"), 100.0f); test::set (p, ids::lfo (7, "shape"), 1); test::set (p, ids::lfo (7, "mode"), 2); test::set (p, ids::lfo (7, "voice"), 0);
    p.patch.setRoute ({ srcLfo, target::lfoRate (7), 0.3f, true, true });
    p.patch.setRoute ({ srcLfo + 7, target::env (3, target::release), -0.3f, false, true });
});
static test::Shot steps ("mod-steps", [] (StSynthProcessor& p) { shape (p, (int) LfoShape::steps); p.patch.setRoute ({ srcMacro, target::lfoRate (0), 0.3f, true, true }); test::set (p, ids::env (0, "s"), 0.0f); }, voices);
static test::Shot drift ("mod-drift", [] (StSynthProcessor& p) { shape (p, (int) LfoShape::drift); }, voices);

static void hover (juce::Component& root, const juce::String& id, juce::Point<float> at, int mods = 0)
{
    if (root.getComponentID() == id)
    {
        const auto e = st::testing::mouseEvent (root, at, 1, mods);
        root.mouseEnter (e);
        root.mouseMove (e);
    }
    for (auto* child : root.getChildren()) hover (*child, id, at, mods);
}
static test::Shot onLine ("mod-hover", [] (StSynthProcessor& p) { p.presets.loadPreset (1); p.uiState.setProperty ("shown_env", 1, nullptr); }, [] (StSynthEditor& e)
{
    hover (e, "env-curve", { 230.0f, 60.0f }, juce::ModifierKeys::altModifier);
    hover (e, "lfo-shape", { 251.0f, 20.0f });
});
static test::Shot onShape ("mod-hoverready", [] (StSynthProcessor& p) { shape (p, (int) LfoShape::sine); }, [] (StSynthEditor& e) { hover (e, "lfo-shape", { 46.0f, 20.0f }); });
