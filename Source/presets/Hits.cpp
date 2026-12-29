#include "Kit.h"

/*  Hits: drums and moves made from nothing but the synthesiser. Middle C is the sound as it was meant; the other keys tune it, but only by a
    third or so of what they say (the route from Note to Coarse), so that a kick stays a kick over four octaves.
    Noise is a sine that bends itself as far as it goes ("FM from" its own letter). Where noise is most of the sound it is Sand Grain far
    below its register, seven voices wide: FM is up to 3 dB louder at 1x than at 2x, a wave is not.
    They play to their end when the key is let go: releases are as long as decays. */

namespace stsynth::presets
{

/** The keys count for `percent` of an octave per octave. */
static void tuned (State& state, int source, float percent) { route (state, srcNote, s (source, "coarse"), -0.625f * (100.0f - percent)); }

void addHits (st::PresetManager& manager)
{
    // a sine falling two and a half octaves in forty milliseconds, a click in front, a slab of floor in the middle
    manager.addFactoryPreset ("Concrete Kick", "Hits", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "route"), is (Route::direct) }, { s (0, "oct"), -2 }, { s (0, "coarse"), -7 }, { s (0, "pos"), 4 }, { s (0, "random"), 0 }, { s (0, "level"), 92 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "oct"), 3 }, { s (1, "random"), 0 }, { s (1, "level"), 0 }, { s (1, "w1t"), is (Warp::fmB) }, { s (1, "w1"), 100 }, { s (1, "w2t"), is (Warp::drive) }, { s (1, "w2"), 40 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::wavetable) }, { s (2, "route"), is (Route::filter2) }, { s (2, "oct"), -1 }, { s (2, "coarse"), 3 }, { s (2, "pos"), 56 }, { s (2, "unison"), 3 }, { s (2, "detune"), 70 }, { s (2, "blend"), 100 }, { s (2, "random"), 100 }, { s (2, "level"), 0 },
        { f (0, "type"), is (FilterType::low24) }, { f (0, "cutoff"), 20 }, { f (0, "reso"), 5 }, { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low24) }, { f (1, "cutoff"), 30 }, { f (1, "reso"), 18 }, { f (1, "drive"), 30 },
        { e (0, "a"), 0 }, { e (0, "h"), 40 }, { e (0, "d"), 300 }, { e (0, "s"), 0 }, { e (0, "r"), 260 }, { e (0, "dc"), -30 }, { e (0, "rc"), -40 },
        { e (1, "a"), 0 }, { e (1, "d"), 60 }, { e (1, "s"), 0 }, { e (1, "r"), 60 }, { e (1, "dc"), -70 }, { e (2, "a"), 0 }, { e (2, "h"), 4 }, { e (2, "d"), 18 }, { e (2, "dc"), 0 }, { e (2, "s"), 0 }, { e (2, "r"), 16 },
        { e (3, "a"), 0 }, { e (3, "h"), 6 }, { e (3, "d"), 120 }, { e (3, "s"), 0 }, { e (3, "r"), 110 }, { e (3, "dc"), -35 },
        { ids::macro (0), 45 }, { ids::macro (1), 40 }, { ids::macro (2), 45 }, { ids::macro (3), 35 }, { ids::macro (4), 50 }, { ids::macro (5), 30 }, { ids::macro (6), 45 },
        { ids::fx (Fx::drive, "on"), 1 }, { ids::fx (Fx::drive, "type"), is (DriveType::transformer) }, { ids::fx (Fx::drive, "amount"), 18 },
        { ids::fx (Fx::reverb, "on"), 1 }, { ids::fx (Fx::reverb, "type"), is (ReverbType::room) }, { ids::fx (Fx::reverb, "decay"), 0.65f }, { ids::fx (Fx::reverb, "size"), 42 }, { ids::fx (Fx::reverb, "predelay"), 6 }, { ids::fx (Fx::reverb, "tone"), 5 }, { ids::fx (Fx::reverb, "mix"), 0 }, { ids::fx (Fx::reverb, "duck"), 0 },
        { ids::voice ("mode"), 1 }, { ids::voice ("drift"), 0 }, { ids::voice ("vel"), 45 }, { ids::outGain, 1.5f }, { ids::voice ("warmth"), 30 } },
        [] (State& state)
        {
            for (int i = 0; i < 3; ++i) content (state, i, "Basic Shapes", nullptr, nullptr);
            macros (state, { "Punch", "Length", "Smack", "Grit", "Tune", "Room", "Slab" });
            route (state, srcMacro + 0, e (1, "d"), 22);
            route (state, srcMacro + 1, e (0, "d"), 24);
            route (state, srcMacro + 1, e (0, "r"), 24);
            route (state, srcMacro + 2, s (1, "level"), 95);
            route (state, srcMacro + 2, e (2, "d"), 14);
            route (state, srcMacro + 3, ids::fx (Fx::drive, "amount"), 75);
            route (state, srcMacro + 4, s (0, "coarse"), 8, true);
            route (state, srcMacro + 5, ids::fx (Fx::reverb, "mix"), 60);
            route (state, srcMacro + 6, s (2, "level"), 95);
            tuned (state, 0, 30);
            tuned (state, 2, 30);
            route (state, srcEnv + 1, s (0, "coarse"), 38);
            route (state, srcEnv + 1, s (2, "coarse"), 20);
            route (state, srcEnv + 2, f (0, "cutoff"), 94);
            route (state, srcEnv + 3, f (1, "cutoff"), 62);
            route (state, srcVelocity, s (1, "level"), 15);
            route (state, srcVelocity, f (1, "cutoff"), 10);
            route (state, srcWheel, ids::fx (Fx::drive, "amount"), 40);
        });

    // two skins, wires under them that open and choke again, and hands that clap along if they are asked to
    manager.addFactoryPreset ("Dry Snap", "Hits", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "route"), is (Route::direct) }, { s (0, "coarse"), -5.5f }, { s (0, "pos"), 6 }, { s (0, "random"), 0 }, { s (0, "level"), 60 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "route"), is (Route::direct) }, { s (1, "coarse"), 3.8f }, { s (1, "pos"), 15 }, { s (1, "random"), 0 }, { s (1, "level"), 36 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::wavetable) }, { s (2, "route"), is (Route::filter1) }, { s (2, "oct"), -3 }, { s (2, "level"), 42 }, { s (2, "w2t"), is (Warp::lowCut) }, { s (2, "w2"), 60 }, { s (2, "pos"), 100 }, { s (2, "keys"), 0 }, { s (2, "unison"), 7 }, { s (2, "detune"), 100 }, { s (2, "random"), 100 },
        { s (3, "on"), 1 }, { s (3, "type"), is (SourceType::wavetable) }, { s (3, "route"), is (Route::filter2) }, { s (3, "oct"), -3 }, { s (3, "level"), 0 }, { s (3, "w2t"), is (Warp::lowCut) }, { s (3, "w2"), 66 }, { s (3, "pos"), 100 }, { s (3, "keys"), 0 }, { s (3, "unison"), 7 }, { s (3, "detune"), 100 }, { s (3, "random"), 100 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 1000 }, { f (0, "reso"), 14 }, { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low24) }, { f (1, "cutoff"), 60 }, { f (1, "reso"), 25 },
        { e (0, "a"), 0 }, { e (0, "d"), 230 }, { e (0, "s"), 0 }, { e (0, "r"), 200 }, { e (1, "a"), 0 }, { e (1, "d"), 45 }, { e (1, "s"), 0 }, { e (1, "r"), 45 }, { e (1, "dc"), -70 }, { e (2, "a"), 110 }, { e (2, "ac"), -20 }, { e (2, "s"), 100 }, { e (2, "r"), 2000 },
        { e (3, "a"), 0 }, { e (3, "h"), 12 }, { e (3, "d"), 150 }, { e (3, "s"), 0 }, { e (3, "r"), 150 }, { e (3, "dc"), -30 },
        { l (0, "mode"), is (LfoMode::envelope) }, { l (0, "sync"), 0 }, { l (0, "rate"), 3.2f },
        { ids::macro (0), 50 }, { ids::macro (1), 62 }, { ids::macro (2), 0 }, { ids::macro (3), 35 }, { ids::macro (4), 48 }, { ids::macro (5), 25 },
        { ids::fx (Fx::drive, "on"), 1 }, { ids::fx (Fx::drive, "type"), is (DriveType::soft) }, { ids::fx (Fx::drive, "amount"), 70 },
        { ids::fx (Fx::reverb, "on"), 1 }, { ids::fx (Fx::reverb, "type"), is (ReverbType::ambience) }, { ids::fx (Fx::reverb, "decay"), 0.45f }, { ids::fx (Fx::reverb, "size"), 40 }, { ids::fx (Fx::reverb, "predelay"), 4 }, { ids::fx (Fx::reverb, "tone"), 0 }, { ids::fx (Fx::reverb, "mix"), 0 }, { ids::fx (Fx::reverb, "duck"), 0 },
        { ids::fx (Fx::comp, "on"), 1 }, { ids::fx (Fx::comp, "amount"), 80 }, { ids::fx (Fx::comp, "attack"), 0.15f }, { ids::fx (Fx::comp, "release"), 55 },
        { ids::voice ("mode"), 1 }, { ids::voice ("drift"), 10 }, { ids::outGain, 7.4f }, { ids::voice ("vel"), 55 }, { ids::voice ("warmth"), 30 } },
        [] (State& state)
        {
            for (int i = 0; i < 2; ++i) content (state, i, "Basic Shapes", nullptr, nullptr);
            for (int i = 2; i < 4; ++i) content (state, i, "Sand Grain", nullptr, nullptr);
            Patch::writeFxOrder (state, { (int) Fx::comp, (int) Fx::drive, (int) Fx::chorus, (int) Fx::phaser, (int) Fx::delay, (int) Fx::reverb, (int) Fx::eq, (int) Fx::width });
            shape (state, 0, { { 0, 1, 0.3f }, { 0.03f, 0.1f, 0 }, { 0.034f, 1, 0.3f }, { 0.062f, 0.1f, 0 }, { 0.066f, 1, 0.3f }, { 0.094f, 0.2f, 0 }, { 0.098f, 1, -0.25f }, { 0.8f, 0.1f, 0 }, { 1, 0, 0 } });
            macros (state, { "Skin", "Wires", "Hands", "Length", "Open", "Room" });
            route (state, srcMacro + 0, s (0, "level"), 60);
            route (state, srcMacro + 0, s (1, "level"), 45);
            route (state, srcMacro + 1, s (2, "level"), 54);
            route (state, srcMacro + 2, s (3, "level"), 100);
            route (state, srcMacro + 2, s (2, "level"), -28);
            for (int i = 0; i < 2; ++i) route (state, srcMacro + 2, s (i, "level"), -22);
            route (state, srcMacro + 3, e (0, "d"), 19);
            route (state, srcMacro + 3, e (0, "r"), 19);
            route (state, srcMacro + 4, f (0, "cutoff"), 28);
            route (state, srcMacro + 5, ids::fx (Fx::reverb, "mix"), 60);
            for (int i = 0; i < 2; ++i) { tuned (state, i, 35); route (state, srcEnv + 2, s (i, "level"), -100); }      // skins ring shorter than wires
            route (state, srcEnv + 1, s (0, "coarse"), 13);
            route (state, srcEnv + 1, s (1, "coarse"), 9);
            route (state, srcEnv + 3, f (0, "cutoff"), 16);
            route (state, srcLfo + 0, f (1, "cutoff"), 76);
            route (state, srcVelocity, f (0, "cutoff"), 14);
            route (state, srcRandom, s (2, "pos"), -30);
            route (state, srcRandom, f (0, "cutoff"), 6, true);
            route (state, srcWheel, e (0, "d"), 18);
            route (state, srcWheel, e (0, "r"), 18);
            route (state, srcMacro + 0, ids::outGain, -5);
            route (state, srcMacro + 1, ids::outGain, -5);
        });

    // iron and a bell that has never been in tune, struck in the open: the walls answer one after the other
    manager.addFactoryPreset ("Anvil Yard", "Hits", List {
        { s (0, "type"), is (SourceType::spectral) }, { s (0, "route"), is (Route::filter1) }, { s (0, "oct"), -1 }, { s (0, "pos"), 22 }, { s (0, "unison"), 2 }, { s (0, "detune"), 22 }, { s (0, "level"), 80 }, { s (0, "w1t"), is (Warp::stretch) }, { s (0, "w1"), 20 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "route"), is (Route::filter1) }, { s (1, "pos"), 45 }, { s (1, "random"), 0 }, { s (1, "level"), 60 }, { s (1, "w1t"), is (Warp::ringC) }, { s (1, "w1"), 65 },
        { s (2, "type"), is (SourceType::wavetable) }, { s (2, "coarse"), 18.37f }, { s (2, "random"), 0 },
        { s (3, "on"), 1 }, { s (3, "type"), is (SourceType::wavetable) }, { s (3, "route"), is (Route::direct) }, { s (3, "oct"), -1 }, { s (3, "coarse"), -5 }, { s (3, "pos"), 10 }, { s (3, "random"), 0 }, { s (3, "level"), 0 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 900 }, { f (0, "reso"), 8 }, { f (0, "keys"), 40 },
        { f (1, "on"), 1 }, { f (1, "from"), 1 }, { f (1, "type"), is (FilterType::combMinus) }, { f (1, "cutoff"), 311 }, { f (1, "reso"), 72 }, { f (1, "keys"), 100 }, { f (1, "mix"), 0 },
        { e (0, "a"), 0 }, { e (0, "d"), 1100 }, { e (0, "s"), 0 }, { e (0, "r"), 1000 }, { e (0, "dc"), -60 }, { e (0, "rc"), -60 }, { e (1, "a"), 0 }, { e (1, "d"), 480 }, { e (1, "s"), 0 }, { e (1, "r"), 480 },
        { e (2, "a"), 0 }, { e (2, "d"), 110 }, { e (2, "s"), 0 }, { e (2, "r"), 110 }, { e (2, "dc"), -40 },
        { l (0, "shape"), is (LfoShape::drift) }, { l (0, "sync"), 0 }, { l (0, "rate"), 0.7f }, { l (0, "stereo"), 40 },
        { ids::macro (0), 40 }, { ids::macro (1), 50 }, { ids::macro (2), 30 }, { ids::macro (3), 45 }, { ids::macro (4), 10 }, { ids::macro (5), 40 },
        { ids::fx (Fx::drive, "on"), 1 }, { ids::fx (Fx::drive, "type"), is (DriveType::fold) }, { ids::fx (Fx::drive, "amount"), 0 },
        { ids::fx (Fx::delay, "on"), 1 }, { ids::fx (Fx::delay, "type"), is (DelayType::tape) }, { ids::fx (Fx::delay, "sync"), 0 }, { ids::fx (Fx::delay, "time"), 163 }, { ids::fx (Fx::delay, "feedback"), 34 }, { ids::fx (Fx::delay, "tone"), -10 }, { ids::fx (Fx::delay, "width"), 95 }, { ids::fx (Fx::delay, "mix"), 4 }, { ids::fx (Fx::delay, "duck"), 0 },
        { ids::fx (Fx::reverb, "on"), 1 }, { ids::fx (Fx::reverb, "type"), is (ReverbType::plate) }, { ids::fx (Fx::reverb, "decay"), 2.6f }, { ids::fx (Fx::reverb, "size"), 70 }, { ids::fx (Fx::reverb, "predelay"), 45 }, { ids::fx (Fx::reverb, "tone"), 0 }, { ids::fx (Fx::reverb, "mix"), 0 }, { ids::fx (Fx::reverb, "duck"), 25 },
        { ids::fx (Fx::comp, "on"), 1 }, { ids::fx (Fx::comp, "amount"), 40 }, { ids::fx (Fx::comp, "attack"), 0.4f }, { ids::fx (Fx::comp, "release"), 110 },
        { ids::fx (Fx::width, "on"), 1 }, { ids::fx (Fx::width, "width"), 100 }, { ids::fx (Fx::width, "mono"), 200 },
        { ids::voice ("voices"), 3 }, { ids::voice ("drift"), 18 }, { ids::voice ("vel"), 55 }, { ids::fx (Fx::eq, "on"), 1 }, { ids::fx (Fx::eq, "midfreq"), 3500 }, { ids::fx (Fx::eq, "midq"), 0.7f }, { ids::fx (Fx::eq, "midgain"), -2.5f }, { ids::outGain, 2 }, { ids::voice ("warmth"), 30 } },
        [] (State& state)
        {
            content (state, 0, nullptr, "Iron Sheet", nullptr);
            content (state, 1, "Iron Bell", nullptr, nullptr);
            content (state, 2, "Basic Shapes", nullptr, nullptr);
            content (state, 3, "Basic Shapes", nullptr, nullptr);
            Patch::writeFxOrder (state, { (int) Fx::drive, (int) Fx::comp, (int) Fx::chorus, (int) Fx::phaser, (int) Fx::delay, (int) Fx::reverb, (int) Fx::eq, (int) Fx::width });
            macros (state, { "Warp", "Open", "Pipe", "Length", "Rust", "Yard" });
            route (state, srcMacro + 0, s (0, "w1"), 46);
            route (state, srcMacro + 0, s (2, "coarse"), 8);
            route (state, srcMacro + 0, f (0, "cutoff"), -6);
            route (state, srcMacro + 1, f (0, "cutoff"), 34);
            route (state, srcMacro + 2, f (1, "mix"), 90);
            route (state, srcMacro + 3, e (0, "d"), 18);
            route (state, srcMacro + 3, e (0, "r"), 18);
            route (state, srcMacro + 4, ids::fx (Fx::drive, "amount"), 90);
            route (state, srcMacro + 5, ids::fx (Fx::reverb, "mix"), 50);
            route (state, srcMacro + 5, ids::fx (Fx::delay, "mix"), 34);
            for (int i = 0; i < 2; ++i) tuned (state, i, 60);
            tuned (state, 3, 40);
            route (state, srcEnv + 1, f (0, "cutoff"), 22);
            route (state, srcEnv + 1, s (1, "pos"), 35);
            route (state, srcEnv + 2, s (3, "level"), 62);          // the block it stands on
            route (state, srcEnv + 2, s (3, "coarse"), 8);
            route (state, srcLfo + 0, s (0, "pos"), 22, true);
            route (state, srcVelocity, f (0, "cutoff"), 14);
            route (state, srcRandom, s (1, "pos"), 14, true);
            route (state, srcWheel, s (0, "w1"), 35);
        });

    // hold it: steam and a siren climb for two seconds, shaking faster and faster; let go, and it bursts into the room
    manager.addFactoryPreset ("Steam Lift", "Hits", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "route"), is (Route::filter1) }, { s (0, "oct"), -2 }, { s (0, "level"), 84 }, { s (0, "pos"), 100 }, { s (0, "unison"), 7 }, { s (0, "detune"), 80 }, { s (0, "keys"), 0 }, { s (0, "random"), 100 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "route"), is (Route::filter2) }, { s (1, "oct"), -1 }, { s (1, "pos"), 66.7f }, { s (1, "unison"), 7 }, { s (1, "detune"), 45 }, { s (1, "blend"), 85 }, { s (1, "level"), 24 },
        { f (0, "type"), is (FilterType::band12) }, { f (0, "cutoff"), 680 }, { f (0, "reso"), 18 }, { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low24) }, { f (1, "cutoff"), 480 }, { f (1, "reso"), 24 },
        { e (0, "a"), 60 }, { e (0, "d"), 400 }, { e (0, "s"), 100 }, { e (0, "r"), 700 },
        { l (0, "shape"), is (LfoShape::ramp) }, { l (0, "mode"), is (LfoMode::envelope) }, { l (0, "sync"), 0 }, { l (0, "rate"), 0.5f },
        { l (1, "shape"), is (LfoShape::triangle) }, { l (1, "sync"), 0 }, { l (1, "rate"), 3 }, { l (1, "stereo"), 50 },
        { l (2, "shape"), is (LfoShape::drift) }, { l (2, "sync"), 0 }, { l (2, "rate"), 0.9f }, { l (2, "stereo"), 50 },
        { ids::macro (0), 50 }, { ids::macro (1), 45 }, { ids::macro (2), 45 }, { ids::macro (3), 25 }, { ids::macro (4), 50 },
        { ids::fx (Fx::drive, "on"), 1 }, { ids::fx (Fx::drive, "type"), is (DriveType::tube) }, { ids::fx (Fx::drive, "amount"), 12 },
        { ids::fx (Fx::phaser, "on"), 1 }, { ids::fx (Fx::phaser, "rate"), 0.21f }, { ids::fx (Fx::phaser, "depth"), 70 }, { ids::fx (Fx::phaser, "centre"), 1800 }, { ids::fx (Fx::phaser, "feedback"), 45 }, { ids::fx (Fx::phaser, "mix"), 38 },
        { ids::fx (Fx::reverb, "on"), 1 }, { ids::fx (Fx::reverb, "type"), is (ReverbType::bloom) }, { ids::fx (Fx::reverb, "decay"), 3.8f }, { ids::fx (Fx::reverb, "size"), 85 }, { ids::fx (Fx::reverb, "tone"), 10 }, { ids::fx (Fx::reverb, "mix"), 0 }, { ids::fx (Fx::reverb, "duck"), 45 },
        { ids::fx (Fx::width, "on"), 1 }, { ids::fx (Fx::width, "width"), 88 }, { ids::fx (Fx::width, "mono"), 200 },
        { ids::voice ("voices"), 3 }, { ids::voice ("drift"), 18 }, { ids::fx (Fx::eq, "on"), 1 }, { ids::fx (Fx::eq, "midfreq"), 3500 }, { ids::fx (Fx::eq, "midq"), 0.7f }, { ids::fx (Fx::eq, "midgain"), -3 }, { ids::outGain, -1.8f }, { ids::voice ("vel"), 40 }, { ids::voice ("warmth"), 25 } },
        [] (State& state)
        {
            content (state, 0, "Sand Grain", nullptr, nullptr);
            content (state, 1, "Basic Shapes", nullptr, nullptr);
            macros (state, { "Speed", "Whistle", "Siren", "Grit", "Space" });
            route (state, srcMacro + 0, l (0, "rate"), 16, true);
            route (state, srcMacro + 0, f (0, "cutoff"), -10);
            route (state, srcMacro + 0, ids::outGain, 2);
            route (state, srcMacro + 1, f (0, "reso"), 75);
            route (state, srcMacro + 2, s (1, "level"), 66);
            route (state, srcMacro + 3, ids::fx (Fx::drive, "amount"), 88);
            route (state, srcMacro + 3, ids::fx (Fx::drive, "tone"), 14);
            route (state, srcMacro + 4, ids::fx (Fx::reverb, "mix"), 64);
            route (state, srcLfo + 0, f (0, "cutoff"), 41);
            route (state, srcLfo + 0, f (1, "cutoff"), 45);
            route (state, srcLfo + 0, s (1, "coarse"), 25);
            route (state, srcLfo + 0, l (1, "rate"), 25);
            route (state, srcLfo + 0, ids::fx (Fx::phaser, "centre"), 24);
            route (state, srcLfo + 0, ids::outGain, -6);
            route (state, srcLfo + 1, s (0, "level"), -30);
            route (state, srcLfo + 1, s (1, "level"), -22);
            route (state, srcLfo + 2, f (0, "cutoff"), 9, true);
            route (state, srcVelocity, f (0, "cutoff"), 10);
            route (state, srcWheel, f (0, "reso"), 45);
        });

    // the ground goes: a sine that sinks for a second and a half, cracking boards, and the dust that stays in the air
    manager.addFactoryPreset ("Falling Floor", "Hits", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "route"), is (Route::direct) }, { s (0, "oct"), -3 }, { s (0, "pos"), 10 }, { s (0, "random"), 0 }, { s (0, "level"), 88 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::sample) }, { s (1, "route"), is (Route::filter1) }, { s (1, "oct"), -2 }, { s (1, "root"), 36 }, { s (1, "pos"), 12 }, { s (1, "level"), 0 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::granular) }, { s (2, "route"), is (Route::filter2) }, { s (2, "oct"), -1 }, { s (2, "pos"), 30 }, { s (2, "size"), 70 }, { s (2, "spray"), 90 }, { s (2, "grains"), 7 }, { s (2, "level"), 0 },
        { f (0, "type"), is (FilterType::low24) }, { f (0, "cutoff"), 300 }, { f (0, "reso"), 15 }, { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::band12) }, { f (1, "cutoff"), 420 }, { f (1, "reso"), 8 },
        { e (0, "a"), 1 }, { e (0, "h"), 40 }, { e (0, "d"), 1100 }, { e (0, "s"), 0 }, { e (0, "r"), 950 }, { e (0, "dc"), -20 }, { e (0, "rc"), -20 },
        { e (1, "a"), 0 }, { e (1, "d"), 900 }, { e (1, "s"), 0 }, { e (1, "r"), 850 }, { e (1, "dc"), -30 }, { e (1, "rc"), -30 },
        { l (0, "shape"), is (LfoShape::steps) }, { l (0, "sync"), 0 }, { l (0, "rate"), 1.4f }, { l (0, "stereo"), 30 }, { l (0, "smooth"), 8 },
        { ids::macro (0), 40 }, { ids::macro (1), 40 }, { ids::macro (2), 40 }, { ids::macro (3), 40 }, { ids::macro (4), 40 }, { ids::macro (5), 50 },
        { ids::fx (Fx::drive, "on"), 1 }, { ids::fx (Fx::drive, "type"), is (DriveType::transformer) }, { ids::fx (Fx::drive, "amount"), 18 },
        { ids::fx (Fx::reverb, "on"), 1 }, { ids::fx (Fx::reverb, "type"), is (ReverbType::cathedral) }, { ids::fx (Fx::reverb, "decay"), 4 }, { ids::fx (Fx::reverb, "size"), 85 }, { ids::fx (Fx::reverb, "predelay"), 25 }, { ids::fx (Fx::reverb, "tone"), 5 }, { ids::fx (Fx::reverb, "mix"), 0 }, { ids::fx (Fx::reverb, "duck"), 20 },
        { ids::fx (Fx::width, "on"), 1 }, { ids::fx (Fx::width, "width"), 100 }, { ids::fx (Fx::width, "mono"), 180 },
        { ids::voice ("mode"), 1 }, { ids::voice ("drift"), 6 }, { ids::voice ("vel"), 40 }, { ids::voice ("warmth"), 35 } },
        [] (State& state)
        {
            content (state, 0, "Leaning Sine", nullptr, nullptr);
            content (state, 1, nullptr, nullptr, "Deep Current");
            content (state, 2, nullptr, nullptr, "Rain Glass");
            macros (state, { "Fall", "Grit", "Rumble", "Length", "Space", "Dust" });
            route (state, srcMacro + 0, e (1, "d"), 20);
            route (state, srcMacro + 0, e (1, "r"), 20);
            route (state, srcMacro + 1, ids::fx (Fx::drive, "amount"), 80);
            route (state, srcMacro + 1, s (0, "pos"), 20);
            route (state, srcMacro + 2, s (1, "level"), 90);
            route (state, srcMacro + 3, e (0, "d"), 18);
            route (state, srcMacro + 3, e (0, "h"), 35);
            route (state, srcMacro + 3, e (0, "r"), 18);
            route (state, srcMacro + 4, ids::fx (Fx::reverb, "mix"), 60);
            route (state, srcMacro + 5, s (2, "level"), 90);
            for (int i = 0; i < 2; ++i) tuned (state, i, 35);
            tuned (state, 2, 50);
            route (state, srcEnv + 1, s (0, "coarse"), 32);
            route (state, srcEnv + 1, s (2, "coarse"), 18);
            route (state, srcEnv + 1, f (0, "cutoff"), 30);
            route (state, srcEnv + 1, f (1, "cutoff"), 28);
            route (state, srcLfo + 0, f (1, "cutoff"), 14, true);
            route (state, srcLfo + 0, s (2, "pan"), 40, true);
            route (state, srcVelocity, s (0, "pos"), 6);
            route (state, srcVelocity, f (1, "cutoff"), 12);
            route (state, srcRandom, s (2, "pos"), 40);
            route (state, srcWheel, s (1, "level"), 50);
        });

    // the blow, the stones, what trickles after them, and a cathedral that answers when the wall is down
    manager.addFactoryPreset ("Broken Wall", "Hits", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "route"), is (Route::direct) }, { s (0, "oct"), -2 }, { s (0, "coarse"), -9 }, { s (0, "pos"), 8 }, { s (0, "random"), 0 }, { s (0, "level"), 34 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "route"), is (Route::filter1) }, { s (1, "oct"), 2 }, { s (1, "unison"), 2 }, { s (1, "blend"), 75 }, { s (1, "level"), 80 }, { s (1, "w1t"), is (Warp::fmB) }, { s (1, "w1"), 100 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::granular) }, { s (2, "route"), is (Route::filter2) }, { s (2, "pos"), 45 }, { s (2, "grains"), 8 }, { s (2, "size"), 60 }, { s (2, "spray"), 85 }, { s (2, "level"), 12 },
        { s (3, "on"), 1 }, { s (3, "type"), is (SourceType::sample) }, { s (3, "route"), is (Route::filter1) }, { s (3, "oct"), -1 }, { s (3, "root"), 36 }, { s (3, "pos"), 10 }, { s (3, "level"), 70 },
        { f (0, "type"), is (FilterType::low24) }, { f (0, "cutoff"), 90 }, { f (0, "reso"), 12 }, { f (0, "drive"), 34 }, { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::high12) }, { f (1, "cutoff"), 700 },
        { e (0, "a"), 0 }, { e (0, "h"), 60 }, { e (0, "d"), 1300 }, { e (0, "s"), 0 }, { e (0, "r"), 1200 }, { e (1, "a"), 0 }, { e (1, "d"), 700 }, { e (1, "s"), 0 }, { e (1, "r"), 700 }, { e (1, "dc"), -65 }, { e (1, "rc"), -65 },
        { e (2, "a"), 0 }, { e (2, "d"), 130 }, { e (2, "s"), 0 }, { e (2, "r"), 130 },
        { l (0, "shape"), is (LfoShape::steps) }, { l (0, "sync"), 0 }, { l (0, "rate"), 1.9f }, { l (0, "stereo"), 40 }, { l (0, "smooth"), 6 }, { l (0, "delay"), 120 },
        { ids::macro (0), 55 }, { ids::macro (1), 45 }, { ids::macro (2), 50 }, { ids::macro (3), 30 }, { ids::macro (4), 40 }, { ids::macro (5), 45 },
        { ids::fx (Fx::drive, "on"), 1 }, { ids::fx (Fx::drive, "type"), is (DriveType::diode) }, { ids::fx (Fx::drive, "amount"), 18 },
        { ids::fx (Fx::reverb, "on"), 1 }, { ids::fx (Fx::reverb, "type"), is (ReverbType::cathedral) }, { ids::fx (Fx::reverb, "decay"), 5 }, { ids::fx (Fx::reverb, "size"), 88 }, { ids::fx (Fx::reverb, "predelay"), 35 }, { ids::fx (Fx::reverb, "tone"), -5 }, { ids::fx (Fx::reverb, "mix"), 0 }, { ids::fx (Fx::reverb, "duck"), 35 },
        { ids::fx (Fx::width, "on"), 1 }, { ids::fx (Fx::width, "width"), 95 }, { ids::fx (Fx::width, "mono"), 170 },
        { ids::fx (Fx::comp, "on"), 1 }, { ids::fx (Fx::comp, "amount"), 55 }, { ids::fx (Fx::comp, "attack"), 0.6f }, { ids::fx (Fx::comp, "release"), 140 },
        { ids::voice ("voices"), 2 }, { ids::voice ("drift"), 12 }, { ids::outGain, 1.8f }, { ids::voice ("vel"), 45 }, { ids::voice ("warmth"), 30 } },
        [] (State& state)
        {
            content (state, 0, "Basic Shapes", nullptr, nullptr);
            content (state, 1, "Basic Shapes", nullptr, nullptr);
            content (state, 2, nullptr, nullptr, "Rain Glass");
            content (state, 3, nullptr, nullptr, "Deep Current");
            macros (state, { "Boom", "Debris", "Open", "Grit", "Length", "Space" });
            route (state, srcMacro + 0, s (0, "level"), 70);
            route (state, srcMacro + 1, s (2, "level"), 80);
            route (state, srcMacro + 2, f (0, "cutoff"), 34);
            route (state, srcMacro + 3, ids::fx (Fx::drive, "amount"), 75);
            route (state, srcMacro + 4, e (0, "d"), 18);
            route (state, srcMacro + 4, e (0, "r"), 18);
            route (state, srcMacro + 5, ids::fx (Fx::reverb, "mix"), 65);
            tuned (state, 0, 30);
            tuned (state, 3, 50);
            route (state, srcEnv + 1, f (0, "cutoff"), 45);
            route (state, srcEnv + 2, s (0, "coarse"), 18);
            route (state, srcLfo + 0, f (0, "cutoff"), 12, true);           // it does not come down in one piece
            route (state, srcLfo + 0, s (2, "pan"), 45, true);
            route (state, srcVelocity, f (0, "cutoff"), 14);
            route (state, srcRandom, s (2, "pos"), 35, true);
            route (state, srcWheel, f (0, "cutoff"), 25);
        });
}

} // namespace stsynth::presets
