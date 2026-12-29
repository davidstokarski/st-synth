#include "Kit.h"

/*  Plucks: short on their own, so that patterns stay clear. What rings on is the echo and the room, which wait behind the playing (Duck)
    and open when it stops; each has its own macro. Velocity goes from a soft finger to a hard one: colour first, level second. */

namespace stsynth::presets
{

static juce::String x (Fx effect, const char* p) { return ids::fx (effect, p); }

void addPlucks (st::PresetManager& manager)
{
    // between triangle and saw, behind a filter that closes at once; after each note a small light comes on high above it and goes out by itself
    manager.addFactoryPreset ("Small Hours", "Plucks", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "pos"), 52 }, { s (0, "random"), 0 }, { s (0, "level"), 74 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "pos"), 48 }, { s (1, "random"), 30 }, { s (1, "fine"), 7 }, { s (1, "level"), 60 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::wavetable) }, { s (2, "route"), is (Route::direct) }, { s (2, "oct"), 2 }, { s (2, "pos"), 8 }, { s (2, "unison"), 2 }, { s (2, "detune"), 14 }, { s (2, "blend"), 100 }, { s (2, "level"), 0 },
        { f (0, "type"), is (FilterType::low24) }, { f (0, "cutoff"), 100 }, { f (0, "reso"), 18 }, { f (0, "drive"), 8 }, { f (0, "keys"), 60 },
        { e (0, "a"), 1 }, { e (0, "d"), 900 }, { e (0, "s"), 0 }, { e (0, "r"), 520 }, { e (0, "dc"), -65 }, { e (1, "a"), 0 }, { e (1, "d"), 190 }, { e (1, "s"), 0 }, { e (1, "r"), 200 },
        { e (2, "a"), 150 }, { e (2, "d"), 900 }, { e (2, "s"), 0 }, { e (2, "r"), 900 },
        { l (0, "shape"), is (LfoShape::drift) }, { l (0, "sync"), 0 }, { l (0, "rate"), 0.17f }, { l (0, "voice"), 0 }, { l (0, "mode"), is (LfoMode::free) },
        { ids::macro (0), 40 }, { ids::macro (1), 40 }, { ids::macro (2), 45 }, { ids::macro (3), 15 }, { ids::macro (4), 45 }, { ids::macro (5), 40 }, { ids::macro (6), 40 },
        { x (Fx::chorus, "on"), 1 }, { x (Fx::chorus, "type"), is (ChorusType::vintage) }, { x (Fx::chorus, "rate"), 0.5f }, { x (Fx::chorus, "depth"), 45 }, { x (Fx::chorus, "delay"), 4 }, { x (Fx::chorus, "mix"), 0 },
        { x (Fx::delay, "on"), 1 }, { x (Fx::delay, "type"), is (DelayType::bucket) }, { x (Fx::delay, "div"), div ("1/8 D") }, { x (Fx::delay, "feedback"), 48 }, { x (Fx::delay, "tone"), 8 }, { x (Fx::delay, "width"), 80 }, { x (Fx::delay, "duck"), 35 }, { x (Fx::delay, "mix"), 0 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), is (ReverbType::nebula) }, { x (Fx::reverb, "decay"), 6 }, { x (Fx::reverb, "size"), 85 }, { x (Fx::reverb, "predelay"), 25 }, { x (Fx::reverb, "tone"), 0 }, { x (Fx::reverb, "duck"), 55 }, { x (Fx::reverb, "mix"), 4 },
        { x (Fx::comp, "on"), 1 }, { x (Fx::comp, "amount"), 40 }, { x (Fx::comp, "attack"), 0.6f }, { x (Fx::comp, "release"), 90 },
        { ids::voice ("drift"), 18 }, { ids::voice ("vel"), 55 }, { ids::voice ("warmth"), 35 } },
        [] (State& state)
        {
            for (int i = 0; i < 3; ++i) content (state, i, "Basic Shapes", nullptr, nullptr);
            macros (state, { "Open", "Length", "Chorus", "Edge", "Echo", "Space", "Light" });
            route (state, srcMacro + 0, f (0, "cutoff"), 34);
            route (state, srcMacro + 1, e (0, "d"), 18);
            route (state, srcMacro + 1, e (0, "r"), 18);
            route (state, srcMacro + 1, e (1, "d"), 18);
            route (state, srcMacro + 2, x (Fx::chorus, "mix"), 70);
            route (state, srcMacro + 3, f (0, "reso"), 40);
            route (state, srcMacro + 3, s (0, "pos"), 14);
            route (state, srcMacro + 4, x (Fx::delay, "mix"), 52);
            route (state, srcMacro + 5, x (Fx::reverb, "mix"), 60);
            route (state, srcMacro + 6, s (2, "level"), 70);
            route (state, srcEnv + 1, f (0, "cutoff"), 46);
            route (state, srcEnv + 2, s (2, "level"), 45);
            route (state, srcEnv + 0, s (2, "level"), -45);
            route (state, srcLfo + 0, f (0, "cutoff"), 4, true);
            route (state, srcRandom, s (2, "pan"), 60, true);
            route (state, srcVelocity, f (0, "cutoff"), 20);
            route (state, srcVelocity, e (1, "d"), 6);
            route (state, srcWheel, f (0, "cutoff"), 20);
            route (state, srcWheel, s (2, "level"), 25);
        });

    // one sine through another at three and a half times its pitch: a glass that is struck. Its rim goes on singing, the more the softer it was touched
    manager.addFactoryPreset ("Cut Glass", "Plucks", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "route"), is (Route::direct) }, { s (0, "random"), 0 }, { s (0, "level"), 74 }, { s (0, "w1t"), is (Warp::fmB) }, { s (0, "w1"), 8 }, { s (0, "pan"), -32 },
        { s (1, "type"), is (SourceType::wavetable) }, { s (1, "oct"), 1 }, { s (1, "semi"), 10 }, { s (1, "fine"), -31 }, { s (1, "random"), 0 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::wavetable) }, { s (2, "route"), is (Route::filter1) }, { s (2, "oct"), 1 }, { s (2, "random"), 20 }, { s (2, "level"), 48 }, { s (2, "w1t"), is (Warp::fmB) }, { s (2, "w1"), 27 }, { s (2, "pan"), 34 },
        { s (3, "on"), 1 }, { s (3, "type"), is (SourceType::spectral) }, { s (3, "route"), is (Route::filter2) }, { s (3, "oct"), 1 }, { s (3, "pos"), 20 }, { s (3, "unison"), 1 }, { s (3, "detune"), 16 }, { s (3, "blend"), 100 }, { s (3, "level"), 22 },
        { f (0, "type"), is (FilterType::low24) }, { f (0, "cutoff"), 900 }, { f (0, "reso"), 5 }, { f (0, "keys"), 60 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low24) }, { f (1, "cutoff"), 120 }, { f (1, "reso"), 5 }, { f (1, "keys"), 60 },
        { e (0, "a"), 0 }, { e (0, "d"), 900 }, { e (0, "s"), 0 }, { e (0, "r"), 520 }, { e (0, "dc"), -65 }, { e (1, "a"), 0 }, { e (1, "d"), 260 }, { e (1, "s"), 0 }, { e (1, "r"), 200 },
        { e (2, "a"), 170 }, { e (2, "d"), 1200 }, { e (2, "s"), 0 }, { e (2, "r"), 1100 },
        { l (0, "shape"), is (LfoShape::sine) }, { l (0, "sync"), 0 }, { l (0, "rate"), 0.23f },
        { ids::macro (0), 50 }, { ids::macro (1), 45 }, { ids::macro (2), 0 }, { ids::macro (3), 35 }, { ids::macro (4), 45 }, { ids::macro (5), 50 },
        { x (Fx::delay, "on"), 1 }, { x (Fx::delay, "type"), is (DelayType::tape) }, { x (Fx::delay, "div"), div ("1/8") }, { x (Fx::delay, "feedback"), 45 }, { x (Fx::delay, "tone"), 5 }, { x (Fx::delay, "width"), 100 }, { x (Fx::delay, "duck"), 30 }, { x (Fx::delay, "mix"), 0 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), is (ReverbType::halo) }, { x (Fx::reverb, "decay"), 4.5f }, { x (Fx::reverb, "size"), 70 }, { x (Fx::reverb, "predelay"), 20 }, { x (Fx::reverb, "tone"), -5 }, { x (Fx::reverb, "duck"), 50 }, { x (Fx::reverb, "mix"), 0 },
        { x (Fx::comp, "on"), 1 }, { x (Fx::comp, "amount"), 35 }, { x (Fx::comp, "attack"), 0.8f }, { x (Fx::comp, "release"), 100 },
        { ids::voice ("drift"), 10 }, { ids::voice ("vel"), 55 }, { ids::voice ("warmth"), 30 }, { x (Fx::width, "on"), 1 }, { x (Fx::width, "width"), 125 }, { x (Fx::width, "mono"), 140 }, { ids::outGain, -1.5f } },
        [] (State& state)
        {
            for (int i = 0; i < 3; ++i) content (state, i, "Basic Shapes", nullptr, nullptr);
            content (state, 3, nullptr, "Bowed Glass", nullptr);
            macros (state, { "Shine", "Length", "Crack", "Echo", "Space", "Rim" });
            route (state, srcMacro + 0, s (0, "w1"), 12);
            route (state, srcMacro + 0, f (0, "cutoff"), 24);
            route (state, srcMacro + 1, e (0, "d"), 18);
            route (state, srcMacro + 1, e (0, "r"), 18);
            route (state, srcMacro + 1, e (1, "d"), 14);
            route (state, srcMacro + 2, s (1, "coarse"), 5);
            route (state, srcMacro + 2, s (2, "w1"), 14);
            route (state, srcMacro + 3, x (Fx::delay, "mix"), 48);
            route (state, srcMacro + 4, x (Fx::reverb, "mix"), 60);
            route (state, srcMacro + 5, s (3, "level"), 90);
            route (state, srcEnv + 1, s (0, "w1"), 16);
            route (state, srcEnv + 1, f (0, "cutoff"), 20);
            route (state, srcEnv + 2, f (1, "cutoff"), 58);
            route (state, srcLfo + 0, s (3, "pos"), 18, true);
            route (state, srcRandom, s (3, "pan"), 40, true);
            route (state, srcVelocity, s (0, "w1"), 15);
            route (state, srcVelocity, f (0, "cutoff"), 10);
            route (state, srcVelocity, s (3, "level"), -28);
            route (state, srcWheel, s (0, "w1"), 7);
            route (state, srcWheel, s (3, "level"), 30);
            route (state, srcNote, s (0, "w1"), -10);
            route (state, srcNote, s (2, "w1"), -12);
        });

    // a string that is really there: a few milliseconds of grit sent round a delay as long as the note's period. A second, free string an octave up
    // answers it, and the harder it is plucked, the further it is pulled out of tune at first
    manager.addFactoryPreset ("Taut String", "Plucks", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "pos"), 90 }, { s (0, "random"), 25 }, { s (0, "level"), 0 }, { s (0, "w1t"), is (Warp::highCut) }, { s (0, "w1"), 70 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "route"), is (Route::filter2) }, { s (1, "oct"), 1 }, { s (1, "pos"), 20 }, { s (1, "unison"), 2 }, { s (1, "detune"), 18 }, { s (1, "blend"), 100 }, { s (1, "random"), 40 }, { s (1, "level"), 0 },
        { f (0, "type"), is (FilterType::combPlus) }, { f (0, "cutoff"), 261.63f }, { f (0, "reso"), 78 }, { f (0, "keys"), 100 },
        { f (1, "on"), 1 }, { f (1, "from"), 1 }, { f (1, "type"), is (FilterType::low12) }, { f (1, "cutoff"), 250 }, { f (1, "reso"), 5 }, { f (1, "keys"), 35 },
        { e (0, "a"), 0 }, { e (0, "d"), 5000 }, { e (0, "s"), 0 }, { e (0, "r"), 420 }, { e (0, "dc"), -20 }, { e (1, "a"), 0 }, { e (1, "d"), 420 }, { e (1, "s"), 0 }, { e (1, "r"), 300 },
        { e (2, "a"), 0 }, { e (2, "h"), 5 }, { e (2, "d"), 14 }, { e (2, "s"), 0 }, { e (2, "r"), 10 }, { e (3, "a"), 60 }, { e (3, "d"), 900 }, { e (3, "s"), 0 }, { e (3, "r"), 500 },
        { ids::macro (0), 45 }, { ids::macro (1), 72 }, { ids::macro (2), 60 }, { ids::macro (3), 30 }, { ids::macro (4), 30 }, { ids::macro (5), 40 }, { ids::macro (6), 30 },
        { x (Fx::eq, "on"), 1 }, { x (Fx::eq, "midfreq"), 260 }, { x (Fx::eq, "midq"), 0.8f }, { x (Fx::eq, "midgain"), 0 },
        { x (Fx::delay, "on"), 1 }, { x (Fx::delay, "type"), is (DelayType::tape) }, { x (Fx::delay, "div"), div ("1/8 D") }, { x (Fx::delay, "feedback"), 38 }, { x (Fx::delay, "tone"), -8 }, { x (Fx::delay, "width"), 75 }, { x (Fx::delay, "duck"), 35 }, { x (Fx::delay, "mix"), 0 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), is (ReverbType::chamber) }, { x (Fx::reverb, "decay"), 1.7f }, { x (Fx::reverb, "size"), 50 }, { x (Fx::reverb, "predelay"), 12 }, { x (Fx::reverb, "tone"), 10 }, { x (Fx::reverb, "duck"), 20 }, { x (Fx::reverb, "mix"), 0 },
        { x (Fx::comp, "on"), 1 }, { x (Fx::comp, "amount"), 40 }, { x (Fx::comp, "attack"), 0.5f }, { x (Fx::comp, "release"), 90 },
        { x (Fx::width, "on"), 1 }, { x (Fx::width, "width"), 135 }, { x (Fx::width, "mono"), 150 },
        { ids::voice ("drift"), 10 }, { ids::voice ("spread"), 35 }, { ids::voice ("vel"), 50 }, { ids::voice ("warmth"), 30 }, { ids::outGain, 1.5f } },
        [] (State& state)
        {
            content (state, 0, "Sand Grain", nullptr, nullptr);
            content (state, 1, "Struck Wire", nullptr, nullptr);
            macros (state, { "Ring", "Pick", "Open", "Body", "Echo", "Space", "Answer" });
            route (state, srcMacro + 0, f (0, "reso"), 20);
            route (state, srcMacro + 0, e (0, "r"), 25);
            route (state, srcMacro + 1, s (0, "w1"), -42);
            route (state, srcMacro + 2, f (1, "cutoff"), 36);
            route (state, srcMacro + 3, x (Fx::eq, "midgain"), 28);
            route (state, srcMacro + 4, x (Fx::delay, "mix"), 48);
            route (state, srcMacro + 5, x (Fx::reverb, "mix"), 50);
            route (state, srcMacro + 6, s (1, "level"), 60);
            route (state, srcEnv + 2, s (0, "level"), 100);
            route (state, srcEnv + 1, f (1, "cutoff"), 14);
            route (state, srcEnv + 1, f (0, "cutoff"), 0.12f);
            route (state, srcEnv + 0, s (1, "level"), -40);
            route (state, srcEnv + 3, s (1, "level"), 45);
            route (state, srcVelocity, f (1, "cutoff"), 18);
            route (state, srcVelocity, s (0, "w1"), -22);
            route (state, srcVelocity, s (0, "pos"), 10);
            route (state, srcWheel, f (0, "reso"), -40);      // a hand on the string
            route (state, srcWheel, s (1, "level"), -20);
            route (state, srcWheel, ids::outGain, 8);
        });

    // pairs of wires over a wooden box out on the porch, struck with light hammers that Bounce leaves on the string; a loose nail buzzes along.
    // Dusk is the garden behind it: every note lets a little of it in
    manager.addFactoryPreset ("Porch Strings", "Plucks", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "pos"), 22 }, { s (0, "unison"), 2 }, { s (0, "detune"), 17 }, { s (0, "blend"), 80 }, { s (0, "random"), 25 }, { s (0, "level"), 78 }, { s (0, "w1t"), is (Warp::drive) },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "route"), is (Route::filter2) }, { s (1, "pos"), 8 }, { s (1, "unison"), 2 }, { s (1, "detune"), 20 }, { s (1, "blend"), 100 }, { s (1, "random"), 25 }, { s (1, "level"), 0 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::sample) }, { s (2, "route"), is (Route::direct) }, { s (2, "keys"), 0 }, { s (2, "pos"), 40 }, { s (2, "w1t"), is (Warp::lowCut) }, { s (2, "w1"), 40 }, { s (2, "level"), 0 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 310 }, { f (0, "reso"), 6 }, { f (0, "keys"), 45 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low24) }, { f (1, "cutoff"), 40 }, { f (1, "reso"), 5 }, { f (1, "keys"), 45 },
        { e (0, "a"), 0 }, { e (0, "d"), 1900 }, { e (0, "s"), 0 }, { e (0, "r"), 480 }, { e (0, "dc"), -60 }, { e (1, "a"), 600 }, { e (1, "ac"), -40 }, { e (1, "s"), 100 }, { e (1, "r"), 500 },
        { l (0, "shape"), is (LfoShape::saw) }, { l (0, "div"), div ("1/16") },
        { ids::macro (0), 50 }, { ids::macro (1), 45 }, { ids::macro (2), 15 }, { ids::macro (3), 30 }, { ids::macro (4), 45 }, { ids::macro (5), 25 }, { ids::macro (6), 35 }, { ids::macro (7), 22 },
        { x (Fx::eq, "on"), 1 }, { x (Fx::eq, "midfreq"), 230 }, { x (Fx::eq, "midq"), 1.4f }, { x (Fx::eq, "midgain"), -4 }, { x (Fx::eq, "highgain"), 2 }, { x (Fx::eq, "highfreq"), 9000 },
        { x (Fx::comp, "on"), 1 }, { x (Fx::comp, "amount"), 35 }, { x (Fx::comp, "attack"), 0.6f }, { x (Fx::comp, "release"), 90 },
        { x (Fx::delay, "on"), 1 }, { x (Fx::delay, "type"), is (DelayType::tape) }, { x (Fx::delay, "div"), div ("1/4 T") }, { x (Fx::delay, "feedback"), 40 }, { x (Fx::delay, "tone"), -5 }, { x (Fx::delay, "width"), 80 }, { x (Fx::delay, "duck"), 35 }, { x (Fx::delay, "mix"), 0 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), is (ReverbType::chamber) }, { x (Fx::reverb, "decay"), 2.4f }, { x (Fx::reverb, "size"), 65 }, { x (Fx::reverb, "predelay"), 30 }, { x (Fx::reverb, "tone"), 10 }, { x (Fx::reverb, "duck"), 45 }, { x (Fx::reverb, "mix"), 0 },
        { ids::voice ("drift"), 18 }, { ids::voice ("spread"), 30 }, { ids::voice ("vel"), 60 }, { ids::voice ("quality"), 0 }, { ids::voice ("warmth"), 30 }, { x (Fx::width, "on"), 1 }, { x (Fx::width, "width"), 100 }, { x (Fx::width, "mono"), 170 }, { ids::outGain, -0.3f } },
        [] (State& state)
        {
            for (int i : { 0, 1 }) { content (state, i, "Struck Wire", nullptr, nullptr); route (state, srcEnv + 1, s (i, "pos"), 62); }
            content (state, 2, nullptr, nullptr, "Field At Dusk");
            macros (state, { "Bright", "Box", "Buzz", "Bounce", "Length", "Echo", "Space", "Dusk" });
            route (state, srcMacro + 0, f (0, "cutoff"), 40);
            route (state, srcMacro + 1, x (Fx::eq, "midgain"), 52);
            route (state, srcMacro + 2, s (0, "w1"), 75);
            route (state, srcMacro + 3, s (1, "level"), 95);
            route (state, srcLfo + 0, f (1, "cutoff"), 70);
            route (state, srcMacro + 4, e (0, "d"), 13, true);
            route (state, srcMacro + 4, e (0, "r"), 13, true);
            route (state, srcMacro + 5, x (Fx::delay, "mix"), 48);
            route (state, srcMacro + 6, x (Fx::reverb, "mix"), 55);
            route (state, srcMacro + 7, s (2, "level"), 100);
            route (state, srcVelocity, f (0, "cutoff"), 25);
            route (state, srcVelocity, s (0, "pos"), -20);
            route (state, srcRandom, s (2, "pos"), 35, true);
            route (state, srcRandom, s (0, "pan"), 25, true);
            route (state, srcWheel, s (1, "level"), 60);
            route (state, srcWheel, s (2, "level"), 25);
        });

    // a wall of saws that opens for a quarter of a second: struck in the middle, it runs apart to both sides
    manager.addFactoryPreset ("Wide Avenue", "Plucks", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "pos"), 66.7f }, { s (0, "unison"), 7 }, { s (0, "detune"), 18 }, { s (0, "blend"), 25 }, { s (0, "level"), 72 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "oct"), 1 }, { s (1, "pos"), 78 }, { s (1, "unison"), 5 }, { s (1, "detune"), 22 }, { s (1, "blend"), 40 }, { s (1, "level"), 50 },
        { ids::sub ("on"), 1 }, { ids::sub ("level"), 34 }, { ids::sub ("route"), is (Route::filter1) },
        { f (0, "type"), is (FilterType::low24) }, { f (0, "cutoff"), 95 }, { f (0, "reso"), 20 }, { f (0, "drive"), 15 }, { f (0, "keys"), 45 },
        { e (0, "a"), 1 }, { e (0, "d"), 800 }, { e (0, "s"), 0 }, { e (0, "r"), 340 }, { e (1, "a"), 0 }, { e (1, "d"), 300 }, { e (1, "s"), 0 }, { e (1, "r"), 240 }, { e (2, "a"), 130 }, { e (2, "s"), 100 }, { e (2, "r"), 1500 },
        { ids::macro (0), 65 }, { ids::macro (1), 60 }, { ids::macro (2), 40 }, { ids::macro (4), 35 }, { ids::macro (5), 45 },
        { x (Fx::eq, "on"), 1 }, { x (Fx::eq, "highfreq"), 6000 }, { x (Fx::eq, "highgain"), 0 },
        { x (Fx::delay, "on"), 1 }, { x (Fx::delay, "type"), is (DelayType::tape) }, { x (Fx::delay, "div"), div ("1/8 D") }, { x (Fx::delay, "feedback"), 42 }, { x (Fx::delay, "tone"), -5 }, { x (Fx::delay, "width"), 90 }, { x (Fx::delay, "duck"), 40 }, { x (Fx::delay, "mix"), 0 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), is (ReverbType::hall) }, { x (Fx::reverb, "decay"), 3.4f }, { x (Fx::reverb, "size"), 80 }, { x (Fx::reverb, "predelay"), 30 }, { x (Fx::reverb, "tone"), -5 }, { x (Fx::reverb, "duck"), 60 }, { x (Fx::reverb, "mix"), 0 },
        { x (Fx::width, "on"), 1 }, { x (Fx::width, "width"), 112 }, { x (Fx::width, "mono"), 150 },
        { x (Fx::comp, "on"), 1 }, { x (Fx::comp, "amount"), 40 }, { x (Fx::comp, "attack"), 2 }, { x (Fx::comp, "release"), 110 },
        { ids::voice ("voices"), 7 }, { ids::voice ("drift"), 22 }, { ids::outGain, -1 }, { ids::voice ("vel"), 45 }, { ids::voice ("quality"), 0 }, { ids::voice ("warmth"), 45 } },
        [] (State& state)
        {
            for (int i = 0; i < 2; ++i) content (state, i, "Basic Shapes", nullptr, nullptr);
            macros (state, { "Open", "Wide", "Length", "Air", "Echo", "Space" });
            route (state, srcMacro + 0, f (0, "cutoff"), 38);
            for (int i = 0; i < 2; ++i)
            {
                route (state, srcEnv + 2, s (i, "blend"), 45);
                route (state, srcEnv + 2, s (i, "detune"), 10);
                route (state, srcMacro + 1, s (i, "blend"), 55);
                route (state, srcMacro + 1, s (i, "detune"), 34);
            }
            route (state, srcMacro + 2, e (0, "d"), 16);
            route (state, srcMacro + 2, e (0, "r"), 14);
            route (state, srcMacro + 2, e (1, "d"), 24);
            route (state, srcMacro + 3, x (Fx::eq, "highgain"), 26);
            route (state, srcMacro + 4, x (Fx::delay, "mix"), 50);
            route (state, srcMacro + 5, x (Fx::reverb, "mix"), 62);
            route (state, srcEnv + 1, f (0, "cutoff"), 34);
            route (state, srcVelocity, f (0, "cutoff"), 20);
            route (state, srcRandom, f (0, "cutoff"), 3, true);
            route (state, srcWheel, f (0, "cutoff"), 14);
            route (state, srcWheel, e (1, "d"), 18);
        });

    // a bamboo tube under a soft mallet: noise goes into a comb that answers with odd partials, as a tube does that is closed at one end.
    // Rattle shakes the tube for as long as the key is down: its LFO counts only as far as it rises above what Env 4 holds it down by
    manager.addFactoryPreset ("Bamboo Court", "Plucks", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "route"), is (Route::direct) }, { s (0, "pos"), 4 }, { s (0, "random"), 0 }, { s (0, "level"), 0 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "route"), is (Route::filter1) }, { s (1, "pos"), 85 }, { s (1, "random"), 30 }, { s (1, "level"), 0 }, { s (1, "w1t"), is (Warp::highCut) }, { s (1, "w1"), 58 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::wavetable) }, { s (2, "route"), is (Route::filter1) }, { s (2, "pos"), 70 }, { s (2, "random"), 100 }, { s (2, "level"), 0 }, { s (2, "w1t"), is (Warp::highCut) }, { s (2, "w1"), 48 },
        { s (3, "on"), 1 }, { s (3, "type"), is (SourceType::sample) }, { s (3, "route"), is (Route::direct) }, { s (3, "pos"), 0 }, { s (3, "end"), 7 }, { s (3, "oct"), 1 }, { s (3, "semi"), 7 }, { s (3, "level"), 14 },
        { f (0, "type"), is (FilterType::combMinus) }, { f (0, "cutoff"), 261.63f }, { f (0, "reso"), 62 }, { f (0, "keys"), 100 },
        { e (0, "a"), 0 }, { e (0, "d"), 900 }, { e (0, "s"), 0 }, { e (0, "r"), 420 }, { e (1, "a"), 1 }, { e (1, "d"), 420 }, { e (1, "s"), 0 }, { e (1, "r"), 260 },
        { e (2, "a"), 0 }, { e (2, "h"), 4 }, { e (2, "d"), 22 }, { e (2, "s"), 0 }, { e (2, "r"), 12 }, { e (3, "a"), 0 }, { e (3, "s"), 100 }, { e (3, "r"), 2000 },
        { l (0, "div"), div ("1/16") }, { l (0, "phase"), 20 },
        { ids::macro (0), 45 }, { ids::macro (1), 40 }, { ids::macro (2), 35 }, { ids::macro (3), 25 }, { ids::macro (4), 30 }, { ids::macro (5), 45 },
        { x (Fx::drive, "on"), 1 }, { x (Fx::drive, "type"), is (DriveType::tape) }, { x (Fx::drive, "amount"), 8 }, { x (Fx::drive, "tone"), 10 },
        { x (Fx::comp, "on"), 1 }, { x (Fx::comp, "amount"), 40 }, { x (Fx::comp, "attack"), 0.5f }, { x (Fx::comp, "release"), 80 },
        { x (Fx::delay, "on"), 1 }, { x (Fx::delay, "type"), is (DelayType::bucket) }, { x (Fx::delay, "div"), div ("1/8 D") }, { x (Fx::delay, "feedback"), 42 }, { x (Fx::delay, "tone"), 10 }, { x (Fx::delay, "width"), 75 }, { x (Fx::delay, "duck"), 40 }, { x (Fx::delay, "mix"), 0 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), is (ReverbType::ambience) }, { x (Fx::reverb, "decay"), 1.6f }, { x (Fx::reverb, "size"), 80 }, { x (Fx::reverb, "predelay"), 24 }, { x (Fx::reverb, "tone"), 15 }, { x (Fx::reverb, "duck"), 15 }, { x (Fx::reverb, "mix"), 0 },
        { x (Fx::width, "on"), 1 }, { x (Fx::width, "width"), 130 }, { x (Fx::width, "mono"), 150 },
        { ids::voice ("drift"), 14 }, { ids::voice ("spread"), 45 }, { ids::voice ("vel"), 60 }, { ids::voice ("warmth"), 30 }, { ids::outGain, 3.3f } },
        [] (State& state)
        {
            content (state, 0, "Basic Shapes", nullptr, nullptr);
            for (int i : { 1, 2 }) content (state, i, "Sand Grain", nullptr, nullptr);
            content (state, 3, nullptr, nullptr, "Thumb Piano");
            shape (state, 0, { { 0, 1, -0.6f }, { 0.45f, 0, 0 }, { 0.5f, 0.7f, -0.6f }, { 0.95f, 0, 0 }, { 1, 1, 0 } });
            macros (state, { "Mallet", "Length", "Rattle", "Warmth", "Echo", "Space" });
            route (state, srcEnv + 1, s (0, "level"), 72);
            route (state, srcEnv + 2, s (1, "level"), 82);
            route (state, srcEnv + 2, s (0, "coarse"), 5);
            route (state, srcLfo + 0, s (2, "level"), 75);
            route (state, srcEnv + 3, s (2, "level"), -75);
            route (state, srcMacro + 0, s (1, "w1"), -30);
            route (state, srcMacro + 0, s (3, "level"), 45);
            route (state, srcMacro + 1, e (0, "d"), 18);
            route (state, srcMacro + 1, e (0, "r"), 18);
            route (state, srcMacro + 1, e (1, "d"), 22);
            route (state, srcMacro + 1, f (0, "reso"), 22);
            route (state, srcMacro + 1, ids::outGain, -5);
            route (state, srcMacro + 2, s (2, "level"), 72);
            route (state, srcMacro + 2, e (0, "s"), 50);
            route (state, srcMacro + 3, x (Fx::drive, "amount"), 65);
            route (state, srcMacro + 3, s (0, "pos"), 16);
            route (state, srcMacro + 4, x (Fx::delay, "mix"), 50);
            route (state, srcMacro + 5, x (Fx::reverb, "mix"), 60);
            route (state, srcVelocity, s (1, "w1"), -30);
            route (state, srcVelocity, s (3, "level"), 32);
            route (state, srcRandom, s (3, "pan"), 45, true);
            route (state, srcWheel, s (2, "level"), 55);
            route (state, srcWheel, e (0, "s"), 30);
            route (state, srcWheel, ids::outGain, -5);
            route (state, srcVelocity, s (0, "pos"), 14);
        });

    // drops down a staircase: the pitch closes behind each of them, and three smaller ones follow it from step to step, each on a higher one
    manager.addFactoryPreset ("Water Stairs", "Plucks", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "route"), is (Route::direct) }, { s (0, "coarse"), 5 }, { s (0, "random"), 0 }, { s (0, "level"), 0 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::granular) }, { s (1, "route"), is (Route::filter1) }, { s (1, "pos"), 40 }, { s (1, "grains"), 6 }, { s (1, "size"), 90 }, { s (1, "spray"), 60 }, { s (1, "level"), 14 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::wavetable) }, { s (2, "route"), is (Route::filter2) }, { s (2, "coarse"), 12 }, { s (2, "random"), 0 }, { s (2, "pos"), 10 }, { s (2, "level"), 0 },
        { f (0, "type"), is (FilterType::high12) }, { f (0, "cutoff"), 700 }, { f (0, "reso"), 10 }, { f (0, "keys"), 50 }, { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::high12) }, { f (1, "cutoff"), 200 }, { f (1, "reso"), 0 },
        { e (0, "a"), 3 }, { e (0, "d"), 1100 }, { e (0, "s"), 0 }, { e (0, "r"), 680 }, { e (0, "dc"), -30 }, { e (0, "rc"), -30 }, { e (1, "a"), 70 }, { e (1, "ac"), 45 }, { e (1, "s"), 100 }, { e (1, "r"), 500 },
        { e (2, "a"), 2 }, { e (2, "d"), 300 }, { e (2, "s"), 0 }, { e (2, "r"), 180 }, { e (2, "dc"), -30 }, { e (3, "a"), 0 }, { e (3, "s"), 100 }, { e (3, "r"), 3000 },
        { l (0, "sync"), 0 }, { l (0, "rate"), 2 }, { l (0, "mode"), is (LfoMode::envelope) }, { l (1, "sync"), 0 }, { l (1, "rate"), 8 }, { l (1, "delay"), 125 },
        { ids::macro (0), 35 }, { ids::macro (1), 32 }, { ids::macro (2), 40 }, { ids::macro (3), 35 }, { ids::macro (4), 50 }, { ids::macro (5), 72 },
        { x (Fx::delay, "on"), 1 }, { x (Fx::delay, "type"), is (DelayType::bucket) }, { x (Fx::delay, "div"), div ("1/16 T") }, { x (Fx::delay, "feedback"), 25 }, { x (Fx::delay, "tone"), 15 }, { x (Fx::delay, "width"), 90 }, { x (Fx::delay, "duck"), 20 }, { x (Fx::delay, "mix"), 0 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), is (ReverbType::chamber) }, { x (Fx::reverb, "decay"), 3.2f }, { x (Fx::reverb, "size"), 80 }, { x (Fx::reverb, "predelay"), 18 }, { x (Fx::reverb, "tone"), 20 }, { x (Fx::reverb, "duck"), 35 }, { x (Fx::reverb, "mix"), 0 },
        { x (Fx::width, "on"), 1 }, { x (Fx::width, "width"), 100 }, { x (Fx::width, "mono"), 180 }, { x (Fx::comp, "on"), 1 }, { x (Fx::comp, "amount"), 42 }, { x (Fx::comp, "attack"), 0.6f }, { x (Fx::comp, "release"), 100 },
        { ids::voice ("drift"), 15 }, { ids::voice ("spread"), 55 }, { ids::voice ("vel"), 55 }, { ids::voice ("warmth"), 25 }, { ids::voice ("quality"), 0 }, { ids::outGain, 1.5f } },
        [] (State& state)
        {
            for (int i : { 0, 2 }) content (state, i, "Basic Shapes", nullptr, nullptr);
            content (state, 1, nullptr, nullptr, "Rain Glass");
            shape (state, 0, { { 0, 0, 0 }, { 0.249f, 0, 0 }, { 0.25f, 0.292f, 0 }, { 0.499f, 0.292f, 0 }, { 0.5f, 0.5f, 0 }, { 0.749f, 0.5f, 0 }, { 0.75f, 0.792f, 0 }, { 1, 0.792f, 0 } });      // a fifth, an octave, an octave and a fifth
            shape (state, 1, { { 0, 0, 0 }, { 0.03f, 1, -0.45f }, { 0.8f, 0, 0 }, { 1, 0, 0 } });
            macros (state, { "Drip", "Splash", "Ripple", "Echo", "Space", "Stairs" });
            route (state, srcMacro + 0, e (1, "a"), 22);
            route (state, srcMacro + 0, e (2, "d"), 18);
            route (state, srcMacro + 1, s (1, "level"), 62);
            route (state, srcMacro + 2, x (Fx::delay, "feedback"), 62);
            route (state, srcMacro + 2, x (Fx::delay, "mix"), 14);
            route (state, srcMacro + 3, x (Fx::delay, "mix"), 50);
            route (state, srcMacro + 4, x (Fx::reverb, "mix"), 60);
            route (state, srcMacro + 5, s (2, "level"), 60);
            route (state, srcEnv + 3, s (2, "level"), -60);       // counts from zero: the steps are heard as far as Stairs lifts them over it
            route (state, srcEnv + 2, s (0, "level"), 84);
            route (state, srcEnv + 1, s (0, "coarse"), 7.3f);
            route (state, srcLfo + 0, s (2, "coarse"), 25);
            route (state, srcLfo + 1, s (2, "coarse"), -6);
            route (state, srcLfo + 1, s (2, "level"), 80);
            route (state, srcLfo + 0, s (2, "pan"), 45, true);
            route (state, srcRandom, s (1, "pos"), 40, true);
            route (state, srcVelocity, s (0, "pos"), 16);
            route (state, srcVelocity, s (1, "level"), 18);
            route (state, srcWheel, s (1, "level"), 26);
        });

    // struck ice in a very large place: its partials fly apart as it cracks and settle into a tone, and what it leaves in the air climbs
    manager.addFactoryPreset ("Frozen Spark", "Plucks", List {
        { s (0, "type"), is (SourceType::spectral) }, { s (0, "route"), is (Route::filter1) }, { s (0, "pos"), 0 }, { s (0, "unison"), 2 }, { s (0, "detune"), 14 }, { s (0, "blend"), 55 }, { s (0, "level"), 78 }, { s (0, "w1t"), is (Warp::stretch) }, { s (0, "w1"), 6 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::spectral) }, { s (1, "route"), is (Route::filter1) }, { s (1, "oct"), 1 }, { s (1, "pos"), 14 }, { s (1, "level"), 48 }, { s (1, "w1t"), is (Warp::stretch) }, { s (1, "w1"), 8 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 420 }, { f (0, "reso"), 5 }, { f (0, "keys"), 40 },
        { e (0, "a"), 0 }, { e (0, "d"), 1700 }, { e (0, "s"), 0 }, { e (0, "r"), 900 }, { e (1, "a"), 600 }, { e (1, "ac"), -40 }, { e (1, "s"), 100 }, { e (1, "r"), 900 },
        { e (2, "a"), 0 }, { e (2, "d"), 340 }, { e (2, "s"), 0 }, { e (2, "r"), 300 },
        { ids::macro (0), 35 }, { ids::macro (1), 45 }, { ids::macro (2), 40 }, { ids::macro (3), 60 }, { ids::macro (4), 50 }, { ids::macro (5), 18 },
        { x (Fx::delay, "on"), 1 }, { x (Fx::delay, "type"), is (DelayType::cloud) }, { x (Fx::delay, "div"), div ("1/4 D") }, { x (Fx::delay, "feedback"), 55 }, { x (Fx::delay, "tone"), 0 }, { x (Fx::delay, "width"), 80 }, { x (Fx::delay, "duck"), 40 }, { x (Fx::delay, "mix"), 0 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), is (ReverbType::halo) }, { x (Fx::reverb, "decay"), 6 }, { x (Fx::reverb, "size"), 85 }, { x (Fx::reverb, "predelay"), 30 }, { x (Fx::reverb, "tone"), 5 }, { x (Fx::reverb, "duck"), 55 }, { x (Fx::reverb, "mix"), 0 },
        { x (Fx::width, "on"), 1 }, { x (Fx::width, "width"), 85 }, { x (Fx::width, "mono"), 200 },
        { x (Fx::comp, "on"), 1 }, { x (Fx::comp, "amount"), 35 }, { x (Fx::comp, "attack"), 0.8f }, { x (Fx::comp, "release"), 120 },
        { ids::voice ("drift"), 15 }, { ids::voice ("spread"), 30 }, { ids::voice ("vel"), 55 }, { ids::voice ("quality"), 0 }, { ids::voice ("warmth"), 30 }, { ids::outGain, 0.3f } },
        [] (State& state)
        {
            content (state, 0, nullptr, "Frozen Keys", nullptr);
            content (state, 1, nullptr, "Bell Meadow", nullptr);
            macros (state, { "Ice", "Bells", "Length", "Bright", "Space", "Freeze" });
            for (int i = 0; i < 2; ++i)
            {
                route (state, srcMacro + 0, s (i, "w1"), 45);
                route (state, srcEnv + 2, s (i, "w1"), 30);
                route (state, srcVelocity, s (i, "w1"), 8);
                route (state, srcWheel, s (i, "w1"), 50);
            }
            route (state, srcMacro + 1, s (1, "level"), 50, true);
            route (state, srcMacro + 2, e (0, "d"), 12, true);
            route (state, srcMacro + 2, e (0, "r"), 12, true);
            route (state, srcMacro + 3, f (0, "cutoff"), 36);
            route (state, srcMacro + 4, x (Fx::reverb, "mix"), 70);
            route (state, srcMacro + 5, x (Fx::reverb, "decay"), 30);
            route (state, srcMacro + 5, x (Fx::delay, "mix"), 50);
            route (state, srcMacro + 5, x (Fx::delay, "feedback"), 32);
            route (state, srcEnv + 1, s (0, "pos"), 70);
            route (state, srcEnv + 1, s (1, "pos"), 30);
            route (state, srcVelocity, f (0, "cutoff"), 22);
            route (state, srcVelocity, s (1, "level"), 10);
        });

    // torn up and thrown: every note takes its crumbs from another place in the recording, and they come down in two octaves, now left, now right
    manager.addFactoryPreset ("Paper Confetti", "Plucks", List {
        { s (0, "type"), is (SourceType::granular) }, { s (0, "route"), is (Route::filter1) }, { s (0, "pos"), 50 }, { s (0, "grains"), 7 }, { s (0, "size"), 62 }, { s (0, "spray"), 35 }, { s (0, "detune"), 6 }, { s (0, "level"), 74 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::granular) }, { s (1, "route"), is (Route::filter1) }, { s (1, "pos"), 2 }, { s (1, "grains"), 6 }, { s (1, "size"), 70 }, { s (1, "spray"), 22 }, { s (1, "level"), 56 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 590 }, { f (0, "reso"), 8 }, { f (0, "keys"), 50 },
        { f (1, "on"), 1 }, { f (1, "from"), 1 }, { f (1, "type"), is (FilterType::band12) }, { f (1, "cutoff"), 1500 }, { f (1, "reso"), 40 }, { f (1, "mix"), 0 },
        { e (0, "a"), 0 }, { e (0, "d"), 520 }, { e (0, "s"), 0 }, { e (0, "r"), 420 }, { e (1, "a"), 0 }, { e (1, "d"), 160 }, { e (1, "s"), 0 }, { e (1, "r"), 160 },
        { l (0, "shape"), is (LfoShape::steps) }, { l (0, "div"), div ("1/16") }, { l (1, "div"), div ("1/8") }, { l (1, "smooth"), 2 },
        { ids::macro (0), 35 }, { ids::macro (1), 30 }, { ids::macro (2), 50 }, { ids::macro (3), 45 }, { ids::macro (4), 40 }, { ids::macro (5), 45 }, { ids::macro (6), 35 },
        { x (Fx::eq, "on"), 1 }, { x (Fx::eq, "lowgain"), -4 }, { x (Fx::eq, "lowfreq"), 140 }, { x (Fx::eq, "highgain"), -2.5f }, { x (Fx::eq, "highfreq"), 7500 },
        { x (Fx::comp, "on"), 1 }, { x (Fx::comp, "amount"), 45 }, { x (Fx::comp, "attack"), 0.8f }, { x (Fx::comp, "release"), 90 },
        { x (Fx::delay, "on"), 1 }, { x (Fx::delay, "type"), is (DelayType::cloud) }, { x (Fx::delay, "div"), div ("1/16 D") }, { x (Fx::delay, "feedback"), 52 }, { x (Fx::delay, "width"), 90 }, { x (Fx::delay, "tone"), -5 }, { x (Fx::delay, "duck"), 35 }, { x (Fx::delay, "mix"), 0 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), is (ReverbType::ambience) }, { x (Fx::reverb, "decay"), 1.6f }, { x (Fx::reverb, "size"), 75 }, { x (Fx::reverb, "predelay"), 10 }, { x (Fx::reverb, "tone"), -5 }, { x (Fx::reverb, "duck"), 0 }, { x (Fx::reverb, "mix"), 0 },
        { ids::voice ("drift"), 20 }, { ids::voice ("spread"), 45 }, { ids::outGain, 2.4f }, { ids::voice ("vel"), 50 }, { ids::voice ("quality"), 0 }, { ids::voice ("warmth"), 40 }, { x (Fx::width, "on"), 1 }, { x (Fx::width, "width"), 100 }, { x (Fx::width, "mono"), 180 } },
        [] (State& state)
        {
            content (state, 0, nullptr, nullptr, "Rain Glass");
            content (state, 1, nullptr, nullptr, "Nylon Garden");
            shape (state, 1, { { 0, 1, 0 }, { 0.249f, 1, 0 }, { 0.25f, 0, 0 }, { 0.499f, 0, 0 }, { 0.5f, 1, 0 }, { 0.749f, 1, 0 }, { 0.75f, 0, 0 }, { 1, 0, 0 } });
            macros (state, { "Scatter", "Crumbs", "Tone", "Length", "Echo", "Space", "Open" });
            route (state, srcMacro + 0, s (0, "spray"), 60);
            route (state, srcMacro + 0, s (0, "detune"), 55);
            route (state, srcMacro + 0, f (1, "mix"), 90);
            route (state, srcMacro + 1, s (0, "size"), -34);
            route (state, srcMacro + 1, s (1, "size"), -34);
            route (state, srcMacro + 2, s (1, "level"), 50);
            route (state, srcMacro + 2, s (0, "level"), -26);
            route (state, srcMacro + 2, f (0, "cutoff"), 14);
            route (state, srcMacro + 3, e (0, "d"), 5.5f, true);
            route (state, srcMacro + 3, e (0, "r"), 6, true);
            route (state, srcMacro + 4, x (Fx::delay, "mix"), 55);
            route (state, srcMacro + 5, x (Fx::reverb, "mix"), 60);
            route (state, srcMacro + 6, f (0, "cutoff"), 30);
            route (state, srcEnv + 1, f (0, "cutoff"), 16);
            route (state, srcVelocity, f (0, "cutoff"), 22);
            route (state, srcRandom, s (0, "pos"), 45, true);
            route (state, srcRandom, s (1, "pos"), 6);
            route (state, srcLfo + 0, f (1, "cutoff"), 26, true);
            route (state, srcLfo + 0, s (0, "pan"), 45, true);
            route (state, srcLfo + 1, s (0, "coarse"), 12.5f);          // an octave up and back
            route (state, srcWheel, s (0, "spray"), 50);
            route (state, srcWheel, f (1, "mix"), 60);
        });

    // cut from a choir with scissors: every note another vowel, a breath where the blade goes in, and the church it was cut from behind it
    manager.addFactoryPreset ("Chopped Choir", "Plucks", List {
        { s (0, "type"), is (SourceType::sample) }, { s (0, "route"), is (Route::filter1) }, { s (0, "pos"), 34 }, { s (0, "level"), 76 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "route"), is (Route::filter1) }, { s (1, "oct"), -1 }, { s (1, "pos"), 40 }, { s (1, "unison"), 3 }, { s (1, "detune"), 26 }, { s (1, "level"), 56 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::spectral) }, { s (2, "route"), is (Route::direct) }, { s (2, "oct"), 1 }, { s (2, "pos"), 30 }, { s (2, "w1t"), is (Warp::lowCut) }, { s (2, "w1"), 40 }, { s (2, "level"), 0 },
        { f (0, "type"), is (FilterType::vowel) }, { f (0, "cutoff"), 140 }, { f (0, "reso"), 45 }, { f (0, "mix"), 80 },
        { e (0, "a"), 6 }, { e (0, "h"), 60 }, { e (0, "d"), 260 }, { e (0, "s"), 0 }, { e (0, "r"), 160 }, { e (1, "a"), 0 }, { e (1, "d"), 110 }, { e (1, "s"), 0 }, { e (1, "r"), 110 },
        { ids::macro (0), 35 }, { ids::macro (1), 40 }, { ids::macro (2), 35 }, { ids::macro (3), 0 }, { ids::macro (4), 35 }, { ids::macro (5), 50 }, { ids::macro (6), 25 },
        { x (Fx::drive, "on"), 1 }, { x (Fx::drive, "type"), is (DriveType::crush) }, { x (Fx::drive, "amount"), 0 }, { x (Fx::drive, "mix"), 60 },
        { x (Fx::eq, "on"), 1 }, { x (Fx::eq, "highgain"), 6 }, { x (Fx::eq, "highfreq"), 4000 },
        { x (Fx::delay, "on"), 1 }, { x (Fx::delay, "type"), is (DelayType::tape) }, { x (Fx::delay, "div"), div ("1/8 D") }, { x (Fx::delay, "feedback"), 40 }, { x (Fx::delay, "tone"), 0 }, { x (Fx::delay, "width"), 85 }, { x (Fx::delay, "duck"), 40 }, { x (Fx::delay, "mix"), 0 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), is (ReverbType::cathedral) }, { x (Fx::reverb, "decay"), 4.5f }, { x (Fx::reverb, "size"), 85 }, { x (Fx::reverb, "predelay"), 35 }, { x (Fx::reverb, "tone"), 10 }, { x (Fx::reverb, "duck"), 65 }, { x (Fx::reverb, "mix"), 0 },
        { x (Fx::width, "on"), 1 }, { x (Fx::width, "width"), 90 }, { x (Fx::width, "mono"), 220 },
        { x (Fx::comp, "on"), 1 }, { x (Fx::comp, "amount"), 45 }, { x (Fx::comp, "attack"), 0.8f }, { x (Fx::comp, "release"), 90 },
        { ids::voice ("drift"), 20 }, { ids::voice ("spread"), 25 }, { ids::outGain, 1.5f }, { ids::voice ("vel"), 45 }, { ids::voice ("warmth"), 30 } },
        [] (State& state)
        {
            content (state, 0, nullptr, nullptr, "Far Choir");
            content (state, 1, "Open Throat", nullptr, nullptr);
            content (state, 2, nullptr, "Whisper Room", nullptr);
            macros (state, { "Vowel", "Voice", "Length", "Crush", "Echo", "Space", "Breath" });
            route (state, srcMacro + 0, f (0, "cutoff"), 65);
            route (state, srcMacro + 1, s (1, "level"), 24, true);
            route (state, srcMacro + 2, e (0, "h"), 30);
            route (state, srcMacro + 2, e (0, "d"), 18);
            route (state, srcMacro + 2, e (0, "r"), 22);
            route (state, srcMacro + 3, x (Fx::drive, "amount"), 80);
            route (state, srcMacro + 4, x (Fx::delay, "mix"), 50);
            route (state, srcMacro + 5, x (Fx::reverb, "mix"), 62);
            route (state, srcMacro + 6, s (2, "level"), 45);
            route (state, srcEnv + 1, s (2, "level"), 32);
            route (state, srcEnv + 1, s (0, "fine"), -20);
            route (state, srcEnv + 1, f (0, "cutoff"), 8);
            route (state, srcRandom, f (0, "cutoff"), 22, true);
            route (state, srcRandom, s (1, "pos"), 25, true);
            route (state, srcRandom, s (2, "pos"), 30, true);
            route (state, srcVelocity, f (0, "cutoff"), 8);
            route (state, srcVelocity, s (2, "level"), 14);
            route (state, srcWheel, f (0, "cutoff"), 45);
            route (state, srcNote, s (2, "level"), -24);
        });
}

} // namespace stsynth::presets
