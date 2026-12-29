#include "Kit.h"

/*  Basses. What is wide lies above about 120 Hz: the lowest octave comes from the sub or from a source without unison. Cutoffs are written
    for middle C, two octaves above where these are played; Key Follow brings them down.
    A layer that only knocks at the start goes through a second filter that an envelope opens and shuts: so a macro can still set its level.
    A fall whose depth a macro sets: Coarse rests at the lower end of its range, which Octave makes up for. Env 2 lifts it; Env 4, which stands
    still, pushes it below the end, and the macro takes that push back. What is below the end does not count: the fall always lands
    on the note exactly, however deep it is. */

namespace stsynth::presets
{

void addBasses (st::PresetManager& manager)
{
    // a stone let into still water: weight, a knock as it goes in, and rings that run to the sides
    manager.addFactoryPreset ("Round Stone", "Basses", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "route"), is (Route::direct) }, { s (0, "pos"), 6 }, { s (0, "random"), 0 }, { s (0, "level"), 80 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "route"), is (Route::filter2) }, { s (1, "oct"), 2 }, { s (1, "pos"), 60 }, { s (1, "random"), 0 }, { s (1, "level"), 0 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::wavetable) }, { s (2, "route"), is (Route::filter1) }, { s (2, "oct"), 1 }, { s (2, "pos"), 34 }, { s (2, "unison"), 2 }, { s (2, "detune"), 22 }, { s (2, "blend"), 100 }, { s (2, "random"), 60 }, { s (2, "level"), 0 },
        { ids::sub ("on"), 1 }, { ids::sub ("shape"), is (SubShape::triangle) }, { ids::sub ("level"), 0 },
        { f (0, "type"), is (FilterType::band12) }, { f (0, "cutoff"), 380 }, { f (0, "reso"), 22 }, { f (0, "keys"), 50 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low24) }, { f (1, "cutoff"), 20 }, { f (1, "reso"), 22 },
        { e (0, "a"), 3 }, { e (0, "d"), 900 }, { e (0, "s"), 45 }, { e (0, "r"), 90 }, { e (1, "a"), 0 }, { e (1, "d"), 75 }, { e (1, "s"), 0 }, { e (1, "r"), 40 }, { e (2, "a"), 0 }, { e (2, "d"), 420 }, { e (2, "s"), 0 }, { e (2, "r"), 200 },
        { l (0, "mode"), is (LfoMode::envelope) }, { l (0, "sync"), 0 }, { l (0, "rate"), 0.7f }, { l (0, "stereo"), 12 },
        { ids::fx (Fx::drive, "on"), 1 }, { ids::fx (Fx::drive, "type"), is (DriveType::transformer) }, { ids::fx (Fx::drive, "amount"), 16 },
        { ids::fx (Fx::width, "on"), 1 }, { ids::fx (Fx::width, "width"), 115 }, { ids::fx (Fx::width, "mono"), 170 },
        { ids::macro (0), 15 }, { ids::macro (2), 45 }, { ids::macro (4), 70 }, { ids::macro (5), 50 },
        { ids::voice ("mode"), 1 }, { ids::voice ("legato"), 1 }, { ids::voice ("glide"), 45 }, { ids::voice ("drift"), 4 }, { ids::voice ("vel"), 45 }, { ids::voice ("warmth"), 40 } },
        [] (State& state)
        {
            content (state, 0, "Leaning Sine", nullptr, nullptr);
            for (int i = 1; i < 3; ++i) content (state, i, "Basic Shapes", nullptr, nullptr);
            shape (state, 0, { { 0, 0.3f, 0 }, { 0.05f, 1, 0 }, { 0.14f, 0.15f, 0 }, { 0.24f, 0.8f, 0 }, { 0.35f, 0.12f, 0 }, { 0.47f, 0.6f, 0 }, { 0.61f, 0.1f, 0 }, { 0.77f, 0.4f, 0 }, { 1, 0.05f, 0 } });
            macros (state, { "Edge", "Octave", "Knock", "Grit", "Length", "Rings" });
            route (state, srcMacro + 0, s (0, "pos"), 70);
            route (state, srcMacro + 1, ids::sub ("level"), 95);
            route (state, srcMacro + 2, s (1, "level"), 95);
            route (state, srcEnv + 1, f (1, "cutoff"), 82);
            route (state, srcMacro + 3, ids::fx (Fx::drive, "amount"), 75);
            route (state, srcMacro + 3, s (0, "pos"), 15);
            route (state, srcMacro + 4, e (0, "s"), 55);
            route (state, srcMacro + 4, e (0, "d"), 20);
            route (state, srcMacro + 5, s (2, "level"), 88);
            route (state, srcEnv + 2, s (0, "pos"), 22);
            route (state, srcLfo + 0, f (0, "cutoff"), 26);
            route (state, srcWheel, s (0, "pos"), 25);
            route (state, srcVelocity, s (0, "pos"), 10);
            route (state, srcVelocity, s (1, "level"), 14);
            route (state, srcVelocity, f (1, "cutoff"), 14);
        });

    // saw and pulse through a ladder that snaps shut; behind it a second filter bounces, a little less each time
    manager.addFactoryPreset ("Rubber Lane", "Basses", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "pos"), 66.7f }, { s (0, "random"), 0 }, { s (0, "level"), 80 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "pos"), 26 }, { s (1, "fine"), 5 }, { s (1, "random"), 15 }, { s (1, "level"), 66 },
        { ids::sub ("on"), 1 }, { ids::sub ("shape"), is (SubShape::square) }, { ids::sub ("level"), 46 }, { ids::sub ("route"), is (Route::filter1) },
        { f (0, "type"), is (FilterType::ladder) }, { f (0, "cutoff"), 560 }, { f (0, "reso"), 26 }, { f (0, "drive"), 28 }, { f (0, "keys"), 40 },
        { f (1, "on"), 1 }, { f (1, "from"), 1 }, { f (1, "type"), is (FilterType::low12) }, { f (1, "cutoff"), 380 }, { f (1, "reso"), 42 }, { f (1, "keys"), 40 }, { f (1, "mix"), 0 },
        { e (0, "a"), 1 }, { e (0, "d"), 900 }, { e (0, "s"), 70 }, { e (0, "r"), 90 }, { e (1, "a"), 0 }, { e (1, "d"), 300 }, { e (1, "s"), 22 }, { e (1, "r"), 120 }, { e (2, "a"), 0 }, { e (2, "d"), 80 }, { e (2, "s"), 0 }, { e (2, "r"), 60 },
        { l (0, "mode"), is (LfoMode::envelope) }, { l (0, "sync"), 0 }, { l (0, "rate"), 1.7f },
        { ids::macro (0), 35 }, { ids::macro (1), 20 }, { ids::macro (2), 30 }, { ids::macro (3), 65 }, { ids::macro (4), 45 }, { ids::macro (6), 35 },
        { ids::fx (Fx::drive, "on"), 1 }, { ids::fx (Fx::drive, "type"), is (DriveType::tube) }, { ids::fx (Fx::drive, "amount"), 16 },
        { ids::fx (Fx::chorus, "on"), 1 }, { ids::fx (Fx::chorus, "type"), is (ChorusType::dimension) }, { ids::fx (Fx::chorus, "rate"), 0.3f }, { ids::fx (Fx::chorus, "depth"), 45 }, { ids::fx (Fx::chorus, "delay"), 10 }, { ids::fx (Fx::chorus, "mix"), 15 },
        { ids::voice ("mode"), 1 }, { ids::voice ("legato"), 1 }, { ids::voice ("glide"), 60 }, { ids::voice ("drift"), 12 }, { ids::voice ("warmth"), 45 }, { ids::outGain, 1 } },
        [] (State& state)
        {
            content (state, 0, "Basic Shapes", nullptr, nullptr);
            content (state, 1, "Pulse Width", nullptr, nullptr);
            shape (state, 0, { { 0, 1, -0.2f }, { 0.1f, 0.2f, 0 }, { 0.2f, 0.9f, 0 }, { 0.32f, 0.12f, 0 }, { 0.42f, 0.62f, 0 }, { 0.54f, 0.1f, 0 }, { 0.65f, 0.38f, 0 }, { 0.8f, 0.12f, 0 }, { 1, 0.2f, 0 } });
            macros (state, { "Open", "Bite", "Snap", "Bounce", "Body", "Grit", "Fat" });
            route (state, srcMacro + 0, f (0, "cutoff"), 38);
            route (state, srcMacro + 1, f (0, "reso"), 55);
            route (state, srcMacro + 2, e (1, "d"), -26);
            route (state, srcMacro + 2, e (1, "s"), -14);
            route (state, srcMacro + 3, f (1, "mix"), 100);
            route (state, srcMacro + 4, ids::sub ("level"), 45);
            route (state, srcMacro + 5, f (0, "drive"), 12);
            route (state, srcMacro + 5, ids::fx (Fx::drive, "amount"), 62);
            route (state, srcMacro + 5, ids::fx (Fx::drive, "tone"), 12);
            route (state, srcMacro + 5, ids::outGain, 5);
            route (state, srcMacro + 6, s (1, "fine"), 7);
            route (state, srcMacro + 6, s (1, "level"), 25);
            route (state, srcMacro + 6, ids::fx (Fx::chorus, "mix"), 60);
            route (state, srcEnv + 1, f (0, "cutoff"), 36);
            for (int i = 0; i < 2; ++i) route (state, srcEnv + 2, s (i, "fine"), 14);       // a stretched band begins sharp
            route (state, srcLfo + 0, f (1, "cutoff"), 50);
            route (state, srcWheel, f (0, "cutoff"), 25);
            route (state, srcWheel, f (1, "cutoff"), 20);
            route (state, srcVelocity, f (0, "cutoff"), 14);
            route (state, srcVelocity, s (1, "pos"), 14);
        });

    // one saw and a filter that never sings the same bar twice; what drips from it lands behind the playing
    manager.addFactoryPreset ("Wet Cement", "Basses", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "pos"), 66.7f }, { s (0, "random"), 0 }, { s (0, "level"), 80 },
        { f (0, "type"), is (FilterType::acid) }, { f (0, "cutoff"), 270 }, { f (0, "reso"), 40 }, { f (0, "drive"), 40 }, { f (0, "keys"), 30 },
        { e (0, "a"), 1 }, { e (0, "d"), 1400 }, { e (0, "s"), 60 }, { e (0, "r"), 45 }, { e (1, "a"), 0 }, { e (1, "d"), 320 }, { e (1, "s"), 0 }, { e (1, "r"), 90 },
        { ids::macro (0), 30 }, { ids::macro (1), 55 }, { ids::macro (2), 40 }, { ids::macro (3), 30 }, { ids::macro (5), 30 },
        { ids::fx (Fx::drive, "on"), 1 }, { ids::fx (Fx::drive, "type"), is (DriveType::diode) }, { ids::fx (Fx::drive, "amount"), 22 },
        { ids::fx (Fx::phaser, "on"), 1 }, { ids::fx (Fx::phaser, "rate"), 0.11f }, { ids::fx (Fx::phaser, "depth"), 60 }, { ids::fx (Fx::phaser, "centre"), 1100 }, { ids::fx (Fx::phaser, "feedback"), 35 }, { ids::fx (Fx::phaser, "mix"), 24 },
        { ids::fx (Fx::delay, "on"), 1 }, { ids::fx (Fx::delay, "type"), is (DelayType::bucket) }, { ids::fx (Fx::delay, "div"), div ("1/8 D") }, { ids::fx (Fx::delay, "feedback"), 42 }, { ids::fx (Fx::delay, "tone"), 10 }, { ids::fx (Fx::delay, "width"), 70 }, { ids::fx (Fx::delay, "mix"), 6 }, { ids::fx (Fx::delay, "duck"), 55 },
        { ids::fx (Fx::width, "on"), 1 }, { ids::fx (Fx::width, "width"), 130 }, { ids::fx (Fx::width, "mono"), 200 },
        { l (0, "shape"), is (LfoShape::sine) }, { l (0, "div"), div ("2 bars") }, { l (0, "mode"), is (LfoMode::free) }, { l (0, "voice"), 0 }, { l (1, "shape"), is (LfoShape::drift) }, { l (1, "div"), div ("1/2") }, { l (1, "mode"), is (LfoMode::free) }, { l (1, "voice"), 0 },
        { ids::voice ("mode"), 1 }, { ids::voice ("legato"), 1 }, { ids::voice ("glide"), 70 }, { ids::voice ("drift"), 6 }, { ids::voice ("vel"), 40 }, { ids::voice ("warmth"), 40 } },
        [] (State& state)
        {
            content (state, 0, "Basic Shapes", nullptr, nullptr);
            macros (state, { "Open", "Squelch", "Snap", "Grit", "Hollow", "Echo" });
            route (state, srcMacro + 0, f (0, "cutoff"), 33);
            route (state, srcMacro + 1, f (0, "reso"), 48);
            route (state, srcMacro + 2, e (1, "d"), -26);
            route (state, srcMacro + 3, ids::fx (Fx::drive, "amount"), 70);
            route (state, srcMacro + 4, s (0, "pos"), 33.3f);
            route (state, srcMacro + 5, ids::fx (Fx::delay, "mix"), 42);
            route (state, srcMacro + 5, ids::fx (Fx::delay, "feedback"), 22);
            route (state, srcEnv + 1, f (0, "cutoff"), 33);
            route (state, srcWheel, f (0, "cutoff"), 25);
            route (state, srcWheel, ids::fx (Fx::phaser, "mix"), 25);
            route (state, srcVelocity, f (0, "cutoff"), 18);
            route (state, srcVelocity, f (0, "reso"), 14);
            route (state, srcLfo + 0, f (0, "cutoff"), 10, true);
            route (state, srcLfo + 1, f (0, "reso"), 16, true);
            route (state, srcLfo + 1, f (0, "cutoff"), 7, true);
        });

    // banks of saws that part on one side while they close on the other, breath between them, a still sub below
    manager.addFactoryPreset ("Heavy Fog", "Basses", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "pos"), 66.7f }, { s (0, "unison"), 2 }, { s (0, "detune"), 34 }, { s (0, "blend"), 100 }, { s (0, "level"), 78 }, { s (0, "w1t"), is (Warp::lowCut) }, { s (0, "w1"), 42 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "pos"), 80 }, { s (1, "unison"), 2 }, { s (1, "detune"), 46 }, { s (1, "blend"), 100 }, { s (1, "level"), 64 }, { s (1, "w1t"), is (Warp::lowCut) }, { s (1, "w1"), 42 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::spectral) }, { s (2, "route"), is (Route::direct) }, { s (2, "oct"), 2 }, { s (2, "pos"), 30 }, { s (2, "level"), 6 }, { s (2, "w1t"), is (Warp::lowCut) }, { s (2, "w1"), 50 },
        { ids::sub ("on"), 1 }, { ids::sub ("oct"), 0 }, { ids::sub ("level"), 52 },
        { f (0, "type"), is (FilterType::low24) }, { f (0, "cutoff"), 860 }, { f (0, "reso"), 20 }, { f (0, "drive"), 30 }, { f (0, "keys"), 25 },
        { f (1, "on"), 1 }, { f (1, "from"), 1 }, { f (1, "type"), is (FilterType::phase) }, { f (1, "cutoff"), 520 }, { f (1, "reso"), 40 }, { f (1, "mix"), 24 },
        { e (0, "a"), 12 }, { e (0, "d"), 600 }, { e (0, "s"), 90 }, { e (0, "r"), 200 },
        { l (0, "shape"), is (LfoShape::sine) }, { l (0, "sync"), 0 }, { l (0, "rate"), 0.31f }, { l (0, "mode"), is (LfoMode::free) }, { l (0, "voice"), 0 }, { l (0, "stereo"), 30 },
        { l (1, "shape"), is (LfoShape::sine) }, { l (1, "sync"), 0 }, { l (1, "rate"), 0.19f }, { l (1, "mode"), is (LfoMode::free) }, { l (1, "voice"), 0 }, { l (1, "stereo"), 50 },
        { l (2, "shape"), is (LfoShape::drift) }, { l (2, "div"), div ("2 bars") }, { l (2, "mode"), is (LfoMode::free) }, { l (2, "voice"), 0 },
        { ids::macro (0), 30 }, { ids::macro (1), 40 }, { ids::macro (2), 35 }, { ids::macro (4), 60 }, { ids::macro (5), 30 },
        { ids::fx (Fx::drive, "on"), 1 }, { ids::fx (Fx::drive, "type"), is (DriveType::tube) }, { ids::fx (Fx::drive, "amount"), 16 },
        { ids::fx (Fx::width, "on"), 1 }, { ids::fx (Fx::width, "width"), 90 }, { ids::fx (Fx::width, "mono"), 160 },
        { ids::voice ("mode"), 1 }, { ids::voice ("legato"), 1 }, { ids::voice ("glide"), 80 }, { ids::voice ("drift"), 14 }, { ids::voice ("vel"), 35 }, { ids::voice ("warmth"), 45 } },
        [] (State& state)
        {
            content (state, 0, "Basic Shapes", nullptr, nullptr);
            content (state, 1, "Velvet Saw", nullptr, nullptr);
            content (state, 2, nullptr, "Night Breath", nullptr);
            macros (state, { "Open", "Murk", "Swirl", "Grit", "Weight", "Breath" });
            route (state, srcMacro + 0, f (0, "cutoff"), 38);
            route (state, srcMacro + 1, s (0, "detune"), 40);
            route (state, srcMacro + 1, s (1, "detune"), 40);
            route (state, srcMacro + 1, s (0, "w1"), -30);
            route (state, srcMacro + 1, s (1, "w1"), -30);
            route (state, srcMacro + 2, f (1, "mix"), 76);
            route (state, srcMacro + 2, l (0, "rate"), 30);
            route (state, srcMacro + 3, ids::fx (Fx::drive, "amount"), 65);
            route (state, srcMacro + 4, ids::sub ("level"), 34);
            route (state, srcMacro + 5, s (2, "level"), 70);
            route (state, srcLfo + 0, f (1, "cutoff"), 14, true);
            route (state, srcLfo + 1, f (0, "cutoff"), 12, true);
            route (state, srcLfo + 2, f (0, "cutoff"), 6, true);
            route (state, srcLfo + 2, s (2, "pos"), 60, true);
            route (state, srcWheel, f (0, "cutoff"), 25);
            route (state, srcVelocity, f (0, "cutoff"), 12);
        });

    // a jaw that chews in eighths and says something else on every beat, with a consonant in front of each note
    manager.addFactoryPreset ("Street Talk", "Basses", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "pos"), 34 }, { s (0, "random"), 0 }, { s (0, "route"), is (Route::filter2) }, { s (0, "level"), 60 }, { s (0, "w1t"), is (Warp::fmSub) }, { s (0, "w1"), 26 }, { s (0, "w2t"), is (Warp::lowCut) }, { s (0, "w2"), 30 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "route"), is (Route::direct) }, { s (1, "oct"), 1 }, { s (1, "pos"), 80 }, { s (1, "level"), 0 }, { s (1, "w1t"), is (Warp::lowCut) }, { s (1, "w1"), 60 },
        { ids::sub ("on"), 1 }, { ids::sub ("oct"), 0 }, { ids::sub ("level"), 50 },
        { f (0, "type"), is (FilterType::low24) }, { f (0, "cutoff"), 1200 }, { f (0, "reso"), 25 }, { f (0, "drive"), 30 }, { f (0, "keys"), 15 }, { f (0, "from"), 1 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::vowel) }, { f (1, "cutoff"), 60 }, { f (1, "reso"), 38 }, { f (1, "drive"), 35 }, { f (1, "mix"), 96 },
        { e (0, "a"), 2 }, { e (0, "d"), 700 }, { e (0, "s"), 85 }, { e (0, "r"), 80 }, { e (1, "a"), 0 }, { e (1, "d"), 60 }, { e (1, "s"), 0 }, { e (1, "r"), 40 },
        { l (0, "div"), div ("1/4") }, { l (0, "smooth"), 3 },
        { l (1, "shape"), is (LfoShape::steps) }, { l (1, "div"), div ("2 bars") }, { l (1, "mode"), is (LfoMode::free) }, { l (1, "voice"), 0 }, { l (1, "smooth"), 14 },
        { ids::macro (0), 25 }, { ids::macro (1), 45 }, { ids::macro (2), 58 }, { ids::macro (4), 60 }, { ids::macro (5), 45 },
        { ids::fx (Fx::drive, "on"), 1 }, { ids::fx (Fx::drive, "type"), is (DriveType::diode) }, { ids::fx (Fx::drive, "amount"), 24 },
        { ids::fx (Fx::chorus, "on"), 1 }, { ids::fx (Fx::chorus, "type"), is (ChorusType::dimension) }, { ids::fx (Fx::chorus, "rate"), 0.27f }, { ids::fx (Fx::chorus, "depth"), 50 }, { ids::fx (Fx::chorus, "delay"), 9 }, { ids::fx (Fx::chorus, "mix"), 45 },
        { ids::voice ("mode"), 1 }, { ids::voice ("legato"), 1 }, { ids::voice ("glide"), 55 }, { ids::voice ("drift"), 6 }, { ids::voice ("vel"), 35 }, { ids::voice ("warmth"), 45 }, { ids::outGain, 0.8f } },
        [] (State& state)
        {
            content (state, 0, "Low Growl", nullptr, nullptr);
            content (state, 1, "Sand Grain", nullptr, nullptr);
            shape (state, 0, { { 0, 0.05f, -0.35f }, { 0.22f, 1, 0.2f }, { 0.5f, 0.1f, 0 }, { 0.62f, 0.7f, -0.2f }, { 0.75f, 0.2f, 0.3f }, { 0.88f, 0.55f, 0 }, { 1, 0.05f, 0 } });
            macros (state, { "Vowel", "Growl", "Open", "Grit", "Weight", "Throat" });
            route (state, srcMacro + 0, f (1, "cutoff"), 60);
            route (state, srcMacro + 1, s (0, "w1"), 45);
            route (state, srcMacro + 1, s (0, "pos"), 25);
            route (state, srcMacro + 2, f (0, "cutoff"), 32);
            route (state, srcMacro + 2, f (1, "mix"), -40);
            route (state, srcMacro + 3, ids::fx (Fx::drive, "amount"), 65);
            route (state, srcMacro + 4, ids::sub ("level"), 32);
            route (state, srcMacro + 5, f (1, "reso"), 58);
            route (state, srcMacro + 5, f (1, "drive"), 45);
            route (state, srcLfo + 0, s (0, "pos"), 60);
            route (state, srcLfo + 0, f (0, "cutoff"), 50);
            route (state, srcLfo + 0, f (1, "cutoff"), 46);
            route (state, srcLfo + 1, f (1, "cutoff"), 46);
            route (state, srcLfo + 1, s (0, "pos"), 14, true);
            route (state, srcEnv + 1, s (1, "level"), 34);
            route (state, srcWheel, s (0, "w1"), 25);
            route (state, srcVelocity, s (0, "w1"), 20);
            route (state, srcVelocity, f (0, "cutoff"), 10);
        });

    // a fork struck on the edge of a table: steel at first, a round note after it, two tines beating slowly
    manager.addFactoryPreset ("Blue Fork", "Basses", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "route"), is (Route::direct) }, { s (0, "random"), 0 }, { s (0, "level"), 82 }, { s (0, "w1t"), is (Warp::fmB) }, { s (0, "w1"), 19 }, { s (0, "w2t"), is (Warp::fmC) }, { s (0, "w2"), 5 },
        { s (1, "type"), is (SourceType::wavetable) }, { s (1, "random"), 0 },
        { s (2, "type"), is (SourceType::wavetable) }, { s (2, "oct"), 3 }, { s (2, "semi"), 10 }, { s (2, "fine"), -31 }, { s (2, "random"), 0 },
        { s (3, "on"), 1 }, { s (3, "type"), is (SourceType::wavetable) }, { s (3, "route"), is (Route::filter1) }, { s (3, "oct"), 2 }, { s (3, "unison"), 2 }, { s (3, "detune"), 14 }, { s (3, "blend"), 100 }, { s (3, "random"), 40 }, { s (3, "level"), 0 }, { s (3, "w1t"), is (Warp::fmC) }, { s (3, "w1"), 6 },
        { f (0, "type"), is (FilterType::high12) }, { f (0, "cutoff"), 260 }, { f (0, "reso"), 5 },
        { e (0, "a"), 1 }, { e (0, "d"), 1700 }, { e (0, "s"), 18 }, { e (0, "r"), 130 }, { e (1, "a"), 0 }, { e (1, "d"), 620 }, { e (1, "s"), 0 }, { e (1, "r"), 200 }, { e (2, "a"), 0 }, { e (2, "d"), 110 }, { e (2, "s"), 0 }, { e (2, "r"), 80 },
        { ids::macro (0), 35 }, { ids::macro (1), 35 }, { ids::macro (2), 50 }, { ids::macro (4), 40 },
        { ids::fx (Fx::drive, "on"), 1 }, { ids::fx (Fx::drive, "type"), is (DriveType::transformer) }, { ids::fx (Fx::drive, "amount"), 14 },
        { ids::fx (Fx::chorus, "on"), 1 }, { ids::fx (Fx::chorus, "type"), is (ChorusType::dimension) }, { ids::fx (Fx::chorus, "rate"), 0.24f }, { ids::fx (Fx::chorus, "depth"), 50 }, { ids::fx (Fx::chorus, "delay"), 11 }, { ids::fx (Fx::chorus, "mix"), 15 },
        { ids::voice ("voices"), 4 }, { ids::voice ("drift"), 8 }, { ids::voice ("vel"), 55 }, { ids::voice ("warmth"), 35 }, { ids::outGain, -1.7f } },
        [] (State& state)
        {
            for (int i = 0; i < 4; ++i) content (state, i, "Basic Shapes", nullptr, nullptr);
            macros (state, { "Bite", "Tine", "Length", "Grit", "Hum" });
            route (state, srcMacro + 0, s (0, "w1"), 32);
            route (state, srcMacro + 1, s (0, "w2"), 26);
            route (state, srcMacro + 1, s (3, "w1"), 20);
            route (state, srcMacro + 2, e (0, "d"), 26);
            route (state, srcMacro + 2, e (1, "d"), 14);
            route (state, srcMacro + 3, ids::fx (Fx::drive, "amount"), 75);
            route (state, srcMacro + 4, s (3, "level"), 90);
            route (state, srcMacro + 4, ids::fx (Fx::chorus, "mix"), 70);
            route (state, srcEnv + 1, s (0, "w1"), 26);
            route (state, srcEnv + 2, s (0, "w2"), 18);
            route (state, srcEnv + 2, s (3, "w1"), 24);
            route (state, srcWheel, s (0, "w1"), 18);
            route (state, srcWheel, s (3, "level"), 25);
            route (state, srcVelocity, s (0, "w1"), 16);
            route (state, srcVelocity, s (0, "w2"), 10);
        });

    // a drum that is a bass: the pitch falls into the note, the skin beats twice, like a heart, and the note stays
    manager.addFactoryPreset ("Chest Drum", "Basses", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "route"), is (Route::direct) }, { s (0, "pos"), 5 }, { s (0, "random"), 0 }, { s (0, "level"), 86 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "route"), is (Route::filter1) }, { s (1, "oct"), 3 }, { s (1, "pos"), 85 }, { s (1, "random"), 0 }, { s (1, "level"), 0 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::wavetable) }, { s (2, "route"), is (Route::filter2) }, { s (2, "oct"), 1 }, { s (2, "coarse"), 7.2f }, { s (2, "random"), 0 }, { s (2, "pan"), -45 }, { s (2, "level"), 0 }, { s (2, "w1t"), is (Warp::ringD) }, { s (2, "w1"), 30 },
        { s (3, "on"), 1 }, { s (3, "type"), is (SourceType::wavetable) }, { s (3, "route"), is (Route::filter2) }, { s (3, "oct"), 2 }, { s (3, "coarse"), 1.9f }, { s (3, "random"), 0 }, { s (3, "pan"), 45 }, { s (3, "level"), 0 },
        { f (0, "type"), is (FilterType::low24) }, { f (0, "cutoff"), 20 }, { f (0, "reso"), 5 }, { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low24) }, { f (1, "cutoff"), 24 }, { f (1, "reso"), 10 },
        { e (0, "a"), 0 }, { e (0, "d"), 1700 }, { e (0, "s"), 0 }, { e (0, "r"), 260 }, { e (0, "dc"), -35 }, { e (1, "a"), 0 }, { e (1, "d"), 90 }, { e (1, "s"), 0 }, { e (1, "r"), 90 }, { e (1, "dc"), -75 },
        { e (2, "a"), 0 }, { e (2, "d"), 90 }, { e (2, "s"), 0 }, { e (2, "r"), 60 }, 
        { l (0, "mode"), is (LfoMode::envelope) }, { l (0, "sync"), 0 }, { l (0, "rate"), 1.3f },
        { ids::macro (0), 35 }, { ids::macro (1), 40 }, { ids::macro (2), 45 }, { ids::macro (3), 50 }, { ids::macro (4), 15 }, { ids::macro (5), 45 },
        { ids::fx (Fx::drive, "on"), 1 }, { ids::fx (Fx::drive, "type"), is (DriveType::transformer) }, { ids::fx (Fx::drive, "amount"), 10 },
        { ids::fx (Fx::width, "on"), 1 }, { ids::fx (Fx::width, "width"), 125 }, { ids::fx (Fx::width, "mono"), 160 },
        { ids::voice ("mode"), 1 }, { ids::voice ("legato"), 1 }, { ids::voice ("glide"), 110 }, { ids::voice ("drift"), 4 }, { ids::voice ("vel"), 45 }, { ids::voice ("warmth"), 35 } },
        [] (State& state)
        {
            content (state, 0, "Leaning Sine", nullptr, nullptr);
            content (state, 1, "Sand Grain", nullptr, nullptr);
            for (int i = 2; i < 4; ++i) content (state, i, "Basic Shapes", nullptr, nullptr);
            shape (state, 0, { { 0, 1, -0.45f }, { 0.33f, 0.12f, 0 }, { 0.36f, 0.72f, -0.45f }, { 0.8f, 0.05f, 0 }, { 1, 0, 0 } });
            macros (state, { "Punch", "Grit", "Click", "Tail", "Body", "Skin" });
            route (state, srcMacro + 0, e (1, "d"), 20);
            route (state, srcMacro + 1, ids::fx (Fx::drive, "amount"), 80);
            route (state, srcMacro + 2, s (1, "level"), 95);
            route (state, srcMacro + 3, e (0, "d"), 24);
            route (state, srcMacro + 3, e (0, "r"), 24);
            route (state, srcMacro + 4, s (0, "pos"), 70);
            for (int i = 2; i < 4; ++i)
            {
                route (state, srcMacro + 5, s (i, "level"), i == 2 ? 80.0f : 72.0f);
                route (state, srcEnv + 1, s (i, "coarse"), 5);
            }
            route (state, srcEnv + 1, s (0, "coarse"), 25);
            route (state, srcEnv + 2, f (0, "cutoff"), 90);
            route (state, srcLfo + 0, f (1, "cutoff"), 68);
            route (state, srcVelocity, f (1, "cutoff"), 14);
            route (state, srcVelocity, s (1, "level"), 14);
            route (state, srcWheel, s (0, "pos"), 45);
        });

    // a string, the wood it hangs on and the finger that leaves it; held long enough, the note begins to sing
    manager.addFactoryPreset ("Bare Hands", "Basses", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "pos"), 14 }, { s (0, "random"), 10 }, { s (0, "level"), 76 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::sample) }, { s (1, "route"), is (Route::filter2) }, { s (1, "level"), 32 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::wavetable) }, { s (2, "route"), is (Route::filter2) }, { s (2, "oct"), 1 }, { s (2, "pos"), 60 }, { s (2, "keys"), 0 }, { s (2, "level"), 0 },
        { ids::sub ("on"), 1 }, { ids::sub ("oct"), 0 }, { ids::sub ("level"), 40 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 1150 }, { f (0, "reso"), 18 }, { f (0, "keys"), 35 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::high12) }, { f (1, "cutoff"), 200 },
        { e (0, "a"), 2 }, { e (0, "d"), 3000 }, { e (0, "s"), 0 }, { e (0, "r"), 120 }, { e (1, "a"), 700 }, { e (1, "ac"), -45 }, { e (1, "s"), 100 }, { e (1, "r"), 200 }, { e (2, "a"), 0 }, { e (2, "d"), 45 }, { e (2, "s"), 0 }, { e (2, "r"), 30 },
        { l (0, "shape"), is (LfoShape::sine) }, { l (0, "sync"), 0 }, { l (0, "rate"), 4.7f }, { l (0, "delay"), 450 }, { l (0, "rise"), 900 }, { l (1, "shape"), is (LfoShape::drift) }, { l (1, "sync"), 0 }, { l (1, "rate"), 0.6f },
        { ids::macro (0), 40 }, { ids::macro (1), 45 }, { ids::macro (3), 45 }, { ids::macro (4), 25 }, { ids::macro (5), 40 },
        { ids::fx (Fx::drive, "on"), 1 }, { ids::fx (Fx::drive, "type"), is (DriveType::tube) }, { ids::fx (Fx::drive, "amount"), 12 },
        { ids::fx (Fx::eq, "on"), 1 }, { ids::fx (Fx::eq, "midfreq"), 210 }, { ids::fx (Fx::eq, "midq"), 1.1f }, { ids::fx (Fx::eq, "midgain"), 0 },
        { ids::fx (Fx::comp, "on"), 1 }, { ids::fx (Fx::comp, "amount"), 45 }, { ids::fx (Fx::comp, "attack"), 7 }, { ids::fx (Fx::comp, "release"), 110 },
        { ids::fx (Fx::reverb, "on"), 1 }, { ids::fx (Fx::reverb, "type"), is (ReverbType::room) }, { ids::fx (Fx::reverb, "decay"), 0.8f }, { ids::fx (Fx::reverb, "size"), 38 }, { ids::fx (Fx::reverb, "predelay"), 8 }, { ids::fx (Fx::reverb, "tone"), 10 }, { ids::fx (Fx::reverb, "mix"), 4 }, { ids::fx (Fx::reverb, "duck"), 20 },
        { ids::fx (Fx::width, "on"), 1 }, { ids::fx (Fx::width, "width"), 125 }, { ids::fx (Fx::width, "mono"), 170 },
        { ids::voice ("mode"), 1 }, { ids::voice ("glide"), 0 }, { ids::voice ("drift"), 18 }, { ids::outGain, -1.5f }, { ids::voice ("vel"), 60 }, { ids::voice ("warmth"), 40 } },
        [] (State& state)
        {
            content (state, 0, "Struck Wire", nullptr, nullptr);
            content (state, 1, nullptr, nullptr, "Nylon Garden");
            content (state, 2, "Sand Grain", nullptr, nullptr);
            macros (state, { "Bright", "Finger", "Mute", "Wood", "Room", "Sing" });
            route (state, srcMacro + 0, f (0, "cutoff"), 32);
            route (state, srcMacro + 0, s (0, "pos"), -14);
            route (state, srcMacro + 1, s (1, "level"), 80);
            route (state, srcMacro + 1, s (2, "w1"), 16);
            route (state, srcMacro + 1, f (0, "reso"), 25);
            route (state, srcMacro + 1, f (0, "cutoff"), 10);
            route (state, srcMacro + 2, e (0, "d"), -28);
            route (state, srcMacro + 2, f (0, "cutoff"), -16);
            route (state, srcMacro + 3, ids::fx (Fx::eq, "midgain"), 24);
            route (state, srcMacro + 4, ids::fx (Fx::reverb, "mix"), 58);
            route (state, srcMacro + 5, f (0, "reso"), 55);
            route (state, srcMacro + 5, e (1, "a"), -12);
            route (state, srcEnv + 1, s (0, "pos"), 38);
            route (state, srcEnv + 2, s (2, "level"), 34);
            route (state, srcEnv + 2, f (0, "cutoff"), 12);
            route (state, srcLfo + 0, s (0, "fine"), 3, true);
            route (state, srcLfo + 0, f (0, "cutoff"), 5, true);
            route (state, srcLfo + 1, f (0, "cutoff"), 10, true);
            route (state, srcLfo + 1, s (0, "pos"), 14, true);
            route (state, srcWheel, ids::fx (Fx::drive, "amount"), 45);
            route (state, srcWheel, f (0, "cutoff"), 22);
            route (state, srcWheel, s (0, "pos"), 45);
            route (state, srcWheel, f (0, "reso"), 35);
            route (state, srcVelocity, f (0, "cutoff"), 27);
            route (state, srcVelocity, s (0, "pos"), -14);
            route (state, srcVelocity, s (1, "level"), 14);
        });

    // a very small machine in a deep cellar: every note is thrown in like a coin, from two octaves up
    manager.addFactoryPreset ("Coin Cellar", "Basses", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "route"), is (Route::filter2) }, { s (0, "random"), 0 }, { s (0, "level"), 75 }, { s (0, "w1t"), is (Warp::quantise) },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "route"), is (Route::filter1) }, { s (1, "oct"), 1 }, { s (1, "pos"), 20 }, { s (1, "random"), 0 }, { s (1, "level"), 14 }, { s (1, "w1t"), is (Warp::crush) },
        { f (0, "type"), is (FilterType::high12) }, { f (0, "cutoff"), 180 }, { f (0, "reso"), 5 }, { f (1, "on"), 1 }, { f (1, "from"), 1 }, { f (1, "type"), is (FilterType::low12) }, { f (1, "cutoff"), 2000 }, { f (1, "reso"), 5 }, { f (1, "keys"), 30 },
        { e (0, "a"), 0 }, { e (0, "d"), 300 }, { e (0, "s"), 78 }, { e (0, "r"), 12 }, { e (1, "a"), 0 }, { e (1, "d"), 340 }, { e (1, "s"), 0 }, { e (1, "r"), 30 },
        { l (0, "shape"), is (LfoShape::square) }, { l (0, "div"), div ("1/16") }, { l (0, "phase"), 180 },
        { l (1, "mode"), is (LfoMode::envelope) }, { l (1, "sync"), 0 }, { l (1, "rate"), 8 },
        { ids::macro (0), 45 }, { ids::macro (1), 0 }, { ids::macro (2), 15 }, { ids::macro (3), 25 },
        { ids::fx (Fx::drive, "on"), 1 }, { ids::fx (Fx::drive, "type"), is (DriveType::crush) }, { ids::fx (Fx::drive, "amount"), 8 },
        { ids::fx (Fx::delay, "on"), 1 }, { ids::fx (Fx::delay, "type"), is (DelayType::clean) }, { ids::fx (Fx::delay, "div"), div ("1/8 D") }, { ids::fx (Fx::delay, "feedback"), 36 }, { ids::fx (Fx::delay, "tone"), -15 }, { ids::fx (Fx::delay, "width"), 90 }, { ids::fx (Fx::delay, "mix"), 0 }, { ids::fx (Fx::delay, "duck"), 45 },
        { ids::fx (Fx::width, "on"), 1 }, { ids::fx (Fx::width, "width"), 140 }, { ids::fx (Fx::width, "mono"), 180 },
        { ids::voice ("mode"), 1 }, { ids::voice ("glide"), 0 }, { ids::voice ("drift"), 0 }, { ids::voice ("vel"), 40 }, { ids::voice ("quality"), 0 }, { ids::outGain, 1.8f }, { ids::voice ("warmth"), 35 } },
        [] (State& state)
        {
            content (state, 0, "Chip Steps", nullptr, nullptr);
            content (state, 1, "Chip Steps", nullptr, nullptr);
            shape (state, 1, { { 0, 1, 0 }, { 0.3f, 1, 0 }, { 0.3f, 0.7917f, 0 }, { 0.6f, 0.7917f, 0 }, { 0.6f, 0.5f, 0 }, { 0.92f, 0.5f, 0 }, { 0.92f, 0, 0 }, { 1, 0, 0 } });
            macros (state, { "Pulse", "Shape", "Crush", "Echo" });
            route (state, srcMacro + 0, s (1, "level"), 60);
            route (state, srcMacro + 0, ids::outGain, -4);
            route (state, srcMacro + 1, s (0, "pos"), 80);
            route (state, srcMacro + 1, s (1, "pos"), 60);
            route (state, srcMacro + 2, ids::fx (Fx::drive, "amount"), 75);
            route (state, srcMacro + 2, s (0, "w1"), 72);
            route (state, srcMacro + 2, s (1, "w1"), 60);
            route (state, srcMacro + 3, ids::fx (Fx::delay, "mix"), 50);
            route (state, srcLfo + 0, s (1, "pos"), 20);
            route (state, srcLfo + 1, s (1, "coarse"), 25);         // two octaves, a fourth less, one octave, home
            route (state, srcEnv + 1, f (1, "cutoff"), 30);
            route (state, srcEnv + 1, s (1, "level"), 20);
            route (state, srcWheel, s (1, "level"), 35);
            route (state, srcWheel, f (1, "cutoff"), 20);
            route (state, srcVelocity, s (1, "level"), 15);
            route (state, srcVelocity, f (1, "cutoff"), 16);
        });

    // drawbars, a knock on every key, a cabinet that turns, and the room behind the door
    manager.addFactoryPreset ("Back Room", "Basses", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "pos"), 48 }, { s (0, "random"), 0 }, { s (0, "level"), 76 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "route"), is (Route::filter2) }, { s (1, "oct"), 2 }, { s (1, "pos"), 66.7 }, { s (1, "random"), 0 }, { s (1, "level"), 0 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::wavetable) }, { s (2, "oct"), 3 }, { s (2, "pos"), 30 }, { s (2, "random"), 0 }, { s (2, "level"), 28 },
        { ids::sub ("on"), 1 }, { ids::sub ("oct"), 0 }, { ids::sub ("level"), 50 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 4200 }, { f (0, "reso"), 14 }, { f (0, "keys"), 30 }, { f (0, "drive"), 15 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low24) }, { f (1, "cutoff"), 20 }, { f (1, "reso"), 0 },
        { e (0, "a"), 1 }, { e (0, "d"), 260 }, { e (0, "s"), 52 }, { e (0, "r"), 60 }, { e (1, "a"), 0 }, { e (1, "d"), 210 }, { e (1, "s"), 0 }, { e (1, "r"), 60 },
        { ids::macro (0), 35 }, { ids::macro (1), 45 }, { ids::macro (2), 35 }, { ids::macro (3), 45 }, { ids::macro (4), 40 }, { ids::macro (5), 30 },
        { ids::fx (Fx::drive, "on"), 1 }, { ids::fx (Fx::drive, "type"), is (DriveType::tube) }, { ids::fx (Fx::drive, "amount"), 24 }, { ids::fx (Fx::drive, "tone"), 10 },
        { ids::fx (Fx::chorus, "on"), 1 }, { ids::fx (Fx::chorus, "type"), is (ChorusType::vintage) }, { ids::fx (Fx::chorus, "rate"), 0.8f }, { ids::fx (Fx::chorus, "depth"), 40 }, { ids::fx (Fx::chorus, "delay"), 4 }, { ids::fx (Fx::chorus, "mix"), 0 },
        { ids::fx (Fx::reverb, "on"), 1 }, { ids::fx (Fx::reverb, "type"), is (ReverbType::room) }, { ids::fx (Fx::reverb, "decay"), 0.9f }, { ids::fx (Fx::reverb, "size"), 45 }, { ids::fx (Fx::reverb, "predelay"), 14 }, { ids::fx (Fx::reverb, "tone"), 5 }, { ids::fx (Fx::reverb, "mix"), 0 }, { ids::fx (Fx::reverb, "duck"), 35 },
        { l (0, "shape"), is (LfoShape::sine) }, { l (0, "sync"), 0 }, { l (0, "rate"), 0.8f }, { l (0, "mode"), is (LfoMode::free) }, { l (0, "voice"), 0 }, { l (0, "stereo"), 50 }, { ids::fx (Fx::width, "on"), 1 }, { ids::fx (Fx::width, "width"), 110 }, { ids::fx (Fx::width, "mono"), 170 },
        { ids::voice ("voices"), 4 }, { ids::voice ("drift"), 8 }, { ids::voice ("vel"), 45 }, { ids::fx (Fx::comp, "on"), 1 }, { ids::fx (Fx::comp, "amount"), 35 }, { ids::fx (Fx::comp, "attack"), 8 }, { ids::fx (Fx::comp, "release"), 110 }, { ids::outGain, -2 }, { ids::voice ("warmth"), 45 } },
        [] (State& state)
        {
            content (state, 0, "Wheel Organ", nullptr, nullptr);
            content (state, 1, "Basic Shapes", nullptr, nullptr);
            content (state, 2, "Wheel Organ", nullptr, nullptr);
            macros (state, { "Bars", "Knock", "Grit", "Length", "Swirl", "Room" });
            route (state, srcMacro + 0, s (0, "pos"), 52);
            route (state, srcMacro + 0, s (2, "level"), 28);
            route (state, srcMacro + 0, f (0, "cutoff"), 20);
            route (state, srcMacro + 1, s (1, "level"), 100);
            route (state, srcMacro + 2, ids::fx (Fx::drive, "amount"), 70);
            route (state, srcMacro + 3, e (0, "s"), 40);
            route (state, srcMacro + 3, e (0, "d"), 15);
            route (state, srcMacro + 4, ids::fx (Fx::chorus, "mix"), 65);
            route (state, srcMacro + 4, l (0, "rate"), 28);
            route (state, srcMacro + 5, ids::fx (Fx::reverb, "mix"), 50);
            route (state, srcEnv + 1, f (1, "cutoff"), 84);
            route (state, srcWheel, l (0, "rate"), 26);
            route (state, srcWheel, s (0, "pos"), 25);
            route (state, srcVelocity, f (0, "cutoff"), 14);
            route (state, srcVelocity, s (1, "level"), 14);
            route (state, srcLfo + 0, f (0, "cutoff"), 16, true);
            route (state, srcLfo + 0, s (0, "level"), 10, true);
            route (state, srcLfo + 0, s (2, "level"), 14, true);
            route (state, srcLfo + 0, s (2, "pan"), 40, true);
        });

    // sheet metal dragged along in time inside an iron hall, a sine holding the floor
    manager.addFactoryPreset ("Rust Engine", "Basses", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "pos"), 30 }, { s (0, "random"), 0 }, { s (0, "level"), 58 }, { s (0, "w1t"), is (Warp::ringB) }, { s (0, "w1"), 10 }, { s (0, "w2t"), is (Warp::fmC) }, { s (0, "w2"), 8 },
        { s (1, "type"), is (SourceType::wavetable) }, { s (1, "coarse"), 18.6f }, { s (1, "random"), 0 },
        { s (2, "type"), is (SourceType::wavetable) }, { s (2, "oct"), 1 }, { s (2, "pos"), 40 }, { s (2, "random"), 0 },
        { ids::sub ("on"), 1 }, { ids::sub ("oct"), 0 }, { ids::sub ("level"), 52 },
        { f (0, "type"), is (FilterType::low24) }, { f (0, "cutoff"), 540 }, { f (0, "reso"), 30 }, { f (0, "keys"), 20 }, { f (0, "drive"), 40 },
        { f (1, "on"), 1 }, { f (1, "from"), 1 }, { f (1, "type"), is (FilterType::combMinus) }, { f (1, "cutoff"), 520 }, { f (1, "reso"), 55 }, { f (1, "keys"), 100 }, { f (1, "mix"), 30 },
        { e (0, "a"), 2 }, { e (0, "d"), 500 }, { e (0, "s"), 88 }, { e (0, "r"), 70 },
        { l (0, "div"), div ("1/4") }, { l (0, "smooth"), 3 },
        { l (1, "shape"), is (LfoShape::drift) }, { l (1, "sync"), 0 }, { l (1, "rate"), 0.17f }, { l (1, "mode"), is (LfoMode::free) }, { l (1, "voice"), 0 }, { l (1, "stereo"), 35 },
        { ids::macro (0), 35 }, { ids::macro (1), 30 }, { ids::macro (2), 30 }, { ids::macro (3), 30 }, { ids::macro (5), 60 }, { ids::macro (6), 25 },
        { ids::fx (Fx::drive, "on"), 1 }, { ids::fx (Fx::drive, "type"), is (DriveType::diode) }, { ids::fx (Fx::drive, "amount"), 24 }, { ids::fx (Fx::drive, "tone"), -12 },
        { ids::fx (Fx::chorus, "on"), 1 }, { ids::fx (Fx::chorus, "type"), is (ChorusType::dimension) }, { ids::fx (Fx::chorus, "rate"), 0.35f }, { ids::fx (Fx::chorus, "depth"), 55 }, { ids::fx (Fx::chorus, "delay"), 16 }, { ids::fx (Fx::chorus, "mix"), 10 },
        { ids::fx (Fx::delay, "on"), 1 }, { ids::fx (Fx::delay, "type"), is (DelayType::tape) }, { ids::fx (Fx::delay, "div"), div ("1/16") }, { ids::fx (Fx::delay, "feedback"), 38 }, { ids::fx (Fx::delay, "tone"), 15 }, { ids::fx (Fx::delay, "width"), 75 }, { ids::fx (Fx::delay, "mix"), 0 }, { ids::fx (Fx::delay, "duck"), 60 },
        { ids::voice ("mode"), 1 }, { ids::voice ("legato"), 1 }, { ids::voice ("glide"), 40 }, { ids::voice ("drift"), 6 }, { ids::voice ("vel"), 35 }, { ids::voice ("warmth"), 45 } },
        [] (State& state)
        {
            content (state, 0, "Torn Sync", nullptr, nullptr);
            content (state, 1, "Basic Shapes", nullptr, nullptr);
            content (state, 2, "Ring Sheet", nullptr, nullptr);
            shape (state, 0, { { 0, 1, -0.5f }, { 0.24f, 0.15f, 0 }, { 0.25f, 0.75f, -0.4f }, { 0.49f, 0.1f, 0 }, { 0.5f, 0.45f, 0.3f }, { 0.74f, 0.95f, 0 }, { 0.75f, 0.3f, -0.4f }, { 1, 0, 0 } });
            macros (state, { "Rust", "Teeth", "Open", "Scrape", "Grit", "Weight", "Hall" });
            route (state, srcMacro + 0, s (0, "w1"), 85);
            route (state, srcMacro + 1, s (0, "w2"), 42);
            route (state, srcMacro + 2, f (0, "cutoff"), 30);
            route (state, srcMacro + 3, f (1, "mix"), 70);
            route (state, srcMacro + 3, f (1, "reso"), 12);
            route (state, srcMacro + 4, ids::fx (Fx::drive, "amount"), 65);
            route (state, srcMacro + 5, ids::sub ("level"), 30);
            route (state, srcMacro + 6, ids::fx (Fx::delay, "mix"), 45);
            route (state, srcMacro + 6, ids::fx (Fx::chorus, "mix"), 60);
            route (state, srcLfo + 0, f (0, "cutoff"), 26);
            route (state, srcLfo + 0, s (0, "pos"), 40);
            route (state, srcLfo + 1, f (0, "cutoff"), 10, true);
            route (state, srcLfo + 1, s (2, "pos"), 40, true);
            route (state, srcWheel, f (0, "cutoff"), 24);
            route (state, srcVelocity, s (0, "w2"), 12);
            route (state, srcVelocity, f (0, "cutoff"), 8);
        });

    // a recording from far below, turning slowly in black water, and thin ice singing a long way above it
    manager.addFactoryPreset ("Ice Shelf", "Basses", List {
        { s (0, "type"), is (SourceType::sample) }, { s (0, "route"), is (Route::filter1) }, { s (0, "root"), 36 }, { s (0, "pos"), 8 }, { s (0, "loop"), is (Loop::pingPong) }, { s (0, "lstart"), 20 }, { s (0, "lend"), 85 }, { s (0, "level"), 86 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::spectral) }, { s (1, "route"), is (Route::filter2) }, { s (1, "oct"), 1 }, { s (1, "pos"), 10 }, { s (1, "unison"), 2 }, { s (1, "detune"), 24 }, { s (1, "level"), 38 }, { s (1, "w1t"), is (Warp::smear) }, { s (1, "w1"), 25 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::spectral) }, { s (2, "route"), is (Route::filter2) }, { s (2, "oct"), 3 }, { s (2, "pos"), 35 }, { s (2, "level"), 0 }, { s (2, "w1t"), is (Warp::stretch) }, { s (2, "w1"), 6 },
        { ids::sub ("on"), 1 }, { ids::sub ("oct"), 0 }, { ids::sub ("level"), 56 },
        { f (0, "type"), is (FilterType::low24) }, { f (0, "cutoff"), 260 }, { f (0, "reso"), 12 }, { f (0, "keys"), 20 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::high12) }, { f (1, "cutoff"), 190 }, { f (1, "reso"), 5 },
        { e (0, "a"), 45 }, { e (0, "d"), 1000 }, { e (0, "s"), 88 }, { e (0, "r"), 700 },
        { l (0, "shape"), is (LfoShape::drift) }, { l (0, "div"), div ("2 bars") }, { l (1, "shape"), is (LfoShape::sine) }, { l (1, "sync"), 0 }, { l (1, "rate"), 0.41f }, { l (1, "stereo"), 40 },
        { l (2, "shape"), is (LfoShape::drift) }, { l (2, "sync"), 0 }, { l (2, "rate"), 0.33f }, { l (2, "stereo"), 50 },
        { ids::macro (0), 35 }, { ids::macro (1), 40 }, { ids::macro (2), 15 }, { ids::macro (4), 40 }, { ids::macro (5), 55 }, { ids::macro (6), 55 },
        { ids::fx (Fx::reverb, "on"), 1 }, { ids::fx (Fx::reverb, "type"), is (ReverbType::nebula) }, { ids::fx (Fx::reverb, "decay"), 5.5f }, { ids::fx (Fx::reverb, "size"), 85 }, { ids::fx (Fx::reverb, "predelay"), 20 }, { ids::fx (Fx::reverb, "tone"), 5 }, { ids::fx (Fx::reverb, "mix"), 8 }, { ids::fx (Fx::reverb, "duck"), 30 },
        { ids::fx (Fx::drive, "on"), 1 }, { ids::fx (Fx::drive, "type"), is (DriveType::tape) }, { ids::fx (Fx::drive, "amount"), 16 },
        { ids::fx (Fx::width, "on"), 1 }, { ids::fx (Fx::width, "width"), 100 }, { ids::fx (Fx::width, "mono"), 160 },
        { ids::voice ("mode"), 1 }, { ids::voice ("legato"), 1 }, { ids::voice ("glide"), 140 }, { ids::voice ("drift"), 22 }, { ids::voice ("vel"), 40 }, { ids::voice ("warmth"), 35 } },
        [] (State& state)
        {
            content (state, 0, nullptr, nullptr, "Deep Current");
            content (state, 1, nullptr, "Low Tide", nullptr);
            content (state, 2, nullptr, "Bowed Glass", nullptr);
            macros (state, { "Open", "Tide", "Swell", "Grit", "Space", "Weight", "Ice" });
            route (state, srcMacro + 0, f (0, "cutoff"), 46);
            route (state, srcMacro + 0, s (1, "level"), 18);
            route (state, srcMacro + 0, ids::fx (Fx::reverb, "tone"), 25);
            route (state, srcMacro + 1, s (1, "level"), 26);
            route (state, srcMacro + 1, s (1, "pos"), 60);
            route (state, srcMacro + 2, e (0, "a"), 34);
            route (state, srcMacro + 3, ids::fx (Fx::drive, "amount"), 70);
            route (state, srcMacro + 4, ids::fx (Fx::reverb, "mix"), 50);
            route (state, srcMacro + 5, ids::sub ("level"), 30);
            route (state, srcMacro + 6, s (2, "level"), 48);
            route (state, srcLfo + 0, s (1, "pos"), 25, true);
            route (state, srcLfo + 0, s (2, "pos"), 50, true);
            route (state, srcLfo + 1, f (0, "cutoff"), 8, true);
            route (state, srcLfo + 2, s (2, "level"), 16, true);
            route (state, srcWheel, s (1, "level"), 28);
            route (state, srcWheel, f (0, "cutoff"), 25);
            route (state, srcVelocity, f (0, "cutoff"), 10);
            route (state, srcVelocity, s (2, "level"), 12);
        });

    // the note and hardly anything above it: begins softly, lasts for bars, and sinks into place if it is asked to
    manager.addFactoryPreset ("Still Abyss", "Basses", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "oct"), 4 }, { s (0, "coarse"), -48 }, { s (0, "pos"), 6 }, { s (0, "random"), 0 }, { s (0, "level"), 90 },
        { ids::sub ("on"), 1 }, { ids::sub ("oct"), -1 }, { ids::sub ("level"), 0 },
        { f (0, "type"), is (FilterType::low24) }, { f (0, "cutoff"), 1500 }, { f (0, "reso"), 0 }, { f (0, "keys"), 100 }, { f (0, "drive"), 4 },
        { e (0, "a"), 14 }, { e (0, "d"), 500 }, { e (0, "s"), 0 }, { e (0, "r"), 110 }, { e (0, "dc"), -20 }, { e (0, "rc"), -20 },
        { e (1, "a"), 0 }, { e (1, "d"), 1800 }, { e (1, "s"), 0 }, { e (1, "r"), 1800 }, { e (1, "dc"), -20 }, { e (1, "rc"), -20 },
        { e (3, "a"), 0 }, { e (3, "d"), 1 }, { e (3, "s"), 100 }, { e (3, "r"), 20000 }, { e (3, "rc"), 100 },
        { l (0, "shape"), is (LfoShape::drift) }, { l (0, "sync"), 0 }, { l (0, "rate"), 0.21f },
        { ids::macro (0), 80 }, { ids::macro (2), 50 },
        { ids::voice ("mode"), 1 }, { ids::voice ("legato"), 1 }, { ids::voice ("glide"), 120 }, { ids::voice ("drift"), 0 }, { ids::voice ("vel"), 30 }, { ids::voice ("quality"), 0 }, { ids::voice ("warmth"), 40 }, { ids::outGain, 0.3f } },
        [] (State& state)
        {
            content (state, 0, "Basic Shapes", nullptr, nullptr);
            macros (state, { "Length", "Drop", "Warmth", "Swell", "Floor" });
            route (state, srcMacro + 0, e (0, "d"), 51.5f);
            route (state, srcMacro + 1, s (0, "coarse"), 25);
            route (state, srcEnv + 1, s (0, "coarse"), 25);
            route (state, srcEnv + 3, s (0, "coarse"), -25);
            route (state, srcMacro + 2, f (0, "drive"), 50);
            route (state, srcMacro + 2, s (0, "pos"), 30);
            route (state, srcMacro + 2, f (0, "cutoff"), 10);
            route (state, srcMacro + 3, e (0, "a"), 35);
            route (state, srcMacro + 4, ids::sub ("level"), 85);
            route (state, srcLfo + 0, s (0, "pos"), 10, true);
            route (state, srcWheel, f (0, "drive"), 35);
            route (state, srcWheel, s (0, "pos"), 20);
            route (state, srcVelocity, s (0, "pos"), 8);
        });

    // a clean sine to be felt, and a driven copy without its fundamental that glows, cools, and is heard on small speakers
    manager.addFactoryPreset ("Coal Seam", "Basses", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "route"), is (Route::direct) }, { s (0, "oct"), 4 }, { s (0, "coarse"), -48 }, { s (0, "random"), 0 }, { s (0, "level"), 87 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "route"), is (Route::filter1) }, { s (1, "oct"), 4 }, { s (1, "coarse"), -48 }, { s (1, "pos"), 48 }, { s (1, "random"), 0 }, { s (1, "level"), 0 },
        { f (0, "type"), is (FilterType::high24) }, { f (0, "cutoff"), 400 }, { f (0, "reso"), 5 }, { f (0, "keys"), 100 }, { f (0, "drive"), 20 },
        { f (1, "on"), 1 }, { f (1, "from"), 1 }, { f (1, "type"), is (FilterType::low24) }, { f (1, "cutoff"), 800 }, { f (1, "reso"), 12 }, { f (1, "keys"), 50 },
        { e (0, "a"), 3 }, { e (0, "d"), 520 }, { e (0, "s"), 0 }, { e (0, "r"), 80 }, { e (0, "dc"), -30 }, { e (0, "rc"), -20 },
        { e (1, "a"), 0 }, { e (1, "d"), 110 }, { e (1, "s"), 0 }, { e (1, "r"), 110 }, { e (1, "dc"), -60 },
        { e (2, "a"), 0 }, { e (2, "d"), 700 }, { e (2, "s"), 0 }, { e (2, "r"), 300 },
        { e (3, "a"), 0 }, { e (3, "d"), 1 }, { e (3, "s"), 100 }, { e (3, "r"), 20000 }, { e (3, "rc"), 100 },
        { l (0, "shape"), is (LfoShape::drift) }, { l (0, "sync"), 0 }, { l (0, "rate"), 0.45f }, { l (0, "stereo"), 20 },
        { ids::macro (0), 78 }, { ids::macro (1), 80 }, { ids::macro (2), 45 }, { ids::macro (3), 35 }, { ids::macro (4), 45 },
        { ids::fx (Fx::width, "on"), 1 }, { ids::fx (Fx::width, "width"), 135 }, { ids::fx (Fx::width, "mono"), 180 },
        { ids::voice ("mode"), 1 }, { ids::voice ("legato"), 1 }, { ids::voice ("glide"), 70 }, { ids::voice ("drift"), 0 }, { ids::voice ("vel"), 35 }, { ids::voice ("warmth"), 45 } },
        [] (State& state)
        {
            for (int i = 0; i < 2; ++i) content (state, i, "Basic Shapes", nullptr, nullptr);
            macros (state, { "Length", "Body", "Grit", "Tone", "Punch" });
            route (state, srcMacro + 0, e (0, "d"), 51);
            route (state, srcMacro + 1, s (1, "level"), 100);
            route (state, srcMacro + 2, f (0, "drive"), 40);
            route (state, srcMacro + 2, s (1, "pos"), 20);
            route (state, srcMacro + 2, f (1, "cutoff"), 10);
            route (state, srcMacro + 3, f (1, "cutoff"), 28);
            for (int i = 0; i < 2; ++i)
            {
                route (state, srcMacro + 4, s (i, "coarse"), 31);
                route (state, srcEnv + 1, s (i, "coarse"), 31);
                route (state, srcEnv + 3, s (i, "coarse"), -31);
            }
            route (state, srcEnv + 0, f (0, "drive"), 15);
            route (state, srcEnv + 2, f (1, "cutoff"), 18);
            route (state, srcLfo + 0, f (1, "cutoff"), 8, true);
            route (state, srcWheel, s (1, "level"), 20);
            route (state, srcWheel, f (1, "cutoff"), 16);
            route (state, srcVelocity, f (0, "drive"), 10);
            route (state, srcVelocity, f (1, "cutoff"), 10);
        });

    // lands on the note in forty milliseconds with a knock that is the same on every key, then slides wherever the next key is
    manager.addFactoryPreset ("Slide Hammer", "Basses", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "route"), is (Route::filter2) }, { s (0, "oct"), 4 }, { s (0, "coarse"), -48 }, { s (0, "pos"), 4 }, { s (0, "random"), 0 }, { s (0, "level"), 91 }, { s (0, "w1t"), is (Warp::drive) }, { s (0, "w1"), 8 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "route"), is (Route::filter1) }, { s (1, "keys"), 0 }, { s (1, "root"), 57 }, { s (1, "pos"), 34 }, { s (1, "random"), 0 }, { s (1, "level"), 0 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::wavetable) }, { s (2, "route"), is (Route::filter1) }, { s (2, "keys"), 0 }, { s (2, "root"), 48 }, { s (2, "pos"), 70 }, { s (2, "unison"), 1 }, { s (2, "detune"), 60 }, { s (2, "blend"), 100 }, { s (2, "level"), 0 },
        { f (0, "type"), is (FilterType::low24) }, { f (0, "cutoff"), 20 }, { f (0, "reso"), 5 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low24) }, { f (1, "cutoff"), 380 }, { f (1, "reso"), 0 }, { f (1, "keys"), 50 },
        { e (0, "a"), 0 }, { e (0, "h"), 70 }, { e (0, "d"), 300 }, { e (0, "s"), 0 }, { e (0, "r"), 60 }, { e (0, "dc"), -30 }, { e (0, "rc"), -20 },
        { e (1, "a"), 0 }, { e (1, "d"), 130 }, { e (1, "s"), 0 }, { e (1, "r"), 130 }, { e (1, "dc"), -60 },
        { e (2, "a"), 0 }, { e (2, "h"), 6 }, { e (2, "d"), 48 }, { e (2, "s"), 0 }, { e (2, "r"), 30 }, { e (2, "dc"), -20 },
        { e (3, "a"), 0 }, { e (3, "d"), 1 }, { e (3, "s"), 100 }, { e (3, "r"), 20000 }, { e (3, "rc"), 100 },
        { l (0, "shape"), is (LfoShape::drift) }, { l (0, "sync"), 0 }, { l (0, "rate"), 0.5f }, { l (0, "stereo"), 15 },
        { ids::macro (0), 80 }, { ids::macro (1), 50 }, { ids::macro (2), 75 }, { ids::macro (3), 40 }, { ids::macro (4), 50 },
        { ids::voice ("mode"), 1 }, { ids::voice ("legato"), 1 }, { ids::voice ("glide"), 90 }, { ids::voice ("drift"), 0 }, { ids::voice ("vel"), 40 }, { ids::voice ("warmth"), 40 } },
        [] (State& state)
        {
            for (int i = 0; i < 2; ++i) content (state, i, "Basic Shapes", nullptr, nullptr);
            content (state, 2, "Sand Grain", nullptr, nullptr);
            macros (state, { "Length", "Knock", "Drop", "Grit", "Tone" });
            route (state, srcMacro + 0, e (0, "d"), 57);
            route (state, srcMacro + 1, s (1, "level"), 90);
            route (state, srcMacro + 1, s (2, "level"), 70);
            route (state, srcMacro + 2, s (0, "coarse"), 31);
            route (state, srcEnv + 1, s (0, "coarse"), 33);
            route (state, srcEnv + 3, s (0, "coarse"), -31);
            route (state, srcEnv + 1, s (1, "coarse"), 20);
            route (state, srcMacro + 3, s (0, "w1"), 60);
            route (state, srcMacro + 3, s (0, "pos"), 14);
            route (state, srcMacro + 4, f (1, "cutoff"), 38);
            route (state, srcMacro + 4, s (0, "w1"), 20);
            route (state, srcEnv + 2, f (0, "cutoff"), 82);
            route (state, srcEnv + 1, f (1, "cutoff"), 14);
            route (state, srcLfo + 0, s (0, "w1"), 14, true);
            route (state, srcWheel, s (0, "w1"), 35);
            route (state, srcVelocity, s (1, "level"), 10);
            route (state, srcVelocity, f (0, "cutoff"), 10);
        });
}

} // namespace stsynth::presets
