#include "Space.h"
#include "SpaceParts.h"
#include "SpaceSpring.h"
#include "SpaceRise.h"

namespace stsynth::fx
{
/** What makes a kind of room. Times in ms at size 50 %. */
struct Kind
{
    float shortest, longest;                                    // of the lines
    float smaller, larger;                                      // octaves to size 0 and to size 100
    float spans[3];                                             // of the diffuser's steps
    float loopShort, loopLong, loopGain;                        // allpasses in the lines
    int taps;
    float tapFrom, tapTo;
    bool swells;                                                // the taps grow instead of fading
    float tapOut, tapIn, direct, first;                         // reflections: heard, into the tail; the sound itself into the tail; the diffuser: heard
    float slowFrom;                                             // decays below this many seconds shorten all that comes before the lines
    float lowCut, top, highCut;                                 // Hz: out of the tail, into it, out of it
    float bass, presence, air;                                  // decay at 100 Hz, above some 4 kHz and some 10 kHz, as shares of the knob's
    float drift, pace, sway;                                    // ms, points per second; how much the lines trade places in the picture
    float width, gainDb;
    float rise, wander;                                         // Halo: the octave; octaves by which the top of the tail moves by itself
    std::uint32_t seed;
};

namespace
{
const Kind& kindOf (int type) noexcept
{
    static const Kind kinds[(size_t) ReverbType::count] = {
        // Room: close walls, over soon
        { 13, 37, 1.0f, 0.7f, { 2.6f, 5.5f, 11 }, 1.3f, 4.1f, 0.5f, 18, 2, 34, false, 0.55f, 0.6f, 0.8f, 0.9f, 0.4f, 90, 10000, 11000, 0.8f, 0.68f, 0.36f, 0.25f, 0.9f, 0.15f, 0.9f, 1.3f, 0, 0, 35 },
        // Chamber: stone, warm and dense
        { 18, 53, 0.9f, 0.6f, { 4, 9, 19 }, 1.7f, 5.9f, 0.58f, 14, 4, 40, false, 0.38f, 0.65f, 0.76f, 1.0f, 0.5f, 85, 8000, 9000, 0.9f, 0.6f, 0.28f, 0.5f, 0.8f, 0.2f, 1.0f, 1.8f, 0, 0, 4 },
        // Plate: all at once, no walls
        { 14, 49, 0.8f, 0.6f, { 1.3f, 4.1f, 11.9f }, 2.1f, 7.3f, 0.62f, 0, 1, 2, false, 0, 0, 1, 0.6f, 0.4f, 130, 12000, 12500, 0.7f, 0.95f, 0.62f, 0.6f, 0.9f, 0.25f, 1.0f, 2.8f, 0, 0, 48 },
        // Hall: walls first, then a wide tail
        { 36, 113, 1.0f, 0.6f, { 11, 27, 58 }, 2.3f, 8.3f, 0.5f, 18, 11, 92, false, 0.36f, 0.6f, 0.8f, 0.8f, 1.0f, 75, 9500, 10500, 0.85f, 0.75f, 0.38f, 1.8f, 0.55f, 0.35f, 1.05f, 0.6f, 0, 0.2f, 96 },
        // Cathedral: huge, late and dark
        { 55, 191, 0.9f, 0.55f, { 19, 47, 104 }, 4.1f, 13.7f, 0.55f, 24, 21, 190, false, 0.22f, 0.7f, 0.71f, 0.6f, 1.5f, 60, 7500, 7800, 0.95f, 0.5f, 0.22f, 2.2f, 0.4f, 0.4f, 1.08f, 0.2f, 0, 0.25f, 100 },
        // Spring: three coils
        { 31, 47, 0.4f, 0.4f, { 0, 0, 0 }, 1, 1, 0, 0, 1, 2, false, 0, 0, 1, 0, 0.1f, 140, 6500, 4800, 1, 0.3f, 0.3f, 0.09f, 1.6f, 0, 0.88f, 3.8f, 0, 0, 67 },
        // Ambience: the walls and hardly a tail
        { 10, 29, 1.0f, 0.8f, { 2, 4.3f, 8.3f }, 1.2f, 3.3f, 0.5f, 24, 1.5f, 44, false, 0.7f, 0.6f, 0.8f, 0.7f, 0.3f, 110, 11000, 12000, 0.75f, 0.7f, 0.4f, 0.18f, 0.9f, 0.15f, 1.1f, 0.3f, 0, 0, 32 },
        // Bloom: swells out of nothing
        { 45, 149, 0.9f, 0.6f, { 17, 41, 89 }, 5.3f, 14.3f, 0.6f, 28, 15, 560, true, 0, 1, 0.12f, 0.6f, 2.0f, 75, 8500, 9000, 0.85f, 0.65f, 0.32f, 2.2f, 0.45f, 0.45f, 1.1f, 1.7f, 0, 0.35f, 86 },
        // Halo: a hall that climbs by octaves
        { 42, 131, 0.9f, 0.6f, { 15, 37, 83 }, 3.1f, 10.3f, 0.55f, 16, 13, 110, false, 0.2f, 0.6f, 0.8f, 0.7f, 1.2f, 90, 8500, 8500, 0.8f, 0.6f, 0.28f, 2.0f, 0.5f, 0.45f, 1.1f, 0, 0.5f, 0.3f, 70 },
        // Nebula: a cloud that is never the same
        { 67, 223, 0.8f, 0.55f, { 61, 149, 317 }, 6.1f, 17.3f, 0.6f, 0, 1, 2, false, 0, 0, 1, 0.3f, 2.5f, 80, 7500, 7000, 0.85f, 0.6f, 0.26f, 2.8f, 0.35f, 0.75f, 1.15f, 1.8f, 0, 0.8f, 66 },
    };
    return kinds[(size_t) juce::jlimit (0, (int) ReverbType::count - 1, type)];
}

constexpr int kLines = 32, kWays = 16, kMaxTaps = 32;            // of the diffuser: kWays
constexpr float kSilence = 4.0e-6f;                             // -108 dBFS
constexpr float kGlide = 0.04f;                                 // lines go to another length by at most this many samples a sample: 70 cents
constexpr double kFade = 0.04, kChange = 0.03;                  // s: from one set of delays to the next; from one kind to the next

float scaleOf (const Kind& k, float size) noexcept { const float x = 2.0f * size - 1.0f; return std::exp2 (x < 0.0f ? x * k.smaller : x * k.larger); }
/** The most a kind is stretched by. */
float mostOf (const Kind& k) noexcept { return std::exp2 (k.larger); }
/** 16 signs that agree with every row of the mixing matrix as much as with any other; times a row they still do. */
float evenSign (int row, int i) noexcept { return (((i & (i >> 1) & 1) ^ ((i >> 2) & (i >> 3) & 1)) != 0 ? -1.0f : 1.0f) * spreadSign (row, i); }

/** A set of delays that changes over to the next without a sound: read both while the fade lasts. */
struct Change
{
    float from = 1.0f, to = 1.0f;                               // what the delays are multiplied by
    Ramp fade;                                                  // 0..1 from the one to the other
    bool running = false;
    void aim (float wanted, float step, bool jump) noexcept
    {
        if (jump) { from = to = wanted; running = false; fade.aim (0.0f, true); return; }
        if (running)
        {
            if (fade.to >= 1.0f) { from = to; running = false; fade.aim (0.0f, true); }
            else fade.aim (std::min (1.0f, fade.to + step), false);
        }
        if (! running && ! juce::exactlyEqual (wanted, to)) { to = wanted; running = true; fade.aim (0.0f, true); fade.aim (step, false); }
    }
    /** Adds one delay of a lane, or both on the way from one to the next, to `sum`. */
    void read (const Lanes& lanes, int lane, float delay, float gain, float* sum, int n) const noexcept
    {
        const int before = (int) (delay * from + 0.5f), after = (int) (delay * to + 0.5f);
        const float* a = lanes.read (lane, before);
        if (! running || before == after)
        {
            const Float4 g = four (gain);
            for (int s = 0; s < n; s += 4) store4 (sum + s, load4 (sum + s) + g * load4 (a + s));
            return;
        }
        // the farther apart the two are, the less they have to do with each other: they add up as energies then
        const float* b = lanes.read (lane, after);
        const float apart = (float) (after - before) * (1.0f / 16.0f), strange = 1.0f - 1.0f / (1.0f + apart * apart);
        auto even = [&] (float f) { return gain / std::sqrt (1.0f - 2.0f * strange * f * (1.0f - f)); };
        auto ease = [] (float f) { return f * f * (3.0f - 2.0f * f); };
        const float f0 = ease (fade.from), f1 = ease (fade.to), g0 = even (f0), g1 = even (f1), a0 = g0 * (1.0f - f0), a1 = g1 * (1.0f - f1), b0 = g0 * f0, b1 = g1 * f1, per = 1.0f / (float) n;
        const Float4 dx = four ((a1 - a0) * per), dy = four ((b1 - b0) * per), next { 1.0f, 2.0f, 3.0f, 4.0f }, group = four (4.0f);
        Float4 x = four (a0) + dx * next, y = four (b0) + dy * next;
        for (int s = 0; s < n; s += 4, x += group * dx, y += group * dy) store4 (sum + s, load4 (sum + s) + x * load4 (a + s) + y * load4 (b + s));
    }
};
}

//==============================================================================
struct Space::Shared
{
    Lanes dry, past;                                            // two sides each: as it comes in; after the pre-delay
    Change predelay;                                            // (in samples)
    sd::DcBlocker dc;
    int longest = 0;
};

/** One room of one kind. */
struct Space::Room
{
    enum class State { idle, plays, ringsOut, goes };
    State state = State::idle;
    int type = -1;
    const Kind* kind = &kindOf (3);
    double rate = 48000.0, cell = 0.0;

    // reflections
    int taps = 0;
    struct Tap { int side; float at[2], gain[2]; };
    Tap tap[kMaxTaps] {};
    Lanes blur;                                                 // four allpasses for them
    int blurAt[4] {};
    float dark = 0.0f;
    float darkL[2] {}, darkR[2] {};
    Change span;                                                // of the taps and the diffuser

    // diffuser
    Lanes steps[3];
    float stepAt[3][kWays] {}, stepSign[3][kWays] {}, enter[kWays] {};

    // lines
    Lanes lines, loops;
    float nominal[kLines] {};
    double length[kLines] {}, place[kLines] {};
    int loopAt[kLines] {}, goesTo[kLines] {};
    float mixSign[kLines] {};
    Drift<kLines> drift, swayL, swayR;
    float heard[2][kLines] {}, firstHeard[2][kWays] {}, joins[kLines] {};
    float low[kLines] {}, mid[kLines] {}, presence[kLines] {}, air[kLines] {};
    float lowPole = 0.0f, presencePole = 0.0f, airPole = 0.0f;
    float z1[kLines] {}, z2[kLines] {}, z3[kLines] {};
    Ramp into;                                                  // level into the lines

    Spring spring;
    Rise rise;
    Drift<4> wander;

    Slope lowIn, topIn, lowOut, highOut, sideOut;
    float highCut = 10000.0f;
    float gain = 1.0f;
    Ramp input, output;                                         // 0..1: opens and closes it
    float inputGoal = 1.0f;
    int alone = 0, quiet = 0;                                   // samples since the input has closed; since it has been quiet
    float peak = 0.0f, pipeline = 0.0f;
    float doneDecay = -1.0f, doneTone = -9.0f, doneScale = -1.0f;
    bool fresh = true;

    //--------------------------------------------------------------------------
    void prepare (double r, double cellSeconds)
    {
        rate = r;
        cell = cellSeconds;
        // room for the longest that any kind asks for
        std::vector<int> line (kLines, 0), loop (kLines, 0), step[3], blurs (4, 0);
        for (auto& v : step) v.assign (kWays, 0);
        auto need = [] (int& most, double samples) { most = std::max (most, (int) std::ceil (samples) + 2); };
        for (int t = 0; t < (int) ReverbType::count; ++t)
        {
            shape (t);
            const double most = mostOf (*kind);
            for (size_t i = 0; i < kLines; ++i) { need (line[i], most * (double) nominal[i] + 1.3 * kind->drift * 0.001 * r); need (loop[i], loopAt[i]); }
            for (size_t v = 0; v < 3; ++v) for (size_t i = 0; i < kWays; ++i) need (step[v][i], most * (double) stepAt[v][i]);
            for (size_t i = 0; i < 4; ++i) need (blurs[i], blurAt[i]);
        }
        lines.prepare (line);
        loops.prepare (loop);
        for (size_t v = 0; v < 3; ++v) steps[v].prepare (step[v]);
        blur.prepare (blurs);
        spring.prepare (r, cellSeconds);
        rise.prepare (r);
        type = -1;
        state = State::idle;
    }
    static double lineMs (const Kind& k, int i) noexcept
    {
        return k.shortest * std::pow (k.longest / k.shortest, i / (kLines - 1.0)) * (1.0 + 0.05 * std::sin (i * 2.3999632 + 0.7));
    }

    /** Forgets the sound and starts as a room of this kind. */
    void start (int t) noexcept
    {
        if (t != type) shape (t);
        for (auto& s : steps) s.clear();
        for (auto* l : { &lines, &loops, &blur }) l->clear();
        for (auto* z : { z1, z2, z3 }) std::fill (z, z + kLines, 0.0f);
        for (auto* z : { darkL, darkR }) z[0] = z[1] = 0.0f;
        for (auto* f : { &lowIn, &topIn, &lowOut, &highOut, &sideOut }) f->reset();
        spring.clear (kind->seed);
        rise.clear (kind->seed);
        drift.start (kind->seed + 1, kind->pace, cell);
        swayL.start (kind->seed + 2, 0.3f * kind->pace, cell);
        swayR.start (kind->seed + 3, 0.3f * kind->pace, cell);
        wander.start (kind->seed + 4, 0.16f, cell);
        alone = quiet = 0;
        peak = 0.0f;
        fresh = weightless = true;
        doneDecay = -1.0f;
        state = State::plays;
        open (true, true);
        output.aim (1.0f, true);
    }
    void open (bool yes, bool atOnce) noexcept { inputGoal = yes ? 1.0f : 0.0f; if (atOnce) input.aim (inputGoal, true); }

    void shape (int t) noexcept
    {
        type = t;
        kind = &kindOf (t);
        const auto& k = *kind;
        const double ms = 0.001 * rate;
        Dice dice (k.seed);

        std::array<int, 2 * kLines + 4> used {};
        size_t count = 0;
        auto prime = [&] (double samples)                       // no two of them share a multiple soon
        {
            for (int n = std::max (kCell + 5, (int) std::lround (samples));; ++n)
            {
                bool good = std::find (used.begin(), used.begin() + (std::ptrdiff_t) count, n) == used.begin() + (std::ptrdiff_t) count;
                for (int d = 2; good && d * d <= n; ++d) good = n % d != 0;
                if (good) return used[count++] = n;
            }
        };
        for (int i = 0; i < kLines; ++i) nominal[i] = (float) prime (lineMs (k, i) * ms);
        for (int i = 0; i < kLines; ++i)
            loopAt[i] = prime (k.loopShort * std::pow (k.loopLong / k.loopShort, ((i * 7 + 3) & (kLines - 1)) / (kLines - 1.0)) * ms);
        for (int i = 0; i < kLines; ++i)
        {
            goesTo[i] = (i * 5 + 3) & (kLines - 1);
            mixSign[i] = std::sqrt (1.0f / kLines) * spreadSign (9, i);
            heard[0][i] = 0.25f * spreadSign (3, i);
            heard[1][i] = 0.25f * spreadSign (12, i);
            joins[i] = std::sqrt ((float) kWays / kLines) * (dice.next() < 0.5f ? -1.0f : 1.0f);
        }

        // reflections: from this side and that in turn, the farther the thicker, and to each ear at its own time
        taps = std::min (k.taps, kMaxTaps);
        float energy = 0.0f;
        for (int i = 0; i < taps; ++i)
        {
            const float u = juce::jlimit (0.0f, 1.0f, ((float) i + 0.5f + 0.7f * (dice.next() - 0.5f)) / (float) taps), later = std::pow (u, k.swells ? 1.0f : 0.68f);
            const float at = k.tapFrom + (k.tapTo - k.tapFrom) * later;
            float g = (k.swells ? 0.1f + later * later : std::exp (-1.4f * later)) * (0.7f + 0.3f * dice.next());
            if (dice.next() < 0.45f) g = -g;
            const float pan = ((i & 1) != 0 ? 1.0f : -1.0f) * (0.2f + 0.7f * dice.next()), a = 0.25f * juce::MathConstants<float>::pi * (1.0f + pan);
            tap[i].side = i & 1;
            tap[i].at[0] = (float) ((at + 0.6f * std::max (0.0f, pan)) * ms);
            tap[i].at[1] = (float) ((at + 0.6f * std::max (0.0f, -pan)) * ms);
            tap[i].gain[0] = g * std::cos (a);
            tap[i].gain[1] = g * std::sin (a);
            energy += g * g;
        }
        for (int i = 0; i < taps; ++i) for (auto& g : tap[i].gain) g *= std::sqrt (2.0f / energy);        // as loud as the sound itself, on each side
        static constexpr float blurMs[4] { 1.37f, 3.71f, 1.73f, 4.33f };
        for (int i = 0; i < 4; ++i) blurAt[i] = std::max (kCell + 1, (int) std::lround (blurMs[i] * ms));
        dark = (float) (1.0 - std::exp (-sd::kTwoPi * 7000.0 / rate));

        // the diffuser: both sides of the sound spread over the span of every step
        for (int s = 0; s < 3; ++s)
        {
            int place16[kWays];
            for (int i = 0; i < kWays; ++i) place16[i] = i;
            for (int i = kWays - 1; i > 0; --i) std::swap (place16[i], place16[(int) (dice.next() * (float) (i + 1))]);
            for (int i = 0; i < kWays; ++i)
            {
                stepAt[s][i] = (float) (k.spans[s] * ms) * ((float) place16[i] + 0.15f + 0.7f * dice.next()) / (float) kWays;
                stepSign[s][i] = 0.25f * (dice.next() < 0.5f ? -1.0f : 1.0f);
            }
        }
        for (int i = 0; i < kWays; ++i)
        {
            enter[i] = std::sqrt (0.125f) * (dice.next() < 0.5f ? -1.0f : 1.0f);
            for (int side = 0; side < 2; ++side) firstHeard[side][i] = k.first * evenSign (side == 0 ? 0 : 5, i) * stepSign[2][i];
        }
        gain = sd::dbToGain (k.gainDb);
    }

    //--------------------------------------------------------------------------
    /** Start of a cell. */
    void aim (float seconds, float wide, float bright) noexcept
    {
        const auto& k = *kind;
        const float scale = scaleOf (k, wide);
        const bool jump = fresh;
        fresh = false;

        input.aim (inputGoal > input.to ? std::min (inputGoal, input.to + (float) (cell / kChange)) : std::max (inputGoal, input.to - (float) (cell / kChange)), false);
        if (state == State::goes) output.aim (std::max (0.0f, output.to - (float) (cell / kFade)), false);
        else output.aim (output.to, false);

        const float shorter = seconds < k.slowFrom ? std::max (0.2f, std::pow (seconds / k.slowFrom, 0.8f)) : 1.0f;
        span.aim (scale * shorter, (float) (cell / kFade), jump);

        const bool toneMoved = ! juce::exactlyEqual (bright, doneTone) || jump;
        if (toneMoved || ! juce::exactlyEqual (seconds, doneDecay) || ! juce::exactlyEqual (scale, doneScale))
        {
            if (toneMoved)
            {
                const float up = std::exp2 (bright);
                lowIn.set (0.7f * k.lowCut * up, 0.7f, rate);
                topIn.set (std::min (13000.0f, k.top * std::exp2 (0.45f * bright)), 0.64f, rate);
                lowOut.set (k.lowCut * up, 0.7f, rate);
                highCut = std::min (15000.0f, k.highCut * std::exp2 (bright > 0.0f ? 0.6f * bright : 1.2f * bright));
                highOut.set (highCut, 0.64f, rate);
                sideOut.set (std::max (210.0f, 1.5f * k.lowCut), 0.6f, rate);
            }
            design (k.rise > 0.0f ? 0.84f * seconds : seconds, scale, bright);        // (what climbs into a band keeps it ringing)
            doneDecay = seconds; doneTone = bright; doneScale = scale;
        }
        into.aim (intoGoal, jump);

        // the lines on their way
        drift.step();
        if (k.sway > 0.0f) { swayL.step(); swayR.step(); }
        const double most = kGlide * cell * rate, depth = k.drift * 0.001 * rate;
        for (int i = 0; i < kLines; ++i)
        {
            const double goal = nominal[i] * scale;
            length[i] = jump ? goal : length[i] + juce::jlimit (-most, most, goal - length[i]);
            next[i] = std::max (kCell + 4.0, length[i] + depth * drift.now[(size_t) i]);
            if (jump) place[i] = next[i];
        }
        if (k.wander > 0.0f)
        {
            wander.step();
            const float both = wander.now[0] - 0.3f, apart = 0.35f * wander.now[1];
            const float l = highCut * std::exp2 (k.wander * (both + apart)), r = highCut * std::exp2 (k.wander * (both - apart));
            highOut.set ({ l, r, l, r }, 0.7f, rate);
        }
        pipeline = (k.tapTo + k.spans[0] + k.spans[1] + k.spans[2]) * (float) (0.001 * rate) * span.to + (float) (k.spans[0] > 0.0f ? length[kLines - 1] : spring.reach);
    }
    double next[kLines] {};
    float intoGoal = 0.0f;

    /** How much every line loses in every band, so that it all rings as long as it should. */
    void design (float seconds, float scale, float bright) noexcept
    {
        const auto& k = *kind;
        const float T = std::max (0.05f, seconds);
        const float presenceShare = juce::jlimit (0.1f, 1.0f, k.presence * std::exp2 (0.6f * bright)), airShare = juce::jlimit (0.05f, 1.0f, k.air * std::exp2 (0.9f * bright));
        if (k.spans[0] <= 0.0f)
        {
            intoGoal = spring.design (T, scale, presenceShare, std::exp2 (bright) * 3000.0f, k.shortest, k.longest) * std::pow (T * 0.5f, 0.2f);
            return;
        }
        // one over the seconds each band rings: the walls take their share of the knob's time, the air its own, whatever the room
        const float airTime = std::exp2 (1.1f * bright);
        const float presenceHz = 2900.0f * std::exp2 (0.5f * bright), airHz = 7500.0f, lowHz = 300.0f;
        const float p1 = 1.0f / (1.0f + presenceHz * presenceHz * 1.0e-6f), a1 = 1.0f / (1.0f + airHz * airHz * 1.0e-6f);
        const float atOne = 1.0f / (1.0f + 1.0e6f / (lowHz * lowHz)), atLow = 1.0f / (1.0f + 1.0e4f / (lowHz * lowHz));     // shares of each loss at 1 kHz, at 100 Hz
        float lossPresence = std::max (0.0f, 1.0f / (T * presenceShare) + 1.0f / (5.5f * airTime) - 1.0f / T);
        float lossAir = std::max (0.0f, 1.0f / (T * airShare) + 1.0f / (1.3f * airTime) - lossPresence - 1.0f / T);
        const float bothAtOne = p1 * lossPresence + a1 * lossAir, atMost = 0.75f / T;
        if (bothAtOne > atMost) { lossPresence *= atMost / bothAtOne; lossAir *= atMost / bothAtOne; }                      // the darkest of long tails still rings as long as it says
        const float lossOne = 1.0f / T - p1 * lossPresence - a1 * lossAir, lossLow = 1.0f / (T * k.bass);
        const float extra = (lossLow - lossOne) / (atLow - atOne), base = std::max (0.0f, lossOne - extra * atOne);

        auto pole = [this] (double hz) { const double g = std::tan (sd::kPi * std::min (hz, 0.45 * rate) / rate); return (float) (g / (1.0 + g)); };
        lowPole = pole (lowHz); presencePole = pole (presenceHz); airPole = pole (airHz);
        auto atOneK = [this] (float p)                          // what a one-pole low-pass makes of 1 kHz
        {
            const double g = (double) p / (1.0 - (double) p);
            const auto z = std::polar (1.0, -sd::kTwoPi * 1000.0 / rate);
            return std::complex<float> (g * (1.0 + z) / ((1.0 + g) + (g - 1.0) * z));
        };
        const auto lowOne = atOneK (lowPole), presenceOne = atOneK (presencePole), airOne = atOneK (airPole);
        const float perSample = (float) (-9.965784285 / rate);  // 2^(this * samples / seconds): 60 dB in those seconds
        float returned = 0.0f;
        for (int i = 0; i < kLines; ++i)
        {
            const float len = perSample * (nominal[i] * scale + (float) loopAt[i]);
            const float wanted = sd::fastExp2 (len / T);
            float m = sd::fastExp2 (len * base), l = sd::fastExp2 (len * (base + extra));
            presence[i] = sd::fastExp2 (len * lossPresence);
            air[i] = sd::fastExp2 (len * lossAir);
            const auto through = (m + (l - m) * lowOne) * (presence[i] + (1.0f - presence[i]) * presenceOne) * (air[i] + (1.0f - air[i]) * airOne);
            const float right = wanted / std::max (1.0e-6f, std::abs (through));
            mid[i] = std::min (0.9998f, m * right);
            low[i] = std::min (0.9998f, l * right) - mid[i];
            returned += wanted * wanted;
        }
        // as loud as what goes in while that lasts, and a little louder the longer it rings
        intoGoal = std::sqrt (8.0f * (1.0f - returned / (float) kLines)) * std::pow (T * 0.5f, 0.2f);
    }

    //--------------------------------------------------------------------------
    /** Adds what this room makes of `past` to l and r. */
    void run (const Lanes& past, float* l, float* r, int n) noexcept
    {
        const auto& k = *kind;
        const float part = (float) kCell / (float) n;           // ramps are written for a cell at the full rate
        alignas (16) float dry[2][kRow] {}, early[2][kRow] {};
        if (input.from > 0.0f || input.to > 0.0f)
        {
            for (int side = 0; side < 2; ++side) std::copy_n (past.read (side, 0), n, dry[side]);
            if (taps > 0) reflect (past, early, n);
            // what goes in, without the lowest and the highest, a little bent when it is loud
            Slope a = lowIn, b = topIn;
            const Bend bend (1.5f);
            Float4 g = four (input.from);
            const Float4 dg = four (input.step * part);
            for (int s = 0; s < n; s += 4)
            {
                Float4 v[4] { load4 (dry[0] + s), load4 (dry[1] + s), load4 (early[0] + s), load4 (early[1] + s) };
                sd::transpose (v[0], v[1], v[2], v[3]);
                for (auto& x : v) { g += dg; x = bend (b.low (a.high (x * g))); }
                sd::transpose (v[0], v[1], v[2], v[3]);
                store4 (dry[0] + s, v[0]); store4 (dry[1] + s, v[1]); store4 (early[0] + s, v[2]); store4 (early[1] + s, v[3]);
            }
            lowIn = a;
            topIn = b;
        }
        if (taps > 0)
        {
            for (int i = 0; i < 4; ++i) smear (blur, i, blurAt[i], 0.5f, early[i >> 1], n);
            blur.advance (n);
        }

        alignas (16) float out[2][kRow];
        if (k.spans[0] > 0.0f) ring (dry, early, out, n);
        else spring.run (dry[0], dry[1], into, out[0], out[1], n);

        // tone; lows in the middle, the rest wide
        Slope a = lowOut, b = highOut, c = sideOut;
        const Float4 wide { k.width, k.width, k.width, k.width };
        Float4 g = four (gain * output.from * std::sqrt (2.0f / (1.0f + k.width * k.width)));
        const Float4 dg = four (gain * output.step * part * std::sqrt (2.0f / (1.0f + k.width * k.width))), half = four (0.5f), tapOut = four (k.tapOut);
        Float4 loudest = four (0.0f);
        for (int s = 0; s < n; s += 4)
        {
            const Float4 none = four (0.0f);
            Float4 v[4] { load4 (out[0] + s) + tapOut * load4 (early[0] + s), load4 (out[1] + s) + tapOut * load4 (early[1] + s), none, none };
            sd::transpose (v[0], v[1], v[2], v[3]);
            for (auto& x : v) x = b.low (a.high (x));
            sd::transpose (v[0], v[1], v[2], v[3]);
            const Float4 middle = half * (v[0] + v[1]);
            Float4 w[4] { half * (v[0] - v[1]), none, none, none };
            sd::transpose (w[0], w[1], w[2], w[3]);
            for (auto& x : w) x = c.high (x);
            sd::transpose (w[0], w[1], w[2], w[3]);
            const Float4 side = wide * w[0];
            const Float4 ramp = g + dg * Float4 { 1.0f, 2.0f, 3.0f, 4.0f };
            g += four (4.0f) * dg;
            const Float4 x = ramp * (middle + side), y = ramp * (middle - side);
            loudest = sd::larger (loudest, sd::larger (sd::magnitude (x), sd::magnitude (y)));
            store4 (l + s, load4 (l + s) + x);
            store4 (r + s, load4 (r + s) + y);
        }
        lowOut = a; highOut = b; sideOut = c;
        peak = sd::largest (loudest);

        // is it over?
        quiet = peak < kSilence ? std::min (quiet + n, 1 << 30) : 0;
        alone = input.from <= 0.0f && input.to <= 0.0f ? std::min (alone + n, 1 << 30) : 0;
        if (state == State::goes && output.to <= 0.0f) state = State::idle;
        if (state == State::ringsOut && (float) alone > pipeline && quiet > (int) (0.1 * rate) + (int) length[kLines - 1]) state = State::idle;
    }

    void reflect (const Lanes& past, float (&early)[2][kRow], int n) noexcept
    {
        // the last third first: what comes later has gone through more of the low-passes
        int last = taps;
        for (int third = 2; third >= 0; --third)
        {
            const int first = taps * third / 3;
            for (int i = first; i < last; ++i)
                for (int ear = 0; ear < 2; ++ear) span.read (past, tap[i].side, tap[i].at[ear], tap[i].gain[ear], early[ear], n);
            last = first;
            if (third == 0) break;
            for (int ear = 0; ear < 2; ++ear)
            {
                float z = (ear == 0 ? darkL : darkR)[third - 1];
                for (int s = 0; s < n; ++s) early[ear][s] = z += dark * (early[ear][s] - z);
                (ear == 0 ? darkL : darkR)[third - 1] = z;
            }
        }
    }

    /** The diffuser and the lines. */
    void ring (float (&dry)[2][kRow], const float (&early)[2][kRow], float (&out)[2][kRow], int n) noexcept
    {
        const auto& k = *kind;
        const float part = (float) kCell / (float) n;
        alignas (16) float x[kLines][kRow];
        for (int i = 0; i < kLines; ++i) { readBetween (lines, i, place[i], next[i], x[i], n); place[i] = next[i]; }

        // heard: all of them on both sides, each with a part that comes and goes
        {
            Float4 sum[2][kCell / 4];
            for (auto& row : sum) for (auto& v : row) v = four (0.0f);
            float to[2][kLines];
            for (size_t side = 0; side < 2; ++side)             // (each side as loud as ever)
            {
                const auto& moves = side == 0 ? swayL.now : swayR.now;
                float energy = 0.0f;
                for (size_t i = 0; i < kLines; ++i) { const float w = to[side][i] = heard[side][i] * (1.0f + k.sway * moves[i]); energy += w * w; }
                const float even = std::sqrt (0.0625f * kLines / energy);
                for (float& w : to[side]) w *= even;
            }
            for (int i = 0; i < kLines; ++i)
                for (size_t side = 0; side < 2; ++side)
                {
                    float& at = weight[side][i];
                    if (weightless) at = to[side][i];
                    Float4 w = four (at);
                    const Float4 dw = four ((to[side][i] - at) * 4.0f / (float) n);
                    for (int s = 0; s < n; s += 4) { w += dw; sum[side][s / 4] += w * load4 (x[i] + s); }
                    at = to[side][i];
                }
            weightless = false;
            for (int s = 0; s < n; s += 4) { store4 (out[0] + s, sum[0][s / 4]); store4 (out[1] + s, sum[1][s / 4]); }
        }

        const Float4 direct = four (k.direct), tapIn = four (k.tapIn);
        for (int s = 0; s < n; s += 4)
            for (int side = 0; side < 2; ++side) store4 (dry[side] + s, direct * load4 (dry[side] + s) + tapIn * load4 (early[side] + s));
        if (k.rise > 0.0f) rise.run (x, k.rise * std::min (1.0f, 0.4f * doneDecay), dry[0], dry[1], n);

        // the diffuser
        alignas (16) float z[kWays][kRow];
        for (int i = 0; i < kWays; ++i)
        {
            const Float4 g = four (enter[i]);
            for (int s = 0; s < n; s += 4) store4 (z[i] + s, g * load4 (dry[i & 1] + s));
        }
        for (int step = 0; step < 3; ++step)
        {
            for (int i = 0; i < kWays; ++i)
            {
                steps[step].write (i, z[i], n);
                std::fill_n (z[i], n, 0.0f);
                span.read (steps[step], i, stepAt[step][i], stepSign[step][i], z[i], n);
            }
            steps[step].advance (n);
            for (int s = 0; s < n; s += 4)
            {
                Float4 v[kWays];
                for (int i = 0; i < kWays; ++i) v[i] = load4 (z[i] + s);
                spread<kWays> (v);
                for (int i = 0; i < kWays; ++i) store4 (z[i] + s, v[i]);
            }
        }
        const Float4 dg = four (into.step * part), nextOnes { 1.0f, 2.0f, 3.0f, 4.0f };
        Float4 g = four (into.from) + dg * nextOnes;
        for (int s = 0; s < n; s += 4, g += four (4.0f) * dg)
        {
            Float4 a = four (0.0f), b = a;
            for (int i = 0; i < kWays; ++i)
            {
                const Float4 v = g * load4 (z[i] + s);
                store4 (z[i] + s, v);
                a += four (firstHeard[0][i]) * v;
                b += four (firstHeard[1][i]) * v;
            }
            store4 (out[0] + s, load4 (out[0] + s) + a);
            store4 (out[1] + s, load4 (out[1] + s) + b);
        }

        // round the loop
        for (int i = 0; i < kLines; ++i) smear (loops, i, loopAt[i], k.loopGain, x[i], n);
        loops.advance (n);
        lose (x, n);
        for (int s = 0; s < n; s += 4)
        {
            Float4 v[kLines];
            for (int i = 0; i < kLines; ++i) v[i] = load4 (x[i] + s);
            spread<kLines> (v);
            for (int i = 0; i < kLines; ++i) store4 (x[goesTo[i]] + s, four (mixSign[i]) * v[i] + four (joins[goesTo[i]]) * load4 (z[goesTo[i] & (kWays - 1)] + s));
        }
        for (int i = 0; i < kLines; ++i) lines.write (i, x[i], n);
        lines.advance (n);
    }
    float weight[2][kLines] {};
    bool weightless = true;

    /** Four bands of decay, and the lines' own bend. */
    void lose (float (&x)[kLines][kRow], int n) noexcept
    {
        const Float4 p1 = four (lowPole), p2 = four (presencePole), p3 = four (airPole);
        const Bend bend (1.5f);
        for (int g = 0; g < kLines; g += 4)
        {
            Float4 a = load4 (z1 + g), b = load4 (z2 + g), c = load4 (z3 + g);
            const Float4 m = load4 (mid + g), l = load4 (low + g), r2 = load4 (presence + g), r3 = load4 (air + g);
            for (int s = 0; s < n; s += 4)
            {
                Float4 v[4] { load4 (x[g] + s), load4 (x[g + 1] + s), load4 (x[g + 2] + s), load4 (x[g + 3] + s) };
                sd::transpose (v[0], v[1], v[2], v[3]);
                for (auto& y : v)
                {
                    const Float4 d1 = (y - a) * p1, low1 = d1 + a;
                    a = low1 + d1;
                    const Float4 u = m * y + l * low1;
                    const Float4 d2 = (u - b) * p2, low2 = d2 + b;
                    b = low2 + d2;
                    const Float4 w = low2 + r2 * (u - low2);
                    const Float4 d3 = (w - c) * p3, low3 = d3 + c;
                    c = low3 + d3;
                    y = bend (low3 + r3 * (w - low3));
                }
                sd::transpose (v[0], v[1], v[2], v[3]);
                for (int i = 0; i < 4; ++i) store4 (x[g + i] + s, v[i]);
            }
            store4 (z1 + g, a); store4 (z2 + g, b); store4 (z3 + g, c);
        }
    }
};

//==============================================================================
Space::Space() : shared (std::make_unique<Shared>()) { for (auto& r : rooms) r = std::make_unique<Room>(); }
Space::~Space() = default;

double Space::onset (int type) noexcept
{
    const auto& k = kindOf (type);
    return 0.15 + 0.00045 * mostOf (k) * (k.tapTo + k.spans[0] + k.spans[1] + k.spans[2]) + (k.rise > 0.0f ? 0.9 : 0.0);
}

void Space::prepare (double r, double cellSeconds)
{
    rate = r;
    cell = cellSeconds;
    float reach = 0.0f;
    for (int t = 0; t < (int) ReverbType::count; ++t) reach = std::max (reach, (kindOf (t).tapTo + 1.0f) * mostOf (kindOf (t)));
    shared->longest = (int) std::ceil (0.25 * r) + 1;
    shared->dry.prepare ({ shared->longest, shared->longest });
    shared->past.prepare (std::vector<int> (2, (int) std::ceil (0.001 * reach * r) + 1));
    shared->dc.prepare (r, 2, 5.0);
    for (auto& room : rooms) room->prepare (r, cellSeconds);
    reset();
}

void Space::reset() noexcept
{
    shared->dry.clear();
    shared->past.clear();
    shared->dc.reset();
    for (auto& r : rooms) r->state = Room::State::idle;
    current = 0;
    quietIn = quietOut = 0;
    silent = true;
}

void Space::aim (const Wish& w, bool jump) noexcept
{
    auto& now = *rooms[current];
    if (now.state == Room::State::idle) jump = true;
    else if (jump && untouched && w.same (wish)) return;
    wish = w;
    untouched = jump;
    auto towards = [&] (float& x, float goal, double seconds, float close)
    {
        x += (goal - x) * (float) (1.0 - std::exp (-cell / seconds));
        if (jump || std::abs (goal - x) < close) x = goal;
    };
    towards (logDecay, std::log2 (w.decay), 0.04, 1.0e-4f);
    towards (size, w.size, 0.08, 1.0e-4f);
    towards (tone, w.tone, 0.04, 1.0e-4f);
    shared->predelay.aim ((float) juce::jlimit (0, shared->longest, (int) std::lround (w.predelay * rate)), (float) (cell / kFade), jump);

    if (jump)
    {
        for (auto& r : rooms) r->state = Room::State::idle;
        now.start (w.kind);
    }
    else if (now.type != w.kind)
    {
        // the other room takes over; if it still rings from the last change it has to be quiet first
        auto& other = *rooms[1 - current];
        if (other.state == Room::State::idle)
        {
            other.start (w.kind);
            other.open (false, true);
            other.open (true, false);
            now.open (false, false);
            now.state = Room::State::ringsOut;
            current = 1 - current;
        }
        else other.state = Room::State::goes;
    }
    const float decay = std::exp2 (logDecay);
    for (auto& r : rooms) if (r->state != Room::State::idle) r->aim (decay, size, tone);
}

void Space::run (const float* inL, const float* inR, float* outL, float* outR, int n) noexcept
{
    untouched = false;
    alignas (16) float x[2][kRow];
    const float* in[2] { inL, inR };
    float loudest = 0.0f;
    for (size_t side = 0; side < 2; ++side)
        for (int s = 0; s < n; ++s) { const float v = in[side][s]; x[side][s] = v >= -64.0f ? std::min (v, 64.0f) : v < -64.0f ? -64.0f : 0.0f; }     // (no number: silence)
    loudest = std::max (sd::peakOf (x[0], n), sd::peakOf (x[1], n));
    shared->dc.process (x[0], x[1], n);
    for (int side = 0; side < 2; ++side)
    {
        shared->dry.write (side, x[side], n);
        std::fill_n (x[side], n, 0.0f);
        shared->predelay.read (shared->dry, side, 1.0f, 1.0f, x[side], n);
        shared->past.write (side, x[side], n);
    }
    shared->dry.advance (n);

    std::fill_n (outL, n, 0.0f);
    std::fill_n (outR, n, 0.0f);
    float pipeline = 0.0f, longest = 0.0f;
    for (auto& r : rooms)
        if (r->state != Room::State::idle)
        {
            r->run (shared->past, outL, outR, n);
            pipeline = std::max (pipeline, r->pipeline);
            longest = std::max (longest, (float) r->length[kLines - 1]);
        }
    shared->past.advance (n);

    float peak = std::max (sd::peakOf (outL, n), sd::peakOf (outR, n));
    quietIn = loudest < 1.0e-6f ? std::min (quietIn + n, 1 << 30) : 0;
    quietOut = peak < kSilence ? std::min (quietOut + n, 1 << 30) : 0;
    silent = (float) quietIn > shared->predelay.to + pipeline && (float) quietOut > longest + 0.05f * (float) rate;
}

} // namespace stsynth::fx
