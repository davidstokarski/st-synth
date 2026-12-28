#include "Harness.h"
#include "../Source/dsp/Modulators.h"
#include "../Source/ui/Controls.h"
#include <st_shell/testing/st_gestures.h>

/*  The envelopes and LFOs on Home: what the mouse does to the sound, and that one step of undo takes it back. */

using namespace stsynth;

namespace
{
struct Window
{
    test::InitSynth p;
    std::unique_ptr<juce::AudioProcessorEditor> ed;
    explicit Window (int preset = 0)
    {
        test::open (p);
        p.presets.loadPreset (preset);
        ed.reset (p.createEditor());
        ed->setSize (StSynthEditor::designWidth, StSynthEditor::designHeight);
        settle();
    }
    StSynthEditor& editor() { return dynamic_cast<StSynthEditor&> (*ed); }
    void frames (int n = 1) { for (int i = 0; i < n; ++i) editor().tick (1.0 / 60.0); }
    /** Lets change messages arrive and the pictures come to rest. */
    void settle() { st::pumpMessages (0.01); frames (90); }
    juce::Component& find (const juce::String& id)
    {
        std::vector<juce::Component*> stack { ed.get() };
        while (! stack.empty())
        {
            auto* c = stack.back();
            stack.pop_back();
            if (c->getComponentID() == id) return *c;
            for (auto* child : c->getChildren()) stack.push_back (child);
        }
        test::check (false, id + " is there");
        return *ed;
    }
    void undo() { p.undoLastStep(); settle(); }
};
juce::MouseEvent event (juce::Component& c, juce::Point<float> at, juce::Point<float> down, int mods, bool dragged)
{
    const auto now = juce::Time::getCurrentTime();
    return { juce::Desktop::getInstance().getMainMouseSource(), at, juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | mods), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, now, down, now, 1, dragged };
}
void drag (juce::Component& c, juce::Point<float> from, juce::Point<float> by, int mods = 0)
{
    c.mouseDown (event (c, from, from, mods, false));
    for (int i = 1; i <= 8; ++i) c.mouseDrag (event (c, from + by * ((float) i / 8.0f), from, mods, true));
    c.mouseUp (event (c, from + by, from, mods, true));
}
bool near (float a, float b, float by) { return std::abs (a - b) <= by; }
void typeInto (juce::Component& c, const juce::String& t)
{
    auto* field = st::testing::openField (c);
    test::check (field != nullptr, "a field opens for " + t);
    if (field == nullptr) return;
    field->setText (t, false);
    if (field->onReturnKey) field->onReturnKey();
    st::pumpMessages (0.01);
}
/** Stands in for the picture of the window and notes what it is told to draw anew. */
struct Changed : juce::CachedComponentImage
{
    juce::RectangleList<int>& areas;
    explicit Changed (juce::RectangleList<int>& a) : areas (a) {}
    void paint (juce::Graphics&) override {}
    bool invalidateAll() override { areas.add ({ StSynthEditor::designWidth, StSynthEditor::designHeight }); return true; }
    bool invalidate (const juce::Rectangle<int>& r) override { areas.add (r); return true; }
    void releaseResources() override {}
    static void watch (juce::Component& c, juce::RectangleList<int>& into)
    {
        c.setVisible (true);                                        // repaints stop at what cannot be seen
        c.setCachedComponentImage (new Changed (into));
        into.clear();                                               // (that alone draws everything once)
    }
};
/** Chooses an item of a menu, submenus included, by its text. */
bool choose (juce::PopupMenu& m, const juce::String& t)
{
    for (juce::PopupMenu::MenuItemIterator it (m, true); it.next();)
        if (auto& item = it.getItem(); item.text == t && item.isEnabled && item.action) { const auto act = item.action; act(); return true; }
    return false;
}
int pixels (const juce::RectangleList<int>& l) { int n = 0; for (auto& r : l) n += r.getWidth() * r.getHeight(); return n; }
constexpr int cmd = juce::ModifierKeys::commandModifier, alt = juce::ModifierKeys::altModifier;
constexpr float eLeft = 8.0f, eTop = 9.0f, eBase = 91.0f, eRoom = 232.0f, ePlateau = 64.0f;          // the picture of the envelope
juce::Point<float> at (float x, float y) { return { 10.0f + 280.0f * x, 88.0f - 78.0f * y }; }       // that of the LFO
}

static test::Suite envelopes ("Envelope panel", []
{
    Window w;
    auto& p = w.p;
    auto get = [&] (const char* what, int e = 0) { return test::get (p, ids::env (e, what)); };
    auto set = [&] (const char* what, float v) { test::set (p, ids::env (0, what), v); };
    set ("a", 200); set ("h", 0); set ("d", 300); set ("s", 50); set ("r", 500);
    w.settle();
    auto& c = w.find ("env-curve");
    const float px = eRoom / 1000.0f;
    const juce::Point<float> peak (eLeft + 200 * px, eTop), corner (eLeft + 500 * px, 50.0f), plateauEnd = corner.translated (ePlateau, 0.0f), end (304.0f, eBase);

    drag (c, peak, { 100 * px, 0.0f });
    test::check (near (get ("a"), 300.0f, 1.0f), "the peak follows the pointer: " + juce::String (get ("a")));
    w.undo();
    test::check (near (get ("a"), 200.0f, 0.1f), "one step of undo brings it back");
    drag (c, corner, { 50 * px, -20.5f });
    test::check (near (get ("d"), 350.0f, 1.0f) && near (get ("s"), 75.0f, 0.5f), "the end of the decay moves time and sustain");
    w.undo();
    test::check (near (get ("d"), 300.0f, 0.1f) && near (get ("s"), 50.0f, 0.1f), "as one step");
    drag (c, plateauEnd, { 30.0f, 41.0f });
    test::check (near (get ("s"), 0.0f, 0.5f) && near (get ("r"), 500.0f, 0.1f), "the end of the plateau moves the sustain only");
    w.undo();
    drag (c, end, { -100 * px, 5.0f });
    test::check (near (get ("r"), 400.0f, 1.0f), "the end moves the release");
    w.undo();
    drag (c, end, { 400.0f, 0.0f });
    test::check (near (get ("r"), 20000.0f, 1.0f), "far beyond the edge there is the longest release");
    w.undo();
    drag (c, peak, { -300.0f, 0.0f });
    test::check (near (get ("a"), 0.0f, 0.01f), "and none before the start");
    w.undo();

    const juce::Point<float> onAttack (eLeft + 100 * px, 50.0f);
    drag (c, onAttack, { 0.0f, 20.0f });
    test::check (get ("ac") > 10.0f && near (100.0f * curved (0.5f, get ("ac") * 0.01f), 50.0f - 100.0f * 20.0f / 82.0f, 1.5f), "the line goes where it is dragged");
    w.settle();
    st::testing::click (c, { onAttack.x, 70.0f }, cmd);
    test::check (near (get ("ac"), 0.0f, 0.01f), "Cmd-click: the bend it had at first");
    drag (c, onAttack.translated (0.0f, 30.0f), { 0.0f, -15.0f }, alt);
    test::check (get ("ac") < -5.0f, "with Alt from anywhere below it");
    w.settle();
    test::check (near (get ("dc"), -50.0f, 0.01f), "the decay is bent");
    const float u = curved (0.5f, -0.5f);
    st::testing::doubleClick (c, { eLeft + 350 * px, eTop + 41.0f * u });
    test::check (near (get ("dc"), 0.0f, 0.01f), "a double-click makes it straight");

    st::testing::doubleClick (c, corner);
    typeInto (c, "0.45 s");
    test::check (near (get ("d"), 450.0f, 0.5f), "a double-click on a point types its time");
    st::testing::click (c, { eLeft + 650 * eRoom / 1150.0f, 50.0f }, cmd);
    w.settle();

    auto& sustain = w.find ("env1_s");
    for (auto [typed, value] : { std::pair ("-12 dB", 25.12f), std::pair ("-6", 50.12f), std::pair ("30 %", 30.0f), std::pair ("-inf", 0.0f), std::pair ("80", 80.0f) })
    {
        st::testing::doubleClick (sustain, { 30.0f, 18.0f });
        typeInto (sustain, typed);
        test::check (near (get ("s"), value, 0.1f), "sustain reads " + juce::String (typed) + ": " + juce::String (get ("s")));
    }

    auto& tabs = w.find ("env-tabs");
    st::testing::click (tabs, { 180.0f, 11.0f });
    w.settle();
    test::check (w.editor().getShown ("env", 0) == 2, "a tab shows another envelope");
    test::check (dynamic_cast<st::Knob*> (&w.find ("env3_a")) != nullptr, "with dials of its own");
    drag (w.find ("env-curve"), { 304.0f, eBase }, { -40.0f, 0.0f });
    test::check (get ("r", 2) < 299.0f && near (get ("r", 0), 500.0f, 0.1f), "and only that one is edited");

    // a preset arrives while a point is held
    auto& c3 = w.find ("env-curve");
    const juce::Point<float> from (304.0f, eBase);
    c3.mouseDown (event (c3, from, from, 0, false));
    c3.mouseDrag (event (c3, from.translated (-20.0f, 0.0f), from, 0, true));
    p.presets.loadPreset (1);
    w.settle();
    c3.mouseUp (event (c3, from, from, 0, true));
    w.settle();
    test::check (near (get ("a", 1), 12.0f, 0.1f), "a preset is taken over");
});

static test::Suite lfos ("LFO panel", []
{
    Window w;
    auto& p = w.p;
    auto shape = [&] { return p.patch.getShape (0); };
    auto kind = [&] { return (int) test::get (p, "lfo1_shape"); };
    auto& c = w.find ("lfo-shape");
    auto point = [&] (int i) { return shape().points[(size_t) i]; };

    drag (c, at (0.27f, 0.9f), { 0.0f, 0.0f });
    test::check (shape().count == 4 && near (point (1).x, 0.25f, 0.001f) && near (point (1).y, 0.9f, 0.01f), "a click adds a point on the grid");
    w.undo();
    test::check (shape().count == 3, "one step of undo takes it away");
    drag (c, at (0.27f, 0.9f), at (0.40f, 0.2f) - at (0.27f, 0.9f));
    test::check (shape().count == 4 && near (point (1).x, 0.375f, 0.001f) && near (point (1).y, 0.2f, 0.01f), "it can be dragged on at once");
    w.undo();
    test::check (shape().count == 3, "still one step");
    st::testing::doubleClick (c, at (0.27f, 0.9f));
    test::check (shape().count == 4, "a double-click beside the line adds one, not none");
    w.settle();
    st::testing::doubleClick (c, at (0.25f, 0.9f));
    test::check (shape().count == 3, "on a point it removes it");
    st::testing::doubleClick (c, at (0.0f, 0.0f));
    test::check (shape().count == 3, "but never an end");

    drag (c, at (0.5f, 1.0f), at (0.61f, 0.7f) - at (0.5f, 1.0f), cmd);
    test::check (near (point (1).x, 0.61f, 0.002f) && near (point (1).y, 0.7f, 0.002f), "with Cmd it leaves the grid");
    drag (c, at (0.61f, 0.7f), { 2.0f, 15.6f });
    test::check (near (point (1).x, 0.61f, 0.002f) && near (point (1).y, 0.5f, 0.002f), "up and down it keeps its place, and rests at a quarter");
    drag (c, at (0.61f, 0.5f), { 400.0f, 0.0f });
    test::check (near (point (1).x, 1.0f, 0.001f), "it stops at its neighbour");
    w.undo();
    w.undo();
    w.undo();
    test::check (near (point (1).x, 0.5f, 0.001f) && near (point (1).y, 1.0f, 0.001f), "three steps back");

    drag (c, at (0.0f, 0.0f), at (0.2f, 0.4f) - at (0.0f, 0.0f));
    test::check (near (point (0).x, 0.0f, 0.0001f) && near (point (0).y, 0.4f, 0.01f) && near (point (2).y, 0.4f, 0.01f), "the ends move together");
    w.undo();
    drag (c, at (0.25f, 0.5f), { 0.0f, 15.6f });
    test::check (near (shape().at (0.25f), 0.3f, 0.01f) && shape().count == 3, "a line is bent to where it is dragged: " + juce::String (shape().at (0.25f)));
    w.settle();
    const auto bent = shape();
    st::testing::click (c, at (0.25f, 0.3f));
    w.settle();
    float off = 0.0f;
    for (int k = 0; k <= 50; ++k) off = juce::jmax (off, std::abs (shape().at ((float) k / 50.0f) - bent.at ((float) k / 50.0f)));
    test::check (shape().count == 4 && off < 0.01f, "a click on it adds a point and leaves its form: " + juce::String (off, 4));
    w.undo();
    st::testing::click (c, at (0.25f, 0.3f), cmd);
    test::check (near (point (0).curve, 0.0f, 0.0001f), "Cmd-click makes it straight");

    // a flat line has nothing to bend: it goes up and down as a whole
    c.handleCommandMessage (104);
    w.settle();
    test::check (shape().count == 4 && near (shape().at (0.25f), 1.0f, 0.001f) && near (shape().at (0.75f), 0.0f, 0.001f), "the ready square");
    drag (c, at (0.25f, 1.0f), { 0.0f, 31.2f });
    test::check (near (point (0).y, 0.6f, 0.01f) && near (point (1).y, 0.6f, 0.01f) && near (point (3).y, 0.0f, 0.001f), "a flat line is moved");

    for (int i = 0; i < 14; ++i)
    {
        c.handleCommandMessage (100 + i);
        const auto s = shape();
        bool fine = s.count >= 2 && s.count <= kMaxShapePoints && juce::exactlyEqual (s.points[0].x, 0.0f) && juce::exactlyEqual (s.points[(size_t) s.count - 1].x, 1.0f);
        float least = 1.0f, most = 0.0f;
        for (int k = 0; k < s.count; ++k)
        {
            if (k > 0) fine = fine && s.points[(size_t) k].x >= s.points[(size_t) k - 1].x;
            least = juce::jmin (least, s.points[(size_t) k].y);
            most = juce::jmax (most, s.points[(size_t) k].y);
        }
        test::check (fine && most > least, "ready shape " + juce::String (i + 1));
        for (int command : { 6, 7 })                                                        // flip, reverse: twice is not at all
        {
            c.handleCommandMessage (command);
            const auto once = shape();
            float differs = 0.0f;
            for (int k = 0; k < 40; ++k)
            {
                const float x = ((float) k + 0.37f) / 40.0f;                                  // never on the edge of a stair
                differs = juce::jmax (differs, std::abs (once.at (x) - (command == 6 ? 1.0f - s.at (x) : s.at (1.0f - x))));
            }
            test::check (differs < 0.001f, "turned as it should: " + juce::String (differs));
            c.handleCommandMessage (command);
        }
        if (s.count <= 16)
        {
            c.handleCommandMessage (8);
            const auto d = shape();
            float differs = 0.0f;
            for (int k = 0; k < 40; ++k) { const float x = ((float) k + 0.37f) / 40.0f; differs = juce::jmax (differs, std::abs (d.at (x) - s.at (std::fmod (2.0f * x, 1.0f)))); }
            test::check (differs < 0.002f, "two rounds in one");
        }
    }

    test::set (p, "lfo1_shape", (float) LfoShape::saw);
    w.settle();
    const auto kept = shape();
    c.handleCommandMessage (6);
    test::check (kind() == 0 && shape().count == 2, "the first edit of a ready shape makes a drawn copy of it");
    w.undo();
    test::check (kind() == (int) LfoShape::saw && shape().count == kept.count, "and one step of undo takes both back");

    // the rate: in time or in Hz
    auto& synced = dynamic_cast<st::Knob&> (w.find ("lfo1_div"));
    auto& free = dynamic_cast<st::Knob&> (w.find ("lfo1_rate"));
    test::check (synced.isVisible() && ! free.isVisible(), "in sync the dial steps through the divisions");
    test::check (synced.onModulationDropped != nullptr, "and takes a modulation");
    if (synced.onModulationDropped) synced.onModulationDropped (srcMacro + 2);
    w.settle();
    test::check (p.patch.getRoute (srcMacro + 2, target::lfoRate (0)).has_value() && ! p.isOn ("lfo1_sync") && free.isVisible(), "for the rate in Hz, which counts from then on");
    w.undo();
    test::check (p.patch.getRoutes().empty() && p.isOn ("lfo1_sync") && synced.isVisible(), "one step back");
    st::testing::click (w.find ("lfo1_sync"), { 10.0f, 7.0f });
    w.settle();
    test::check (! p.isOn ("lfo1_sync") && free.isVisible() && ! synced.isVisible(), "the button switches");

    st::testing::click (w.find ("lfo-tabs"), { 49.0f * 4 + 16.0f + 10.0f, 11.0f });
    w.settle();
    test::check (w.editor().getShown ("lfo", 0) == 4 && dynamic_cast<st::Knob*> (&w.find ("lfo5_smooth")) != nullptr, "a tab shows another LFO");
    test::check (dynamic_cast<st::Knob&> (w.find ("lfo5_rate")).onModulationDropped != nullptr, "whose rate is bound at once");
    st::testing::click (w.find ("lfo-tabs"), { 5.0f, 11.0f });
    w.settle();

    // a preset arrives while a point is held
    auto& c1 = w.find ("lfo-shape");
    c1.handleCommandMessage (101);
    w.settle();
    c1.mouseDown (event (c1, at (0.5f, 1.0f), at (0.5f, 1.0f), 0, false));
    c1.mouseDrag (event (c1, at (0.4f, 0.8f), at (0.5f, 1.0f), 0, true));
    p.presets.loadPreset (1);
    w.settle();
    c1.mouseDrag (event (c1, at (0.3f, 0.3f), at (0.5f, 1.0f), 0, true));
    c1.mouseUp (event (c1, at (0.3f, 0.3f), at (0.5f, 1.0f), 0, true));
    w.settle();
    test::check (shape().count == 8 && near (point (1).y, 0.95f, 0.001f), "the preset's shape is there, not the one that was held");
});

static test::Suite early ("LFO panel between two frames", []
{
    Window w;
    auto& c = w.find ("lfo-shape");
    c.handleCommandMessage (101);
    w.settle();
    st::testing::doubleClick (c, at (0.0f, 0.0f));
    test::check (w.p.patch.getShape (0).count == 3, "an end is not removed");
    test::set (w.p, "lfo1_shape", (float) LfoShape::saw);
    c.handleCommandMessage (6);
    test::check ((int) test::get (w.p, "lfo1_shape") == 0 && w.p.patch.getShape (0).count == 2, "an edit counts from what is there now, not from the last frame");
});

static test::Suite cost ("Modulator panels at work", []
{
    juce::RectangleList<int> changed;                               // outlives the window, which writes to it
    Window w (1);
    auto& f = w.p.engine.feedback;
    auto& env = w.find ("envelopes");
    auto& lfo = w.find ("lfos");
    Changed::watch (*w.ed, changed);
    auto measure = [&] (juce::Component& c)
    {
        const auto origin = w.ed->getLocalPoint (&c, juce::Point<int>());
        juce::Image image (juce::Image::ARGB, c.getWidth() * 2, c.getHeight() * 2, true);
        double total = 0.0;
        for (int i = 0; i < 130; ++i)
        {
            for (size_t v = 0; v < 8; ++v)
            {
                f.voices[v].sounding = true;
                f.voices[v].envStage[0] = (int) Envelope::Stage::decay;
                f.voices[v].envPlace[0] = f.voices[v].lfoPhase[0] = std::fmod ((float) i * 0.01f + (float) v * 0.1f, 1.0f);
                f.voices[v].env[0] = 0.7f;
            }
            f.newest = 7;
            juce::Graphics g (image);
            g.addTransform (juce::AffineTransform::scale (2.0f));
            const double before = test::threadMs();
            dynamic_cast<View&> (c).tick (1.0 / 60.0);
            auto here = changed;
            here.offsetAll (-origin.x, -origin.y);
            if (g.reduceClipRegion (here)) c.paintEntireComponent (g, false);
            changed.clear();
            if (i >= 10) total += test::threadMs() - before;
        }
        return total / 120.0;
    };
    const double e = measure (env), l = measure (lfo);
    std::cout << "  a frame with 8 notes: envelopes " << juce::String (e, 2) << " ms, LFOs " << juce::String (l, 2) << " ms" << std::endl;
    test::check (e > 0.01 && l > 0.01 && e < st::paintTimeSlack() && l < st::paintTimeSlack(), "a frame takes little time");
    double idle = 0.0;
    const double t = test::threadMs();
    for (int i = 0; i < 1000; ++i) { dynamic_cast<View&> (env).tick (1.0 / 60.0); dynamic_cast<View&> (lfo).tick (1.0 / 60.0); }
    idle = (test::threadMs() - t) / 1000.0;
    std::cout << "  looking for changes: " << juce::String (idle * 1000.0, 1) << " us" << std::endl;
    test::check (idle < 0.1 * st::paintTimeSlack(), "and looking for changes almost none");
});

static test::Suite dials ("Modulator dials", []
{
    Window w;
    auto report = [] (bool ok, const juce::String& what) { test::check (ok, what); };
    test::check (st::testing::checkGestures (w.find ("envelopes"), report) == 5, "five dials of the envelope");
    test::check (st::testing::checkGestures (w.find ("lfos"), report) == 7, "seven of the LFO, two of them for the rate");
});

static test::Suite rest ("Modulator panels at rest", []
{
    juce::RectangleList<int> changed;                               // outlives the window, which writes to it
    Window w (1);
    auto& f = w.p.engine.feedback;
    auto place = [&] (float x)
    {
        for (size_t v = 0; v < 4; ++v)
        {
            f.voices[v].sounding = true;
            f.voices[v].envStage[0] = (int) Envelope::Stage::decay;
            f.voices[v].envPlace[0] = f.voices[v].lfoPhase[0] = x + 0.1f * (float) v;
            f.voices[v].env[0] = 0.5f;
        }
        f.newest = 3;
    };
    std::array<View*, 2> panels { dynamic_cast<View*> (&w.find ("envelopes")), dynamic_cast<View*> (&w.find ("lfos")) };
    auto frame = [&] { for (auto* v : panels) v->tick (1.0 / 60.0); };
    place (0.3f);
    for (int i = 0; i < 120; ++i) frame();
    Changed::watch (*w.ed, changed);
    for (int i = 0; i < 120; ++i) frame();
    test::check (changed.isEmpty(), "nothing is drawn while nothing moves: " + juce::String (pixels (changed)));
    place (0.32f);
    frame();
    test::check (! changed.isEmpty() && pixels (changed) < 8 * 40 * 40, "notes that move draw only round themselves: " + juce::String (pixels (changed)) + " pixels");
});

static test::Suite copies ("LFO shapes to draw on", []
{
    Window w;
    auto& c = w.find ("lfo-shape");
    const auto drawn = w.p.patch.getShape (0);
    // the placeholder of the engine plays the drawn shape whatever is chosen
    if (near (Lfo::shapeAt (LfoShape::square, drawn, 0.25f), drawn.at (0.25f), 0.001f) && near (Lfo::shapeAt (LfoShape::saw, drawn, 0.25f), drawn.at (0.25f), 0.001f))
    {
        std::cout << "  NOT CHECKED: the engine has no shapes yet" << std::endl;
        return;
    }
    for (int kind = 1; kind < (int) LfoShape::count; ++kind)
    {
        test::set (w.p, "lfo1_shape", (float) kind);
        w.settle();
        c.handleCommandMessage (6);                                                         // turned over twice: a drawn copy of it
        c.handleCommandMessage (6);
        const auto copy = w.p.patch.getShape (0);
        float off = 0.0f;
        for (int k = 0; k < 100; ++k) { const float x = ((float) k + 0.37f) / 100.0f; off = juce::jmax (off, std::abs (copy.at (x) - Lfo::shapeAt ((LfoShape) kind, drawn, x))); }
        test::check (off < 0.05f, "the copy of shape " + juce::String (kind) + " looks like it: " + juce::String (off, 3));
    }
});

static test::Suite menus ("Modulator menus", []
{
    Window w;
    auto& p = w.p;
    auto env = [&] (int e, const char* what) { return test::get (p, ids::env (e, what)); };
    auto lfo = [&] (int l, const char* what) { return test::get (p, ids::lfo (l, what)); };

    auto& envTabs = w.find ("env-tabs");
    test::set (p, "env1_a", 77.0f);
    test::set (p, "env1_rc", 33.0f);
    envTabs.handleCommandMessage (0);
    envTabs.handleCommandMessage (31);
    test::check (near (env (3, "a"), 77.0f, 0.1f) && near (env (3, "rc"), 33.0f, 0.1f), "an envelope is copied to another");
    w.undo();
    test::check (near (env (3, "rc"), -50.0f, 0.1f) && near (env (0, "a"), 77.0f, 0.1f), "in one step");
    envTabs.handleCommandMessage (2);
    test::check (near (env (0, "rc"), -50.0f, 0.1f), "and reset");

    auto& tabs = w.find ("lfo-tabs");
    auto& c = w.find ("lfo-shape");
    c.handleCommandMessage (106);                                                           // trance gate
    test::set (p, "lfo1_smooth", 44.0f);
    const auto gate = p.patch.getShape (0);
    tabs.handleCommandMessage (0);
    tabs.handleCommandMessage (51);
    test::check (near (lfo (5, "smooth"), 44.0f, 0.1f) && p.patch.getShape (5).count == gate.count, "an LFO is copied with its shape");
    w.undo();
    test::check (near (lfo (5, "smooth"), 0.0f, 0.1f) && p.patch.getShape (5).count == Patch::defaultShape().count, "in one step");
    c.handleCommandMessage (9);
    c.handleCommandMessage (102);
    c.handleCommandMessage (10);
    test::check (p.patch.getShape (0).count == gate.count, "a shape is copied and pasted");
    tabs.handleCommandMessage (2);
    test::check (near (lfo (0, "smooth"), 0.0f, 0.1f) && p.patch.getShape (0).count == Patch::defaultShape().count, "and an LFO reset");
    w.settle();

    c.handleCommandMessage (102);                                                           // a saw: its ends are apart
    c.handleCommandMessage (5);
    w.settle();
    const auto linked = p.patch.getShape (0);
    test::check (near (linked.points[0].y, linked.points[(size_t) linked.count - 1].y, 0.0001f), "linked, the ends meet");
    drag (c, at (1.0f, 1.0f), { 0.0f, 39.0f });
    test::check (near (p.patch.getShape (0).points[0].y, 0.5f, 0.01f), "and stay together");
    w.settle();
    c.handleCommandMessage (5);
    drag (c, at (1.0f, 0.5f), { 0.0f, 39.0f });
    test::check (near (p.patch.getShape (0).points[0].y, 0.5f, 0.01f) && near (p.patch.getShape (0).points[1].y, 0.0f, 0.01f), "until they are let go");

    auto rateMenu = [&] (const char* id, const juce::String& item)
    {
        juce::PopupMenu m;
        dynamic_cast<st::Knob&> (w.find (id)).extendContextMenu (m);
        return choose (m, item);
    };
    test::check (rateMenu ("lfo1_div", "1/8 T") && divisionNames()[(int) lfo (0, "div")] == "1/8 T", "the length of a round from the menu");
    test::check (rateMenu ("lfo1_div", "In time with the song") && ! p.isOn ("lfo1_sync"), "out of time from the menu");
    test::check (rateMenu ("lfo1_rate", "In time with the song") && p.isOn ("lfo1_sync"), "and back from that of the other dial");

    test::set (p, "lfo1_shape", 1.0f);
    juce::PopupMenu shapes;
    dynamic_cast<Drop&> (w.find ("lfo1_shape")).buildMenu (shapes, [] (juce::PopupMenu& m, int) { m.addItem ("-", [] {}); });
    test::check (choose (shapes, "Stairs 4") && (int) lfo (0, "shape") == 0 && p.patch.getShape (0).count == 8, "a ready shape from the shape menu");
});
