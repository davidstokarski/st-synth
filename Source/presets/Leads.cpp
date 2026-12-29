#include "Kit.h"

/*  Leads. Vibrato by hand: source D is off, so nobody hears it, and plays a sine that stays near 5.5 Hz whatever key is held (Octave, Semitones and
    Coarse take it down there, the route from Note to Coarse undoes the keys). "FM from D" on the sources that sound turns it into
    vibrato, and the mod wheel or a macro sets how deep it is: twice the amount is four times the depth.
    A lead stands in front of its space: echoes and reverb are ducked by the notes and come forward between and after them. */

namespace stsynth::presets
{

using ids::fx; using ids::macro; using ids::sub; using ids::voice;

static List withVibrato (List p)
{
    p.insert (p.end(), { { s (3, "type"), is (SourceType::wavetable) }, { s (3, "oct"), -4 }, { s (3, "semi"), -12 }, { s (3, "coarse"), -6.9f }, { s (3, "pos"), 0 }, { s (3, "random"), 0 } });
    return p;
}
/** `w1` or `w2` of these sources is "FM from D"; the wheel brings it in, pressure less of it. */
static void handVibrato (State& state, std::initializer_list<juce::String> amounts, float percent)
{
    content (state, 3, "Basic Shapes", nullptr, nullptr);
    route (state, srcNote, s (3, "coarse"), -62.5f);
    for (auto& a : amounts) { route (state, srcWheel, a, percent); route (state, srcPressure, a, 0.7f * percent); }
}
/** An LFO that is always up. A negative route from it holds a level below nothing until an envelope and a macro lift it out together. */
static void alwaysUp (State& state, int lfo) { shape (state, lfo, { { 0, 1, 0 }, { 1, 1, 0 } }); }

void addLeads (st::PresetManager& manager)
{
    // two saws and a ladder, one voice, gliding. Who holds a note gives it line: it climbs, and an octave begins to sing above it
    manager.addFactoryPreset ("Runaway Kite", "Leads", withVibrato ({
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "pos"), 66.7f }, { s (0, "level"), 68 }, { s (0, "w2t"), is (Warp::fmD) },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "pos"), 66.7f }, { s (1, "fine"), 6 }, { s (1, "level"), 62 }, { s (1, "w2t"), is (Warp::fmD) },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::spectral) }, { s (2, "oct"), 1 }, { s (2, "pos"), 45 }, { s (2, "unison"), 2 }, { s (2, "detune"), 18 }, { s (2, "blend"), 100 }, { s (2, "level"), 0 }, { s (2, "w2t"), is (Warp::fmD) }, { s (2, "route"), is (Route::filter2) },
        { sub ("on"), 1 }, { sub ("shape"), is (SubShape::square) }, { sub ("level"), 34 }, { sub ("route"), is (Route::filter1) },
        { f (0, "type"), is (FilterType::ladder) }, { f (0, "cutoff"), 150 }, { f (0, "reso"), 30 }, { f (0, "drive"), 32 }, { f (0, "keys"), 55 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low12) }, { f (1, "cutoff"), 4800 }, { f (1, "reso"), 5 },
        { e (0, "a"), 4 }, { e (0, "d"), 700 }, { e (0, "s"), 88 }, { e (0, "r"), 220 }, { e (1, "a"), 3 }, { e (1, "d"), 420 }, { e (1, "s"), 22 }, { e (1, "r"), 260 },
        { e (2, "a"), 1300 }, { e (2, "ac"), 30 }, { e (2, "s"), 100 }, { e (2, "r"), 420 },
        { l (0, "shape"), is (LfoShape::drift) }, { l (0, "sync"), 0 }, { l (0, "rate"), 0.31f },
        { macro (0), 45 }, { macro (1), 20 }, { macro (2), 25 }, { macro (3), 15 }, { macro (4), 50 }, { macro (5), 35 }, { macro (6), 35 },
        { fx (Fx::drive, "on"), 1 }, { fx (Fx::drive, "type"), is (DriveType::tube) }, { fx (Fx::drive, "amount"), 14 },
        { fx (Fx::chorus, "on"), 1 }, { fx (Fx::chorus, "type"), is (ChorusType::dimension) }, { fx (Fx::chorus, "rate"), 0.27f }, { fx (Fx::chorus, "depth"), 45 }, { fx (Fx::chorus, "delay"), 11 }, { fx (Fx::chorus, "mix"), 35 },
        { fx (Fx::delay, "on"), 1 }, { fx (Fx::delay, "type"), is (DelayType::tape) }, { fx (Fx::delay, "div"), div ("1/8 D") }, { fx (Fx::delay, "feedback"), 38 }, { fx (Fx::delay, "tone"), -5 }, { fx (Fx::delay, "width"), 75 }, { fx (Fx::delay, "mix"), 6 }, { fx (Fx::delay, "duck"), 50 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), is (ReverbType::hall) }, { fx (Fx::reverb, "decay"), 3.4f }, { fx (Fx::reverb, "size"), 75 }, { fx (Fx::reverb, "predelay"), 36 }, { fx (Fx::reverb, "tone"), 0 }, { fx (Fx::reverb, "mix"), 8 }, { fx (Fx::reverb, "duck"), 50 },
        { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 125 }, { fx (Fx::width, "mono"), 150 },
        { voice ("mode"), 1 }, { voice ("legato"), 1 }, { voice ("glide"), 65 }, { voice ("drift"), 14 }, { voice ("vel"), 40 }, { voice ("warmth"), 40 }, { ids::outGain, -2 } }),
        [] (State& state)
        {
            for (int i = 0; i < 2; ++i) content (state, i, "Basic Shapes", nullptr, nullptr);
            content (state, 2, nullptr, "Silk Bows", nullptr);
            alwaysUp (state, 1);
            macros (state, { "Open", "Bite", "Fat", "Grit", "Climb", "Echo", "Space" });
            route (state, srcMacro + 0, f (0, "cutoff"), 36);
            route (state, srcMacro + 1, f (0, "reso"), 46);
            route (state, srcMacro + 1, ids::outGain, -2);
            route (state, srcMacro + 2, s (1, "fine"), 8);
            route (state, srcMacro + 2, sub ("level"), 45);
            route (state, srcMacro + 3, fx (Fx::drive, "amount"), 65);
            route (state, srcMacro + 3, fx (Fx::drive, "tone"), 14);
            route (state, srcMacro + 4, s (2, "level"), 46);
            route (state, srcMacro + 4, f (0, "cutoff"), 8);
            route (state, srcMacro + 5, fx (Fx::delay, "mix"), 42);
            route (state, srcMacro + 6, fx (Fx::reverb, "mix"), 46);
            route (state, srcEnv + 1, f (0, "cutoff"), 36);
            route (state, srcEnv + 2, f (0, "cutoff"), 9);
            route (state, srcEnv + 2, s (2, "level"), 70);
            route (state, srcLfo + 1, s (2, "level"), -50);
            route (state, srcLfo + 0, f (0, "cutoff"), 8, true);
            route (state, srcLfo + 0, s (2, "pos"), 30, true);
            for (int i = 0; i < 2; ++i) route (state, srcEnv + 2, s (i, "w2"), 9);          // a held note begins to sway by itself
            route (state, srcVelocity, f (0, "cutoff"), 14);
            route (state, srcWheel, f (0, "cutoff"), 10);
            handVibrato (state, { s (0, "w2"), s (1, "w2"), s (2, "w2") }, 30);
        });

    // two torn saws, left and right of a whole one, that take the same corner one after the other: up, round, and down
    manager.addFactoryPreset ("Sharp Corner", "Leads", withVibrato ({
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "pos"), 60 }, { s (0, "random"), 0 }, { s (0, "pan"), -45 }, { s (0, "level"), 62 }, { s (0, "w1t"), is (Warp::sync) }, { s (0, "w1"), 22 }, { s (0, "w2t"), is (Warp::fmD) },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "pos"), 60 }, { s (1, "random"), 0 }, { s (1, "pan"), 45 }, { s (1, "level"), 62 }, { s (1, "w1t"), is (Warp::sync) }, { s (1, "w1"), 19 }, { s (1, "w2t"), is (Warp::fmD) },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::wavetable) }, { s (2, "pos"), 58 }, { s (2, "random"), 0 }, { s (2, "level"), 50 }, { s (2, "w2t"), is (Warp::fmD) },
        { sub ("on"), 1 }, { sub ("shape"), is (SubShape::square) }, { sub ("level"), 56 }, { sub ("route"), is (Route::filter1) },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 460 }, { f (0, "reso"), 22 }, { f (0, "drive"), 20 }, { f (0, "keys"), 40 },
        { f (1, "on"), 1 }, { f (1, "from"), 1 }, { f (1, "type"), is (FilterType::high12) }, { f (1, "cutoff"), 130 }, { f (1, "reso"), 5 },
        { e (0, "a"), 2 }, { e (0, "d"), 800 }, { e (0, "s"), 84 }, { e (0, "r"), 160 },
        { l (0, "mode"), is (LfoMode::envelope) }, { l (0, "sync"), 0 }, { l (0, "rate"), 2.8f }, { l (1, "mode"), is (LfoMode::envelope) }, { l (1, "sync"), 0 }, { l (1, "rate"), 1.9f },
        { l (2, "shape"), is (LfoShape::drift) }, { l (2, "sync"), 0 }, { l (2, "rate"), 0.37f }, { l (3, "shape"), is (LfoShape::drift) }, { l (3, "sync"), 0 }, { l (3, "rate"), 0.29f },
        { macro (0), 35 }, { macro (1), 35 }, { macro (2), 50 }, { macro (3), 25 }, { macro (4), 32 }, { macro (5), 30 },
        { fx (Fx::drive, "on"), 1 }, { fx (Fx::drive, "type"), is (DriveType::diode) }, { fx (Fx::drive, "amount"), 16 },
        { fx (Fx::delay, "on"), 1 }, { fx (Fx::delay, "type"), is (DelayType::bucket) }, { fx (Fx::delay, "div"), div ("1/8") }, { fx (Fx::delay, "feedback"), 36 }, { fx (Fx::delay, "tone"), 5 }, { fx (Fx::delay, "width"), 90 }, { fx (Fx::delay, "mix"), 5 }, { fx (Fx::delay, "duck"), 45 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), is (ReverbType::plate) }, { fx (Fx::reverb, "decay"), 1.9f }, { fx (Fx::reverb, "size"), 60 }, { fx (Fx::reverb, "predelay"), 24 }, { fx (Fx::reverb, "tone"), -5 }, { fx (Fx::reverb, "mix"), 5 }, { fx (Fx::reverb, "duck"), 40 },
        { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 110 }, { fx (Fx::width, "mono"), 150 },
        { voice ("mode"), 1 }, { voice ("glide"), 45 }, { voice ("drift"), 8 }, { voice ("vel"), 40 }, { voice ("warmth"), 50 }, { ids::outGain, -5.7f } }),
        [] (State& state)
        {
            for (int i = 0; i < 3; ++i) content (state, i, "Basic Shapes", nullptr, nullptr);
            for (int k = 0; k < 2; ++k) shape (state, k, { { 0, 0.3f, 0.1f }, { 0.17f, 1, -0.1f }, { 0.24f, 0.55f, -0.35f }, { 1, 0.1f, 0 } });
            macros (state, { "Tear", "Sweep", "Open", "Grit", "Echo", "Space" });
            for (int i = 0; i < 2; ++i)
            {
                route (state, srcLfo + i, s (i, "w1"), 35);
                route (state, srcLfo + 2 + i, s (i, "w1"), 9, true);
                route (state, srcMacro + 0, s (i, "w1"), 24);
                route (state, srcMacro + 1, l (i, "rate"), -28);
                route (state, srcVelocity, s (i, "w1"), 8);
                route (state, srcWheel, s (i, "w1"), 10);
            }
            route (state, srcLfo + 0, f (0, "cutoff"), 18);
            route (state, srcMacro + 2, f (0, "cutoff"), 30);
            route (state, srcMacro + 3, fx (Fx::drive, "amount"), 70);
            route (state, srcMacro + 3, fx (Fx::drive, "tone"), 14);
            route (state, srcMacro + 4, fx (Fx::delay, "mix"), 45);
            route (state, srcMacro + 5, fx (Fx::reverb, "mix"), 46);
            route (state, srcVelocity, f (0, "cutoff"), 18);
            route (state, srcLfo + 2, f (0, "cutoff"), 5, true);
            handVibrato (state, { s (0, "w2"), s (1, "w2"), s (2, "w2") }, 30);
        });

    // whistled across a valley: breath first, then the note slides up into itself, and the far side answers an octave higher
    manager.addFactoryPreset ("Willow Whistle", "Leads", withVibrato ({
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "route"), is (Route::direct) }, { s (0, "pos"), 8 }, { s (0, "level"), 80 }, { s (0, "w2t"), is (Warp::fmD) }, { s (0, "w2"), 0 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::spectral) }, { s (1, "route"), is (Route::filter1) }, { s (1, "pos"), 60 }, { s (1, "unison"), 2 }, { s (1, "detune"), 20 }, { s (1, "blend"), 100 }, { s (1, "level"), 18 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::wavetable) }, { s (2, "route"), is (Route::direct) }, { s (2, "oct"), -1 }, { s (2, "pos"), 5 }, { s (2, "fine"), 4 }, { s (2, "level"), 0 },
        { f (0, "type"), is (FilterType::high12) }, { f (0, "cutoff"), 1000 }, { f (0, "reso"), 5 }, { f (0, "keys"), 80 },
        { e (0, "a"), 45 }, { e (0, "d"), 700 }, { e (0, "s"), 90 }, { e (0, "r"), 320 }, { e (1, "a"), 900 }, { e (1, "s"), 100 }, { e (1, "r"), 300 },
        { e (2, "a"), 0 }, { e (2, "d"), 170 }, { e (2, "s"), 0 }, { e (2, "r"), 120 },
        { l (0, "shape"), is (LfoShape::sine) }, { l (0, "sync"), 0 }, { l (0, "rate"), 4.8f }, { l (0, "delay"), 300 }, { l (0, "rise"), 700 },
        { l (1, "shape"), is (LfoShape::drift) }, { l (1, "sync"), 0 }, { l (1, "rate"), 1.1f },
        { macro (0), 40 }, { macro (1), 20 }, { macro (3), 35 }, { macro (4), 45 },
        { fx (Fx::chorus, "on"), 1 }, { fx (Fx::chorus, "type"), is (ChorusType::dimension) }, { fx (Fx::chorus, "rate"), 0.22f }, { fx (Fx::chorus, "depth"), 50 }, { fx (Fx::chorus, "delay"), 14 }, { fx (Fx::chorus, "mix"), 20 },
        { fx (Fx::delay, "on"), 1 }, { fx (Fx::delay, "type"), is (DelayType::cloud) }, { fx (Fx::delay, "div"), div ("1/4 D") }, { fx (Fx::delay, "feedback"), 48 }, { fx (Fx::delay, "tone"), 0 }, { fx (Fx::delay, "width"), 85 }, { fx (Fx::delay, "mix"), 4 }, { fx (Fx::delay, "duck"), 40 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), is (ReverbType::halo) }, { fx (Fx::reverb, "decay"), 5.5f }, { fx (Fx::reverb, "size"), 78 }, { fx (Fx::reverb, "predelay"), 42 }, { fx (Fx::reverb, "tone"), 5 }, { fx (Fx::reverb, "mix"), 10 }, { fx (Fx::reverb, "duck"), 45 },
        { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 125 }, { fx (Fx::width, "mono"), 150 },
        { voice ("mode"), 1 }, { voice ("legato"), 1 }, { voice ("glide"), 130 }, { voice ("drift"), 18 }, { voice ("vel"), 45 }, { voice ("warmth"), 20 }, { ids::outGain, -3.7f } }),
        [] (State& state)
        {
            for (int i : { 0, 2 }) content (state, i, "Leaning Sine", nullptr, nullptr);
            content (state, 1, nullptr, "Night Breath", nullptr);
            macros (state, { "Breath", "Warmth", "Twin", "Echo", "Space" });
            route (state, srcMacro + 0, s (1, "level"), 60);
            route (state, srcMacro + 1, s (0, "pos"), 65);
            route (state, srcMacro + 2, fx (Fx::chorus, "mix"), 60);
            route (state, srcMacro + 2, s (2, "level"), 68);
            route (state, srcMacro + 2, ids::outGain, -3);
            route (state, srcMacro + 3, fx (Fx::delay, "mix"), 42);
            route (state, srcMacro + 4, fx (Fx::reverb, "mix"), 52);
            route (state, srcEnv + 1, s (0, "pos"), 10);
            route (state, srcEnv + 1, s (1, "level"), 6);
            route (state, srcEnv + 2, s (1, "level"), 26);
            route (state, srcLfo + 1, s (0, "pos"), 14, true);
            route (state, srcLfo + 1, s (1, "pos"), 25, true);
            for (int i : { 0, 2 }) { route (state, srcEnv + 2, s (i, "fine"), -26); route (state, srcLfo + 0, s (i, "fine"), 4, true); route (state, srcLfo + 0, s (i, "level"), 3, true); }
            route (state, srcVelocity, s (0, "pos"), 14);
            route (state, srcVelocity, s (1, "level"), 10);
            route (state, srcWheel, s (0, "pos"), 14);
            handVibrato (state, { s (0, "w2") }, 34);
        });

    // a skyline of saws: the octave above lights up window by window once a note stands, and the left side breathes unlike the right
    manager.addFactoryPreset ("Tall City", "Leads", withVibrato ({
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "pos"), 66.7f }, { s (0, "unison"), 7 }, { s (0, "detune"), 31 }, { s (0, "blend"), 60 }, { s (0, "level"), 74 }, { s (0, "w2t"), is (Warp::fmD) },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "oct"), 1 }, { s (1, "pos"), 60 }, { s (1, "unison"), 7 }, { s (1, "detune"), 36 }, { s (1, "blend"), 85 }, { s (1, "level"), 12 }, { s (1, "w2t"), is (Warp::fmD) },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::wavetable) }, { s (2, "oct"), -1 }, { s (2, "pos"), 14 }, { s (2, "level"), 60 }, { s (2, "w2t"), is (Warp::fmD) },
        { f (0, "type"), is (FilterType::low24) }, { f (0, "cutoff"), 250 }, { f (0, "reso"), 10 }, { f (0, "keys"), 45 },
        { f (1, "on"), 1 }, { f (1, "from"), 1 }, { f (1, "type"), is (FilterType::high12) }, { f (1, "cutoff"), 170 }, { f (1, "reso"), 5 }, { f (1, "keys"), 40 },
        { e (0, "a"), 3 }, { e (0, "d"), 900 }, { e (0, "s"), 84 }, { e (0, "r"), 320 }, { e (1, "a"), 0 }, { e (1, "d"), 650 }, { e (1, "s"), 35 }, { e (1, "r"), 400 }, { e (2, "a"), 1100 }, { e (2, "s"), 100 }, { e (2, "r"), 500 },
        { l (0, "shape"), is (LfoShape::drift) }, { l (0, "sync"), 0 }, { l (0, "rate"), 0.5f }, { l (0, "stereo"), 70 }, { l (1, "shape"), is (LfoShape::drift) }, { l (1, "sync"), 0 }, { l (1, "rate"), 0.9f }, { l (1, "stereo"), 100 },
        { macro (0), 55 }, { macro (1), 40 }, { macro (2), 35 }, { macro (3), 25 }, { macro (4), 30 }, { macro (5), 40 },
        { fx (Fx::drive, "on"), 1 }, { fx (Fx::drive, "type"), is (DriveType::soft) }, { fx (Fx::drive, "amount"), 18 },
        { fx (Fx::eq, "on"), 1 }, { fx (Fx::eq, "highfreq"), 6000 }, { fx (Fx::eq, "highgain"), -2 },
        { fx (Fx::comp, "on"), 1 }, { fx (Fx::comp, "amount"), 28 }, { fx (Fx::comp, "attack"), 18 }, { fx (Fx::comp, "release"), 180 },
        { fx (Fx::delay, "on"), 1 }, { fx (Fx::delay, "type"), is (DelayType::tape) }, { fx (Fx::delay, "div"), div ("1/4") }, { fx (Fx::delay, "feedback"), 36 }, { fx (Fx::delay, "tone"), -8 }, { fx (Fx::delay, "width"), 85 }, { fx (Fx::delay, "mix"), 5 }, { fx (Fx::delay, "duck"), 55 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), is (ReverbType::cathedral) }, { fx (Fx::reverb, "decay"), 4.8f }, { fx (Fx::reverb, "size"), 85 }, { fx (Fx::reverb, "predelay"), 38 }, { fx (Fx::reverb, "tone"), -5 }, { fx (Fx::reverb, "mix"), 8 }, { fx (Fx::reverb, "duck"), 50 },
        { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 105 }, { fx (Fx::width, "mono"), 170 },
        { voice ("voices"), 6 }, { voice ("drift"), 18 }, { voice ("vel"), 40 }, { voice ("quality"), 0 }, { voice ("warmth"), 48 }, { ids::outGain, -4.2f } }),
        [] (State& state)
        {
            for (int i = 0; i < 2; ++i) content (state, i, "Basic Shapes", nullptr, nullptr);
            content (state, 2, "Velvet Saw", nullptr, nullptr);
            macros (state, { "Open", "Wide", "Octave", "Air", "Echo", "Space" });
            route (state, srcMacro + 0, f (0, "cutoff"), 38);
            route (state, srcMacro + 1, s (0, "detune"), 32);
            route (state, srcMacro + 1, s (1, "detune"), 32);
            route (state, srcMacro + 1, s (0, "blend"), 28);
            route (state, srcMacro + 1, s (2, "level"), -30);
            route (state, srcMacro + 1, fx (Fx::width, "width"), 12);
            route (state, srcMacro + 2, s (1, "level"), 55);
            route (state, srcMacro + 3, fx (Fx::eq, "highgain"), 34);
            route (state, srcMacro + 4, fx (Fx::delay, "mix"), 42);
            route (state, srcMacro + 4, fx (Fx::delay, "feedback"), 20);
            route (state, srcMacro + 5, fx (Fx::reverb, "mix"), 48);
            route (state, srcEnv + 1, f (0, "cutoff"), 28);
            route (state, srcEnv + 2, s (1, "level"), 14);
            route (state, srcLfo + 0, f (0, "cutoff"), 12, true);
            route (state, srcLfo + 1, s (1, "level"), 18, true);
            route (state, srcVelocity, f (0, "cutoff"), 22);
            route (state, srcWheel, f (0, "cutoff"), 13);
            route (state, srcWheel, s (1, "level"), 12);
            handVibrato (state, { s (0, "w2"), s (1, "w2"), s (2, "w2") }, 26);
        });

    // a voice made of wire: every note is another syllable, the mouth never holds still, and a spring hums behind it
    manager.addFactoryPreset ("Talking Wire", "Leads", withVibrato ({
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "pos"), 76 }, { s (0, "unison"), 3 }, { s (0, "detune"), 12 }, { s (0, "blend"), 20 }, { s (0, "level"), 74 }, { s (0, "w2t"), is (Warp::fmD) },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "oct"), -1 }, { s (1, "pos"), 48 }, { s (1, "level"), 28 }, { s (1, "w2t"), is (Warp::fmD) },
        { f (0, "type"), is (FilterType::vowel) }, { f (0, "cutoff"), 90 }, { f (0, "reso"), 42 }, { f (0, "mix"), 84 }, { f (0, "drive"), 26 },
        { e (0, "a"), 12 }, { e (0, "d"), 700 }, { e (0, "s"), 88 }, { e (0, "r"), 180 }, { e (1, "a"), 130 }, { e (1, "d"), 460 }, { e (1, "s"), 35 }, { e (1, "r"), 250 },
        { l (0, "shape"), is (LfoShape::sine) }, { l (0, "sync"), 0 }, { l (0, "rate"), 5.2f }, { l (0, "delay"), 400 }, { l (0, "rise"), 600 },
        { l (1, "shape"), is (LfoShape::drift) }, { l (1, "sync"), 0 }, { l (1, "rate"), 0.55f },
        { macro (0), 20 }, { macro (1), 30 }, { macro (2), 20 }, { macro (3), 15 }, { macro (4), 30 }, { macro (5), 35 },
        { fx (Fx::drive, "on"), 1 }, { fx (Fx::drive, "type"), is (DriveType::tube) }, { fx (Fx::drive, "amount"), 14 }, { fx (Fx::drive, "tone"), 20 },
        { fx (Fx::chorus, "on"), 1 }, { fx (Fx::chorus, "type"), is (ChorusType::vintage) }, { fx (Fx::chorus, "rate"), 0.7f }, { fx (Fx::chorus, "depth"), 50 }, { fx (Fx::chorus, "delay"), 5 }, { fx (Fx::chorus, "mix"), 0 },
        { fx (Fx::comp, "on"), 1 }, { fx (Fx::comp, "amount"), 48 }, { fx (Fx::comp, "attack"), 5 }, { fx (Fx::comp, "release"), 110 },
        { fx (Fx::delay, "on"), 1 }, { fx (Fx::delay, "type"), is (DelayType::bucket) }, { fx (Fx::delay, "div"), div ("1/8 D") }, { fx (Fx::delay, "feedback"), 40 }, { fx (Fx::delay, "tone"), 8 }, { fx (Fx::delay, "width"), 70 }, { fx (Fx::delay, "mix"), 3 }, { fx (Fx::delay, "duck"), 45 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), is (ReverbType::spring) }, { fx (Fx::reverb, "decay"), 2.4f }, { fx (Fx::reverb, "size"), 55 }, { fx (Fx::reverb, "predelay"), 18 }, { fx (Fx::reverb, "tone"), 5 }, { fx (Fx::reverb, "mix"), 5 }, { fx (Fx::reverb, "duck"), 30 },
        { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 125 }, { fx (Fx::width, "mono"), 150 },
        { voice ("mode"), 1 }, { voice ("glide"), 90 }, { voice ("drift"), 14 }, { voice ("vel"), 40 }, { voice ("warmth"), 38 }, { ids::outGain, -2 } }),
        [] (State& state)
        {
            content (state, 0, "Velvet Saw", nullptr, nullptr);
            content (state, 1, "Open Throat", nullptr, nullptr);
            Patch::writeFxOrder (state, { (int) Fx::drive, (int) Fx::comp, (int) Fx::eq, (int) Fx::chorus, (int) Fx::phaser, (int) Fx::delay, (int) Fx::reverb, (int) Fx::width });
            macros (state, { "Vowel", "Throat", "Buzz", "Crowd", "Echo", "Space" });
            route (state, srcMacro + 0, f (0, "cutoff"), 65);
            route (state, srcMacro + 1, s (1, "level"), 62);
            route (state, srcMacro + 2, fx (Fx::drive, "amount"), 72);
            route (state, srcMacro + 2, fx (Fx::drive, "tone"), 20);
            route (state, srcMacro + 2, s (0, "pos"), 22);
            route (state, srcMacro + 3, fx (Fx::chorus, "mix"), 70);
            route (state, srcMacro + 3, s (0, "detune"), 30);
            route (state, srcMacro + 3, s (0, "blend"), 45);
            route (state, srcMacro + 4, fx (Fx::delay, "mix"), 42);
            route (state, srcMacro + 5, fx (Fx::reverb, "mix"), 46);
            route (state, srcEnv + 1, f (0, "cutoff"), 32);
            route (state, srcRandom, f (0, "cutoff"), 17, true);
            route (state, srcLfo + 1, f (0, "cutoff"), 11, true);
            route (state, srcLfo + 1, s (1, "pos"), 22, true);
            for (int i = 0; i < 2; ++i) route (state, srcLfo + 0, s (i, "fine"), 4, true);
            route (state, srcVelocity, s (0, "pos"), 26);
            route (state, srcVelocity, f (0, "reso"), 12);
            route (state, srcVelocity, f (0, "mix"), -18);
            route (state, srcWheel, f (0, "cutoff"), 26);
            route (state, srcWheel, ids::outGain, 2);
            handVibrato (state, { s (0, "w2"), s (1, "w2") }, 30);
        });

    // sines bending sines: a strike like glass, and a thread of pure overtones spun out of it that wanders through the room
    manager.addFactoryPreset ("Glass Thread", "Leads", withVibrato ({
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "random"), 0 }, { s (0, "level"), 76 }, { s (0, "w1t"), is (Warp::fmB) }, { s (0, "w1"), 7 }, { s (0, "w2t"), is (Warp::fmD) },
        { s (1, "type"), is (SourceType::wavetable) }, { s (1, "oct"), 1 }, { s (1, "semi"), 7 }, { s (1, "fine"), 3 }, { s (1, "random"), 0 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::spectral) }, { s (2, "route"), is (Route::filter2) }, { s (2, "oct"), 1 }, { s (2, "pos"), 20 }, { s (2, "unison"), 2 }, { s (2, "detune"), 16 }, { s (2, "blend"), 100 }, { s (2, "level"), 0 }, { s (2, "w2t"), is (Warp::fmD) },
        { sub ("on"), 1 }, { sub ("oct"), 0 }, { sub ("level"), 42 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 3200 }, { f (0, "reso"), 5 }, { f (0, "keys"), 40 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low12) }, { f (1, "cutoff"), 5200 }, { f (1, "reso"), 5 }, { f (1, "keys"), 20 },
        { e (0, "a"), 2 }, { e (0, "d"), 1400 }, { e (0, "s"), 66 }, { e (0, "r"), 520 }, { e (1, "a"), 0 }, { e (1, "d"), 460 }, { e (1, "s"), 11 }, { e (1, "r"), 400 },
        { e (2, "a"), 0 }, { e (2, "d"), 60 }, { e (2, "s"), 0 }, { e (2, "r"), 60 }, { e (3, "a"), 420 }, { e (3, "s"), 100 }, { e (3, "r"), 900 },
        { l (0, "shape"), is (LfoShape::drift) }, { l (0, "sync"), 0 }, { l (0, "rate"), 0.34f }, { l (1, "shape"), is (LfoShape::drift) }, { l (1, "sync"), 0 }, { l (1, "rate"), 0.5f },
        { macro (0), 40 }, { macro (1), 40 }, { macro (2), 40 }, { macro (4), 35 }, { macro (5), 40 },
        { fx (Fx::chorus, "on"), 1 }, { fx (Fx::chorus, "type"), is (ChorusType::dimension) }, { fx (Fx::chorus, "rate"), 0.3f }, { fx (Fx::chorus, "depth"), 35 }, { fx (Fx::chorus, "delay"), 12 }, { fx (Fx::chorus, "mix"), 15 },
        { fx (Fx::delay, "on"), 1 }, { fx (Fx::delay, "type"), is (DelayType::tape) }, { fx (Fx::delay, "div"), div ("1/8 D") }, { fx (Fx::delay, "feedback"), 42 }, { fx (Fx::delay, "tone"), 0 }, { fx (Fx::delay, "width"), 90 }, { fx (Fx::delay, "mix"), 4 }, { fx (Fx::delay, "duck"), 40 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), is (ReverbType::plate) }, { fx (Fx::reverb, "decay"), 3.8f }, { fx (Fx::reverb, "size"), 80 }, { fx (Fx::reverb, "predelay"), 28 }, { fx (Fx::reverb, "tone"), 5 }, { fx (Fx::reverb, "mix"), 8 }, { fx (Fx::reverb, "duck"), 45 },
        { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 120 }, { fx (Fx::width, "mono"), 150 },
        { voice ("voices"), 6 }, { voice ("glide"), 35 }, { voice ("legato"), 1 }, { voice ("drift"), 14 }, { voice ("vel"), 45 }, { voice ("warmth"), 42 }, { ids::outGain, -4.5f } }),
        [] (State& state)
        {
            for (int i = 0; i < 2; ++i) content (state, i, "Basic Shapes", nullptr, nullptr);
            content (state, 2, nullptr, "Prism", nullptr);
            alwaysUp (state, 2);
            macros (state, { "Shine", "Thread", "Wide", "Soft", "Echo", "Space" });
            route (state, srcMacro + 0, s (0, "w1"), 13);
            route (state, srcMacro + 0, f (0, "cutoff"), 6);
            route (state, srcMacro + 1, s (2, "level"), 45);
            route (state, srcMacro + 2, fx (Fx::chorus, "mix"), 78);
            route (state, srcMacro + 2, fx (Fx::chorus, "depth"), 35);
            route (state, srcMacro + 3, e (0, "a"), 34);
            route (state, srcMacro + 3, e (1, "a"), 46);
            route (state, srcMacro + 4, fx (Fx::delay, "mix"), 42);
            route (state, srcMacro + 4, fx (Fx::delay, "feedback"), 16);
            route (state, srcMacro + 5, fx (Fx::reverb, "mix"), 50);
            route (state, srcEnv + 1, s (0, "w1"), 30);
            route (state, srcEnv + 2, s (0, "fine"), -10);
            route (state, srcEnv + 3, s (2, "level"), 74);
            route (state, srcLfo + 2, s (2, "level"), -45);
            route (state, srcLfo + 0, s (2, "pos"), 24, true);
            route (state, srcLfo + 0, s (0, "w1"), 4, true);
            route (state, srcLfo + 1, s (2, "pan"), 30, true);
            route (state, srcNote, s (0, "w1"), -30);                   // the same bend is brighter the higher the key
            route (state, srcVelocity, s (0, "w1"), 12);
            route (state, srcWheel, s (0, "w1"), 6);
            handVibrato (state, { s (0, "w2"), s (2, "w2") }, 28);
        });

    // a machine left on in an empty hall: three plain voices, exact and close, and long after each note the hall remembers it
    manager.addFactoryPreset ("Pocket Arcade", "Leads", withVibrato ({
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "pos"), 34 }, { s (0, "random"), 0 }, { s (0, "level"), 70 }, { s (0, "w1t"), is (Warp::crush) }, { s (0, "w2t"), is (Warp::fmD) },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "pos"), 10 }, { s (1, "random"), 0 }, { s (1, "level"), 0 }, { s (1, "w1t"), is (Warp::crush) },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::wavetable) }, { s (2, "oct"), -1 }, { s (2, "pos"), 0 }, { s (2, "random"), 0 }, { s (2, "level"), 50 }, { s (2, "w2t"), is (Warp::fmD) },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 4200 }, { f (0, "reso"), 5 }, { f (0, "keys"), 20 },
        { e (0, "a"), 0 }, { e (0, "d"), 250 }, { e (0, "s"), 75 }, { e (0, "r"), 30 }, { e (1, "a"), 0 }, { e (1, "d"), 40 }, { e (1, "s"), 0 }, { e (1, "r"), 20 },
        { l (0, "div"), div ("1/8") }, { l (0, "smooth"), 0 }, { l (1, "shape"), is (LfoShape::triangle) }, { l (1, "sync"), 0 }, { l (1, "rate"), 1.1f }, { l (1, "mode"), is (LfoMode::free) },
        { macro (0), 30 }, { macro (1), 30 }, { macro (2), 8 }, { macro (3), 40 }, { macro (4), 45 },
        { fx (Fx::drive, "on"), 1 }, { fx (Fx::drive, "type"), is (DriveType::crush) }, { fx (Fx::drive, "amount"), 12 }, { fx (Fx::drive, "mix"), 60 },
        { fx (Fx::delay, "on"), 1 }, { fx (Fx::delay, "type"), is (DelayType::bucket) }, { fx (Fx::delay, "div"), div ("1/8 D") }, { fx (Fx::delay, "feedback"), 48 }, { fx (Fx::delay, "tone"), 10 }, { fx (Fx::delay, "width"), 100 }, { fx (Fx::delay, "mix"), 6 }, { fx (Fx::delay, "duck"), 35 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), is (ReverbType::hall) }, { fx (Fx::reverb, "decay"), 4.2f }, { fx (Fx::reverb, "size"), 80 }, { fx (Fx::reverb, "predelay"), 60 }, { fx (Fx::reverb, "tone"), -5 }, { fx (Fx::reverb, "mix"), 8 }, { fx (Fx::reverb, "duck"), 70 },
        { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 135 }, { fx (Fx::width, "mono"), 150 },
        { voice ("mode"), 1 }, { voice ("glide"), 0 }, { voice ("drift"), 0 }, { voice ("vel"), 40 }, { voice ("quality"), 0 }, { voice ("warmth"), 40 }, { ids::outGain, 0.2f } }),
        [] (State& state)
        {
            for (int i = 0; i < 2; ++i) content (state, i, "Pulse Width", nullptr, nullptr);
            content (state, 2, "Chip Steps", nullptr, nullptr);
            shape (state, 0, { { 0, 0, 0 }, { 0.249f, 0, 0 }, { 0.25f, 0.5833f, 0 }, { 0.499f, 0.5833f, 0 }, { 0.5f, 1, 0 }, { 0.749f, 1, 0 }, { 0.75f, 0.5833f, 0 }, { 0.999f, 0.5833f, 0 }, { 1, 0, 0 } });
            macros (state, { "Pulse", "Trill", "Crush", "Echo", "Hall" });
            route (state, srcMacro + 0, s (0, "pos"), 60);
            route (state, srcMacro + 1, s (1, "level"), 72);
            route (state, srcMacro + 2, s (0, "w1"), 68);
            route (state, srcMacro + 2, s (1, "w1"), 68);
            route (state, srcMacro + 3, fx (Fx::delay, "mix"), 45);
            route (state, srcMacro + 4, fx (Fx::reverb, "mix"), 52);
            route (state, srcLfo + 0, s (1, "coarse"), 12.5f);
            route (state, srcLfo + 1, s (0, "pos"), 28, true);
            route (state, srcLfo + 1, s (1, "pos"), 10);
            route (state, srcEnv + 1, s (0, "coarse"), 12.5f);
            route (state, srcVelocity, s (0, "pos"), -15);
            route (state, srcVelocity, f (0, "cutoff"), 30);
            route (state, srcWheel, s (0, "pos"), 20);
            handVibrato (state, { s (0, "w2"), s (2, "w2") }, 32);
        });

    // a saw driven until it burns: the longer a note is held, the more of it is fire, and an octave above it a string begins to howl
    manager.addFactoryPreset ("Burnt Fuse", "Leads", withVibrato ({
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "pos"), 52 }, { s (0, "level"), 74 }, { s (0, "w1t"), is (Warp::drive) }, { s (0, "w1"), 14 }, { s (0, "w2t"), is (Warp::fmD) },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "semi"), -5 }, { s (1, "pos"), 55 }, { s (1, "level"), 0 }, { s (1, "w2t"), is (Warp::fmD) },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::wavetable) }, { s (2, "pos"), 60 }, { s (2, "fine"), -7 }, { s (2, "unison"), 2 }, { s (2, "detune"), 18 }, { s (2, "blend"), 100 }, { s (2, "level"), 40 }, { s (2, "w2t"), is (Warp::fmD) },
        { f (0, "type"), is (FilterType::high12) }, { f (0, "cutoff"), 130 }, { f (0, "reso"), 10 },
        { f (1, "on"), 1 }, { f (1, "from"), 1 }, { f (1, "type"), is (FilterType::combPlus) }, { f (1, "cutoff"), 523.25f }, { f (1, "reso"), 66 }, { f (1, "keys"), 100 }, { f (1, "mix"), 6 },
        { e (0, "a"), 3 }, { e (0, "d"), 1500 }, { e (0, "s"), 86 }, { e (0, "r"), 160 }, { e (1, "a"), 1200 }, { e (1, "ac"), 25 }, { e (1, "s"), 100 }, { e (1, "r"), 260 },
        { l (0, "shape"), is (LfoShape::drift) }, { l (0, "sync"), 0 }, { l (0, "rate"), 2.4f },
        { macro (0), 40 }, { macro (1), 30 }, { macro (2), 25 }, { macro (3), 40 }, { macro (4), 35 }, { macro (5), 35 },
        { fx (Fx::drive, "on"), 1 }, { fx (Fx::drive, "type"), is (DriveType::diode) }, { fx (Fx::drive, "amount"), 16 }, { fx (Fx::drive, "tone"), 10 },
        { fx (Fx::eq, "on"), 1 }, { fx (Fx::eq, "midfreq"), 1300 }, { fx (Fx::eq, "midq"), 0.7f }, { fx (Fx::eq, "midgain"), 2.5f }, { fx (Fx::eq, "highfreq"), 5200 }, { fx (Fx::eq, "highgain"), -4 },
        { fx (Fx::delay, "on"), 1 }, { fx (Fx::delay, "type"), is (DelayType::tape) }, { fx (Fx::delay, "div"), div ("1/4 D") }, { fx (Fx::delay, "feedback"), 40 }, { fx (Fx::delay, "tone"), -10 }, { fx (Fx::delay, "width"), 80 }, { fx (Fx::delay, "mix"), 5 }, { fx (Fx::delay, "duck"), 60 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), is (ReverbType::plate) }, { fx (Fx::reverb, "decay"), 2.8f }, { fx (Fx::reverb, "size"), 75 }, { fx (Fx::reverb, "predelay"), 32 }, { fx (Fx::reverb, "tone"), -10 }, { fx (Fx::reverb, "mix"), 6 }, { fx (Fx::reverb, "duck"), 50 },
        { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 125 }, { fx (Fx::width, "mono"), 160 },
        { voice ("mode"), 1 }, { voice ("legato"), 1 }, { voice ("glide"), 50 }, { voice ("drift"), 14 }, { voice ("vel"), 25 }, { voice ("warmth"), 45 }, { ids::outGain, -2.5f } }),
        [] (State& state)
        {
            for (int i = 0; i < 3; ++i) content (state, i, "Basic Shapes", nullptr, nullptr);
            macros (state, { "Burn", "Howl", "Fifth", "Bright", "Echo", "Space" });
            route (state, srcMacro + 0, fx (Fx::drive, "amount"), 78);
            route (state, srcMacro + 0, fx (Fx::drive, "tone"), 14);
            route (state, srcMacro + 0, s (0, "w1"), 30);
            route (state, srcMacro + 1, f (1, "mix"), 70);
            route (state, srcMacro + 1, f (1, "reso"), 26);
            route (state, srcMacro + 2, s (1, "level"), 78);
            route (state, srcMacro + 3, fx (Fx::eq, "highgain"), 40);
            route (state, srcMacro + 4, fx (Fx::delay, "mix"), 44);
            route (state, srcMacro + 5, fx (Fx::reverb, "mix"), 46);
            route (state, srcVelocity, s (0, "w1"), 25);
            route (state, srcVelocity, fx (Fx::eq, "highgain"), 8);
            route (state, srcEnv + 1, s (0, "w1"), 26);
            route (state, srcEnv + 1, s (0, "pos"), 15);
            route (state, srcEnv + 1, f (1, "mix"), 26);
            route (state, srcEnv + 1, f (1, "reso"), 12);
            for (int i : { 0, 2 }) route (state, srcEnv + 1, s (i, "w2"), 10);
            route (state, srcLfo + 0, s (0, "w1"), 12, true);
            route (state, srcLfo + 0, f (1, "mix"), 10, true);
            route (state, srcWheel, f (1, "mix"), 28);
            handVibrato (state, { s (0, "w2"), s (1, "w2"), s (2, "w2") }, 32);
        });

    // cane, spit and fingers: each note is caught from a little below, never from the same place twice, and growls when it is blown hard
    manager.addFactoryPreset ("Reed Dancer", "Leads", withVibrato ({
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "pos"), 26 }, { s (0, "level"), 70 }, { s (0, "w1t"), is (Warp::fmSub) }, { s (0, "w1"), 0 }, { s (0, "w2t"), is (Warp::fmD) }, { s (0, "w2"), 5 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::spectral) }, { s (1, "route"), is (Route::filter2) }, { s (1, "pos"), 0 }, { s (1, "level"), 12 }, { s (1, "w1t"), is (Warp::smear) }, { s (1, "w1"), 40 }, { s (1, "w2t"), is (Warp::highCut) }, { s (1, "w2"), 20 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::spectral) }, { s (2, "pos"), 20 }, { s (2, "fine"), -3 }, { s (2, "level"), 48 }, { s (2, "w2t"), is (Warp::fmD) }, { s (2, "w2"), 5 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 300 }, { f (0, "reso"), 25 }, { f (0, "keys"), 45 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::high12) }, { f (1, "cutoff"), 1100 }, { f (1, "keys"), 50 },
        { e (0, "a"), 22 }, { e (0, "d"), 500 }, { e (0, "s"), 84 }, { e (0, "r"), 130 }, { e (1, "a"), 30 }, { e (1, "d"), 300 }, { e (1, "s"), 36 }, { e (1, "r"), 140 },
        { e (2, "a"), 0 }, { e (2, "d"), 85 }, { e (2, "s"), 0 }, { e (2, "r"), 60 }, { e (3, "a"), 450 }, { e (3, "ac"), 30 }, { e (3, "s"), 100 }, { e (3, "r"), 200 },
        { l (0, "shape"), is (LfoShape::drift) }, { l (0, "sync"), 0 }, { l (0, "rate"), 1.8f },
        { macro (0), 35 }, { macro (1), 30 }, { macro (2), 45 }, { macro (3), 12 }, { macro (4), 15 }, { macro (5), 40 },
        { fx (Fx::drive, "on"), 1 }, { fx (Fx::drive, "type"), is (DriveType::tube) }, { fx (Fx::drive, "amount"), 14 },
        { fx (Fx::eq, "on"), 1 }, { fx (Fx::eq, "midfreq"), 1250 }, { fx (Fx::eq, "midq"), 1.6f }, { fx (Fx::eq, "midgain"), 0 },
        { fx (Fx::delay, "on"), 1 }, { fx (Fx::delay, "type"), is (DelayType::tape) }, { fx (Fx::delay, "div"), div ("1/16 D") }, { fx (Fx::delay, "feedback"), 18 }, { fx (Fx::delay, "tone"), -10 }, { fx (Fx::delay, "width"), 70 }, { fx (Fx::delay, "mix"), 10 }, { fx (Fx::delay, "duck"), 30 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), is (ReverbType::chamber) }, { fx (Fx::reverb, "decay"), 2 }, { fx (Fx::reverb, "size"), 65 }, { fx (Fx::reverb, "predelay"), 18 }, { fx (Fx::reverb, "tone"), 0 }, { fx (Fx::reverb, "mix"), 5 }, { fx (Fx::reverb, "duck"), 25 },
        { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 125 }, { fx (Fx::width, "mono"), 150 },
        { voice ("mode"), 1 }, { voice ("glide"), 28 }, { voice ("drift"), 20 }, { voice ("vel"), 45 }, { voice ("warmth"), 30 }, { ids::outGain, -3 } }),
        [] (State& state)
        {
            content (state, 0, "Hollow Reed", nullptr, nullptr);
            content (state, 1, nullptr, "Hollow Pipe", nullptr);
            content (state, 2, nullptr, "Reed Garden", nullptr);
            macros (state, { "Breath", "Nose", "Bright", "Shake", "Growl", "Space" });
            route (state, srcMacro + 0, s (1, "level"), 66);
            route (state, srcMacro + 1, fx (Fx::eq, "midgain"), 36);
            route (state, srcMacro + 1, s (0, "pos"), 45);
            route (state, srcMacro + 2, f (0, "cutoff"), 34);
            for (int i : { 0, 2 }) { route (state, srcMacro + 3, s (i, "w2"), 30); route (state, srcEnv + 2, s (i, "fine"), -26); route (state, srcEnv + 3, s (i, "w2"), 11); }
            route (state, srcMacro + 4, s (0, "w1"), 34);
            route (state, srcMacro + 5, fx (Fx::reverb, "mix"), 48);
            route (state, srcEnv + 1, f (0, "cutoff"), 24);
            route (state, srcRandom, e (2, "d"), 14, true);
            route (state, srcRandom, s (2, "pos"), 30, true);
            route (state, srcLfo + 0, f (0, "cutoff"), 8, true);
            route (state, srcLfo + 0, s (0, "level"), 7, true);
            route (state, srcLfo + 0, s (2, "level"), 10, true);
            route (state, srcLfo + 0, s (0, "pos"), 8, true);
            route (state, srcLfo + 0, s (2, "pos"), 34, true);
            route (state, srcVelocity, s (0, "w1"), 8);
            route (state, srcVelocity, f (0, "cutoff"), 16);
            route (state, srcVelocity, s (1, "level"), 10);
            route (state, srcWheel, f (0, "cutoff"), 8);
            route (state, srcWheel, s (0, "w1"), 10);
            handVibrato (state, { s (0, "w2"), s (2, "w2") }, 25);
        });

    // three far lights, crossing on the map: bowed glass, a flute in grains, a bare sine, and behind them a tail longer than the way they came
    manager.addFactoryPreset ("Slow Comet", "Leads", withVibrato ({
        { s (0, "type"), is (SourceType::spectral) }, { s (0, "route"), is (Route::filter1) }, { s (0, "pos"), 45 }, { s (0, "unison"), 2 }, { s (0, "detune"), 22 }, { s (0, "level"), 79 }, { s (0, "w1t"), is (Warp::stretch) }, { s (0, "w1"), 0 }, { s (0, "w2t"), is (Warp::fmD) },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::granular) }, { s (1, "route"), is (Route::filter1) }, { s (1, "oct"), 1 }, { s (1, "pos"), 40 }, { s (1, "grains"), 10 }, { s (1, "size"), 170 }, { s (1, "spray"), 30 }, { s (1, "level"), 72 }, { s (1, "w2t"), is (Warp::fmD) },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::wavetable) }, { s (2, "route"), is (Route::direct) }, { s (2, "pos"), 14 }, { s (2, "level"), 70 }, { s (2, "w2t"), is (Warp::fmD) },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 3600 }, { f (0, "reso"), 8 }, { f (0, "keys"), 30 },
        { e (0, "a"), 90 }, { e (0, "d"), 1500 }, { e (0, "s"), 88 }, { e (0, "r"), 800 }, { e (1, "a"), 0 }, { e (1, "d"), 900 }, { e (1, "s"), 0 }, { e (1, "r"), 500 },
        { l (0, "shape"), is (LfoShape::drift) }, { l (0, "sync"), 0 }, { l (0, "rate"), 0.8f }, { l (1, "shape"), is (LfoShape::drift) }, { l (1, "sync"), 0 }, { l (1, "rate"), 0.33f },
        { macro (0), 30 }, { macro (1), 15 }, { macro (2), 60 }, { macro (3), 25 }, { macro (4), 45 },
        { ids::blend ("on"), 1 }, { ids::blend ("path"), is (PathType::drawn) }, { ids::blend ("div"), div ("1 bar") }, { ids::blend ("focus"), 62 }, { ids::blend ("wander"), 0 },
        { fx (Fx::delay, "on"), 1 }, { fx (Fx::delay, "type"), is (DelayType::cloud) }, { fx (Fx::delay, "div"), div ("1/4 D") }, { fx (Fx::delay, "feedback"), 55 }, { fx (Fx::delay, "tone"), -5 }, { fx (Fx::delay, "width"), 95 }, { fx (Fx::delay, "mix"), 5 }, { fx (Fx::delay, "duck"), 30 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), is (ReverbType::nebula) }, { fx (Fx::reverb, "decay"), 9 }, { fx (Fx::reverb, "size"), 92 }, { fx (Fx::reverb, "predelay"), 30 }, { fx (Fx::reverb, "tone"), 0 }, { fx (Fx::reverb, "mix"), 10 }, { fx (Fx::reverb, "duck"), 45 },
        { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 105 }, { fx (Fx::width, "mono"), 160 },
        { voice ("mode"), 1 }, { voice ("legato"), 1 }, { voice ("glide"), 240 }, { voice ("drift"), 24 }, { voice ("vel"), 45 }, { voice ("warmth"), 30 }, { ids::outGain, -0.4f } }),
        [] (State& state)
        {
            content (state, 0, nullptr, "Bowed Glass", nullptr);
            content (state, 1, nullptr, nullptr, "Night Flute");
            content (state, 2, "Basic Shapes", nullptr, nullptr);
            path (state, { { 0.3f, 0.3f }, { 0.68f, 0.28f }, { 0.74f, 0.66f }, { 0.42f, 0.6f } });
            macros (state, { "Wander", "Cold", "Bright", "Echo", "Space" });
            route (state, srcMacro + 0, ids::blend ("wander"), 90);
            route (state, srcMacro + 1, s (0, "w1"), 45);
            route (state, srcMacro + 1, s (0, "pos"), 50);
            route (state, srcMacro + 2, f (0, "cutoff"), 26, true);
            route (state, srcMacro + 3, fx (Fx::delay, "mix"), 45);
            route (state, srcMacro + 3, fx (Fx::delay, "feedback"), 18);
            route (state, srcMacro + 4, fx (Fx::reverb, "mix"), 60);
            route (state, srcEnv + 1, s (0, "pos"), 26);
            route (state, srcEnv + 1, f (0, "cutoff"), 8);
            route (state, srcLfo + 0, s (0, "pos"), 36, true);
            route (state, srcLfo + 1, s (1, "pos"), 14, true);
            route (state, srcLfo + 1, s (0, "pan"), 22, true);
            route (state, srcVelocity, f (0, "cutoff"), 26);
            route (state, srcVelocity, s (2, "pos"), 12);
            route (state, srcVelocity, s (0, "pos"), 20);
            route (state, srcWheel, f (0, "cutoff"), 10);
            handVibrato (state, { s (0, "w2"), s (1, "w2"), s (2, "w2") }, 32);
        });

    // a cold bell behind glass: the strike is over at once, what it leaves is a vast dark room, and in it a light that climbs by octaves
    manager.addFactoryPreset ("Pale Lantern", "Leads", withVibrato ({
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "pos"), 90 }, { s (0, "random"), 0 }, { s (0, "level"), 0 }, { s (0, "w2t"), is (Warp::fmD) },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "oct"), 1 }, { s (1, "semi"), 5 }, { s (1, "fine"), 55 }, { s (1, "random"), 0 }, { s (1, "level"), 0 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::spectral) }, { s (2, "route"), is (Route::filter2) }, { s (2, "oct"), 1 }, { s (2, "pos"), 22 }, { s (2, "unison"), 2 }, { s (2, "detune"), 20 }, { s (2, "blend"), 100 }, { s (2, "fine"), 4 }, { s (2, "level"), 0 }, { s (2, "w2t"), is (Warp::fmD) },
        { sub ("on"), 1 }, { sub ("shape"), is (SubShape::triangle) }, { sub ("level"), 0 }, { sub ("route"), is (Route::filter1) },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 560 }, { f (0, "reso"), 5 }, { f (0, "keys"), 25 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low12) }, { f (1, "cutoff"), 4600 }, { f (1, "reso"), 5 }, { f (1, "keys"), 30 },
        { e (0, "a"), 1 }, { e (0, "d"), 4500 }, { e (0, "s"), 0 }, { e (0, "r"), 700 }, { e (0, "dc"), -20 },
        { e (1, "a"), 0 }, { e (1, "d"), 1150 }, { e (1, "s"), 0 }, { e (1, "r"), 900 }, { e (2, "a"), 0 }, { e (2, "d"), 190 }, { e (2, "s"), 0 }, { e (2, "r"), 150 },
        { e (3, "a"), 380 }, { e (3, "d"), 2600 }, { e (3, "s"), 0 }, { e (3, "r"), 900 },
        { l (1, "shape"), is (LfoShape::drift) }, { l (1, "sync"), 0 }, { l (1, "rate"), 0.9f },
        { macro (0), 40 }, { macro (1), 40 }, { macro (2), 35 }, { macro (3), 25 }, { macro (4), 30 }, { macro (5), 50 },
        { fx (Fx::comp, "on"), 1 }, { fx (Fx::comp, "amount"), 42 }, { fx (Fx::comp, "attack"), 1.2f }, { fx (Fx::comp, "release"), 140 },
        { fx (Fx::delay, "on"), 1 }, { fx (Fx::delay, "type"), is (DelayType::cloud) }, { fx (Fx::delay, "div"), div ("1/4 D") }, { fx (Fx::delay, "feedback"), 48 }, { fx (Fx::delay, "tone"), -10 }, { fx (Fx::delay, "width"), 100 }, { fx (Fx::delay, "mix"), 3 }, { fx (Fx::delay, "duck"), 50 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), is (ReverbType::halo) }, { fx (Fx::reverb, "decay"), 8.5f }, { fx (Fx::reverb, "size"), 90 }, { fx (Fx::reverb, "predelay"), 45 }, { fx (Fx::reverb, "tone"), -15 }, { fx (Fx::reverb, "mix"), 12 }, { fx (Fx::reverb, "duck"), 70 },
        { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 115 }, { fx (Fx::width, "mono"), 160 },
        { voice ("drift"), 20 }, { voice ("vel"), 55 }, { voice ("warmth"), 35 }, { ids::outGain, 1.9f } }),
        [] (State& state)
        {
            content (state, 0, "Tower Glass", nullptr, nullptr);
            content (state, 1, "Basic Shapes", nullptr, nullptr);
            content (state, 2, nullptr, "Bowed Glass", nullptr);
            Patch::writeFxOrder (state, { (int) Fx::drive, (int) Fx::comp, (int) Fx::eq, (int) Fx::chorus, (int) Fx::phaser, (int) Fx::delay, (int) Fx::reverb, (int) Fx::width });
            alwaysUp (state, 0);
            macros (state, { "Glass", "Shimmer", "Length", "Dark", "Echo", "Space" });
            route (state, srcEnv + 1, s (0, "level"), 82);
            route (state, srcEnv + 1, s (0, "pos"), -36);
            route (state, srcEnv + 1, sub ("level"), 46);
            route (state, srcEnv + 1, f (0, "cutoff"), 18);
            route (state, srcEnv + 2, s (1, "level"), 44);
            route (state, srcEnv + 3, s (2, "level"), 62);
            route (state, srcLfo + 0, s (2, "level"), -38);
            route (state, srcLfo + 1, s (2, "pos"), 30, true);
            route (state, srcLfo + 1, s (2, "level"), 10, true);
            route (state, srcLfo + 1, s (0, "pos"), 12, true);
            route (state, srcNote, s (0, "pos"), 35);
            route (state, srcMacro + 0, s (0, "pos"), -40);
            route (state, srcMacro + 0, e (2, "d"), 14);
            route (state, srcMacro + 1, s (2, "level"), 38);
            route (state, srcMacro + 2, e (1, "d"), 14);
            route (state, srcMacro + 2, e (0, "r"), 20);
            route (state, srcMacro + 3, f (0, "cutoff"), -32);
            route (state, srcMacro + 3, f (1, "cutoff"), -25);
            route (state, srcMacro + 3, fx (Fx::reverb, "tone"), -30);
            route (state, srcMacro + 4, fx (Fx::delay, "mix"), 45);
            route (state, srcMacro + 4, fx (Fx::delay, "feedback"), 18);
            route (state, srcMacro + 5, fx (Fx::reverb, "mix"), 66);
            route (state, srcVelocity, f (0, "cutoff"), 32);
            route (state, srcVelocity, s (0, "pos"), -30);
            route (state, srcWheel, f (0, "cutoff"), 10);
            route (state, srcWheel, s (2, "level"), 14);
            handVibrato (state, { s (0, "w2"), s (2, "w2") }, 26);
        });

    // felt on something hollow, close to the ear; every dotted eighth it comes back worn from the tape, further down a stone nave
    manager.addFactoryPreset ("Muffled Steps", "Leads", withVibrato ({
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "pos"), 10 }, { s (0, "random"), 0 }, { s (0, "level"), 76 }, { s (0, "w2t"), is (Warp::fmD) },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "pos"), 16 }, { s (1, "random"), 0 }, { s (1, "fine"), 7 }, { s (1, "level"), 50 }, { s (1, "w2t"), is (Warp::fmD) },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::wavetable) }, { s (2, "route"), is (Route::filter2) }, { s (2, "pos"), 95 }, { s (2, "level"), 0 },
        { s (3, "coarse"), -17.4f },
        { sub ("on"), 1 }, { sub ("shape"), is (SubShape::triangle) }, { sub ("level"), 34 }, { sub ("route"), is (Route::filter1) },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 190 }, { f (0, "reso"), 12 }, { f (0, "drive"), 14 }, { f (0, "keys"), 60 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::band12) }, { f (1, "cutoff"), 1600 }, { f (1, "reso"), 12 }, { f (1, "keys"), 35 },
        { e (0, "a"), 2 }, { e (0, "d"), 1100 }, { e (0, "s"), 0 }, { e (0, "r"), 320 }, { e (0, "dc"), -60 }, { e (1, "a"), 0 }, { e (1, "d"), 260 }, { e (1, "s"), 0 }, { e (1, "r"), 200 },
        { e (2, "a"), 0 }, { e (2, "h"), 5 }, { e (2, "d"), 65 }, { e (2, "s"), 0 }, { e (2, "r"), 50 },
        { l (0, "shape"), is (LfoShape::drift) }, { l (0, "sync"), 0 }, { l (0, "rate"), 1.3f }, { l (0, "mode"), is (LfoMode::free) },
        { macro (0), 40 }, { macro (1), 35 }, { macro (2), 40 }, { macro (3), 35 }, { macro (4), 45 }, { macro (5), 45 },
        { fx (Fx::comp, "on"), 1 }, { fx (Fx::comp, "amount"), 45 }, { fx (Fx::comp, "attack"), 3 }, { fx (Fx::comp, "release"), 110 },
        { fx (Fx::drive, "on"), 1 }, { fx (Fx::drive, "type"), is (DriveType::tape) }, { fx (Fx::drive, "amount"), 24 }, { fx (Fx::drive, "tone"), 5 },
        { fx (Fx::delay, "on"), 1 }, { fx (Fx::delay, "type"), is (DelayType::tape) }, { fx (Fx::delay, "div"), div ("1/8 D") }, { fx (Fx::delay, "feedback"), 56 }, { fx (Fx::delay, "tone"), -14 }, { fx (Fx::delay, "width"), 85 }, { fx (Fx::delay, "mix"), 3 }, { fx (Fx::delay, "duck"), 45 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), is (ReverbType::cathedral) }, { fx (Fx::reverb, "decay"), 7.5f }, { fx (Fx::reverb, "size"), 92 }, { fx (Fx::reverb, "predelay"), 55 }, { fx (Fx::reverb, "tone"), -18 }, { fx (Fx::reverb, "mix"), 10 }, { fx (Fx::reverb, "duck"), 65 },
        { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 120 }, { fx (Fx::width, "mono"), 160 },
        { voice ("drift"), 34 }, { voice ("vel"), 55 }, { voice ("warmth"), 45 }, { ids::outGain, 0.2f } }),
        [] (State& state)
        {
            for (int i = 0; i < 2; ++i) content (state, i, "Hollow Reed", nullptr, nullptr);
            content (state, 2, "Sand Grain", nullptr, nullptr);
            Patch::writeFxOrder (state, { (int) Fx::comp, (int) Fx::eq, (int) Fx::chorus, (int) Fx::phaser, (int) Fx::delay, (int) Fx::drive, (int) Fx::reverb, (int) Fx::width });
            alwaysUp (state, 1);
            macros (state, { "Open", "Felt", "Drift", "Length", "Echo", "Space" });
            route (state, srcMacro + 0, f (0, "cutoff"), 30);
            route (state, srcMacro + 1, s (2, "level"), 45);
            route (state, srcMacro + 1, f (0, "cutoff"), -14);
            for (int i = 0; i < 2; ++i)
            {
                route (state, srcMacro + 2, s (i, "w2"), 38);
                route (state, srcVelocity, s (i, "pos"), 22);
                route (state, srcLfo + 0, s (i, "fine"), i == 0 ? 3.0f : 4.5f, true);
                route (state, srcRandom, s (i, "fine"), 3, true);
            }
            route (state, srcRandom, s (2, "pos"), -20);
            route (state, srcMacro + 3, e (0, "d"), 14);
            route (state, srcMacro + 3, e (0, "r"), 20);
            route (state, srcMacro + 3, e (1, "d"), 10);
            route (state, srcMacro + 4, fx (Fx::delay, "mix"), 50);
            route (state, srcMacro + 4, fx (Fx::delay, "feedback"), 16);
            route (state, srcMacro + 5, fx (Fx::reverb, "mix"), 62);
            route (state, srcMacro + 2, s (1, "fine"), 10);
            route (state, srcEnv + 1, f (0, "cutoff"), 20);
            route (state, srcEnv + 2, s (2, "level"), 88);
            route (state, srcLfo + 1, s (2, "level"), -45);
            route (state, srcVelocity, f (0, "cutoff"), 32);
            route (state, srcWheel, f (0, "cutoff"), 14);
            handVibrato (state, { s (0, "w2"), s (1, "w2") }, 16);
        });

    // a short pluck that opens into voices: they swell in tempo, whether the key is still down or not, and drift off into a cloud that has no walls
    manager.addFactoryPreset ("Smoke Blossom", "Leads", withVibrato ({
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "pos"), 38 }, { s (0, "random"), 0 }, { s (0, "level"), 0 }, { s (0, "w2t"), is (Warp::fmD) },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::spectral) }, { s (1, "route"), is (Route::filter2) }, { s (1, "pos"), 10 }, { s (1, "unison"), 3 }, { s (1, "detune"), 24 }, { s (1, "blend"), 90 }, { s (1, "level"), 0 }, { s (1, "w2t"), is (Warp::fmD) },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::spectral) }, { s (2, "route"), is (Route::filter2) }, { s (2, "oct"), 1 }, { s (2, "pos"), 60 }, { s (2, "level"), 0 },
        { f (0, "type"), is (FilterType::low24) }, { f (0, "cutoff"), 560 }, { f (0, "reso"), 8 }, { f (0, "keys"), 30 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low12) }, { f (1, "cutoff"), 3000 }, { f (1, "reso"), 5 }, { f (1, "keys"), 25 },
        { e (0, "a"), 1 }, { e (0, "d"), 9000 }, { e (0, "s"), 40 }, { e (0, "r"), 1700 }, { e (0, "rc"), -30 }, { e (1, "a"), 0 }, { e (1, "d"), 900 }, { e (1, "s"), 0 }, { e (1, "r"), 500 },
        { l (0, "mode"), is (LfoMode::envelope) }, { l (0, "div"), div ("1 bar") }, { l (1, "shape"), is (LfoShape::drift) }, { l (1, "sync"), 0 }, { l (1, "rate"), 0.7f },
        { macro (0), 65 }, { macro (1), 35 }, { macro (2), 45 }, { macro (3), 25 }, { macro (4), 30 }, { macro (5), 45 },
        { fx (Fx::drive, "on"), 1 }, { fx (Fx::drive, "type"), is (DriveType::soft) }, { fx (Fx::drive, "amount"), 22 },
        { fx (Fx::comp, "on"), 1 }, { fx (Fx::comp, "amount"), 50 }, { fx (Fx::comp, "attack"), 0.5f }, { fx (Fx::comp, "release"), 150 },
        { fx (Fx::delay, "on"), 1 }, { fx (Fx::delay, "type"), is (DelayType::tape) }, { fx (Fx::delay, "div"), div ("1/4") }, { fx (Fx::delay, "feedback"), 46 }, { fx (Fx::delay, "tone"), -12 }, { fx (Fx::delay, "width"), 100 }, { fx (Fx::delay, "mix"), 4 }, { fx (Fx::delay, "duck"), 45 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), is (ReverbType::nebula) }, { fx (Fx::reverb, "decay"), 8 }, { fx (Fx::reverb, "size"), 88 }, { fx (Fx::reverb, "predelay"), 30 }, { fx (Fx::reverb, "tone"), -12 }, { fx (Fx::reverb, "mix"), 10 }, { fx (Fx::reverb, "duck"), 60 },
        { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 100 }, { fx (Fx::width, "mono"), 160 },
        { voice ("voices"), 12 }, { voice ("drift"), 20 }, { voice ("vel"), 60 }, { voice ("warmth"), 35 }, { ids::outGain, 2 } }),
        [] (State& state)
        {
            content (state, 0, "Struck Wire", nullptr, nullptr);
            content (state, 1, nullptr, "Hall Voices", nullptr);
            content (state, 2, nullptr, "Night Breath", nullptr);
            shape (state, 0, { { 0, 0, 0.1f }, { 0.22f, 1, -0.2f }, { 1, 0.35f, 0 } });
            alwaysUp (state, 2);
            Patch::writeFxOrder (state, { (int) Fx::drive, (int) Fx::comp, (int) Fx::eq, (int) Fx::chorus, (int) Fx::phaser, (int) Fx::delay, (int) Fx::reverb, (int) Fx::width });
            macros (state, { "Bloom", "Breath", "Pick", "Dark", "Echo", "Space" });
            route (state, srcEnv + 1, s (0, "level"), 77);
            route (state, srcEnv + 1, f (0, "cutoff"), 22);
            route (state, srcEnv + 1, s (0, "pos"), -30);
            route (state, srcLfo + 0, s (1, "level"), 78);
            route (state, srcLfo + 0, s (2, "level"), 62);
            route (state, srcLfo + 2, s (1, "level"), -32);
            route (state, srcLfo + 2, s (2, "level"), -32);
            route (state, srcLfo + 0, f (1, "cutoff"), 10);
            route (state, srcLfo + 1, s (1, "pos"), 22, true);
            route (state, srcLfo + 1, s (2, "pos"), 18, true);
            route (state, srcMacro + 0, s (1, "level"), 32);
            route (state, srcMacro + 1, s (2, "level"), 32);
            route (state, srcMacro + 2, s (0, "pos"), -40);
            route (state, srcMacro + 2, f (0, "cutoff"), 22);
            route (state, srcMacro + 3, f (0, "cutoff"), -22);
            route (state, srcMacro + 3, f (1, "cutoff"), -28);
            route (state, srcMacro + 4, fx (Fx::delay, "mix"), 45);
            route (state, srcMacro + 5, fx (Fx::reverb, "mix"), 66);
            route (state, srcVelocity, f (0, "cutoff"), 18);
            route (state, srcVelocity, s (0, "pos"), -14);
            route (state, srcWheel, s (1, "level"), 14);
            route (state, srcWheel, f (1, "cutoff"), 8);
            handVibrato (state, { s (0, "w2"), s (1, "w2") }, 26);
        });
}

} // namespace stsynth::presets
