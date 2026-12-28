#include "Kit.h"

/*  One key, one chord. The eight chords of a preset lie on the white keys C1 to C2, every other key plays the chord of its step in the
    scale. No sub oscillators here: each note of a chord would bring one of its own. */

namespace stsynth::presets
{

static juce::String x (Fx effect, const char* p) { return ids::fx (effect, p); }

void addChords (st::PresetManager& manager)
{
    // electric keys after midnight: a lazy hand, a tine that rings in front, a slow swing from side to side
    manager.addFactoryPreset ("Midnight Kitchen", "Chords", List {
        { ids::chord ("one"), 1 }, { ids::key, 3 }, { ids::scale, 0 }, { ids::chord ("size"), 1 }, { ids::chord ("spread"), 45 }, { ids::strum ("time"), 42 }, { ids::strum ("lean"), -30 }, { ids::strum ("loose"), 40 }, { ids::strum ("slope"), 10 },
        { s (0, "type"), is (SourceType::sample) }, { s (0, "level"), 82 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "route"), is (Route::filter2) }, { s (1, "oct"), 2 }, { s (1, "pos"), 34 }, { s (1, "random"), 0 }, { s (1, "level"), 0 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 240 }, { f (0, "reso"), 8 }, { f (0, "keys"), 40 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low24) }, { f (1, "cutoff"), 90 }, { f (1, "reso"), 0 }, { f (1, "keys"), 60 },
        { e (0, "a"), 1 }, { e (0, "d"), 5200 }, { e (0, "s"), 20 }, { e (0, "r"), 240 },
        { e (1, "a"), 1 }, { e (1, "d"), 520 }, { e (1, "s"), 0 }, { e (1, "r"), 200 },
        { l (0, "shape"), is (LfoShape::sine) }, { l (0, "sync"), 0 }, { l (0, "rate"), 3.6f }, { l (0, "voice"), 0 }, { l (0, "mode"), is (LfoMode::free) },
        { x (Fx::drive, "on"), 1 }, { x (Fx::drive, "type"), is (DriveType::tube) }, { x (Fx::drive, "amount"), 6 }, { x (Fx::drive, "tone"), -8 },
        { x (Fx::phaser, "on"), 1 }, { x (Fx::phaser, "rate"), 0.35f }, { x (Fx::phaser, "centre"), 900 }, { x (Fx::phaser, "mix"), 0 },
        { x (Fx::chorus, "on"), 1 }, { x (Fx::chorus, "rate"), 0.7f }, { x (Fx::chorus, "depth"), 30 }, { x (Fx::chorus, "mix"), 0 },
        { x (Fx::delay, "on"), 1 }, { x (Fx::delay, "div"), div ("1/4 T") }, { x (Fx::delay, "feedback"), 34 }, { x (Fx::delay, "tone"), -40 }, { x (Fx::delay, "mix"), 0 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), 2 }, { x (Fx::reverb, "decay"), 1.6f }, { x (Fx::reverb, "tone"), -15 }, { x (Fx::reverb, "mix"), 0 },
        { ids::macro (0), 60 }, { ids::macro (1), 45 }, { ids::macro (2), 35 }, { ids::macro (3), 25 }, { ids::macro (4), 25 }, { ids::macro (5), 40 },
        { ids::voice ("voices"), 14 }, { ids::voice ("drift"), 8 }, { ids::voice ("vel"), 70 }, { ids::voice ("quality"), 0 }, { ids::outGain, -5 } },
        [] (State& state)
        {
            content (state, 0, nullptr, nullptr, "Amber Keys");
            content (state, 1, "Glass Ratio", nullptr, nullptr);
            macros (state, { "Open", "Tine", "Swirl", "Grit", "Echo", "Space" });
            route (state, srcEnv + 1, f (1, "cutoff"), 66);
            route (state, srcVelocity, f (0, "cutoff"), 14);
            route (state, srcVelocity, s (1, "pos"), 22);
            route (state, srcLfo + 0, s (0, "pan"), 14, true);
            route (state, srcMacro + 0, f (0, "cutoff"), 44);
            route (state, srcMacro + 1, s (1, "level"), 62);
            route (state, srcMacro + 2, x (Fx::chorus, "mix"), 65);
            route (state, srcMacro + 2, x (Fx::chorus, "depth"), 40);
            route (state, srcMacro + 3, x (Fx::drive, "amount"), 62);
            route (state, srcMacro + 4, x (Fx::delay, "mix"), 45);
            route (state, srcMacro + 5, x (Fx::reverb, "mix"), 48);
            route (state, srcWheel, x (Fx::phaser, "mix"), 60);
            Patch::writeChords (state, { chord (8, 8, { 8, 0, 3, 7, 10 }), chord (7, 7, { 7, 11, 5, 3 }), chord (0, 0, { 0, 3, 7, 10, 2 }), chord (10, 10, { 10, 1, 5, 8, 0 }),
                                         chord (3, 3, { 3, 7, 1, 0 }), chord (5, 5, { 5, 8, 0, 3, 10 }), chord (10, 10, { 10, 3, 8, 0, 7 }), chord (3, 3, { 3, 7, 10, 2, 5 }) });
        });

    // a hand across nylon strings; what they leave in the air stays behind as grains
    manager.addFactoryPreset ("Nylon Hands", "Chords", List {
        { ids::chord ("one"), 1 }, { ids::key, 4 }, { ids::scale, 1 }, { ids::chord ("size"), 1 }, { ids::chord ("spread"), 70 }, { ids::chord ("double"), 1 }, { ids::strum ("time"), 95 }, { ids::strum ("lean"), -25 }, { ids::strum ("loose"), 50 }, { ids::strum ("slope"), -15 },
        { s (0, "type"), is (SourceType::sample) }, { s (0, "level"), 84 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::granular) }, { s (1, "route"), is (Route::filter2) }, { s (1, "oct"), 1 }, { s (1, "pos"), 22 }, { s (1, "size"), 130 }, { s (1, "spray"), 48 }, { s (1, "grains"), 5 }, { s (1, "detune"), 20 }, { s (1, "level"), 0 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 330 }, { f (0, "reso"), 5 }, { f (0, "keys"), 35 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::band12) }, { f (1, "cutoff"), 260 }, { f (1, "reso"), 4 }, { f (1, "keys"), 30 },
        { e (0, "a"), 1 }, { e (0, "d"), 4200 }, { e (0, "s"), 12 }, { e (0, "r"), 520 },
        { e (1, "a"), 900 }, { e (1, "d"), 2500 }, { e (1, "s"), 60 }, { e (1, "r"), 900 },
        { x (Fx::eq, "on"), 1 }, { x (Fx::eq, "lowgain"), -4 }, { x (Fx::eq, "lowfreq"), 210 }, { x (Fx::eq, "highgain"), 1.5f }, { x (Fx::eq, "highfreq"), 6000 },
        { x (Fx::comp, "on"), 1 }, { x (Fx::comp, "amount"), 40 }, { x (Fx::comp, "attack"), 1.5f }, { x (Fx::delay, "on"), 1 }, { x (Fx::delay, "div"), div ("1/8 D") }, { x (Fx::delay, "feedback"), 38 }, { x (Fx::delay, "tone"), -25 }, { x (Fx::delay, "mix"), 0 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), 1 }, { x (Fx::reverb, "decay"), 2.2f }, { x (Fx::reverb, "tone"), -10 }, { x (Fx::reverb, "mix"), 0 },
        { ids::macro (0), 62 }, { ids::macro (1), 40 }, { ids::macro (2), 45 }, { ids::macro (3), 15 }, { ids::macro (4), 20 }, { ids::macro (5), 45 },
        { ids::voice ("voices"), 14 }, { ids::voice ("drift"), 12 }, { ids::voice ("spread"), 28 }, { ids::voice ("vel"), 70 }, { ids::voice ("quality"), 0 }, { x (Fx::width, "on"), 1 }, { x (Fx::width, "width"), 100 }, { x (Fx::width, "mono"), 140 }, { ids::outGain, -0.5f } },
        [] (State& state)
        {
            content (state, 0, nullptr, nullptr, "Nylon Garden");
            content (state, 1, nullptr, nullptr, "Nylon Garden");
            macros (state, { "Bright", "Halo", "Body", "Soft", "Echo", "Space" });
            route (state, srcEnv + 1, f (1, "cutoff"), 40);
            route (state, srcVelocity, f (0, "cutoff"), 16);
            route (state, srcRandom, s (1, "pos"), 25);
            route (state, srcMacro + 0, f (0, "cutoff"), 46);
            route (state, srcMacro + 1, s (1, "level"), 78);
            route (state, srcMacro + 2, x (Fx::eq, "lowgain"), 34);
            route (state, srcMacro + 3, s (0, "pos"), 4);
            route (state, srcMacro + 3, e (0, "a"), 20);
            route (state, srcMacro + 4, x (Fx::delay, "mix"), 45);
            route (state, srcMacro + 5, x (Fx::reverb, "mix"), 48);
            route (state, srcWheel, s (1, "level"), 35);
            Patch::writeChords (state, { chord (4, 4, { 4, 7, 11, 2, 6 }), chord (0, 0, { 0, 4, 7, 11 }), chord (7, 11, { 7, 11, 2 }), chord (2, 2, { 2, 6, 9, 4 }),
                                         chord (9, 9, { 9, 0, 4, 7, 11 }), chord (11, 11, { 11, 2, 6, 9 }), chord (11, 11, { 11, 3, 6, 9 }), chord (0, 0, { 0, 4, 7, 11, 2 }) });
        });

    // a minor stab, short and dark; the echoes are the instrument
    manager.addFactoryPreset ("Echo Pier", "Chords", List {
        { ids::chord ("one"), 1 }, { ids::key, 5 }, { ids::scale, 1 }, { ids::chord ("size"), 2 }, { ids::chord ("spread"), 20 }, { ids::chord ("invert"), 1 },
        { s (0, "pos"), 78 }, { s (0, "unison"), 3 }, { s (0, "detune"), 22 }, { s (0, "level"), 80 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "pos"), 30 }, { s (1, "fine"), 7 }, { s (1, "level"), 62 },
        { f (0, "type"), is (FilterType::low24) }, { f (0, "cutoff"), 190 }, { f (0, "reso"), 14 }, { f (0, "drive"), 20 }, { f (0, "keys"), 30 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::high12) }, { f (1, "cutoff"), 210 }, { f (1, "reso"), 5 }, { f (1, "from"), 1 },
        { e (0, "a"), 1 }, { e (0, "d"), 160 }, { e (0, "s"), 0 }, { e (0, "r"), 120 },
        { e (1, "a"), 1 }, { e (1, "d"), 130 }, { e (1, "s"), 0 }, { e (1, "r"), 130 },
        { l (0, "shape"), is (LfoShape::drift) }, { l (0, "div"), div ("4 bars") }, { l (0, "mode"), is (LfoMode::free) }, { l (0, "voice"), 0 },
        { x (Fx::drive, "on"), 1 }, { x (Fx::drive, "type"), is (DriveType::tape) }, { x (Fx::drive, "amount"), 10 },
        { x (Fx::delay, "on"), 1 }, { x (Fx::delay, "div"), div ("1/8 D") }, { x (Fx::delay, "feedback"), 36 }, { x (Fx::delay, "tone"), -28 }, { x (Fx::delay, "width"), 85 }, { x (Fx::delay, "mix"), 8 },
        { x (Fx::phaser, "on"), 1 }, { x (Fx::phaser, "rate"), 0.09f }, { x (Fx::phaser, "depth"), 70 }, { x (Fx::phaser, "feedback"), 45 }, { x (Fx::phaser, "mix"), 28 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), 3 }, { x (Fx::reverb, "decay"), 3.4f }, { x (Fx::reverb, "tone"), -30 }, { x (Fx::reverb, "mix"), 0 },
        { ids::macro (0), 50 }, { ids::macro (1), 35 }, { ids::macro (2), 35 }, { ids::macro (3), 65 }, { ids::macro (4), 25 }, { ids::macro (5), 45 },
        { x (Fx::comp, "on"), 1 }, { x (Fx::comp, "amount"), 30 }, { x (Fx::comp, "attack"), 0.6f },
        { ids::voice ("voices"), 12 }, { ids::voice ("drift"), 18 }, { ids::voice ("vel"), 55 }, { ids::voice ("quality"), 0 }, { ids::outGain, 4 } },
        [] (State& state)
        {
            content (state, 0, "Velvet Saw", nullptr, nullptr);
            content (state, 1, "Pulse Width", nullptr, nullptr);
            macros (state, { "Open", "Bite", "Length", "Echo", "Grit", "Space" });
            route (state, srcEnv + 1, f (0, "cutoff"), 32);
            route (state, srcLfo + 0, f (0, "cutoff"), 9, true);
            route (state, srcVelocity, f (0, "cutoff"), 12);
            route (state, srcMacro + 0, f (0, "cutoff"), 34);
            route (state, srcMacro + 1, f (0, "reso"), 62);
            route (state, srcMacro + 2, e (0, "d"), 30);
            route (state, srcMacro + 2, e (1, "d"), 30);
            route (state, srcMacro + 2, e (0, "r"), 26);
            route (state, srcMacro + 2, ids::outGain, -9);
            route (state, srcMacro + 3, x (Fx::delay, "mix"), 42);
            route (state, srcMacro + 3, x (Fx::delay, "feedback"), 44);
            route (state, srcMacro + 4, x (Fx::drive, "amount"), 65);
            route (state, srcMacro + 5, x (Fx::reverb, "mix"), 55);
            route (state, srcWheel, x (Fx::delay, "mix"), 30);
            route (state, srcWheel, x (Fx::delay, "feedback"), 20);
            Patch::writeFxOrder (state, { (int) Fx::drive, (int) Fx::eq, (int) Fx::delay, (int) Fx::phaser, (int) Fx::reverb, (int) Fx::chorus, (int) Fx::comp, (int) Fx::width });
            Patch::writeChords (state, { chord (5, 5, { 5, 8, 0, 3, 7 }), chord (1, 1, { 1, 5, 8, 0, 3 }), chord (10, 10, { 10, 1, 5, 8, 0 }), chord (3, 3, { 3, 7, 10, 0, 5 }),
                                         chord (0, 0, { 0, 3, 7, 10 }), chord (8, 8, { 8, 0, 3, 7 }), chord (5, 5, { 5, 8, 0, 3, 10 }), chord (0, 0, { 0, 3, 7, 10, 5 }) });
        });

    // a club organ: drawbars, a knock in front, a cabinet that turns faster with the wheel
    manager.addFactoryPreset ("Corner Organ", "Chords", List {
        { ids::chord ("one"), 1 }, { ids::key, 7 }, { ids::scale, 1 }, { ids::chord ("size"), 1 }, { ids::chord ("spread"), 0 }, { ids::chord ("invert"), 1 }, { ids::chord ("double"), 1 },
        { s (0, "pos"), 6 }, { s (0, "random"), 40 }, { s (0, "level"), 76 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "route"), is (Route::filter2) }, { s (1, "oct"), 1 }, { s (1, "semi"), 7 }, { s (1, "pos"), 6 }, { s (1, "random"), 0 }, { s (1, "level"), 20 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 4200 }, { f (0, "reso"), 5 }, { f (0, "keys"), 20 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low24) }, { f (1, "cutoff"), 60 }, { f (1, "reso"), 0 }, { f (1, "keys"), 40 },
        { e (0, "a"), 1 }, { e (0, "d"), 180 }, { e (0, "s"), 30 }, { e (0, "r"), 45 },
        { e (1, "a"), 0 }, { e (1, "d"), 150 }, { e (1, "s"), 0 }, { e (1, "r"), 80 },
        { x (Fx::drive, "on"), 1 }, { x (Fx::drive, "type"), is (DriveType::tube) }, { x (Fx::drive, "amount"), 10 }, { x (Fx::drive, "tone"), 10 },
        { x (Fx::chorus, "on"), 1 }, { x (Fx::chorus, "rate"), 0.5f }, { x (Fx::chorus, "depth"), 22 }, { x (Fx::chorus, "delay"), 3.5f }, { x (Fx::chorus, "mix"), 28 },
        { x (Fx::eq, "on"), 1 }, { x (Fx::eq, "lowgain"), -6 }, { x (Fx::eq, "lowfreq"), 65 }, { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), 0 }, { x (Fx::reverb, "decay"), 0.8f }, { x (Fx::reverb, "size"), 40 }, { x (Fx::reverb, "mix"), 0 },
        { ids::macro (0), 20 }, { ids::macro (1), 55 }, { ids::macro (2), 20 }, { ids::macro (3), 35 }, { ids::macro (4), 45 }, { ids::macro (5), 30 },
        { ids::voice ("voices"), 12 }, { ids::voice ("drift"), 5 }, { ids::voice ("vel"), 25 }, { ids::voice ("quality"), 0 }, { ids::outGain, -6 } },
        [] (State& state)
        {
            content (state, 0, "Wheel Organ", nullptr, nullptr);
            content (state, 1, "Basic Shapes", nullptr, nullptr);
            macros (state, { "Stops", "Knock", "Spin", "Grit", "Length", "Space" });
            route (state, srcEnv + 1, f (1, "cutoff"), 88);
            route (state, srcVelocity, s (1, "level"), 18);
            route (state, srcMacro + 0, s (0, "pos"), 90);
            route (state, srcMacro + 1, s (1, "level"), 78);
            route (state, srcMacro + 2, x (Fx::chorus, "rate"), 45);
            route (state, srcMacro + 2, x (Fx::chorus, "depth"), 60);
            route (state, srcMacro + 2, x (Fx::chorus, "mix"), 32);
            route (state, srcMacro + 3, x (Fx::drive, "amount"), 65);
            route (state, srcMacro + 4, e (0, "s"), 65);
            route (state, srcMacro + 4, e (0, "d"), 40);
            route (state, srcMacro + 4, e (0, "r"), 25);
            route (state, srcMacro + 5, x (Fx::reverb, "mix"), 50);
            route (state, srcWheel, x (Fx::chorus, "rate"), 42);
            route (state, srcWheel, x (Fx::chorus, "depth"), 25);
            Patch::writeChords (state, { chord (7, 7, { 7, 10, 2, 5 }), chord (0, 0, { 0, 3, 7, 10, 2 }), chord (2, 2, { 2, 5, 9, 0 }), chord (3, 3, { 3, 7, 10, 2 }),
                                         chord (5, 5, { 5, 9, 0, 7 }), chord (10, 10, { 10, 2, 5, 9 }), chord (2, 2, { 2, 6, 0, 5 }), chord (0, 0, { 0, 3, 7, 10 }) });
        });

    // wide saws for the last chorus; Pump lets them breathe with the beat
    manager.addFactoryPreset ("Last Chorus", "Chords", List {
        { ids::chord ("one"), 1 }, { ids::key, 6 }, { ids::scale, 1 }, { ids::chord ("size"), 0 }, { ids::chord ("spread"), 40 }, { ids::chord ("double"), 3 }, { ids::strum ("time"), 10 },
        { s (0, "pos"), 94 }, { s (0, "unison"), 7 }, { s (0, "detune"), 24 }, { s (0, "blend"), 72 }, { s (0, "level"), 76 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "oct"), 1 }, { s (1, "pos"), 66 }, { s (1, "unison"), 5 }, { s (1, "detune"), 30 }, { s (1, "blend"), 90 }, { s (1, "level"), 56 },
        { f (0, "type"), is (FilterType::low24) }, { f (0, "cutoff"), 420 }, { f (0, "reso"), 10 }, { f (0, "drive"), 15 }, { f (0, "keys"), 25 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low24) }, { f (1, "cutoff"), 105 }, { f (1, "reso"), 0 }, { f (1, "mix"), 0 }, { f (1, "from"), 1 },
        { e (0, "a"), 3 }, { e (0, "d"), 1500 }, { e (0, "s"), 82 }, { e (0, "r"), 320 },
        { e (1, "a"), 2 }, { e (1, "d"), 700 }, { e (1, "s"), 25 }, { e (1, "r"), 400 },
        { l (0, "div"), div ("1/4") }, { l (0, "mode"), is (LfoMode::free) }, { l (0, "voice"), 0 },
        { x (Fx::eq, "on"), 1 }, { x (Fx::eq, "lowgain"), -2.5f }, { x (Fx::eq, "lowfreq"), 160 }, { x (Fx::eq, "highgain"), -3 }, { x (Fx::eq, "highfreq"), 7500 },
        { x (Fx::chorus, "on"), 1 }, { x (Fx::chorus, "mix"), 22 }, { x (Fx::chorus, "rate"), 0.4f },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), 3 }, { x (Fx::reverb, "decay"), 2.4f }, { x (Fx::reverb, "tone"), 10 }, { x (Fx::reverb, "mix"), 0 },
        { x (Fx::comp, "on"), 1 }, { x (Fx::comp, "amount"), 35 }, { x (Fx::comp, "mix"), 70 }, { x (Fx::width, "on"), 1 }, { x (Fx::width, "width"), 90 }, { x (Fx::width, "mono"), 170 },
        { ids::macro (0), 62 }, { ids::macro (1), 45 }, { ids::macro (2), 45 }, { ids::macro (3), 45 }, { ids::macro (4), 45 },
        { ids::voice ("voices"), 12 }, { ids::voice ("drift"), 14 }, { ids::voice ("vel"), 35 }, { ids::voice ("quality"), 0 }, { ids::outGain, -7 } },
        [] (State& state)
        {
            content (state, 0, "Velvet Saw", nullptr, nullptr);
            content (state, 1, "Basic Shapes", nullptr, nullptr);
            shape (state, 0, { { 0, 0, 0 }, { 0.08f, 0, 0.35f }, { 0.62f, 1, 0 }, { 0.88f, 1, 0 }, { 1, 0, 0 } });
            macros (state, { "Open", "Pump", "Wide", "Air", "Space" });
            route (state, srcEnv + 1, f (0, "cutoff"), 12);
            route (state, srcVelocity, f (0, "cutoff"), 10);
            route (state, srcLfo + 0, f (1, "cutoff"), 76);
            route (state, srcMacro + 0, f (0, "cutoff"), 50);
            route (state, srcMacro + 1, f (1, "mix"), 96);
            route (state, srcMacro + 2, s (0, "detune"), 32);
            route (state, srcMacro + 2, s (1, "detune"), 32);
            route (state, srcMacro + 2, x (Fx::width, "width"), 32);
            route (state, srcMacro + 3, x (Fx::eq, "highgain"), 32);
            route (state, srcMacro + 3, s (1, "level"), 22);
            route (state, srcMacro + 4, x (Fx::reverb, "mix"), 48);
            route (state, srcWheel, f (0, "reso"), 40);
            route (state, srcWheel, f (0, "cutoff"), 14);
            Patch::writeChords (state, { chord (6, 6, { 6, 9, 1 }), chord (2, 2, { 2, 6, 9, 4 }), chord (9, 9, { 9, 1, 4 }), chord (4, 4, { 4, 8, 11 }),
                                         chord (11, 11, { 11, 2, 6, 9 }), chord (1, 1, { 1, 4, 8 }), chord (9, 1, { 9, 1, 4 }), chord (4, 8, { 4, 8, 11 }) });
        });

    // a long roll upwards over paper-thin strings, ringing into each other
    manager.addFactoryPreset ("Attic Harp", "Chords", List {
        { ids::chord ("one"), 1 }, { ids::key, 8 }, { ids::scale, 4 }, { ids::chord ("size"), 2 }, { ids::chord ("spread"), 100 }, { ids::chord ("double"), 2 }, { ids::strum ("time"), 620 }, { ids::strum ("lean"), 12 }, { ids::strum ("loose"), 30 }, { ids::strum ("slope"), -12 },
        { s (0, "pos"), 86 }, { s (0, "random"), 0 }, { s (0, "level"), 80 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::spectral) }, { s (1, "route"), is (Route::filter2) }, { s (1, "oct"), 1 }, { s (1, "pos"), 70 }, { s (1, "w1t"), is (Warp::stretch) }, { s (1, "w1"), 16 }, { s (1, "level"), 0 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 330 }, { f (0, "reso"), 5 }, { f (0, "keys"), 45 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::high12) }, { f (1, "cutoff"), 500 }, { f (1, "reso"), 5 },
        { e (0, "a"), 0 }, { e (0, "d"), 620 }, { e (0, "s"), 0 }, { e (0, "r"), 380 }, { e (0, "dc"), -65 },
        { e (1, "a"), 0 }, { e (1, "d"), 900 }, { e (1, "s"), 0 }, { e (1, "r"), 900 }, { e (1, "dc"), -70 },
        { x (Fx::chorus, "on"), 1 }, { x (Fx::chorus, "rate"), 0.25f }, { x (Fx::chorus, "depth"), 35 }, { x (Fx::chorus, "delay"), 12 }, { x (Fx::chorus, "mix"), 15 },
        { x (Fx::delay, "on"), 1 }, { x (Fx::delay, "div"), div ("1/4 D") }, { x (Fx::delay, "feedback"), 42 }, { x (Fx::delay, "tone"), 25 }, { x (Fx::delay, "width"), 90 }, { x (Fx::delay, "mix"), 0 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), 7 }, { x (Fx::reverb, "decay"), 4.5f }, { x (Fx::reverb, "tone"), 10 }, { x (Fx::reverb, "mix"), 0 },
        { ids::macro (0), 50 }, { ids::macro (1), 45 }, { ids::macro (2), 50 }, { ids::macro (3), 35 }, { ids::macro (4), 45 },
        { x (Fx::comp, "on"), 1 }, { x (Fx::comp, "amount"), 30 }, { x (Fx::comp, "attack"), 0.6f }, { x (Fx::comp, "release"), 120 },
        { ids::voice ("voices"), 16 }, { ids::voice ("drift"), 10 }, { ids::voice ("vel"), 75 }, { ids::voice ("quality"), 0 }, { ids::outGain, -1 } },
        [] (State& state)
        {
            content (state, 0, "Struck Wire", nullptr, nullptr);
            content (state, 1, nullptr, "Frozen Keys", nullptr);
            macros (state, { "Bright", "Glass", "Ring", "Echo", "Space" });
            route (state, srcEnv + 1, s (0, "pos"), -72);
            route (state, srcEnv + 1, s (1, "pos"), -60);
            route (state, srcVelocity, f (0, "cutoff"), 14);
            route (state, srcRandom, s (0, "pan"), 24, true);
            route (state, srcRandom, s (1, "pan"), -38, true);
            route (state, srcMacro + 0, f (0, "cutoff"), 52);
            route (state, srcMacro + 1, s (1, "level"), 70);
            route (state, srcMacro + 2, e (0, "d"), 34);
            route (state, srcMacro + 2, e (0, "r"), 32);
            route (state, srcMacro + 2, ids::outGain, -6);
            route (state, srcMacro + 3, x (Fx::delay, "mix"), 48);
            route (state, srcMacro + 4, x (Fx::reverb, "mix"), 60);
            route (state, srcWheel, x (Fx::chorus, "mix"), 60);
            route (state, srcWheel, s (1, "level"), 25);
            Patch::writeChords (state, { chord (8, 8, { 8, 0, 3, 7, 10, 2 }), chord (10, 8, { 10, 2, 5, 8 }), chord (0, 0, { 0, 3, 7, 10, 5 }), chord (3, 7, { 3, 7, 10, 2, 5 }),
                                         chord (5, 5, { 5, 8, 0, 3, 7 }), chord (7, 7, { 7, 10, 2, 5 }), chord (1, 1, { 1, 5, 8, 0, 7 }), chord (0, 0, { 0, 3, 7, 2 }) });
        });

    // voices and bows that take turns while the chord opens from the outside in
    manager.addFactoryPreset ("Choir Loft", "Chords", List {
        { ids::chord ("one"), 1 }, { ids::key, 2 }, { ids::scale, 0 }, { ids::chord ("size"), 1 }, { ids::chord ("spread"), 85 }, { ids::chord ("double"), 1 }, { ids::strum ("time"), 260 }, { ids::strum ("order"), is (StrumOrder::outside) }, { ids::strum ("loose"), 20 },
        { s (0, "type"), is (SourceType::spectral) }, { s (0, "pos"), 34 }, { s (0, "unison"), 3 }, { s (0, "detune"), 20 }, { s (0, "level"), 80 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::sample) }, { s (1, "loop"), is (Loop::pingPong) }, { s (1, "pos"), 6 }, { s (1, "lstart"), 30 }, { s (1, "lend"), 80 }, { s (1, "level"), 76 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::granular) }, { s (2, "pos"), 45 }, { s (2, "size"), 190 }, { s (2, "spray"), 38 }, { s (2, "grains"), 8 }, { s (2, "detune"), 14 }, { s (2, "level"), 84 },
        { s (3, "on"), 1 }, { s (3, "type"), is (SourceType::spectral) }, { s (3, "route"), is (Route::filter2) }, { s (3, "oct"), 1 }, { s (3, "pos"), 55 }, { s (3, "level"), 0 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 300 }, { f (0, "reso"), 8 }, { f (0, "keys"), 30 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::high12) }, { f (1, "cutoff"), 700 }, { f (1, "reso"), 5 },
        { e (0, "a"), 90 }, { e (0, "d"), 2500 }, { e (0, "s"), 88 }, { e (0, "r"), 1300 }, { e (0, "ac"), -20 },
        { ids::blend ("on"), 1 }, { ids::blend ("path"), is (PathType::circle) }, { ids::blend ("div"), div ("2 bars") }, { ids::blend ("offset"), 12 }, { ids::blend ("focus"), 46 },
        { x (Fx::eq, "on"), 1 }, { x (Fx::eq, "lowgain"), -3 }, { x (Fx::eq, "lowfreq"), 180 },
        { x (Fx::chorus, "on"), 1 }, { x (Fx::chorus, "rate"), 0.3f }, { x (Fx::chorus, "mix"), 0 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), 4 }, { x (Fx::reverb, "decay"), 4.2f }, { x (Fx::reverb, "tone"), -5 }, { x (Fx::reverb, "mix"), 0 }, { x (Fx::width, "on"), 1 }, { x (Fx::width, "width"), 100 }, { x (Fx::width, "mono"), 140 },
        { ids::macro (0), 55 }, { ids::macro (1), 35 }, { ids::macro (2), 40 }, { ids::macro (3), 35 }, { ids::macro (4), 45 },
        { ids::voice ("voices"), 12 }, { ids::voice ("drift"), 18 }, { ids::voice ("spread"), 25 }, { ids::voice ("vel"), 45 }, { ids::voice ("quality"), 0 }, { ids::outGain, -6 } },
        [] (State& state)
        {
            content (state, 0, nullptr, "Hall Voices", nullptr);
            content (state, 1, nullptr, nullptr, "Tape Strings");
            content (state, 2, nullptr, nullptr, "Far Choir");
            content (state, 3, nullptr, "Octave Lights", nullptr);
            path (state, { { 0.5f, 0.22f }, { 0.78f, 0.5f }, { 0.5f, 0.78f }, { 0.22f, 0.5f } });
            macros (state, { "Open", "Swell", "Crown", "Warmth", "Space" });
            route (state, srcVelocity, f (0, "cutoff"), 10);
            route (state, srcMacro + 0, f (0, "cutoff"), 50);
            route (state, srcMacro + 1, e (0, "a"), 32);
            route (state, srcMacro + 2, s (3, "level"), 90);
            route (state, srcMacro + 3, x (Fx::chorus, "mix"), 55);
            route (state, srcMacro + 3, x (Fx::eq, "lowgain"), 22);
            route (state, srcMacro + 4, x (Fx::reverb, "mix"), 60);
            route (state, srcWheel, f (0, "cutoff"), 20);
            route (state, srcWheel, s (3, "level"), 25);
            Patch::writeChords (state, { chord (2, 2, { 2, 6, 9, 1, 4 }), chord (9, 1, { 9, 1, 4 }), chord (11, 11, { 11, 2, 6, 9 }), chord (7, 7, { 7, 11, 2, 6, 9 }),
                                         chord (2, 6, { 2, 6, 9 }), chord (4, 4, { 4, 7, 11, 2, 6 }), chord (9, 9, { 9, 2, 4 }), chord (0, 0, { 0, 4, 7, 2 }) });
        });

    // a sampled piano and a soft oscillator on a machine whose belt is tired
    manager.addFactoryPreset ("Worn Cassette", "Chords", List {
        { ids::chord ("one"), 1 }, { ids::key, 0 }, { ids::scale, 0 }, { ids::chord ("size"), 1 }, { ids::chord ("spread"), 30 }, { ids::strum ("time"), 70 }, { ids::strum ("order"), is (StrumOrder::down) }, { ids::strum ("loose"), 65 }, { ids::strum ("slope"), 12 },
        { s (0, "pos"), 30 }, { s (0, "level"), 60 }, { s (0, "w1t"), is (Warp::crush) },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::sample) }, { s (1, "level"), 82 }, { s (1, "w1t"), is (Warp::crush) },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::sample) }, { s (2, "route"), is (Route::filter2) }, { s (2, "keys"), 0 }, { s (2, "loop"), is (Loop::forward) }, { s (2, "lstart"), 10 }, { s (2, "lend"), 92 }, { s (2, "level"), 0 },
        { f (0, "type"), is (FilterType::low24) }, { f (0, "cutoff"), 380 }, { f (0, "reso"), 12 }, { f (0, "keys"), 20 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::high12) }, { f (1, "cutoff"), 420 }, { f (1, "reso"), 5 },
        { e (0, "a"), 4 }, { e (0, "d"), 500 }, { e (0, "s"), 25 }, { e (0, "r"), 110 },
        { l (0, "shape"), is (LfoShape::sine) }, { l (0, "sync"), 0 }, { l (0, "rate"), 0.35f }, { l (0, "voice"), 0 }, { l (0, "mode"), is (LfoMode::free) },
        { l (1, "shape"), is (LfoShape::drift) }, { l (1, "sync"), 0 }, { l (1, "rate"), 1.6f }, { l (1, "voice"), 0 }, { l (1, "mode"), is (LfoMode::free) },
        { x (Fx::drive, "on"), 1 }, { x (Fx::drive, "type"), is (DriveType::tape) }, { x (Fx::drive, "amount"), 34 }, { x (Fx::drive, "tone"), -20 },
        { x (Fx::chorus, "on"), 1 }, { x (Fx::chorus, "rate"), 0.5f }, { x (Fx::chorus, "depth"), 70 }, { x (Fx::chorus, "mix"), 0 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), 5 }, { x (Fx::reverb, "decay"), 1.8f }, { x (Fx::reverb, "tone"), -25 }, { x (Fx::reverb, "mix"), 0 },
        { x (Fx::eq, "on"), 1 }, { x (Fx::eq, "lowgain"), -2 }, { x (Fx::eq, "midgain"), 2.5f }, { x (Fx::eq, "midfreq"), 850 }, { x (Fx::eq, "midq"), 0.6f },
        { ids::macro (0), 55 }, { ids::macro (1), 45 }, { ids::macro (2), 25 }, { ids::macro (3), 30 }, { ids::macro (4), 50 }, { ids::macro (5), 30 },
        { ids::voice ("voices"), 10 }, { ids::voice ("drift"), 20 }, { ids::voice ("vel"), 55 }, { ids::voice ("quality"), 0 }, { ids::outGain, -6 } },
        [] (State& state)
        {
            content (state, 0, "Basic Shapes", nullptr, nullptr);
            content (state, 1, nullptr, nullptr, "Felt Room");
            content (state, 2, nullptr, nullptr, "Vinyl Haze");
            macros (state, { "Open", "Hiss", "Crumble", "Wow", "Length", "Space" });
            for (int k : { 0, 1 }) { route (state, srcLfo + 0, s (k, "fine"), 7, true); route (state, srcLfo + 1, s (k, "fine"), 5, true); }
            route (state, srcVelocity, f (0, "cutoff"), 10);
            route (state, srcMacro + 0, f (0, "cutoff"), 42);
            route (state, srcMacro + 1, s (2, "level"), 80);
            route (state, srcMacro + 2, s (0, "w1"), 80);
            route (state, srcMacro + 2, s (1, "w1"), 80);
            route (state, srcMacro + 3, l (0, "rate"), 30);
            route (state, srcMacro + 3, l (1, "rate"), 22);
            route (state, srcMacro + 3, x (Fx::chorus, "mix"), 60);
            route (state, srcMacro + 4, e (0, "d"), 40);
            route (state, srcMacro + 4, e (0, "r"), 32);
            route (state, srcMacro + 5, x (Fx::reverb, "mix"), 52);
            route (state, srcWheel, x (Fx::chorus, "mix"), 55);
            Patch::writeChords (state, { chord (0, 0, { 0, 4, 7, 11 }), chord (2, 2, { 2, 5, 9, 0 }), chord (4, 4, { 4, 7, 11, 2 }), chord (5, 5, { 5, 9, 0, 4 }),
                                         chord (5, 5, { 5, 8, 0, 2 }), chord (7, 7, { 7, 11, 5, 9, 4 }), chord (9, 9, { 9, 0, 4, 7 }), chord (4, 8, { 4, 8, 11, 2 }) });
        });
}

} // namespace stsynth::presets
