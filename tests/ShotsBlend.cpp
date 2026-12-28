#include "Harness.h"
#include <st_shell/testing/st_gestures.h>

/*  More states of the Blend page for --snapshot. */

using namespace stsynth;

namespace
{
    juce::Component* find (juce::Component& c, const juce::String& id)
    {
        if (c.getComponentID() == id) return &c;
        for (auto* child : c.getChildren()) if (auto* f = find (*child, id)) return f;
        return nullptr;
    }
    std::function<void (StSynthProcessor&)> with (std::vector<std::pair<juce::String, float>> values)
    {
        return [values] (StSynthProcessor& p) { p.presets.loadPreset (1); for (auto& [id, v] : values) test::set (p, id, v); };
    }
    void showBlend (StSynthEditor& e) { e.showView (ViewKind::blend); }
    void openAndPress (StSynthEditor& e, const char* id) { showBlend (e); if (auto* c = find (e, id)) st::testing::click (*c, c->getLocalBounds().getCentre().toFloat()); }
    float is (PathType t) { return (float) (int) t; }
}

static test::Shot drawing ("blend-draw", with ({}), [] (StSynthEditor& e) { openAndPress (e, "blend-draw"); });
static test::Shot init ("blend-init", {}, showBlend);
static test::Shot still ("blend-still", with ({ { ids::blend ("path"), is (PathType::still) }, { ids::blend ("wander"), 0.0f } }), showBlend);
static test::Shot circle ("blend-circle", with ({ { ids::blend ("path"), is (PathType::circle) }, { ids::filter (0, "on"), 0.0f } }), showBlend);
static test::Shot eight ("blend-eight", with ({ { ids::blend ("path"), is (PathType::eight) } }), showBlend);
static test::Shot wander ("blend-wander", with ({ { ids::blend ("path"), is (PathType::wander) } }), showBlend);
static test::Shot vector ("blend-vector", with ({ { ids::blend ("mode"), 2.0f }, { ids::source (1, "on"), 0.0f } }), showBlend);
static test::Shot solo ("blend-solo", with ({}), [] (StSynthEditor& e) { openAndPress (e, "blend-solo-C"); });
static test::Shot chance ("blend-random", with ({}), [] (StSynthEditor& e) { openAndPress (e, "blend-random"); });
/** Hills at the edges and on top of each other, other types of sources, the longest texts. */
static test::Shot edges ("blend-edges", [] (StSynthProcessor& p)
{
    with ({ { "bl_ax", 0.0f }, { "bl_ay", 0.0f }, { "bl_bx", 1.0f }, { "bl_by", 1.0f }, { "bl_cx", 0.5f }, { "bl_cy", 0.5f }, { "bl_dx", 0.56f }, { "bl_dy", 0.55f },
            { "a_type", 2.0f }, { "a_level", 0.0f }, { "b_type", 0.0f }, { "b_w1t", (float) (int) Warp::ringSub }, { "b_w2t", (float) (int) Warp::quantise }, { "c_w1t", 0.0f },
            { "d_type", 1.0f }, { "d_w1t", 0.0f }, { "d_w2t", 0.0f }, { "bl_smooth", 0.0f }, { "bl_div", 6.0f }, { "bl_follow", 2.0f }, { "bl_offset", 0.0f } }) (p);
    auto c = p.patch.getContent (1);
    c.table = "/Users/someone/Music/A very long file name of a loop that goes on and on (take 12).wav";
    p.patch.setContent (1, c);
}, showBlend);
/** Sharps and flats: names of the notes on the map, and the scale at the left of the keys. */
static test::Shot named ("blend-sharps", [] (StSynthProcessor& p)
{
    with ({ { "key", 6.0f }, { "scale", 6.0f }, { "scale_on", 1.0f }, { "bl_offset", 60.0f } }) (p);
    for (int n : { 54, 58, 61, 66 }) p.playNote (n, 0.8f, true);
}, showBlend, 1.0f, 60, true);
/** Four notes on their way: some seconds of sound with the window open, in frames as short as on a screen. */
static void onTheirWay (StSynthEditor& e)
{
    showBlend (e);
    juce::AudioBuffer<float> b (2, 400);
    for (int frame = 0; frame < 240; ++frame)
    {
        for (int k = 0; k < 2; ++k) { juce::MidiBuffer none; e.getProcessor().processBlock (b, none); }
        e.tick (1.0 / 60.0);
    }
}
static const auto running = with ({ { "bl_div", 7.0f }, { "bl_follow", 1.0f }, { "bl_wander", 0.0f } });
static test::Shot notesShot ("blend-notes", running, onTheirWay, 1.0f, 8);
static test::Shot notesSmall ("blend-notes75", running, onTheirWay, 0.75f, 8);
/** The mouse in the middle of things: over a hill, a point chosen; and while a line is drawn. */
static test::Shot hover ("blend-hover", with ({}), [] (StSynthEditor& e)
{
    showBlend (e);
    e.tick (0.02);
    if (auto* map = find (e, "blend-map"))
    {
        const auto p = e.getProcessor().patch.getPath().points[1];
        st::testing::click (*map, { p.x * 930.0f, p.y * 498.0f });
        map->mouseMove (st::testing::mouseEvent (*map, { test::get (e.getProcessor(), "bl_bx") * 930.0f, test::get (e.getProcessor(), "bl_by") * 498.0f }));
    }
}, 1.0f, 60, true);
static test::Shot stroke ("blend-stroke", with ({}), [] (StSynthEditor& e)
{
    openAndPress (e, "blend-draw");
    if (auto* map = find (e, "blend-map"))
    {
        map->mouseDown (st::testing::mouseEvent (*map, { 300.0f, 200.0f }));
        for (int i = 1; i <= 60; ++i) map->mouseDrag (st::testing::mouseEvent (*map, { 300.0f + 6.0f * (float) i, 200.0f + 90.0f * std::sin (0.1f * (float) i) }));
    }
}, 1.0f, 60, true);
