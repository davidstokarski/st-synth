#include "Kit.h"

/*  Places rather than tones: something near, something far, and slow weather between them. Recordings without pitch loop from a random
    spot, so that the notes of a chord do not play the same piece of them at once. The slow movements run at speeds that have nothing to
    do with each other or with the song: a chord held for minutes does not come round again. */

namespace stsynth::presets
{

static juce::String x (Fx effect, const char* p) { return ids::fx (effect, p); }

/** An LFO that nothing starts again. */
struct Roaming { int lfo; LfoShape shape; const char* division; float hz, stereo; bool each; };
/** With the song, the same for all voices. */
static Roaming tide (int lfo, LfoShape shape, const char* division, float stereo = 0.0f) { return { lfo, shape, division, 0.0f, stereo, false }; }
/** At a speed of its own (Hz), the same for all voices. */
static Roaming tide (int lfo, LfoShape shape, float hz, float stereo = 0.0f) { return { lfo, shape, nullptr, hz, stereo, false }; }
/** Every voice wanders by itself. */
static Roaming stray (int lfo, float hz) { return { lfo, LfoShape::drift, nullptr, hz, 0.0f, true }; }

static List with (List list, std::initializer_list<Roaming> lfos)
{
    for (auto& r : lfos)
    {
        for (auto& p : List { { l (r.lfo, "shape"), is (r.shape) }, { l (r.lfo, "mode"), is (LfoMode::free) }, { l (r.lfo, "voice"), r.each ? 1.0f : 0.0f }, { l (r.lfo, "stereo"), r.stereo } }) list.push_back (p);
        if (r.division != nullptr) list.push_back ({ l (r.lfo, "div"), div (r.division) });
        else for (auto& p : List { { l (r.lfo, "sync"), 0 }, { l (r.lfo, "rate"), r.hz } }) list.push_back (p);
    }
    return list;
}

void addTextures (st::PresetManager& manager)
{
    // dust, wind and dusk go round the listener in opposite directions, and in the gusts the wind finds a gap and whistles
    manager.addFactoryPreset ("Turning Wind", "Textures", with ({
        { s (0, "type"), is (SourceType::granular) }, { s (0, "pos"), 45 }, { s (0, "size"), 170 }, { s (0, "spray"), 42 }, { s (0, "grains"), 10 }, { s (0, "detune"), 12 }, { s (0, "level"), 74 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::spectral) }, { s (1, "pos"), 45 }, { s (1, "unison"), 2 }, { s (1, "detune"), 18 }, { s (1, "level"), 62 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::sample) }, { s (2, "route"), is (Route::direct) }, { s (2, "keys"), 0 }, { s (2, "loop"), is (Loop::pingPong) }, { s (2, "pos"), 20 }, { s (2, "lstart"), 15 }, { s (2, "lend"), 88 }, { s (2, "level"), 0 },
        { s (3, "on"), 1 }, { s (3, "type"), is (SourceType::spectral) }, { s (3, "route"), is (Route::filter2) }, { s (3, "pos"), 30 }, { s (3, "w1t"), is (Warp::smear) }, { s (3, "w1"), 35 }, { s (3, "level"), 72 },
        { ids::sub ("on"), 1 }, { ids::sub ("level"), 30 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 280 }, { f (0, "reso"), 14 }, { f (0, "keys"), 30 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::band12) }, { f (1, "cutoff"), 1000 }, { f (1, "reso"), 34 }, { f (1, "keys"), 40 },
        { e (0, "a"), 300 }, { e (0, "d"), 3000 }, { e (0, "s"), 88 }, { e (0, "r"), 3000 },
        { ids::blend ("on"), 1 }, { ids::blend ("path"), is (PathType::wander) }, { ids::blend ("div"), div ("2 bars") }, { ids::blend ("offset"), 18 }, { ids::blend ("focus"), 42 }, { ids::blend ("cx"), 0.56f }, { ids::blend ("cy"), 0.5f },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), is (ReverbType::nebula) }, { x (Fx::reverb, "decay"), 10.0f }, { x (Fx::reverb, "size"), 95 }, { x (Fx::reverb, "predelay"), 10 }, { x (Fx::reverb, "tone"), -5 }, { x (Fx::reverb, "mix"), 0 }, { x (Fx::reverb, "duck"), 15 },
        { x (Fx::eq, "on"), 1 }, { x (Fx::eq, "highgain"), -6 }, { x (Fx::eq, "highfreq"), 5000 },
        { ids::macro (0), 55 }, { ids::macro (1), 50 }, { ids::macro (2), 45 }, { ids::macro (3), 58 }, { ids::macro (4), 36 },
        { ids::voice ("voices"), 8 }, { ids::voice ("drift"), 28 }, { ids::voice ("spread"), 30 }, { ids::voice ("vel"), 45 }, { ids::voice ("warmth"), 32 }, { ids::voice ("quality"), 0 }, { x (Fx::width, "on"), 1 }, { x (Fx::width, "width"), 100 }, { x (Fx::width, "mono"), 160 }, { ids::outGain, -2 } },
        { stray (0, 0.09f), tide (1, LfoShape::sine, 0.043f), stray (2, 0.27f) }),
        [] (State& state)
        {
            content (state, 0, nullptr, nullptr, "Dust");
            content (state, 1, nullptr, "Solar Wind", nullptr);
            content (state, 2, nullptr, nullptr, "Field At Dusk");
            content (state, 3, nullptr, "Night Breath", nullptr);
            macros (state, { "Open", "Storm", "Grain", "Air", "Space" });
            route (state, srcLfo + 0, s (0, "pos"), 30, true);
            route (state, srcLfo + 0, f (0, "cutoff"), 14, true);
            route (state, srcLfo + 1, s (0, "pan"), 30, true);
            route (state, srcLfo + 1, s (3, "pan"), -36, true);
            route (state, srcLfo + 1, s (1, "pos"), 40, true);
            route (state, srcLfo + 1, s (3, "pos"), 30, true);
            route (state, srcLfo + 2, f (1, "cutoff"), 17, true);
            route (state, srcLfo + 2, s (3, "level"), 20, true);
            route (state, srcLfo + 2, s (1, "level"), 16, true);
            route (state, srcRandom, s (2, "pos"), 60);
            route (state, srcVelocity, f (0, "cutoff"), 22);
            route (state, srcMacro + 0, f (0, "cutoff"), 48);
            route (state, srcMacro + 1, s (2, "level"), 100);
            route (state, srcMacro + 1, s (1, "level"), -24);
            route (state, srcMacro + 1, s (3, "level"), -20);
            route (state, srcMacro + 2, s (0, "size"), -62);
            route (state, srcMacro + 2, s (0, "spray"), 60);
            route (state, srcMacro + 2, s (0, "detune"), 50);
            route (state, srcMacro + 2, s (1, "level"), -30);
            route (state, srcMacro + 2, s (3, "level"), -20);
            route (state, srcMacro + 2, s (0, "level"), 20);
            route (state, srcMacro + 3, x (Fx::eq, "highgain"), 42);
            route (state, srcMacro + 3, f (1, "reso"), 25);
            route (state, srcMacro + 4, x (Fx::reverb, "mix"), 62);
            route (state, srcWheel, ids::blend ("focus"), 35);
            route (state, srcWheel, f (0, "cutoff"), 15);
        });

    // a lake at night, from below: everything heavy; now and then the plate groans, and somebody far off sends a ping
    manager.addFactoryPreset ("Lake Floor", "Textures", with ({
        { s (0, "type"), is (SourceType::granular) }, { s (0, "root"), 36 }, { s (0, "oct"), -1 }, { s (0, "pos"), 40 }, { s (0, "size"), 280 }, { s (0, "spray"), 35 }, { s (0, "grains"), 8 }, { s (0, "detune"), 14 }, { s (0, "level"), 88 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::spectral) }, { s (1, "pos"), 40 }, { s (1, "unison"), 3 }, { s (1, "detune"), 16 }, { s (1, "w1t"), is (Warp::stretch) }, { s (1, "level"), 84 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::spectral) }, { s (2, "route"), is (Route::filter2) }, { s (2, "pos"), 35 }, { s (2, "w1t"), is (Warp::shift) }, { s (2, "w1"), 10 }, { s (2, "level"), 0 }, { s (2, "oct"), -1 },
        { s (3, "on"), 1 }, { s (3, "type"), is (SourceType::granular) }, { s (3, "route"), is (Route::direct) }, { s (3, "oct"), 3 }, { s (3, "pos"), 50 }, { s (3, "size"), 200 }, { s (3, "spray"), 20 }, { s (3, "grains"), 6 }, { s (3, "level"), 0 },
        { ids::sub ("on"), 1 }, { ids::sub ("level"), 40 },
        { f (0, "type"), is (FilterType::low24) }, { f (0, "cutoff"), 180 }, { f (0, "reso"), 26 }, { f (0, "drive"), 25 }, { f (0, "keys"), 25 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low12) }, { f (1, "cutoff"), 500 }, { f (1, "reso"), 34 },
        { e (0, "a"), 700 }, { e (0, "d"), 4000 }, { e (0, "s"), 90 }, { e (0, "r"), 3500 },
        { ids::blend ("on"), 1 }, { ids::blend ("path"), is (PathType::circle) }, { ids::blend ("div"), div ("8 bars") }, { ids::blend ("offset"), 8 }, { ids::blend ("focus"), 25 }, { ids::blend ("wander"), 30 },
        { x (Fx::drive, "on"), 1 }, { x (Fx::drive, "type"), is (DriveType::tape) }, { x (Fx::drive, "amount"), 12 }, { x (Fx::drive, "tone"), 20 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), is (ReverbType::cathedral) }, { x (Fx::reverb, "decay"), 9.0f }, { x (Fx::reverb, "size"), 95 }, { x (Fx::reverb, "predelay"), 20 }, { x (Fx::reverb, "tone"), -12 }, { x (Fx::reverb, "mix"), 0 }, { x (Fx::reverb, "duck"), 0 },
        { x (Fx::width, "on"), 1 }, { x (Fx::width, "width"), 110 }, { x (Fx::width, "mono"), 150 },
        { ids::macro (0), 48 }, { ids::macro (1), 40 }, { ids::macro (2), 30 }, { ids::macro (3), 30 }, { ids::macro (4), 50 }, { ids::macro (5), 60 },
        { x (Fx::eq, "on"), 1 }, { x (Fx::eq, "highgain"), 5 }, { x (Fx::eq, "highfreq"), 3500 }, { ids::voice ("voices"), 8 }, { ids::voice ("drift"), 30 }, { ids::voice ("vel"), 40 }, { ids::voice ("warmth"), 45 }, { ids::voice ("quality"), 0 }, { ids::outGain, -6.4f } },
        { stray (0, 0.12f), tide (1, LfoShape::sine, 0.037f), tide (2, LfoShape::drawn, 0.083f), tide (3, LfoShape::drawn, 0.13f) }),
        [] (State& state)
        {
            content (state, 0, nullptr, nullptr, "Deep Current");
            content (state, 1, nullptr, "Low Tide", nullptr);
            content (state, 2, nullptr, "Iron Sheet", nullptr);
            content (state, 3, nullptr, nullptr, "Singing Bowl");
            shape (state, 2, { { 0, 0.15f, 0 }, { 0.1f, 0.1f, 0.3f }, { 0.24f, 1, -0.3f }, { 0.42f, 0.45f, 0 }, { 0.5f, 0.75f, -0.2f }, { 0.72f, 0.05f, 0 }, { 1, 0.15f, 0 } });
            shape (state, 3, { { 0, 0, 0 }, { 0.22f, 0, 0 }, { 0.225f, 1, -0.55f }, { 0.6f, 0, 0 }, { 1, 0, 0 } });
            path (state, { { 0.5f, 0.12f }, { 0.88f, 0.5f }, { 0.5f, 0.88f }, { 0.12f, 0.5f } });
            macros (state, { "Open", "Groan", "Unrest", "Grit", "Space", "Ping" });
            route (state, srcLfo + 0, f (0, "cutoff"), 12, true);
            route (state, srcLfo + 0, s (2, "w1"), 12, true);
            route (state, srcLfo + 0, s (0, "pan"), 14, true);
            route (state, srcLfo + 1, s (0, "pos"), 28, true);
            route (state, srcLfo + 1, s (1, "pos"), 35, true);
            route (state, srcLfo + 2, s (2, "level"), 45, true);
            route (state, srcLfo + 2, s (2, "coarse"), 3, true);
            route (state, srcLfo + 2, f (1, "cutoff"), 40);
            route (state, srcLfo + 3, s (3, "level"), 42, true);
            route (state, srcRandom, s (3, "pan"), 40, true);
            route (state, srcVelocity, f (0, "cutoff"), 10);
            route (state, srcMacro + 0, f (0, "cutoff"), 50);
            route (state, srcMacro + 1, s (2, "level"), 66);
            route (state, srcMacro + 2, s (0, "detune"), 65);
            route (state, srcMacro + 2, s (1, "detune"), 65);
            route (state, srcMacro + 2, s (1, "w1"), 55);
            route (state, srcMacro + 3, x (Fx::drive, "amount"), 88);
            route (state, srcMacro + 4, x (Fx::reverb, "mix"), 65);
            route (state, srcMacro + 5, s (3, "level"), 56);
            route (state, srcWheel, f (0, "cutoff"), 22);
            route (state, srcMacro + 2, s (0, "spray"), 40);
        });

    // rain close to the glass, and behind it an old set whose dial somebody turns: hiss, a voice, and for a moment an orchestra
    manager.addFactoryPreset ("Window Radio", "Textures", with ({
        { s (0, "type"), is (SourceType::sample) }, { s (0, "keys"), 0 }, { s (0, "loop"), is (Loop::forward) }, { s (0, "pos"), 5 }, { s (0, "lstart"), 8 }, { s (0, "lend"), 88 }, { s (0, "level"), 14 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::granular) }, { s (1, "route"), is (Route::filter2) }, { s (1, "pos"), 45 }, { s (1, "size"), 170 }, { s (1, "spray"), 26 }, { s (1, "grains"), 9 }, { s (1, "detune"), 16 }, { s (1, "level"), 84 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::sample) }, { s (2, "route"), is (Route::filter2) }, { s (2, "keys"), 0 }, { s (2, "loop"), is (Loop::forward) }, { s (2, "pos"), 5 }, { s (2, "lstart"), 6 }, { s (2, "lend"), 94 }, { s (2, "level"), 15 },
        { s (3, "on"), 1 }, { s (3, "type"), is (SourceType::spectral) }, { s (3, "route"), is (Route::filter2) }, { s (3, "pos"), 40 }, { s (3, "w1t"), is (Warp::shift) }, { s (3, "w1"), 22 }, { s (3, "w2t"), is (Warp::ringSub) }, { s (3, "w2"), 35 }, { s (3, "level"), 40 },
        { ids::sub ("on"), 1 }, { ids::sub ("oct"), 0 }, { ids::sub ("level"), 26 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 2400 }, { f (0, "reso"), 8 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::band24) }, { f (1, "cutoff"), 300 }, { f (1, "reso"), 42 }, { f (1, "drive"), 25 },
        { e (0, "a"), 500 }, { e (0, "d"), 3000 }, { e (0, "s"), 92 }, { e (0, "r"), 2000 },
        { ids::blend ("on"), 1 }, { ids::blend ("path"), is (PathType::drawn) }, { ids::blend ("div"), div ("4 bars") }, { ids::blend ("offset"), 10 }, { ids::blend ("smooth"), 25 }, { ids::blend ("focus"), 34 },
        { l (0, "smooth"), 6 },
        { x (Fx::delay, "on"), 1 }, { x (Fx::delay, "type"), is (DelayType::bucket) }, { x (Fx::delay, "div"), div ("1/8 D") }, { x (Fx::delay, "feedback"), 48 }, { x (Fx::delay, "tone"), 5 }, { x (Fx::delay, "width"), 80 }, { x (Fx::delay, "mix"), 0 }, { x (Fx::delay, "duck"), 0 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), is (ReverbType::chamber) }, { x (Fx::reverb, "decay"), 2.8f }, { x (Fx::reverb, "size"), 58 }, { x (Fx::reverb, "predelay"), 12 }, { x (Fx::reverb, "tone"), 5 }, { x (Fx::reverb, "mix"), 0 }, { x (Fx::reverb, "duck"), 0 },
        { x (Fx::width, "on"), 1 }, { x (Fx::width, "width"), 105 }, { x (Fx::width, "mono"), 180 },
        { ids::macro (0), 42 }, { ids::macro (1), 74 }, { ids::macro (2), 40 }, { ids::macro (3), 50 }, { ids::macro (4), 18 }, { ids::macro (5), 26 },
        { ids::voice ("voices"), 8 }, { ids::voice ("drift"), 24 }, { ids::voice ("spread"), 30 }, { ids::voice ("vel"), 40 }, { ids::voice ("warmth"), 35 }, { ids::voice ("quality"), 0 }, { x (Fx::eq, "on"), 1 }, { x (Fx::eq, "midfreq"), 3400 }, { x (Fx::eq, "midq"), 0.7f }, { x (Fx::eq, "midgain"), -3.5f }, { ids::outGain, -5.6f } },
        { tide (0, LfoShape::steps, 0.33f), stray (1, 0.5f), tide (2, LfoShape::sine, 0.06f) }),
        [] (State& state)
        {
            content (state, 0, nullptr, nullptr, "Rain Glass");
            content (state, 1, nullptr, nullptr, "Tape Strings");
            content (state, 2, nullptr, nullptr, "Vinyl Haze");
            content (state, 3, nullptr, "Whisper Room", nullptr);
            path (state, { { 0.2f, 0.28f }, { 0.55f, 0.2f }, { 0.78f, 0.45f }, { 0.7f, 0.8f }, { 0.4f, 0.7f }, { 0.22f, 0.75f } });
            macros (state, { "Tune", "Rain", "Static", "Ghost", "Echo", "Space" });
            route (state, srcLfo + 0, f (1, "cutoff"), 19, true);              // the hand on the dial: where the orchestra is, the hiss is not
            route (state, srcLfo + 0, s (1, "level"), 30, true);
            route (state, srcLfo + 0, s (2, "level"), -22, true);
            route (state, srcLfo + 1, s (3, "pos"), 45, true);
            route (state, srcLfo + 1, s (3, "w1"), 14, true);
            route (state, srcLfo + 1, s (3, "pan"), 30, true);
            route (state, srcLfo + 2, s (1, "pos"), 20, true);
            route (state, srcLfo + 2, f (0, "cutoff"), 8, true);
            for (int k : { 0, 2 }) route (state, srcRandom, s (k, "pos"), 65);
            route (state, srcVelocity, s (1, "level"), 20);
            route (state, srcVelocity, f (0, "cutoff"), 25);
            route (state, srcVelocity, s (3, "level"), -14);
            route (state, srcLfo + 0, f (1, "reso"), 20, true);
            route (state, srcLfo + 1, s (3, "level"), 22, true);
            route (state, srcMacro + 0, f (1, "cutoff"), 34);
            route (state, srcMacro + 1, s (0, "level"), 86);
            route (state, srcMacro + 1, f (0, "cutoff"), 30);
            route (state, srcMacro + 2, s (2, "level"), 85);
            route (state, srcMacro + 3, s (3, "level"), 60);
            route (state, srcMacro + 4, x (Fx::delay, "mix"), 50);
            route (state, srcMacro + 5, x (Fx::reverb, "mix"), 62);
            route (state, srcWheel, f (1, "cutoff"), 22);
            route (state, srcWheel, ids::outGain, 6);
        });

    // light on old ice, and a mile of dark water under it: bowed glass that stretches until it is no harmony any more
    manager.addFactoryPreset ("Glacier Song", "Textures", with ({
        { s (0, "type"), is (SourceType::spectral) }, { s (0, "oct"), 1 }, { s (0, "pos"), 30 }, { s (0, "unison"), 3 }, { s (0, "detune"), 16 }, { s (0, "w1t"), is (Warp::stretch) }, { s (0, "w1"), 0 }, { s (0, "level"), 80 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::spectral) }, { s (1, "oct"), 1 }, { s (1, "pos"), 36 }, { s (1, "unison"), 2 }, { s (1, "detune"), 12 }, { s (1, "w1t"), is (Warp::stretch) }, { s (1, "w1"), 0 }, { s (1, "level"), 70 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::granular) }, { s (2, "pos"), 55 }, { s (2, "size"), 230 }, { s (2, "spray"), 34 }, { s (2, "grains"), 8 }, { s (2, "level"), 82 },
        { s (3, "on"), 1 }, { s (3, "type"), is (SourceType::granular) }, { s (3, "route"), is (Route::filter2) }, { s (3, "oct"), 2 }, { s (3, "pos"), 40 }, { s (3, "size"), 60 }, { s (3, "spray"), 85 }, { s (3, "grains"), 5 }, { s (3, "level"), 0 },
        { ids::sub ("on"), 1 }, { ids::sub ("level"), 26 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 640 }, { f (0, "reso"), 8 }, { f (0, "keys"), 40 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::high12) }, { f (1, "cutoff"), 1500 }, { f (1, "reso"), 10 },
        { e (0, "a"), 650 }, { e (0, "d"), 3000 }, { e (0, "s"), 85 }, { e (0, "r"), 4200 },
        { ids::blend ("on"), 1 }, { ids::blend ("path"), is (PathType::eight) }, { ids::blend ("div"), div ("8 bars") }, { ids::blend ("offset"), 18 }, { ids::blend ("focus"), 42 }, { ids::blend ("wander"), 25 },
        { x (Fx::chorus, "on"), 1 }, { x (Fx::chorus, "type"), is (ChorusType::ensemble) }, { x (Fx::chorus, "rate"), 0.13f }, { x (Fx::chorus, "depth"), 40 }, { x (Fx::chorus, "delay"), 15 }, { x (Fx::chorus, "mix"), 35 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), is (ReverbType::halo) }, { x (Fx::reverb, "decay"), 10.0f }, { x (Fx::reverb, "size"), 92 }, { x (Fx::reverb, "predelay"), 15 }, { x (Fx::reverb, "tone"), -14 }, { x (Fx::reverb, "mix"), 0 }, { x (Fx::reverb, "duck"), 10 },
        { x (Fx::width, "on"), 1 }, { x (Fx::width, "width"), 100 }, { x (Fx::width, "mono"), 180 },
        { ids::macro (0), 50 }, { ids::macro (1), 20 }, { ids::macro (2), 45 }, { ids::macro (3), 50 }, { ids::macro (4), 50 },
        { ids::voice ("voices"), 8 }, { ids::voice ("drift"), 24 }, { ids::voice ("spread"), 35 }, { ids::voice ("vel"), 45 }, { ids::voice ("warmth"), 38 }, { ids::voice ("quality"), 0 }, { ids::outGain, -6.5f } },
        { stray (0, 0.14f), tide (1, LfoShape::sine, 0.051f), stray (2, 0.33f) }),
        [] (State& state)
        {
            content (state, 0, nullptr, "Bowed Glass", nullptr);
            content (state, 1, nullptr, "Prism", nullptr);
            content (state, 2, nullptr, nullptr, "Singing Bowl");
            content (state, 3, nullptr, nullptr, "Rain Glass");
            path (state, { { 0.5f, 0.14f }, { 0.86f, 0.5f }, { 0.5f, 0.86f }, { 0.14f, 0.5f } });
            macros (state, { "Open", "Frost", "Crystals", "Space", "Depth" });
            route (state, srcLfo + 0, s (0, "pos"), 35, true);
            route (state, srcLfo + 0, f (0, "cutoff"), 11, true);
            route (state, srcLfo + 1, s (1, "pos"), 32, true);
            route (state, srcLfo + 1, s (0, "w1"), 4, true);
            route (state, srcLfo + 2, s (3, "level"), 30, true);
            route (state, srcLfo + 2, s (3, "pan"), 40, true);
            route (state, srcVelocity, f (0, "cutoff"), 12);
            route (state, srcMacro + 0, f (0, "cutoff"), 48);
            route (state, srcMacro + 1, s (0, "w1"), 60);
            route (state, srcMacro + 1, s (1, "w1"), 45);
            route (state, srcMacro + 1, s (0, "pos"), 35);
            route (state, srcMacro + 2, s (3, "level"), 90);
            route (state, srcMacro + 3, x (Fx::reverb, "mix"), 70);
            route (state, srcMacro + 4, ids::sub ("level"), 55);
            route (state, srcWheel, s (0, "w1"), 40);
            route (state, srcWheel, f (0, "cutoff"), 15);
        });

    // two bars upwards: air, a climbing row of harmonics, saws that flutter faster and faster, and the room grows with them
    manager.addFactoryPreset ("Steep Ascent", "Textures", List {
        { s (0, "type"), is (SourceType::granular) }, { s (0, "keys"), 0 }, { s (0, "pos"), 5 }, { s (0, "size"), 140 }, { s (0, "spray"), 14 }, { s (0, "grains"), 9 }, { s (0, "level"), 25 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "pos"), 4 }, { s (1, "unison"), 4 }, { s (1, "detune"), 22 }, { s (1, "level"), 74 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::wavetable) }, { s (2, "pos"), 60 }, { s (2, "unison"), 5 }, { s (2, "detune"), 22 }, { s (2, "blend"), 85 }, { s (2, "level"), 25 },
        { s (3, "on"), 1 }, { s (3, "type"), is (SourceType::spectral) }, { s (3, "route"), is (Route::direct) }, { s (3, "pos"), 55 }, { s (3, "unison"), 2 }, { s (3, "detune"), 20 }, { s (3, "level"), 0 },
        { f (0, "type"), is (FilterType::low24) }, { f (0, "cutoff"), 160 }, { f (0, "reso"), 22 }, { f (0, "drive"), 15 }, { f (0, "keys"), 20 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low24) }, { f (1, "cutoff"), 60 }, { f (1, "reso"), 0 }, { f (1, "mix"), 0 }, { f (1, "from"), 1 },
        { e (0, "a"), 500 }, { e (0, "ac"), 0 }, { e (0, "d"), 2000 }, { e (0, "s"), 100 }, { e (0, "r"), 1100 },
        { e (1, "a"), 4200 }, { e (1, "ac"), 45 }, { e (1, "d"), 2000 }, { e (1, "s"), 100 }, { e (1, "r"), 1100 },
        { l (0, "div"), div ("2 bars") }, { l (0, "mode"), is (LfoMode::envelope) }, { l (0, "voice"), 1 },
        { l (1, "shape"), is (LfoShape::sine) }, { l (1, "sync"), 0 }, { l (1, "rate"), 2.0f }, { l (1, "voice"), 0 }, { l (1, "stereo"), 30 },
        { l (2, "shape"), is (LfoShape::drift) }, { l (2, "sync"), 0 }, { l (2, "rate"), 0.31f },
        { x (Fx::drive, "on"), 1 }, { x (Fx::drive, "type"), is (DriveType::soft) }, { x (Fx::drive, "amount"), 5 },
        { x (Fx::phaser, "on"), 1 }, { x (Fx::phaser, "rate"), 0.12f }, { x (Fx::phaser, "depth"), 80 }, { x (Fx::phaser, "centre"), 1400 }, { x (Fx::phaser, "feedback"), 48 }, { x (Fx::phaser, "mix"), 32 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), is (ReverbType::nebula) }, { x (Fx::reverb, "decay"), 6.5f }, { x (Fx::reverb, "size"), 85 }, { x (Fx::reverb, "predelay"), 10 }, { x (Fx::reverb, "tone"), 0 }, { x (Fx::reverb, "mix"), 0 }, { x (Fx::reverb, "duck"), 20 },
        { x (Fx::width, "on"), 1 }, { x (Fx::width, "width"), 90 }, { x (Fx::width, "mono"), 220 },
        { ids::macro (0), 50 }, { ids::macro (1), 50 }, { ids::macro (2), 50 }, { ids::macro (3), 60 }, { ids::macro (4), 25 }, { ids::macro (5), 26 },
        { ids::voice ("voices"), 8 }, { ids::voice ("drift"), 20 }, { ids::voice ("vel"), 35 }, { ids::voice ("warmth"), 45 }, { ids::voice ("quality"), 0 }, { ids::voice ("bend"), 12 }, { ids::outGain, -8.5f } },
        [] (State& state)
        {
            content (state, 0, nullptr, nullptr, "Rising Air");
            content (state, 1, "Harmonic Climb", nullptr, nullptr);
            content (state, 2, "Night Saws", nullptr, nullptr);
            content (state, 3, nullptr, "Octave Lights", nullptr);
            shape (state, 0, { { 0, 0, 0.15f }, { 1, 1, 0 } });
            macros (state, { "Open", "Wind", "Saws", "Flutter", "Grit", "Space" });
            route (state, srcLfo + 0, s (0, "pos"), 72);
            route (state, srcLfo + 0, s (1, "pos"), 85);
            for (int k : { 1, 2, 3 }) route (state, srcLfo + 0, s (k, "coarse"), 12.5f);
            route (state, srcLfo + 0, f (0, "cutoff"), 42);
            route (state, srcLfo + 0, l (1, "rate"), 26);
            route (state, srcLfo + 0, x (Fx::reverb, "mix"), 14);
            route (state, srcLfo + 0, x (Fx::width, "width"), 22);
            route (state, srcLfo + 0, ids::outGain, -9);
            route (state, srcEnv + 1, s (3, "level"), 46);                     // the last half bar has light in it
            route (state, srcLfo + 1, f (1, "cutoff"), 96);
            route (state, srcLfo + 2, f (0, "cutoff"), 8, true);
            route (state, srcLfo + 2, s (3, "pos"), 30, true);
            route (state, srcVelocity, f (0, "cutoff"), 10);
            route (state, srcMacro + 0, f (0, "cutoff"), 32);
            route (state, srcMacro + 1, s (0, "level"), 72);
            route (state, srcMacro + 2, s (2, "level"), 72);
            route (state, srcMacro + 3, f (1, "mix"), 95);
            route (state, srcMacro + 4, x (Fx::drive, "amount"), 70);
            route (state, srcMacro + 5, x (Fx::reverb, "mix"), 55);
            for (int k : { 1, 2, 3 }) route (state, srcWheel, s (k, "coarse"), 12.5f);
        });

    // a microphone left in the grass, everything around it close enough to touch; behind the hill somebody plays, and the hill answers
    manager.addFactoryPreset ("Field Station", "Textures", with ({
        { s (0, "type"), is (SourceType::sample) }, { s (0, "route"), is (Route::filter2) }, { s (0, "keys"), 0 }, { s (0, "loop"), is (Loop::pingPong) }, { s (0, "pos"), 4 }, { s (0, "lstart"), 10 }, { s (0, "lend"), 90 }, { s (0, "level"), 33 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::granular) }, { s (1, "pos"), 35 }, { s (1, "size"), 240 }, { s (1, "spray"), 26 }, { s (1, "grains"), 8 }, { s (1, "level"), 40 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::granular) }, { s (2, "pos"), 50 }, { s (2, "size"), 300 }, { s (2, "spray"), 28 }, { s (2, "grains"), 7 }, { s (2, "level"), 38 },
        { ids::sub ("on"), 1 }, { ids::sub ("level"), 28 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 380 }, { f (0, "reso"), 6 }, { f (0, "keys"), 35 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low12) }, { f (1, "cutoff"), 1500 }, { f (1, "reso"), 5 },
        { e (0, "a"), 600 }, { e (0, "d"), 3000 }, { e (0, "s"), 90 }, { e (0, "r"), 2600 },
        { ids::blend ("on"), 1 }, { ids::blend ("path"), is (PathType::drawn) }, { ids::blend ("div"), div ("8 bars") }, { ids::blend ("offset"), 14 }, { ids::blend ("focus"), 42 }, { ids::blend ("wander"), 20 },
        { x (Fx::delay, "on"), 1 }, { x (Fx::delay, "type"), is (DelayType::cloud) }, { x (Fx::delay, "div"), div ("1/2") }, { x (Fx::delay, "feedback"), 60 }, { x (Fx::delay, "tone"), -10 }, { x (Fx::delay, "width"), 95 }, { x (Fx::delay, "mix"), 0 }, { x (Fx::delay, "duck"), 20 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), is (ReverbType::nebula) }, { x (Fx::reverb, "decay"), 7.5f }, { x (Fx::reverb, "size"), 92 }, { x (Fx::reverb, "predelay"), 25 }, { x (Fx::reverb, "tone"), -8 }, { x (Fx::reverb, "mix"), 0 }, { x (Fx::reverb, "duck"), 15 },
        { x (Fx::width, "on"), 1 }, { x (Fx::width, "width"), 110 }, { x (Fx::width, "mono"), 160 },
        { ids::macro (0), 62 }, { ids::macro (1), 75 }, { ids::macro (2), 60 }, { ids::macro (3), 50 }, { ids::macro (4), 20 }, { ids::macro (5), 26 },
        { ids::voice ("voices"), 8 }, { ids::voice ("drift"), 24 }, { ids::voice ("spread"), 45 }, { ids::voice ("vel"), 45 }, { ids::voice ("warmth"), 28 }, { ids::voice ("quality"), 0 }, { x (Fx::eq, "on"), 1 }, { x (Fx::eq, "midfreq"), 250 }, { x (Fx::eq, "midq"), 0.7f }, { x (Fx::eq, "midgain"), -4 }, { ids::outGain, 1.8f } },
        { stray (0, 0.11f), tide (1, LfoShape::sine, 0.047f) }),
        [] (State& state)
        {
            content (state, 0, nullptr, nullptr, "Field At Dusk");
            content (state, 1, nullptr, nullptr, "Night Flute");
            content (state, 2, nullptr, nullptr, "Singing Bowl");
            path (state, { { 0.25f, 0.3f }, { 0.55f, 0.15f }, { 0.8f, 0.35f }, { 0.85f, 0.7f }, { 0.55f, 0.6f }, { 0.3f, 0.55f } });
            macros (state, { "Near", "Dusk", "Flute", "Bowl", "Echo", "Space" });
            route (state, srcLfo + 0, s (1, "pos"), 22, true);
            route (state, srcLfo + 0, s (2, "pos"), 30, true);
            route (state, srcLfo + 0, s (1, "level"), 16, true);
            route (state, srcLfo + 0, f (0, "cutoff"), 10, true);
            route (state, srcLfo + 1, s (2, "level"), 15, true);
            route (state, srcLfo + 1, f (1, "cutoff"), 7, true);
            route (state, srcRandom, s (0, "pos"), 60);
            route (state, srcVelocity, f (0, "cutoff"), 26);
            route (state, srcVelocity, f (1, "cutoff"), 14);
            route (state, srcMacro + 0, f (0, "cutoff"), 40);
            route (state, srcMacro + 0, f (1, "cutoff"), 36);
            route (state, srcMacro + 1, s (0, "level"), 50);
            route (state, srcMacro + 2, s (1, "level"), 40);
            route (state, srcMacro + 3, s (2, "level"), 42);
            route (state, srcMacro + 4, x (Fx::delay, "mix"), 50);
            route (state, srcMacro + 5, x (Fx::reverb, "mix"), 72);
            route (state, srcWheel, f (0, "cutoff"), 22);
            route (state, srcWheel, f (1, "cutoff"), 30);
            route (state, srcWheel, s (1, "coarse"), 12.5);
        });

    // a choir breathes in, right beside you, and then holds: the vowel turns, nobody breathes out
    manager.addFactoryPreset ("Held Breath", "Textures", with ({
        { s (0, "type"), is (SourceType::granular) }, { s (0, "pos"), 42 }, { s (0, "size"), 200 }, { s (0, "spray"), 22 }, { s (0, "grains"), 10 }, { s (0, "detune"), 14 }, { s (0, "level"), 88 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::spectral) }, { s (1, "pos"), 30 }, { s (1, "w1t"), is (Warp::smear) }, { s (1, "w1"), 25 }, { s (1, "level"), 20 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::spectral) }, { s (2, "pos"), 25 }, { s (2, "unison"), 3 }, { s (2, "detune"), 20 }, { s (2, "level"), 80 },
        { s (3, "on"), 1 }, { s (3, "type"), is (SourceType::granular) }, { s (3, "oct"), -1 }, { s (3, "pos"), 55 }, { s (3, "size"), 260 }, { s (3, "spray"), 24 }, { s (3, "grains"), 7 }, { s (3, "detune"), 10 }, { s (3, "level"), 74 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 2000 }, { f (0, "reso"), 8 }, { f (0, "keys"), 25 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::vowel) }, { f (1, "cutoff"), 40 }, { f (1, "reso"), 42 }, { f (1, "mix"), 0 }, { f (1, "from"), 1 },
        { e (0, "a"), 260 }, { e (0, "d"), 3000 }, { e (0, "s"), 92 }, { e (0, "r"), 2200 },
        { e (1, "a"), 350 }, { e (1, "d"), 850 }, { e (1, "s"), 0 }, { e (1, "r"), 600 },
        { ids::blend ("on"), 1 }, { ids::blend ("path"), is (PathType::drawn) }, { ids::blend ("div"), div ("4 bars") }, { ids::blend ("offset"), 10 }, { ids::blend ("smooth"), 80 }, { ids::blend ("focus"), 36 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), is (ReverbType::halo) }, { x (Fx::reverb, "decay"), 7.0f }, { x (Fx::reverb, "size"), 80 }, { x (Fx::reverb, "predelay"), 20 }, { x (Fx::reverb, "tone"), -12 }, { x (Fx::reverb, "mix"), 0 }, { x (Fx::reverb, "duck"), 10 },
        { x (Fx::eq, "on"), 1 }, { x (Fx::eq, "lowgain"), -2 }, { x (Fx::eq, "lowfreq"), 170 }, { x (Fx::eq, "highgain"), -1 }, { x (Fx::eq, "highfreq"), 4500 },
        { ids::macro (0), 35 }, { ids::macro (1), 55 }, { ids::macro (2), 55 }, { ids::macro (3), 62 }, { ids::macro (4), 50 },
        { ids::voice ("voices"), 8 }, { ids::voice ("drift"), 30 }, { ids::voice ("spread"), 30 }, { ids::voice ("vel"), 45 }, { ids::voice ("warmth"), 38 }, { ids::voice ("quality"), 0 }, { x (Fx::width, "on"), 1 }, { x (Fx::width, "width"), 100 }, { x (Fx::width, "mono"), 220 }, { ids::outGain, -5 } },
        { tide (0, LfoShape::sine, 0.07f, 30.0f), stray (1, 0.16f), stray (2, 0.41f) }),
        [] (State& state)
        {
            for (int k : { 0, 3 }) content (state, k, nullptr, nullptr, "Far Choir");
            content (state, 1, nullptr, "Whisper Room", nullptr);
            content (state, 2, nullptr, "Hall Voices", nullptr);
            path (state, { { 0.22f, 0.3f }, { 0.5f, 0.24f }, { 0.74f, 0.32f }, { 0.76f, 0.7f }, { 0.46f, 0.6f } });
            macros (state, { "Vowel", "Throat", "Breath", "Air", "Space" });
            route (state, srcEnv + 1, s (1, "level"), 75);
            for (int k : { 0, 2, 3 }) route (state, srcEnv + 1, s (k, "level"), -33);      // nobody sings while the air goes in
            route (state, srcEnv + 1, f (0, "cutoff"), 12);
            route (state, srcLfo + 0, f (1, "cutoff"), 13, true);
            route (state, srcLfo + 0, s (0, "pos"), 16, true);
            route (state, srcLfo + 1, s (2, "pos"), 30, true);
            route (state, srcLfo + 1, s (1, "pos"), 35, true);
            route (state, srcLfo + 1, s (0, "pan"), 20, true);
            route (state, srcLfo + 2, f (0, "cutoff"), 7, true);
            route (state, srcLfo + 2, s (2, "level"), 8, true);
            route (state, srcVelocity, f (0, "cutoff"), 30);
            route (state, srcMacro + 0, f (1, "cutoff"), 85);
            route (state, srcMacro + 1, f (1, "mix"), 90);
            route (state, srcMacro + 2, s (1, "level"), 60);
            route (state, srcMacro + 3, x (Fx::eq, "highgain"), 38);
            route (state, srcMacro + 3, f (0, "cutoff"), 25);
            route (state, srcMacro + 4, x (Fx::reverb, "mix"), 65);
            route (state, srcWheel, f (1, "cutoff"), 45);
            route (state, srcWheel, f (1, "mix"), 45);
        });

    // hulls against a pier: each note is a blow on the plate, then the swell takes over, and nothing is in tune with anything
    manager.addFactoryPreset ("Metal Tides", "Textures", with ({
        { s (0, "pos"), 35 }, { s (0, "w1t"), is (Warp::ringB) }, { s (0, "w1"), 0 }, { s (0, "unison"), 2 }, { s (0, "detune"), 25 }, { s (0, "level"), 20 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::spectral) }, { s (1, "pos"), 55 }, { s (1, "w1t"), is (Warp::shift) }, { s (1, "w1"), 22 }, { s (1, "w2t"), is (Warp::stretch) }, { s (1, "w2"), 30 }, { s (1, "level"), 26 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::granular) }, { s (2, "reverse"), 1 }, { s (2, "pos"), 25 }, { s (2, "size"), 320 }, { s (2, "spray"), 60 }, { s (2, "grains"), 6 }, { s (2, "detune"), 35 }, { s (2, "level"), 26 },
        { s (3, "on"), 1 }, { s (3, "type"), is (SourceType::sample) }, { s (3, "route"), is (Route::filter2) }, { s (3, "oct"), -1 }, { s (3, "w1t"), is (Warp::ringA) }, { s (3, "w1"), 0 }, { s (3, "level"), 82 },
        { ids::sub ("on"), 1 }, { ids::sub ("shape"), is (SubShape::triangle) }, { ids::sub ("route"), is (Route::filter2) }, { ids::sub ("level"), 44 },
        { f (0, "type"), is (FilterType::combMinus) }, { f (0, "cutoff"), 180 }, { f (0, "reso"), 58 }, { f (0, "mix"), 0 }, { f (0, "keys"), 0 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low12) }, { f (1, "cutoff"), 300 }, { f (1, "reso"), 18 }, { f (1, "keys"), 20 }, { f (1, "from"), 1 },
        { e (0, "a"), 8 }, { e (0, "d"), 3500 }, { e (0, "s"), 82 }, { e (0, "r"), 2800 },
        { e (1, "a"), 900 }, { e (1, "d"), 3000 }, { e (1, "s"), 90 }, { e (1, "r"), 2800 },
        { ids::blend ("on"), 1 }, { ids::blend ("mode"), is (BlendMode::vector) }, { ids::blend ("path"), is (PathType::circle) }, { ids::blend ("div"), div ("4 bars") }, { ids::blend ("offset"), 25 }, { ids::blend ("focus"), 30 }, { ids::blend ("wander"), 25 },
        { x (Fx::drive, "on"), 1 }, { x (Fx::drive, "type"), is (DriveType::diode) }, { x (Fx::drive, "amount"), 8 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), is (ReverbType::cathedral) }, { x (Fx::reverb, "decay"), 7.0f }, { x (Fx::reverb, "size"), 92 }, { x (Fx::reverb, "predelay"), 30 }, { x (Fx::reverb, "tone"), -4 }, { x (Fx::reverb, "mix"), 0 }, { x (Fx::reverb, "duck"), 15 },
        { x (Fx::width, "on"), 1 }, { x (Fx::width, "width"), 105 }, { x (Fx::width, "mono"), 150 },
        { ids::macro (0), 55 }, { ids::macro (1), 35 }, { ids::macro (2), 50 }, { ids::macro (3), 30 }, { ids::macro (4), 45 },
        { ids::voice ("voices"), 8 }, { ids::voice ("drift"), 35 }, { ids::voice ("vel"), 55 }, { ids::voice ("warmth"), 38 }, { x (Fx::eq, "on"), 1 }, { x (Fx::eq, "midfreq"), 3300 }, { x (Fx::eq, "midq"), 0.7f }, { x (Fx::eq, "midgain"), -4 }, { ids::outGain, -4.3f } },
        { stray (0, 0.19f), tide (1, LfoShape::sine, 0.068f), tide (2, LfoShape::triangle, 0.041f) }),
        [] (State& state)
        {
            content (state, 0, "Iron Bell", nullptr, nullptr);
            content (state, 1, nullptr, "Iron Sheet", nullptr);
            for (int k : { 2, 3 }) content (state, k, nullptr, nullptr, "Temple Bells");
            path (state, { { 0.5f, 0.1f }, { 0.9f, 0.5f }, { 0.5f, 0.9f }, { 0.1f, 0.5f } });
            macros (state, { "Open", "Rust", "Comb", "Grit", "Space" });
            for (int k : { 0, 1, 2 }) route (state, srcEnv + 1, s (k, "level"), 58);
            route (state, srcLfo + 0, f (0, "cutoff"), 14, true);
            route (state, srcLfo + 0, s (0, "pos"), 25, true);
            route (state, srcLfo + 0, s (1, "pan"), 25, true);
            route (state, srcLfo + 1, f (1, "cutoff"), 13, true);
            route (state, srcLfo + 1, s (2, "level"), 16, true);
            route (state, srcLfo + 2, s (1, "w1"), 14, true);
            route (state, srcLfo + 2, s (1, "pos"), 25, true);
            route (state, srcVelocity, f (1, "cutoff"), 20);
            route (state, srcMacro + 0, f (1, "cutoff"), 48);
            route (state, srcMacro + 1, s (0, "w1"), 60);
            route (state, srcMacro + 1, s (3, "w1"), 55);
            route (state, srcMacro + 2, f (0, "mix"), 90);
            route (state, srcMacro + 3, x (Fx::drive, "amount"), 100);
            route (state, srcMacro + 4, x (Fx::reverb, "mix"), 65);
            route (state, srcWheel, f (0, "cutoff"), 30);
            route (state, srcWheel, f (1, "cutoff"), 12);
        });

    // a screen between two channels; now and then the snow thins out and a face looks through
    manager.addFactoryPreset ("Dead Channel", "Textures", with ({
        { s (0, "pos"), 55 }, { s (0, "unison"), 2 }, { s (0, "detune"), 30 }, { s (0, "w1t"), is (Warp::crush) }, { s (0, "w1"), 0 }, { s (0, "level"), 66 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::wavetable) }, { s (1, "oct"), 1 }, { s (1, "pos"), 30 }, { s (1, "w1t"), is (Warp::crush) }, { s (1, "w1"), 0 }, { s (1, "level"), 56 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::granular) }, { s (2, "route"), is (Route::filter2) }, { s (2, "oct"), 1 }, { s (2, "pos"), 50 }, { s (2, "size"), 12 }, { s (2, "spray"), 100 }, { s (2, "grains"), 3 }, { s (2, "level"), 0 },
        { s (3, "on"), 1 }, { s (3, "type"), is (SourceType::spectral) }, { s (3, "route"), is (Route::direct) }, { s (3, "pos"), 30 }, { s (3, "unison"), 2 }, { s (3, "detune"), 18 }, { s (3, "w1t"), is (Warp::smear) }, { s (3, "w1"), 20 }, { s (3, "level"), 0 },
        { ids::sub ("on"), 1 }, { ids::sub ("level"), 34 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 380 }, { f (0, "reso"), 24 }, { f (0, "keys"), 25 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::band12) }, { f (1, "cutoff"), 2000 }, { f (1, "reso"), 24 },
        { e (0, "a"), 300 }, { e (0, "d"), 2500 }, { e (0, "s"), 85 }, { e (0, "r"), 1300 },
        { x (Fx::delay, "on"), 1 }, { x (Fx::delay, "type"), is (DelayType::clean) }, { x (Fx::delay, "div"), div ("1/16 D") }, { x (Fx::delay, "feedback"), 58 }, { x (Fx::delay, "tone"), -22 }, { x (Fx::delay, "width"), 100 }, { x (Fx::delay, "mix"), 0 }, { x (Fx::delay, "duck"), 0 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), is (ReverbType::hall) }, { x (Fx::reverb, "decay"), 5.0f }, { x (Fx::reverb, "size"), 85 }, { x (Fx::reverb, "predelay"), 30 }, { x (Fx::reverb, "tone"), -10 }, { x (Fx::reverb, "mix"), 0 }, { x (Fx::reverb, "duck"), 25 },
        { x (Fx::width, "on"), 1 }, { x (Fx::width, "width"), 110 }, { x (Fx::width, "mono"), 200 },
        { ids::macro (0), 48 }, { ids::macro (1), 30 }, { ids::macro (2), 50 }, { ids::macro (3), 40 }, { ids::macro (4), 32 }, { ids::macro (5), 32 }, { ids::macro (6), 45 },
        { ids::voice ("voices"), 8 }, { ids::voice ("drift"), 24 }, { ids::voice ("spread"), 45 }, { ids::voice ("vel"), 45 }, { ids::voice ("warmth"), 42 }, { ids::outGain, -9.8f } },
        { tide (0, LfoShape::steps, "1/2", 60.0f), stray (1, 0.45f), tide (2, LfoShape::steps, "1 bar"), tide (3, LfoShape::drift, 0.07f) }),
        [] (State& state)
        {
            content (state, 0, "Sand Grain", nullptr, nullptr);
            content (state, 1, "Bit Ladder", nullptr, nullptr);
            content (state, 2, nullptr, nullptr, "Vinyl Haze");
            content (state, 3, nullptr, "Hall Voices", nullptr);
            macros (state, { "Open", "Bits", "Swarm", "Flicker", "Echo", "Space", "Ghost" });
            route (state, srcLfo + 0, f (0, "cutoff"), 15, true);
            route (state, srcLfo + 0, f (1, "cutoff"), 14, true);
            route (state, srcLfo + 0, s (0, "level"), 22, true);
            route (state, srcLfo + 1, s (0, "pos"), 35, true);
            route (state, srcLfo + 1, s (1, "pos"), 30, true);
            route (state, srcLfo + 2, s (1, "pan"), 30, true);
            route (state, srcLfo + 3, f (0, "cutoff"), -16, true);
            route (state, srcLfo + 3, s (2, "level"), -30, true);
            route (state, srcLfo + 3, s (3, "level"), 45, true);
            route (state, srcLfo + 3, s (3, "pos"), 40, true);
            route (state, srcVelocity, f (0, "cutoff"), 10);
            route (state, srcMacro + 0, f (0, "cutoff"), 45);
            route (state, srcMacro + 1, s (0, "w1"), 100);
            route (state, srcMacro + 1, s (1, "w1"), 100);
            route (state, srcMacro + 2, s (2, "level"), 95);
            route (state, srcMacro + 3, f (0, "reso"), 45);
            route (state, srcMacro + 3, s (1, "level"), 26);
            route (state, srcMacro + 3, ids::outGain, -4);
            route (state, srcMacro + 4, x (Fx::delay, "mix"), 50);
            route (state, srcMacro + 5, x (Fx::reverb, "mix"), 62);
            route (state, srcMacro + 6, s (3, "level"), 80);
            route (state, srcWheel, f (0, "cutoff"), 25);
        });

    // a reel found in a cellar: strings that sway with the motor, a piano that runs backwards, and the shutter that flickers over it all
    manager.addFactoryPreset ("Lost Reel", "Textures", with ({
        { s (0, "type"), is (SourceType::granular) }, { s (0, "pos"), 45 }, { s (0, "size"), 230 }, { s (0, "spray"), 25 }, { s (0, "grains"), 9 }, { s (0, "detune"), 22 }, { s (0, "level"), 82 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::granular) }, { s (1, "reverse"), 1 }, { s (1, "pos"), 14 }, { s (1, "size"), 420 }, { s (1, "spray"), 32 }, { s (1, "grains"), 5 }, { s (1, "level"), 60 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::sample) }, { s (2, "route"), is (Route::filter2) }, { s (2, "keys"), 0 }, { s (2, "loop"), is (Loop::forward) }, { s (2, "pos"), 4 }, { s (2, "lstart"), 6 }, { s (2, "lend"), 94 }, { s (2, "level"), 0 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 480 }, { f (0, "reso"), 10 }, { f (0, "keys"), 25 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::high12) }, { f (1, "cutoff"), 2200 }, { f (1, "reso"), 12 },
        { e (0, "a"), 420 }, { e (0, "d"), 3000 }, { e (0, "s"), 88 }, { e (0, "r"), 2000 },
        { ids::blend ("on"), 1 }, { ids::blend ("path"), is (PathType::drawn) }, { ids::blend ("div"), div ("4 bars") }, { ids::blend ("offset"), 8 }, { ids::blend ("focus"), 50 }, { ids::blend ("wander"), 20 },
        { x (Fx::drive, "on"), 1 }, { x (Fx::drive, "type"), is (DriveType::tape) }, { x (Fx::drive, "amount"), 30 }, { x (Fx::drive, "tone"), 12 },
        { x (Fx::chorus, "on"), 1 }, { x (Fx::chorus, "type"), is (ChorusType::vintage) }, { x (Fx::chorus, "rate"), 0.6f }, { x (Fx::chorus, "depth"), 55 }, { x (Fx::chorus, "delay"), 5 }, { x (Fx::chorus, "mix"), 12 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), is (ReverbType::chamber) }, { x (Fx::reverb, "decay"), 3.2f }, { x (Fx::reverb, "size"), 72 }, { x (Fx::reverb, "predelay"), 25 }, { x (Fx::reverb, "tone"), 0 }, { x (Fx::reverb, "mix"), 0 }, { x (Fx::reverb, "duck"), 0 },
        { ids::macro (0), 55 }, { ids::macro (1), 62 }, { ids::macro (2), 45 }, { ids::macro (3), 35 }, { ids::macro (4), 45 },
        { x (Fx::eq, "on"), 1 }, { x (Fx::eq, "highgain"), 3.5f }, { x (Fx::eq, "highfreq"), 3200 }, { x (Fx::eq, "midfreq"), 250 }, { x (Fx::eq, "midq"), 0.7f }, { x (Fx::eq, "midgain"), -3 }, { ids::voice ("voices"), 8 }, { ids::voice ("drift"), 32 }, { ids::voice ("spread"), 25 }, { ids::voice ("vel"), 45 }, { ids::voice ("warmth"), 45 }, { ids::voice ("quality"), 0 }, { x (Fx::width, "on"), 1 }, { x (Fx::width, "width"), 105 }, { x (Fx::width, "mono"), 150 }, { ids::outGain, -2 } },
        { stray (0, 0.13f), tide (1, LfoShape::drift, 0.5f), tide (2, LfoShape::sine, 3.0f), tide (3, LfoShape::triangle, 11.3f) }),
        [] (State& state)
        {
            content (state, 0, nullptr, nullptr, "Tape Strings");
            content (state, 1, nullptr, nullptr, "Felt Room");
            content (state, 2, nullptr, nullptr, "Vinyl Haze");
            path (state, { { 0.24f, 0.3f }, { 0.7f, 0.26f }, { 0.72f, 0.5f }, { 0.5f, 0.62f } });
            macros (state, { "Open", "Projector", "Piano", "Wow", "Space" });
            for (int k : { 0, 1 }) { route (state, srcLfo + 1, s (k, "fine"), 11, true); route (state, srcLfo + 2, s (k, "fine"), 2, true); }
            route (state, srcLfo + 0, s (0, "pos"), 22, true);
            route (state, srcLfo + 0, f (0, "cutoff"), 11, true);
            route (state, srcLfo + 0, s (1, "pan"), 24, true);
            route (state, srcLfo + 3, s (2, "level"), 28, true);
            route (state, srcLfo + 3, f (0, "cutoff"), 2.5f, true);
            route (state, srcRandom, s (2, "pos"), 60);
            route (state, srcVelocity, f (0, "cutoff"), 22);
            route (state, srcMacro + 0, f (0, "cutoff"), 62);
            route (state, srcMacro + 1, s (2, "level"), 90);
            route (state, srcMacro + 2, s (1, "level"), 40);
            route (state, srcMacro + 3, l (1, "rate"), 20);
            route (state, srcMacro + 3, x (Fx::chorus, "mix"), 70);
            route (state, srcMacro + 4, x (Fx::reverb, "mix"), 60);
            route (state, srcWheel, x (Fx::chorus, "mix"), 40);
            route (state, srcWheel, f (0, "cutoff"), 15);
            route (state, srcMacro + 0, x (Fx::eq, "highgain"), 24);
        });

    // struck bowls that circle the room, each pair the other way round; where a note stands on the keys decides where it begins its round
    manager.addFactoryPreset ("Circling Bowls", "Textures", with ({
        { s (0, "type"), is (SourceType::sample) }, { s (0, "loop"), is (Loop::pingPong) }, { s (0, "lstart"), 42 }, { s (0, "lend"), 88 }, { s (0, "level"), 84 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::granular) }, { s (1, "pos"), 14 }, { s (1, "size"), 260 }, { s (1, "spray"), 30 }, { s (1, "grains"), 8 }, { s (1, "level"), 40 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::spectral) }, { s (2, "oct"), 1 }, { s (2, "pos"), 42 }, { s (2, "level"), 40 },
        { s (3, "on"), 1 }, { s (3, "type"), is (SourceType::wavetable) }, { s (3, "pos"), 74 }, { s (3, "unison"), 2 }, { s (3, "detune"), 10 }, { s (3, "level"), 74 },
        { ids::sub ("on"), 1 }, { ids::sub ("level"), 30 },
        { f (0, "type"), is (FilterType::low12) }, { f (0, "cutoff"), 560 }, { f (0, "reso"), 5 }, { f (0, "keys"), 45 },
        { e (0, "a"), 8 }, { e (0, "d"), 6000 }, { e (0, "s"), 52 }, { e (0, "r"), 3800 },
        { e (1, "a"), 0 }, { e (1, "d"), 900 }, { e (1, "s"), 0 }, { e (1, "r"), 900 },
        { ids::blend ("on"), 1 }, { ids::blend ("path"), is (PathType::circle) }, { ids::blend ("div"), div ("2 bars") }, { ids::blend ("offset"), 0 }, { ids::blend ("follow"), is (Follow::pitch) }, { ids::blend ("focus"), 8 },
        { x (Fx::chorus, "on"), 1 }, { x (Fx::chorus, "type"), is (ChorusType::ensemble) }, { x (Fx::chorus, "rate"), 0.12f }, { x (Fx::chorus, "depth"), 35 }, { x (Fx::chorus, "delay"), 17 }, { x (Fx::chorus, "mix"), 25 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), is (ReverbType::bloom) }, { x (Fx::reverb, "decay"), 8.0f }, { x (Fx::reverb, "size"), 88 }, { x (Fx::reverb, "predelay"), 15 }, { x (Fx::reverb, "tone"), 5 }, { x (Fx::reverb, "mix"), 0 }, { x (Fx::reverb, "duck"), 25 },
        { ids::macro (0), 50 }, { ids::macro (1), 45 }, { ids::macro (2), 45 }, { ids::macro (3), 30 }, { ids::macro (4), 50 }, { ids::macro (5), 48 },
        { ids::voice ("voices"), 10 }, { ids::voice ("drift"), 18 }, { ids::voice ("vel"), 60 }, { ids::voice ("warmth"), 34 }, { ids::voice ("quality"), 0 }, { x (Fx::width, "on"), 1 }, { x (Fx::width, "width"), 105 }, { x (Fx::width, "mono"), 160 }, { ids::outGain, -2.8f } },
        { tide (0, LfoShape::sine, 0.17f), stray (1, 0.12f), tide (2, LfoShape::sine, 0.113f) }),
        [] (State& state)
        {
            content (state, 0, nullptr, nullptr, "Singing Bowl");
            content (state, 1, nullptr, nullptr, "Temple Bells");
            content (state, 2, nullptr, "Octave Lights", nullptr);
            content (state, 3, "Tower Glass", nullptr, nullptr);
            path (state, { { 0.5f, 0.16f }, { 0.84f, 0.5f }, { 0.5f, 0.84f }, { 0.16f, 0.5f } });
            macros (state, { "Open", "Metal", "Shimmer", "Beat", "Orbit", "Space" });
            route (state, srcEnv + 1, f (0, "cutoff"), 14);
            route (state, srcLfo + 0, s (0, "pan"), 26, true);
            route (state, srcLfo + 0, s (3, "pan"), -26, true);
            route (state, srcLfo + 2, s (1, "pan"), 30, true);
            route (state, srcLfo + 2, s (2, "pan"), -34, true);
            route (state, srcLfo + 1, s (2, "pos"), 35, true);
            route (state, srcLfo + 1, f (0, "cutoff"), 8, true);
            route (state, srcLfo + 1, s (3, "pos"), 22, true);
            route (state, srcVelocity, f (0, "cutoff"), 15);
            route (state, srcMacro + 0, f (0, "cutoff"), 46);
            route (state, srcMacro + 1, s (1, "level"), 60);
            route (state, srcMacro + 2, s (2, "level"), 60);
            route (state, srcMacro + 2, ids::outGain, -4);
            route (state, srcMacro + 3, s (3, "detune"), 55);
            route (state, srcMacro + 3, s (3, "level"), 24);
            route (state, srcMacro + 4, ids::blend ("focus"), 92);
            route (state, srcMacro + 5, x (Fx::reverb, "mix"), 65);
            route (state, srcWheel, s (2, "level"), 30);
            route (state, srcWheel, f (0, "cutoff"), 12);
        });

    // something very large starts up beyond the horizon: heavy and light strokes by turns, and it is still gaining after half a minute
    manager.addFactoryPreset ("Distant Engines", "Textures", with ({
        { s (0, "oct"), -1 }, { s (0, "pos"), 10 }, { s (0, "unison"), 2 }, { s (0, "detune"), 16 }, { s (0, "level"), 66 },
        { s (1, "on"), 1 }, { s (1, "type"), is (SourceType::granular) }, { s (1, "root"), 36 }, { s (1, "oct"), -1 }, { s (1, "pos"), 55 }, { s (1, "size"), 200 }, { s (1, "spray"), 30 }, { s (1, "grains"), 7 }, { s (1, "level"), 84 },
        { s (2, "on"), 1 }, { s (2, "type"), is (SourceType::spectral) }, { s (2, "pos"), 20 }, { s (2, "unison"), 3 }, { s (2, "detune"), 24 }, { s (2, "level"), 30 },
        { s (3, "on"), 1 }, { s (3, "type"), is (SourceType::spectral) }, { s (3, "route"), is (Route::filter2) }, { s (3, "pos"), 55 }, { s (3, "level"), 62 },
        { f (0, "type"), is (FilterType::ladder) }, { f (0, "cutoff"), 105 }, { f (0, "reso"), 20 }, { f (0, "drive"), 28 }, { f (0, "keys"), 25 },
        { f (1, "on"), 1 }, { f (1, "type"), is (FilterType::low24) }, { f (1, "cutoff"), 75 }, { f (1, "reso"), 0 }, { f (1, "mix"), 0 }, { f (1, "from"), 1 },
        { e (0, "a"), 380 }, { e (0, "d"), 4000 }, { e (0, "s"), 90 }, { e (0, "r"), 1900 },
        { e (1, "a"), 2600 }, { e (1, "d"), 3000 }, { e (1, "s"), 80 }, { e (1, "r"), 1900 },
        { e (2, "a"), 20000 }, { e (2, "ac"), -25 }, { e (2, "s"), 100 }, { e (2, "r"), 1900 },
        { ids::blend ("on"), 1 }, { ids::blend ("path"), is (PathType::eight) }, { ids::blend ("div"), div ("8 bars") }, { ids::blend ("offset"), 3 }, { ids::blend ("focus"), 44 }, { ids::blend ("wander"), 20 },
        { x (Fx::drive, "on"), 1 }, { x (Fx::drive, "type"), is (DriveType::transformer) }, { x (Fx::drive, "amount"), 12 },
        { x (Fx::reverb, "on"), 1 }, { x (Fx::reverb, "type"), is (ReverbType::cathedral) }, { x (Fx::reverb, "decay"), 7.5f }, { x (Fx::reverb, "size"), 100 }, { x (Fx::reverb, "predelay"), 45 }, { x (Fx::reverb, "tone"), -8 }, { x (Fx::reverb, "mix"), 0 }, { x (Fx::reverb, "duck"), 30 },
        { x (Fx::comp, "on"), 1 }, { x (Fx::comp, "amount"), 35 }, { x (Fx::comp, "attack"), 2 }, { x (Fx::comp, "release"), 160 },
        { x (Fx::width, "on"), 1 }, { x (Fx::width, "width"), 110 }, { x (Fx::width, "mono"), 190 },
        { ids::macro (0), 52 }, { ids::macro (1), 80 }, { ids::macro (2), 35 }, { ids::macro (3), 50 }, { ids::macro (4), 30 }, { ids::macro (5), 48 },
        { ids::voice ("voices"), 8 }, { ids::voice ("drift"), 26 }, { ids::voice ("vel"), 45 }, { ids::voice ("warmth"), 42 }, { ids::outGain, 0.8f } },
        { tide (0, LfoShape::drawn, "1/4"), stray (1, 0.1f), tide (2, LfoShape::sine, 0.045f) }),
        [] (State& state)
        {
            content (state, 0, "Low Growl", nullptr, nullptr);
            content (state, 1, nullptr, nullptr, "Deep Current");
            content (state, 2, nullptr, "Slow Brass", nullptr);
            content (state, 3, nullptr, "Iron Sheet", nullptr);
            shape (state, 0, { { 0, 0.1f, 0 }, { 0.025f, 1, -0.35f }, { 0.36f, 0.12f, 0 }, { 0.5f, 0.1f, 0 }, { 0.525f, 0.78f, -0.4f }, { 0.8f, 0.12f, 0 }, { 1, 0.1f, 0 } });
            path (state, { { 0.5f, 0.15f }, { 0.85f, 0.5f }, { 0.5f, 0.85f }, { 0.15f, 0.5f } });
            macros (state, { "Open", "Pulse", "Growl", "Brass", "Grit", "Space" });
            route (state, srcEnv + 1, f (0, "cutoff"), 14);
            route (state, srcEnv + 1, s (2, "pos"), 50);
            route (state, srcEnv + 2, f (0, "cutoff"), 14);
            route (state, srcEnv + 2, s (3, "level"), 22);
            route (state, srcLfo + 0, f (1, "cutoff"), 80);
            route (state, srcLfo + 1, s (0, "pos"), 14, true);
            route (state, srcLfo + 1, s (1, "pos"), 30, true);
            route (state, srcLfo + 1, f (0, "cutoff"), 7, true);
            route (state, srcLfo + 2, s (3, "pos"), 35, true);
            route (state, srcLfo + 2, s (3, "pan"), 26, true);
            route (state, srcVelocity, f (0, "cutoff"), 12);
            route (state, srcMacro + 0, f (0, "cutoff"), 55);
            route (state, srcMacro + 1, f (1, "mix"), 98);
            route (state, srcMacro + 2, s (0, "pos"), 75);
            route (state, srcMacro + 2, s (0, "level"), 30);
            route (state, srcMacro + 3, s (2, "level"), 70);
            route (state, srcMacro + 4, x (Fx::drive, "amount"), 80);
            route (state, srcMacro + 5, x (Fx::reverb, "mix"), 60);
            route (state, srcWheel, f (0, "cutoff"), 25);
        });
}

} // namespace stsynth::presets
