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
    // a sine falling two and a half octaves in forty milliseconds, a click in front
    manager.addFactoryPreset ("Concrete Kick", "Hits", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "route"), is (Route::direct) }, { s (0, "oct"), -2 }, { s (0, "coarse"), -7 }, { s (0, "random"), 0 }, { s (0, "level"), 92 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "oct"), 3 }, { s (1, "random"), 0 }, { s (1, "level"), 0 }, { s (1, "w1t"), is (Warp::fmB) }, { s (1, "w1"), 100 }, { s (1, "w2t"), is (Warp::drive) }, { s (1, "w2"), 40 },
        { f (0, "type"), is (FilterType::low24) }, { f (0, "cutoff"), 20 }, { f (0, "reso"), 5 },
        { e (0, "a"), 0 }, { e (0, "h"), 40 }, { e (0, "d"), 300 }, { e (0, "s"), 0 }, { e (0, "r"), 260 }, { e (0, "dc"), -30 }, { e (0, "rc"), -40 },
        { e (1, "a"), 0 }, { e (1, "d"), 60 }, { e (1, "s"), 0 }, { e (1, "r"), 60 }, { e (1, "dc"), -70 }, { e (2, "a"), 0 }, { e (2, "h"), 4 }, { e (2, "d"), 18 }, { e (2, "dc"), 0 }, { e (2, "s"), 0 }, { e (2, "r"), 16 },
        { ids::macro (0), 45 }, { ids::macro (1), 40 }, { ids::macro (2), 45 }, { ids::macro (3), 35 }, { ids::macro (4), 50 }, { ids::macro (5), 10 },
        { ids::fx (Fx::drive, "on"), 1 }, { ids::fx (Fx::drive, "type"), is (DriveType::tube) }, { ids::fx (Fx::drive, "amount"), 8 },
        { ids::fx (Fx::reverb, "on"), 1 }, { ids::fx (Fx::reverb, "type"), 6 }, { ids::fx (Fx::reverb, "decay"), 0.6f }, { ids::fx (Fx::reverb, "size"), 40 }, { ids::fx (Fx::reverb, "mix"), 0 },
        { ids::voice ("mode"), 1 }, { ids::voice ("drift"), 0 }, { ids::voice ("vel"), 45 } },
        [] (State& state)
        {
            for (int i = 0; i < 2; ++i) content (state, i, "Basic Shapes", nullptr, nullptr);
            macros (state, { "Punch", "Length", "Smack", "Grit", "Tune", "Room" });
            route (state, srcMacro + 0, e (1, "d"), 22);
            route (state, srcMacro + 1, e (0, "d"), 24);
            route (state, srcMacro + 1, e (0, "r"), 24);
            route (state, srcMacro + 2, s (1, "level"), 95);
            route (state, srcMacro + 2, e (2, "d"), 14);
            route (state, srcMacro + 3, ids::fx (Fx::drive, "amount"), 75);
            route (state, srcMacro + 4, s (0, "coarse"), 8, true);
            route (state, srcMacro + 5, ids::fx (Fx::reverb, "mix"), 60);
            tuned (state, 0, 30);
            route (state, srcEnv + 1, s (0, "coarse"), 38);
            route (state, srcEnv + 2, f (0, "cutoff"), 94);
            route (state, srcVelocity, s (1, "level"), 15);
            route (state, srcWheel, ids::fx (Fx::drive, "amount"), 40);
        });

    // two skins, wires under them, and hands that clap along if they are asked to
    manager.addFactoryPreset ("Dry Snap", "Hits", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "route"), is (Route::direct) }, { s (0, "coarse"), -5.5f }, { s (0, "random"), 0 }, { s (0, "level"), 58 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "route"), is (Route::direct) }, { s (1, "coarse"), 3.8f }, { s (1, "pos"), 15 }, { s (1, "random"), 0 }, { s (1, "level"), 34 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::wavetable) }, { s (2, "route"), is (Route::filter1) }, { s (2, "oct"), -3 }, { s (2, "level"), 36 }, { s (2, "w2t"), is (Warp::lowCut) }, { s (2, "w2"), 62 }, { s (2, "pos"), 100 }, { s (2, "keys"), 0 }, { s (2, "unison"), 7 }, { s (2, "detune"), 100 }, { s (2, "random"), 100 },
        { s (3, "on"), 1 }, { s (3, "type"), is (SourceType::wavetable) }, { s (3, "route"), is (Route::filter2) }, { s (3, "oct"), -3 }, { s (3, "level"), 0 }, { s (3, "w2t"), is (Warp::lowCut) }, { s (3, "w2"), 66 }, { s (3, "pos"), 100 }, { s (3, "keys"), 0 }, { s (3, "unison"), 7 }, { s (3, "detune"), 100 }, { s (3, "random"), 100 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 1300 }, { f (0, "reso"), 10 }, { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low24) }, { f (1, "cutoff"), 60 }, { f (1, "reso"), 25 },
        { e (0, "a"), 0 }, { e (0, "d"), 230 }, { e (0, "s"), 0 }, { e (0, "r"), 200 }, { e (1, "a"), 0 }, { e (1, "d"), 45 }, { e (1, "s"), 0 }, { e (1, "r"), 45 }, { e (1, "dc"), -70 }, { e (2, "a"), 110 }, { e (2, "ac"), -20 }, { e (2, "s"), 100 }, { e (2, "r"), 2000 },
        { l (0, "mode"), is (LfoMode::envelope) }, { l (0, "sync"), 0 }, { l (0, "rate"), 3.2f },
        { ids::macro (0), 50 }, { ids::macro (1), 55 }, { ids::macro (2), 0 }, { ids::macro (3), 35 }, { ids::macro (4), 65 }, { ids::macro (5), 25 },
        { ids::fx (Fx::drive, "on"), 1 }, { ids::fx (Fx::drive, "type"), is (DriveType::transformer) }, { ids::fx (Fx::drive, "amount"), 18 },
        { ids::fx (Fx::reverb, "on"), 1 }, { ids::fx (Fx::reverb, "type"), 0 }, { ids::fx (Fx::reverb, "decay"), 0.7f }, { ids::fx (Fx::reverb, "size"), 45 }, { ids::fx (Fx::reverb, "mix"), 0 },
        { ids::fx (Fx::comp, "on"), 1 }, { ids::fx (Fx::comp, "amount"), 30 }, { ids::fx (Fx::comp, "attack"), 0.5f }, { ids::fx (Fx::comp, "release"), 60 },
        { ids::voice ("mode"), 1 }, { ids::voice ("drift"), 10 }, { ids::outGain, 8.6f }, { ids::voice ("vel"), 55 } },
        [] (State& state)
        {
            for (int i = 0; i < 2; ++i) content (state, i, "Basic Shapes", nullptr, nullptr);
            for (int i = 2; i < 4; ++i) content (state, i, "Sand Grain", nullptr, nullptr);
            shape (state, 0, { { 0, 1, 0.3f }, { 0.03f, 0.1f, 0 }, { 0.034f, 1, 0.3f }, { 0.062f, 0.1f, 0 }, { 0.066f, 1, 0.3f }, { 0.094f, 0.2f, 0 }, { 0.098f, 1, -0.25f }, { 0.8f, 0.1f, 0 }, { 1, 0, 0 } });
            macros (state, { "Skin", "Wires", "Hands", "Length", "Open", "Room" });
            route (state, srcMacro + 0, s (0, "level"), 60);
            route (state, srcMacro + 0, s (1, "level"), 45);
            route (state, srcMacro + 1, s (2, "level"), 54);
            route (state, srcMacro + 2, s (3, "level"), 100);
            route (state, srcMacro + 2, s (2, "level"), -28);
            for (int i = 0; i < 2; ++i) route (state, srcMacro + 2, s (i, "level"), -22);
            route (state, srcMacro + 3, e (0, "d"), 24);
            route (state, srcMacro + 3, e (0, "r"), 24);
            route (state, srcMacro + 4, f (0, "cutoff"), 28);
            route (state, srcMacro + 5, ids::fx (Fx::reverb, "mix"), 60);
            for (int i = 0; i < 2; ++i) { tuned (state, i, 35); route (state, srcEnv + 2, s (i, "level"), -100); }      // skins ring shorter than wires
            route (state, srcEnv + 1, s (0, "coarse"), 13);
            route (state, srcEnv + 1, s (1, "coarse"), 9);
            route (state, srcLfo + 0, f (1, "cutoff"), 76);
            route (state, srcVelocity, f (0, "cutoff"), 14);
            route (state, srcWheel, e (0, "d"), 18);
            route (state, srcWheel, e (0, "r"), 18);
            route (state, srcMacro + 0, ids::outGain, -5);
            route (state, srcMacro + 1, ids::outGain, -5);
        });

    // a sheet of iron and a bell that has never been in tune
    manager.addFactoryPreset ("Anvil Yard", "Hits", List {
        { s (0, "type"), is (SourceType::spectral) }, { s (0, "route"), is (Route::filter1) }, { s (0, "oct"), -1 }, { s (0, "pos"), 15 }, { s (0, "unison"), 2 }, { s (0, "detune"), 22 }, { s (0, "level"), 78 }, { s (0, "w1t"), is (Warp::stretch) }, { s (0, "w1"), 20 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "route"), is (Route::filter1) }, { s (1, "pos"), 45 }, { s (1, "random"), 0 }, { s (1, "level"), 56 }, { s (1, "w1t"), is (Warp::ringC) }, { s (1, "w1"), 65 },
        { s (2, "type"), is (SourceType::wavetable) }, { s (2, "coarse"), 18.37f }, { s (2, "random"), 0 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 700 }, { f (0, "reso"), 8 }, { f (0, "keys"), 40 },
        { f (1, "on"), 1 }, { f (1, "from"), 1 }, { f (1, "type"), is (FilterType::combMinus) }, { f (1, "cutoff"), 311 }, { f (1, "reso"), 72 }, { f (1, "keys"), 100 }, { f (1, "mix"), 0 },
        { e (0, "a"), 0 }, { e (0, "d"), 900 }, { e (0, "s"), 0 }, { e (0, "r"), 850 }, { e (0, "dc"), -65 }, { e (0, "rc"), -65 }, { e (1, "a"), 0 }, { e (1, "d"), 420 }, { e (1, "s"), 0 }, { e (1, "r"), 420 },
        { ids::macro (0), 40 }, { ids::macro (1), 50 }, { ids::macro (2), 30 }, { ids::macro (3), 40 }, { ids::macro (4), 10 }, { ids::macro (5), 30 },
        { ids::fx (Fx::drive, "on"), 1 }, { ids::fx (Fx::drive, "type"), is (DriveType::fold) }, { ids::fx (Fx::drive, "amount"), 0 },
        { ids::fx (Fx::reverb, "on"), 1 }, { ids::fx (Fx::reverb, "type"), 2 }, { ids::fx (Fx::reverb, "decay"), 2.2f }, { ids::fx (Fx::reverb, "mix"), 0 },
        { ids::voice ("voices"), 4 }, { ids::voice ("drift"), 10 }, { ids::voice ("vel"), 55 }, { ids::outGain, -1.2f } },
        [] (State& state)
        {
            content (state, 0, nullptr, "Iron Sheet", nullptr);
            content (state, 1, "Iron Bell", nullptr, nullptr);
            content (state, 2, "Basic Shapes", nullptr, nullptr);
            macros (state, { "Warp", "Open", "Pipe", "Length", "Rust", "Space" });
            route (state, srcMacro + 0, s (0, "w1"), 70);
            route (state, srcMacro + 0, s (2, "coarse"), 8);
            route (state, srcMacro + 1, f (0, "cutoff"), 34);
            route (state, srcMacro + 2, f (1, "mix"), 90);
            route (state, srcMacro + 3, e (0, "d"), 24);
            route (state, srcMacro + 3, e (0, "r"), 24);
            route (state, srcMacro + 4, ids::fx (Fx::drive, "amount"), 90);
            route (state, srcMacro + 5, ids::fx (Fx::reverb, "mix"), 60);
            for (int i = 0; i < 2; ++i) tuned (state, i, 60);
            route (state, srcEnv + 1, f (0, "cutoff"), 20);
            route (state, srcEnv + 1, s (1, "pos"), 35);
            route (state, srcVelocity, f (0, "cutoff"), 14);
            route (state, srcWheel, s (0, "w1"), 35);
        });

    // hold it: noise and a siren of saws climb for two seconds, shaking faster and faster; let go, and the room keeps the rest
    manager.addFactoryPreset ("Steam Lift", "Hits", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "route"), is (Route::filter1) }, { s (0, "oct"), -2 }, { s (0, "level"), 84 }, { s (0, "pos"), 100 }, { s (0, "unison"), 7 }, { s (0, "detune"), 80 }, { s (0, "keys"), 0 }, { s (0, "random"), 100 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "route"), is (Route::filter2) }, { s (1, "oct"), -1 }, { s (1, "pos"), 66.7f }, { s (1, "unison"), 7 }, { s (1, "detune"), 45 }, { s (1, "blend"), 85 }, { s (1, "level"), 20 },
        { f (0, "type"), is (FilterType::band12) }, { f (0, "cutoff"), 420 }, { f (0, "reso"), 15 }, { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low24) }, { f (1, "cutoff"), 420 }, { f (1, "reso"), 20 },
        { e (0, "a"), 60 }, { e (0, "d"), 400 }, { e (0, "s"), 100 }, { e (0, "r"), 850 },
        { l (0, "shape"), is (LfoShape::ramp) }, { l (0, "mode"), is (LfoMode::envelope) }, { l (0, "sync"), 0 }, { l (0, "rate"), 0.5f },
        { l (1, "shape"), is (LfoShape::triangle) }, { l (1, "sync"), 0 }, { l (1, "rate"), 3 }, { l (1, "stereo"), 50 },
        { ids::macro (0), 50 }, { ids::macro (1), 45 }, { ids::macro (2), 45 }, { ids::macro (3), 20 }, { ids::macro (4), 40 },
        { ids::fx (Fx::drive, "on"), 1 }, { ids::fx (Fx::drive, "type"), is (DriveType::soft) }, { ids::fx (Fx::drive, "amount"), 5 },
        { ids::fx (Fx::reverb, "on"), 1 }, { ids::fx (Fx::reverb, "decay"), 3 }, { ids::fx (Fx::reverb, "mix"), 0 },
        { ids::fx (Fx::width, "on"), 1 }, { ids::fx (Fx::width, "width"), 120 }, { ids::fx (Fx::width, "mono"), 160 },
        { ids::voice ("voices"), 3 }, { ids::voice ("drift"), 10 }, { ids::outGain, -4.5f }, { ids::voice ("vel"), 40 } },
        [] (State& state)
        {
            content (state, 0, "Sand Grain", nullptr, nullptr);
            content (state, 1, "Basic Shapes", nullptr, nullptr);
            macros (state, { "Speed", "Whistle", "Siren", "Grit", "Space" });
            route (state, srcMacro + 0, l (0, "rate"), 20, true);
            route (state, srcMacro + 1, f (0, "reso"), 75);
            route (state, srcMacro + 2, s (1, "level"), 70);
            route (state, srcMacro + 3, ids::fx (Fx::drive, "amount"), 75);
            route (state, srcMacro + 4, ids::fx (Fx::reverb, "mix"), 60);
            route (state, srcLfo + 0, f (0, "cutoff"), 45);
            route (state, srcLfo + 0, f (1, "cutoff"), 45);
            route (state, srcLfo + 0, s (1, "coarse"), 25);
            route (state, srcLfo + 0, l (1, "rate"), 25);
            route (state, srcLfo + 0, ids::outGain, -10);
            route (state, srcLfo + 1, s (0, "level"), -25);
            route (state, srcLfo + 1, s (1, "level"), -20);
            route (state, srcVelocity, f (0, "cutoff"), 8);
            route (state, srcWheel, f (0, "reso"), 45);
        });

    // the ground goes: a sine that sinks for a second and a half and takes the dust with it
    manager.addFactoryPreset ("Falling Floor", "Hits", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "route"), is (Route::direct) }, { s (0, "oct"), -3 }, { s (0, "pos"), 4 }, { s (0, "random"), 0 }, { s (0, "level"), 90 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::sample) }, { s (1, "route"), is (Route::filter1) }, { s (1, "oct"), -2 }, { s (1, "root"), 36 }, { s (1, "pos"), 12 }, { s (1, "level"), 0 },
        { f (0, "type"), is (FilterType::low24) }, { f (0, "cutoff"), 260 }, { f (0, "reso"), 15 },
        { e (0, "a"), 1 }, { e (0, "h"), 40 }, { e (0, "d"), 1100 }, { e (0, "s"), 0 }, { e (0, "r"), 950 }, { e (0, "dc"), -20 }, { e (0, "rc"), -20 },
        { e (1, "a"), 0 }, { e (1, "d"), 900 }, { e (1, "s"), 0 }, { e (1, "r"), 850 }, { e (1, "dc"), -30 }, { e (1, "rc"), -30 },
        { ids::macro (0), 40 }, { ids::macro (1), 40 }, { ids::macro (2), 35 }, { ids::macro (3), 40 }, { ids::macro (4), 20 },
        { ids::fx (Fx::drive, "on"), 1 }, { ids::fx (Fx::drive, "type"), is (DriveType::tape) }, { ids::fx (Fx::drive, "amount"), 10 },
        { ids::fx (Fx::reverb, "on"), 1 }, { ids::fx (Fx::reverb, "decay"), 2.8f }, { ids::fx (Fx::reverb, "tone"), -30 }, { ids::fx (Fx::reverb, "mix"), 0 },
        { ids::fx (Fx::width, "on"), 1 }, { ids::fx (Fx::width, "width"), 100 }, { ids::fx (Fx::width, "mono"), 160 },
        { ids::voice ("mode"), 1 }, { ids::voice ("drift"), 0 }, { ids::voice ("vel"), 40 } },
        [] (State& state)
        {
            content (state, 0, "Leaning Sine", nullptr, nullptr);
            content (state, 1, nullptr, nullptr, "Deep Current");
            macros (state, { "Fall", "Grit", "Rumble", "Length", "Space" });
            route (state, srcMacro + 0, e (1, "d"), 20);
            route (state, srcMacro + 0, e (1, "r"), 20);
            route (state, srcMacro + 1, ids::fx (Fx::drive, "amount"), 80);
            route (state, srcMacro + 1, s (0, "pos"), 20);
            route (state, srcMacro + 2, s (1, "level"), 90);
            route (state, srcMacro + 3, e (0, "d"), 18);
            route (state, srcMacro + 3, e (0, "h"), 35);
            route (state, srcMacro + 3, e (0, "r"), 18);
            route (state, srcMacro + 4, ids::fx (Fx::reverb, "mix"), 60);
            tuned (state, 0, 35);
            tuned (state, 1, 35);
            route (state, srcEnv + 1, s (0, "coarse"), 32);
            route (state, srcEnv + 1, f (0, "cutoff"), 30);
            route (state, srcVelocity, s (0, "pos"), 6);
            route (state, srcWheel, s (1, "level"), 50);
        });

    // everything at once and a cathedral behind it
    manager.addFactoryPreset ("Broken Wall", "Hits", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "route"), is (Route::direct) }, { s (0, "oct"), -2 }, { s (0, "coarse"), -9 }, { s (0, "random"), 0 }, { s (0, "level"), 30 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "route"), is (Route::filter1) }, { s (1, "oct"), 2 }, { s (1, "unison"), 2 }, { s (1, "blend"), 100 }, { s (1, "level"), 80 }, { s (1, "w1t"), is (Warp::fmB) }, { s (1, "w1"), 100 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::granular) }, { s (2, "route"), is (Route::filter2) }, { s (2, "pos"), 45 }, { s (2, "grains"), 8 }, { s (2, "size"), 60 }, { s (2, "spray"), 85 }, { s (2, "level"), 10 },
        { s (3, "on"), 1 }, { s (3, "type"), is (SourceType::sample) }, { s (3, "route"), is (Route::filter1) }, { s (3, "oct"), -1 }, { s (3, "root"), 36 }, { s (3, "pos"), 10 }, { s (3, "level"), 70 },
        { f (0, "type"), is (FilterType::low24) }, { f (0, "cutoff"), 90 }, { f (0, "reso"), 12 }, { f (0, "drive"), 30 }, { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::high12) }, { f (1, "cutoff"), 900 },
        { e (0, "a"), 0 }, { e (0, "h"), 60 }, { e (0, "d"), 1200 }, { e (0, "s"), 0 }, { e (0, "r"), 1100 }, { e (1, "a"), 0 }, { e (1, "d"), 700 }, { e (1, "s"), 0 }, { e (1, "r"), 700 }, { e (1, "dc"), -65 }, { e (1, "rc"), -65 },
        { e (2, "a"), 0 }, { e (2, "d"), 130 }, { e (2, "s"), 0 }, { e (2, "r"), 130 },
        { ids::macro (0), 55 }, { ids::macro (1), 40 }, { ids::macro (2), 50 }, { ids::macro (3), 30 }, { ids::macro (4), 40 }, { ids::macro (5), 45 },
        { ids::fx (Fx::drive, "on"), 1 }, { ids::fx (Fx::drive, "type"), is (DriveType::diode) }, { ids::fx (Fx::drive, "amount"), 8 },
        { ids::fx (Fx::reverb, "on"), 1 }, { ids::fx (Fx::reverb, "type"), 4 }, { ids::fx (Fx::reverb, "decay"), 4.5f }, { ids::fx (Fx::reverb, "size"), 80 }, { ids::fx (Fx::reverb, "tone"), -20 }, { ids::fx (Fx::reverb, "mix"), 0 },
        { ids::fx (Fx::width, "on"), 1 }, { ids::fx (Fx::width, "width"), 110 }, { ids::fx (Fx::width, "mono"), 130 },
        { ids::voice ("voices"), 3 }, { ids::voice ("drift"), 10 }, { ids::fx (Fx::comp, "on"), 1 }, { ids::fx (Fx::comp, "amount"), 50 }, { ids::outGain, 1.5f }, { ids::voice ("vel"), 45 }, { ids::fx (Fx::comp, "attack"), 1 } },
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
            route (state, srcMacro + 3, ids::fx (Fx::drive, "amount"), 80);
            route (state, srcMacro + 4, e (0, "d"), 18);
            route (state, srcMacro + 4, e (0, "r"), 18);
            route (state, srcMacro + 5, ids::fx (Fx::reverb, "mix"), 65);
            tuned (state, 0, 30);
            tuned (state, 3, 50);
            route (state, srcEnv + 1, f (0, "cutoff"), 45);
            route (state, srcEnv + 2, s (0, "coarse"), 18);
            route (state, srcVelocity, f (0, "cutoff"), 14);
            route (state, srcWheel, f (0, "cutoff"), 25);
        });
}

} // namespace stsynth::presets
