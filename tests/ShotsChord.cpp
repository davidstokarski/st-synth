#include "Harness.h"
#include <st_shell/testing/st_gestures.h>

/*  The Chord view with one chord key held (what the design shows), empty, in the middle of gestures, and with the longest texts it has to
    find room for. */

using namespace stsynth;

static void held (StSynthProcessor& p)
{
    p.presets.loadPreset (1);
    test::set (p, ids::chord ("one"), 1);
    test::set (p, ids::chord ("keys"), 1);
    p.playNote (Performer::chordKeyNote (0), 0.8f, true);
}
/** One finger plays Cmaj7 while the pad Am7 is selected. */
static void another (StSynthProcessor& p)
{
    held (p);
    p.playNote (Performer::chordKeyNote (0), 0.0f, false);
    p.playNote (60, 0.8f, true);
}
/** The third pad's key, the first pad selected. */
static void anotherPad (StSynthProcessor& p)
{
    held (p);
    p.playNote (Performer::chordKeyNote (0), 0.0f, false);
    p.playNote (Performer::chordKeyNote (2), 0.8f, true);
}
static void longest (StSynthProcessor& p)
{
    held (p);
    test::set (p, ids::key, 6);
    test::set (p, ids::scale, 6);
    test::set (p, ids::chord ("size"), 3);
    test::set (p, ids::strum ("slope"), -100);
    test::set (p, ids::strum ("order"), 2);
    test::set (p, ids::source (0, "level"), 0);
    test::set (p, ids::source (2, "on"), 0);
    for (int s = 0; s < 4; ++s) { auto c = p.patch.getContent (s); c.table = c.spectrum = c.sample = "/tmp/A recording with a very long name (take 27, final).wav"; p.patch.setContent (s, c); }
    p.patch.setChords ({ { 1, 8, 0b010110010010 }, { 6, 6, 0b111111111111 }, { 3, 10, 0b010001001001 }, { 1, 1, 0b000100010010 }, { 8, 8, 0b000100001001 }, { 6, 1, 0b101101010010 }, { 11, 3, 0b101001001000 }, { 10, 10, 0b010000100100 } });
    p.patch.setSelectedChord (0);
    p.patch.setMacroName (0, "An extraordinarily long");
    for (int t = 0; t < 12; ++t) p.patch.setRoute ({ srcMacro, target::firstFx + t * 2 + 9, 0.4f, false, true });
    for (int t : { target::reverbPredelay, target::phaserFeedback, target::chorusDepth }) p.patch.setRoute ({ srcMacro + 1, target::firstFx + t, -0.4f, false, true });
}
/** A pad on its way to another place, a level and a macro in the hand, the mouse on a note. */
static void inHand (StSynthEditor& e)
{
    e.showView (ViewKind::chord);
    e.tick (0.02);
    std::function<juce::Component* (juce::Component&, const juce::String&)> find = [&] (juce::Component& c, const juce::String& id) -> juce::Component*
    {
        if (c.getComponentID() == id) return &c;
        for (auto* child : c.getChildren()) if (auto* f = find (*child, id)) return f;
        return nullptr;
    };
    auto drag = [&] (const char* id, juce::Point<float> from, juce::Point<float> by)
    {
        auto* c = find (e, id);
        if (c == nullptr) return;
        const auto now = juce::Time::getCurrentTime();
        auto event = [&] (juce::Point<float> at) { return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), at, juce::ModifierKeys::leftButtonModifier, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, c, c, now, from, now, 1, true); };
        c->mouseMove (event (from));
        c->mouseDown (event (from));
        if (! by.isOrigin()) c->mouseDrag (event (from + by));
    };
    drag ("pad1", { 80.0f, 40.0f }, { 340.0f, 0.0f });
    drag ("level0", { 90.0f, 9.0f }, { -60.0f, 0.0f });
    drag ("macro3", { 92.0f, 90.0f }, { 0.0f, 20.0f });
    if (auto* c = find (e, "circle")) c->mouseMove (st::testing::mouseEvent (*c, { 228.0f + 185.5f, 228.0f }));
}
static auto chord = [] (StSynthEditor& e) { e.showView (ViewKind::chord); };

static test::Shot heldShot ("chord-held", held, chord, 1.0f, 150, true);
static test::Shot heldSmall ("chord-held75", held, chord, 0.75f, 150, true);
static test::Shot otherShot ("chord-other", another, chord, 1.0f, 150, true);
static test::Shot otherPadShot ("chord-otherpad", anotherPad, chord, 1.0f, 150, true);
/** Pads that lie on no keys, the third one pressed with the mouse. */
static test::Shot offKeysShot ("chord-offkeys", [] (StSynthProcessor& p) { p.presets.loadPreset (1); p.playPad (2, 0.8f, true); }, chord, 1.0f, 150, true);
static test::Shot emptyShot ("chord-init", {}, chord, 1.0f, 60, true);
static test::Shot longShot ("chord-long", longest, chord, 1.0f, 60, true);
static test::Shot longSmall ("chord-long75", longest, chord, 0.75f, 60, true);
static test::Shot handShot ("chord-hand", held, inHand, 1.0f, 60, true);
