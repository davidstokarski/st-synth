#include "Kit.h"

namespace stsynth::presets
{

using ids::fx; using ids::macro; using ids::sub; using ids::voice;

namespace
{
enum Reverb { room, chamber, plate, hall, cathedral, spring, ambience, bloom };
}

void addPads (st::PresetManager& manager)
{
    // the warm one: two banks of saws and a ladder that opens slowly
    manager.addFactoryPreset ("Warm Harbour", "Pads", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "level"), 62 }, { s (0, "pos"), 78 }, { s (0, "unison"), 5 }, { s (0, "detune"), 28 }, { s (0, "blend"), 70 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "oct"), -1 }, { s (1, "level"), 46 }, { s (1, "pos"), 66 }, { s (1, "unison"), 2 }, { s (1, "detune"), 18 }, { s (1, "blend"), 40 },
        { f (0, "type"), is (FilterType::ladder) }, { f (0, "cutoff"), 310 }, { f (0, "reso"), 12 }, { f (0, "keys"), 40 }, { f (0, "drive"), 12 },
        { e (0, "a"), 320 }, { e (0, "s"), 100 }, { e (0, "r"), 1100 }, { e (1, "a"), 1300 }, { e (1, "d"), 2600 }, { e (1, "s"), 55 }, { e (1, "r"), 1200 },
        { l (0, "shape"), is (LfoShape::drift) }, { l (0, "sync"), 0 }, { l (0, "rate"), 0.25f }, { l (0, "stereo"), 50 },
        { fx (Fx::drive, "on"), 1 }, { fx (Fx::drive, "type"), is (DriveType::tape) }, { fx (Fx::drive, "amount"), 6 },
        { fx (Fx::chorus, "on"), 1 }, { fx (Fx::chorus, "rate"), 0.4f }, { fx (Fx::chorus, "depth"), 45 }, { fx (Fx::chorus, "delay"), 9 }, { fx (Fx::chorus, "mix"), 20 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), hall }, { fx (Fx::reverb, "decay"), 3 }, { fx (Fx::reverb, "tone"), -15 }, { fx (Fx::reverb, "mix"), 6 },
        { fx (Fx::eq, "on"), 1 }, { fx (Fx::eq, "lowgain"), -2 }, { fx (Fx::eq, "lowfreq"), 130 }, { fx (Fx::eq, "highfreq"), 2600 }, { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 100 }, { fx (Fx::width, "mono"), 150 },
        { macro (0), 45 }, { macro (1), 35 }, { macro (2), 20 }, { macro (3), 25 }, { macro (4), 25 }, { macro (5), 30 },
        { voice ("voices"), 8 }, { voice ("vel"), 45 }, { voice ("drift"), 30 }, { voice ("spread"), 30 }, { voice ("quality"), 0 }, { ids::outGain, -4.2f } },
        [] (State& state)
        {
            content (state, 0, "Velvet Saw", nullptr, nullptr);
            content (state, 1, "Basic Shapes", nullptr, nullptr);
            macros (state, { "Open", "Wide", "Swell", "Warmth", "Air", "Space" });
            route (state, srcEnv + 1, f (0, "cutoff"), 14);
            route (state, srcLfo + 0, f (0, "cutoff"), 4, true);
            route (state, srcVelocity, f (0, "cutoff"), 10);
            route (state, srcWheel, f (0, "cutoff"), 18);
            route (state, srcWheel, f (0, "reso"), 25);
            route (state, srcMacro + 0, f (0, "cutoff"), 38);
            route (state, srcMacro + 1, s (0, "detune"), 28);
            route (state, srcMacro + 1, fx (Fx::chorus, "mix"), 60);
            route (state, srcMacro + 2, e (0, "a"), 23);
            route (state, srcMacro + 2, e (1, "a"), 14);
            route (state, srcMacro + 3, fx (Fx::drive, "amount"), 55);
            route (state, srcMacro + 3, fx (Fx::eq, "lowgain"), 14);
            route (state, srcMacro + 4, fx (Fx::eq, "highgain"), 40);
            route (state, srcMacro + 5, fx (Fx::reverb, "mix"), 50);
        });

    // rubbed glass, with a thin prism an octave above that keeps changing colour
    manager.addFactoryPreset ("Slow Glass", "Pads", List {
        { s (0, "type"), is (SourceType::spectral) }, { s (0, "level"), 70 }, { s (0, "pos"), 25 }, { s (0, "unison"), 3 }, { s (0, "detune"), 20 }, { s (0, "w1t"), is (Warp::stretch) },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::spectral) }, { s (1, "oct"), 1 }, { s (1, "level"), 14 }, { s (1, "pos"), 50 }, { s (1, "unison"), 2 }, { s (1, "detune"), 14 }, { s (1, "blend"), 100 },
        { f (0, "type"), is (FilterType::high12) }, { f (0, "cutoff"), 260 }, { f (0, "keys"), 50 }, { f (0, "reso"), 0 },
        { e (0, "a"), 700 }, { e (0, "s"), 100 }, { e (0, "r"), 1800 },
        { l (0, "shape"), is (LfoShape::drift) }, { l (0, "sync"), 0 }, { l (0, "rate"), 0.3f }, { l (1, "shape"), is (LfoShape::sine) }, { l (1, "sync"), 0 }, { l (1, "rate"), 0.17f },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), hall }, { fx (Fx::reverb, "decay"), 5 }, { fx (Fx::reverb, "size"), 80 }, { fx (Fx::reverb, "tone"), 25 }, { fx (Fx::reverb, "mix"), 12 },
        { fx (Fx::eq, "on"), 1 }, { fx (Fx::eq, "highfreq"), 6500 }, { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 100 }, { fx (Fx::width, "mono"), 140 },
        { macro (0), 35 }, { macro (1), 40 }, { macro (2), 0 }, { macro (3), 30 }, { macro (4), 45 },
        { voice ("voices"), 8 }, { voice ("vel"), 45 }, { voice ("drift"), 15 }, { voice ("spread"), 35 }, { voice ("quality"), 0 }, { ids::outGain, -1 } },
        [] (State& state)
        {
            content (state, 0, nullptr, "Bowed Glass", nullptr);
            content (state, 1, nullptr, "Prism", nullptr);
            macros (state, { "Bow", "Prism", "Bend", "Air", "Space" });
            route (state, srcLfo + 0, s (0, "pos"), 14, true);
            route (state, srcLfo + 1, s (1, "pos"), 45, true);
            route (state, srcVelocity, s (0, "pos"), 12);
            route (state, srcMacro + 0, s (0, "pos"), 60);
            route (state, srcMacro + 0, ids::outGain, -4);
            route (state, srcMacro + 1, s (1, "level"), 50);
            route (state, srcMacro + 1, ids::outGain, -8);
            route (state, srcMacro + 2, s (0, "w1"), 42);
            route (state, srcMacro + 3, fx (Fx::eq, "highgain"), 34);
            route (state, srcMacro + 3, ids::outGain, -5);
            route (state, srcMacro + 4, fx (Fx::reverb, "mix"), 55);
            route (state, srcWheel, s (1, "level"), 24);
            route (state, srcWheel, ids::outGain, -4);
        });

    // voices far away: a singing spectrum, a recorded choir in grains, breath, and a throat that all of them share
    manager.addFactoryPreset ("Candle Choir", "Pads", List {
        { s (0, "type"), is (SourceType::spectral) }, { s (0, "level"), 62 }, { s (0, "pos"), 20 }, { s (0, "unison"), 4 }, { s (0, "detune"), 34 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::granular) }, { s (1, "level"), 58 }, { s (1, "pos"), 42 }, { s (1, "size"), 240 }, { s (1, "spray"), 30 }, { s (1, "grains"), 12 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::spectral) }, { s (2, "oct"), 1 }, { s (2, "level"), 0 }, { s (2, "pos"), 30 }, { s (2, "unison"), 2 }, { s (2, "detune"), 25 },
        { s (3, "on"), 1 }, { s (3, "type"), is (SourceType::spectral) }, { s (3, "level"), 0 }, { s (3, "pos"), 30 },
        { f (0, "type"), is (FilterType::vowel) }, { f (0, "cutoff"), 26 }, { f (0, "reso"), 35 }, { f (0, "mix"), 45 },
        { e (0, "a"), 480 }, { e (0, "s"), 100 }, { e (0, "r"), 1300 }, { l (0, "shape"), is (LfoShape::sine) }, { l (0, "sync"), 0 }, { l (0, "rate"), 5.1f }, { l (0, "delay"), 600 }, { l (0, "rise"), 1200 }, { l (1, "shape"), is (LfoShape::drift) }, { l (1, "sync"), 0 }, { l (1, "rate"), 0.2f },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), cathedral }, { fx (Fx::reverb, "decay"), 4.5f }, { fx (Fx::reverb, "size"), 80 }, { fx (Fx::reverb, "tone"), -5 }, { fx (Fx::reverb, "mix"), 10 },
        { fx (Fx::eq, "on"), 1 }, { fx (Fx::eq, "lowgain"), -3 }, { fx (Fx::eq, "lowfreq"), 180 }, { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 100 }, { fx (Fx::width, "mono"), 150 },
        { macro (0), 10 }, { macro (1), 25 }, { macro (2), 20 }, { macro (3), 20 }, { macro (4), 40 },
        { voice ("voices"), 8 }, { voice ("vel"), 45 }, { voice ("drift"), 35 }, { voice ("spread"), 30 }, { voice ("quality"), 0 }, { ids::outGain, -5 } },
        [] (State& state)
        {
            content (state, 0, nullptr, "Hall Voices", nullptr);
            content (state, 1, nullptr, nullptr, "Far Choir");
            content (state, 2, nullptr, "Glass Choir", nullptr);
            content (state, 3, nullptr, "Whisper Room", nullptr);
            macros (state, { "Vowel", "Breath", "Descant", "Swell", "Space" });
            route (state, srcLfo + 0, s (0, "fine"), 4, true);
            route (state, srcLfo + 0, s (2, "fine"), 5, true);
            route (state, srcLfo + 1, s (0, "pos"), 10, true);
            route (state, srcMacro + 0, f (0, "cutoff"), 84);
            route (state, srcMacro + 1, s (3, "level"), 62);
            route (state, srcMacro + 2, s (2, "level"), 70);
            route (state, srcMacro + 3, e (0, "a"), 20);
            route (state, srcMacro + 4, fx (Fx::reverb, "mix"), 55);
            route (state, srcWheel, f (0, "cutoff"), 40);
            route (state, srcWheel, f (0, "mix"), 35);
            route (state, srcVelocity, s (2, "level"), 10);
        });

    // deep and dark: the map carries the notes from a tide of low partials to a current underneath
    manager.addFactoryPreset ("Dark Estuary", "Pads", List {
        { s (0, "type"), is (SourceType::spectral) }, { s (0, "level"), 74 }, { s (0, "pos"), 20 }, { s (0, "unison"), 3 }, { s (0, "detune"), 22 }, { s (0, "blend"), 60 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::sample) }, { s (1, "root"), 36 }, { s (1, "pos"), 10 }, { s (1, "loop"), 2 }, { s (1, "lstart"), 15 }, { s (1, "lend"), 88 }, { s (1, "level"), 74 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::spectral) }, { s (2, "level"), 62 }, { s (2, "pos"), 60 }, { s (2, "w1t"), is (Warp::smear) }, { s (2, "w1"), 40 },
        { sub ("on"), 1 }, { sub ("level"), 0 }, { sub ("oct"), -1 }, { sub ("route"), is (Route::direct) },
        { f (0, "type"), is (FilterType::ladder) }, { f (0, "cutoff"), 150 }, { f (0, "reso"), 18 }, { f (0, "keys"), 45 }, { f (0, "drive"), 10 },
        { e (0, "a"), 650 }, { e (0, "s"), 100 }, { e (0, "r"), 1600 }, { l (0, "shape"), is (LfoShape::drift) }, { l (0, "sync"), 0 }, { l (0, "rate"), 0.18f }, { l (0, "stereo"), 40 },
        { ids::blend ("on"), 1 }, { ids::blend ("path"), is (PathType::eight) }, { ids::blend ("div"), div ("4 bars") }, { ids::blend ("offset"), 18 }, { ids::blend ("focus"), 50 },
        { fx (Fx::drive, "on"), 1 }, { fx (Fx::drive, "type"), is (DriveType::transformer) }, { fx (Fx::drive, "amount"), 4 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), hall }, { fx (Fx::reverb, "decay"), 5.5f }, { fx (Fx::reverb, "size"), 90 }, { fx (Fx::reverb, "tone"), -45 }, { fx (Fx::reverb, "mix"), 8 },
        { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 120 }, { fx (Fx::width, "mono"), 160 },
        { macro (0), 40 }, { macro (1), 25 }, { macro (2), 30 }, { macro (3), 25 }, { macro (4), 40 },
        { voice ("voices"), 8 }, { voice ("vel"), 40 }, { voice ("drift"), 25 }, { voice ("spread"), 25 }, { voice ("quality"), 0 }, { ids::outGain, -2 } },
        [] (State& state)
        {
            content (state, 0, nullptr, "Low Tide", nullptr);
            content (state, 1, nullptr, nullptr, "Deep Current");
            content (state, 2, nullptr, "Solar Wind", nullptr);
            macros (state, { "Surface", "Depth", "Undertow", "Murk", "Space" });
            route (state, srcLfo + 0, f (0, "cutoff"), 6, true);
            route (state, srcLfo + 0, s (0, "pos"), 18, true);
            route (state, srcVelocity, f (0, "cutoff"), 10);
            route (state, srcMacro + 0, f (0, "cutoff"), 48);
            route (state, srcMacro + 1, sub ("level"), 62);
            route (state, srcMacro + 1, ids::outGain, -5);
            route (state, srcMacro + 2, ids::blend ("wander"), 85);
            route (state, srcMacro + 2, f (0, "reso"), 45);
            route (state, srcMacro + 2, ids::outGain, -3);
            route (state, srcMacro + 3, fx (Fx::drive, "amount"), 65);
            route (state, srcMacro + 4, fx (Fx::reverb, "mix"), 55);
            route (state, srcWheel, f (0, "cutoff"), 25);
        });

    // four kinds of weather on the map, and a path that never crosses them in the same way for two notes of a chord
    manager.addFactoryPreset ("Weather Map", "Pads", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "level"), 74 }, { s (0, "pos"), 55 }, { s (0, "unison"), 4 }, { s (0, "detune"), 30 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::spectral) }, { s (1, "oct"), 1 }, { s (1, "level"), 72 }, { s (1, "pos"), 50 }, { s (1, "unison"), 2 }, { s (1, "detune"), 20 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::granular) }, { s (2, "level"), 76 }, { s (2, "pos"), 35 }, { s (2, "size"), 190 }, { s (2, "spray"), 35 }, { s (2, "grains"), 12 },
        { s (3, "on"), 1 }, { s (3, "type"), is (SourceType::spectral) }, { s (3, "level"), 68 }, { s (3, "pos"), 30 }, { s (3, "w1t"), is (Warp::comb) }, { s (3, "w1"), 45 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 900 }, { f (0, "keys"), 40 }, { f (0, "reso"), 8 },
        { e (0, "a"), 520 }, { e (0, "s"), 100 }, { e (0, "r"), 1500 }, { l (0, "shape"), is (LfoShape::sine) }, { l (0, "div"), div ("2 bars") }, { l (0, "mode"), 1 },
        { ids::blend ("on"), 1 }, { ids::blend ("path"), is (PathType::drawn) }, { ids::blend ("div"), div ("2 bars") }, { ids::blend ("offset"), 25 }, { ids::blend ("smooth"), 75 }, { ids::blend ("focus"), 45 },
        { fx (Fx::chorus, "on"), 1 }, { fx (Fx::chorus, "mix"), 22 }, { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), hall }, { fx (Fx::reverb, "decay"), 4 }, { fx (Fx::reverb, "size"), 75 }, { fx (Fx::reverb, "mix"), 8 },
        { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 100 }, { fx (Fx::width, "mono"), 150 },
        { macro (0), 50 }, { macro (1), 45 }, { macro (2), 20 }, { macro (3), 25 }, { macro (4), 35 },
        { voice ("voices"), 8 }, { voice ("vel"), 45 }, { voice ("drift"), 20 }, { voice ("quality"), 0 }, { ids::outGain, -7.5f } },
        [] (State& state)
        {
            content (state, 0, "Night Saws", nullptr, nullptr);
            content (state, 1, nullptr, "Glass Choir", nullptr);
            content (state, 2, nullptr, nullptr, "Tape Strings");
            content (state, 3, nullptr, "Solar Wind", nullptr);
            macros (state, { "Open", "Contrast", "Wander", "Storm", "Space" });
            path (state, { { 0.22f, 0.26f }, { 0.5f, 0.42f }, { 0.76f, 0.24f }, { 0.68f, 0.5f }, { 0.78f, 0.78f }, { 0.48f, 0.62f }, { 0.22f, 0.76f }, { 0.36f, 0.5f } });
            route (state, srcLfo + 0, s (0, "pos"), 14, true);
            route (state, srcLfo + 0, s (3, "pos"), 15, true);
            route (state, srcVelocity, f (0, "cutoff"), 12);
            route (state, srcMacro + 0, f (0, "cutoff"), 42);
            route (state, srcMacro + 1, ids::blend ("focus"), 50);
            route (state, srcMacro + 2, ids::blend ("wander"), 90);
            route (state, srcMacro + 3, f (0, "drive"), 55);
            route (state, srcMacro + 3, f (0, "reso"), 40);
            route (state, srcMacro + 4, fx (Fx::reverb, "mix"), 50);
            route (state, srcWheel, f (0, "cutoff"), 20);
        });

    // granular: strings, a bowl and rain, each as a cloud of grains; the path wanders between them
    manager.addFactoryPreset ("Salt Field", "Pads", List {
        { s (0, "type"), is (SourceType::granular) }, { s (0, "level"), 78 }, { s (0, "pos"), 40 }, { s (0, "size"), 130 }, { s (0, "spray"), 15 }, { s (0, "grains"), 16 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::granular) }, { s (1, "oct"), 1 }, { s (1, "level"), 74 }, { s (1, "pos"), 45 }, { s (1, "size"), 100 }, { s (1, "spray"), 15 }, { s (1, "grains"), 10 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::granular) }, { s (2, "level"), 0 }, { s (2, "keys"), 0 }, { s (2, "pos"), 30 }, { s (2, "size"), 60 }, { s (2, "spray"), 80 }, { s (2, "grains"), 6 }, { s (2, "route"), is (Route::filter2) },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 700 }, { f (0, "keys"), 40 }, { f (0, "reso"), 5 }, { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::high12) }, { f (1, "cutoff"), 900 }, { f (1, "reso"), 5 },
        { e (0, "a"), 600 }, { e (0, "s"), 100 }, { e (0, "r"), 1500 },
        { ids::blend ("on"), 1 }, { ids::blend ("path"), is (PathType::wander) }, { ids::blend ("div"), div ("1 bar") }, { ids::blend ("offset"), 40 }, { ids::blend ("focus"), 30 },
        { ids::blend ("ax"), 0.25f }, { ids::blend ("ay"), 0.35f }, { ids::blend ("bx"), 0.75f }, { ids::blend ("by"), 0.35f }, { ids::blend ("cx"), 0.5f }, { ids::blend ("cy"), 0.7f },
        { fx (Fx::delay, "on"), 1 }, { fx (Fx::delay, "div"), div ("1/4 D") }, { fx (Fx::delay, "feedback"), 45 }, { fx (Fx::delay, "mix"), 12 }, { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), hall }, { fx (Fx::reverb, "decay"), 4.5f }, { fx (Fx::reverb, "size"), 85 }, { fx (Fx::reverb, "mix"), 10 },
        { fx (Fx::eq, "on"), 1 }, { fx (Fx::eq, "highfreq"), 3500 }, { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 110 }, { fx (Fx::width, "mono"), 160 },
        { macro (0), 50 }, { macro (1), 30 }, { macro (2), 50 }, { macro (3), 40 }, { macro (4), 40 },
        { voice ("voices"), 8 }, { voice ("vel"), 40 }, { voice ("drift"), 15 }, { voice ("quality"), 0 }, { ids::outGain, -1.2f } },
        [] (State& state)
        {
            content (state, 0, nullptr, nullptr, "Tape Strings");
            content (state, 1, nullptr, nullptr, "Singing Bowl");
            content (state, 2, nullptr, nullptr, "Rain Glass");
            macros (state, { "Open", "Scatter", "Grain", "Rain", "Space" });
            route (state, srcMacro + 0, f (0, "cutoff"), 44);
            route (state, srcMacro + 0, fx (Fx::eq, "highgain"), 16);
            for (int cloud : { 0, 1 })
            {
                route (state, srcMacro + 1, s (cloud, "spray"), 80);
                route (state, srcMacro + 1, s (cloud, "pan"), cloud == 0 ? -25 : 25);
                route (state, srcMacro + 2, s (cloud, "size"), 45);
            }
            route (state, srcMacro + 3, s (2, "level"), 85);
            route (state, srcMacro + 3, ids::outGain, -6);
            route (state, srcMacro + 4, fx (Fx::reverb, "mix"), 50);
            route (state, srcVelocity, f (0, "cutoff"), 12);
            route (state, srcWheel, s (0, "pos"), 45);
            route (state, srcWheel, s (0, "size"), -40);
            route (state, srcWheel, s (1, "coarse"), 12.5);
        });

    // pulses whose widths breathe at two speeds
    manager.addFactoryPreset ("Pulse Meadow", "Pads", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "level"), 64 }, { s (0, "pos"), 38 }, { s (0, "fine"), -5 }, { s (0, "pan"), -30 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "level"), 64 }, { s (1, "pos"), 48 }, { s (1, "fine"), 5 }, { s (1, "pan"), 30 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::wavetable) }, { s (2, "oct"), 1 }, { s (2, "level"), 0 }, { s (2, "pos"), 60 },
        { sub ("on"), 1 }, { sub ("shape"), is (SubShape::triangle) }, { sub ("level"), 28 }, { sub ("route"), is (Route::filter1) },
        { f (0, "type"), is (FilterType::low24) }, { f (0, "cutoff"), 420 }, { f (0, "reso"), 15 }, { f (0, "keys"), 40 },
        { e (0, "a"), 220 }, { e (0, "s"), 100 }, { e (0, "r"), 900 }, { e (1, "a"), 900 }, { e (1, "d"), 3000 }, { e (1, "s"), 40 }, { e (1, "r"), 900 },
        { l (0, "shape"), is (LfoShape::triangle) }, { l (0, "sync"), 0 }, { l (0, "rate"), 0.27f }, { l (1, "shape"), is (LfoShape::triangle) }, { l (1, "sync"), 0 }, { l (1, "rate"), 0.41f }, { l (1, "phase"), 90 },
        { fx (Fx::chorus, "on"), 1 }, { fx (Fx::chorus, "rate"), 0.55f }, { fx (Fx::chorus, "depth"), 50 }, { fx (Fx::chorus, "delay"), 6 }, { fx (Fx::chorus, "mix"), 30 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), plate }, { fx (Fx::reverb, "decay"), 2.6f }, { fx (Fx::reverb, "mix"), 5 }, { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 100 }, { fx (Fx::width, "mono"), 140 },
        { macro (0), 45 }, { macro (1), 40 }, { macro (2), 20 }, { macro (3), 35 }, { macro (4), 20 }, { macro (5), 30 },
        { voice ("voices"), 8 }, { voice ("vel"), 45 }, { voice ("drift"), 25 }, { voice ("quality"), 0 }, { ids::outGain, -8 } },
        [] (State& state)
        {
            for (int pulse : { 0, 1, 2 }) { content (state, pulse, "Pulse Width", nullptr, nullptr); route (state, srcLfo + pulse % 2, s (pulse, "pos"), 34, true); }
            macros (state, { "Open", "Edge", "Motion", "Octave", "Swell", "Space" });
            route (state, srcEnv + 1, f (0, "cutoff"), 14);
            route (state, srcVelocity, f (0, "cutoff"), 10);
            route (state, srcWheel, f (0, "cutoff"), 20);
            route (state, srcMacro + 0, f (0, "cutoff"), 40);
            route (state, srcMacro + 1, f (0, "reso"), 68);
            route (state, srcMacro + 2, l (0, "rate"), 36);
            route (state, srcMacro + 2, l (1, "rate"), 36);
            route (state, srcMacro + 2, fx (Fx::chorus, "rate"), 22);
            route (state, srcMacro + 2, fx (Fx::chorus, "mix"), 40);
            route (state, srcMacro + 3, s (2, "level"), 66);
            route (state, srcMacro + 4, e (0, "a"), 26);
            route (state, srcMacro + 5, fx (Fx::reverb, "mix"), 45);
            route (state, srcMacro + 2, fx (Fx::chorus, "depth"), 30);
        });

    // cold air over ice: lights in octaves that Ice moves off their places, wind and breath, a figure eight between them
    manager.addFactoryPreset ("Polar Static", "Pads", List {
        { s (0, "type"), is (SourceType::spectral) }, { s (0, "level"), 70 }, { s (0, "pos"), 45 }, { s (0, "unison"), 2 }, { s (0, "detune"), 12 }, { s (0, "w1t"), is (Warp::shift) }, { s (0, "w1"), 0 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::spectral) }, { s (1, "level"), 74 }, { s (1, "pos"), 22 }, { s (1, "w1t"), is (Warp::shift) },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::spectral) }, { s (2, "level"), 40 }, { s (2, "pos"), 40 },
        { f (0, "type"), is (FilterType::high12) }, { f (0, "cutoff"), 300 }, { f (0, "keys"), 50 }, { f (0, "reso"), 10 },
        { e (0, "a"), 850 }, { e (0, "s"), 100 }, { e (0, "r"), 2200 }, { l (0, "shape"), is (LfoShape::sine) }, { l (0, "sync"), 0 }, { l (0, "rate"), 0.13f }, { l (0, "voice"), 1 }, { l (0, "mode"), 1 },
        { ids::blend ("on"), 1 }, { ids::blend ("path"), is (PathType::eight) }, { ids::blend ("div"), div ("2 bars") }, { ids::blend ("offset"), 30 }, { ids::blend ("focus"), 45 }, { ids::blend ("dx"), 0.5f }, { ids::blend ("dy"), 0.9f },
        { fx (Fx::phaser, "on"), 1 }, { fx (Fx::phaser, "rate"), 0.12f }, { fx (Fx::phaser, "depth"), 85 }, { fx (Fx::phaser, "centre"), 1800 }, { fx (Fx::phaser, "feedback"), -41 }, { fx (Fx::phaser, "mix"), 6 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), hall }, { fx (Fx::reverb, "decay"), 6 }, { fx (Fx::reverb, "size"), 90 }, { fx (Fx::reverb, "tone"), 40 }, { fx (Fx::reverb, "mix"), 15 },
        { fx (Fx::eq, "on"), 1 }, { fx (Fx::eq, "highfreq"), 6000 }, { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 125 }, { fx (Fx::width, "mono"), 200 },
        { macro (0), 15 }, { macro (1), 30 }, { macro (2), 35 }, { macro (3), 25 }, { macro (4), 40 },
        { voice ("voices"), 8 }, { voice ("vel"), 40 }, { voice ("drift"), 10 }, { voice ("spread"), 40 }, { voice ("quality"), 0 }, { ids::outGain, -7.5f } },
        [] (State& state)
        {
            content (state, 0, nullptr, "Octave Lights", nullptr);
            content (state, 1, nullptr, "Solar Wind", nullptr);
            content (state, 2, nullptr, "Night Breath", nullptr);
            macros (state, { "Ice", "Breath", "Phase", "Air", "Space" });
            route (state, srcLfo + 0, s (0, "pos"), 30, true);
            route (state, srcLfo + 0, s (1, "pos"), 14, true);
            route (state, srcMacro + 0, s (0, "w1"), 45);
            route (state, srcMacro + 0, s (1, "w1"), 38);
            route (state, srcMacro + 1, s (2, "level"), 60);
            route (state, srcMacro + 1, ids::outGain, -4);
            route (state, srcMacro + 2, fx (Fx::phaser, "mix"), 85);
            route (state, srcMacro + 2, fx (Fx::phaser, "feedback"), -20);
            route (state, srcMacro + 3, fx (Fx::eq, "highgain"), 28);
            route (state, srcMacro + 3, ids::outGain, -6);
            route (state, srcMacro + 4, fx (Fx::reverb, "mix"), 55);
            route (state, srcVelocity, s (0, "pos"), 15);
            route (state, srcWheel, s (0, "w1"), 25);
        });

    // a wall of saws that ducks on every beat of the song. Pump takes away the bank that does not
    manager.addFactoryPreset ("Tidal Pump", "Pads", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "level"), 74 }, { s (0, "pos"), 35 }, { s (0, "unison"), 7 }, { s (0, "detune"), 34 }, { s (0, "blend"), 80 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "level"), 72 }, { s (1, "pos"), 40 }, { s (1, "unison"), 5 }, { s (1, "detune"), 30 }, { s (1, "blend"), 80 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::spectral) }, { s (2, "oct"), 1 }, { s (2, "level"), 0 }, { s (2, "pos"), 25 }, { s (2, "route"), is (Route::direct) }, { s (2, "w1t"), is (Warp::lowCut) }, { s (2, "w1"), 75 },
        { f (0, "type"), is (FilterType::low24) }, { f (0, "cutoff"), 420 }, { f (0, "reso"), 18 }, { f (0, "keys"), 30 },
        { e (0, "a"), 25 }, { e (0, "s"), 100 }, { e (0, "r"), 420 },
        { l (0, "div"), div ("1/4") }, { l (0, "mode"), 1 }, { l (0, "voice"), 0 }, { l (0, "smooth"), 6 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), plate }, { fx (Fx::reverb, "decay"), 2.2f }, { fx (Fx::reverb, "tone"), 10 }, { fx (Fx::reverb, "mix"), 4 },
        { fx (Fx::eq, "on"), 1 }, { fx (Fx::eq, "highgain"), 2 }, { fx (Fx::eq, "highfreq"), 7000 }, { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 110 }, { fx (Fx::width, "mono"), 150 },
        { macro (0), 55 }, { macro (1), 65 }, { macro (2), 40 }, { macro (3), 25 }, { macro (4), 30 },
        { voice ("voices"), 8 }, { voice ("vel"), 40 }, { voice ("drift"), 12 }, { voice ("quality"), 0 }, { ids::outGain, -6.6f } },
        [] (State& state)
        {
            for (int bank : { 0, 1 }) { content (state, bank, "Night Saws", nullptr, nullptr); route (state, srcMacro + 2, s (bank, "detune"), 32); }
            content (state, 2, nullptr, "Night Breath", nullptr);
            shape (state, 0, { { 0, 1, 0 }, { 0.12f, 1, 0.1f }, { 0.62f, 0, 0 }, { 0.97f, 0, 0 }, { 1, 1, 0 } });
            macros (state, { "Open", "Pump", "Wide", "Air", "Space" });
            route (state, srcLfo + 0, s (0, "level"), -74);
            route (state, srcLfo + 0, s (2, "level"), -50);
            route (state, srcMacro + 0, f (0, "cutoff"), 48);
            route (state, srcMacro + 1, s (1, "level"), -72);
            route (state, srcMacro + 3, s (2, "level"), 78);
            route (state, srcMacro + 4, fx (Fx::reverb, "mix"), 42);
            route (state, srcVelocity, f (0, "cutoff"), 10);
            route (state, srcWheel, f (0, "cutoff"), 22);
        });

    // a tape left in the sun: room and all go through the worn machine, so the reverb comes before the drive and the EQ
    manager.addFactoryPreset ("Faded Postcard", "Pads", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "level"), 66 }, { s (0, "pos"), 42 }, { s (0, "unison"), 3 }, { s (0, "detune"), 26 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "oct"), 1 }, { s (1, "level"), 30 }, { s (1, "pos"), 22 }, { s (1, "pan"), 20 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::granular) }, { s (2, "keys"), 0 }, { s (2, "route"), is (Route::direct) }, { s (2, "pos"), 45 }, { s (2, "size"), 260 }, { s (2, "spray"), 70 }, { s (2, "grains"), 5 }, { s (2, "level"), 0 }, { s (2, "w1t"), is (Warp::lowCut) }, { s (2, "w1"), 50 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 420 }, { f (0, "keys"), 35 }, { f (0, "reso"), 12 },
        { e (0, "a"), 180 }, { e (0, "s"), 100 }, { e (0, "r"), 700 }, { l (0, "shape"), is (LfoShape::drift) }, { l (0, "sync"), 0 }, { l (0, "mode"), 1 }, { l (0, "voice"), 0 }, { l (0, "rate"), 0.35f },
        { fx (Fx::chorus, "on"), 1 }, { fx (Fx::chorus, "rate"), 0.8f }, { fx (Fx::chorus, "depth"), 45 }, { fx (Fx::chorus, "mix"), 30 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), chamber }, { fx (Fx::reverb, "decay"), 2.4f }, { fx (Fx::reverb, "tone"), -20 }, { fx (Fx::reverb, "mix"), 8 },
        { fx (Fx::drive, "on"), 1 }, { fx (Fx::drive, "type"), is (DriveType::crush) }, { fx (Fx::drive, "amount"), 5 }, { fx (Fx::drive, "tone"), -10 },
        { fx (Fx::eq, "on"), 1 }, { fx (Fx::eq, "lowgain"), -5 }, { fx (Fx::eq, "lowfreq"), 150 }, { fx (Fx::eq, "midgain"), 3 }, { fx (Fx::eq, "midfreq"), 900 }, { fx (Fx::eq, "midq"), 0.7f }, { fx (Fx::eq, "highgain"), -3 }, { fx (Fx::eq, "highfreq"), 7000 },
        { fx (Fx::delay, "on"), 1 }, { fx (Fx::delay, "div"), div ("1/4 D") }, { fx (Fx::delay, "feedback"), 45 }, { fx (Fx::delay, "tone"), -50 }, { fx (Fx::delay, "mix"), 0 }, { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 90 }, { fx (Fx::width, "mono"), 160 },
        { macro (0), 50 }, { macro (1), 15 }, { macro (2), 30 }, { macro (3), 30 }, { macro (4), 20 }, { macro (5), 35 },
        { voice ("voices"), 8 }, { voice ("vel"), 45 }, { voice ("drift"), 35 }, { voice ("quality"), 0 }, { ids::outGain, -7.6f } },
        [] (State& state)
        {
            content (state, 0, "Velvet Saw", nullptr, nullptr);
            content (state, 1, "Leaning Sine", nullptr, nullptr);
            content (state, 2, nullptr, nullptr, "Vinyl Haze");
            Patch::writeFxOrder (state, { (int) Fx::phaser, (int) Fx::chorus, (int) Fx::delay, (int) Fx::reverb, (int) Fx::drive, (int) Fx::eq, (int) Fx::comp, (int) Fx::width });
            macros (state, { "Open", "Flutter", "Worn", "Dust", "Echo", "Space" });
            route (state, srcLfo + 0, s (0, "fine"), 9, true);
            route (state, srcLfo + 0, s (1, "fine"), 9, true);
            route (state, srcVelocity, f (0, "cutoff"), 10);
            route (state, srcWheel, l (0, "rate"), 16);
            route (state, srcMacro + 0, f (0, "cutoff"), 40);
            route (state, srcMacro + 1, l (0, "rate"), 22);
            route (state, srcMacro + 1, fx (Fx::chorus, "rate"), 35);
            route (state, srcMacro + 1, fx (Fx::chorus, "mix"), 40);
            route (state, srcMacro + 2, fx (Fx::drive, "amount"), 72);
            route (state, srcMacro + 3, s (2, "level"), 66);
            route (state, srcMacro + 4, fx (Fx::delay, "mix"), 42);
            route (state, srcMacro + 5, fx (Fx::reverb, "mix"), 45);
        });

    // reeds in hollow wood: a comb in tune with each key that keeps the odd partials, then the filter that opens
    manager.addFactoryPreset ("Hollow Season", "Pads", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "level"), 62 }, { s (0, "pos"), 10 }, { s (0, "unison"), 3 }, { s (0, "detune"), 18 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::spectral) }, { s (1, "level"), 44 }, { s (1, "pos"), 10 }, { s (1, "fine"), 4 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::spectral) }, { s (2, "oct"), 1 }, { s (2, "level"), 0 }, { s (2, "pos"), 0 },
        { f (0, "type"), is (FilterType::combMinus) }, { f (0, "cutoff"), 261.6f }, { f (0, "keys"), 100 }, { f (0, "reso"), 20 }, { f (0, "mix"), 25 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low24) }, { f (1, "from"), 1 }, { f (1, "cutoff"), 420 }, { f (1, "keys"), 45 }, { f (1, "reso"), 10 },
        { e (0, "a"), 260 }, { e (0, "s"), 100 }, { e (0, "r"), 750 }, { l (0, "shape"), is (LfoShape::sine) }, { l (0, "sync"), 0 }, { l (0, "rate"), 0.35f }, { l (0, "voice"), 1 }, { l (1, "shape"), is (LfoShape::drift) }, { l (1, "sync"), 0 }, { l (1, "rate"), 0.5f },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), chamber }, { fx (Fx::reverb, "decay"), 2.8f }, { fx (Fx::reverb, "size"), 65 }, { fx (Fx::reverb, "tone"), -10 }, { fx (Fx::reverb, "mix"), 6 }, { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 110 }, { fx (Fx::width, "mono"), 150 },
        { macro (0), 50 }, { macro (1), 35 }, { macro (2), 35 }, { macro (3), 25 }, { macro (4), 35 },
        { voice ("voices"), 8 }, { voice ("vel"), 50 }, { voice ("drift"), 25 }, { voice ("spread"), 35 }, { voice ("quality"), 0 }, { ids::outGain, -8.5f } },
        [] (State& state)
        {
            content (state, 0, "Hollow Reed", nullptr, nullptr);
            content (state, 1, nullptr, "Reed Garden", nullptr);
            content (state, 2, nullptr, "Hollow Pipe", nullptr);
            macros (state, { "Open", "Reed", "Hollow", "Breath", "Space" });
            route (state, srcLfo + 0, s (1, "pos"), 14, true);
            route (state, srcLfo + 1, f (0, "cutoff"), 0.35f, true);
            route (state, srcVelocity, f (1, "cutoff"), 14);
            route (state, srcWheel, f (1, "cutoff"), 20);
            route (state, srcMacro + 0, f (1, "cutoff"), 42);
            route (state, srcMacro + 1, s (0, "pos"), 75);
            route (state, srcMacro + 1, s (1, "pos"), 60);
            route (state, srcMacro + 2, f (0, "mix"), 70);
            route (state, srcMacro + 2, f (0, "reso"), 55);
            route (state, srcMacro + 2, ids::outGain, -9);
            route (state, srcMacro + 3, s (2, "level"), 82);
            route (state, srcMacro + 3, ids::outGain, -2);
            route (state, srcMacro + 4, fx (Fx::reverb, "mix"), 50);
            route (state, srcMacro + 1, s (1, "level"), 40);
        });

    // a dark sky of metal: sheets bent out of tune, rings, and a low current, on a slow drawn path
    manager.addFactoryPreset ("Iron Dusk", "Pads", List {
        { s (0, "type"), is (SourceType::spectral) }, { s (0, "level"), 74 }, { s (0, "pos"), 80 }, { s (0, "unison"), 2 }, { s (0, "detune"), 30 }, { s (0, "w1t"), is (Warp::stretch) }, { s (0, "w1"), 12 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "level"), 60 }, { s (1, "pos"), 25 }, { s (1, "w1t"), is (Warp::ringD) }, { s (1, "w1"), 15 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::sample) }, { s (2, "root"), 36 }, { s (2, "oct"), -1 }, { s (2, "pos"), 20 }, { s (2, "loop"), 2 }, { s (2, "lstart"), 20 }, { s (2, "lend"), 85 }, { s (2, "level"), 60 }, { s (2, "route"), is (Route::filter2) },
        { s (3, "type"), is (SourceType::spectral) }, { s (3, "semi"), 6 }, { s (3, "pos"), 40 }, { s (3, "level"), 70 },
        { f (0, "type"), is (FilterType::low24) }, { f (0, "cutoff"), 500 }, { f (0, "keys"), 40 }, { f (0, "reso"), 25 }, { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low24) }, { f (1, "cutoff"), 520 }, { f (1, "reso"), 10 },
        { e (0, "a"), 900 }, { e (0, "s"), 100 }, { e (0, "r"), 1900 }, { l (0, "shape"), is (LfoShape::drift) }, { l (0, "sync"), 0 }, { l (0, "rate"), 0.3f }, { l (0, "stereo"), 60 },
        { ids::blend ("on"), 1 }, { ids::blend ("path"), is (PathType::drawn) }, { ids::blend ("div"), div ("4 bars") }, { ids::blend ("offset"), 12 }, { ids::blend ("smooth"), 80 }, { ids::blend ("focus"), 35 }, { ids::blend ("cx"), 0.5f }, { ids::blend ("cy"), 0.8f },
        { fx (Fx::drive, "on"), 1 }, { fx (Fx::drive, "type"), is (DriveType::fold) }, { fx (Fx::drive, "amount"), 3 }, { fx (Fx::drive, "mix"), 60 }, { fx (Fx::drive, "tone"), -20 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), cathedral }, { fx (Fx::reverb, "decay"), 7 }, { fx (Fx::reverb, "size"), 95 }, { fx (Fx::reverb, "tone"), -25 }, { fx (Fx::reverb, "mix"), 12 }, { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 120 }, { fx (Fx::width, "mono"), 160 },
        { macro (0), 45 }, { macro (1), 25 }, { macro (2), 40 }, { macro (3), 20 }, { macro (4), 40 },
        { voice ("voices"), 8 }, { voice ("vel"), 45 }, { voice ("drift"), 30 }, { voice ("quality"), 0 }, { ids::outGain, -6 } },
        [] (State& state)
        {
            content (state, 0, nullptr, "Iron Sheet", nullptr);
            content (state, 1, "Ring Sheet", nullptr, nullptr);
            content (state, 2, nullptr, nullptr, "Deep Current");
            content (state, 3, nullptr, "Bowed Glass", nullptr);
            path (state, { { 0.25f, 0.3f }, { 0.52f, 0.45f }, { 0.74f, 0.28f }, { 0.6f, 0.6f }, { 0.48f, 0.76f }, { 0.36f, 0.55f } });
            macros (state, { "Open", "Metal", "Dread", "Rust", "Space" });
            route (state, srcLfo + 0, f (0, "cutoff"), 9, true);
            route (state, srcLfo + 0, s (0, "pos"), 18, true);
            route (state, srcVelocity, f (0, "cutoff"), 10);
            route (state, srcWheel, f (0, "cutoff"), 25);
            route (state, srcMacro + 0, f (0, "cutoff"), 42);
            route (state, srcMacro + 1, s (0, "w1"), 55);
            route (state, srcMacro + 1, s (1, "w1"), 60);
            route (state, srcMacro + 1, s (1, "pos"), 45);
            route (state, srcMacro + 2, s (2, "level"), 40);
            route (state, srcMacro + 2, f (1, "cutoff"), 14);
            route (state, srcMacro + 3, fx (Fx::drive, "amount"), 75);
            route (state, srcMacro + 3, fx (Fx::drive, "mix"), 40);
            route (state, srcMacro + 3, fx (Fx::drive, "tone"), 18);
            route (state, srcMacro + 4, fx (Fx::reverb, "mix"), 55);
        });

    // light behind the note: a soft voice, and above it a halo of grains and a fifth that the bloom of the room holds
    manager.addFactoryPreset ("Second Sunrise", "Pads", List {
        { s (0, "type"), is (SourceType::spectral) }, { s (0, "level"), 60 }, { s (0, "pos"), 15 }, { s (0, "unison"), 3 }, { s (0, "detune"), 24 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::granular) }, { s (1, "oct"), 1 }, { s (1, "level"), 10 }, { s (1, "pos"), 45 }, { s (1, "size"), 300 }, { s (1, "spray"), 45 }, { s (1, "grains"), 12 }, { s (1, "route"), is (Route::filter2) },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::spectral) }, { s (2, "oct"), 1 }, { s (2, "semi"), 7 }, { s (2, "level"), 0 }, { s (2, "pos"), 0 }, { s (2, "unison"), 2 }, { s (2, "detune"), 18 }, { s (2, "route"), is (Route::filter2) },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 520 }, { f (0, "keys"), 45 }, { f (0, "reso"), 0 }, { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low12) }, { f (1, "cutoff"), 200 }, { f (1, "keys"), 40 }, { f (1, "reso"), 0 },
        { e (0, "a"), 330 }, { e (0, "s"), 100 }, { e (0, "r"), 1700 }, { e (1, "a"), 1600 }, { e (1, "ac"), 20 }, { e (1, "d"), 1 }, { e (1, "s"), 100 }, { e (1, "r"), 2500 },
        { fx (Fx::delay, "on"), 1 }, { fx (Fx::delay, "div"), div ("1/4") }, { fx (Fx::delay, "feedback"), 55 }, { fx (Fx::delay, "tone"), -10 }, { fx (Fx::delay, "width"), 100 }, { fx (Fx::delay, "mix"), 14 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), bloom }, { fx (Fx::reverb, "decay"), 7 }, { fx (Fx::reverb, "size"), 85 }, { fx (Fx::reverb, "tone"), 10 }, { fx (Fx::reverb, "mix"), 18 }, { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 115 }, { fx (Fx::width, "mono"), 160 },
        { macro (0), 45 }, { macro (1), 50 }, { macro (2), 25 }, { macro (3), 10 }, { macro (4), 45 },
        { voice ("voices"), 8 }, { voice ("vel"), 45 }, { voice ("drift"), 15 }, { voice ("spread"), 25 }, { voice ("quality"), 0 }, { ids::outGain, -3.9f } },
        [] (State& state)
        {
            content (state, 0, nullptr, "Silk Bows", nullptr);
            content (state, 1, nullptr, nullptr, "Far Choir");
            content (state, 2, nullptr, "Octave Lights", nullptr);
            macros (state, { "Open", "Halo", "Fifth", "Swell", "Space" });
            route (state, srcEnv + 1, f (1, "cutoff"), 58);
            route (state, srcVelocity, f (0, "cutoff"), 12);
            route (state, srcWheel, s (1, "level"), 35);
            route (state, srcMacro + 0, f (0, "cutoff"), 42);
            route (state, srcMacro + 1, s (1, "level"), 85);
            route (state, srcMacro + 1, ids::outGain, -4);
            route (state, srcMacro + 2, s (2, "level"), 78);
            route (state, srcMacro + 2, ids::outGain, -6);
            route (state, srcMacro + 3, e (0, "a"), 22);
            route (state, srcMacro + 3, e (1, "a"), 10);
            route (state, srcMacro + 4, fx (Fx::reverb, "mix"), 55);
        });

    // four digital waves in the corners of the map; every note goes round in its own quarter, and harder ones start further on
    manager.addFactoryPreset ("Compass Rose", "Pads", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "level"), 72 }, { s (0, "pos"), 30 }, { s (0, "w1t"), is (Warp::bend) },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "level"), 72 }, { s (1, "pos"), 10 }, { s (1, "fine"), 3 }, { s (1, "w1t"), is (Warp::mirror) },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::wavetable) }, { s (2, "level"), 72 }, { s (2, "pos"), 45 }, { s (2, "fine"), -3 }, { s (2, "w1t"), is (Warp::bend) },
        { s (3, "on"), 1 }, { s (3, "type"), is (SourceType::wavetable) }, { s (3, "level"), 72 }, { s (3, "pos"), 35 }, { s (3, "w1t"), is (Warp::sync) },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 1100 }, { f (0, "keys"), 40 }, { f (0, "reso"), 0 },
        { e (0, "a"), 140 }, { e (0, "s"), 100 }, { e (0, "r"), 850 },
        { ids::blend ("on"), 1 }, { ids::blend ("mode"), is (BlendMode::vector) }, { ids::blend ("path"), is (PathType::circle) }, { ids::blend ("div"), div ("1 bar") }, { ids::blend ("offset"), 0 }, { ids::blend ("focus"), 40 }, { ids::blend ("follow"), is (Follow::velocity) },
        { fx (Fx::chorus, "on"), 1 }, { fx (Fx::chorus, "rate"), 0.6f }, { fx (Fx::chorus, "depth"), 45 }, { fx (Fx::chorus, "mix"), 10 }, { fx (Fx::delay, "on"), 1 }, { fx (Fx::delay, "div"), div ("1/8 D") }, { fx (Fx::delay, "feedback"), 35 }, { fx (Fx::delay, "mix"), 8 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), plate }, { fx (Fx::reverb, "decay"), 3 }, { fx (Fx::reverb, "tone"), 10 }, { fx (Fx::reverb, "mix"), 6 }, { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 100 }, { fx (Fx::width, "mono"), 140 },
        { macro (0), 50 }, { macro (1), 40 }, { macro (2), 10 }, { macro (3), 40 }, { macro (4), 35 },
        { voice ("voices"), 8 }, { voice ("vel"), 45 }, { voice ("drift"), 12 }, { voice ("spread"), 45 }, { ids::outGain, -7.5f } },
        [] (State& state)
        {
            content (state, 0, "Glass Ratio", nullptr, nullptr);
            content (state, 1, "Tower Glass", nullptr, nullptr);
            content (state, 2, "Harmonic Climb", nullptr, nullptr);
            content (state, 3, "Chip Steps", nullptr, nullptr);
            macros (state, { "Open", "Scatter", "Twist", "Wide", "Space" });
            for (int i = 0; i < kNumSources; ++i) { route (state, srcMacro + 2, s (i, "w1"), 42); route (state, srcWheel, s (i, "w1"), 22); }
            route (state, srcVelocity, f (0, "cutoff"), 12);
            route (state, srcMacro + 0, f (0, "cutoff"), 40);
            route (state, srcMacro + 1, ids::blend ("offset"), 62);
            route (state, srcMacro + 1, ids::blend ("wander"), 45);
            route (state, srcMacro + 3, fx (Fx::chorus, "mix"), 60);
            route (state, srcMacro + 4, fx (Fx::reverb, "mix"), 50);
        });
}

} // namespace stsynth::presets
