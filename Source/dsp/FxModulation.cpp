#include "FxParts.h"

/*  Chorus and phaser. */

namespace stsynth::fx
{
namespace
{
/** A sine and its cosine that go on turning, one step per sample. */
struct Turning
{
    double phase = 0.0, s = 0.0, c = 1.0, stepS = 0.0, stepC = 1.0, inc = 0.0;
    /** Start of a cell. */
    void aim (double hz, double fs) noexcept
    {
        inc = hz / fs;
        place();
        stepS = sd::quickSine (inc);
        stepC = sd::quickSine (inc + 0.25);
    }
    void tick() noexcept
    {
        const double t = s * stepC + c * stepS;
        c = c * stepC - s * stepS;
        s = t;
    }
    void pass (int n) noexcept { phase += inc * n; phase -= std::floor (phase); }
    void place() noexcept { s = sd::quickSine (phase); c = sd::quickSine (phase + 0.25); }
};

//==============================================================================
/** An ensemble: four copies a side, each on its own way round the same two slow circles, so that whatever one of them bends up
    another bends down. They lie unevenly spaced and none is fed back: no comb stands still long enough to ring. The lows stay
    where they are, under everything. */
class Chorus : public Unit
{
    static constexpr int voices = 4;
public:
    void prepare (double r) override
    {
        fs = r;
        Between::get();
        for (auto& l : lines) l.prepare ((int) (0.06 * r));
        split = (float) (1.0 - std::exp (-sd::kTwoPi * 110.0 / r));
        reset();
    }
    void reset() noexcept override { for (auto& l : lines) l.clear(); low[0] = low[1] = lower[0] = lower[1] = 0.0f; slow.phase = 0.0; slower.phase = 0.37; }
    void aim (const Scene& s, bool jump) noexcept override
    {
        const double rate = juce::jlimit (0.01, 20.0, (double) s[target::chorusRate]);
        slow.aim (rate, fs);
        slower.aim (rate * 0.618 + 0.05, fs);
        const float ms = juce::jlimit (1.0f, 30.0f, s[target::chorusDelay]);
        // how far the copies travel: the detuning stays musical (35 cents at most) however fast they turn
        const float travel = juce::jlimit (0.0f, 1.0f, s.unit (target::chorusDepth)) * std::min ({ 6.5f, (float) (20.0 / (sd::kTwoPi * rate)), 0.62f * ms });
        middle.aim ((float) (ms * 0.001 * fs), jump);
        swing.aim ((float) (travel * 0.001 * fs), jump);
        together.aim (0.5f * (1.0f - 0.45f * std::exp ((1.0f - ms) / 2.5f)), jump);            // copies close together add up in step
        mix.aim (s.unit (target::chorusMix), jump);
    }
    void run (float* l, float* r, int at, int n) noexcept override
    {
        float* const x[2] = { l, r };
        float high[2][kCell];
        const std::int64_t start = lines[0].getWritten();
        for (int c = 0; c < 2; ++c)
        {
            // once for what gives way to the copies, twice for the copies: down there they would all add up in step
            float s = low[c], s2 = lower[c], higher[kCell];
            for (int i = 0; i < n; ++i) { s += (x[c][i] - s) * split; high[c][i] = x[c][i] - s; }
            for (int i = 0; i < n; ++i) { s2 += (high[c][i] - s2) * split; higher[i] = high[c][i] - s2; }
            low[c] = s;
            lower[c] = s2;
            lines[(size_t) c].write (higher, n);
        }

        // places of the copies around the middle, and where on the two circles each of them is
        static constexpr double place[2][voices] = { { 0.71, 0.97, 1.18, 1.43 }, { 0.78, 0.90, 1.27, 1.36 } };
        static constexpr double cosA[2][voices] = { { 1.0, 0.0, -1.0, 0.0 }, { 0.70710678, -0.70710678, -0.70710678, 0.70710678 } };
        static constexpr double sinA[2][voices] = { { 0.0, 1.0, 0.0, -1.0 }, { 0.70710678, 0.70710678, -0.70710678, -0.70710678 } };
        static constexpr double cosB[2][voices] = { { 0.92387953, -0.92387953, 0.38268343, -0.38268343 }, { -0.38268343, 0.38268343, 0.92387953, -0.92387953 } };
        static constexpr double sinB[2][voices] = { { 0.38268343, -0.38268343, -0.92387953, 0.92387953 }, { 0.92387953, -0.92387953, 0.38268343, -0.38268343 } };
        const auto& between = Between::get();
        for (int i = 0; i < n; ++i)
        {
            slow.tick();
            slower.tick();
            const double centre = middle.at (at + i), a = 0.76 * swing.at (at + i), b = 0.24 * swing.at (at + i);
            const double as = a * slow.s, ac = a * slow.c, bs = b * slower.s, bc = b * slower.c;
            const float dry = mix.dry.at (at + i), wet = mix.wet.at (at + i) * together.at (at + i);
            for (size_t c = 0; c < 2; ++c)
            {
                sd::Float4 one = sd::four (0.0f), two = one;
                for (size_t v = 0; v < voices; ++v)
                {
                    const double delay = std::max (6.0, centre * place[c][v] + as * cosA[c][v] + ac * sinA[c][v] + bs * cosB[c][v] + bc * sinB[c][v]);
                    const double p = (double) (start + i) - delay;
                    const auto whole = (std::int64_t) std::floor (p);
                    // the last copy listens to the other side
                    const float* found = lines[v == 3 ? 1 - c : c].around (whole);
                    if (found == nullptr) continue;
                    sd::Float4 w1, w2;
                    between.weights ((float) (p - (double) whole), w1, w2);
                    one = one + w1 * sd::load4 (found);
                    two = two + w2 * sd::load4 (found + 4);
                }
                x[c][i] += (dry - 1.0f) * high[c][i] + wet * sd::sum (one + two);
            }
        }
        slow.pass (n);
        slower.pass (n);
    }
    void skip (int n) noexcept override
    {
        for (auto* t : { &slow, &slower }) { t->pass (n); t->place(); }
    }
    int memory() const noexcept override { return (int) (0.06 * fs); }

private:
    double fs = 48000.0;
    std::array<Line, 2> lines;
    Turning slow, slower { 0.37 };
    Ramp middle, swing, together;
    Mix mix;
    float split = 0.01f, low[2] {}, lower[2] {};
};

//==============================================================================
/** Eight all-pass stages with feedback around them, solved for the same moment: the peaks are where they should be up to the top.
    What goes round loses its lowest lows and highest highs, where the stages do nothing and the loop would only boom or hiss. */
class Phaser : public Unit
{
    static constexpr int stages = 8;
public:
    void prepare (double r) override { fs = r; reset(); }
    void reset() noexcept override { for (auto& s : state) s = sd::pair (0.0); loopLow = loopHigh = sd::pair (0.0); turn.phase = 0.0; }
    void aim (const Scene& s, bool jump) noexcept override
    {
        turn.aim (juce::jlimit (0.01, 20.0, (double) s[target::phaserRate]), fs);
        // the ends of the cell: the sweep moves in straight lines between them
        const double end = turn.phase + turn.inc * kCell, octaves = 2.2 * juce::jlimit (0.0, 1.0, (double) s.unit (target::phaserDepth));
        const double centre = juce::jlimit (40.0, 12000.0, (double) s[target::phaserCentre]);
        double g[2], gl[2], gh[2];
        for (int c = 0; c < 2; ++c)
        {
            const double hz = juce::jlimit (24.0, std::min (18000.0, 0.42 * fs), centre * sd::quickExp2 (octaves * sd::quickSine (end + 0.25 * c)));
            auto part = [this] (double f) { const double t = std::tan (sd::kPi * std::min (f, 0.45 * fs) / fs); return t / (1.0 + t); };
            g[c] = part (hz);
            gl[c] = part (0.22 * hz);
            gh[c] = part (5.0 * hz);
        }
        const double back = 0.93 * juce::jlimit (-1.0, 1.0, (double) s.unit (target::phaserFeedback));
        const Double2 k = sd::pair (1.0 / kCell);
        auto set = [&] (Double2& from, Double2& to, Double2& step, Double2 value) { from = jump ? value : to; to = value; step = (to - from) * k; };
        set (corner, cornerTo, cornerStep, sd::pair (g[0], g[1]));
        set (lower, lowerTo, lowerStep, sd::pair (gl[0], gl[1]));
        set (upper, upperTo, upperStep, sd::pair (gh[0], gh[1]));
        set (feedback, feedbackTo, feedbackStep, sd::pair (back));
        set (size, sizeTo, sizeStep, sd::pair (std::sqrt (1.0 - (back < 0.0 ? 0.87 : 0.8) * back * back)));      // as loud with feedback as without
        mix.aim (s.unit (target::phaserMix), jump);
    }
    void run (float* l, float* r, int at, int n) noexcept override
    {
        const Double2 one = sd::pair (1.0), two = sd::pair (2.0);
        std::array<Double2, stages> s = state;
        Double2 low = loopLow, high = loopHigh;
        for (int i = 0; i < n; ++i)
        {
            corner += cornerStep; lower += lowerStep; upper += upperStep; feedback += feedbackStep; size += sizeStep;
            const Double2 x = sd::pair ((double) l[i], (double) r[i]);
            // each stage is y = a x + b s: the chain a straight line p x + q
            const Double2 a = two * corner - one, b = two * (one - corner);
            Double2 q = b * s[0];
            for (size_t k = 1; k < stages; ++k) q = a * q + b * s[k];
            const Double2 a2 = a * a, a4 = a2 * a2, p = a4 * a4;
            // what goes round: high-passed, then low-passed, a line in the output, too: u y + v
            const Double2 u = upper * (one - lower), v = (one - upper) * high - u * low;
            const Double2 y = (p * (x + feedback * v) + q) / (one - p * feedback * u);
            const Double2 round = u * y + v, passed = (one - lower) * (y - low);
            low = low + two * lower * (y - low);
            high = high + two * upper * (passed - high);
            Double2 in = x + feedback * round;
            for (auto& e : s)
            {
                const Double2 out = a * in + b * e;
                e = e + two * corner * (in - e);
                in = out;
            }
            const Double2 out = sd::pair ((double) mix.dry.at (at + i)) * x + sd::pair ((double) mix.wet.at (at + i)) * size * y;
            l[i] = (float) sd::first (out);
            r[i] = (float) sd::second (out);
        }
        state = s;
        loopLow = low;
        loopHigh = high;
        turn.pass (n);
    }
    void skip (int n) noexcept override { turn.pass (n); }
    int memory() const noexcept override { return (int) (0.2 * fs); }

private:
    double fs = 48000.0;
    std::array<Double2, stages> state {};
    Double2 loopLow = sd::pair (0.0), loopHigh = sd::pair (0.0);
    Double2 corner, cornerTo, cornerStep, lower, lowerTo, lowerStep, upper, upperTo, upperStep, feedback, feedbackTo, feedbackStep, size, sizeTo, sizeStep;
    Turning turn;
    Mix mix;
};
}

std::unique_ptr<Unit> makeChorus() { return std::make_unique<Chorus>(); }
std::unique_ptr<Unit> makePhaser() { return std::make_unique<Phaser>(); }
}
