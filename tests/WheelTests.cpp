#include "Harness.h"
#include <st_shell/testing/st_gestures.h>
#include <st_shell/testing/st_window.h>

// The wheel as the system sends it, through the window and with the mouse at rest: what it turns may move away from under the
// pointer, or something else may come there, and every notch still reaches what the first one did.
using namespace stsynth;
using test::check;

namespace
{
using Mods = juce::ModifierKeys;

struct Window
{
    test::InitSynth p;
    st::testing::Window screen { StSynthEditor::designWidth, StSynthEditor::designHeight };
    StSynthEditor* ed = nullptr;
    Window()
    {
        test::open (p);
        test::pumpUntilReady (p);
        screen.addAndMakeVisible (ed = dynamic_cast<StSynthEditor*> (p.createEditor()));
        ed->setSize (StSynthEditor::designWidth, StSynthEditor::designHeight);
        frames (40);
    }
    void frame() { st::pumpMessages (0.001); ed->tick (1.0 / 60.0); }
    void frames (int n) { for (int i = 0; i < n; ++i) frame(); }
    void turn (juce::Component& c, juce::Point<float> at, int notches, int mods = 0, float up = 0.25f) { st::testing::turnWheel (c, at, notches, [this] { frame(); }, mods, up); }
    /** The turn before is over. */
    void pause() { juce::Thread::sleep (st::WheelTurn::pauseMs + 20); frames (20); }
    void forget() { st::StateUndoManager::takeValuesOf (&p.undoManager); p.undoManager.clearUndoHistory(); }
    int steps() { st::StateUndoManager::takeValuesOf (&p.undoManager); return p.undoManager.getUndoDescriptions().size(); }
    juce::Component& find (const std::function<bool (juce::Component&)>& fits, const juce::String& what)
    {
        std::vector<juce::Component*> s { ed };
        while (! s.empty()) { auto* c = s.back(); s.pop_back(); if (fits (*c)) return *c; for (auto* k : c->getChildren()) s.push_back (k); }
        check (false, what + " is there");
        return *ed;
    }
    juce::Component& named (const juce::String& id) { return find ([&] (auto& c) { return c.getComponentID() == id; }, id); }
    juce::Component& controlOf (const juce::String& id)
    {
        return find ([&] (auto& c) { auto* k = dynamic_cast<st::ParameterControl*> (&c); return k != nullptr && k->getParameter().getParameterID() == id; }, id);
    }
};
bool near (float a, float b, float by) { return std::abs (a - b) <= by; }
}

static test::Suite everyControl ("Wheel: every control keeps it while the mouse rests", []
{
    Window w;
    auto look = [&] (const juce::String& where, int least, int mods = 0)
    {
        w.frames (30);
        // the panel in front, or else all there is
        juce::Component* at = w.ed;
        for (auto* all : w.ed->getChildren()) for (auto* c : all->getChildren()) if (dynamic_cast<st::Popover*> (c) != nullptr && c->isVisible()) at = c;
        const int n = st::testing::checkWheel (w.p, *at, [&] { w.frame(); }, [&] (bool ok, const juce::String& what) { check (ok, where + ", " + what); }, mods);
        check (n >= least, where + ": " + juce::String (n) + " controls take it");
    };
    for (auto [name, v] : { std::pair ("Chord", ViewKind::chord), { "Blend", ViewKind::blend }, { "Home", ViewKind::home } }) { w.ed->showView (v); look (name, 20); }
    look ("Home, Shift", 20, Mods::shiftModifier);
    for (int f = 0; f < kNumFx; ++f) { w.ed->showEffect ((Fx) f, w.named ("fxTile" + juce::String (f))); look (fxNames()[f], 2); }
    for (int t = 0; t < 4; ++t) { test::set (w.p, ids::source (0, "type"), (float) t); w.ed->showContentEditor (0); look ("Editor " + juce::String (t), 1); }
});

static test::Suite points ("Wheel: a point of the EQ keeps it while the mouse rests", []
{
    Window w;
    w.ed->showEffect (Fx::eq, w.named ("fxTile5"));
    w.frames (30);
    auto& curve = w.named ("eqCurve");
    const juce::String gains[] = { ids::fx (Fx::eq, "lowgain"), ids::fx (Fx::eq, "midq"), ids::fx (Fx::eq, "highgain") };
    const float hz[] = { 120.0f, 1000.0f, 7000.0f };
    auto at = [&] (int b) { return juce::Point<float> ((float) curve.getWidth() * std::log2 (hz[b] / 20.0f) / 9.9657843f, (float) curve.getHeight() * 0.5f); };
    for (int mods : { 0, (int) Mods::shiftModifier })
        for (int b = 0; b < 3; ++b)
        {
            for (int i = 0; i < 3; ++i) test::set (w.p, gains[i], i == 1 ? 1.0f : 0.0f);
            test::set (w.p, ids::fx (Fx::eq, "lowfreq"), hz[0]); test::set (w.p, ids::fx (Fx::eq, "midfreq"), hz[1]); test::set (w.p, ids::fx (Fx::eq, "highfreq"), hz[2]);
            w.pause();
            w.forget();
            const int next = (b + 1) % 3;
            const float rest = test::get (w.p, gains[next]);
            w.turn (curve, at (b), 60, mods);
            const float now = test::get (w.p, gains[b]), share = mods != 0 ? st::feel::wheelFine : 1.0f;
            check (b == 1 ? now > 1.0f : near (now, 12.0f * share, 0.03f), gains[b] + ", 60 notches: " + juce::String (now));
            check (near (test::get (w.p, gains[next]), rest, 0.0f) && w.steps() == 1, "the others stay, one step: " + juce::String (w.steps()));
            w.turn (curve, at (next), 1, mods);
            check (test::get (w.p, gains[next]) > rest && near (test::get (w.p, gains[b]), now, 0.0f), "over another point, at once: that one");
        }
});

static test::Suite table ("Wheel: the modulation table scrolls where there is more of it, else a depth turns", []
{
    Window w;
    for (int t = 0; t < 4; ++t) w.p.patch.setRoute ({ srcLfo, target::firstFx + t, 0.0f });
    w.ed->showMatrix();
    w.frames (30);
    const juce::Point<float> depth (430.0f, 12.0f), value (520.0f, 12.0f);
    auto depthOf = [&] (int i) { return w.p.patch.getRoutes()[(size_t) i].depth; };
    auto tip = [&] (juce::Component& c) { return dynamic_cast<juce::TooltipClient&> (c).getTooltip(); };
    auto& row = w.named ("route2");
    w.forget();
    w.turn (row, depth, 60);
    check (near (depthOf (1), 0.6f, 0.002f) && near (depthOf (0), 0.0f, 0.0f) && near (depthOf (2), 0.0f, 0.0f) && w.steps() == 1, "60 notches: " + juce::String (depthOf (1)) + " in " + juce::String (w.steps()) + " steps");
    check (tip (row).contains ("wheel"), tip (row));
    w.turn (w.named ("route3"), value, 1);
    check (near (depthOf (2), 0.01f, 0.0001f) && near (depthOf (1), 0.6f, 0.002f), "over another, at once: that one");

    for (int t = 4; t < 24; ++t) w.p.patch.setRoute ({ srcLfo, target::firstFx + t, 0.0f });
    w.pause();
    auto& view = *w.named ("route1").findParentComponentOfClass<juce::Viewport>();
    const auto routes = w.p.patch.getRoutes();
    w.forget();
    for (auto at : { depth, value, juce::Point<float> (100.0f, 12.0f) })
    {
        view.setViewPosition (0, 0);
        w.pause();
        w.turn (w.named ("route5"), at, 3, 0, -0.25f);
        check (view.getViewPositionY() > 20, "a longer list scrolls: " + juce::String (view.getViewPositionY()));
        check (! tip (w.named ("route9")).contains ("wheel") && ! tip (w.named ("route5")).contains ("wheel"), "and no tooltip says otherwise");
    }
    const auto now = w.p.patch.getRoutes();
    bool same = now.size() == routes.size();
    for (size_t i = 0; same && i < now.size(); ++i) same = juce::exactlyEqual (now[i].depth, routes[i].depth);
    check (same && w.steps() == 0, "and no depth changes");
});

static test::Suite footer ("Wheel: the footer's fields take it, and keep it when their text gets shorter", []
{
    Window w;
    for (auto [id, from, notches, up, to] : { std::tuple<const char*, float, int, float, float> { "v_voices", 16.0f, 12, 0.25f, 4.0f }, { "v_voices", 4.0f, 12, -0.25f, 16.0f }, { "v_mode", 0.0f, 1, -0.25f, 1.0f }, { "v_mode", 1.0f, 3, 0.25f, 0.0f },
                                              { "v_quality", 0.0f, 2, -0.25f, 2.0f }, { "v_quality", 2.0f, 1, 0.25f, 1.0f }, { "v_warmth", 100.0f, 60, -0.25f, 70.0f }, { "out_gain", -10.0f, 60, 0.25f, 2.0f }, { "v_tuning", 440.0f, 60, 0.25f, 452.0f } })
        for (bool end : { false, true })
        {
            test::set (w.p, id, from);
            w.pause();
            w.forget();
            auto& field = w.controlOf (id);
            w.turn (field, { end ? (float) field.getWidth() - 2.0f : 2.0f, 16.0f }, notches, 0, up);
            const auto& range = w.p.param (id).getNormalisableRange();
            check (near (test::get (w.p, id), juce::String (id) == "v_tuning" ? juce::jlimit (range.start, range.end, 440.0f + 0.3f * (range.end - range.start)) : to, 0.06f) && w.steps() == 1,
                   juce::String (id) + (end ? " at its end: " : ": ") + juce::String (test::get (w.p, id)) + " in " + juce::String (w.steps()) + " steps");
        }
    // and once the pointer has gone, it is as wide as its text again
    test::set (w.p, "v_voices", 16.0f);
    w.pause();
    auto& voices = w.controlOf ("v_voices");
    const int wide = voices.getWidth();
    w.turn (voices, { 8.0f, 16.0f }, 12);
    check (voices.getWidth() == wide, "its room stays under the pointer");
    w.turn (*w.ed, { 640.0f, 300.0f }, 1, Mods::ctrlModifier);
    w.frames (3);
    check (voices.getWidth() < wide, "and is given back: " + juce::String (wide) + " to " + juce::String (voices.getWidth()));
});
