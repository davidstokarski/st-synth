#include "Kit.h"

/*  Layers to play in unison under distorted rhythm guitars. The lowest octave is left to the bass and comes back with a macro; the grain
    is each voice's own (warps, filter drive), so that a fifth stays a fifth. A soft key is a palm mute: darker and shorter, but hardly
    quieter, as an amplifier has it. The compressor and behind it the Drive round off what sticks out of the first milliseconds of a
    chord, which would cost the guitars more headroom than the layer is worth. */

namespace stsynth::presets
{

void addGuitars (st::PresetManager& manager)
{
    // two stacks of saws that breathe against each other, one at each side, and as little as possible between them
    manager.addFactoryPreset ("Brick Curtain", "Guitar Layers", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "pos"), 66.7f }, { s (0, "unison"), 6 }, { s (0, "detune"), 32 }, { s (0, "random"), 60 }, { s (0, "blend"), 70 }, { s (0, "fine"), -4 }, { s (0, "pan"), -84 }, { s (0, "level"), 76 }, { s (0, "w1t"), is (Warp::drive) }, { s (0, "w1"), 6 }, { s (0, "w2t"), is (Warp::sync) }, { s (0, "w2"), 0 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "pos"), 66.7f }, { s (1, "unison"), 6 }, { s (1, "detune"), 36 }, { s (1, "random"), 60 }, { s (1, "phase"), 90 }, { s (1, "blend"), 70 }, { s (1, "fine"), 4 }, { s (1, "pan"), 84 }, { s (1, "level"), 76 }, { s (1, "w1t"), is (Warp::drive) }, { s (1, "w1"), 6 }, { s (1, "w2t"), is (Warp::sync) }, { s (1, "w2"), 0 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::wavetable) }, { s (2, "route"), is (Route::direct) }, { s (2, "oct"), 1 }, { s (2, "pos"), 58 }, { s (2, "unison"), 6 }, { s (2, "detune"), 40 }, { s (2, "blend"), 100 }, { s (2, "level"), 0 }, { s (2, "w1t"), is (Warp::lowCut) }, { s (2, "w1"), 96 },
        { ids::sub ("on"), 1 }, { ids::sub ("shape"), is (SubShape::triangle) }, { ids::sub ("oct"), 0 }, { ids::sub ("level"), 0 },
        { f (0, "type"), is (FilterType::ladder) }, { f (0, "cutoff"), 560 }, { f (0, "reso"), 10 }, { f (0, "drive"), 42 }, { f (0, "keys"), 15 },
        { f (1, "on"), 1 }, { f (1, "from"), 1 }, { f (1, "type"), is (FilterType::high24) }, { f (1, "cutoff"), 128 }, { f (1, "reso"), 5 },
        { e (0, "a"), 2.5f }, { e (0, "d"), 50 }, { e (0, "s"), 10 }, { e (0, "r"), 120 }, { e (1, "a"), 0 }, { e (1, "d"), 70 }, { e (1, "s"), 0 }, { e (1, "r"), 40 },
        { l (0, "shape"), is (LfoShape::sine) }, { l (0, "sync"), 0 }, { l (0, "rate"), 0.17f }, { l (0, "mode"), is (LfoMode::free) }, { l (0, "voice"), 0 }, { l (0, "stereo"), 50 },
        { ids::macro (0), 0 }, { ids::macro (1), 44 }, { ids::macro (2), 80 }, { ids::macro (3), 60 }, { ids::macro (4), 25 }, { ids::macro (5), 20 },
        { ids::fx (Fx::comp, "on"), 1 }, { ids::fx (Fx::comp, "amount"), 60 }, { ids::fx (Fx::comp, "attack"), 0.4f }, { ids::fx (Fx::comp, "release"), 80 },
        { ids::fx (Fx::drive, "on"), 1 }, { ids::fx (Fx::drive, "type"), is (DriveType::soft) }, { ids::fx (Fx::drive, "amount"), 35 },
        { ids::fx (Fx::eq, "on"), 1 }, { ids::fx (Fx::eq, "lowfreq"), 260 }, { ids::fx (Fx::eq, "lowgain"), 0 }, { ids::fx (Fx::eq, "midfreq"), 1300 }, { ids::fx (Fx::eq, "midq"), 0.6f }, { ids::fx (Fx::eq, "midgain"), 3 }, { ids::fx (Fx::eq, "highfreq"), 6000 }, { ids::fx (Fx::eq, "highgain"), -4 },
        { ids::fx (Fx::width, "on"), 1 }, { ids::fx (Fx::width, "width"), 0 }, { ids::fx (Fx::width, "mono"), 220 },
        { ids::voice ("voices"), 6 }, { ids::voice ("drift"), 20 }, { ids::voice ("vel"), 25 }, { ids::outGain, 2.2f }, { ids::voice ("warmth"), 40 } },
        [] (State& state)
        {
            for (int i = 0; i < 3; ++i) content (state, i, "Basic Shapes", nullptr, nullptr);
            Patch::writeFxOrder (state, { (int) Fx::chorus, (int) Fx::phaser, (int) Fx::delay, (int) Fx::reverb, (int) Fx::eq, (int) Fx::width, (int) Fx::comp, (int) Fx::drive });
            macros (state, { "Weight", "Bite", "Width", "Tight", "Grit", "Air" });
            route (state, srcMacro + 0, ids::sub ("level"), 80);
            route (state, srcMacro + 0, f (1, "cutoff"), -8);
            route (state, srcMacro + 1, f (0, "cutoff"), 26);
            route (state, srcMacro + 2, ids::fx (Fx::width, "width"), 58);
            route (state, srcMacro + 3, e (0, "r"), -20);
            route (state, srcMacro + 3, e (0, "s"), -34);
            route (state, srcMacro + 3, e (0, "d"), -9);
            for (int i = 0; i < 2; ++i)
            {
                route (state, srcMacro + 4, s (i, "w1"), 70);
                route (state, srcMacro + 4, s (i, "w2"), 36);
            }
            route (state, srcMacro + 4, f (0, "drive"), 45);
            route (state, srcMacro + 4, f (0, "cutoff"), 8);
            route (state, srcMacro + 5, s (2, "level"), 80);
            route (state, srcEnv + 1, f (0, "cutoff"), 9);
            route (state, srcLfo + 0, f (0, "cutoff"), 7, true);
            route (state, srcVelocity, f (0, "cutoff"), 21);
            route (state, srcVelocity, e (0, "s"), 88);
            route (state, srcVelocity, e (0, "d"), 16);
            route (state, srcWheel, f (0, "cutoff"), 10);
            route (state, srcWheel, f (0, "reso"), 25);
        });

    // a torn saw on one side, on the other a voice whose cords rattle thirty times a second, never evenly
    manager.addFactoryPreset ("Gravel Throat", "Guitar Layers", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "pos"), 66.7f }, { s (0, "unison"), 2 }, { s (0, "detune"), 20 }, { s (0, "blend"), 100 }, { s (0, "random"), 40 }, { s (0, "pan"), -40 }, { s (0, "level"), 72 }, { s (0, "w1t"), is (Warp::sync) }, { s (0, "w1"), 30 }, { s (0, "w2t"), is (Warp::drive) }, { s (0, "w2"), 10 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "pos"), 38 }, { s (1, "unison"), 2 }, { s (1, "detune"), 24 }, { s (1, "blend"), 100 }, { s (1, "fine"), 5 }, { s (1, "random"), 40 }, { s (1, "pan"), 40 }, { s (1, "level"), 68 }, { s (1, "w1t"), is (Warp::fmSub) }, { s (1, "w1"), 14 }, { s (1, "w2t"), is (Warp::squeeze) }, { s (1, "w2"), 0 },
        { ids::sub ("oct"), 0 },
        { f (0, "type"), is (FilterType::ladder) }, { f (0, "cutoff"), 560 }, { f (0, "reso"), 32 }, { f (0, "drive"), 34 }, { f (0, "keys"), 10 },
        { f (1, "on"), 1 }, { f (1, "from"), 1 }, { f (1, "type"), is (FilterType::high24) }, { f (1, "cutoff"), 260 }, { f (1, "reso"), 14 },
        { e (0, "a"), 1 }, { e (0, "d"), 50 }, { e (0, "s"), 10 }, { e (0, "r"), 110 }, { e (1, "a"), 0 }, { e (1, "d"), 90 }, { e (1, "s"), 0 }, { e (1, "r"), 40 },
        { l (0, "shape"), is (LfoShape::steps) }, { l (0, "sync"), 0 }, { l (0, "rate"), 4.1f }, { l (0, "smooth"), 12 },
        { l (1, "shape"), is (LfoShape::drift) }, { l (1, "sync"), 0 }, { l (1, "rate"), 0.4f }, { l (1, "stereo"), 30 },
        { ids::macro (0), 30 }, { ids::macro (1), 55 }, { ids::macro (2), 36 }, { ids::macro (3), 60 }, { ids::macro (4), 0 }, { ids::macro (5), 50 },
        { ids::fx (Fx::comp, "on"), 1 }, { ids::fx (Fx::comp, "amount"), 60 }, { ids::fx (Fx::comp, "attack"), 0.6f }, { ids::fx (Fx::comp, "release"), 80 },
        { ids::fx (Fx::drive, "on"), 1 }, { ids::fx (Fx::drive, "type"), is (DriveType::diode) }, { ids::fx (Fx::drive, "amount"), 30 },
        { ids::fx (Fx::eq, "on"), 1 }, { ids::fx (Fx::eq, "midfreq"), 700 }, { ids::fx (Fx::eq, "midq"), 0.8f }, { ids::fx (Fx::eq, "midgain"), 3 }, { ids::fx (Fx::eq, "highfreq"), 5000 }, { ids::fx (Fx::eq, "highgain"), -5 },
        { ids::fx (Fx::width, "on"), 1 }, { ids::fx (Fx::width, "width"), 45 }, { ids::fx (Fx::width, "mono"), 240 },
        { ids::voice ("voices"), 6 }, { ids::voice ("drift"), 14 }, { ids::voice ("vel"), 25 }, { ids::outGain, 0.3f }, { ids::voice ("warmth"), 40 } },
        [] (State& state)
        {
            content (state, 0, "Basic Shapes", nullptr, nullptr);
            content (state, 1, "Low Growl", nullptr, nullptr);
            Patch::writeFxOrder (state, { (int) Fx::chorus, (int) Fx::phaser, (int) Fx::delay, (int) Fx::reverb, (int) Fx::eq, (int) Fx::comp, (int) Fx::drive, (int) Fx::width });
            macros (state, { "Growl", "Bite", "Grit", "Tight", "Weight", "Width" });
            route (state, srcMacro + 0, s (1, "w1"), 45);
            route (state, srcMacro + 0, s (1, "pos"), 40);
            route (state, srcMacro + 1, f (0, "cutoff"), 26);
            route (state, srcMacro + 1, s (0, "w1"), 30);
            route (state, srcMacro + 2, f (0, "drive"), 60);
            route (state, srcMacro + 2, s (0, "w2"), 60);
            route (state, srcMacro + 2, s (1, "w2"), 55);
            route (state, srcMacro + 2, f (0, "cutoff"), 10);
            route (state, srcMacro + 2, ids::fx (Fx::drive, "amount"), 25);
            route (state, srcMacro + 3, e (0, "r"), -20);
            route (state, srcMacro + 3, e (0, "s"), -34);
            route (state, srcMacro + 3, e (0, "d"), -9);
            route (state, srcMacro + 4, f (1, "cutoff"), -18);
            route (state, srcMacro + 5, s (0, "pan"), -25);
            route (state, srcMacro + 5, s (1, "pan"), 25);
            route (state, srcMacro + 5, s (1, "detune"), 40);
            route (state, srcMacro + 5, ids::fx (Fx::width, "width"), 33);
            route (state, srcMacro + 5, s (0, "detune"), 25);
            route (state, srcEnv + 1, s (0, "w1"), 18);
            route (state, srcEnv + 1, f (0, "cutoff"), 8);
            route (state, srcLfo + 0, s (1, "w1"), 24, true);
            route (state, srcLfo + 0, s (1, "level"), 16, true);
            route (state, srcLfo + 1, s (1, "pos"), 24, true);
            route (state, srcLfo + 1, f (0, "cutoff"), 5, true);
            route (state, srcVelocity, f (0, "cutoff"), 17);
            route (state, srcVelocity, e (0, "s"), 88);
            route (state, srcVelocity, e (0, "d"), 16);
            route (state, srcWheel, s (1, "w1"), 25);
            route (state, srcWheel, f (0, "cutoff"), 10);
        });

    // the wood of a cabinet as large as a ship's hold; its knock (D) has a pitch of its own, whatever the note
    manager.addFactoryPreset ("Cargo Hold", "Guitar Layers", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "pos"), 92 }, { s (0, "random"), 0 }, { s (0, "level"), 50 }, { s (0, "w1t"), is (Warp::drive) }, { s (0, "w1"), 6 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "oct"), 1 }, { s (1, "pos"), 50 }, { s (1, "unison"), 2 }, { s (1, "detune"), 18 }, { s (1, "blend"), 100 }, { s (1, "random"), 60 }, { s (1, "level"), 44 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::wavetable) }, { s (2, "pos"), 66.7f }, { s (2, "unison"), 4 }, { s (2, "detune"), 34 }, { s (2, "blend"), 100 }, { s (2, "level"), 64 }, { s (2, "w1t"), is (Warp::lowCut) }, { s (2, "w1"), 38 },
        { s (3, "on"), 1 }, { s (3, "type"), is (SourceType::wavetable) }, { s (3, "route"), is (Route::filter2) }, { s (3, "keys"), 0 }, { s (3, "root"), 45 }, { s (3, "random"), 0 }, { s (3, "level"), 0 },
        { ids::sub ("on"), 1 }, { ids::sub ("oct"), 0 }, { ids::sub ("level"), 0 },
        { f (0, "type"), is (FilterType::ladder) }, { f (0, "cutoff"), 640 }, { f (0, "reso"), 24 }, { f (0, "drive"), 26 }, { f (0, "keys"), 20 },
        { f (1, "on"), 1 }, { f (1, "from"), 1 }, { f (1, "type"), is (FilterType::high24) }, { f (1, "cutoff"), 112 }, { f (1, "reso"), 12 },
        { e (0, "a"), 2 }, { e (0, "d"), 60 }, { e (0, "s"), 10 }, { e (0, "r"), 120 }, { e (2, "a"), 0 }, { e (2, "d"), 85 }, { e (2, "s"), 0 }, { e (2, "r"), 40 }, { e (1, "a"), 0 }, { e (1, "d"), 5 }, { e (1, "s"), 0 }, { e (1, "r"), 40 },
        { l (0, "shape"), is (LfoShape::drift) }, { l (0, "sync"), 0 }, { l (0, "rate"), 0.7f }, { l (0, "mode"), is (LfoMode::free) }, { l (0, "voice"), 0 }, { l (0, "stereo"), 40 },
        { ids::macro (0), 45 }, { ids::macro (1), 44 }, { ids::macro (2), 45 }, { ids::macro (3), 60 }, { ids::macro (4), 0 }, { ids::macro (5), 55 }, { ids::macro (6), 35 },
        { ids::fx (Fx::comp, "on"), 1 }, { ids::fx (Fx::comp, "amount"), 50 }, { ids::fx (Fx::comp, "attack"), 0.8f }, { ids::fx (Fx::comp, "release"), 90 },
        { ids::fx (Fx::drive, "on"), 1 }, { ids::fx (Fx::drive, "type"), is (DriveType::transformer) }, { ids::fx (Fx::drive, "amount"), 28 },
        { ids::fx (Fx::reverb, "on"), 1 }, { ids::fx (Fx::reverb, "type"), is (ReverbType::ambience) }, { ids::fx (Fx::reverb, "decay"), 0.55f }, { ids::fx (Fx::reverb, "size"), 70 }, { ids::fx (Fx::reverb, "predelay"), 6 }, { ids::fx (Fx::reverb, "tone"), -10 }, { ids::fx (Fx::reverb, "mix"), 0 }, { ids::fx (Fx::reverb, "duck"), 25 },
        { ids::fx (Fx::eq, "on"), 1 }, { ids::fx (Fx::eq, "midfreq"), 420 }, { ids::fx (Fx::eq, "midq"), 1.2f }, { ids::fx (Fx::eq, "midgain"), -3 }, { ids::fx (Fx::eq, "highfreq"), 5000 }, { ids::fx (Fx::eq, "highgain"), -3 },
        { ids::fx (Fx::width, "on"), 1 }, { ids::fx (Fx::width, "width"), 80 }, { ids::fx (Fx::width, "mono"), 210 },
        { ids::voice ("voices"), 6 }, { ids::voice ("drift"), 14 }, { ids::voice ("vel"), 15 }, { ids::voice ("warmth"), 40 } },
        [] (State& state)
        {
            for (int i = 0; i < 4; ++i) content (state, i, "Basic Shapes", nullptr, nullptr);
            Patch::writeFxOrder (state, { (int) Fx::chorus, (int) Fx::phaser, (int) Fx::delay, (int) Fx::reverb, (int) Fx::eq, (int) Fx::width, (int) Fx::comp, (int) Fx::drive });
            macros (state, { "Body", "Grit", "Thump", "Tight", "Weight", "Width", "Hold" });
            route (state, srcMacro + 0, s (1, "level"), 60);
            route (state, srcMacro + 1, f (0, "drive"), 60);
            route (state, srcMacro + 1, f (0, "cutoff"), 20);
            route (state, srcMacro + 2, e (1, "d"), 17);
            route (state, srcMacro + 2, ids::fx (Fx::comp, "attack"), 12);
            route (state, srcMacro + 3, e (0, "r"), -20);
            route (state, srcMacro + 3, e (0, "s"), -34);
            route (state, srcMacro + 3, e (0, "d"), -9);
            route (state, srcMacro + 4, ids::sub ("level"), 85);
            route (state, srcMacro + 5, s (2, "level"), 36);
            route (state, srcMacro + 5, s (0, "level"), -14);
            route (state, srcMacro + 5, ids::fx (Fx::width, "width"), 34);
            route (state, srcMacro + 6, ids::fx (Fx::reverb, "mix"), 60);
            route (state, srcEnv + 1, s (3, "coarse"), 11);
            route (state, srcEnv + 1, s (3, "level"), 100);
            route (state, srcEnv + 2, f (0, "cutoff"), 14);
            route (state, srcLfo + 0, f (0, "cutoff"), 13, true);
            route (state, srcVelocity, f (0, "cutoff"), 18);
            route (state, srcVelocity, e (0, "s"), 88);
            route (state, srcVelocity, e (0, "d"), 16);
            route (state, srcWheel, f (0, "cutoff"), 18);
        });
}

} // namespace stsynth::presets
