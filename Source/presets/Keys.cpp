#include "Kit.h"

namespace stsynth::presets
{

using ids::fx; using ids::macro; using ids::sub; using ids::voice;

namespace
{
enum Reverb { room, chamber, plate, hall, cathedral, spring, ambience, bloom };

/** Makes a wavetable stay at one pitch whatever key is played (note: 60 semitones of the 96 that Coarse has): a slow sine whose
    depth, as the carrier of a ring or FM warp, can be turned. With octave -4 and Coarse at 0 it runs at 16.35 Hz. */
void ignoreKeys (State& state, int source) { route (state, srcNote, s (source, "coarse"), -62.5f); }
}

void addKeys (st::PresetManager& manager)
{
    // a felt piano, close: the recording, and the thump and felt of the hammer, which its own filter lets die away
    manager.addFactoryPreset ("Quiet Hammers", "Keys", List {
        { s (0, "type"), is (SourceType::sample) }, { s (0, "level"), 84 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::sample) }, { s (1, "route"), is (Route::filter2) }, { s (1, "keys"), 0 }, { s (1, "pos"), 3 }, { s (1, "end"), 12 }, { s (1, "level"), 15 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 260 }, { f (0, "keys"), 55 }, { f (0, "reso"), 0 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low24) }, { f (1, "cutoff"), 90 }, { f (1, "reso"), 0 },
        { e (0, "a"), 1 }, { e (0, "s"), 100 }, { e (0, "r"), 260 }, { e (1, "a"), 0 }, { e (1, "d"), 110 }, { e (1, "s"), 0 },
        { fx (Fx::drive, "on"), 1 }, { fx (Fx::drive, "type"), is (DriveType::tape) }, { fx (Fx::drive, "amount"), 8 }, { fx (Fx::drive, "mix"), 80 },
        { fx (Fx::chorus, "on"), 1 }, { fx (Fx::chorus, "rate"), 0.35f }, { fx (Fx::chorus, "depth"), 55 }, { fx (Fx::chorus, "delay"), 12 }, { fx (Fx::chorus, "mix"), 0 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), chamber }, { fx (Fx::reverb, "decay"), 2.2f }, { fx (Fx::reverb, "size"), 55 }, { fx (Fx::reverb, "tone"), -25 }, { fx (Fx::reverb, "mix"), 6 },
        { fx (Fx::eq, "on"), 1 }, { fx (Fx::eq, "lowgain"), -2 }, { fx (Fx::eq, "lowfreq"), 160 }, { fx (Fx::eq, "highfreq"), 2600 },
        { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 100 }, { fx (Fx::width, "mono"), 140 },
        { macro (0), 45 }, { macro (1), 40 }, { macro (2), 25 }, { macro (3), 10 }, { macro (4), 30 }, { macro (5), 20 },
        { voice ("voices"), 12 }, { voice ("vel"), 75 }, { voice ("drift"), 6 }, { voice ("quality"), 0 }, { ids::outGain, -3.5f } },
        [] (State& state)
        {
            content (state, 0, nullptr, nullptr, "Felt Room");
            content (state, 1, nullptr, nullptr, "Vinyl Haze");
            macros (state, { "Open", "Hammer", "Warmth", "Wow", "Space", "Tail" });
            route (state, srcVelocity, f (0, "cutoff"), 18);
            route (state, srcVelocity, s (1, "level"), 14);
            route (state, srcEnv + 1, f (1, "cutoff"), 48);
            route (state, srcMacro + 0, f (0, "cutoff"), 54);
            route (state, srcMacro + 0, fx (Fx::eq, "highgain"), 26);
            route (state, srcMacro + 1, s (1, "level"), 78);
            route (state, srcMacro + 2, fx (Fx::drive, "amount"), 45);
            route (state, srcMacro + 2, fx (Fx::eq, "lowgain"), 14);
            route (state, srcMacro + 3, fx (Fx::chorus, "mix"), 75);
            route (state, srcMacro + 4, fx (Fx::reverb, "mix"), 45);
            route (state, srcMacro + 5, e (0, "r"), 62);
            route (state, srcWheel, fx (Fx::chorus, "mix"), 50);
        });

    // an electric piano: left and right are ringed with two slow sines half a round apart, so that Sway turns the depth of a true stereo tremolo
    manager.addFactoryPreset ("Late Lounge", "Keys", List {
        { s (0, "type"), is (SourceType::sample) }, { s (0, "pan"), -100 }, { s (0, "level"), 70 }, { s (0, "w1t"), is (Warp::ringC) }, { s (0, "w2t"), is (Warp::drive) },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::sample) }, { s (1, "pan"), 100 }, { s (1, "level"), 70 }, { s (1, "w1t"), is (Warp::ringD) }, { s (1, "w2t"), is (Warp::drive) },
        { s (2, "type"), is (SourceType::wavetable) }, { s (2, "oct"), -4 }, { s (2, "coarse"), -20 }, { s (2, "random"), 0 }, { s (2, "phase"), 90 },
        { s (3, "type"), is (SourceType::wavetable) }, { s (3, "oct"), -4 }, { s (3, "coarse"), -20 }, { s (3, "random"), 0 }, { s (3, "phase"), 270 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 230 }, { f (0, "keys"), 50 }, { f (0, "reso"), 0 },
        { e (0, "a"), 1 }, { e (0, "s"), 100 }, { e (0, "r"), 160 },
        { fx (Fx::phaser, "on"), 1 }, { fx (Fx::phaser, "rate"), 0.3f }, { fx (Fx::phaser, "depth"), 55 }, { fx (Fx::phaser, "centre"), 900 }, { fx (Fx::phaser, "feedback"), 35 }, { fx (Fx::phaser, "mix"), 0 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), plate }, { fx (Fx::reverb, "decay"), 1.6f }, { fx (Fx::reverb, "size"), 45 }, { fx (Fx::reverb, "mix"), 4 },
        { fx (Fx::eq, "on"), 1 }, { fx (Fx::eq, "lowgain"), -2 }, { fx (Fx::eq, "highgain"), 1.5f }, { fx (Fx::eq, "highfreq"), 2600 }, { fx (Fx::comp, "on"), 1 }, { fx (Fx::comp, "amount"), 30 }, { fx (Fx::comp, "attack"), 18 },
        { macro (0), 30 }, { macro (1), 35 }, { macro (2), 0 }, { macro (3), 45 }, { macro (4), 25 },
        { voice ("voices"), 12 }, { voice ("vel"), 65 }, { voice ("drift"), 5 }, { ids::outGain, -4.3f } },
        [] (State& state)
        {
            for (int side : { 0, 1 })
            {
                content (state, side, nullptr, nullptr, "Amber Keys");
                route (state, srcVelocity, s (side, "w2"), 26);
                route (state, srcMacro + 0, s (side, "w2"), 45);
                route (state, srcMacro + 1, s (side, "w1"), 38);
                route (state, srcWheel, s (side, "w1"), 24);
            }
            for (int slow : { 2, 3 }) { content (state, slow, "Basic Shapes", nullptr, nullptr); ignoreKeys (state, slow); }
            macros (state, { "Bark", "Sway", "Phase", "Open", "Space" });
            route (state, srcVelocity, f (0, "cutoff"), 14);
            route (state, srcMacro + 2, fx (Fx::phaser, "mix"), 60);
            route (state, srcMacro + 3, f (0, "cutoff"), 56);
            route (state, srcMacro + 3, fx (Fx::eq, "highgain"), 26);
            route (state, srcMacro + 4, fx (Fx::reverb, "mix"), 38);
        });

    // digital tines: a sine bent by one fourteen times as fast, which dies soon, and by one of its own pitch, which stays
    manager.addFactoryPreset ("Neon Tines", "Keys", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "level"), 72 }, { s (0, "random"), 0 }, { s (0, "pan"), -25 }, { s (0, "fine"), -1 }, { s (0, "w1t"), is (Warp::fmB) }, { s (0, "w2t"), is (Warp::fmC) }, { s (0, "w2"), 5 },
        { s (1, "type"), is (SourceType::wavetable) }, { s (1, "oct"), 3 }, { s (1, "semi"), 9 }, { s (1, "fine"), 69 }, { s (1, "random"), 0 },
        { s (2, "type"), is (SourceType::wavetable) }, { s (2, "random"), 0 },
        { s (3, "on"), 1 }, { s (3, "type"), is (SourceType::wavetable) }, { s (3, "level"), 50 }, { s (3, "random"), 0 }, { s (3, "phase"), 60 }, { s (3, "pan"), 25 }, { s (3, "fine"), 3 }, { s (3, "w1t"), is (Warp::fmC) }, { s (3, "w1"), 4 },
        { f (0, "on"), 0 },
        { e (0, "a"), 1 }, { e (0, "d"), 7000 }, { e (0, "s"), 0 }, { e (0, "r"), 220 }, { e (0, "dc"), -70 }, { e (1, "a"), 0 }, { e (1, "d"), 700 }, { e (1, "s"), 0 }, { e (2, "a"), 0 }, { e (2, "d"), 2600 }, { e (2, "s"), 0 },
        { fx (Fx::comp, "on"), 1 }, { fx (Fx::comp, "amount"), 35 }, { fx (Fx::comp, "attack"), 0.6f }, { fx (Fx::comp, "release"), 70 },
        { fx (Fx::chorus, "on"), 1 }, { fx (Fx::chorus, "rate"), 0.7f }, { fx (Fx::chorus, "depth"), 45 }, { fx (Fx::chorus, "delay"), 7 }, { fx (Fx::chorus, "mix"), 5 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), plate }, { fx (Fx::reverb, "decay"), 2.4f }, { fx (Fx::reverb, "tone"), 15 }, { fx (Fx::reverb, "mix"), 5 },
        { macro (0), 50 }, { macro (1), 25 }, { macro (2), 45 }, { macro (3), 45 }, { macro (4), 30 },
        { voice ("voices"), 12 }, { voice ("vel"), 65 }, { voice ("drift"), 4 }, { ids::outGain, -0.5f } },
        [] (State& state)
        {
            for (int i = 0; i < kNumSources; ++i) content (state, i, "Basic Shapes", nullptr, nullptr);
            macros (state, { "Tine", "Body", "Shimmer", "Decay", "Space" });
            route (state, srcEnv + 1, s (0, "w1"), 16);
            route (state, srcEnv + 2, s (0, "w2"), 12);
            route (state, srcEnv + 2, s (3, "w1"), 14);
            route (state, srcVelocity, s (0, "w1"), 9);
            route (state, srcVelocity, s (0, "w2"), 12);
            route (state, srcVelocity, s (3, "w1"), 10);
            route (state, srcNote, s (0, "w1"), -12);
            route (state, srcNote, e (0, "d"), -10);
            route (state, srcMacro + 0, s (0, "w1"), 14);
            route (state, srcMacro + 1, s (0, "w2"), 26);
            route (state, srcMacro + 1, s (3, "w1"), 26);
            route (state, srcMacro + 1, ids::outGain, -4);
            route (state, srcMacro + 2, fx (Fx::chorus, "mix"), 60);
            route (state, srcMacro + 3, e (0, "d"), 30);
            route (state, srcMacro + 3, e (0, "r"), 32);
            route (state, srcMacro + 4, fx (Fx::reverb, "mix"), 42);
            route (state, srcWheel, s (0, "w2"), 14);
            route (state, srcWheel, s (3, "w1"), 14);
        });

    // an organ with turning horns: the wheel brings them from slow to fast. What is struck, the third harmonic and the click, goes through a filter that closes
    manager.addFactoryPreset ("Sunday Wheels", "Keys", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "level"), 60 }, { s (0, "pos"), 0 }, { s (0, "random"), 100 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "oct"), 1 }, { s (1, "semi"), 7 }, { s (1, "route"), is (Route::filter2) }, { s (1, "level"), 0 }, { s (1, "random"), 0 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::sample) }, { s (2, "route"), is (Route::filter2) }, { s (2, "keys"), 0 }, { s (2, "pos"), 6 }, { s (2, "end"), 9 }, { s (2, "w1t"), is (Warp::lowCut) }, { s (2, "w1"), 46 }, { s (2, "level"), 10 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 4200 }, { f (0, "reso"), 0 }, { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low24) }, { f (1, "cutoff"), 40 }, { f (1, "keys"), 60 }, { f (1, "reso"), 0 },
        { e (0, "a"), 0 }, { e (0, "s"), 100 }, { e (0, "r"), 35 }, { e (1, "a"), 0 }, { e (1, "d"), 420 }, { e (1, "s"), 0 }, { e (1, "dc"), -20 },
        { l (0, "shape"), is (LfoShape::sine) }, { l (0, "sync"), 0 }, { l (0, "rate"), 0.7f }, { l (0, "mode"), 1 }, { l (0, "voice"), 0 }, { l (0, "stereo"), 60 },
        { fx (Fx::drive, "on"), 1 }, { fx (Fx::drive, "type"), is (DriveType::tube) }, { fx (Fx::drive, "amount"), 6 }, { fx (Fx::chorus, "on"), 1 }, { fx (Fx::chorus, "rate"), 0.6f }, { fx (Fx::chorus, "depth"), 30 }, { fx (Fx::chorus, "delay"), 4 }, { fx (Fx::chorus, "mix"), 35 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), room }, { fx (Fx::reverb, "decay"), 1.2f }, { fx (Fx::reverb, "size"), 50 }, { fx (Fx::reverb, "mix"), 4 },
        { macro (0), 15 }, { macro (1), 50 }, { macro (2), 30 }, { macro (3), 10 }, { macro (4), 25 }, { macro (5), 30 },
        { voice ("voices"), 12 }, { voice ("vel"), 12 }, { voice ("drift"), 3 }, { ids::outGain, -4.5f } },
        [] (State& state)
        {
            content (state, 0, "Wheel Organ", nullptr, nullptr);
            content (state, 1, "Basic Shapes", nullptr, nullptr);
            content (state, 2, nullptr, nullptr, "Vinyl Haze");
            macros (state, { "Bars", "Punch", "Click", "Rotor", "Grit", "Space" });
            route (state, srcLfo + 0, s (0, "level"), 11, true);
            route (state, srcLfo + 0, s (0, "fine"), 2.5f, true);
            route (state, srcLfo + 0, f (0, "cutoff"), 8, true);
            route (state, srcEnv + 1, f (1, "cutoff"), 75);
            route (state, srcMacro + 0, s (0, "pos"), 100);
            route (state, srcMacro + 1, s (1, "level"), 80);
            route (state, srcMacro + 2, s (2, "level"), 90);
            route (state, srcMacro + 3, l (0, "rate"), 25);
            route (state, srcMacro + 3, fx (Fx::chorus, "rate"), 40);
            route (state, srcMacro + 3, fx (Fx::chorus, "mix"), 40);
            route (state, srcMacro + 4, fx (Fx::drive, "amount"), 65);
            route (state, srcMacro + 5, fx (Fx::reverb, "mix"), 40);
            route (state, srcWheel, l (0, "rate"), 25);
            route (state, srcWheel, fx (Fx::chorus, "rate"), 40);
            route (state, srcVelocity, s (2, "level"), 10);
        });

    // pipes in a stone room: each stop speaks with its chiff, the breath at the start of the spectrum
    manager.addFactoryPreset ("Stone Chapel", "Keys", List {
        { s (0, "type"), is (SourceType::spectral) }, { s (0, "level"), 62 }, { s (0, "pos"), 4 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::spectral) }, { s (1, "oct"), 1 }, { s (1, "fine"), 3 }, { s (1, "level"), 34 }, { s (1, "pos"), 4 }, { s (1, "pan"), 30 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::spectral) }, { s (2, "oct"), 2 }, { s (2, "fine"), -3 }, { s (2, "level"), 0 }, { s (2, "pos"), 10 }, { s (2, "pan"), -30 },
        { s (3, "on"), 1 }, { s (3, "type"), is (SourceType::spectral) }, { s (3, "level"), 0 }, { s (3, "pos"), 45 }, { s (3, "pan"), 15 },
        { sub ("on"), 1 }, { sub ("level"), 20 }, { sub ("route"), is (Route::filter1) },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 1700 }, { f (0, "keys"), 40 }, { f (0, "reso"), 0 },
        { e (0, "a"), 35 }, { e (0, "s"), 100 }, { e (0, "r"), 170 }, { e (1, "a"), 140 }, { e (1, "d"), 1 }, { e (1, "s"), 100 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), cathedral }, { fx (Fx::reverb, "decay"), 4.5f }, { fx (Fx::reverb, "size"), 85 }, { fx (Fx::reverb, "predelay"), 30 }, { fx (Fx::reverb, "tone"), -10 }, { fx (Fx::reverb, "mix"), 5 },
        { macro (0), 35 }, { macro (1), 0 }, { macro (2), 30 }, { macro (3), 50 }, { macro (4), 45 },
        { voice ("voices"), 12 }, { voice ("vel"), 25 }, { voice ("drift"), 14 }, { voice ("spread"), 25 }, { voice ("quality"), 0 }, { ids::outGain, -4 } },
        [] (State& state)
        {
            for (int stop : { 0, 1, 2 }) { content (state, stop, nullptr, "Hollow Pipe", nullptr); route (state, srcEnv + 1, s (stop, "pos"), 55); }
            content (state, 3, nullptr, "Reed Garden", nullptr);
            macros (state, { "Stops", "Reed", "Pedal", "Swell", "Space" });
            route (state, srcMacro + 0, s (1, "level"), 34);
            route (state, srcMacro + 0, s (2, "level"), 48);
            route (state, srcMacro + 0, ids::outGain, -5);
            route (state, srcMacro + 1, s (3, "level"), 60);
            route (state, srcMacro + 1, ids::outGain, -5);
            route (state, srcMacro + 2, sub ("level"), 52);
            route (state, srcMacro + 2, ids::outGain, -4);
            route (state, srcMacro + 3, f (0, "cutoff"), 42);
            route (state, srcMacro + 4, fx (Fx::reverb, "mix"), 60);
            route (state, srcVelocity, f (0, "cutoff"), 8);
            route (state, srcWheel, f (0, "cutoff"), 14);
            route (state, srcWheel, s (3, "level"), 45);
        });

    // bells behind glass: a field of harmonic bells that Metal pulls out of tune, and the ping that strikes them
    manager.addFactoryPreset ("Snow Globe", "Keys", List {
        { s (0, "type"), is (SourceType::spectral) }, { s (0, "level"), 74 }, { s (0, "pos"), 36 }, { s (0, "unison"), 2 }, { s (0, "detune"), 14 }, { s (0, "w1t"), is (Warp::stretch) }, { s (0, "w1"), 6 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "oct"), 3 }, { s (1, "level"), 0 }, { s (1, "random"), 0 }, { s (1, "w1t"), is (Warp::fmC) }, { s (1, "w1"), 45 }, { s (1, "route"), is (Route::filter2) }, { s (1, "pan"), 20 },
        { s (2, "type"), is (SourceType::wavetable) }, { s (2, "oct"), 3 }, { s (2, "semi"), 5 }, { s (2, "fine"), 40 }, { s (2, "random"), 0 },
        { s (3, "on"), 1 }, { s (3, "type"), is (SourceType::sample) }, { s (3, "level"), 0 }, { s (3, "pan"), -15 }, { s (3, "oct"), -1 },
        { f (0, "type"), is (FilterType::high12) }, { f (0, "cutoff"), 180 }, { f (0, "reso"), 0 }, { f (0, "keys"), 60 }, { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low24) }, { f (1, "cutoff"), 150 }, { f (1, "keys"), 100 }, { f (1, "reso"), 0 },
        { e (0, "a"), 1 }, { e (0, "d"), 5500 }, { e (0, "s"), 0 }, { e (0, "r"), 1100 }, { e (0, "dc"), -65 }, { e (1, "a"), 0 }, { e (1, "d"), 650 }, { e (1, "s"), 0 }, { e (2, "a"), 0 }, { e (2, "d"), 3500 }, { e (2, "s"), 0 },
        { fx (Fx::comp, "on"), 1 }, { fx (Fx::comp, "amount"), 25 }, { fx (Fx::comp, "attack"), 0.6f }, { fx (Fx::comp, "release"), 70 },
        { fx (Fx::delay, "on"), 1 }, { fx (Fx::delay, "div"), div ("1/8 D") }, { fx (Fx::delay, "feedback"), 42 }, { fx (Fx::delay, "tone"), 10 }, { fx (Fx::delay, "width"), 90 }, { fx (Fx::delay, "mix"), 0 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), hall }, { fx (Fx::reverb, "decay"), 4.2f }, { fx (Fx::reverb, "size"), 75 }, { fx (Fx::reverb, "tone"), 25 }, { fx (Fx::reverb, "mix"), 8 },
        { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 100 }, { fx (Fx::width, "mono"), 140 },
        { macro (0), 20 }, { macro (1), 40 }, { macro (2), 20 }, { macro (3), 50 }, { macro (4), 25 }, { macro (5), 45 },
        { voice ("voices"), 12 }, { voice ("vel"), 70 }, { voice ("drift"), 4 }, { ids::outGain, -2.6f } },
        [] (State& state)
        {
            content (state, 0, nullptr, "Bell Meadow", nullptr);
            content (state, 1, "Basic Shapes", nullptr, nullptr);
            content (state, 2, "Basic Shapes", nullptr, nullptr);
            content (state, 3, nullptr, nullptr, "Temple Bells");
            macros (state, { "Metal", "Strike", "Temple", "Tail", "Echo", "Space" });
            route (state, srcEnv + 1, f (1, "cutoff"), 72);
            route (state, srcEnv + 2, s (0, "pos"), -36);
            route (state, srcMacro + 0, s (0, "w1"), 55);
            route (state, srcMacro + 1, s (1, "level"), 100);
            route (state, srcMacro + 1, e (1, "d"), 22);
            route (state, srcMacro + 2, s (3, "level"), 92);
            route (state, srcMacro + 3, e (0, "d"), 36);
            route (state, srcMacro + 3, e (0, "r"), 34);
            route (state, srcMacro + 4, fx (Fx::delay, "mix"), 45);
            route (state, srcMacro + 5, fx (Fx::reverb, "mix"), 50);
            route (state, srcVelocity, s (1, "level"), 18);
            route (state, srcWheel, s (0, "w1"), 30);
        });

    // bars of wood that Metal turns into metal: they ring longer and their fourth harmonic with them. Motor is the depth of a slow tremolo
    manager.addFactoryPreset ("Oak Mallets", "Keys", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "level"), 80 }, { s (0, "random"), 0 }, { s (0, "w1t"), is (Warp::ringD) }, { s (0, "pos"), 3 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "oct"), 2 }, { s (1, "fine"), 4 }, { s (1, "level"), 58 }, { s (1, "random"), 0 }, { s (1, "route"), is (Route::filter2) }, { s (1, "w1t"), is (Warp::ringD) }, { s (1, "pan"), 15 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::sample) }, { s (2, "pos"), 0 }, { s (2, "end"), 9 }, { s (2, "oct"), 1 }, { s (2, "level"), 20 }, { s (2, "route"), is (Route::filter2) }, { s (2, "pan"), -15 },
        { s (3, "type"), is (SourceType::wavetable) }, { s (3, "oct"), -4 }, { s (3, "coarse"), -20 }, { s (3, "random"), 0 },
        { f (0, "on"), 0 }, { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low24) }, { f (1, "cutoff"), 90 }, { f (1, "keys"), 100 }, { f (1, "reso"), 0 },
        { e (0, "a"), 0 }, { e (0, "d"), 1500 }, { e (0, "s"), 0 }, { e (0, "r"), 420 }, { e (0, "dc"), -90 }, { e (1, "a"), 0 }, { e (1, "d"), 170 }, { e (1, "s"), 0 }, { e (1, "dc"), -20 },
        { fx (Fx::comp, "on"), 1 }, { fx (Fx::comp, "amount"), 36 }, { fx (Fx::comp, "attack"), 0.2f }, { fx (Fx::comp, "release"), 30 },
        { fx (Fx::eq, "on"), 1 }, { fx (Fx::eq, "lowgain"), 1.5f }, { fx (Fx::eq, "lowfreq"), 200 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), room }, { fx (Fx::reverb, "decay"), 1.1f }, { fx (Fx::reverb, "size"), 60 }, { fx (Fx::reverb, "mix"), 6 },
        { macro (0), 10 }, { macro (1), 40 }, { macro (2), 0 }, { macro (3), 35 },
        { voice ("voices"), 12 }, { voice ("vel"), 75 }, { voice ("drift"), 4 }, { voice ("spread"), 30 }, { ids::outGain, 0.5f } },
        [] (State& state)
        {
            for (int i : { 0, 1, 3 }) content (state, i, "Basic Shapes", nullptr, nullptr);
            content (state, 2, nullptr, nullptr, "Thumb Piano");
            ignoreKeys (state, 3);
            macros (state, { "Metal", "Mallet", "Motor", "Space" });
            route (state, srcEnv + 1, f (1, "cutoff"), 62);
            route (state, srcVelocity, s (2, "level"), 18);
            route (state, srcVelocity, s (1, "level"), 10);
            route (state, srcNote, e (0, "d"), -14);
            route (state, srcMacro + 0, e (0, "d"), 34);
            route (state, srcMacro + 0, e (0, "r"), 26);
            route (state, srcMacro + 0, e (1, "d"), 38);
            route (state, srcMacro + 1, s (2, "level"), 55);
            route (state, srcMacro + 1, s (1, "level"), 26);
            route (state, srcMacro + 1, s (0, "pos"), 14);
            for (int bar : { 0, 1 }) { route (state, srcMacro + 2, s (bar, "w1"), 40); route (state, srcWheel, s (bar, "w1"), 30); }
            route (state, srcMacro + 3, fx (Fx::reverb, "mix"), 45);
        });

    // plucked tines on a dusty tape: a comb in tune with the key is the box they stand on
    manager.addFactoryPreset ("Tin Thumbs", "Keys", List {
        { s (0, "type"), is (SourceType::sample) }, { s (0, "level"), 78 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::granular) }, { s (1, "keys"), 0 }, { s (1, "route"), is (Route::direct) }, { s (1, "pos"), 40 }, { s (1, "size"), 160 }, { s (1, "spray"), 60 }, { s (1, "grains"), 6 }, { s (1, "level"), 0 }, { s (1, "w1t"), is (Warp::lowCut) }, { s (1, "w1"), 45 },
        { f (0, "type"), is (FilterType::combPlus) }, { f (0, "cutoff"), 261.6f }, { f (0, "keys"), 100 }, { f (0, "reso"), 25 }, { f (0, "mix"), 20 },
        { e (0, "a"), 0 }, { e (0, "d"), 5000 }, { e (0, "s"), 0 }, { e (0, "r"), 420 },
        { l (0, "shape"), is (LfoShape::drift) }, { l (0, "sync"), 0 }, { l (0, "rate"), 0.9f }, { l (0, "voice"), 0 }, { l (0, "mode"), 1 },
        { fx (Fx::comp, "on"), 1 }, { fx (Fx::comp, "amount"), 38 }, { fx (Fx::comp, "attack"), 0.6f }, { fx (Fx::comp, "release"), 70 }, { fx (Fx::eq, "on"), 1 }, { fx (Fx::eq, "highgain"), 5 }, { fx (Fx::eq, "highfreq"), 1800 }, { fx (Fx::eq, "lowgain"), -2 }, { fx (Fx::eq, "lowfreq"), 180 },
        { fx (Fx::drive, "on"), 1 }, { fx (Fx::drive, "type"), is (DriveType::crush) }, { fx (Fx::drive, "amount"), 10 }, { fx (Fx::drive, "tone"), -10 }, { fx (Fx::drive, "mix"), 70 },
        { fx (Fx::delay, "on"), 1 }, { fx (Fx::delay, "div"), div ("1/8 D") }, { fx (Fx::delay, "feedback"), 38 }, { fx (Fx::delay, "tone"), -45 }, { fx (Fx::delay, "width"), 80 }, { fx (Fx::delay, "mix"), 0 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), spring }, { fx (Fx::reverb, "decay"), 1.8f }, { fx (Fx::reverb, "tone"), -20 }, { fx (Fx::reverb, "mix"), 3 },
        { macro (0), 30 }, { macro (1), 30 }, { macro (2), 25 }, { macro (3), 35 }, { macro (4), 20 },
        { voice ("voices"), 10 }, { voice ("vel"), 70 }, { voice ("drift"), 12 }, { voice ("quality"), 0 }, { ids::outGain, 0.5f } },
        [] (State& state)
        {
            content (state, 0, nullptr, nullptr, "Thumb Piano");
            content (state, 1, nullptr, nullptr, "Vinyl Haze");
            macros (state, { "Box", "Worn", "Dust", "Echo", "Space" });
            route (state, srcLfo + 0, s (0, "fine"), 5, true);
            route (state, srcMacro + 0, f (0, "mix"), 60);
            route (state, srcMacro + 0, f (0, "reso"), 35);
            route (state, srcMacro + 1, fx (Fx::drive, "amount"), 62);
            route (state, srcMacro + 1, fx (Fx::drive, "mix"), 30);
            route (state, srcMacro + 2, s (1, "level"), 62);
            route (state, srcMacro + 3, fx (Fx::delay, "mix"), 45);
            route (state, srcMacro + 4, fx (Fx::reverb, "mix"), 45);
            route (state, srcVelocity, f (0, "mix"), 12);
            route (state, srcWheel, l (0, "rate"), 20);
        });

    // a bright piano for a loud room: struck wires that lose their top, the body of a recording under them, pressed hard
    manager.addFactoryPreset ("Club Ivory", "Keys", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "level"), 72 }, { s (0, "pos"), 55 }, { s (0, "unison"), 3 }, { s (0, "detune"), 16 }, { s (0, "blend"), 50 }, { s (0, "random"), 60 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::sample) }, { s (1, "level"), 50 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::spectral) }, { s (2, "oct"), 1 }, { s (2, "pos"), 0 }, { s (2, "level"), 16 }, { s (2, "route"), is (Route::filter2) },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 2200 }, { f (0, "keys"), 50 }, { f (0, "reso"), 0 }, { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low24) }, { f (1, "cutoff"), 80 }, { f (1, "keys"), 60 }, { f (1, "reso"), 0 },
        { e (0, "a"), 0 }, { e (0, "d"), 4000 }, { e (0, "dc"), -75 }, { e (0, "s"), 0 }, { e (0, "r"), 130 }, { e (1, "a"), 0 }, { e (1, "d"), 1300 }, { e (1, "s"), 0 }, { e (2, "a"), 0 }, { e (2, "d"), 120 }, { e (2, "s"), 0 },
        { fx (Fx::eq, "on"), 1 }, { fx (Fx::eq, "lowgain"), -5 }, { fx (Fx::eq, "lowfreq"), 220 }, { fx (Fx::eq, "midgain"), 4 }, { fx (Fx::eq, "midfreq"), 2000 }, { fx (Fx::eq, "highgain"), 2 }, { fx (Fx::eq, "highfreq"), 5000 },
        { fx (Fx::comp, "on"), 1 }, { fx (Fx::comp, "amount"), 34 }, { fx (Fx::comp, "attack"), 0.8f }, { fx (Fx::comp, "release"), 90 },
        { fx (Fx::chorus, "on"), 1 }, { fx (Fx::chorus, "rate"), 0.5f }, { fx (Fx::chorus, "depth"), 30 }, { fx (Fx::chorus, "delay"), 9 }, { fx (Fx::chorus, "mix"), 0 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), plate }, { fx (Fx::reverb, "decay"), 1.3f }, { fx (Fx::reverb, "size"), 40 }, { fx (Fx::reverb, "tone"), 20 }, { fx (Fx::reverb, "mix"), 3 },
        { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 100 }, { fx (Fx::width, "mono"), 140 },
        { macro (0), 50 }, { macro (1), 45 }, { macro (2), 25 }, { macro (3), 40 }, { macro (4), 30 },
        { voice ("voices"), 12 }, { voice ("vel"), 60 }, { voice ("drift"), 4 }, { ids::outGain, -2.2f } },
        [] (State& state)
        {
            content (state, 0, "Struck Wire", nullptr, nullptr);
            content (state, 1, nullptr, nullptr, "Felt Room");
            content (state, 2, nullptr, "Frozen Keys", nullptr);
            macros (state, { "Bright", "Punch", "Wide", "Decay", "Space" });
            route (state, srcEnv + 1, s (0, "pos"), -48);
            route (state, srcEnv + 2, f (1, "cutoff"), 70);
            route (state, srcVelocity, f (0, "cutoff"), 16);
            route (state, srcVelocity, s (2, "level"), 14);
            route (state, srcMacro + 0, f (0, "cutoff"), 24);
            route (state, srcMacro + 0, fx (Fx::eq, "highgain"), 14);
            route (state, srcMacro + 1, fx (Fx::comp, "amount"), 42);
            route (state, srcMacro + 1, s (2, "level"), 50);
            route (state, srcMacro + 2, s (0, "detune"), 34);
            route (state, srcMacro + 2, s (0, "blend"), 40);
            route (state, srcMacro + 2, fx (Fx::chorus, "mix"), 60);
            route (state, srcMacro + 3, e (0, "d"), 18);
            route (state, srcMacro + 3, e (0, "r"), 24);
            route (state, srcMacro + 4, fx (Fx::reverb, "mix"), 38);
            route (state, srcWheel, fx (Fx::reverb, "mix"), 25);
        });

    // a funky keyboard of strings and rubber: the harder it is struck, the further the band sweeps
    manager.addFactoryPreset ("Elastic Clavier", "Keys", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "level"), 80 }, { s (0, "pos"), 45 }, { s (0, "random"), 0 }, { s (0, "w1t"), is (Warp::squeeze) }, { s (0, "w1"), 12 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "level"), 50 }, { s (1, "pos"), 5 }, { s (1, "random"), 0 }, { s (1, "fine"), 3 },
        { f (0, "type"), is (FilterType::band12) }, { f (0, "cutoff"), 420 }, { f (0, "keys"), 45 }, { f (0, "reso"), 20 }, { f (0, "mix"), 70 },
        { e (0, "a"), 0 }, { e (0, "d"), 2200 }, { e (0, "s"), 0 }, { e (0, "r"), 45 }, { e (0, "dc"), -80 }, { e (1, "a"), 3 }, { e (1, "d"), 240 }, { e (1, "s"), 0 },
        { fx (Fx::drive, "on"), 1 }, { fx (Fx::drive, "type"), is (DriveType::diode) }, { fx (Fx::drive, "amount"), 5 },
        { fx (Fx::phaser, "on"), 1 }, { fx (Fx::phaser, "rate"), 0.45f }, { fx (Fx::phaser, "depth"), 65 }, { fx (Fx::phaser, "centre"), 1100 }, { fx (Fx::phaser, "feedback"), 45 }, { fx (Fx::phaser, "mix"), 0 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), room }, { fx (Fx::reverb, "decay"), 0.7f }, { fx (Fx::reverb, "size"), 35 }, { fx (Fx::reverb, "mix"), 7 }, { fx (Fx::eq, "on"), 1 }, { fx (Fx::eq, "lowgain"), 3 }, { fx (Fx::eq, "lowfreq"), 160 },
        { macro (0), 35 }, { macro (1), 30 }, { macro (2), 25 }, { macro (3), 0 }, { macro (4), 25 },
        { voice ("voices"), 10 }, { voice ("vel"), 60 }, { voice ("drift"), 5 }, { ids::outGain, -1 } },
        [] (State& state)
        {
            content (state, 0, "Pulse Width", nullptr, nullptr);
            content (state, 1, "Struck Wire", nullptr, nullptr);
            macros (state, { "Open", "Wah", "Ring", "Phase", "Grit" });
            route (state, srcEnv + 1, f (0, "cutoff"), 14);
            route (state, srcVelocity, f (0, "cutoff"), 14);
            route (state, srcVelocity, s (0, "w1"), 16);
            route (state, srcWheel, f (0, "cutoff"), 18);
            route (state, srcMacro + 0, f (0, "cutoff"), 22);
            route (state, srcMacro + 1, f (0, "reso"), 50);
            route (state, srcMacro + 1, f (0, "mix"), 15);
            route (state, srcMacro + 1, ids::outGain, -3);
            route (state, srcMacro + 2, e (0, "d"), 28);
            route (state, srcMacro + 2, e (0, "r"), 22);
            route (state, srcMacro + 3, fx (Fx::phaser, "mix"), 65);
            route (state, srcMacro + 4, fx (Fx::drive, "amount"), 60);
        });

    // the keys of an old game: steps instead of a wave, and a blip an octave up before each note
    manager.addFactoryPreset ("Pixel Parlour", "Keys", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "level"), 62 }, { s (0, "pos"), 14 }, { s (0, "random"), 0 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "oct"), 2 }, { s (1, "level"), 0 }, { s (1, "pos"), 20 }, { s (1, "random"), 0 }, { s (1, "route"), is (Route::filter2) },
        { f (0, "on"), 0 }, { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low24) }, { f (1, "cutoff"), 30 }, { f (1, "keys"), 100 }, { f (1, "reso"), 0 },
        { e (0, "a"), 0 }, { e (0, "d"), 700 }, { e (0, "s"), 30 }, { e (0, "r"), 60 }, { e (0, "dc"), 0 }, { e (1, "a"), 0 }, { e (1, "h"), 60 }, { e (1, "d"), 30 }, { e (1, "s"), 0 },
        { l (0, "shape"), is (LfoShape::triangle) }, { l (0, "sync"), 0 }, { l (0, "rate"), 6.2f }, { l (0, "delay"), 260 }, { l (0, "rise"), 200 },
        { fx (Fx::drive, "on"), 1 }, { fx (Fx::drive, "type"), is (DriveType::crush) }, { fx (Fx::drive, "amount"), 0 },
        { fx (Fx::delay, "on"), 1 }, { fx (Fx::delay, "div"), div ("1/8") }, { fx (Fx::delay, "feedback"), 35 }, { fx (Fx::delay, "tone"), 0 }, { fx (Fx::delay, "width"), 100 }, { fx (Fx::delay, "mix"), 0 },
        { macro (0), 15 }, { macro (1), 45 }, { macro (2), 20 }, { macro (3), 40 }, { macro (4), 25 },
        { voice ("voices"), 8 }, { voice ("vel"), 45 }, { voice ("drift"), 0 }, { ids::outGain, -1.8 } },
        [] (State& state)
        {
            content (state, 0, "Chip Steps", nullptr, nullptr);
            content (state, 1, "Chip Steps", nullptr, nullptr);
            macros (state, { "Steps", "Blip", "Crush", "Length", "Echo" });
            route (state, srcEnv + 1, f (1, "cutoff"), 88);
            route (state, srcLfo + 0, s (0, "fine"), 6, true);
            route (state, srcVelocity, s (0, "pos"), 8);
            route (state, srcWheel, s (0, "pos"), 50);
            route (state, srcMacro + 0, s (0, "pos"), 78);
            route (state, srcMacro + 0, ids::outGain, -6);
            route (state, srcMacro + 1, s (1, "level"), 85);
            route (state, srcMacro + 1, ids::outGain, -4.5f);
            route (state, srcMacro + 2, fx (Fx::drive, "amount"), 70);
            route (state, srcMacro + 3, e (0, "d"), 30);
            route (state, srcMacro + 3, e (0, "s"), 50);
            route (state, srcMacro + 3, e (0, "r"), 20);
            route (state, srcMacro + 4, fx (Fx::delay, "mix"), 45);
        });

    // a plucked note, and a cloud of its own grains that comes up behind it when it is held
    manager.addFactoryPreset ("Folded Boats", "Keys", List {
        { s (0, "type"), is (SourceType::sample) }, { s (0, "level"), 74 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::granular) }, { s (1, "oct"), 1 }, { s (1, "pos"), 16 }, { s (1, "size"), 170 }, { s (1, "spray"), 25 }, { s (1, "grains"), 14 }, { s (1, "level"), 20 }, { s (1, "route"), is (Route::filter2) },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::granular) }, { s (2, "pos"), 30 }, { s (2, "size"), 260 }, { s (2, "spray"), 30 }, { s (2, "grains"), 10 }, { s (2, "level"), 20 }, { s (2, "route"), is (Route::filter2) },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 420 }, { f (0, "keys"), 50 }, { f (0, "reso"), 0 }, { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low24) }, { f (1, "cutoff"), 30 }, { f (1, "keys"), 40 }, { f (1, "reso"), 5 },
        { e (0, "a"), 0 }, { e (0, "s"), 100 }, { e (0, "r"), 900 }, { e (1, "a"), 1500 }, { e (1, "ac"), -35 }, { e (1, "d"), 1 }, { e (1, "s"), 100 }, { e (1, "r"), 1200 },
        { fx (Fx::comp, "on"), 1 }, { fx (Fx::comp, "amount"), 35 }, { fx (Fx::comp, "attack"), 0.6f }, { fx (Fx::comp, "release"), 70 },
        { fx (Fx::delay, "on"), 1 }, { fx (Fx::delay, "div"), div ("1/4 D") }, { fx (Fx::delay, "feedback"), 45 }, { fx (Fx::delay, "tone"), -30 }, { fx (Fx::delay, "width"), 85 }, { fx (Fx::delay, "mix"), 0 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), bloom }, { fx (Fx::reverb, "decay"), 4 }, { fx (Fx::reverb, "size"), 80 }, { fx (Fx::reverb, "mix"), 5 },
        { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 100 }, { fx (Fx::width, "mono"), 140 },
        { macro (0), 45 }, { macro (1), 50 }, { macro (2), 25 }, { macro (3), 35 }, { macro (4), 25 }, { macro (5), 40 },
        { voice ("voices"), 10 }, { voice ("vel"), 65 }, { voice ("drift"), 8 }, { voice ("quality"), 0 }, { ids::outGain, 3 } },
        [] (State& state)
        {
            for (int i : { 0, 1, 2 }) content (state, i, nullptr, nullptr, "Nylon Garden");
            macros (state, { "Open", "Cloud", "Octave", "Scatter", "Echo", "Space" });
            route (state, srcEnv + 1, f (1, "cutoff"), 66);
            route (state, srcVelocity, f (0, "cutoff"), 18);
            route (state, srcMacro + 0, f (0, "cutoff"), 50);
            route (state, srcMacro + 0, f (1, "cutoff"), 14);
            route (state, srcMacro + 1, s (2, "level"), 80);
            route (state, srcMacro + 1, ids::outGain, -4);
            route (state, srcMacro + 2, s (1, "level"), 80);
            route (state, srcMacro + 2, ids::outGain, -4);
            route (state, srcMacro + 3, s (1, "spray"), 70);
            route (state, srcMacro + 3, s (2, "spray"), 65);
            route (state, srcMacro + 3, s (1, "size"), -30);
            route (state, srcMacro + 3, s (2, "size"), -30);
            route (state, srcMacro + 4, fx (Fx::delay, "mix"), 55);
            route (state, srcMacro + 5, fx (Fx::reverb, "mix"), 55);
            route (state, srcWheel, s (1, "level"), 40);
        });
}

} // namespace stsynth::presets
