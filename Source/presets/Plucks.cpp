#include "Kit.h"

/*  Plucks: short on their own, so that patterns stay clear; what rings on is the echo and the room, each on its own macro. */

namespace stsynth::presets
{

void addPlucks (st::PresetManager& manager)
{
    // between triangle and saw, behind a filter that closes at once: for late and quiet patterns
    manager.addFactoryPreset ("Small Hours", "Plucks", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "pos"), 50 }, { s (0, "random"), 0 }, { s (0, "level"), 74 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "pos"), 46 }, { s (1, "random"), 0 }, { s (1, "fine"), 7 }, { s (1, "level"), 60 },
        { f (0, "type"), is (FilterType::low24) }, { f (0, "cutoff"), 260 }, { f (0, "reso"), 18 }, { f (0, "keys"), 55 },
        { e (0, "a"), 1 }, { e (0, "d"), 620 }, { e (0, "s"), 0 }, { e (0, "r"), 320 }, { e (1, "a"), 0 }, { e (1, "d"), 210 }, { e (1, "s"), 0 }, { e (1, "r"), 180 },
        { ids::macro (0), 35 }, { ids::macro (1), 40 }, { ids::macro (2), 35 }, { ids::macro (4), 45 }, { ids::macro (5), 30 },
        { ids::fx (Fx::chorus, "on"), 1 }, { ids::fx (Fx::chorus, "rate"), 0.4f }, { ids::fx (Fx::chorus, "mix"), 0 },
        { ids::fx (Fx::delay, "on"), 1 }, { ids::fx (Fx::delay, "div"), div ("1/8 D") }, { ids::fx (Fx::delay, "feedback"), 42 }, { ids::fx (Fx::delay, "tone"), -40 }, { ids::fx (Fx::delay, "mix"), 0 },
        { ids::fx (Fx::reverb, "on"), 1 }, { ids::fx (Fx::reverb, "type"), 1 }, { ids::fx (Fx::reverb, "decay"), 1.8f }, { ids::fx (Fx::reverb, "tone"), -20 }, { ids::fx (Fx::reverb, "mix"), 0 },
        { ids::fx (Fx::comp, "on"), 1 }, { ids::fx (Fx::comp, "amount"), 45 }, { ids::fx (Fx::comp, "attack"), 0.4f }, { ids::fx (Fx::comp, "release"), 90 },
        { ids::voice ("drift"), 25 }, { ids::voice ("vel"), 55 } },
        [] (State& state)
        {
            for (int i = 0; i < 2; ++i) content (state, i, "Basic Shapes", nullptr, nullptr);
            macros (state, { "Open", "Length", "Chorus", "Edge", "Echo", "Space" });
            route (state, srcMacro + 0, f (0, "cutoff"), 34);
            route (state, srcMacro + 1, e (0, "d"), 18);
            route (state, srcMacro + 1, e (0, "r"), 18);
            route (state, srcMacro + 1, e (1, "d"), 16);
            route (state, srcMacro + 2, ids::fx (Fx::chorus, "mix"), 75);
            route (state, srcMacro + 3, f (0, "reso"), 45);
            route (state, srcMacro + 3, s (0, "pos"), 16);
            route (state, srcMacro + 4, ids::fx (Fx::delay, "mix"), 48);
            route (state, srcMacro + 5, ids::fx (Fx::reverb, "mix"), 50);
            route (state, srcEnv + 1, f (0, "cutoff"), 28);
            route (state, srcVelocity, f (0, "cutoff"), 14);
            route (state, srcWheel, f (0, "cutoff"), 25);
        });

    // one sine through another at three and a half times its pitch: the ring of a glass, gone before it is warm
    manager.addFactoryPreset ("Cut Glass", "Plucks", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "route"), is (Route::direct) }, { s (0, "random"), 0 }, { s (0, "level"), 74 }, { s (0, "w1t"), is (Warp::fmB) }, { s (0, "w1"), 6 },
        { s (1, "type"), is (SourceType::wavetable) }, { s (1, "oct"), 1 }, { s (1, "semi"), 10 }, { s (1, "fine"), -31 }, { s (1, "random"), 0 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::wavetable) }, { s (2, "route"), is (Route::filter1) }, { s (2, "oct"), 1 }, { s (2, "unison"), 2 }, { s (2, "detune"), 20 }, { s (2, "random"), 20 }, { s (2, "level"), 48 }, { s (2, "w1t"), is (Warp::fmB) }, { s (2, "w1"), 26 },
        { f (0, "type"), is (FilterType::low24) }, { f (0, "cutoff"), 900 }, { f (0, "reso"), 5 }, { f (0, "keys"), 60 },
        { e (0, "a"), 0 }, { e (0, "d"), 480 }, { e (0, "s"), 0 }, { e (0, "r"), 260 }, { e (1, "a"), 0 }, { e (1, "d"), 260 }, { e (1, "s"), 0 }, { e (1, "r"), 200 },
        { ids::macro (0), 40 }, { ids::macro (1), 45 }, { ids::macro (2), 0 }, { ids::macro (3), 35 }, { ids::macro (4), 40 },
        { ids::fx (Fx::delay, "on"), 1 }, { ids::fx (Fx::delay, "div"), div ("1/8") }, { ids::fx (Fx::delay, "feedback"), 45 }, { ids::fx (Fx::delay, "tone"), 5 }, { ids::fx (Fx::delay, "width"), 100 }, { ids::fx (Fx::delay, "mix"), 0 },
        { ids::fx (Fx::reverb, "on"), 1 }, { ids::fx (Fx::reverb, "type"), 2 }, { ids::fx (Fx::reverb, "decay"), 2.4f }, { ids::fx (Fx::reverb, "tone"), 20 }, { ids::fx (Fx::reverb, "mix"), 0 },
        { ids::fx (Fx::comp, "on"), 1 }, { ids::fx (Fx::comp, "amount"), 35 }, { ids::fx (Fx::comp, "attack"), 0.5f },
        { ids::voice ("drift"), 5 }, { ids::outGain, -2 }, { ids::voice ("vel"), 55 } },
        [] (State& state)
        {
            for (int i = 0; i < 3; ++i) content (state, i, "Basic Shapes", nullptr, nullptr);
            macros (state, { "Shine", "Length", "Crack", "Echo", "Space" });
            route (state, srcMacro + 0, s (0, "w1"), 22);
            route (state, srcMacro + 0, f (0, "cutoff"), 36);
            route (state, srcMacro + 1, e (0, "d"), 20);
            route (state, srcMacro + 1, e (0, "r"), 20);
            route (state, srcMacro + 1, e (1, "d"), 14);
            route (state, srcMacro + 2, s (1, "coarse"), 5.5f);
            route (state, srcMacro + 2, s (2, "w1"), 25);
            route (state, srcMacro + 3, ids::fx (Fx::delay, "mix"), 48);
            route (state, srcMacro + 4, ids::fx (Fx::reverb, "mix"), 50);
            route (state, srcEnv + 1, s (0, "w1"), 18);
            route (state, srcEnv + 1, f (0, "cutoff"), 20);
            route (state, srcVelocity, s (0, "w1"), 14);
            route (state, srcWheel, s (0, "w1"), 18);
        });

    // a string that is really there: a few milliseconds of grit sent round a delay as long as the note's period
    manager.addFactoryPreset ("Taut String", "Plucks", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "pos"), 90 }, { s (0, "random"), 25 }, { s (0, "level"), 0 }, { s (0, "w1t"), is (Warp::highCut) }, { s (0, "w1"), 75 },
        { f (0, "type"), is (FilterType::combPlus) }, { f (0, "cutoff"), 261.63f }, { f (0, "reso"), 76 }, { f (0, "keys"), 100 },
        { f (1, "on"), 1 }, { f (1, "from"), 1 }, { f (1, "type"), is (FilterType::low12) }, { f (1, "cutoff"), 130 }, { f (1, "reso"), 5 }, { f (1, "keys"), 35 },
        { e (0, "a"), 0 }, { e (0, "d"), 5000 }, { e (0, "s"), 0 }, { e (0, "r"), 260 }, { e (0, "dc"), -20 }, { e (1, "a"), 0 }, { e (1, "d"), 420 }, { e (1, "s"), 0 }, { e (1, "r"), 300 },
        { e (2, "a"), 0 }, { e (2, "h"), 5 }, { e (2, "d"), 14 }, { e (2, "s"), 0 }, { e (2, "r"), 10 },
        { ids::macro (0), 45 }, { ids::macro (1), 65 }, { ids::macro (2), 55 }, { ids::macro (3), 30 }, { ids::macro (4), 25 }, { ids::macro (5), 35 },
        { ids::fx (Fx::eq, "on"), 1 }, { ids::fx (Fx::eq, "midfreq"), 260 }, { ids::fx (Fx::eq, "midq"), 0.8f }, { ids::fx (Fx::eq, "midgain"), 0 },
        { ids::fx (Fx::delay, "on"), 1 }, { ids::fx (Fx::delay, "div"), div ("1/8 D") }, { ids::fx (Fx::delay, "feedback"), 35 }, { ids::fx (Fx::delay, "mix"), 0 },
        { ids::fx (Fx::reverb, "on"), 1 }, { ids::fx (Fx::reverb, "type"), 0 }, { ids::fx (Fx::reverb, "decay"), 1.1f }, { ids::fx (Fx::reverb, "mix"), 0 },
        { ids::fx (Fx::comp, "on"), 1 }, { ids::fx (Fx::comp, "amount"), 45 }, { ids::fx (Fx::comp, "attack"), 0.3f }, { ids::fx (Fx::comp, "release"), 70 },
        { ids::voice ("drift"), 10 }, { ids::voice ("spread"), 25 }, { ids::voice ("vel"), 50 }, { ids::outGain, 2 } },
        [] (State& state)
        {
            content (state, 0, "Sand Grain", nullptr, nullptr);
            macros (state, { "Ring", "Pick", "Open", "Body", "Echo", "Space" });
            route (state, srcMacro + 0, f (0, "reso"), 22);
            route (state, srcMacro + 0, e (0, "r"), 25);
            route (state, srcMacro + 1, s (0, "w1"), -48);
            route (state, srcMacro + 2, f (1, "cutoff"), 40);
            route (state, srcMacro + 3, ids::fx (Fx::eq, "midgain"), 28);
            route (state, srcMacro + 4, ids::fx (Fx::delay, "mix"), 48);
            route (state, srcMacro + 5, ids::fx (Fx::reverb, "mix"), 50);
            route (state, srcEnv + 2, s (0, "level"), 100);
            route (state, srcEnv + 1, f (1, "cutoff"), 14);
            route (state, srcVelocity, f (1, "cutoff"), 14);
            route (state, srcVelocity, s (0, "w1"), -10);
            route (state, srcWheel, f (0, "reso"), -55);      // a hand on the string
        });

    // pairs of wires over a wooden box out on the porch, struck with light hammers that Bounce leaves on the string; a loose nail buzzes along
    manager.addFactoryPreset ("Porch Strings", "Plucks", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "pos"), 14 }, { s (0, "unison"), 2 }, { s (0, "detune"), 16 }, { s (0, "blend"), 100 }, { s (0, "random"), 25 }, { s (0, "level"), 78 }, { s (0, "w1t"), is (Warp::drive) },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "route"), is (Route::filter2) }, { s (1, "pos"), 8 }, { s (1, "unison"), 2 }, { s (1, "detune"), 20 }, { s (1, "blend"), 100 }, { s (1, "random"), 25 }, { s (1, "level"), 0 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 420 }, { f (0, "reso"), 6 }, { f (0, "keys"), 45 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low24) }, { f (1, "cutoff"), 40 }, { f (1, "reso"), 5 }, { f (1, "keys"), 45 },
        { e (0, "a"), 0 }, { e (0, "d"), 1700 }, { e (0, "s"), 0 }, { e (0, "r"), 420 }, { e (0, "dc"), -60 }, { e (1, "a"), 900 }, { e (1, "ac"), -40 }, { e (1, "s"), 100 }, { e (1, "r"), 500 },
        { l (0, "shape"), is (LfoShape::saw) }, { l (0, "div"), div ("1/16") },
        { ids::macro (0), 55 }, { ids::macro (1), 45 }, { ids::macro (2), 10 }, { ids::macro (3), 30 }, { ids::macro (4), 45 }, { ids::macro (5), 20 }, { ids::macro (6), 30 },
        { ids::fx (Fx::eq, "on"), 1 }, { ids::fx (Fx::eq, "midfreq"), 230 }, { ids::fx (Fx::eq, "midq"), 1.6f }, { ids::fx (Fx::eq, "midgain"), -3 },
        { ids::fx (Fx::comp, "on"), 1 }, { ids::fx (Fx::comp, "amount"), 35 }, { ids::fx (Fx::comp, "attack"), 0.4f }, { ids::fx (Fx::comp, "release"), 80 },
        { ids::fx (Fx::delay, "on"), 1 }, { ids::fx (Fx::delay, "div"), div ("1/4 T") }, { ids::fx (Fx::delay, "feedback"), 38 }, { ids::fx (Fx::delay, "tone"), -20 }, { ids::fx (Fx::delay, "mix"), 0 },
        { ids::fx (Fx::reverb, "on"), 1 }, { ids::fx (Fx::reverb, "type"), 6 }, { ids::fx (Fx::reverb, "decay"), 1.2f }, { ids::fx (Fx::reverb, "mix"), 0 },
        { ids::voice ("drift"), 20 }, { ids::voice ("spread"), 45 }, { ids::voice ("vel"), 60 }, { ids::voice ("quality"), 0 }, { ids::outGain, 0.5f } },
        [] (State& state)
        {
            for (int i : { 0, 1 }) { content (state, i, "Struck Wire", nullptr, nullptr); route (state, srcEnv + 1, s (i, "pos"), 62); }
            macros (state, { "Bright", "Box", "Buzz", "Bounce", "Length", "Echo", "Space" });
            route (state, srcMacro + 0, f (0, "cutoff"), 44);
            route (state, srcMacro + 1, ids::fx (Fx::eq, "midgain"), 55);
            route (state, srcMacro + 2, s (0, "w1"), 85);
            route (state, srcMacro + 3, s (1, "level"), 95);
            route (state, srcLfo + 0, f (1, "cutoff"), 68);
            route (state, srcMacro + 4, e (0, "d"), 15, true);
            route (state, srcMacro + 4, e (0, "r"), 15, true);
            route (state, srcMacro + 5, ids::fx (Fx::delay, "mix"), 48);
            route (state, srcMacro + 6, ids::fx (Fx::reverb, "mix"), 55);
            route (state, srcVelocity, f (0, "cutoff"), 14);
            route (state, srcVelocity, s (0, "pos"), -10);
            route (state, srcWheel, s (1, "level"), 60);
        });

    // a wall of saws that opens for a quarter of a second
    manager.addFactoryPreset ("Wide Avenue", "Plucks", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "pos"), 66.7f }, { s (0, "unison"), 7 }, { s (0, "detune"), 34 }, { s (0, "blend"), 78 }, { s (0, "level"), 72 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "oct"), 1 }, { s (1, "pos"), 66.7f }, { s (1, "unison"), 5 }, { s (1, "detune"), 38 }, { s (1, "blend"), 90 }, { s (1, "level"), 50 },
        { ids::sub ("on"), 1 }, { ids::sub ("level"), 34 }, { ids::sub ("route"), is (Route::filter1) },
        { f (0, "type"), is (FilterType::low24) }, { f (0, "cutoff"), 110 }, { f (0, "reso"), 20 }, { f (0, "keys"), 45 },
        { e (0, "a"), 1 }, { e (0, "d"), 700 }, { e (0, "s"), 0 }, { e (0, "r"), 260 }, { e (1, "a"), 0 }, { e (1, "d"), 300 }, { e (1, "s"), 0 }, { e (1, "r"), 240 },
        { ids::macro (0), 65 }, { ids::macro (1), 40 }, { ids::macro (2), 40 }, { ids::macro (4), 35 }, { ids::macro (5), 40 },
        { ids::fx (Fx::eq, "on"), 1 }, { ids::fx (Fx::eq, "highfreq"), 4500 }, { ids::fx (Fx::eq, "highgain"), 0 },
        { ids::fx (Fx::delay, "on"), 1 }, { ids::fx (Fx::delay, "div"), div ("1/8 D") }, { ids::fx (Fx::delay, "feedback"), 40 }, { ids::fx (Fx::delay, "width"), 90 }, { ids::fx (Fx::delay, "mix"), 0 },
        { ids::fx (Fx::reverb, "on"), 1 }, { ids::fx (Fx::reverb, "decay"), 2.6f }, { ids::fx (Fx::reverb, "mix"), 0 },
        { ids::fx (Fx::width, "on"), 1 }, { ids::fx (Fx::width, "width"), 100 }, { ids::fx (Fx::width, "mono"), 140 },
        { ids::fx (Fx::comp, "on"), 1 }, { ids::fx (Fx::comp, "amount"), 40 }, { ids::fx (Fx::comp, "attack"), 1 },
        { ids::voice ("voices"), 7 }, { ids::voice ("drift"), 15 }, { ids::outGain, -1 }, { ids::voice ("vel"), 45 }, { ids::voice ("quality"), 0 } },
        [] (State& state)
        {
            for (int i = 0; i < 2; ++i) content (state, i, "Basic Shapes", nullptr, nullptr);
            macros (state, { "Open", "Wide", "Length", "Air", "Echo", "Space" });
            route (state, srcMacro + 0, f (0, "cutoff"), 40);
            route (state, srcMacro + 1, s (0, "detune"), 34);
            route (state, srcMacro + 1, s (1, "detune"), 34);
            route (state, srcMacro + 1, ids::fx (Fx::width, "width"), 25);
            route (state, srcMacro + 2, e (0, "d"), 16);
            route (state, srcMacro + 2, e (1, "d"), 24);
            route (state, srcMacro + 3, ids::fx (Fx::eq, "highgain"), 34);
            route (state, srcMacro + 4, ids::fx (Fx::delay, "mix"), 48);
            route (state, srcMacro + 5, ids::fx (Fx::reverb, "mix"), 52);
            route (state, srcEnv + 1, f (0, "cutoff"), 34);
            route (state, srcVelocity, f (0, "cutoff"), 14);
            route (state, srcWheel, f (0, "cutoff"), 25);
        });

    // a bamboo tube under a soft mallet: noise goes into a comb that answers with odd partials, as a tube does that is closed at one end.
    // Rattle shakes the tube for as long as the key is down: its LFO counts only as far as it rises above what Env 4 holds it down by
    manager.addFactoryPreset ("Bamboo Court", "Plucks", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "route"), is (Route::direct) }, { s (0, "pos"), 4 }, { s (0, "random"), 0 }, { s (0, "level"), 0 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "route"), is (Route::filter1) }, { s (1, "pos"), 85 }, { s (1, "random"), 30 }, { s (1, "level"), 0 }, { s (1, "w1t"), is (Warp::highCut) }, { s (1, "w1"), 62 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::wavetable) }, { s (2, "route"), is (Route::filter1) }, { s (2, "pos"), 70 }, { s (2, "random"), 100 }, { s (2, "level"), 0 }, { s (2, "w1t"), is (Warp::highCut) }, { s (2, "w1"), 55 },
        { f (0, "type"), is (FilterType::combMinus) }, { f (0, "cutoff"), 261.63f }, { f (0, "reso"), 62 }, { f (0, "keys"), 100 },
        { e (0, "a"), 0 }, { e (0, "d"), 900 }, { e (0, "s"), 0 }, { e (0, "r"), 300 }, { e (1, "a"), 1 }, { e (1, "d"), 420 }, { e (1, "s"), 0 }, { e (1, "r"), 260 },
        { e (2, "a"), 0 }, { e (2, "h"), 4 }, { e (2, "d"), 22 }, { e (2, "s"), 0 }, { e (2, "r"), 12 }, { e (3, "a"), 0 }, { e (3, "s"), 100 }, { e (3, "r"), 2000 },
        { l (0, "div"), div ("1/16") }, { l (0, "phase"), 20 },
        { ids::macro (0), 45 }, { ids::macro (1), 40 }, { ids::macro (2), 35 }, { ids::macro (3), 25 }, { ids::macro (4), 0 }, { ids::macro (5), 35 },
        { ids::fx (Fx::drive, "on"), 1 }, { ids::fx (Fx::drive, "type"), is (DriveType::tape) }, { ids::fx (Fx::drive, "amount"), 5 },
        { ids::fx (Fx::comp, "on"), 1 }, { ids::fx (Fx::comp, "amount"), 30 }, { ids::fx (Fx::comp, "attack"), 0.4f }, { ids::fx (Fx::comp, "release"), 70 },
        { ids::fx (Fx::delay, "on"), 1 }, { ids::fx (Fx::delay, "div"), div ("1/8 D") }, { ids::fx (Fx::delay, "feedback"), 35 }, { ids::fx (Fx::delay, "tone"), -45 }, { ids::fx (Fx::delay, "mix"), 0 },
        { ids::fx (Fx::reverb, "on"), 1 }, { ids::fx (Fx::reverb, "type"), 0 }, { ids::fx (Fx::reverb, "decay"), 1.3f }, { ids::fx (Fx::reverb, "tone"), -15 }, { ids::fx (Fx::reverb, "mix"), 0 },
        { ids::voice ("drift"), 12 }, { ids::voice ("spread"), 45 }, { ids::outGain, 4 }, { ids::voice ("vel"), 65 } },
        [] (State& state)
        {
            content (state, 0, "Basic Shapes", nullptr, nullptr);
            for (int i : { 1, 2 }) content (state, i, "Sand Grain", nullptr, nullptr);
            shape (state, 0, { { 0, 1, -0.6f }, { 0.45f, 0, 0 }, { 0.5f, 0.7f, -0.6f }, { 0.95f, 0, 0 }, { 1, 1, 0 } });
            macros (state, { "Mallet", "Length", "Rattle", "Warmth", "Echo", "Space" });
            route (state, srcEnv + 1, s (0, "level"), 74);
            route (state, srcEnv + 2, s (1, "level"), 80);
            route (state, srcEnv + 2, s (0, "coarse"), 5);
            route (state, srcLfo + 0, s (2, "level"), 75);
            route (state, srcEnv + 3, s (2, "level"), -75);
            route (state, srcMacro + 0, s (1, "w1"), -42);
            route (state, srcMacro + 1, e (0, "d"), 18);
            route (state, srcMacro + 1, e (0, "r"), 22);
            route (state, srcMacro + 1, e (1, "d"), 24);
            route (state, srcMacro + 1, f (0, "reso"), 25);
            route (state, srcMacro + 2, s (2, "level"), 75);
            route (state, srcMacro + 2, e (0, "s"), 60);
            route (state, srcMacro + 3, ids::fx (Fx::drive, "amount"), 70);
            route (state, srcMacro + 3, s (0, "pos"), 16);
            route (state, srcMacro + 4, ids::fx (Fx::delay, "mix"), 48);
            route (state, srcMacro + 5, ids::fx (Fx::reverb, "mix"), 55);
            route (state, srcVelocity, s (1, "w1"), -18);
            route (state, srcWheel, s (2, "level"), 60);
            route (state, srcWheel, e (0, "s"), 40);
        });

    // drops falling up a staircase: the pitch closes behind each of them
    manager.addFactoryPreset ("Water Stairs", "Plucks", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "route"), is (Route::direct) }, { s (0, "coarse"), 5 }, { s (0, "random"), 0 }, { s (0, "level"), 82 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::granular) }, { s (1, "route"), is (Route::filter1) }, { s (1, "pos"), 40 }, { s (1, "grains"), 5 }, { s (1, "size"), 45 }, { s (1, "spray"), 70 }, { s (1, "level"), 0 },
        { f (0, "type"), is (FilterType::high12) }, { f (0, "cutoff"), 700 }, { f (0, "reso"), 10 }, { f (0, "keys"), 50 },
        { e (0, "a"), 3 }, { e (0, "d"), 300 }, { e (0, "s"), 0 }, { e (0, "r"), 160 }, { e (0, "dc"), -35 }, { e (1, "a"), 70 }, { e (1, "ac"), 45 }, { e (1, "s"), 100 }, { e (1, "r"), 500 },
        { ids::macro (0), 35 }, { ids::macro (1), 30 }, { ids::macro (2), 45 }, { ids::macro (3), 45 }, { ids::macro (4), 45 },
        { ids::fx (Fx::delay, "on"), 1 }, { ids::fx (Fx::delay, "div"), div ("1/16 T") }, { ids::fx (Fx::delay, "feedback"), 25 }, { ids::fx (Fx::delay, "tone"), 10 }, { ids::fx (Fx::delay, "width"), 100 }, { ids::fx (Fx::delay, "mix"), 0 },
        { ids::fx (Fx::reverb, "on"), 1 }, { ids::fx (Fx::reverb, "type"), 1 }, { ids::fx (Fx::reverb, "decay"), 2.2f }, { ids::fx (Fx::reverb, "mix"), 0 },
        { ids::voice ("drift"), 15 }, { ids::voice ("spread"), 60 }, { ids::voice ("vel"), 55 }, { ids::outGain, -1.3f } },
        [] (State& state)
        {
            content (state, 0, "Basic Shapes", nullptr, nullptr);
            content (state, 1, nullptr, nullptr, "Rain Glass");
            macros (state, { "Drip", "Splash", "Ripple", "Echo", "Space" });
            route (state, srcMacro + 0, e (1, "a"), 22);
            route (state, srcMacro + 0, e (0, "d"), 16);
            route (state, srcMacro + 1, s (1, "level"), 85);
            route (state, srcMacro + 2, ids::fx (Fx::delay, "feedback"), 60);
            route (state, srcMacro + 3, ids::fx (Fx::delay, "mix"), 55);
            route (state, srcMacro + 4, ids::fx (Fx::reverb, "mix"), 55);
            route (state, srcEnv + 1, s (0, "coarse"), 7.3f);
            route (state, srcRandom, s (1, "pos"), 40, true);
            route (state, srcVelocity, s (0, "pos"), 14);
            route (state, srcWheel, s (1, "level"), 50);
        });

    // struck ice in a very large place: partials pulled apart, and a tail longer than the pattern
    manager.addFactoryPreset ("Frozen Spark", "Plucks", List {
        { s (0, "type"), is (SourceType::spectral) }, { s (0, "route"), is (Route::filter1) }, { s (0, "pos"), 0 }, { s (0, "unison"), 2 }, { s (0, "detune"), 14 }, { s (0, "level"), 78 }, { s (0, "w1t"), is (Warp::stretch) }, { s (0, "w1"), 10 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::spectral) }, { s (1, "route"), is (Route::filter1) }, { s (1, "oct"), 1 }, { s (1, "pos"), 20 }, { s (1, "level"), 48 }, { s (1, "w1t"), is (Warp::stretch) }, { s (1, "w1"), 10 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 330 }, { f (0, "reso"), 5 }, { f (0, "keys"), 40 },
        { e (0, "a"), 0 }, { e (0, "d"), 1500 }, { e (0, "s"), 0 }, { e (0, "r"), 700 }, { e (1, "a"), 900 }, { e (1, "ac"), -40 }, { e (1, "s"), 100 }, { e (1, "r"), 900 },
        { ids::macro (0), 35 }, { ids::macro (1), 45 }, { ids::macro (2), 40 }, { ids::macro (3), 60 }, { ids::macro (4), 55 },
        { ids::fx (Fx::delay, "on"), 1 }, { ids::fx (Fx::delay, "div"), div ("1/4 D") }, { ids::fx (Fx::delay, "feedback"), 50 }, { ids::fx (Fx::delay, "mix"), 0 },
        { ids::fx (Fx::reverb, "on"), 1 }, { ids::fx (Fx::reverb, "type"), 4 }, { ids::fx (Fx::reverb, "decay"), 5 }, { ids::fx (Fx::reverb, "size"), 80 }, { ids::fx (Fx::reverb, "tone"), 10 }, { ids::fx (Fx::reverb, "mix"), 0 },
        { ids::fx (Fx::width, "on"), 1 }, { ids::fx (Fx::width, "width"), 100 }, { ids::fx (Fx::width, "mono"), 140 },
        { ids::fx (Fx::comp, "on"), 1 }, { ids::fx (Fx::comp, "amount"), 35 }, { ids::fx (Fx::comp, "attack"), 0.5f }, { ids::fx (Fx::comp, "release"), 120 },
        { ids::voice ("drift"), 15 }, { ids::voice ("spread"), 40 }, { ids::voice ("vel"), 55 }, { ids::voice ("quality"), 0 } },
        [] (State& state)
        {
            content (state, 0, nullptr, "Frozen Keys", nullptr);
            content (state, 1, nullptr, "Bell Meadow", nullptr);
            macros (state, { "Ice", "Bells", "Length", "Bright", "Space" });
            route (state, srcMacro + 0, s (0, "w1"), 60);
            route (state, srcMacro + 0, s (1, "w1"), 60);
            route (state, srcMacro + 1, s (1, "level"), 50, true);
            route (state, srcMacro + 2, e (0, "d"), 12, true);
            route (state, srcMacro + 2, e (0, "r"), 12, true);
            route (state, srcMacro + 3, f (0, "cutoff"), 40);
            route (state, srcMacro + 4, ids::fx (Fx::reverb, "mix"), 70);
            route (state, srcMacro + 4, ids::fx (Fx::delay, "mix"), 20);
            route (state, srcEnv + 1, s (0, "pos"), 75);
            route (state, srcEnv + 1, s (1, "pos"), 30);
            route (state, srcVelocity, f (0, "cutoff"), 14);
            route (state, srcWheel, s (0, "w1"), 30);
        });

    // torn up and thrown: every note takes its crumbs from another place in the recording
    manager.addFactoryPreset ("Paper Confetti", "Plucks", List {
        { s (0, "type"), is (SourceType::granular) }, { s (0, "route"), is (Route::filter1) }, { s (0, "oct"), 1 }, { s (0, "pos"), 50 }, { s (0, "grains"), 7 }, { s (0, "size"), 26 }, { s (0, "spray"), 40 }, { s (0, "detune"), 10 }, { s (0, "level"), 86 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::granular) }, { s (1, "route"), is (Route::filter1) }, { s (1, "pos"), 0 }, { s (1, "grains"), 5 }, { s (1, "size"), 38 }, { s (1, "spray"), 30 }, { s (1, "level"), 40 },
        { f (0, "type"), is (FilterType::high12) }, { f (0, "cutoff"), 180 }, { f (0, "reso"), 5 }, { f (0, "keys"), 50 },
        { e (0, "a"), 0 }, { e (0, "d"), 420 }, { e (0, "s"), 0 }, { e (0, "r"), 260 },
        { ids::macro (0), 35 }, { ids::macro (1), 30 }, { ids::macro (2), 45 }, { ids::macro (3), 45 }, { ids::macro (4), 40 }, { ids::macro (5), 35 },
        { ids::fx (Fx::comp, "on"), 1 }, { ids::fx (Fx::comp, "amount"), 45 }, { ids::fx (Fx::comp, "attack"), 0.5f },
        { ids::fx (Fx::delay, "on"), 1 }, { ids::fx (Fx::delay, "div"), div ("1/16 D") }, { ids::fx (Fx::delay, "feedback"), 52 }, { ids::fx (Fx::delay, "width"), 100 }, { ids::fx (Fx::delay, "tone"), 0 }, { ids::fx (Fx::delay, "mix"), 0 },
        { ids::fx (Fx::reverb, "on"), 1 }, { ids::fx (Fx::reverb, "type"), 6 }, { ids::fx (Fx::reverb, "decay"), 1.4f }, { ids::fx (Fx::reverb, "mix"), 0 },
        { f (1, "on"), 1 }, { f (1, "from"), 1 }, { f (1, "type"), is (FilterType::band12) }, { f (1, "cutoff"), 1500 }, { f (1, "reso"), 40 }, { f (1, "mix"), 0 }, { l (0, "shape"), is (LfoShape::steps) }, { l (0, "div"), div ("1/8") },
        { ids::voice ("drift"), 20 }, { ids::voice ("spread"), 70 }, { ids::outGain, 1.2f }, { ids::voice ("vel"), 50 }, { ids::voice ("quality"), 0 } },
        [] (State& state)
        {
            content (state, 0, nullptr, nullptr, "Rain Glass");
            content (state, 1, nullptr, nullptr, "Nylon Garden");
            macros (state, { "Scatter", "Crumbs", "Tone", "Length", "Echo", "Space" });
            route (state, srcMacro + 0, s (0, "spray"), 60);
            route (state, srcMacro + 0, s (0, "detune"), 60);
            route (state, srcMacro + 1, s (0, "size"), -40);
            route (state, srcMacro + 1, s (1, "size"), -35);
            route (state, srcMacro + 2, s (1, "level"), 50);
            route (state, srcMacro + 3, e (0, "d"), 12, true);
            route (state, srcMacro + 3, e (0, "r"), 12, true);
            route (state, srcMacro + 4, ids::fx (Fx::delay, "mix"), 50);
            route (state, srcMacro + 5, ids::fx (Fx::reverb, "mix"), 55);
            route (state, srcRandom, s (0, "pos"), 45, true);
            route (state, srcVelocity, f (0, "cutoff"), -8);
            route (state, srcWheel, s (0, "spray"), 50);
            route (state, srcMacro + 0, f (1, "mix"), 100);
            route (state, srcLfo + 0, f (1, "cutoff"), 26, true);
            route (state, srcWheel, f (1, "mix"), 50);
            route (state, srcLfo + 0, s (0, "pan"), 35, true);
        });

    // cut from a choir with scissors: every note another vowel
    manager.addFactoryPreset ("Chopped Choir", "Plucks", List {
        { s (0, "type"), is (SourceType::sample) }, { s (0, "route"), is (Route::filter1) }, { s (0, "pos"), 34 }, { s (0, "level"), 76 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "route"), is (Route::filter1) }, { s (1, "oct"), -1 }, { s (1, "pos"), 40 }, { s (1, "unison"), 3 }, { s (1, "detune"), 26 }, { s (1, "level"), 56 },
        { f (0, "type"), is (FilterType::vowel) }, { f (0, "cutoff"), 140 }, { f (0, "reso"), 45 }, { f (0, "mix"), 70 },
        { e (0, "a"), 6 }, { e (0, "h"), 60 }, { e (0, "d"), 240 }, { e (0, "s"), 0 }, { e (0, "r"), 120 }, { e (1, "a"), 0 }, { e (1, "d"), 150 }, { e (1, "s"), 0 }, { e (1, "r"), 120 },
        { ids::macro (0), 35 }, { ids::macro (1), 40 }, { ids::macro (2), 35 }, { ids::macro (3), 0 }, { ids::macro (4), 40 }, { ids::macro (5), 40 },
        { ids::fx (Fx::drive, "on"), 1 }, { ids::fx (Fx::drive, "type"), is (DriveType::crush) }, { ids::fx (Fx::drive, "amount"), 0 }, { ids::fx (Fx::drive, "mix"), 60 },
        { ids::fx (Fx::delay, "on"), 1 }, { ids::fx (Fx::delay, "div"), div ("1/8 D") }, { ids::fx (Fx::delay, "feedback"), 38 }, { ids::fx (Fx::delay, "width"), 90 }, { ids::fx (Fx::delay, "mix"), 0 },
        { ids::fx (Fx::reverb, "on"), 1 }, { ids::fx (Fx::reverb, "type"), 2 }, { ids::fx (Fx::reverb, "decay"), 2 }, { ids::fx (Fx::reverb, "mix"), 0 },
        { ids::fx (Fx::width, "on"), 1 }, { ids::fx (Fx::width, "width"), 100 }, { ids::fx (Fx::width, "mono"), 140 },
        { ids::fx (Fx::comp, "on"), 1 }, { ids::fx (Fx::comp, "amount"), 45 }, { ids::fx (Fx::comp, "attack"), 0.8f }, { ids::fx (Fx::comp, "release"), 90 },
        { ids::voice ("drift"), 20 }, { ids::voice ("spread"), 30 }, { ids::outGain, 1.5f }, { ids::voice ("vel"), 45 } },
        [] (State& state)
        {
            content (state, 0, nullptr, nullptr, "Far Choir");
            content (state, 1, "Open Throat", nullptr, nullptr);
            macros (state, { "Vowel", "Voice", "Length", "Crush", "Echo", "Space" });
            route (state, srcMacro + 0, f (0, "cutoff"), 55);
            route (state, srcMacro + 1, s (1, "level"), 24, true);
            route (state, srcMacro + 2, e (0, "h"), 30);
            route (state, srcMacro + 2, e (0, "d"), 18);
            route (state, srcMacro + 2, e (0, "r"), 22);
            route (state, srcMacro + 3, ids::fx (Fx::drive, "amount"), 80);
            route (state, srcMacro + 4, ids::fx (Fx::delay, "mix"), 48);
            route (state, srcMacro + 5, ids::fx (Fx::reverb, "mix"), 55);
            route (state, srcRandom, f (0, "cutoff"), 22, true);
            route (state, srcRandom, s (1, "pos"), 25, true);
            route (state, srcEnv + 1, s (0, "fine"), -20);
            route (state, srcVelocity, f (0, "cutoff"), 8);
            route (state, srcWheel, f (0, "cutoff"), 35);
        });
}

} // namespace stsynth::presets
