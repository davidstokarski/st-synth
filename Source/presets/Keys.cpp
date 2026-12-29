#include "Kit.h"

/*  Keys: what the finger does is the instrument. A soft touch is dark, close and a little slow; a hard one brings out the wire, the tine or the wood.
    The rooms are small and real unless the name asks for more. */

namespace stsynth::presets
{

using ids::fx; using ids::macro; using ids::sub; using ids::voice;

namespace
{
/** Makes a wavetable stay at one pitch whatever key is played (note: 60 semitones of the 96 that Coarse has): a slow sine whose
    depth, as the carrier of a ring or FM warp, can be turned. With octave -4 and Coarse at 0 it runs at 16.35 Hz. */
void ignoreKeys (State& state, int source) { route (state, srcNote, s (source, "coarse"), -62.5f); }
}

void addKeys (st::PresetManager& manager)
{
    // a felt piano, close: the recording, the thump of the hammer, bare wire that only a hard touch brings out, and the other strings that wake up
    // behind a held chord
    manager.addFactoryPreset ("Quiet Hammers", "Keys", List {
        { s (0, "type"), is (SourceType::sample) }, { s (0, "level"), 82 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::sample) }, { s (1, "route"), is (Route::filter2) }, { s (1, "keys"), 0 }, { s (1, "pos"), 3 }, { s (1, "end"), 12 }, { s (1, "level"), 15 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::wavetable) }, { s (2, "pos"), 30 }, { s (2, "unison"), 2 }, { s (2, "detune"), 12 }, { s (2, "blend"), 80 }, { s (2, "w1t"), is (Warp::lowCut) }, { s (2, "w1"), 42 }, { s (2, "level"), 0 },
        { s (3, "on"), 1 }, { s (3, "type"), is (SourceType::granular) }, { s (3, "route"), is (Route::direct) }, { s (3, "pos"), 34 }, { s (3, "size"), 260 }, { s (3, "spray"), 34 }, { s (3, "grains"), 8 }, { s (3, "level"), 0 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 245 }, { f (0, "keys"), 40 }, { f (0, "reso"), 0 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low24) }, { f (1, "cutoff"), 90 }, { f (1, "reso"), 0 },
        { e (0, "a"), 9 }, { e (0, "s"), 100 }, { e (0, "r"), 260 }, { e (1, "a"), 0 }, { e (1, "d"), 110 }, { e (1, "s"), 0 }, { e (2, "a"), 1300 }, { e (2, "s"), 100 }, { e (2, "r"), 900 }, { e (3, "a"), 0 }, { e (3, "d"), 800 }, { e (3, "s"), 0 },
        { fx (Fx::drive, "on"), 1 }, { fx (Fx::drive, "type"), is (DriveType::tape) }, { fx (Fx::drive, "amount"), 8 }, { fx (Fx::drive, "tone"), 12 }, { fx (Fx::drive, "mix"), 80 },
        { fx (Fx::chorus, "on"), 1 }, { fx (Fx::chorus, "type"), is (ChorusType::vintage) }, { fx (Fx::chorus, "rate"), 0.45f }, { fx (Fx::chorus, "depth"), 50 }, { fx (Fx::chorus, "delay"), 6 }, { fx (Fx::chorus, "mix"), 0 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), is (ReverbType::chamber) }, { fx (Fx::reverb, "decay"), 2.4f }, { fx (Fx::reverb, "size"), 60 }, { fx (Fx::reverb, "predelay"), 14 }, { fx (Fx::reverb, "tone"), 5 }, { fx (Fx::reverb, "duck"), 25 }, { fx (Fx::reverb, "mix"), 6 },
        { fx (Fx::eq, "on"), 1 }, { fx (Fx::eq, "lowgain"), -2 }, { fx (Fx::eq, "lowfreq"), 160 }, { fx (Fx::eq, "highfreq"), 2600 },
        { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 105 }, { fx (Fx::width, "mono"), 140 },
        { macro (0), 45 }, { macro (1), 40 }, { macro (2), 25 }, { macro (3), 10 }, { macro (4), 35 }, { macro (5), 20 }, { macro (6), 18 },
        { voice ("voices"), 12 }, { voice ("vel"), 70 }, { voice ("drift"), 8 }, { voice ("quality"), 0 }, { voice ("warmth"), 30 }, { fx (Fx::comp, "on"), 1 }, { fx (Fx::comp, "amount"), 28 }, { fx (Fx::comp, "attack"), 3 }, { fx (Fx::comp, "release"), 160 }, { ids::outGain, -2.8f } },
        [] (State& state)
        {
            content (state, 0, nullptr, nullptr, "Felt Room");
            content (state, 1, nullptr, nullptr, "Vinyl Haze");
            content (state, 2, "Struck Wire", nullptr, nullptr);
            content (state, 3, nullptr, nullptr, "Felt Room");
            macros (state, { "Open", "Hammer", "Warmth", "Wow", "Space", "Tail", "Pedal" });
            route (state, srcVelocity, f (0, "cutoff"), 30);
            route (state, srcVelocity, s (1, "level"), 14);
            route (state, srcVelocity, s (2, "level"), 50);
            route (state, srcVelocity, e (0, "a"), -8);
            route (state, srcEnv + 1, f (1, "cutoff"), 48);
            route (state, srcEnv + 2, s (3, "level"), 24);
            route (state, srcEnv + 3, s (2, "pos"), -24);
            route (state, srcMacro + 0, f (0, "cutoff"), 50);
            route (state, srcMacro + 0, fx (Fx::eq, "highgain"), 26);
            route (state, srcMacro + 1, s (1, "level"), 78);
            route (state, srcMacro + 1, s (2, "level"), 14);
            route (state, srcMacro + 2, fx (Fx::drive, "amount"), 45);
            route (state, srcMacro + 2, fx (Fx::eq, "lowgain"), 14);
            route (state, srcMacro + 3, fx (Fx::chorus, "mix"), 80);
            route (state, srcMacro + 3, fx (Fx::chorus, "depth"), 35);
            route (state, srcMacro + 4, fx (Fx::reverb, "mix"), 45);
            route (state, srcMacro + 5, e (0, "r"), 62);
            route (state, srcMacro + 6, s (3, "level"), 62);
            route (state, srcMacro + 6, e (2, "a"), -14);
            route (state, srcRandom, s (3, "pos"), 14, true);
            route (state, srcWheel, s (3, "level"), 40);
            route (state, srcWheel, fx (Fx::chorus, "mix"), 45);
            route (state, srcEnv + 3, s (2, "level"), 58);
            route (state, srcEnv + 0, s (2, "level"), -46);
        });

    // an electric piano through a small amplifier: left and right are ringed with two slow sines half a round apart, so that Sway turns the depth of
    // a true stereo tremolo
    manager.addFactoryPreset ("Late Lounge", "Keys", List {
        { s (0, "type"), is (SourceType::sample) }, { s (0, "pan"), -100 }, { s (0, "level"), 70 }, { s (0, "w1t"), is (Warp::ringC) }, { s (0, "w2t"), is (Warp::drive) },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::sample) }, { s (1, "pan"), 100 }, { s (1, "fine"), 0 }, { s (1, "level"), 70 }, { s (1, "w1t"), is (Warp::ringD) }, { s (1, "w2t"), is (Warp::drive) },
        { s (2, "type"), is (SourceType::wavetable) }, { s (2, "oct"), -4 }, { s (2, "coarse"), -20 }, { s (2, "random"), 0 }, { s (2, "phase"), 90 },
        { s (3, "type"), is (SourceType::wavetable) }, { s (3, "oct"), -4 }, { s (3, "coarse"), -20 }, { s (3, "random"), 0 }, { s (3, "phase"), 270 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 250 }, { f (0, "keys"), 38 }, { f (0, "reso"), 0 },
        { e (0, "a"), 1 }, { e (0, "s"), 100 }, { e (0, "r"), 190 }, { e (1, "a"), 0 }, { e (1, "d"), 420 }, { e (1, "s"), 0 },
        { fx (Fx::drive, "on"), 1 }, { fx (Fx::drive, "type"), is (DriveType::tube) }, { fx (Fx::drive, "amount"), 10 }, { fx (Fx::drive, "tone"), 10 },
        { fx (Fx::phaser, "on"), 1 }, { fx (Fx::phaser, "rate"), 0.23f }, { fx (Fx::phaser, "depth"), 60 }, { fx (Fx::phaser, "centre"), 1200 }, { fx (Fx::phaser, "feedback"), 35 }, { fx (Fx::phaser, "mix"), 0 },
        { fx (Fx::delay, "on"), 1 }, { fx (Fx::delay, "type"), is (DelayType::bucket) }, { fx (Fx::delay, "div"), div ("1/8 D") }, { fx (Fx::delay, "feedback"), 34 }, { fx (Fx::delay, "tone"), 5 }, { fx (Fx::delay, "width"), 70 }, { fx (Fx::delay, "duck"), 45 }, { fx (Fx::delay, "mix"), 0 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), is (ReverbType::spring) }, { fx (Fx::reverb, "decay"), 2.1f }, { fx (Fx::reverb, "size"), 50 }, { fx (Fx::reverb, "predelay"), 10 }, { fx (Fx::reverb, "tone"), 5 }, { fx (Fx::reverb, "duck"), 25 }, { fx (Fx::reverb, "mix"), 4 },
        { fx (Fx::eq, "on"), 1 }, { fx (Fx::eq, "lowgain"), -2 }, { fx (Fx::eq, "highgain"), 3.5f }, { fx (Fx::eq, "highfreq"), 2600 }, { fx (Fx::eq, "midfreq"), 260 }, { fx (Fx::eq, "midq"), 0.7f }, { fx (Fx::eq, "midgain"), -3 }, { fx (Fx::comp, "on"), 1 }, { fx (Fx::comp, "amount"), 36 }, { fx (Fx::comp, "attack"), 8 }, { fx (Fx::comp, "release"), 120 },
        { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 145 }, { fx (Fx::width, "mono"), 140 },
        { macro (0), 30 }, { macro (1), 40 }, { macro (2), 15 }, { macro (3), 50 }, { macro (4), 35 }, { macro (5), 25 },
        { voice ("voices"), 12 }, { voice ("vel"), 60 }, { voice ("drift"), 8 }, { voice ("warmth"), 35 }, { ids::outGain, -4.2f } },
        [] (State& state)
        {
            for (int side : { 0, 1 })
            {
                content (state, side, nullptr, nullptr, "Amber Keys");
                route (state, srcVelocity, s (side, "w2"), 34);
                route (state, srcMacro + 0, s (side, "w2"), 45);
                route (state, srcMacro + 1, s (side, "w1"), 40);
                route (state, srcWheel, s (side, "w1"), 28);
            }
            for (int slow : { 2, 3 }) { content (state, slow, "Basic Shapes", nullptr, nullptr); ignoreKeys (state, slow); }
            macros (state, { "Bark", "Sway", "Phase", "Open", "Space", "Echo" });
            route (state, srcVelocity, f (0, "cutoff"), 30);
            route (state, srcEnv + 1, f (0, "cutoff"), 10);
            route (state, srcMacro + 0, fx (Fx::drive, "amount"), 22);
            route (state, srcMacro + 2, fx (Fx::phaser, "mix"), 42);
            route (state, srcMacro + 3, f (0, "cutoff"), 50);
            route (state, srcMacro + 3, fx (Fx::eq, "highgain"), 26);
            route (state, srcMacro + 4, fx (Fx::reverb, "mix"), 42);
            route (state, srcMacro + 5, fx (Fx::delay, "mix"), 45);
        });

    // digital tines: a sine bent by one fourteen times as fast, which dies soon, and by one of its own pitch, which stays. The right-hand voice
    // comes on like a gas tube: it flickers before it glows
    manager.addFactoryPreset ("Neon Tines", "Keys", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "level"), 72 }, { s (0, "random"), 0 }, { s (0, "pan"), -25 }, { s (0, "fine"), -1 }, { s (0, "w1t"), is (Warp::fmB) }, { s (0, "w2t"), is (Warp::fmC) }, { s (0, "w2"), 5 },
        { s (1, "type"), is (SourceType::wavetable) }, { s (1, "oct"), 3 }, { s (1, "semi"), 9 }, { s (1, "fine"), 69 }, { s (1, "random"), 0 },
        { s (2, "type"), is (SourceType::wavetable) }, { s (2, "random"), 0 },
        { s (3, "on"), 1 }, { s (3, "type"), is (SourceType::wavetable) }, { s (3, "level"), 22 }, { s (3, "random"), 0 }, { s (3, "phase"), 60 }, { s (3, "pan"), 32 }, { s (3, "fine"), 6 }, { s (3, "w1t"), is (Warp::fmC) }, { s (3, "w1"), 4 },
        { f (0, "on"), 0 },
        { e (0, "a"), 1 }, { e (0, "d"), 7000 }, { e (0, "s"), 0 }, { e (0, "r"), 260 }, { e (0, "dc"), -70 }, { e (1, "a"), 0 }, { e (1, "d"), 620 }, { e (1, "s"), 0 }, { e (2, "a"), 0 }, { e (2, "d"), 2600 }, { e (2, "s"), 0 },
        { l (0, "sync"), 0 }, { l (0, "rate"), 6 }, { l (0, "mode"), is (LfoMode::envelope) }, { l (1, "shape"), is (LfoShape::sine) }, { l (1, "sync"), 0 }, { l (1, "rate"), 0.21f },
        { fx (Fx::comp, "on"), 1 }, { fx (Fx::comp, "amount"), 35 }, { fx (Fx::comp, "attack"), 0.8f }, { fx (Fx::comp, "release"), 80 },
        { fx (Fx::chorus, "on"), 1 }, { fx (Fx::chorus, "type"), is (ChorusType::dimension) }, { fx (Fx::chorus, "rate"), 0.35f }, { fx (Fx::chorus, "depth"), 50 }, { fx (Fx::chorus, "delay"), 11 }, { fx (Fx::chorus, "mix"), 15 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), is (ReverbType::plate) }, { fx (Fx::reverb, "decay"), 2.6f }, { fx (Fx::reverb, "size"), 65 }, { fx (Fx::reverb, "predelay"), 24 }, { fx (Fx::reverb, "tone"), 0 }, { fx (Fx::reverb, "duck"), 40 }, { fx (Fx::reverb, "mix"), 6 },
        { macro (0), 40 }, { macro (1), 25 }, { macro (2), 55 }, { macro (3), 45 }, { macro (4), 40 }, { macro (5), 25 },
        { voice ("voices"), 12 }, { voice ("vel"), 62 }, { voice ("drift"), 7 }, { voice ("warmth"), 38 }, { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 100 }, { fx (Fx::width, "mono"), 160 }, { ids::outGain, -1 } },
        [] (State& state)
        {
            for (int i = 0; i < kNumSources; ++i) content (state, i, "Basic Shapes", nullptr, nullptr);
            shape (state, 0, { { 0, 0, 0 }, { 0.05f, 0.9f, 0 }, { 0.12f, 0.1f, 0 }, { 0.24f, 0.15f, 0 }, { 0.27f, 1, 0 }, { 0.36f, 0.2f, 0 }, { 0.52f, 0.25f, 0 }, { 0.55f, 0.8f, 0 }, { 0.66f, 0.55f, 0 }, { 1, 1, 0 } });
            macros (state, { "Tine", "Body", "Shimmer", "Decay", "Space", "Flicker" });
            route (state, srcEnv + 1, s (0, "w1"), 14);
            route (state, srcEnv + 2, s (0, "w2"), 11);
            route (state, srcEnv + 2, s (3, "w1"), 13);
            route (state, srcLfo + 0, s (3, "level"), 34);
            route (state, srcLfo + 0, s (3, "w1"), 6);
            route (state, srcLfo + 1, s (0, "w2"), 1.5f, true);
            route (state, srcVelocity, s (0, "w1"), 12);
            route (state, srcVelocity, s (0, "w2"), 13);
            route (state, srcVelocity, s (3, "w1"), 11);
            route (state, srcNote, s (0, "w1"), -14);
            route (state, srcNote, e (0, "d"), -10);
            route (state, srcMacro + 0, s (0, "w1"), 12);
            route (state, srcMacro + 1, s (0, "w2"), 24);
            route (state, srcMacro + 1, s (3, "w1"), 24);
            route (state, srcMacro + 1, ids::outGain, -4);
            route (state, srcMacro + 2, fx (Fx::chorus, "mix"), 85);
            route (state, srcMacro + 3, e (0, "d"), 30);
            route (state, srcMacro + 3, e (0, "r"), 32);
            route (state, srcMacro + 4, fx (Fx::reverb, "mix"), 46);
            route (state, srcMacro + 5, l (0, "rate"), -26);
            route (state, srcMacro + 5, s (3, "level"), 30);
            route (state, srcWheel, s (0, "w2"), 13);
            route (state, srcWheel, s (3, "w1"), 13);
            route (state, srcMacro + 2, s (3, "fine"), 6);
            route (state, srcMacro + 2, fx (Fx::chorus, "depth"), 30);
        });

    // an organ with turning horns: the wheel brings them from slow to fast. What is struck, the third harmonic and the click, goes through a filter that closes
    manager.addFactoryPreset ("Sunday Wheels", "Keys", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "level"), 60 }, { s (0, "pos"), 0 }, { s (0, "random"), 100 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "oct"), 1 }, { s (1, "semi"), 7 }, { s (1, "pos"), 6 }, { s (1, "route"), is (Route::filter2) }, { s (1, "level"), 0 }, { s (1, "random"), 0 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::sample) }, { s (2, "route"), is (Route::filter2) }, { s (2, "keys"), 0 }, { s (2, "pos"), 6 }, { s (2, "end"), 9 }, { s (2, "w1t"), is (Warp::lowCut) }, { s (2, "w1"), 50 }, { s (2, "level"), 10 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 8500 }, { f (0, "reso"), 0 }, { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low24) }, { f (1, "cutoff"), 45 }, { f (1, "keys"), 60 }, { f (1, "reso"), 0 },
        { e (0, "a"), 0 }, { e (0, "s"), 100 }, { e (0, "r"), 45 }, { e (1, "a"), 0 }, { e (1, "d"), 380 }, { e (1, "s"), 0 }, { e (1, "dc"), -20 },
        { l (0, "shape"), is (LfoShape::sine) }, { l (0, "sync"), 0 }, { l (0, "rate"), 0.75f }, { l (0, "mode"), is (LfoMode::free) }, { l (0, "voice"), 0 }, { l (0, "stereo"), 70 },
        { l (1, "shape"), is (LfoShape::sine) }, { l (1, "sync"), 0 }, { l (1, "rate"), 0.61f }, { l (1, "mode"), is (LfoMode::free) }, { l (1, "voice"), 0 },
        { fx (Fx::drive, "on"), 1 }, { fx (Fx::drive, "type"), is (DriveType::tube) }, { fx (Fx::drive, "amount"), 8 }, { fx (Fx::drive, "tone"), 30 },
        { fx (Fx::chorus, "on"), 1 }, { fx (Fx::chorus, "type"), is (ChorusType::vintage) }, { fx (Fx::chorus, "rate"), 0.7f }, { fx (Fx::chorus, "depth"), 35 }, { fx (Fx::chorus, "delay"), 3 }, { fx (Fx::chorus, "mix"), 22 },
        { fx (Fx::eq, "on"), 1 }, { fx (Fx::eq, "highgain"), 5.5f }, { fx (Fx::eq, "highfreq"), 3200 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), is (ReverbType::chamber) }, { fx (Fx::reverb, "decay"), 1.7f }, { fx (Fx::reverb, "size"), 60 }, { fx (Fx::reverb, "predelay"), 18 }, { fx (Fx::reverb, "tone"), 5 }, { fx (Fx::reverb, "duck"), 20 }, { fx (Fx::reverb, "mix"), 5 },
        { macro (0), 31 }, { macro (1), 50 }, { macro (2), 35 }, { macro (3), 12 }, { macro (4), 25 }, { macro (5), 35 },
        { voice ("voices"), 12 }, { voice ("vel"), 12 }, { voice ("drift"), 6 }, { voice ("warmth"), 35 }, { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 105 }, { fx (Fx::width, "mono"), 170 }, { ids::outGain, -4.5f } },
        [] (State& state)
        {
            content (state, 0, "Wheel Organ", nullptr, nullptr);
            content (state, 1, "Basic Shapes", nullptr, nullptr);
            content (state, 2, nullptr, nullptr, "Vinyl Haze");
            macros (state, { "Bars", "Punch", "Click", "Rotor", "Grit", "Space" });
            route (state, srcLfo + 0, s (0, "level"), 11, true);
            route (state, srcLfo + 0, s (0, "fine"), 3.5f, true);
            route (state, srcLfo + 0, f (0, "cutoff"), 11, true);
            route (state, srcLfo + 1, s (0, "pan"), 14, true);
            route (state, srcEnv + 1, f (1, "cutoff"), 78);
            route (state, srcMacro + 0, s (0, "pos"), 100);
            route (state, srcMacro + 1, s (1, "level"), 84);
            route (state, srcMacro + 2, s (2, "level"), 90);
            for (int k : { srcMacro + 3, (int) srcWheel })
            {
                route (state, k, l (0, "rate"), 26);
                route (state, k, l (1, "rate"), 25);
                route (state, k, fx (Fx::chorus, "rate"), 42);
                route (state, k, fx (Fx::chorus, "mix"), 32);
            }
            route (state, srcMacro + 4, fx (Fx::drive, "amount"), 65);
            route (state, srcMacro + 5, fx (Fx::reverb, "mix"), 45);
            route (state, srcVelocity, s (2, "level"), 26);
            route (state, srcVelocity, s (1, "level"), 14);
            route (state, srcVelocity, f (0, "cutoff"), 6);
            route (state, srcWheel, ids::outGain, 5);
        });

    // pipes in a stone room: each stop speaks with its chiff, the breath at the start of the spectrum, from a place of its own, and the wind that
    // feeds them is never quite steady
    manager.addFactoryPreset ("Stone Chapel", "Keys", List {
        { s (0, "type"), is (SourceType::spectral) }, { s (0, "level"), 62 }, { s (0, "pos"), 4 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::spectral) }, { s (1, "oct"), 1 }, { s (1, "fine"), 3 }, { s (1, "level"), 34 }, { s (1, "pos"), 4 }, { s (1, "pan"), 42 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::spectral) }, { s (2, "oct"), 2 }, { s (2, "fine"), -3 }, { s (2, "level"), 0 }, { s (2, "pos"), 10 }, { s (2, "pan"), -48 },
        { s (3, "on"), 1 }, { s (3, "type"), is (SourceType::spectral) }, { s (3, "level"), 0 }, { s (3, "pos"), 45 }, { s (3, "pan"), 20 },
        { sub ("on"), 1 }, { sub ("level"), 20 }, { sub ("route"), is (Route::filter1) },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 1350 }, { f (0, "keys"), 40 }, { f (0, "reso"), 0 },
        { e (0, "a"), 32 }, { e (0, "s"), 100 }, { e (0, "r"), 220 }, { e (1, "a"), 120 }, { e (1, "d"), 1 }, { e (1, "s"), 100 },
        { l (0, "shape"), is (LfoShape::drift) }, { l (0, "sync"), 0 }, { l (0, "rate"), 0.7f }, { l (0, "voice"), 0 }, { l (0, "mode"), is (LfoMode::free) }, { l (0, "stereo"), 60 },
        { l (1, "shape"), is (LfoShape::drift) }, { l (1, "sync"), 0 }, { l (1, "rate"), 1.1f },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), is (ReverbType::cathedral) }, { fx (Fx::reverb, "decay"), 6 }, { fx (Fx::reverb, "size"), 92 }, { fx (Fx::reverb, "predelay"), 42 }, { fx (Fx::reverb, "tone"), 0 }, { fx (Fx::reverb, "duck"), 10 }, { fx (Fx::reverb, "mix"), 6 },
        { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 100 }, { fx (Fx::width, "mono"), 140 },
        { macro (0), 38 }, { macro (1), 0 }, { macro (2), 30 }, { macro (3), 50 }, { macro (4), 45 },
        { voice ("voices"), 12 }, { voice ("vel"), 22 }, { voice ("drift"), 16 }, { voice ("spread"), 25 }, { voice ("quality"), 0 }, { voice ("warmth"), 30 }, { ids::outGain, -4 } },
        [] (State& state)
        {
            for (int stop : { 0, 1, 2 }) { content (state, stop, nullptr, "Hollow Pipe", nullptr); route (state, srcEnv + 1, s (stop, "pos"), 55); }
            content (state, 3, nullptr, "Reed Garden", nullptr);
            macros (state, { "Stops", "Reed", "Pedal", "Swell", "Space" });
            route (state, srcLfo + 0, f (0, "cutoff"), 8, true);
            route (state, srcLfo + 0, s (1, "level"), 9, true);
            route (state, srcLfo + 1, s (2, "level"), 11, true);
            route (state, srcLfo + 1, s (0, "pos"), 15, true);
            route (state, srcLfo + 1, s (1, "fine"), 1.6f, true);
            route (state, srcMacro + 0, s (1, "level"), 34);
            route (state, srcMacro + 0, s (2, "level"), 48);
            route (state, srcMacro + 0, ids::outGain, -5);
            route (state, srcMacro + 1, s (3, "level"), 64);
            route (state, srcMacro + 1, ids::outGain, -5);
            route (state, srcMacro + 2, sub ("level"), 52);
            route (state, srcMacro + 2, ids::outGain, -4);
            route (state, srcMacro + 3, f (0, "cutoff"), 42);
            route (state, srcMacro + 4, fx (Fx::reverb, "mix"), 64);
            route (state, srcVelocity, f (0, "cutoff"), 26);
            route (state, srcVelocity, e (1, "a"), 8);              // the harder the key, the longer the pipe spits
            route (state, srcWheel, f (0, "cutoff"), 14);
            route (state, srcWheel, s (3, "level"), 45);
            route (state, srcPressure, f (0, "cutoff"), 12);
        });

    // bells behind glass: a field of harmonic bells that Metal pulls out of tune, the ping that strikes them, and flakes of a far larger bell that
    // sink slowly from one side to the other
    manager.addFactoryPreset ("Snow Globe", "Keys", List {
        { s (0, "type"), is (SourceType::spectral) }, { s (0, "level"), 70 }, { s (0, "pos"), 36 }, { s (0, "unison"), 2 }, { s (0, "detune"), 13 }, { s (0, "blend"), 50 }, { s (0, "w1t"), is (Warp::stretch) }, { s (0, "w1"), 5 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "oct"), 3 }, { s (1, "level"), 0 }, { s (1, "random"), 0 }, { s (1, "w1t"), is (Warp::fmC) }, { s (1, "w1"), 30 }, { s (1, "route"), is (Route::filter2) }, { s (1, "pan"), 18 },
        { s (2, "type"), is (SourceType::wavetable) }, { s (2, "oct"), 3 }, { s (2, "semi"), 5 }, { s (2, "fine"), 40 }, { s (2, "random"), 0 },
        { s (3, "on"), 1 }, { s (3, "type"), is (SourceType::granular) }, { s (3, "route"), is (Route::filter1) }, { s (3, "level"), 0 }, { s (3, "oct"), 1 }, { s (3, "pos"), 10 }, { s (3, "size"), 100 }, { s (3, "spray"), 85 }, { s (3, "grains"), 5 },
        { f (0, "type"), is (FilterType::high12) }, { f (0, "cutoff"), 180 }, { f (0, "reso"), 0 }, { f (0, "keys"), 60 }, { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low24) }, { f (1, "cutoff"), 130 }, { f (1, "keys"), 100 }, { f (1, "reso"), 0 },
        { e (0, "a"), 1 }, { e (0, "d"), 5000 }, { e (0, "s"), 0 }, { e (0, "r"), 1000 }, { e (0, "dc"), -65 }, { e (1, "a"), 0 }, { e (1, "d"), 600 }, { e (1, "s"), 0 }, { e (2, "a"), 0 }, { e (2, "d"), 1900 }, { e (2, "s"), 0 },
        { l (0, "shape"), is (LfoShape::sine) }, { l (0, "sync"), 0 }, { l (0, "rate"), 0.31f }, { l (0, "voice"), 1 }, { l (0, "mode"), is (LfoMode::retrigger) }, { l (0, "phase"), 90 },
        { fx (Fx::comp, "on"), 1 }, { fx (Fx::comp, "amount"), 25 }, { fx (Fx::comp, "attack"), 1 }, { fx (Fx::comp, "release"), 80 },
        { fx (Fx::delay, "on"), 1 }, { fx (Fx::delay, "type"), is (DelayType::cloud) }, { fx (Fx::delay, "div"), div ("1/8 D") }, { fx (Fx::delay, "feedback"), 54 }, { fx (Fx::delay, "tone"), 0 }, { fx (Fx::delay, "width"), 85 }, { fx (Fx::delay, "duck"), 30 }, { fx (Fx::delay, "mix"), 0 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), is (ReverbType::halo) }, { fx (Fx::reverb, "decay"), 5 }, { fx (Fx::reverb, "size"), 72 }, { fx (Fx::reverb, "predelay"), 18 }, { fx (Fx::reverb, "tone"), 0 }, { fx (Fx::reverb, "duck"), 40 }, { fx (Fx::reverb, "mix"), 6 },
        { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 90 }, { fx (Fx::width, "mono"), 180 },
        { macro (0), 20 }, { macro (1), 40 }, { macro (2), 70 }, { macro (3), 45 }, { macro (4), 25 }, { macro (5), 50 },
        { voice ("voices"), 12 }, { voice ("vel"), 65 }, { voice ("drift"), 12 }, { voice ("warmth"), 35 }, { ids::outGain, -2.6f } },
        [] (State& state)
        {
            content (state, 0, nullptr, "Bell Meadow", nullptr);
            content (state, 1, "Basic Shapes", nullptr, nullptr);
            content (state, 2, "Basic Shapes", nullptr, nullptr);
            content (state, 3, nullptr, nullptr, "Temple Bells");
            macros (state, { "Metal", "Strike", "Flakes", "Tail", "Echo", "Space" });
            route (state, srcEnv + 1, f (1, "cutoff"), 68);
            route (state, srcEnv + 2, s (0, "pos"), -36);
            route (state, srcLfo + 0, s (3, "pan"), 70, true);
            route (state, srcLfo + 0, s (0, "pan"), -16, true);
            route (state, srcRandom, s (3, "pos"), 12);
            route (state, srcMacro + 0, s (0, "w1"), 52);
            route (state, srcMacro + 1, s (1, "level"), 88);
            route (state, srcMacro + 1, e (1, "d"), 14);
            route (state, srcMacro + 2, s (3, "level"), 92);
            route (state, srcMacro + 3, e (0, "d"), 34);
            route (state, srcMacro + 3, e (0, "r"), 32);
            route (state, srcMacro + 4, fx (Fx::delay, "mix"), 58);
            route (state, srcMacro + 5, fx (Fx::reverb, "mix"), 54);
            route (state, srcVelocity, s (1, "level"), 24);
            route (state, srcVelocity, f (1, "cutoff"), 12);
            route (state, srcVelocity, s (0, "pos"), -18);
            route (state, srcWheel, s (0, "w1"), 36);
            route (state, srcWheel, s (3, "level"), 60);
        });

    // bars of wood that Metal turns into metal: they ring longer and their fourth harmonic with them. The tube under each bar answers a moment later.
    // Motor is the depth of a slow tremolo
    manager.addFactoryPreset ("Oak Mallets", "Keys", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "level"), 78 }, { s (0, "random"), 0 }, { s (0, "w1t"), is (Warp::ringD) }, { s (0, "pos"), 3 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "oct"), 2 }, { s (1, "fine"), 4 }, { s (1, "level"), 50 }, { s (1, "random"), 0 }, { s (1, "route"), is (Route::filter2) }, { s (1, "w1t"), is (Warp::ringD) }, { s (1, "pan"), 24 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::sample) }, { s (2, "pos"), 0 }, { s (2, "end"), 9 }, { s (2, "oct"), 2 }, { s (2, "semi"), 0 }, { s (2, "level"), 18 }, { s (2, "route"), is (Route::direct) }, { s (2, "pan"), -24 },
        { s (3, "type"), is (SourceType::wavetable) }, { s (3, "oct"), -4 }, { s (3, "coarse"), -20 }, { s (3, "random"), 0 },
        { sub ("on"), 1 }, { sub ("oct"), 0 }, { sub ("level"), 0 }, { sub ("route"), is (Route::direct) },
        { f (0, "on"), 0 }, { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low24) }, { f (1, "cutoff"), 90 }, { f (1, "keys"), 100 }, { f (1, "reso"), 0 },
        { e (0, "a"), 0 }, { e (0, "d"), 1700 }, { e (0, "s"), 0 }, { e (0, "r"), 520 }, { e (0, "dc"), -85 }, { e (1, "a"), 0 }, { e (1, "d"), 170 }, { e (1, "s"), 0 }, { e (1, "dc"), -20 }, { e (2, "a"), 70 }, { e (2, "d"), 900 }, { e (2, "s"), 0 }, { e (2, "r"), 500 },
        { fx (Fx::comp, "on"), 1 }, { fx (Fx::comp, "amount"), 36 }, { fx (Fx::comp, "attack"), 0.4f }, { fx (Fx::comp, "release"), 40 },
        { fx (Fx::eq, "on"), 1 }, { fx (Fx::eq, "lowgain"), 1.5f }, { fx (Fx::eq, "lowfreq"), 200 }, { fx (Fx::eq, "highgain"), 4 }, { fx (Fx::eq, "highfreq"), 5000 },
        { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 130 }, { fx (Fx::width, "mono"), 150 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), is (ReverbType::room) }, { fx (Fx::reverb, "decay"), 1.5f }, { fx (Fx::reverb, "size"), 75 }, { fx (Fx::reverb, "predelay"), 12 }, { fx (Fx::reverb, "tone"), 15 }, { fx (Fx::reverb, "duck"), 10 }, { fx (Fx::reverb, "mix"), 6 },
        { macro (0), 12 }, { macro (1), 40 }, { macro (2), 15 }, { macro (3), 40 }, { macro (4), 40 },
        { voice ("voices"), 12 }, { voice ("vel"), 68 }, { voice ("drift"), 10 }, { voice ("spread"), 30 }, { voice ("warmth"), 30 }, { ids::outGain, -0.3f } },
        [] (State& state)
        {
            for (int i : { 0, 1, 3 }) content (state, i, "Basic Shapes", nullptr, nullptr);
            content (state, 2, nullptr, nullptr, "Thumb Piano");
            ignoreKeys (state, 3);
            macros (state, { "Metal", "Mallet", "Motor", "Space", "Tubes" });
            route (state, srcEnv + 1, f (1, "cutoff"), 62);
            route (state, srcEnv + 2, sub ("level"), 30);
            route (state, srcVelocity, s (2, "level"), 46);
            route (state, srcVelocity, s (1, "level"), 28);
            route (state, srcVelocity, s (0, "pos"), 10);
            route (state, srcVelocity, e (1, "d"), 10);
            route (state, srcNote, e (0, "d"), -14);
            route (state, srcMacro + 0, e (0, "d"), 34);
            route (state, srcMacro + 0, e (0, "r"), 26);
            route (state, srcMacro + 0, e (1, "d"), 38);
            route (state, srcMacro + 0, ids::outGain, -4);
            route (state, srcMacro + 1, s (2, "level"), 42);
            route (state, srcMacro + 1, s (1, "level"), 26);
            route (state, srcMacro + 1, s (0, "pos"), 14);
            for (int bar : { 0, 1 }) { route (state, srcMacro + 2, s (bar, "w1"), 60); route (state, srcWheel, s (bar, "w1"), 45); }
            route (state, srcMacro + 3, fx (Fx::reverb, "mix"), 48);
            route (state, srcMacro + 4, sub ("level"), 65);
        });

    // plucked tines on a dusty tape, one thumb left, one right: a comb in tune with the key is the box they stand on
    manager.addFactoryPreset ("Tin Thumbs", "Keys", List {
        { s (0, "type"), is (SourceType::sample) }, { s (0, "level"), 78 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::granular) }, { s (1, "keys"), 0 }, { s (1, "route"), is (Route::direct) }, { s (1, "pos"), 40 }, { s (1, "size"), 160 }, { s (1, "spray"), 60 }, { s (1, "grains"), 6 }, { s (1, "level"), 0 }, { s (1, "w1t"), is (Warp::lowCut) }, { s (1, "w1"), 45 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::sample) }, { s (2, "route"), is (Route::direct) }, { s (2, "oct"), 1 }, { s (2, "fine"), 6 }, { s (2, "level"), 0 },
        { f (0, "type"), is (FilterType::combPlus) }, { f (0, "cutoff"), 261.6f }, { f (0, "keys"), 100 }, { f (0, "reso"), 25 }, { f (0, "mix"), 20 },
        { e (0, "a"), 0 }, { e (0, "d"), 5000 }, { e (0, "s"), 0 }, { e (0, "r"), 520 },
        { l (0, "shape"), is (LfoShape::drift) }, { l (0, "sync"), 0 }, { l (0, "rate"), 0.9f }, { l (0, "voice"), 0 }, { l (0, "mode"), is (LfoMode::free) },
        { fx (Fx::comp, "on"), 1 }, { fx (Fx::comp, "amount"), 38 }, { fx (Fx::comp, "attack"), 0.6f }, { fx (Fx::comp, "release"), 80 }, { fx (Fx::eq, "on"), 1 }, { fx (Fx::eq, "highgain"), 5 }, { fx (Fx::eq, "highfreq"), 2400 }, { fx (Fx::eq, "lowgain"), -2 }, { fx (Fx::eq, "lowfreq"), 180 },
        { fx (Fx::drive, "on"), 1 }, { fx (Fx::drive, "type"), is (DriveType::crush) }, { fx (Fx::drive, "amount"), 0 }, { fx (Fx::drive, "tone"), 15 }, { fx (Fx::drive, "mix"), 60 },
        { fx (Fx::delay, "on"), 1 }, { fx (Fx::delay, "type"), is (DelayType::tape) }, { fx (Fx::delay, "div"), div ("1/8 D") }, { fx (Fx::delay, "feedback"), 42 }, { fx (Fx::delay, "tone"), -5 }, { fx (Fx::delay, "width"), 80 }, { fx (Fx::delay, "duck"), 35 }, { fx (Fx::delay, "mix"), 0 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), is (ReverbType::spring) }, { fx (Fx::reverb, "decay"), 2.2f }, { fx (Fx::reverb, "size"), 45 }, { fx (Fx::reverb, "predelay"), 8 }, { fx (Fx::reverb, "tone"), 5 }, { fx (Fx::reverb, "duck"), 20 }, { fx (Fx::reverb, "mix"), 3 },
        { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 105 }, { fx (Fx::width, "mono"), 180 },
        { macro (0), 30 }, { macro (1), 20 }, { macro (2), 18 }, { macro (3), 35 }, { macro (4), 30 }, { macro (5), 40 },
        { voice ("voices"), 10 }, { voice ("vel"), 65 }, { voice ("drift"), 12 }, { voice ("quality"), 0 }, { voice ("warmth"), 35 }, { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low12) }, { f (1, "from"), 1 }, { f (1, "cutoff"), 900 }, { f (1, "keys"), 40 }, { f (1, "reso"), 0 }, { ids::outGain, 1 } },
        [] (State& state)
        {
            for (int i : { 0, 2 }) content (state, i, nullptr, nullptr, "Thumb Piano");
            content (state, 1, nullptr, nullptr, "Vinyl Haze");
            macros (state, { "Box", "Worn", "Dust", "Echo", "Space", "Tin" });
            for (int i : { 0, 2 }) route (state, srcLfo + 0, s (i, "fine"), 5, true);
            route (state, srcRandom, s (0, "pan"), 32, true);
            route (state, srcRandom, s (2, "pan"), -60, true);
            route (state, srcMacro + 0, f (0, "mix"), 60);
            route (state, srcMacro + 0, f (0, "reso"), 35);
            route (state, srcMacro + 1, fx (Fx::drive, "amount"), 66);
            route (state, srcMacro + 1, fx (Fx::drive, "mix"), 40);
            route (state, srcMacro + 2, s (1, "level"), 62);
            route (state, srcMacro + 3, fx (Fx::delay, "mix"), 48);
            route (state, srcMacro + 4, fx (Fx::reverb, "mix"), 45);
            route (state, srcMacro + 5, s (2, "level"), 46);
            route (state, srcVelocity, s (2, "level"), 50);
            route (state, srcVelocity, f (0, "mix"), 12);
            route (state, srcWheel, l (0, "rate"), 22);
            for (int i : { 0, 2 }) route (state, srcWheel, s (i, "fine"), -9);          // a thumb on the reel
            route (state, srcVelocity, f (1, "cutoff"), 40);
        });

    // a bright piano for a loud room: struck wires that lose their top, the body of a recording under them, pressed hard. The room comes up between the
    // chords, and the wheel closes the door to it
    manager.addFactoryPreset ("Club Ivory", "Keys", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "level"), 72 }, { s (0, "pos"), 66 }, { s (0, "unison"), 3 }, { s (0, "detune"), 16 }, { s (0, "blend"), 55 }, { s (0, "random"), 60 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::sample) }, { s (1, "level"), 50 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::spectral) }, { s (2, "oct"), 1 }, { s (2, "pos"), 0 }, { s (2, "level"), 10 }, { s (2, "route"), is (Route::filter2) },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 1000 }, { f (0, "keys"), 50 }, { f (0, "reso"), 0 }, { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low24) }, { f (1, "cutoff"), 80 }, { f (1, "keys"), 60 }, { f (1, "reso"), 0 },
        { e (0, "a"), 0 }, { e (0, "d"), 4000 }, { e (0, "dc"), -75 }, { e (0, "s"), 0 }, { e (0, "r"), 160 }, { e (1, "a"), 0 }, { e (1, "d"), 1300 }, { e (1, "s"), 0 }, { e (2, "a"), 0 }, { e (2, "d"), 120 }, { e (2, "s"), 0 },
        { fx (Fx::eq, "on"), 1 }, { fx (Fx::eq, "lowgain"), -5 }, { fx (Fx::eq, "lowfreq"), 220 }, { fx (Fx::eq, "midgain"), 3 }, { fx (Fx::eq, "midfreq"), 2000 }, { fx (Fx::eq, "highgain"), 1 }, { fx (Fx::eq, "highfreq"), 6000 },
        { fx (Fx::comp, "on"), 1 }, { fx (Fx::comp, "amount"), 46 }, { fx (Fx::comp, "attack"), 0.5f }, { fx (Fx::comp, "release"), 100 },
        { fx (Fx::chorus, "on"), 1 }, { fx (Fx::chorus, "type"), is (ChorusType::dimension) }, { fx (Fx::chorus, "rate"), 0.4f }, { fx (Fx::chorus, "depth"), 45 }, { fx (Fx::chorus, "delay"), 10 }, { fx (Fx::chorus, "mix"), 0 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), is (ReverbType::hall) }, { fx (Fx::reverb, "decay"), 2.6f }, { fx (Fx::reverb, "size"), 70 }, { fx (Fx::reverb, "predelay"), 28 }, { fx (Fx::reverb, "tone"), 0 }, { fx (Fx::reverb, "duck"), 60 }, { fx (Fx::reverb, "mix"), 5 },
        { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 105 }, { fx (Fx::width, "mono"), 140 },
        { macro (0), 50 }, { macro (1), 45 }, { macro (2), 30 }, { macro (3), 40 }, { macro (4), 45 },
        { voice ("voices"), 12 }, { voice ("vel"), 55 }, { voice ("drift"), 8 }, { voice ("warmth"), 38 }, { ids::outGain, -1.9f } },
        [] (State& state)
        {
            content (state, 0, "Struck Wire", nullptr, nullptr);
            content (state, 1, nullptr, nullptr, "Felt Room");
            content (state, 2, nullptr, "Frozen Keys", nullptr);
            macros (state, { "Bright", "Punch", "Wide", "Decay", "Space" });
            route (state, srcEnv + 1, s (0, "pos"), -40);
            route (state, srcEnv + 2, f (1, "cutoff"), 70);
            route (state, srcVelocity, s (0, "pos"), -20);
            route (state, srcVelocity, f (0, "cutoff"), 28);
            route (state, srcVelocity, s (2, "level"), 30);
            route (state, srcMacro + 0, f (0, "cutoff"), 26);
            route (state, srcMacro + 0, fx (Fx::eq, "highgain"), 14);
            route (state, srcMacro + 1, fx (Fx::comp, "amount"), 52);
            route (state, srcMacro + 1, s (2, "level"), 48);
            route (state, srcMacro + 2, s (0, "detune"), 40);
            route (state, srcMacro + 2, s (0, "blend"), 40);
            route (state, srcMacro + 2, fx (Fx::chorus, "mix"), 62);
            route (state, srcMacro + 3, e (0, "d"), 18);
            route (state, srcMacro + 3, e (0, "r"), 24);
            route (state, srcMacro + 4, fx (Fx::reverb, "mix"), 46);
            route (state, srcWheel, f (0, "cutoff"), -38);
            route (state, srcWheel, f (0, "reso"), 35);
            route (state, srcWheel, fx (Fx::reverb, "mix"), 18);
            route (state, srcMacro + 2, fx (Fx::chorus, "depth"), 30);
        });

    // a funky keyboard of strings and rubber, picked up on the left and on the right: the harder it is struck, the further the band sweeps
    manager.addFactoryPreset ("Elastic Clavier", "Keys", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "level"), 80 }, { s (0, "pos"), 45 }, { s (0, "random"), 0 }, { s (0, "pan"), -45 }, { s (0, "w1t"), is (Warp::squeeze) }, { s (0, "w1"), 10 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "level"), 62 }, { s (1, "pos"), 5 }, { s (1, "random"), 0 }, { s (1, "pan"), 55 }, { s (1, "fine"), 6 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::sample) }, { s (2, "route"), is (Route::direct) }, { s (2, "pos"), 0 }, { s (2, "end"), 5 }, { s (2, "oct"), 1 }, { s (2, "level"), 0 },
        { f (0, "type"), is (FilterType::band12) }, { f (0, "cutoff"), 260 }, { f (0, "keys"), 45 }, { f (0, "reso"), 32 }, { f (0, "mix"), 72 },
        { e (0, "a"), 0 }, { e (0, "d"), 2200 }, { e (0, "s"), 0 }, { e (0, "r"), 55 }, { e (0, "dc"), -80 }, { e (1, "a"), 6 }, { e (1, "d"), 320 }, { e (1, "s"), 0 },
        { fx (Fx::drive, "on"), 1 }, { fx (Fx::drive, "type"), is (DriveType::diode) }, { fx (Fx::drive, "amount"), 10 },
        { fx (Fx::phaser, "on"), 1 }, { fx (Fx::phaser, "rate"), 0.45f }, { fx (Fx::phaser, "depth"), 62 }, { fx (Fx::phaser, "centre"), 1400 }, { fx (Fx::phaser, "feedback"), 45 }, { fx (Fx::phaser, "mix"), 0 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), is (ReverbType::room) }, { fx (Fx::reverb, "decay"), 0.8f }, { fx (Fx::reverb, "size"), 45 }, { fx (Fx::reverb, "predelay"), 8 }, { fx (Fx::reverb, "tone"), 10 }, { fx (Fx::reverb, "duck"), 0 }, { fx (Fx::reverb, "mix"), 11 },
        { fx (Fx::eq, "on"), 1 }, { fx (Fx::eq, "lowgain"), 3 }, { fx (Fx::eq, "lowfreq"), 160 }, { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 130 }, { fx (Fx::width, "mono"), 160 },
        { macro (0), 35 }, { macro (1), 40 }, { macro (2), 25 }, { macro (3), 20 }, { macro (4), 25 },
        { voice ("voices"), 10 }, { voice ("vel"), 55 }, { voice ("drift"), 9 }, { voice ("warmth"), 35 }, { ids::outGain, -4.3f } },
        [] (State& state)
        {
            content (state, 0, "Pulse Width", nullptr, nullptr);
            content (state, 1, "Struck Wire", nullptr, nullptr);
            content (state, 2, nullptr, nullptr, "Nylon Garden");
            macros (state, { "Open", "Wah", "Ring", "Phase", "Grit" });
            route (state, srcEnv + 1, f (0, "cutoff"), 22);
            route (state, srcEnv + 1, s (0, "fine"), 6);
            route (state, srcVelocity, f (0, "cutoff"), 17);
            route (state, srcVelocity, s (0, "w1"), 14);
            route (state, srcVelocity, s (2, "level"), 48);
            route (state, srcWheel, f (0, "cutoff"), 9);
            route (state, srcWheel, f (0, "reso"), 30);
            route (state, srcWheel, fx (Fx::phaser, "mix"), 22);
            route (state, srcWheel, ids::outGain, 5);
            route (state, srcMacro + 0, f (0, "cutoff"), 11);
            route (state, srcMacro + 0, f (0, "mix"), -14);
            route (state, srcMacro + 0, ids::outGain, 4);
            route (state, srcMacro + 1, f (0, "reso"), 50);
            route (state, srcMacro + 1, f (0, "mix"), 18);
            route (state, srcMacro + 1, ids::outGain, -3);
            route (state, srcMacro + 2, e (0, "d"), 28);
            route (state, srcMacro + 2, e (0, "r"), 22);
            route (state, srcMacro + 3, fx (Fx::phaser, "mix"), 45);
            route (state, srcMacro + 4, fx (Fx::drive, "amount"), 60);
            route (state, srcMacro + 2, ids::outGain, -5);
        });

    // the keys of an old game: steps instead of a wave, two channels left and right, a blip up before each note, and its echo from the other side of the room
    manager.addFactoryPreset ("Pixel Parlour", "Keys", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "level"), 58 }, { s (0, "pos"), 14 }, { s (0, "random"), 0 }, { s (0, "pan"), -35 }, { s (0, "phase"), 90 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "oct"), 2 }, { s (1, "level"), 0 }, { s (1, "pos"), 20 }, { s (1, "random"), 0 }, { s (1, "route"), is (Route::filter2) },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::wavetable) }, { s (2, "level"), 48 }, { s (2, "pos"), 20 }, { s (2, "fine"), 7 }, { s (2, "random"), 0 }, { s (2, "pan"), 45 }, { s (2, "phase"), 200 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 2600 }, { f (0, "keys"), 50 }, { f (0, "reso"), 0 }, { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low24) }, { f (1, "cutoff"), 30 }, { f (1, "keys"), 100 }, { f (1, "reso"), 0 },
        { e (0, "a"), 0 }, { e (0, "d"), 700 }, { e (0, "s"), 30 }, { e (0, "r"), 60 }, { e (0, "dc"), 0 }, { e (1, "a"), 0 }, { e (1, "h"), 60 }, { e (1, "d"), 30 }, { e (1, "s"), 0 }, { e (2, "a"), 0 }, { e (2, "d"), 380 }, { e (2, "s"), 0 },
        { l (0, "shape"), is (LfoShape::triangle) }, { l (0, "sync"), 0 }, { l (0, "rate"), 6.2f }, { l (0, "delay"), 260 }, { l (0, "rise"), 200 }, { l (1, "sync"), 0 }, { l (1, "rate"), 1.7f },
        { fx (Fx::drive, "on"), 1 }, { fx (Fx::drive, "type"), is (DriveType::crush) }, { fx (Fx::drive, "amount"), 0 }, { fx (Fx::drive, "mix"), 70 },
        { fx (Fx::delay, "on"), 1 }, { fx (Fx::delay, "type"), is (DelayType::clean) }, { fx (Fx::delay, "div"), div ("1/8") }, { fx (Fx::delay, "feedback"), 38 }, { fx (Fx::delay, "tone"), -12 }, { fx (Fx::delay, "width"), 100 }, { fx (Fx::delay, "duck"), 20 }, { fx (Fx::delay, "mix"), 0 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), is (ReverbType::ambience) }, { fx (Fx::reverb, "decay"), 0.7f }, { fx (Fx::reverb, "size"), 45 }, { fx (Fx::reverb, "predelay"), 6 }, { fx (Fx::reverb, "tone"), 0 }, { fx (Fx::reverb, "duck"), 0 }, { fx (Fx::reverb, "mix"), 12 },
        { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 105 }, { fx (Fx::width, "mono"), 160 },
        { macro (0), 15 }, { macro (1), 45 }, { macro (2), 10 }, { macro (3), 40 }, { macro (4), 35 },
        { voice ("voices"), 8 }, { voice ("vel"), 42 }, { voice ("drift"), 0 }, { voice ("warmth"), 40 }, { voice ("quality"), 0 }, { fx (Fx::comp, "on"), 1 }, { fx (Fx::comp, "amount"), 30 }, { fx (Fx::comp, "attack"), 1 }, { fx (Fx::comp, "release"), 80 }, { ids::outGain, 0 } },
        [] (State& state)
        {
            for (int i : { 0, 1, 2 }) content (state, i, "Chip Steps", nullptr, nullptr);
            shape (state, 1, { { 0, 0, 0 }, { 0.24f, 0, 0 }, { 0.25f, 0.5f, 0 }, { 0.49f, 0.5f, 0 }, { 0.5f, 1, 0 }, { 0.74f, 1, 0 }, { 0.75f, 0.5f, 0 }, { 1, 0.5f, 0 } });
            macros (state, { "Steps", "Blip", "Crush", "Length", "Echo" });
            route (state, srcEnv + 1, f (1, "cutoff"), 82);
            route (state, srcEnv + 2, f (0, "cutoff"), 18);
            route (state, srcVelocity, f (0, "cutoff"), 14);
            for (int i : { 0, 2 })
            {
                route (state, srcLfo + 0, s (i, "fine"), 6, true);
                route (state, srcLfo + 1, s (i, "pos"), i == 0 ? 7.0f : -7.0f, true);
                route (state, srcVelocity, s (i, "pos"), 10);
                route (state, srcWheel, s (i, "pos"), 45);
                route (state, srcMacro + 0, s (i, "pos"), 74);
            }
            route (state, srcMacro + 0, ids::outGain, -6);
            route (state, srcMacro + 1, s (1, "level"), 82);
            route (state, srcMacro + 1, ids::outGain, -4.5f);
            route (state, srcMacro + 2, fx (Fx::drive, "amount"), 60);
            route (state, srcMacro + 3, e (0, "d"), 30);
            route (state, srcMacro + 3, e (0, "s"), 50);
            route (state, srcMacro + 3, e (0, "r"), 20);
            route (state, srcMacro + 4, fx (Fx::delay, "mix"), 48);
        });

    // a plucked note, and a cloud of its own grains that comes up behind it when it is held and rocks from side to side like boats on a pond
    manager.addFactoryPreset ("Folded Boats", "Keys", List {
        { s (0, "type"), is (SourceType::sample) }, { s (0, "level"), 76 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::granular) }, { s (1, "oct"), 1 }, { s (1, "pos"), 16 }, { s (1, "size"), 190 }, { s (1, "spray"), 25 }, { s (1, "grains"), 10 }, { s (1, "level"), 24 }, { s (1, "route"), is (Route::filter2) },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::granular) }, { s (2, "pos"), 30 }, { s (2, "size"), 260 }, { s (2, "spray"), 30 }, { s (2, "grains"), 10 }, { s (2, "level"), 20 }, { s (2, "route"), is (Route::filter2) },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 560 }, { f (0, "keys"), 38 }, { f (0, "reso"), 0 }, { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low12) }, { f (1, "cutoff"), 50 }, { f (1, "keys"), 40 }, { f (1, "reso"), 5 },
        { e (0, "a"), 0 }, { e (0, "s"), 100 }, { e (0, "r"), 1000 }, { e (1, "a"), 1100 }, { e (1, "ac"), -35 }, { e (1, "d"), 1 }, { e (1, "s"), 100 }, { e (1, "r"), 1300 },
        { l (0, "shape"), is (LfoShape::sine) }, { l (0, "sync"), 0 }, { l (0, "rate"), 0.31f }, { l (0, "voice"), 1 }, { l (0, "mode"), is (LfoMode::retrigger) }, { l (1, "shape"), is (LfoShape::sine) }, { l (1, "sync"), 0 }, { l (1, "rate"), 0.22f }, { l (1, "phase"), 140 },
        { fx (Fx::comp, "on"), 1 }, { fx (Fx::comp, "amount"), 35 }, { fx (Fx::comp, "attack"), 1.5f }, { fx (Fx::comp, "release"), 90 },
        { fx (Fx::eq, "on"), 1 }, { fx (Fx::eq, "highgain"), 9 }, { fx (Fx::eq, "highfreq"), 2500 },
        { fx (Fx::delay, "on"), 1 }, { fx (Fx::delay, "type"), is (DelayType::cloud) }, { fx (Fx::delay, "div"), div ("1/4 D") }, { fx (Fx::delay, "feedback"), 50 }, { fx (Fx::delay, "tone"), 0 }, { fx (Fx::delay, "width"), 85 }, { fx (Fx::delay, "duck"), 30 }, { fx (Fx::delay, "mix"), 0 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), is (ReverbType::bloom) }, { fx (Fx::reverb, "decay"), 4.5f }, { fx (Fx::reverb, "size"), 80 }, { fx (Fx::reverb, "predelay"), 10 }, { fx (Fx::reverb, "tone"), 10 }, { fx (Fx::reverb, "duck"), 30 }, { fx (Fx::reverb, "mix"), 5 },
        { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 100 }, { fx (Fx::width, "mono"), 140 },
        { macro (0), 58 }, { macro (1), 50 }, { macro (2), 30 }, { macro (3), 30 }, { macro (4), 30 }, { macro (5), 40 },
        { voice ("voices"), 10 }, { voice ("vel"), 60 }, { voice ("drift"), 12 }, { voice ("quality"), 0 }, { voice ("warmth"), 30 }, { ids::outGain, 2.6f } },
        [] (State& state)
        {
            for (int i : { 0, 1, 2 }) content (state, i, nullptr, nullptr, "Nylon Garden");
            macros (state, { "Open", "Cloud", "Octave", "Scatter", "Echo", "Space" });
            route (state, srcEnv + 1, f (1, "cutoff"), 68);
            route (state, srcLfo + 0, s (1, "pan"), 60, true);
            route (state, srcLfo + 1, s (2, "pan"), -50, true);
            route (state, srcLfo + 0, s (1, "fine"), 2.5f, true);
            route (state, srcLfo + 1, s (2, "fine"), 2, true);
            route (state, srcVelocity, f (0, "cutoff"), 46);
            route (state, srcMacro + 0, f (0, "cutoff"), 44);
            route (state, srcMacro + 0, f (1, "cutoff"), 14);
            route (state, srcMacro + 1, s (2, "level"), 80);
            route (state, srcMacro + 1, ids::outGain, -4);
            route (state, srcMacro + 2, s (1, "level"), 80);
            route (state, srcMacro + 2, ids::outGain, -4);
            route (state, srcMacro + 3, s (1, "spray"), 70);
            route (state, srcMacro + 3, s (2, "spray"), 65);
            route (state, srcMacro + 3, s (1, "size"), -34);
            route (state, srcMacro + 3, s (2, "size"), -34);
            route (state, srcMacro + 4, fx (Fx::delay, "mix"), 55);
            route (state, srcMacro + 5, fx (Fx::reverb, "mix"), 58);
            route (state, srcWheel, s (1, "level"), 40);
            route (state, srcWheel, e (1, "a"), -20);
            route (state, srcVelocity, f (1, "cutoff"), 14);
            route (state, srcVelocity, s (1, "level"), 20);
            route (state, srcPressure, s (1, "level"), 30);
        });
}

} // namespace stsynth::presets
