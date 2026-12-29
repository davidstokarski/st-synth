#include "Kit.h"

/*  Sounds that move by themselves. Clips are written for a key at C2 to C3 (what is played goes along with the key); their notes are
    semitones above it.

    Accents are velocities, and they move colour as much as level. Echo and room make way for the playing (duck) and come forward in the
    gaps. Where a macro and an envelope or LFO share a sound, the macro has its level and the other opens a filter in front of it. */

namespace stsynth::presets
{

static juce::String x (Fx effect, const char* p) { return ids::fx (effect, p); }

/** An LFO that all voices share and that nothing starts again: with the song, or at a speed of its own (Hz). */
static void roam (List& list, int lfo, LfoShape shape, const char* division)
{
    for (auto& p : List { { l (lfo, "shape"), is (shape) }, { l (lfo, "div"), div (division) }, { l (lfo, "mode"), is (LfoMode::free) }, { l (lfo, "voice"), 0 } }) list.push_back (p);
}
static void roam (List& list, int lfo, LfoShape shape, float hz)
{
    for (auto& p : List { { l (lfo, "shape"), is (shape) }, { l (lfo, "sync"), 0 }, { l (lfo, "rate"), hz }, { l (lfo, "mode"), is (LfoMode::free) }, { l (lfo, "voice"), 0 } }) list.push_back (p);
}
template <typename... Lfos> static List with (List list, Lfos... lfos) { (std::apply ([&list] (auto... what) { roam (list, what...); }, lfos), ...); return list; }
template <typename Speed> static std::tuple<int, LfoShape, Speed> lfo (int index, LfoShape shape, Speed speed) { return { index, shape, speed }; }

/** A clip as text, one word per step of `division`: "." rests, "-" holds on, everything else is notes ("0" or "0,7,12"), and behind them
    ! hard, ? soft, ' short, ~ held into the next one (which slides, in legato). "|" is only for the eye. `gate`: how much of its last
    step a note fills. */
static void steps (State& state, int slot, int bars, const char* division, float gate, const char* text)
{
    const auto step = (float) divisionBeats (divisionIndex (division));
    Clip c;
    c.bars = bars;
    int at = 0, chordFrom = 0;
    bool open = false;                                          // the last word was a note or its hold
    for (auto& word : juce::StringArray::fromTokens (text, " ", ""))
    {
        if (word.isEmpty() || word == "|") continue;
        if (word == "-" && open) for (int i = chordFrom; i < c.count; ++i) c.notes[(size_t) i].length += step;
        else if ((open = word != "." && word != "-"))
        {
            chordFrom = c.count;
            const float velocity = word.containsChar ('!') ? 1.0f : word.containsChar ('?') ? 0.4f : 0.68f;
            const float length = step * (word.containsChar ('~') ? 1.25f : word.containsChar ('\'') ? 0.3f : gate);
            for (auto& n : juce::StringArray::fromTokens (word, ",", ""))
                if (c.count < kMaxClipNotes) c.notes[(size_t) c.count++] = { (float) at * step, length, 60 + n.getIntValue(), velocity };
        }
        ++at;
    }
    jassert (std::abs ((float) at * step - 4.0f * (float) bars) < 0.01f);
    Patch::writeClip (state, slot, c);
}

void addSequences (st::PresetManager& manager)
{
    // a night drive: one finger, two octaves up; the accents fall three-three-two, and each of them is a pair of lights going by
    manager.addFactoryPreset ("Coast Road", "Sequences", with ({
        { ids::arp ("on"), 1 }, { ids::arp ("mode"), is (ArpMode::up) }, { ids::arp ("oct"), 2 }, { ids::arp ("gate"), 54 }, { ids::chord ("one"), 1 }, { ids::key, 9 }, { ids::scale, 1 }, { ids::chord ("size"), 0 }, { ids::chord ("spread"), 0 },
        { s (0, "pos"), 66 }, { s (0, "unison"), 3 }, { s (0, "detune"), 15 }, { s (0, "blend"), 60 }, { s (0, "level"), 78 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "pos"), 32 }, { s (1, "fine"), -6 }, { s (1, "level"), 66 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::spectral) }, { s (2, "route"), is (Route::filter2) }, { s (2, "oct"), 1 }, { s (2, "pos"), 42 }, { s (2, "level"), 0 },
        { ids::sub ("on"), 1 }, { ids::sub ("level"), 26 },
        { f (0, "type"), is (FilterType::ladder) }, { f (0, "cutoff"), 125 }, { f (0, "reso"), 32 }, { f (0, "drive"), 24 }, { f (0, "keys"), 45 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::high12) }, { f (1, "cutoff"), 800 }, { f (1, "reso"), 5 },
        { e (0, "a"), 1 }, { e (0, "d"), 280 }, { e (0, "s"), 12 }, { e (0, "r"), 100 },
        { e (1, "a"), 1 }, { e (1, "d"), 150 }, { e (1, "s"), 0 }, { e (1, "r"), 130 },
        { x (Fx::drive, "on"), 1 }, { x (Fx::drive, "type"), is (DriveType::soft) }, { x (Fx::drive, "amount"), 8 },
        { x (Fx::chorus, "on"), 1 }, { x (Fx::chorus, "type"), is (ChorusType::dimension) }, { x (Fx::chorus, "rate"), 0.35f }, { x (Fx::chorus, "depth"), 50 }, { x (Fx::chorus, "delay"), 11 }, { x (Fx::chorus, "mix"), 15 },
        { x (Fx::delay, "on"), 1 }, { x (Fx::delay, "type"), is (DelayType::tape) }, { x (Fx::delay, "div"), div ("1/8 D") }, { x (Fx::delay, "feedback"), 48 }, { x (Fx::delay, "tone"), -4 }, { x (Fx::delay, "width"), 90 }, { x (Fx::delay, "mix"), 0 }, { x (Fx::delay, "duck"), 55 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), is (ReverbType::hall) }, { x (Fx::reverb, "decay"), 3.4f }, { x (Fx::reverb, "size"), 78 }, { x (Fx::reverb, "predelay"), 28 }, { x (Fx::reverb, "tone"), -4 }, { x (Fx::reverb, "mix"), 0 }, { x (Fx::reverb, "duck"), 75 },
        { ids::macro (0), 45 }, { ids::macro (1), 40 }, { ids::macro (2), 40 }, { ids::macro (3), 20 }, { ids::macro (4), 40 }, { ids::macro (5), 30 }, { ids::macro (6), 45 },
        { ids::voice ("voices"), 6 }, { ids::voice ("drift"), 16 }, { ids::voice ("vel"), 40 }, { ids::voice ("warmth"), 38 }, { x (Fx::width, "on"), 1 }, { x (Fx::width, "width"), 105 }, { x (Fx::width, "mono"), 150 }, { ids::outGain, -2.6f } },
        lfo (0, LfoShape::drawn, "1/2"), lfo (1, LfoShape::triangle, "8 bars"), lfo (2, LfoShape::drift, 0.13f)),
        [] (State& state)
        {
            content (state, 0, "Basic Shapes", nullptr, nullptr);
            content (state, 1, "Pulse Width", nullptr, nullptr);
            content (state, 2, nullptr, "Octave Lights", nullptr);
            // over eight sixteenths: the first, the fourth and the seventh stand out
            shape (state, 0, { { 0, 1, 0 }, { 0.1f, 1, 0 }, { 0.12f, 0.2f, 0 }, { 0.372f, 0.2f, 0 }, { 0.375f, 1, 0 }, { 0.48f, 1, 0 }, { 0.5f, 0.2f, 0 }, { 0.747f, 0.2f, 0 }, { 0.75f, 0.9f, 0 }, { 0.86f, 0.9f, 0 }, { 0.875f, 0.2f, 0 }, { 0.998f, 0.2f, 0 }, { 1, 1, 0 } });
            macros (state, { "Open", "Length", "Wide", "Grit", "Echo", "Space", "Lights" });
            route (state, srcEnv + 1, f (0, "cutoff"), 33);
            route (state, srcLfo + 0, f (0, "cutoff"), 15);
            route (state, srcLfo + 0, s (0, "level"), 10);
            route (state, srcLfo + 0, s (2, "level"), 48, true);
            route (state, srcLfo + 1, f (0, "cutoff"), 11, true);
            route (state, srcLfo + 2, s (1, "pos"), 22, true);
            route (state, srcLfo + 2, s (2, "pos"), 20, true);
            route (state, srcRandom, s (2, "pan"), 44, true);
            route (state, srcNote, ids::sub ("level"), -60);
            route (state, srcVelocity, f (0, "cutoff"), 22);
            route (state, srcMacro + 0, f (0, "cutoff"), 45);
            route (state, srcMacro + 1, e (0, "d"), 30);
            route (state, srcMacro + 1, e (0, "r"), 28);
            route (state, srcMacro + 1, e (1, "d"), 28);
            route (state, srcMacro + 1, ids::outGain, -7);
            route (state, srcMacro + 2, x (Fx::chorus, "mix"), 100);
            route (state, srcMacro + 2, s (0, "detune"), 60);
            route (state, srcMacro + 2, x (Fx::chorus, "depth"), 45);
            route (state, srcMacro + 2, x (Fx::width, "width"), 6);
            route (state, srcMacro + 2, s (0, "blend"), 40);
            route (state, srcMacro + 3, x (Fx::drive, "amount"), 85);
            route (state, srcMacro + 3, f (0, "drive"), 40);
            route (state, srcMacro + 4, x (Fx::delay, "mix"), 52);
            route (state, srcMacro + 5, x (Fx::reverb, "mix"), 60);
            route (state, srcMacro + 6, s (2, "level"), 55);
            route (state, srcWheel, f (0, "cutoff"), 25);
            route (state, srcWheel, s (2, "level"), 25);
            route (state, srcMacro + 5, ids::outGain, 5);
        });

    // a small box with a temper: slides where the notes hold on, accents where a step is hit hard, and no two bars of the same mood
    manager.addFactoryPreset ("Acid Ferry", "Sequences", with ({
        { ids::clipOn, 1 }, { ids::voice ("mode"), 1 }, { ids::voice ("legato"), 1 }, { ids::voice ("glide"), 62 },
        { s (0, "oct"), -1 }, { s (0, "pos"), 66 }, { s (0, "random"), 0 }, { s (0, "level"), 84 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "pos"), 78 }, { s (1, "random"), 0 }, { s (1, "level"), 20 },
        { f (0, "type"), is (FilterType::acid) }, { f (0, "cutoff"), 85 }, { f (0, "reso"), 40 }, { f (0, "drive"), 28 }, { f (0, "keys"), 25 },
        { e (0, "a"), 1 }, { e (0, "d"), 900 }, { e (0, "s"), 40 }, { e (0, "r"), 28 },
        { e (1, "a"), 1 }, { e (1, "d"), 90 }, { e (1, "s"), 0 }, { e (1, "r"), 90 },
        { x (Fx::drive, "on"), 1 }, { x (Fx::drive, "type"), is (DriveType::diode) }, { x (Fx::drive, "amount"), 8 },
        { x (Fx::delay, "on"), 1 }, { x (Fx::delay, "type"), is (DelayType::tape) }, { x (Fx::delay, "div"), div ("1/8 D") }, { x (Fx::delay, "feedback"), 44 }, { x (Fx::delay, "tone"), 5 }, { x (Fx::delay, "width"), 85 }, { x (Fx::delay, "mix"), 0 }, { x (Fx::delay, "duck"), 68 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), is (ReverbType::plate) }, { x (Fx::reverb, "decay"), 2.4f }, { x (Fx::reverb, "size"), 60 }, { x (Fx::reverb, "predelay"), 20 }, { x (Fx::reverb, "tone"), -8 }, { x (Fx::reverb, "mix"), 0 }, { x (Fx::reverb, "duck"), 75 },
        { x (Fx::width, "on"), 1 }, { x (Fx::width, "width"), 140 }, { x (Fx::width, "mono"), 180 },
        { ids::macro (0), 55 }, { ids::macro (1), 60 }, { ids::macro (2), 30 }, { ids::macro (3), 40 }, { ids::macro (4), 0 }, { ids::macro (5), 42 }, { ids::macro (6), 22 },
        { ids::voice ("drift"), 6 }, { ids::voice ("vel"), 45 }, { ids::voice ("warmth"), 42 }, { ids::outGain, 2.5f } },
        lfo (0, LfoShape::sine, "8 bars"), lfo (1, LfoShape::steps, "1/2"), lfo (2, LfoShape::drift, 0.17f)),
        [] (State& state)
        {
            content (state, 0, "Basic Shapes", nullptr, nullptr);
            content (state, 1, "Rubber Acid", nullptr, nullptr);
            macros (state, { "Open", "Squelch", "Decay", "Grit", "Shape", "Echo", "Deck" });
            steps (state, 0, 1, "1/16", 0.55f, "0! . 0 12~ | 0 . 3~ 5 | 0! 0? . 10~ | 12 . -2~ 0?");
            steps (state, 1, 1, "1/16", 0.55f, "0! 0 . 0? | 12!~ 0 . 3 | . 0 7~ 6~ | 5 3~ 0 .");
            steps (state, 2, 2, "1/16", 0.55f, "0 . . 0~ | 12 . 0 . | 0! . 1~ 0 | . -5 . -2~ | 0 . . 0~ | 12! . 15~ 12 | 10~ 7 . 3~ | 1 . 0 .");
            steps (state, 3, 2, "1/16", 0.5f, "0! 0? 12 0? | 0! 0? 3~ 0 | 0! 0? 12 0? | 10~ 12~ 7 3 | 0! 0? 12 0? | 0! 0? 3~ 5~ | 6! 5? 3 0? | 12!~ 24~ 12 -2~");
            route (state, srcEnv + 1, f (0, "cutoff"), 37);
            route (state, srcLfo + 0, f (0, "cutoff"), 10, true);
            route (state, srcLfo + 1, f (0, "cutoff"), 5, true);
            route (state, srcLfo + 1, e (1, "d"), 1.5, true);
            route (state, srcLfo + 2, s (1, "pos"), 22, true);
            route (state, srcLfo + 2, f (0, "reso"), 7, true);
            route (state, srcVelocity, f (0, "cutoff"), 18);
            route (state, srcVelocity, f (0, "reso"), 12);
            route (state, srcMacro + 0, f (0, "cutoff"), 32);
            route (state, srcMacro + 1, f (0, "reso"), 52);
            route (state, srcMacro + 2, e (1, "d"), 45);
            route (state, srcMacro + 3, x (Fx::drive, "amount"), 75);
            route (state, srcMacro + 4, s (0, "pos"), -60);
            route (state, srcMacro + 4, s (1, "level"), 60);
            route (state, srcMacro + 5, x (Fx::delay, "mix"), 52);
            route (state, srcMacro + 6, x (Fx::reverb, "mix"), 55);
            route (state, srcWheel, f (0, "reso"), 30);
            route (state, srcWheel, e (1, "d"), 25);
            route (state, srcMacro + 6, ids::outGain, 4);
        });

    // eight steps for an hour: the filter does the travelling, and every four bars something overtakes from left to right
    manager.addFactoryPreset ("Long Motorway", "Sequences", with ({
        { ids::clipOn, 1 },
        { s (0, "pos"), 78 }, { s (0, "random"), 0 }, { s (0, "level"), 80 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "oct"), -1 }, { s (1, "pos"), 24 }, { s (1, "random"), 0 }, { s (1, "level"), 0 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::wavetable) }, { s (2, "route"), is (Route::filter2) }, { s (2, "pos"), 45 }, { s (2, "unison"), 4 }, { s (2, "detune"), 24 }, { s (2, "level"), 0 }, { s (2, "oct"), 1 },
        { f (0, "type"), is (FilterType::ladder) }, { f (0, "cutoff"), 115 }, { f (0, "reso"), 42 }, { f (0, "drive"), 18 }, { f (0, "keys"), 50 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low12) }, { f (1, "cutoff"), 60 }, { f (1, "reso"), 22 }, { f (1, "keys"), 30 }, { f (1, "drive"), 30 },
        { e (0, "a"), 1 }, { e (0, "d"), 230 }, { e (0, "s"), 12 }, { e (0, "r"), 110 },
        { e (1, "a"), 1 }, { e (1, "d"), 62 }, { e (1, "s"), 0 }, { e (1, "r"), 80 },
        { x (Fx::drive, "on"), 1 }, { x (Fx::drive, "type"), is (DriveType::tube) }, { x (Fx::drive, "amount"), 14 },
        { x (Fx::phaser, "on"), 1 }, { x (Fx::phaser, "rate"), 0.07f }, { x (Fx::phaser, "depth"), 75 }, { x (Fx::phaser, "centre"), 1100 }, { x (Fx::phaser, "feedback"), 42 }, { x (Fx::phaser, "mix"), 0 },
        { x (Fx::delay, "on"), 1 }, { x (Fx::delay, "type"), is (DelayType::tape) }, { x (Fx::delay, "div"), div ("1/8 D") }, { x (Fx::delay, "feedback"), 54 }, { x (Fx::delay, "tone"), 0 }, { x (Fx::delay, "width"), 100 }, { x (Fx::delay, "mix"), 0 }, { x (Fx::delay, "duck"), 38 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), is (ReverbType::nebula) }, { x (Fx::reverb, "decay"), 6.5f }, { x (Fx::reverb, "size"), 90 }, { x (Fx::reverb, "predelay"), 10 }, { x (Fx::reverb, "tone"), -6 }, { x (Fx::reverb, "mix"), 0 }, { x (Fx::reverb, "duck"), 78 },
        { x (Fx::comp, "on"), 1 }, { x (Fx::comp, "amount"), 45 }, { x (Fx::comp, "attack"), 2.5f }, { x (Fx::comp, "release"), 90 },
        { ids::macro (0), 45 }, { ids::macro (1), 40 }, { ids::macro (2), 55 }, { ids::macro (3), 40 }, { ids::macro (4), 45 }, { ids::macro (5), 26 }, { ids::macro (6), 70 },
        { ids::voice ("voices"), 6 }, { ids::voice ("drift"), 16 }, { ids::voice ("vel"), 55 }, { ids::voice ("warmth"), 38 }, { x (Fx::width, "on"), 1 }, { x (Fx::width, "width"), 105 }, { x (Fx::width, "mono"), 150 }, { ids::outGain, -1 } },
        lfo (0, LfoShape::sine, "4 bars"), lfo (1, LfoShape::drawn, "4 bars"), lfo (2, LfoShape::ramp, "4 bars"), lfo (3, LfoShape::drift, 0.09f)),
        [] (State& state)
        {
            content (state, 0, "Velvet Saw", nullptr, nullptr);
            content (state, 1, "Pulse Width", nullptr, nullptr);
            content (state, 2, "Night Saws", nullptr, nullptr);
            shape (state, 1, { { 0, 0, 0 }, { 0.12f, 0, 0 }, { 0.46f, 1, -0.1f }, { 0.92f, 0, 0 }, { 1, 0, 0 } });
            macros (state, { "Open", "Length", "Deep", "Phase", "Echo", "Space", "Overtake" });
            steps (state, 0, 1, "1/16", 0.6f, "0! 7? 12 0 | 3 7? 10 12 | 0! 7? 12 0 | 3 15 10? 7");
            steps (state, 1, 2, "1/16", 0.6f, "0! 0? 12 7 | 0 0? 15 12 | 0! 0? 12 7 | 0 10 7? 3 | -4! -4? 8 3 | -4 -4? 12 8 | -2! -2? 10 5 | -2 5 7? 10");
            steps (state, 2, 2, "1/16", 0.6f, "0! 7? 12 0 | 7? 12 0 7? | 15! 0 7? 12 | 0 7? 10 0! | 7? 12 0 7? | 12 0 7? 15! | 0 7? 12 0 | 7? 10 12 14?");
            steps (state, 3, 4, "1/16", 0.6f, "0! 12? 7 0 | 3 12? 7 3 | 0! 12? 7 0 | 3 15 12? 7 | -4! 8? 3 -4 | 0 8? 3 0 | -4! 8? 3 -4 | 0 12 8? 3"
                                              " | -7! 5? 0 -7 | -4 5? 0 -4 | -7! 5? 0 -7 | -4 8 5? 0 | -5! 7? 2 -5 | -2 7? 2 -2 | -5! 7? 2 -5 | -2 10 11? 14");
            route (state, srcEnv + 1, f (0, "cutoff"), 34);
            route (state, srcLfo + 0, f (0, "cutoff"), 14, true);
            route (state, srcLfo + 1, f (1, "cutoff"), 64);             // near, it is bright; far, there is nothing but a hum
            route (state, srcLfo + 2, s (2, "pan"), 40, true);
            route (state, srcLfo + 2, s (2, "fine"), -9, true);
            route (state, srcLfo + 3, s (0, "pos"), 10, true);
            route (state, srcLfo + 3, f (0, "reso"), 9, true);
            route (state, srcVelocity, f (0, "cutoff"), 26);
            route (state, srcMacro + 0, f (0, "cutoff"), 45);
            route (state, srcMacro + 1, e (0, "d"), 32);
            route (state, srcMacro + 1, e (1, "d"), 40);
            route (state, srcMacro + 1, e (0, "r"), 25);
            route (state, srcMacro + 1, ids::outGain, -5);
            route (state, srcMacro + 2, s (1, "level"), 88);
            route (state, srcMacro + 3, x (Fx::phaser, "mix"), 65);
            route (state, srcMacro + 4, x (Fx::delay, "mix"), 52);
            route (state, srcMacro + 5, x (Fx::reverb, "mix"), 65);
            route (state, srcMacro + 6, s (2, "level"), 110);
            route (state, srcWheel, f (0, "cutoff"), 25);
            route (state, srcWheel, x (Fx::reverb, "mix"), 15);
            route (state, srcMacro + 5, ids::outGain, 4);
            route (state, srcMacro + 6, f (1, "cutoff"), 9);
        });

    // two bicycles, one near and one far down the lane; neither rings where the beat is
    manager.addFactoryPreset ("Bicycle Bells", "Sequences", with ({
        { ids::clipOn, 1 },
        { s (0, "pos"), 0 }, { s (0, "random"), 0 }, { s (0, "w1t"), is (Warp::fmB) }, { s (0, "w1"), 2 }, { s (0, "level"), 82 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "oct"), 1 }, { s (1, "semi"), 10 }, { s (1, "random"), 0 }, { s (1, "level"), 0 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::wavetable) }, { s (2, "oct"), 1 }, { s (2, "pos"), 62 }, { s (2, "fine"), 5 }, { s (2, "route"), is (Route::filter1) }, { s (2, "level"), 0 },
        { s (3, "on"), 1 }, { s (3, "type"), is (SourceType::sample) }, { s (3, "route"), is (Route::filter2) }, { s (3, "level"), 0 },
        { f (0, "type"), is (FilterType::high12) }, { f (0, "cutoff"), 150 }, { f (0, "reso"), 4 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::band12) }, { f (1, "cutoff"), 1500 }, { f (1, "reso"), 5 }, { f (1, "keys"), 40 },
        { e (0, "a"), 0 }, { e (0, "d"), 265 }, { e (0, "s"), 0 }, { e (0, "r"), 190 }, { e (0, "dc"), -60 },
        { e (1, "a"), 0 }, { e (1, "d"), 100 }, { e (1, "s"), 0 }, { e (1, "r"), 200 }, { e (1, "dc"), -60 },
        { x (Fx::chorus, "on"), 1 }, { x (Fx::chorus, "type"), is (ChorusType::dimension) }, { x (Fx::chorus, "rate"), 0.25f }, { x (Fx::chorus, "depth"), 35 }, { x (Fx::chorus, "delay"), 12 }, { x (Fx::chorus, "mix"), 40 },
        { x (Fx::delay, "on"), 1 }, { x (Fx::delay, "type"), is (DelayType::tape) }, { x (Fx::delay, "div"), div ("1/8 D") }, { x (Fx::delay, "feedback"), 50 }, { x (Fx::delay, "tone"), -8 }, { x (Fx::delay, "width"), 95 }, { x (Fx::delay, "mix"), 0 }, { x (Fx::delay, "duck"), 60 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), is (ReverbType::halo) }, { x (Fx::reverb, "decay"), 4.0f }, { x (Fx::reverb, "size"), 72 }, { x (Fx::reverb, "predelay"), 22 }, { x (Fx::reverb, "tone"), -12 }, { x (Fx::reverb, "mix"), 0 }, { x (Fx::reverb, "duck"), 75 },
        { x (Fx::comp, "on"), 1 }, { x (Fx::comp, "amount"), 36 }, { x (Fx::comp, "attack"), 1.5f }, { x (Fx::comp, "release"), 90 },
        { x (Fx::width, "on"), 1 }, { x (Fx::width, "width"), 100 }, { x (Fx::width, "mono"), 200 },
        { ids::macro (0), 70 }, { ids::macro (1), 45 }, { ids::macro (2), 40 }, { ids::macro (3), 45 }, { ids::macro (4), 38 }, { ids::macro (5), 60 },
        { ids::voice ("voices"), 10 }, { ids::voice ("drift"), 9 }, { ids::voice ("spread"), 40 }, { ids::voice ("vel"), 65 }, { ids::voice ("warmth"), 38 }, { x (Fx::eq, "on"), 1 }, { x (Fx::eq, "midfreq"), 3300 }, { x (Fx::eq, "midq"), 0.7f }, { x (Fx::eq, "midgain"), -3 }, { ids::outGain, 3 } },
        lfo (0, LfoShape::drift, 0.11f)),
        [] (State& state)
        {
            for (int k : { 0, 1 }) content (state, k, "Basic Shapes", nullptr, nullptr);
            content (state, 2, "Tower Glass", nullptr, nullptr);
            content (state, 3, nullptr, nullptr, "Temple Bells");
            macros (state, { "Glass", "Ring", "Shine", "Echo", "Space", "Far Bell" });
            steps (state, 0, 2, "1/16", 0.9f, "12! . . 19 | . . 22 . | . 15 . . | 24? . 19 . | 12 . . 17 | . . 22! . | . 27 . . | 24 . 22? .");
            steps (state, 1, 2, "1/16", 0.9f, "12! 19? . 24 | . 15 22? . | 27 . 12! 19? | . 24 . 17 | 22? . 29 . | 12! 19? . 24 | . 15 22? . | 27 . 31? 34?");
            steps (state, 2, 2, "1/16", 0.9f, "12,19! . . . | 27 . 24? . | . . 22 . | 19? . . 15 | 8,15! . . . | 24 . 22? . | . 19 . . | 17? . 22 .");
            steps (state, 3, 2, "1/8 T", 0.9f, "12! 19 24? | 27 24? 19 | 22! 19? 15 | 24 . 31? | 10! 17 22? | 26 22? 17 | 19! 15? 12 | 27 . 34?");
            route (state, srcEnv + 1, s (0, "w1"), 19);
            route (state, srcVelocity, s (0, "w1"), 12);
            route (state, srcLfo + 0, s (0, "w1"), 5, true);
            route (state, srcLfo + 0, s (2, "pos"), 25, true);
            route (state, srcNote, s (0, "w1"), -24);
            route (state, srcMacro + 0, s (0, "w1"), 15);
            route (state, srcMacro + 1, e (0, "d"), 26);
            route (state, srcMacro + 1, ids::outGain, -9);
            route (state, srcMacro + 1, e (0, "r"), 30);
            route (state, srcMacro + 1, e (1, "d"), 34);
            route (state, srcMacro + 2, s (2, "level"), 82);
            route (state, srcMacro + 3, x (Fx::delay, "mix"), 52);
            route (state, srcMacro + 4, x (Fx::reverb, "mix"), 70);
            route (state, srcMacro + 5, s (3, "level"), 85);
            route (state, srcWheel, s (0, "w1"), 25);
            route (state, srcRandom, s (2, "pan"), 40, true);
            route (state, srcRandom, s (3, "pan"), -48, true);
            route (state, srcMacro + 4, ids::outGain, 4);
        });

    // the line that runs between the kicks: tight, in the middle, over rails that click past on both sides
    manager.addFactoryPreset ("Night Freight", "Sequences", with ({
        { ids::clipOn, 1 }, { ids::voice ("mode"), 1 },
        { s (0, "oct"), -1 }, { s (0, "pos"), 66 }, { s (0, "random"), 0 }, { s (0, "level"), 86 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "route"), is (Route::filter2) }, { s (1, "oct"), 2 }, { s (1, "pos"), 40 }, { s (1, "random"), 0 }, { s (1, "level"), 0 },
        { ids::sub ("on"), 1 }, { ids::sub ("level"), 30 },
        { f (0, "type"), is (FilterType::ladder) }, { f (0, "cutoff"), 95 }, { f (0, "reso"), 12 }, { f (0, "drive"), 30 }, { f (0, "keys"), 60 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low24) }, { f (1, "cutoff"), 50 }, { f (1, "reso"), 15 },
        { e (0, "a"), 1 }, { e (0, "d"), 190 }, { e (0, "s"), 0 }, { e (0, "r"), 25 }, { e (0, "dc"), -25 },
        { e (1, "a"), 0 }, { e (1, "d"), 35 }, { e (1, "s"), 0 }, { e (1, "r"), 40 },
        { e (2, "a"), 0 }, { e (2, "d"), 45 }, { e (2, "s"), 0 }, { e (2, "r"), 30 },
        { x (Fx::drive, "on"), 1 }, { x (Fx::drive, "type"), is (DriveType::diode) }, { x (Fx::drive, "amount"), 8 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), is (ReverbType::cathedral) }, { x (Fx::reverb, "decay"), 2.2f }, { x (Fx::reverb, "size"), 70 }, { x (Fx::reverb, "predelay"), 0 }, { x (Fx::reverb, "tone"), -45 }, { x (Fx::reverb, "mix"), 0 }, { x (Fx::reverb, "duck"), 82 },
        { x (Fx::width, "on"), 1 }, { x (Fx::width, "width"), 140 }, { x (Fx::width, "mono"), 200 },
        { ids::macro (0), 50 }, { ids::macro (1), 35 }, { ids::macro (2), 50 }, { ids::macro (3), 35 }, { ids::macro (4), 30 }, { ids::macro (5), 22 }, { ids::macro (6), 55 },
        { ids::voice ("drift"), 3 }, { ids::voice ("vel"), 50 }, { ids::voice ("warmth"), 45 }, { ids::outGain, 2.2f } },
        lfo (0, LfoShape::drift, 0.12f), lfo (1, LfoShape::square, "1/8")),
        [] (State& state)
        {
            content (state, 0, "Basic Shapes", nullptr, nullptr);
            content (state, 1, "Iron Bell", nullptr, nullptr);
            macros (state, { "Open", "Pluck", "Sub", "Grit", "Bite", "Rumble", "Rails" });
            steps (state, 0, 1, "1/16", 0.75f, ". 0 0? 0! | . 0 0? 0! | . 0 0? 0! | . 0 0? 0!");
            steps (state, 1, 1, "1/16", 0.75f, ". 0! 0? . | 0 . 0! 12? | . 0! 0? . | 0 0? 3! 0?");
            steps (state, 2, 1, "1/16", 0.75f, "0! 0? 12 0? | 0! 0? 12 . | 0! 0? 12 0? | 0! 12? 10 12?");
            steps (state, 3, 2, "1/16", 0.75f, ". 0 0? 0! | . 0 0? 0! | . 0 0? 0! | . 3 3? 5! | . 0 0? 0! | . 0 0? 0! | . -2 -2? -2! | . -5 -4? -2!");
            route (state, srcEnv + 1, f (0, "cutoff"), 50);
            route (state, srcEnv + 2, f (1, "cutoff"), 72);
            route (state, srcLfo + 0, f (0, "cutoff"), 4, true);
            route (state, srcLfo + 0, s (1, "pos"), 30, true);
            route (state, srcLfo + 1, s (1, "pan"), 38, true);
            route (state, srcVelocity, f (0, "cutoff"), 14);
            route (state, srcMacro + 0, f (0, "cutoff"), 45);
            route (state, srcMacro + 1, e (1, "d"), 40);
            route (state, srcMacro + 2, ids::sub ("level"), 60);
            route (state, srcMacro + 2, ids::outGain, -3);
            route (state, srcMacro + 3, x (Fx::drive, "amount"), 70);
            route (state, srcMacro + 4, f (0, "reso"), 62);
            route (state, srcMacro + 4, f (0, "drive"), 15);
            route (state, srcMacro + 5, x (Fx::reverb, "mix"), 48);
            route (state, srcMacro + 6, s (1, "level"), 90);
            route (state, srcWheel, f (0, "cutoff"), 25);
            route (state, srcWheel, f (0, "reso"), 30);
            route (state, srcMacro + 5, ids::outGain, 6);
        });

    // a whole tune from one key: the clip brings the chords, the arpeggiator runs through them, and a drummer made of steps keeps time
    manager.addFactoryPreset ("Chip Parade", "Sequences", with ({
        { ids::clipOn, 1 }, { ids::arp ("on"), 1 }, { ids::arp ("div"), div ("1/32") }, { ids::arp ("gate"), 96 }, { ids::chord ("one"), 1 }, { ids::key, 0 }, { ids::scale, 0 }, { ids::chord ("size"), 0 }, { ids::chord ("spread"), 0 }, { ids::chord ("double"), 1 },
        { s (0, "oct"), 1 }, { s (0, "pos"), 0 }, { s (0, "random"), 0 }, { s (0, "route"), is (Route::direct) }, { s (0, "level"), 70 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "pos"), 0 }, { s (1, "random"), 0 }, { s (1, "route"), is (Route::direct) }, { s (1, "level"), 0 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::wavetable) }, { s (2, "route"), is (Route::filter2) }, { s (2, "keys"), 0 }, { s (2, "root"), 45 }, { s (2, "pos"), 100 }, { s (2, "level"), 0 },
        { s (3, "on"), 1 }, { s (3, "type"), is (SourceType::wavetable) }, { s (3, "route"), is (Route::filter1) }, { s (3, "keys"), 0 }, { s (3, "root"), 33 }, { s (3, "pos"), 14 }, { s (3, "random"), 0 }, { s (3, "level"), 0 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 20 }, { f (0, "reso"), 0 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::band24) }, { f (1, "cutoff"), 20 }, { f (1, "reso"), 22 },
        { e (0, "a"), 0 }, { e (0, "d"), 60 }, { e (0, "s"), 72 }, { e (0, "r"), 10 },
        { x (Fx::drive, "on"), 1 }, { x (Fx::drive, "type"), is (DriveType::crush) }, { x (Fx::drive, "amount"), 0 },
        { x (Fx::chorus, "on"), 1 }, { x (Fx::chorus, "type"), is (ChorusType::dimension) }, { x (Fx::chorus, "rate"), 0.3f }, { x (Fx::chorus, "depth"), 45 }, { x (Fx::chorus, "delay"), 12 }, { x (Fx::chorus, "mix"), 55 },
        { x (Fx::delay, "on"), 1 }, { x (Fx::delay, "type"), is (DelayType::bucket) }, { x (Fx::delay, "div"), div ("1/8") }, { x (Fx::delay, "feedback"), 40 }, { x (Fx::delay, "tone"), 8 }, { x (Fx::delay, "width"), 80 }, { x (Fx::delay, "mix"), 0 }, { x (Fx::delay, "duck"), 45 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), is (ReverbType::ambience) }, { x (Fx::reverb, "decay"), 0.9f }, { x (Fx::reverb, "size"), 55 }, { x (Fx::reverb, "tone"), 5 }, { x (Fx::reverb, "mix"), 0 }, { x (Fx::reverb, "duck"), 30 },
        { x (Fx::width, "on"), 1 }, { x (Fx::width, "width"), 125 }, { x (Fx::width, "mono"), 180 },
        { ids::macro (0), 30 }, { ids::macro (1), 45 }, { ids::macro (2), 15 }, { ids::macro (3), 30 }, { ids::macro (4), 22 }, { ids::macro (5), 60 },
        { ids::voice ("voices"), 4 }, { ids::voice ("drift"), 0 }, { ids::voice ("vel"), 55 }, { ids::voice ("warmth"), 35 }, { ids::outGain, 0 } },
        lfo (0, LfoShape::drawn, "1/2"), lfo (1, LfoShape::drawn, "1/2"), lfo (2, LfoShape::drawn, "1/2")),
        [] (State& state)
        {
            for (int k : { 0, 1 }) content (state, k, "Chip Steps", nullptr, nullptr);
            content (state, 2, "Sand Grain", nullptr, nullptr);
            content (state, 3, "Basic Shapes", nullptr, nullptr);
            // the pulse changes its width with every beat; hat, snare, hat; a kick that falls
            shape (state, 0, { { 0, 0, 0 }, { 0.499f, 0, 0 }, { 0.5f, 1, 0 }, { 0.999f, 1, 0 }, { 1, 0, 0 } });
            shape (state, 1, { { 0, 0, 0 }, { 0.249f, 0, 0 }, { 0.25f, 0.97f, 0 }, { 0.285f, 0.92f, 0 }, { 0.31f, 0, 0 }, { 0.499f, 0, 0 }, { 0.5f, 0.86f, 0 }, { 0.58f, 0.76f, 0 }, { 0.7f, 0, 0 }, { 0.749f, 0, 0 }, { 0.75f, 0.97f, 0 }, { 0.785f, 0.92f, 0 }, { 0.81f, 0, 0 }, { 1, 0, 0 } });
            shape (state, 2, { { 0, 1, -0.45f }, { 0.13f, 0.12f, 0 }, { 0.16f, 0, 0 }, { 0.374f, 0, 0 }, { 0.375f, 0.8f, -0.45f }, { 0.47f, 0, 0 }, { 0.999f, 0, 0 }, { 1, 1, 0 } });
            macros (state, { "Shape", "Thick", "Crush", "Echo", "Space", "Drummer" });
            steps (state, 0, 4, "1/2", 1.0f, "0! 0 | -5 -5 | -3! -3 | 5 7");
            steps (state, 1, 4, "1/4", 0.95f, "0! 0? 4 0? | 5! 5? 9 5? | -3! -3? 0 -3? | -5! -5? 2 7");
            steps (state, 2, 2, "1/8", 0.9f, "0! . 0 7 | . 7 4 . | -3! . -3 5 | . 5 7 .");
            steps (state, 3, 4, "1/8", 0.95f, "0! - 4 - 7! - 4 - | 5! - 9 - 12! - 9 - | -3! - 0 - 4! - 0 - | 7! - 5 - 4! - 2 -");
            route (state, srcLfo + 0, s (0, "pos"), 18);
            route (state, srcLfo + 1, f (1, "cutoff"), 92);
            route (state, srcLfo + 2, f (0, "cutoff"), 72);
            route (state, srcLfo + 2, s (3, "coarse"), 26);
            route (state, srcVelocity, s (0, "pos"), 34);
            route (state, srcVelocity, s (1, "pos"), 20);
            route (state, srcVelocity, s (3, "level"), 10);
            route (state, srcMacro + 0, s (0, "pos"), 84);
            route (state, srcMacro + 1, s (1, "level"), 88);
            route (state, srcMacro + 2, x (Fx::drive, "amount"), 88);
            route (state, srcMacro + 2, x (Fx::drive, "tone"), 25);
            route (state, srcMacro + 3, x (Fx::delay, "mix"), 50);
            route (state, srcMacro + 4, x (Fx::reverb, "mix"), 60);
            route (state, srcMacro + 5, s (2, "level"), 165);
            route (state, srcMacro + 5, s (3, "level"), 100);
            route (state, srcWheel, s (0, "pos"), 30);
        });

    // metal tongues on a wooden box, two hands that answer each other, and an escapement: tick on the left, tock on the right
    manager.addFactoryPreset ("Wooden Clocks", "Sequences", with ({
        { ids::clipOn, 1 },
        { s (0, "type"), is (SourceType::sample) }, { s (0, "w1t"), is (Warp::drive) }, { s (0, "level"), 84 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "route"), is (Route::filter2) }, { s (1, "oct"), 2 }, { s (1, "pos"), 12 }, { s (1, "random"), 0 }, { s (1, "level"), 0 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::wavetable) }, { s (2, "route"), is (Route::filter2) }, { s (2, "keys"), 0 }, { s (2, "root"), 89 }, { s (2, "pos"), 30 }, { s (2, "random"), 100 }, { s (2, "level"), 0 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 640 }, { f (0, "reso"), 5 }, { f (0, "keys"), 40 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low24) }, { f (1, "cutoff"), 200 }, { f (1, "reso"), 6 }, { f (1, "keys"), 40 },
        { e (0, "a"), 0 }, { e (0, "d"), 260 }, { e (0, "s"), 0 }, { e (0, "r"), 200 },
        { e (1, "a"), 0 }, { e (1, "d"), 60 }, { e (1, "s"), 0 }, { e (1, "r"), 60 },
        { x (Fx::chorus, "on"), 1 }, { x (Fx::chorus, "type"), is (ChorusType::dimension) }, { x (Fx::chorus, "rate"), 0.2f }, { x (Fx::chorus, "depth"), 35 }, { x (Fx::chorus, "delay"), 13 }, { x (Fx::chorus, "mix"), 30 },
        { x (Fx::delay, "on"), 1 }, { x (Fx::delay, "type"), is (DelayType::bucket) }, { x (Fx::delay, "div"), div ("1/8 D") }, { x (Fx::delay, "feedback"), 45 }, { x (Fx::delay, "tone"), 8 }, { x (Fx::delay, "width"), 85 }, { x (Fx::delay, "mix"), 0 }, { x (Fx::delay, "duck"), 35 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), is (ReverbType::chamber) }, { x (Fx::reverb, "decay"), 1.9f }, { x (Fx::reverb, "size"), 48 }, { x (Fx::reverb, "predelay"), 12 }, { x (Fx::reverb, "tone"), 8 }, { x (Fx::reverb, "mix"), 0 }, { x (Fx::reverb, "duck"), 50 },
        { x (Fx::comp, "on"), 1 }, { x (Fx::comp, "amount"), 50 }, { x (Fx::comp, "attack"), 0.1f }, { x (Fx::comp, "release"), 90 },
        { ids::macro (0), 55 }, { ids::macro (1), 50 }, { ids::macro (2), 45 }, { ids::macro (3), 15 }, { ids::macro (4), 35 }, { ids::macro (5), 35 }, { ids::macro (6), 50 },
        { ids::voice ("voices"), 12 }, { ids::voice ("drift"), 9 }, { ids::voice ("spread"), 35 }, { ids::voice ("vel"), 70 }, { ids::voice ("warmth"), 32 }, { ids::voice ("quality"), 0 }, { x (Fx::width, "on"), 1 }, { x (Fx::width, "width"), 110 }, { x (Fx::width, "mono"), 150 }, { x (Fx::eq, "on"), 1 }, { x (Fx::eq, "highgain"), 0 }, { x (Fx::eq, "highfreq"), 3000 }, { ids::outGain, 1.6f } },
        lfo (0, LfoShape::square, "1/8"), lfo (1, LfoShape::drift, 0.14f)),
        [] (State& state)
        {
            content (state, 0, nullptr, nullptr, "Thumb Piano");
            content (state, 1, "Basic Shapes", nullptr, nullptr);
            content (state, 2, "Iron Bell", nullptr, nullptr);
            macros (state, { "Bright", "Wood", "Ring", "Buzz", "Echo", "Space", "Tick" });
            steps (state, 0, 2, "1/16", 0.9f, "0,24! . 19 . | 7 22? 24 . | . 19 0 . | 22 . 7 17? | 0,24! . 19 . | 7 22? 27 . | . 24 5 . | 22 19? 10 .");
            steps (state, 1, 2, "1/16", 0.9f, "0! 12? 19 12? | 15 12? 0 19 | 12? 17 12? 7! | 12? 19 12? 15 | -4! 12? 19 12? | 15 12? -4 20 | 12? 17 12? -2! | 14? 17 14? 22");
            steps (state, 2, 1, "1/8 T", 0.9f, "0,19! 24? 12 | 7,22 19? 12 | 0,24! 19? 15 | 10,17 22? 12");
            steps (state, 3, 4, "1/8", 0.9f, "0,12! 19 24? 7,22 | 19? 27 0,24 19? | -4,12! 19 24? 3,20 | 19? 27 -4,24 19? | -7,12! 17 24? 0,20 | 17? 29 -7,24 20? | -5,14! 19 22? 2,19 | 17? 26 -5,22 -2,14");
            route (state, srcEnv + 1, f (1, "cutoff"), 68);
            route (state, srcLfo + 0, s (2, "pan"), -46, true);
            route (state, srcLfo + 0, s (2, "coarse"), 3, true);
            route (state, srcLfo + 1, f (0, "cutoff"), 7, true);
            route (state, srcVelocity, f (0, "cutoff"), 26);
            route (state, srcMacro + 0, f (0, "cutoff"), 55);
            route (state, srcMacro + 0, x (Fx::eq, "highgain"), 30);
            route (state, srcMacro + 1, s (1, "level"), 92);
            route (state, srcMacro + 2, e (0, "d"), 34);
            route (state, srcMacro + 2, e (0, "r"), 28);
            route (state, srcMacro + 2, ids::outGain, -3);
            route (state, srcMacro + 3, s (0, "w1"), 85);
            route (state, srcMacro + 4, x (Fx::delay, "mix"), 50);
            route (state, srcMacro + 5, x (Fx::reverb, "mix"), 55);
            route (state, srcMacro + 6, s (2, "level"), 84);
            route (state, srcWheel, s (0, "w1"), 55);
            route (state, srcWheel, s (1, "level"), 25);
        });

    // chords on the off-beat, handed over: the saws say it on the left, the felt piano on the right, the tape has the last word
    manager.addFactoryPreset ("Relay Stabs", "Sequences", with ({
        { ids::clipOn, 1 }, { ids::chord ("one"), 1 }, { ids::key, 4 }, { ids::scale, 1 }, { ids::chord ("size"), 2 }, { ids::chord ("spread"), 25 }, { ids::strum ("time"), 9 },
        { s (0, "pos"), 48 }, { s (0, "unison"), 4 }, { s (0, "detune"), 24 }, { s (0, "pan"), -28 }, { s (0, "level"), 70 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::sample) }, { s (1, "route"), is (Route::filter2) }, { s (1, "pan"), 34 }, { s (1, "level"), 0 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 250 }, { f (0, "reso"), 22 }, { f (0, "drive"), 18 }, { f (0, "keys"), 25 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::peak) }, { f (1, "cutoff"), 2400 }, { f (1, "reso"), 28 },
        { e (0, "a"), 1 }, { e (0, "d"), 150 }, { e (0, "s"), 0 }, { e (0, "r"), 90 },
        { e (1, "a"), 1 }, { e (1, "d"), 110 }, { e (1, "s"), 0 }, { e (1, "r"), 100 },
        { x (Fx::drive, "on"), 1 }, { x (Fx::drive, "type"), is (DriveType::tape) }, { x (Fx::drive, "amount"), 18 }, { x (Fx::drive, "tone"), 8 },
        { x (Fx::chorus, "on"), 1 }, { x (Fx::chorus, "type"), is (ChorusType::dimension) }, { x (Fx::chorus, "rate"), 0.4f }, { x (Fx::chorus, "depth"), 50 }, { x (Fx::chorus, "delay"), 12 }, { x (Fx::chorus, "mix"), 0 },
        { x (Fx::delay, "on"), 1 }, { x (Fx::delay, "type"), is (DelayType::tape) }, { x (Fx::delay, "div"), div ("1/8 D") }, { x (Fx::delay, "feedback"), 55 }, { x (Fx::delay, "tone"), -10 }, { x (Fx::delay, "width"), 80 }, { x (Fx::delay, "mix"), 0 }, { x (Fx::delay, "duck"), 65 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), is (ReverbType::plate) }, { x (Fx::reverb, "decay"), 2.4f }, { x (Fx::reverb, "size"), 65 }, { x (Fx::reverb, "predelay"), 25 }, { x (Fx::reverb, "tone"), 0 }, { x (Fx::reverb, "mix"), 0 }, { x (Fx::reverb, "duck"), 65 },
        { x (Fx::comp, "on"), 1 }, { x (Fx::comp, "amount"), 42 }, { x (Fx::comp, "attack"), 2 }, { x (Fx::comp, "release"), 110 },
        { ids::macro (0), 65 }, { ids::macro (1), 60 }, { ids::macro (2), 45 }, { ids::macro (3), 40 }, { ids::macro (4), 32 }, { ids::macro (5), 35 },
        { ids::voice ("voices"), 12 }, { ids::voice ("drift"), 14 }, { ids::voice ("vel"), 55 }, { ids::voice ("warmth"), 38 }, { ids::voice ("quality"), 0 }, { x (Fx::width, "on"), 1 }, { x (Fx::width, "width"), 100 }, { x (Fx::width, "mono"), 220 }, { ids::outGain, 2.4f } },
        lfo (0, LfoShape::steps, "1 bar"), lfo (1, LfoShape::drift, 0.1f)),
        [] (State& state)
        {
            content (state, 0, "Night Saws", nullptr, nullptr);
            content (state, 1, nullptr, nullptr, "Felt Room");
            macros (state, { "Open", "Keys", "Length", "Wide", "Echo", "Space" });
            steps (state, 0, 1, "1/16", 0.8f, ". . 0! . | . . 0 . | . . 0! . | . . 0 0?");
            steps (state, 1, 1, "1/16", 0.8f, "0! . . 0? | . . 0! . | . 0 . . | 0? . 2 .");
            steps (state, 2, 2, "1/16", 0.8f, "0! . . 0 | . . 2 . | . . 2! . | . 4 . . | 0! . . 0 | . . -1 . | . -5! . . | -5? . -3 .");
            steps (state, 3, 4, "1/8", 0.7f, "0! . . 0 | . 0? . . | 4! . . 4 | . 4? . 5 | 7! . . 7 | . 7? . . | 2! . . 2 | . 2 . -1");
            route (state, srcEnv + 1, f (0, "cutoff"), 33);
            route (state, srcLfo + 0, f (0, "cutoff"), 7, true);
            route (state, srcLfo + 1, s (0, "pos"), 24, true);
            route (state, srcVelocity, f (0, "cutoff"), 28);
            route (state, srcMacro + 0, f (0, "cutoff"), 40);
            route (state, srcMacro + 1, s (1, "level"), 96);
            route (state, srcMacro + 2, e (0, "d"), 34);
            route (state, srcMacro + 2, e (1, "d"), 30);
            route (state, srcMacro + 2, e (0, "r"), 25);
            route (state, srcMacro + 3, s (0, "detune"), 32);
            route (state, srcMacro + 3, x (Fx::chorus, "mix"), 85);
            route (state, srcMacro + 4, x (Fx::delay, "mix"), 52);
            route (state, srcMacro + 5, x (Fx::reverb, "mix"), 55);
            route (state, srcWheel, e (0, "d"), 25);
            route (state, srcWheel, e (1, "d"), 30);
            route (state, srcWheel, x (Fx::delay, "feedback"), 25);
            route (state, srcMacro + 2, ids::outGain, -9);
        });

    // no step like the one before: every note throws its own place, colour and length, and the springs of the box answer
    manager.addFactoryPreset ("Loose Wires", "Sequences", with ({
        { ids::arp ("on"), 1 }, { ids::arp ("mode"), is (ArpMode::random) }, { ids::arp ("oct"), 3 }, { ids::arp ("gate"), 45 }, { ids::arp ("swing"), 18 }, { ids::chord ("one"), 1 }, { ids::key, 2 }, { ids::scale, 9 }, { ids::chord ("size"), 2 }, { ids::chord ("spread"), 0 },
        { s (0, "pos"), 28 }, { s (0, "random"), 0 }, { s (0, "level"), 76 }, { s (0, "w1t"), is (Warp::squeeze) }, { s (0, "w1"), 20 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::granular) }, { s (1, "pos"), 50 }, { s (1, "size"), 46 }, { s (1, "spray"), 80 }, { s (1, "grains"), 6 }, { s (1, "level"), 12 },
        { f (0, "type"), is (FilterType::low24) }, { f (0, "cutoff"), 320 }, { f (0, "reso"), 34 }, { f (0, "drive"), 15 }, { f (0, "keys"), 40 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::combPlus) }, { f (1, "cutoff"), 420 }, { f (1, "reso"), 64 }, { f (1, "mix"), 0 }, { f (1, "from"), 1 },
        { e (0, "a"), 0 }, { e (0, "d"), 180 }, { e (0, "s"), 0 }, { e (0, "r"), 130 },
        { e (1, "a"), 0 }, { e (1, "d"), 70 }, { e (1, "s"), 0 }, { e (1, "r"), 70 },
        { x (Fx::drive, "on"), 1 }, { x (Fx::drive, "type"), is (DriveType::crush) }, { x (Fx::drive, "amount"), 0 },
        { x (Fx::delay, "on"), 1 }, { x (Fx::delay, "type"), is (DelayType::bucket) }, { x (Fx::delay, "div"), div ("1/16 D") }, { x (Fx::delay, "feedback"), 54 }, { x (Fx::delay, "tone"), 12 }, { x (Fx::delay, "width"), 100 }, { x (Fx::delay, "mix"), 0 }, { x (Fx::delay, "duck"), 25 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), is (ReverbType::spring) }, { x (Fx::reverb, "decay"), 2.6f }, { x (Fx::reverb, "size"), 65 }, { x (Fx::reverb, "predelay"), 8 }, { x (Fx::reverb, "tone"), 8 }, { x (Fx::reverb, "mix"), 0 }, { x (Fx::reverb, "duck"), 60 },
        { x (Fx::comp, "on"), 1 }, { x (Fx::comp, "amount"), 50 }, { x (Fx::comp, "attack"), 3 }, { x (Fx::comp, "release"), 80 },
        { ids::macro (0), 55 }, { ids::macro (1), 55 }, { ids::macro (2), 52 }, { ids::macro (3), 15 }, { ids::macro (4), 45 }, { ids::macro (5), 32 },
        { ids::voice ("voices"), 8 }, { ids::voice ("drift"), 18 }, { ids::voice ("spread"), 55 }, { ids::voice ("vel"), 40 }, { ids::voice ("warmth"), 35 }, { x (Fx::width, "on"), 1 }, { x (Fx::width, "width"), 105 }, { x (Fx::width, "mono"), 170 }, { ids::outGain, 2.5f } },
        lfo (0, LfoShape::steps, "1/2"), lfo (1, LfoShape::drift, 0.15f)),
        [] (State& state)
        {
            content (state, 0, "Struck Wire", nullptr, nullptr);
            content (state, 1, nullptr, nullptr, "Rain Glass");
            macros (state, { "Open", "Wire", "Drops", "Crush", "Echo", "Space" });
            route (state, srcEnv + 1, f (0, "cutoff"), 14);
            route (state, srcRandom, s (0, "pos"), 30, true);
            route (state, srcRandom, s (0, "pan"), 34, true);
            route (state, srcRandom, e (0, "d"), 16, true);
            route (state, srcRandom, s (1, "pos"), 45, true);
            route (state, srcRandom, s (1, "pan"), -40, true);
            route (state, srcLfo + 0, f (0, "cutoff"), 14, true);
            route (state, srcLfo + 0, f (1, "cutoff"), 16, true);
            route (state, srcLfo + 1, f (1, "reso"), 16, true);
            route (state, srcLfo + 1, s (0, "w1"), 15, true);
            route (state, srcVelocity, f (0, "cutoff"), 10);
            route (state, srcMacro + 0, f (0, "cutoff"), 42);
            route (state, srcMacro + 1, f (1, "mix"), 100);
            route (state, srcMacro + 2, s (1, "level"), 58);
            route (state, srcMacro + 3, x (Fx::drive, "amount"), 85);
            route (state, srcMacro + 4, x (Fx::delay, "mix"), 52);
            route (state, srcMacro + 5, x (Fx::reverb, "mix"), 55);
            route (state, srcWheel, f (1, "reso"), 32);
            route (state, srcWheel, s (0, "w1"), 40);
            route (state, srcWheel, f (0, "cutoff"), 15);
            route (state, srcWheel, ids::outGain, -2);
        });

    // low strings struck with the wood, and something very large behind them that keeps count on the accents
    manager.addFactoryPreset ("Marching Bows", "Sequences", with ({
        { ids::clipOn, 1 },
        { s (0, "oct"), -1 }, { s (0, "pos"), 8 }, { s (0, "random"), 0 }, { s (0, "level"), 78 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::sample) }, { s (1, "route"), is (Route::filter2) }, { s (1, "pos"), 9 }, { s (1, "level"), 0 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::wavetable) }, { s (2, "pos"), 55 }, { s (2, "unison"), 4 }, { s (2, "detune"), 24 }, { s (2, "blend"), 85 }, { s (2, "level"), 60 },
        { s (3, "on"), 1 }, { s (3, "type"), is (SourceType::wavetable) }, { s (3, "route"), is (Route::direct) }, { s (3, "keys"), 0 }, { s (3, "root"), 32 }, { s (3, "pos"), 10 }, { s (3, "level"), 0 },
        { f (0, "type"), is (FilterType::ladder) }, { f (0, "cutoff"), 190 }, { f (0, "reso"), 14 }, { f (0, "drive"), 25 }, { f (0, "keys"), 30 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::high12) }, { f (1, "cutoff"), 190 }, { f (1, "reso"), 8 },
        { e (0, "a"), 2 }, { e (0, "d"), 330 }, { e (0, "s"), 0 }, { e (0, "r"), 220 },
        { e (1, "a"), 1 }, { e (1, "d"), 80 }, { e (1, "s"), 0 }, { e (1, "r"), 90 },
        { e (2, "a"), 0 }, { e (2, "d"), 60 }, { e (2, "s"), 0 }, { e (2, "r"), 60 },
        { e (3, "a"), 270 }, { e (3, "d"), 100 }, { e (3, "s"), 100 }, { e (3, "r"), 20000 }, { e (3, "ac"), 20 },
        { x (Fx::drive, "on"), 1 }, { x (Fx::drive, "type"), is (DriveType::transformer) }, { x (Fx::drive, "amount"), 10 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), is (ReverbType::hall) }, { x (Fx::reverb, "decay"), 3.6f }, { x (Fx::reverb, "size"), 88 }, { x (Fx::reverb, "predelay"), 30 }, { x (Fx::reverb, "tone"), 0 }, { x (Fx::reverb, "mix"), 0 }, { x (Fx::reverb, "duck"), 45 },
        { x (Fx::comp, "on"), 1 }, { x (Fx::comp, "amount"), 48 }, { x (Fx::comp, "attack"), 0.8f }, { x (Fx::comp, "release"), 120 },
        { x (Fx::width, "on"), 1 }, { x (Fx::width, "width"), 115 }, { x (Fx::width, "mono"), 150 },
        { ids::macro (0), 50 }, { ids::macro (1), 60 }, { ids::macro (2), 35 }, { ids::macro (3), 35 }, { ids::macro (4), 25 }, { ids::macro (5), 36 }, { ids::macro (6), 50 },
        { ids::voice ("voices"), 10 }, { ids::voice ("drift"), 18 }, { ids::voice ("spread"), 25 }, { ids::voice ("vel"), 75 }, { ids::voice ("warmth"), 42 }, { ids::outGain, 1 } },
        lfo (0, LfoShape::drift, 0.13f)),
        [] (State& state)
        {
            content (state, 0, "Low Growl", nullptr, nullptr);
            content (state, 1, nullptr, nullptr, "Tape Strings");
            content (state, 2, "Bowed Edge", nullptr, nullptr);
            content (state, 3, "Basic Shapes", nullptr, nullptr);
            macros (state, { "Open", "Bows", "Growl", "Length", "Grit", "Space", "Giant" });
            steps (state, 0, 1, "1/16", 0.7f, "0,12! 0? 0? 0,12! | 0? 0? 0,12! 0? | 0? 0,12! 0? 0? | 0,12! 0? 0,12 0?");
            steps (state, 1, 2, "1/16", 0.7f, "0,12! 0? 0 7? | 0! 0? 8 7? | 0! 0? 0 7? | 3! 0? 2 0? | 0,12! 0? 0 7? | 0! 0? 8 7? | -4,8! -4? 3 -4? | -2,10! -2? 5 -2?");
            steps (state, 2, 1, "1/8 T", 0.7f, "0,12! 0? 7 | 0? 0 3? | 0,12! 0? 8 | 7? 3 2?");
            steps (state, 3, 4, "1/8", 0.7f, "0,12! 0 0? 0 | 0! 0? 1 0? | 0,12! 0 0? 0 | 3! 1? 0 -2? | -4,8! -4 -4? -4 | -4! -4? 3 2? | -5,7! -5 -5? -5 | -5! 7 8 11");
            route (state, srcEnv + 1, f (0, "cutoff"), 36);
            route (state, srcEnv + 2, s (3, "coarse"), 17);
            for (int k = 0; k < 3; ++k) route (state, srcEnv + 3, s (k, "level"), -100);     // the bows leave the string long before the drum is still
            route (state, srcVelocity, s (3, "level"), 70, true);
            route (state, srcVelocity, f (0, "cutoff"), 24);
            route (state, srcVelocity, s (2, "pos"), 25);
            route (state, srcLfo + 0, s (2, "pos"), 22, true);
            route (state, srcLfo + 0, f (0, "cutoff"), 6, true);
            route (state, srcMacro + 0, f (0, "cutoff"), 45);
            route (state, srcMacro + 1, s (1, "level"), 96);
            route (state, srcMacro + 2, s (0, "pos"), 80);
            route (state, srcMacro + 3, e (3, "a"), 22);
            route (state, srcMacro + 3, e (0, "d"), 24);
            route (state, srcMacro + 3, e (1, "d"), 28);
            route (state, srcMacro + 3, ids::outGain, -4);
            route (state, srcMacro + 4, x (Fx::drive, "amount"), 65);
            route (state, srcMacro + 5, x (Fx::reverb, "mix"), 58);
            route (state, srcMacro + 6, s (3, "level"), 40);
            route (state, srcWheel, f (0, "cutoff"), 25);
            route (state, srcWheel, e (3, "a"), 15);
        });

    // lights that come and go over a field: slowly up and down, each one swelling, glowing and ringing into the next
    manager.addFactoryPreset ("Firefly Hour", "Sequences", with ({
        { ids::arp ("on"), 1 }, { ids::arp ("mode"), is (ArpMode::upDown) }, { ids::arp ("div"), div ("1/8") }, { ids::arp ("oct"), 2 }, { ids::arp ("gate"), 100 }, { ids::chord ("one"), 1 }, { ids::key, 7 }, { ids::scale, 0 }, { ids::chord ("size"), 2 }, { ids::chord ("spread"), 60 },
        { s (0, "type"), is (SourceType::spectral) }, { s (0, "pos"), 48 }, { s (0, "unison"), 1 }, { s (0, "detune"), 14 }, { s (0, "level"), 80 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::spectral) }, { s (1, "route"), is (Route::filter2) }, { s (1, "oct"), 1 }, { s (1, "pos"), 48 }, { s (1, "w1t"), is (Warp::smear) }, { s (1, "w1"), 20 }, { s (1, "level"), 0 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::sample) }, { s (2, "route"), is (Route::filter2) }, { s (2, "keys"), 0 }, { s (2, "loop"), is (Loop::pingPong) }, { s (2, "pos"), 10 }, { s (2, "lstart"), 10 }, { s (2, "lend"), 90 }, { s (2, "level"), 0 },
        { ids::sub ("on"), 1 }, { ids::sub ("level"), 34 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 220 }, { f (0, "reso"), 6 }, { f (0, "keys"), 50 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::high12) }, { f (1, "cutoff"), 1100 }, { f (1, "reso"), 6 },
        { e (0, "a"), 6 }, { e (0, "d"), 900 }, { e (0, "s"), 0 }, { e (0, "r"), 750 },
        { e (1, "a"), 1 }, { e (1, "d"), 1100 }, { e (1, "s"), 0 }, { e (1, "r"), 900 },
        { e (2, "a"), 260 }, { e (2, "d"), 700 }, { e (2, "s"), 0 }, { e (2, "r"), 700 },
        { x (Fx::chorus, "on"), 1 }, { x (Fx::chorus, "type"), is (ChorusType::ensemble) }, { x (Fx::chorus, "rate"), 0.18f }, { x (Fx::chorus, "depth"), 40 }, { x (Fx::chorus, "delay"), 14 }, { x (Fx::chorus, "mix"), 30 },
        { x (Fx::delay, "on"), 1 }, { x (Fx::delay, "type"), is (DelayType::cloud) }, { x (Fx::delay, "div"), div ("1/4 D") }, { x (Fx::delay, "feedback"), 60 }, { x (Fx::delay, "tone"), 0 }, { x (Fx::delay, "width"), 100 }, { x (Fx::delay, "mix"), 0 }, { x (Fx::delay, "duck"), 25 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), is (ReverbType::halo) }, { x (Fx::reverb, "decay"), 6.5f }, { x (Fx::reverb, "size"), 80 }, { x (Fx::reverb, "predelay"), 20 }, { x (Fx::reverb, "tone"), -10 }, { x (Fx::reverb, "mix"), 0 }, { x (Fx::reverb, "duck"), 35 },
        { x (Fx::width, "on"), 1 }, { x (Fx::width, "width"), 100 }, { x (Fx::width, "mono"), 180 },
        { ids::macro (0), 50 }, { ids::macro (1), 25 }, { ids::macro (2), 52 }, { ids::macro (3), 45 }, { ids::macro (4), 42 }, { ids::macro (5), 40 },
        { ids::voice ("voices"), 10 }, { ids::voice ("drift"), 20 }, { ids::voice ("vel"), 55 }, { ids::voice ("warmth"), 38 }, { ids::voice ("quality"), 0 }, { ids::outGain, -1 } },
        lfo (0, LfoShape::drift, 0.08f)),
        [] (State& state)
        {
            content (state, 0, nullptr, "Bell Meadow", nullptr);
            content (state, 1, nullptr, "Octave Lights", nullptr);
            content (state, 2, nullptr, nullptr, "Field At Dusk");
            macros (state, { "Glow", "Bloom", "Spark", "Echo", "Space", "Field" });
            route (state, srcEnv + 1, s (0, "pos"), -55);
            route (state, srcEnv + 2, f (0, "cutoff"), 12);                         // the light comes up after the note
            route (state, srcLfo + 0, f (0, "cutoff"), 9, true);
            route (state, srcLfo + 0, s (1, "pos"), 18, true);
            route (state, srcRandom, s (0, "pan"), 26, true);
            route (state, srcRandom, s (1, "pan"), -46, true);
            route (state, srcRandom, s (1, "pos"), 25, true);
            route (state, srcRandom, s (2, "pos"), 60);
            route (state, srcNote, ids::sub ("level"), -90);
            route (state, srcVelocity, f (0, "cutoff"), 26);
            route (state, srcVelocity, s (0, "pos"), 8);
            route (state, srcMacro + 0, f (0, "cutoff"), 56);
            route (state, srcMacro + 0, s (0, "pos"), 40);
            route (state, srcMacro + 0, f (1, "cutoff"), -20);
            route (state, srcMacro + 1, e (0, "a"), 26);
            route (state, srcMacro + 2, s (1, "level"), 76);
            route (state, srcMacro + 3, x (Fx::delay, "mix"), 55);
            route (state, srcMacro + 4, x (Fx::reverb, "mix"), 70);
            route (state, srcMacro + 5, s (2, "level"), 85);
            route (state, srcWheel, s (1, "level"), 30);
            route (state, srcWheel, f (0, "cutoff"), 12);
        });

    // one voice, patched by hand: folds and a ring of metal around a pulse that will not divide by four, turning about the listener
    manager.addFactoryPreset ("Rusted Orbit", "Sequences", with ({
        { ids::clipOn, 1 }, { ids::voice ("mode"), 1 }, { ids::voice ("glide"), 18 },
        { s (0, "pos"), 14 }, { s (0, "random"), 0 }, { s (0, "w1t"), is (Warp::ringB) }, { s (0, "w1"), 0 }, { s (0, "level"), 82 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "oct"), 1 }, { s (1, "semi"), 6 }, { s (1, "random"), 0 }, { s (1, "level"), 0 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::wavetable) }, { s (2, "oct"), 2 }, { s (2, "pos"), 46 }, { s (2, "random"), 0 }, { s (2, "level"), 26 },
        { ids::sub ("on"), 1 }, { ids::sub ("level"), 36 },
        { f (0, "type"), is (FilterType::low24) }, { f (0, "cutoff"), 140 }, { f (0, "reso"), 32 }, { f (0, "drive"), 24 }, { f (0, "keys"), 40 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::peak) }, { f (1, "cutoff"), 2200 }, { f (1, "reso"), 40 }, { f (1, "from"), 1 }, { f (1, "mix"), 0 },
        { e (0, "a"), 1 }, { e (0, "d"), 120 }, { e (0, "s"), 0 }, { e (0, "r"), 55 },
        { e (1, "a"), 0 }, { e (1, "d"), 68 }, { e (1, "s"), 0 }, { e (1, "r"), 60 },
        { l (1, "phase"), 120 }, { l (2, "stereo"), 100 }, { l (3, "stereo"), 60 },
        { x (Fx::drive, "on"), 1 }, { x (Fx::drive, "type"), is (DriveType::tube) }, { x (Fx::drive, "amount"), 22 },
        { x (Fx::delay, "on"), 1 }, { x (Fx::delay, "type"), is (DelayType::bucket) }, { x (Fx::delay, "div"), div ("1/8 D") }, { x (Fx::delay, "feedback"), 52 }, { x (Fx::delay, "tone"), 10 }, { x (Fx::delay, "width"), 95 }, { x (Fx::delay, "mix"), 0 }, { x (Fx::delay, "duck"), 40 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), is (ReverbType::spring) }, { x (Fx::reverb, "decay"), 2.8f }, { x (Fx::reverb, "size"), 70 }, { x (Fx::reverb, "predelay"), 10 }, { x (Fx::reverb, "tone"), 5 }, { x (Fx::reverb, "mix"), 0 }, { x (Fx::reverb, "duck"), 70 },
        { x (Fx::comp, "on"), 1 }, { x (Fx::comp, "amount"), 45 }, { x (Fx::comp, "attack"), 3 }, { x (Fx::comp, "release"), 80 },
        { x (Fx::width, "on"), 1 }, { x (Fx::width, "width"), 130 }, { x (Fx::width, "mono"), 170 },
        { ids::macro (0), 55 }, { ids::macro (1), 45 }, { ids::macro (2), 45 }, { ids::macro (3), 40 }, { ids::macro (4), 34 }, { ids::macro (5), 25 }, { ids::macro (6), 60 },
        { ids::voice ("drift"), 10 }, { ids::voice ("vel"), 60 }, { ids::voice ("warmth"), 40 }, { ids::outGain, 0.6f } },
        lfo (0, LfoShape::steps, "1/2 D"), lfo (1, LfoShape::steps, "1 bar"), lfo (2, LfoShape::sine, "1/2 D"), lfo (3, LfoShape::drift, 0.11f)),
        [] (State& state)
        {
            content (state, 0, "Paper Fold", nullptr, nullptr);
            content (state, 1, "Basic Shapes", nullptr, nullptr);
            content (state, 2, "Iron Bell", nullptr, nullptr);
            macros (state, { "Open", "Fold", "Metal", "Length", "Echo", "Space", "Orbit" });
            steps (state, 0, 2, "1/16", 0.6f, "0! . 0? 12 | . 0! . 0? | 12 . 0! . | 0? 12 . 0! | . 0? 15 . | 0! . 0? 12 | . 0! . 0? | 12 . 0! 1?");
            steps (state, 1, 1, "1/16", 0.6f, "0! . . 0? | . 0 . . | 0! . 12? . | . 0? . 3");
            steps (state, 2, 2, "1/16", 0.6f, "0! 0? . 7 | . 0! 12? . | 0! 0? . 7 | . 0! 13? . | 0! 0? . 7 | . 0! 12? . | 0! 0? . 6 | . 0! 1? 0?");
            steps (state, 3, 2, "1/8 T", 0.6f, "0! . 0? | 12 . 0 | 0! 0? . | 3 . 0? | 0! . 0? | 12 . 0 | 1! . 0? | 0 12? 24?");
            route (state, srcEnv + 1, f (0, "cutoff"), 32);
            route (state, srcEnv + 1, s (0, "pos"), 25);
            route (state, srcLfo + 0, s (0, "pos"), 14, true);
            route (state, srcLfo + 0, f (0, "cutoff"), 12, true);
            route (state, srcLfo + 1, s (1, "coarse"), 8, true);
            route (state, srcLfo + 2, f (1, "cutoff"), 14, true);
            route (state, srcLfo + 3, f (1, "cutoff"), 10, true);
            route (state, srcVelocity, f (0, "cutoff"), 16);
            route (state, srcVelocity, s (0, "pos"), 10);
            route (state, srcRandom, s (2, "pos"), 30);
            route (state, srcMacro + 0, f (0, "cutoff"), 46);
            route (state, srcMacro + 1, s (0, "pos"), 70);
            route (state, srcMacro + 2, s (0, "w1"), 100);
            route (state, srcMacro + 3, e (0, "d"), 42);
            route (state, srcMacro + 3, e (1, "d"), 32);
            route (state, srcMacro + 3, e (0, "r"), 30);
            route (state, srcMacro + 3, ids::outGain, -5);
            route (state, srcMacro + 4, x (Fx::delay, "mix"), 52);
            route (state, srcMacro + 5, x (Fx::reverb, "mix"), 58);
            route (state, srcMacro + 6, f (1, "mix"), 100);
            route (state, srcWheel, s (0, "pos"), 35);
            route (state, srcMacro + 2, s (2, "level"), 30);
        });
}

} // namespace stsynth::presets
