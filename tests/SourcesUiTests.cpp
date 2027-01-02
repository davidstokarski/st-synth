#include "Harness.h"
#include <st_shell/testing/st_gestures.h>
#include <ui/Panels.h>

using namespace stsynth;
using st::testing::click;
using st::testing::mouseEvent;
using test::check;
using test::get;
using test::set;

namespace
{

struct Window
{
    test::InitSynth p;
    std::unique_ptr<StSynthEditor> ed;
    explicit Window (int preset = 0)
    {
        test::open (p);
        p.presets.loadPreset (preset);
        ed.reset (dynamic_cast<StSynthEditor*> (p.createEditor()));
        ed->setSize (StSynthEditor::designWidth, StSynthEditor::designHeight);
        settle();
    }
    /** Messages (attachments, loading) and frames. */
    void settle (int ms = 60) { st::pumpMessages (0.001 * ms); }
    juce::Component* find (const juce::String& id) const { return find (*ed, id); }
    static juce::Component* find (juce::Component& root, const juce::String& id)
    {
        if (root.getComponentID() == id) return &root;
        for (auto* c : root.getChildren()) if (auto* f = find (*c, id)) return f;
        return nullptr;
    }
    /** The part with this ID; a check fails when it is missing. */
    juce::Component& part (const juce::String& id) const
    {
        auto* c = find (id);
        check (c != nullptr, id + " is there");
        static juce::Component none;
        return c != nullptr ? *c : none;
    }
    bool shows (const juce::String& id) const { auto* c = find (id); return c != nullptr && c->isVisible(); }
};
void drag (juce::Component& c, juce::Point<float> from, juce::Point<float> to, int steps = 8, int mods = 0)
{
    const auto now = juce::Time::getCurrentTime();
    auto at = [&] (juce::Point<float> p) -> juce::MouseEvent
    {
        return { juce::Desktop::getInstance().getMainMouseSource(), p, juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | mods), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, now, from, now, 1, p != from };
    };
    c.mouseDown (at (from));
    for (int i = 1; i <= steps; ++i) c.mouseDrag (at (from + (to - from) * ((float) i / (float) steps)));
    c.mouseUp (at (to));
}
juce::Point<float> middle (juce::Component& c) { return c.getLocalBounds().toFloat().getCentre(); }

void testTypes()
{
    Window w (1);
    struct { SourceType type; std::initializer_list<const char*> there, away; } cases[] = {
        { SourceType::wavetable, { "a_unison", "a_detune", "a_blend", "a_phase", "a_random", "a_3d" }, { "a_grains", "a_size", "a_spray", "a_loop", "a_reverse" } },
        { SourceType::granular,  { "a_grains", "a_size", "a_spray", "a_detune", "a_reverse" }, { "a_unison", "a_phase", "a_random", "a_blend", "a_loop", "a_3d" } },
        { SourceType::sample,    { "a_unison", "a_detune", "a_blend", "a_loop", "a_reverse" }, { "a_grains", "a_size", "a_spray", "a_phase", "a_random", "a_3d" } },
        { SourceType::spectral,  { "a_unison", "a_detune", "a_blend", "a_phase", "a_random", "a_3d" }, { "a_grains", "a_size", "a_spray", "a_loop", "a_reverse" } },
    };
    for (auto& c : cases)
    {
        set (w.p, "a_type", (float) (int) c.type);
        w.settle();
        for (auto* id : c.there) check (w.shows (id), juce::String (id) + " belongs to " + sourceTypeNames()[(int) c.type]);
        for (auto* id : c.away) check (! w.shows (id), juce::String (id) + " does not belong to " + sourceTypeNames()[(int) c.type]);
        std::vector<juce::Component*> dials;
        for (auto* id : { "a_pos", "a_detune", "a_blend", "a_phase", "a_size", "a_spray", "a_unison", "a_grains", "a_loop" }) if (w.shows (id)) dials.push_back (w.find (id));
        for (size_t i = 0; i < dials.size(); ++i) for (size_t k = 0; k < i; ++k)
            check (std::abs (dials[i]->getBounds().getCentreX() - dials[k]->getBounds().getCentreX()) >= 45, dials[i]->getComponentID() + " and " + dials[k]->getComponentID() + " have places of their own");
    }
    w.p.presets.loadPreset (1);
    w.settle();
    check (w.shows ("a_3d") && w.shows ("a_phase") && ! w.shows ("a_loop"), "a preset brings back the controls of its type");
}

void testDisplay()
{
    Window w (1);
    auto& d = w.part ("a_picture");
    set (w.p, "a_pos", 50.0f);
    st::StateUndoManager::takeValuesOf (&w.p.undoManager);
    w.p.undoManager.clearUndoHistory();
    drag (d, { 150.0f, 60.0f }, { 150.0f, 24.0f });
    check (std::abs (get (w.p, "a_pos") - 57.5f) < 0.6f, "dragging up in the picture moves the position, as slowly as a dial: " + juce::String (get (w.p, "a_pos")));
    w.settle (20);
    w.p.undoManager.undo();
    w.settle (20);
    check (std::abs (get (w.p, "a_pos") - 50.0f) < 0.1f && ! w.p.undoManager.canUndo(), "one undo step brings it back: " + juce::String (get (w.p, "a_pos")) + (w.p.undoManager.canUndo() ? " and more to undo" : ""));
    drag (d, { 349.0f, 62.0f }, { 349.0f, 20.0f });
    check (std::abs (get (w.p, "a_pos") - 100.0f) < 0.6f, "the cap of the slider keeps pace with the pointer: " + juce::String (get (w.p, "a_pos")));
    juce::MouseWheelDetails wheel { 0.0f, 0.1f, false, false, false };
    const float before = get (w.p, "a_pos");
    wheel.deltaY = -0.1f;
    d.mouseWheelMove (mouseEvent (d, middle (d)), wheel);
    check (get (w.p, "a_pos") < before, "so does the wheel");
    if (auto* control = dynamic_cast<st::ParameterControl*> (&d))
        st::testing::checkGesturesAt (d, { 150.0f, 60.0f }, control->getParameter(), [] (bool ok, const juce::String& what) { check (ok, "display, " + what); });
    else check (false, "the picture is a control");

    auto* target = dynamic_cast<juce::FileDragAndDropTarget*> (&d);
    check (target != nullptr && ! target->isInterestedInFileDrag ({ "/nowhere/letter.txt" }), "text files are not taken");
    const auto file = juce::File::createTempFile (".wav");
    std::vector<float> tone (24000);
    for (size_t i = 0; i < tone.size(); ++i) tone[i] = 0.5f * (float) std::sin (0.05 * (double) i);
    test::writeWav (file, tone, {}, 48000.0);
    set (w.p, "a_type", (float) (int) SourceType::sample);
    w.settle (20);
    if (target != nullptr && target->isInterestedInFileDrag ({ file.getFullPathName() })) target->filesDropped ({ file.getFullPathName() }, 10, 10);
    for (int i = 0; i < 40 && w.p.library.describe (0, SourceType::sample) != file.getFileNameWithoutExtension(); ++i) w.settle (20);
    for (int i = 0; i < 40 && (w.p.library.get (0).sample == nullptr || w.p.library.get (0).sample->length() != 24000); ++i) w.settle (20);
    check (w.p.library.get (0).sample != nullptr && w.p.library.get (0).sample->length() == 24000, "a dropped file is what the source plays");
    file.deleteFile();
}

void testFlat()
{
    Window w (1);
    auto& chip = w.part ("a_3d");
    const auto now = [&] { return w.part ("a_display").createComponentSnapshot (w.part ("a_display").getLocalBounds()); };
    const auto deep = now();
    click (chip, middle (chip));
    w.settle();
    check (w.ed->getShown ("a_flat", 0) == 1 && w.ed->getShown ("b_flat", 0) == 0, "3D is switched for one source");
    const auto flat = now();
    bool differs = false;
    for (int x = 0; x < flat.getWidth(); x += 3) differs = differs || flat.getPixelAt (x, 80) != deep.getPixelAt (x, 80);
    check (differs, "and the picture is another");
    w.ed.reset();
    w.ed.reset (dynamic_cast<StSynthEditor*> (w.p.createEditor()));
    w.settle();
    check (w.ed->getShown ("a_flat", 0) == 1, "it stays when the window is opened again");
}

void testSmallPanel()
{
    Window w;
    set (w.p, "d_w1t", 0.0f);
    set (w.p, "d_w1", 0.0f);
    w.settle (20);
    w.p.undoManager.clearUndoHistory();
    auto& tone = w.part ("d_w1");
    drag (tone, middle (tone), middle (tone).translated (0.0f, -60.0f));
    check ((Warp) (int) get (w.p, "d_w1t") == Warp::highCut && get (w.p, "d_w1") > 10.0f, "Tone turned up with no warp chosen is a high cut");
    w.settle (20);
    w.p.undoManager.undo();
    w.settle (20);
    check (get (w.p, "d_w1t") < 0.5f && get (w.p, "d_w1") < 0.1f && ! w.p.undoManager.canUndo(), "one undo step takes both back");
    set (w.p, "d_w1t", (float) (int) Warp::crush);
    drag (tone, middle (tone), middle (tone).translated (0.0f, -30.0f));
    check ((Warp) (int) get (w.p, "d_w1t") == Warp::crush, "a warp that is chosen stays");

    set (w.p, "d_route", 0.0f);
    for (int i = 1; i <= 4; ++i)
    {
        auto& route = w.part ("d_route");
        click (route, middle (route));
        check (juce::roundToInt (get (w.p, "d_route")) == i % 4, "the route steps on");
        check (route.getRight() == 112, "the button grows to the left");
    }
    auto& letter = w.part ("d_open");
    click (letter, middle (letter));
    w.settle();
    int large = 0;
    std::function<void (juce::Component&)> count = [&] (juce::Component& c) { if (c.getComponentID() == "d_display" && c.getWidth() == 358) ++large; for (auto* k : c.getChildren()) count (*k); };
    count (*w.ed);
    check (large == 1, "the letter opens all controls of D");
    w.p.presets.loadPreset (1);
    set (w.p, "d_type", (float) (int) SourceType::granular);
    w.settle();
    check (large == 1 && w.shows ("d_grains"), "they follow a preset while they are open");
}

void testRandom()
{
    Window w (1);
    auto& sign = w.part ("a_random");
    auto& phase = dynamic_cast<Dial&> (w.part ("a_phase"));
    auto& clock = w.p.undoManager;
    auto picture = [&] { return sign.createComponentSnapshot (sign.getLocalBounds(), true, 2.0f); };
    auto same = [] (const juce::Image& a, const juce::Image& b) { for (int y = 0; y < a.getHeight(); ++y) for (int x = 0; x < a.getWidth(); ++x) if (a.getPixelAt (x, y) != b.getPixelAt (x, y)) return false; return true; };
    set (w.p, "a_random", 100.0f);
    w.settle (20);
    st::StateUndoManager::takeValuesOf (&clock);
    clock.clearUndoHistory();
    const auto lit = picture();
    click (sign, middle (sign));
    w.settle (20);
    check (get (w.p, "a_random") <= 0.0f && ! same (lit, picture()), "a press switches chance off, and its light");
    click (sign, middle (sign));
    w.settle (20);
    check (get (w.p, "a_random") >= 100.0f && same (lit, picture()), "and on again");
    w.p.undoLastStep();
    w.p.undoLastStep();
    w.settle (20);
    check (get (w.p, "a_random") >= 100.0f && ! clock.canUndo(), "each press is one undo step");
    check (phase.getCaption() == "Phase", "the dial beside it is called Phase");
    const auto now = juce::Time::getCurrentTime();
    auto at = [&] (float y) -> juce::MouseEvent { return { juce::Desktop::getInstance().getMainMouseSource(), { 6.0f, 6.0f + y }, juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &sign, &sign, now, { 6.0f, 6.0f }, now, 1, true }; };
    sign.mouseDown (at (0.0f));
    for (int i = 1; i <= 4; ++i) sign.mouseDrag (at (72.0f * (float) i));
    w.settle (60);
    check (std::abs (get (w.p, "a_random") - 40.0f) < 1.0f && phase.getCaption() == w.p.param ("a_random").getCurrentValueAsText(), "a drag down makes it less, and the value stands beside it: " + phase.getCaption());
    sign.mouseDrag (at (192.0f));
    sign.mouseUp (at (192.0f));
    w.settle (60);
    check (std::abs (get (w.p, "a_random") - 60.0f) < 1.0f && phase.getCaption() == "Phase", "a drag up more; then the caption is back");
    w.p.undoLastStep();
    w.settle (20);
    check (get (w.p, "a_random") >= 100.0f && ! clock.canUndo(), "the drag is one undo step");
    click (sign, middle (sign));
    click (sign, middle (sign), juce::ModifierKeys::commandModifier);
    check (get (w.p, "a_random") >= 100.0f, "Cmd-click resets");
    // the dot of what moves Phase is drawn 3 px behind the caption, 2.4 px wide each way, and the caption 2 px further left for it
    const float dotEnds = (float) phase.getBounds().getCentreX() - 2.0f + 0.5f * style::width ("Phase", 10.0f) + 3.0f + 2.4f, signBegins = (float) sign.getBounds().getCentreX() - 4.25f;
    check (signBegins - dotEnds > 1.5f, "there is room for that dot: " + juce::String (signBegins - dotEnds, 2) + " px");
    set (w.p, "d_type", (float) (int) SourceType::wavetable);
    auto& letter = w.part ("d_open");
    click (letter, middle (letter));
    w.settle();
    check (w.shows ("d_random"), "the full panel of D has it as well");
}

/** Lit rows of a source's left and right meter. */
std::pair<int, int> meterRows (juce::Component& meter)
{
    const auto image = meter.createComponentSnapshot (meter.getLocalBounds(), true, 1.0f);
    std::pair<int, int> n;
    for (int y = 0; y < image.getHeight(); ++y) { n.first += image.getPixelAt (2, y).getBrightness() > 0.3f; n.second += image.getPixelAt (10, y).getBrightness() > 0.3f; }
    return n;
}
void testMeters()
{
    Window w (1);
    auto& f = w.p.engine.feedback;
    auto& meter = w.part ("a_meter");
    set (w.p, "a_pan", -100.0f);                                        // is in the levels already
    w.settle (600);                                                     // no host calls: the window takes what sounded last away, once
    for (auto [left, right] : { std::pair { 1.0f, 0.1f }, { 0.1f, 1.0f }, { 0.5f, 0.5f }, { 0.0f, 0.0f } })
    {
        f.sourceLevel[0] = left;
        f.sourceLevelRight[0] = right;
        w.settle (1200);
        const auto [l, r] = meterRows (meter);
        auto rows = [&] (float gain) { return gain > 0.0f ? (float) meter.getHeight() * (1.0f + juce::Decibels::gainToDecibels (gain) / 48.0f) : 0.0f; };
        check (std::abs ((float) l - rows (left)) < 2.0f && std::abs ((float) r - rows (right)) < 2.0f, juce::String (left, 1) + " left and " + juce::String (right, 1) + " right: " + juce::String (l) + " and " + juce::String (r) + " rows");
    }
}

void testSub()
{
    Window w;
    auto& saw = w.part ("sub_shape2");
    click (saw, middle (saw));
    check (juce::roundToInt (get (w.p, "sub_shape")) == 2, "a press chooses the shape of the sub");
    set (w.p, "sub_oct", -1.0f);
    auto& oct = w.part ("sub_oct");
    drag (oct, middle (oct), middle (oct).translated (0.0f, 60.0f));
    check (get (w.p, "sub_oct") < -1.5f, "dragging down takes it lower");
    auto& on = w.part ("sub_on");
    const float before = get (w.p, "sub_on");
    click (on, middle (on));
    check (! juce::approximatelyEqual (get (w.p, "sub_on"), before), "its switch works");
}

void testGestures()
{
    Window w (1);
    int n = 0;
    for (auto* id : { "sub_level", "a_pos", "a_detune", "a_blend", "a_phase", "a_level", "a_w1", "a_w2", "c_size", "c_spray", "c_pos", "d_pos", "d_w1", "d_level" })
        n += st::testing::checkGestures (w.part (id), [&] (bool ok, const juce::String& what) { check (ok, juce::String (id) + ", " + what); });
    check (n == 14, "every dial was tried: " + juce::String (n));
    set (w.p, "a_coarse", 0.0f);
    auto& coarse = w.part ("a_coarse");
    drag (coarse, middle (coarse), middle (coarse).translated (0.0f, -36.0f));
    const float v = get (w.p, "a_coarse");
    check (v > 1.0f && std::abs (v - std::round (v)) < 0.001f, "coarse tuning goes in semitones: " + juce::String (v));

    const int aim = target::source (0, target::coarse);
    const auto before = w.p.patch.getRoutesTo (aim).size();
    if (auto* t = dynamic_cast<juce::DragAndDropTarget*> (&coarse))
    {
        const juce::DragAndDropTarget::SourceDetails lfo (st::Knob::makeModulationDragDescription (srcLfo + 3, juce::Colours::red), &coarse, { 5, 5 });
        check (t->isInterestedInDragSource (lfo), "it takes modulation");
        t->itemDropped (lfo);
        check (w.p.patch.getRoutesTo (aim).size() == before + 1, "an LFO dropped on it moves it");
        w.p.undoManager.undo();
        w.settle (20);
        check (w.p.patch.getRoutesTo (aim).size() == before, "and undo takes that away");
    }
}

/** Counts what is asked to be drawn anew within a component. */
struct RepaintCounter : juce::CachedComponentImage
{
    explicit RepaintCounter (int& c) : count (c) {}
    void paint (juce::Graphics&) override {}
    bool invalidateAll() override { ++count; return true; }
    bool invalidate (const juce::Rectangle<int>&) override { ++count; return true; }
    void releaseResources() override {}
    int& count;
};
void testRest()
{
    Window w (1);
    w.settle (400);
    int large = 0, small = 0;
    auto &a = *w.part ("a_display").getParentComponent(), &d = *w.part ("d_display").getParentComponent();
    a.setCachedComponentImage (new RepaintCounter (large));
    d.setCachedComponentImage (new RepaintCounter (small));
    large = small = 0;                          // setting them asks for one
    w.settle (300);
    check (large == 0 && small == 0, "nothing is drawn while nothing happens: " + juce::String (large) + ", " + juce::String (small));
    set (w.p, "a_pos", 12.0f);
    set (w.p, "d_pos", 12.0f);
    w.settle (150);
    check (large > 0 && small > 0, "but a moved position is");
}

/** What the pictures cost: a frame in which every source moves, and one at rest. */
void testCost()
{
    Window w (1);
    std::vector<std::unique_ptr<SourceDisplay>> all;
    for (int s = 0; s < 4; ++s) { all.push_back (std::make_unique<SourceDisplay> (*w.ed, s, SourceDisplay::Kind::large)); all.back()->setBounds (0, 0, 358, 112); }
    w.settle();
    juce::Image page (juce::Image::ARGB, 716, 224, true);
    const char* names[] = { "relief", "partials", "grains", "recording" };
    for (int s = 0; s < 4; ++s)
    {
        auto& d = *all[(size_t) s];
        double total = 0.0;
        for (int i = 0; i < 30; ++i)
        {
            set (w.p, ids::source (s, "pos"), (float) (30 + i));
            d.tick (0.016);
            juce::Graphics g (page);
            g.addTransform (juce::AffineTransform::scale (2.0f));
            const double from = test::threadMs();
            d.paintEntireComponent (g, false);
            if (i >= 5) total += test::threadMs() - from;
        }
        std::cout << "  " << names[s] << ": " << juce::String (total / 25.0, 3) << " ms a frame" << std::endl;
        check (total / 25.0 < 4.0, juce::String (names[s]) + " is cheap enough");
    }
}

}

static test::Suite sourcesUi ("Sources UI", [] { testTypes(); testDisplay(); testFlat(); testRandom(); testMeters(); testSmallPanel(); testSub(); testGestures(); testRest(); testCost(); });
