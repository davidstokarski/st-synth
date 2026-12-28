// The Chord view's picture of the harmony, against what the Performer plays. Harmony lives in ChordView.cpp only.
#define makeChordView makeChordViewForTests
#include "Harness.h"
#include "../Source/ui/ChordView.cpp"

using namespace stsynth;
using test::check;

namespace
{
struct Room
{
    test::InitSynth p;
    std::unique_ptr<StSynthEditor> ed;
    std::unique_ptr<Harmony> h;
    explicit Room (int preset = 1)
    {
        test::open (p);
        p.presets.loadPreset (preset);
        test::pumpUntilReady (p);
        test::set (p, ids::strum ("repeat"), 0.0f);
        ed.reset (dynamic_cast<StSynthEditor*> (p.createEditor()));
        ed->showView (ViewKind::chord);
        h = std::make_unique<Harmony> (*ed);
        run (20);
    }
    void run (int n) { for (int i = 0; i < n; ++i) { juce::AudioBuffer<float> b (2, 400); juce::MidiBuffer m; p.processBlock (b, m); st::pumpMessages (0.001); h->refresh (1.0 / 60.0); } }
    std::uint16_t mask() { std::uint16_t m = 0; for (int n = 0; n < 128; ++n) if (p.engine.getPerformer().isSounding (n)) m = (std::uint16_t) (m | (1u << (n % 12))); return m; }
    juce::String sounds() { juce::String s; for (int n = 0; n < 128; ++n) if (p.engine.getPerformer().isSounding (n)) s << theory::noteName (n) << " "; return s.trim(); }
    juce::String drawn() { juce::String s; for (int i = 0; i < h->numNotes; ++i) s << theory::noteName (h->notes[(size_t) i]) << " "; return s.trim(); }
};
}

static test::Suite voicing ("Harmony: the picture shows the notes that sound", []
{
    Room r;
    test::set (r.p, ids::chord ("one"), 0.0f);
    test::set (r.p, ids::chord ("spread"), 100.0f);
    r.run (5);
    const int strikes = r.h->strikes;
    for (int n : { 60, 64, 67 }) r.p.playNote (n, 0.8f, true);
    r.run (30);
    check (r.sounds() == r.drawn(), "three keys by hand: " + r.sounds() + " | " + r.drawn());
    check (r.h->strikes == strikes, "they are not strummed, and are not drawn as if");
    for (int n : { 60, 64, 67 }) r.p.playNote (n, 0.0f, false);
    r.run (80);
    test::set (r.p, ids::chord ("one"), 1.0f);
    for (int k : { 60, 72, 57 })
    {
        r.run (5);
        const int before = r.h->strikes;
        r.p.playNote (k, 0.8f, true);
        r.run (60);
        check (r.sounds() == r.drawn(), "one finger on " + theory::noteName (k) + ": " + r.sounds() + " | " + r.drawn());
        check (r.h->strikes > before, "a strummed chord is drawn as one");
        r.p.playNote (k, 0.0f, false);
        r.run (80);
    }
    r.h->playPad (0);
    r.run (60);
    check (r.sounds() == r.drawn(), "a pad: " + r.sounds() + " | " + r.drawn());
    r.h->stop();
});

static test::Suite suggestions ("Harmony: a suggestion sounds as it is called", []
{
    auto hear = [] (Room& r, const juce::String& where)
    {
        for (int i = 0; i < 3; ++i)
        {
            const auto want = r.h->next[(size_t) i];
            check (! want.isEmpty(), where + ": there is a suggestion " + juce::String (i + 1));
            r.h->playSuggestion (i);
            r.run (60);
            check (r.mask() == want.mask, where + ": " + r.h->nameOf (want) + " sounds as " + r.sounds());
            r.h->stop();
            r.run (120);
        }
    };
    for (int one : { 0, 1 })
        for (int hold : { 0, 1 })
            for (int follow : { 0, 1 })
            {
                Room r;
                test::set (r.p, ids::chord ("one"), (float) one);
                test::set (r.p, ids::chord ("follow"), (float) follow);
                test::set (r.p, ids::scaleOn, (float) hold);
                test::set (r.p, ids::chord ("keys"), hold != follow ? 1.0f : 0.0f);
                const auto how = juce::String (one ? "one finger" : "by hand") + (hold ? ", hold to scale" : "") + (follow ? "" : ", fixed shape") + (hold != follow ? ", pads on keys" : "");
                r.run (60);
                hear (r, how);
                auto c = r.p.patch.getChords();
                while (c.size() < 8) c.push_back ({ 1, 1, 0b000100010010 });
                r.p.patch.setChords (c);
                for (int s : { 1, 4 }) { r.p.patch.setSelectedChord (s); r.run (60); hear (r, how + ", eight pads, after " + r.h->nameOf (r.h->getSelected())); }
            }
});
