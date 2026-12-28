#include "Theory.h"

namespace stsynth::theory
{
namespace
{
    constexpr int wrap (int n) noexcept { return ((n % 12) + 12) % 12; }
    constexpr std::uint16_t setOf (std::initializer_list<int> pcs) noexcept { unsigned m = 0; for (int p : pcs) m |= 1u << p; return (std::uint16_t) m; }
    /** Turned so that `root` is bit 0. */
    constexpr unsigned relative (unsigned mask, int root) noexcept { mask &= 0xfffu; const int r = wrap (root); return ((mask >> r) | (mask << (12 - r))) & 0xfffu; }

    enum { major, minor, dorian, phrygian, lydian, mixolydian, harmonicMinor, melodicMinor, majorPentatonic, minorPentatonic, blues, chromatic, numScales };
    struct Scale
    {
        std::uint16_t mask;
        int parent;                 // the seven-note scale its chords come from
        int fifths;                 // signature seen from the major scale on the same note
        const char* name;
        std::array<const char*, 7> next;   // for each degree the three that follow it best; '8' = the major dominant of a minor key
    };
    constexpr Scale scales[numScales] = {
        { setOf ({ 0, 2, 4, 5, 7, 9, 11 }), major,         0, "major",            { "456", "516", "642", "512", "164", "425", "136" } },
        { setOf ({ 0, 2, 3, 5, 7, 8, 10 }), minor,        -3, "minor",            { "675", "817", "674", "817", "164", "734", "136" } },
        { setOf ({ 0, 2, 3, 5, 7, 9, 10 }), dorian,       -2, "dorian",           { "472", "147", "471", "173", "147", "271", "143" } },
        { setOf ({ 0, 1, 3, 5, 7, 8, 10 }), phrygian,     -4, "phrygian",         { "276", "137", "261", "127", "621", "271", "123" } },
        { setOf ({ 0, 2, 4, 6, 7, 9, 11 }), lydian,        1, "lydian",           { "257", "157", "625", "573", "126", "251", "312" } },
        { setOf ({ 0, 2, 4, 5, 7, 9, 10 }), mixolydian,   -1, "mixolydian",       { "745", "475", "461", "172", "147", "247", "415" } },
        { setOf ({ 0, 2, 3, 5, 7, 8, 11 }), harmonicMinor,-3, "harmonic minor",   { "456", "516", "641", "512", "164", "451", "165" } },
        { setOf ({ 0, 2, 3, 5, 7, 9, 11 }), melodicMinor, -3, "melodic minor",    { "452", "514", "641", "512", "146", "254", "153" } },
        { setOf ({ 0, 2, 4, 7, 9 }),        major,         0, "major pentatonic", {} },
        { setOf ({ 0, 3, 5, 7, 10 }),       minor,        -3, "minor pentatonic", {} },
        { setOf ({ 0, 3, 5, 6, 7, 10 }),    dorian,       -3, "blues",            {} },      // dorian: its IV is a dominant seventh
        { 0xfff,                            major,        -1, "chromatic",        {} } };      // its borrowed chords are bIII, bVI, bVII
    constexpr const Scale& at (int scale) noexcept { return scales[scale < 0 ? 0 : scale >= numScales ? numScales - 1 : scale]; }

    /** The seven notes a chord on `degree` (semitones above the tonic) is built from. A degree the parent does not have borrows the
        nearest mode of the same tonic that has it: F#m7b5, Bbmaj7, Ebmaj7, Abmaj7, Dbmaj7 in C. */
    unsigned stackScale (int scale, int degree) noexcept
    {
        const unsigned parent = scales[at (scale).parent].mask;
        if ((parent >> degree) & 1u) return parent;
        if (scale == blues) return setOf ({ 0, 2, 3, 6, 7, 9, 10 });        // a passing diminished seventh on the blue fifth
        switch (degree)
        {
            case 1: return scales[phrygian].mask;
            case 3: return scales[dorian].mask;
            case 8: return scales[minor].mask;
            case 10: return scales[mixolydian].mask;
            default: return scales[lydian].mask;
        }
    }

    //==============================================================================
    /** A chord above its root, read for its name. */
    struct Quality { bool minor = false, diminished = false, halfDiminished = false; juce::String rest; };

    Quality qualityOf (unsigned m)
    {
        auto has = [&m] (int i) { return ((m >> i) & 1u) != 0; };
        Quality q;
        juce::String core, added;
        auto alter = [&added] (bool present, const char* name) { if (present) added << name; };

        const bool fifth = has (7), flatSeven = has (10), majorSeven = has (11) && ! flatSeven, bothSevens = has (11) && flatSeven;
        const bool stacked = has (3) && has (6) && has (9) && ! fifth && ! flatSeven && ! majorSeven;      // minor thirds only: four semitones are then on top
        const bool majorThird = has (4) && ! stacked, minorThird = has (3) && ! majorThird, sharpNine = has (3) && majorThird, third = majorThird || minorThird;
        q.minor = minorThird;
        const bool dim = minorThird && has (6) && ! fifth;
        const bool dimSeven = dim && has (9) && ! has (10) && ! has (11);
        const bool seven = flatSeven || majorSeven;
        // without a perfect fifth, 6 and 8 semitones stand for it unless the chord reads better with the fifth left out
        const bool flatFive = has (6) && ! fifth && ! dim && ! majorSeven && ! has (2) && ! has (9);
        const bool sharpFive = has (8) && ! fifth && ! has (6);
        const bool sus4 = ! third && has (5), sus2 = ! third && has (2) && ! sus4;
        const bool nine = has (2) && ! sus2, eleven = has (5) && ! sus4, sixth = has (9) && ! dimSeven;

        if (seven)
        {
            const bool thirteen = sixth && (nine || has (1) || sharpNine);
            const bool ninth = nine || has (1);
            const char* number = thirteen ? "13" : ninth && eleven ? "11" : nine ? "9" : "7";
            core << (majorSeven ? (minorThird ? "(maj" : "maj") : "") << number << (majorSeven && minorThird ? ")" : "");
            if (dim) { if (flatSeven) { q.halfDiminished = true; core << "b5"; } else q.diminished = true; }
            alter (sixth && ! thirteen, "add13");
            alter (eleven && ! ninth, "add11");
        }
        else
        {
            if (dim) q.diminished = true;
            if (dimSeven) core << "7";
            else if (sixth) core << (nine ? "6/9" : "6");
            else if (sharpFive && majorThird) core << "aug";
            else if (! third && ! sus4 && ! sus2 && fifth) core << "5";
        }
        juce::String fifths;
        if (sharpFive && core != "aug") fifths << (core.isEmpty() && ! third ? "(#5)" : "#5");
        if (flatFive) fifths << (core.isEmpty() ? "(b5)" : "b5");
        if (sus4) core << "sus4"; else if (sus2) core << "sus2";
        else if (! third && core.isNotEmpty() && core != "5") core << "no3";
        core << fifths;

        const juce::String add = seven || dimSeven ? "" : "add";
        if (! seven)
        {
            if (nine && ! sixth) added << "add9";
            if (eleven) added << "add11";
        }
        if (has (1)) added << add << "b9";
        if (sharpNine) added << add << "#9";
        if (has (6) && ! dim && ! flatFive) added << add << "#11";
        if (has (8) && ! sharpFive) added << add << "b13";
        if (has (4) && stacked) added << "b11";
        if (bothSevens) added << "addmaj7";
        q.rest = core + added;
        return q;
    }

    /** What stands after the root: "m7", "maj9", "dim7", "m7b5" ... */
    juce::String suffixOf (unsigned m)
    {
        const auto q = qualityOf (m);
        return (q.diminished ? "dim" : q.minor ? "m" : "") + q.rest;
    }

    /** How well a set of notes reads as a chord on its bit 0. */
    float readingScore (unsigned m) noexcept
    {
        auto has = [m] (int i) { return ((m >> i) & 1u) != 0; };
        const bool majorThird = has (4), minorThird = has (3) && ! majorThird, third = majorThird || minorThird, fifth = has (7);
        const bool dim = minorThird && has (6) && ! fifth, aug = majorThird && has (8) && ! fifth && ! has (6);
        const bool flatSeven = has (10), majorSeven = has (11), seven = flatSeven || majorSeven, dominant = majorThird && flatSeven;
        float s = 0.0f;
        if (third) s += majorThird ? 3.1f : 3.0f;
        else if (fifth) s += (m & 0xf7eu) == 0 ? 2.5f : has (5) ? 1.9f : has (2) ? 1.5f : 0.6f;
        else if (has (5) && flatSeven) s += 1.2f;
        if (fifth) s += 2.0f; else if (dim) s += 1.3f; else if (aug) s += 0.9f; else if (has (6) || has (8)) s -= 0.6f;
        if (flatSeven) s += third ? 1.0f : has (5) ? 0.9f : 0.2f;
        if (majorSeven) s += third ? 0.8f : -1.0f;
        if (flatSeven && majorSeven) s -= 3.0f;
        if (has (9)) s += seven ? 0.0f : dim ? 1.0f : third && fifth ? 0.7f : -0.5f;
        if (has (2) && third) s += seven || has (9) ? 0.4f : 0.2f;
        if (has (5) && third) s += majorThird ? -0.8f : seven ? 0.2f : -0.1f;
        if (has (1)) s -= dominant ? 0.4f : 1.6f;
        if (has (3) && majorThird) s -= dominant ? 0.3f : 1.8f;
        if (has (6) && fifth) s -= seven && third ? 0.3f : 1.1f;
        if (has (8) && fifth) s -= dominant ? 0.5f : 1.6f;
        return s;
    }
}

//==============================================================================
juce::String pitchName (int pc, bool flats)
{
    static const char* const sharp[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    static const char* const flat[]  = { "C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B" };
    return (flats ? flat : sharp)[wrap (pc)];
}
juce::String noteName (int note, bool flats) { return pitchName (note, flats) + juce::String ((note - wrap (note)) / 12 - 2); }

bool prefersFlats (int key, int scale) noexcept
{
    key = wrap (key);
    const int sharps = wrap (key * 7 + at (scale).fifths);                      // 7..11 sharps = 5..1 flats
    return sharps > 6 || (sharps == 6 && (key == 3 || key == 8 || key == 10));  // six of either: as the key itself is called
}

std::uint16_t scaleMask (int scale) noexcept { return at (scale).mask; }

int snapToScale (int note, int key, int scale) noexcept
{
    note = juce::jlimit (0, 127, note);
    const unsigned mask = at (scale).mask;
    auto fits = [&] (int n) { return n >= 0 && n <= 127 && ((mask >> wrap (n - key)) & 1u) != 0; };
    for (int d = 0; d < 12; ++d)
    {
        if (fits (note - d)) return note - d;
        if (fits (note + d)) return note + d;
    }
    return note;
}

Chord diatonic (int note, int key, int scale, int size) noexcept
{
    const int degree = wrap (snapToScale (note, key, scale) - key);
    const unsigned notes = stackScale (scale, degree);
    int steps[12], n = 0, first = 0;
    for (int i = 0; i < 12; ++i) if ((notes >> i) & 1u) { if (i == degree) first = n; steps[n++] = i; }
    const int count = size <= 3 ? 3 : size <= 7 ? 4 : size <= 9 ? 5 : 6;
    Chord c;
    c.root = c.bass = wrap (key + degree);
    for (int i = 0; i < count; ++i) c.mask = (std::uint16_t) (c.mask | (1u << wrap (key + steps[(first + 2 * i) % n])));
    return c;
}

Chord transposed (const Chord& c, int semitones) noexcept
{
    return { wrap (c.root + semitones), wrap (c.bass + semitones), (std::uint16_t) relative (c.mask, -wrap (semitones)) };
}

//==============================================================================
namespace
{
    using Notes = std::array<int, kMaxChordNotes>;

    /** What is wrong with a voicing: uneven gaps, clusters, minor ninths, mud. `ideal`: the gap neighbours should have, a little more at
        the bottom than at the top. */
    float roughness (const Notes& v, int n, float ideal) noexcept
    {
        float cost = v[(size_t) n - 1] > 127 ? 1.0e6f : 0.0f;
        for (int i = 1; i < n; ++i)
        {
            const int low = v[(size_t) i - 1], gap = v[(size_t) i] - low;
            const float off = (float) gap - ideal * (n > 3 ? 1.15f - 0.3f * (float) (i - 1) / (float) (n - 2) : 1.0f);
            cost += off * off + (gap == 1 ? 30.0f : gap == 2 ? 6.0f : 0.0f);
            if (low < 48 && gap < 3) cost += 400.0f;
            if (low < 43 && gap < 5) cost += 20.0f;
            for (int j = i + 1; j < n; ++j) if (v[(size_t) j] - low == 13) cost += 10.0f;
        }
        return cost;
    }
    /** `close` with the notes in `lifted` (bit = index) an octave up, sorted. */
    void lift (const Notes& close, int n, unsigned lifted, Notes& out) noexcept
    {
        int a = 0, b = 0, k = 0;
        auto skip = [&] { while (a < n && ((lifted >> a) & 1u)) ++a; while (b < n && ! ((lifted >> b) & 1u)) ++b; };
        for (skip(); k < n; skip())
        {
            if (b >= n || (a < n && close[(size_t) a] < close[(size_t) b] + 12)) out[(size_t) k++] = close[(size_t) a++];
            else out[(size_t) k++] = close[(size_t) b++] + 12;
        }
    }
}

int voice (const Chord& chord, int lowest, float spread, int inversion, int doubling, int* out) noexcept
{
    if (chord.isEmpty()) return 0;
    const int root = wrap (chord.root), bass = wrap (chord.bass);
    const unsigned m = relative (chord.mask, root) | (1u << wrap (bass - root));
    auto has = [m] (int i) { return ((m >> i) & 1u) != 0; };

    // The chord itself lies within an octave above the bass, ninths, elevenths and thirteenths above it.
    const bool third = has (3) || has (4), seven = has (10) || has (11), fourth = ! third && has (5);
    unsigned core = m & (setOf ({ 0, 4, 7, 10, 11 }));
    if (! has (4)) core |= m & setOf ({ 3 });
    if (! third) core |= m & (fourth ? setOf ({ 5 }) : setOf ({ 2 }));
    if (! has (7)) core |= m & (has (6) ? setOf ({ 6 }) : setOf ({ 8 }));
    if (! seven) core |= m & setOf ({ 9 });

    Notes v {};
    int n = 1;
    lowest = juce::jlimit (0, 127, lowest);
    v[0] = lowest + wrap (bass - lowest);
    if (v[0] > 127) v[0] -= 12;
    const unsigned above = relative (core, bass - root), rest = m & ~core & ~(1u << wrap (bass - root));
    for (int i = 1; i < 12; ++i) if (((above >> i) & 1u) && n < kMaxChordNotes) v[(size_t) n++] = v[0] + i;
    for (int i : { 1, 2, 3, 5, 6, 8, 9 })
        if (((rest >> i) & 1u) && n < kMaxChordNotes) { const int top = v[(size_t) n - 1]; v[(size_t) n++] = top + 1 + wrap (root + i - top - 1); }

    for (int k = juce::jlimit (0, 5, inversion); k > 0 && v[0] + 12 <= 127; --k)
    {
        const int up = v[0] + 12;
        int i = 1;
        for (; i < n && v[(size_t) i] < up; ++i) v[(size_t) i - 1] = v[(size_t) i];
        v[(size_t) i - 1] = up;
    }

    // Spreading lifts notes by an octave, one after the other, towards the most even voicing over two octaves. Turning the
    // knob therefore moves one note at a time and never back.
    if (n > 1 && spread > 0.0f)
    {
        const auto close = v;
        const float span = (float) (close[(size_t) n - 1] - close[0]);
        const float even = juce::jmax (24.0f, span + 9.0f) / (float) (n - 1), tight = span / (float) (n - 1);
        Notes trial;
        unsigned best = 0;
        float bestCost = 1.0e9f;
        for (unsigned s = 0; s < (1u << (n - 1)); ++s)
        {
            lift (close, n, s << 1, trial);
            if (const float c = roughness (trial, n, even); c < bestCost) { bestCost = c; best = s << 1; }
        }
        int lifts = 0;
        for (int i = 1; i < n; ++i) lifts += (int) ((best >> i) & 1u);
        const int wanted = juce::jlimit (0, lifts, (int) (juce::jmin (1.0f, spread) * (float) lifts + 0.5f));
        unsigned now = 0;
        for (int k = 1; k <= wanted; ++k)
        {
            const float ideal = tight + (even - tight) * (float) k / (float) lifts;
            unsigned next = 0;
            bestCost = 1.0e9f;
            for (int i = 1; i < n; ++i)
            {
                const unsigned bit = 1u << i;
                if (! (best & bit) || (now & bit)) continue;
                lift (close, n, now | bit, trial);
                if (const float c = roughness (trial, n, ideal); c < bestCost) { bestCost = c; next = bit; }
            }
            now |= next;
        }
        lift (close, n, now, v);
    }

    int count = 0;
    if ((doubling & 1) && n < kMaxChordNotes && v[0] >= 12) out[count++] = v[0] - 12;
    for (int i = 0; i < n; ++i)
    {
        // at the top of the keyboard: an octave lower, or left out where that one sounds already
        int note = v[(size_t) i];
        while (note > 127) note -= 12;
        if (note == v[(size_t) i]) { out[count++] = note; continue; }
        int k = 0;
        while (k < count && out[k] < note) ++k;
        if (k < count && out[k] == note) continue;
        for (int j = count++; j > k; --j) out[j] = out[j - 1];
        out[k] = note;
    }
    if ((doubling & 2) && count < kMaxChordNotes && out[count - 1] + 12 <= 127) { out[count] = out[count - 1] + 12; ++count; }
    return count;
}

//==============================================================================
juce::String chordName (const Chord& c, bool flats)
{
    if (c.isEmpty()) return {};
    unsigned m = relative (c.mask, c.root) | 1u;
    const int over = wrap (c.bass - c.root);
    // a bass that only colours the chord above it is named once: "C/D", not "Cadd9/D"
    const unsigned without = m & ~(1u << over);
    const bool coreTone = over == 0 || over == 3 || over == 4 || over == 6 || over == 7 || over == 8 || over >= 9;
    if (! coreTone && (without & setOf ({ 3, 4 })) != 0) m = without;
    auto name = pitchName (c.root, flats) + suffixOf (m);
    if (over != 0) name << "/" << pitchName (c.bass, flats);
    return name;
}

juce::String chordDetail (const Chord& c, int key, int scale)
{
    const bool flats = prefersFlats (key, scale);
    auto text = pitchName (key, flats) + " " + at (scale).name;
    if (c.isEmpty()) return text;

    static const char* const upper[] = { "I", "II", "III", "IV", "V", "VI", "VII" };
    static const char* const lower[] = { "i", "ii", "iii", "iv", "v", "vi", "vii" };
    const unsigned parent = scales[at (scale).parent].mask;
    const int above = wrap (c.root - key);
    int degree = -1;
    for (int i = 0; i <= above; ++i) degree += (int) ((parent >> i) & 1u);
    const char* sign = "";
    if (! ((parent >> above) & 1u))
    {
        if (above == 4 || above == 6 || above == 9 || above == 11) sign = "#";      // raised third, fourth, sixth, seventh
        else { sign = "b"; degree = (degree + 1) % 7; }
    }
    const auto q = qualityOf (relative (c.mask, c.root) | 1u);
    text << ", " << sign << (q.minor ? lower : upper)[degree];
    if (q.halfDiminished) text << juce::String::fromUTF8 ("\xc3\xb8");
    else if (q.diminished) text << juce::String::fromUTF8 ("\xc2\xb0");
    return text << q.rest.replace ("aug", "+").replace (q.halfDiminished ? "b5" : "\n", "");
}

Chord analyse (std::uint16_t mask, int bass) noexcept
{
    bass = wrap (bass);
    if ((mask & 0xfffu) == 0) return { bass, bass, 0 };
    mask = (std::uint16_t) ((mask & 0xfffu) | (1u << bass));
    int root = bass;
    float best = -1.0e9f;
    for (int i = 0; i < 12; ++i)
    {
        const int r = wrap (bass + i);
        if (! ((mask >> r) & 1u)) continue;
        const float s = readingScore (relative (mask, r)) + (i == 0 ? 1.7f : 0.0f);
        if (s > best + 0.001f) { best = s; root = r; }
    }
    return { root, bass, mask };
}

std::array<Chord, 3> suggest (const Chord& current, int key, int scale, int size)
{
    key = wrap (key);
    const int parent = at (scale).parent;
    const auto& home = scales[parent];
    int steps[7] = {}, n = 0;
    for (int i = 0; i < 12; ++i) if ((home.mask >> i) & 1u) steps[n++] = i;

    std::array<Chord, 3> found;
    int count = 0;
    auto add = [&] (const Chord& c)
    {
        if (count == 3 || (! current.isEmpty() && (c.root == wrap (current.root) || c.mask == current.mask))) return;
        for (int i = 0; i < count; ++i) if (found[(size_t) i].root == c.root || found[(size_t) i].mask == c.mask) return;
        found[(size_t) count++] = c;
    };
    auto onDegree = [&] (int d) { return d == 7 ? diatonic (key + 7, key, harmonicMinor, size) : diatonic (key + steps[d], key, parent, size); };
    auto onNote = [&] (int pc) { if ((home.mask >> wrap (pc - key)) & 1u) add (diatonic (wrap (pc), key, parent, size)); };
    auto addRow = [&] (int degree) { for (const char* p = home.next[(size_t) degree]; *p != 0; ++p) add (onDegree (*p - '1')); };

    if (current.isEmpty()) { add (onDegree (0)); addRow (0); }
    else
    {
        const int root = wrap (current.root), above = wrap (root - key);
        const unsigned m = relative (current.mask, root);
        const bool ours = (current.mask & ~relative (home.mask, -key)) == 0;            // nothing in it that the key does not have
        const bool dominant = (m & setOf ({ 4, 10 })) == setOf ({ 4, 10 });
        const bool diminished = (m & setOf ({ 3, 6 })) == setOf ({ 3, 6 }) && ! ((m >> 7) & 1u);
        if (! ours && dominant) { onNote (root + 5); onNote (root - 1); }               // home by a fifth, or down a semitone
        if (! ours && diminished) { onNote (root + 1); onNote (root + 5); }             // a leading note chord
        if ((home.mask >> above) & 1u)
        {
            int degree = -1;
            for (int i = 0; i <= above; ++i) degree += (int) ((home.mask >> i) & 1u);
            addRow (degree);
        }
        else
        {
            // from outside the key: borrowed chords have their usual way on, otherwise to where the voices have the shortest way
            static constexpr int goal[12] = { 0, 7, 7, 5, 5, 0, 7, 0, 7, 10, 0, 0 };
            onNote (key + goal[above]);
            float cost[7];
            for (int d = 0; d < 7; ++d)
            {
                const auto c = onDegree (d);
                cost[d] = d == 0 ? -0.5f : 0.0f;
                for (int i = 0; i < 12; ++i)
                    if (c.has (i)) cost[d] += current.has (i) ? 0.0f : current.has (i + 1) || current.has (i - 1) ? 1.0f : 2.5f;
            }
            for (int k = 0; k < 7; ++k)
            {
                int best = 0;
                for (int d = 1; d < 7; ++d) if (cost[d] < cost[best]) best = d;
                add (onDegree (best));
                cost[best] = 1.0e9f;
            }
        }
    }
    for (int d : { 0, 3, 4, 5, 1, 2, 6 }) add (onDegree (d));
    return found;
}
}
