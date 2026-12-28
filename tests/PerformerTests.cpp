#include "Harness.h"
#include "dsp/Performer.h"
#include <iostream>

using namespace stsynth;

namespace
{
    juce::String str (double v, int digits = 3) { return juce::String (v, digits); }
    std::uint16_t maskOf (const std::vector<int>& pcs) { unsigned m = 0; for (int p : pcs) m |= 1u << (p % 12); return (std::uint16_t) m; }
    /** The first one is the bass. */
    Chord held (const std::vector<int>& pcs) { return theory::analyse (maskOf (pcs), pcs.front()); }
    std::vector<int> voiced (const Chord& c, int lowest, float spread, int inversion = 0, int doubling = 0)
    {
        int n[theory::kMaxChordNotes];
        return { n, n + theory::voice (c, lowest, spread, inversion, doubling, n) };
    }
    juce::String text (const std::vector<int>& v) { juce::String s; for (int n : v) s << n << " "; return s.trim(); }
}

//============================================================================== theory
static test::Suite theoryScales ("theory: scales and holding to them", []
{
    const int sizes[] = { 7, 7, 7, 7, 7, 7, 7, 7, 5, 5, 6, 12 };
    int wrong = 0;
    for (int scale = 0; scale < 12; ++scale)
    {
        const unsigned mask = theory::scaleMask (scale);
        test::check (std::popcount (mask) == sizes[scale] && (mask & 1u), "scale " + juce::String (scale) + " has its notes");
        for (int key = 0; key < 12; ++key)
            for (int note = 0; note < 128; ++note)
            {
                auto fits = [&] (int n) { return n >= 0 && n < 128 && ((mask >> (((n - key) % 12 + 12) % 12)) & 1u); };
                int expected = -1;
                for (int d = 0; expected < 0; ++d) expected = fits (note - d) ? note - d : fits (note + d) ? note + d : -1;
                wrong += theory::snapToScale (note, key, scale) != expected;
            }
    }
    test::check (wrong == 0, juce::String (wrong) + " notes do not go to the nearest of the scale");
    test::check (theory::noteName (60) == "C3" && theory::noteName (61, true) == "Db3" && theory::noteName (0) == "C-2" && theory::noteName (127) == "G8", "note names");
    struct K { int key, scale; bool flats; };
    for (auto k : { K { 0, 0, false }, K { 5, 0, true }, K { 7, 0, false }, K { 10, 0, true }, K { 6, 0, false }, K { 9, 1, false }, K { 2, 1, true }, K { 0, 1, true }, K { 4, 1, false },
                    K { 3, 1, true }, K { 0, 2, true }, K { 5, 4, false }, K { 7, 5, false }, K { 5, 5, true }, K { 7, 10, true }, K { 11, 0, false } })
        test::check (theory::prefersFlats (k.key, k.scale) == k.flats, "flats in key " + juce::String (k.key) + " scale " + juce::String (k.scale));
});

static test::Suite theoryNames ("theory: chord names", []
{
    struct E { const char* name; std::vector<int> notes; bool flats = false; };
    for (auto& e : std::vector<E> {
             // the ones of the design
             { "Am7", { 9, 0, 4, 7 } }, { "Fmaj9", { 5, 9, 0, 4, 7 } }, { "C/E", { 4, 7, 0 } }, { "G6", { 7, 11, 2, 4 } }, { "Dm9", { 2, 5, 9, 0, 4 } }, { "Em7", { 4, 7, 11, 2 } }, { "E7#9", { 4, 8, 11, 2, 7 } },
             { "C", { 0, 4, 7 } }, { "Cm", { 0, 3, 7 } }, { "Cdim", { 0, 3, 6 } }, { "Caug", { 0, 4, 8 } }, { "C5", { 0, 7 } }, { "Csus4", { 0, 5, 7 } }, { "Csus2", { 0, 2, 7 } }, { "C/G", { 7, 0, 4 } }, { "Am/C", { 0, 9, 4 } },
             { "Cmaj7", { 0, 4, 7, 11 } }, { "C7", { 0, 4, 7, 10 } }, { "C7", { 0, 4, 10 } }, { "Cm(maj7)", { 0, 3, 7, 11 } }, { "Bm7b5", { 11, 2, 5, 9 } }, { "Bdim7", { 11, 2, 5, 8 } }, { "Dm6", { 2, 5, 9, 11 } }, { "C6", { 0, 4, 7, 9 } },
             { "C6/9", { 0, 4, 7, 9, 2 } }, { "Cadd9", { 0, 4, 7, 2 } }, { "Cmadd9", { 0, 3, 7, 2 } }, { "C9", { 0, 4, 7, 10, 2 } }, { "Cm9", { 0, 3, 7, 10, 2 } }, { "C13", { 0, 4, 7, 10, 2, 9 } }, { "Dm11", { 2, 5, 9, 0, 4, 7 } }, { "Cmaj7#11", { 0, 4, 7, 11, 6 } },
             { "C7b9", { 0, 4, 7, 10, 1 } }, { "C7#5", { 0, 4, 8, 10 } }, { "C7b5", { 0, 4, 6, 10 } }, { "C7#5#9", { 0, 4, 8, 10, 3 } }, { "C7sus4", { 0, 5, 7, 10 } }, { "C9sus4", { 0, 5, 7, 10, 2 } }, { "Cmaj7#5", { 0, 4, 8, 11 } },
             { "Cmaj7/E", { 4, 7, 11, 0 } }, { "C7/Bb", { 10, 0, 4, 7 }, true }, { "D7/C", { 0, 2, 6, 9 } }, { "C/D", { 2, 0, 4, 7 } }, { "F/G", { 7, 5, 9, 0 } }, { "G/C", { 0, 7, 11, 2 } }, { "Ebmaj7", { 3, 7, 10, 2 }, true }, { "D#maj7", { 3, 7, 10, 2 } }, { "Am7/G", { 7, 9, 0, 4 } } })
    {
        const auto name = theory::chordName (held (e.notes), e.flats);
        test::check (name == e.name, juce::String (e.name) + " is called " + name);
    }
    struct D { std::vector<int> notes; int key, scale; const char* detail; };
    for (auto& d : std::vector<D> { { { 9, 0, 4, 7 }, 9, 1, "A minor, i7" }, { { 5, 9, 0, 4 }, 9, 1, "A minor, VImaj7" }, { { 7, 11, 2, 5 }, 0, 0, "C major, V7" }, { { 11, 2, 5, 9 }, 0, 0, "C major, vii\xc3\xb8" "7" },
                                    { { 8, 11, 2, 5 }, 9, 6, "A harmonic minor, vii\xc2\xb0" "7" }, { { 10, 2, 5 }, 0, 0, "C major, bVII" }, { { 4, 8, 11, 2, 7 }, 9, 1, "A minor, V7#9" }, { { 3, 7, 10 }, 0, 1, "C minor, III" }, { { 0, 4, 8 }, 9, 6, "A harmonic minor, III+" } })
    {
        const auto detail = theory::chordDetail (held (d.notes), d.key, d.scale);
        test::check (detail == juce::String::fromUTF8 (d.detail), juce::String::fromUTF8 (d.detail) + " reads " + detail);
    }
    // every mask has a name that begins with its root, and an analysis keeps the notes and the bass
    int bad = 0;
    for (int m = 1; m < 4096; ++m)
        for (int bass = 0; bass < 12; ++bass)
        {
            if (! ((m >> bass) & 1)) continue;
            const auto c = theory::analyse ((std::uint16_t) m, bass);
            const auto name = theory::chordName (c);
            bad += c.mask != m || c.bass != bass || ! c.has (c.root) || ! name.startsWith (theory::pitchName (c.root)) || (c.bass != c.root) != name.endsWith ("/" + theory::pitchName (c.bass));
        }
    test::check (bad == 0, juce::String (bad) + " of all possible sets of notes are read or named wrongly");
    test::check (theory::chordName ({}).isEmpty() && theory::analyse (0, 5).isEmpty(), "nothing is no chord");
});

static test::Suite theoryDiatonic ("theory: chords of a scale and what comes next", []
{
    auto name = [] (int note, int key, int scale, int size) { return theory::chordName (theory::diatonic (note, key, scale, size), theory::prefersFlats (key, scale)); };
    test::check (name (69, 9, 1, 7) == "Am7" && name (65, 9, 1, 9) == "Fmaj9" && name (67, 0, 0, 7) == "G7" && name (67, 0, 6, 7) == "G7" && name (59, 0, 0, 7) == "Bm7b5" && name (62, 0, 0, 11) == "Dm11" && name (60, 0, 0, 3) == "C", "one finger in major and minor");
    test::check (name (70, 0, 11, 7) == "Bbmaj7" && name (63, 0, 11, 7) == "Ebmaj7" && name (66, 0, 11, 7) == "Gbm7b5", "one finger outside the key borrows");
    test::check (name (65, 0, 10, 7) == "F7" && name (66, 0, 10, 7) == "Gbdim7", "one finger in the blues");
    int bad = 0;
    for (int scale = 0; scale < 12; ++scale) for (int key = 0; key < 12; ++key) for (int note = 24; note < 96; ++note) for (int size : { 3, 7, 9, 11 })
    {
        const auto c = theory::diatonic (note, key, scale, size);
        const int count = size == 3 ? 3 : size == 7 ? 4 : size == 9 ? 5 : 6;
        bad += std::popcount (c.mask) != count || c.root != theory::snapToScale (note, key, scale) % 12 || c.bass != c.root;
        if (scale < 8) for (int i = 0; i < 12; ++i) bad += c.has (key + i) && ! ((theory::scaleMask (scale) >> i) & 1);
        const auto t = theory::transposed (c, 17);
        for (int i = 0; i < 12; ++i) bad += c.has (i) != t.has (i + 17);
        bad += ! (theory::transposed (t, -17) == c);
    }
    test::check (bad == 0, juce::String (bad) + " chords have notes outside their scale, or change when they are moved");

    juce::String next;
    for (auto& c : theory::suggest (theory::diatonic (69, 9, 1, 3), 9, 1, 3)) next << theory::chordName (c) << " ";
    test::check (next == "F G Em ", "after Am in A minor: " + next);
    test::check (theory::chordName (theory::suggest (held ({ 4, 8, 11, 2, 7 }), 9, 1, 7)[0]) == "Am7", "E7#9 goes home to Am7");
    test::check (theory::chordName (theory::suggest (held ({ 2, 6, 9, 0 }), 0, 0, 7)[0]) == "G7", "D7 goes to G7 in C");
    test::check (theory::chordName (theory::suggest (held ({ 7, 11, 2, 5 }), 0, 0, 7)[0]) == "Cmaj7", "G7 goes to Cmaj7");
    juce::Random rng (5);
    for (int k = 0; k < 40000; ++k)
    {
        const int scale = rng.nextInt (12), key = rng.nextInt (12), sizes[] = { 3, 7, 9, 11 }, size = sizes[rng.nextInt (4)];
        const auto m = (std::uint16_t) rng.nextInt (4096);
        const auto now = k % 2 ? theory::diatonic (rng.nextInt (128), key, scale, size) : theory::analyse (m, rng.nextInt (12));
        const auto s = theory::suggest (now, key, scale, size);
        for (int i = 0; i < 3; ++i)
        {
            bad += s[(size_t) i].isEmpty() || (! now.isEmpty() && (s[(size_t) i].root == now.root || s[(size_t) i].mask == now.mask));
            for (int j = 0; j < i; ++j) bad += s[(size_t) i].root == s[(size_t) j].root || s[(size_t) i].mask == s[(size_t) j].mask;
        }
    }
    test::check (bad == 0, juce::String (bad) + " suggestions are empty or repeat");
});

static test::Suite theoryVoicing ("theory: voicings", []
{
    test::check (text (voiced (held ({ 0, 4, 7 }), 48, 0.0f)) == "48 52 55", "C close: " + text (voiced (held ({ 0, 4, 7 }), 48, 0.0f)));
    test::check (text (voiced (held ({ 0, 4, 7 }), 48, 1.0f)) == "48 55 64", "C open: " + text (voiced (held ({ 0, 4, 7 }), 48, 1.0f)));
    test::check (text (voiced (held ({ 4, 7, 0 }), 48, 0.0f)) == "52 55 60", "C/E: " + text (voiced (held ({ 4, 7, 0 }), 48, 0.0f)));
    test::check (text (voiced (held ({ 0, 4, 7, 11, 2 }), 48, 0.0f)) == "48 52 55 59 62", "Cmaj9 has its ninth on top: " + text (voiced (held ({ 0, 4, 7, 11, 2 }), 48, 0.0f)));
    test::check (text (voiced (held ({ 0, 4, 7 }), 48, 0.0f, 1, 3)) == "40 52 55 60 72", "C, first inversion, doubled at both ends: " + text (voiced (held ({ 0, 4, 7 }), 48, 0.0f, 1, 3)));

    int bad = 0, jumps = 0, back = 0, mud = 0, wide = 0, narrow = 0;
    float widest = 0.0f;
    std::vector<Chord> chords;
    for (int root = 0; root < 12; ++root)
    {
        for (int scale : { 0, 1, 6, 7 }) for (int size : { 3, 7, 9, 11 }) for (int deg = 0; deg < 12; ++deg) if ((theory::scaleMask (scale) >> deg) & 1) chords.push_back (theory::diatonic (60 + root + deg, root, scale, size));
        for (auto& c : { held ({ 0, 4, 7, 9 }), held ({ 0, 5, 7 }), held ({ 0, 2, 7 }), held ({ 4, 7, 0 }), held ({ 0, 7 }), held ({ 0, 4, 7, 10, 3 }), held ({ 0, 5, 7, 10, 2 }) }) chords.push_back (theory::transposed (c, root));
    }
    for (auto& c : chords)
        for (int inversion = 0; inversion < 6; ++inversion)
            for (int doubling = 0; doubling < 4; ++doubling)
            {
                std::vector<int> last;
                for (int i = 0; i <= 50; ++i)
                {
                    const auto v = voiced (c, 48, (float) i * 0.02f, inversion, doubling);
                    unsigned pcs = 0;
                    for (size_t k = 0; k < v.size(); ++k) { pcs |= 1u << (v[k] % 12); bad += v[k] < 0 || v[k] > 127 || (k > 0 && v[k] <= v[k - 1]); }
                    bad += pcs != c.mask || (int) v.size() != std::min (theory::kMaxChordNotes, std::popcount (c.mask) + (doubling & 1) + (doubling >> 1));
                    if (inversion == 0) bad += v[0] % 12 != c.bass || v[0] != 48 + c.bass - (doubling & 1 ? 12 : 0);
                    if (! last.empty() && doubling == 0)
                    {
                        int moved = 0;
                        for (int n : v) if (std::find (last.begin(), last.end(), n) == last.end()) { ++moved; back += std::find (last.begin(), last.end(), n - 12) == last.end(); }
                        jumps += moved > 1;
                    }
                    last = v;
                }
                if (doubling == 0 && last.size() > 2)
                {
                    int gap = 0; for (size_t k = 1; k < last.size(); ++k) gap = juce::jmax (gap, last[k] - last[k - 1]);
                    wide += gap > 12; narrow += last.back() - last[0] < 14;
                    widest = juce::jmax (widest, (float) (last.back() - last[0]));
                }
            }
    // low down: nothing closer than a third once the voicing is opened
    for (auto& c : chords) for (float spread : { 0.8f, 1.0f }) { const auto v = voiced (c, 33, spread); for (size_t k = 1; k < v.size(); ++k) mud += v[k - 1] < 48 && v[k] - v[k - 1] < 3; }
    test::check (bad == 0, juce::String (bad) + " voicings lose notes, are out of order or have the wrong bass");
    test::check (jumps == 0 && back == 0, juce::String (jumps) + " times more than one note moved with the spread, " + juce::String (back) + " times one came down");
    test::check (mud == 0, juce::String (mud) + " close intervals below C2");
    test::check (wide == 0 && narrow == 0 && widest <= 32.0f, "open voicings are even: " + juce::String (wide) + " have holes, " + juce::String (narrow) + " stay narrow, the widest spans " + str (widest, 0));
    // the ends of the keyboard and nonsense
    juce::Random rng (9);
    for (int k = 0; k < 20000; ++k)
    {
        const Chord c { rng.nextInt (12), rng.nextInt (12), (std::uint16_t) rng.nextInt (4096) };
        const auto v = voiced (c, rng.nextInt (160) - 16, rng.nextFloat(), rng.nextInt (6), rng.nextInt (4));
        bad += v.size() > (size_t) theory::kMaxChordNotes || (v.empty() != c.isEmpty());
        for (size_t i = 0; i < v.size(); ++i) bad += v[i] < 0 || v[i] > 127 || (i > 0 && v[i] <= v[i - 1]);
    }
    test::check (bad == 0, "voicings stay on the keyboard");
});

//============================================================================== the map
namespace
{
    const blend::Peaks peaks { MapPoint { 0.22f, 0.26f }, MapPoint { 0.76f, 0.23f }, MapPoint { 0.77f, 0.76f }, MapPoint { 0.24f, 0.76f } };
    double toDb (double g) { return 20.0 * std::log10 (juce::jmax (1.0e-9, g)); }

    PathData pathOf (std::initializer_list<MapPoint> points) { PathData p; for (auto& q : points) p.points[(size_t) p.count++] = q; return p; }
    const PathData loop = pathOf ({ { 0.31f, 0.35f }, { 0.476f, 0.23f }, { 0.632f, 0.31f }, { 0.705f, 0.52f }, { 0.62f, 0.74f }, { 0.45f, 0.73f }, { 0.33f, 0.58f } });
    double distance (MapPoint a, MapPoint b) { return std::hypot ((double) a.x - b.x, (double) a.y - b.y); }

    /** Slowest and fastest step compared with the average, over one round. */
    std::pair<double, double> speeds (PathType type, const PathData& p, float smooth, int steps = 2000)
    {
        std::vector<double> d;
        auto last = blend::along (type, p, 0.0, smooth);
        for (int i = 1; i <= steps; ++i) { const auto q = blend::along (type, p, (double) i / steps, smooth); d.push_back (distance (last, q)); last = q; }
        const double mean = std::accumulate (d.begin(), d.end(), 0.0) / steps;
        std::sort (d.begin(), d.end());                       // but for the few steps that cut a corner
        return { d[(size_t) steps / 100] / mean, d.back() / mean };
    }
}

static test::Suite blendGains ("blend: gains", []
{
    juce::Random rng (21);
    float off = 0.0f;
    int leaks = 0;
    for (int k = 0; k < 200000; ++k)
    {
        blend::Peaks p;
        for (auto& q : p) q = { rng.nextFloat(), rng.nextFloat() };
        if (k % 7 == 0) p[1] = p[0];
        if (k % 11 == 0) p[3] = p[2] = p[0];
        const auto audible = (unsigned) rng.nextInt (16);
        const MapPoint at = k % 5 == 0 ? p[(size_t) rng.nextInt (4)] : k % 13 == 0 ? MapPoint { (float) rng.nextInt (2), (float) rng.nextInt (2) } : MapPoint { rng.nextFloat(), rng.nextFloat() };
        const auto g = blend::gains ((BlendMode) (k % 3), p, audible, at, k % 4 == 0 ? (float) rng.nextInt (2) : rng.nextFloat());
        float sum = 0.0f;
        for (int i = 0; i < 4; ++i) { sum += g[(size_t) i] * g[(size_t) i]; leaks += ! ((audible >> i) & 1u) && g[(size_t) i] != 0.0f; leaks += ! std::isfinite (g[(size_t) i]); }
        if (audible != 0) off = juce::jmax (off, std::abs (sum - 1.0f));
    }
    test::check (off < 1.0e-5f, "the power is always 1, off by at most " + juce::String (off, 8));
    test::check (leaks == 0, "sources that are off get nothing");

    for (auto mode : { BlendMode::blend, BlendMode::morph })
        for (int i = 0; i < 4; ++i)
        {
            const auto g = blend::gains (mode, peaks, 15, peaks[(size_t) i], 1.0f), w = blend::gains (mode, peaks, 15, peaks[(size_t) i], 0.0f), m = blend::gains (mode, peaks, 15, peaks[(size_t) i], 0.44f);
            float others = 0.0f; for (int j = 0; j < 4; ++j) if (j != i) others = juce::jmax (others, g[(size_t) j]);
            test::check (toDb (others) < -80.0, "on its peak a source is alone, the others at " + str (toDb (others), 1) + " dB");
            test::check (w[(size_t) i] < m[(size_t) i] && m[(size_t) i] < g[(size_t) i] && w[(size_t) i] > 0.6f, "focus narrows: " + str (w[(size_t) i]) + " " + str (m[(size_t) i]) + " " + str (g[(size_t) i]));
        }
    const MapPoint corner[] = { { 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, 1 } };
    for (int i = 0; i < 4; ++i) for (float f : { 0.0f, 1.0f }) test::check (blend::gains (BlendMode::vector, peaks, 15, corner[i], f)[(size_t) i] > 0.99999f, "vector: a source has its corner");
    for (auto mode : { BlendMode::blend, BlendMode::morph, BlendMode::vector })
        for (float f : { 0.0f, 0.5f, 1.0f })
        {
            const blend::Peaks square { corner[0], corner[1], corner[2], corner[3] };
            for (float g : blend::gains (mode, square, 15, { 0.5f, 0.5f }, f)) test::check (std::abs (g - 0.5f) < 1.0e-4f, "in the middle all four are equal");
        }
});

static test::Suite blendSmooth ("blend: gains have no kinks", []
{
    // The change of slope over a step shrinks with the step where a curve is smooth and stays where it has a kink.
    juce::Random rng (4);
    auto bend = [] (BlendMode mode, MapPoint a, MapPoint b, float focus, int steps)
    {
        float worst = 0.0f;
        std::array<float, 4> g0 = blend::gains (mode, peaks, 15, a, focus), g1 = g0;
        for (int i = 1; i <= steps; ++i)
        {
            const float t = (float) i / (float) steps;
            const auto g = blend::gains (mode, peaks, 15, { a.x + t * (b.x - a.x), a.y + t * (b.y - a.y) }, focus);
            if (i > 1) for (size_t k = 0; k < 4; ++k) worst = juce::jmax (worst, std::abs (g[k] - 2.0f * g1[k] + g0[k]) * (float) steps);
            g0 = g1; g1 = g;
        }
        return worst;
    };
    for (auto mode : { BlendMode::blend, BlendMode::morph, BlendMode::vector })
    {
        float worst = 0.0f, jump = 0.0f;
        for (int k = 0; k < 60; ++k)
        {
            MapPoint a { rng.nextFloat(), rng.nextFloat() }, b { rng.nextFloat(), rng.nextFloat() };
            const float focus = (float) (k % 5) * 0.25f;
            if (k % 3 == 0) { const auto p = peaks[(size_t) (k / 3 % 4)]; b = { juce::jlimit (0.0f, 1.0f, 2.0f * p.x - a.x), juce::jlimit (0.0f, 1.0f, 2.0f * p.y - a.y) }; }     // over a peak
            if (k % 3 == 1) { a = peaks[(size_t) (k / 3 % 4)]; b = peaks[(size_t) ((k / 3 + 1) % 4)]; }
            const float coarse = bend (mode, a, b, focus, 500), fine = bend (mode, a, b, focus, 4000);
            if (coarse > 0.02f) worst = juce::jmax (worst, fine / coarse);
            auto last = blend::gains (mode, peaks, 15, a, focus);
            for (int i = 1; i <= 1000; ++i)
            {
                const float t = (float) i * 0.001f;
                const auto g = blend::gains (mode, peaks, 15, { a.x + t * (b.x - a.x), a.y + t * (b.y - a.y) }, focus);
                for (size_t j = 0; j < 4; ++j) jump = juce::jmax (jump, std::abs (g[j] - last[j]));
                last = g;
            }
        }
        test::check (worst < 0.4f, "mode " + juce::String ((int) mode) + ": bends shrink with the step to " + str (worst) + " (smooth: 0.125, a kink: 1)");
        test::check (jump < 0.08f, "mode " + juce::String ((int) mode) + ": largest change over a thousandth of the way " + str (jump));
    }
    // morph: away from where the pair changes, exactly two sound
    int three = 0, places = 0;
    constexpr double strip = 0.071;                             // half the width at full focus
    for (int k = 0; k < 20000; ++k)
    {
        const MapPoint at { rng.nextFloat(), rng.nextFloat() };
        std::array<double, 4> d; for (size_t i = 0; i < 4; ++i) d[i] = distance (at, peaks[i]);
        std::array<size_t, 4> o { 0, 1, 2, 3 }; std::sort (o.begin(), o.end(), [&] (size_t a, size_t b) { return d[a] < d[b]; });
        if ((d[o[2]] * d[o[2]] - d[o[1]] * d[o[1]]) / (2.0 * distance (peaks[o[1]], peaks[o[2]])) < strip || (d[o[2]] * d[o[2]] - d[o[0]] * d[o[0]]) / (2.0 * distance (peaks[o[0]], peaks[o[2]])) < strip) continue;
        ++places;
        const auto g = blend::gains (BlendMode::morph, peaks, 15, at, 1.0f);
        three += g[o[2]] > 0.0f || g[o[3]] > 0.0f || g[o[1]] <= 0.0f;
    }
    test::check (three == 0 && places > 10000, "morph lets only the two nearest sound (" + juce::String (three) + " of " + juce::String (places) + " places do not)");
});

static test::Suite blendPath ("blend: paths", []
{
    for (float smooth : { 0.0f, 0.3f, 0.6f, 1.0f })
    {
        const auto [slow, fast] = speeds (PathType::drawn, loop, smooth);
        test::check (slow > 0.97 && fast < 1.03, "a drawn loop has a constant speed: " + str (slow) + " .. " + str (fast) + " at smooth " + str (smooth, 1));
        for (int i = 0; i < loop.count; ++i)
        {
            double near = 1.0;
            for (int k = 0; k < 4000; ++k) near = juce::jmin (near, distance (blend::along (PathType::drawn, loop, k / 4000.0, smooth), loop.points[(size_t) i]));
            test::check (near < 0.0005, "the path goes through its points, " + str (near, 5) + " past");
        }
        test::check (distance (blend::along (PathType::drawn, loop, 0.0, smooth), loop.points[0]) < 1.0e-6 && distance (blend::along (PathType::drawn, loop, 0.9999999, smooth), loop.points[0]) < 1.0e-4, "it begins and ends at the first point");
        test::check (distance (blend::along (PathType::drawn, loop, 3.37, smooth), blend::along (PathType::drawn, loop, 0.37, smooth)) < 1.0e-5, "every round is the same");
    }
    // corners: how sharply the direction turns at the points
    auto turn = [] (float smooth)
    {
        double worst = 0.0;
        for (int i = 2; i < 4000; ++i)
        {
            const auto a = blend::along (PathType::drawn, loop, (i - 2) / 4000.0, smooth), b = blend::along (PathType::drawn, loop, (i - 1) / 4000.0, smooth), c = blend::along (PathType::drawn, loop, i / 4000.0, smooth);
            const double t = std::atan2 (c.y - b.y, c.x - b.x) - std::atan2 (b.y - a.y, b.x - a.x);
            worst = juce::jmax (worst, std::abs (std::remainder (t, juce::MathConstants<double>::twoPi)));
        }
        return worst;
    };
    const double sharp = turn (0.0f), round = turn (1.0f);
    test::check (sharp > 0.5 && round < 0.08, "smooth rounds the corners: " + str (sharp) + " to " + str (round) + " rad");
    // straight lines
    {
        double off = 0.0;
        for (int k = 0; k < 3000; ++k)
        {
            const auto q = blend::along (PathType::drawn, loop, k / 3000.0, 0.0f);
            double best = 1.0;
            for (int i = 0; i < loop.count; ++i)
            {
                const auto a = loop.points[(size_t) i], b = loop.points[(size_t) ((i + 1) % loop.count)];
                const double dx = b.x - a.x, dy = b.y - a.y, t = juce::jlimit (0.0, 1.0, ((q.x - a.x) * dx + (q.y - a.y) * dy) / (dx * dx + dy * dy));
                best = juce::jmin (best, std::hypot (q.x - a.x - t * dx, q.y - a.y - t * dy));
            }
            off = juce::jmax (off, best);
        }
        test::check (off < 1.0e-5, "without smooth it runs in straight lines, " + juce::String (off, 7) + " beside them");
    }
    const auto [slow, fast] = speeds (PathType::eight, loop, 0.0f);
    test::check (slow > 0.93 && fast < 1.07, "figure eight: speed " + str (slow) + " .. " + str (fast));
    const auto [slowC, fastC] = speeds (PathType::circle, {}, 0.0f);
    test::check (slowC > 0.99 && fastC < 1.01 && distance (blend::along (PathType::circle, {}, 0.3, 0.0f), {}) > 0.25, "circle: speed " + str (slowC) + " .. " + str (fastC));

    // awkward drawings: one point, two, all in one place, doubled ones, wild ones with 32
    juce::Random rng (8);
    double step = 0.0;
    bool inside = true;
    auto walk = [&] (PathType type, const PathData& p, float smooth, double length)
    {
        auto last = blend::along (type, p, 0.0, smooth);
        for (int i = 1; i <= 2000; ++i)
        {
            const auto q = blend::along (type, p, i / 2000.0, smooth);
            inside = inside && std::isfinite (q.x) && std::isfinite (q.y) && q.x >= 0.0f && q.x <= 1.0f && q.y >= 0.0f && q.y <= 1.0f;
            step = juce::jmax (step, distance (last, q) * 2000.0 / length);
            last = q;
        }
    };
    for (int k = 0; k < 60; ++k)
    {
        PathData p;
        p.count = k < 34 ? k : 32;
        for (auto& q : p.points) q = { rng.nextFloat(), rng.nextFloat() };
        if (k % 4 == 1) for (int i = 1; i < p.count; i += 2) p.points[(size_t) i] = p.points[(size_t) i - 1];
        if (k % 8 == 3) p.points.fill ({ 0.4f, 0.4f });
        double length = 0.05;
        for (int i = 0; i < juce::jmin (32, p.count); ++i) length += distance (p.points[(size_t) i], p.points[(size_t) ((i + 1) % juce::jmin (32, p.count))]);
        for (auto type : { PathType::still, PathType::drawn, PathType::circle, PathType::eight }) walk (type, p, (float) (k % 3) * 0.5f, type == PathType::drawn ? length : 3.5);
    }
    test::check (inside, "every path stays in the window");
    test::check (step < 1.6, "no path jumps: at most " + str (step, 2) + " times the speed of the straight lines");
    test::check (distance (blend::along (PathType::still, loop, 0.4, 1.0f), loop.points[0]) <= 0.0, "still point: the first");

    // wander
    double far = 0.0, quick = 0.0, sx = 0.0, sxx = 0.0;
    float lo = 1.0f, hi = 0.0f;
    for (std::uint32_t seed : { 0u, 1u, 77u })
    {
        auto last = blend::along (PathType::wander, {}, 0.0, 0.0f, seed);
        for (int i = 1; i <= 200000; ++i)
        {
            const auto q = blend::along (PathType::wander, {}, i * 0.001, 0.0f, seed);
            quick = juce::jmax (quick, distance (last, q) * 1000.0);
            lo = juce::jmin (lo, q.x, q.y); hi = juce::jmax (hi, q.x, q.y);
            sx += q.x; sxx += q.x * q.x;
            last = q;
        }
    }
    for (int i = 0; i < 1000; ++i) far += distance (blend::along (PathType::wander, {}, i * 0.1, 0.0f, 1), blend::along (PathType::wander, {}, i * 0.1, 0.0f, 2)) * 0.001;
    const double mean = sx / 600000.0, spread = std::sqrt (sxx / 600000.0 - mean * mean);
    test::check (quick < 4.0, "wander: at most " + str (quick, 2) + " windows in a round");
    test::check (lo > 0.0f && hi < 1.0f && lo < 0.12f && hi > 0.88f && spread > 0.17 && std::abs (mean - 0.5) < 0.05, "wander uses the window: " + str (lo) + " .. " + str (hi) + ", spread " + str (spread));
    test::check (far > 0.2, "voices with other seeds go other ways: " + str (far));
    test::check (distance (blend::along (PathType::wander, loop, 12345.678, 0.0f, 9), blend::along (PathType::wander, {}, 12345.678, 1.0f, 9)) <= 0.0, "wander depends on phase and seed only");
});

static test::Suite blendTime ("blend: time", []
{
    PathData full; full.count = 32;
    juce::Random rng (3);
    for (auto& q : full.points) q = { rng.nextFloat(), rng.nextFloat() };
    float sum = 0.0f;
    auto measure = [&] (auto&& f) { const double t = test::threadMs(); for (int i = 0; i < 200000; ++i) sum += f (i); return (test::threadMs() - t) * 5.0; };     // ns each
    const double g = measure ([&] (int i) { return blend::gains (BlendMode::blend, peaks, 15, { (float) (i % 997) / 997.0f, 0.3f }, 0.44f)[0]; });
    const double m = measure ([&] (int i) { return blend::gains (BlendMode::morph, peaks, 15, { (float) (i % 997) / 997.0f, 0.3f }, 0.44f)[0]; });
    const double v = measure ([&] (int i) { return blend::gains (BlendMode::vector, peaks, 15, { (float) (i % 997) / 997.0f, 0.3f }, 0.44f)[0]; });
    const double a = measure ([&] (int i) { return blend::along (PathType::drawn, loop, i * 0.00137, 0.6f).x; });
    const double b = measure ([&] (int i) { return blend::along (PathType::drawn, full, i * 0.00137, 0.6f).x; });
    const double w = measure ([&] (int i) { return blend::along (PathType::wander, full, i * 0.00137, 0.6f).x; });
    std::cout << "  ns a call: blend " << str (g, 0) << ", morph " << str (m, 0) << ", vector " << str (v, 0) << ", path of 7 " << str (a, 0) << ", of 32 " << str (b, 0) << ", wander " << str (w, 0) << (sum > 1.0e30f ? "!" : "") << std::endl;
    test::check (g < 1000.0 && m < 1000.0 && v < 1000.0 && a < 2000.0 && b < 5000.0 && w < 1000.0, "blend maths is quick enough to run once a voice and chunk");
});

//============================================================================== the performer
namespace
{
    using Msg = juce::MidiMessage;
    /** What a new instance has, with everything the Performer does switched off. */
    Settings plainSettings()
    {
        static const Settings s = []
        {
            auto d = Settings::defaults();
            d.chords = {}; d.strum = {}; d.arp = {}; d.holdToScale = d.clipOn = false; d.key = 9; d.scale = 1;
            d.patch.numChords = 0;
            for (auto& c : d.patch.clips) c = {};
            return d;
        }();
        return s;
    }
    struct Heard { std::int64_t at; bool on; int note; float velocity; bool operator== (const Heard& o) const { return at == o.at && on == o.on && note == o.note && std::abs (velocity - o.velocity) < 1.0e-6f; } };

    /** Plays a Performer in blocks and checks what every block must keep to. */
    struct Rig
    {
        std::unique_ptr<Performer> p = std::make_unique<Performer>();
        Settings s = plainSettings();
        Transport t;
        double fs;
        std::int64_t now = 0;
        std::vector<Heard> heard;
        std::array<bool, 128> sounding {};
        int ons = 0, offs = 0, broken = 0, allocations = 0;
        std::vector<std::pair<std::int64_t, Msg>> queue;        // sorted by time

        explicit Rig (double rate = 48000.0, double bpm = 120.0) : fs (rate) { t.bpm = bpm; t.playing = true; p->prepare (rate); }
        void at (double seconds, const Msg& m) { queue.push_back ({ (std::int64_t) std::llround (seconds * fs), m }); std::stable_sort (queue.begin(), queue.end(), [] (auto& a, auto& b) { return a.first < b.first; }); }
        void key (int note, double from, double to, float velocity = 0.8f) { at (from, Msg::noteOn (1, note, velocity)); at (to, Msg::noteOff (1, note)); }
        void block (int n)
        {
            size_t used = 0;
            while (used < queue.size() && queue[used].first < now + n) { p->handle (queue[used].second, (int) (queue[used].first - now)); ++used; }
            queue.erase (queue.begin(), queue.begin() + (std::ptrdiff_t) used);
            test::startCounting();
            p->process (n, s, t);
            allocations += test::stopCounting();
            int last = 0; bool lastOn = false;
            for (auto& e : *p)
            {
                broken += e.offset < last || e.offset >= n || (e.offset == last && lastOn && ! e.on) || e.note < 0 || e.note > 127;
                broken += e.on == sounding[(size_t) e.note] || (e.on && ! (e.velocity > 0.0f && e.velocity <= 1.0f));
                sounding[(size_t) e.note] = e.on;
                (e.on ? ons : offs)++;
                last = e.offset; lastOn = e.on;
                heard.push_back ({ now + e.offset, e.on, e.note, e.on ? e.velocity : 0.0f });
            }
            for (int k = 0; k < 128; ++k) broken += p->isSounding (k) != sounding[(size_t) k];
            now += n;
            t.beat += n * t.bpm / (60.0 * fs);
        }
        void run (double seconds, int size = 512) { const auto end = (std::int64_t) std::llround (seconds * fs); while (now < end) block ((int) juce::jmin ((std::int64_t) size, end - now)); }

        std::vector<int> onNotes() const { std::vector<int> v; for (auto& e : heard) if (e.on) v.push_back (e.note); return v; }
        std::vector<std::int64_t> onTimes() const { std::vector<std::int64_t> v; for (auto& e : heard) if (e.on) v.push_back (e.at); return v; }
        std::vector<int> soundingNotes() const { std::vector<int> v; for (int k = 0; k < 128; ++k) if (sounding[(size_t) k]) v.push_back (k); return v; }
        bool silent() const { return ons == offs && soundingNotes().empty() && p->isIdle(); }
    };
    void finish (Rig& r, const juce::String& what) { test::check (r.silent() && r.broken == 0, what + ": " + juce::String (r.ons) + " ons, " + juce::String (r.offs) + " offs, " + juce::String (r.broken) + " broken rules, idle " + juce::String ((int) r.p->isIdle())); }
    juce::String times (const std::vector<std::int64_t>& v) { juce::String s; for (auto n : v) s << (juce::int64) n << " "; return s.trim(); }
    constexpr int div16 = 14, div8 = 11, div4 = 8;

    void addClip (Settings& s, int slot, int bars, const std::vector<ClipNote>& notes)
    {
        auto& c = s.patch.clips[(size_t) slot];
        c.bars = bars; c.count = 0;
        for (auto& n : notes) c.notes[(size_t) c.count++] = n;
    }
    void addChords (Settings& s, const std::vector<Chord>& chords) { s.patch.numChords = 0; for (auto& c : chords) s.patch.chords[(size_t) s.patch.numChords++] = c; }
}

static test::Suite performKeys ("perform: keys, pedal, scale", []
{
    {
        Rig r;
        r.at (0.01, Msg::noteOn (1, 60, (juce::uint8) 64)); r.at (0.0100208, Msg::noteOn (1, 64, (juce::uint8) 127)); r.at (0.5, Msg::noteOff (1, 60)); r.at (0.6, Msg::noteOn (1, 64, (juce::uint8) 0));
        r.run (0.3, 100);
        test::check (r.p->isKeyDown (60) && r.p->isSounding (64) && ! r.p->isIdle() && theory::chordName (r.p->getChord()) == "C", "keys are seen");
        r.run (1.0, 100);
        const std::vector<Heard> expected { { 480, true, 60, 64 / 127.0f }, { 481, true, 64, 1.0f }, { 24000, false, 60, 0 }, { 28800, false, 64, 0 } };
        test::check (r.heard == expected, "keys go through to the sample");
        test::check (! r.p->isKeyDown (60), "and are up again");
        finish (r, "keys");
    }
    {
        // the pedal; a key played again under it; two offs for one key; a key without length
        Rig r;
        r.at (0.0, Msg::controllerEvent (1, 64, 127));
        r.key (60, 0.1, 0.2); r.key (60, 0.3, 0.4); r.key (64, 0.3, 0.6); r.at (0.65, Msg::noteOff (1, 60));
        r.at (0.5, Msg::controllerEvent (1, 64, 0));
        r.run (0.45);
        test::check (text (r.soundingNotes()) == "60 64", "the pedal holds: " + text (r.soundingNotes()));
        r.run (0.55);
        test::check (text (r.soundingNotes()) == "64", "the pedal lets go of what no key holds");
        r.key (72, 0.7, 0.7);
        r.at (0.8, Msg::controllerEvent (1, 64, 127)); r.key (50, 0.81, 0.82); r.at (0.9, Msg::allNotesOff (1)); r.key (52, 0.95, 0.96); r.at (0.97, Msg::allSoundOff (1));
        r.run (0.92);
        test::check (r.soundingNotes().empty(), "all notes off also ends what the pedal holds");
        r.run (1.2);
        test::check (text (r.onNotes()) == "60 60 64 72 50 52", "all were heard: " + text (r.onNotes()));
        finish (r, "pedal");
    }
    {
        Rig r;
        r.s.holdToScale = true;
        r.key (61, 0.1, 0.3); r.key (60, 0.2, 0.5); r.key (66, 0.6, 0.7);
        r.run (0.4);
        test::check (text (r.soundingNotes()) == "60", "C# and C are both C in A minor, and it stays until both are up");
        r.run (1.0);
        test::check (text (r.onNotes()) == "60 60 65", "held to the scale: " + text (r.onNotes()));
        finish (r, "scale");
    }
});

static test::Suite performChords ("perform: chords and strums", []
{
    {
        Rig r;
        r.s.chords.oneFinger = true;
        r.key (57, 0.1, 0.5); r.key (60, 0.3, 0.7);
        r.run (0.2);
        test::check (text (r.soundingNotes()) == text (voiced (held ({ 9, 0, 4, 7 }), 57, 0.3f)) && theory::chordName (r.p->getChord()) == "Am7", "one finger on A plays Am7: " + text (r.soundingNotes()));
        r.run (0.4);
        const int both = (int) r.soundingNotes().size();
        r.run (0.6);
        test::check (text (r.soundingNotes()) == text (voiced (held ({ 0, 4, 7, 11 }), 60, 0.3f)) && both < 8, "notes that both chords have stay: " + text (r.soundingNotes()));
        r.s.chords.followScale = false;
        r.key (61, 0.8, 0.9);
        r.run (0.85);
        test::check (theory::chordName (r.p->getChord()) == "C#m7", "a fixed shape moves with the key: " + theory::chordName (r.p->getChord()));
        r.run (1.0);
        finish (r, "one finger");
    }
    {
        Rig r;
        addChords (r.s, { held ({ 9, 0, 4, 7 }), held ({ 5, 9, 0, 4, 7 }), held ({ 4, 7, 0 }) });
        r.key (38, 0.1, 0.2); r.key (40, 0.4, 0.6); r.key (62, 0.45, 0.6); r.key (41, 0.7, 0.8);
        r.run (0.15);
        test::check (text (r.soundingNotes()) == "38" && r.p->getChordKey() < 0, "unless the pads are on keys D1 is a D");
        r.run (0.3);
        r.s.chords.padsOnKeys = true;
        r.run (0.5);
        test::check (r.p->getChordKey() == 2 && text (r.soundingNotes()) == text (voiced (held ({ 4, 7, 0 }), 48, 0.3f)) + " 62", "E1 plays the third chord above C2, other keys themselves: " + text (r.soundingNotes()));
        r.run (0.75);
        test::check (text (r.soundingNotes()) == "41", "a key without a chord is a key");
        r.run (1.0);
        finish (r, "chord keys");
    }
    {
        // a pad of the window plays its chord whatever its key does, and the key is a key again after it
        Rig r;
        addChords (r.s, { held ({ 9, 0, 4, 7 }), held ({ 5, 9, 0, 4, 7 }), held ({ 4, 7, 0 }) });
        const auto third = text (voiced (held ({ 4, 7, 0 }), 48, 0.3f));
        r.p->handlePad (2, 100, 0);
        r.run (0.1);
        test::check (text (r.soundingNotes()) == third && r.p->isPadDown (40) && ! r.p->isPadDown (36), "a pad: " + text (r.soundingNotes()));
        r.p->handlePad (2, 0, 0);
        r.run (0.2);
        test::check (r.soundingNotes().empty() && ! r.p->isPadDown (40), "let go");
        r.p->handlePad (2, 100, 0); r.p->handlePad (2, 0, 0); r.p->handlePad (0, 100, 0);
        r.run (0.3);
        test::check (text (r.soundingNotes()) == text (voiced (held ({ 9, 0, 4, 7 }), 48, 0.3f)), "one after the other in the same block: " + text (r.soundingNotes()));
        r.p->handlePad (0, 0, 0);
        r.key (40, 0.35, 0.5);
        r.run (0.4);
        test::check (text (r.soundingNotes()) == "40", "its key is a key: " + text (r.soundingNotes()));
        r.run (1.0);
        finish (r, "pads");
    }
    auto strum = [] (auto&& change, double heldFor = 1.5)
    {
        Rig r;
        r.s.chords.oneFinger = true; r.s.chords.size = 11; r.s.chords.spread = 0.0f; r.s.strum.timeMs = 100.0f;
        change (r.s);
        r.key (57, 0.1, 0.1 + heldFor, 0.5f);
        r.run (2.0, 333);
        finish (r, "strum");
        return r.heard;
    };
    auto onsOf = [] (const std::vector<Heard>& h) { std::vector<Heard> v; for (auto& e : h) if (e.on) v.push_back (e); return v; };
    {
        const auto even = onsOf (strum ([] (Settings&) {}));
        bool ok = even.size() == 6;
        for (size_t i = 0; ok && i < 6; ++i) ok = even[i].at == 4800 + (std::int64_t) i * 960 && (i == 0 || even[i].note > even[i - 1].note) && std::abs (even[i].velocity - 0.5f) < 0.005f;
        test::check (ok, "six notes over 100 ms, low to high");
        const auto early = onsOf (strum ([] (Settings& s) { s.strum.lean = -0.8f; })), late = onsOf (strum ([] (Settings& s) { s.strum.lean = 0.8f; s.strum.order = StrumOrder::down; s.strum.slope = -0.5f; }));
        test::check (early[3].at < even[3].at - 1000 && early[5].at == even[5].at && late[2].at > even[2].at + 1000 && late[5].at == even[5].at, "lean bunches at the start or at the end");
        test::check (late[0].note > late[5].note && late[5].velocity < late[0].velocity * 0.6f && late[5].velocity > 0.2f, "high to low, softer and softer");
        const auto outside = onsOf (strum ([] (Settings& s) { s.strum.order = StrumOrder::outside; s.strum.slope = 1.0f; }));
        test::check (outside[0].note < outside[1].note && outside[1].note > outside[2].note && outside[1].note > outside[3].note && outside[2].note > outside[0].note && outside[5].velocity > outside[0].velocity, "outside in, louder and louder");
        const auto loose = onsOf (strum ([] (Settings& s) { s.strum.loose = 1.0f; })), loose2 = onsOf (strum ([] (Settings& s) { s.strum.loose = 1.0f; }));
        double off = 0.0; for (size_t i = 0; i < 6; ++i) off = juce::jmax (off, std::abs ((double) (loose[i].at - even[i].at)));
        test::check (loose.size() == 6 && loose == loose2 && loose[0].at == 4800 && off > 48.0 && off < 1500.0, "loose moves notes by up to " + str (off / 48.0, 1) + " ms");
        test::check (onsOf (strum ([] (Settings& s) { s.strum.timeMs = 1000.0f; }, 0.45)).size() == 3, "a key let go ends its strum");
    }
    {
        // again on every quarter; the first one is late for the beat, the second key early
        Rig r;
        r.s.chords.oneFinger = true; r.s.chords.size = 3; r.s.strum.timeMs = 30.0f; r.s.strum.repeat = true; r.s.arp.division = div4;
        r.key (57, 0.02, 1.9);
        r.run (2.5, 256);
        std::vector<std::int64_t> starts; for (auto& e : r.heard) if (e.on && e.note == 57) starts.push_back (e.at);
        test::check (times (starts) == "960 24000 48000 72000", "strums come again on the beat: " + times (starts));
        test::check (r.ons == 12, "whole chords every time");
        finish (r, "repeat");
        Rig e;
        e.s = r.s;
        e.key (57, 0.47, 1.2);
        e.run (2.0);
        starts.clear(); for (auto& h : e.heard) if (h.on && h.note == 57) starts.push_back (h.at);
        test::check (times (starts) == "22560 48000", "one just before the beat is not doubled: " + times (starts));
    }
});

static test::Suite performArp ("perform: arpeggiator", []
{
    auto play = [] (ArpMode mode, int octaves, int steps, auto&& change)
    {
        Rig r;
        r.s.arp = { true, mode, div16, octaves, 0.5f, 0.0f };
        change (r);
        r.key (64, 0.0, steps * 0.125 - 0.01, 0.5f); r.key (60, 0.0, steps * 0.125 - 0.01, 1.0f); r.key (67, 0.0, steps * 0.125 - 0.01, 0.75f);
        r.run (steps * 0.125 + 1.0, 441);
        finish (r, "arp mode " + juce::String ((int) mode));
        return r;
    };
    auto none = [] (Rig&) {};
    auto is = [] (const Rig& r, const char* expected, const char* what) { test::check (text (r.onNotes()) == expected, juce::String (what) + ": " + text (r.onNotes())); };
    const auto up = play (ArpMode::up, 1, 7, none);
    is (up, "60 64 67 60 64 67 60", "up");
    bool grid = true, gate = true;
    for (size_t i = 0; i < up.heard.size(); ++i) { const auto& e = up.heard[i]; if (e.on) { grid = grid && e.at == (std::int64_t) (i / 2) * 6000; gate = gate && i + 1 < up.heard.size() && up.heard[i + 1].at == e.at + 3000; } }
    test::check (grid && gate, "on every sixteenth to the sample, half of it long");
    test::check (std::abs (up.heard[0].velocity - 1.0f) < 0.01f && std::abs (up.heard[2].velocity - 0.5f) < 0.01f, "each with the velocity of its key");
    is (play (ArpMode::down, 2, 7, none), "79 76 72 67 64 60 79", "down over two octaves");
    is (play (ArpMode::upDown, 1, 9, none), "60 64 67 64 60 64 67 64 60", "up and down");
    is (play (ArpMode::played, 2, 7, none), "64 60 67 76 72 79 64", "as played");
    is (play (ArpMode::chord, 2, 3, none), "60 64 67 72 76 79 60 64 67", "chord");
    {
        const auto r = play (ArpMode::random, 1, 64, none);
        const auto v = r.onNotes();
        int same = 0; std::array<int, 128> seen {};
        for (size_t i = 0; i < v.size(); ++i) { ++seen[(size_t) v[i]]; same += i > 0 && v[i] == v[i - 1]; }
        test::check (v.size() == 64 && same == 0 && seen[60] > 12 && seen[64] > 12 && seen[67] > 12, "random uses all and repeats none: " + juce::String (seen[60]) + " " + juce::String (seen[64]) + " " + juce::String (seen[67]));
    }
    {
        const auto r = play (ArpMode::up, 1, 8, [] (Rig& x) { x.s.arp.swing = 1.0f / 1.5f; x.s.arp.gate = 1.0f; });
        const auto v = r.onTimes();
        test::check (v[0] == 0 && std::abs (v[1] - 8000) <= 1 && v[2] == 12000 && std::abs (v[3] - 20000) <= 1, "two thirds of swing make triplets: " + times (v));
        bool legato = true; for (size_t i = 1; i + 1 < r.heard.size(); i += 2) legato = legato && ! r.heard[i].on && r.heard[i].at == r.heard[i + 1].at;
        test::check (legato, "a gate of 100 % leaves no gap and no overlap");
    }
    {
        // twice as long as a step: every note overlaps the next one
        const auto r = play (ArpMode::up, 1, 8, [] (Rig& x) { x.s.arp.gate = 2.0f; });
        int now = 0, most = 0; for (auto& e : r.heard) { now += e.on ? 1 : -1; most = juce::jmax (most, now); }
        test::check (most == 2, "a gate of 200 % overlaps two notes: " + juce::String (most));
        Rig one; one.s.arp = { true, ArpMode::up, div16, 1, 2.0f, 0.0f }; one.key (60, 0.0, 0.9); one.run (2.0);
        test::check (one.ons == 8, "a single note with a long gate is struck on every step");
        finish (one, "long gate");
    }
    {
        // the first finger a little late, then in the middle of a step; fingers of a chord one after the other
        Rig r; r.s.arp = { true, ArpMode::up, div8, 1, 0.5f, 0.0f };
        r.key (60, 0.02, 0.4); r.key (62, 0.62, 1.2);
        r.run (2.0, 128);
        test::check (times (r.onTimes()) == "960 12000 36000 48000", "a late key still catches its step, a very late one waits: " + times (r.onTimes()));
        finish (r, "late");
        Rig c; c.s.arp = { true, ArpMode::chord, div4, 1, 0.5f, 0.0f };
        c.key (60, 0.51, 0.9); c.key (64, 0.52, 0.9); c.key (67, 0.53, 0.9); c.key (71, 0.65, 0.9);
        c.run (2.0, 128);
        test::check (text (c.onNotes()) == "60 64 67" && c.heard[3].at == c.heard[5].at, "chord: late fingers join the step: " + text (c.onNotes()));
        finish (c, "late chord");
    }
    {
        // chords through the arp, changing under it
        Rig r; r.s.arp = { true, ArpMode::up, div16, 1, 0.8f, 0.0f }; r.s.chords.oneFinger = true; r.s.chords.spread = 0.0f; r.s.chords.size = 3;
        r.key (57, 0.0, 1.9);
        r.run (0.99);
        test::check (text (r.onNotes()) == "57 60 64 57 60 64 57 60", "a chord through the arp: " + text (r.onNotes()));
        r.heard.clear();
        r.s.chords.oneFinger = false;
        r.run (1.4);
        test::check (text (r.onNotes()) == "57 57 57 57", "chord mode off under a held key: " + text (r.onNotes()));
        r.s.arp.on = false;
        r.run (1.6);
        test::check (text (r.soundingNotes()) == "57", "arp off: the key sounds on by itself");
        r.s.arp.on = true;
        r.heard.clear();
        r.run (1.8);
        test::check (r.heard.size() > 1 && ! r.heard[0].on && r.onNotes().size() == 2, "arp on: it takes over");
        r.run (3.0);
        finish (r, "changes under the arp");
    }
    {
        // the song jumps back, then on by an odd amount
        Rig r; r.s.arp = { true, ArpMode::up, div16, 1, 0.5f, 0.0f };
        r.key (60, 0.0, 9.0);
        r.run (1.0, 480);
        r.t.beat = 0.0; r.run (1.5, 480);
        r.t.beat = 7.1; r.heard.clear(); r.run (2.0, 480);
        const auto v = r.onTimes();
        bool ok = v.size() > 3;
        for (auto at : v) { const double beat = 7.1 + (double) (at - 72000) / 24000.0; ok = ok && std::abs (beat * 4.0 - std::round (beat * 4.0)) < 4.0 / 24000.0; }
        test::check (ok, "the arp stays on the song's grid when the song jumps");
        r.run (10.0);
        finish (r, "jumps");
    }
});

static test::Suite performAtRest ("perform: while the song stands still the first key begins the grid", []
{
    const std::vector<ClipNote> line { { 0.0f, 0.5f, 60, 0.8f }, { 1.0f, 0.5f, 63, 0.4f }, { 2.0f, 1.5f, 67, 1.0f } };
    juce::Random rng (4);
    for (int division : { div16, div8, div4 })
        for (int size : { 1, 64, 700 })
        {
            Rig r;
            r.t.playing = false; r.t.beat = rng.nextDouble() * 50.0;
            r.s.arp = { true, ArpMode::up, division, 1, 0.5f, 0.0f };
            // the second key joins the first one's grid; then a new first key, and one in the very block in which the last goes up
            const double step = divisionBeats (division) * 0.5;
            r.key (60, 0.0137, 0.0137 + 2.4 * step); r.key (64, 0.0137 + 0.5 * step, 0.0137 + 2.4 * step);
            r.key (67, 3.0203, 3.03); r.key (69, 3.0301, 3.04);
            r.run (4.0, size);
            const auto sample = [&] (double seconds) { return (juce::int64) std::llround (seconds * 48000.0); };
            const auto expected = juce::String (sample (0.0137)) + " " + juce::String (sample (0.0137) + sample (step)) + " " + juce::String (sample (0.0137) + 2 * sample (step)) + " " + juce::String (sample (3.0203)) + " " + juce::String (sample (3.0301));
            test::check (times (r.onTimes()) == expected, "arp, steps of " + str (step) + " s, blocks of " + juce::String (size) + ": " + times (r.onTimes()) + " instead of " + expected);
            finish (r, "arp at rest");
        }
    for (int i = 0; i < 6; ++i)
    {
        Rig r;
        r.t.playing = false; r.t.beat = rng.nextDouble() * 50.0;
        r.s.clipOn = true; addClip (r.s, 0, 1, line);
        r.key (62, 0.1, 1.9);
        r.run (3.0);
        test::check (text (r.onNotes()) == "62 65 69" && times (r.onTimes()) == "4800 28800 52800", "a clip starts at its beginning: " + times (r.onTimes()));
        finish (r, "clip at rest");
    }
    {
        // the song starts under a held key: from then on its own grid counts; it stops, and the grid goes on
        Rig r;
        r.t.playing = false; r.t.beat = 3.3;
        r.s.arp = { true, ArpMode::up, div8, 1, 0.5f, 0.0f };
        r.key (60, 0.05, 5.0);
        r.run (1.0, 480);
        r.t.beat = 0.1; r.t.playing = true; r.heard.clear();
        r.run (2.0, 480);
        r.t.playing = false;
        r.run (3.0, 480);
        bool ok = r.onTimes().size() == 8;
        for (auto at : r.onTimes()) { const double beat = 0.1 + (double) (at - 48000) / 24000.0; ok = ok && std::abs (beat * 2.0 - std::round (beat * 2.0)) < 4.0 / 24000.0; }
        test::check (ok, "on the song's eighths once it plays: " + times (r.onTimes()));
        r.run (6.0);
        finish (r, "start and stop");
    }
});

static test::Suite performClip ("perform: clips", []
{
    const std::vector<ClipNote> line { { 0.0f, 0.5f, 60, 0.8f }, { 1.0f, 0.5f, 63, 0.4f }, { 2.0f, 1.5f, 67, 1.0f }, { 3.5f, 1.0f, 72, 0.8f } };
    {
        Rig r;
        r.s.clipOn = true; r.s.clipSlot = 1; addClip (r.s, 1, 1, line);
        r.key (62, 0.0, 3.99, 1.0f);
        r.run (0.6);
        test::check (std::abs (r.p->getClipBeat() - 1.2f) < 0.03f, "it says where it is: " + str (r.p->getClipBeat()));
        r.run (5.0, 700);
        test::check (text (r.onNotes()) == "62 65 69 74 62 65 69 74", "a key plays the clip around itself: " + text (r.onNotes()));
        test::check (times (r.onTimes()) == "0 24000 48000 84000 96000 120000 144000 180000", "on the song's beat: " + times (r.onTimes()));
        test::check (r.heard[1].at == 12000 && std::abs (r.heard[2].velocity - 0.4f) < 0.01f && r.p->getClipBeat() < 0.0f, "lengths and velocities are those of the clip");
        const auto last = std::find_if (r.heard.begin(), r.heard.end(), [] (auto& e) { return ! e.on && e.note == 74; });
        test::check (last->at == 108000, "a note rings on over the end of the clip");
        finish (r, "clip");
    }
    {
        // under way, loops of the song and jumps
        Rig r;
        r.s.clipOn = true; addClip (r.s, 0, 1, line);
        r.key (60, 1.2, 8.0);
        r.run (1.3);
        test::check (text (r.soundingNotes()) == "67", "a long note under way sounds with the key");
        const auto before = r.heard.size();
        r.t.beat -= 1.0 / 0.25 * 1.0;                               // four beats back: the same place in the clip
        r.run (1.35);
        test::check (r.heard.size() == before, "a jump by whole rounds changes nothing");
        r.t.beat = 100.25;                                          // where the first note is under way
        r.run (1.36);
        test::check (text (r.soundingNotes()) == "60", "a jump elsewhere plays what is there: " + text (r.soundingNotes()));
        addClip (r.s, 2, 2, { { 0.0f, 8.0f, 48, 0.8f } });
        r.s.clipSlot = 2;
        r.run (1.4);
        test::check (text (r.soundingNotes()) == "48", "another clip takes over at once: " + text (r.soundingNotes()));
        r.s.clipOn = false;
        r.run (1.5);
        test::check (text (r.soundingNotes()) == "60", "clip off: the key is a key again: " + text (r.soundingNotes()));
        r.s.clipOn = true; r.s.clipSlot = 0;
        r.run (6.0);
        r.s.patch.clips[0].count = 0;                               // emptied while it plays
        r.run (9.0);
        finish (r, "clip changes");
    }
    {
        // through chord keys and the arp together
        Rig r;
        r.s.clipOn = true; r.s.chords.oneFinger = true; r.s.chords.size = 3; r.s.arp = { true, ArpMode::up, div16, 1, 0.5f, 0.0f };
        addClip (r.s, 0, 1, { { 0.0f, 1.0f, 60, 0.8f }, { 2.0f, 1.0f, 65, 0.8f } });
        r.key (60, 0.0, 1.95);
        r.run (3.0);
        test::check (text (r.onNotes()) == "60 64 67 60 65 69 72 65", "clip into chords into arp: " + text (r.onNotes()));
        finish (r, "clip, chords, arp");
    }
});

namespace
{
    void randomSettings (Settings& s, juce::Random& rng)
    {
        auto chance = [&] (float p) { return rng.nextFloat() < p; };
        s.chords = { chance (0.4f), chance (0.4f), chance (0.7f), std::array { 3, 7, 9, 11 }[(size_t) rng.nextInt (4)], rng.nextFloat(), rng.nextInt (6), rng.nextInt (4) };
        s.strum = { chance (0.5f) ? rng.nextFloat() * 400.0f : 0.0f, rng.nextFloat() * 2 - 1, chance (0.5f) ? rng.nextFloat() : 0.0f, rng.nextFloat() * 2 - 1, (StrumOrder) rng.nextInt (4), chance (0.3f) };
        s.arp = { chance (0.4f), (ArpMode) rng.nextInt (6), rng.nextInt (18), 1 + rng.nextInt (4), 0.05f + 1.95f * rng.nextFloat(), chance (0.5f) ? rng.nextFloat() : 0.0f };
        s.key = rng.nextInt (12); s.scale = rng.nextInt (12); s.holdToScale = chance (0.4f);
        s.clipOn = chance (0.3f); s.clipSlot = rng.nextInt (4);
        s.patch.numChords = rng.nextInt (9);
        for (auto& c : s.patch.chords) c = theory::analyse ((std::uint16_t) rng.nextInt (4096), rng.nextInt (12));
        for (auto& c : s.patch.clips)
        {
            c.bars = 1 << rng.nextInt (4);
            c.count = rng.nextInt (chance (0.1f) ? 129 : 20);
            for (int i = 0; i < c.count; ++i) c.notes[(size_t) i] = { rng.nextFloat() * 4.0f * (float) c.bars, chance (0.1f) ? 0.0f : rng.nextFloat() * 3.0f, 36 + rng.nextInt (48), rng.nextFloat() };
        }
    }
}

static test::Suite performBlocks ("perform: the same whatever the block size", []
{
    int differ = 0, broken = 0, notes = 0;
    juce::String first;
    for (int k = 0; k < 60; ++k)
    {
        std::vector<Heard> reference;
        for (int size : { 4096, 1, 32, 37, 512 })
        {
            if (size == 1 && k % 6 != 0) continue;
            juce::Random rng (1000 + k);
            Rig r (k % 3 == 0 ? 44100.0 : 48000.0, 60.0 + 7.3 * k);
            r.t.beat = k % 4 == 0 ? 0.0 : rng.nextDouble() * 200.0 - 20.0;
            r.t.playing = k % 5 < 3;
            randomSettings (r.s, rng);
            for (int i = 0; i < 14; ++i) { const double from = rng.nextDouble() * 3.0; r.key (24 + rng.nextInt (60), from, from + rng.nextDouble() * 2.0, 0.1f + 0.9f * rng.nextFloat()); }
            r.at (1.0, Msg::controllerEvent (1, 64, 127)); r.at (2.0, Msg::controllerEvent (1, 64, 0));
            r.run (6.0, size);
            broken += r.broken + ! r.silent();
            if (size == 4096) { reference = r.heard; notes += r.ons; }
            else if (! (r.heard == reference))
            {
                ++differ;
                if (first.isEmpty())
                {
                    size_t i = 0; while (i < juce::jmin (reference.size(), r.heard.size()) && r.heard[i] == reference[i]) ++i;
                    first << "case " << k << " size " << size << " event " << (int) i << " of " << (int) reference.size() << " / " << (int) r.heard.size();
                    if (i < reference.size()) first << ": " << (juce::int64) reference[i].at << " " << (int) reference[i].on << " " << reference[i].note;
                    if (i < r.heard.size()) first << " or " << (juce::int64) r.heard[i].at << " " << (int) r.heard[i].on << " " << r.heard[i].note;
                }
            }
        }
    }
    test::check (differ == 0, juce::String (differ) + " runs depend on the block size: " + first);
    test::check (broken == 0 && notes > 3000, juce::String (broken) + " runs leave notes or break rules, " + juce::String (notes) + " notes");

    // and when settings change and the song jumps on the way
    differ = 0;
    for (int k = 0; k < 40; ++k)
    {
        std::vector<Heard> reference;
        for (int size : { 4096, 32, 512, 1 })
        {
            if (size == 1 && k % 8 != 0) continue;
            juce::Random rng (2000 + k);
            Rig r (48000.0, 70.0 + 5.1 * k);
            for (int i = 0; i < 30; ++i) { const double from = rng.nextDouble() * 5.0; r.key (24 + rng.nextInt (60), from, from + rng.nextDouble() * 2.0, 0.1f + 0.9f * rng.nextFloat()); }
            for (int part = 0; part < 90; ++part)
            {
                if (part % 5 == 0) randomSettings (r.s, rng);
                if (part % 7 == 3) r.t.beat = rng.nextDouble() * 100.0;
                if (part % 11 == 5) r.t.playing = rng.nextInt (3) > 0;
                r.run ((part + 1) * 4096 / 48000.0, size);
            }
            if (size == 4096) reference = r.heard; else differ += ! (r.heard == reference);
        }
    }
    test::check (differ == 0, juce::String (differ) + " runs with changes on the way depend on the block size");
});

static test::Suite performFuzz ("perform: no note is ever left behind", []
{
    juce::Random rng (77);
    int stuck = 0, broken = 0, allocations = 0;
    std::int64_t ons = 0;
    double songMinutes = 0.0;
    for (int round = 0; round < 300; ++round)
    {
        Rig r (std::array { 44100.0, 48000.0, 96000.0, 192000.0 }[(size_t) (round % 4)], 40.0 + rng.nextDouble() * 300.0);
        r.heard.reserve (200000);
        std::array<bool, 128> down {};
        const int most = std::array { 1, 64, 512, 2048 }[(size_t) rng.nextInt (4)], blocks = most == 1 ? 6000 : 400;
        for (int b = 0; b < blocks; ++b)
        {
            const int n = 1 + rng.nextInt (most);
            if (rng.nextInt (most == 1 ? 400 : 12) == 0) { if (rng.nextBool()) randomSettings (r.s, rng); else { Settings x = r.s; randomSettings (x, rng); switch (rng.nextInt (7)) { case 0: r.s.arp = x.arp; break; case 1: r.s.chords = x.chords; break; case 2: r.s.clipOn = ! r.s.clipOn; break; case 3: r.s.clipSlot = x.clipSlot; break; case 4: r.s.strum = x.strum; break; case 5: r.s.scale = x.scale; r.s.holdToScale = x.holdToScale; break; default: r.s.patch = x.patch; } } }
            if (rng.nextInt (30) == 0) r.s.chords.padsOnKeys = rng.nextBool();
            if (rng.nextInt (30) == 0) r.t.playing = rng.nextBool();
            if (rng.nextInt (30) == 0) r.p->handlePad (rng.nextInt (kMaxChords), rng.nextInt (2) * 90, rng.nextInt (n));
            if (rng.nextInt (most == 1 ? 1000 : 40) == 0) r.t.beat = rng.nextBool() ? r.t.beat - 4.0 * rng.nextInt (4) : rng.nextDouble() * 1000.0 - 50.0;
            if (rng.nextInt (40) == 0) r.t.bpm = 20.0 + rng.nextDouble() * 900.0;
            if (rng.nextInt (200) == 0) { r.p->reset(); down.fill (false); }
            for (int i = rng.nextInt (4); --i >= 0;)
            {
                const int note = rng.nextInt (4) == 0 ? rng.nextInt (128) : 24 + rng.nextInt (30), offset = rng.nextInt (n);
                const bool on = rng.nextInt (3) != 0 && ! down[(size_t) note];
                r.p->handle (on ? Msg::noteOn (1 + rng.nextInt (16), note, 0.01f + 0.99f * rng.nextFloat()) : Msg::noteOff (1, note), offset);
                down[(size_t) note] = on;
                if (rng.nextInt (6) == 0) r.p->handle (Msg::controllerEvent (1, 64, rng.nextInt (128)), rng.nextInt (n));
                if (rng.nextInt (60) == 0) { r.p->handle (Msg::allNotesOff (1), n - 1); down.fill (false); }
            }
            r.block (n);
        }
        for (int k = 0; k < 128; ++k) if (down[(size_t) k]) r.p->handle (Msg::noteOff (1, k), 0);
        r.p->handle (Msg::controllerEvent (1, 64, 0), 0);
        r.block (64); r.block (64);
        // offsets are not in order here, so a key may have come after its own off: those are let go once more
        for (int k = 0; k < 128; ++k) if (r.p->isKeyDown (k)) r.p->handle (Msg::noteOff (1, k), 0);
        r.block (64); r.block (64);
        stuck += ! r.silent(); broken += r.broken; ons += r.ons; allocations += r.allocations;
        songMinutes += (double) r.now / r.fs / 60.0;
    }
    test::check (stuck == 0, juce::String (stuck) + " of 300 rounds do not come to rest");
    test::check (broken == 0, juce::String (broken) + " events break the rules");
    test::check (allocations == 0, "no allocations");
    std::cout << "  " << (juce::int64) ons << " notes in " << str (songMinutes, 1) << " minutes" << std::endl;
});

static test::Suite performLimits ("perform: too much of everything", []
{
    {
        // more notes than a block can say
        Rig r (44100.0, 999.0);
        r.s.arp = { true, ArpMode::chord, 17, 1, 1.0f, 0.0f };
        for (int k = 20; k < 100; ++k) r.key (k, 0.0, 3.0);
        r.run (4.0, 16384);
        finish (r, "80 keys, 266 steps a second");
        test::check (r.ons > 4000, "most of it is heard: " + juce::String (r.ons));
    }
    {
        // more messages than fit: nothing hangs
        Rig r;
        for (int i = 0; i < 700; ++i) r.p->handle (Msg::noteOn (1, i % 128, 0.5f), i % 512);
        for (int k = 0; k < 128; ++k) r.p->handle (Msg::noteOff (1, k), 511);
        r.block (512); r.block (512);
        finish (r, "828 messages in a block");
    }
    {
        // nonsense from the host
        Rig r; r.s.arp.on = true;
        r.key (60, 0.0, 0.5);
        r.t.bpm = 0.0; r.block (512); r.t.beat = std::numeric_limits<double>::quiet_NaN(); r.block (512); r.t = { 120.0, 1.0e18, true }; r.block (512); r.t = { std::numeric_limits<double>::infinity(), 0.0, true }; r.block (512);
        r.p->process (0, r.s, r.t);
        r.t = { 120.0, -7.0, true };
        r.run (1.0);
        finish (r, "bad transport");
    }
    {
        // reset under held keys: the next block says what has ended
        Rig r;
        r.at (0.0, Msg::noteOn (1, 60, 0.5f)); r.at (0.0, Msg::noteOn (1, 64, 0.5f));
        r.run (0.1);
        r.p->reset();
        test::check (r.p->isIdle(), "idle after a reset");
        r.run (0.2);
        test::check (r.ons == 2 && r.offs == 2, "a reset ends every note");
    }
});

static test::Suite performTime ("perform: time and allocations", []
{
    auto measure = [] (const char* name, int size, auto&& change)
    {
        Rig r;
        change (r);
        for (int k : { 45, 52, 57, 60, 64, 67, 72, 76 }) r.p->handle (Msg::noteOn (1, k, 0.7f), 0);
        const int blocks = 480000 / size;                       // ten seconds
        test::startCounting();
        const double t = test::threadMs();
        for (int b = 0; b < blocks; ++b) { r.p->process (size, r.s, r.t); r.t.beat += size * r.t.bpm / (60.0 * r.fs); }
        const double ms = test::threadMs() - t;
        const int a = test::stopCounting();
        std::cout << "  " << name << ", blocks of " << size << ": " << str (ms * 1.0e6 / blocks, 0) << " ns a block, " << str (ms / 100.0, 4) << " % of a core" << std::endl;
        test::check (a == 0, juce::String (name) + ": " + juce::String (a) + " allocations");
        test::check (ms / 100.0 < (size == 1 ? 10.0 : 1.0), juce::String (name) + " takes " + str (ms / 100.0) + " %");
    };
    auto everything = [] (Rig& r)
    {
        r.s.arp = { true, ArpMode::up, div16, 4, 0.8f, 0.2f }; r.s.chords.oneFinger = true; r.s.chords.size = 11; r.s.clipOn = true; r.s.holdToScale = true;
        std::vector<ClipNote> notes; for (int i = 0; i < 128; ++i) notes.push_back ({ (float) i * 0.125f, 0.25f, 48 + i % 24, 0.8f });
        addClip (r.s, 0, 4, notes);
    };
    {
        int n[theory::kMaxChordNotes], sum = 0;
        for (int size : { 7, 11 })
        {
            const auto c = theory::diatonic (62, 0, 0, size);
            const double t = test::threadMs();
            for (int i = 0; i < 20000; ++i) sum += theory::voice (c, 40 + i % 12, 0.8f, i % 3, 3, n);
            std::cout << "  voicing " << theory::chordName (c) << ": " << str ((test::threadMs() - t) * 50.0, 0) << " ns" << (sum < 0 ? "!" : "") << std::endl;
        }
    }
    for (int size : { 512, 32, 1 }) { measure ("8 plain keys", size, [] (Rig&) {}); measure ("clip of 128 into chords into arp", size, everything); }
    measure ("strums again on every 16th", 512, [] (Rig& r) { r.s.chords.oneFinger = true; r.s.chords.size = 11; r.s.strum = { 80.0f, 0.3f, 0.5f, 0.2f, StrumOrder::random, true }; });
});
