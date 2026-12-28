#include "Kit.h"

namespace stsynth::presets
{

using ids::fx; using ids::macro; using ids::sub; using ids::voice;

namespace
{
enum Reverb { room, chamber, plate, hall, cathedral, spring, ambience, bloom };
}

void addStrings (st::PresetManager& manager)
{
    // the full section: a recording on tape for the wood, saws through a wandering body for the players in front
    manager.addFactoryPreset ("Evening Section", "Strings & Brass", List {
        { s (0, "type"), is (SourceType::sample) }, { s (0, "level"), 70 }, { s (0, "pos"), 2 }, { s (0, "loop"), 2 }, { s (0, "lstart"), 32 }, { s (0, "lend"), 78 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "level"), 40 }, { s (1, "pos"), 35 }, { s (1, "unison"), 6 }, { s (1, "detune"), 40 }, { s (1, "blend"), 85 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::wavetable) }, { s (2, "oct"), -1 }, { s (2, "level"), 0 }, { s (2, "pos"), 20 }, { s (2, "unison"), 2 }, { s (2, "detune"), 22 }, { s (2, "blend"), 40 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 520 }, { f (0, "keys"), 45 }, { f (0, "reso"), 0 },
        { e (0, "a"), 130 }, { e (0, "s"), 100 }, { e (0, "r"), 480 }, { l (0, "shape"), is (LfoShape::sine) }, { l (0, "sync"), 0 }, { l (0, "rate"), 5.3f }, { l (0, "delay"), 300 }, { l (0, "rise"), 700 }, { l (1, "shape"), is (LfoShape::drift) }, { l (1, "sync"), 0 }, { l (1, "rate"), 0.4f },
        { fx (Fx::eq, "on"), 1 }, { fx (Fx::eq, "highfreq"), 3500 }, { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), hall }, { fx (Fx::reverb, "decay"), 2.6f }, { fx (Fx::reverb, "size"), 70 }, { fx (Fx::reverb, "tone"), -10 }, { fx (Fx::reverb, "mix"), 5 },
        { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 105 }, { fx (Fx::width, "mono"), 140 },
        { macro (0), 45 }, { macro (1), 45 }, { macro (2), 20 }, { macro (3), 15 }, { macro (4), 35 },
        { voice ("voices"), 10 }, { voice ("vel"), 45 }, { voice ("drift"), 45 }, { voice ("spread"), 20 }, { voice ("quality"), 0 }, { ids::outGain, -5.5f } },
        [] (State& state)
        {
            content (state, 0, nullptr, nullptr, "Tape Strings");
            content (state, 1, "Bowed Edge", nullptr, nullptr);
            content (state, 2, "Bowed Edge", nullptr, nullptr);
            macros (state, { "Bow", "Players", "Basses", "Swell", "Space" });
            route (state, srcLfo + 0, s (1, "fine"), 4, true);
            route (state, srcLfo + 1, s (1, "pos"), 14, true);
            route (state, srcVelocity, f (0, "cutoff"), 14);
            route (state, srcVelocity, e (0, "a"), -8);
            route (state, srcWheel, f (0, "cutoff"), 22);
            route (state, srcWheel, s (1, "level"), 14);
            route (state, srcMacro + 0, f (0, "cutoff"), 40);
            route (state, srcMacro + 0, fx (Fx::eq, "highgain"), 18);
            route (state, srcMacro + 1, s (1, "level"), 34);
            route (state, srcMacro + 1, ids::outGain, -5);
            route (state, srcMacro + 2, s (2, "level"), 64);
            route (state, srcMacro + 2, ids::outGain, -2);
            route (state, srcMacro + 3, e (0, "a"), 36);
            route (state, srcMacro + 4, fx (Fx::reverb, "mix"), 48);
        });

    // the keyboard that wanted to be an orchestra: saws in step, divided down, and an ensemble that never stands still
    manager.addFactoryPreset ("Silk Machine", "Strings & Brass", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "level"), 60 }, { s (0, "pos"), 66.7f }, { s (0, "random"), 0 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "oct"), 1 }, { s (1, "level"), 20 }, { s (1, "pos"), 66.7f }, { s (1, "random"), 0 },
        { f (0, "type"), is (FilterType::high12) }, { f (0, "cutoff"), 210 }, { f (0, "reso"), 0 }, { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low12) }, { f (1, "from"), 1 }, { f (1, "cutoff"), 1200 }, { f (1, "reso"), 5 }, { f (1, "keys"), 20 },
        { e (0, "a"), 60 }, { e (0, "s"), 100 }, { e (0, "r"), 650 },
        { fx (Fx::chorus, "on"), 1 }, { fx (Fx::chorus, "rate"), 0.62f }, { fx (Fx::chorus, "depth"), 35 }, { fx (Fx::chorus, "delay"), 6 }, { fx (Fx::chorus, "mix"), 20 },
        { fx (Fx::phaser, "on"), 1 }, { fx (Fx::phaser, "rate"), 0.18f }, { fx (Fx::phaser, "depth"), 70 }, { fx (Fx::phaser, "centre"), 1000 }, { fx (Fx::phaser, "feedback"), 40 }, { fx (Fx::phaser, "mix"), 0 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), plate }, { fx (Fx::reverb, "decay"), 2.2f }, { fx (Fx::reverb, "mix"), 4 },
        { macro (0), 50 }, { macro (1), 45 }, { macro (2), 60 }, { macro (3), 25 }, { macro (4), 20 }, { macro (5), 25 },
        { voice ("voices"), 12 }, { voice ("vel"), 20 }, { voice ("drift"), 6 }, { ids::outGain, -6.5f } },
        [] (State& state)
        {
            content (state, 0, "Basic Shapes", nullptr, nullptr);
            content (state, 1, "Basic Shapes", nullptr, nullptr);
            macros (state, { "Open", "Violin", "Ensemble", "Phase", "Swell", "Space" });
            route (state, srcVelocity, f (1, "cutoff"), 6);
            route (state, srcWheel, fx (Fx::phaser, "mix"), 45);
            route (state, srcMacro + 0, f (1, "cutoff"), 30);
            route (state, srcMacro + 1, s (1, "level"), 48);
            route (state, srcMacro + 2, fx (Fx::chorus, "mix"), 65);
            route (state, srcMacro + 2, fx (Fx::chorus, "depth"), 40);
            route (state, srcMacro + 3, fx (Fx::phaser, "mix"), 60);
            route (state, srcMacro + 4, e (0, "a"), 42);
            route (state, srcMacro + 4, e (0, "r"), 20);
            route (state, srcMacro + 5, fx (Fx::reverb, "mix"), 45);
        });

    // one player. The vibrato comes late: its depth is Vibrato less what LFO 3 has not yet let go of, which never rises above nothing
    manager.addFactoryPreset ("Lone Bow", "Strings & Brass", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "level"), 78 }, { s (0, "pos"), 30 }, { s (0, "w1t"), is (Warp::fmD) }, { s (0, "w1"), 9 }, { s (0, "random"), 0 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::spectral) }, { s (1, "level"), 20 }, { s (1, "pos"), 0 }, { s (1, "w1t"), is (Warp::fmD) }, { s (1, "w1"), 9 }, { s (1, "w2t"), is (Warp::lowCut) }, { s (1, "w2"), 60 },
        { s (3, "type"), is (SourceType::wavetable) }, { s (3, "oct"), -4 }, { s (3, "coarse"), -19 }, { s (3, "random"), 0 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 900 }, { f (0, "keys"), 45 }, { f (0, "reso"), 0 }, { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::peak) }, { f (1, "from"), 1 }, { f (1, "cutoff"), 1150 }, { f (1, "reso"), 15 },
        { e (0, "a"), 110 }, { e (0, "s"), 100 }, { e (0, "r"), 260 }, { e (1, "a"), 160 }, { e (1, "d"), 900 }, { e (1, "s"), 60 }, { e (1, "r"), 300 },
        { l (0, "shape"), is (LfoShape::drift) }, { l (0, "sync"), 0 }, { l (0, "rate"), 1.3f }, { l (2, "sync"), 0 }, { l (2, "mode"), 2 }, { l (2, "rate"), 0.8f },
        { fx (Fx::eq, "on"), 1 }, { fx (Fx::eq, "lowgain"), -1 }, { fx (Fx::eq, "lowfreq"), 280 }, { fx (Fx::eq, "midgain"), -2 }, { fx (Fx::eq, "midfreq"), 1700 }, { fx (Fx::eq, "highfreq"), 5000 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), chamber }, { fx (Fx::reverb, "decay"), 1.9f }, { fx (Fx::reverb, "size"), 60 }, { fx (Fx::reverb, "mix"), 8 },
        { macro (0), 45 }, { macro (1), 50 }, { macro (2), 30 }, { macro (3), 40 }, { macro (4), 10 }, { macro (5), 30 },
        { voice ("mode"), 1 }, { voice ("legato"), 1 }, { voice ("glide"), 55 }, { voice ("vel"), 50 }, { voice ("drift"), 25 }, { ids::outGain, -4.5f } },
        [] (State& state)
        {
            content (state, 0, "Bowed Edge", nullptr, nullptr);
            content (state, 1, nullptr, "Silk Bows", nullptr);
            content (state, 3, "Basic Shapes", nullptr, nullptr);
            route (state, srcNote, s (3, "coarse"), -62.5f);        // stays at 5.5 Hz whatever key is played
            shape (state, 2, { { 0, 0, 0 }, { 0.3f, 0, 0.1f }, { 1, 0.5f, 0 } });
            macros (state, { "Bow", "Vibrato", "Rosin", "Body", "Swell", "Space" });
            for (int part : { 0, 1 })
            {
                route (state, srcLfo + 2, s (part, "w1"), 27, true);
                route (state, srcMacro + 1, s (part, "w1"), 16);
                route (state, srcNote, s (part, "w1"), 40);         // a bend of the phase is wider in cents on low notes
            }
            route (state, srcMacro + 1, f (0, "cutoff"), 7);
            route (state, srcLfo + 0, s (0, "pos"), 14, true);
            route (state, srcLfo + 0, s (0, "level"), 4, true);
            route (state, srcEnv + 1, f (0, "cutoff"), 14);
            route (state, srcVelocity, f (0, "cutoff"), 12);
            route (state, srcWheel, f (0, "cutoff"), 18);
            route (state, srcWheel, s (0, "level"), 10);
            route (state, srcMacro + 0, f (0, "cutoff"), 34);
            route (state, srcMacro + 0, s (0, "pos"), 40);
            route (state, srcMacro + 2, s (1, "level"), 66);
            route (state, srcMacro + 2, ids::outGain, -5);
            route (state, srcMacro + 3, f (1, "reso"), 50);
            route (state, srcMacro + 3, fx (Fx::eq, "lowgain"), 22);
            route (state, srcMacro + 3, ids::outGain, -5);
            route (state, srcMacro + 4, e (0, "a"), 25);
            route (state, srcMacro + 4, e (1, "a"), 20);
            route (state, srcMacro + 5, fx (Fx::reverb, "mix"), 38);
        });

    // brass from voltage: two saws and a filter that says the note
    manager.addFactoryPreset ("Copper Fanfare", "Strings & Brass", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "level"), 70 }, { s (0, "pos"), 66.7f }, { s (0, "unison"), 3 }, { s (0, "detune"), 20 }, { s (0, "blend"), 15 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "level"), 38 }, { s (1, "pos"), 72 }, { s (1, "fine"), 6 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::wavetable) }, { s (2, "oct"), -1 }, { s (2, "level"), 0 }, { s (2, "pos"), 80 },
        { f (0, "type"), is (FilterType::low24) }, { f (0, "cutoff"), 190 }, { f (0, "reso"), 20 }, { f (0, "keys"), 45 }, { f (0, "drive"), 15 },
        { e (0, "a"), 28 }, { e (0, "s"), 100 }, { e (0, "r"), 240 }, { e (1, "a"), 60 }, { e (1, "d"), 650 }, { e (1, "s"), 48 }, { e (1, "r"), 260 }, { e (2, "a"), 0 }, { e (2, "d"), 110 }, { e (2, "s"), 0 },
        { fx (Fx::drive, "on"), 1 }, { fx (Fx::drive, "type"), is (DriveType::transformer) }, { fx (Fx::drive, "amount"), 3 },
        { fx (Fx::chorus, "on"), 1 }, { fx (Fx::chorus, "rate"), 0.5f }, { fx (Fx::chorus, "depth"), 40 }, { fx (Fx::chorus, "mix"), 0 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), plate }, { fx (Fx::reverb, "decay"), 2 }, { fx (Fx::reverb, "predelay"), 25 }, { fx (Fx::reverb, "mix"), 4 }, { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 100 }, { fx (Fx::width, "mono"), 140 },
        { macro (0), 45 }, { macro (1), 20 }, { macro (2), 25 }, { macro (3), 35 }, { macro (4), 25 }, { macro (5), 30 },
        { voice ("voices"), 8 }, { voice ("vel"), 45 }, { voice ("drift"), 25 }, { voice ("quality"), 0 }, { ids::outGain, -7 } },
        [] (State& state)
        {
            for (int i : { 0, 1, 2 }) { content (state, i, "Basic Shapes", nullptr, nullptr); route (state, srcEnv + 2, s (i, "fine"), -14); }
            macros (state, { "Blare", "Swell", "Low", "Wide", "Grit", "Space" });
            route (state, srcEnv + 1, f (0, "cutoff"), 44);
            route (state, srcVelocity, f (0, "cutoff"), 16);
            route (state, srcWheel, f (0, "cutoff"), 20);
            route (state, srcMacro + 0, f (0, "cutoff"), 30);
            route (state, srcMacro + 1, e (0, "a"), 25);
            route (state, srcMacro + 1, e (1, "a"), 38);
            route (state, srcMacro + 2, s (2, "level"), 68);
            route (state, srcMacro + 3, s (0, "detune"), 22);
            route (state, srcMacro + 3, fx (Fx::chorus, "mix"), 60);
            route (state, srcMacro + 4, fx (Fx::drive, "amount"), 62);
            route (state, srcMacro + 5, fx (Fx::reverb, "mix"), 42);
        });

    // horns across a valley: how hard they are blown is the wheel, from a hum to full bells
    manager.addFactoryPreset ("Valley Horns", "Strings & Brass", List {
        { s (0, "type"), is (SourceType::spectral) }, { s (0, "level"), 72 }, { s (0, "pos"), 12 }, { s (0, "unison"), 3 }, { s (0, "detune"), 24 }, { s (0, "blend"), 65 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "level"), 40 }, { s (1, "pos"), 8 }, { s (1, "fine"), -4 }, { s (1, "unison"), 2 }, { s (1, "detune"), 20 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::wavetable) }, { s (2, "oct"), -1 }, { s (2, "level"), 0 }, { s (2, "pos"), 25 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 420 }, { f (0, "keys"), 40 }, { f (0, "reso"), 5 }, { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::band12) }, { f (1, "from"), 1 }, { f (1, "cutoff"), 1250 }, { f (1, "reso"), 22 }, { f (1, "mix"), 0 },
        { e (0, "a"), 240 }, { e (0, "s"), 100 }, { e (0, "r"), 620 }, { e (1, "a"), 550 }, { e (1, "d"), 1800 }, { e (1, "s"), 70 }, { e (1, "r"), 700 }, { l (0, "shape"), is (LfoShape::drift) }, { l (0, "sync"), 0 }, { l (0, "rate"), 0.6f },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), cathedral }, { fx (Fx::reverb, "decay"), 4.2f }, { fx (Fx::reverb, "size"), 85 }, { fx (Fx::reverb, "predelay"), 45 }, { fx (Fx::reverb, "tone"), -15 }, { fx (Fx::reverb, "mix"), 8 }, { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 100 }, { fx (Fx::width, "mono"), 150 },
        { macro (0), 35 }, { macro (1), 25 }, { macro (2), 0 }, { macro (3), 25 }, { macro (4), 45 },
        { voice ("voices"), 8 }, { voice ("vel"), 45 }, { voice ("drift"), 30 }, { voice ("spread"), 25 }, { voice ("quality"), 0 }, { ids::outGain, -7 } },
        [] (State& state)
        {
            content (state, 0, nullptr, "Slow Brass", nullptr);
            content (state, 1, "Brass Swell", nullptr, nullptr);
            content (state, 2, "Brass Swell", nullptr, nullptr);
            macros (state, { "Blow", "Low", "Mute", "Swell", "Space" });
            route (state, srcEnv + 1, s (0, "pos"), 18);
            route (state, srcEnv + 1, s (1, "pos"), 14);
            route (state, srcLfo + 0, s (0, "pos"), 5, true);
            for (int from : { (int) srcMacro, (int) srcWheel })
            {
                const float most = from == srcMacro ? 1.0f : 0.6f;
                route (state, from, s (0, "pos"), 50 * most);
                route (state, from, s (1, "pos"), 60 * most);
                route (state, from, f (0, "cutoff"), 38 * most);
            }
            route (state, srcVelocity, f (0, "cutoff"), 12);
            route (state, srcMacro + 1, s (2, "level"), 68);
            route (state, srcMacro + 2, f (1, "mix"), 88);
            route (state, srcMacro + 3, e (0, "a"), 24);
            route (state, srcMacro + 3, e (1, "a"), 20);
            route (state, srcMacro + 4, fx (Fx::reverb, "mix"), 52);
        });

    // off the string: short bows that bite with the velocity
    manager.addFactoryPreset ("Short Bows", "Strings & Brass", List {
        { s (0, "type"), is (SourceType::sample) }, { s (0, "level"), 74 }, { s (0, "pos"), 9 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "level"), 44 }, { s (1, "pos"), 60 }, { s (1, "unison"), 5 }, { s (1, "detune"), 38 }, { s (1, "blend"), 80 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::spectral) }, { s (2, "oct"), 1 }, { s (2, "level"), 0 }, { s (2, "pos"), 0 }, { s (2, "route"), is (Route::filter2) },
        { s (3, "on"), 1 }, { s (3, "type"), is (SourceType::wavetable) }, { s (3, "oct"), -1 }, { s (3, "level"), 0 }, { s (3, "pos"), 30 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 900 }, { f (0, "keys"), 40 }, { f (0, "reso"), 0 }, { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low24) }, { f (1, "cutoff"), 50 }, { f (1, "keys"), 40 }, { f (1, "reso"), 0 },
        { e (0, "a"), 7 }, { e (0, "d"), 950 }, { e (0, "s"), 0 }, { e (0, "r"), 160 }, { e (0, "dc"), -80 }, { e (1, "a"), 3 }, { e (1, "d"), 180 }, { e (1, "s"), 0 },
        { fx (Fx::comp, "on"), 1 }, { fx (Fx::comp, "amount"), 35 }, { fx (Fx::comp, "attack"), 1.5f }, { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), chamber }, { fx (Fx::reverb, "decay"), 1.7f }, { fx (Fx::reverb, "size"), 65 }, { fx (Fx::reverb, "mix"), 8 },
        { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 100 }, { fx (Fx::width, "mono"), 140 },
        { macro (0), 45 }, { macro (1), 35 }, { macro (2), 40 }, { macro (3), 25 }, { macro (4), 35 },
        { voice ("voices"), 12 }, { voice ("vel"), 65 }, { voice ("drift"), 40 }, { voice ("spread"), 30 }, { voice ("quality"), 0 }, { ids::outGain, 0 } },
        [] (State& state)
        {
            content (state, 0, nullptr, nullptr, "Tape Strings");
            content (state, 1, "Bowed Edge", nullptr, nullptr);
            content (state, 2, nullptr, "Silk Bows", nullptr);
            content (state, 3, "Bowed Edge", nullptr, nullptr);
            macros (state, { "Bite", "Length", "Players", "Low", "Space" });
            route (state, srcEnv + 1, f (1, "cutoff"), 78);
            route (state, srcEnv + 1, f (0, "cutoff"), 10);
            route (state, srcVelocity, f (0, "cutoff"), 18);
            route (state, srcVelocity, s (2, "level"), 25);
            route (state, srcWheel, e (0, "d"), 20);
            route (state, srcMacro + 0, s (2, "level"), 70);
            route (state, srcMacro + 0, f (0, "cutoff"), 26);
            route (state, srcMacro + 1, e (0, "d"), 30);
            route (state, srcMacro + 1, e (0, "r"), 25);
            route (state, srcMacro + 2, s (1, "level"), 42);
            route (state, srcMacro + 3, s (3, "level"), 70);
            route (state, srcMacro + 4, fx (Fx::reverb, "mix"), 45);
        });

    // bows that tremble near the bridge: every layer shivers with a chance of its own
    manager.addFactoryPreset ("Cold Tremolo", "Strings & Brass", List {
        { s (0, "type"), is (SourceType::spectral) }, { s (0, "level"), 58 }, { s (0, "pos"), 70 }, { s (0, "unison"), 3 }, { s (0, "detune"), 34 }, { s (0, "pan"), -25 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "oct"), 1 }, { s (1, "level"), 44 }, { s (1, "pos"), 80 }, { s (1, "unison"), 4 }, { s (1, "detune"), 34 }, { s (1, "pan"), 25 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::spectral) }, { s (2, "oct"), 2 }, { s (2, "level"), 0 }, { s (2, "pos"), 60 }, { s (2, "w1t"), is (Warp::stretch) }, { s (2, "w1"), 10 },
        { f (0, "type"), is (FilterType::high12) }, { f (0, "cutoff"), 260 }, { f (0, "keys"), 60 }, { f (0, "reso"), 0 }, { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low12) }, { f (1, "from"), 1 }, { f (1, "cutoff"), 1300 }, { f (1, "keys"), 30 }, { f (1, "reso"), 0 },
        { e (0, "a"), 180 }, { e (0, "s"), 100 }, { e (0, "r"), 550 },
        { l (0, "shape"), is (LfoShape::drift) }, { l (0, "sync"), 0 }, { l (0, "rate"), 2.2f }, { l (0, "stereo"), 50 }, { l (1, "shape"), is (LfoShape::triangle) }, { l (1, "sync"), 0 }, { l (1, "rate"), 8 }, { l (1, "stereo"), 50 },
        { fx (Fx::eq, "on"), 1 }, { fx (Fx::eq, "midgain"), 0 }, { fx (Fx::eq, "midfreq"), 2900 }, { fx (Fx::eq, "midq"), 0.8f }, { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), hall }, { fx (Fx::reverb, "decay"), 3.4f }, { fx (Fx::reverb, "size"), 80 }, { fx (Fx::reverb, "mix"), 8 },
        { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 100 }, { fx (Fx::width, "mono"), 160 },
        { macro (0), 40 }, { macro (1), 45 }, { macro (2), 25 }, { macro (3), 15 }, { macro (4), 40 },
        { voice ("voices"), 8 }, { voice ("vel"), 45 }, { voice ("drift"), 50 }, { voice ("spread"), 30 }, { voice ("quality"), 0 }, { ids::outGain, -7.6f } },
        [] (State& state)
        {
            content (state, 0, nullptr, "Silk Bows", nullptr);
            content (state, 1, "Bowed Edge", nullptr, nullptr);
            content (state, 2, nullptr, "Bowed Glass", nullptr);
            macros (state, { "Shiver", "Bridge", "Harmonics", "Swell", "Space" });
            route (state, srcLfo + 0, s (0, "level"), 36, true);
            route (state, srcLfo + 0, s (0, "fine"), 3, true);
            route (state, srcLfo + 1, s (1, "level"), 34, true);
            route (state, srcLfo + 1, s (2, "level"), 14, true);
            route (state, srcVelocity, f (1, "cutoff"), 10);
            route (state, srcWheel, f (1, "cutoff"), 22);
            route (state, srcMacro + 0, l (0, "rate"), 9);
            route (state, srcMacro + 0, l (1, "rate"), 6);
            route (state, srcMacro + 0, s (1, "level"), 16);
            route (state, srcMacro + 1, f (1, "cutoff"), 30);
            route (state, srcMacro + 1, fx (Fx::eq, "midgain"), 20);
            route (state, srcMacro + 1, ids::outGain, -3);
            route (state, srcMacro + 2, s (2, "level"), 72);
            route (state, srcMacro + 2, ids::outGain, -7);
            route (state, srcMacro + 3, e (0, "a"), 28);
            route (state, srcMacro + 4, fx (Fx::reverb, "mix"), 50);
        });

    // a swell drawn as one shape: slow, slower, then all at once, and back into the hum it came from for as long as the keys are held
    manager.addFactoryPreset ("Long Climb", "Strings & Brass", List {
        { s (0, "type"), is (SourceType::spectral) }, { s (0, "level"), 48 }, { s (0, "pos"), 5 }, { s (0, "unison"), 3 }, { s (0, "detune"), 28 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "level"), 5 }, { s (1, "pos"), 30 }, { s (1, "unison"), 5 }, { s (1, "detune"), 42 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::granular) }, { s (2, "oct"), 1 }, { s (2, "pos"), 10 }, { s (2, "size"), 150 }, { s (2, "spray"), 20 }, { s (2, "grains"), 10 }, { s (2, "level"), 0 }, { s (2, "route"), is (Route::filter2) },
        { f (0, "type"), is (FilterType::low24) }, { f (0, "cutoff"), 240 }, { f (0, "keys"), 45 }, { f (0, "reso"), 12 }, { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::band12) }, { f (1, "cutoff"), 300 }, { f (1, "reso"), 25 },
        { e (0, "a"), 250 }, { e (0, "s"), 100 }, { e (0, "r"), 800 }, { l (0, "sync"), 0 }, { l (0, "rate"), 0.15f }, { l (0, "smooth"), 4 },
        { fx (Fx::drive, "on"), 1 }, { fx (Fx::drive, "type"), is (DriveType::tube) }, { fx (Fx::drive, "amount"), 8 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), hall }, { fx (Fx::reverb, "decay"), 4 }, { fx (Fx::reverb, "size"), 85 }, { fx (Fx::reverb, "mix"), 8 }, { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 110 }, { fx (Fx::width, "mono"), 150 },
        { macro (0), 40 }, { macro (1), 40 }, { macro (2), 45 }, { macro (3), 30 }, { macro (4), 40 },
        { voice ("voices"), 8 }, { voice ("vel"), 45 }, { voice ("drift"), 35 }, { voice ("quality"), 0 }, { ids::outGain, -2 } },
        [] (State& state)
        {
            content (state, 0, nullptr, "Slow Brass", nullptr);
            content (state, 1, "Bowed Edge", nullptr, nullptr);
            content (state, 2, nullptr, nullptr, "Rising Air");
            shape (state, 0, { { 0, 0, 0.35f }, { 0.8f, 1, 0 }, { 0.84f, 1, -0.3f }, { 1, 0, 0 } });
            macros (state, { "Open", "Bows", "Air", "Pace", "Space" });
            route (state, srcLfo + 0, f (0, "cutoff"), 38);
            route (state, srcLfo + 0, f (1, "cutoff"), 40);
            route (state, srcLfo + 0, s (0, "pos"), 55);
            route (state, srcLfo + 0, s (0, "level"), 22);
            route (state, srcLfo + 0, s (1, "level"), 40);
            route (state, srcLfo + 0, s (2, "pos"), 60);
            route (state, srcLfo + 0, s (2, "level"), 25);
            route (state, srcVelocity, f (0, "cutoff"), 8);
            route (state, srcWheel, f (0, "cutoff"), 25);
            route (state, srcMacro + 0, f (0, "cutoff"), 30);
            route (state, srcMacro + 1, s (1, "level"), 40);
            route (state, srcMacro + 1, ids::outGain, -3);
            route (state, srcMacro + 2, s (2, "level"), 65);
            route (state, srcMacro + 2, ids::outGain, -8);
            route (state, srcMacro + 3, l (0, "rate"), 32);
            route (state, srcMacro + 4, fx (Fx::reverb, "mix"), 50);
        });
}

} // namespace stsynth::presets
