#include "Harness.h"
#include <st_shell/testing/st_gestures.h>

/*  The sound editor and the clip editor, worked with the mouse and the keys: what a gesture changes, and that one step of undo
    brings it back. */

using namespace stsynth;
using test::check;

namespace
{
constexpr int kCmd = juce::ModifierKeys::commandModifier, kShift = juce::ModifierKeys::shiftModifier, kAlt = juce::ModifierKeys::altModifier;

juce::Component* find (juce::Component& root, const juce::String& id)
{
    if (root.getComponentID() == id) return &root;
    for (auto* c : root.getChildren()) if (auto* found = find (*c, id)) return found;
    return nullptr;
}

/** A window with its editor, by hand. */
struct Bench
{
    test::InitSynth p;
    std::unique_ptr<StSynthEditor> e;
    juce::Component none;
    Bench()
    {
        test::open (p);
        e.reset (dynamic_cast<StSynthEditor*> (p.createEditor()));
        run();
    }
    ~Bench() { e = nullptr; }
    /** Messages delivered, some frames drawn. */
    void run (int frames = 6)
    {
        for (int i = 0; i < 3; ++i) { st::pumpMessages (0.004); for (int k = 0; k < frames; ++k) e->tick (1.0 / 60.0); }
    }
    juce::Component& part (const juce::String& id)
    {
        auto* c = find (*e, id);
        check (c != nullptr, "there is a part called " + id);
        return c != nullptr ? *c : none;
    }
    bool isOpen (const juce::String& id) { return find (*e, id) != nullptr; }
    void undo() { p.undoLastStep(); run(); }
    void redo() { p.redoLastStep(); run(); }

    void drag (juce::Component& c, std::initializer_list<juce::Point<float>> way, int mods = 0)
    {
        const auto now = juce::Time::getCurrentTime();
        const auto from = *way.begin();
        auto event = [&] (juce::Point<float> at, bool moved) { return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), at, juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | mods), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, now, from, now, 1, moved); };
        c.mouseDown (event (from, false));
        auto last = from;
        for (auto to : way)
        {
            for (int i = 1; i <= 6; ++i) c.mouseDrag (event (last + (to - last) * ((float) i / 6.0f), true));
            last = to;
            e->tick (0.1);
        }
        c.mouseUp (event (last, true));
        run();
    }
    void click (const juce::String& id, int mods = 0)
    {
        auto& c = part (id);
        const juce::ScopedValueSetter<juce::ModifierKeys> held (juce::ModifierKeys::currentModifiers, juce::ModifierKeys (mods));
        st::testing::click (c, c.getLocalBounds().toFloat().getCentre(), mods);
        run();
    }
    void key (const juce::String& id, juce::KeyPress k) { part (id).keyPressed (k); run(); }
    juce::String table() { return p.patch.getContent (0).table; }
    int numFrames() { return juce::StringArray::fromTokens (table(), ";", "").size(); }
};

juce::KeyPress cmd (juce::juce_wchar c) { return { (int) c, juce::ModifierKeys::commandModifier, 0 }; }

//==============================================================================
// Places in the roll: 44 px of keys, 14 px of ruler, rows of 8 px, 12 px for the scroll bar; the lowest row starts as 48
constexpr float kBars = 724.0f - 44.0f - 12.0f;
juce::Point<float> at (float beat, int step, float beats = 4.0f) { return { 44.0f + beat / beats * kBars, 14.0f + (37.0f - (float) (step + 12)) * 8.0f + 4.0f }; }
Clip clipOf (std::initializer_list<ClipNote> notes, int bars = 1)
{
    Clip c;
    c.bars = bars;
    for (auto& n : notes) c.notes[(size_t) c.count++] = n;
    return c;
}
bool near (float a, float b) { return std::abs (a - b) < 0.002f; }
bool is (const ClipNote& n, float start, float length, int step) { return near (n.start, start) && near (n.length, length) && n.note == 60 + step; }
}


static test::Suite drawing ("editor: drawing a sound", []
{
    Bench b;
    const auto before = b.table();
    b.e->showContentEditor (0);
    b.run();
    auto& bars = b.part ("bars");
    st::testing::click (b.part ("frames"), { 200.0f, 20.0f });
    b.run();
    check (b.table() == before, "looking at a sound changes nothing");

    // 32 bars between x 28 and 434
    auto x = [] (int harmonic) { return 28.0f + 406.0f / 32.0f * ((float) harmonic - 0.5f); };
    b.drag (bars, { { x (3), 60.0f }, { x (20), 100.0f } });
    const auto drawn = b.table();
    check (drawn.startsWith ("drawn:"), "a stroke makes it a drawn sound: " + drawn.substring (0, 60));
    b.undo();
    check (b.table() == before, "one step of undo brings the first sound back: " + b.table().substring (0, 60));
    b.redo();
    check (b.table() == drawn, "and redo the stroke");
    const int frames = b.numFrames();
    check (frames >= 1 && frames <= 8, "at most eight frames");

    b.click ("Saw", kShift);
    auto levels = [&] (int frame) { return juce::StringArray::fromTokens (juce::StringArray::fromTokens (b.table().fromFirstOccurrenceOf (":", false, false), ";", "")[frame], ",", ""); };
    bool saw = true;
    for (int f = 0; f < frames; ++f) for (int h : { 1, 2, 5, 32 }) saw = saw && std::abs (levels (f)[h - 1].getFloatValue() - 1.0f / (float) h) < 0.002f;
    check (saw, "Shift-click on a shape draws it in all frames");
    b.undo();
    check (b.table() == drawn, "one step for all of them");

    b.click ("Saw", kShift);
    b.click ("Clear", kShift);
    st::testing::click (bars, { x (7), 90.0f });
    b.run();
    bool one = false;
    for (int f = 0; f < frames; ++f) one = one || levels (f).size() == 7;
    check (one, "a click sets one harmonic");
    st::testing::click (bars, { x (7), 90.0f }, kCmd);
    b.run();
    check (! b.table().contains (",") , "Cmd-click takes it out: " + b.table());
    b.drag (bars, { { x (1), 24.0f }, { x (30), 24.0f }, { x (32), 140.0f } }, kShift);
    {
        int f = 0;
        while (f < frames && levels (f).size() < 5) ++f;
        const auto l = levels (f);
        bool falls = l.size() > 20;
        for (int h = 1; h < l.size(); ++h) falls = falls && l[h].getFloatValue() <= l[h - 1].getFloatValue() + 0.002f;
        check (falls && l[8].getFloatValue() < 0.8f, "Shift draws a straight line to where the mouse is now");
    }

    b.click ("Saw", kShift);
    st::testing::doubleClick (bars, { x (4), 120.0f });
    if (auto* field = st::testing::openField (bars))
    {
        field->setText (juce::String::fromUTF8 ("\xe2\x88\x92") + "20", false);
        if (field->onReturnKey) field->onReturnKey();
        b.run();
        bool typed = false;
        for (int f = 0; f < frames; ++f) typed = typed || near (levels (f)[3].getFloatValue(), 0.1f);
        check (typed, "a level can be typed in dB");
    }
    else check (false, "double-click opens a field");

    // sources of another kind have their own drawing
    const auto spectrum = b.p.patch.getContent (0).spectrum, table = b.table();
    test::set (b.p, "a_type", (float) SourceType::spectral);
    b.run();
    check (b.isOpen ("bars"), "still the drawing for a spectrum");
    b.click ("Organ");
    check (b.p.patch.getContent (0).spectrum.startsWith ("drawn:") && b.table() == table && spectrum != b.p.patch.getContent (0).spectrum, "it draws the spectrum now, not the table");
});

static test::Suite frameRow ("editor: frames", []
{
    Bench b;
    auto c = b.p.patch.getContent (0);
    c.table = "drawn:1;1,0.5;1,0,0.25";
    b.p.patch.setContent (0, c);
    b.e->showContentEditor (0);
    b.run();
    auto& row = b.part ("frames");
    auto tile = [] (int i) { return juce::Point<float> (80.0f * (float) i + 30.0f, 24.0f); };

    b.drag (row, { tile (0), tile (2) });
    check (b.table() == "drawn:1,0.5;1,0,0.25;1", "dragging a frame moves it: " + b.table());
    b.undo();
    check (b.table() == "drawn:1;1,0.5;1,0,0.25", "one step back");
    st::testing::click (row, tile (1));
    b.click ("duplicate");
    check (b.table() == "drawn:1;1,0.5;1,0.5;1,0,0.25", "duplicated beside itself: " + b.table());
    b.click ("delete");
    check (b.table() == "drawn:1;1,0.5;1,0,0.25", "deleted: " + b.table());
    st::testing::click (row, tile (3));
    b.run();
    check (b.table() == "drawn:1;1,0.5;1,0,0.25;1", "the empty place adds a sine: " + b.table());
    b.part ("contentEditor").keyPressed (juce::KeyPress (juce::KeyPress::deleteKey));
    b.run();
    check (b.numFrames() == 3, "the delete key takes the selected frame");
    st::testing::doubleClick (row, tile (1));
    b.run();
    check (near (test::get (b.p, "a_pos"), 50.0f), "double-click lets Position go to the frame: " + juce::String (test::get (b.p, "a_pos")));
    for (int i = 0; i < 12; ++i) b.click ("duplicate");
    check (b.numFrames() == 8, "never more than eight");
    for (int i = 0; i < 12; ++i) b.click ("delete");
    check (b.numFrames() == 1, "never fewer than one");
});

static test::Suite following ("editor: follows the source", []
{
    Bench b;
    test::set (b.p, "a_type", (float) SourceType::sample);
    b.e->showContentEditor (0);
    b.run();
    check (b.isOpen ("wave") && ! b.isOpen ("bars"), "a recording for a sample");
    test::set (b.p, "a_type", (float) SourceType::wavetable);
    b.run();
    check (b.isOpen ("bars") && ! b.isOpen ("wave"), "the drawing for a wavetable");

    auto& bars = b.part ("bars");
    bars.mouseDown (st::testing::mouseEvent (bars, { 100.0f, 60.0f }));
    for (int i : { 1, 0 })
    {
        b.p.presets.loadPreset (i);
        b.run();
        const auto state = b.table();
        if (b.isOpen ("bars")) { auto& now = b.part ("bars"); now.mouseDrag (st::testing::mouseEvent (now, { 160.0f + (float) i, 90.0f })); now.mouseUp (st::testing::mouseEvent (now, { 160.0f, 90.0f })); }
        b.run();
        check (b.table() == state, "a stroke from before the preset does not get into it: " + state.substring (0, 40) + " -> " + b.table().substring (0, 40));
    }
    check (b.isOpen ("contentEditor"), "the editor stays open when a preset is loaded");
});

static test::Suite keysOrNot ("editor: follows the keys or not", []
{
    Bench b;
    auto pictureOf = [&b] (const juce::String& id) { auto& c = b.part (id); return c.createComponentSnapshot (c.getLocalBounds()); };
    auto differs = [] (const juce::Image& x, const juce::Image& y)
    {
        for (int j = 0; j < x.getHeight(); ++j) for (int i = 0; i < x.getWidth(); ++i) if (x.getPixelAt (i, j) != y.getPixelAt (i, j)) return true;
        return false;
    };
    for (auto [source, type] : { std::pair (0, SourceType::wavetable), std::pair (1, SourceType::spectral), std::pair (2, SourceType::granular), std::pair (3, SourceType::sample), std::pair (3, SourceType::wavetable) })
    {
        const auto keys = ids::source (source, "keys"), root = ids::source (source, "root"), what = sourceTypeNames()[(int) type] + " " + ids::source (source, "") + ": ";
        const bool drawn = type == SourceType::wavetable || type == SourceType::spectral;
        test::set (b.p, ids::source (source, "type"), (float) type);
        test::pumpUntilReady (b.p);
        b.run();
        const auto was = pictureOf (ids::source (source, "picture"));
        b.e->showContentEditor (source);
        b.run();
        check (test::get (b.p, keys) > 0.5f && b.part ("root").isVisible() != drawn, what + "follows; only a recording says which key it was recorded at");
        b.click ("keys");
        check (test::get (b.p, keys) < 0.5f && b.part ("root").isVisible(), what + "a click ends it, and the note can be chosen");
        const float before = test::get (b.p, root);
        b.drag (b.part ("root"), { { 40.0f, 10.0f }, { 40.0f, -40.0f } });
        check (test::get (b.p, root) > before, what + "up is higher");
        check (differs (was, pictureOf (ids::source (source, "picture"))), what + "its picture says so");
        b.undo();
        b.undo();
        check (test::get (b.p, keys) > 0.5f && juce::exactlyEqual (test::get (b.p, root), before), what + "two steps back");
        b.e->closePopover();
        b.run();
    }
});

static test::Suite places ("editor: start, end and loop", []
{
    Bench b;
    test::set (b.p, "a_type", (float) SourceType::sample);
    test::set (b.p, "a_loop", 1);
    b.e->showContentEditor (0);
    b.run (20);
    auto& wave = b.part ("wave");
    auto x = [] (float percent) { return 6.34f * percent; };
    auto value = [&] (const char* id) { return test::get (b.p, "a_" + juce::String (id)); };
    auto ordered = [&] { return value ("pos") <= value ("lstart") + 0.01f && value ("lstart") < value ("lend") && value ("lend") <= value ("end") + 0.01f; };

    b.drag (wave, { { x (25), 180.0f }, { x (40), 180.0f } });
    check (std::abs (value ("lstart") - 40.0f) < 0.5f, "the loop's start follows the mouse: " + juce::String (value ("lstart")));
    b.undo();
    check (near (value ("lstart"), 25.0f), "one step back");
    b.drag (wave, { { x (0) + 1.0f, 60.0f }, { x (60), 60.0f } });
    check (near (value ("pos"), 25.0f) && ordered(), "the start stops at the loop: " + juce::String (value ("pos")));
    b.drag (wave, { { x (100) - 1.0f, 60.0f }, { x (5), 60.0f } });
    check (near (value ("end"), 90.0f) && ordered(), "the end stops at the loop: " + juce::String (value ("end")));
    b.drag (wave, { { x (90) - 2.0f, 180.0f }, { x (2), 180.0f } });
    check (ordered(), "the loop's end stays behind its start");
    b.undo();
    b.drag (wave, { { x (50), 220.0f - 24.0f }, { x (45), 220.0f - 24.0f } });
    check (near (value ("lstart"), 25.0f) && near (value ("lend"), 90.0f), "a loop between start and end has no room to move");
    test::set (b.p, "a_pos", 0);
    b.run();
    b.drag (wave, { { x (50), 220.0f - 24.0f }, { x (40), 220.0f - 24.0f } });
    check (std::abs (value ("lstart") - 15.0f) < 0.3f && std::abs (value ("lend") - 80.0f) < 0.3f, "its bar moves both ends: " + juce::String (value ("lstart")) + ", " + juce::String (value ("lend")));
    b.undo();
    check (near (value ("lstart"), 25.0f) && near (value ("lend"), 90.0f), "as one step");
    st::testing::click (wave, { x (25), 180.0f }, kCmd);
    b.run();
    check (near (value ("lstart"), 25.0f), "Cmd-click resets");

    test::set (b.p, "a_type", (float) SourceType::granular);
    test::set (b.p, "a_pos", 50);
    test::set (b.p, "a_spray", 40);
    b.run();
    check (! b.part ("End").isVisible() && ! b.part ("loopOn").isVisible() && b.part ("spray").isVisible(), "grains have no end and no loop, but a spray");
    b.drag (wave, { { x (58), 180.0f }, { x (68), 180.0f } });
    check (std::abs (value ("spray") - 60.0f) < 1.0f && near (value ("pos"), 50.0f), "the edge of the region sets the spray: " + juce::String (value ("spray")));
    b.undo();
    check (near (value ("spray"), 40.0f), "one step back");
});

static test::Suite missing ("editor: a file that is not there", []
{
    Bench b;
    test::set (b.p, "a_type", (float) SourceType::sample);
    auto c = b.p.patch.getContent (0);
    c.sample = "/nowhere/at all/gone.wav";
    b.p.patch.setContent (0, c);
    b.e->showContentEditor (0);
    for (int i = 0; i < 100 && b.p.library.getProblem (0, SourceType::sample).isEmpty(); ++i) b.run();
    check (b.p.library.getProblem (0, SourceType::sample).isNotEmpty(), "the library says so");
    auto& wave = b.part ("wave");
    b.drag (wave, { { 100.0f, 60.0f }, { 300.0f, 60.0f } });
    st::testing::doubleClick (wave, { 300.0f, 60.0f });
    wave.mouseMagnify (st::testing::mouseEvent (wave, { 100.0f, 60.0f }), 3.0f);
    b.run();
    check (b.p.patch.getContent (0).sample == c.sample, "nothing to take hold of, and the file is still remembered");
});

//==============================================================================
static test::Suite notes ("clip editor: notes", []
{
    Bench b;
    b.p.patch.setClip (0, {});
    b.e->showClip();
    b.run();
    auto& roll = b.part ("roll");
    auto clip = [&] { return b.p.patch.getClip (0); };

    b.drag (roll, { at (1.05f, 3) });
    check (clip().count == 1 && is (clip().notes[0], 1.0f, 0.25f, 3), "a click adds a note on the grid");
    b.undo();
    check (clip().count == 0, "one step back");
    b.drag (roll, { at (1.05f, 3), at (1.9f, 3) });
    check (clip().count == 1 && is (clip().notes[0], 1.0f, 1.0f, 3), "dragging on sets its length: " + juce::String (clip().notes[0].length));
    b.drag (roll, { at (1.4f, 3), at (2.4f, 8) });
    check (is (clip().notes[0], 2.0f, 1.0f, 8), "dragging it moves it");
    b.undo();
    check (is (clip().notes[0], 1.0f, 1.0f, 3), "as one step");
    b.drag (roll, { at (1.985f, 3), at (2.5f, 3) });
    check (is (clip().notes[0], 1.0f, 1.5f, 3), "its right end makes it longer: " + juce::String (clip().notes[0].length));
    b.drag (roll, { at (1.4f, 3), at (1.4f, 10) }, kAlt);
    check (clip().count == 2, "Alt-drag leaves a copy");
    b.undo();
    check (clip().count == 1, "as one step");
    b.drag (roll, { at (1.4f, 3), at (1.8f, 3) }, kShift);
    check (clip().count == 1 && is (clip().notes[0], 1.0f, 1.5f, 3) , "Shift-click lets a selected note go");
    b.drag (roll, { at (1.4f, 3), at (1.47f, 3) }, kShift);
    check (std::abs (clip().notes[0].start - 1.07f) < 0.01f, "and Shift moves off the grid: " + juce::String (clip().notes[0].start));
    b.undo();
    st::testing::doubleClick (roll, at (1.4f, 3));
    b.run();
    check (clip().count == 0, "double-click removes it");
    st::testing::doubleClick (roll, at (3.1f, 0));
    b.run();
    check (clip().count == 1, "but not the note that its first click has added");
    b.drag (roll, { at (0.6f, 0), at (-3.0f, 30) });
    check (clip().count >= 1 && clip().notes[0].start >= 0.0f, "nothing leaves the clip");

    b.p.patch.setClip (0, clipOf ({ { 0.0f, 0.5f, 60, 0.8f }, { 1.0f, 0.5f, 64, 0.8f }, { 2.0f, 0.5f, 67, 0.8f } }));
    b.run();
    b.drag (roll, { at (0.8f, 12), at (2.8f, -3) }, kShift);
    b.key ("roll", juce::KeyPress (juce::KeyPress::upKey));
    check (clip().notes[0].note == 60 && clip().notes[1].note == 65 && clip().notes[2].note == 68, "a box selects what it touches, the arrows move it");
    b.undo();
    check (clip().notes[1].note == 64 && clip().notes[2].note == 67, "one step back");
    b.key ("roll", juce::KeyPress (juce::KeyPress::deleteKey));
    check (clip().count == 1, "the selection outlives undo, and Delete removes it");
    b.undo();
    b.key ("roll", cmd ('a'));
    test::set (b.p, ids::clipOn, 0);
    b.click ("bars2");
    b.key ("roll", cmd ('d'));
    check (clip().bars == 2 && clip().count == 6 && is (clip().notes[3], 2.5f, 0.5f, 0), "Cmd-D puts the selection behind itself: " + juce::String (clip().notes[3].start));
    b.key ("roll", cmd ('a'));
    b.key ("roll", juce::KeyPress (juce::KeyPress::backspaceKey));
    check (clip().count == 0, "Cmd-A and Delete empty the clip");
});

static test::Suite velocities ("clip editor: velocity", []
{
    Bench b;
    b.p.patch.setClip (0, clipOf ({ { 0.0f, 0.5f, 60, 0.8f }, { 1.0f, 0.5f, 64, 0.8f }, { 2.0f, 0.5f, 67, 0.8f } }));
    b.e->showClip();
    b.run();
    auto& roll = b.part ("roll");
    auto clip = [&] { return b.p.patch.getClip (0); };
    // the lane is the lowest 50 of 374 px, the bars go from y 370 up to 330
    auto bar = [] (float beat, float level) { return juce::Point<float> (at (beat, 0).x + 2.0f, 370.0f - 40.0f * level); };
    b.drag (roll, { bar (1.0f, 0.8f), bar (1.0f, 0.3f) });
    check (near (clip().notes[0].velocity, 0.8f) && std::abs (clip().notes[1].velocity - 0.3f) < 0.02f, "a bar follows the mouse: " + juce::String (clip().notes[1].velocity));
    b.undo();
    check (near (clip().notes[1].velocity, 0.8f), "one step back");
    b.drag (roll, { bar (0.5f, 0.2f), bar (2.5f, 0.6f) });
    check (near (clip().notes[0].velocity, 0.8f) && std::abs (clip().notes[1].velocity - 0.3f) < 0.03f && std::abs (clip().notes[2].velocity - 0.5f) < 0.03f, "sweeping past sets them all");
    st::testing::click (roll, bar (1.0f, 0.3f), kCmd);
    b.run();
    check (near (clip().notes[1].velocity, 0.8f), "Cmd-click resets");
    st::testing::doubleClick (roll, bar (1.0f, 0.8f));
    auto* field = st::testing::openField (roll);
    check (field != nullptr, "double-click opens a field");
    if (field != nullptr) { field->setText ("127", false); if (field->onReturnKey) field->onReturnKey(); }
    b.run();
    check (near (clip().notes[1].velocity, 1.0f), "the typed velocity is set");
});

static test::Suite wholeClips ("clip editor: slots, length, full clips", []
{
    Bench b;
    b.p.patch.setClip (0, clipOf ({ { 0.0f, 0.5f, 60, 0.8f }, { 5.0f, 0.5f, 64, 0.8f } }, 2));
    b.p.patch.setClip (1, {});
    b.e->showClip();
    b.run();
    auto& roll = b.part ("roll");
    b.click ("slotB");
    check (b.p.getChoice (ids::clipSlot) == 1, "a slot button chooses the clip");
    b.drag (roll, { at (0.0f, 0) + juce::Point<float> (2.0f, 0.0f) });
    check (b.p.patch.getClip (1).count == 1 && b.p.patch.getClip (0).count == 2, "and what is added goes there");
    b.click ("slotA");
    b.click ("bars1");
    check (b.p.patch.getClip (0).bars == 1 && b.p.patch.getClip (0).count == 1, "a shorter clip drops what is behind its end");
    b.undo();
    check (b.p.patch.getClip (0).bars == 2 && b.p.patch.getClip (0).count == 2, "undo brings that back");

    Clip full;
    full.bars = 4;
    for (int i = 0; i < kMaxClipNotes; ++i) full.notes[(size_t) full.count++] = { 0.25f * (float) (i / 4), 0.2f, 60 + (i % 4) * 3, 0.8f };
    b.p.patch.setClip (0, full);
    b.run();
    b.drag (roll, { at (15.0f, 20, 16.0f) });
    b.key ("roll", cmd ('a'));
    b.key ("roll", cmd ('d'));
    check (b.p.patch.getClip (0).count == kMaxClipNotes, "a full clip takes no more notes");
    b.drag (roll, { at (0.1f, 0, 16.0f), at (0.1f, 2, 16.0f) }, kAlt);
    check (b.p.patch.getClip (0).count == kMaxClipNotes, "nor copies");

    // while a note is being moved, a preset comes
    roll.mouseDown (st::testing::mouseEvent (roll, at (0.1f, 0, 16.0f)));
    b.p.presets.loadPreset (1);
    b.run();
    const auto now = b.p.patch.getClip (b.p.getChoice (ids::clipSlot));
    roll.mouseDrag (st::testing::mouseEvent (roll, at (5.0f, 4)));
    roll.mouseUp (st::testing::mouseEvent (roll, at (5.0f, 4)));
    b.run();
    const auto after = b.p.patch.getClip (b.p.getChoice (ids::clipSlot));
    check (now.count == after.count && now.bars == after.bars && b.isOpen ("clipEditor"), "the preset's clip is left alone");
});

static test::Suite patterns ("clip editor: patterns and tools", []
{
    Bench b;
    b.p.patch.setClip (0, clipOf ({ { 0.5f, 0.5f, 62, 0.8f } }));
    b.e->showClip();
    b.run();
    auto& editor = b.part ("clipEditor");
    auto clip = [&] { return b.p.patch.getClip (0); };
    auto run = [&] (int what) { editor.handleCommandMessage (what); b.run(); };
    auto fits = [] (const Clip& c) { for (int i = 0; i < c.count; ++i) if (c.notes[(size_t) i].start + c.notes[(size_t) i].length > 4.0f * (float) c.bars + 0.001f) return false; return c.count > 0; };
    enum { twice = 1, half, humanise, clear, first = 100 };

    juce::StringArray seen { "0.5:62 " };
    int n = 0;
    for (;; ++n)
    {
        run (first + n);
        const auto c = clip();
        juce::String text;
        for (int i = 0; i < c.count; ++i) text << c.notes[(size_t) i].start << ":" << c.notes[(size_t) i].note << " ";
        if (seen.contains (text)) break;                        // a number that is no pattern changes nothing
        seen.add (text);
        check (fits (c), "pattern " + juce::String (n + 1) + " fits its bars");
        b.undo();
        check (clip().count == 1 && is (clip().notes[0], 0.5f, 0.5f, 2), "and is one step");
    }
    check (n >= 10, "there are ten patterns: " + juce::String (n));

    run (first);
    const auto start = clip();
    run (twice);
    check (clip().bars == 2 * start.bars && clip().count == 2 * start.count && fits (clip()), "twice as long, notes repeated");
    run (half);
    check (clip().bars == start.bars && clip().count == start.count, "and half of it again");
    run (humanise);
    bool close = clip().count == start.count, moved = false;
    for (int i = 0; i < start.count && close; ++i)
    {
        const float by = std::abs (clip().notes[(size_t) i].start - start.notes[(size_t) i].start);
        close = by <= 0.0301f;
        moved = moved || by > 0.0001f;
    }
    check (close && moved && fits (clip()), "humanised a little");
    run (clear);
    check (clip().count == 0, "cleared");
    b.undo();
    check (clip().count == start.count, "one step back");
    for (int i = 0; i < 6; ++i) run (twice);
    check (clip().bars <= 8 && clip().count <= kMaxClipNotes, "never longer than eight bars, never more notes than there is room for");
});

static test::Suite cost ("editor: what it costs to draw", []
{
    Bench b;
    auto time = [&] (const juce::String& id)
    {
        auto& c = b.part (id);
        c.createComponentSnapshot (c.getLocalBounds(), true, 2.0f);
        const double from = test::threadMs();
        for (int i = 0; i < 20; ++i) c.createComponentSnapshot (c.getLocalBounds(), true, 2.0f);
        const double ms = (test::threadMs() - from) / 20.0;
        std::cout << "  " << id << " " << juce::String (ms, 2) << " ms\n";
        return ms;
    };
    Clip full;
    full.bars = 4;
    for (int i = 0; i < kMaxClipNotes; ++i) full.notes[(size_t) full.count++] = { 0.25f * (float) (i / 4), 0.2f, 60 + (i % 4) * 3, 0.8f };
    b.p.patch.setClip (0, full);
    b.e->showClip();
    b.run();
    check (time ("roll") < 12.0, "a full clip, all of it at twice the size");
    b.e->showContentEditor (0);
    b.run();
    for (auto* id : { "bars", "cycle", "frames" }) check (time (id) < 8.0, juce::String (id) + " in time");
    test::set (b.p, "a_type", (float) SourceType::sample);
    b.run();
    check (time ("wave") < 8.0, "the recording in time");
    const double from = test::threadMs();
    for (int i = 0; i < 200; ++i) b.e->tick (1.0 / 60.0);
    std::cout << "  frame at rest " << juce::String ((test::threadMs() - from) / 200.0, 3) << " ms\n";
});
