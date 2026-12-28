#include "Kit.h"

/*  Places rather than tones. Recordings without pitch loop from a random spot, so that the notes of a chord do not play the same
    piece of them at once. */

namespace stsynth::presets
{

static juce::String x (Fx effect, const char* p) { return ids::fx (effect, p); }

/** An LFO that runs with the song and is the same for all voices. */
static void roam (List& list, int lfo, LfoShape shape, const char* division, float stereo = 0.0f)
{
    for (auto& p : List { { l (lfo, "shape"), is (shape) }, { l (lfo, "div"), div (division) }, { l (lfo, "mode"), is (LfoMode::free) }, { l (lfo, "voice"), 0 }, { l (lfo, "stereo"), stereo } }) list.push_back (p);
}
static List with (List list, std::initializer_list<std::tuple<int, LfoShape, const char*, float>> lfos)
{
    for (auto& [lfo, shape, division, stereo] : lfos) roam (list, lfo, shape, division, stereo);
    return list;
}

void addTextures (st::PresetManager& manager)
{
    // dust, wind and dusk; nobody knows which comes next
    manager.addFactoryPreset ("Turning Wind", "Textures", with ({
        { s (0, "type"), is (SourceType::granular) }, { s (0, "pos"), 45 }, { s (0, "size"), 150 }, { s (0, "spray"), 42 }, { s (0, "grains"), 9 }, { s (0, "detune"), 12 }, { s (0, "level"), 74 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::spectral) }, { s (1, "pos"), 45 }, { s (1, "unison"), 2 }, { s (1, "detune"), 18 }, { s (1, "level"), 66 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::sample) }, { s (2, "route"), is (Route::direct) }, { s (2, "keys"), 0 }, { s (2, "loop"), is (Loop::pingPong) }, { s (2, "pos"), 20 }, { s (2, "lstart"), 15 }, { s (2, "lend"), 88 }, { s (2, "level"), 0 },
        { s (3, "on"), 1 }, { s (3, "type"), is (SourceType::spectral) }, { s (3, "route"), is (Route::filter2) }, { s (3, "pos"), 30 }, { s (3, "w1t"), is (Warp::smear) }, { s (3, "w1"), 35 }, { s (3, "level"), 66 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 260 }, { f (0, "reso"), 12 }, { f (0, "keys"), 30 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::high12) }, { f (1, "cutoff"), 260 }, { f (1, "reso"), 8 },
        { e (0, "a"), 300 }, { e (0, "d"), 3000 }, { e (0, "s"), 88 }, { e (0, "r"), 2600 },
        { ids::blend ("on"), 1 }, { ids::blend ("path"), is (PathType::wander) }, { ids::blend ("div"), div ("2 bars") }, { ids::blend ("offset"), 18 }, { ids::blend ("focus"), 42 }, { ids::blend ("cx"), 0.56f }, { ids::blend ("cy"), 0.5f },
        { x (Fx::eq, "on"), 1 }, { x (Fx::eq, "highgain"), -5 }, { x (Fx::eq, "highfreq"), 5000 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), 7 }, { x (Fx::reverb, "decay"), 6.0f }, { x (Fx::reverb, "size"), 85 }, { x (Fx::reverb, "mix"), 0 },
        { ids::macro (0), 55 }, { ids::macro (1), 45 }, { ids::macro (2), 45 }, { ids::macro (3), 40 }, { ids::macro (4), 45 },
        { ids::voice ("voices"), 8 }, { ids::voice ("drift"), 25 }, { ids::voice ("spread"), 40 }, { ids::voice ("vel"), 45 }, { ids::voice ("quality"), 0 }, { x (Fx::width, "on"), 1 }, { x (Fx::width, "width"), 100 }, { x (Fx::width, "mono"), 140 }, { ids::outGain, -2.5f } },
        { { 0, LfoShape::drift, "4 bars", 40.0f }, { 1, LfoShape::sine, "8 bars", 0.0f } }),
        [] (State& state)
        {
            content (state, 0, nullptr, nullptr, "Dust");
            content (state, 1, nullptr, "Solar Wind", nullptr);
            content (state, 2, nullptr, nullptr, "Field At Dusk");
            content (state, 3, nullptr, "Night Breath", nullptr);
            macros (state, { "Open", "Storm", "Grain", "Air", "Space" });
            route (state, srcLfo + 0, s (0, "pos"), 30, true);
            route (state, srcLfo + 0, f (0, "cutoff"), 12, true);
            route (state, srcLfo + 1, s (1, "pos"), 40, true);
            route (state, srcLfo + 1, s (3, "pos"), 30, true);
            route (state, srcRandom, s (2, "pos"), 60);
            route (state, srcVelocity, f (0, "cutoff"), 10);
            route (state, srcMacro + 0, f (0, "cutoff"), 50);
            route (state, srcMacro + 1, s (2, "level"), 100);
            route (state, srcMacro + 1, s (1, "level"), -24);
            route (state, srcMacro + 1, s (3, "level"), -20);
            route (state, srcMacro + 2, s (0, "size"), -55);
            route (state, srcMacro + 2, s (0, "spray"), 50);
            route (state, srcMacro + 3, x (Fx::eq, "highgain"), 45);
            route (state, srcMacro + 4, x (Fx::reverb, "mix"), 70);
            route (state, srcWheel, ids::blend ("focus"), 35);
            route (state, srcWheel, f (0, "cutoff"), 15);
        });

    // a lake at night, from below: everything heavy, now and then the plate groans
    manager.addFactoryPreset ("Lake Floor", "Textures", with ({
        { s (0, "type"), is (SourceType::granular) }, { s (0, "root"), 36 }, { s (0, "oct"), -1 }, { s (0, "pos"), 40 }, { s (0, "size"), 280 }, { s (0, "spray"), 35 }, { s (0, "grains"), 8 }, { s (0, "detune"), 14 }, { s (0, "level"), 88 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::spectral) }, { s (1, "pos"), 40 }, { s (1, "unison"), 3 }, { s (1, "detune"), 16 }, { s (1, "level"), 82 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::spectral) }, { s (2, "route"), is (Route::filter2) }, { s (2, "pos"), 60 }, { s (2, "w1t"), is (Warp::shift) }, { s (2, "w1"), 10 }, { s (2, "level"), 0 },
        { s (3, "on"), 1 }, { s (3, "type"), is (SourceType::wavetable) }, { s (3, "oct"), -1 }, { s (3, "pos"), 30 }, { s (3, "unison"), 2 }, { s (3, "detune"), 14 }, { s (3, "level"), 84 },
        { f (0, "type"), is (FilterType::low24) }, { f (0, "cutoff"), 80 }, { f (0, "reso"), 28 }, { f (0, "drive"), 25 }, { f (0, "keys"), 25 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::band12) }, { f (1, "cutoff"), 900 }, { f (1, "reso"), 20 },
        { e (0, "a"), 800 }, { e (0, "d"), 4000 }, { e (0, "s"), 90 }, { e (0, "r"), 3000 },
        { ids::blend ("on"), 1 }, { ids::blend ("path"), is (PathType::circle) }, { ids::blend ("div"), div ("4 bars") }, { ids::blend ("offset"), 8 }, { ids::blend ("focus"), 40 }, { ids::blend ("wander"), 25 },
        { x (Fx::drive, "on"), 1 }, { x (Fx::drive, "type"), is (DriveType::tape) }, { x (Fx::drive, "amount"), 8 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), 4 }, { x (Fx::reverb, "decay"), 7.0f }, { x (Fx::reverb, "size"), 90 }, { x (Fx::reverb, "tone"), -45 }, { x (Fx::reverb, "mix"), 0 },
        { x (Fx::width, "on"), 1 }, { x (Fx::width, "width"), 110 }, { x (Fx::width, "mono"), 140 },
        { ids::macro (0), 42 }, { ids::macro (1), 50 }, { ids::macro (2), 25 }, { ids::macro (3), 30 }, { ids::macro (4), 45 },
        { ids::voice ("voices"), 8 }, { ids::voice ("drift"), 30 }, { ids::voice ("vel"), 40 }, { ids::voice ("quality"), 0 }, { ids::outGain, -6.9f } },
        { { 0, LfoShape::drift, "2 bars", 25.0f }, { 1, LfoShape::sine, "8 bars", 0.0f } }),
        [] (State& state)
        {
            content (state, 0, nullptr, nullptr, "Deep Current");
            content (state, 1, nullptr, "Low Tide", nullptr);
            content (state, 2, nullptr, "Iron Sheet", nullptr);
            content (state, 3, "Night Saws", nullptr, nullptr);
            path (state, { { 0.5f, 0.12f }, { 0.88f, 0.5f }, { 0.5f, 0.88f }, { 0.12f, 0.5f } });
            macros (state, { "Open", "Groan", "Unrest", "Grit", "Space" });
            route (state, srcLfo + 0, f (0, "cutoff"), 10, true);
            route (state, srcLfo + 0, s (2, "w1"), 12, true);
            route (state, srcLfo + 0, f (1, "cutoff"), 14, true);
            route (state, srcLfo + 1, s (0, "pos"), 28, true);
            route (state, srcLfo + 1, s (1, "pos"), 35, true);
            route (state, srcVelocity, f (0, "cutoff"), 8);
            route (state, srcMacro + 0, f (0, "cutoff"), 50);
            route (state, srcMacro + 1, s (2, "level"), 90);
            route (state, srcMacro + 2, s (0, "detune"), 50);
            route (state, srcMacro + 2, s (1, "detune"), 45);
            route (state, srcMacro + 2, s (3, "detune"), 45);
            route (state, srcMacro + 2, s (3, "pos"), 55);
            route (state, srcMacro + 3, x (Fx::drive, "amount"), 70);
            route (state, srcMacro + 4, x (Fx::reverb, "mix"), 65);
            route (state, srcWheel, f (0, "cutoff"), 22);
        });

    // somebody turns the dial of an old set while it rains on the window
    manager.addFactoryPreset ("Window Radio", "Textures", with ({
        { s (0, "type"), is (SourceType::sample) }, { s (0, "route"), is (Route::direct) }, { s (0, "keys"), 0 }, { s (0, "loop"), is (Loop::forward) }, { s (0, "pos"), 5 }, { s (0, "lstart"), 8 }, { s (0, "lend"), 88 }, { s (0, "level"), 10 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::granular) }, { s (1, "pos"), 50 }, { s (1, "size"), 90 }, { s (1, "spray"), 55 }, { s (1, "grains"), 8 }, { s (1, "level"), 80 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::sample) }, { s (2, "route"), is (Route::filter2) }, { s (2, "keys"), 0 }, { s (2, "loop"), is (Loop::forward) }, { s (2, "pos"), 5 }, { s (2, "lstart"), 6 }, { s (2, "lend"), 94 }, { s (2, "level"), 15 },
        { s (3, "on"), 1 }, { s (3, "type"), is (SourceType::spectral) }, { s (3, "route"), is (Route::filter2) }, { s (3, "pos"), 40 }, { s (3, "w1t"), is (Warp::shift) }, { s (3, "w1"), 22 }, { s (3, "w2t"), is (Warp::ringSub) }, { s (3, "w2"), 35 }, { s (3, "level"), 40 },
        { ids::sub ("oct"), 0 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 2600 }, { f (0, "reso"), 10 }, { f (0, "keys"), 20 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::band24) }, { f (1, "cutoff"), 280 }, { f (1, "reso"), 42 },
        { e (0, "a"), 500 }, { e (0, "d"), 3000 }, { e (0, "s"), 92 }, { e (0, "r"), 1600 },
        { ids::blend ("on"), 1 }, { ids::blend ("path"), is (PathType::drawn) }, { ids::blend ("div"), div ("4 bars") }, { ids::blend ("offset"), 10 }, { ids::blend ("smooth"), 25 }, { ids::blend ("focus"), 50 },
        { x (Fx::delay, "on"), 1 }, { x (Fx::delay, "div"), div ("1/8 D") }, { x (Fx::delay, "feedback"), 45 }, { x (Fx::delay, "tone"), 20 }, { x (Fx::delay, "mix"), 0 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), 1 }, { x (Fx::reverb, "decay"), 2.4f }, { x (Fx::reverb, "mix"), 0 },
        { ids::macro (0), 40 }, { ids::macro (1), 55 }, { ids::macro (2), 45 }, { ids::macro (3), 50 }, { ids::macro (4), 25 }, { ids::macro (5), 35 },
        { ids::voice ("voices"), 8 }, { ids::voice ("drift"), 20 }, { ids::voice ("spread"), 45 }, { ids::voice ("vel"), 40 }, { ids::voice ("quality"), 0 }, { ids::outGain, -7.8f } },
        { { 0, LfoShape::steps, "2 bars", 0.0f }, { 1, LfoShape::drift, "2 bars", 0.0f } }),
        [] (State& state)
        {
            for (int k : { 0, 1 }) content (state, k, nullptr, nullptr, "Rain Glass");
            content (state, 2, nullptr, nullptr, "Vinyl Haze");
            content (state, 3, nullptr, "Whisper Room", nullptr);
            path (state, { { 0.2f, 0.28f }, { 0.55f, 0.2f }, { 0.78f, 0.45f }, { 0.7f, 0.8f }, { 0.4f, 0.7f }, { 0.22f, 0.75f } });
            macros (state, { "Tune", "Rain", "Static", "Ghost", "Echo", "Space" });
            route (state, srcLfo + 0, f (1, "cutoff"), 18, true);
            route (state, srcLfo + 1, s (3, "pos"), 45, true);
            route (state, srcLfo + 1, s (3, "w1"), 14, true);
            for (int k : { 0, 2 }) route (state, srcRandom, s (k, "pos"), 65);
            route (state, srcMacro + 0, f (1, "cutoff"), 55);
            route (state, srcMacro + 1, s (0, "level"), 88);
            route (state, srcMacro + 2, s (2, "level"), 85);
            route (state, srcMacro + 3, s (3, "level"), 60);
            route (state, srcMacro + 4, x (Fx::delay, "mix"), 50);
            route (state, srcMacro + 5, x (Fx::reverb, "mix"), 60);
            route (state, srcVelocity, s (1, "level"), 15);
            route (state, srcWheel, f (1, "cutoff"), 30);
            route (state, srcMacro + 1, s (1, "level"), 12);
        });

    // light on old ice: glass that is bowed, stretched until it is no harmony any more
    manager.addFactoryPreset ("Glacier Song", "Textures", with ({
        { s (0, "type"), is (SourceType::spectral) }, { s (0, "oct"), 1 }, { s (0, "pos"), 30 }, { s (0, "unison"), 3 }, { s (0, "detune"), 16 }, { s (0, "w1t"), is (Warp::stretch) }, { s (0, "w1"), 0 }, { s (0, "level"), 80 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::spectral) }, { s (1, "oct"), 1 }, { s (1, "pos"), 40 }, { s (1, "unison"), 2 }, { s (1, "detune"), 12 }, { s (1, "w1t"), is (Warp::stretch) }, { s (1, "w1"), 0 }, { s (1, "level"), 72 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::granular) }, { s (2, "oct"), 1 }, { s (2, "pos"), 55 }, { s (2, "size"), 210 }, { s (2, "spray"), 40 }, { s (2, "grains"), 7 }, { s (2, "level"), 78 },
        { s (3, "on"), 1 }, { s (3, "type"), is (SourceType::granular) }, { s (3, "route"), is (Route::filter2) }, { s (3, "oct"), 2 }, { s (3, "pos"), 40 }, { s (3, "size"), 45 }, { s (3, "spray"), 85 }, { s (3, "grains"), 3 }, { s (3, "level"), 0 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 700 }, { f (0, "reso"), 8 }, { f (0, "keys"), 40 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::high12) }, { f (1, "cutoff"), 1800 }, { f (1, "reso"), 10 },
        { e (0, "a"), 650 }, { e (0, "d"), 3000 }, { e (0, "s"), 85 }, { e (0, "r"), 3600 },
        { ids::blend ("on"), 1 }, { ids::blend ("path"), is (PathType::eight) }, { ids::blend ("div"), div ("4 bars") }, { ids::blend ("offset"), 18 }, { ids::blend ("focus"), 48 },
        { x (Fx::chorus, "on"), 1 }, { x (Fx::chorus, "rate"), 0.15f }, { x (Fx::chorus, "delay"), 16 }, { x (Fx::chorus, "mix"), 25 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), 4 }, { x (Fx::reverb, "decay"), 8.0f }, { x (Fx::reverb, "size"), 95 }, { x (Fx::reverb, "tone"), 25 }, { x (Fx::reverb, "mix"), 0 },
        { ids::macro (0), 50 }, { ids::macro (1), 25 }, { ids::macro (2), 45 }, { ids::macro (3), 50 },
        { ids::voice ("voices"), 8 }, { ids::voice ("drift"), 18 }, { ids::voice ("spread"), 45 }, { ids::voice ("vel"), 45 }, { ids::voice ("quality"), 0 }, { ids::outGain, -6.8f } },
        { { 0, LfoShape::drift, "2 bars", 50.0f }, { 1, LfoShape::sine, "4 bars", 0.0f } }),
        [] (State& state)
        {
            content (state, 0, nullptr, "Bowed Glass", nullptr);
            content (state, 1, nullptr, "Prism", nullptr);
            content (state, 2, nullptr, nullptr, "Singing Bowl");
            content (state, 3, nullptr, nullptr, "Rain Glass");
            path (state, { { 0.5f, 0.14f }, { 0.86f, 0.5f }, { 0.5f, 0.86f }, { 0.14f, 0.5f } });
            macros (state, { "Open", "Frost", "Crystals", "Space" });
            route (state, srcLfo + 0, s (0, "pos"), 35, true);
            route (state, srcLfo + 0, f (0, "cutoff"), 8, true);
            route (state, srcLfo + 1, s (1, "pos"), 35, true);
            route (state, srcVelocity, f (0, "cutoff"), 10);
            route (state, srcMacro + 0, f (0, "cutoff"), 48);
            route (state, srcMacro + 1, s (0, "w1"), 60);
            route (state, srcMacro + 1, s (1, "w1"), 45);
            route (state, srcMacro + 1, s (0, "pos"), 35);
            route (state, srcMacro + 2, s (3, "level"), 100);
            route (state, srcMacro + 3, x (Fx::reverb, "mix"), 70);
            route (state, srcWheel, s (0, "w1"), 40);
            route (state, srcWheel, f (0, "cutoff"), 15);
        });

    // two bars upwards: air, a climbing row of harmonics, saws that flutter faster and faster
    manager.addFactoryPreset ("Steep Ascent", "Textures", List {
        { s (0, "type"), is (SourceType::granular) }, { s (0, "keys"), 0 }, { s (0, "pos"), 5 }, { s (0, "size"), 120 }, { s (0, "spray"), 14 }, { s (0, "grains"), 8 }, { s (0, "level"), 25 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "pos"), 4 }, { s (1, "unison"), 4 }, { s (1, "detune"), 22 }, { s (1, "level"), 74 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::wavetable) }, { s (2, "pos"), 70 }, { s (2, "unison"), 5 }, { s (2, "detune"), 20 }, { s (2, "level"), 25 },
        { f (0, "type"), is (FilterType::low24) }, { f (0, "cutoff"), 170 }, { f (0, "reso"), 22 }, { f (0, "keys"), 20 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low24) }, { f (1, "cutoff"), 60 }, { f (1, "reso"), 0 }, { f (1, "mix"), 0 }, { f (1, "from"), 1 },
        { e (0, "a"), 500 }, { e (0, "ac"), 0 }, { e (0, "d"), 2000 }, { e (0, "s"), 100 }, { e (0, "r"), 900 },
        { l (0, "div"), div ("2 bars") }, { l (0, "mode"), is (LfoMode::envelope) }, { l (0, "voice"), 1 },
        { l (1, "shape"), is (LfoShape::sine) }, { l (1, "sync"), 0 }, { l (1, "rate"), 2.0f }, { l (1, "voice"), 0 },
        { x (Fx::drive, "on"), 1 }, { x (Fx::drive, "type"), is (DriveType::soft) }, { x (Fx::drive, "amount"), 0 },
        { x (Fx::phaser, "on"), 1 }, { x (Fx::phaser, "rate"), 0.12f }, { x (Fx::phaser, "depth"), 80 }, { x (Fx::phaser, "feedback"), 45 }, { x (Fx::phaser, "mix"), 30 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), 3 }, { x (Fx::reverb, "decay"), 3.6f }, { x (Fx::reverb, "size"), 85 }, { x (Fx::reverb, "mix"), 0 },
        { x (Fx::width, "on"), 1 }, { x (Fx::width, "width"), 115 }, { x (Fx::width, "mono"), 150 },
        { ids::macro (0), 45 }, { ids::macro (1), 50 }, { ids::macro (2), 50 }, { ids::macro (3), 45 }, { ids::macro (4), 25 }, { ids::macro (5), 45 },
        { ids::voice ("voices"), 8 }, { ids::voice ("drift"), 15 }, { ids::voice ("vel"), 35 }, { ids::voice ("quality"), 0 }, { ids::voice ("bend"), 12 }, { ids::outGain, -8.5f } },
        [] (State& state)
        {
            content (state, 0, nullptr, nullptr, "Rising Air");
            content (state, 1, "Harmonic Climb", nullptr, nullptr);
            content (state, 2, "Night Saws", nullptr, nullptr);
            shape (state, 0, { { 0, 0, 0.15f }, { 1, 1, 0 } });
            macros (state, { "Open", "Wind", "Saws", "Flutter", "Grit", "Space" });
            route (state, srcLfo + 0, s (0, "pos"), 72);
            route (state, srcLfo + 0, s (1, "pos"), 85);
            for (int k : { 1, 2 }) route (state, srcLfo + 0, s (k, "coarse"), 12.5f);
            route (state, srcLfo + 0, f (0, "cutoff"), 32);
            route (state, srcLfo + 0, l (1, "rate"), 26);
            route (state, srcLfo + 0, x (Fx::reverb, "size"), 10);
            route (state, srcLfo + 1, f (1, "cutoff"), 96);
            route (state, srcVelocity, f (0, "cutoff"), 8);
            route (state, srcMacro + 0, f (0, "cutoff"), 32);
            route (state, srcMacro + 1, s (0, "level"), 72);
            route (state, srcMacro + 2, s (2, "level"), 72);
            route (state, srcMacro + 3, f (1, "mix"), 95);
            route (state, srcMacro + 4, x (Fx::drive, "amount"), 70);
            route (state, srcMacro + 5, x (Fx::reverb, "mix"), 60);
            route (state, srcLfo + 0, ids::outGain, -8);
            for (int k : { 1, 2 }) route (state, srcWheel, s (k, "coarse"), 12.5f);
        });

    // a microphone left in the grass; behind the hill somebody plays
    manager.addFactoryPreset ("Field Station", "Textures", with ({
        { s (0, "type"), is (SourceType::sample) }, { s (0, "route"), is (Route::filter2) }, { s (0, "keys"), 0 }, { s (0, "loop"), is (Loop::pingPong) }, { s (0, "pos"), 4 }, { s (0, "lstart"), 10 }, { s (0, "lend"), 90 }, { s (0, "level"), 33 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::granular) }, { s (1, "pos"), 35 }, { s (1, "size"), 240 }, { s (1, "spray"), 30 }, { s (1, "grains"), 6 }, { s (1, "level"), 38 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::granular) }, { s (2, "pos"), 50 }, { s (2, "size"), 300 }, { s (2, "spray"), 30 }, { s (2, "grains"), 6 }, { s (2, "level"), 38 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 210 }, { f (0, "reso"), 5 }, { f (0, "keys"), 35 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low12) }, { f (1, "cutoff"), 900 }, { f (1, "reso"), 5 },
        { e (0, "a"), 700 }, { e (0, "d"), 3000 }, { e (0, "s"), 90 }, { e (0, "r"), 2200 },
        { ids::blend ("on"), 1 }, { ids::blend ("path"), is (PathType::drawn) }, { ids::blend ("div"), div ("4 bars") }, { ids::blend ("offset"), 14 }, { ids::blend ("focus"), 48 },
        { x (Fx::delay, "on"), 1 }, { x (Fx::delay, "div"), div ("1/4 D") }, { x (Fx::delay, "feedback"), 48 }, { x (Fx::delay, "tone"), -40 }, { x (Fx::delay, "mix"), 0 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), 6 }, { x (Fx::reverb, "decay"), 3.0f }, { x (Fx::reverb, "size"), 90 }, { x (Fx::reverb, "tone"), -15 }, { x (Fx::reverb, "mix"), 0 },
        { ids::macro (0), 55 }, { ids::macro (1), 75 }, { ids::macro (2), 55 }, { ids::macro (3), 50 }, { ids::macro (4), 30 }, { ids::macro (5), 45 },
        { ids::voice ("voices"), 8 }, { ids::voice ("drift"), 22 }, { ids::voice ("spread"), 50 }, { ids::voice ("vel"), 45 }, { ids::voice ("quality"), 0 }, { x (Fx::width, "on"), 1 }, { x (Fx::width, "width"), 100 }, { x (Fx::width, "mono"), 140 }, { ids::outGain, 1.5f } },
        { { 0, LfoShape::drift, "4 bars", 0.0f } }),
        [] (State& state)
        {
            content (state, 0, nullptr, nullptr, "Field At Dusk");
            content (state, 1, nullptr, nullptr, "Night Flute");
            content (state, 2, nullptr, nullptr, "Singing Bowl");
            path (state, { { 0.25f, 0.3f }, { 0.55f, 0.15f }, { 0.8f, 0.35f }, { 0.85f, 0.7f }, { 0.55f, 0.6f }, { 0.3f, 0.55f } });
            macros (state, { "Near", "Dusk", "Flute", "Bowl", "Echo", "Space" });
            route (state, srcLfo + 0, s (1, "pos"), 22, true);
            route (state, srcLfo + 0, s (2, "pos"), 30, true);
            route (state, srcRandom, s (0, "pos"), 60);
            route (state, srcVelocity, f (0, "cutoff"), 12);
            route (state, srcMacro + 0, f (0, "cutoff"), 40);
            route (state, srcMacro + 0, f (1, "cutoff"), 42);
            route (state, srcMacro + 1, s (0, "level"), 50);
            route (state, srcMacro + 2, s (1, "level"), 46);
            route (state, srcMacro + 3, s (2, "level"), 42);
            route (state, srcMacro + 4, x (Fx::delay, "mix"), 50);
            route (state, srcMacro + 5, x (Fx::reverb, "mix"), 70);
            route (state, srcWheel, f (0, "cutoff"), 22);
            route (state, srcWheel, f (1, "cutoff"), 30);
            route (state, srcWheel, s (1, "coarse"), 12.5);
        });

    // a choir that has breathed in and does not breathe out
    manager.addFactoryPreset ("Held Breath", "Textures", with ({
        { s (0, "type"), is (SourceType::granular) }, { s (0, "pos"), 42 }, { s (0, "size"), 200 }, { s (0, "spray"), 22 }, { s (0, "grains"), 10 }, { s (0, "detune"), 14 }, { s (0, "level"), 88 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::spectral) }, { s (1, "pos"), 30 }, { s (1, "w1t"), is (Warp::smear) }, { s (1, "w1"), 25 }, { s (1, "level"), 55 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::spectral) }, { s (2, "pos"), 25 }, { s (2, "unison"), 3 }, { s (2, "detune"), 20 }, { s (2, "level"), 78 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 1500 }, { f (0, "reso"), 5 }, { f (0, "keys"), 25 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::vowel) }, { f (1, "cutoff"), 40 }, { f (1, "reso"), 42 }, { f (1, "mix"), 0 }, { f (1, "from"), 1 },
        { e (0, "a"), 900 }, { e (0, "d"), 3000 }, { e (0, "s"), 92 }, { e (0, "r"), 1900 },
        { ids::blend ("on"), 1 }, { ids::blend ("mode"), is (BlendMode::morph) }, { ids::blend ("path"), is (PathType::drawn) }, { ids::blend ("div"), div ("2 bars") }, { ids::blend ("offset"), 10 }, { ids::blend ("smooth"), 80 }, { ids::blend ("focus"), 40 },
        { x (Fx::eq, "on"), 1 }, { x (Fx::eq, "lowgain"), -3 }, { x (Fx::eq, "lowfreq"), 170 }, { x (Fx::eq, "highgain"), -4 }, { x (Fx::eq, "highfreq"), 4500 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), 4 }, { x (Fx::reverb, "decay"), 4.5f }, { x (Fx::reverb, "size"), 80 }, { x (Fx::reverb, "mix"), 0 },
        { ids::macro (0), 35 }, { ids::macro (1), 55 }, { ids::macro (2), 45 }, { ids::macro (3), 45 }, { ids::macro (4), 45 },
        { ids::voice ("voices"), 8 }, { ids::voice ("drift"), 28 }, { ids::voice ("spread"), 40 }, { ids::voice ("vel"), 45 }, { ids::voice ("quality"), 0 }, { x (Fx::width, "on"), 1 }, { x (Fx::width, "width"), 100 }, { x (Fx::width, "mono"), 140 }, { ids::outGain, -5.5f } },
        { { 0, LfoShape::sine, "4 bars", 30.0f }, { 1, LfoShape::drift, "2 bars", 0.0f } }),
        [] (State& state)
        {
            content (state, 0, nullptr, nullptr, "Far Choir");
            content (state, 1, nullptr, "Whisper Room", nullptr);
            content (state, 2, nullptr, "Hall Voices", nullptr);
            path (state, { { 0.22f, 0.3f }, { 0.5f, 0.24f }, { 0.74f, 0.32f }, { 0.76f, 0.7f }, { 0.46f, 0.6f } });
            macros (state, { "Vowel", "Throat", "Breath", "Air", "Space" });
            route (state, srcLfo + 0, f (1, "cutoff"), 10, true);
            route (state, srcLfo + 0, s (0, "pos"), 16, true);
            route (state, srcLfo + 1, s (2, "pos"), 25, true);
            route (state, srcLfo + 1, s (1, "pos"), 35, true);
            route (state, srcVelocity, f (0, "cutoff"), 14);
            route (state, srcMacro + 0, f (1, "cutoff"), 85);
            route (state, srcMacro + 1, f (1, "mix"), 90);
            route (state, srcMacro + 2, s (1, "level"), 45);
            route (state, srcMacro + 3, x (Fx::eq, "highgain"), 45);
            route (state, srcMacro + 3, f (0, "cutoff"), 25);
            route (state, srcMacro + 4, x (Fx::reverb, "mix"), 65);
            route (state, srcWheel, f (1, "cutoff"), 45);
            route (state, srcWheel, f (1, "mix"), 45);
        });

    // hulls against a pier: rings and combs, nothing in tune with anything
    manager.addFactoryPreset ("Metal Tides", "Textures", with ({
        { s (0, "pos"), 35 }, { s (0, "w1t"), is (Warp::ringB) }, { s (0, "w1"), 0 }, { s (0, "unison"), 2 }, { s (0, "detune"), 25 }, { s (0, "level"), 78 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::spectral) }, { s (1, "pos"), 55 }, { s (1, "w1t"), is (Warp::shift) }, { s (1, "w1"), 22 }, { s (1, "w2t"), is (Warp::stretch) }, { s (1, "w2"), 30 }, { s (1, "level"), 80 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::granular) }, { s (2, "reverse"), 1 }, { s (2, "pos"), 25 }, { s (2, "size"), 320 }, { s (2, "spray"), 60 }, { s (2, "grains"), 5 }, { s (2, "detune"), 35 }, { s (2, "level"), 80 },
        { s (3, "on"), 1 }, { s (3, "type"), is (SourceType::wavetable) }, { s (3, "oct"), -1 }, { s (3, "pos"), 45 }, { s (3, "w1t"), is (Warp::fmA) }, { s (3, "w1"), 0 }, { s (3, "level"), 78 },
        { f (0, "type"), is (FilterType::combMinus) }, { f (0, "cutoff"), 180 }, { f (0, "reso"), 58 }, { f (0, "mix"), 0 }, { f (0, "keys"), 0 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low24) }, { f (1, "cutoff"), 240 }, { f (1, "reso"), 18 }, { f (1, "keys"), 20 }, { f (1, "from"), 1 },
        { e (0, "a"), 600 }, { e (0, "d"), 3500 }, { e (0, "s"), 80 }, { e (0, "r"), 2400 },
        { ids::blend ("on"), 1 }, { ids::blend ("mode"), is (BlendMode::vector) }, { ids::blend ("path"), is (PathType::circle) }, { ids::blend ("div"), div ("2 bars") }, { ids::blend ("offset"), 25 }, { ids::blend ("focus"), 40 }, { ids::blend ("wander"), 20 },
        { x (Fx::drive, "on"), 1 }, { x (Fx::drive, "type"), is (DriveType::diode) }, { x (Fx::drive, "amount"), 5 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), 3 }, { x (Fx::reverb, "decay"), 5.0f }, { x (Fx::reverb, "size"), 90 }, { x (Fx::reverb, "tone"), -10 }, { x (Fx::reverb, "mix"), 0 },
        { x (Fx::width, "on"), 1 }, { x (Fx::width, "width"), 110 }, { x (Fx::width, "mono"), 130 },
        { ids::macro (0), 55 }, { ids::macro (1), 35 }, { ids::macro (2), 55 }, { ids::macro (3), 30 }, { ids::macro (4), 40 },
        { ids::voice ("voices"), 8 }, { ids::voice ("drift"), 35 }, { ids::voice ("vel"), 45 }, { ids::outGain, -5.5f } },
        { { 0, LfoShape::drift, "2 bars", 45.0f }, { 1, LfoShape::triangle, "4 bars", 0.0f } }),
        [] (State& state)
        {
            content (state, 0, "Iron Bell", nullptr, nullptr);
            content (state, 1, nullptr, "Iron Sheet", nullptr);
            content (state, 2, nullptr, nullptr, "Temple Bells");
            content (state, 3, "Ring Sheet", nullptr, nullptr);
            path (state, { { 0.5f, 0.1f }, { 0.9f, 0.5f }, { 0.5f, 0.9f }, { 0.1f, 0.5f } });
            macros (state, { "Open", "Rust", "Comb", "Grit", "Space" });
            route (state, srcLfo + 0, f (0, "cutoff"), 14, true);
            route (state, srcLfo + 0, s (0, "pos"), 25, true);
            route (state, srcLfo + 1, s (1, "w1"), 14, true);
            route (state, srcLfo + 1, s (3, "pos"), 30, true);
            route (state, srcVelocity, f (1, "cutoff"), 10);
            route (state, srcMacro + 0, f (1, "cutoff"), 48);
            route (state, srcMacro + 1, s (0, "w1"), 90);
            route (state, srcMacro + 1, s (3, "w1"), 40);
            route (state, srcMacro + 2, f (0, "mix"), 90);
            route (state, srcMacro + 3, x (Fx::drive, "amount"), 65);
            route (state, srcMacro + 4, x (Fx::reverb, "mix"), 65);
            route (state, srcWheel, f (0, "cutoff"), 30);
        });

    // a screen between two channels; the picture tries to come through
    manager.addFactoryPreset ("Dead Channel", "Textures", with ({
        { s (0, "pos"), 60 }, { s (0, "unison"), 2 }, { s (0, "detune"), 30 }, { s (0, "w1t"), is (Warp::crush) }, { s (0, "w1"), 0 }, { s (0, "level"), 70 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "oct"), 1 }, { s (1, "pos"), 30 }, { s (1, "w1t"), is (Warp::crush) }, { s (1, "w1"), 0 }, { s (1, "level"), 60 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::granular) }, { s (2, "route"), is (Route::filter2) }, { s (2, "oct"), 1 }, { s (2, "pos"), 50 }, { s (2, "size"), 9 }, { s (2, "spray"), 100 }, { s (2, "grains"), 2 }, { s (2, "level"), 0 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 380 }, { f (0, "reso"), 24 }, { f (0, "keys"), 25 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::band12) }, { f (1, "cutoff"), 2200 }, { f (1, "reso"), 24 },
        { e (0, "a"), 350 }, { e (0, "d"), 2500 }, { e (0, "s"), 85 }, { e (0, "r"), 900 },
        { x (Fx::delay, "on"), 1 }, { x (Fx::delay, "div"), div ("1/16 D") }, { x (Fx::delay, "feedback"), 55 }, { x (Fx::delay, "tone"), 30 }, { x (Fx::delay, "width"), 100 }, { x (Fx::delay, "mix"), 0 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), 2 }, { x (Fx::reverb, "decay"), 2.6f }, { x (Fx::reverb, "tone"), 20 }, { x (Fx::reverb, "mix"), 0 },
        { x (Fx::width, "on"), 1 }, { x (Fx::width, "width"), 120 }, { x (Fx::width, "mono"), 150 },
        { ids::macro (0), 50 }, { ids::macro (1), 45 }, { ids::macro (2), 55 }, { ids::macro (3), 40 }, { ids::macro (4), 30 }, { ids::macro (5), 30 },
        { ids::voice ("voices"), 8 }, { ids::voice ("drift"), 20 }, { ids::voice ("spread"), 60 }, { ids::voice ("vel"), 45 }, { ids::outGain, -12 } },
        { { 0, LfoShape::steps, "1/2", 60.0f }, { 1, LfoShape::drift, "1 bar", 0.0f }, { 2, LfoShape::steps, "1 bar", 0.0f }, { 3, LfoShape::drift, "4 bars", 0.0f } }),
        [] (State& state)
        {
            content (state, 0, "Sand Grain", nullptr, nullptr);
            content (state, 1, "Bit Ladder", nullptr, nullptr);
            content (state, 2, nullptr, nullptr, "Vinyl Haze");
            macros (state, { "Open", "Bits", "Swarm", "Flicker", "Echo", "Space" });
            route (state, srcLfo + 0, f (0, "cutoff"), 14, true);
            route (state, srcLfo + 0, f (1, "cutoff"), 14, true);
            route (state, srcLfo + 0, s (0, "level"), 22, true);
            route (state, srcLfo + 1, s (0, "pos"), 35, true);
            route (state, srcLfo + 1, s (1, "pos"), 30, true);
            route (state, srcLfo + 2, s (1, "pan"), 40, true);
            route (state, srcLfo + 3, f (0, "cutoff"), 16, true);
            route (state, srcLfo + 3, s (2, "level"), 22, true);
            route (state, srcVelocity, f (0, "cutoff"), 10);
            route (state, srcMacro + 0, f (0, "cutoff"), 45);
            route (state, srcMacro + 1, s (0, "w1"), 85);
            route (state, srcMacro + 1, s (1, "w1"), 85);
            route (state, srcMacro + 2, s (2, "level"), 95);
            route (state, srcMacro + 3, f (0, "reso"), 60);
            route (state, srcMacro + 3, s (1, "level"), 30);
            route (state, srcMacro + 4, x (Fx::delay, "mix"), 50);
            route (state, srcMacro + 5, x (Fx::reverb, "mix"), 60);
            route (state, srcWheel, f (0, "cutoff"), 25);
        });

    // a reel found in a cellar: strings, a piano that runs backwards, the noise of the projector
    manager.addFactoryPreset ("Lost Reel", "Textures", with ({
        { s (0, "type"), is (SourceType::granular) }, { s (0, "pos"), 45 }, { s (0, "size"), 230 }, { s (0, "spray"), 25 }, { s (0, "grains"), 9 }, { s (0, "detune"), 22 }, { s (0, "level"), 84 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::granular) }, { s (1, "reverse"), 1 }, { s (1, "pos"), 22 }, { s (1, "size"), 420 }, { s (1, "spray"), 40 }, { s (1, "grains"), 4 }, { s (1, "level"), 60 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::sample) }, { s (2, "route"), is (Route::filter2) }, { s (2, "keys"), 0 }, { s (2, "loop"), is (Loop::forward) }, { s (2, "pos"), 4 }, { s (2, "lstart"), 6 }, { s (2, "lend"), 94 }, { s (2, "level"), 0 },
        { f (0, "type"), is (FilterType::low24) }, { f (0, "cutoff"), 220 }, { f (0, "reso"), 10 }, { f (0, "keys"), 25 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::band12) }, { f (1, "cutoff"), 1500 }, { f (1, "reso"), 5 },
        { e (0, "a"), 420 }, { e (0, "d"), 3000 }, { e (0, "s"), 88 }, { e (0, "r"), 1500 },
        { l (1, "sync"), 0 }, { l (1, "rate"), 0.5f }, { l (2, "sync"), 0 }, { l (2, "rate"), 3.0f },
        { ids::blend ("on"), 1 }, { ids::blend ("path"), is (PathType::drawn) }, { ids::blend ("div"), div ("4 bars") }, { ids::blend ("offset"), 8 }, { ids::blend ("focus"), 58 },
        { x (Fx::drive, "on"), 1 }, { x (Fx::drive, "type"), is (DriveType::tape) }, { x (Fx::drive, "amount"), 38 }, { x (Fx::drive, "tone"), -25 },
        { x (Fx::chorus, "on"), 1 }, { x (Fx::chorus, "rate"), 0.8f }, { x (Fx::chorus, "depth"), 65 }, { x (Fx::chorus, "mix"), 0 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), 0 }, { x (Fx::reverb, "decay"), 2.0f }, { x (Fx::reverb, "tone"), -30 }, { x (Fx::reverb, "mix"), 0 },
        { ids::macro (0), 50 }, { ids::macro (1), 50 }, { ids::macro (2), 45 }, { ids::macro (3), 35 }, { ids::macro (4), 35 },
        { ids::voice ("voices"), 8 }, { ids::voice ("drift"), 30 }, { ids::voice ("vel"), 45 }, { ids::voice ("quality"), 0 }, { x (Fx::width, "on"), 1 }, { x (Fx::width, "width"), 100 }, { x (Fx::width, "mono"), 140 }, { ids::outGain, -4.5f } },
        { { 0, LfoShape::drift, "4 bars", 0.0f }, { 1, LfoShape::drift, "1/2", 0.0f }, { 2, LfoShape::sine, "1/8", 0.0f } }),
        [] (State& state)
        {
            content (state, 0, nullptr, nullptr, "Tape Strings");
            content (state, 1, nullptr, nullptr, "Felt Room");
            content (state, 2, nullptr, nullptr, "Vinyl Haze");
            path (state, { { 0.24f, 0.3f }, { 0.7f, 0.26f }, { 0.72f, 0.5f }, { 0.5f, 0.62f } });
            macros (state, { "Open", "Projector", "Piano", "Wow", "Space" });
            for (int k : { 0, 1 }) { route (state, srcLfo + 1, s (k, "fine"), 11, true); route (state, srcLfo + 2, s (k, "fine"), 2, true); }
            route (state, srcLfo + 0, s (0, "pos"), 22, true);
            route (state, srcRandom, s (2, "pos"), 60);
            route (state, srcVelocity, f (0, "cutoff"), 10);
            route (state, srcMacro + 0, f (0, "cutoff"), 46);
            route (state, srcMacro + 1, s (2, "level"), 85);
            route (state, srcMacro + 2, s (1, "level"), 40);
            route (state, srcMacro + 3, l (1, "rate"), 30);
            route (state, srcMacro + 3, x (Fx::chorus, "mix"), 70);
            route (state, srcMacro + 4, x (Fx::reverb, "mix"), 60);
            route (state, srcWheel, x (Fx::chorus, "mix"), 40);
            route (state, srcWheel, f (0, "cutoff"), 15);
        });

    // struck bowls that circle the room; where a note stands on the keys decides where it begins its round
    manager.addFactoryPreset ("Circling Bowls", "Textures", with ({
        { s (0, "type"), is (SourceType::sample) }, { s (0, "loop"), is (Loop::pingPong) }, { s (0, "lstart"), 42 }, { s (0, "lend"), 88 }, { s (0, "level"), 84 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::granular) }, { s (1, "pos"), 14 }, { s (1, "size"), 260 }, { s (1, "spray"), 32 }, { s (1, "grains"), 7 }, { s (1, "level"), 40 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::spectral) }, { s (2, "oct"), 1 }, { s (2, "pos"), 45 }, { s (2, "level"), 40 },
        { s (3, "on"), 1 }, { s (3, "type"), is (SourceType::wavetable) }, { s (3, "pos"), 78 }, { s (3, "unison"), 2 }, { s (3, "detune"), 10 }, { s (3, "level"), 74 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 480 }, { f (0, "reso"), 5 }, { f (0, "keys"), 45 },
        { e (0, "a"), 25 }, { e (0, "d"), 6000 }, { e (0, "s"), 55 }, { e (0, "r"), 3200 },
        { ids::blend ("on"), 1 }, { ids::blend ("path"), is (PathType::circle) }, { ids::blend ("div"), div ("2 bars") }, { ids::blend ("offset"), 0 }, { ids::blend ("follow"), is (Follow::pitch) }, { ids::blend ("focus"), 8 },
        { x (Fx::chorus, "on"), 1 }, { x (Fx::chorus, "rate"), 0.12f }, { x (Fx::chorus, "delay"), 18 }, { x (Fx::chorus, "mix"), 20 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), 3 }, { x (Fx::reverb, "decay"), 5.5f }, { x (Fx::reverb, "size"), 85 }, { x (Fx::reverb, "mix"), 0 },
        { ids::macro (0), 50 }, { ids::macro (1), 45 }, { ids::macro (2), 45 }, { ids::macro (3), 25 }, { ids::macro (4), 40 }, { ids::macro (5), 40 },
        { ids::voice ("voices"), 10 }, { ids::voice ("drift"), 14 }, { ids::voice ("vel"), 60 }, { ids::voice ("quality"), 0 }, { x (Fx::width, "on"), 1 }, { x (Fx::width, "width"), 100 }, { x (Fx::width, "mono"), 140 }, { ids::outGain, -4 } },
        { { 0, LfoShape::sine, "2 bars", 100.0f }, { 1, LfoShape::drift, "4 bars", 0.0f } }),
        [] (State& state)
        {
            content (state, 0, nullptr, nullptr, "Singing Bowl");
            content (state, 1, nullptr, nullptr, "Temple Bells");
            content (state, 2, nullptr, "Octave Lights", nullptr);
            content (state, 3, "Tower Glass", nullptr, nullptr);
            path (state, { { 0.5f, 0.16f }, { 0.84f, 0.5f }, { 0.5f, 0.84f }, { 0.16f, 0.5f } });
            macros (state, { "Open", "Metal", "Shimmer", "Beat", "Orbit", "Space" });
            for (int k = 0; k < kNumSources; ++k) route (state, srcLfo + 0, s (k, "pan"), 22, true);
            route (state, srcLfo + 1, s (2, "pos"), 35, true);
            route (state, srcVelocity, f (0, "cutoff"), 14);
            route (state, srcMacro + 0, f (0, "cutoff"), 48);
            route (state, srcMacro + 1, s (1, "level"), 60);
            route (state, srcMacro + 2, s (2, "level"), 60);
            route (state, srcMacro + 3, s (3, "detune"), 55);
            route (state, srcMacro + 3, s (3, "level"), 24);
            route (state, srcMacro + 4, ids::blend ("focus"), 92);
            route (state, srcMacro + 5, x (Fx::reverb, "mix"), 65);
            route (state, srcWheel, s (2, "level"), 30);
        });

    // something very large starts up beyond the horizon and keeps its rhythm
    manager.addFactoryPreset ("Distant Engines", "Textures", with ({
        { s (0, "oct"), -1 }, { s (0, "pos"), 10 }, { s (0, "unison"), 2 }, { s (0, "detune"), 16 }, { s (0, "level"), 66 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::granular) }, { s (1, "root"), 36 }, { s (1, "oct"), -1 }, { s (1, "pos"), 55 }, { s (1, "size"), 180 }, { s (1, "spray"), 30 }, { s (1, "grains"), 7 }, { s (1, "level"), 84 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::spectral) }, { s (2, "pos"), 20 }, { s (2, "unison"), 3 }, { s (2, "detune"), 24 }, { s (2, "level"), 30 },
        { s (3, "on"), 1 }, { s (3, "type"), is (SourceType::spectral) }, { s (3, "pos"), 70 }, { s (3, "level"), 66 },
        { f (0, "type"), is (FilterType::ladder) }, { f (0, "cutoff"), 90 }, { f (0, "reso"), 22 }, { f (0, "drive"), 35 }, { f (0, "keys"), 25 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low24) }, { f (1, "cutoff"), 70 }, { f (1, "reso"), 0 }, { f (1, "mix"), 0 }, { f (1, "from"), 1 },
        { e (0, "a"), 380 }, { e (0, "d"), 4000 }, { e (0, "s"), 90 }, { e (0, "r"), 1500 },
        { e (1, "a"), 2600 }, { e (1, "d"), 3000 }, { e (1, "s"), 70 }, { e (1, "r"), 1500 },
        { ids::blend ("on"), 1 }, { ids::blend ("path"), is (PathType::eight) }, { ids::blend ("div"), div ("4 bars") }, { ids::blend ("offset"), 3 }, { ids::blend ("focus"), 52 },
        { x (Fx::drive, "on"), 1 }, { x (Fx::drive, "type"), is (DriveType::transformer) }, { x (Fx::drive, "amount"), 5 },
        { x (Fx::comp, "on"), 1 }, { x (Fx::comp, "amount"), 30 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), 3 }, { x (Fx::reverb, "decay"), 4.5f }, { x (Fx::reverb, "size"), 95 }, { x (Fx::reverb, "tone"), -35 }, { x (Fx::reverb, "mix"), 0 },
        { x (Fx::width, "on"), 1 }, { x (Fx::width, "width"), 115 }, { x (Fx::width, "mono"), 140 },
        { ids::macro (0), 52 }, { ids::macro (1), 80 }, { ids::macro (2), 35 }, { ids::macro (3), 50 }, { ids::macro (4), 35 }, { ids::macro (5), 40 },
        { ids::voice ("voices"), 8 }, { ids::voice ("drift"), 25 }, { ids::voice ("vel"), 45 }, { ids::outGain, 1 } },
        { { 0, LfoShape::drawn, "1/8", 0.0f }, { 1, LfoShape::drift, "4 bars", 0.0f } }),
        [] (State& state)
        {
            content (state, 0, "Low Growl", nullptr, nullptr);
            content (state, 1, nullptr, nullptr, "Deep Current");
            content (state, 2, nullptr, "Slow Brass", nullptr);
            content (state, 3, nullptr, "Iron Sheet", nullptr);
            shape (state, 0, { { 0, 0.1f, 0 }, { 0.05f, 1, -0.35f }, { 0.7f, 0.12f, 0 }, { 1, 0.1f, 0 } });
            path (state, { { 0.5f, 0.15f }, { 0.85f, 0.5f }, { 0.5f, 0.85f }, { 0.15f, 0.5f } });
            macros (state, { "Open", "Pulse", "Growl", "Brass", "Grit", "Space" });
            route (state, srcLfo + 0, f (1, "cutoff"), 80);
            route (state, srcLfo + 1, s (0, "pos"), 12, true);
            route (state, srcLfo + 1, s (1, "pos"), 30, true);
            route (state, srcEnv + 1, f (0, "cutoff"), 14);
            route (state, srcEnv + 1, s (2, "pos"), 50);
            route (state, srcVelocity, f (0, "cutoff"), 12);
            route (state, srcMacro + 0, f (0, "cutoff"), 45);
            route (state, srcMacro + 1, f (1, "mix"), 98);
            route (state, srcMacro + 2, s (0, "pos"), 75);
            route (state, srcMacro + 2, s (0, "level"), 30);
            route (state, srcMacro + 3, s (2, "level"), 70);
            route (state, srcMacro + 4, x (Fx::drive, "amount"), 65);
            route (state, srcMacro + 5, x (Fx::reverb, "mix"), 60);
            route (state, srcWheel, f (0, "cutoff"), 25);
        });
}

} // namespace stsynth::presets
