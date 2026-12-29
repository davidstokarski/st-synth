#include "Kit.h"

namespace stsynth::presets
{

using ids::fx; using ids::macro; using ids::sub; using ids::voice;

void addStrings (st::PresetManager& manager)
{
    // the full section in a half circle: a recording on tape for the wood, saws through a wandering body for the players, the first desks an
    // octave above them. Every key is taken up at its own moment, and a chord that is held swells and settles
    manager.addFactoryPreset ("Evening Section", "Strings & Brass", List {
        { s (0, "type"), is (SourceType::sample) }, { s (0, "level"), 68 }, { s (0, "pos"), 2 }, { s (0, "loop"), 2 }, { s (0, "lstart"), 32 }, { s (0, "lend"), 78 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "level"), 44 }, { s (1, "pos"), 55 }, { s (1, "unison"), 6 }, { s (1, "detune"), 36 }, { s (1, "blend"), 75 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::wavetable) }, { s (2, "oct"), -1 }, { s (2, "level"), 0 }, { s (2, "pos"), 30 }, { s (2, "unison"), 2 }, { s (2, "detune"), 22 }, { s (2, "blend"), 40 },
        { s (3, "on"), 1 }, { s (3, "type"), is (SourceType::spectral) }, { s (3, "oct"), 1 }, { s (3, "level"), 14 }, { s (3, "pos"), 60 }, { s (3, "unison"), 2 }, { s (3, "detune"), 26 }, { s (3, "blend"), 100 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 820 }, { f (0, "keys"), 45 }, { f (0, "reso"), 0 },
        { e (0, "a"), 130 }, { e (0, "s"), 100 }, { e (0, "r"), 560 }, { e (1, "a"), 900 }, { e (1, "d"), 1900 }, { e (1, "s"), 40 }, { e (1, "r"), 600 },
        { l (0, "shape"), is (LfoShape::sine) }, { l (0, "sync"), 0 }, { l (0, "rate"), 5.3f }, { l (0, "delay"), 300 }, { l (0, "rise"), 700 },
        { l (1, "shape"), is (LfoShape::drift) }, { l (1, "sync"), 0 }, { l (1, "rate"), 0.7f }, { l (1, "stereo"), 80 }, { l (2, "shape"), is (LfoShape::drift) }, { l (2, "sync"), 0 }, { l (2, "rate"), 0.24f },
        { fx (Fx::chorus, "on"), 1 }, { fx (Fx::chorus, "type"), is (ChorusType::dimension) }, { fx (Fx::chorus, "rate"), 0.31f }, { fx (Fx::chorus, "depth"), 40 }, { fx (Fx::chorus, "delay"), 11 }, { fx (Fx::chorus, "mix"), 12 },
        { fx (Fx::eq, "on"), 1 }, { fx (Fx::eq, "highfreq"), 3500 }, { fx (Fx::eq, "midfreq"), 240 }, { fx (Fx::eq, "midgain"), -2 }, { fx (Fx::eq, "midq"), 0.7f },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), is (ReverbType::hall) }, { fx (Fx::reverb, "decay"), 3.2f }, { fx (Fx::reverb, "size"), 78 }, { fx (Fx::reverb, "predelay"), 22 }, { fx (Fx::reverb, "tone"), 0 }, { fx (Fx::reverb, "mix"), 10 }, { fx (Fx::reverb, "duck"), 15 },
        { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 105 }, { fx (Fx::width, "mono"), 140 },
        { macro (0), 45 }, { macro (1), 45 }, { macro (2), 25 }, { macro (3), 15 }, { macro (4), 40 },
        { voice ("voices"), 10 }, { voice ("vel"), 45 }, { voice ("drift"), 32 }, { voice ("spread"), 20 }, { voice ("quality"), 0 }, { voice ("warmth"), 42 }, { ids::outGain, -4.9f } },
        [] (State& state)
        {
            content (state, 0, nullptr, nullptr, "Tape Strings");
            content (state, 1, "Bowed Edge", nullptr, nullptr);
            content (state, 2, "Bowed Edge", nullptr, nullptr);
            content (state, 3, nullptr, "Silk Bows", nullptr);
            macros (state, { "Bow", "Players", "Basses", "Swell", "Space" });
            route (state, srcEnv + 1, f (0, "cutoff"), 9);
            route (state, srcEnv + 1, s (3, "level"), 10);
            for (int i : { 1, 3 }) route (state, srcLfo + 0, s (i, "fine"), 4, true);
            route (state, srcLfo + 1, s (1, "pos"), 20, true);
            route (state, srcLfo + 1, s (1, "level"), 26, true);
            route (state, srcLfo + 1, s (3, "level"), 8, true);
            route (state, srcLfo + 1, f (0, "cutoff"), 8, true);
            route (state, srcLfo + 2, f (0, "cutoff"), 12, true);
            route (state, srcRandom, e (0, "a"), 7, true);
            route (state, srcVelocity, f (0, "cutoff"), 24);
            route (state, srcVelocity, e (0, "a"), -8);
            route (state, srcWheel, f (0, "cutoff"), 18);
            route (state, srcWheel, s (1, "level"), 14);
            route (state, srcWheel, s (3, "level"), 14);
            route (state, srcMacro + 0, f (0, "cutoff"), 36);
            route (state, srcMacro + 0, fx (Fx::eq, "highgain"), 14);
            route (state, srcMacro + 1, s (1, "level"), 34);
            route (state, srcMacro + 1, s (3, "level"), 24);
            route (state, srcMacro + 1, ids::outGain, -5);
            route (state, srcMacro + 2, s (2, "level"), 66);
            route (state, srcMacro + 2, ids::outGain, -2);
            route (state, srcMacro + 3, e (0, "a"), 36);
            route (state, srcMacro + 3, e (1, "a"), 18);
            route (state, srcMacro + 4, fx (Fx::reverb, "mix"), 48);
        });

    // the keyboard that wanted to be an orchestra: saws in step, divided down, and an ensemble whose motors never turn at the same speed for long
    manager.addFactoryPreset ("Silk Machine", "Strings & Brass", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "level"), 58 }, { s (0, "pos"), 66.7f }, { s (0, "random"), 0 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "oct"), 1 }, { s (1, "level"), 20 }, { s (1, "pos"), 66.7f }, { s (1, "random"), 0 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::wavetable) }, { s (2, "oct"), -1 }, { s (2, "level"), 10 }, { s (2, "pos"), 55 }, { s (2, "random"), 0 }, { s (2, "route"), is (Route::filter2) },
        { f (0, "type"), is (FilterType::high12) }, { f (0, "cutoff"), 210 }, { f (0, "reso"), 0 }, { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low12) }, { f (1, "from"), 1 }, { f (1, "cutoff"), 1700 }, { f (1, "reso"), 6 }, { f (1, "keys"), 25 },
        { e (0, "a"), 60 }, { e (0, "s"), 100 }, { e (0, "r"), 750 },
        { l (0, "shape"), is (LfoShape::drift) }, { l (0, "sync"), 0 }, { l (0, "rate"), 0.13f }, { l (0, "mode"), is (LfoMode::free) }, { l (0, "voice"), 0 }, { l (1, "shape"), is (LfoShape::drift) }, { l (1, "sync"), 0 }, { l (1, "rate"), 0.5f },
        { fx (Fx::chorus, "on"), 1 }, { fx (Fx::chorus, "type"), is (ChorusType::ensemble) }, { fx (Fx::chorus, "rate"), 0.58f }, { fx (Fx::chorus, "depth"), 32 }, { fx (Fx::chorus, "delay"), 9 }, { fx (Fx::chorus, "mix"), 18 },
        { fx (Fx::phaser, "on"), 1 }, { fx (Fx::phaser, "rate"), 0.09f }, { fx (Fx::phaser, "depth"), 72 }, { fx (Fx::phaser, "centre"), 1400 }, { fx (Fx::phaser, "feedback"), 38 }, { fx (Fx::phaser, "mix"), 4 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), is (ReverbType::plate) }, { fx (Fx::reverb, "decay"), 2.7f }, { fx (Fx::reverb, "size"), 70 }, { fx (Fx::reverb, "predelay"), 15 }, { fx (Fx::reverb, "tone"), 0 }, { fx (Fx::reverb, "mix"), 8 }, { fx (Fx::reverb, "duck"), 10 },
        { macro (0), 50 }, { macro (1), 45 }, { macro (2), 60 }, { macro (3), 30 }, { macro (4), 20 }, { macro (5), 35 }, { macro (6), 25 },
        { voice ("voices"), 12 }, { voice ("vel"), 20 }, { voice ("drift"), 8 }, { voice ("warmth"), 48 }, { ids::outGain, -4.8f } },
        [] (State& state)
        {
            for (int i = 0; i < 3; ++i) content (state, i, "Basic Shapes", nullptr, nullptr);
            macros (state, { "Open", "Violin", "Ensemble", "Phase", "Swell", "Space", "Cello" });
            route (state, srcLfo + 0, fx (Fx::chorus, "rate"), 6, true);
            route (state, srcLfo + 0, fx (Fx::phaser, "centre"), 8, true);
            route (state, srcLfo + 1, f (1, "cutoff"), 7, true);
            route (state, srcVelocity, f (1, "cutoff"), 8);
            route (state, srcWheel, fx (Fx::phaser, "mix"), 45);
            route (state, srcWheel, f (1, "cutoff"), 8);
            route (state, srcMacro + 0, f (1, "cutoff"), 28);
            route (state, srcMacro + 1, s (1, "level"), 48);
            route (state, srcMacro + 1, ids::outGain, -4);
            route (state, srcMacro + 2, fx (Fx::chorus, "mix"), 65);
            route (state, srcMacro + 2, fx (Fx::chorus, "depth"), 35);
            route (state, srcMacro + 3, fx (Fx::phaser, "mix"), 56);
            route (state, srcMacro + 4, e (0, "a"), 34);
            route (state, srcMacro + 4, e (0, "r"), 20);
            route (state, srcMacro + 5, fx (Fx::reverb, "mix"), 45);
            route (state, srcMacro + 6, s (2, "level"), 58);
            route (state, srcMacro + 6, ids::outGain, -3);
        });

    // one player in an empty hall. The bow scrapes before the string speaks, no two strokes are alike, and the vibrato comes late: its depth is
    // Vibrato less what LFO 3 has not yet let go of, which never rises above nothing
    manager.addFactoryPreset ("Lone Bow", "Strings & Brass", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "level"), 76 }, { s (0, "pos"), 32 }, { s (0, "w1t"), is (Warp::fmD) }, { s (0, "w1"), 9 }, { s (0, "random"), 0 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::spectral) }, { s (1, "level"), 10 }, { s (1, "pos"), 0 }, { s (1, "w1t"), is (Warp::fmD) }, { s (1, "w1"), 9 }, { s (1, "w2t"), is (Warp::lowCut) }, { s (1, "w2"), 30 },
        { s (3, "type"), is (SourceType::wavetable) }, { s (3, "oct"), -4 }, { s (3, "coarse"), -19 }, { s (3, "random"), 0 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 520 }, { f (0, "keys"), 45 }, { f (0, "reso"), 0 }, { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::peak) }, { f (1, "from"), 1 }, { f (1, "cutoff"), 1150 }, { f (1, "reso"), 18 },
        { e (0, "a"), 95 }, { e (0, "s"), 100 }, { e (0, "r"), 320 }, { e (1, "a"), 200 }, { e (1, "d"), 1100 }, { e (1, "s"), 42 }, { e (1, "r"), 300 }, { e (2, "a"), 0 }, { e (2, "h"), 25 }, { e (2, "d"), 150 }, { e (2, "s"), 0 }, { e (2, "r"), 90 },
        { l (0, "shape"), is (LfoShape::drift) }, { l (0, "sync"), 0 }, { l (0, "rate"), 1.6f }, { l (1, "shape"), is (LfoShape::drift) }, { l (1, "sync"), 0 }, { l (1, "rate"), 0.35f }, { l (2, "sync"), 0 }, { l (2, "mode"), is (LfoMode::envelope) }, { l (2, "rate"), 0.8f },
        { fx (Fx::eq, "on"), 1 }, { fx (Fx::eq, "lowgain"), 0 }, { fx (Fx::eq, "lowfreq"), 280 }, { fx (Fx::eq, "midgain"), -2 }, { fx (Fx::eq, "midfreq"), 1900 }, { fx (Fx::eq, "highfreq"), 5000 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), is (ReverbType::hall) }, { fx (Fx::reverb, "decay"), 3 }, { fx (Fx::reverb, "size"), 72 }, { fx (Fx::reverb, "predelay"), 38 }, { fx (Fx::reverb, "tone"), -3 }, { fx (Fx::reverb, "mix"), 14 }, { fx (Fx::reverb, "duck"), 35 },
        { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 118 }, { fx (Fx::width, "mono"), 150 },
        { macro (0), 45 }, { macro (1), 50 }, { macro (2), 30 }, { macro (3), 40 }, { macro (4), 10 }, { macro (5), 40 },
        { voice ("mode"), 1 }, { voice ("legato"), 1 }, { voice ("glide"), 55 }, { voice ("vel"), 50 }, { voice ("drift"), 18 }, { voice ("warmth"), 38 }, { ids::outGain, -3.6f } },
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
            route (state, srcLfo + 0, s (0, "pos"), 22, true);
            route (state, srcLfo + 0, f (0, "cutoff"), 7, true);
            route (state, srcLfo + 0, s (0, "level"), 4, true);
            route (state, srcLfo + 1, f (0, "cutoff"), 5, true);
            route (state, srcLfo + 1, s (1, "pos"), 30);
            route (state, srcRandom, s (0, "pos"), 14, true);
            route (state, srcRandom, e (0, "a"), 6, true);
            route (state, srcEnv + 1, f (0, "cutoff"), 22);
            route (state, srcEnv + 2, s (1, "level"), 34);
            route (state, srcVelocity, f (0, "cutoff"), 14);
            route (state, srcVelocity, s (1, "level"), 6);
            route (state, srcWheel, f (0, "cutoff"), 16);
            route (state, srcWheel, s (0, "level"), 10);
            route (state, srcMacro + 0, f (0, "cutoff"), 34);
            route (state, srcMacro + 0, s (0, "pos"), 40);
            route (state, srcMacro + 2, s (1, "level"), 62);
            route (state, srcMacro + 2, ids::outGain, -5);
            route (state, srcMacro + 3, f (1, "reso"), 50);
            route (state, srcMacro + 3, fx (Fx::eq, "lowgain"), 22);
            route (state, srcMacro + 3, ids::outGain, -5);
            route (state, srcMacro + 4, e (0, "a"), 25);
            route (state, srcMacro + 4, e (1, "a"), 20);
            route (state, srcMacro + 5, fx (Fx::reverb, "mix"), 44);
        });

    // brass from voltage: two saws and a filter that says the note. The players reach for the pitch, no two at once, and let it fall when they are done
    manager.addFactoryPreset ("Copper Fanfare", "Strings & Brass", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "level"), 68 }, { s (0, "pos"), 66.7f }, { s (0, "fine"), -30 }, { s (0, "unison"), 3 }, { s (0, "detune"), 20 }, { s (0, "blend"), 30 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "level"), 40 }, { s (1, "pos"), 74 }, { s (1, "fine"), -24 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::wavetable) }, { s (2, "oct"), -1 }, { s (2, "level"), 0 }, { s (2, "pos"), 80 }, { s (2, "fine"), -30 },
        { f (0, "type"), is (FilterType::low24) }, { f (0, "cutoff"), 210 }, { f (0, "reso"), 22 }, { f (0, "keys"), 45 }, { f (0, "drive"), 22 },
        { e (0, "a"), 24 }, { e (0, "s"), 100 }, { e (0, "r"), 280 }, { e (1, "a"), 60 }, { e (1, "d"), 700 }, { e (1, "s"), 46 }, { e (1, "r"), 280 }, { e (2, "a"), 0 }, { e (2, "d"), 120 }, { e (2, "s"), 0 }, { e (3, "a"), 0 }, { e (3, "s"), 100 }, { e (3, "r"), 420 }, { e (3, "rc"), 20 },
        { l (0, "shape"), is (LfoShape::drift) }, { l (0, "sync"), 0 }, { l (0, "rate"), 0.8f },
        { fx (Fx::drive, "on"), 1 }, { fx (Fx::drive, "type"), is (DriveType::transformer) }, { fx (Fx::drive, "amount"), 14 },
        { fx (Fx::chorus, "on"), 1 }, { fx (Fx::chorus, "type"), is (ChorusType::vintage) }, { fx (Fx::chorus, "rate"), 0.6f }, { fx (Fx::chorus, "depth"), 45 }, { fx (Fx::chorus, "delay"), 4 }, { fx (Fx::chorus, "mix"), 10 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), is (ReverbType::plate) }, { fx (Fx::reverb, "decay"), 2.4f }, { fx (Fx::reverb, "size"), 70 }, { fx (Fx::reverb, "predelay"), 28 }, { fx (Fx::reverb, "tone"), 0 }, { fx (Fx::reverb, "mix"), 8 }, { fx (Fx::reverb, "duck"), 30 },
        { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 105 }, { fx (Fx::width, "mono"), 140 },
        { macro (0), 45 }, { macro (1), 20 }, { macro (2), 30 }, { macro (3), 35 }, { macro (4), 25 }, { macro (5), 35 },
        { voice ("voices"), 8 }, { voice ("vel"), 45 }, { voice ("drift"), 24 }, { voice ("quality"), 0 }, { voice ("warmth"), 42 }, { ids::outGain, -7 } },
        [] (State& state)
        {
            for (int i : { 0, 1, 2 })
            {
                content (state, i, "Basic Shapes", nullptr, nullptr);
                route (state, srcEnv + 2, s (i, "fine"), -14);
                route (state, srcEnv + 3, s (i, "fine"), 15);
            }
            macros (state, { "Blare", "Swell", "Low", "Wide", "Grit", "Space" });
            route (state, srcEnv + 1, f (0, "cutoff"), 43);
            route (state, srcRandom, e (1, "a"), 9, true);
            route (state, srcLfo + 0, f (0, "cutoff"), 8, true);
            route (state, srcVelocity, f (0, "cutoff"), 16);
            route (state, srcVelocity, e (1, "a"), -6);
            route (state, srcWheel, f (0, "cutoff"), 18);
            route (state, srcMacro + 0, f (0, "cutoff"), 30);
            route (state, srcMacro + 1, e (0, "a"), 25);
            route (state, srcMacro + 1, e (1, "a"), 38);
            route (state, srcMacro + 2, s (2, "level"), 68);
            route (state, srcMacro + 3, s (0, "detune"), 22);
            route (state, srcMacro + 3, s (0, "blend"), 50);
            route (state, srcMacro + 3, fx (Fx::chorus, "mix"), 60);
            route (state, srcMacro + 4, fx (Fx::drive, "amount"), 86);
            route (state, srcMacro + 4, fx (Fx::drive, "tone"), 14);
            route (state, srcMacro + 4, f (0, "drive"), 50);
            route (state, srcMacro + 4, ids::outGain, 3);
            route (state, srcMacro + 5, fx (Fx::reverb, "mix"), 44);
        });

    // horns across a valley: how hard they are blown is the wheel, from a hum to full bells, and the other side answers, later and darker
    manager.addFactoryPreset ("Valley Horns", "Strings & Brass", List {
        { s (0, "type"), is (SourceType::spectral) }, { s (0, "level"), 72 }, { s (0, "pos"), 20 }, { s (0, "unison"), 3 }, { s (0, "detune"), 32 }, { s (0, "blend"), 65 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "level"), 42 }, { s (1, "pos"), 18 }, { s (1, "fine"), -4 }, { s (1, "unison"), 2 }, { s (1, "detune"), 20 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::wavetable) }, { s (2, "oct"), -1 }, { s (2, "level"), 0 }, { s (2, "pos"), 30 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 1150 }, { f (0, "keys"), 40 }, { f (0, "reso"), 5 }, { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::band12) }, { f (1, "from"), 1 }, { f (1, "cutoff"), 1250 }, { f (1, "reso"), 22 }, { f (1, "mix"), 0 },
        { e (0, "a"), 210 }, { e (0, "s"), 100 }, { e (0, "r"), 680 }, { e (1, "a"), 520 }, { e (1, "d"), 1800 }, { e (1, "s"), 62 }, { e (1, "r"), 700 },
        { l (0, "shape"), is (LfoShape::drift) }, { l (0, "sync"), 0 }, { l (0, "rate"), 1.1f }, { l (1, "shape"), is (LfoShape::drift) }, { l (1, "sync"), 0 }, { l (1, "rate"), 0.9f },
        { fx (Fx::drive, "on"), 1 }, { fx (Fx::drive, "type"), is (DriveType::transformer) }, { fx (Fx::drive, "amount"), 16 },
        { fx (Fx::delay, "on"), 1 }, { fx (Fx::delay, "type"), is (DelayType::tape) }, { fx (Fx::delay, "div"), div ("1/2") }, { fx (Fx::delay, "feedback"), 40 }, { fx (Fx::delay, "tone"), -16 }, { fx (Fx::delay, "width"), 95 }, { fx (Fx::delay, "mix"), 4 }, { fx (Fx::delay, "duck"), 55 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), is (ReverbType::cathedral) }, { fx (Fx::reverb, "decay"), 5.6f }, { fx (Fx::reverb, "size"), 90 }, { fx (Fx::reverb, "predelay"), 55 }, { fx (Fx::reverb, "tone"), -8 }, { fx (Fx::reverb, "mix"), 10 }, { fx (Fx::reverb, "duck"), 40 },
        { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 105 }, { fx (Fx::width, "mono"), 150 },
        { macro (0), 35 }, { macro (1), 30 }, { macro (2), 0 }, { macro (3), 20 }, { macro (4), 45 }, { macro (5), 40 },
        { voice ("voices"), 8 }, { voice ("vel"), 45 }, { voice ("drift"), 34 }, { voice ("spread"), 25 }, { voice ("quality"), 0 }, { voice ("warmth"), 35 }, { ids::outGain, -7 } },
        [] (State& state)
        {
            content (state, 0, nullptr, "Slow Brass", nullptr);
            content (state, 1, "Brass Swell", nullptr, nullptr);
            content (state, 2, "Brass Swell", nullptr, nullptr);
            macros (state, { "Blow", "Low", "Mute", "Swell", "Space", "Answer" });
            route (state, srcEnv + 1, s (0, "pos"), 20);
            route (state, srcEnv + 1, s (1, "pos"), 18);
            route (state, srcEnv + 1, f (0, "cutoff"), 8);
            route (state, srcLfo + 0, s (0, "pos"), 22, true);
            route (state, srcLfo + 0, s (0, "level"), 7, true);
            route (state, srcLfo + 1, s (1, "pos"), 22, true);
            route (state, srcLfo + 1, f (0, "cutoff"), 8, true);
            route (state, srcRandom, e (0, "a"), 6, true);
            for (int from : { (int) srcMacro, (int) srcWheel })
            {
                const float most = from == srcMacro ? 1.0f : 0.6f;
                route (state, from, s (0, "pos"), 46 * most);
                route (state, from, s (1, "pos"), 55 * most);
                route (state, from, f (0, "cutoff"), 30 * most);
            }
            route (state, srcVelocity, f (0, "cutoff"), 12);
            route (state, srcVelocity, s (1, "pos"), 10);
            route (state, srcMacro + 1, s (2, "level"), 68);
            route (state, srcMacro + 2, f (1, "mix"), 88);
            route (state, srcMacro + 3, e (0, "a"), 24);
            route (state, srcMacro + 3, e (1, "a"), 20);
            route (state, srcMacro + 4, fx (Fx::reverb, "mix"), 52);
            route (state, srcMacro + 5, fx (Fx::delay, "mix"), 46);
        });

    // off the string: short bows that bite with the velocity, set down at another place each time, and that may bounce before they lie still
    manager.addFactoryPreset ("Short Bows", "Strings & Brass", List {
        { s (0, "type"), is (SourceType::sample) }, { s (0, "level"), 74 }, { s (0, "pos"), 8 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "level"), 44 }, { s (1, "pos"), 70 }, { s (1, "unison"), 5 }, { s (1, "detune"), 36 }, { s (1, "blend"), 85 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::spectral) }, { s (2, "oct"), 1 }, { s (2, "level"), 0 }, { s (2, "pos"), 0 }, { s (2, "route"), is (Route::filter2) },
        { s (3, "on"), 1 }, { s (3, "type"), is (SourceType::wavetable) }, { s (3, "oct"), -1 }, { s (3, "level"), 0 }, { s (3, "pos"), 30 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 1350 }, { f (0, "keys"), 40 }, { f (0, "reso"), 0 }, { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low24) }, { f (1, "cutoff"), 50 }, { f (1, "keys"), 40 }, { f (1, "reso"), 0 },
        { e (0, "a"), 6 }, { e (0, "d"), 950 }, { e (0, "s"), 0 }, { e (0, "r"), 190 }, { e (0, "dc"), -80 }, { e (1, "a"), 3 }, { e (1, "d"), 180 }, { e (1, "s"), 0 },
        { fx (Fx::drive, "on"), 1 }, { fx (Fx::drive, "type"), is (DriveType::soft) }, { fx (Fx::drive, "amount"), 14 },
        { fx (Fx::comp, "on"), 1 }, { fx (Fx::comp, "amount"), 35 }, { fx (Fx::comp, "attack"), 2 }, { fx (Fx::comp, "release"), 120 },
        { fx (Fx::delay, "on"), 1 }, { fx (Fx::delay, "type"), is (DelayType::tape) }, { fx (Fx::delay, "div"), div ("1/16") }, { fx (Fx::delay, "feedback"), 42 }, { fx (Fx::delay, "tone"), 5 }, { fx (Fx::delay, "width"), 55 }, { fx (Fx::delay, "mix"), 0 }, { fx (Fx::delay, "duck"), 0 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), is (ReverbType::chamber) }, { fx (Fx::reverb, "decay"), 2.1f }, { fx (Fx::reverb, "size"), 70 }, { fx (Fx::reverb, "predelay"), 14 }, { fx (Fx::reverb, "tone"), 5 }, { fx (Fx::reverb, "mix"), 10 }, { fx (Fx::reverb, "duck"), 25 },
        { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 108 }, { fx (Fx::width, "mono"), 140 },
        { macro (0), 45 }, { macro (1), 35 }, { macro (2), 40 }, { macro (3), 30 }, { macro (4), 36 }, { macro (5), 22 },
        { voice ("voices"), 12 }, { voice ("vel"), 65 }, { voice ("drift"), 30 }, { voice ("spread"), 30 }, { voice ("quality"), 0 }, { voice ("warmth"), 35 }, { ids::outGain, 0.8f } },
        [] (State& state)
        {
            content (state, 0, nullptr, nullptr, "Tape Strings");
            content (state, 1, "Bowed Edge", nullptr, nullptr);
            content (state, 2, nullptr, "Silk Bows", nullptr);
            content (state, 3, "Bowed Edge", nullptr, nullptr);
            Patch::writeFxOrder (state, { (int) Fx::drive, (int) Fx::comp, (int) Fx::eq, (int) Fx::chorus, (int) Fx::phaser, (int) Fx::delay, (int) Fx::reverb, (int) Fx::width });
            macros (state, { "Bite", "Length", "Players", "Low", "Space", "Bounce" });
            route (state, srcEnv + 1, f (1, "cutoff"), 78);
            route (state, srcEnv + 1, f (0, "cutoff"), 12);
            route (state, srcRandom, s (0, "pos"), 6, true);
            route (state, srcRandom, s (1, "pos"), 32, true);
            route (state, srcRandom, s (1, "detune"), 20, true);
            route (state, srcRandom, f (0, "cutoff"), 4, true);
            route (state, srcVelocity, f (0, "cutoff"), 20);
            route (state, srcVelocity, s (2, "level"), 25);
            route (state, srcWheel, e (0, "d"), 20);
            route (state, srcMacro + 0, s (2, "level"), 70);
            route (state, srcMacro + 0, f (0, "cutoff"), 24);
            route (state, srcMacro + 1, e (0, "d"), 30);
            route (state, srcMacro + 1, e (0, "r"), 25);
            route (state, srcMacro + 2, s (1, "level"), 42);
            route (state, srcMacro + 3, s (3, "level"), 70);
            route (state, srcMacro + 4, fx (Fx::reverb, "mix"), 46);
            route (state, srcMacro + 5, fx (Fx::delay, "mix"), 50);
            route (state, srcMacro + 5, fx (Fx::delay, "feedback"), 12);
        });

    // bows that tremble near the bridge: every layer shivers with a chance of its own, and the cold air above them rings in octaves
    manager.addFactoryPreset ("Cold Tremolo", "Strings & Brass", List {
        { s (0, "type"), is (SourceType::spectral) }, { s (0, "level"), 58 }, { s (0, "pos"), 78 }, { s (0, "unison"), 3 }, { s (0, "detune"), 32 }, { s (0, "pan"), -25 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "oct"), 1 }, { s (1, "level"), 42 }, { s (1, "pos"), 84 }, { s (1, "unison"), 4 }, { s (1, "detune"), 32 }, { s (1, "pan"), 25 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::spectral) }, { s (2, "oct"), 2 }, { s (2, "level"), 0 }, { s (2, "pos"), 60 }, { s (2, "w1t"), is (Warp::stretch) }, { s (2, "w1"), 10 },
        { f (0, "type"), is (FilterType::high12) }, { f (0, "cutoff"), 230 }, { f (0, "keys"), 60 }, { f (0, "reso"), 0 }, { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low12) }, { f (1, "from"), 1 }, { f (1, "cutoff"), 1900 }, { f (1, "keys"), 30 }, { f (1, "reso"), 0 },
        { e (0, "a"), 180 }, { e (0, "s"), 100 }, { e (0, "r"), 650 },
        { l (0, "shape"), is (LfoShape::drift) }, { l (0, "sync"), 0 }, { l (0, "rate"), 2.2f }, { l (0, "stereo"), 50 }, { l (1, "shape"), is (LfoShape::triangle) }, { l (1, "sync"), 0 }, { l (1, "rate"), 8 }, { l (1, "stereo"), 50 },
        { l (2, "shape"), is (LfoShape::drift) }, { l (2, "sync"), 0 }, { l (2, "rate"), 0.19f },
        { fx (Fx::eq, "on"), 1 }, { fx (Fx::eq, "midgain"), 0 }, { fx (Fx::eq, "midfreq"), 2900 }, { fx (Fx::eq, "midq"), 0.8f },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), is (ReverbType::halo) }, { fx (Fx::reverb, "decay"), 5 }, { fx (Fx::reverb, "size"), 82 }, { fx (Fx::reverb, "predelay"), 16 }, { fx (Fx::reverb, "tone"), 5 }, { fx (Fx::reverb, "mix"), 8 }, { fx (Fx::reverb, "duck"), 15 },
        { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 100 }, { fx (Fx::width, "mono"), 160 },
        { macro (0), 40 }, { macro (1), 45 }, { macro (2), 30 }, { macro (3), 15 }, { macro (4), 40 },
        { voice ("voices"), 8 }, { voice ("vel"), 45 }, { voice ("drift"), 34 }, { voice ("spread"), 30 }, { voice ("quality"), 0 }, { voice ("warmth"), 38 }, { ids::outGain, -7.6f } },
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
            route (state, srcLfo + 2, f (1, "cutoff"), 6, true);
            route (state, srcLfo + 2, s (1, "pos"), 14, true);
            route (state, srcRandom, l (1, "rate"), 3, true);
            route (state, srcVelocity, f (1, "cutoff"), 12);
            route (state, srcWheel, f (1, "cutoff"), 18);
            route (state, srcWheel, l (0, "rate"), 5);
            route (state, srcMacro + 0, l (0, "rate"), 9);
            route (state, srcMacro + 0, l (1, "rate"), 6);
            route (state, srcMacro + 0, s (1, "level"), 16);
            route (state, srcMacro + 1, f (1, "cutoff"), 28);
            route (state, srcMacro + 1, fx (Fx::eq, "midgain"), 20);
            route (state, srcMacro + 1, ids::outGain, -3);
            route (state, srcMacro + 2, s (2, "level"), 72);
            route (state, srcMacro + 2, ids::outGain, -7);
            route (state, srcMacro + 3, e (0, "a"), 28);
            route (state, srcMacro + 4, fx (Fx::reverb, "mix"), 50);
        });

    // a swell drawn as one shape: slow, slower, then all at once. At the top the players stop and the room goes on without them, until out of the
    // hum the next one begins, for as long as the keys are held
    manager.addFactoryPreset ("Long Climb", "Strings & Brass", List {
        { s (0, "type"), is (SourceType::spectral) }, { s (0, "level"), 34 }, { s (0, "pos"), 8 }, { s (0, "unison"), 3 }, { s (0, "detune"), 28 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "level"), 0 }, { s (1, "pos"), 35 }, { s (1, "unison"), 5 }, { s (1, "detune"), 40 }, { s (1, "blend"), 90 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::granular) }, { s (2, "oct"), 1 }, { s (2, "pos"), 10 }, { s (2, "size"), 180 }, { s (2, "spray"), 25 }, { s (2, "grains"), 10 }, { s (2, "level"), 0 }, { s (2, "route"), is (Route::filter2) },
        { f (0, "type"), is (FilterType::low24) }, { f (0, "cutoff"), 300 }, { f (0, "keys"), 45 }, { f (0, "reso"), 12 }, { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::band12) }, { f (1, "cutoff"), 300 }, { f (1, "reso"), 25 },
        { e (0, "a"), 250 }, { e (0, "s"), 100 }, { e (0, "r"), 900 }, { l (0, "sync"), 0 }, { l (0, "rate"), 0.15f }, { l (0, "smooth"), 4 }, { l (1, "sync"), 0 }, { l (1, "rate"), 0.15f }, { l (1, "smooth"), 6 },
        { l (2, "shape"), is (LfoShape::drift) }, { l (2, "sync"), 0 }, { l (2, "rate"), 0.9f }, { l (2, "stereo"), 60 },
        { fx (Fx::drive, "on"), 1 }, { fx (Fx::drive, "type"), is (DriveType::tube) }, { fx (Fx::drive, "amount"), 22 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), is (ReverbType::bloom) }, { fx (Fx::reverb, "decay"), 6.5f }, { fx (Fx::reverb, "size"), 90 }, { fx (Fx::reverb, "predelay"), 10 }, { fx (Fx::reverb, "tone"), 0 }, { fx (Fx::reverb, "mix"), 8 }, { fx (Fx::reverb, "duck"), 0 },
        { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 105 }, { fx (Fx::width, "mono"), 150 },
        { macro (0), 40 }, { macro (1), 40 }, { macro (2), 40 }, { macro (3), 30 }, { macro (4), 40 },
        { voice ("voices"), 8 }, { voice ("vel"), 45 }, { voice ("drift"), 28 }, { voice ("quality"), 0 }, { voice ("warmth"), 42 }, { ids::outGain, -1.4f } },
        [] (State& state)
        {
            content (state, 0, nullptr, "Slow Brass", nullptr);
            content (state, 1, "Bowed Edge", nullptr, nullptr);
            content (state, 2, nullptr, nullptr, "Rising Air");
            shape (state, 0, { { 0, 0, 0.35f }, { 0.8f, 1, 0 }, { 0.84f, 1, -0.3f }, { 1, 0, 0 } });
            shape (state, 1, { { 0, 0.3f, -0.3f }, { 0.3f, 0, 0 }, { 0.78f, 0, 0 }, { 0.88f, 1, 0 }, { 1, 0.3f, 0 } });     // the room, when the climb is over
            macros (state, { "Open", "Bows", "Air", "Pace", "Space" });
            route (state, srcLfo + 0, f (0, "cutoff"), 40);
            route (state, srcLfo + 0, f (1, "cutoff"), 40);
            route (state, srcLfo + 0, s (0, "pos"), 55);
            route (state, srcLfo + 0, s (0, "level"), 38);
            route (state, srcLfo + 0, s (1, "level"), 46);
            route (state, srcLfo + 0, s (2, "pos"), 60);
            route (state, srcLfo + 0, s (2, "level"), 25);
            route (state, srcLfo + 1, fx (Fx::reverb, "mix"), 26);
            route (state, srcLfo + 2, s (1, "pos"), 22, true);
            route (state, srcLfo + 2, f (0, "cutoff"), 4, true);
            route (state, srcVelocity, f (0, "cutoff"), 8);
            route (state, srcWheel, f (0, "cutoff"), 20);
            route (state, srcMacro + 0, f (0, "cutoff"), 28);
            route (state, srcMacro + 1, s (1, "level"), 40);
            route (state, srcMacro + 1, ids::outGain, -3);
            route (state, srcMacro + 2, s (2, "level"), 65);
            route (state, srcMacro + 2, ids::outGain, -8);
            for (int k = 0; k < 2; ++k) route (state, srcMacro + 3, l (k, "rate"), 32);
            route (state, srcMacro + 4, fx (Fx::reverb, "mix"), 50);
        });
}

} // namespace stsynth::presets
