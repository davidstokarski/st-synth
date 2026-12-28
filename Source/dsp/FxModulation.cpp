#include "FxParts.h"

/*  Chorus and phaser. What moves in them is worked out once a cell and never comes round the same way twice; what they add is
    softer than what went in: rounded, and without the highest highs. */

namespace stsynth::fx
{
namespace
{
/** Wanders between -1 and 1, a step per cell: noise, smoothed twice. */
struct Drift
{
    std::uint32_t seed = 1, dice = 1;
    double a = 0.0, b = 0.0;
    void reset() noexcept { dice = seed; a = b = 0.0; }
    /** `share`: how much of the way it goes in a cell, so how soon it changes its mind. */
    double next (double share) noexcept
    {
        dice = dice * 1664525u + 1013904223u;
        a += share * ((double) (std::int32_t) dice * (1.0 / 2147483648.0) - a);
        b += share * (a - b);
        return juce::jlimit (-1.0, 1.0, b * 1.73 / std::sqrt (share));       // twice its usual size: one
    }
};

/** A value that is given once a cell and drawn without corners: parabolas that meet with the same slope, half a cell late. A read
    head on it bends the pitch smoothly. */
struct Path
{
    double before = 0.0, last = 0.0;
    std::int64_t whole = 0;                                     // where it is at the start of the cell: whole samples and the rest
    float rest = 0.0f, slope = 0.0f, bend = 0.0f;
    void aim (double to, bool jump) noexcept
    {
        if (jump) before = last = to;
        const double from = 0.5 * (before + last);
        whole = (std::int64_t) from;
        rest = (float) (from - (double) whole);
        slope = (float) ((last - before) / kCell);
        bend = (float) (0.5 * (to - 2.0 * last + before) / (kCell * kCell));
        before = last;
        last = to;
    }
};

double wrapped (double turns) noexcept { return turns - std::floor (turns); }

//==============================================================================
/** Three choruses around one pair of delay lines. The lines treat the sound as chains of capacitors do: only the middle of the spectrum
    gets in, a gain rides on it so that it always bends a little and never much, and only the middle gets out again. The lows stay
    where they are, under everything.

    Ensemble: four copies a side, each on its own way round a slow and a fast circle, so that whatever one of them bends up another
    bends down. Dimension: two pairs that move against each other in straight lines, all of it for one side and against the other: both
    sides together are the dry sound. Vintage: a copy a side, one going when the other comes, softer the later it is. */
class Chorus : public Unit
{
    static constexpr int kTypes = (int) ChorusType::count, kMost = 8;
    struct Voicing { double low, top; float push; };            // Hz, Hz, how far into the bend
    static const Voicing& voicing (ChorusType t) noexcept
    {
        static constexpr Voicing v[kTypes] = { { 110.0, 7000.0, 1.0f }, { 230.0, 8500.0, 0.8f }, { 110.0, 5600.0, 1.0f } };
        return v[(int) t];
    }

    struct Copy { Path delay; Ramp left, right; int line = 0; };
    /** One type at work. */
    struct Set
    {
        ChorusType type = ChorusType::ensemble;
        std::array<Copy, kMost> copies;
        int count = kMost;
        std::array<Section, 2> after;
        Ramp level;
    };

public:
    void prepare (double r) override
    {
        fs = r;
        Between::get();
        for (auto& l : lines) l.prepare ((int) (0.06 * r));
        auto share = [r] (double seconds) { return 1.0 - std::exp (-kCell / (seconds * r)); };
        idle = share (0.6);
        rise = (float) share (0.003);
        fall = (float) share (0.15);
        crossing = (float) (kCell / (0.03 * r));
        reset();
    }
    void reset() noexcept override
    {
        for (auto& l : lines) l.clear();
        split[0].reset();
        before[0].reset();
        for (auto& s : sets) for (auto& f : s.after) f.reset();
        for (auto& d : drift) d.reset();
        slow = 0.0; other = 0.37; fast = 0.11;
        power = loud = 0.0f;
        fade = 1.0f;
        fresh = true;
    }
    void aim (const Scene& s, bool jump) noexcept override
    {
        const double rate = juce::jlimit (0.01, 20.0, (double) s[target::chorusRate]), dt = kCell / fs;
        const double quick = 18.0 * rate / (1.0 + 2.33 * rate);                                 // the fast circle: never above a singer's vibrato
        slow = wrapped (slow + rate * dt * (1.0 + 0.09 * drift[0].next (idle)));
        other = wrapped (other + 0.73 * rate * dt * (1.0 + 0.09 * drift[1].next (idle)));
        fast = wrapped (fast + quick * dt * (1.0 + 0.09 * drift[2].next (idle)));
        apart = 0.05 * drift[3].next (idle);

        const bool settled = fade >= 1.0f;
        if (sets[current].type != s.chorusType && (settled || jump))
        {
            if (! jump) current = 1 - current;
            sets[current].type = s.chorusType;
            for (auto& f : sets[current].after) f.reset();
            fade = jump ? 1.0f : 0.0f;
            fresh = true;
        }
        const float was = fade;
        fade = jump ? 1.0f : std::min (1.0f, fade + crossing);
        const float in = fade * fade * (3.0f - 2.0f * fade);

        const float mix = juce::jlimit (0.0f, 1.0f, s.unit (target::chorusMix));
        float dryNow = 0.0f;
        for (size_t k = 0; k < 2; ++k)
        {
            const bool mine = (int) k == current;
            if (! mine && (jump || was >= 1.0f)) { sets[k].level.aim (0.0f, true); continue; }
            const bool begins = jump || (mine && fresh);
            const float part = mine ? in : 1.0f - in;
            // Dimension goes no further than as much of it as of the dry sound, which is all that is left when both sides meet
            const float wet = sets[k].type == ChorusType::dimension ? 0.70710678f * std::sin (mix * juce::MathConstants<float>::halfPi)
                            : mix <= 0.0f ? 0.0f : std::sin (mix * juce::MathConstants<float>::halfPi);
            const float dry = sets[k].type != ChorusType::dimension && mix >= 1.0f ? 0.0f : std::sqrt (std::max (0.0f, 1.0f - wet * wet));
            sets[k].level.aim (part * wet, begins);
            if (mine && fresh && ! jump) sets[k].level.from = 0.0f, sets[k].level.step = sets[k].level.to / (float) kCell;
            dryNow += part * dry;
            place (sets[k], s, rate, quick, begins);
        }
        dryGain.aim (dryNow, jump);

        // the lines change their voice with the copies
        const auto& a = voicing (sets[1 - current].type);
        const auto& b = voicing (sets[current].type);
        if (fresh || was < 1.0f)
        {
            const double low = a.low * std::pow (b.low / a.low, (double) in), top = std::min (0.45 * fs, a.top * std::pow (b.top / a.top, (double) in));
            split[0].aim (Section::Set::both (sd::BiquadCoeffs::design (sd::BiquadType::highPass, fs, low, 0.5)), jump);
            before[0].aim (Section::Set::both (sd::BiquadCoeffs::design (sd::BiquadType::lowPass, fs, top, 1.3065630)), jump);
        }
        else { split[0].hold(); before[0].hold(); }
        if (fresh)
        {
            // (both halves of a Butterworth: what the first lifts before the bend, the second takes away after it)
            auto& f = sets[current].after;
            f[0].aim (Section::Set::both (sd::BiquadCoeffs::design (sd::BiquadType::lowPass, fs, std::min (0.45 * fs, b.top), 0.5411961)), true);
            f[1].aim (Section::Set::both (sd::BiquadCoeffs::design (sd::BiquadType::highPass, fs, 1.25 * b.low, 0.70710678)), true);
        }
        fresh = false;

        // half as much louder in dB at the bend as outside
        power += (loud > power ? rise : fall) * (loud - power);
        loud = 0.0f;
        const float push = a.push + in * (b.push - a.push);
        gain.aim (push * std::min (6.0f, 0.62f / std::sqrt (std::sqrt (power + 1.0e-7f))), jump);
    }
    void run (float* l, float* r, int at, int n) noexcept override
    {
        const std::int64_t start = lines[0].getWritten();
        Double2 high[kCell], sent[kCell];
        toPairs (l, r, high, n);
        Section::run (split, high, n);
        std::copy (high, high + n, sent);
        Section::run (before, sent, n);
        float x[2][kCell];
        fromPairs (sent, x[0], x[1], n);
        float sum = 0.0f;
        for (int i = 0; i < n; ++i) sum += x[0][i] * x[0][i] + x[1][i] * x[1][i];
        loud += sum * (0.5f / (float) kCell);
        for (int c = 0; c < 2; ++c)
        {
            constexpr float lean = 0.08f, whole = 1.0032f;      // whole: sqrt (1 + lean^2), so that small sounds pass as they are
            for (int i = 0; i < n; ++i)
            {
                const float u = gain.at (at + i) * x[c][i] + lean;
                x[c][i] = whole * x[c][i] / std::sqrt (1.0f + u * u);
            }
            lines[(size_t) c].write (x[c], n);
        }

        for (int i = 0; i < n; ++i)
        {
            const float d = dryGain.at (at + i) - 1.0f;
            l[i] += d * (float) sd::first (high[i]);
            r[i] += d * (float) sd::second (high[i]);
        }
        for (size_t k = 0; k < 2; ++k)
        {
            auto& s = sets[k];
            if ((int) k != current && s.level.still() && s.level.to <= 0.0f) continue;
            float wet[2][kCell] {};
            for (int v = 0; v < s.count; ++v) read (s.copies[(size_t) v], start, at, n, wet[0], wet[1]);
            Double2 y[kCell];
            toPairs (wet[0], wet[1], y, n);
            Section::run (s.after, y, n);
            for (int i = 0; i < n; ++i)
            {
                const float g = s.level.at (at + i);
                l[i] += g * (float) sd::first (y[i]);
                r[i] += g * (float) sd::second (y[i]);
            }
        }
    }
    int memory() const noexcept override { return (int) (0.07 * fs); }

private:
    /** Where the copies are at the end of this cell. */
    void place (Set& s, const Scene& scene, double rate, double quick, bool jump) noexcept
    {
        const double ms = juce::jlimit (1.0, 30.0, (double) scene[target::chorusDelay]), depth = juce::jlimit (0.0, 1.0, (double) scene.unit (target::chorusDepth));
        const double toSamples = 0.001 * fs, centre = ms * toSamples;
        auto put = [&] (int k, int line, double delay, float left, float right)
        {
            auto& c = s.copies[(size_t) k];
            c.line = line;
            c.delay.aim (std::max (8.0, delay), jump);
            c.left.aim (left, jump);
            c.right.aim (right, jump);
        };
        // straight lines with round corners: the pitch stands still between them
        auto there = [] (double turns) { const double x = sd::quickSine (turns), z = x * x; return x * (0.7529 + z * (0.5560 * z - 0.3089)); };
        // how far they travel, in ms: the detuning stays musical however fast they turn, and none overtakes the original
        if (s.type == ChorusType::ensemble)
        {
            static constexpr double at[2][4] = { { 0.71, 0.97, 1.18, 1.43 }, { 0.78, 0.90, 1.27, 1.36 } };
            static constexpr double turned[4] = { 0.0625, 0.5625, 0.8125, 0.3125 };
            const double wide = depth * toSamples * std::min ({ 5.5, 14.0 / (sd::kTwoPi * rate), 0.5 * ms });                  // 24 cents
            const double shiver = depth * toSamples * std::min (0.12 * ms, 6.0 / (sd::kTwoPi * quick));                         // 10 cents
            const float each = 0.5f * (1.0f - 0.45f * std::exp ((1.0f - (float) ms) / 2.5f));                                   // copies close together add up in step
            s.count = 8;
            for (int c = 0; c < 2; ++c)
                for (int v = 0; v < 4; ++v)
                {
                    const double a = slow + 0.25 * v + c * (0.125 + apart), b = fast + turned[v] + c * (0.1875 - apart);
                    // the last copy listens to the other side
                    put (4 * c + v, v == 3 ? 1 - c : c, centre * at[c][v] + wide * sd::quickSine (a) + shiver * sd::quickSine (b), c == 0 ? each : 0.0f, c == 0 ? 0.0f : each);
                }
        }
        else if (s.type == ChorusType::dimension)
        {
            const double wide = depth * toSamples * std::min ({ 3.0, 1.15 / rate, 0.3 * ms });                                  // 8 cents
            const double a = wide * there (slow), b = wide * there (other);
            s.count = 4;
            put (0, 0, 0.70 * centre + a, 0.5f, -0.5f);
            put (1, 1, 0.94 * centre - a, -0.5f, 0.5f);
            put (2, 0, 1.17 * centre - b, 0.5f, -0.5f);
            put (3, 1, 1.46 * centre + b, -0.5f, 0.5f);
        }
        else
        {
            const double wide = depth * toSamples * std::min ({ 3.5, 1.7 / rate, 0.62 * ms });                                  // 20 cents
            const double a = there (slow), b = there (slow + 0.5 + apart);
            s.count = 2;
            put (0, 0, 0.97 * centre + wide * a, 1.0f - (float) (0.13 * depth * a), 0.0f);
            put (1, 1, 1.05 * centre + wide * b, 0.0f, 1.0f - (float) (0.13 * depth * b));
        }
    }
    void read (const Copy& c, std::int64_t start, int at, int n, float* left, float* right) const noexcept
    {
        const auto& between = Between::get();
        const auto& line = lines[(size_t) c.line];
        const bool toLeft = ! (c.left.still() && c.left.to == 0.0f), toRight = ! (c.right.still() && c.right.to == 0.0f);
        float y[kCell];
        for (int i = 0; i < n; ++i)
        {
            const float t = (float) (at + i + 1), late = c.delay.rest + t * (c.delay.slope + t * c.delay.bend);
            int back = (int) late;                              // rounded up, whichever side of nothing it is on
            back += late > (float) back ? 1 : 0;
            const float* found = line.around (start + i - c.delay.whole - back);
            if (found == nullptr) { y[i] = 0.0f; continue; }
            sd::Float4 a, b;
            between.weights ((float) back - late, a, b);
            y[i] = sd::sum (a * sd::load4 (found) + b * sd::load4 (found + 4));
        }
        if (toLeft)  for (int i = 0; i < n; ++i) left[i] += c.left.at (at + i) * y[i];
        if (toRight) for (int i = 0; i < n; ++i) right[i] += c.right.at (at + i) * y[i];
    }

    double fs = 48000.0, idle = 0.001;
    std::array<Line, 2> lines;
    std::array<Section, 1> split, before;                       // what gives way to the copies, and what they are made of
    Set sets[2];
    int current = 0;
    float fade = 1.0f, crossing = 0.02f;                        // how far the current set is in; the other one is on its way out
    bool fresh = true;                                          // the current set has not run yet
    double slow = 0.0, other = 0.37, fast = 0.11, apart = 0.0;
    Drift drift[4] { { 11 }, { 23 }, { 37 }, { 59 } };
    float loud = 0.0f, power = 0.0f, rise = 0.1f, fall = 0.01f;
    Ramp gain, dryGain;
};

//==============================================================================
/** Eight all-pass stages with feedback around them, solved for the same moment: the peaks are where they should be up to the top.
    No two stages of a side are quite alike, nor are the sides. The feedback gives way the louder it gets, so that a peak grows round
    instead of thin. What goes round loses its lowest lows and highest highs, where the stages do nothing and the loop would only boom
    or hiss, and what comes out loses the top octave. */
class Phaser : public Unit
{
    static constexpr int stages = 8, kinds = 4;                 // a kind is used twice
    static constexpr double kRoom = 0.4;                        // what goes round when the loop has begun to give way
public:
    void prepare (double r) override
    {
        fs = r;
        idle = 1.0 - std::exp (-kCell / (0.6 * r));
        settle = 1.0 - std::exp (-kCell / (0.04 * r));
        soft[0].aim (Section::Set::both (sd::BiquadCoeffs::design (sd::BiquadType::lowPass, r, std::min (8500.0, 0.42 * r), 0.55)), true);
        reset();
    }
    void reset() noexcept override
    {
        for (auto& s : state) s = sd::pair (0.0);
        loopLow = loopHigh = sd::pair (0.0);
        soft[0].reset();
        for (auto& d : drift) d.reset();
        phase = 0.0;
        firm = 1.0;
        lost = sd::pair (0.0);
    }
    void aim (const Scene& s, bool jump) noexcept override
    {
        const double rate = juce::jlimit (0.01, 20.0, (double) s[target::phaserRate]);
        phase = wrapped (phase + rate * kCell / fs * (1.0 + 0.1 * drift[0].next (idle)));
        const double apart = 0.05 * drift[1].next (idle), deep = 0.95 + 0.05 * drift[2].next (idle);
        // the ends of the cell: the sweep moves in straight lines between them
        const double octaves = 2.2 * juce::jlimit (0.0, 1.0, (double) s.unit (target::phaserDepth)) * deep;
        const double centre = juce::jlimit (40.0, 12000.0, (double) s[target::phaserCentre]);
        double t[2];
        for (int c = 0; c < 2; ++c)
        {
            // as a lamp does it: up faster than down, and longest at the bottom
            const double turns = phase + c * (0.25 + apart), u = 0.5 + 0.5 * sd::quickSine (turns + 0.04 * sd::quickSine (turns));
            const double hz = juce::jlimit (24.0, std::min (18000.0, 0.42 * fs), centre * sd::quickExp2 (octaves * (2.0 * u * (0.45 + 0.55 * u) - 1.0)));
            t[c] = std::tan (sd::kPi * hz / fs);
        }
        auto part = [] (double x) { return x / (1.0 + x); };
        const double back = 0.93 * juce::jlimit (-1.0, 1.0, (double) s.unit (target::phaserFeedback));
        const Double2 k = sd::pair (1.0 / kCell);
        auto set = [&] (Moving& m, Double2 value) { m.now = jump ? value : m.to; m.to = value; m.step = (m.to - m.now) * k; };
        static constexpr double unlike[2][kinds] = { { 0.827, 1.039, 0.914, 1.126 }, { 1.123, 0.929, 1.215, 0.888 } };
        for (size_t e = 0; e < kinds; ++e) set (corner[e], sd::pair (part (unlike[0][e] * t[0]), part (unlike[1][e] * t[1])));
        set (lower, sd::pair (part (0.22 * t[0]), part (0.22 * t[1])));
        set (upper, sd::pair (part (4.5 * t[0]), part (4.5 * t[1])));
        set (feedback, sd::pair (back));
        // as loud with feedback as without, by the feedback there has been
        firm = jump ? 1.0 : firm + settle * (1.0 - 0.5 * (sd::first (lost) + sd::second (lost)) / kCell - firm);
        lost = sd::pair (0.0);
        const double real = back * firm;
        set (size, sd::pair (1.03 * std::sqrt (1.0 - (back < 0.0 ? 0.83 : 0.74) * real * real)));
        mix.aim (s.unit (target::phaserMix), jump);
    }
    void run (float* l, float* r, int at, int n) noexcept override
    {
        const Double2 one = sd::pair (1.0), two = sd::pair (2.0), room = sd::pair (1.0 / (kRoom * kRoom));
        std::array<Double2, stages> s = state;
        std::array<Moving, kinds> g = corner;
        Double2 low = loopLow, high = loopHigh, total = lost;
        Double2 y[kCell];
        for (int i = 0; i < n; ++i)
        {
            Double2 a[kinds], b[kinds];
            for (size_t e = 0; e < kinds; ++e) { g[e].now += g[e].step; a[e] = two * g[e].now - one; b[e] = two * (one - g[e].now); }
            lower.now += lower.step; upper.now += upper.step; feedback.now += feedback.step; size.now += size.step;
            const Double2 x = sd::pair ((double) l[i], (double) r[i]);
            // each stage is y = a x + b s: the chain a straight line p x + q
            Double2 q = b[0] * s[0];
            for (size_t k = 1; k < stages; ++k) q = a[k % kinds] * q + b[k % kinds] * s[k];
            const Double2 half = (a[0] * a[1]) * (a[2] * a[3]), p = half * half;
            // what goes round: high-passed, then low-passed, a line in the output, too: u y + v
            const Double2 lo = lower.now, up = upper.now;
            const Double2 u = up * (one - lo), v = (one - up) * high - u * low;
            // solved as if the loop did not bend, then what goes round is bent: never more feedback than was asked for, whatever moves
            const Double2 k = feedback.now, going = u * ((p * (x + k * v) + q) / (one - p * k * u)) + v;
            const Double2 z = going * going * room, share = (sd::pair (27.0) + z) / (sd::pair (27.0) + sd::pair (9.0) * z);
            total += one - share;
            Double2 out = x + k * (share * going);
            for (size_t e = 0; e < stages; ++e)
            {
                const Double2 next = a[e % kinds] * out + b[e % kinds] * s[e];
                s[e] = s[e] + two * g[e % kinds].now * (out - s[e]);
                out = next;
            }
            const Double2 passed = (one - lo) * (out - low);
            low = low + two * lo * (out - low);
            high = high + two * up * (passed - high);
            y[i] = size.now * out;
        }
        state = s;
        corner = g;
        loopLow = low;
        loopHigh = high;
        lost = total;
        Section::run (soft, y, n);
        for (int i = 0; i < n; ++i)
        {
            const float dry = mix.dry.at (at + i), wet = mix.wet.at (at + i);
            l[i] = dry * l[i] + wet * (float) sd::first (y[i]);
            r[i] = dry * r[i] + wet * (float) sd::second (y[i]);
        }
    }
    int memory() const noexcept override { return (int) (0.2 * fs); }

private:
    struct Moving { Double2 now = sd::pair (0.0), to = sd::pair (0.0), step = sd::pair (0.0); };
    double fs = 48000.0, idle = 0.001, phase = 0.0;
    std::array<Double2, stages> state {};
    Double2 loopLow = sd::pair (0.0), loopHigh = sd::pair (0.0);
    double firm = 1.0, settle = 0.1;                            // how much of the feedback is left when it gives way
    Double2 lost = sd::pair (0.0);
    std::array<Moving, kinds> corner;
    Moving lower, upper, feedback, size;
    std::array<Section, 1> soft;
    Drift drift[3] { { 71 }, { 83 }, { 97 } };
    Mix mix;
};
}

std::unique_ptr<Unit> makeChorus() { return std::make_unique<Chorus>(); }
std::unique_ptr<Unit> makePhaser() { return std::make_unique<Phaser>(); }
}
