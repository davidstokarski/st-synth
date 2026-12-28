#include "Harness.h"
#include <thread>

/*  What hosts do between and around the ordinary blocks: bypassing, empty blocks, events out of place, floods of MIDI, automation from
    the audio thread, preparing on a thread of their own. */

using namespace stsynth;
using test::check;

namespace
{
struct Host
{
    test::InitSynth p;
    std::vector<float> out;
    Host() { test::open (p); test::pumpUntilReady (p); block (512); }
    void block (int n, juce::MidiBuffer midi = {}, bool bypassed = false)
    {
        juce::AudioBuffer<float> b (2, n);
        for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i) b.setSample (c, i, 1.0f);          // hosts do not clear it
        if (bypassed) p.processBlockBypassed (b, midi); else p.processBlock (b, midi);
        check (midi.isEmpty(), "the MIDI is used up");
        out.insert (out.end(), b.getReadPointer (0), b.getReadPointer (0) + n);
    }
    void run (double seconds, bool bypassed = false) { for (int k = (int) (seconds * 48000.0 / 512.0); --k >= 0;) block (512, {}, bypassed); }
    int sounding() const { return p.engine.feedback.numSounding.load(); }
    /** Loudness of the last `seconds`. */
    float level (double seconds) const { return test::rmsDb (out, out.size() - juce::jmin (out.size(), (size_t) (seconds * 48000.0))); }
    float source (int s) const { return p.engine.feedback.sources[(size_t) s].load(); }
    static juce::MidiBuffer one (const juce::MidiMessage& m, int at = 0) { juce::MidiBuffer b; b.addEvent (m, at); return b; }
    static juce::MidiBuffer on (int note, int at = 0)  { return one (juce::MidiMessage::noteOn (1, note, 0.8f), at); }
    static juce::MidiBuffer off (int note, int at = 0) { return one (juce::MidiMessage::noteOff (1, note), at); }
};
}

static test::Suite bypass ("host: bypass is silence, ends the notes and follows the wheels", []
{
    Host h;
    h.block (512, Host::one (juce::MidiMessage::pitchWheel (1, 16383)));
    h.block (512, Host::on (60));
    h.run (0.5);
    check (h.sounding() == 1 && h.level (0.1) > -40.0f, "a note sounds");
    const float step = test::largestStep (h.out, h.out.size() - 4800);
    const size_t began = h.out.size();
    h.block (512, {}, true);
    check (test::largestStep (h.out, began - 1) < 2.0f * step, "it goes without a click: " + juce::String (test::largestStep (h.out, began - 1), 4) + " against " + juce::String (step, 4));
    h.block (512, Host::off (60), true);
    h.block (512, Host::on (64), true);
    h.block (0, Host::on (67), true);
    h.block (512, Host::one (juce::MidiMessage::pitchWheel (1, 8192)), true);
    h.block (512, Host::one (juce::MidiMessage::controllerEvent (1, 1, 127)), true);
    h.run (0.5, true);
    check (test::peak ({ h.out.begin() + (std::ptrdiff_t) began + 512, h.out.end() }) <= 0.0f && h.sounding() == 0, "then all is silent");
    check (h.p.getTailLengthSeconds() <= 0.0, "and has no tail");
    h.run (1.0);
    check (h.sounding() == 0 && h.level (0.5) < -120.0f, "nothing comes back after it: " + juce::String (h.sounding()) + " notes, " + juce::String (h.level (0.5), 1) + " dB");
    h.block (512, Host::on (60));
    h.run (0.3);
    check (h.sounding() == 1 && h.level (0.1) > -40.0f && std::abs (h.source (srcBend)) < 0.01f && h.source (srcWheel) > 0.99f, "new notes sound, with the wheels where they are now: " + juce::String (h.source (srcBend)) + ", " + juce::String (h.source (srcWheel)));
});

static test::Suite places ("host: events in empty blocks and outside their block count", []
{
    for (int at : { -1, 512, 600, 100000 })
    {
        Host h;
        h.block (512, Host::on (60));
        h.run (0.2);
        h.block (512, Host::off (60, at));
        h.run (5.0);
        check (h.sounding() == 0, "a note off at " + juce::String (at) + " of 512");
    }
    Host h;
    h.block (0, Host::on (60));
    h.run (0.2);
    check (h.sounding() == 1, "a note on in a block without samples");
    h.block (0, Host::off (60));
    h.block (0);
    h.run (5.0);
    check (h.sounding() == 0, "a note off in a block without samples");
    h.block (0, Host::on (60));
    h.p.reset();
    h.run (0.1);
    check (h.sounding() == 0, "what still waits does not outlive a reset");
});

static test::Suite flood ("host: large messages and floods allocate nothing and leave no note behind", []
{
    Host h;
    juce::AudioBuffer<float> b (2, 512);
    auto quietly = [&] (juce::MidiBuffer m, const juce::String& what)
    {
        test::startCounting();
        h.p.processBlock (b, m);
        const int made = test::stopCounting();
        check (made == 0, what + ": " + juce::String (made) + " allocations");
    };
    h.block (512, Host::on (60));
    h.run (0.1);
    const std::vector<std::uint8_t> bytes (60000, 1);
    for (int size : { 100, 20000, 60000 }) quietly (Host::one (juce::MidiMessage::createSysExMessage (bytes.data(), size)), "sysex of " + juce::String (size) + " bytes");
    juce::MidiBuffer clocks, controllers;
    for (int i = 0; i < 3000; ++i) { clocks.addEvent (juce::MidiMessage::midiClock(), i & 511); controllers.addEvent (juce::MidiMessage::controllerEvent (1, 1, i & 127), i & 511); }
    quietly (clocks, "3000 clocks");
    check (h.sounding() == 1, "none of them is a note's business");
    controllers.addEvent (juce::MidiMessage::noteOff (1, 60), 511);
    quietly (controllers, "3000 controllers");
    h.run (5.0);
    check (h.sounding() == 0, "a note off behind more than there is room for");
    h.block (512, Host::on (60));
    h.run (0.1);
    check (h.sounding() == 1, "and the next note sounds");
});

static test::Suite window ("host: the window plays while the host rests", []
{
    Host h;
    for (int i = 0; i < 2000; ++i) { h.p.setModWheel ((float) (i & 127) / 127.0f); h.p.setBend ((float) (i & 63) / 63.0f); }
    h.p.setModWheel (0.5f);
    h.p.setBend (0.0f);
    h.p.playNote (60, 0.8f, true);
    h.run (0.2);
    check (h.sounding() == 1 && std::abs (h.source (srcWheel) - 0.5f) < 0.01f && std::abs (h.source (srcBend)) < 0.01f, "only the last place of a wheel counts, and no key is lost to it");
    check (std::abs (h.p.getModWheel() - 0.5f) < 0.01f && std::abs (h.p.getBend() - 0.5f) < 0.01f, "the window sees them there");
    h.p.playNote (60, 0.0f, false);
    h.run (5.0);
    check (h.sounding() == 0, "the key is up");
    for (int i = 0; i < 255; ++i) { h.p.playNote (62, 0.8f, true); h.p.playNote (62, 0.0f, false); }
    h.p.playNote (60, 0.8f, true);                                          // the last that fits
    h.p.playNote (60, 0.0f, false);
    h.run (5.0);
    check (h.sounding() == 0, "nor does one hang when more keys come than are remembered");
    h.p.playNote (64, 0.8f, true);
    h.run (0.1);
    check (h.sounding() == 1, "and the next one sounds");
});

static test::Suite automation ("host: the first automation of any parameter allocates nothing", []
{
    Host h;
    juce::StringArray guilty;
    for (auto* p : h.p.getParameters())
    {
        const float to = p->getValue() > 0.5f ? 0.0f : 1.0f;
        test::startCounting();
        p->setValue (to);
        p->sendValueChangedMessageToListeners (to);
        if (test::stopCounting() > 0) guilty.add (p->getName (40));
    }
    check (guilty.isEmpty(), juce::String (guilty.size()) + " of " + juce::String (h.p.getParameters().size()) + ": " + guilty.joinIntoString (", ").substring (0, 200));
});

static test::Suite typedPan ("host: a side is typed before or behind the number", []
{
    Host h;
    auto& pan = h.p.param ("a_pan");
    for (auto [text, value] : { std::pair { "L30", -30.0f }, { "30 L", -30.0f }, { "30l", -30.0f }, { "30 left", -30.0f }, { "R 30", 30.0f }, { "30r", 30.0f }, { "-30", -30.0f }, { "30", 30.0f }, { "C", 0.0f } })
    {
        const float to = pan.convertFrom0to1 (pan.getValueForText (text));
        check (std::abs (to - value) < 0.5f, juce::String (text) + " gives " + juce::String (to));
    }
});

static test::Suite latency ("host: one latency for all sounds, wherever the host prepares", []
{
    Host h;
    for (int choice = 0; choice < 3; ++choice)
    {
        std::thread ([&] { h.p.prepareToPlay (44100.0 + 4000.0 * choice, 256 << choice); }).join();
        const int told = h.p.getLatencySamples();
        check (told > 0 && told == h.p.engine.getLatency(), "told: " + juce::String (told));
        for (int quality = 0; quality < 3; ++quality)
        {
            test::set (h.p, ids::voice ("quality"), (float) quality);
            h.block (512, Host::on (60));
            h.block (512, Host::off (60));
            st::pumpMessages (0.05);
            check (h.p.getLatencySamples() == told, juce::String (1 << quality) + "x: " + juce::String (h.p.getLatencySamples()) + " after " + juce::String (told));
        }
    }
});

static test::Suite parameterTexts ("host: numbers with one unit, steps where there are steps", []
{
    StSynthProcessor p;
    juce::StringArray twice, stepless;
    for (auto* x : p.getParameters())
    {
        if (x->getLabel().isNotEmpty() && x->getText (x->getValue(), 64).endsWithIgnoreCase (x->getLabel())) twice.add (x->getName (40));
        const auto* named = dynamic_cast<juce::RangedAudioParameter*> (x);
        const auto& range = named->getNormalisableRange();
        if (range.interval >= 1.0f && (! x->isDiscrete() || x->getNumSteps() != juce::roundToInt ((range.end - range.start) / range.interval) + 1)) stepless.add (x->getName (40));
    }
    check (twice.isEmpty(), juce::String (twice.size()) + " say their unit twice: " + twice.joinIntoString (", ").substring (0, 200));
    check (stepless.isEmpty(), juce::String (stepless.size()) + " do not tell their steps: " + stepless.joinIntoString (", ").substring (0, 200));
    auto& root = p.param ("a_root");
    check (root.getText (root.convertTo0to1 (60.0f), 32) == "C3", "the root is a note: " + root.getText (root.convertTo0to1 (60.0f), 32));
    for (int n = 0; n < 128; ++n)
    {
        const auto name = theory::noteName (n);
        check (juce::roundToInt (root.convertFrom0to1 (root.getValueForText (name))) == n, name + " is read as it is written");
    }
    for (auto [text, note] : { std::pair { "60", 60 }, { "bb2", 58 }, { "Eb 4", 75 }, { "f#-1", 18 }, { "b", 35 } }) check (juce::roundToInt (root.convertFrom0to1 (root.getValueForText (text))) == note, juce::String (text) + " gives " + juce::String (root.convertFrom0to1 (root.getValueForText (text))));
});

/** What a key does must not depend on whether, or where, a window is open: a bounce would not be what was played. */
static test::Suite viewless ("host: a key plays the same whatever the window shows", []
{
    Host h;
    h.p.presets.loadPreset (1);
    check (h.p.patch.getChords().size() > 1 && ! h.p.isOn (ids::chord ("one")) && ! h.p.isOn (ids::chord ("keys")), "a patch with pads that lie on no keys");
    auto heard = [&]
    {
        h.block (512, Host::on (38));
        h.run (0.2);
        juce::String s;
        for (int n = 0; n < 128; ++n) if (h.p.engine.getPerformer().isSounding (n)) s << n << " ";
        h.block (512, Host::off (38));
        h.run (0.1);
        return s.trim();
    };
    check (heard() == "38", "without a window: " + heard());
    std::unique_ptr<StSynthEditor> e (dynamic_cast<StSynthEditor*> (h.p.createEditor()));
    for (auto v : { ViewKind::home, ViewKind::chord, ViewKind::blend, ViewKind::chord }) { e->showView (v); check (heard() == "38", "view " + juce::String ((int) v) + ": " + heard()); }
    e = nullptr;
    check (heard() == "38", "after the window: " + heard());
    test::set (h.p, ids::chord ("keys"), 1.0f);
    const auto chord = heard();
    check (chord.containsChar (' ') && ! chord.startsWith ("38"), "with Pads on keys it is the second pad: " + chord);
    juce::MemoryBlock saved;
    h.p.getStateInformation (saved);
    Host other;
    other.p.setStateInformation (saved.getData(), (int) saved.getSize());
    check (other.p.isOn (ids::chord ("keys")), "which a session remembers");
    // no message of a host is a pad
    test::set (h.p, ids::chord ("keys"), 0.0f);
    const auto pad = PadMessage (1, 100).bytes;
    h.block (512, Host::one (juce::MidiMessage (pad.data(), (int) pad.size())));
    h.run (0.1);
    check (h.p.engine.getPerformer().isIdle(), "a system message from a host plays nothing");
    h.p.playPad (1, 0.8f, true);
    h.run (0.2);
    juce::String s;
    for (int n = 0; n < 128; ++n) if (h.p.engine.getPerformer().isSounding (n)) s << n << " ";
    check (s.trim() == chord, "a pad of the window does: " + s);
    h.p.playPad (1, 0.0f, false);
    h.run (0.1);
    check (h.p.engine.getPerformer().isIdle(), "and ends");
});
