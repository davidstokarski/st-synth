#include "Harness.h"
#include <st_shell/testing/st_gestures.h>

/*  The Blend page: what the mouse does to the map, the path and the sources, and that one step of undo takes it back. */

using namespace stsynth;

namespace
{
/** Counts what a component asks to have drawn again. */
struct RepaintCounter : juce::CachedComponentImage
{
    int count = 0;
    void paint (juce::Graphics&) override {}
    bool invalidateAll() override { ++count; return true; }
    bool invalidate (const juce::Rectangle<int>& r) override { ++count; where << r.toString() << "  "; return true; }
    juce::String where;
    void releaseResources() override {}
};

using Values = std::vector<float>;
struct Page
{
    test::InitSynth p;
    std::unique_ptr<juce::AudioProcessorEditor> ed;
    explicit Page (int preset = 1) { test::open (p); p.presets.loadPreset (preset); open(); }
    void open()
    {
        ed.reset();
        ed.reset (p.createEditor());
        ed->setSize (StSynthEditor::designWidth, StSynthEditor::designHeight);
        editor().showView (ViewKind::blend);
        settle();
    }
    StSynthEditor& editor() { return dynamic_cast<StSynthEditor&> (*ed); }
    void frames (int n = 1) { for (int i = 0; i < n; ++i) editor().tick (1.0 / 60.0); }
    /** Lets change messages arrive and the pictures come to rest. */
    void settle() { st::pumpMessages (0.01); frames (90); }
    juce::Component* findOrNull (const juce::String& id)
    {
        std::vector<juce::Component*> stack { ed.get() };
        while (! stack.empty())
        {
            auto* c = stack.back();
            stack.pop_back();
            if (c->getComponentID() == id) return c;
            for (auto* child : c->getChildren()) stack.push_back (child);
        }
        return nullptr;
    }
    juce::Component& find (const juce::String& id)
    {
        auto* c = findOrNull (id);
        test::check (c != nullptr, id + " is there");
        return c != nullptr ? *c : *ed;
    }
    juce::Component& map() { return find ("blend-map"); }
    void press (const juce::String& id) { auto& c = find (id); st::testing::click (c, c.getLocalBounds().getCentre().toFloat()); settle(); }
    void undo() { p.undoLastStep(); settle(); }
    float get (const juce::String& id) { return test::get (p, id); }
    /** All that this page can change. */
    Values all()
    {
        Values v;
        for (auto* q : p.getParameters()) v.push_back (q->getValue());
        const auto path = p.patch.getPath();
        v.push_back ((float) path.count);
        for (int i = 0; i < path.count; ++i) { v.push_back (path.points[(size_t) i].x); v.push_back (path.points[(size_t) i].y); }
        return v;
    }
    /** Does it, sees that something changed, takes one step back and sees that nothing is left of it. */
    void once (const juce::String& what, const std::function<void()>& act, const std::function<void()>& look = {})
    {
        const auto before = all();
        act();
        settle();
        test::check (all() != before, what + ": changes something");
        if (look) look();
        undo();
        const auto after = all();
        bool same = after.size() == before.size();
        for (size_t i = 0; same && i < after.size(); ++i) same = std::abs (after[i] - before[i]) < 1.0e-4f;
        test::check (same, what + ": one step of undo brings it back");
    }
    void nothing (const juce::String& what, const std::function<void()>& act)
    {
        st::StateUndoManager::takeValuesOf (&p.undoManager);        // what the test itself has set
        const auto before = all();
        const auto steps = p.undoManager.getUndoDescriptions().size();
        act();
        settle();
        test::check (all() == before && p.undoManager.getUndoDescriptions().size() == steps, what + ": changes nothing and makes no step");
    }
};

juce::Point<float> at (float x, float y) { return { x * 930.0f, y * 498.0f }; }
juce::Point<float> at (MapPoint p) { return at (p.x, p.y); }
juce::MouseEvent event (juce::Component& c, juce::Point<float> p, juce::Point<float> down, int mods, bool dragged)
{
    const auto now = juce::Time::getCurrentTime();
    return { juce::Desktop::getInstance().getMainMouseSource(), p, juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | mods), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, now, down, now, 1, dragged };
}
/** Presses at the first place, passes the others, lets go at the last; `between` runs once on the way. */
void stroke (juce::Component& c, const std::vector<juce::Point<float>>& way, int mods = 0, const std::function<void()>& between = {})
{
    c.mouseDown (event (c, way[0], way[0], mods, false));
    for (size_t i = 1; i < way.size(); ++i)
        for (int k = 1; k <= 8; ++k)
        {
            c.mouseDrag (event (c, way[i - 1] + (way[i] - way[i - 1]) * ((float) k / 8.0f), way[0], mods, true));
            if (between && i == 1 && k == 4) between();
        }
    c.mouseUp (event (c, way.back(), way[0], mods, true));
}
bool near (float a, float b, float by) { return std::abs (a - b) <= by; }
MapPoint hill (Page& w, char s) { return { w.get ("bl_" + juce::String::charToString ((juce::juce_wchar) s) + "x"), w.get ("bl_" + juce::String::charToString ((juce::juce_wchar) s) + "y") }; }
std::array<bool, 4> sounding (Page& w) { return { w.get ("a_on") > 0.5f, w.get ("b_on") > 0.5f, w.get ("c_on") > 0.5f, w.get ("d_on") > 0.5f }; }
}

static test::Suite hills ("Blend: hills", []
{
    Page w;
    const auto a = hill (w, 'a');
    w.once ("drag of a hill", [&] { stroke (w.map(), { at (a), at (a) + juce::Point<float> (93.0f, 49.8f) }); },
            [&] { const auto now = hill (w, 'a'); test::check (near (now.x, a.x + 0.1f, 0.003f) && near (now.y, a.y + 0.1f, 0.003f), "the hill is where the mouse let go"); });
    w.once ("drag over the edge", [&] { stroke (w.map(), { at (a), { -200.0f, 700.0f } }); }, [&] { test::check (near (hill (w, 'a').x, 0.0f, 0.0001f) && near (hill (w, 'a').y, 1.0f, 0.0001f), "the hill stays on the map"); });
    test::set (w.p, "bl_ax", 0.6f);
    w.settle();
    w.once ("Cmd-click", [&] { st::testing::click (w.map(), at (0.6f, a.y), juce::ModifierKeys::commandModifier); }, [&] { test::check (near (hill (w, 'a').x, w.p.param ("bl_ax").convertFrom0to1 (w.p.param ("bl_ax").getDefaultValue()), 0.001f), "the hill is back in its first place"); });
    test::set (w.p, "bl_ax", a.x);
    w.settle();
    w.nothing ("click on a hill", [&] { st::testing::click (w.map(), at (a)); });
    w.nothing ("click beside everything", [&] { st::testing::click (w.map(), at (0.5f, 0.95f)); });

    test::set (w.p, ids::blend ("on"), 0.0f);
    w.settle();
    w.once ("drag while the map is off", [&] { stroke (w.map(), { at (a), at (0.5f, 0.5f) }); }, [&] { test::check (w.get (ids::blend ("on")) > 0.5f, "the map is on"); });
    w.once ("click while the map is off", [&] { st::testing::click (w.map(), at (0.5f, 0.95f)); }, [&] { test::check (w.get (ids::blend ("on")) > 0.5f, "a click switches the map on"); });
    w.once ("a mode while the map is off", [&] { w.press ("blend-mode-1"); }, [&] { test::check (w.get (ids::blend ("on")) > 0.5f && near (w.get (ids::blend ("mode")), 1.0f, 0.01f), "Morph is chosen and on"); });
    w.once ("the ring", [&] { w.press ("blend-on"); }, [&] { test::check (w.get (ids::blend ("on")) > 0.5f, "the ring switches the map on"); });

    // a hill that lies under the buttons is taken hold of beside them, and they stay free
    for (auto& spot : { std::pair { juce::Point<float> (60.0f, 23.0f), juce::Point<float> (60.0f, 48.0f) }, { { 0.0f, 0.0f }, { 9.0f, 48.0f } }, { { 215.0f, 20.0f }, { 225.0f, 20.0f } }, { { 900.0f, 12.0f }, { 900.0f, 48.0f } }, { { 850.0f, 20.0f }, { 846.0f, 20.0f } } })
    {
        const auto place = spot.first, marker = spot.second;
        test::set (w.p, ids::blend ("on"), 1.0f);
        test::set (w.p, "bl_ax", place.x / 930.0f);
        test::set (w.p, "bl_ay", place.y / 498.0f);
        w.settle();
        const auto where = place.toString();
        test::check (w.map().getComponentAt (marker.toInt()) == &w.map(), "marker of " + where + " is free");
        w.once ("drag of a hill at " + where, [&] { stroke (w.map(), { marker, marker + juce::Point<float> (0.0f, 200.0f) }); },
                [&] { test::check (near (hill (w, 'a').y, (place.y + 200.0f) / 498.0f, 0.003f), "it follows the mouse from its own place"); });
    }
    const auto* top = w.map().getComponentAt (juce::Point<int> (60, 23));
    test::check (top != nullptr && top->getComponentID() == "blend-mode-0", "a button is never covered");
    test::set (w.p, "bl_ax", a.x);
    test::set (w.p, "bl_ay", a.y);

    test::set (w.p, ids::blend ("mode"), 2.0f);
    test::set (w.p, ids::blend ("on"), 1.0f);
    w.settle();
    w.nothing ("drag of a hill in Vector", [&] { stroke (w.map(), { { 100.0f, 100.0f }, { 300.0f, 200.0f } }); });
});

static test::Suite path ("Blend: path", []
{
    Page w;
    const auto first = w.p.patch.getPath();
    test::check (first.count >= 3 && (PathType) (int) w.get (ids::blend ("path")) == PathType::drawn, "the preset has a drawn path");
    const auto p2 = at (first.points[2]);
    w.once ("drag of a point", [&] { stroke (w.map(), { p2, p2 + juce::Point<float> (-40.0f, 60.0f) }); },
            [&] { const auto now = at (w.p.patch.getPath().points[2]); test::check (now.getDistanceFrom (p2 + juce::Point<float> (-40.0f, 60.0f)) < 1.0f, "the point is where the mouse let go"); });
    w.once ("double-click on a point", [&] { st::testing::doubleClick (w.map(), p2); }, [&] { test::check (w.p.patch.getPath().count == first.count - 1, "the point is gone"); });
    w.once ("Delete", [&] { st::testing::click (w.map(), p2); w.map().keyPressed (juce::KeyPress (juce::KeyPress::deleteKey)); }, [&] { test::check (w.p.patch.getPath().count == first.count - 1, "Delete removes the chosen point"); });

    const float smooth = w.get (ids::blend ("smooth")) * 0.01f;
    const auto on = at (blend::along (PathType::drawn, first, 0.62, smooth));
    w.once ("double-click on the line", [&] { st::testing::doubleClick (w.map(), on); }, [&]
    {
        const auto now = w.p.patch.getPath();
        test::check (now.count == first.count + 1, "there is one point more");
        int fresh = -1;
        for (int i = 0; i < now.count; ++i) if (fresh < 0 && (i >= first.count || at (now.points[(size_t) i]).getDistanceFrom (at (first.points[(size_t) i])) > 0.01f)) fresh = i;
        test::check (fresh >= 0 && at (now.points[(size_t) fresh]).getDistanceFrom (on) < 3.0f, "it lies where the click was, between its neighbours");
        float most = 0.0f;
        for (int i = 0; i < 100; ++i)
        {
            float least = 1.0e9f;
            for (int k = 0; k < 400; ++k) least = juce::jmin (least, at (blend::along (PathType::drawn, now, k / 400.0, smooth)).getDistanceFrom (at (blend::along (PathType::drawn, first, i / 100.0, smooth))));
            most = juce::jmax (most, least);
        }
        test::check (most < 25.0f, "the line stays about where it was (" + juce::String (most, 1) + ")");
    });

    // no fewer than two, no more than there is room for
    auto few = first;
    few.count = 2;
    w.p.patch.setPath (few);
    w.settle();
    w.nothing ("double-click on one of two points", [&] { st::testing::doubleClick (w.map(), at (few.points[0])); });
    PathData full;
    full.count = kMaxPathPoints;
    for (int i = 0; i < full.count; ++i) full.points[(size_t) i] = { 0.5f + 0.35f * std::cos (0.19635f * (float) i), 0.5f + 0.35f * std::sin (0.19635f * (float) i) };
    w.p.patch.setPath (full);
    w.settle();
    w.nothing ("double-click on the line of a full path", [&] { st::testing::doubleClick (w.map(), at (blend::along (PathType::drawn, full, 0.5 / kMaxPathPoints, smooth))); });

    w.once ("Clear", [&] { w.press ("blend-clear"); });
    w.once ("Random", [&] { w.press ("blend-random"); });

    // circle and eight: one handle for the size
    for (auto type : { PathType::circle, PathType::eight })
    {
        w.p.patch.setPath (first);
        test::set (w.p, ids::blend ("path"), (float) (int) type);
        w.settle();
        const auto handle = at (blend::along (type, first, 0.25, 1.0f));
        w.once ("size", [&] { stroke (w.map(), { handle, handle - juce::Point<float> (90.0f, 0.0f) }); },
                [&] { const auto now = at (blend::along (type, w.p.patch.getPath(), 0.25, 1.0f)); test::check (near (now.x, handle.x - 90.0f, 3.0f), "the handle follows the mouse (" + juce::String (now.x - handle.x, 1) + ")"); });
    }
    test::set (w.p, ids::blend ("path"), (float) (int) PathType::still);
    w.settle();
    w.once ("the still point", [&] { stroke (w.map(), { at (w.p.patch.getPath().points[0]), at (0.5f, 0.5f) }); }, [&] { test::check (near (w.p.patch.getPath().points[0].x, 0.5f, 0.002f), "it is in the middle"); });
});

static test::Suite brightEdges ("Blend: a path is as bright at the edge of the map as in its middle", []
{
    Page w;
    test::set (w.p, ids::blend ("path"), (float) (int) PathType::drawn);
    test::set (w.p, ids::blend ("smooth"), 0.0f);
    PathData drawn;
    for (const auto point : { MapPoint { 0.02f, 0.5f }, MapPoint { 0.5f, 0.03f }, MapPoint { 0.98f, 0.5f }, MapPoint { 0.5f, 0.97f }, MapPoint { 0.4f, 0.5f } }) drawn.points[(size_t) drawn.count++] = point;
    w.p.patch.setPath (drawn);
    w.settle();
    auto& map = w.map();
    const auto image = w.ed->createComponentSnapshot (w.ed->getLocalBounds(), true, 2.0f);
    std::vector<float> bright;                                                      // the ring of each handle
    for (int i = 0; i < drawn.count; ++i)
    {
        const auto at = w.ed->getLocalPoint (&map, juce::Point<float> (drawn.points[(size_t) i].x * (float) map.getWidth(), drawn.points[(size_t) i].y * (float) map.getHeight())) * 2.0f;
        float most = 0.0f;
        for (int a = 0; a < 64; ++a)
            for (float r : { 6.5f, 7.0f, 7.5f })
            {
                const float turn = (float) a / 64.0f * juce::MathConstants<float>::twoPi;
                most = juce::jmax (most, image.getPixelAt ((int) (at.x + r * std::cos (turn)), (int) (at.y + r * std::sin (turn))).getPerceivedBrightness());
            }
        bright.push_back (most);
    }
    for (size_t i = 0; i + 1 < bright.size(); ++i) test::check (bright[i] > bright.back() - 0.05f, "point " + juce::String (i + 1) + ": " + juce::String (bright[i], 2) + ", in the middle " + juce::String (bright.back(), 2));
});

static test::Suite draw ("Blend: draw", []
{
    Page w;
    test::set (w.p, ids::blend ("path"), (float) (int) PathType::circle);
    w.settle();
    std::vector<juce::Point<float>> way;
    for (int i = 0; i <= 60; ++i) { const float t = juce::MathConstants<float>::twoPi * (float) i / 61.0f; way.push_back (at (0.5f + (0.25f + 0.1f * std::cos (3.0f * t)) * std::cos (t), 0.5f + (0.25f + 0.1f * std::cos (3.0f * t)) * std::sin (t))); }
    w.press ("blend-draw");
    w.once ("a drawn line", [&] { stroke (w.map(), way); }, [&]
    {
        const auto now = w.p.patch.getPath();
        test::check ((PathType) (int) w.get (ids::blend ("path")) == PathType::drawn && now.count >= 6 && now.count <= 16, "it becomes the path, with few points (" + juce::String (now.count) + ")");
        float most = 0.0f;
        for (auto q : way) { float least = 1.0e9f; for (int k = 0; k < 600; ++k) least = juce::jmin (least, at (blend::along (PathType::drawn, now, k / 600.0, 0.6f)).getDistanceFrom (q)); most = juce::jmax (most, least); }
        test::check (most < 22.0f, "the path runs where it was drawn (" + juce::String (most, 1) + ")");
    });
    // one line only: the next drag moves again
    const auto a = hill (w, 'a');
    w.once ("drag after drawing", [&] { stroke (w.map(), { at (a), at (0.5f, 0.5f) }); }, [&] { test::check (near (hill (w, 'a').x, 0.5f, 0.003f), "the hill moves"); });
    w.press ("blend-draw");
    w.nothing ("a click instead of a line", [&] { st::testing::click (w.map(), at (0.4f, 0.4f)); });
    w.nothing ("Esc", [&] { w.map().keyPressed (juce::KeyPress (juce::KeyPress::escapeKey)); });
    w.press ("blend-draw");
    w.editor().showView (ViewKind::home);
    w.settle();
    w.editor().showView (ViewKind::blend);
    w.settle();
    w.once ("drag after a visit to Home", [&] { stroke (w.map(), { at (a), at (0.5f, 0.5f) }); }, [&] { test::check (near (hill (w, 'a').x, 0.5f, 0.003f), "the hill moves"); });
    w.once ("drag after Esc", [&] { stroke (w.map(), { at (a), at (0.5f, 0.5f) }); }, [&] { test::check (near (hill (w, 'a').x, 0.5f, 0.003f), "the hill moves"); });
});

static test::Suite solo ("Blend: solo", []
{
    Page w;
    test::set (w.p, "b_on", 0.0f);
    w.settle();
    using On = std::array<bool, 4>;
    const On before = sounding (w);
    test::check (before == On { true, false, true, true }, "A, C and D are on");
    w.once ("Solo", [&] { w.press ("blend-solo-C"); }, [&] { test::check (sounding (w) == On { false, false, true, false }, "only C is on"); });
    w.press ("blend-solo-C");
    w.press ("blend-solo-A");
    test::check (sounding (w) == On { true, false, false, false }, "from solo to solo: only A is on");
    w.open();
    w.press ("blend-solo-A");
    test::check (sounding (w) == before, "the second press brings all back, in a window opened anew too");
    w.undo();
    test::check (sounding (w) == On { true, false, false, false }, "undo of that is the solo again");
    w.press ("blend-solo-A");
    test::check (sounding (w) == before, "which still knows the others");

    // another preset meanwhile: its own sources stay as they are
    w.press ("blend-solo-D");
    w.p.presets.loadPreset (1);
    w.settle();
    const On fresh = sounding (w);
    test::check (fresh == On { true, true, true, true }, "the preset loaded during a solo has all its sources");
    w.press ("blend-solo-D");
    w.press ("blend-solo-D");
    test::check (sounding (w) == fresh, "and gets them back, not those of the preset before");
});

static test::Suite cards ("Blend: cards and dials", []
{
    Page w;
    // a slow drag gets a dial of names from one entry to the next
    for (auto* id : { "div", "follow" })
    {
        auto& d = w.find ("blend-" + juce::String (id));
        const auto from = d.getLocalBounds().getCentre().toFloat().withY (18.0f);
        const float was = w.get (ids::blend (id));
        w.once ("slow drag of " + juce::String (id), [&]
        {
            d.mouseDown (event (d, from, from, 0, false));
            for (int i = 1; i <= 120; ++i) d.mouseDrag (event (d, from - juce::Point<float> (0.0f, (float) i), from, 0, true));
            d.mouseUp (event (d, from - juce::Point<float> (0.0f, 120.0f), from, 0, true));
        }, [&] { test::check (w.get (ids::blend (id)) >= was + 2.0f, juce::String (id) + " went on by some entries"); });
    }
    // the dials follow the type of the source
    test::check (w.findOrNull ("blend-c_spray") != nullptr && w.findOrNull ("blend-c_w1") == nullptr, "granular has Spray");
    test::set (w.p, "c_type", (float) (int) SourceType::wavetable);
    w.settle();
    test::check (w.findOrNull ("blend-c_spray") == nullptr && w.findOrNull ("blend-c_w1") != nullptr, "a wavetable has a warp instead");
    test::set (w.p, "c_type", (float) (int) SourceType::sample);
    test::set (w.p, "c_w1t", 0.0f);
    test::set (w.p, "c_w1", 0.0f);
    w.settle();
    auto& tone = w.find ("blend-c_w1");
    const auto middle = tone.getLocalBounds().getCentre().toFloat().withY (18.0f);
    w.once ("Tone of a sample", [&] { stroke (tone, { middle, middle - juce::Point<float> (0.0f, 60.0f) }); }, [&] { test::check ((Warp) (int) w.get ("c_w1t") == Warp::highCut && w.get ("c_w1") > 5.0f, "turning it chooses the filter"); });

    // every dial on the page keeps the family's gestures
    int dials = 0;
    for (auto* id : { "offset", "smooth", "focus", "wander" }) dials += st::testing::checkGestures (w.find ("blend-" + juce::String (id)), [] (bool ok, const juce::String& what) { test::check (ok, what); });
    for (auto* id : { "a_pos", "a_level", "b_pos", "d_level" }) dials += st::testing::checkGestures (w.find ("blend-" + juce::String (id)), [] (bool ok, const juce::String& what) { test::check (ok, what); });
    test::check (dials == 8, "eight dials tried");

    w.press ("blend-home-B");
    test::check (! w.map().isShowing() || ! w.map().getParentComponent()->isVisible(), "Open in Home leaves the page");
});

static test::Suite life ("Blend: other presets, rest and time", []
{
    Page w;
    // the window stays open and right while the sound changes under it, even under the mouse
    const int presets = (int) w.p.presets.getPresets().size();
    for (int i = 0; i < juce::jmin (presets, 12); ++i)
    {
        const auto a = at (hill (w, 'a'));
        stroke (w.map(), { a, a + juce::Point<float> (30.0f, 30.0f) }, 0, [&] { w.p.presets.loadPreset (i); w.frames (2); });
        const auto q = w.p.patch.getPath();
        if (q.count > 0) stroke (w.map(), { at (q.points[(size_t) q.count - 1]), at (0.5f, 0.5f) }, 0, [&] { w.p.presets.loadPreset ((i + 1) % presets); w.frames (2); });
        w.p.presets.loadPreset (i);
        w.settle();
        w.map().createComponentSnapshot (w.map().getLocalBounds());
        const auto now = w.p.patch.getPath();
        w.p.presets.loadPreset (i);
        test::check (w.p.patch.getPath().count == now.count, "preset " + juce::String (i) + " is as it was saved");
    }

    w.p.presets.loadPreset (1);
    w.settle();
    auto& map = w.map();
    auto& page = *map.getParentComponent();
    auto counter = std::make_unique<RepaintCounter>();
    auto& counted = *counter;
    page.setCachedComponentImage (counter.release());
    counted.count = 0;
    w.frames (60);
    test::check (counted.count == 0, "at rest nothing is drawn again (" + juce::String (counted.count) + " " + counted.where + ")");
    page.setCachedComponentImage (nullptr);

    // a drag of a hill: the landscape is made anew for every frame
    auto shot = [&map] { map.createComponentSnapshot (map.getLocalBounds(), true, 2.0f); };
    shot();
    auto timed = [&] (const std::function<void (int)>& change)
    {
        std::vector<double> ms;
        for (int i = 0; i < 41; ++i) { const double from = test::threadMs(); change (i); w.frames (1); shot(); ms.push_back (test::threadMs() - from); }
        std::sort (ms.begin(), ms.end());
        return std::pair (ms.front(), ms[ms.size() / 2]);       // the best, and the one in the middle: other programs take their share
    };
    const auto same = timed ([] (int) {});
    const auto hillMoves = timed ([&] (int i) { test::set (w.p, "bl_ax", 0.2f + 0.01f * (float) i); });
    auto q = w.p.patch.getPath();
    const auto pathMoves = timed ([&] (int i) { q.points[0].x = 0.3f + 0.005f * (float) i; w.p.patch.setPath (q); st::pumpMessages (0.001); });
    const double made = hillMoves.first - same.first;
    std::cout << "    a new landscape at 2x: " << juce::String (made, 2) << " ms (in the middle " << juce::String (hillMoves.second - same.second, 2) << "), a new path: " << juce::String (pathMoves.first - same.first, 2) << " ms" << std::endl;
    test::check (made < 8.0, "a new landscape takes less than 8 ms (" + juce::String (made, 2) + ")");

    // eight notes on their way
    for (int n : { 48, 52, 55, 60, 64, 67, 71, 74 }) w.p.playNote (n, 0.8f, true);
    juce::AudioBuffer<float> b (2, 512);
    juce::MidiBuffer none;
    double ui = 0.0;
    for (int i = 0; i < 200; ++i)
    {
        w.p.processBlock (b, none);
        const double from = test::threadMs();
        w.frames (1);
        if (i >= 50) ui += test::threadMs() - from;
    }
    std::cout << "    tick of the whole window with eight notes: " << juce::String (ui / 150.0, 3) << " ms" << std::endl;
    test::check (ui / 150.0 < 1.0, "a frame takes less than a millisecond");
});
