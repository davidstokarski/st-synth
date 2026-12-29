#include "presets/Kit.h"

namespace stsynth
{

using namespace presets;

void registerFactoryPresets (st::PresetManager& manager)
{
    // the sound of the design: a felt hammer strikes, and the curtain opens on a folded voice, glass and dust in a room that climbs
    manager.addFactoryPreset ("Velvet Engine", "Pads", List {
        { s (0, "on"), 1 }, { s (0, "type"), is (SourceType::wavetable) }, { s (0, "route"), is (Route::filter1) }, { s (0, "pos"), 55 }, { s (0, "unison"), 5 }, { s (0, "detune"), 26 },
        { s (0, "blend"), 80 }, { s (0, "phase"), 180 }, { s (0, "level"), 78 }, { s (0, "w1t"), is (Warp::bend) }, { s (0, "w1"), 14 }, { s (0, "w2t"), is (Warp::sync) }, { s (0, "w2"), 6 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::spectral) }, { s (1, "route"), is (Route::both) }, { s (1, "oct"), 1 }, { s (1, "fine"), -4 }, { s (1, "pos"), 42 }, { s (1, "unison"), 3 },
        { s (1, "detune"), 22 }, { s (1, "blend"), 60 }, { s (1, "phase"), 90 }, { s (1, "level"), 66 }, { s (1, "w1t"), is (Warp::smear) }, { s (1, "w1"), 55 }, { s (1, "w2t"), is (Warp::stretch) }, { s (1, "w2"), 6 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::granular) }, { s (2, "route"), is (Route::filter2) }, { s (2, "oct"), -1 }, { s (2, "semi"), 7 }, { s (2, "pos"), 36 }, { s (2, "grains"), 24 }, { s (2, "size"), 48 },
        { s (2, "spray"), 62 }, { s (2, "level"), 78 }, { s (2, "w1t"), is (Warp::lowCut) }, { s (2, "w1"), 30 }, { s (2, "w2t"), is (Warp::fmA) }, { s (2, "w2"), 8 },
        { s (3, "on"), 1 }, { s (3, "type"), is (SourceType::sample) }, { s (3, "route"), is (Route::filter2) }, { s (3, "pos"), 0 }, { s (3, "level"), 90 }, { s (3, "w1t"), is (Warp::highCut) }, { s (3, "w1"), 22 },
        { ids::sub ("on"), 1 }, { ids::sub ("level"), 62 },
        { f (0, "on"), 1 }, { f (0, "type"), is (FilterType::low24) }, { f (0, "cutoff"), 700 }, { f (0, "reso"), 35 }, { f (0, "drive"), 22 }, { f (0, "keys"), 50 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::vowel) }, { f (1, "cutoff"), 420 }, { f (1, "reso"), 60 }, { f (1, "drive"), 25 }, { f (1, "mix"), 96 }, { f (1, "keys"), 35 },
        { e (0, "a"), 25 }, { e (0, "d"), 1800 }, { e (0, "s"), 75 }, { e (0, "r"), 1400 },
        { e (1, "a"), 12 }, { e (1, "d"), 340 }, { e (1, "s"), 50 }, { e (1, "r"), 900 },
        { l (0, "div"), div ("1/4 D") }, { l (0, "smooth"), 12 }, { l (0, "phase"), 90 }, { l (0, "stereo"), 30 },
        { l (1, "shape"), is (LfoShape::sine) }, { l (1, "div"), div ("2 bars") },
        { l (2, "shape"), is (LfoShape::drift) }, { l (2, "div"), div ("1 bar") },
        { ids::macro (0), 62 }, { ids::macro (1), 35 }, { ids::macro (2), 18 }, { ids::macro (3), 74 }, { ids::macro (4), 45 }, { ids::macro (5), 30 },
        { ids::blend ("on"), 1 }, { ids::blend ("path"), is (PathType::drawn) }, { ids::blend ("div"), div ("4 bars") }, { ids::blend ("offset"), 25 }, { ids::blend ("smooth"), 60 }, { ids::blend ("focus"), 48 }, { ids::blend ("wander"), 20 },
        { ids::chord ("spread"), 60 }, { ids::chord ("double"), 3 }, { ids::strum ("time"), 40 }, { ids::strum ("lean"), 40 }, { ids::strum ("loose"), 35 }, { ids::strum ("slope"), 12 },
        { ids::fx (Fx::drive, "on"), 1 }, { ids::fx (Fx::drive, "type"), is (DriveType::tape) }, { ids::fx (Fx::drive, "amount"), 10 },
        { ids::fx (Fx::chorus, "on"), 1 }, { ids::fx (Fx::chorus, "type"), is (ChorusType::ensemble) }, { ids::fx (Fx::chorus, "rate"), 0.32f }, { ids::fx (Fx::chorus, "depth"), 35 }, { ids::fx (Fx::chorus, "delay"), 11 }, { ids::fx (Fx::chorus, "mix"), 25 },
        { ids::fx (Fx::delay, "on"), 1 }, { ids::fx (Fx::delay, "type"), is (DelayType::cloud) }, { ids::fx (Fx::delay, "div"), div ("1/4 D") }, { ids::fx (Fx::delay, "feedback"), 48 }, { ids::fx (Fx::delay, "tone"), -5 }, { ids::fx (Fx::delay, "width"), 90 }, { ids::fx (Fx::delay, "mix"), 16 }, { ids::fx (Fx::delay, "duck"), 30 },
        { ids::fx (Fx::reverb, "on"), 1 }, { ids::fx (Fx::reverb, "type"), is (ReverbType::halo) }, { ids::fx (Fx::reverb, "decay"), 6 }, { ids::fx (Fx::reverb, "size"), 80 }, { ids::fx (Fx::reverb, "predelay"), 18 }, { ids::fx (Fx::reverb, "mix"), 8 }, { ids::fx (Fx::reverb, "duck"), 25 },
        { ids::fx (Fx::eq, "on"), 1 }, { ids::fx (Fx::eq, "midgain"), -1.5f }, { ids::fx (Fx::eq, "midfreq"), 420 }, { ids::fx (Fx::comp, "on"), 1 }, { ids::fx (Fx::comp, "amount"), 30 }, { ids::fx (Fx::comp, "attack"), 20 }, { ids::fx (Fx::comp, "release"), 200 }, { ids::fx (Fx::comp, "mix"), 60 },
        { ids::voice ("glide"), 0 }, { ids::voice ("drift"), 30 }, { ids::voice ("spread"), 40 }, { ids::voice ("curve"), 25 }, { ids::voice ("warmth"), 40 }, { ids::outGain, -3 } },
        [] (State& state)
        {
            content (state, 0, "Vowel Fold", nullptr, nullptr);
            content (state, 1, nullptr, "Glass Choir", nullptr);
            content (state, 2, nullptr, nullptr, "Dust");
            content (state, 3, nullptr, nullptr, "Felt Room");
            shape (state, 0, { { 0, 0.12f, -0.25f }, { 0.14f, 0.95f, -0.3f }, { 0.3f, 0.32f, 0.3f }, { 0.44f, 0.6f, 0 }, { 0.56f, 0.6f, -0.3f }, { 0.68f, 0.98f, 0.35f }, { 0.84f, 0.2f, -0.2f }, { 1, 0.12f, 0 } });
            macros (state, { "Open", "Motion", "Dirt", "Space", "Bite", "Air" });
            route (state, srcLfo + 0, s (0, "pos"), 23, true);
            route (state, srcLfo + 0, f (0, "cutoff"), 16, true);
            route (state, srcLfo + 1, s (2, "spray"), 20, true);
            route (state, srcLfo + 2, ids::blend ("wander"), 40, true);
            route (state, srcEnv + 1, s (1, "w1"), 20, true);
            route (state, srcEnv + 1, f (1, "cutoff"), 25);
            route (state, srcEnv + 1, s (0, "w2"), 42);
            route (state, srcMacro + 0, f (0, "cutoff"), 28);
            route (state, srcMacro + 1, s (0, "detune"), 40);
            route (state, srcMacro + 1, ids::fx (Fx::chorus, "mix"), 55);
            route (state, srcMacro + 2, ids::fx (Fx::drive, "amount"), 90);
            route (state, srcMacro + 3, ids::fx (Fx::reverb, "mix"), 44);
            route (state, srcMacro + 4, f (0, "reso"), 40);
            route (state, srcMacro + 5, ids::fx (Fx::eq, "highgain"), 20);
            route (state, srcVelocity, f (0, "cutoff"), 16);
            route (state, srcWheel, f (0, "cutoff"), 25);
            path (state, { { 0.31f, 0.35f }, { 0.476f, 0.23f }, { 0.632f, 0.31f }, { 0.705f, 0.52f }, { 0.62f, 0.74f }, { 0.45f, 0.73f }, { 0.33f, 0.58f } });
            Patch::writeChords (state, { chord (9, 9, { 9, 0, 4, 7 }), chord (5, 5, { 5, 9, 0, 4, 7 }), chord (0, 4, { 4, 7, 0 }), chord (7, 7, { 7, 11, 2, 4 }),
                                         chord (2, 2, { 2, 5, 9, 0, 4 }), chord (4, 4, { 4, 7, 11, 2 }), chord (4, 4, { 4, 8, 11, 2, 7 }) });
        });

    addBasses (manager);
    addGuitars (manager);
    addLeads (manager);
    addPlucks (manager);
    addKeys (manager);
    addPads (manager);
    addStrings (manager);
    addChords (manager);
    addSequences (manager);
    addTextures (manager);
    addHits (manager);
}

} // namespace stsynth
