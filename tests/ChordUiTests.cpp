// the view's own parts are in there, and its menus, which cannot be opened in a test
#define makeChordView makeChordViewUnderTest
#include "Harness.h"
#include "../Source/ui/ChordView.cpp"
#include <st_shell/testing/st_gestures.h>

/*  The Chord view: what the mouse does to chords, pads and parameters, one undo step each; nothing to do at rest; what a frame costs. */

using namespace stsynth;
using test::check;

namespace
{
juce::Component* find (juce::Component& c, const juce::String& id)
{
    if (c.getComponentID() == id) return &c;
    for (auto* child : c.getChildren()) if (auto* f = find (*child, id)) return f;
    return nullptr;
}
juce::MouseEvent event (juce::Component& c, juce::Point<float> at, juce::Point<float> from, int clicks = 1, int mods = 0)
{
    const auto now = juce::Time::getCurrentTime();
    return { juce::Desktop::getInstance().getMainMouseSource(), at, juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | mods), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, now, from, now, clicks, at != from };
}

/** A window with the design's preset, showing the chords. */
struct Window
{
    Window (int preset = 1)
    {
        test::open (p);
        p.presets.loadPreset (preset);
        editor.reset (dynamic_cast<StSynthEditor*> (p.createEditor()));
        editor->showView (ViewKind::chord);
        run (0.3);
        p.undoManager.clearUndoHistory();
    }
    void run (double seconds)
    {
        juce::AudioBuffer<float> b (2, 400);
        st::pumpMessages (0.002);
        for (int i = 0; i < juce::roundToInt (seconds * 60.0); ++i)
        {
            for (int k = 0; k < 2; ++k) { juce::MidiBuffer none; p.processBlock (b, none); }
            if (i % 8 == 0) st::pumpMessages (0.001);
            editor->tick (1.0 / 60.0);
        }
    }
    juce::Component& part (const juce::String& id) { auto* c = find (*editor, id); jassert (c != nullptr); return *c; }
    /** From one place to another inside `frame`, in steps, with frames in between. */
    void drag (juce::Component& c, juce::Component& frame, std::vector<juce::Point<float>> way, bool release = true)
    {
        auto at = [&] (juce::Point<float> q) { return c.getLocalPoint (&frame, q); };
        c.mouseDown (event (c, at (way[0]), at (way[0])));
        run (0.03);
        for (size_t i = 1; i < way.size(); ++i)
            for (int k = 1; k <= 8; ++k)
            {
                c.mouseDrag (event (c, at (way[i - 1] + (way[i] - way[i - 1]) * ((float) k / 8.0f)), at (way[0])));
                run (0.02);
            }
        if (release) c.mouseUp (event (c, at (way.back()), at (way[0])));
        run (0.05);
    }
    bool undo() { const bool ok = p.undoManager.undo(); run (0.05); return ok; }
    std::vector<Chord> chords() { return p.patch.getChords(); }
    test::InitSynth p;
    std::unique_ptr<StSynthEditor> editor;
};
juce::Point<float> onRing (int pc, float r = kNames) { return onCircle ({ 228.0f, 228.0f }, r, 30.0f * (float) pc); }

/** Runs a menu entry whose text begins like this, also in submenus. */
bool choose (const juce::PopupMenu& m, const juce::String& text)
{
    for (juce::PopupMenu::MenuItemIterator it (m, true); it.next();)
        if (auto& i = it.getItem(); i.text.startsWith (text) && i.action != nullptr && i.isEnabled) { i.action(); return true; }
    return false;
}
/** Remembers what a component wants drawn anew. */
struct Recorder : juce::CachedComponentImage
{
    explicit Recorder (juce::RectangleList<int>& r, juce::Component& c) : list (r), owner (c) {}
    void paint (juce::Graphics& g) override { owner.paintEntireComponent (g, true); }
    bool invalidateAll() override { list.add (owner.getLocalBounds()); return true; }
    bool invalidate (const juce::Rectangle<int>& r) override { list.add (r.getIntersection (owner.getLocalBounds())); return true; }
    void releaseResources() override {}
    juce::RectangleList<int>& list;
    juce::Component& owner;
};
}

static test::Suite circle ("Chord circle", []
{
    Window w;
    auto& c = w.part ("circle");
    const auto before = w.chords();
    check (before.size() == 7 && before[0].mask == 0b001010010001, "the preset's first chord is A C E G");

    st::testing::click (c, onRing (11));
    w.run (0.05);
    check (w.chords()[0].mask == (before[0].mask | 1 << 11), "a press on a name adds the note");
    check (w.undo() && w.chords() == before, "one undo step takes it out again");
    st::testing::click (c, onRing (7, kPoints));
    w.run (0.05);
    check (w.chords()[0].mask == (before[0].mask & ~(1 << 7)) && w.chords()[0].root == 9, "a press on a point takes the note out");
    w.undo();

    w.drag (c, c, { onRing (7, kPoints), onRing (6, kPoints), onRing (5, kPoints) });
    check (w.chords()[0].mask == ((before[0].mask & ~(1 << 7)) | 1 << 5), "a point is dragged round the circle");
    check (w.undo() && w.chords() == before && ! w.p.undoManager.canUndo(), "the whole way is one undo step");
    w.drag (c, c, { onRing (4, kPoints), onRing (6, kPoints), onRing (9, kPoints) });
    check (std::popcount (w.chords()[0].mask) == 4 && w.chords()[0].has (8), "it does not run over another note");
    w.undo();

    w.drag (c, c, { onRing (4, kPoints), onRing (5, kPoints) }, false);
    w.p.presets.loadPreset (0);
    w.run (0.05);
    c.mouseDrag (event (c, onRing (6, kPoints), onRing (4, kPoints)));
    c.mouseUp (event (c, onRing (6, kPoints), onRing (4, kPoints)));
    w.run (0.05);
    check (w.chords().empty(), "a preset loaded while a point is dragged keeps its own chords");

    st::testing::click (c, onRing (2));
    w.run (0.05);
    check (w.chords().size() == 1 && w.chords()[0].mask == 1 << 2, "without a chord the first press makes one");
    st::testing::click (c, onRing (2));
    w.run (0.05);
    check (w.chords().size() == 1 && w.chords()[0].mask == 1 << 2, "its last note stays");
});

static test::Suite padsSuite ("Chord pads", []
{
    Window w;
    auto& row = w.part ("pads");
    const auto before = w.chords();
    auto& performer = w.p.engine.getPerformer();
    auto middle = [] (int i) { return PadRow::padArea (i).getCentre(); };
    auto press = [&] (int i, bool down)
    {
        auto& pad = w.part ("pad" + juce::String (i));
        const auto at = pad.getLocalPoint (&row, middle (i));
        if (down) pad.mouseDown (event (pad, at, at)); else pad.mouseUp (event (pad, at, at));
        w.run (0.3);
    };

    press (2, true);
    check (performer.isKeyDown (Performer::chordKeyNote (2)) && performer.getChord() == before[2], "a pad sounds while it is held");
    check (w.p.patch.getSelectedChord() == 2, "and is selected");
    press (2, false);
    check (! performer.isKeyDown (Performer::chordKeyNote (2)), "letting go ends it");
    check (! w.p.undoManager.canUndo(), "playing is no undo step");

    w.drag (w.part ("pad1"), row, { middle (1), middle (3) });
    auto expected = before;
    std::rotate (expected.begin() + 1, expected.begin() + 2, expected.begin() + 4);
    check (w.chords() == expected && w.p.patch.getSelectedChord() == 3, "a pad is dragged to another place and stays selected");
    check (! performer.isKeyDown (Performer::chordKeyNote (1)), "without sounding on");
    check (w.undo() && w.chords() == before && ! w.p.undoManager.canUndo(), "that is one undo step");
    w.drag (w.part ("pad5"), row, { middle (5), middle (0), { -300.0f, 560.0f } });
    check (w.chords()[0] == before[5] && w.chords()[1] == before[0] && w.chords().size() == 7, "it stops at the first place");
    w.undo();
    w.drag (w.part ("pad0"), row, { middle (0), middle (2) }, false);
    w.p.presets.loadPreset (0);
    w.run (0.1);
    auto& pad = w.part ("pad0");
    pad.mouseUp (event (pad, { 60.0f, 60.0f }, { 20.0f, 60.0f }));
    w.run (0.1);
    check (w.chords().empty(), "a preset loaded while a pad is dragged keeps its own chords");

    // the empty pad
    w.p.undoManager.clearUndoHistory();
    st::testing::click (w.part ("pad0"), w.part ("pad0").getLocalPoint (&row, middle (0)));
    w.run (0.05);
    check (w.chords().size() == 1 && ! w.chords()[0].isEmpty(), "the empty pad takes a suggestion");
    check (w.undo() && w.chords().empty(), "undone in one step");
    for (int n : { 50, 53, 57, 60 }) w.p.playNote (n, 0.8f, true);
    w.run (0.3);
    st::testing::click (w.part ("pad0"), w.part ("pad0").getLocalPoint (&row, middle (0)));
    w.run (0.05);
    check (w.chords().size() == 1 && w.chords()[0].root == 2 && w.chords()[0].mask == 0b001000100101, "or the chord that is held");
    for (int n : { 50, 53, 57, 60 }) w.p.playNote (n, 0.0f, false);
});

/** The light lies on the pad whose chord the circle draws. The selected one, which a press on the circle changes, keeps only its edge while
    something else sounds. */
static test::Suite lights ("Chord pads: selected and sounding", []
{
    Window w;
    test::set (w.p, ids::strum ("time"), 0.0f);
    w.p.patch.setSelectedChord (0);
    w.run (0.3);
    // how far the colour of a pad's face, or of its edge, is from that of a pad that nothing happens to
    auto from = [&] (int i, juce::Point<int> at)
    {
        auto colour = [&] (int k) { auto& pad = w.part ("pad" + juce::String (k)); return pad.createComponentSnapshot (pad.getLocalBounds(), true, 1.0f).getPixelAt (at.x, at.y); };
        const auto a = colour (i), b = colour (5);
        return std::abs (a.getRed() - b.getRed()) + std::abs (a.getGreen() - b.getGreen()) + std::abs (a.getBlue() - b.getBlue());
    };
    auto face = [&] (int i) { return from (i, { 145, 85 }) > 12; };
    auto edge = [&] (int i) { return from (i, { 80, 10 }) > 12; };
    auto told = [&] { juce::String s; for (int i = 0; i < 5; ++i) s << (face (i) ? "F" : edge (i) ? "e" : "-"); return s; };
    check (told() == "F----", "at rest the selected one is lit: " + told());
    auto playing = [&] (int note, const char* expected, const juce::String& what)
    {
        w.p.playNote (note, 0.8f, true);
        w.run (0.3);
        check (told() == expected, what + ": " + told());
        w.p.playNote (note, 0.0f, false);
        w.run (2.0);
        check (told() == "F----", what + ", let go: " + told());
    };
    playing (Performer::chordKeyNote (2), "e----", "a key that is no pad's");
    test::set (w.p, ids::chord ("keys"), 1.0f);
    playing (Performer::chordKeyNote (0), "F----", "its own key");
    playing (Performer::chordKeyNote (2), "e-F--", "the key of another");
    playing (61, "e----", "a note of no chord");
    test::set (w.p, ids::chord ("one"), 1.0f);
    playing (60, "e----", "one finger plays Cmaj7, which is on no pad");
    playing (69, "F----", "one finger plays Am7, which is");
    w.p.playNote (Performer::chordKeyNote (2), 0.8f, true);
    w.run (0.3);
    st::testing::click (w.part ("circle"), onRing (1));
    w.run (0.1);
    check (told() == "F-e--" || told() == "F----", "an edited chord is shown for a moment although another sounds: " + told());
    w.p.playNote (Performer::chordKeyNote (2), 0.0f, false);
});

static test::Suite menus ("Chord menus", []
{
    Window w;
    Harmony h (*w.editor);
    PadRow row (h);
    PitchCircle c (h);
    KeyChoice key (h);
    const auto before = w.chords();
    auto after = [&] { w.run (0.02); h.refresh (0.1); return w.chords(); };
    after();

    check (choose (row.menuFor (1), juce::String::fromUTF8 ("\xe2\x88\x92") + "2 semitones") && after()[1] == theory::transposed (before[1], -2), "transpose");
    w.undo(); after();
    check (choose (row.menuFor (0), "Copy") && choose (row.menuFor (7), "Paste") && after().size() == 8 && w.chords()[7] == before[0], "copy, paste into the empty pad");
    check (choose (row.menuFor (3), "Paste") && after()[3] == before[0] && w.chords().size() == 8, "and over another");
    w.undo(); w.undo(); after();
    check (w.chords() == before, "each of them one undo step");
    h.select (4);
    check (choose (row.menuFor (2), "Clear") && after().size() == 6 && w.p.patch.getSelectedChord() == 3, "clear leaves no gap and keeps the selection");
    w.undo(); after();
    for (int i = 0; i < 7; ++i) { choose (row.menuFor (0), "Clear"); after(); }
    check (w.chords().empty() && w.p.patch.getSelectedChord() == 0, "all of them can go");
    w.p.undoManager.clearUndoHistory();

    for (int scale = 0; scale < w.p.param (ids::scale).getAllValueStrings().size(); ++scale)
        for (int k = 0; k < 12; k += 5)
        {
            test::set (w.p, ids::key, (float) k);
            test::set (w.p, ids::scale, (float) scale);
            h.refresh (0.1);
            for (auto& p : kProgressions)
            {
                const auto chords = h.progression (p);
                bool fine = chords.size() == std::strlen (p.degrees) && (int) chords.size() <= kMaxChords;
                for (auto& chord : chords) fine = fine && ! chord.isEmpty();
                if (! fine) check (false, juce::String (p.name) + " in scale " + juce::String (scale));
            }
        }
    test::set (w.p, ids::key, 0.0f);
    test::set (w.p, ids::scale, 0.0f);
    test::set (w.p, ids::chord ("size"), 0.0f);
    h.refresh (0.1);
    w.p.undoManager.clearUndoHistory();
    check (choose (row.menuFor (0), "Homeward") && after().size() == 4, "a progression fills the pads");
    juce::StringArray names;
    for (auto& chord : w.chords()) names.add (h.nameOf (chord));
    check (names.joinIntoString (" ") == "C G Am F", "in the key that is set: " + names.joinIntoString (" "));
    check (w.undo() && w.chords().empty(), "and is one undo step");

    choose (row.menuFor (0), "Homeward"); after();
    check (choose (c.menuFor (4), "Make E the lowest") && after()[0].bass == 4 && w.chords()[0].root == 0, "a note becomes the lowest");
    check (choose (c.menuFor (7), "Make G the root") && after()[0].root == 7, "or the root");

    w.p.undoManager.clearUndoHistory();
    check (choose (key.menu(), "Dorian") && w.p.getChoice (ids::scale) == 2, "the menu sets the scale");
    check (choose (key.menu(), juce::String::fromUTF8 ("F\xe2\x99\xaf")) && w.p.getChoice (ids::key) == 6, "and the key");
    check (w.undo() && w.p.getChoice (ids::key) == 0 && w.p.getChoice (ids::scale) == 2 && w.undo() && w.p.getChoice (ids::scale) == 0, "one undo step each");
});

static test::Suite controls ("Chord controls", []
{
    Window w;
    auto* view = w.part ("circle").getParentComponent();
    check (st::testing::checkGestures (*view, check) >= 10, "all dials have the family's gestures");

    auto& level = w.part ("level1");
    auto& prm = w.p.param (ids::source (1, "level"));
    st::testing::checkGesturesAt (level, { 70.0f, 9.0f }, prm, check);
    st::pumpMessages (0.6);                                     // (the tree takes values set from outside a little later)
    w.p.undoManager.clearUndoHistory();
    const float was = prm.getValue();
    const juce::Point<float> cap { 12.0f + 122.0f * was, 9.0f };
    w.drag (level, level, { cap, cap.translated (-30.0f, 0.0f), cap.translated (-48.8f, 0.0f) });
    check (std::abs (prm.getValue() - (was - 0.4f)) < 0.01f, "the cap follows the mouse");
    check (w.undo() && std::abs (prm.getValue() - was) < 1.0e-4f, "undo brings it back: " + juce::String (prm.getValue(), 3) + ", " + juce::String (was, 3));
    check (! w.p.undoManager.canUndo(), "in one step");
    w.drag (level, level, { { 12.0f + 122.0f * 0.2f, 9.0f }, { 12.0f + 122.0f * 0.25f, 9.0f } });
    check (std::abs (prm.getValue() - 0.25f) < 0.01f, "from beside it, it comes to the mouse");
    w.undo();

    // whole steps
    auto& invert = w.p.param (ids::chord ("invert"));
    test::set (w.p, ids::chord ("invert"), 0.0f);
    w.p.undoManager.clearUndoHistory();
    st::Knob* dial = nullptr;
    for (auto* c : view->getChildren()) if (auto* k = dynamic_cast<st::Knob*> (c); k != nullptr && &k->getParameter() == &invert) dial = k;
    check (dial != nullptr, "there is a dial for the inversion");
    if (dial != nullptr)
    {
        const auto at = dial->getDialBounds().getCentre();
        w.drag (*dial, *dial, { at, at.translated (0.0f, -70.0f) });
        const float plain = invert.convertFrom0to1 (invert.getValue());
        check (plain >= 1.0f && std::abs (plain - std::round (plain)) < 1.0e-4f, "it moves in steps: " + juce::String (plain));
        check (w.undo() && invert.getValue() < 0.001f, "the inversion is one undo step");
    }

    // macros
    auto& macroDial = w.part ("macro0");
    const auto name = w.p.patch.getMacroName (0);
    st::testing::doubleClick (macroDial, { (float) macroDial.getWidth() * 0.5f, 90.0f + 38.0f });
    auto* field = st::testing::openField (macroDial);
    check (field != nullptr && field->getText() == name, "a double click on a macro's name opens it");
    if (field != nullptr)
    {
        field->setText ("Glow", false);
        if (field->onReturnKey) field->onReturnKey();
        w.run (0.05);
        check (w.p.patch.getMacroName (0) == "Glow" && std::abs (test::get (w.p, ids::macro (0)) - 62.0f) < 0.1f, "and renames it, not its value");
        check (w.undo() && w.p.patch.getMacroName (0) == name, "a name is one undo step");
    }

    // what may follow
    const auto before = w.chords();
    auto& next = w.part ("next0");
    test::set (w.p, ids::chord ("one"), 0.0f);
    w.run (0.1);
    const auto at = next.getLocalBounds().toFloat().getCentre();
    next.mouseDown (event (next, at, at));
    w.run (0.4);
    int sounding = 0;
    for (int n = 0; n < 128; ++n) sounding += w.p.engine.getPerformer().isSounding (n) ? 1 : 0;
    check (sounding >= 3, "a suggestion sounds while it is held: " + juce::String (sounding) + " notes");
    next.mouseUp (event (next, at, at));
    w.run (0.3);
    sounding = 0;
    for (int n = 0; n < 128; ++n) sounding += w.p.engine.getPerformer().isKeyDown (n) ? 1 : 0;
    check (sounding == 0 && w.chords() == before, "and changes nothing");
    w.run (1.0);
    w.p.undoManager.clearUndoHistory();
    st::testing::doubleClick (next, at);
    w.run (0.05);
    check (w.chords().size() == 8 && w.p.patch.getSelectedChord() == 7, "a double click puts it on a pad");
    check (w.undo() && w.chords() == before, "that is one undo step");

    // or dropping it on one
    auto* pad = dynamic_cast<juce::DragAndDropTarget*> (&w.part ("pad2"));
    const Chord dropped { 2, 2, 0b001000100100 };
    const juce::DragAndDropTarget::SourceDetails details (kDragged + juce::String (dropped.root) + "," + juce::String (dropped.bass) + "," + juce::String ((int) dropped.mask), &next, { 20, 20 });
    check (pad != nullptr && pad->isInterestedInDragSource (details), "a pad takes a chord that is dragged");
    if (pad != nullptr)
    {
        pad->itemDragEnter (details);
        pad->itemDropped (details);
        w.run (0.05);
        check (w.chords().size() == 7 && w.chords()[2] == dropped, "it replaces the pad it is dropped on");
        check (w.undo() && w.chords() == before, "as one undo step");
    }

    // everything stays alive while presets come and go
    w.drag (macroDial, macroDial, { { 92.0f, 90.0f }, { 92.0f, 60.0f } }, false);
    for (int i : { 0, 1, 0, 1 }) { w.p.presets.loadPreset (i); w.run (0.05); }
    macroDial.mouseUp (event (macroDial, { 92.0f, 60.0f }, { 92.0f, 90.0f }));
    check (w.chords() == before && w.p.patch.getMacroName (0) == name, "a preset arrives whole while the view is open");
    w.editor->showView (ViewKind::home);
    w.run (0.05);
    w.editor->showView (ViewKind::chord);
    w.run (0.05);
});

static test::Suite cost ("Chord drawing", []
{
    Window w;
    auto& view = dynamic_cast<View&> (*w.part ("circle").getParentComponent());
    juce::RectangleList<int> dirty;
    view.setCachedComponentImage (new Recorder (dirty, view));
    juce::Image screen (juce::Image::ARGB, 2560, 1232, true);
    // as the window does it: only what has changed, at two pixels a point
    double worst = 0.0, work = 0.0;                             // ms of the slowest frame, millions of instructions a frame
    auto frames = [&] (int n)
    {
        double sum = 0.0;
        worst = work = 0.0;
        for (int i = 0; i < n; ++i)
        {
            dirty.clear();
            { juce::AudioBuffer<float> b (2, 400); juce::MidiBuffer none; w.p.processBlock (b, none); w.p.processBlock (b, none); }
            const double done = test::millionInstructions(), t0 = test::threadMs();
            view.tick (1.0 / 60.0);
            if (! dirty.isEmpty())
            {
                juce::Graphics g (screen);
                g.addTransform (juce::AffineTransform::scale (2.0f));
                g.reduceClipRegion (dirty);
                view.paintEntireComponent (g, true);
            }
            const double ms = test::threadMs() - t0;
            work += (test::millionInstructions() - done) / n;
            sum += ms;
            worst = juce::jmax (worst, ms);
        }
        return sum / n;
    };
    test::set (w.p, ids::chord ("keys"), 1.0f);
    frames (20);
    w.run (4.0);
    dirty.clear();
    for (int i = 0; i < 120; ++i) { juce::AudioBuffer<float> b (2, 400); juce::MidiBuffer none; w.p.processBlock (b, none); view.tick (1.0 / 60.0); }
    check (dirty.isEmpty(), "at rest nothing is drawn: " + dirty.getBounds().toString());

    w.p.playNote (Performer::chordKeyNote (0), 0.8f, true);
    frames (30);
    const double mean = frames (240);
    std::cout << "  " << juce::String (mean, 2) << " ms a frame while a chord sounds, at most " << juce::String (worst, 2) << "; " << juce::String (work, 1) << " million instructions" << std::endl;
    check (test::isCheap (mean, work, 4.0, 25.0), "a frame of the whole view stays short: " + juce::String (mean, 2) + " ms, " + juce::String (work, 1) + " million instructions");
    view.setCachedComponentImage (nullptr);
});
