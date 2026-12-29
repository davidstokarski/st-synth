#include "Kit.h"

namespace stsynth::presets
{

using ids::fx; using ids::macro; using ids::sub; using ids::voice;

namespace
{
enum Reverb { room, chamber, plate, hall, cathedral, spring, ambience, bloom, halo, nebula };
enum Chorus { ensemble, dimension, vintage };
enum Delay { tape, bucket, clean, cloud };
}

void addPads (st::PresetManager& manager)
{
    // the warm one: two banks of saws moored left and right, each with a ladder that a tide of its own opens and closes
    manager.addFactoryPreset ("Warm Harbour", "Pads", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "level"), 62 }, { s (0, "pos"), 80 }, { s (0, "unison"), 4 }, { s (0, "detune"), 26 }, { s (0, "blend"), 80 }, { s (0, "pan"), -45 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "level"), 60 }, { s (1, "pos"), 72 }, { s (1, "fine"), -5 }, { s (1, "unison"), 3 }, { s (1, "detune"), 30 }, { s (1, "blend"), 80 }, { s (1, "pan"), 45 }, { s (1, "route"), is (Route::filter2) },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::wavetable) }, { s (2, "oct"), -1 }, { s (2, "level"), 44 }, { s (2, "pos"), 62 }, { s (2, "route"), is (Route::both) },
        { f (0, "type"), is (FilterType::ladder) }, { f (0, "cutoff"), 240 }, { f (0, "reso"), 16 }, { f (0, "keys"), 45 }, { f (0, "drive"), 14 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::ladder) }, { f (1, "cutoff"), 200 }, { f (1, "reso"), 20 }, { f (1, "keys"), 45 }, { f (1, "drive"), 14 },
        { e (0, "a"), 220 }, { e (0, "s"), 100 }, { e (0, "r"), 1500 }, { e (1, "a"), 1800 }, { e (1, "d"), 3000 }, { e (1, "s"), 60 }, { e (1, "r"), 1600 },
        { l (0, "shape"), is (LfoShape::drift) }, { l (0, "sync"), 0 }, { l (0, "rate"), 0.17f }, { l (1, "shape"), is (LfoShape::drift) }, { l (1, "sync"), 0 }, { l (1, "rate"), 0.13f }, { l (2, "shape"), is (LfoShape::drift) }, { l (2, "sync"), 0 }, { l (2, "rate"), 0.7f },
        { fx (Fx::drive, "on"), 1 }, { fx (Fx::drive, "type"), is (DriveType::tape) }, { fx (Fx::drive, "amount"), 8 },
        { fx (Fx::chorus, "on"), 1 }, { fx (Fx::chorus, "type"), vintage }, { fx (Fx::chorus, "rate"), 0.55f }, { fx (Fx::chorus, "depth"), 45 }, { fx (Fx::chorus, "delay"), 4 }, { fx (Fx::chorus, "mix"), 45 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), hall }, { fx (Fx::reverb, "decay"), 4.5f }, { fx (Fx::reverb, "size"), 82 }, { fx (Fx::reverb, "predelay"), 14 }, { fx (Fx::reverb, "mix"), 6 }, { fx (Fx::reverb, "duck"), 15 },
        { fx (Fx::eq, "on"), 1 }, { fx (Fx::eq, "lowgain"), -2 }, { fx (Fx::eq, "lowfreq"), 130 }, { fx (Fx::eq, "highfreq"), 3500 }, { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 100 }, { fx (Fx::width, "mono"), 150 },
        { macro (0), 45 }, { macro (1), 35 }, { macro (2), 20 }, { macro (3), 25 }, { macro (4), 30 }, { macro (5), 35 },
        { voice ("voices"), 8 }, { voice ("vel"), 45 }, { voice ("drift"), 28 }, { voice ("spread"), 25 }, { voice ("quality"), 0 }, { voice ("warmth"), 45 }, { ids::outGain, -7.2f } },
        [] (State& state)
        {
            for (int bank : { 0, 1 })
            {
                content (state, bank, "Velvet Saw", nullptr, nullptr);
                route (state, srcLfo + bank, f (bank, "cutoff"), 15, true);
                route (state, srcEnv + 1, f (bank, "cutoff"), 20);
                route (state, srcVelocity, f (bank, "cutoff"), 14);
                route (state, srcWheel, f (bank, "cutoff"), 20);
                route (state, srcMacro + 0, f (bank, "cutoff"), 38);
                route (state, srcMacro + 1, s (bank, "detune"), 28);
            }
            route (state, srcLfo + 2, s (0, "level"), 28, true);
            route (state, srcLfo + 2, s (1, "level"), -28, true);
            content (state, 2, "Basic Shapes", nullptr, nullptr);
            macros (state, { "Open", "Wide", "Swell", "Warmth", "Air", "Space" });
            route (state, srcMacro + 1, fx (Fx::chorus, "mix"), 55);
            route (state, srcMacro + 2, e (0, "a"), 23);
            route (state, srcMacro + 2, e (1, "a"), 14);
            route (state, srcMacro + 3, fx (Fx::drive, "amount"), 55);
            route (state, srcMacro + 3, fx (Fx::eq, "lowgain"), 16);
            route (state, srcMacro + 4, fx (Fx::eq, "highgain"), 40);
            route (state, srcMacro + 5, fx (Fx::reverb, "mix"), 55);
        });

    // a wet finger on the rim: each note is rubbed awake with breath, then rings, with a prism above it that crosses the room
    manager.addFactoryPreset ("Slow Glass", "Pads", List {
        { s (0, "type"), is (SourceType::spectral) }, { s (0, "level"), 70 }, { s (0, "pos"), 20 }, { s (0, "unison"), 3 }, { s (0, "detune"), 18 }, { s (0, "blend"), 85 }, { s (0, "w1t"), is (Warp::stretch) },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::spectral) }, { s (1, "oct"), 1 }, { s (1, "level"), 20 }, { s (1, "pos"), 50 }, { s (1, "unison"), 3 }, { s (1, "detune"), 28 }, { s (1, "blend"), 60 }, { s (1, "w1t"), is (Warp::stretch) },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::spectral) }, { s (2, "level"), 46 }, { s (2, "pos"), 2 },
        { f (0, "type"), is (FilterType::high12) }, { f (0, "cutoff"), 200 }, { f (0, "keys"), 50 }, { f (0, "reso"), 0 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low12) }, { f (1, "from"), 1 }, { f (1, "cutoff"), 2800 }, { f (1, "keys"), 40 }, { f (1, "reso"), 6 },
        { e (0, "a"), 380 }, { e (0, "s"), 100 }, { e (0, "r"), 2400 }, { e (1, "a"), 1400 }, { e (1, "d"), 1 }, { e (1, "s"), 100 }, { e (1, "r"), 2000 },
        { l (0, "shape"), is (LfoShape::drift) }, { l (0, "sync"), 0 }, { l (0, "rate"), 0.4f }, { l (1, "shape"), is (LfoShape::sine) }, { l (1, "sync"), 0 }, { l (1, "rate"), 0.11f }, { l (2, "shape"), is (LfoShape::sine) }, { l (2, "sync"), 0 }, { l (2, "rate"), 0.07f }, { l (2, "phase"), 90 },
        { fx (Fx::chorus, "on"), 1 }, { fx (Fx::chorus, "type"), dimension }, { fx (Fx::chorus, "rate"), 0.16f }, { fx (Fx::chorus, "depth"), 35 }, { fx (Fx::chorus, "delay"), 11 }, { fx (Fx::chorus, "mix"), 30 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), halo }, { fx (Fx::reverb, "decay"), 8 }, { fx (Fx::reverb, "size"), 78 }, { fx (Fx::reverb, "tone"), 5 }, { fx (Fx::reverb, "mix"), 8 }, { fx (Fx::reverb, "duck"), 15 },
        { fx (Fx::eq, "on"), 1 }, { fx (Fx::eq, "highfreq"), 5000 }, { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 100 }, { fx (Fx::width, "mono"), 170 },
        { macro (0), 35 }, { macro (1), 40 }, { macro (2), 0 }, { macro (3), 30 }, { macro (4), 45 },
        { voice ("voices"), 8 }, { voice ("vel"), 45 }, { voice ("drift"), 22 }, { voice ("spread"), 35 }, { voice ("quality"), 0 }, { voice ("warmth"), 30 }, { ids::outGain, -2.5f } },
        [] (State& state)
        {
            content (state, 0, nullptr, "Bowed Glass", nullptr);
            content (state, 1, nullptr, "Prism", nullptr);
            content (state, 2, nullptr, "Hollow Pipe", nullptr);
            macros (state, { "Bow", "Prism", "Bend", "Air", "Space" });
            route (state, srcLfo + 0, s (0, "pos"), 22, true);
            route (state, srcLfo + 1, s (1, "pos"), 45, true);
            route (state, srcLfo + 2, s (1, "pan"), 65, true);
            route (state, srcEnv + 1, s (0, "pos"), 14);
            route (state, srcEnv + 1, s (2, "pos"), 60);
            route (state, srcEnv + 1, s (2, "level"), -34);
            route (state, srcVelocity, s (0, "pos"), 10);
            route (state, srcVelocity, f (1, "cutoff"), 16);
            route (state, srcMacro + 0, s (0, "pos"), 50);
            route (state, srcMacro + 0, f (1, "cutoff"), 14);
            route (state, srcMacro + 0, ids::outGain, -4);
            route (state, srcMacro + 1, s (1, "level"), 50);
            route (state, srcMacro + 1, ids::outGain, -6);
            for (int glass : { 0, 1 }) route (state, srcMacro + 2, s (glass, "w1"), 65);
            route (state, srcMacro + 3, fx (Fx::eq, "highgain"), 45);
            route (state, srcMacro + 3, ids::outGain, -3);
            route (state, srcMacro + 4, fx (Fx::reverb, "mix"), 55);
            route (state, srcWheel, s (0, "pos"), 25);
            route (state, srcWheel, s (1, "level"), 32);
            route (state, srcWheel, f (1, "cutoff"), 22);
            route (state, srcWheel, ids::outGain, -4);
        });

    // voices by candlelight: a singing spectrum, a recorded choir in grains and a breath that flickers; every singer opens in his own time
    manager.addFactoryPreset ("Candle Choir", "Pads", List {
        { s (0, "type"), is (SourceType::spectral) }, { s (0, "level"), 56 }, { s (0, "pos"), 16 }, { s (0, "unison"), 3 }, { s (0, "detune"), 30 }, { s (0, "blend"), 85 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::granular) }, { s (1, "level"), 74 }, { s (1, "pos"), 34 }, { s (1, "size"), 260 }, { s (1, "spray"), 50 }, { s (1, "grains"), 8 }, { s (1, "route"), is (Route::direct) },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::spectral) }, { s (2, "oct"), 1 }, { s (2, "level"), 14 }, { s (2, "pos"), 30 }, { s (2, "unison"), 2 }, { s (2, "detune"), 25 },
        { s (3, "on"), 1 }, { s (3, "type"), is (SourceType::spectral) }, { s (3, "level"), 14 }, { s (3, "pos"), 30 }, { s (3, "route"), is (Route::direct) },
        { f (0, "type"), is (FilterType::vowel) }, { f (0, "cutoff"), 30 }, { f (0, "reso"), 38 }, { f (0, "mix"), 55 },
        { e (0, "a"), 420 }, { e (0, "s"), 100 }, { e (0, "r"), 1700 }, { e (1, "a"), 1800 }, { e (1, "d"), 1 }, { e (1, "s"), 100 }, { e (1, "r"), 1500 },
        { l (0, "shape"), is (LfoShape::sine) }, { l (0, "sync"), 0 }, { l (0, "rate"), 5.1f }, { l (0, "delay"), 600 }, { l (0, "rise"), 1200 }, { l (1, "shape"), is (LfoShape::drift) }, { l (1, "sync"), 0 }, { l (1, "rate"), 0.4f }, { l (2, "shape"), is (LfoShape::drift) }, { l (2, "sync"), 0 }, { l (2, "rate"), 2 }, { l (2, "stereo"), 40 },
        { fx (Fx::chorus, "on"), 1 }, { fx (Fx::chorus, "type"), ensemble }, { fx (Fx::chorus, "rate"), 0.35f }, { fx (Fx::chorus, "depth"), 40 }, { fx (Fx::chorus, "delay"), 13 }, { fx (Fx::chorus, "mix"), 34 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), cathedral }, { fx (Fx::reverb, "decay"), 6.5f }, { fx (Fx::reverb, "size"), 88 }, { fx (Fx::reverb, "predelay"), 28 }, { fx (Fx::reverb, "tone"), 5 }, { fx (Fx::reverb, "mix"), 8 }, { fx (Fx::reverb, "duck"), 20 },
        { fx (Fx::eq, "on"), 1 }, { fx (Fx::eq, "lowgain"), -2 }, { fx (Fx::eq, "lowfreq"), 180 }, { fx (Fx::eq, "highgain"), 5 }, { fx (Fx::eq, "highfreq"), 3500 }, { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 100 }, { fx (Fx::width, "mono"), 150 },
        { macro (0), 10 }, { macro (1), 30 }, { macro (2), 25 }, { macro (3), 20 }, { macro (4), 40 },
        { voice ("voices"), 8 }, { voice ("vel"), 45 }, { voice ("drift"), 35 }, { voice ("spread"), 40 }, { voice ("quality"), 0 }, { voice ("warmth"), 35 }, { ids::outGain, -5.3f } },
        [] (State& state)
        {
            content (state, 0, nullptr, "Hall Voices", nullptr);
            content (state, 1, nullptr, nullptr, "Far Choir");
            content (state, 2, nullptr, "Glass Choir", nullptr);
            content (state, 3, nullptr, "Whisper Room", nullptr);
            macros (state, { "Vowel", "Breath", "Descant", "Swell", "Space" });
            route (state, srcLfo + 0, s (0, "fine"), 7, true);
            route (state, srcLfo + 0, s (2, "fine"), 8, true);
            route (state, srcLfo + 1, s (0, "pos"), 20, true);
            route (state, srcLfo + 1, f (0, "cutoff"), 12, true);
            route (state, srcLfo + 2, s (3, "level"), 16, true);
            route (state, srcLfo + 2, s (2, "level"), 18, true);
            route (state, srcLfo + 2, s (0, "level"), 22, true);
            route (state, srcLfo + 2, s (1, "level"), -14, true);
            route (state, srcEnv + 1, s (0, "pos"), 20);
            route (state, srcMacro + 0, f (0, "cutoff"), 80);
            route (state, srcMacro + 1, s (3, "level"), 55);
            route (state, srcMacro + 2, s (2, "level"), 62);
            route (state, srcMacro + 2, ids::outGain, -4);
            route (state, srcMacro + 3, e (0, "a"), 20);
            route (state, srcMacro + 4, fx (Fx::reverb, "mix"), 55);
            route (state, srcWheel, f (0, "cutoff"), 40);
            route (state, srcWheel, f (0, "mix"), 35);
            route (state, srcVelocity, s (2, "level"), 14);
            route (state, srcVelocity, s (0, "pos"), 12);
        });

    // black water at night: a tide of low partials and a current underneath, and lights that ring on the surface, each key's in its own time
    manager.addFactoryPreset ("Dark Estuary", "Pads", List {
        { s (0, "type"), is (SourceType::spectral) }, { s (0, "level"), 74 }, { s (0, "pos"), 20 }, { s (0, "unison"), 3 }, { s (0, "detune"), 28 }, { s (0, "blend"), 70 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::sample) }, { s (1, "root"), 36 }, { s (1, "pos"), 10 }, { s (1, "loop"), 2 }, { s (1, "lstart"), 15 }, { s (1, "lend"), 88 }, { s (1, "level"), 80 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::spectral) }, { s (2, "level"), 50 }, { s (2, "pos"), 60 }, { s (2, "w1t"), is (Warp::smear) }, { s (2, "w1"), 20 },
        { s (3, "on"), 1 }, { s (3, "type"), is (SourceType::spectral) }, { s (3, "oct"), 1 }, { s (3, "level"), 70 }, { s (3, "pos"), 0 }, { s (3, "route"), is (Route::filter2) },
        { sub ("on"), 1 }, { sub ("level"), 0 }, { sub ("oct"), -1 }, { sub ("route"), is (Route::direct) },
        { f (0, "type"), is (FilterType::low24) }, { f (0, "cutoff"), 220 }, { f (0, "reso"), 28 }, { f (0, "keys"), 45 }, { f (0, "drive"), 12 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low12) }, { f (1, "cutoff"), 4800 }, { f (1, "reso"), 10 }, { f (1, "keys"), 30 },
        { e (0, "a"), 600 }, { e (0, "s"), 100 }, { e (0, "r"), 2200 }, { l (0, "shape"), is (LfoShape::drift) }, { l (0, "sync"), 0 }, { l (0, "rate"), 0.3f }, { l (0, "stereo"), 40 },
        { l (1, "shape"), is (LfoShape::ramp) }, { l (1, "sync"), 0 }, { l (1, "rate"), 0.22f }, { l (1, "smooth"), 3 }, { l (2, "shape"), is (LfoShape::drift) }, { l (2, "sync"), 0 }, { l (2, "rate"), 0.3f }, { l (3, "shape"), is (LfoShape::drift) }, { l (3, "sync"), 0 }, { l (3, "rate"), 1.3f },
        { ids::blend ("on"), 1 }, { ids::blend ("path"), is (PathType::eight) }, { ids::blend ("div"), div ("4 bars") }, { ids::blend ("offset"), 18 }, { ids::blend ("focus"), 42 },
        { fx (Fx::drive, "on"), 1 }, { fx (Fx::drive, "type"), is (DriveType::transformer) }, { fx (Fx::drive, "amount"), 8 },
        { fx (Fx::chorus, "on"), 1 }, { fx (Fx::chorus, "type"), ensemble }, { fx (Fx::chorus, "rate"), 0.3f }, { fx (Fx::chorus, "depth"), 40 }, { fx (Fx::chorus, "delay"), 13 }, { fx (Fx::chorus, "mix"), 20 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), nebula }, { fx (Fx::reverb, "decay"), 9 }, { fx (Fx::reverb, "size"), 100 }, { fx (Fx::reverb, "tone"), -10 }, { fx (Fx::reverb, "mix"), 10 }, { fx (Fx::reverb, "duck"), 20 },
        { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 100 }, { fx (Fx::width, "mono"), 160 },
        { macro (0), 40 }, { macro (1), 25 }, { macro (2), 30 }, { macro (3), 25 }, { macro (4), 40 }, { macro (5), 45 },
        { voice ("voices"), 8 }, { voice ("vel"), 40 }, { voice ("drift"), 25 }, { voice ("spread"), 30 }, { voice ("quality"), 0 }, { voice ("warmth"), 45 }, { ids::outGain, -4.4f } },
        [] (State& state)
        {
            content (state, 0, nullptr, "Low Tide", nullptr);
            content (state, 1, nullptr, nullptr, "Deep Current");
            content (state, 2, nullptr, "Solar Wind", nullptr);
            content (state, 3, nullptr, "Bell Meadow", nullptr);
            macros (state, { "Surface", "Depth", "Undertow", "Murk", "Space", "Lights" });
            route (state, srcLfo + 0, f (0, "cutoff"), 16, true);
            route (state, srcLfo + 0, s (0, "pos"), 20, true);
            route (state, srcLfo + 1, s (3, "pos"), 100);            // a bell is struck, and fades as the ramp climbs
            route (state, srcLfo + 1, s (3, "level"), -85);
            route (state, srcLfo + 2, s (3, "pan"), 60, true);
            route (state, srcLfo + 3, s (0, "level"), 26, true);
            route (state, srcLfo + 3, s (2, "level"), -26, true);
            route (state, srcLfo + 3, f (0, "cutoff"), 12, true);
            route (state, srcNote, l (1, "rate"), 22);
            route (state, srcVelocity, f (0, "cutoff"), 12);
            route (state, srcVelocity, f (1, "cutoff"), 12);
            route (state, srcMacro + 0, f (0, "cutoff"), 46);
            route (state, srcMacro + 1, sub ("level"), 62);
            route (state, srcMacro + 1, ids::outGain, -5);
            route (state, srcMacro + 2, ids::blend ("wander"), 85);
            route (state, srcMacro + 2, f (0, "reso"), 45);
            route (state, srcMacro + 2, ids::outGain, -3);
            route (state, srcMacro + 3, fx (Fx::drive, "amount"), 75);
            route (state, srcMacro + 3, f (0, "cutoff"), -14);
            route (state, srcMacro + 3, f (1, "cutoff"), -14);
            route (state, srcMacro + 4, fx (Fx::reverb, "mix"), 50);
            route (state, srcMacro + 5, s (3, "level"), 46);
            route (state, srcWheel, f (0, "cutoff"), 25);
            route (state, srcWheel, s (3, "level"), 15);
        });

    // four kinds of weather on the map: saws, frost, strings and wind. No two notes of a chord meet them in the same order, and clouds of echoes follow
    manager.addFactoryPreset ("Weather Map", "Pads", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "level"), 74 }, { s (0, "pos"), 48 }, { s (0, "unison"), 4 }, { s (0, "detune"), 28 }, { s (0, "blend"), 85 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::spectral) }, { s (1, "oct"), 1 }, { s (1, "level"), 70 }, { s (1, "pos"), 50 }, { s (1, "unison"), 2 }, { s (1, "detune"), 20 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::granular) }, { s (2, "level"), 80 }, { s (2, "pos"), 35 }, { s (2, "size"), 200 }, { s (2, "spray"), 35 }, { s (2, "grains"), 10 },
        { s (3, "on"), 1 }, { s (3, "type"), is (SourceType::spectral) }, { s (3, "level"), 70 }, { s (3, "pos"), 26 }, { s (3, "w1t"), is (Warp::comb) }, { s (3, "w1"), 45 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 560 }, { f (0, "keys"), 45 }, { f (0, "reso"), 16 },
        { e (0, "a"), 380 }, { e (0, "s"), 100 }, { e (0, "r"), 1800 }, { l (0, "shape"), is (LfoShape::sine) }, { l (0, "sync"), 0 }, { l (0, "rate"), 0.23f }, { l (1, "shape"), is (LfoShape::drift) }, { l (1, "sync"), 0 }, { l (1, "rate"), 0.5f }, { l (1, "stereo"), 50 },
        { ids::blend ("on"), 1 }, { ids::blend ("path"), is (PathType::drawn) }, { ids::blend ("div"), div ("2 bars") }, { ids::blend ("offset"), 33 }, { ids::blend ("smooth"), 75 }, { ids::blend ("focus"), 48 },
        { fx (Fx::chorus, "on"), 1 }, { fx (Fx::chorus, "type"), ensemble }, { fx (Fx::chorus, "rate"), 0.3f }, { fx (Fx::chorus, "depth"), 40 }, { fx (Fx::chorus, "delay"), 12 }, { fx (Fx::chorus, "mix"), 35 },
        { fx (Fx::delay, "on"), 1 }, { fx (Fx::delay, "type"), cloud }, { fx (Fx::delay, "div"), div ("1/2") }, { fx (Fx::delay, "feedback"), 55 }, { fx (Fx::delay, "tone"), 0 }, { fx (Fx::delay, "width"), 100 }, { fx (Fx::delay, "mix"), 16 }, { fx (Fx::delay, "duck"), 20 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), hall }, { fx (Fx::reverb, "decay"), 5 }, { fx (Fx::reverb, "size"), 85 }, { fx (Fx::reverb, "tone"), -5 }, { fx (Fx::reverb, "mix"), 8 }, { fx (Fx::reverb, "duck"), 15 },
        { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 100 }, { fx (Fx::width, "mono"), 150 },
        { macro (0), 50 }, { macro (1), 45 }, { macro (2), 25 }, { macro (3), 25 }, { macro (4), 35 },
        { voice ("voices"), 8 }, { voice ("vel"), 45 }, { voice ("drift"), 22 }, { voice ("spread"), 35 }, { voice ("quality"), 0 }, { voice ("warmth"), 38 }, { ids::outGain, -7.5f } },
        [] (State& state)
        {
            content (state, 0, "Night Saws", nullptr, nullptr);
            content (state, 1, nullptr, "Glass Choir", nullptr);
            content (state, 2, nullptr, nullptr, "Tape Strings");
            content (state, 3, nullptr, "Solar Wind", nullptr);
            macros (state, { "Open", "Contrast", "Wander", "Storm", "Space" });
            path (state, { { 0.22f, 0.26f }, { 0.5f, 0.42f }, { 0.76f, 0.24f }, { 0.68f, 0.5f }, { 0.78f, 0.78f }, { 0.48f, 0.62f }, { 0.22f, 0.76f }, { 0.36f, 0.5f } });
            route (state, srcLfo + 0, s (0, "pos"), 18, true);
            route (state, srcLfo + 0, s (3, "pos"), 18, true);
            route (state, srcNote, s (3, "pos"), -50);
            route (state, srcLfo + 1, f (0, "cutoff"), 17, true);
            route (state, srcVelocity, f (0, "cutoff"), 14);
            route (state, srcMacro + 0, f (0, "cutoff"), 42);
            route (state, srcMacro + 1, ids::blend ("focus"), 50);
            route (state, srcMacro + 2, ids::blend ("wander"), 90);
            route (state, srcMacro + 3, f (0, "drive"), 55);
            route (state, srcMacro + 3, f (0, "reso"), 45);
            route (state, srcMacro + 3, l (1, "rate"), 30);
            route (state, srcMacro + 4, fx (Fx::reverb, "mix"), 50);
            route (state, srcWheel, f (0, "cutoff"), 22);
            route (state, srcWheel, f (0, "reso"), 25);
        });

    // crystals: strings in grains lie still, and drops of glass, in tune with each key, hop about the room above them. Rain is the weather outside
    manager.addFactoryPreset ("Salt Field", "Pads", List {
        { s (0, "type"), is (SourceType::granular) }, { s (0, "level"), 80 }, { s (0, "pos"), 34 }, { s (0, "size"), 260 }, { s (0, "spray"), 18 }, { s (0, "grains"), 12 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::granular) }, { s (1, "oct"), 1 }, { s (1, "level"), 56 }, { s (1, "pos"), 30 }, { s (1, "size"), 300 }, { s (1, "spray"), 30 }, { s (1, "grains"), 7 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::granular) }, { s (2, "level"), 0 }, { s (2, "keys"), 0 }, { s (2, "pos"), 30 }, { s (2, "size"), 90 }, { s (2, "spray"), 80 }, { s (2, "grains"), 6 }, { s (2, "route"), is (Route::filter2) },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 500 }, { f (0, "keys"), 40 }, { f (0, "reso"), 8 }, { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::high12) }, { f (1, "cutoff"), 700 }, { f (1, "reso"), 5 },
        { e (0, "a"), 420 }, { e (0, "s"), 100 }, { e (0, "r"), 1700 }, { l (0, "shape"), is (LfoShape::steps) }, { l (0, "div"), div ("1 bar") }, { l (0, "smooth"), 25 }, { l (1, "shape"), is (LfoShape::drift) }, { l (1, "sync"), 0 }, { l (1, "rate"), 0.15f }, { l (2, "shape"), is (LfoShape::drift) }, { l (2, "sync"), 0 }, { l (2, "rate"), 1.4f },
        { ids::blend ("on"), 1 }, { ids::blend ("path"), is (PathType::wander) }, { ids::blend ("div"), div ("1 bar") }, { ids::blend ("offset"), 40 }, { ids::blend ("focus"), 28 },
        { ids::blend ("ax"), 0.25f }, { ids::blend ("ay"), 0.35f }, { ids::blend ("bx"), 0.75f }, { ids::blend ("by"), 0.35f }, { ids::blend ("cx"), 0.5f }, { ids::blend ("cy"), 0.7f },
        { fx (Fx::delay, "on"), 1 }, { fx (Fx::delay, "type"), cloud }, { fx (Fx::delay, "div"), div ("1/4 D") }, { fx (Fx::delay, "feedback"), 58 }, { fx (Fx::delay, "tone"), 10 }, { fx (Fx::delay, "width"), 100 }, { fx (Fx::delay, "mix"), 20 }, { fx (Fx::delay, "duck"), 15 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), bloom }, { fx (Fx::reverb, "decay"), 5.5f }, { fx (Fx::reverb, "size"), 85 }, { fx (Fx::reverb, "tone"), 10 }, { fx (Fx::reverb, "mix"), 10 }, { fx (Fx::reverb, "duck"), 10 },
        { fx (Fx::eq, "on"), 1 }, { fx (Fx::eq, "lowgain"), -3 }, { fx (Fx::eq, "lowfreq"), 110 }, { fx (Fx::eq, "highfreq"), 3500 }, { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 110 }, { fx (Fx::width, "mono"), 160 },
        { macro (0), 50 }, { macro (1), 30 }, { macro (2), 30 }, { macro (3), 35 }, { macro (4), 40 },
        { voice ("voices"), 8 }, { voice ("vel"), 40 }, { voice ("drift"), 18 }, { voice ("spread"), 40 }, { voice ("quality"), 0 }, { voice ("warmth"), 30 }, { ids::outGain, -0.7f } },
        [] (State& state)
        {
            content (state, 0, nullptr, nullptr, "Tape Strings");
            content (state, 1, nullptr, nullptr, "Rain Glass");
            content (state, 2, nullptr, nullptr, "Rain Glass");
            macros (state, { "Open", "Scatter", "Grain", "Rain", "Space" });
            route (state, srcLfo + 0, s (1, "pan"), 70, true);
            route (state, srcLfo + 1, s (0, "pos"), 30, true);
            route (state, srcLfo + 2, s (1, "level"), 30, true);
            route (state, srcLfo + 2, s (0, "level"), -16, true);
            route (state, srcMacro + 0, f (0, "cutoff"), 40);
            route (state, srcMacro + 0, fx (Fx::eq, "highgain"), 8);
            for (int cloud : { 0, 1 })
            {
                route (state, srcMacro + 1, s (cloud, "spray"), 80);
                route (state, srcMacro + 1, s (cloud, "pan"), cloud == 0 ? -25 : 25);
                route (state, srcMacro + 2, s (cloud, "size"), -65);
            }
            route (state, srcMacro + 2, l (2, "rate"), 30);
            route (state, srcMacro + 2, s (1, "level"), 16);
            route (state, srcMacro + 3, s (2, "level"), 85);
            route (state, srcMacro + 3, ids::outGain, -5);
            route (state, srcMacro + 4, fx (Fx::reverb, "mix"), 50);
            route (state, srcVelocity, f (0, "cutoff"), 14);
            route (state, srcWheel, s (0, "pos"), 45);
            route (state, srcWheel, s (0, "size"), -40);
            route (state, srcWheel, s (1, "coarse"), 12.5);
        });

    // two pulses, one on each side, whose widths breathe at two speeds; the same wind opens the left one first and then the right
    manager.addFactoryPreset ("Pulse Meadow", "Pads", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "level"), 64 }, { s (0, "pos"), 40 }, { s (0, "fine"), -8 }, { s (0, "pan"), -55 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "level"), 64 }, { s (1, "pos"), 48 }, { s (1, "fine"), 8 }, { s (1, "pan"), 55 }, { s (1, "route"), is (Route::filter2) },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::wavetable) }, { s (2, "oct"), 1 }, { s (2, "level"), 32 }, { s (2, "pos"), 60 }, { s (2, "route"), is (Route::both) },
        { sub ("on"), 1 }, { sub ("shape"), is (SubShape::triangle) }, { sub ("level"), 30 }, { sub ("route"), is (Route::filter1) },
        { f (0, "type"), is (FilterType::low24) }, { f (0, "cutoff"), 430 }, { f (0, "reso"), 34 }, { f (0, "keys"), 45 }, { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low24) }, { f (1, "cutoff"), 430 }, { f (1, "reso"), 34 }, { f (1, "keys"), 45 },
        { e (0, "a"), 160 }, { e (0, "s"), 100 }, { e (0, "r"), 1100 }, { e (1, "a"), 500 }, { e (1, "d"), 2600 }, { e (1, "s"), 45 }, { e (1, "r"), 1100 },
        { l (0, "shape"), is (LfoShape::triangle) }, { l (0, "sync"), 0 }, { l (0, "rate"), 0.27f }, { l (1, "shape"), is (LfoShape::triangle) }, { l (1, "sync"), 0 }, { l (1, "rate"), 0.41f }, { l (1, "phase"), 90 },
        { l (2, "shape"), is (LfoShape::sine) }, { l (2, "sync"), 0 }, { l (2, "mode"), 1 }, { l (2, "voice"), 0 }, { l (2, "rate"), 0.26f }, { l (3, "shape"), is (LfoShape::sine) }, { l (3, "sync"), 0 }, { l (3, "mode"), 1 }, { l (3, "voice"), 0 }, { l (3, "rate"), 0.26f }, { l (3, "phase"), 250 },
        { fx (Fx::chorus, "on"), 1 }, { fx (Fx::chorus, "type"), dimension }, { fx (Fx::chorus, "rate"), 0.3f }, { fx (Fx::chorus, "depth"), 55 }, { fx (Fx::chorus, "delay"), 12 }, { fx (Fx::chorus, "mix"), 60 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), plate }, { fx (Fx::reverb, "decay"), 3.4f }, { fx (Fx::reverb, "size"), 70 }, { fx (Fx::reverb, "predelay"), 10 }, { fx (Fx::reverb, "mix"), 9 }, { fx (Fx::reverb, "duck"), 10 },
        { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 100 }, { fx (Fx::width, "mono"), 140 },
        { macro (0), 45 }, { macro (1), 35 }, { macro (2), 30 }, { macro (3), 35 }, { macro (4), 20 }, { macro (5), 35 },
        { voice ("voices"), 8 }, { voice ("vel"), 45 }, { voice ("drift"), 25 }, { voice ("quality"), 0 }, { voice ("warmth"), 38 }, { ids::outGain, -8.5f } },
        [] (State& state)
        {
            for (int pulse : { 0, 1, 2 }) { content (state, pulse, "Pulse Width", nullptr, nullptr); route (state, srcLfo + pulse % 2, s (pulse, "pos"), 42, true); }
            macros (state, { "Open", "Edge", "Motion", "Octave", "Swell", "Space" });
            for (int side : { 0, 1 })
            {
                route (state, srcEnv + 1, f (side, "cutoff"), 16);
                route (state, srcLfo + 2 + side, f (side, "cutoff"), 19, true);
                route (state, srcVelocity, f (side, "cutoff"), 22);
                route (state, srcWheel, f (side, "cutoff"), 20);
                route (state, srcMacro + 0, f (side, "cutoff"), 40);
                route (state, srcMacro + 1, f (side, "reso"), 62);
                route (state, srcMacro + 2, l (side, "rate"), 36);
                route (state, srcMacro + 2, l (2 + side, "rate"), 36);
            }
            route (state, srcMacro + 2, fx (Fx::chorus, "rate"), 18);
            route (state, srcMacro + 2, fx (Fx::chorus, "mix"), 50);
            route (state, srcMacro + 3, s (2, "level"), 62);
            route (state, srcMacro + 3, ids::outGain, -11);
            route (state, srcMacro + 4, e (0, "a"), 26);
            route (state, srcMacro + 5, fx (Fx::reverb, "mix"), 48);
        });

    // cold air over ice: lights in octaves that Ice moves off their places, wind and breath on a figure eight, and icicles that ring when Frost lets them
    manager.addFactoryPreset ("Polar Static", "Pads", List {
        { s (0, "type"), is (SourceType::spectral) }, { s (0, "level"), 70 }, { s (0, "pos"), 38 }, { s (0, "unison"), 3 }, { s (0, "detune"), 24 }, { s (0, "w1t"), is (Warp::shift) }, { s (0, "w1"), 0 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::spectral) }, { s (1, "level"), 78 }, { s (1, "pos"), 22 }, { s (1, "unison"), 2 }, { s (1, "detune"), 20 }, { s (1, "w1t"), is (Warp::shift) },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::spectral) }, { s (2, "level"), 40 }, { s (2, "pos"), 40 },
        { s (3, "on"), 1 }, { s (3, "type"), is (SourceType::granular) }, { s (3, "oct"), 2 }, { s (3, "level"), 38 }, { s (3, "pos"), 2 }, { s (3, "size"), 110 }, { s (3, "spray"), 4 }, { s (3, "grains"), 3 }, { s (3, "route"), is (Route::direct) },
        { f (0, "type"), is (FilterType::high12) }, { f (0, "cutoff"), 180 }, { f (0, "keys"), 50 }, { f (0, "reso"), 10 },
        { e (0, "a"), 700 }, { e (0, "s"), 100 }, { e (0, "r"), 2800 }, { l (0, "shape"), is (LfoShape::sine) }, { l (0, "sync"), 0 }, { l (0, "rate"), 0.13f }, { l (0, "mode"), 1 }, { l (1, "shape"), is (LfoShape::steps) }, { l (1, "div"), div ("1/2") }, { l (1, "smooth"), 8 }, { l (1, "stereo"), 35 }, { l (2, "shape"), is (LfoShape::drift) }, { l (2, "sync"), 0 }, { l (2, "rate"), 1.6f },
        { ids::blend ("on"), 1 }, { ids::blend ("path"), is (PathType::eight) }, { ids::blend ("div"), div ("2 bars") }, { ids::blend ("offset"), 30 }, { ids::blend ("focus"), 45 }, { ids::blend ("dx"), 0.5f }, { ids::blend ("dy"), 0.5f },
        { fx (Fx::chorus, "on"), 1 }, { fx (Fx::chorus, "type"), ensemble }, { fx (Fx::chorus, "rate"), 0.25f }, { fx (Fx::chorus, "depth"), 40 }, { fx (Fx::chorus, "delay"), 13 }, { fx (Fx::chorus, "mix"), 40 },
        { fx (Fx::phaser, "on"), 1 }, { fx (Fx::phaser, "rate"), 0.14f }, { fx (Fx::phaser, "depth"), 80 }, { fx (Fx::phaser, "centre"), 1900 }, { fx (Fx::phaser, "feedback"), 45 }, { fx (Fx::phaser, "mix"), 14 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), nebula }, { fx (Fx::reverb, "decay"), 11 }, { fx (Fx::reverb, "size"), 95 }, { fx (Fx::reverb, "tone"), 15 }, { fx (Fx::reverb, "mix"), 8 }, { fx (Fx::reverb, "duck"), 15 },
        { fx (Fx::eq, "on"), 1 }, { fx (Fx::eq, "highfreq"), 6000 }, { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 100 }, { fx (Fx::width, "mono"), 200 },
        { macro (0), 12 }, { macro (1), 30 }, { macro (2), 35 }, { macro (3), 25 }, { macro (4), 40 }, { macro (5), 35 },
        { voice ("voices"), 8 }, { voice ("vel"), 40 }, { voice ("drift"), 18 }, { voice ("spread"), 30 }, { voice ("quality"), 0 }, { voice ("warmth"), 30 }, { ids::outGain, -4.3f } },
        [] (State& state)
        {
            content (state, 0, nullptr, "Octave Lights", nullptr);
            content (state, 1, nullptr, "Solar Wind", nullptr);
            content (state, 2, nullptr, "Night Breath", nullptr);
            content (state, 3, nullptr, nullptr, "Temple Bells");
            macros (state, { "Ice", "Breath", "Phase", "Air", "Space", "Frost" });
            route (state, srcLfo + 0, s (0, "pos"), 30, true);
            route (state, srcLfo + 0, s (1, "pos"), 16, true);
            route (state, srcLfo + 1, s (3, "level"), 40, true);
            route (state, srcLfo + 2, s (0, "level"), 26, true);
            route (state, srcLfo + 2, s (1, "level"), -26, true);
            route (state, srcMacro + 0, s (0, "w1"), 45);
            route (state, srcMacro + 0, s (1, "w1"), 38);
            route (state, srcMacro + 1, s (2, "level"), 60);
            route (state, srcMacro + 1, ids::outGain, -4);
            route (state, srcMacro + 2, fx (Fx::phaser, "mix"), 75);
            route (state, srcMacro + 2, fx (Fx::phaser, "feedback"), 14);
            route (state, srcMacro + 3, fx (Fx::eq, "highgain"), 32);
            route (state, srcMacro + 3, ids::outGain, -4);
            route (state, srcMacro + 4, fx (Fx::reverb, "mix"), 50);
            route (state, srcMacro + 5, s (3, "level"), 75);
            for (int light : { 0, 1 }) route (state, srcNote, s (light, "pos"), -70);
            route (state, srcVelocity, s (0, "pos"), 15);
            route (state, srcWheel, s (0, "w1"), 25);
            route (state, srcWheel, s (0, "pos"), 25);
        });

    // a wall of saws that draws back on every beat of the song, and leaves foam and a rush of the room where it was. Pump takes away the bank that stays
    manager.addFactoryPreset ("Tidal Pump", "Pads", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "level"), 74 }, { s (0, "pos"), 65 }, { s (0, "unison"), 7 }, { s (0, "detune"), 32 }, { s (0, "blend"), 90 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "level"), 72 }, { s (1, "pos"), 70 }, { s (1, "unison"), 5 }, { s (1, "detune"), 28 }, { s (1, "blend"), 90 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::spectral) }, { s (2, "oct"), 1 }, { s (2, "level"), 0 }, { s (2, "pos"), 25 }, { s (2, "route"), is (Route::direct) }, { s (2, "w1t"), is (Warp::lowCut) }, { s (2, "w1"), 60 },
        { f (0, "type"), is (FilterType::low24) }, { f (0, "cutoff"), 175 }, { f (0, "reso"), 24 }, { f (0, "keys"), 35 }, { f (0, "drive"), 10 },
        { e (0, "a"), 20 }, { e (0, "s"), 100 }, { e (0, "r"), 600 }, { e (1, "a"), 3500 }, { e (1, "d"), 1 }, { e (1, "s"), 100 }, { e (1, "r"), 800 },
        { l (0, "div"), div ("1/4") }, { l (0, "mode"), 1 }, { l (0, "voice"), 0 }, { l (0, "smooth"), 6 },
        { fx (Fx::chorus, "on"), 1 }, { fx (Fx::chorus, "type"), ensemble }, { fx (Fx::chorus, "rate"), 0.4f }, { fx (Fx::chorus, "depth"), 45 }, { fx (Fx::chorus, "delay"), 11 }, { fx (Fx::chorus, "mix"), 35 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), hall }, { fx (Fx::reverb, "decay"), 3.4f }, { fx (Fx::reverb, "size"), 80 }, { fx (Fx::reverb, "predelay"), 0 }, { fx (Fx::reverb, "mix"), 6 }, { fx (Fx::reverb, "duck"), 40 },
        { fx (Fx::eq, "on"), 1 }, { fx (Fx::eq, "highgain"), 2 }, { fx (Fx::eq, "highfreq"), 7000 }, { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 110 }, { fx (Fx::width, "mono"), 150 },
        { macro (0), 55 }, { macro (1), 65 }, { macro (2), 40 }, { macro (3), 35 }, { macro (4), 35 },
        { voice ("voices"), 8 }, { voice ("vel"), 40 }, { voice ("drift"), 18 }, { voice ("quality"), 0 }, { voice ("warmth"), 50 }, { ids::outGain, -5.9f } },
        [] (State& state)
        {
            for (int bank : { 0, 1 }) { content (state, bank, "Night Saws", nullptr, nullptr); route (state, srcMacro + 2, s (bank, "detune"), 32); }
            content (state, 2, nullptr, "Night Breath", nullptr);
            shape (state, 0, { { 0, 1, 0 }, { 0.12f, 1, 0.1f }, { 0.62f, 0, 0 }, { 0.93f, 0, 0.2f }, { 1, 1, 0 } });
            macros (state, { "Open", "Pump", "Wide", "Foam", "Space" });
            route (state, srcLfo + 0, s (0, "level"), -74);
            route (state, srcLfo + 0, f (0, "cutoff"), -12);
            route (state, srcLfo + 0, s (2, "level"), 30);
            route (state, srcLfo + 0, fx (Fx::reverb, "mix"), 15);
            route (state, srcEnv + 1, f (0, "cutoff"), 12);
            route (state, srcMacro + 0, f (0, "cutoff"), 46);
            route (state, srcMacro + 1, s (1, "level"), -72);
            route (state, srcMacro + 3, s (2, "level"), 62);
            route (state, srcMacro + 4, fx (Fx::reverb, "mix"), 45);
            route (state, srcVelocity, f (0, "cutoff"), 14);
            route (state, srcWheel, f (0, "cutoff"), 26);
            route (state, srcWheel, f (0, "reso"), 30);
            route (state, srcWheel, s (2, "level"), 32);
        });

    // a tape left in the sun: keys, saws and the spring behind them all go through the worn machine, so the reverb comes before the drive and the EQ
    manager.addFactoryPreset ("Faded Postcard", "Pads", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "level"), 62 }, { s (0, "pos"), 64 }, { s (0, "unison"), 3 }, { s (0, "detune"), 26 }, { s (0, "blend"), 85 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "oct"), 1 }, { s (1, "level"), 38 }, { s (1, "pos"), 30 }, { s (1, "pan"), 25 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::granular) }, { s (2, "keys"), 0 }, { s (2, "route"), is (Route::direct) }, { s (2, "pos"), 45 }, { s (2, "size"), 260 }, { s (2, "spray"), 70 }, { s (2, "grains"), 5 }, { s (2, "level"), 0 }, { s (2, "w1t"), is (Warp::lowCut) }, { s (2, "w1"), 50 },
        { s (3, "on"), 1 }, { s (3, "type"), is (SourceType::sample) }, { s (3, "level"), 60 }, { s (3, "pan"), -20 }, { s (3, "route"), is (Route::direct) },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 850 }, { f (0, "keys"), 40 }, { f (0, "reso"), 18 },
        { e (0, "a"), 25 }, { e (0, "s"), 100 }, { e (0, "r"), 950 }, { e (1, "a"), 260 }, { e (1, "d"), 1600 }, { e (1, "s"), 45 }, { e (1, "r"), 900 },
        { l (0, "shape"), is (LfoShape::drift) }, { l (0, "sync"), 0 }, { l (0, "mode"), 1 }, { l (0, "voice"), 0 }, { l (0, "rate"), 0.35f }, { l (1, "shape"), is (LfoShape::drift) }, { l (1, "sync"), 0 }, { l (1, "mode"), 1 }, { l (1, "voice"), 0 }, { l (1, "rate"), 1.7f }, { l (1, "stereo"), 30 },
        { fx (Fx::chorus, "on"), 1 }, { fx (Fx::chorus, "type"), vintage }, { fx (Fx::chorus, "rate"), 0.7f }, { fx (Fx::chorus, "depth"), 45 }, { fx (Fx::chorus, "delay"), 5 }, { fx (Fx::chorus, "mix"), 28 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), spring }, { fx (Fx::reverb, "decay"), 2.8f }, { fx (Fx::reverb, "size"), 60 }, { fx (Fx::reverb, "tone"), 5 }, { fx (Fx::reverb, "mix"), 6 }, { fx (Fx::reverb, "duck"), 0 },
        { fx (Fx::drive, "on"), 1 }, { fx (Fx::drive, "type"), is (DriveType::tape) }, { fx (Fx::drive, "amount"), 8 }, { fx (Fx::drive, "tone"), 15 },
        { fx (Fx::eq, "on"), 1 }, { fx (Fx::eq, "lowgain"), -4 }, { fx (Fx::eq, "lowfreq"), 150 }, { fx (Fx::eq, "midgain"), 3 }, { fx (Fx::eq, "midfreq"), 1100 }, { fx (Fx::eq, "midq"), 0.7f }, { fx (Fx::eq, "highgain"), 4 }, { fx (Fx::eq, "highfreq"), 5000 },
        { fx (Fx::delay, "on"), 1 }, { fx (Fx::delay, "type"), bucket }, { fx (Fx::delay, "div"), div ("1/4 D") }, { fx (Fx::delay, "feedback"), 48 }, { fx (Fx::delay, "tone"), 5 }, { fx (Fx::delay, "width"), 60 }, { fx (Fx::delay, "mix"), 3 }, { fx (Fx::delay, "duck"), 20 }, { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 100 }, { fx (Fx::width, "mono"), 160 },
        { macro (0), 50 }, { macro (1), 20 }, { macro (2), 30 }, { macro (3), 25 }, { macro (4), 25 }, { macro (5), 35 },
        { voice ("voices"), 8 }, { voice ("vel"), 45 }, { voice ("drift"), 35 }, { voice ("spread"), 25 }, { voice ("quality"), 0 }, { voice ("warmth"), 60 }, { ids::outGain, -8.6f } },
        [] (State& state)
        {
            content (state, 0, "Velvet Saw", nullptr, nullptr);
            content (state, 1, "Leaning Sine", nullptr, nullptr);
            content (state, 2, nullptr, nullptr, "Vinyl Haze");
            content (state, 3, nullptr, nullptr, "Amber Keys");
            Patch::writeFxOrder (state, { (int) Fx::phaser, (int) Fx::chorus, (int) Fx::delay, (int) Fx::reverb, (int) Fx::drive, (int) Fx::eq, (int) Fx::comp, (int) Fx::width });
            macros (state, { "Open", "Flutter", "Worn", "Dust", "Echo", "Space" });
            for (int on : { 0, 1, 3 }) route (state, srcLfo + 0, s (on, "fine"), 12, true);
            route (state, srcLfo + 1, s (0, "level"), 28, true);
            route (state, srcLfo + 1, s (1, "level"), -34, true);
            route (state, srcEnv + 1, f (0, "cutoff"), 14);
            route (state, srcVelocity, f (0, "cutoff"), 14);
            route (state, srcVelocity, s (3, "level"), 14);
            route (state, srcWheel, f (0, "cutoff"), 24);
            route (state, srcWheel, l (0, "rate"), 22);
            route (state, srcWheel, fx (Fx::chorus, "mix"), 40);
            route (state, srcWheel, fx (Fx::delay, "mix"), 22);
            route (state, srcMacro + 0, f (0, "cutoff"), 40);
            route (state, srcMacro + 1, l (0, "rate"), 22);
            route (state, srcMacro + 1, fx (Fx::chorus, "rate"), 32);
            route (state, srcMacro + 1, fx (Fx::chorus, "mix"), 55);
            route (state, srcMacro + 2, fx (Fx::drive, "amount"), 72);
            route (state, srcMacro + 2, fx (Fx::eq, "highgain"), -30);
            route (state, srcMacro + 3, s (2, "level"), 100);
            route (state, srcMacro + 4, fx (Fx::delay, "mix"), 45);
            route (state, srcMacro + 5, fx (Fx::reverb, "mix"), 48);
        });

    // reeds in hollow wood: breath starts each note, a comb in tune with the key keeps the odd partials, then a filter that opens
    manager.addFactoryPreset ("Hollow Season", "Pads", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "level"), 62 }, { s (0, "pos"), 32 }, { s (0, "unison"), 3 }, { s (0, "detune"), 26 }, { s (0, "blend"), 85 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::spectral) }, { s (1, "level"), 46 }, { s (1, "pos"), 14 }, { s (1, "fine"), 4 }, { s (1, "unison"), 2 }, { s (1, "detune"), 22 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::spectral) }, { s (2, "oct"), 1 }, { s (2, "level"), 0 }, { s (2, "pos"), 0 }, { s (2, "route"), is (Route::direct) },
        { f (0, "type"), is (FilterType::combMinus) }, { f (0, "cutoff"), 261.6f }, { f (0, "keys"), 100 }, { f (0, "reso"), 35 }, { f (0, "mix"), 30 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low24) }, { f (1, "from"), 1 }, { f (1, "cutoff"), 380 }, { f (1, "keys"), 50 }, { f (1, "reso"), 16 },
        { e (0, "a"), 170 }, { e (0, "s"), 100 }, { e (0, "r"), 1100 }, { e (1, "a"), 350 }, { e (1, "d"), 1900 }, { e (1, "s"), 50 }, { e (1, "r"), 900 }, { e (2, "a"), 40 }, { e (2, "d"), 700 }, { e (2, "s"), 0 }, { e (2, "r"), 300 },
        { l (0, "shape"), is (LfoShape::sine) }, { l (0, "sync"), 0 }, { l (0, "rate"), 0.31f }, { l (1, "shape"), is (LfoShape::drift) }, { l (1, "sync"), 0 }, { l (1, "rate"), 0.5f }, { l (2, "shape"), is (LfoShape::drift) }, { l (2, "sync"), 0 }, { l (2, "rate"), 0.16f }, { l (2, "stereo"), 60 }, { l (3, "shape"), is (LfoShape::drift) }, { l (3, "sync"), 0 }, { l (3, "rate"), 1.8f },
        { fx (Fx::chorus, "on"), 1 }, { fx (Fx::chorus, "type"), vintage }, { fx (Fx::chorus, "rate"), 0.6f }, { fx (Fx::chorus, "depth"), 40 }, { fx (Fx::chorus, "delay"), 4 }, { fx (Fx::chorus, "mix"), 40 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), chamber }, { fx (Fx::reverb, "decay"), 3 }, { fx (Fx::reverb, "size"), 78 }, { fx (Fx::reverb, "predelay"), 18 }, { fx (Fx::reverb, "tone"), 5 }, { fx (Fx::reverb, "mix"), 9 }, { fx (Fx::reverb, "duck"), 10 }, { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 100 }, { fx (Fx::width, "mono"), 180 },
        { macro (0), 50 }, { macro (1), 35 }, { macro (2), 35 }, { macro (3), 25 }, { macro (4), 35 },
        { voice ("voices"), 8 }, { voice ("vel"), 50 }, { voice ("drift"), 32 }, { voice ("spread"), 25 }, { voice ("quality"), 0 }, { voice ("warmth"), 40 }, { ids::outGain, -9.4f } },
        [] (State& state)
        {
            content (state, 0, "Hollow Reed", nullptr, nullptr);
            content (state, 1, nullptr, "Reed Garden", nullptr);
            content (state, 2, nullptr, "Hollow Pipe", nullptr);
            macros (state, { "Open", "Reed", "Hollow", "Breath", "Space" });
            route (state, srcLfo + 0, s (1, "pos"), 18, true);
            route (state, srcLfo + 1, f (0, "cutoff"), 0.9f, true);
            route (state, srcLfo + 2, f (1, "cutoff"), 9, true);
            route (state, srcLfo + 2, s (0, "pos"), 16, true);
            route (state, srcLfo + 3, s (0, "level"), 30, true);
            route (state, srcLfo + 3, s (1, "level"), -30, true);
            route (state, srcLfo + 3, f (1, "cutoff"), 9, true);
            route (state, srcEnv + 1, f (1, "cutoff"), 14);
            route (state, srcEnv + 2, s (2, "level"), 38);
            route (state, srcVelocity, f (1, "cutoff"), 15);
            route (state, srcVelocity, s (0, "pos"), 32);
            route (state, srcVelocity, s (1, "level"), 16);
            route (state, srcWheel, f (1, "cutoff"), 16);
            route (state, srcWheel, s (2, "level"), 36);
            route (state, srcWheel, f (0, "mix"), 40);
            route (state, srcMacro + 0, f (1, "cutoff"), 42);
            route (state, srcMacro + 1, s (0, "pos"), 70);
            route (state, srcMacro + 1, s (1, "pos"), 60);
            route (state, srcMacro + 1, s (1, "level"), 36);
            route (state, srcMacro + 1, ids::outGain, -4);
            route (state, srcMacro + 2, f (0, "mix"), 65);
            route (state, srcMacro + 2, f (0, "reso"), 50);
            route (state, srcMacro + 2, ids::outGain, -8);
            route (state, srcMacro + 3, s (2, "level"), 70);
            route (state, srcMacro + 3, ids::outGain, -2);
            route (state, srcMacro + 4, fx (Fx::reverb, "mix"), 50);
        });

    // a dark sky of metal: sheets bent out of tune that groan as their filter swings, rings, and a low current, on a slow drawn path
    manager.addFactoryPreset ("Iron Dusk", "Pads", List {
        { s (0, "type"), is (SourceType::spectral) }, { s (0, "level"), 74 }, { s (0, "pos"), 74 }, { s (0, "unison"), 2 }, { s (0, "detune"), 30 }, { s (0, "w1t"), is (Warp::stretch) }, { s (0, "w1"), 10 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "level"), 60 }, { s (1, "pos"), 25 }, { s (1, "w1t"), is (Warp::ringD) }, { s (1, "w1"), 15 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::sample) }, { s (2, "root"), 36 }, { s (2, "oct"), -1 }, { s (2, "pos"), 20 }, { s (2, "loop"), 2 }, { s (2, "lstart"), 20 }, { s (2, "lend"), 85 }, { s (2, "level"), 58 }, { s (2, "route"), is (Route::filter2) },
        { s (3, "type"), is (SourceType::spectral) }, { s (3, "semi"), 6 }, { s (3, "pos"), 40 }, { s (3, "level"), 70 },
        { f (0, "type"), is (FilterType::low24) }, { f (0, "cutoff"), 320 }, { f (0, "keys"), 40 }, { f (0, "reso"), 38 }, { f (0, "drive"), 25 }, { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low24) }, { f (1, "cutoff"), 520 }, { f (1, "reso"), 14 },
        { e (0, "a"), 700 }, { e (0, "s"), 100 }, { e (0, "r"), 2600 }, { l (0, "shape"), is (LfoShape::drift) }, { l (0, "sync"), 0 }, { l (0, "rate"), 0.5f }, { l (0, "stereo"), 45 }, { l (1, "shape"), is (LfoShape::drift) }, { l (1, "sync"), 0 }, { l (1, "rate"), 0.11f }, { l (2, "shape"), is (LfoShape::drift) }, { l (2, "sync"), 0 }, { l (2, "rate"), 1.4f },
        { ids::blend ("on"), 1 }, { ids::blend ("path"), is (PathType::drawn) }, { ids::blend ("div"), div ("4 bars") }, { ids::blend ("offset"), 12 }, { ids::blend ("smooth"), 80 }, { ids::blend ("focus"), 38 }, { ids::blend ("cx"), 0.5f }, { ids::blend ("cy"), 0.8f },
        { fx (Fx::drive, "on"), 1 }, { fx (Fx::drive, "type"), is (DriveType::fold) }, { fx (Fx::drive, "amount"), 8 }, { fx (Fx::drive, "tone"), -10 },
        { fx (Fx::chorus, "on"), 1 }, { fx (Fx::chorus, "type"), ensemble }, { fx (Fx::chorus, "rate"), 0.25f }, { fx (Fx::chorus, "depth"), 42 }, { fx (Fx::chorus, "delay"), 12 }, { fx (Fx::chorus, "mix"), 32 },
        { fx (Fx::phaser, "on"), 1 }, { fx (Fx::phaser, "rate"), 0.05f }, { fx (Fx::phaser, "depth"), 70 }, { fx (Fx::phaser, "centre"), 1100 }, { fx (Fx::phaser, "feedback"), 48 }, { fx (Fx::phaser, "mix"), 30 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), cathedral }, { fx (Fx::reverb, "decay"), 8 }, { fx (Fx::reverb, "size"), 95 }, { fx (Fx::reverb, "predelay"), 45 }, { fx (Fx::reverb, "tone"), -10 }, { fx (Fx::reverb, "mix"), 9 }, { fx (Fx::reverb, "duck"), 20 }, { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 105 }, { fx (Fx::width, "mono"), 160 },
        { macro (0), 45 }, { macro (1), 25 }, { macro (2), 40 }, { macro (3), 20 }, { macro (4), 40 },
        { voice ("voices"), 8 }, { voice ("vel"), 45 }, { voice ("drift"), 30 }, { voice ("spread"), 30 }, { voice ("quality"), 0 }, { voice ("warmth"), 45 }, { ids::outGain, -6 } },
        [] (State& state)
        {
            content (state, 0, nullptr, "Iron Sheet", nullptr);
            content (state, 1, "Ring Sheet", nullptr, nullptr);
            content (state, 2, nullptr, nullptr, "Deep Current");
            content (state, 3, nullptr, "Bowed Glass", nullptr);
            path (state, { { 0.25f, 0.3f }, { 0.52f, 0.45f }, { 0.74f, 0.28f }, { 0.6f, 0.6f }, { 0.48f, 0.76f }, { 0.36f, 0.55f } });
            macros (state, { "Open", "Metal", "Dread", "Rust", "Space" });
            route (state, srcLfo + 0, f (0, "cutoff"), 18, true);
            route (state, srcLfo + 0, s (0, "pos"), 20, true);
            route (state, srcLfo + 1, s (1, "w1"), 25, true);
            route (state, srcLfo + 1, f (1, "cutoff"), 10, true);
            route (state, srcLfo + 2, s (0, "level"), 26, true);
            route (state, srcLfo + 2, s (1, "level"), -26, true);
            route (state, srcVelocity, f (0, "cutoff"), 14);
            route (state, srcWheel, f (0, "cutoff"), 25);
            route (state, srcWheel, s (0, "w1"), 30);
            route (state, srcWheel, s (1, "w1"), 60);
            route (state, srcMacro + 0, f (0, "cutoff"), 42);
            route (state, srcMacro + 1, s (0, "w1"), 55);
            route (state, srcMacro + 1, s (1, "w1"), 60);
            route (state, srcMacro + 1, s (1, "pos"), 45);
            route (state, srcMacro + 2, s (2, "level"), 36);
            route (state, srcMacro + 2, f (1, "cutoff"), 14);
            route (state, srcMacro + 3, fx (Fx::drive, "amount"), 85);
            route (state, srcMacro + 3, fx (Fx::drive, "tone"), 14);
            route (state, srcMacro + 4, fx (Fx::reverb, "mix"), 50);
        });

    // light behind the note: a soft voice in the dark, then a halo of grains and a fifth come up over seconds, and the room climbs with them
    manager.addFactoryPreset ("Second Sunrise", "Pads", List {
        { s (0, "type"), is (SourceType::spectral) }, { s (0, "level"), 62 }, { s (0, "pos"), 6 }, { s (0, "unison"), 3 }, { s (0, "detune"), 24 }, { s (0, "blend"), 85 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::granular) }, { s (1, "oct"), 1 }, { s (1, "level"), 20 }, { s (1, "pos"), 45 }, { s (1, "size"), 300 }, { s (1, "spray"), 40 }, { s (1, "grains"), 10 }, { s (1, "route"), is (Route::filter2) },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::spectral) }, { s (2, "oct"), 1 }, { s (2, "semi"), 7 }, { s (2, "level"), 0 }, { s (2, "pos"), 0 }, { s (2, "unison"), 2 }, { s (2, "detune"), 18 }, { s (2, "route"), is (Route::filter2) },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 170 }, { f (0, "keys"), 45 }, { f (0, "reso"), 16 }, { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low12) }, { f (1, "cutoff"), 140 }, { f (1, "keys"), 40 }, { f (1, "reso"), 16 },
        { e (0, "a"), 280 }, { e (0, "s"), 100 }, { e (0, "r"), 2200 }, { e (1, "a"), 2600 }, { e (1, "d"), 1 }, { e (1, "s"), 100 }, { e (1, "r"), 3000 },
        { l (0, "shape"), is (LfoShape::drift) }, { l (0, "sync"), 0 }, { l (0, "rate"), 0.24f }, { l (1, "shape"), is (LfoShape::drift) }, { l (1, "sync"), 0 }, { l (1, "rate"), 0.9f }, { l (2, "shape"), is (LfoShape::drift) }, { l (2, "sync"), 0 }, { l (2, "rate"), 1.5f },
        { fx (Fx::chorus, "on"), 1 }, { fx (Fx::chorus, "type"), ensemble }, { fx (Fx::chorus, "rate"), 0.35f }, { fx (Fx::chorus, "depth"), 42 }, { fx (Fx::chorus, "delay"), 12 }, { fx (Fx::chorus, "mix"), 38 },
        { fx (Fx::delay, "on"), 1 }, { fx (Fx::delay, "type"), cloud }, { fx (Fx::delay, "div"), div ("1/4") }, { fx (Fx::delay, "feedback"), 60 }, { fx (Fx::delay, "tone"), 0 }, { fx (Fx::delay, "width"), 90 }, { fx (Fx::delay, "mix"), 16 }, { fx (Fx::delay, "duck"), 15 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), halo }, { fx (Fx::reverb, "decay"), 7 }, { fx (Fx::reverb, "size"), 88 }, { fx (Fx::reverb, "tone"), 10 }, { fx (Fx::reverb, "mix"), 9 }, { fx (Fx::reverb, "duck"), 10 }, { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 100 }, { fx (Fx::width, "mono"), 160 },
        { macro (0), 45 }, { macro (1), 50 }, { macro (2), 25 }, { macro (3), 10 }, { macro (4), 45 },
        { voice ("voices"), 8 }, { voice ("vel"), 45 }, { voice ("drift"), 20 }, { voice ("spread"), 30 }, { voice ("quality"), 0 }, { voice ("warmth"), 35 }, { ids::outGain, -4.2f } },
        [] (State& state)
        {
            content (state, 0, nullptr, "Silk Bows", nullptr);
            content (state, 1, nullptr, nullptr, "Far Choir");
            content (state, 2, nullptr, "Octave Lights", nullptr);
            macros (state, { "Open", "Halo", "Fifth", "Swell", "Space" });
            route (state, srcEnv + 1, f (0, "cutoff"), 36);
            route (state, srcEnv + 1, f (1, "cutoff"), 66);
            route (state, srcEnv + 1, s (0, "pos"), 50);
            route (state, srcEnv + 1, s (1, "level"), 14);
            route (state, srcEnv + 1, s (2, "level"), 8);
            route (state, srcLfo + 0, s (0, "pos"), 14, true);
            route (state, srcLfo + 1, s (2, "level"), 14, true);
            route (state, srcLfo + 2, s (0, "level"), 24, true);
            route (state, srcLfo + 2, s (1, "level"), -20, true);
            route (state, srcVelocity, f (0, "cutoff"), 15);
            route (state, srcWheel, s (1, "level"), 28);
            route (state, srcWheel, s (2, "level"), 44);
            route (state, srcWheel, s (2, "pos"), 36);
            route (state, srcWheel, f (0, "cutoff"), 15);
            route (state, srcWheel, ids::outGain, -6);
            route (state, srcMacro + 0, f (0, "cutoff"), 38);
            route (state, srcMacro + 1, s (1, "level"), 78);
            route (state, srcMacro + 1, ids::outGain, -5);
            route (state, srcMacro + 2, s (2, "level"), 92);
            route (state, srcMacro + 2, s (2, "pos"), 20);
            route (state, srcMacro + 2, ids::outGain, -8);
            route (state, srcMacro + 3, e (0, "a"), 22);
            route (state, srcMacro + 3, e (1, "a"), 10);
            route (state, srcMacro + 4, fx (Fx::reverb, "mix"), 50);
        });

    // four digital waves, each in its own corner of the map and of the room: the needle carries every note round the listener, harder ones start further on
    manager.addFactoryPreset ("Compass Rose", "Pads", List {
        { s (0, "type"), is (SourceType::wavetable) }, { s (0, "level"), 74 }, { s (0, "pos"), 34 }, { s (0, "pan"), -80 }, { s (0, "w1t"), is (Warp::bend) },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "level"), 72 }, { s (1, "pos"), 14 }, { s (1, "fine"), 4 }, { s (1, "pan"), 80 }, { s (1, "w1t"), is (Warp::mirror) },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::wavetable) }, { s (2, "level"), 74 }, { s (2, "pos"), 45 }, { s (2, "fine"), -4 }, { s (2, "pan"), 50 }, { s (2, "w1t"), is (Warp::bend) },
        { s (3, "on"), 1 }, { s (3, "type"), is (SourceType::wavetable) }, { s (3, "level"), 70 }, { s (3, "pos"), 35 }, { s (3, "pan"), -50 }, { s (3, "w1t"), is (Warp::sync) },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 580 }, { f (0, "keys"), 45 }, { f (0, "reso"), 12 },
        { e (0, "a"), 60 }, { e (0, "s"), 100 }, { e (0, "r"), 1200 }, { e (1, "a"), 5 }, { e (1, "d"), 900 }, { e (1, "s"), 30 }, { e (1, "r"), 900 },
        { l (0, "shape"), is (LfoShape::drift) }, { l (0, "sync"), 0 }, { l (0, "rate"), 1.6f },
        { ids::blend ("on"), 1 }, { ids::blend ("mode"), is (BlendMode::vector) }, { ids::blend ("path"), is (PathType::circle) }, { ids::blend ("div"), div ("2 bars") }, { ids::blend ("offset"), 8 }, { ids::blend ("focus"), 58 }, { ids::blend ("wander"), 10 }, { ids::blend ("follow"), is (Follow::velocity) },
        { fx (Fx::chorus, "on"), 1 }, { fx (Fx::chorus, "type"), ensemble }, { fx (Fx::chorus, "rate"), 0.4f }, { fx (Fx::chorus, "depth"), 42 }, { fx (Fx::chorus, "delay"), 9 }, { fx (Fx::chorus, "mix"), 26 }, { fx (Fx::delay, "on"), 1 }, { fx (Fx::delay, "type"), clean }, { fx (Fx::delay, "div"), div ("1/8 D") }, { fx (Fx::delay, "feedback"), 42 }, { fx (Fx::delay, "tone"), -25 }, { fx (Fx::delay, "width"), 100 }, { fx (Fx::delay, "mix"), 16 }, { fx (Fx::delay, "duck"), 25 },
        { fx (Fx::reverb, "on"), 1 }, { fx (Fx::reverb, "type"), plate }, { fx (Fx::reverb, "decay"), 3.6f }, { fx (Fx::reverb, "size"), 75 }, { fx (Fx::reverb, "predelay"), 20 }, { fx (Fx::reverb, "mix"), 8 }, { fx (Fx::reverb, "duck"), 20 }, { fx (Fx::width, "on"), 1 }, { fx (Fx::width, "width"), 100 }, { fx (Fx::width, "mono"), 140 },
        { macro (0), 50 }, { macro (1), 35 }, { macro (2), 12 }, { macro (3), 40 }, { macro (4), 35 },
        { voice ("voices"), 8 }, { voice ("vel"), 45 }, { voice ("drift"), 16 }, { voice ("spread"), 20 }, { voice ("warmth"), 40 }, { ids::outGain, -6.5f } },
        [] (State& state)
        {
            content (state, 0, "Glass Ratio", nullptr, nullptr);
            content (state, 1, "Tower Glass", nullptr, nullptr);
            content (state, 2, "Harmonic Climb", nullptr, nullptr);
            content (state, 3, "Chip Steps", nullptr, nullptr);
            macros (state, { "Open", "Scatter", "Twist", "Wide", "Space" });
            for (int i = 0; i < kNumSources; ++i) { route (state, srcMacro + 2, s (i, "w1"), 42); route (state, srcWheel, s (i, "w1"), 25); }
            route (state, srcLfo + 0, f (0, "cutoff"), 14, true);
            route (state, srcEnv + 1, f (0, "cutoff"), 22);
            route (state, srcVelocity, f (0, "cutoff"), 14);
            route (state, srcMacro + 0, f (0, "cutoff"), 40);
            route (state, srcMacro + 1, ids::blend ("offset"), 62);
            route (state, srcMacro + 1, ids::blend ("wander"), 60);
            route (state, srcMacro + 3, fx (Fx::chorus, "mix"), 70);
            route (state, srcMacro + 4, fx (Fx::reverb, "mix"), 50);
        });
}

} // namespace stsynth::presets
