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
    // a sine that leans over: nothing but weight, until it is asked for more
    manager.addFactoryPreset ("Round Stone", "Basses", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "route"), is (Route::direct) }, { s (0, "pos"), 6 }, { s (0, "random"), 0 }, { s (0, "level"), 82 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "route"), is (Route::filter2) }, { s (1, "oct"), 2 }, { s (1, "pos"), 33 }, { s (1, "random"), 0 }, { s (1, "level"), 0 },
        { ids::sub ("on"), 1 }, { ids::sub ("shape"), is (SubShape::triangle) }, { ids::sub ("level"), 0 },
        { f (0, "on"), 0 }, { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low24) }, { f (1, "cutoff"), 20 }, { f (1, "reso"), 20 },
        { e (0, "a"), 3 }, { e (0, "d"), 900 }, { e (0, "s"), 45 }, { e (0, "r"), 80 }, { e (1, "a"), 0 }, { e (1, "d"), 70 }, { e (1, "s"), 0 }, { e (1, "r"), 40 },
        { ids::fx (Fx::drive, "on"), 1 }, { ids::fx (Fx::drive, "type"), is (DriveType::tape) }, { ids::fx (Fx::drive, "amount"), 10 }, { ids::fx (Fx::drive, "mix"), 60 },
        { ids::macro (0), 15 }, { ids::macro (2), 25 }, { ids::macro (4), 70 },
        { ids::voice ("mode"), 1 }, { ids::voice ("legato"), 1 }, { ids::voice ("glide"), 45 }, { ids::voice ("drift"), 0 }, { ids::voice ("vel"), 45 }, { ids::voice ("quality"), 0 } },
        [] (State& state)
        {
            content (state, 0, "Leaning Sine", nullptr, nullptr);
            content (state, 1, "Basic Shapes", nullptr, nullptr);
            macros (state, { "Edge", "Octave", "Knock", "Grit", "Length" });
            route (state, srcMacro + 0, s (0, "pos"), 75);
            route (state, srcMacro + 1, ids::sub ("level"), 95);
            route (state, srcMacro + 2, s (1, "level"), 95);
            route (state, srcEnv + 1, f (1, "cutoff"), 72);
            route (state, srcMacro + 3, ids::fx (Fx::drive, "amount"), 65);
            route (state, srcMacro + 3, ids::fx (Fx::drive, "mix"), 40);
            route (state, srcMacro + 4, e (0, "s"), 55);
            route (state, srcMacro + 4, e (0, "d"), 20);
            route (state, srcWheel, s (0, "pos"), 25);
            route (state, srcVelocity, s (0, "pos"), 10);
        });

    // saw and pulse through a ladder that an envelope snaps shut
    manager.addFactoryPreset ("Rubber Lane", "Basses", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "pos"), 66.7f }, { s (0, "random"), 0 }, { s (0, "level"), 82 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "pos"), 22 }, { s (1, "fine"), 4 }, { s (1, "random"), 15 }, { s (1, "level"), 68 },
        { ids::sub ("on"), 1 }, { ids::sub ("shape"), is (SubShape::square) }, { ids::sub ("level"), 48 }, { ids::sub ("route"), is (Route::filter1) },
        { f (0, "type"), is (FilterType::ladder) }, { f (0, "cutoff"), 230 }, { f (0, "reso"), 24 }, { f (0, "drive"), 25 }, { f (0, "keys"), 35 },
        { e (0, "a"), 1 }, { e (0, "d"), 900 }, { e (0, "s"), 70 }, { e (0, "r"), 90 }, { e (1, "a"), 0 }, { e (1, "d"), 260 }, { e (1, "s"), 14 }, { e (1, "r"), 120 },
        { ids::macro (0), 25 }, { ids::macro (1), 15 }, { ids::macro (2), 40 }, { ids::macro (3), 45 },
        { ids::fx (Fx::drive, "on"), 1 }, { ids::fx (Fx::drive, "amount"), 14 }, { ids::fx (Fx::drive, "mix"), 80 },
        { ids::voice ("mode"), 1 }, { ids::voice ("legato"), 1 }, { ids::voice ("glide"), 60 }, { ids::voice ("drift"), 15 } },
        [] (State& state)
        {
            content (state, 0, "Basic Shapes", nullptr, nullptr);
            content (state, 1, "Pulse Width", nullptr, nullptr);
            macros (state, { "Open", "Bite", "Snap", "Body", "Grit", "Fat" });
            route (state, srcMacro + 0, f (0, "cutoff"), 40);
            route (state, srcMacro + 1, f (0, "reso"), 55);
            route (state, srcMacro + 2, e (1, "d"), -26);
            route (state, srcMacro + 2, e (1, "s"), -14);
            route (state, srcMacro + 3, ids::sub ("level"), 45);
            route (state, srcMacro + 4, f (0, "drive"), 12);
            route (state, srcMacro + 4, ids::fx (Fx::drive, "amount"), 60);
            route (state, srcMacro + 4, ids::fx (Fx::drive, "tone"), 18);
            route (state, srcMacro + 5, s (1, "fine"), 8);
            route (state, srcMacro + 5, s (1, "level"), 25);
            route (state, srcEnv + 1, f (0, "cutoff"), 36);
            route (state, srcWheel, f (0, "cutoff"), 25);
            route (state, srcVelocity, f (0, "cutoff"), 14);
        });

    // one saw, a filter that sings and never sings the same bar twice, accents by velocity
    manager.addFactoryPreset ("Wet Cement", "Basses", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "pos"), 66.7f }, { s (0, "random"), 0 }, { s (0, "level"), 80 },
        { f (0, "type"), is (FilterType::acid) }, { f (0, "cutoff"), 190 }, { f (0, "reso"), 38 }, { f (0, "drive"), 40 }, { f (0, "keys"), 25 },
        { e (0, "a"), 1 }, { e (0, "d"), 1400 }, { e (0, "s"), 60 }, { e (0, "r"), 40 }, { e (1, "a"), 0 }, { e (1, "d"), 300 }, { e (1, "s"), 0 }, { e (1, "r"), 90 },
        { ids::macro (0), 30 }, { ids::macro (1), 55 }, { ids::macro (2), 45 }, { ids::macro (3), 30 }, { ids::macro (5), 20 },
        { ids::fx (Fx::drive, "on"), 1 }, { ids::fx (Fx::drive, "type"), is (DriveType::diode) }, { ids::fx (Fx::drive, "amount"), 12 },
        { ids::fx (Fx::delay, "on"), 1 }, { ids::fx (Fx::delay, "div"), div ("1/8 D") }, { ids::fx (Fx::delay, "feedback"), 35 }, { ids::fx (Fx::delay, "tone"), -35 }, { ids::fx (Fx::delay, "mix"), 0 },
        { ids::fx (Fx::width, "on"), 1 }, { ids::fx (Fx::width, "width"), 100 }, { ids::fx (Fx::width, "mono"), 200 },
        { l (0, "shape"), is (LfoShape::sine) }, { l (0, "div"), div ("2 bars") }, { l (0, "mode"), is (LfoMode::free) }, { l (0, "voice"), 0 }, { l (1, "shape"), is (LfoShape::drift) }, { l (1, "div"), div ("1/2") }, { l (1, "mode"), is (LfoMode::free) }, { l (1, "voice"), 0 },
        { ids::voice ("mode"), 1 }, { ids::voice ("legato"), 1 }, { ids::voice ("glide"), 70 }, { ids::voice ("drift"), 5 }, { ids::voice ("vel"), 40 } },
        [] (State& state)
        {
            content (state, 0, "Basic Shapes", nullptr, nullptr);
            macros (state, { "Open", "Squelch", "Snap", "Grit", "Hollow", "Echo" });
            route (state, srcMacro + 0, f (0, "cutoff"), 38);
            route (state, srcMacro + 1, f (0, "reso"), 48);
            route (state, srcMacro + 2, e (1, "d"), -26);
            route (state, srcMacro + 3, ids::fx (Fx::drive, "amount"), 70);
            route (state, srcMacro + 4, s (0, "pos"), 33.3f);
            route (state, srcMacro + 5, ids::fx (Fx::delay, "mix"), 40);
            route (state, srcEnv + 1, f (0, "cutoff"), 30);
            route (state, srcWheel, f (0, "cutoff"), 25);
            route (state, srcVelocity, f (0, "cutoff"), 16);
            route (state, srcVelocity, f (0, "reso"), 12);
            route (state, srcLfo + 0, f (0, "cutoff"), 9, true);
            route (state, srcLfo + 1, f (0, "reso"), 14, true);
            route (state, srcLfo + 1, f (0, "cutoff"), 5, true);
        });

    // saws sliding against each other over a still sub, through a phasing filter
    manager.addFactoryPreset ("Heavy Fog", "Basses", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "pos"), 66.7f }, { s (0, "unison"), 2 }, { s (0, "detune"), 34 }, { s (0, "blend"), 100 }, { s (0, "level"), 78 }, { s (0, "w1t"), is (Warp::lowCut) }, { s (0, "w1"), 42 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "pos"), 80 }, { s (1, "unison"), 2 }, { s (1, "detune"), 46 }, { s (1, "blend"), 100 }, { s (1, "level"), 64 }, { s (1, "w1t"), is (Warp::lowCut) }, { s (1, "w1"), 42 },
        { ids::sub ("on"), 1 }, { ids::sub ("oct"), 0 }, { ids::sub ("level"), 52 },
        { f (0, "type"), is (FilterType::low24) }, { f (0, "cutoff"), 600 }, { f (0, "reso"), 18 }, { f (0, "drive"), 30 }, { f (0, "keys"), 25 },
        { f (1, "on"), 1 }, { f (1, "from"), 1 }, { f (1, "type"), is (FilterType::phase) }, { f (1, "cutoff"), 420 }, { f (1, "reso"), 40 }, { f (1, "mix"), 20 },
        { e (0, "a"), 12 }, { e (0, "d"), 600 }, { e (0, "s"), 90 }, { e (0, "r"), 160 },
        { l (0, "shape"), is (LfoShape::sine) }, { l (0, "sync"), 0 }, { l (0, "rate"), 0.35f }, { l (0, "mode"), is (LfoMode::free) }, { l (0, "voice"), 0 }, { l (0, "stereo"), 30 },
        { l (1, "shape"), is (LfoShape::drift) }, { l (1, "div"), div ("1 bar") },
        { ids::macro (0), 30 }, { ids::macro (1), 40 }, { ids::macro (2), 35 }, { ids::macro (4), 60 },
        { ids::fx (Fx::drive, "on"), 1 }, { ids::fx (Fx::drive, "amount"), 12 }, { ids::fx (Fx::width, "on"), 1 }, { ids::fx (Fx::width, "width"), 80 }, { ids::fx (Fx::width, "mono"), 140 },
        { ids::voice ("mode"), 1 }, { ids::voice ("legato"), 1 }, { ids::voice ("glide"), 80 }, { ids::voice ("vel"), 35 } },
        [] (State& state)
        {
            content (state, 0, "Basic Shapes", nullptr, nullptr);
            content (state, 1, "Velvet Saw", nullptr, nullptr);
            macros (state, { "Open", "Murk", "Swirl", "Grit", "Weight" });
            route (state, srcMacro + 0, f (0, "cutoff"), 42);
            route (state, srcMacro + 1, s (0, "detune"), 40);
            route (state, srcMacro + 1, s (1, "detune"), 40);
            route (state, srcMacro + 2, f (1, "mix"), 80);
            route (state, srcMacro + 2, l (0, "rate"), 30);
            route (state, srcMacro + 3, ids::fx (Fx::drive, "amount"), 65);
            route (state, srcMacro + 4, ids::sub ("level"), 34);
            route (state, srcLfo + 0, f (1, "cutoff"), 14, true);
            route (state, srcLfo + 1, f (0, "cutoff"), 5, true);
            route (state, srcWheel, f (0, "cutoff"), 25);
            route (state, srcVelocity, f (0, "cutoff"), 10);
            route (state, srcMacro + 1, s (0, "w1"), -30);
            route (state, srcMacro + 1, s (1, "w1"), -30);
        });

    // a jaw that chews in eighths: folded table, a throat, and a filter behind both
    manager.addFactoryPreset ("Street Talk", "Basses", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "pos"), 22 }, { s (0, "random"), 0 }, { s (0, "route"), is (Route::filter2) }, { s (0, "level"), 58 }, { s (0, "w1t"), is (Warp::fmSub) }, { s (0, "w1"), 12 }, { s (0, "w2t"), is (Warp::lowCut) }, { s (0, "w2"), 28 },
        { ids::sub ("on"), 1 }, { ids::sub ("oct"), 0 }, { ids::sub ("level"), 48 },
        { f (0, "type"), is (FilterType::low24) }, { f (0, "cutoff"), 900 }, { f (0, "reso"), 25 }, { f (0, "drive"), 30 }, { f (0, "keys"), 15 }, { f (0, "from"), 1 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::vowel) }, { f (1, "cutoff"), 60 }, { f (1, "reso"), 66 }, { f (1, "drive"), 30 },
        { e (0, "a"), 2 }, { e (0, "d"), 700 }, { e (0, "s"), 85 }, { e (0, "r"), 80 },
        { l (0, "div"), div ("1/4") }, { l (0, "smooth"), 6 },
        { ids::macro (0), 25 }, { ids::macro (1), 30 }, { ids::macro (2), 25 }, { ids::macro (4), 60 },
        { ids::fx (Fx::drive, "on"), 1 }, { ids::fx (Fx::drive, "type"), is (DriveType::tube) }, { ids::fx (Fx::drive, "amount"), 16 },
        { ids::voice ("mode"), 1 }, { ids::voice ("legato"), 1 }, { ids::voice ("glide"), 55 }, { ids::voice ("drift"), 5 }, { ids::outGain, -2 }, { ids::voice ("vel"), 35 } },
        [] (State& state)
        {
            content (state, 0, "Low Growl", nullptr, nullptr);
            shape (state, 0, { { 0, 0.05f, -0.35f }, { 0.22f, 1, 0.2f }, { 0.5f, 0.1f, 0 }, { 0.62f, 0.7f, -0.2f }, { 0.75f, 0.2f, 0.3f }, { 0.88f, 0.55f, 0 }, { 1, 0.05f, 0 } });
            macros (state, { "Vowel", "Growl", "Open", "Grit", "Weight" });
            route (state, srcMacro + 0, f (1, "cutoff"), 72);
            route (state, srcMacro + 1, s (0, "w1"), 45);
            route (state, srcMacro + 1, s (0, "pos"), 25);
            route (state, srcMacro + 2, f (0, "cutoff"), 42);
            route (state, srcMacro + 3, ids::fx (Fx::drive, "amount"), 70);
            route (state, srcMacro + 4, ids::sub ("level"), 32);
            route (state, srcLfo + 0, s (0, "pos"), 40);
            route (state, srcLfo + 0, f (0, "cutoff"), 18);
            route (state, srcLfo + 0, f (1, "cutoff"), 26);
            route (state, srcWheel, s (0, "w1"), 25);
            route (state, srcVelocity, s (0, "w1"), 14);
            route (state, srcMacro + 2, f (1, "mix"), -45);
        });

    // two sines, one bending the other: hard at the start, round after it
    manager.addFactoryPreset ("Blue Fork", "Basses", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "route"), is (Route::direct) }, { s (0, "random"), 0 }, { s (0, "level"), 84 }, { s (0, "w1t"), is (Warp::fmB) }, { s (0, "w1"), 17 }, { s (0, "w2t"), is (Warp::fmC) }, { s (0, "w2"), 4 },
        { s (1, "type"), is (SourceType::wavetable) }, { s (1, "random"), 0 },
        { s (2, "type"), is (SourceType::wavetable) }, { s (2, "oct"), 3 }, { s (2, "semi"), 10 }, { s (2, "fine"), -31 }, { s (2, "random"), 0 },
        { f (0, "on"), 0 },
        { e (0, "a"), 1 }, { e (0, "d"), 1700 }, { e (0, "s"), 18 }, { e (0, "r"), 110 }, { e (1, "a"), 0 }, { e (1, "d"), 520 }, { e (1, "s"), 0 }, { e (1, "r"), 200 }, { e (2, "a"), 0 }, { e (2, "d"), 75 }, { e (2, "s"), 0 }, { e (2, "r"), 60 },
        { ids::macro (0), 30 }, { ids::macro (1), 25 }, { ids::macro (2), 50 }, { ids::macro (3), 0 },
        { ids::fx (Fx::drive, "on"), 1 }, { ids::fx (Fx::drive, "type"), is (DriveType::transformer) }, { ids::fx (Fx::drive, "amount"), 8 },
        { ids::fx (Fx::chorus, "on"), 1 }, { ids::fx (Fx::chorus, "rate"), 0.45f }, { ids::fx (Fx::chorus, "mix"), 0 },
        { ids::voice ("voices"), 4 }, { ids::voice ("drift"), 6 }, { ids::voice ("vel"), 55 } },
        [] (State& state)
        {
            for (int i = 0; i < 3; ++i) content (state, i, "Basic Shapes", nullptr, nullptr);
            macros (state, { "Bite", "Tine", "Length", "Grit", "Chorus" });
            route (state, srcMacro + 0, s (0, "w1"), 30);
            route (state, srcMacro + 1, s (0, "w2"), 22);
            route (state, srcMacro + 2, e (0, "d"), 26);
            route (state, srcMacro + 2, e (1, "d"), 14);
            route (state, srcMacro + 3, ids::fx (Fx::drive, "amount"), 70);
            route (state, srcMacro + 4, ids::fx (Fx::chorus, "mix"), 60);
            route (state, srcEnv + 1, s (0, "w1"), 24);
            route (state, srcEnv + 2, s (0, "w2"), 14);
            route (state, srcWheel, s (0, "w1"), 18);
            route (state, srcVelocity, s (0, "w1"), 14);
        });

    // a drum that is a bass: the pitch falls into the note, the note takes its time to go
    manager.addFactoryPreset ("Chest Drum", "Basses", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "route"), is (Route::direct) }, { s (0, "random"), 0 }, { s (0, "level"), 88 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "route"), is (Route::filter1) }, { s (1, "oct"), 3 }, { s (1, "pos"), 85 }, { s (1, "random"), 0 }, { s (1, "level"), 0 },
        { f (0, "type"), is (FilterType::low24) }, { f (0, "cutoff"), 20 }, { f (0, "reso"), 5 },
        { e (0, "a"), 0 }, { e (0, "d"), 1700 }, { e (0, "s"), 0 }, { e (0, "r"), 260 }, { e (0, "dc"), -35 }, { e (1, "a"), 0 }, { e (1, "d"), 90 }, { e (1, "s"), 0 }, { e (1, "r"), 90 }, { e (1, "dc"), -75 },
        { e (2, "a"), 0 }, { e (2, "d"), 70 }, { e (2, "s"), 0 }, { e (2, "r"), 40 },
        { ids::macro (0), 35 }, { ids::macro (1), 40 }, { ids::macro (2), 30 }, { ids::macro (3), 50 }, { ids::macro (4), 0 },
        { ids::fx (Fx::drive, "on"), 1 }, { ids::fx (Fx::drive, "type"), is (DriveType::soft) }, { ids::fx (Fx::drive, "amount"), 8 },
        { ids::voice ("mode"), 1 }, { ids::voice ("legato"), 1 }, { ids::voice ("glide"), 110 }, { ids::voice ("drift"), 0 }, { ids::voice ("vel"), 45 } },
        [] (State& state)
        {
            content (state, 0, "Leaning Sine", nullptr, nullptr);
            content (state, 1, "Sand Grain", nullptr, nullptr);
            macros (state, { "Punch", "Grit", "Click", "Tail", "Body" });
            route (state, srcMacro + 0, e (1, "d"), 20);
            route (state, srcMacro + 1, ids::fx (Fx::drive, "amount"), 75);
            route (state, srcMacro + 2, s (1, "level"), 100);
            route (state, srcMacro + 3, e (0, "d"), 24);
            route (state, srcMacro + 3, e (0, "r"), 24);
            route (state, srcMacro + 4, s (0, "pos"), 70);
            route (state, srcEnv + 1, s (0, "coarse"), 25);
            route (state, srcEnv + 2, f (0, "cutoff"), 90);
            route (state, srcWheel, s (0, "pos"), 45);
        });

    // a string and the wood it hangs on, played with bare hands
    manager.addFactoryPreset ("Bare Hands", "Basses", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "pos"), 20 }, { s (0, "random"), 10 }, { s (0, "level"), 76 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::sample) }, { s (1, "route"), is (Route::filter2) }, { s (1, "level"), 30 },
        { ids::sub ("on"), 1 }, { ids::sub ("oct"), 0 }, { ids::sub ("level"), 40 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 900 }, { f (0, "reso"), 8 }, { f (0, "keys"), 30 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::high12) }, { f (1, "cutoff"), 160 },
        { e (0, "a"), 2 }, { e (0, "d"), 3000 }, { e (0, "s"), 0 }, { e (0, "r"), 110 }, { e (1, "a"), 1800 }, { e (1, "ac"), -45 }, { e (1, "s"), 100 }, { e (1, "r"), 200 },
        { ids::macro (0), 35 }, { ids::macro (1), 40 }, { ids::macro (3), 45 }, { ids::macro (4), 15 },
        { ids::fx (Fx::drive, "on"), 1 }, { ids::fx (Fx::drive, "type"), is (DriveType::tube) }, { ids::fx (Fx::drive, "amount"), 3 },
        { ids::fx (Fx::eq, "on"), 1 }, { ids::fx (Fx::eq, "midfreq"), 210 }, { ids::fx (Fx::eq, "midq"), 1.1f }, { ids::fx (Fx::eq, "midgain"), 0 }, { ids::fx (Fx::eq, "highgain"), -2 },
        { ids::fx (Fx::comp, "on"), 1 }, { ids::fx (Fx::comp, "amount"), 45 }, { ids::fx (Fx::comp, "attack"), 5 },
        { ids::fx (Fx::reverb, "on"), 1 }, { ids::fx (Fx::reverb, "type"), 0 }, { ids::fx (Fx::reverb, "decay"), 0.6f }, { ids::fx (Fx::reverb, "size"), 35 }, { ids::fx (Fx::reverb, "mix"), 0 },
        { ids::fx (Fx::width, "on"), 1 }, { ids::fx (Fx::width, "width"), 90 }, { ids::fx (Fx::width, "mono"), 160 },
        { ids::voice ("mode"), 1 }, { ids::voice ("glide"), 0 }, { ids::voice ("drift"), 20 }, { ids::outGain, -1.5f }, { ids::voice ("vel"), 60 } },
        [] (State& state)
        {
            content (state, 0, "Struck Wire", nullptr, nullptr);
            content (state, 1, nullptr, nullptr, "Nylon Garden");
            macros (state, { "Bright", "Finger", "Mute", "Wood", "Room" });
            route (state, srcMacro + 0, f (0, "cutoff"), 34);
            route (state, srcMacro + 0, s (0, "pos"), -20);
            route (state, srcMacro + 1, s (1, "level"), 80);
            route (state, srcMacro + 2, e (0, "d"), -28);
            route (state, srcMacro + 2, f (0, "cutoff"), -12);
            route (state, srcMacro + 3, ids::fx (Fx::eq, "midgain"), 24);
            route (state, srcMacro + 4, ids::fx (Fx::reverb, "mix"), 45);
            route (state, srcEnv + 1, s (0, "pos"), 30);
            route (state, srcWheel, ids::fx (Fx::drive, "amount"), 45);
            route (state, srcWheel, f (0, "cutoff"), 22);
            route (state, srcVelocity, f (0, "cutoff"), 12);
        });

    // stepped triangle and thin pulse from a very small machine
    manager.addFactoryPreset ("Coin Cellar", "Basses", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "route"), is (Route::direct) }, { s (0, "random"), 0 }, { s (0, "level"), 74 }, { s (0, "w1t"), is (Warp::quantise) },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "route"), is (Route::filter1) }, { s (1, "oct"), 1 }, { s (1, "pos"), 20 }, { s (1, "random"), 0 }, { s (1, "level"), 26 }, { s (1, "w1t"), is (Warp::crush) },
        { f (0, "type"), is (FilterType::high12) }, { f (0, "cutoff"), 180 }, { f (0, "reso"), 5 },
        { e (0, "a"), 0 }, { e (0, "d"), 300 }, { e (0, "s"), 78 }, { e (0, "r"), 12 }, { e (1, "a"), 0 }, { e (1, "d"), 60 }, { e (1, "s"), 0 }, { e (1, "r"), 20 },
        { l (0, "shape"), is (LfoShape::square) }, { l (0, "div"), div ("1/16") }, { l (0, "phase"), 180 },
        { ids::macro (0), 45 }, { ids::macro (1), 0 }, { ids::macro (2), 15 }, { ids::macro (3), 0 },
        { ids::fx (Fx::drive, "on"), 1 }, { ids::fx (Fx::drive, "type"), is (DriveType::crush) }, { ids::fx (Fx::drive, "amount"), 10 },
        { ids::fx (Fx::delay, "on"), 1 }, { ids::fx (Fx::delay, "div"), div ("1/8 D") }, { ids::fx (Fx::delay, "feedback"), 30 }, { ids::fx (Fx::delay, "tone"), 20 }, { ids::fx (Fx::delay, "mix"), 0 },
        { ids::voice ("mode"), 1 }, { ids::voice ("glide"), 0 }, { ids::voice ("drift"), 0 }, { ids::voice ("vel"), 40 }, { ids::voice ("quality"), 0 }, { ids::outGain, 1 } },
        [] (State& state)
        {
            content (state, 0, "Chip Steps", nullptr, nullptr);
            content (state, 1, "Chip Steps", nullptr, nullptr);
            macros (state, { "Pulse", "Shape", "Crush", "Echo" });
            route (state, srcMacro + 0, s (1, "level"), 60);
            route (state, srcMacro + 1, s (0, "pos"), 80);
            route (state, srcMacro + 1, s (1, "pos"), 60);
            route (state, srcMacro + 2, ids::fx (Fx::drive, "amount"), 75);
            route (state, srcMacro + 2, s (0, "w1"), 72);
            route (state, srcMacro + 2, s (1, "w1"), 60);
            route (state, srcMacro + 3, ids::fx (Fx::delay, "mix"), 45);
            route (state, srcLfo + 0, s (1, "pos"), 20);
            route (state, srcEnv + 1, s (1, "coarse"), 12.5f);
            route (state, srcWheel, s (1, "level"), 35);
            route (state, srcVelocity, s (1, "level"), 15);
            route (state, srcMacro + 0, ids::outGain, -4);
        });

    // drawbars down in the cellar, a knock on every key, and a cabinet that turns
    manager.addFactoryPreset ("Back Room", "Basses", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "pos"), 44 }, { s (0, "random"), 0 }, { s (0, "level"), 78 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "route"), is (Route::filter2) }, { s (1, "oct"), 2 }, { s (1, "pos"), 45 }, { s (1, "random"), 0 }, { s (1, "level"), 0 },
        { ids::sub ("on"), 1 }, { ids::sub ("oct"), 0 }, { ids::sub ("level"), 50 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 2400 }, { f (0, "reso"), 12 }, { f (0, "keys"), 40 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low24) }, { f (1, "cutoff"), 20 }, { f (1, "reso"), 0 },
        { e (0, "a"), 1 }, { e (0, "d"), 260 }, { e (0, "s"), 42 }, { e (0, "r"), 55 }, { e (1, "a"), 0 }, { e (1, "d"), 210 }, { e (1, "s"), 0 }, { e (1, "r"), 60 },
        { ids::macro (0), 30 }, { ids::macro (1), 45 }, { ids::macro (2), 25 }, { ids::macro (3), 40 }, { ids::macro (4), 30 },
        { ids::fx (Fx::drive, "on"), 1 }, { ids::fx (Fx::drive, "type"), is (DriveType::tube) }, { ids::fx (Fx::drive, "amount"), 12 },
        { ids::fx (Fx::chorus, "on"), 1 }, { ids::fx (Fx::chorus, "rate"), 0.8f }, { ids::fx (Fx::chorus, "mix"), 0 },
        { l (0, "shape"), is (LfoShape::sine) }, { l (0, "sync"), 0 }, { l (0, "rate"), 0.8f }, { l (0, "mode"), is (LfoMode::free) }, { l (0, "voice"), 0 }, { l (0, "stereo"), 50 }, { ids::fx (Fx::width, "on"), 1 }, { ids::fx (Fx::width, "width"), 100 }, { ids::fx (Fx::width, "mono"), 160 },
        { ids::voice ("voices"), 4 }, { ids::voice ("drift"), 5 }, { ids::voice ("vel"), 45 }, { ids::outGain, -1.6f } },
        [] (State& state)
        {
            content (state, 0, "Wheel Organ", nullptr, nullptr);
            content (state, 1, "Basic Shapes", nullptr, nullptr);
            macros (state, { "Bars", "Knock", "Grit", "Length", "Swirl" });
            route (state, srcMacro + 0, s (0, "pos"), 56);
            route (state, srcMacro + 0, f (0, "cutoff"), 25);
            route (state, srcMacro + 1, s (1, "level"), 100);
            route (state, srcMacro + 2, ids::fx (Fx::drive, "amount"), 70);
            route (state, srcMacro + 3, e (0, "s"), 50);
            route (state, srcMacro + 3, e (0, "d"), 15);
            route (state, srcMacro + 4, ids::fx (Fx::chorus, "mix"), 60);
            route (state, srcEnv + 1, f (1, "cutoff"), 74);
            route (state, srcWheel, s (0, "pos"), 35);
            route (state, srcVelocity, f (0, "cutoff"), 12);
            route (state, srcLfo + 0, f (0, "cutoff"), 13, true);
            route (state, srcLfo + 0, s (0, "level"), 9, true);
            route (state, srcMacro + 4, l (0, "rate"), 28);
        });

    // sheet metal dragged along in time, a sine holding the floor
    manager.addFactoryPreset ("Rust Engine", "Basses", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "pos"), 30 }, { s (0, "random"), 0 }, { s (0, "level"), 58 }, { s (0, "w1t"), is (Warp::ringB) }, { s (0, "w1"), 10 }, { s (0, "w2t"), is (Warp::fmC) }, { s (0, "w2"), 8 },
        { s (1, "type"), is (SourceType::wavetable) }, { s (1, "coarse"), 18.6f }, { s (1, "random"), 0 },
        { s (2, "type"), is (SourceType::wavetable) }, { s (2, "oct"), 1 }, { s (2, "pos"), 40 }, { s (2, "random"), 0 },
        { ids::sub ("on"), 1 }, { ids::sub ("oct"), 0 }, { ids::sub ("level"), 52 },
        { f (0, "type"), is (FilterType::low24) }, { f (0, "cutoff"), 520 }, { f (0, "reso"), 30 }, { f (0, "drive"), 40 },
        { f (1, "on"), 1 }, { f (1, "from"), 1 }, { f (1, "type"), is (FilterType::combMinus) }, { f (1, "cutoff"), 520 }, { f (1, "reso"), 55 }, { f (1, "keys"), 100 }, { f (1, "mix"), 30 },
        { e (0, "a"), 2 }, { e (0, "d"), 500 }, { e (0, "s"), 88 }, { e (0, "r"), 70 },
        { l (0, "div"), div ("1/4") }, { l (0, "smooth"), 3 },
        { ids::macro (0), 35 }, { ids::macro (1), 30 }, { ids::macro (2), 30 }, { ids::macro (3), 30 }, { ids::macro (5), 60 },
        { ids::fx (Fx::drive, "on"), 1 }, { ids::fx (Fx::drive, "type"), is (DriveType::diode) }, { ids::fx (Fx::drive, "amount"), 15 },
        { ids::voice ("mode"), 1 }, { ids::voice ("legato"), 1 }, { ids::voice ("glide"), 40 }, { ids::voice ("drift"), 0 }, { ids::voice ("vel"), 35 } },
        [] (State& state)
        {
            content (state, 0, "Torn Sync", nullptr, nullptr);
            content (state, 1, "Basic Shapes", nullptr, nullptr);
            content (state, 2, "Ring Sheet", nullptr, nullptr);
            shape (state, 0, { { 0, 1, -0.5f }, { 0.24f, 0.15f, 0 }, { 0.25f, 0.75f, -0.4f }, { 0.49f, 0.1f, 0 }, { 0.5f, 0.45f, 0.3f }, { 0.74f, 0.95f, 0 }, { 0.75f, 0.3f, -0.4f }, { 1, 0, 0 } });
            macros (state, { "Rust", "Teeth", "Open", "Scrape", "Grit", "Weight" });
            route (state, srcMacro + 0, s (0, "w1"), 85);
            route (state, srcMacro + 1, s (0, "w2"), 42);
            route (state, srcMacro + 2, f (0, "cutoff"), 32);
            route (state, srcMacro + 3, f (1, "mix"), 70);
            route (state, srcMacro + 3, f (1, "reso"), 12);
            route (state, srcMacro + 4, ids::fx (Fx::drive, "amount"), 65);
            route (state, srcMacro + 5, ids::sub ("level"), 30);
            route (state, srcLfo + 0, f (0, "cutoff"), 26);
            route (state, srcLfo + 0, s (0, "pos"), 40);
            route (state, srcWheel, f (0, "cutoff"), 24);
            route (state, srcVelocity, s (0, "w2"), 10);
        });

    // a recording from far below, turning slowly between water and ice
    manager.addFactoryPreset ("Ice Shelf", "Basses", List {
        { s (0, "type"), is (SourceType::sample) }, { s (0, "route"), is (Route::filter1) }, { s (0, "root"), 36 }, { s (0, "pos"), 8 }, { s (0, "loop"), is (Loop::pingPong) }, { s (0, "lstart"), 20 }, { s (0, "lend"), 85 }, { s (0, "level"), 88 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::spectral) }, { s (1, "route"), is (Route::filter2) }, { s (1, "oct"), 1 }, { s (1, "pos"), 10 }, { s (1, "unison"), 3 }, { s (1, "detune"), 24 }, { s (1, "level"), 42 }, { s (1, "w1t"), is (Warp::smear) }, { s (1, "w1"), 25 },
        { ids::sub ("on"), 1 }, { ids::sub ("oct"), 0 }, { ids::sub ("level"), 45 },
        { f (0, "type"), is (FilterType::low24) }, { f (0, "cutoff"), 190 }, { f (0, "reso"), 12 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::high12) }, { f (1, "cutoff"), 170 }, { f (1, "reso"), 5 },
        { e (0, "a"), 45 }, { e (0, "d"), 1000 }, { e (0, "s"), 88 }, { e (0, "r"), 520 },
        { l (0, "shape"), is (LfoShape::drift) }, { l (0, "div"), div ("2 bars") }, { l (1, "shape"), is (LfoShape::sine) }, { l (1, "div"), div ("1 bar") }, { l (1, "stereo"), 40 },
        { ids::macro (0), 35 }, { ids::macro (1), 40 }, { ids::macro (2), 15 }, { ids::macro (4), 35 }, { ids::macro (5), 55 },
        { ids::fx (Fx::reverb, "on"), 1 }, { ids::fx (Fx::reverb, "decay"), 3.6f }, { ids::fx (Fx::reverb, "tone"), -30 }, { ids::fx (Fx::reverb, "mix"), 8 },
        { ids::fx (Fx::drive, "on"), 1 }, { ids::fx (Fx::drive, "type"), is (DriveType::tape) }, { ids::fx (Fx::drive, "amount"), 10 },
        { ids::fx (Fx::width, "on"), 1 }, { ids::fx (Fx::width, "width"), 70 }, { ids::fx (Fx::width, "mono"), 130 },
        { ids::voice ("mode"), 1 }, { ids::voice ("legato"), 1 }, { ids::voice ("glide"), 140 }, { ids::voice ("drift"), 20 }, { ids::voice ("vel"), 40 } },
        [] (State& state)
        {
            content (state, 0, nullptr, nullptr, "Deep Current");
            content (state, 1, nullptr, "Low Tide", nullptr);
            macros (state, { "Open", "Tide", "Swell", "Grit", "Space", "Weight" });
            route (state, srcMacro + 0, f (0, "cutoff"), 38);
            route (state, srcMacro + 1, s (1, "level"), 26);
            route (state, srcMacro + 1, s (1, "pos"), 60);
            route (state, srcMacro + 2, e (0, "a"), 34);
            route (state, srcMacro + 3, ids::fx (Fx::drive, "amount"), 70);
            route (state, srcMacro + 4, ids::fx (Fx::reverb, "mix"), 45);
            route (state, srcMacro + 5, ids::sub ("level"), 50);
            route (state, srcLfo + 0, s (1, "pos"), 25, true);
            route (state, srcLfo + 1, f (0, "cutoff"), 7, true);
            route (state, srcWheel, s (1, "level"), 28);
            route (state, srcWheel, f (0, "cutoff"), 25);
            route (state, srcVelocity, f (0, "cutoff"), 10);
        });

    // the note and nothing above it: begins softly, lasts for bars, and sinks into place from above if it is asked to
    manager.addFactoryPreset ("Still Abyss", "Basses", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "oct"), 4 }, { s (0, "coarse"), -48 }, { s (0, "random"), 0 }, { s (0, "level"), 91 },
        { ids::sub ("on"), 1 }, { ids::sub ("oct"), -1 }, { ids::sub ("level"), 0 },
        { f (0, "type"), is (FilterType::low24) }, { f (0, "cutoff"), 1300 }, { f (0, "reso"), 0 }, { f (0, "keys"), 100 },
        { e (0, "a"), 14 }, { e (0, "d"), 300 }, { e (0, "s"), 0 }, { e (0, "r"), 110 }, { e (0, "dc"), -20 }, { e (0, "rc"), -20 },
        { e (1, "a"), 0 }, { e (1, "d"), 1800 }, { e (1, "s"), 0 }, { e (1, "r"), 1800 }, { e (1, "dc"), -20 }, { e (1, "rc"), -20 },
        { e (3, "a"), 0 }, { e (3, "d"), 1 }, { e (3, "s"), 100 }, { e (3, "r"), 20000 }, { e (3, "rc"), 100 },
        { ids::macro (0), 80 },
        { ids::voice ("mode"), 1 }, { ids::voice ("legato"), 1 }, { ids::voice ("glide"), 120 }, { ids::voice ("drift"), 0 }, { ids::voice ("vel"), 30 }, { ids::voice ("quality"), 0 } },
        [] (State& state)
        {
            content (state, 0, "Basic Shapes", nullptr, nullptr);
            macros (state, { "Length", "Drop", "Warmth", "Swell", "Floor" });
            route (state, srcMacro + 0, e (0, "d"), 57);
            route (state, srcMacro + 1, s (0, "coarse"), 25);
            route (state, srcEnv + 1, s (0, "coarse"), 25);
            route (state, srcEnv + 3, s (0, "coarse"), -25);
            route (state, srcMacro + 2, f (0, "drive"), 45);
            route (state, srcMacro + 3, e (0, "a"), 35);
            route (state, srcMacro + 4, ids::sub ("level"), 85);
            route (state, srcWheel, f (0, "drive"), 30);
        });

    // a clean sine and next to it a driven copy without its fundamental: the one is felt, the other is still heard on small speakers
    manager.addFactoryPreset ("Coal Seam", "Basses", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "route"), is (Route::direct) }, { s (0, "oct"), 4 }, { s (0, "coarse"), -48 }, { s (0, "random"), 0 }, { s (0, "level"), 88 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "route"), is (Route::filter1) }, { s (1, "oct"), 4 }, { s (1, "coarse"), -48 }, { s (1, "pos"), 46 }, { s (1, "random"), 0 }, { s (1, "level"), 0 },
        { f (0, "type"), is (FilterType::high24) }, { f (0, "cutoff"), 400 }, { f (0, "reso"), 5 }, { f (0, "keys"), 100 }, { f (0, "drive"), 15 },
        { f (1, "on"), 1 }, { f (1, "from"), 1 }, { f (1, "type"), is (FilterType::low24) }, { f (1, "cutoff"), 420 }, { f (1, "reso"), 5 }, { f (1, "keys"), 60 },
        { e (0, "a"), 3 }, { e (0, "d"), 300 }, { e (0, "s"), 0 }, { e (0, "r"), 80 }, { e (0, "dc"), -30 }, { e (0, "rc"), -20 },
        { e (1, "a"), 0 }, { e (1, "d"), 110 }, { e (1, "s"), 0 }, { e (1, "r"), 110 }, { e (1, "dc"), -60 },
        { e (3, "a"), 0 }, { e (3, "d"), 1 }, { e (3, "s"), 100 }, { e (3, "r"), 20000 }, { e (3, "rc"), 100 },
        { ids::macro (0), 70 }, { ids::macro (1), 80 }, { ids::macro (2), 45 }, { ids::macro (3), 35 }, { ids::macro (4), 45 },
        { ids::voice ("mode"), 1 }, { ids::voice ("legato"), 1 }, { ids::voice ("glide"), 70 }, { ids::voice ("drift"), 0 }, { ids::voice ("vel"), 35 } },
        [] (State& state)
        {
            for (int i = 0; i < 2; ++i) content (state, i, "Basic Shapes", nullptr, nullptr);
            macros (state, { "Length", "Body", "Grit", "Tone", "Punch" });
            route (state, srcMacro + 0, e (0, "d"), 57);
            route (state, srcMacro + 1, s (1, "level"), 100);
            route (state, srcMacro + 2, f (0, "drive"), 35);
            route (state, srcMacro + 2, s (1, "pos"), 20);
            route (state, srcMacro + 2, f (1, "cutoff"), 10);
            route (state, srcMacro + 3, f (1, "cutoff"), 30);
            for (int i = 0; i < 2; ++i)
            {
                route (state, srcMacro + 4, s (i, "coarse"), 31);
                route (state, srcEnv + 1, s (i, "coarse"), 31);
                route (state, srcEnv + 3, s (i, "coarse"), -31);
            }
            route (state, srcEnv + 0, f (0, "drive"), 15);
            route (state, srcWheel, s (1, "level"), 20);
            route (state, srcWheel, f (1, "cutoff"), 16);
            route (state, srcVelocity, f (0, "drive"), 10);
        });

    // lands on the note in forty milliseconds with a knock that is the same on every key, then slides wherever the next key is
    manager.addFactoryPreset ("Slide Hammer", "Basses", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "route"), is (Route::filter2) }, { s (0, "oct"), 4 }, { s (0, "coarse"), -48 }, { s (0, "random"), 0 }, { s (0, "level"), 92 }, { s (0, "w1t"), is (Warp::drive) },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "route"), is (Route::filter1) }, { s (1, "keys"), 0 }, { s (1, "root"), 57 }, { s (1, "pos"), 20 }, { s (1, "random"), 0 }, { s (1, "level"), 0 },
        { f (0, "type"), is (FilterType::low24) }, { f (0, "cutoff"), 20 }, { f (0, "reso"), 5 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low24) }, { f (1, "cutoff"), 220 }, { f (1, "reso"), 0 }, { f (1, "keys"), 50 },
        { e (0, "a"), 0 }, { e (0, "h"), 70 }, { e (0, "d"), 300 }, { e (0, "s"), 0 }, { e (0, "r"), 60 }, { e (0, "dc"), -30 }, { e (0, "rc"), -20 },
        { e (1, "a"), 0 }, { e (1, "d"), 130 }, { e (1, "s"), 0 }, { e (1, "r"), 130 }, { e (1, "dc"), -60 },
        { e (2, "a"), 0 }, { e (2, "h"), 5 }, { e (2, "d"), 28 }, { e (2, "s"), 0 }, { e (2, "r"), 20 }, { e (2, "dc"), 0 },
        { e (3, "a"), 0 }, { e (3, "d"), 1 }, { e (3, "s"), 100 }, { e (3, "r"), 20000 }, { e (3, "rc"), 100 },
        { ids::macro (0), 72 }, { ids::macro (1), 45 }, { ids::macro (2), 75 }, { ids::macro (3), 40 }, { ids::macro (4), 45 },
        { ids::voice ("mode"), 1 }, { ids::voice ("legato"), 1 }, { ids::voice ("glide"), 90 }, { ids::voice ("drift"), 0 }, { ids::voice ("vel"), 40 } },
        [] (State& state)
        {
            for (int i = 0; i < 2; ++i) content (state, i, "Basic Shapes", nullptr, nullptr);
            macros (state, { "Length", "Knock", "Drop", "Grit", "Tone" });
            route (state, srcMacro + 0, e (0, "d"), 57);
            route (state, srcMacro + 1, s (1, "level"), 95);
            route (state, srcMacro + 2, s (0, "coarse"), 31);
            route (state, srcEnv + 1, s (0, "coarse"), 33);
            route (state, srcEnv + 3, s (0, "coarse"), -31);
            route (state, srcEnv + 1, s (1, "coarse"), 20);
            route (state, srcMacro + 3, s (0, "w1"), 60);
            route (state, srcMacro + 4, f (1, "cutoff"), 42);
            route (state, srcMacro + 4, s (0, "w1"), 20);
            route (state, srcEnv + 2, f (0, "cutoff"), 75);
            route (state, srcWheel, s (0, "w1"), 35);
            route (state, srcVelocity, s (1, "level"), 10);
        });
}

} // namespace stsynth::presets
