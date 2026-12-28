#include "Kit.h"

/*  Sounds that move by themselves. Clips are written for a key at C2 to C3 (what is played goes along with the key); their notes are
    semitones above it. */

namespace stsynth::presets
{

static juce::String x (Fx effect, const char* p) { return ids::fx (effect, p); }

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
    // a night drive: one finger, two octaves up, accents that fall three-three-two
    manager.addFactoryPreset ("Coast Road", "Sequences", List {
        { ids::arp ("on"), 1 }, { ids::arp ("mode"), is (ArpMode::up) }, { ids::arp ("oct"), 2 }, { ids::arp ("gate"), 70 }, { ids::chord ("one"), 1 }, { ids::key, 9 }, { ids::scale, 1 }, { ids::chord ("size"), 0 }, { ids::chord ("spread"), 0 },
        { s (0, "pos"), 66 }, { s (0, "unison"), 3 }, { s (0, "detune"), 14 }, { s (0, "blend"), 55 }, { s (0, "level"), 80 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "pos"), 34 }, { s (1, "fine"), -6 }, { s (1, "level"), 66 },
        { f (0, "type"), is (FilterType::ladder) }, { f (0, "cutoff"), 150 }, { f (0, "reso"), 34 }, { f (0, "drive"), 20 }, { f (0, "keys"), 45 },
        { e (0, "a"), 1 }, { e (0, "d"), 260 }, { e (0, "s"), 35 }, { e (0, "r"), 110 },
        { e (1, "a"), 1 }, { e (1, "d"), 150 }, { e (1, "s"), 0 }, { e (1, "r"), 120 },
        { l (0, "div"), div ("1/2") }, { l (0, "mode"), is (LfoMode::free) }, { l (0, "voice"), 0 },
        { l (1, "shape"), is (LfoShape::triangle) }, { l (1, "div"), div ("8 bars") }, { l (1, "mode"), is (LfoMode::free) }, { l (1, "voice"), 0 },
        { x (Fx::chorus, "on"), 1 }, { x (Fx::chorus, "rate"), 0.45f }, { x (Fx::chorus, "mix"), 0 },
        { x (Fx::drive, "on"), 1 }, { x (Fx::drive, "type"), is (DriveType::soft) }, { x (Fx::drive, "amount"), 0 },
        { x (Fx::delay, "on"), 1 }, { x (Fx::delay, "div"), div ("1/8 D") }, { x (Fx::delay, "feedback"), 42 }, { x (Fx::delay, "width"), 85 }, { x (Fx::delay, "mix"), 0 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), 2 }, { x (Fx::reverb, "decay"), 1.8f }, { x (Fx::reverb, "mix"), 0 },
        { ids::macro (0), 45 }, { ids::macro (1), 40 }, { ids::macro (2), 40 }, { ids::macro (3), 20 }, { ids::macro (4), 40 }, { ids::macro (5), 30 },
        { ids::voice ("voices"), 6 }, { ids::voice ("drift"), 14 }, { ids::voice ("vel"), 40 }, { x (Fx::width, "on"), 1 }, { x (Fx::width, "width"), 100 }, { x (Fx::width, "mono"), 140 }, { ids::outGain, -4 } },
        [] (State& state)
        {
            content (state, 0, "Basic Shapes", nullptr, nullptr);
            content (state, 1, "Pulse Width", nullptr, nullptr);
            // over eight sixteenths: the first, the fourth and the seventh stand out
            shape (state, 0, { { 0, 1, 0 }, { 0.1f, 1, 0 }, { 0.12f, 0.2f, 0 }, { 0.372f, 0.2f, 0 }, { 0.375f, 1, 0 }, { 0.48f, 1, 0 }, { 0.5f, 0.2f, 0 }, { 0.747f, 0.2f, 0 }, { 0.75f, 0.9f, 0 }, { 0.86f, 0.9f, 0 }, { 0.875f, 0.2f, 0 }, { 0.998f, 0.2f, 0 }, { 1, 1, 0 } });
            macros (state, { "Open", "Length", "Wide", "Grit", "Echo", "Space" });
            route (state, srcEnv + 1, f (0, "cutoff"), 26);
            route (state, srcLfo + 0, f (0, "cutoff"), 14);
            route (state, srcLfo + 0, s (0, "level"), 10);
            route (state, srcLfo + 1, f (0, "cutoff"), 10, true);
            route (state, srcVelocity, f (0, "cutoff"), 10);
            route (state, srcMacro + 0, f (0, "cutoff"), 45);
            route (state, srcMacro + 1, e (0, "d"), 30);
            route (state, srcMacro + 1, e (0, "r"), 28);
            route (state, srcMacro + 1, e (1, "d"), 28);
            route (state, srcMacro + 1, ids::outGain, -4);
            route (state, srcMacro + 2, x (Fx::chorus, "mix"), 60);
            route (state, srcMacro + 2, s (0, "detune"), 22);
            route (state, srcMacro + 3, x (Fx::drive, "amount"), 60);
            route (state, srcMacro + 4, x (Fx::delay, "mix"), 48);
            route (state, srcMacro + 5, x (Fx::reverb, "mix"), 50);
            route (state, srcWheel, f (0, "cutoff"), 25);
        });

    // a silver box with a temper: slides where the notes hold on, accents where the key of the step is hit hard
    manager.addFactoryPreset ("Acid Ferry", "Sequences", List {
        { ids::clipOn, 1 }, { ids::voice ("mode"), 1 }, { ids::voice ("legato"), 1 }, { ids::voice ("glide"), 62 },
        { s (0, "oct"), -1 }, { s (0, "pos"), 66 }, { s (0, "random"), 0 }, { s (0, "level"), 86 },
        { f (0, "type"), is (FilterType::acid) }, { f (0, "cutoff"), 105 }, { f (0, "reso"), 40 }, { f (0, "drive"), 25 }, { f (0, "keys"), 25 },
        { e (0, "a"), 1 }, { e (0, "d"), 900 }, { e (0, "s"), 40 }, { e (0, "r"), 25 },
        { e (1, "a"), 1 }, { e (1, "d"), 90 }, { e (1, "s"), 0 }, { e (1, "r"), 90 },
        { l (0, "shape"), is (LfoShape::sine) }, { l (0, "div"), div ("8 bars") }, { l (0, "mode"), is (LfoMode::free) }, { l (0, "voice"), 0 },
        { x (Fx::drive, "on"), 1 }, { x (Fx::drive, "type"), is (DriveType::diode) }, { x (Fx::drive, "amount"), 5 },
        { x (Fx::delay, "on"), 1 }, { x (Fx::delay, "div"), div ("1/8 D") }, { x (Fx::delay, "feedback"), 35 }, { x (Fx::delay, "tone"), 35 }, { x (Fx::delay, "mix"), 0 },
        { ids::macro (0), 55 }, { ids::macro (1), 60 }, { ids::macro (2), 40 }, { ids::macro (3), 40 }, { ids::macro (4), 0 }, { ids::macro (5), 20 },
        { ids::voice ("drift"), 4 }, { ids::voice ("vel"), 45 }, { ids::outGain, 3 } },
        [] (State& state)
        {
            content (state, 0, "Basic Shapes", nullptr, nullptr);
            macros (state, { "Open", "Squelch", "Decay", "Grit", "Shape", "Echo" });
            steps (state, 0, 1, "1/16", 0.55f, "0! . 0 12~ | 0 . 3~ 5 | 0! 0? . 10~ | 12 . -2~ 0?");
            steps (state, 1, 1, "1/16", 0.55f, "0! 0 . 0? | 12!~ 0 . 3 | . 0 7~ 6~ | 5 3~ 0 .");
            steps (state, 2, 2, "1/16", 0.55f, "0 . . 0~ | 12 . 0 . | 0! . 1~ 0 | . -5 . -2~ | 0 . . 0~ | 12! . 15~ 12 | 10~ 7 . 3~ | 1 . 0 .");
            steps (state, 3, 2, "1/16", 0.5f, "0! 0? 12 0? | 0! 0? 3~ 0 | 0! 0? 12 0? | 10~ 12~ 7 3 | 0! 0? 12 0? | 0! 0? 3~ 5~ | 6! 5? 3 0? | 12!~ 24~ 12 -2~");
            route (state, srcEnv + 1, f (0, "cutoff"), 32);
            route (state, srcLfo + 0, f (0, "cutoff"), 7, true);
            route (state, srcVelocity, f (0, "cutoff"), 17);
            route (state, srcVelocity, f (0, "reso"), 12);
            route (state, srcMacro + 0, f (0, "cutoff"), 32);
            route (state, srcMacro + 1, f (0, "reso"), 52);
            route (state, srcMacro + 2, e (1, "d"), 45);
            route (state, srcMacro + 3, x (Fx::drive, "amount"), 75);
            route (state, srcMacro + 4, s (0, "pos"), 34);
            route (state, srcMacro + 5, x (Fx::delay, "mix"), 45);
            route (state, srcWheel, f (0, "reso"), 30);
            route (state, srcWheel, e (1, "d"), 25);
        });

    // eight steps for an hour: the filter does the travelling
    manager.addFactoryPreset ("Long Motorway", "Sequences", List {
        { ids::clipOn, 1 },
        { s (0, "pos"), 74 }, { s (0, "random"), 0 }, { s (0, "level"), 80 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "oct"), -1 }, { s (1, "pos"), 24 }, { s (1, "random"), 0 }, { s (1, "level"), 0 },
        { f (0, "type"), is (FilterType::ladder) }, { f (0, "cutoff"), 130 }, { f (0, "reso"), 42 }, { f (0, "drive"), 12 }, { f (0, "keys"), 50 },
        { e (0, "a"), 1 }, { e (0, "d"), 210 }, { e (0, "s"), 12 }, { e (0, "r"), 90 },
        { e (1, "a"), 1 }, { e (1, "d"), 65 }, { e (1, "s"), 0 }, { e (1, "r"), 70 },
        { l (0, "shape"), is (LfoShape::sine) }, { l (0, "div"), div ("4 bars") }, { l (0, "mode"), is (LfoMode::free) }, { l (0, "voice"), 0 },
        { x (Fx::phaser, "on"), 1 }, { x (Fx::phaser, "rate"), 0.07f }, { x (Fx::phaser, "depth"), 75 }, { x (Fx::phaser, "feedback"), 40 }, { x (Fx::phaser, "mix"), 0 },
        { x (Fx::delay, "on"), 1 }, { x (Fx::delay, "div"), div ("1/8 D") }, { x (Fx::delay, "feedback"), 48 }, { x (Fx::delay, "tone"), -15 }, { x (Fx::delay, "width"), 100 }, { x (Fx::delay, "mix"), 0 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), 2 }, { x (Fx::reverb, "decay"), 2.6f }, { x (Fx::reverb, "mix"), 0 },
        { ids::macro (0), 45 }, { ids::macro (1), 40 }, { ids::macro (2), 55 }, { ids::macro (3), 40 }, { ids::macro (4), 55 }, { ids::macro (5), 25 },
        { x (Fx::comp, "on"), 1 }, { x (Fx::comp, "amount"), 72 }, { x (Fx::comp, "attack"), 0.3f }, { x (Fx::comp, "release"), 80 },
        { ids::voice ("voices"), 6 }, { ids::voice ("drift"), 16 }, { ids::voice ("vel"), 50 }, { x (Fx::width, "on"), 1 }, { x (Fx::width, "width"), 100 }, { x (Fx::width, "mono"), 140 }, { ids::outGain, 1 } },
        [] (State& state)
        {
            content (state, 0, "Velvet Saw", nullptr, nullptr);
            content (state, 1, "Pulse Width", nullptr, nullptr);
            macros (state, { "Open", "Length", "Deep", "Phase", "Echo", "Space" });
            steps (state, 0, 1, "1/16", 0.6f, "0! 7? 12 0 | 3 7? 10 12 | 0! 7? 12 0 | 3 15 10? 7");
            steps (state, 1, 2, "1/16", 0.6f, "0! 0? 12 7 | 0 0? 15 12 | 0! 0? 12 7 | 0 10 7? 3 | -4! -4? 8 3 | -4 -4? 12 8 | -2! -2? 10 5 | -2 5 7? 10");
            steps (state, 2, 2, "1/16", 0.6f, "0! 7? 12 0 | 7? 12 0 7? | 15! 0 7? 12 | 0 7? 10 0! | 7? 12 0 7? | 12 0 7? 15! | 0 7? 12 0 | 7? 10 12 14?");
            steps (state, 3, 4, "1/16", 0.6f, "0! 12? 7 0 | 3 12? 7 3 | 0! 12? 7 0 | 3 15 12? 7 | -4! 8? 3 -4 | 0 8? 3 0 | -4! 8? 3 -4 | 0 12 8? 3"
                                              " | -7! 5? 0 -7 | -4 5? 0 -4 | -7! 5? 0 -7 | -4 8 5? 0 | -5! 7? 2 -5 | -2 7? 2 -2 | -5! 7? 2 -5 | -2 10 11? 14");
            route (state, srcEnv + 1, f (0, "cutoff"), 28);
            route (state, srcLfo + 0, f (0, "cutoff"), 12, true);
            route (state, srcVelocity, f (0, "cutoff"), 14);
            route (state, srcMacro + 0, f (0, "cutoff"), 45);
            route (state, srcMacro + 1, e (0, "d"), 32);
            route (state, srcMacro + 1, e (1, "d"), 40);
            route (state, srcMacro + 1, e (0, "r"), 25);
            route (state, srcMacro + 1, ids::outGain, -5);
            route (state, srcMacro + 2, s (1, "level"), 88);
            route (state, srcMacro + 3, x (Fx::phaser, "mix"), 70);
            route (state, srcMacro + 4, x (Fx::delay, "mix"), 50);
            route (state, srcMacro + 5, x (Fx::reverb, "mix"), 55);
            route (state, srcWheel, f (0, "cutoff"), 25);
        });

    // small bells of bent sines that never land where the beat is
    manager.addFactoryPreset ("Bicycle Bells", "Sequences", List {
        { ids::clipOn, 1 },
        { s (0, "pos"), 0 }, { s (0, "random"), 0 }, { s (0, "w1t"), is (Warp::fmB) }, { s (0, "w1"), 4 }, { s (0, "level"), 84 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "oct"), 1 }, { s (1, "semi"), 10 }, { s (1, "random"), 0 }, { s (1, "level"), 0 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::wavetable) }, { s (2, "oct"), 1 }, { s (2, "pos"), 58 }, { s (2, "fine"), 4 }, { s (2, "route"), is (Route::filter1) }, { s (2, "level"), 0 },
        { f (0, "type"), is (FilterType::high12) }, { f (0, "cutoff"), 160 }, { f (0, "reso"), 4 },
        { e (0, "a"), 0 }, { e (0, "d"), 330 }, { e (0, "s"), 0 }, { e (0, "r"), 220 }, { e (0, "dc"), -60 },
        { e (1, "a"), 0 }, { e (1, "d"), 110 }, { e (1, "s"), 0 }, { e (1, "r"), 200 }, { e (1, "dc"), -60 },
        { x (Fx::delay, "on"), 1 }, { x (Fx::delay, "div"), div ("1/8 D") }, { x (Fx::delay, "feedback"), 52 }, { x (Fx::delay, "tone"), 15 }, { x (Fx::delay, "width"), 100 }, { x (Fx::delay, "mix"), 0 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), 3 }, { x (Fx::reverb, "decay"), 3.2f }, { x (Fx::reverb, "tone"), 15 }, { x (Fx::reverb, "mix"), 0 },
        { ids::macro (0), 40 }, { ids::macro (1), 45 }, { ids::macro (2), 35 }, { ids::macro (3), 50 }, { ids::macro (4), 40 },
        { x (Fx::comp, "on"), 1 }, { x (Fx::comp, "amount"), 40 }, { x (Fx::comp, "attack"), 0.4f }, { x (Fx::comp, "release"), 80 },
        { ids::voice ("voices"), 10 }, { ids::voice ("drift"), 6 }, { ids::voice ("spread"), 45 }, { ids::voice ("vel"), 65 }, { ids::outGain, 0.5f } },
        [] (State& state)
        {
            for (int k : { 0, 1 }) content (state, k, "Basic Shapes", nullptr, nullptr);
            content (state, 2, "Tower Glass", nullptr, nullptr);
            macros (state, { "Glass", "Ring", "Halo", "Echo", "Space" });
            steps (state, 0, 2, "1/16", 0.9f, "12! . . 19 | . . 22 . | . 15 . . | 24? . 19 . | 12 . . 17 | . . 22! . | . 27 . . | 24 . 22? .");
            steps (state, 1, 2, "1/16", 0.9f, "12! 19? . 24 | . 15 22? . | 27 . 12! 19? | . 24 . 17 | 22? . 29 . | 12! 19? . 24 | . 15 22? . | 27 . 31? 34?");
            steps (state, 2, 2, "1/16", 0.9f, "12,19! . . . | 27 . 24? . | . . 22 . | 19? . . 15 | 8,15! . . . | 24 . 22? . | . 19 . . | 17? . 22 .");
            steps (state, 3, 2, "1/8 T", 0.9f, "12! 19 24? | 27 24? 19 | 22! 19? 15 | 24 . 31? | 10! 17 22? | 26 22? 17 | 19! 15? 12 | 27 . 34?");
            route (state, srcEnv + 1, s (0, "w1"), 24);
            route (state, srcVelocity, s (0, "w1"), 12);
            route (state, srcMacro + 0, s (0, "w1"), 42);
            route (state, srcMacro + 1, e (0, "d"), 32);
            route (state, srcMacro + 1, ids::outGain, -6);
            route (state, srcMacro + 1, e (0, "r"), 38);
            route (state, srcMacro + 1, e (1, "d"), 34);
            route (state, srcMacro + 2, s (2, "level"), 82);
            route (state, srcMacro + 3, x (Fx::delay, "mix"), 50);
            route (state, srcMacro + 4, x (Fx::reverb, "mix"), 60);
            route (state, srcWheel, s (0, "w1"), 25);
            route (state, srcRandom, s (2, "pan"), 40, true);
        });

    // the line that runs between the kicks: tight, dry, in the middle
    manager.addFactoryPreset ("Night Freight", "Sequences", List {
        { ids::clipOn, 1 }, { ids::voice ("mode"), 1 },
        { s (0, "oct"), -1 }, { s (0, "pos"), 66 }, { s (0, "random"), 0 }, { s (0, "level"), 88 },
        { ids::sub ("on"), 1 }, { ids::sub ("level"), 30 },
        { f (0, "type"), is (FilterType::ladder) }, { f (0, "cutoff"), 110 }, { f (0, "reso"), 12 }, { f (0, "drive"), 30 }, { f (0, "keys"), 60 },
        { e (0, "a"), 1 }, { e (0, "d"), 190 }, { e (0, "s"), 0 }, { e (0, "r"), 25 }, { e (0, "dc"), -25 },
        { e (1, "a"), 0 }, { e (1, "d"), 34 }, { e (1, "s"), 0 }, { e (1, "r"), 40 },
        { x (Fx::drive, "on"), 1 }, { x (Fx::drive, "type"), is (DriveType::diode) }, { x (Fx::drive, "amount"), 5 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), 3 }, { x (Fx::reverb, "decay"), 1.2f }, { x (Fx::reverb, "tone"), -75 }, { x (Fx::reverb, "mix"), 0 },
        { x (Fx::width, "on"), 1 }, { x (Fx::width, "width"), 100 }, { x (Fx::width, "mono"), 190 },
        { ids::macro (0), 50 }, { ids::macro (1), 35 }, { ids::macro (2), 50 }, { ids::macro (3), 35 }, { ids::macro (4), 30 }, { ids::macro (5), 15 },
        { ids::voice ("drift"), 0 }, { ids::voice ("vel"), 50 }, { ids::outGain, 1.5f } },
        [] (State& state)
        {
            content (state, 0, "Basic Shapes", nullptr, nullptr);
            macros (state, { "Open", "Pluck", "Sub", "Grit", "Bite", "Rumble" });
            steps (state, 0, 1, "1/16", 0.75f, ". 0 0? 0! | . 0 0? 0! | . 0 0? 0! | . 0 0? 0!");
            steps (state, 1, 1, "1/16", 0.75f, ". 0! 0? . | 0 . 0! 12? | . 0! 0? . | 0 0? 3! 0?");
            steps (state, 2, 1, "1/16", 0.75f, "0! 0? 12 0? | 0! 0? 12 . | 0! 0? 12 0? | 0! 12? 10 12?");
            steps (state, 3, 2, "1/16", 0.75f, ". 0 0? 0! | . 0 0? 0! | . 0 0? 0! | . 3 3? 5! | . 0 0? 0! | . 0 0? 0! | . -2 -2? -2! | . -5 -4? -2!");
            route (state, srcEnv + 1, f (0, "cutoff"), 50);
            route (state, srcVelocity, f (0, "cutoff"), 12);
            route (state, srcMacro + 0, f (0, "cutoff"), 45);
            route (state, srcMacro + 1, e (1, "d"), 40);
            route (state, srcMacro + 2, ids::sub ("level"), 60);
            route (state, srcMacro + 3, x (Fx::drive, "amount"), 70);
            route (state, srcMacro + 4, f (0, "reso"), 72);
            route (state, srcMacro + 5, x (Fx::reverb, "mix"), 55);
            route (state, srcWheel, f (0, "cutoff"), 25);
            route (state, srcMacro + 4, f (0, "drive"), 35);
            route (state, srcWheel, f (0, "reso"), 30);
        });

    // a whole tune from one key: the clip brings the chords, the arpeggiator runs through them faster than fingers can
    manager.addFactoryPreset ("Chip Parade", "Sequences", List {
        { ids::clipOn, 1 }, { ids::arp ("on"), 1 }, { ids::arp ("div"), div ("1/32") }, { ids::arp ("gate"), 96 }, { ids::chord ("one"), 1 }, { ids::key, 0 }, { ids::scale, 0 }, { ids::chord ("size"), 0 }, { ids::chord ("spread"), 0 }, { ids::chord ("double"), 1 },
        { s (0, "oct"), 1 }, { s (0, "pos"), 0 }, { s (0, "random"), 0 }, { s (0, "level"), 72 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "pos"), 0 }, { s (1, "random"), 0 }, { s (1, "level"), 0 },
        { f (0, "on"), 0 },
        { e (0, "a"), 0 }, { e (0, "d"), 60 }, { e (0, "s"), 72 }, { e (0, "r"), 8 },
        { l (0, "div"), div ("1/2") }, { l (0, "mode"), is (LfoMode::free) }, { l (0, "voice"), 0 },
        { x (Fx::drive, "on"), 1 }, { x (Fx::drive, "type"), is (DriveType::crush) }, { x (Fx::drive, "amount"), 0 },
        { x (Fx::delay, "on"), 1 }, { x (Fx::delay, "div"), div ("1/8") }, { x (Fx::delay, "feedback"), 30 }, { x (Fx::delay, "width"), 70 }, { x (Fx::delay, "mix"), 0 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), 0 }, { x (Fx::reverb, "decay"), 0.7f }, { x (Fx::reverb, "size"), 35 }, { x (Fx::reverb, "mix"), 0 },
        { ids::macro (0), 30 }, { ids::macro (1), 45 }, { ids::macro (2), 30 }, { ids::macro (3), 30 }, { ids::macro (4), 15 },
        { ids::voice ("voices"), 4 }, { ids::voice ("drift"), 0 }, { ids::voice ("vel"), 55 }, { ids::outGain, 0 } },
        [] (State& state)
        {
            for (int k : { 0, 1 }) content (state, k, "Chip Steps", nullptr, nullptr);
            // the pulse changes its width with every beat
            shape (state, 0, { { 0, 0, 0 }, { 0.499f, 0, 0 }, { 0.5f, 1, 0 }, { 0.999f, 1, 0 }, { 1, 0, 0 } });
            macros (state, { "Shape", "Thick", "Crush", "Echo", "Space" });
            steps (state, 0, 4, "1/2", 1.0f, "0! 0 | -5 -5 | -3! -3 | 5 7");
            steps (state, 1, 4, "1/4", 0.95f, "0! 0? 4 0? | 5! 5? 9 5? | -3! -3? 0 -3? | -5! -5? 2 7");
            steps (state, 2, 2, "1/8", 0.9f, "0! . 0 7 | . 7 4 . | -3! . -3 5 | . 5 7 .");
            steps (state, 3, 4, "1/8", 0.95f, "0! - 4 - 7! - 4 - | 5! - 9 - 12! - 9 - | -3! - 0 - 4! - 0 - | 7! - 5 - 4! - 2 -");
            route (state, srcLfo + 0, s (0, "pos"), 14);
            route (state, srcMacro + 0, s (0, "pos"), 84);
            route (state, srcMacro + 1, s (1, "level"), 88);
            route (state, srcMacro + 2, x (Fx::drive, "amount"), 88);
            route (state, srcMacro + 2, x (Fx::drive, "tone"), 25);
            route (state, srcMacro + 3, x (Fx::delay, "mix"), 48);
            route (state, srcMacro + 4, x (Fx::reverb, "mix"), 50);
            route (state, srcWheel, s (0, "pos"), 30);
        });

    // metal tongues on a wooden box, two hands that answer each other
    manager.addFactoryPreset ("Wooden Clocks", "Sequences", List {
        { ids::clipOn, 1 },
        { s (0, "type"), is (SourceType::sample) }, { s (0, "w1t"), is (Warp::drive) }, { s (0, "level"), 84 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "route"), is (Route::filter2) }, { s (1, "oct"), 2 }, { s (1, "pos"), 12 }, { s (1, "random"), 0 }, { s (1, "level"), 0 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 420 }, { f (0, "reso"), 5 }, { f (0, "keys"), 40 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low24) }, { f (1, "cutoff"), 220 }, { f (1, "reso"), 6 }, { f (1, "keys"), 70 },
        { e (0, "a"), 0 }, { e (0, "d"), 240 }, { e (0, "s"), 0 }, { e (0, "r"), 180 },
        { e (1, "a"), 0 }, { e (1, "d"), 110 }, { e (1, "s"), 0 }, { e (1, "r"), 90 },
        { x (Fx::comp, "on"), 1 }, { x (Fx::comp, "amount"), 30 }, { x (Fx::comp, "attack"), 0.5f }, { x (Fx::delay, "on"), 1 }, { x (Fx::delay, "div"), div ("1/8 D") }, { x (Fx::delay, "feedback"), 34 }, { x (Fx::delay, "tone"), -20 }, { x (Fx::delay, "mix"), 0 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), 0 }, { x (Fx::reverb, "decay"), 1.1f }, { x (Fx::reverb, "mix"), 0 },
        { ids::macro (0), 60 }, { ids::macro (1), 50 }, { ids::macro (2), 45 }, { ids::macro (3), 15 }, { ids::macro (4), 25 }, { ids::macro (5), 40 },
        { ids::voice ("voices"), 12 }, { ids::voice ("drift"), 6 }, { ids::voice ("spread"), 40 }, { ids::voice ("vel"), 70 }, { ids::voice ("quality"), 0 }, { x (Fx::width, "on"), 1 }, { x (Fx::width, "width"), 100 }, { x (Fx::width, "mono"), 140 }, { ids::outGain, -0.5f } },
        [] (State& state)
        {
            content (state, 0, nullptr, nullptr, "Thumb Piano");
            content (state, 1, "Basic Shapes", nullptr, nullptr);
            macros (state, { "Bright", "Wood", "Ring", "Buzz", "Echo", "Space" });
            steps (state, 0, 2, "1/16", 0.9f, "0,24! . 19 . | 7 22? 24 . | . 19 0 . | 22 . 7 17? | 0,24! . 19 . | 7 22? 27 . | . 24 5 . | 22 19? 10 .");
            steps (state, 1, 2, "1/16", 0.9f, "0! 12? 19 12? | 15 12? 0 19 | 12? 17 12? 7! | 12? 19 12? 15 | -4! 12? 19 12? | 15 12? -4 20 | 12? 17 12? -2! | 14? 17 14? 22");
            steps (state, 2, 1, "1/8 T", 0.9f, "0,19! 24? 12 | 7,22 19? 12 | 0,24! 19? 15 | 10,17 22? 12");
            steps (state, 3, 4, "1/8", 0.9f, "0,12! 19 24? 7,22 | 19? 27 0,24 19? | -4,12! 19 24? 3,20 | 19? 27 -4,24 19? | -7,12! 17 24? 0,20 | 17? 29 -7,24 20? | -5,14! 19 22? 2,19 | 17? 26 -5,22 -2,14");
            route (state, srcEnv + 1, f (1, "cutoff"), 45);
            route (state, srcVelocity, f (0, "cutoff"), 14);
            route (state, srcMacro + 0, f (0, "cutoff"), 48);
            route (state, srcMacro + 1, s (1, "level"), 92);
            route (state, srcMacro + 2, e (0, "d"), 42);
            route (state, srcMacro + 2, e (0, "r"), 35);
            route (state, srcMacro + 3, s (0, "w1"), 85);
            route (state, srcMacro + 4, x (Fx::delay, "mix"), 46);
            route (state, srcMacro + 5, x (Fx::reverb, "mix"), 50);
            route (state, srcWheel, s (0, "w1"), 55);
            route (state, srcWheel, s (1, "level"), 25);
        });

    // chords on the off-beat: a felt piano and a saw in unison, cut short
    manager.addFactoryPreset ("Relay Stabs", "Sequences", List {
        { ids::clipOn, 1 }, { ids::chord ("one"), 1 }, { ids::key, 4 }, { ids::scale, 1 }, { ids::chord ("size"), 2 }, { ids::chord ("spread"), 25 }, { ids::strum ("time"), 9 },
        { s (0, "pos"), 48 }, { s (0, "unison"), 4 }, { s (0, "detune"), 24 }, { s (0, "level"), 70 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::sample) }, { s (1, "route"), is (Route::filter2) }, { s (1, "level"), 0 },
        { f (0, "type"), is (FilterType::low24) }, { f (0, "cutoff"), 190 }, { f (0, "reso"), 18 }, { f (0, "drive"), 15 }, { f (0, "keys"), 25 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::peak) }, { f (1, "cutoff"), 2600 }, { f (1, "reso"), 30 },
        { e (0, "a"), 1 }, { e (0, "d"), 170 }, { e (0, "s"), 0 }, { e (0, "r"), 90 },
        { e (1, "a"), 1 }, { e (1, "d"), 150 }, { e (1, "s"), 0 }, { e (1, "r"), 100 },
        { x (Fx::drive, "on"), 1 }, { x (Fx::drive, "type"), is (DriveType::tape) }, { x (Fx::drive, "amount"), 12 },
        { x (Fx::comp, "on"), 1 }, { x (Fx::comp, "amount"), 45 }, { x (Fx::comp, "attack"), 2 },
        { x (Fx::chorus, "on"), 1 }, { x (Fx::chorus, "mix"), 0 }, { x (Fx::chorus, "rate"), 0.6f },
        { x (Fx::delay, "on"), 1 }, { x (Fx::delay, "div"), div ("1/8 D") }, { x (Fx::delay, "feedback"), 30 }, { x (Fx::delay, "tone"), 20 }, { x (Fx::delay, "mix"), 0 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), 2 }, { x (Fx::reverb, "decay"), 1.3f }, { x (Fx::reverb, "tone"), 15 }, { x (Fx::reverb, "mix"), 0 },
        { ids::macro (0), 65 }, { ids::macro (1), 60 }, { ids::macro (2), 45 }, { ids::macro (3), 35 }, { ids::macro (4), 20 }, { ids::macro (5), 35 },
        { ids::voice ("voices"), 12 }, { ids::voice ("drift"), 10 }, { ids::voice ("vel"), 55 }, { ids::voice ("quality"), 0 }, { x (Fx::width, "on"), 1 }, { x (Fx::width, "width"), 100 }, { x (Fx::width, "mono"), 140 }, { ids::outGain, 0 } },
        [] (State& state)
        {
            content (state, 0, "Night Saws", nullptr, nullptr);
            content (state, 1, nullptr, nullptr, "Felt Room");
            macros (state, { "Open", "Keys", "Length", "Wide", "Echo", "Space" });
            steps (state, 0, 1, "1/16", 0.8f, ". . 0! . | . . 0 . | . . 0! . | . . 0 0?");
            steps (state, 1, 1, "1/16", 0.8f, "0! . . 0? | . . 0! . | . 0 . . | 0? . 2 .");
            steps (state, 2, 2, "1/16", 0.8f, "0! . . 0 | . . 2 . | . . 2! . | . 4 . . | 0! . . 0 | . . -1 . | . -5! . . | -5? . -3 .");
            steps (state, 3, 4, "1/8", 0.7f, "0! . . 0 | . 0? . . | 4! . . 4 | . 4? . 5 | 7! . . 7 | . 7? . . | 2! . . 2 | . 2 . -1");
            route (state, srcEnv + 1, f (0, "cutoff"), 28);
            route (state, srcVelocity, f (0, "cutoff"), 12);
            route (state, srcMacro + 0, f (0, "cutoff"), 40);
            route (state, srcMacro + 1, s (1, "level"), 96);
            route (state, srcMacro + 2, e (0, "d"), 40);
            route (state, srcMacro + 2, e (1, "d"), 30);
            route (state, srcMacro + 2, e (0, "r"), 25);
            route (state, srcMacro + 3, s (0, "detune"), 32);
            route (state, srcMacro + 3, x (Fx::chorus, "mix"), 60);
            route (state, srcMacro + 4, x (Fx::delay, "mix"), 46);
            route (state, srcMacro + 5, x (Fx::reverb, "mix"), 50);
            route (state, srcWheel, e (0, "d"), 25);
            route (state, srcWheel, e (1, "d"), 30);
        });

    // no step like the one before: every note throws its own place, colour and length
    manager.addFactoryPreset ("Loose Wires", "Sequences", List {
        { ids::arp ("on"), 1 }, { ids::arp ("mode"), is (ArpMode::random) }, { ids::arp ("oct"), 3 }, { ids::arp ("gate"), 45 }, { ids::arp ("swing"), 18 }, { ids::chord ("one"), 1 }, { ids::key, 2 }, { ids::scale, 9 }, { ids::chord ("size"), 2 }, { ids::chord ("spread"), 0 },
        { s (0, "pos"), 30 }, { s (0, "random"), 0 }, { s (0, "level"), 76 }, { s (0, "w1t"), is (Warp::squeeze) }, { s (0, "w1"), 20 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::granular) }, { s (1, "pos"), 50 }, { s (1, "size"), 26 }, { s (1, "spray"), 80 }, { s (1, "grains"), 4 }, { s (1, "level"), 12 },
        { f (0, "type"), is (FilterType::low24) }, { f (0, "cutoff"), 200 }, { f (0, "reso"), 34 }, { f (0, "keys"), 40 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::combPlus) }, { f (1, "cutoff"), 420 }, { f (1, "reso"), 62 }, { f (1, "mix"), 0 }, { f (1, "from"), 1 },
        { e (0, "a"), 0 }, { e (0, "d"), 170 }, { e (0, "s"), 0 }, { e (0, "r"), 120 },
        { l (0, "shape"), is (LfoShape::steps) }, { l (0, "div"), div ("1/2") }, { l (0, "mode"), is (LfoMode::free) }, { l (0, "voice"), 0 },
        { x (Fx::drive, "on"), 1 }, { x (Fx::drive, "type"), is (DriveType::crush) }, { x (Fx::drive, "amount"), 0 },
        { x (Fx::comp, "on"), 1 }, { x (Fx::comp, "amount"), 65 }, { x (Fx::comp, "attack"), 0.4f }, { x (Fx::comp, "release"), 60 }, { x (Fx::delay, "on"), 1 }, { x (Fx::delay, "div"), div ("1/16 D") }, { x (Fx::delay, "feedback"), 50 }, { x (Fx::delay, "tone"), 20 }, { x (Fx::delay, "width"), 100 }, { x (Fx::delay, "mix"), 0 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), 6 }, { x (Fx::reverb, "decay"), 1.2f }, { x (Fx::reverb, "tone"), 20 }, { x (Fx::reverb, "mix"), 0 },
        { ids::macro (0), 55 }, { ids::macro (1), 55 }, { ids::macro (2), 45 }, { ids::macro (3), 25 }, { ids::macro (4), 40 }, { ids::macro (5), 30 },
        { ids::voice ("voices"), 8 }, { ids::voice ("drift"), 15 }, { ids::voice ("spread"), 60 }, { ids::voice ("vel"), 40 }, { x (Fx::width, "on"), 1 }, { x (Fx::width, "width"), 100 }, { x (Fx::width, "mono"), 140 }, { ids::outGain, 3 } },
        [] (State& state)
        {
            content (state, 0, "Struck Wire", nullptr, nullptr);
            content (state, 1, nullptr, nullptr, "Rain Glass");
            macros (state, { "Open", "Wire", "Drops", "Crush", "Echo", "Space" });
            route (state, srcRandom, s (0, "pos"), 30, true);
            route (state, srcRandom, s (0, "pan"), 34, true);
            route (state, srcRandom, e (0, "d"), 16, true);
            route (state, srcRandom, s (1, "pos"), 45, true);
            route (state, srcLfo + 0, f (0, "cutoff"), 14, true);
            route (state, srcLfo + 0, f (1, "cutoff"), 16, true);
            route (state, srcVelocity, f (0, "cutoff"), 10);
            route (state, srcMacro + 0, f (0, "cutoff"), 45);
            route (state, srcMacro + 1, f (1, "mix"), 100);
            route (state, srcMacro + 2, s (1, "level"), 73);
            route (state, srcMacro + 3, x (Fx::drive, "amount"), 85);
            route (state, srcMacro + 4, x (Fx::delay, "mix"), 50);
            route (state, srcMacro + 5, x (Fx::reverb, "mix"), 52);
            route (state, srcWheel, f (1, "reso"), 32);
            route (state, srcWheel, s (0, "w1"), 40);
            route (state, srcWheel, f (0, "cutoff"), 15);
            route (state, srcWheel, ids::outGain, -2);
        });

    // low strings struck with the wood and something large behind them that keeps count
    manager.addFactoryPreset ("Marching Bows", "Sequences", List {
        { ids::clipOn, 1 },
        { s (0, "oct"), -1 }, { s (0, "pos"), 8 }, { s (0, "random"), 0 }, { s (0, "level"), 80 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::sample) }, { s (1, "route"), is (Route::filter2) }, { s (1, "pos"), 9 }, { s (1, "level"), 0 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::wavetable) }, { s (2, "pos"), 45 }, { s (2, "unison"), 3 }, { s (2, "detune"), 20 }, { s (2, "level"), 58 },
        { f (0, "type"), is (FilterType::ladder) }, { f (0, "cutoff"), 110 }, { f (0, "reso"), 16 }, { f (0, "drive"), 30 }, { f (0, "keys"), 30 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::high12) }, { f (1, "cutoff"), 190 }, { f (1, "reso"), 8 },
        { e (0, "a"), 3 }, { e (0, "d"), 150 }, { e (0, "s"), 6 }, { e (0, "r"), 80 },
        { e (1, "a"), 2 }, { e (1, "d"), 110 }, { e (1, "s"), 0 }, { e (1, "r"), 90 },
        { x (Fx::drive, "on"), 1 }, { x (Fx::drive, "type"), is (DriveType::transformer) }, { x (Fx::drive, "amount"), 5 },
        { x (Fx::comp, "on"), 1 }, { x (Fx::comp, "amount"), 35 }, { x (Fx::comp, "attack"), 3 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), 3 }, { x (Fx::reverb, "decay"), 2.8f }, { x (Fx::reverb, "size"), 80 }, { x (Fx::reverb, "tone"), -20 }, { x (Fx::reverb, "mix"), 0 },
        { x (Fx::width, "on"), 1 }, { x (Fx::width, "width"), 110 }, { x (Fx::width, "mono"), 150 },
        { ids::macro (0), 45 }, { ids::macro (1), 60 }, { ids::macro (2), 35 }, { ids::macro (3), 35 }, { ids::macro (4), 30 }, { ids::macro (5), 40 },
        { ids::voice ("voices"), 8 }, { ids::voice ("drift"), 14 }, { ids::voice ("vel"), 80 }, { ids::outGain, 1.5f } },
        [] (State& state)
        {
            content (state, 0, "Low Growl", nullptr, nullptr);
            content (state, 1, nullptr, nullptr, "Tape Strings");
            content (state, 2, "Bowed Edge", nullptr, nullptr);
            macros (state, { "Open", "Bows", "Growl", "Length", "Grit", "Space" });
            steps (state, 0, 1, "1/16", 0.7f, "0,12! 0? 0? 0,12! | 0? 0? 0,12! 0? | 0? 0,12! 0? 0? | 0,12! 0? 0,12 0?");
            steps (state, 1, 2, "1/16", 0.7f, "0,12! 0? 0 7? | 0! 0? 8 7? | 0! 0? 0 7? | 3! 0? 2 0? | 0,12! 0? 0 7? | 0! 0? 8 7? | -4,8! -4? 3 -4? | -2,10! -2? 5 -2?");
            steps (state, 2, 1, "1/8 T", 0.7f, "0,12! 0? 7 | 0? 0 3? | 0,12! 0? 8 | 7? 3 2?");
            steps (state, 3, 4, "1/8", 0.7f, "0,12! 0 0? 0 | 0! 0? 1 0? | 0,12! 0 0? 0 | 3! 1? 0 -2? | -4,8! -4 -4? -4 | -4! -4? 3 2? | -5,7! -5 -5? -5 | -5! 7 8 11");
            route (state, srcEnv + 1, f (0, "cutoff"), 30);
            route (state, srcVelocity, f (0, "cutoff"), 22);
            route (state, srcMacro + 0, f (0, "cutoff"), 45);
            route (state, srcMacro + 1, s (1, "level"), 96);
            route (state, srcMacro + 2, s (0, "pos"), 80);
            route (state, srcMacro + 3, e (0, "d"), 34);
            route (state, srcMacro + 3, e (0, "r"), 26);
            route (state, srcMacro + 3, e (1, "d"), 28);
            route (state, srcMacro + 3, ids::outGain, -4);
            route (state, srcMacro + 4, x (Fx::drive, "amount"), 65);
            route (state, srcMacro + 5, x (Fx::reverb, "mix"), 55);
            route (state, srcWheel, f (0, "cutoff"), 25);
        });

    // lights that come and go over a field: up and down, slowly, each one ringing into the next
    manager.addFactoryPreset ("Firefly Hour", "Sequences", List {
        { ids::arp ("on"), 1 }, { ids::arp ("mode"), is (ArpMode::upDown) }, { ids::arp ("div"), div ("1/8") }, { ids::arp ("oct"), 2 }, { ids::arp ("gate"), 100 }, { ids::chord ("one"), 1 }, { ids::key, 7 }, { ids::scale, 0 }, { ids::chord ("size"), 2 }, { ids::chord ("spread"), 60 },
        { s (0, "type"), is (SourceType::spectral) }, { s (0, "pos"), 60 }, { s (0, "level"), 80 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::spectral) }, { s (1, "route"), is (Route::filter2) }, { s (1, "oct"), 1 }, { s (1, "pos"), 55 }, { s (1, "w1t"), is (Warp::smear) }, { s (1, "w1"), 20 }, { s (1, "level"), 0 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 300 }, { f (0, "reso"), 6 }, { f (0, "keys"), 50 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::high12) }, { f (1, "cutoff"), 900 }, { f (1, "reso"), 6 },
        { e (0, "a"), 4 }, { e (0, "d"), 800 }, { e (0, "s"), 0 }, { e (0, "r"), 600 },
        { e (1, "a"), 1 }, { e (1, "d"), 1100 }, { e (1, "s"), 0 }, { e (1, "r"), 900 },
        { x (Fx::chorus, "on"), 1 }, { x (Fx::chorus, "rate"), 0.2f }, { x (Fx::chorus, "delay"), 14 }, { x (Fx::chorus, "mix"), 22 },
        { x (Fx::delay, "on"), 1 }, { x (Fx::delay, "div"), div ("1/4 D") }, { x (Fx::delay, "feedback"), 55 }, { x (Fx::delay, "tone"), 10 }, { x (Fx::delay, "width"), 100 }, { x (Fx::delay, "mix"), 0 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), 7 }, { x (Fx::reverb, "decay"), 4.8f }, { x (Fx::reverb, "size"), 85 }, { x (Fx::reverb, "mix"), 0 },
        { ids::macro (0), 50 }, { ids::macro (1), 15 }, { ids::macro (2), 40 }, { ids::macro (3), 32 }, { ids::macro (4), 38 },
        { ids::voice ("voices"), 10 }, { ids::voice ("drift"), 15 }, { ids::voice ("vel"), 55 }, { ids::voice ("quality"), 0 }, { ids::outGain, -0.5f } },
        [] (State& state)
        {
            content (state, 0, nullptr, "Bell Meadow", nullptr);
            content (state, 1, nullptr, "Octave Lights", nullptr);
            macros (state, { "Glow", "Bloom", "Spark", "Echo", "Space" });
            route (state, srcEnv + 1, s (0, "pos"), -55);
            route (state, srcRandom, s (0, "pan"), 26, true);
            route (state, srcRandom, s (1, "pan"), -40, true);
            route (state, srcRandom, s (1, "pos"), 25, true);
            route (state, srcVelocity, f (0, "cutoff"), 10);
            route (state, srcMacro + 0, f (0, "cutoff"), 50);
            route (state, srcMacro + 1, e (0, "a"), 24);
            route (state, srcMacro + 2, s (1, "level"), 90);
            route (state, srcMacro + 3, x (Fx::delay, "mix"), 50);
            route (state, srcMacro + 4, x (Fx::reverb, "mix"), 65);
            route (state, srcWheel, s (1, "level"), 30);
        });

    // one voice, patched by hand: folds and a ring of metal around a pulse that will not divide by four
    manager.addFactoryPreset ("Rusted Orbit", "Sequences", List {
        { ids::clipOn, 1 }, { ids::voice ("mode"), 1 }, { ids::voice ("glide"), 18 },
        { s (0, "pos"), 5 }, { s (0, "random"), 0 }, { s (0, "w1t"), is (Warp::ringB) }, { s (0, "w1"), 0 }, { s (0, "level"), 82 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "oct"), 1 }, { s (1, "semi"), 6 }, { s (1, "random"), 0 }, { s (1, "level"), 0 },
        { f (0, "type"), is (FilterType::low24) }, { f (0, "cutoff"), 95 }, { f (0, "reso"), 38 }, { f (0, "drive"), 20 }, { f (0, "keys"), 40 },
        { e (0, "a"), 1 }, { e (0, "d"), 130 }, { e (0, "s"), 0 }, { e (0, "r"), 60 },
        { e (1, "a"), 0 }, { e (1, "d"), 90 }, { e (1, "s"), 0 }, { e (1, "r"), 60 },
        { l (0, "shape"), is (LfoShape::steps) }, { l (0, "div"), div ("1/2 D") }, { l (0, "mode"), is (LfoMode::free) }, { l (0, "voice"), 0 },
        { l (1, "shape"), is (LfoShape::steps) }, { l (1, "div"), div ("1 bar") }, { l (1, "mode"), is (LfoMode::free) }, { l (1, "voice"), 0 }, { l (1, "phase"), 120 },
        { x (Fx::delay, "on"), 1 }, { x (Fx::delay, "div"), div ("1/8 D") }, { x (Fx::delay, "feedback"), 46 }, { x (Fx::delay, "tone"), -10 }, { x (Fx::delay, "width"), 80 }, { x (Fx::delay, "mix"), 0 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), 5 }, { x (Fx::reverb, "decay"), 2.2f }, { x (Fx::reverb, "tone"), -10 }, { x (Fx::reverb, "mix"), 0 },
        { ids::macro (0), 55 }, { ids::macro (1), 45 }, { ids::macro (2), 45 }, { ids::macro (3), 40 }, { ids::macro (4), 35 }, { ids::macro (5), 30 },
        { x (Fx::comp, "on"), 1 }, { x (Fx::comp, "amount"), 55 }, { x (Fx::comp, "attack"), 0.3f }, { x (Fx::comp, "release"), 60 },
        { ids::voice ("drift"), 8 }, { ids::voice ("vel"), 60 }, { ids::outGain, 3.5f } },
        [] (State& state)
        {
            content (state, 0, "Paper Fold", nullptr, nullptr);
            content (state, 1, "Basic Shapes", nullptr, nullptr);
            macros (state, { "Open", "Fold", "Metal", "Length", "Echo", "Space" });
            steps (state, 0, 2, "1/16", 0.6f, "0! . 0? 12 | . 0! . 0? | 12 . 0! . | 0? 12 . 0! | . 0? 15 . | 0! . 0? 12 | . 0! . 0? | 12 . 0! 1?");
            steps (state, 1, 1, "1/16", 0.6f, "0! . . 0? | . 0 . . | 0! . 12? . | . 0? . 3");
            steps (state, 2, 2, "1/16", 0.6f, "0! 0? . 7 | . 0! 12? . | 0! 0? . 7 | . 0! 13? . | 0! 0? . 7 | . 0! 12? . | 0! 0? . 6 | . 0! 1? 0?");
            steps (state, 3, 2, "1/8 T", 0.6f, "0! . 0? | 12 . 0 | 0! 0? . | 3 . 0? | 0! . 0? | 12 . 0 | 1! . 0? | 0 12? 24?");
            route (state, srcEnv + 1, f (0, "cutoff"), 24);
            route (state, srcEnv + 1, s (0, "pos"), 25);
            route (state, srcLfo + 0, s (0, "pos"), 14, true);
            route (state, srcLfo + 0, f (0, "cutoff"), 12, true);
            route (state, srcLfo + 1, s (1, "coarse"), 8, true);
            route (state, srcVelocity, f (0, "cutoff"), 16);
            route (state, srcMacro + 0, f (0, "cutoff"), 46);
            route (state, srcMacro + 1, s (0, "pos"), 75);
            route (state, srcMacro + 2, s (0, "w1"), 100);
            route (state, srcMacro + 3, e (0, "d"), 42);
            route (state, srcMacro + 3, e (1, "d"), 32);
            route (state, srcMacro + 3, e (0, "r"), 30);
            route (state, srcMacro + 3, ids::outGain, -5);
            route (state, srcMacro + 4, x (Fx::delay, "mix"), 50);
            route (state, srcMacro + 5, x (Fx::reverb, "mix"), 55);
            route (state, srcWheel, s (0, "pos"), 35);
        });
}

} // namespace stsynth::presets
