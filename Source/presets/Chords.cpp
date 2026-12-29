#include "Kit.h"

/*  One key, one chord. The eight chords of a preset lie on the white keys C1 to C2, every other key plays the chord of its step in the
    scale. No sub oscillators here: each note of a chord would bring one of its own. */

namespace stsynth::presets
{

static juce::String x (Fx effect, const char* p) { return ids::fx (effect, p); }

void addChords (st::PresetManager& manager)
{
    // electric keys after midnight: a lazy hand, a tine that rings in front, a slow swing from side to side, and rain on the window
    manager.addFactoryPreset ("Midnight Kitchen", "Chords", List {
        { ids::chord ("one"), 1 }, { ids::key, 3 }, { ids::scale, 0 }, { ids::chord ("size"), 1 }, { ids::chord ("spread"), 45 }, { ids::strum ("time"), 48 }, { ids::strum ("lean"), -30 }, { ids::strum ("loose"), 40 }, { ids::strum ("slope"), 10 },
        { s (0, "type"), is (SourceType::sample) }, { s (0, "level"), 82 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "route"), is (Route::filter2) }, { s (1, "oct"), 2 }, { s (1, "pos"), 34 }, { s (1, "random"), 0 }, { s (1, "level"), 12 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::sample) }, { s (2, "route"), is (Route::direct) }, { s (2, "keys"), 0 }, { s (2, "oct"), -1 }, { s (2, "pos"), 30 }, { s (2, "loop"), is (Loop::pingPong) }, { s (2, "lstart"), 10 }, { s (2, "lend"), 88 }, { s (2, "w1t"), is (Warp::highCut) }, { s (2, "w1"), 30 }, { s (2, "level"), 0 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 330 }, { f (0, "reso"), 8 }, { f (0, "keys"), 40 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low24) }, { f (1, "cutoff"), 90 }, { f (1, "reso"), 0 }, { f (1, "keys"), 60 },
        { e (0, "a"), 1 }, { e (0, "d"), 5200 }, { e (0, "s"), 20 }, { e (0, "r"), 320 },
        { e (1, "a"), 1 }, { e (1, "d"), 520 }, { e (1, "s"), 0 }, { e (1, "r"), 200 },
        { l (0, "shape"), is (LfoShape::sine) }, { l (0, "sync"), 0 }, { l (0, "rate"), 1.1f }, { l (0, "voice"), 0 }, { l (0, "mode"), is (LfoMode::free) },
        { x (Fx::drive, "on"), 1 }, { x (Fx::drive, "type"), is (DriveType::tube) }, { x (Fx::drive, "amount"), 10 }, { x (Fx::drive, "tone"), 12 },
        { x (Fx::phaser, "on"), 1 }, { x (Fx::phaser, "rate"), 0.21f }, { x (Fx::phaser, "depth"), 60 }, { x (Fx::phaser, "centre"), 1200 }, { x (Fx::phaser, "feedback"), 35 }, { x (Fx::phaser, "mix"), 14 },
        { x (Fx::chorus, "on"), 1 }, { x (Fx::chorus, "type"), is (ChorusType::vintage) }, { x (Fx::chorus, "rate"), 0.6f }, { x (Fx::chorus, "depth"), 40 }, { x (Fx::chorus, "delay"), 5 }, { x (Fx::chorus, "mix"), 0 },
        { x (Fx::delay, "on"), 1 }, { x (Fx::delay, "type"), is (DelayType::bucket) }, { x (Fx::delay, "div"), div ("1/4 T") }, { x (Fx::delay, "feedback"), 38 }, { x (Fx::delay, "tone"), 5 }, { x (Fx::delay, "width"), 75 }, { x (Fx::delay, "duck"), 45 }, { x (Fx::delay, "mix"), 0 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), is (ReverbType::chamber) }, { x (Fx::reverb, "decay"), 2.4f }, { x (Fx::reverb, "size"), 60 }, { x (Fx::reverb, "predelay"), 18 }, { x (Fx::reverb, "tone"), 5 }, { x (Fx::reverb, "duck"), 30 }, { x (Fx::reverb, "mix"), 0 },
        { x (Fx::eq, "on"), 1 }, { x (Fx::eq, "highgain"), 2 }, { x (Fx::eq, "highfreq"), 3000 }, { x (Fx::eq, "midfreq"), 280 }, { x (Fx::eq, "midq"), 0.7f }, { x (Fx::eq, "midgain"), -2.5f }, { x (Fx::width, "on"), 1 }, { x (Fx::width, "width"), 125 }, { x (Fx::width, "mono"), 160 },
        { ids::macro (0), 65 }, { ids::macro (1), 50 }, { ids::macro (2), 35 }, { ids::macro (3), 25 }, { ids::macro (4), 25 }, { ids::macro (5), 45 }, { ids::macro (6), 30 },
        { ids::voice ("voices"), 14 }, { ids::voice ("drift"), 12 }, { ids::voice ("vel"), 65 }, { ids::voice ("quality"), 0 }, { ids::voice ("warmth"), 35 }, { x (Fx::comp, "on"), 1 }, { x (Fx::comp, "amount"), 28 }, { x (Fx::comp, "attack"), 1.5f }, { x (Fx::comp, "release"), 150 }, { ids::outGain, -2.2f } },
        [] (State& state)
        {
            content (state, 0, nullptr, nullptr, "Amber Keys");
            content (state, 1, "Glass Ratio", nullptr, nullptr);
            content (state, 2, nullptr, nullptr, "Rain Glass");
            macros (state, { "Open", "Tine", "Swirl", "Grit", "Echo", "Space", "Rain" });
            route (state, srcEnv + 1, f (1, "cutoff"), 70);
            route (state, srcVelocity, f (0, "cutoff"), 28);
            route (state, srcVelocity, s (1, "pos"), 22);
            route (state, srcVelocity, s (1, "level"), 40);
            route (state, srcLfo + 0, s (0, "pan"), 20, true);
            route (state, srcLfo + 0, s (1, "pan"), -30, true);
            route (state, srcRandom, s (2, "pos"), 25, true);
            route (state, srcRandom, s (2, "pan"), 40, true);
            route (state, srcMacro + 0, f (0, "cutoff"), 36);
            route (state, srcMacro + 1, s (1, "level"), 46);
            route (state, srcMacro + 2, x (Fx::chorus, "mix"), 75);
            route (state, srcMacro + 2, x (Fx::chorus, "depth"), 35);
            route (state, srcMacro + 3, x (Fx::drive, "amount"), 62);
            route (state, srcMacro + 4, x (Fx::delay, "mix"), 48);
            route (state, srcMacro + 5, x (Fx::reverb, "mix"), 50);
            route (state, srcMacro + 6, s (2, "level"), 62);
            route (state, srcWheel, x (Fx::phaser, "mix"), 46);
            route (state, srcWheel, l (0, "rate"), 18);
            Patch::writeChords (state, { chord (8, 8, { 8, 0, 3, 7, 10 }), chord (7, 7, { 7, 11, 5, 3 }), chord (0, 0, { 0, 3, 7, 10, 2 }), chord (10, 10, { 10, 1, 5, 8, 0 }),
                                         chord (3, 3, { 3, 7, 1, 0 }), chord (5, 5, { 5, 8, 0, 3, 10 }), chord (10, 10, { 10, 3, 8, 0, 7 }), chord (3, 3, { 3, 7, 10, 2, 5 }) });
            route (state, srcMacro + 0, x (Fx::eq, "highgain"), 16);
        });

    // a hand across nylon strings: nails when it is quick, flesh when it is soft; what the strings leave in the air stays behind as grains
    manager.addFactoryPreset ("Nylon Hands", "Chords", List {
        { ids::chord ("one"), 1 }, { ids::key, 4 }, { ids::scale, 1 }, { ids::chord ("size"), 1 }, { ids::chord ("spread"), 70 }, { ids::chord ("double"), 1 }, { ids::strum ("time"), 95 }, { ids::strum ("lean"), -25 }, { ids::strum ("loose"), 50 }, { ids::strum ("slope"), -15 },
        { s (0, "type"), is (SourceType::sample) }, { s (0, "level"), 84 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::granular) }, { s (1, "route"), is (Route::filter2) }, { s (1, "oct"), 1 }, { s (1, "pos"), 22 }, { s (1, "size"), 170 }, { s (1, "spray"), 45 }, { s (1, "grains"), 6 }, { s (1, "detune"), 15 }, { s (1, "level"), 0 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::wavetable) }, { s (2, "pos"), 60 }, { s (2, "random"), 40 }, { s (2, "w1t"), is (Warp::lowCut) }, { s (2, "w1"), 52 }, { s (2, "level"), 6 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 560 }, { f (0, "reso"), 5 }, { f (0, "keys"), 35 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::band12) }, { f (1, "cutoff"), 300 }, { f (1, "reso"), 4 }, { f (1, "keys"), 30 },
        { e (0, "a"), 1 }, { e (0, "d"), 4200 }, { e (0, "s"), 12 }, { e (0, "r"), 620 },
        { e (1, "a"), 900 }, { e (1, "d"), 2500 }, { e (1, "s"), 60 }, { e (1, "r"), 900 }, { e (2, "a"), 0 }, { e (2, "d"), 260 }, { e (2, "s"), 0 }, { e (3, "a"), 0 }, { e (3, "s"), 100 }, { e (3, "r"), 3000 },
        { x (Fx::eq, "on"), 1 }, { x (Fx::eq, "lowgain"), -5 }, { x (Fx::eq, "lowfreq"), 210 }, { x (Fx::eq, "highgain"), 6 }, { x (Fx::eq, "highfreq"), 5000 }, { x (Fx::eq, "midfreq"), 2600 }, { x (Fx::eq, "midq"), 0.6f }, { x (Fx::eq, "midgain"), 2.5f },
        { x (Fx::comp, "on"), 1 }, { x (Fx::comp, "amount"), 40 }, { x (Fx::comp, "attack"), 0.6f }, { x (Fx::comp, "release"), 110 },
        { x (Fx::delay, "on"), 1 }, { x (Fx::delay, "type"), is (DelayType::tape) }, { x (Fx::delay, "div"), div ("1/8 D") }, { x (Fx::delay, "feedback"), 38 }, { x (Fx::delay, "tone"), -5 }, { x (Fx::delay, "width"), 75 }, { x (Fx::delay, "duck"), 40 }, { x (Fx::delay, "mix"), 0 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), is (ReverbType::room) }, { x (Fx::reverb, "decay"), 1.8f }, { x (Fx::reverb, "size"), 80 }, { x (Fx::reverb, "predelay"), 14 }, { x (Fx::reverb, "tone"), 15 }, { x (Fx::reverb, "duck"), 15 }, { x (Fx::reverb, "mix"), 0 },
        { ids::macro (0), 70 }, { ids::macro (1), 45 }, { ids::macro (2), 45 }, { ids::macro (3), 10 }, { ids::macro (4), 22 }, { ids::macro (5), 45 }, { ids::macro (6), 55 },
        { ids::voice ("voices"), 14 }, { ids::voice ("drift"), 14 }, { ids::voice ("spread"), 32 }, { ids::voice ("vel"), 65 }, { ids::voice ("quality"), 0 }, { ids::voice ("warmth"), 30 }, { x (Fx::width, "on"), 1 }, { x (Fx::width, "width"), 105 }, { x (Fx::width, "mono"), 150 }, { ids::outGain, 1.1f } },
        [] (State& state)
        {
            content (state, 0, nullptr, nullptr, "Nylon Garden");
            content (state, 1, nullptr, nullptr, "Nylon Garden");
            content (state, 2, "Struck Wire", nullptr, nullptr);
            macros (state, { "Bright", "Halo", "Body", "Soft", "Echo", "Space", "Nails" });
            route (state, srcEnv + 1, f (1, "cutoff"), 44);
            route (state, srcEnv + 1, s (1, "pos"), 18);
            route (state, srcEnv + 2, s (2, "pos"), -60);
            route (state, srcVelocity, f (0, "cutoff"), 26);
            route (state, srcVelocity, s (2, "level"), 30);
            route (state, srcRandom, s (1, "pos"), 25);
            route (state, srcRandom, s (1, "pan"), 40, true);
            route (state, srcMacro + 0, f (0, "cutoff"), 42);
            route (state, srcMacro + 1, s (1, "level"), 82);
            route (state, srcMacro + 2, x (Fx::eq, "lowgain"), 34);
            route (state, srcMacro + 3, s (0, "pos"), 4);
            route (state, srcMacro + 3, e (0, "a"), 20);
            route (state, srcMacro + 3, s (2, "level"), -40);
            route (state, srcMacro + 4, x (Fx::delay, "mix"), 48);
            route (state, srcMacro + 5, x (Fx::reverb, "mix"), 50);
            route (state, srcMacro + 6, s (2, "level"), 62);
            route (state, srcWheel, s (1, "level"), 35);
            Patch::writeChords (state, { chord (4, 4, { 4, 7, 11, 2, 6 }), chord (0, 0, { 0, 4, 7, 11 }), chord (7, 11, { 7, 11, 2 }), chord (2, 2, { 2, 6, 9, 4 }),
                                         chord (9, 9, { 9, 0, 4, 7, 11 }), chord (11, 11, { 11, 2, 6, 9 }), chord (11, 11, { 11, 3, 6, 9 }), chord (0, 0, { 0, 4, 7, 11, 2 }) });
            route (state, srcEnv + 2, s (2, "level"), 62);
            route (state, srcEnv + 3, s (2, "level"), -52);
        });

    // a minor stab, short and dark; the echoes are the instrument: they go through the phaser and into the spring, further away each time
    manager.addFactoryPreset ("Echo Pier", "Chords", List {
        { ids::chord ("one"), 1 }, { ids::key, 5 }, { ids::scale, 1 }, { ids::chord ("size"), 2 }, { ids::chord ("spread"), 20 }, { ids::chord ("invert"), 1 },
        { s (0, "pos"), 78 }, { s (0, "unison"), 3 }, { s (0, "detune"), 22 }, { s (0, "level"), 80 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "pos"), 30 }, { s (1, "fine"), 7 }, { s (1, "level"), 62 },
        { f (0, "type"), is (FilterType::ladder) }, { f (0, "cutoff"), 200 }, { f (0, "reso"), 18 }, { f (0, "drive"), 25 }, { f (0, "keys"), 30 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::high12) }, { f (1, "cutoff"), 180 }, { f (1, "reso"), 5 }, { f (1, "from"), 1 },
        { e (0, "a"), 1 }, { e (0, "d"), 170 }, { e (0, "s"), 0 }, { e (0, "r"), 130 },
        { e (1, "a"), 1 }, { e (1, "d"), 130 }, { e (1, "s"), 0 }, { e (1, "r"), 130 },
        { l (0, "shape"), is (LfoShape::drift) }, { l (0, "div"), div ("4 bars") }, { l (0, "mode"), is (LfoMode::free) }, { l (0, "voice"), 0 },
        { l (1, "shape"), is (LfoShape::sine) }, { l (1, "sync"), 0 }, { l (1, "rate"), 0.13f }, { l (1, "mode"), is (LfoMode::free) }, { l (1, "voice"), 0 },
        { x (Fx::drive, "on"), 1 }, { x (Fx::drive, "type"), is (DriveType::tape) }, { x (Fx::drive, "amount"), 14 }, { x (Fx::drive, "tone"), 8 },
        { x (Fx::delay, "on"), 1 }, { x (Fx::delay, "type"), is (DelayType::tape) }, { x (Fx::delay, "div"), div ("1/8 D") }, { x (Fx::delay, "feedback"), 40 }, { x (Fx::delay, "tone"), -5 }, { x (Fx::delay, "width"), 72 }, { x (Fx::delay, "duck"), 15 }, { x (Fx::delay, "mix"), 10 },
        { x (Fx::phaser, "on"), 1 }, { x (Fx::phaser, "rate"), 0.09f }, { x (Fx::phaser, "depth"), 72 }, { x (Fx::phaser, "centre"), 1000 }, { x (Fx::phaser, "feedback"), 45 }, { x (Fx::phaser, "mix"), 34 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), is (ReverbType::spring) }, { x (Fx::reverb, "decay"), 3.4f }, { x (Fx::reverb, "size"), 70 }, { x (Fx::reverb, "predelay"), 20 }, { x (Fx::reverb, "tone"), 0 }, { x (Fx::reverb, "duck"), 25 }, { x (Fx::reverb, "mix"), 0 },
        { ids::macro (0), 50 }, { ids::macro (1), 35 }, { ids::macro (2), 42 }, { ids::macro (3), 65 }, { ids::macro (4), 25 }, { ids::macro (5), 45 },
        { x (Fx::comp, "on"), 1 }, { x (Fx::comp, "amount"), 50 }, { x (Fx::comp, "attack"), 0.2f }, { x (Fx::comp, "release"), 220 }, { x (Fx::width, "on"), 1 }, { x (Fx::width, "width"), 95 }, { x (Fx::width, "mono"), 180 },
        { ids::voice ("voices"), 12 }, { ids::voice ("drift"), 18 }, { ids::voice ("vel"), 50 }, { ids::voice ("quality"), 0 }, { ids::voice ("warmth"), 42 }, { ids::outGain, 5 } },
        [] (State& state)
        {
            content (state, 0, "Velvet Saw", nullptr, nullptr);
            content (state, 1, "Pulse Width", nullptr, nullptr);
            macros (state, { "Open", "Bite", "Length", "Echo", "Grit", "Space" });
            route (state, srcEnv + 1, f (0, "cutoff"), 32);
            route (state, srcLfo + 0, f (0, "cutoff"), 9, true);
            route (state, srcLfo + 1, x (Fx::delay, "tone"), 9, true);
            route (state, srcVelocity, f (0, "cutoff"), 18);
            route (state, srcMacro + 0, f (0, "cutoff"), 32);
            route (state, srcMacro + 1, f (0, "reso"), 58);
            route (state, srcMacro + 2, e (0, "d"), 30);
            route (state, srcMacro + 2, e (1, "d"), 30);
            route (state, srcMacro + 2, e (0, "r"), 26);
            route (state, srcMacro + 2, ids::outGain, -9);
            route (state, srcMacro + 3, x (Fx::delay, "mix"), 46);
            route (state, srcMacro + 3, x (Fx::delay, "feedback"), 42);
            route (state, srcMacro + 4, x (Fx::drive, "amount"), 65);
            route (state, srcMacro + 5, x (Fx::reverb, "mix"), 58);
            route (state, srcWheel, x (Fx::delay, "mix"), 26);
            route (state, srcWheel, x (Fx::delay, "feedback"), 22);
            Patch::writeFxOrder (state, { (int) Fx::drive, (int) Fx::eq, (int) Fx::delay, (int) Fx::phaser, (int) Fx::reverb, (int) Fx::chorus, (int) Fx::comp, (int) Fx::width });
            Patch::writeChords (state, { chord (5, 5, { 5, 8, 0, 3, 7 }), chord (1, 1, { 1, 5, 8, 0, 3 }), chord (10, 10, { 10, 1, 5, 8, 0 }), chord (3, 3, { 3, 7, 10, 0, 5 }),
                                         chord (0, 0, { 0, 3, 7, 10 }), chord (8, 8, { 8, 0, 3, 7 }), chord (5, 5, { 5, 8, 0, 3, 10 }), chord (0, 0, { 0, 3, 7, 10, 5 }) });
        });

    // a club organ: drawbars, a knock in front, a cabinet that turns faster with the wheel
    manager.addFactoryPreset ("Corner Organ", "Chords", List {
        { ids::chord ("one"), 1 }, { ids::key, 7 }, { ids::scale, 1 }, { ids::chord ("size"), 1 }, { ids::chord ("spread"), 0 }, { ids::chord ("invert"), 1 }, { ids::chord ("double"), 1 },
        { s (0, "pos"), 10 }, { s (0, "random"), 40 }, { s (0, "level"), 76 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "route"), is (Route::filter2) }, { s (1, "oct"), 1 }, { s (1, "semi"), 7 }, { s (1, "pos"), 45 }, { s (1, "random"), 0 }, { s (1, "level"), 20 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::wavetable) }, { s (2, "route"), is (Route::filter2) }, { s (2, "oct"), 2 }, { s (2, "pos"), 66 }, { s (2, "random"), 0 }, { s (2, "level"), 0 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 12000 }, { f (0, "reso"), 5 }, { f (0, "keys"), 20 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low24) }, { f (1, "cutoff"), 60 }, { f (1, "reso"), 0 }, { f (1, "keys"), 40 },
        { e (0, "a"), 1 }, { e (0, "d"), 180 }, { e (0, "s"), 30 }, { e (0, "r"), 60 },
        { e (1, "a"), 0 }, { e (1, "d"), 150 }, { e (1, "s"), 0 }, { e (1, "r"), 80 },
        { l (0, "shape"), is (LfoShape::sine) }, { l (0, "sync"), 0 }, { l (0, "rate"), 0.8f }, { l (0, "mode"), is (LfoMode::free) }, { l (0, "voice"), 0 }, { l (0, "stereo"), 60 },
        { x (Fx::drive, "on"), 1 }, { x (Fx::drive, "type"), is (DriveType::tube) }, { x (Fx::drive, "amount"), 14 }, { x (Fx::drive, "tone"), 50 }, { x (Fx::drive, "mix"), 70 },
        { x (Fx::chorus, "on"), 1 }, { x (Fx::chorus, "type"), is (ChorusType::vintage) }, { x (Fx::chorus, "rate"), 0.7f }, { x (Fx::chorus, "depth"), 32 }, { x (Fx::chorus, "delay"), 3 }, { x (Fx::chorus, "mix"), 28 },
        { x (Fx::eq, "on"), 1 }, { x (Fx::eq, "lowgain"), -6 }, { x (Fx::eq, "lowfreq"), 65 }, { x (Fx::eq, "highgain"), 5 }, { x (Fx::eq, "highfreq"), 2800 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), is (ReverbType::room) }, { x (Fx::reverb, "decay"), 1 }, { x (Fx::reverb, "size"), 55 }, { x (Fx::reverb, "predelay"), 10 }, { x (Fx::reverb, "tone"), 15 }, { x (Fx::reverb, "duck"), 25 }, { x (Fx::reverb, "mix"), 3 },
        { x (Fx::width, "on"), 1 }, { x (Fx::width, "width"), 115 }, { x (Fx::width, "mono"), 170 },
        { ids::macro (0), 30 }, { ids::macro (1), 55 }, { ids::macro (2), 22 }, { ids::macro (3), 30 }, { ids::macro (4), 45 }, { ids::macro (5), 40 },
        { ids::voice ("voices"), 12 }, { ids::voice ("drift"), 8 }, { ids::voice ("vel"), 25 }, { ids::voice ("quality"), 0 }, { ids::voice ("warmth"), 35 }, { x (Fx::comp, "on"), 1 }, { x (Fx::comp, "amount"), 34 }, { x (Fx::comp, "attack"), 0.8f }, { x (Fx::comp, "release"), 80 }, { ids::outGain, -3.7f } },
        [] (State& state)
        {
            content (state, 0, "Wheel Organ", nullptr, nullptr);
            content (state, 1, "Basic Shapes", nullptr, nullptr);
            content (state, 2, "Basic Shapes", nullptr, nullptr);
            macros (state, { "Stops", "Knock", "Spin", "Grit", "Length", "Space" });
            route (state, srcEnv + 1, f (1, "cutoff"), 88);
            route (state, srcLfo + 0, s (0, "level"), 8, true);
            route (state, srcLfo + 0, s (0, "fine"), 3, true);
            route (state, srcLfo + 0, f (0, "cutoff"), 10, true);
            route (state, srcVelocity, s (1, "level"), 20);
            route (state, srcVelocity, s (2, "level"), 34);
            route (state, srcMacro + 0, s (0, "pos"), 85);
            route (state, srcMacro + 1, s (1, "level"), 78);
            route (state, srcMacro + 1, s (2, "level"), 28);
            route (state, srcMacro + 2, l (0, "rate"), 26);
            route (state, srcMacro + 2, x (Fx::chorus, "rate"), 40);
            route (state, srcMacro + 2, x (Fx::chorus, "depth"), 40);
            route (state, srcMacro + 2, x (Fx::chorus, "mix"), 38);
            route (state, srcMacro + 3, x (Fx::drive, "amount"), 65);
            route (state, srcMacro + 4, e (0, "s"), 65);
            route (state, srcMacro + 4, e (0, "d"), 40);
            route (state, srcMacro + 4, e (0, "r"), 25);
            route (state, srcMacro + 5, x (Fx::reverb, "mix"), 52);
            route (state, srcWheel, l (0, "rate"), 27);
            route (state, srcWheel, x (Fx::chorus, "rate"), 40);
            route (state, srcWheel, x (Fx::chorus, "mix"), 30);
            Patch::writeChords (state, { chord (7, 7, { 7, 10, 2, 5 }), chord (0, 0, { 0, 3, 7, 10, 2 }), chord (2, 2, { 2, 5, 9, 0 }), chord (3, 3, { 3, 7, 10, 2 }),
                                         chord (5, 5, { 5, 9, 0, 7 }), chord (10, 10, { 10, 2, 5, 9 }), chord (2, 2, { 2, 6, 0, 5 }), chord (0, 0, { 0, 3, 7, 10 }) });
        });

    // wide saws for the last chorus, and behind them the crowd that knows the words; Pump lets both breathe with the beat
    manager.addFactoryPreset ("Last Chorus", "Chords", List {
        { ids::chord ("one"), 1 }, { ids::key, 6 }, { ids::scale, 1 }, { ids::chord ("size"), 0 }, { ids::chord ("spread"), 40 }, { ids::chord ("double"), 3 }, { ids::strum ("time"), 10 },
        { s (0, "pos"), 94 }, { s (0, "unison"), 7 }, { s (0, "detune"), 24 }, { s (0, "blend"), 72 }, { s (0, "level"), 76 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "oct"), 1 }, { s (1, "pos"), 66 }, { s (1, "unison"), 5 }, { s (1, "detune"), 28 }, { s (1, "blend"), 90 }, { s (1, "level"), 52 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::sample) }, { s (2, "route"), is (Route::filter2) }, { s (2, "pos"), 14 }, { s (2, "loop"), is (Loop::pingPong) }, { s (2, "lstart"), 25 }, { s (2, "lend"), 75 }, { s (2, "w1t"), is (Warp::lowCut) }, { s (2, "w1"), 10 }, { s (2, "level"), 0 },
        { f (0, "type"), is (FilterType::low24) }, { f (0, "cutoff"), 400 }, { f (0, "reso"), 10 }, { f (0, "drive"), 18 }, { f (0, "keys"), 25 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low24) }, { f (1, "cutoff"), 105 }, { f (1, "reso"), 0 }, { f (1, "mix"), 0 }, { f (1, "from"), 1 },
        { e (0, "a"), 3 }, { e (0, "d"), 1500 }, { e (0, "s"), 82 }, { e (0, "r"), 420 },
        { e (1, "a"), 2 }, { e (1, "d"), 700 }, { e (1, "s"), 25 }, { e (1, "r"), 400 }, { e (2, "a"), 500 }, { e (2, "s"), 100 }, { e (2, "r"), 900 },
        { l (0, "div"), div ("1/4") }, { l (0, "mode"), is (LfoMode::free) }, { l (0, "voice"), 0 }, { l (1, "shape"), is (LfoShape::drift) }, { l (1, "sync"), 0 }, { l (1, "rate"), 0.4f }, { l (1, "stereo"), 70 },
        { x (Fx::eq, "on"), 1 }, { x (Fx::eq, "lowgain"), -2.5f }, { x (Fx::eq, "lowfreq"), 160 }, { x (Fx::eq, "highgain"), -3 }, { x (Fx::eq, "highfreq"), 7500 },
        { x (Fx::chorus, "on"), 1 }, { x (Fx::chorus, "type"), is (ChorusType::ensemble) }, { x (Fx::chorus, "rate"), 0.35f }, { x (Fx::chorus, "depth"), 45 }, { x (Fx::chorus, "delay"), 10 }, { x (Fx::chorus, "mix"), 38 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), is (ReverbType::hall) }, { x (Fx::reverb, "decay"), 3.8f }, { x (Fx::reverb, "size"), 88 }, { x (Fx::reverb, "predelay"), 32 }, { x (Fx::reverb, "tone"), 0 }, { x (Fx::reverb, "duck"), 40 }, { x (Fx::reverb, "mix"), 0 },
        { x (Fx::comp, "on"), 1 }, { x (Fx::comp, "amount"), 35 }, { x (Fx::comp, "attack"), 12 }, { x (Fx::comp, "release"), 160 }, { x (Fx::comp, "mix"), 70 }, { x (Fx::width, "on"), 1 }, { x (Fx::width, "width"), 88 }, { x (Fx::width, "mono"), 170 },
        { ids::macro (0), 65 }, { ids::macro (1), 45 }, { ids::macro (2), 45 }, { ids::macro (3), 40 }, { ids::macro (4), 50 }, { ids::macro (5), 65 },
        { ids::voice ("voices"), 12 }, { ids::voice ("drift"), 22 }, { ids::voice ("vel"), 35 }, { ids::voice ("quality"), 0 }, { ids::voice ("warmth"), 48 }, { ids::outGain, -6.4f } },
        [] (State& state)
        {
            content (state, 0, "Velvet Saw", nullptr, nullptr);
            content (state, 1, "Basic Shapes", nullptr, nullptr);
            content (state, 2, nullptr, nullptr, "Far Choir");
            shape (state, 0, { { 0, 0, 0 }, { 0.08f, 0, 0.35f }, { 0.62f, 1, 0 }, { 0.88f, 1, 0 }, { 1, 0, 0 } });
            macros (state, { "Open", "Pump", "Wide", "Air", "Space", "Crowd" });
            route (state, srcEnv + 1, f (0, "cutoff"), 14);
            route (state, srcEnv + 2, s (2, "level"), 8);
            route (state, srcVelocity, f (0, "cutoff"), 14);
            route (state, srcLfo + 0, f (1, "cutoff"), 76);
            route (state, srcLfo + 1, f (0, "cutoff"), 4, true);
            route (state, srcRandom, s (2, "pan"), 45, true);
            route (state, srcMacro + 0, f (0, "cutoff"), 46);
            route (state, srcMacro + 1, f (1, "mix"), 96);
            route (state, srcMacro + 2, s (0, "detune"), 32);
            route (state, srcMacro + 2, s (1, "detune"), 32);
            route (state, srcMacro + 2, x (Fx::width, "width"), 28);
            route (state, srcMacro + 3, x (Fx::eq, "highgain"), 28);
            route (state, srcMacro + 3, s (1, "level"), 24);
            route (state, srcMacro + 4, x (Fx::reverb, "mix"), 54);
            route (state, srcMacro + 5, s (2, "level"), 95);
            route (state, srcWheel, f (0, "reso"), 35);
            route (state, srcWheel, f (0, "cutoff"), 14);
            route (state, srcWheel, s (2, "level"), 20);
            Patch::writeChords (state, { chord (6, 6, { 6, 9, 1 }), chord (2, 2, { 2, 6, 9, 4 }), chord (9, 9, { 9, 1, 4 }), chord (4, 4, { 4, 8, 11 }),
                                         chord (11, 11, { 11, 2, 6, 9 }), chord (1, 1, { 1, 4, 8 }), chord (9, 1, { 9, 1, 4 }), chord (4, 8, { 4, 8, 11 }) });
            route (state, srcPressure, s (2, "level"), 20);
        });

    // a long roll upwards over paper-thin strings, each from another corner of the attic, ringing into each other and into the light under the roof
    manager.addFactoryPreset ("Attic Harp", "Chords", List {
        { ids::chord ("one"), 1 }, { ids::key, 8 }, { ids::scale, 4 }, { ids::chord ("size"), 2 }, { ids::chord ("spread"), 100 }, { ids::chord ("double"), 2 }, { ids::strum ("time"), 620 }, { ids::strum ("lean"), 12 }, { ids::strum ("loose"), 30 }, { ids::strum ("slope"), -12 },
        { s (0, "pos"), 86 }, { s (0, "random"), 0 }, { s (0, "unison"), 2 }, { s (0, "detune"), 14 }, { s (0, "blend"), 30 }, { s (0, "level"), 80 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::spectral) }, { s (1, "route"), is (Route::filter2) }, { s (1, "oct"), 1 }, { s (1, "pos"), 70 }, { s (1, "w1t"), is (Warp::stretch) }, { s (1, "w1"), 12 }, { s (1, "level"), 0 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 300 }, { f (0, "reso"), 5 }, { f (0, "keys"), 45 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::high12) }, { f (1, "cutoff"), 500 }, { f (1, "reso"), 5 },
        { e (0, "a"), 0 }, { e (0, "d"), 700 }, { e (0, "s"), 0 }, { e (0, "r"), 520 }, { e (0, "dc"), -65 },
        { e (1, "a"), 0 }, { e (1, "d"), 900 }, { e (1, "s"), 0 }, { e (1, "r"), 900 }, { e (1, "dc"), -70 },
        { x (Fx::chorus, "on"), 1 }, { x (Fx::chorus, "type"), is (ChorusType::dimension) }, { x (Fx::chorus, "rate"), 0.25f }, { x (Fx::chorus, "depth"), 45 }, { x (Fx::chorus, "delay"), 12 }, { x (Fx::chorus, "mix"), 25 },
        { x (Fx::delay, "on"), 1 }, { x (Fx::delay, "type"), is (DelayType::cloud) }, { x (Fx::delay, "div"), div ("1/4 D") }, { x (Fx::delay, "feedback"), 50 }, { x (Fx::delay, "tone"), 10 }, { x (Fx::delay, "width"), 85 }, { x (Fx::delay, "duck"), 25 }, { x (Fx::delay, "mix"), 0 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), is (ReverbType::halo) }, { x (Fx::reverb, "decay"), 5.5f }, { x (Fx::reverb, "size"), 75 }, { x (Fx::reverb, "predelay"), 20 }, { x (Fx::reverb, "tone"), 5 }, { x (Fx::reverb, "duck"), 25 }, { x (Fx::reverb, "mix"), 0 },
        { ids::macro (0), 52 }, { ids::macro (1), 45 }, { ids::macro (2), 50 }, { ids::macro (3), 30 }, { ids::macro (4), 45 },
        { x (Fx::comp, "on"), 1 }, { x (Fx::comp, "amount"), 30 }, { x (Fx::comp, "attack"), 1 }, { x (Fx::comp, "release"), 120 }, { x (Fx::width, "on"), 1 }, { x (Fx::width, "width"), 85 }, { x (Fx::width, "mono"), 180 },
        { ids::voice ("voices"), 16 }, { ids::voice ("drift"), 14 }, { ids::voice ("vel"), 65 }, { ids::voice ("quality"), 0 }, { ids::voice ("warmth"), 32 }, { ids::outGain, -1.4f } },
        [] (State& state)
        {
            content (state, 0, "Struck Wire", nullptr, nullptr);
            content (state, 1, nullptr, "Frozen Keys", nullptr);
            macros (state, { "Bright", "Glass", "Ring", "Echo", "Space" });
            route (state, srcEnv + 1, s (0, "pos"), -72);
            route (state, srcEnv + 1, s (1, "pos"), -60);
            route (state, srcVelocity, f (0, "cutoff"), 24);
            route (state, srcVelocity, s (1, "level"), 16);
            route (state, srcRandom, s (0, "pan"), 20, true);
            route (state, srcRandom, s (1, "pan"), -30, true);
            route (state, srcMacro + 0, f (0, "cutoff"), 46);
            route (state, srcMacro + 1, s (1, "level"), 70);
            route (state, srcMacro + 2, e (0, "d"), 34);
            route (state, srcMacro + 2, e (0, "r"), 32);
            route (state, srcMacro + 2, ids::outGain, -6);
            route (state, srcMacro + 3, x (Fx::delay, "mix"), 52);
            route (state, srcMacro + 4, x (Fx::reverb, "mix"), 64);
            route (state, srcWheel, x (Fx::chorus, "mix"), 60);
            route (state, srcWheel, s (1, "level"), 30);
            Patch::writeChords (state, { chord (8, 8, { 8, 0, 3, 7, 10, 2 }), chord (10, 8, { 10, 2, 5, 8 }), chord (0, 0, { 0, 3, 7, 10, 5 }), chord (3, 7, { 3, 7, 10, 2, 5 }),
                                         chord (5, 5, { 5, 8, 0, 3, 7 }), chord (7, 7, { 7, 10, 2, 5 }), chord (1, 1, { 1, 5, 8, 0, 7 }), chord (0, 0, { 0, 3, 7, 2 }) });
        });

    // voices and bows that take turns while the chord opens from the outside in; what the loft gives back rises by octaves
    manager.addFactoryPreset ("Choir Loft", "Chords", List {
        { ids::chord ("one"), 1 }, { ids::key, 2 }, { ids::scale, 0 }, { ids::chord ("size"), 1 }, { ids::chord ("spread"), 85 }, { ids::chord ("double"), 1 }, { ids::strum ("time"), 260 }, { ids::strum ("order"), is (StrumOrder::outside) }, { ids::strum ("loose"), 20 },
        { s (0, "type"), is (SourceType::spectral) }, { s (0, "pos"), 34 }, { s (0, "unison"), 3 }, { s (0, "detune"), 20 }, { s (0, "level"), 80 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::sample) }, { s (1, "loop"), is (Loop::pingPong) }, { s (1, "pos"), 6 }, { s (1, "lstart"), 30 }, { s (1, "lend"), 80 }, { s (1, "level"), 76 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::granular) }, { s (2, "pos"), 45 }, { s (2, "size"), 220 }, { s (2, "spray"), 32 }, { s (2, "grains"), 8 }, { s (2, "detune"), 14 }, { s (2, "level"), 84 },
        { s (3, "on"), 1 }, { s (3, "type"), is (SourceType::spectral) }, { s (3, "route"), is (Route::filter2) }, { s (3, "oct"), 1 }, { s (3, "pos"), 45 }, { s (3, "level"), 0 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 360 }, { f (0, "reso"), 8 }, { f (0, "keys"), 30 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::high12) }, { f (1, "cutoff"), 700 }, { f (1, "reso"), 5 },
        { e (0, "a"), 90 }, { e (0, "d"), 2500 }, { e (0, "s"), 88 }, { e (0, "r"), 1300 }, { e (0, "ac"), -20 }, { e (1, "a"), 1100 }, { e (1, "s"), 100 }, { e (1, "r"), 1200 },
        { l (0, "shape"), is (LfoShape::drift) }, { l (0, "sync"), 0 }, { l (0, "rate"), 0.27f }, { l (0, "stereo"), 60 }, { l (1, "shape"), is (LfoShape::sine) }, { l (1, "sync"), 0 }, { l (1, "rate"), 0.17f },
        { ids::blend ("on"), 1 }, { ids::blend ("path"), is (PathType::circle) }, { ids::blend ("div"), div ("2 bars") }, { ids::blend ("offset"), 12 }, { ids::blend ("focus"), 46 }, { ids::blend ("wander"), 12 },
        { x (Fx::eq, "on"), 1 }, { x (Fx::eq, "lowgain"), -3 }, { x (Fx::eq, "lowfreq"), 180 },
        { x (Fx::chorus, "on"), 1 }, { x (Fx::chorus, "type"), is (ChorusType::ensemble) }, { x (Fx::chorus, "rate"), 0.3f }, { x (Fx::chorus, "depth"), 42 }, { x (Fx::chorus, "delay"), 11 }, { x (Fx::chorus, "mix"), 0 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), is (ReverbType::halo) }, { x (Fx::reverb, "decay"), 5.5f }, { x (Fx::reverb, "size"), 85 }, { x (Fx::reverb, "predelay"), 24 }, { x (Fx::reverb, "tone"), -5 }, { x (Fx::reverb, "duck"), 15 }, { x (Fx::reverb, "mix"), 0 },
        { x (Fx::width, "on"), 1 }, { x (Fx::width, "width"), 95 }, { x (Fx::width, "mono"), 150 },
        { ids::macro (0), 58 }, { ids::macro (1), 35 }, { ids::macro (2), 40 }, { ids::macro (3), 35 }, { ids::macro (4), 50 },
        { ids::voice ("voices"), 12 }, { ids::voice ("drift"), 24 }, { ids::voice ("spread"), 25 }, { ids::voice ("vel"), 40 }, { ids::voice ("quality"), 0 }, { ids::voice ("warmth"), 40 }, { ids::outGain, -6 } },
        [] (State& state)
        {
            content (state, 0, nullptr, "Hall Voices", nullptr);
            content (state, 1, nullptr, nullptr, "Tape Strings");
            content (state, 2, nullptr, nullptr, "Far Choir");
            content (state, 3, nullptr, "Octave Lights", nullptr);
            path (state, { { 0.5f, 0.22f }, { 0.78f, 0.5f }, { 0.5f, 0.78f }, { 0.22f, 0.5f } });
            macros (state, { "Open", "Swell", "Crown", "Warmth", "Space" });
            route (state, srcEnv + 1, f (0, "cutoff"), 10);
            route (state, srcLfo + 0, f (0, "cutoff"), 6, true);
            route (state, srcLfo + 0, s (0, "pos"), 16, true);
            route (state, srcLfo + 1, s (3, "pos"), 22, true);
            route (state, srcVelocity, f (0, "cutoff"), 16);
            route (state, srcVelocity, e (0, "a"), -6);
            route (state, srcMacro + 0, f (0, "cutoff"), 46);
            route (state, srcMacro + 1, e (0, "a"), 32);
            route (state, srcMacro + 2, s (3, "level"), 82);
            route (state, srcMacro + 3, x (Fx::chorus, "mix"), 65);
            route (state, srcMacro + 3, x (Fx::eq, "lowgain"), 22);
            route (state, srcMacro + 4, x (Fx::reverb, "mix"), 60);
            route (state, srcWheel, f (0, "cutoff"), 18);
            route (state, srcWheel, s (3, "level"), 25);
            Patch::writeChords (state, { chord (2, 2, { 2, 6, 9, 1, 4 }), chord (9, 1, { 9, 1, 4 }), chord (11, 11, { 11, 2, 6, 9 }), chord (7, 7, { 7, 11, 2, 6, 9 }),
                                         chord (2, 6, { 2, 6, 9 }), chord (4, 4, { 4, 7, 11, 2, 6 }), chord (9, 9, { 9, 2, 4 }), chord (0, 0, { 0, 4, 7, 2 }) });
            route (state, srcPressure, f (0, "cutoff"), 14);
        });

    // a sampled piano and a soft oscillator on a machine whose belt is tired: it needs a moment to catch each chord, and now and then it loses the top
    manager.addFactoryPreset ("Worn Cassette", "Chords", List {
        { ids::chord ("one"), 1 }, { ids::key, 0 }, { ids::scale, 0 }, { ids::chord ("size"), 1 }, { ids::chord ("spread"), 30 }, { ids::strum ("time"), 70 }, { ids::strum ("order"), is (StrumOrder::down) }, { ids::strum ("loose"), 65 }, { ids::strum ("slope"), 12 },
        { s (0, "pos"), 34 }, { s (0, "unison"), 2 }, { s (0, "detune"), 18 }, { s (0, "level"), 60 }, { s (0, "w1t"), is (Warp::crush) },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::sample) }, { s (1, "level"), 82 }, { s (1, "w1t"), is (Warp::crush) },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::sample) }, { s (2, "route"), is (Route::filter2) }, { s (2, "keys"), 0 }, { s (2, "loop"), is (Loop::forward) }, { s (2, "lstart"), 10 }, { s (2, "lend"), 92 }, { s (2, "level"), 0 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 230 }, { f (0, "reso"), 12 }, { f (0, "keys"), 20 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::high12) }, { f (1, "cutoff"), 420 }, { f (1, "reso"), 5 },
        { e (0, "a"), 4 }, { e (0, "d"), 600 }, { e (0, "s"), 25 }, { e (0, "r"), 160 }, { e (1, "a"), 0 }, { e (1, "d"), 170 }, { e (1, "s"), 0 }, { e (2, "a"), 0 }, { e (2, "d"), 700 }, { e (2, "s"), 0 },
        { l (0, "shape"), is (LfoShape::sine) }, { l (0, "sync"), 0 }, { l (0, "rate"), 0.45f }, { l (0, "voice"), 0 }, { l (0, "mode"), is (LfoMode::free) },
        { l (1, "shape"), is (LfoShape::drift) }, { l (1, "sync"), 0 }, { l (1, "rate"), 1.6f }, { l (1, "voice"), 0 }, { l (1, "mode"), is (LfoMode::free) },
        { l (2, "shape"), is (LfoShape::steps) }, { l (2, "sync"), 0 }, { l (2, "rate"), 5.3f }, { l (2, "smooth"), 25 }, { l (2, "voice"), 0 }, { l (2, "mode"), is (LfoMode::free) },
        { x (Fx::drive, "on"), 1 }, { x (Fx::drive, "type"), is (DriveType::tape) }, { x (Fx::drive, "amount"), 30 }, { x (Fx::drive, "tone"), 25 },
        { x (Fx::chorus, "on"), 1 }, { x (Fx::chorus, "type"), is (ChorusType::vintage) }, { x (Fx::chorus, "rate"), 0.5f }, { x (Fx::chorus, "depth"), 60 }, { x (Fx::chorus, "delay"), 6 }, { x (Fx::chorus, "mix"), 0 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), is (ReverbType::spring) }, { x (Fx::reverb, "decay"), 2.2f }, { x (Fx::reverb, "size"), 45 }, { x (Fx::reverb, "predelay"), 12 }, { x (Fx::reverb, "tone"), 0 }, { x (Fx::reverb, "duck"), 20 }, { x (Fx::reverb, "mix"), 0 },
        { x (Fx::eq, "on"), 1 }, { x (Fx::eq, "lowgain"), -2 }, { x (Fx::eq, "midgain"), 2.5f }, { x (Fx::eq, "midfreq"), 850 }, { x (Fx::eq, "midq"), 0.6f }, { x (Fx::eq, "highgain"), 5 }, { x (Fx::eq, "highfreq"), 4000 },
        { x (Fx::comp, "on"), 1 }, { x (Fx::comp, "amount"), 30 }, { x (Fx::comp, "attack"), 1.5f }, { x (Fx::comp, "release"), 150 }, { x (Fx::width, "on"), 1 }, { x (Fx::width, "width"), 105 }, { x (Fx::width, "mono"), 170 },
        { ids::macro (0), 58 }, { ids::macro (1), 40 }, { ids::macro (2), 15 }, { ids::macro (3), 30 }, { ids::macro (4), 50 }, { ids::macro (5), 35 },
        { ids::voice ("voices"), 10 }, { ids::voice ("drift"), 22 }, { ids::voice ("vel"), 50 }, { ids::voice ("quality"), 0 }, { ids::voice ("warmth"), 50 }, { ids::outGain, -2.8f } },
        [] (State& state)
        {
            content (state, 0, "Basic Shapes", nullptr, nullptr);
            content (state, 1, nullptr, nullptr, "Felt Room");
            content (state, 2, nullptr, nullptr, "Vinyl Haze");
            macros (state, { "Open", "Hiss", "Crumble", "Wow", "Length", "Space" });
            for (int k : { 0, 1 })
            {
                route (state, srcLfo + 0, s (k, "fine"), 7, true);
                route (state, srcLfo + 1, s (k, "fine"), 5, true);
                route (state, srcEnv + 1, s (k, "fine"), -16);
                route (state, srcMacro + 2, s (k, "w1"), 80);
            }
            route (state, srcLfo + 2, f (0, "cutoff"), 10, true);
            route (state, srcVelocity, f (0, "cutoff"), 26);
            route (state, srcMacro + 0, f (0, "cutoff"), 42);
            route (state, srcMacro + 1, s (2, "level"), 80);
            route (state, srcMacro + 3, l (0, "rate"), 30);
            route (state, srcMacro + 3, l (1, "rate"), 22);
            route (state, srcMacro + 3, x (Fx::chorus, "mix"), 80);
            route (state, srcMacro + 3, x (Fx::chorus, "depth"), 35);
            route (state, srcMacro + 4, e (0, "d"), 40);
            route (state, srcMacro + 4, e (0, "r"), 32);
            route (state, srcMacro + 5, x (Fx::reverb, "mix"), 54);
            route (state, srcWheel, x (Fx::chorus, "mix"), 55);
            route (state, srcWheel, f (0, "cutoff"), -20);
            Patch::writeChords (state, { chord (0, 0, { 0, 4, 7, 11 }), chord (2, 2, { 2, 5, 9, 0 }), chord (4, 4, { 4, 7, 11, 2 }), chord (5, 5, { 5, 9, 0, 4 }),
                                         chord (5, 5, { 5, 8, 0, 2 }), chord (7, 7, { 7, 11, 5, 9, 4 }), chord (9, 9, { 9, 0, 4, 7 }), chord (4, 8, { 4, 8, 11, 2 }) });
            route (state, srcEnv + 2, f (0, "cutoff"), 24);
        });
}

} // namespace stsynth::presets
