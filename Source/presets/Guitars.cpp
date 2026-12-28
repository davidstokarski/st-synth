#include "Kit.h"

/*  Layers to play in unison under distorted rhythm guitars. The lowest octave is left to the bass and comes back with a macro; the grain
    is each voice's own (warps, filter drive), so that a fifth stays a fifth. A soft key is a palm mute: darker and shorter, but hardly
    quieter, as an amplifier has it. The compressor and a soft Drive stand last: they round off what sticks out of the first milliseconds
    of a chord, which would cost the guitars more headroom than the layer is worth. */

namespace stsynth::presets
{

void addGuitars (st::PresetManager& manager)
{
    // two stacks of saws, one at each side, and as little as possible between them
    manager.addFactoryPreset ("Brick Curtain", "Guitar Layers", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "pos"), 66.7f }, { s (0, "unison"), 6 }, { s (0, "detune"), 34 }, { s (0, "random"), 30 }, { s (0, "blend"), 100 }, { s (0, "fine"), -3 }, { s (0, "pan"), -100 }, { s (0, "level"), 74 }, { s (0, "w1t"), is (Warp::drive) }, { s (0, "w1"), 0 }, { s (0, "w2t"), is (Warp::sync) }, { s (0, "w2"), 0 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "pos"), 66.7f }, { s (1, "unison"), 6 }, { s (1, "detune"), 37 }, { s (1, "random"), 30 }, { s (1, "phase"), 180 }, { s (1, "blend"), 100 }, { s (1, "fine"), 3 }, { s (1, "pan"), 100 }, { s (1, "level"), 74 }, { s (1, "w1t"), is (Warp::drive) }, { s (1, "w1"), 0 }, { s (1, "w2t"), is (Warp::sync) }, { s (1, "w2"), 0 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::wavetable) }, { s (2, "route"), is (Route::direct) }, { s (2, "oct"), 1 }, { s (2, "pos"), 66.7f }, { s (2, "unison"), 6 }, { s (2, "detune"), 40 }, { s (2, "blend"), 100 }, { s (2, "level"), 0 }, { s (2, "w1t"), is (Warp::lowCut) }, { s (2, "w1"), 98 },
        { ids::sub ("on"), 1 }, { ids::sub ("shape"), is (SubShape::triangle) }, { ids::sub ("oct"), 0 }, { ids::sub ("level"), 0 },
        { f (0, "type"), is (FilterType::ladder) }, { f (0, "cutoff"), 540 }, { f (0, "reso"), 8 }, { f (0, "drive"), 40 }, { f (0, "keys"), 15 },
        { f (1, "on"), 1 }, { f (1, "from"), 1 }, { f (1, "type"), is (FilterType::high24) }, { f (1, "cutoff"), 135 }, { f (1, "reso"), 0 },
        { e (0, "a"), 2.5f }, { e (0, "d"), 50 }, { e (0, "s"), 10 }, { e (0, "r"), 120 }, { e (1, "a"), 0 }, { e (1, "d"), 70 }, { e (1, "s"), 0 }, { e (1, "r"), 40 },
        { ids::macro (0), 0 }, { ids::macro (1), 40 }, { ids::macro (2), 80 }, { ids::macro (3), 60 }, { ids::macro (4), 20 }, { ids::macro (5), 20 },
        { ids::fx (Fx::comp, "on"), 1 }, { ids::fx (Fx::comp, "amount"), 65 }, { ids::fx (Fx::comp, "attack"), 0.3f }, { ids::fx (Fx::comp, "release"), 70 },
        { ids::fx (Fx::drive, "on"), 1 }, { ids::fx (Fx::drive, "type"), is (DriveType::soft) }, { ids::fx (Fx::drive, "amount"), 25 },
        { ids::fx (Fx::eq, "on"), 1 }, { ids::fx (Fx::eq, "lowfreq"), 450 }, { ids::fx (Fx::eq, "lowgain"), -5 }, { ids::fx (Fx::eq, "midfreq"), 1700 }, { ids::fx (Fx::eq, "midq"), 0.6f }, { ids::fx (Fx::eq, "midgain"), 5 },
        { ids::fx (Fx::width, "on"), 1 }, { ids::fx (Fx::width, "width"), 0 }, { ids::fx (Fx::width, "mono"), 130 },
        { ids::voice ("voices"), 6 }, { ids::voice ("drift"), 15 }, { ids::voice ("vel"), 25 }, { ids::outGain, 2.6f } },
        [] (State& state)
        {
            for (int i = 0; i < 3; ++i) content (state, i, "Basic Shapes", nullptr, nullptr);
            Patch::writeFxOrder (state, { (int) Fx::chorus, (int) Fx::phaser, (int) Fx::delay, (int) Fx::reverb, (int) Fx::eq, (int) Fx::width, (int) Fx::comp, (int) Fx::drive });
            macros (state, { "Weight", "Bite", "Width", "Tight", "Grit", "Air" });
            route (state, srcMacro + 0, ids::sub ("level"), 80);
            route (state, srcMacro + 0, f (1, "cutoff"), -8);
            route (state, srcMacro + 1, f (0, "cutoff"), 26);
            route (state, srcMacro + 2, ids::fx (Fx::width, "width"), 100);
            route (state, srcMacro + 3, e (0, "r"), -14);
            route (state, srcMacro + 3, e (0, "s"), -30);
            route (state, srcMacro + 3, e (0, "d"), -6);
            route (state, srcMacro + 4, s (0, "w1"), 70);
            route (state, srcMacro + 4, s (1, "w1"), 70);
            route (state, srcMacro + 4, s (0, "w2"), 40);
            route (state, srcMacro + 4, s (1, "w2"), 40);
            route (state, srcMacro + 4, f (0, "drive"), 45);
            route (state, srcMacro + 4, f (0, "cutoff"), 8);
            route (state, srcMacro + 5, s (2, "level"), 80);
            route (state, srcEnv + 1, f (0, "cutoff"), 8);
            route (state, srcVelocity, f (0, "cutoff"), 21);
            route (state, srcVelocity, e (0, "s"), 88);
            route (state, srcVelocity, e (0, "d"), 16);
            route (state, srcWheel, f (0, "cutoff"), 10);
        });

    // a synced saw and a bent one, mouth half open: teeth for the notes, nothing below them
    manager.addFactoryPreset ("Gravel Throat", "Guitar Layers", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "oct"), 1 }, { s (0, "pos"), 66.7f }, { s (0, "random"), 0 }, { s (0, "pan"), -15 }, { s (0, "level"), 70 }, { s (0, "w1t"), is (Warp::sync) }, { s (0, "w1"), 45 }, { s (0, "w2t"), is (Warp::drive) }, { s (0, "w2"), 10 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "pos"), 45 }, { s (1, "fine"), 4 }, { s (1, "random"), 0 }, { s (1, "pan"), 15 }, { s (1, "level"), 66 }, { s (1, "w1t"), is (Warp::fmSub) }, { s (1, "w1"), 18 }, { s (1, "w2t"), is (Warp::squeeze) }, { s (1, "w2"), 0 },
        { ids::sub ("oct"), 0 },
        { f (0, "type"), is (FilterType::ladder) }, { f (0, "cutoff"), 620 }, { f (0, "reso"), 30 }, { f (0, "drive"), 30 }, { f (0, "keys"), 10 },
        { f (1, "on"), 1 }, { f (1, "from"), 1 }, { f (1, "type"), is (FilterType::high24) }, { f (1, "cutoff"), 850 }, { f (1, "reso"), 5 },
        { e (0, "a"), 1 }, { e (0, "d"), 50 }, { e (0, "s"), 10 }, { e (0, "r"), 110 }, { e (1, "a"), 0 }, { e (1, "d"), 90 }, { e (1, "s"), 0 }, { e (1, "r"), 40 },
        { ids::macro (0), 25 }, { ids::macro (1), 40 }, { ids::macro (2), 30 }, { ids::macro (3), 60 }, { ids::macro (4), 0 }, { ids::macro (5), 20 },
        { ids::fx (Fx::comp, "on"), 1 }, { ids::fx (Fx::comp, "amount"), 60 }, { ids::fx (Fx::comp, "attack"), 0.6f }, { ids::fx (Fx::comp, "release"), 70 },
        { ids::fx (Fx::drive, "on"), 1 }, { ids::fx (Fx::drive, "type"), is (DriveType::soft) }, { ids::fx (Fx::drive, "amount"), 20 },
        { ids::fx (Fx::eq, "on"), 1 }, { ids::fx (Fx::eq, "midfreq"), 2100 }, { ids::fx (Fx::eq, "midq"), 0.8f }, { ids::fx (Fx::eq, "midgain"), 4 }, { ids::fx (Fx::eq, "highfreq"), 4200 }, { ids::fx (Fx::eq, "highgain"), -10 },
        { ids::voice ("voices"), 6 }, { ids::voice ("drift"), 4 }, { ids::voice ("vel"), 25 }, { ids::outGain, -0.6f } },
        [] (State& state)
        {
            content (state, 0, "Basic Shapes", nullptr, nullptr);
            content (state, 1, "Low Growl", nullptr, nullptr);
            Patch::writeFxOrder (state, { (int) Fx::chorus, (int) Fx::phaser, (int) Fx::delay, (int) Fx::reverb, (int) Fx::eq, (int) Fx::width, (int) Fx::comp, (int) Fx::drive });
            macros (state, { "Growl", "Bite", "Grit", "Tight", "Weight", "Width" });
            route (state, srcMacro + 0, s (1, "w1"), 45);
            route (state, srcMacro + 0, s (1, "pos"), 40);
            route (state, srcMacro + 1, f (0, "cutoff"), 24);
            route (state, srcMacro + 1, s (0, "w1"), 30);
            route (state, srcMacro + 2, f (0, "drive"), 60);
            route (state, srcMacro + 2, s (0, "w2"), 60);
            route (state, srcMacro + 2, s (1, "w2"), 55);
            route (state, srcMacro + 2, f (0, "cutoff"), 10);
            route (state, srcMacro + 2, ids::fx (Fx::drive, "amount"), 15);
            route (state, srcMacro + 3, e (0, "r"), -14);
            route (state, srcMacro + 3, e (0, "s"), -30);
            route (state, srcMacro + 3, e (0, "d"), -6);
            route (state, srcMacro + 4, f (1, "cutoff"), -34);
            route (state, srcMacro + 5, s (0, "pan"), -42);
            route (state, srcMacro + 5, s (1, "pan"), 42);
            route (state, srcEnv + 1, s (0, "w1"), 18);
            route (state, srcEnv + 1, f (0, "cutoff"), 8);
            route (state, srcVelocity, f (0, "cutoff"), 17);
            route (state, srcVelocity, e (0, "s"), 88);
            route (state, srcVelocity, e (0, "d"), 16);
            route (state, srcWheel, s (1, "w1"), 25);
            route (state, srcWheel, f (0, "cutoff"), 10);
        });

    // the wood of a cabinet much larger than the one that is there; its knock (D) has a pitch of its own, whatever the note
    manager.addFactoryPreset ("Cargo Hold", "Guitar Layers", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "pos"), 100 }, { s (0, "random"), 0 }, { s (0, "level"), 70 }, { s (0, "w1t"), is (Warp::drive) }, { s (0, "w1"), 4 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "oct"), 1 }, { s (1, "pos"), 48 }, { s (1, "random"), 0 }, { s (1, "level"), 40 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::wavetable) }, { s (2, "pos"), 66.7f }, { s (2, "unison"), 4 }, { s (2, "detune"), 34 }, { s (2, "blend"), 100 }, { s (2, "level"), 40 }, { s (2, "w1t"), is (Warp::lowCut) }, { s (2, "w1"), 42 },
        { s (3, "on"), 1 }, { s (3, "type"), is (SourceType::wavetable) }, { s (3, "route"), is (Route::filter2) }, { s (3, "keys"), 0 }, { s (3, "root"), 45 }, { s (3, "random"), 0 }, { s (3, "level"), 0 },
        { ids::sub ("on"), 1 }, { ids::sub ("oct"), 0 }, { ids::sub ("level"), 0 },
        { f (0, "type"), is (FilterType::ladder) }, { f (0, "cutoff"), 225 }, { f (0, "reso"), 25 }, { f (0, "drive"), 20 }, { f (0, "keys"), 20 },
        { f (1, "on"), 1 }, { f (1, "from"), 1 }, { f (1, "type"), is (FilterType::high24) }, { f (1, "cutoff"), 108 }, { f (1, "reso"), 5 },
        { e (0, "a"), 2 }, { e (0, "d"), 60 }, { e (0, "s"), 10 }, { e (0, "r"), 120 }, { e (1, "a"), 0 }, { e (1, "d"), 5 }, { e (1, "s"), 0 }, { e (1, "r"), 40 },
        { ids::macro (0), 45 }, { ids::macro (1), 25 }, { ids::macro (2), 40 }, { ids::macro (3), 60 }, { ids::macro (4), 0 }, { ids::macro (5), 30 },
        { ids::fx (Fx::comp, "on"), 1 }, { ids::fx (Fx::comp, "amount"), 50 }, { ids::fx (Fx::comp, "attack"), 0.8f }, { ids::fx (Fx::comp, "release"), 90 },
        { ids::fx (Fx::drive, "on"), 1 }, { ids::fx (Fx::drive, "type"), is (DriveType::soft) }, { ids::fx (Fx::drive, "amount"), 16 },
        { ids::fx (Fx::eq, "on"), 1 }, { ids::fx (Fx::eq, "midfreq"), 500 }, { ids::fx (Fx::eq, "midq"), 1.4f }, { ids::fx (Fx::eq, "midgain"), -7 },
        { ids::fx (Fx::width, "on"), 1 }, { ids::fx (Fx::width, "width"), 100 }, { ids::fx (Fx::width, "mono"), 150 },
        { ids::voice ("voices"), 6 }, { ids::voice ("drift"), 4 }, { ids::voice ("vel"), 15 } },
        [] (State& state)
        {
            for (int i = 0; i < 4; ++i) content (state, i, "Basic Shapes", nullptr, nullptr);
            Patch::writeFxOrder (state, { (int) Fx::chorus, (int) Fx::phaser, (int) Fx::delay, (int) Fx::reverb, (int) Fx::eq, (int) Fx::width, (int) Fx::comp, (int) Fx::drive });
            macros (state, { "Body", "Grit", "Thump", "Tight", "Weight", "Width" });
            route (state, srcMacro + 0, s (1, "level"), 65);
            route (state, srcMacro + 1, f (0, "drive"), 60);
            route (state, srcMacro + 1, f (0, "cutoff"), 18);
            route (state, srcMacro + 3, e (0, "r"), -14);
            route (state, srcMacro + 3, e (0, "s"), -30);
            route (state, srcMacro + 3, e (0, "d"), -6);
            route (state, srcMacro + 4, ids::sub ("level"), 85);
            route (state, srcMacro + 5, s (2, "level"), 45);
            route (state, srcEnv + 1, s (3, "coarse"), 11);
            route (state, srcMacro + 2, e (1, "d"), 17);
            route (state, srcMacro + 2, ids::fx (Fx::comp, "attack"), 12);
            route (state, srcEnv + 1, s (3, "level"), 100);
            route (state, srcVelocity, f (0, "cutoff"), 16);
            route (state, srcVelocity, e (0, "s"), 88);
            route (state, srcVelocity, e (0, "d"), 16);
            route (state, srcWheel, f (0, "cutoff"), 18);
        });
}

} // namespace stsynth::presets
