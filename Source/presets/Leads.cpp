#include "Kit.h"

/*  Leads. Vibrato by hand: source D is off, so nobody hears it, and plays a sine that stays near 5.5 Hz whatever key is held (Octave, Semitones and
    Coarse take it down there, the route from Note to Coarse undoes the keys). "FM from D" on the sources that sound turns it into
    vibrato, and the mod wheel or a macro sets how deep it is: twice the amount is four times the depth. */

namespace stsynth::presets
{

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

void addLeads (st::PresetManager& manager)
{
    // two saws and a ladder, one voice, gliding: the lead everything else is measured by
    manager.addFactoryPreset ("Runaway Kite", "Leads", withVibrato ({
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "pos"), 66.7f }, { s (0, "level"), 70 }, { s (0, "w2t"), is (Warp::fmD) },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "pos"), 66.7f }, { s (1, "fine"), 5 }, { s (1, "level"), 64 }, { s (1, "w2t"), is (Warp::fmD) },
        { ids::sub ("on"), 1 }, { ids::sub ("shape"), is (SubShape::square) }, { ids::sub ("level"), 34 }, { ids::sub ("route"), is (Route::filter1) },
        { f (0, "type"), is (FilterType::ladder) }, { f (0, "cutoff"), 480 }, { f (0, "reso"), 22 }, { f (0, "drive"), 25 }, { f (0, "keys"), 55 },
        { e (0, "a"), 4 }, { e (0, "d"), 700 }, { e (0, "s"), 85 }, { e (0, "r"), 140 }, { e (1, "a"), 3 }, { e (1, "d"), 480 }, { e (1, "s"), 35 }, { e (1, "r"), 200 },
        { ids::macro (0), 45 }, { ids::macro (1), 20 }, { ids::macro (2), 20 }, { ids::macro (4), 35 }, { ids::macro (5), 25 },
        { ids::fx (Fx::drive, "on"), 1 }, { ids::fx (Fx::drive, "amount"), 12 },
        { ids::fx (Fx::delay, "on"), 1 }, { ids::fx (Fx::delay, "div"), div ("1/8 D") }, { ids::fx (Fx::delay, "feedback"), 34 }, { ids::fx (Fx::delay, "mix"), 4 },
        { ids::fx (Fx::reverb, "on"), 1 }, { ids::fx (Fx::reverb, "type"), 2 }, { ids::fx (Fx::reverb, "decay"), 1.8f }, { ids::fx (Fx::reverb, "mix"), 4 },
        { ids::voice ("mode"), 1 }, { ids::voice ("legato"), 1 }, { ids::voice ("glide"), 65 }, { ids::voice ("drift"), 20 }, { ids::outGain, -2 }, { ids::voice ("vel"), 40 } }),
        [] (State& state)
        {
            for (int i = 0; i < 2; ++i) content (state, i, "Basic Shapes", nullptr, nullptr);
            macros (state, { "Open", "Bite", "Fat", "Grit", "Echo", "Space" });
            route (state, srcMacro + 0, f (0, "cutoff"), 40);
            route (state, srcMacro + 1, f (0, "reso"), 55);
            route (state, srcMacro + 2, s (1, "fine"), 9);
            route (state, srcMacro + 2, ids::sub ("level"), 40);
            route (state, srcMacro + 3, ids::fx (Fx::drive, "amount"), 65);
            route (state, srcMacro + 4, ids::fx (Fx::delay, "mix"), 38);
            route (state, srcMacro + 5, ids::fx (Fx::reverb, "mix"), 40);
            route (state, srcEnv + 1, f (0, "cutoff"), 18);
            route (state, srcVelocity, f (0, "cutoff"), 10);
            route (state, srcWheel, f (0, "cutoff"), 10);
            handVibrato (state, { s (0, "w2"), s (1, "w2") }, 30);
        });

    // a saw torn open by another that never sounds
    manager.addFactoryPreset ("Sharp Corner", "Leads", withVibrato ({
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "pos"), 66.7f }, { s (0, "random"), 0 }, { s (0, "level"), 78 }, { s (0, "w1t"), is (Warp::sync) }, { s (0, "w1"), 26 }, { s (0, "w2t"), is (Warp::fmD) },
        { ids::sub ("on"), 1 }, { ids::sub ("shape"), is (SubShape::square) }, { ids::sub ("level"), 36 }, { ids::sub ("route"), is (Route::filter1) },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 1100 }, { f (0, "reso"), 10 }, { f (0, "keys"), 35 },
        { f (1, "on"), 1 }, { f (1, "from"), 1 }, { f (1, "type"), is (FilterType::high12) }, { f (1, "cutoff"), 190 }, { f (1, "reso"), 5 },
        { e (0, "a"), 2 }, { e (0, "d"), 800 }, { e (0, "s"), 82 }, { e (0, "r"), 110 }, { e (1, "a"), 6 }, { e (1, "d"), 620 }, { e (1, "s"), 12 }, { e (1, "r"), 200 },
        { ids::macro (0), 35 }, { ids::macro (1), 40 }, { ids::macro (2), 60 }, { ids::macro (3), 20 }, { ids::macro (4), 25 }, { ids::macro (5), 20 },
        { ids::fx (Fx::drive, "on"), 1 }, { ids::fx (Fx::drive, "type"), is (DriveType::diode) }, { ids::fx (Fx::drive, "amount"), 5 },
        { ids::fx (Fx::delay, "on"), 1 }, { ids::fx (Fx::delay, "div"), div ("1/4") }, { ids::fx (Fx::delay, "feedback"), 25 }, { ids::fx (Fx::delay, "mix"), 0 },
        { ids::fx (Fx::reverb, "on"), 1 }, { ids::fx (Fx::reverb, "type"), 0 }, { ids::fx (Fx::reverb, "decay"), 0.9f }, { ids::fx (Fx::reverb, "mix"), 2 },
        { ids::voice ("mode"), 1 }, { ids::voice ("legato"), 1 }, { ids::voice ("glide"), 45 }, { ids::voice ("drift"), 8 }, { ids::outGain, -4.5 }, { ids::voice ("vel"), 40 } }),
        [] (State& state)
        {
            content (state, 0, "Basic Shapes", nullptr, nullptr);
            macros (state, { "Tear", "Sweep", "Open", "Grit", "Echo", "Space" });
            route (state, srcMacro + 0, s (0, "w1"), 45);
            route (state, srcMacro + 1, e (1, "d"), 22);
            route (state, srcMacro + 1, e (1, "s"), 20);
            route (state, srcMacro + 2, f (0, "cutoff"), 40);
            route (state, srcMacro + 3, ids::fx (Fx::drive, "amount"), 75);
            route (state, srcMacro + 4, ids::fx (Fx::delay, "mix"), 45);
            route (state, srcMacro + 5, ids::fx (Fx::reverb, "mix"), 45);
            route (state, srcEnv + 1, s (0, "w1"), 34);
            route (state, srcVelocity, s (0, "w1"), 8);
            route (state, srcWheel, s (0, "w1"), 12);
            handVibrato (state, { s (0, "w2") }, 30);
        });

    // whistled more than played: a round wave, a little air, slow to arrive
    manager.addFactoryPreset ("Willow Whistle", "Leads", withVibrato ({
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "route"), is (Route::direct) }, { s (0, "pos"), 5 }, { s (0, "level"), 82 }, { s (0, "w2t"), is (Warp::fmD) }, { s (0, "w2"), 0 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::spectral) }, { s (1, "route"), is (Route::filter1) }, { s (1, "pos"), 60 }, { s (1, "unison"), 2 }, { s (1, "detune"), 20 }, { s (1, "level"), 14 },
        { f (0, "type"), is (FilterType::high12) }, { f (0, "cutoff"), 900 }, { f (0, "reso"), 5 }, { f (0, "keys"), 80 },
        { e (0, "a"), 45 }, { e (0, "d"), 700 }, { e (0, "s"), 90 }, { e (0, "r"), 260 },
        { l (0, "shape"), is (LfoShape::sine) }, { l (0, "sync"), 0 }, { l (0, "rate"), 4.8f }, { l (0, "delay"), 350 }, { l (0, "rise"), 700 },
        { ids::macro (0), 35 }, { ids::macro (1), 15 }, { ids::macro (3), 30 }, { ids::macro (4), 45 },
        { ids::fx (Fx::chorus, "on"), 1 }, { ids::fx (Fx::chorus, "rate"), 0.35f }, { ids::fx (Fx::chorus, "mix"), 0 },
        { ids::fx (Fx::delay, "on"), 1 }, { ids::fx (Fx::delay, "div"), div ("1/4 D") }, { ids::fx (Fx::delay, "tone"), -40 }, { ids::fx (Fx::delay, "mix"), 0 },
        { ids::fx (Fx::reverb, "on"), 1 }, { ids::fx (Fx::reverb, "decay"), 2.8f }, { ids::fx (Fx::reverb, "tone"), -15 }, { ids::fx (Fx::reverb, "mix"), 2 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::wavetable) }, { s (2, "route"), is (Route::direct) }, { s (2, "oct"), -1 }, { s (2, "pos"), 5 }, { s (2, "fine"), 4 }, { s (2, "level"), 0 },
        { ids::voice ("mode"), 1 }, { ids::voice ("legato"), 1 }, { ids::voice ("glide"), 130 }, { ids::voice ("drift"), 25 }, { ids::outGain, -3.7f }, { ids::voice ("vel"), 45 } }),
        [] (State& state)
        {
            for (int i : { 0, 2 }) content (state, i, "Leaning Sine", nullptr, nullptr);
            content (state, 1, nullptr, "Night Breath", nullptr);
            macros (state, { "Breath", "Warmth", "Twin", "Echo", "Space" });
            route (state, srcMacro + 0, s (1, "level"), 62);
            route (state, srcMacro + 1, s (0, "pos"), 65);
            route (state, srcMacro + 2, ids::fx (Fx::chorus, "mix"), 75);
            route (state, srcMacro + 3, ids::fx (Fx::delay, "mix"), 42);
            route (state, srcMacro + 4, ids::fx (Fx::reverb, "mix"), 50);
            route (state, srcLfo + 0, s (0, "fine"), 3.5f, true);
            route (state, srcVelocity, s (0, "pos"), 10);
            route (state, srcVelocity, s (1, "level"), 8);
            route (state, srcWheel, s (0, "pos"), 12);
            route (state, srcMacro + 2, s (2, "level"), 68);
            route (state, srcMacro + 2, ids::outGain, -3);
            route (state, srcLfo + 0, s (2, "fine"), 3.5f, true);
            handVibrato (state, { s (0, "w2") }, 34);
        });

    // fourteen saws in two octaves, as wide as the room allows
    manager.addFactoryPreset ("Tall City", "Leads", withVibrato ({
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "pos"), 66.7f }, { s (0, "unison"), 7 }, { s (0, "detune"), 36 }, { s (0, "blend"), 72 }, { s (0, "level"), 76 }, { s (0, "w2t"), is (Warp::fmD) },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "oct"), 1 }, { s (1, "pos"), 66.7f }, { s (1, "unison"), 7 }, { s (1, "detune"), 40 }, { s (1, "blend"), 85 }, { s (1, "level"), 26 }, { s (1, "w2t"), is (Warp::fmD) },
        { f (0, "type"), is (FilterType::low24) }, { f (0, "cutoff"), 520 }, { f (0, "reso"), 8 }, { f (0, "keys"), 40 },
        { f (1, "on"), 1 }, { f (1, "from"), 1 }, { f (1, "type"), is (FilterType::high12) }, { f (1, "cutoff"), 260 }, { f (1, "reso"), 5 }, { f (1, "keys"), 60 },
        { e (0, "a"), 3 }, { e (0, "d"), 900 }, { e (0, "s"), 82 }, { e (0, "r"), 240 }, { e (1, "a"), 0 }, { e (1, "d"), 420 }, { e (1, "s"), 40 }, { e (1, "r"), 300 },
        { ids::macro (0), 60 }, { ids::macro (1), 40 }, { ids::macro (2), 35 }, { ids::macro (3), 30 }, { ids::macro (4), 25 }, { ids::macro (5), 40 },
        { ids::fx (Fx::eq, "on"), 1 }, { ids::fx (Fx::eq, "highfreq"), 6000 }, { ids::fx (Fx::eq, "highgain"), -1.5f },
        { ids::fx (Fx::comp, "on"), 1 }, { ids::fx (Fx::comp, "amount"), 25 },
        { ids::fx (Fx::delay, "on"), 1 }, { ids::fx (Fx::delay, "div"), div ("1/4") }, { ids::fx (Fx::delay, "feedback"), 30 }, { ids::fx (Fx::delay, "mix"), 0 },
        { ids::fx (Fx::reverb, "on"), 1 }, { ids::fx (Fx::reverb, "decay"), 2.6f }, { ids::fx (Fx::reverb, "mix"), 2 },
        { ids::voice ("voices"), 6 }, { ids::voice ("drift"), 15 }, { ids::outGain, -4.8f }, { ids::voice ("vel"), 40 }, { ids::voice ("quality"), 0 } }),
        [] (State& state)
        {
            for (int i = 0; i < 2; ++i) content (state, i, "Basic Shapes", nullptr, nullptr);
            macros (state, { "Open", "Wide", "Octave", "Air", "Echo", "Space" });
            route (state, srcMacro + 0, f (0, "cutoff"), 42);
            route (state, srcMacro + 1, s (0, "detune"), 32);
            route (state, srcMacro + 1, s (1, "detune"), 32);
            route (state, srcMacro + 1, s (0, "blend"), 25);
            route (state, srcMacro + 2, s (1, "level"), 55);
            route (state, srcMacro + 3, ids::fx (Fx::eq, "highgain"), 32);
            route (state, srcMacro + 4, ids::fx (Fx::delay, "mix"), 42);
            route (state, srcMacro + 5, ids::fx (Fx::reverb, "mix"), 48);
            route (state, srcEnv + 1, f (0, "cutoff"), 14);
            route (state, srcVelocity, f (0, "cutoff"), 10);
            route (state, srcWheel, f (0, "cutoff"), 14);
            handVibrato (state, { s (0, "w2"), s (1, "w2") }, 26);
        });

    // a voice made of wire: the table is the throat, the filter the mouth
    manager.addFactoryPreset ("Talking Wire", "Leads", withVibrato ({
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "pos"), 72 }, { s (0, "unison"), 2 }, { s (0, "detune"), 16 }, { s (0, "blend"), 55 }, { s (0, "level"), 74 }, { s (0, "w2t"), is (Warp::fmD) },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "oct"), -1 }, { s (1, "pos"), 48 }, { s (1, "level"), 20 }, { s (1, "w2t"), is (Warp::fmD) },
        { f (0, "type"), is (FilterType::vowel) }, { f (0, "cutoff"), 60 }, { f (0, "reso"), 34 }, { f (0, "mix"), 72 }, { f (0, "drive"), 20 },
        { e (0, "a"), 12 }, { e (0, "d"), 700 }, { e (0, "s"), 88 }, { e (0, "r"), 150 }, { e (1, "a"), 160 }, { e (1, "d"), 420 }, { e (1, "s"), 45 }, { e (1, "r"), 250 },
        { l (0, "shape"), is (LfoShape::sine) }, { l (0, "sync"), 0 }, { l (0, "rate"), 5.2f }, { l (0, "delay"), 400 }, { l (0, "rise"), 600 },
        { ids::macro (0), 20 }, { ids::macro (1), 30 }, { ids::macro (2), 15 }, { ids::macro (3), 0 }, { ids::macro (4), 30 }, { ids::macro (5), 25 },
        { ids::fx (Fx::drive, "on"), 1 }, { ids::fx (Fx::drive, "type"), is (DriveType::tube) }, { ids::fx (Fx::drive, "amount"), 5 },
        { ids::fx (Fx::chorus, "on"), 1 }, { ids::fx (Fx::chorus, "mix"), 0 },
        { ids::fx (Fx::delay, "on"), 1 }, { ids::fx (Fx::delay, "div"), div ("1/8 D") }, { ids::fx (Fx::delay, "mix"), 0 },
        { ids::fx (Fx::reverb, "on"), 1 }, { ids::fx (Fx::reverb, "type"), 1 }, { ids::fx (Fx::reverb, "decay"), 1.5f }, { ids::fx (Fx::reverb, "mix"), 2 },
        { ids::voice ("mode"), 1 }, { ids::voice ("legato"), 1 }, { ids::voice ("glide"), 90 }, { ids::voice ("drift"), 20 }, { ids::fx (Fx::comp, "on"), 1 }, { ids::fx (Fx::comp, "amount"), 55 }, { ids::fx (Fx::comp, "attack"), 4 }, { ids::outGain, -2 }, { ids::voice ("vel"), 40 } }),
        [] (State& state)
        {
            content (state, 0, "Velvet Saw", nullptr, nullptr);
            content (state, 1, "Open Throat", nullptr, nullptr);
            macros (state, { "Vowel", "Throat", "Buzz", "Crowd", "Echo", "Space" });
            route (state, srcMacro + 0, f (0, "cutoff"), 65);
            route (state, srcMacro + 1, s (1, "level"), 65);
            route (state, srcMacro + 2, ids::fx (Fx::drive, "amount"), 75);
            route (state, srcMacro + 3, ids::fx (Fx::chorus, "mix"), 70);
            route (state, srcMacro + 3, s (0, "detune"), 30);
            route (state, srcMacro + 4, ids::fx (Fx::delay, "mix"), 42);
            route (state, srcMacro + 5, ids::fx (Fx::reverb, "mix"), 48);
            route (state, srcEnv + 1, f (0, "cutoff"), 24);
            for (int i = 0; i < 2; ++i) route (state, srcLfo + 0, s (i, "fine"), 4, true);
            route (state, srcVelocity, ids::fx (Fx::drive, "amount"), 10);
            route (state, srcWheel, f (0, "cutoff"), 30);
            handVibrato (state, { s (0, "w2"), s (1, "w2") }, 30);
        });

    // sines bending sines, struck like glass and then held
    manager.addFactoryPreset ("Glass Thread", "Leads", withVibrato ({
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "route"), is (Route::direct) }, { s (0, "random"), 0 }, { s (0, "level"), 78 }, { s (0, "w1t"), is (Warp::fmB) }, { s (0, "w1"), 9 }, { s (0, "w2t"), is (Warp::fmD) },
        { s (1, "type"), is (SourceType::wavetable) }, { s (1, "oct"), 1 }, { s (1, "semi"), 7 }, { s (1, "fine"), 3 }, { s (1, "random"), 0 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::wavetable) }, { s (2, "route"), is (Route::direct) }, { s (2, "oct"), 2 }, { s (2, "unison"), 3 }, { s (2, "detune"), 24 }, { s (2, "level"), 0 }, { s (2, "w1t"), is (Warp::fmA) }, { s (2, "w1"), 14 },
        { f (0, "on"), 0 },
        { e (0, "a"), 3 }, { e (0, "d"), 1100 }, { e (0, "s"), 70 }, { e (0, "r"), 280 }, { e (1, "a"), 0 }, { e (1, "d"), 560 }, { e (1, "s"), 25 }, { e (1, "r"), 300 },
        { e (2, "a"), 0 }, { e (2, "d"), 60 }, { e (2, "s"), 0 }, { e (2, "r"), 60 },
        { ids::macro (0), 40 }, { ids::macro (1), 45 }, { ids::macro (2), 25 }, { ids::macro (4), 35 }, { ids::macro (5), 35 },
        { ids::fx (Fx::chorus, "on"), 1 }, { ids::fx (Fx::chorus, "rate"), 0.6f }, { ids::fx (Fx::chorus, "mix"), 0 },
        { ids::fx (Fx::delay, "on"), 1 }, { ids::fx (Fx::delay, "div"), div ("1/8 D") }, { ids::fx (Fx::delay, "tone"), 0 }, { ids::fx (Fx::delay, "mix"), 0 },
        { ids::fx (Fx::reverb, "on"), 1 }, { ids::fx (Fx::reverb, "type"), 2 }, { ids::fx (Fx::reverb, "decay"), 2.4f }, { ids::fx (Fx::reverb, "tone"), 15 }, { ids::fx (Fx::reverb, "mix"), 0 },
        { ids::voice ("voices"), 6 }, { ids::voice ("glide"), 35 }, { ids::voice ("legato"), 1 }, { ids::voice ("drift"), 8 }, { ids::outGain, -4.5 }, { ids::voice ("vel"), 45 } }),
        [] (State& state)
        {
            for (int i = 0; i < 3; ++i) content (state, i, "Basic Shapes", nullptr, nullptr);
            macros (state, { "Shine", "Glass", "Wide", "Soft", "Echo", "Space" });
            route (state, srcMacro + 0, s (0, "w1"), 26);
            route (state, srcMacro + 1, s (2, "level"), 70);
            route (state, srcMacro + 2, ids::fx (Fx::chorus, "mix"), 90);
            route (state, srcMacro + 3, e (0, "a"), 24);
            route (state, srcMacro + 3, e (1, "a"), 38);
            route (state, srcMacro + 4, ids::fx (Fx::delay, "mix"), 42);
            route (state, srcMacro + 5, ids::fx (Fx::reverb, "mix"), 48);
            route (state, srcEnv + 1, s (0, "w1"), 22);
            route (state, srcEnv + 2, s (0, "fine"), -14);
            route (state, srcVelocity, s (0, "w1"), 10);
            route (state, srcWheel, s (0, "w1"), 12);
            route (state, srcMacro + 2, ids::fx (Fx::chorus, "depth"), 35);
            handVibrato (state, { s (0, "w2") }, 28);
        });

    // one pulse, few bits; the second one runs up and down a fifth and an octave so fast that it is a chord
    manager.addFactoryPreset ("Pocket Arcade", "Leads", withVibrato ({
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "pos"), 40 }, { s (0, "random"), 0 }, { s (0, "level"), 74 }, { s (0, "w1t"), is (Warp::crush) }, { s (0, "w2t"), is (Warp::fmD) },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "pos"), 10 }, { s (1, "random"), 0 }, { s (1, "level"), 0 }, { s (1, "w1t"), is (Warp::crush) },
        { f (0, "type"), is (FilterType::high12) }, { f (0, "cutoff"), 160 }, { f (0, "reso"), 5 },
        { e (0, "a"), 0 }, { e (0, "d"), 250 }, { e (0, "s"), 75 }, { e (0, "r"), 25 }, { e (1, "a"), 0 }, { e (1, "d"), 40 }, { e (1, "s"), 0 }, { e (1, "r"), 20 },
        { l (0, "div"), div ("1/8") }, { l (0, "smooth"), 0 },
        { ids::macro (0), 30 }, { ids::macro (1), 25 }, { ids::macro (2), 10 }, { ids::macro (3), 30 }, { ids::macro (4), 15 },
        { ids::fx (Fx::delay, "on"), 1 }, { ids::fx (Fx::delay, "div"), div ("1/8 D") }, { ids::fx (Fx::delay, "tone"), 10 }, { ids::fx (Fx::delay, "width"), 80 }, { ids::fx (Fx::delay, "mix"), 0 },
        { ids::fx (Fx::reverb, "on"), 1 }, { ids::fx (Fx::reverb, "type"), 0 }, { ids::fx (Fx::reverb, "decay"), 0.7f }, { ids::fx (Fx::reverb, "mix"), 0 },
        { ids::voice ("mode"), 1 }, { ids::voice ("glide"), 0 }, { ids::voice ("drift"), 0 }, { ids::voice ("vel"), 40 }, { ids::voice ("quality"), 0 } }),
        [] (State& state)
        {
            content (state, 0, "Pulse Width", nullptr, nullptr);
            content (state, 1, "Pulse Width", nullptr, nullptr);
            shape (state, 0, { { 0, 0, 0 }, { 0.249f, 0, 0 }, { 0.25f, 0.5833f, 0 }, { 0.499f, 0.5833f, 0 }, { 0.5f, 1, 0 }, { 0.749f, 1, 0 }, { 0.75f, 0.5833f, 0 }, { 0.999f, 0.5833f, 0 }, { 1, 0, 0 } });
            macros (state, { "Pulse", "Trill", "Crush", "Echo", "Room" });
            route (state, srcMacro + 0, s (0, "pos"), 60);
            route (state, srcMacro + 1, s (1, "level"), 68);
            route (state, srcMacro + 2, s (0, "w1"), 68);
            route (state, srcMacro + 2, s (1, "w1"), 68);
            route (state, srcMacro + 3, ids::fx (Fx::delay, "mix"), 45);
            route (state, srcMacro + 4, ids::fx (Fx::reverb, "mix"), 50);
            route (state, srcLfo + 0, s (1, "coarse"), 12.5f);
            route (state, srcEnv + 1, s (0, "coarse"), 12.5f);
            route (state, srcVelocity, s (0, "pos"), -15);
            route (state, srcWheel, s (0, "pos"), 20);
            handVibrato (state, { s (0, "w2") }, 32);
        });

    // a saw and its fifth driven until they burn: the fire takes a second to spread, flickers, and a string howls along
    manager.addFactoryPreset ("Burnt Fuse", "Leads", withVibrato ({
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "pos"), 50 }, { s (0, "level"), 76 }, { s (0, "w1t"), is (Warp::drive) }, { s (0, "w1"), 12 }, { s (0, "w2t"), is (Warp::fmD) },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "semi"), -5 }, { s (1, "pos"), 55 }, { s (1, "level"), 0 }, { s (1, "w2t"), is (Warp::fmD) },
        { f (0, "type"), is (FilterType::high12) }, { f (0, "cutoff"), 130 }, { f (0, "reso"), 10 },
        { f (1, "on"), 1 }, { f (1, "from"), 1 }, { f (1, "type"), is (FilterType::combPlus) }, { f (1, "cutoff"), 523.25f }, { f (1, "reso"), 62 }, { f (1, "keys"), 100 }, { f (1, "mix"), 5 },
        { e (0, "a"), 3 }, { e (0, "d"), 1500 }, { e (0, "s"), 85 }, { e (0, "r"), 120 },
        { ids::macro (0), 45 }, { ids::macro (1), 20 }, { ids::macro (2), 30 }, { ids::macro (3), 40 }, { ids::macro (4), 25 }, { ids::macro (5), 25 },
        { ids::fx (Fx::drive, "on"), 1 }, { ids::fx (Fx::drive, "type"), is (DriveType::diode) }, { ids::fx (Fx::drive, "amount"), 8 },
        { ids::fx (Fx::eq, "on"), 1 }, { ids::fx (Fx::eq, "midfreq"), 1100 }, { ids::fx (Fx::eq, "midq"), 0.7f }, { ids::fx (Fx::eq, "midgain"), 3 }, { ids::fx (Fx::eq, "highfreq"), 5200 }, { ids::fx (Fx::eq, "highgain"), -6 },
        { ids::fx (Fx::delay, "on"), 1 }, { ids::fx (Fx::delay, "div"), div ("1/4") }, { ids::fx (Fx::delay, "feedback"), 28 }, { ids::fx (Fx::delay, "mix"), 0 },
        { ids::fx (Fx::reverb, "on"), 1 }, { ids::fx (Fx::reverb, "type"), 2 }, { ids::fx (Fx::reverb, "decay"), 1.6f }, { ids::fx (Fx::reverb, "mix"), 0 },
        { e (1, "a"), 1000 }, { e (1, "s"), 100 }, { e (1, "r"), 200 }, { l (0, "shape"), is (LfoShape::drift) }, { l (0, "sync"), 0 }, { l (0, "rate"), 7 },
        { ids::voice ("mode"), 1 }, { ids::voice ("legato"), 1 }, { ids::voice ("glide"), 50 }, { ids::voice ("drift"), 15 }, { ids::outGain, -3.5 }, { ids::voice ("vel"), 25 } }),
        [] (State& state)
        {
            for (int i = 0; i < 2; ++i) content (state, i, "Basic Shapes", nullptr, nullptr);
            macros (state, { "Burn", "Howl", "Fifth", "Bright", "Echo", "Space" });
            route (state, srcMacro + 0, ids::fx (Fx::drive, "amount"), 80);
            route (state, srcMacro + 1, f (1, "mix"), 90);
            route (state, srcMacro + 1, f (1, "reso"), 28);
            route (state, srcMacro + 2, s (1, "level"), 78);
            route (state, srcMacro + 3, ids::fx (Fx::eq, "highgain"), 42);
            route (state, srcMacro + 4, ids::fx (Fx::delay, "mix"), 42);
            route (state, srcMacro + 5, ids::fx (Fx::reverb, "mix"), 45);
            route (state, srcVelocity, s (0, "w1"), 25);
            route (state, srcWheel, f (1, "mix"), 35);
            route (state, srcMacro + 0, s (0, "w1"), 30);
            route (state, srcEnv + 1, s (0, "w1"), 28);
            route (state, srcEnv + 1, s (0, "pos"), 16.7f);
            route (state, srcEnv + 1, f (1, "mix"), 12);
            route (state, srcLfo + 0, s (0, "w1"), 14, true);
            route (state, srcLfo + 0, f (1, "mix"), 8, true);
            handVibrato (state, { s (0, "w2"), s (1, "w2") }, 34);
        });

    // cane, spit and fingers: a reed that is half table, half breath
    manager.addFactoryPreset ("Reed Dancer", "Leads", withVibrato ({
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "pos"), 24 }, { s (0, "level"), 74 }, { s (0, "w2t"), is (Warp::fmD) }, { s (0, "w2"), 10 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::spectral) }, { s (1, "route"), is (Route::filter2) }, { s (1, "pos"), 0 }, { s (1, "level"), 10 }, { s (1, "w1t"), is (Warp::smear) }, { s (1, "w1"), 40 }, { s (1, "w2t"), is (Warp::highCut) }, { s (1, "w2"), 24 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 560 }, { f (0, "reso"), 18 }, { f (0, "keys"), 45 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::high12) }, { f (1, "cutoff"), 1100 }, { f (1, "keys"), 50 },
        { e (0, "a"), 28 }, { e (0, "d"), 500 }, { e (0, "s"), 84 }, { e (0, "r"), 110 }, { e (1, "a"), 30 }, { e (1, "d"), 260 }, { e (1, "s"), 40 }, { e (1, "r"), 120 },
        { e (2, "a"), 0 }, { e (2, "d"), 70 }, { e (2, "s"), 0 }, { e (2, "r"), 60 },
        { ids::macro (0), 35 }, { ids::macro (1), 30 }, { ids::macro (2), 40 }, { ids::macro (3), 25 }, { ids::macro (4), 40 },
        { ids::fx (Fx::eq, "on"), 1 }, { ids::fx (Fx::eq, "midfreq"), 1250 }, { ids::fx (Fx::eq, "midq"), 1.6f }, { ids::fx (Fx::eq, "midgain"), 0 },
        { ids::fx (Fx::reverb, "on"), 1 }, { ids::fx (Fx::reverb, "type"), 1 }, { ids::fx (Fx::reverb, "decay"), 1.7f }, { ids::fx (Fx::reverb, "tone"), -15 }, { ids::fx (Fx::reverb, "mix"), 0 },
        { ids::voice ("mode"), 1 }, { ids::voice ("legato"), 1 }, { ids::voice ("glide"), 28 }, { ids::voice ("drift"), 30 }, { ids::outGain, -2.5 }, { ids::voice ("vel"), 45 } }),
        [] (State& state)
        {
            content (state, 0, "Hollow Reed", nullptr, nullptr);
            content (state, 1, nullptr, "Hollow Pipe", nullptr);
            macros (state, { "Breath", "Nose", "Bright", "Shake", "Space" });
            route (state, srcMacro + 0, s (1, "level"), 66);
            route (state, srcMacro + 1, ids::fx (Fx::eq, "midgain"), 38);
            route (state, srcMacro + 1, s (0, "pos"), 55);
            route (state, srcMacro + 2, f (0, "cutoff"), 36);
            route (state, srcMacro + 3, s (0, "w2"), 30);
            route (state, srcMacro + 4, ids::fx (Fx::reverb, "mix"), 48);
            route (state, srcEnv + 1, f (0, "cutoff"), 14);
            route (state, srcEnv + 2, s (0, "fine"), -18);
            route (state, srcVelocity, f (0, "cutoff"), 14);
            route (state, srcVelocity, s (1, "level"), 10);
            route (state, srcWheel, f (0, "cutoff"), 10);
            handVibrato (state, { s (0, "w2") }, 25);
        });

    // three far lights, crossing on the map: bowed glass, a flute in grains, a bare sine
    manager.addFactoryPreset ("Slow Comet", "Leads", withVibrato ({
        { s (0, "type"), is (SourceType::spectral) }, { s (0, "route"), is (Route::filter1) }, { s (0, "pos"), 35 }, { s (0, "unison"), 2 }, { s (0, "detune"), 22 }, { s (0, "level"), 74 }, { s (0, "w1t"), is (Warp::stretch) }, { s (0, "w1"), 0 }, { s (0, "w2t"), is (Warp::fmD) },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::granular) }, { s (1, "route"), is (Route::filter1) }, { s (1, "oct"), 1 }, { s (1, "pos"), 40 }, { s (1, "grains"), 10 }, { s (1, "size"), 110 }, { s (1, "spray"), 45 }, { s (1, "level"), 72 }, { s (1, "w2t"), is (Warp::fmD) },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::wavetable) }, { s (2, "route"), is (Route::direct) }, { s (2, "pos"), 10 }, { s (2, "level"), 76 }, { s (2, "w2t"), is (Warp::fmD) },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 5200 }, { f (0, "reso"), 8 }, { f (0, "keys"), 30 },
        { e (0, "a"), 110 }, { e (0, "d"), 1500 }, { e (0, "s"), 90 }, { e (0, "r"), 700 },
        { l (0, "shape"), is (LfoShape::drift) }, { l (0, "div"), div ("2 bars") },
        { ids::macro (0), 30 }, { ids::macro (1), 15 }, { ids::macro (2), 60 }, { ids::macro (3), 30 }, { ids::macro (4), 50 },
        { ids::blend ("on"), 1 }, { ids::blend ("path"), is (PathType::drawn) }, { ids::blend ("div"), div ("1 bar") }, { ids::blend ("focus"), 50 }, { ids::blend ("wander"), 0 },
        { ids::fx (Fx::delay, "on"), 1 }, { ids::fx (Fx::delay, "div"), div ("1/4 D") }, { ids::fx (Fx::delay, "feedback"), 45 }, { ids::fx (Fx::delay, "tone"), -30 }, { ids::fx (Fx::delay, "width"), 90 }, { ids::fx (Fx::delay, "mix"), 0 },
        { ids::fx (Fx::reverb, "on"), 1 }, { ids::fx (Fx::reverb, "type"), 4 }, { ids::fx (Fx::reverb, "decay"), 4.5f }, { ids::fx (Fx::reverb, "mix"), 6 },
        { ids::voice ("mode"), 1 }, { ids::voice ("legato"), 1 }, { ids::voice ("glide"), 240 }, { ids::voice ("drift"), 30 }, { ids::voice ("vel"), 45 } }),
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
            route (state, srcMacro + 2, f (0, "cutoff"), 25, true);
            route (state, srcMacro + 3, ids::fx (Fx::delay, "mix"), 45);
            route (state, srcMacro + 4, ids::fx (Fx::reverb, "mix"), 55);
            route (state, srcLfo + 0, s (0, "pos"), 20, true);
            route (state, srcVelocity, f (0, "cutoff"), 10);
            route (state, srcWheel, f (0, "cutoff"), 10);
            handVibrato (state, { s (0, "w2"), s (1, "w2"), s (2, "w2") }, 32);
        });

    // a cold bell behind glass: the strike is over at once, what it leaves is a dark hall with a light an octave up in it
    manager.addFactoryPreset ("Pale Lantern", "Leads", withVibrato ({
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "pos"), 96 }, { s (0, "random"), 0 }, { s (0, "level"), 0 }, { s (0, "w2t"), is (Warp::fmD) },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "oct"), 1 }, { s (1, "semi"), 5 }, { s (1, "fine"), 55 }, { s (1, "random"), 0 }, { s (1, "level"), 0 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::spectral) }, { s (2, "route"), is (Route::filter2) }, { s (2, "oct"), 1 }, { s (2, "pos"), 15 }, { s (2, "unison"), 2 }, { s (2, "detune"), 20 }, { s (2, "blend"), 100 }, { s (2, "fine"), 4 }, { s (2, "level"), 0 }, { s (2, "w2t"), is (Warp::fmD) },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 400 }, { f (0, "reso"), 5 }, { f (0, "keys"), 25 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low12) }, { f (1, "cutoff"), 3600 }, { f (1, "reso"), 5 }, { f (1, "keys"), 30 },
        { e (0, "a"), 1 }, { e (0, "d"), 4500 }, { e (0, "s"), 0 }, { e (0, "r"), 520 }, { e (0, "dc"), -20 },
        { e (1, "a"), 0 }, { e (1, "d"), 1350 }, { e (1, "s"), 0 }, { e (1, "r"), 900 }, { e (2, "a"), 0 }, { e (2, "d"), 190 }, { e (2, "s"), 0 }, { e (2, "r"), 150 },
        { e (3, "a"), 380 }, { e (3, "d"), 2600 }, { e (3, "s"), 0 }, { e (3, "r"), 700 },
        { ids::macro (0), 40 }, { ids::macro (1), 40 }, { ids::macro (2), 35 }, { ids::macro (3), 30 }, { ids::macro (4), 25 }, { ids::macro (5), 50 },
        { ids::fx (Fx::comp, "on"), 1 }, { ids::fx (Fx::comp, "amount"), 45 }, { ids::fx (Fx::comp, "attack"), 0.8f }, { ids::fx (Fx::comp, "release"), 140 },
        { ids::fx (Fx::delay, "on"), 1 }, { ids::fx (Fx::delay, "div"), div ("1/4 D") }, { ids::fx (Fx::delay, "feedback"), 34 }, { ids::fx (Fx::delay, "tone"), -35 }, { ids::fx (Fx::delay, "width"), 100 }, { ids::fx (Fx::delay, "mix"), 0 },
        { ids::fx (Fx::reverb, "on"), 1 }, { ids::fx (Fx::reverb, "type"), 3 }, { ids::fx (Fx::reverb, "decay"), 6 }, { ids::fx (Fx::reverb, "size"), 85 }, { ids::fx (Fx::reverb, "predelay"), 36 }, { ids::fx (Fx::reverb, "tone"), -30 }, { ids::fx (Fx::reverb, "mix"), 0 },
        { ids::voice ("drift"), 25 }, { ids::voice ("vel"), 55 } }),
        [] (State& state)
        {
            content (state, 0, "Tower Glass", nullptr, nullptr);
            content (state, 1, "Basic Shapes", nullptr, nullptr);
            content (state, 2, nullptr, "Bowed Glass", nullptr);
            Patch::writeFxOrder (state, { (int) Fx::drive, (int) Fx::comp, (int) Fx::eq, (int) Fx::chorus, (int) Fx::phaser, (int) Fx::delay, (int) Fx::reverb, (int) Fx::width });
            shape (state, 0, { { 0, 1, 0 }, { 1, 1, 0 } });        // always up: holds the octave down, Shimmer lets go of it
            macros (state, { "Glass", "Shimmer", "Length", "Dark", "Echo", "Space" });
            route (state, srcEnv + 1, s (0, "level"), 82);
            route (state, srcEnv + 1, s (0, "pos"), -36);
            route (state, srcEnv + 1, f (0, "cutoff"), 18);
            route (state, srcEnv + 2, s (1, "level"), 44);
            route (state, srcEnv + 3, s (2, "level"), 62);
            route (state, srcLfo + 0, s (2, "level"), -38);
            route (state, srcNote, s (0, "pos"), 35);
            route (state, srcMacro + 0, s (0, "pos"), -40);
            route (state, srcMacro + 0, e (2, "d"), 14);
            route (state, srcMacro + 1, s (2, "level"), 38);
            route (state, srcMacro + 2, e (1, "d"), 14);
            route (state, srcMacro + 2, e (0, "r"), 20);
            route (state, srcMacro + 3, f (0, "cutoff"), -32);
            route (state, srcMacro + 3, f (1, "cutoff"), -25);
            route (state, srcMacro + 3, ids::fx (Fx::reverb, "tone"), -30);
            route (state, srcMacro + 4, ids::fx (Fx::delay, "mix"), 45);
            route (state, srcMacro + 5, ids::fx (Fx::reverb, "mix"), 66);
            route (state, srcVelocity, f (0, "cutoff"), 32);
            route (state, srcVelocity, s (0, "pos"), -30);
            route (state, srcWheel, f (0, "cutoff"), 12);
            handVibrato (state, { s (0, "w2"), s (2, "w2") }, 26);
        });

    // felt on something hollow, the tape under it a little uneven; every dotted eighth it comes back, darker
    manager.addFactoryPreset ("Muffled Steps", "Leads", withVibrato ({
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "pos"), 8 }, { s (0, "random"), 0 }, { s (0, "level"), 78 }, { s (0, "w2t"), is (Warp::fmD) },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "pos"), 14 }, { s (1, "random"), 0 }, { s (1, "fine"), 7 }, { s (1, "level"), 46 }, { s (1, "w2t"), is (Warp::fmD) },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::wavetable) }, { s (2, "route"), is (Route::filter2) }, { s (2, "pos"), 95 }, { s (2, "level"), 0 },
        { s (3, "coarse"), -17.4f },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 110 }, { f (0, "reso"), 12 }, { f (0, "drive"), 12 }, { f (0, "keys"), 60 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::band12) }, { f (1, "cutoff"), 900 }, { f (1, "reso"), 12 }, { f (1, "keys"), 35 },
        { e (0, "a"), 2 }, { e (0, "d"), 900 }, { e (0, "s"), 0 }, { e (0, "r"), 260 }, { e (0, "dc"), -60 }, { e (1, "a"), 0 }, { e (1, "d"), 260 }, { e (1, "s"), 0 }, { e (1, "r"), 200 },
        { e (2, "a"), 0 }, { e (2, "h"), 5 }, { e (2, "d"), 65 }, { e (2, "s"), 0 }, { e (2, "r"), 50 },
        { l (0, "shape"), is (LfoShape::drift) }, { l (0, "sync"), 0 }, { l (0, "rate"), 1.3f }, { l (0, "mode"), is (LfoMode::free) },
        { ids::macro (0), 40 }, { ids::macro (1), 35 }, { ids::macro (2), 45 }, { ids::macro (3), 35 }, { ids::macro (4), 45 }, { ids::macro (5), 35 },
        { ids::fx (Fx::comp, "on"), 1 }, { ids::fx (Fx::comp, "amount"), 40 }, { ids::fx (Fx::comp, "attack"), 6 }, { ids::fx (Fx::comp, "release"), 110 },
        { ids::fx (Fx::drive, "on"), 1 }, { ids::fx (Fx::drive, "type"), is (DriveType::tape) }, { ids::fx (Fx::drive, "amount"), 14 }, { ids::fx (Fx::drive, "tone"), -10 },
        { ids::fx (Fx::delay, "on"), 1 }, { ids::fx (Fx::delay, "div"), div ("1/8 D") }, { ids::fx (Fx::delay, "feedback"), 54 }, { ids::fx (Fx::delay, "tone"), -58 }, { ids::fx (Fx::delay, "width"), 80 }, { ids::fx (Fx::delay, "mix"), 0 },
        { ids::fx (Fx::reverb, "on"), 1 }, { ids::fx (Fx::reverb, "type"), 2 }, { ids::fx (Fx::reverb, "decay"), 3.6f }, { ids::fx (Fx::reverb, "predelay"), 20 }, { ids::fx (Fx::reverb, "tone"), -45 }, { ids::fx (Fx::reverb, "mix"), 0 },
        { ids::voice ("drift"), 45 }, { ids::voice ("vel"), 55 }, { ids::outGain, -1 } }),
        [] (State& state)
        {
            for (int i = 0; i < 2; ++i) content (state, i, "Hollow Reed", nullptr, nullptr);
            content (state, 2, "Sand Grain", nullptr, nullptr);
            Patch::writeFxOrder (state, { (int) Fx::comp, (int) Fx::eq, (int) Fx::chorus, (int) Fx::phaser, (int) Fx::delay, (int) Fx::drive, (int) Fx::reverb, (int) Fx::width });
            shape (state, 1, { { 0, 1, 0 }, { 1, 1, 0 } });        // always up: holds the mallet down, Felt lets go of it
            macros (state, { "Open", "Felt", "Drift", "Length", "Echo", "Space" });
            route (state, srcMacro + 0, f (0, "cutoff"), 30);
            route (state, srcMacro + 1, s (2, "level"), 45);
            route (state, srcMacro + 1, f (0, "cutoff"), -14);
            for (int i = 0; i < 2; ++i)
            {
                route (state, srcMacro + 2, s (i, "w2"), 32);
                route (state, srcVelocity, s (i, "pos"), 22);
                route (state, srcLfo + 0, s (i, "fine"), i == 0 ? 3.0f : 4.5f, true);
                route (state, srcRandom, s (i, "fine"), 3, true);
            }
            route (state, srcMacro + 3, e (0, "d"), 14);
            route (state, srcMacro + 3, e (0, "r"), 20);
            route (state, srcMacro + 3, e (1, "d"), 10);
            route (state, srcMacro + 4, ids::fx (Fx::delay, "mix"), 50);
            route (state, srcMacro + 5, ids::fx (Fx::reverb, "mix"), 60);
            route (state, srcEnv + 1, f (0, "cutoff"), 20);
            route (state, srcEnv + 2, s (2, "level"), 88);
            route (state, srcLfo + 1, s (2, "level"), -45);
            route (state, srcVelocity, f (0, "cutoff"), 32);
            route (state, srcWheel, f (0, "cutoff"), 14);
            handVibrato (state, { s (0, "w2"), s (1, "w2") }, 16);
        });

    // a short pluck that opens into voices: they swell in tempo, whether the key is still down or not, and sink back into the haze
    manager.addFactoryPreset ("Smoke Blossom", "Leads", withVibrato ({
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "pos"), 42 }, { s (0, "random"), 0 }, { s (0, "level"), 0 }, { s (0, "w2t"), is (Warp::fmD) },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::spectral) }, { s (1, "route"), is (Route::filter2) }, { s (1, "pos"), 10 }, { s (1, "unison"), 3 }, { s (1, "detune"), 24 }, { s (1, "blend"), 100 }, { s (1, "level"), 0 }, { s (1, "w2t"), is (Warp::fmD) },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::spectral) }, { s (2, "route"), is (Route::filter2) }, { s (2, "oct"), 1 }, { s (2, "pos"), 60 }, { s (2, "level"), 0 },
        { f (0, "type"), is (FilterType::low24) }, { f (0, "cutoff"), 440 }, { f (0, "reso"), 8 }, { f (0, "keys"), 30 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low12) }, { f (1, "cutoff"), 2600 }, { f (1, "reso"), 5 }, { f (1, "keys"), 25 },
        { e (0, "a"), 1 }, { e (0, "d"), 9000 }, { e (0, "s"), 40 }, { e (0, "r"), 1500 }, { e (0, "rc"), -30 }, { e (1, "a"), 0 }, { e (1, "d"), 900 }, { e (1, "s"), 0 }, { e (1, "r"), 500 },
        { l (0, "mode"), is (LfoMode::envelope) }, { l (0, "div"), div ("1 bar") }, { l (1, "shape"), is (LfoShape::drift) }, { l (1, "div"), div ("1/2") },
        { ids::macro (0), 60 }, { ids::macro (1), 30 }, { ids::macro (2), 45 }, { ids::macro (3), 30 }, { ids::macro (4), 25 }, { ids::macro (5), 45 },
        { ids::fx (Fx::comp, "on"), 1 }, { ids::fx (Fx::comp, "amount"), 45 }, { ids::fx (Fx::comp, "attack"), 0.4f }, { ids::fx (Fx::comp, "release"), 150 },
        { ids::fx (Fx::delay, "on"), 1 }, { ids::fx (Fx::delay, "div"), div ("1/4") }, { ids::fx (Fx::delay, "feedback"), 40 }, { ids::fx (Fx::delay, "tone"), -40 }, { ids::fx (Fx::delay, "width"), 100 }, { ids::fx (Fx::delay, "mix"), 0 },
        { ids::fx (Fx::reverb, "on"), 1 }, { ids::fx (Fx::reverb, "type"), 7 }, { ids::fx (Fx::reverb, "decay"), 5 }, { ids::fx (Fx::reverb, "size"), 75 }, { ids::fx (Fx::reverb, "tone"), -25 }, { ids::fx (Fx::reverb, "mix"), 0 },
        { ids::voice ("voices"), 12 }, { ids::voice ("drift"), 20 }, { ids::voice ("vel"), 60 }, { ids::outGain, 2.6f } }),
        [] (State& state)
        {
            content (state, 0, "Struck Wire", nullptr, nullptr);
            content (state, 1, nullptr, "Hall Voices", nullptr);
            content (state, 2, nullptr, "Night Breath", nullptr);
            shape (state, 0, { { 0, 0, 0.2f }, { 0.28f, 1, -0.3f }, { 1, 0.3f, 0 } });
            shape (state, 2, { { 0, 1, 0 }, { 1, 1, 0 } });        // always up: holds the voices down, Bloom and Breath let go of them
            Patch::writeFxOrder (state, { (int) Fx::drive, (int) Fx::comp, (int) Fx::eq, (int) Fx::chorus, (int) Fx::phaser, (int) Fx::delay, (int) Fx::reverb, (int) Fx::width });
            macros (state, { "Bloom", "Breath", "Pick", "Dark", "Echo", "Space" });
            route (state, srcEnv + 1, s (0, "level"), 78);
            route (state, srcEnv + 1, f (0, "cutoff"), 22);
            route (state, srcEnv + 1, s (0, "pos"), -30);
            route (state, srcLfo + 0, s (1, "level"), 78);
            route (state, srcLfo + 0, s (2, "level"), 62);
            route (state, srcLfo + 2, s (1, "level"), -32);
            route (state, srcLfo + 2, s (2, "level"), -32);
            route (state, srcLfo + 0, f (1, "cutoff"), 8);
            route (state, srcLfo + 1, s (1, "pos"), 20, true);
            route (state, srcMacro + 0, s (1, "level"), 32);
            route (state, srcMacro + 1, s (2, "level"), 32);
            route (state, srcMacro + 2, s (0, "pos"), -40);
            route (state, srcMacro + 2, f (0, "cutoff"), 22);
            route (state, srcMacro + 3, f (0, "cutoff"), -22);
            route (state, srcMacro + 3, f (1, "cutoff"), -28);
            route (state, srcMacro + 4, ids::fx (Fx::delay, "mix"), 45);
            route (state, srcMacro + 5, ids::fx (Fx::reverb, "mix"), 66);
            route (state, srcVelocity, f (0, "cutoff"), 18);
            route (state, srcVelocity, s (0, "pos"), -12);
            route (state, srcWheel, s (1, "level"), 14);
            handVibrato (state, { s (0, "w2"), s (1, "w2") }, 26);
        });
}

} // namespace stsynth::presets
