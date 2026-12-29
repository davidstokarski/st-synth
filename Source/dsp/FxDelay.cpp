#include "FxParts.h"

/*  Delay. */

namespace stsynth::fx
{
double delaySeconds (bool sync, double beats, double bpm, double ms) noexcept
{
    return juce::jlimit (0.001, kMaxDelay, sync ? beats * 60.0 / (bpm >= 5.0 && bpm <= 2000.0 ? bpm : 120.0) : 0.001 * ms);
}

namespace
{
/** Both channels of a very long delay line, in reels of 8192 samples. A reel that the reading head has left is written again before one
    that never was, so a delay moves about in as much memory as its time needs. All of it is reserved in prepare(), but the system only
    hands out pages that are touched: those for the first four seconds there, any others one by one when a longer time gets to them. */
class Tape
{
public:
    void prepare (int longest, int usual)
    {
        const int reels = longest / kReel + 3;
        data.calloc ((size_t) reels * kPair);
        std::fill (data.get(), data.get() + (size_t) std::min (reels, usual / kReel + 3) * kPair, 0.0f);
        spare.resize ((size_t) reels);
        for (int k = 0; k < reels; ++k) spare[(size_t) k] = reels - 1 - k;
        on.assign ((size_t) juce::nextPowerOfTwo (reels), 0);
        numSpare = reels;
        oldest = 0;
        newest = -1;
        clear();
    }
    /** What was written before counts as silence from now on. */
    void clear() noexcept
    {
        while (oldest <= newest) giveBack();
        oldest = 0;
        newest = -1;
        turnTo (0);
        for (float* x : { now, now + kRoom }) std::fill (x, x + Between::taps, 0.0f);
        written = Between::taps;
    }
    void write (const float* l, const float* r, int n) noexcept
    {
        for (int i = 0; i < n; ++i, ++written)
        {
            const int k = (int) (written % kReel);
            if (k == 0) turnTo (written / kReel);
            now[k] = l[i];
            now[kRoom + k] = r[i];
            if (k < Between::taps && newest > 0) { before[kReel + k] = l[i]; before[kRoom + kReel + k] = r[i]; }     // so that reading needs no seam
        }
    }
    /** Nothing before `position` will be asked for again. */
    void forget (std::int64_t position) noexcept { while (oldest < newest && (oldest + 1) * kReel + Between::taps <= position) giveBack(); }
    /** Eight samples of the left channel around the one at `position` (counted like getWritten()), those of the right one kRoom behind them;
        null where there is nothing (any more). */
    const float* around (std::int64_t position) const noexcept
    {
        const auto p = position - Between::before;
        return p < oldest * kReel ? nullptr : reel (p / kReel) + p % kReel;
    }
    /** False where there was something once that is gone: what comes after it begins in the middle. */
    bool holds (std::int64_t position) const noexcept { return oldest == 0 || position - Between::before >= oldest * kReel; }
    std::int64_t getWritten() const noexcept { return written; }

    static constexpr int kReel = 8192, kRoom = kReel + Between::taps;
private:
    static constexpr size_t kPair = 2 * (size_t) kRoom;
    float* reel (std::int64_t number) const noexcept { return data.get() + (size_t) on[(size_t) number & (on.size() - 1)] * kPair; }
    void giveBack() noexcept { spare[(size_t) numSpare++] = on[(size_t) oldest++ & (on.size() - 1)]; }
    void turnTo (std::int64_t number) noexcept
    {
        if (numSpare == 0) giveBack();
        before = now;
        newest = number;
        on[(size_t) number & (on.size() - 1)] = spare[(size_t) --numSpare];
        now = reel (number);
    }
    juce::HeapBlock<float, true> data;
    std::vector<int> spare, on;                                 // reels to write on, the last one next; the reel each part of the tape is on
    int numSpare = 0;
    std::int64_t written = 0, oldest = 0, newest = -1;          // samples; parts of the tape that are kept
    float *now = nullptr, *before = nullptr;
};

/** How loud a cell was, followed up and down. */
struct Follow
{
    float level = 0.0f, up = 0.1f, down = 0.01f, sum = 0.0f;
    void prepare (double fs, double upSeconds, double downSeconds)
    {
        up = (float) (1.0 - std::exp (-kCell / (upSeconds * fs)));
        down = (float) (1.0 - std::exp (-kCell / (downSeconds * fs)));
        reset();
    }
    void reset() noexcept { level = sum = 0.0f; }
    void add (const float* l, const float* r, int n) noexcept { for (int i = 0; i < n; ++i) sum += l[i] * l[i] + r[i] * r[i]; }
    /** End of a cell. */
    float step() noexcept
    {
        const float now = std::sqrt (sum / (float) (2 * kCell));
        sum = 0.0f;
        return level += (now - level) * (now > level ? up : down);
    }
};

/** Gives way softly, never beyond `limit`. Worked out from the area under the curve between one sample and the next, so that little of
    what it adds folds back; what comes out is half a sample late. */
struct Yield
{
    float before = 0.0f;
    void run (float* x, int n, float limit) noexcept
    {
        float a[kCell + 1], root[kCell + 1];
        const float k = 1.0f / (limit * limit);
        a[0] = before;
        std::copy (x, x + n, a + 1);
        for (int i = 0; i <= n; ++i) root[i] = std::sqrt (1.0f + k * a[i] * a[i]);
        for (int i = 0; i < n; ++i) x[i] = (a[i + 1] + a[i]) / (root[i + 1] + root[i]);
        before = a[n];
    }
};

/** Where a reading head is off its place on either side, in samples: at the start and at the end of a cell. */
struct Off
{
    double from[2] {}, to[2] {};
    void aim (double l, double r, bool jump) noexcept
    {
        from[0] = jump ? l : to[0];
        from[1] = jump ? r : to[1];
        to[0] = l;
        to[1] = r;
    }
};

/** What keeps a machine from running evenly: a few turns, none of them twice the same. Each comes back to where it began, so on average
    the time is right. */
class Unsteady
{
public:
    enum { wow, sway, flutter, lean, tremble, count };
    void reset() noexcept
    {
        rng.setSeed (77);
        for (size_t k = 0; k < count; ++k) turns[k] = { 0.19 * (double) k, hertz[k], hertz[k], 1.0, 1.0 };
    }
    /** One cell on. */
    void step (double seconds) noexcept
    {
        const double ease = std::min (1.0, seconds / 0.35);
        for (size_t k = 0; k < count; ++k)
        {
            auto& t = turns[k];
            t.rate += (t.nextRate - t.rate) * ease;
            t.size += (t.nextSize - t.size) * ease;
            t.at += t.rate * seconds;
            if (t.at >= 1.0)
            {
                t.at -= std::floor (t.at);
                t.nextRate = hertz[k] * (0.65 + 0.7 * rng.nextDouble());
                t.nextSize = 0.45 + 0.55 * rng.nextDouble();
            }
            value[k] = t.size * sd::quickSine (t.at);
        }
    }
    double operator[] (size_t k) const noexcept { return value[k]; }     // -1 .. 1
private:
    static constexpr double hertz[count] { 0.53, 1.31, 6.7, 0.37, 2.3 };
    struct Turn { double at = 0.0, rate = 1.0, nextRate = 1.0, size = 1.0, nextSize = 1.0; };
    std::array<Turn, count> turns;
    std::array<double, count> value {};
    juce::Random rng;
};

//==============================================================================
/** Once over the tape. The gap of the head takes the highs, more of them where the tape is slow (a long time); what is left is written
    with its highs lifted, so that they give way first, and set back afterwards. Loud passages are held together. */
class TapePass
{
public:
    void prepare (double r)
    {
        fs = r;
        const double t = std::tan (sd::kPi * 2600.0 / r), k = 1.1;                          // lifted by 6.4 dB from 2.6 kHz on
        const double b0 = (1.0 + k + t) / (1.0 + t), b1 = (t - 1.0 - k) / (1.0 + t), a1 = (t - 1.0) / (1.0 + t);
        lift[0] = sd::pair (b0);         lift[1] = sd::pair (b1);         lift[2] = sd::pair (a1);
        lower[0] = sd::pair (1.0 / b0);  lower[1] = sd::pair (a1 / b0);   lower[2] = sd::pair (b1 / b0);
        follow.prepare (r, 0.006, 0.16);
        reset();
        bump[0].aim (Section::Set::both (sd::BiquadCoeffs::design (sd::BiquadType::peak, r, 105.0, 0.75, 1.8)), true);
        bump[0].hold();
    }
    void reset() noexcept
    {
        gap[0].reset();
        bump[0].reset();
        lifted = lowered = sd::pair (0.0);
        yields[0].before = yields[1].before = 0.0f;
        follow.reset();
        hold.aim (1.0f, true);
        given = -1.0;
    }
    void aim (double seconds, float tone, bool jump) noexcept
    {
        const double hz = std::min (0.45 * fs, juce::jlimit (5000.0, 9500.0, 6200.0 * std::pow (seconds, -0.13)) * std::exp2 (0.8 * std::max (0.0f, tone)));
        if (given < 0.0 || std::abs (hz - given) > 0.5)
        {
            gap[0].aim (Section::Set::both (sd::BiquadCoeffs::design (sd::BiquadType::lowPass, fs, hz, 0.6)), jump || given < 0.0);
            given = hz;
            takes = 0.5 + fs / (sd::kTwoPi * hz * 0.6);
        }
        else gap[0].hold();
        const float loud = follow.step() / 0.3f;
        hold.aim (1.0f / std::sqrt (std::sqrt (1.0f + loud * loud)), jump);
    }
    /** In place what goes round again, and in `heard` what the loudspeaker gets of it. */
    void run (float (&x)[2][kCell], float (&heard)[2][kCell], int at, int n) noexcept
    {
        Double2 y[kCell];
        toPairs (x[0], x[1], y, n);
        Section::run (gap, y, n);
        turn (y, n, lift, lifted);
        for (int i = 0; i < n; ++i) y[i] = y[i] * sd::pair ((double) hold.at (at + i));
        fromPairs (y, x[0], x[1], n);
        follow.add (x[0], x[1], n);
        for (int c = 0; c < 2; ++c) yields[c].run (x[c], n, 0.9f);
        toPairs (x[0], x[1], y, n);
        turn (y, n, lower, lowered);
        fromPairs (y, x[0], x[1], n);
        Section::run (bump, y, n);
        fromPairs (y, heard[0], heard[1], n);
    }
    double takes = 1.0;                                         // samples
private:
    static void turn (Double2* x, int n, const Double2 (&c)[3], Double2& state) noexcept
    {
        Double2 z = state;
        for (int i = 0; i < n; ++i)
        {
            const Double2 y = c[0] * x[i] + z;
            z = c[1] * x[i] - c[2] * y;
            x[i] = y;
        }
        state = z;
    }
    double fs = 48000.0, given = -1.0;
    std::array<Section, 1> gap, bump;
    Double2 lift[3], lower[3], lifted, lowered;
    Yield yields[2];
    Follow follow;
    Ramp hold;
};

/** Once through a chain of buckets. The longer the time, the slower its clock and the less of the highs fits under it. The sound is
    evened out on the way in and given its loudness back on the way out, neither at once: attacks lose their edge, and what a full
    bucket spills stays under the steep filter behind it. */
class BucketPass
{
public:
    void prepare (double r)
    {
        fs = r;
        before.prepare (r, 0.003, 0.09);
        after.prepare (r, 0.006, 0.09);
        reset();
    }
    void reset() noexcept
    {
        in[0].reset();
        for (auto& s : out) s.reset();
        yields[0].before = yields[1].before = kLean;
        before.reset();
        after.reset();
        squeeze.aim (1.0f, true);
        open.aim (0.0f, true);
        given = -1.0;
    }
    void aim (double seconds, float tone, bool jump) noexcept
    {
        const double hz = std::min (0.4 * fs, juce::jlimit (2400.0, 8000.0, 3500.0 * std::pow (seconds, -0.33)) * std::exp2 (0.8 * std::max (0.0f, tone)));
        if (given < 0.0 || std::abs (hz - given) > 0.5)
        {
            const bool first = jump || given < 0.0;
            in[0].aim (design (std::min (0.45 * fs, 1.35 * hz), 0.6), first);
            out[0].aim (design (hz, 0.52), first);
            out[1].aim (design (hz, 1.05), first);
            given = hz;
            takes = 0.5 + fs / (sd::kTwoPi * hz) * (1.0 / (1.35 * 0.6) + 1.0 / 0.52 + 1.0 / 1.05);
        }
        else { in[0].hold(); out[0].hold(); out[1].hold(); }
        // three to two on the way in, two to three on the way out; below -40 dB nothing is evened out any more
        squeeze.aim (std::cbrt (kEven / (before.step() + kSoft)), jump);
        open.aim (1.05f * std::sqrt (after.step() / kEven + 0.6f * std::cbrt (kSoft * kSoft / (kEven * kEven))), jump);
    }
    void run (float (&x)[2][kCell], int at, int n) noexcept
    {
        Double2 y[kCell];
        toPairs (x[0], x[1], y, n);
        Section::run (in, y, n);
        fromPairs (y, x[0], x[1], n);
        before.add (x[0], x[1], n);
        for (int c = 0; c < 2; ++c)
        {
            for (int i = 0; i < n; ++i) x[c][i] = x[c][i] * squeeze.at (at + i) + kLean;
            yields[c].run (x[c], n, 0.8f);
        }
        toPairs (x[0], x[1], y, n);
        const Double2 rest = sd::pair ((double) kLean / std::sqrt (1.0 + (double) (kLean * kLean) / 0.64));
        for (int i = 0; i < n; ++i) y[i] = y[i] - rest;         // in front of the filters: they would begin with a step
        Section::run (out, y, n);
        fromPairs (y, x[0], x[1], n);
        after.add (x[0], x[1], n);
        for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i) x[c][i] *= open.at (at + i);
    }
    double takes = 1.0;                                         // samples
private:
    static constexpr float kEven = 0.2f, kSoft = 0.01f, kLean = 0.08f;      // the loudness that stays as it is; how lopsided the buckets are
    Section::Set design (double hz, double q) const noexcept { return Section::Set::both (sd::BiquadCoeffs::design (sd::BiquadType::lowPass, fs, hz, q)); }
    double fs = 48000.0, given = -1.0;
    std::array<Section, 1> in;
    std::array<Section, 2> out;
    Yield yields[2];
    Follow before, after;
    Ramp squeeze, open;
};

/** All-pass stages in a row, each as long as its share of the time and slowly on the move: what goes through comes out as loud, in more
    and more pieces. With `apart` at 0 both sides are cut up alike. */
template <int stages>
class Smear
{
public:
    using Shares = std::array<std::array<double, stages>, 2>;   // ms at a span of 1
    void prepare (double r, const Shares& s, double longestSpan, float strength, double travelMs)
    {
        fs = r;
        shares = s;
        g = strength;
        travel = 0.001 * travelMs * r;
        double most = 0.0;
        for (auto& side : s) for (double x : side) most = std::max (most, x);
        for (auto& side : lines) for (auto& l : side) l.prepare ((int) ((most * longestSpan + 2.0) * 0.001 * r) + 2 * kCell);
        reset();
    }
    void reset() noexcept
    {
        for (auto& side : lines) for (auto& l : side) l.clear();
        speed = {};
        turn = 0.0;
        fresh = true;
    }
    void aim (double span, double apart, bool jump) noexcept
    {
        jump = jump || fresh;
        fresh = false;
        const double most = 0.12 * kCell, sway = travel * std::min (1.0, span);
        for (size_t c = 0; c < 2; ++c)
        {
            takes[c] = 0.0;
            for (size_t k = 0; k < stages; ++k)
            {
                const double goal = std::max ((double) (kCell + 10 + 11 * k), 0.001 * fs * span * (shares[0][k] + (c == 1 ? apart * (shares[1][k] - shares[0][k]) : 0.0)));
                auto& v = speed[c][k];
                if (jump || std::abs (goal - length[c][k]) + std::abs (v) < 1.0e-3) { length[c][k] = goal; v = 0.0; }
                else length[c][k] += v += (juce::jlimit (-most, most, 0.03 * (goal - length[c][k])) - v) * 0.1;
                takes[c] += length[c][k];
                const double now = turn * (1.0 + 0.23 * (double) k) + 0.31 * (double) k + (c == 1 ? 0.27 * apart : 0.0);
                const double place = std::max ((double) (kCell + 6), length[c][k] + sway * sd::quickSine (now));
                from[c][k] = jump ? place : to[c][k];
                to[c][k] = place;
            }
        }
        turn += 0.29 * kCell / fs;
        if (turn > 100.0) turn -= 100.0;                        // (100 times any of the rates is a whole number of turns)
    }
    void run (float (&x)[2][kCell], int at, int n) noexcept
    {
        const auto& between = Between::get();
        for (size_t c = 0; c < 2; ++c)
            for (size_t k = 0; k < stages; ++k)
            {
                auto& line = lines[c][k];
                const double start = (double) line.getWritten(), step = (to[c][k] - from[c][k]) / kCell;
                float in[kCell];
                for (int i = 0; i < n; ++i)
                {
                    const double p = start + i - (from[c][k] + step * (at + i + 1));
                    const auto whole = (std::int64_t) std::floor (p);
                    const float* const a = line.around (whole);
                    float then = 0.0f;
                    if (a != nullptr)
                    {
                        sd::Float4 w1, w2;
                        between.weights ((float) (p - (double) whole), w1, w2);
                        then = sd::sum (w1 * sd::load4 (a) + w2 * sd::load4 (a + 4));
                    }
                    in[i] = x[c][i] + g * then;
                    x[c][i] = then - g * in[i];
                }
                line.write (in, n);
            }
    }
    double takes[2] {};                                         // samples until most of it has come out
private:
    double fs = 48000.0, turn = 0.0, travel = 20.0;
    float g = 0.5f;
    bool fresh = true;
    Shares shares {}, length {}, speed {}, from {}, to {};
    std::array<std::array<Line, stages>, 2> lines;
};

/** The loop, and what is on its way round. What moves when the time changes is the reading head, at no more than twice and no less than a
    quarter of the speed; where it would be on its way for seconds it is lifted off and put down again. The kinds of delay differ in what
    a pass does to the sound and in how evenly the head runs; they share the tape, so the echoes outlive a change from one to another.
    `width` moves the input to the left, and what comes back to the other side each time, a little wider; the bass keeps to the middle. */
class Delay : public Unit
{
public:
    void prepare (double r) override
    {
        fs = r;
        Between::get();
        ahead = juce::jlimit (1, kAhead, juce::roundToInt (r / 48000.0));
        spareTime = 0.0015 * r + 2 * kCell;
        tape.prepare ((int) (kMaxDelay * r + 2.0 * spareTime) + 4 * kCell, (int) (4.0 * r));
        ease = 1.0 - std::exp (-kCell / (0.009 * r));
        tapePass.prepare (r);
        bucketPass.prepare (r);
        early.prepare (r, { { { 5.3, 8.9 }, { 7.9, 5.9 } } }, kLongestSpan, 0.42f, 0.2);
        later.prepare (r, { { { 10.9, 16.3, 23.9, 33.1 }, { 13.1, 14.9, 28.3, 26.9 } } }, kLongestSpan, 0.52f, 0.45);
        const auto c = sd::BiquadCoeffs::design (sd::BiquadType::highPass, r, 150.0, 0.70710678);
        for (auto& h : highs) { h.aim (Section::Set::both (c), true); h.hold(); }
        playing.prepare (r, 0.004, 0.06);
        reset();
    }
    void reset() noexcept override { sleep(); unsteady.reset(); }
    /** With nothing of it in the mix the tape is still full of echoes. The machine stays where it is in its turns. */
    void sleep() noexcept override
    {
        tape.clear();
        tapePass.reset();
        bucketPass.reset();
        early.reset();
        later.reset();
        for (auto& e : ended) e[0].reset();
        for (auto& t : tones) t = {};
        for (auto& h : highs) h.reset();
        turned = 0.0;
        playing.reset();
        usual = 0.0f;
        stepsBack = 0.0f;
        since = 0;
        speed = nextSpeed = 0.0;
        distance = goal;
        lastTop = -1.0;
    }
    void aim (const Scene& s, bool jump) noexcept override
    {
        goal = std::max ((double) kNearest, delaySeconds (s.delaySync, s.delayBeats, s.bpm, (double) s.goal[(size_t) target::delayTime]) * fs);
        distance += (speed + nextSpeed) * 0.5 * travelled;
        travelled = 0;
        speed = nextSpeed;
        const double farthest = 2.1 * fs;                       // more than the time knob can move
        if (std::abs (goal - distance) > farthest && contact.to <= 0.0f) distance = goal;
        const double left = goal - distance;
        const bool lifts = std::abs (left) > farthest || ! tape.holds (tape.getWritten() - (std::int64_t) (distance + spareTime) - 1);
        contact.aim (jump ? 1.0f : juce::jlimit (0.0f, 1.0f, contact.to + (lifts ? -1.0f : 1.0f) * (float) (kCell / (0.005 * fs))), jump);
        if (jump || (std::abs (left) < 2.0e-3 && std::abs (speed) < 1.0e-4)) { distance = goal; speed = nextSpeed = 0.0; }
        else nextSpeed = speed + ((lifts ? 0.0 : juce::jlimit (-1.0, 0.75, left / (0.035 * fs))) - speed) * ease;
        tape.forget (tape.getWritten() - (std::int64_t) (distance + spareTime) - 2 * kCell);

        const float tone = juce::jlimit (-1.0f, 1.0f, s.unit (target::delayTone)), wide = juce::jlimit (0.0f, 1.0f, s.unit (target::delayWidth));
        aimType (s.delayType, jump);
        unsteady.step (kCell / fs);
        aimPass (type, tone, (double) wide, jump);
        if (blend.from < 1.0f) aimPass (former, tone, (double) wide, jump);

        // the lowest lows go with every round, on some machines more of them
        const float wanted = std::array { 32.0f, 45.0f, 10.0f, 50.0f }[(size_t) type], way = wanted - floorHz;
        floorHz = jump || std::abs (way) < 0.05f ? wanted : floorHz + way * (float) std::min (1.0, kCell / (0.03 * fs));
        auto share = [this] (float hz) { return (float) (1.0 - std::exp (-sd::kTwoPi * hz / fs)); };
        if (jump || ! juce::exactlyEqual (tone, lastTone) || ! juce::exactlyEqual (floorHz, lastFloor))
        {
            // dark: the highs go, down to 700 Hz; bright: the lows go, up to 1.8 kHz
            topShare.aim (tone < 0.0f ? 1.0f + std::min (1.0f, -20.0f * tone) * (share (26000.0f * std::exp2 (5.2f * tone)) - 1.0f) : 1.0f, jump);
            bottomShare.aim (share (std::max (floorHz, tone > 0.0f ? 10.0f * std::exp2 (7.5f * tone) : 0.0f)), jump);
        }
        else { topShare.aim (topShare.to, true); bottomShare.aim (bottomShare.to, true); }
        lastTone = tone;
        lastFloor = floorHz;

        const float round = juce::jlimit (0.0f, 1.0f, s.unit (target::delayFeedback));
        // the last of the way up machines begin to sing by themselves, as loud as they get through their own passes
        const float sings = std::max (0.0f, round - 0.97f) / 0.03f;
        song.aim (0.05f * sings * sings, jump);
        feedback.aim (round, jump);
        width.aim (wide, jump);
        // wider with every pass: the middle fades a little sooner than the sides, so that nothing lasts longer than the feedback says. Less of
        // it where the echoes go all the way from side to side already, none in a loop that shall not end; where it sings, the middle has
        // the last word
        const float room = std::min (1.0f, 1.6f * wide) * (1.0f - 0.55f * wide * wide) * std::min (1.0f, 4.0f * (1.0f - round));
        centre.aim (1.0f - 0.12f * room, jump);
        sides.aim (1.0f - 0.01f * sings * wide, jump);
        apart.aim (std::min (1.0f, 5.0f * wide), jump);
        const double t = std::tan (sd::kPi * std::min (0.45, 16000.0 * std::exp2 (-9.0 * std::min (1.0, wide / 0.6)) / fs));
        across.aim ((float) ((t - 1.0) / (t + 1.0)), jump);
        mix.aim (s.unit (target::delayMix), jump);

        // the echoes step back while there is something in front of them, measured by what was usual lately
        since = playing.sum > 2.0f * kCell * kQuiet * kQuiet ? 0 : std::min (since + kCell, 1 << 30);
        const float now = playing.step();
        usual = jump ? 0.0f : std::max (now, usual * (float) std::exp (-kCell / (4.0 * fs)));
        const float in = juce::jlimit (0.0f, 1.0f, (now / std::max (usual, 0.02f) - 0.08f) / 0.4f), back = in * in * (3.0f - 2.0f * in);
        stepsBack = jump ? 0.0f : stepsBack + (back - stepsBack) * (float) (1.0 - std::exp (-kCell / ((back > stepsBack ? 0.008 : 0.22) * fs)));
        duck.aim (sd::quickDbToGain (-14.0f * juce::jlimit (0.0f, 1.0f, s.unit (target::delayDuck)) * stepsBack), jump);
    }
    void run (float* l, float* r, int at, int n) noexcept override
    {
        playing.add (l, r, n);
        float heard[2][kCell], back[2][kCell];                  // what the listener gets, and what goes round again
        pass (type, heard, back, at, n);
        if (blend.from < 1.0f)
        {
            float heard2[2][kCell], back2[2][kCell];
            pass (former, heard2, back2, at, n);
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < n; ++i)
                {
                    const float x = blend.at (at + i);
                    heard[c][i] = heard2[c][i] + x * (heard[c][i] - heard2[c][i]);
                    back[c][i] = back2[c][i] + x * (back[c][i] - back2[c][i]);
                }
        }
        filter (tones[0], heard, at, n);
        filter (tones[1], back, at, n);

        float in[2][kCell];
        for (int i = 0; i < n; ++i)
        {
            const float w = width.at (at + i);
            // the middle goes to the left alone, but as loud as it was on two sides
            in[0][i] = l[i] + w * (0.70710678f * (l[i] + r[i]) - l[i]);
            in[1][i] = r[i] - w * r[i];
        }
        centreLows (highs[0], in, at, n);
        double z = turned;
        for (int i = 0; i < n; ++i)
        {
            const float f = feedback.at (at + i), a = held (back[0][i]), b = held (back[1][i]);
            // from one side to the other, except for the lows, and where the width is small for the mids: nothing gets lost on the way
            const double s = 0.5 * (double) (a - b), k = across.at (at + i), y = k * s + z;
            z = s - k * y;
            const double m = 0.5 * (double) (a + b) * centre.at (at + i), o = (s + apart.at (at + i) * (y - s)) * sides.at (at + i);
            in[0][i] += f * (float) (m + o);
            in[1][i] += f * (float) (m - o);
        }
        turned = z;
        tape.write (in[0], in[1], n);
        for (int i = 0; i < n; ++i)
        {
            const float dry = mix.dry.at (at + i), wet = mix.wet.at (at + i) * duck.at (at + i);
            l[i] = dry * l[i] + wet * heard[0][i];
            r[i] = dry * r[i] + wet * heard[1][i];
        }
        travelled = at + n;
    }
    int memory() const noexcept override
    {
        const bool smears = type == DelayType::cloud || (blend.from < 1.0f && former == DelayType::cloud);
        const int longest = (int) (std::max (distance, goal) + (smears ? 0.6 : 0.05) * fs);
        return since > longest ? longest : std::numeric_limits<int>::max();     // (with nothing of the dry sound in the mix nobody else notices what goes in)
    }

private:
    static constexpr int kAhead = 4, kNearest = kCell + 5 + kAhead;                          // samples
    static constexpr double kLongestSpan = 1.7, kChange = 0.07; // seconds from one type to another
    struct Tone { Double2 top = sd::pair (0.0), bottom = sd::pair (0.0); };

    /** Tape gives way softly: 0.3 dB at half of full level, never above 2. */
    static float held (float x) noexcept { return x / std::sqrt (1.0f + 0.25f * x * x); }

    void aimType (DelayType wanted, bool jump) noexcept
    {
        if (jump)
        {
            if (type != wanted) begin (type = wanted);
            blended = 1.0f;
            blend.aim (1.0f, true);
            return;
        }
        const bool changes = type != wanted && blend.to >= 1.0f;
        if (changes)
        {
            former = type;
            begin (type = wanted);
            // (the stages of the cloud have to fill first)
            blended = wanted == DelayType::cloud ? (float) (-std::min (0.25, distance / fs) / kChange) : 0.0f;
            blend.aim (0.0f, true);
        }
        blended = std::min (1.0f, blended + (float) (kCell / (kChange * fs)));
        const float x = std::max (0.0f, blended);
        blend.aim (x * x * (3.0f - 2.0f * x), false);
    }
    void begin (DelayType t) noexcept
    {
        starts = true;
        if (t == DelayType::tape) tapePass.reset();
        if (t == DelayType::bucket) bucketPass.reset();
        if (t == DelayType::cloud) { early.reset(); later.reset(); for (auto& e : ended) e[0].reset(); highs[1].reset(); highs[2].reset(); lastTop = -1.0; }
    }
    void aimPass (DelayType t, float tone, double wide, bool jump) noexcept
    {
        jump = jump || (t == type && starts);
        if (t == type) starts = false;
        const double seconds = distance / fs, ms = 0.001 * fs;
        // tiny where the time is short, less than 0.7 ms in all where it is long
        const double wow = ms * std::min (0.5, 1.15 * seconds) * (0.62 * unsteady[Unsteady::wow] + 0.38 * unsteady[Unsteady::sway]);
        const double flutter = ms * std::min (0.035, 0.1 * seconds) * unsteady[Unsteady::flutter];
        const double lean = ms * std::min (0.07, 0.25 * seconds) * (0.25 + 0.75 * wide) * (0.75 * unsteady[Unsteady::lean] + 0.25 * unsteady[Unsteady::tremble]);
        auto& o = off[(size_t) t];
        switch (t)
        {
            case DelayType::tape:
                tapePass.aim (seconds, tone, jump);
                o.aim (wow + flutter + lean - tapePass.takes, wow + flutter - lean - tapePass.takes, jump);
                break;
            case DelayType::bucket:
                bucketPass.aim (seconds, tone, jump);
                o.aim (0.5 * wow + lean - bucketPass.takes, 0.5 * wow - lean - bucketPass.takes, jump);
                break;
            case DelayType::cloud:
            {
                const double span = std::min (kLongestSpan, seconds / 0.3), apartNow = std::min (1.0, 1.6 * wide);
                early.aim (span, apartNow, jump);
                later.aim (span, apartNow, jump);
                solid.aim ((float) juce::jlimit (0.0, 1.0, (distance - 0.007 * fs) / (0.006 * fs)), jump);
                const double hz = std::min (0.45 * fs, 7400.0 * std::exp2 (0.8 * std::max (0.0f, tone)));
                if (! juce::exactlyEqual (hz, lastTop))
                {
                    for (auto& e : ended) e[0].aim (Section::Set::both (sd::BiquadCoeffs::design (sd::BiquadType::lowPass, fs, hz, 0.6)), jump || lastTop < 0.0);
                    lastTop = hz;
                }
                else for (auto& e : ended) e[0].hold();
                const double filtered = fs / (sd::kTwoPi * hz * 0.6), sway = 0.6 * wow - filtered;
                o.aim (sway, sway, jump);
                offEarly.aim (sway - early.takes[0], sway - early.takes[1], jump);
                offLater.aim (sway - later.takes[0], sway - later.takes[1], jump);
                break;
            }
            case DelayType::clean: case DelayType::count: o.aim (0.0, 0.0, jump); break;
        }
    }
    void pass (DelayType t, float (&heard)[2][kCell], float (&back)[2][kCell], int at, int n) noexcept
    {
        auto copy = [n] (float (&from)[2][kCell], float (&to)[2][kCell]) { for (int c = 0; c < 2; ++c) std::copy (from[c], from[c] + n, to[c]); };
        const auto& o = off[(size_t) t];
        switch (t)
        {
            case DelayType::tape:
                read (back, at, n, o);
                tapePass.run (back, heard, at, n);
                sing (back, at, n);
                break;
            case DelayType::bucket:
                read (back, at, n, o);
                bucketPass.run (back, at, n);
                copy (back, heard);
                sing (back, at, n, 0.6f);
                break;
            case DelayType::cloud:
            {
                read (heard, at, n, offEarly);
                read (back, at, n, offLater);
                for (auto& x : back) for (int i = 0; i < n; ++i) x[i] = held (x[i]);          // (what goes into the stages is bounded, so what comes out is)
                early.run (heard, at, n);
                later.run (back, at, n);
                if (solid.from < 1.0f || solid.to < 1.0f)
                {
                    // there is no room for the stages in a time as short as this
                    float plain[2][kCell];
                    read (plain, at, n, o);
                    for (auto* x : { &heard, &back })
                        for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i) (*x)[c][i] = plain[c][i] + solid.at (at + i) * ((*x)[c][i] - plain[c][i]);
                }
                soften (ended[0], heard, n);
                soften (ended[1], back, n);
                centreLows (highs[1], heard, at, n);            // cut up differently, even the bass would lie on two sides
                centreLows (highs[2], back, at, n);
                break;
            }
            case DelayType::clean: case DelayType::count:
            {
                // the top alone gives way, the same before and after every sample: nothing moves in time
                float x[2][kCell + 2 * kAhead];
                read (x[0], x[1], at, -ahead, n + 2 * ahead, o);
                for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i) heard[c][i] = x[c][i + ahead] + 0.075f * ((x[c][i] - x[c][i + ahead]) + (x[c][i + 2 * ahead] - x[c][i + ahead]));
                copy (heard, back);
                break;
            }
        }
        // as loud as the clean one, whatever they have lost
        const float loud = std::array { 1.12f, 1.18f, 1.0f, 1.07f, 1.0f }[(size_t) t];
        if (loud > 1.0f) for (auto& x : heard) for (int i = 0; i < n; ++i) x[i] *= loud;
    }
    void sing (float (&x)[2][kCell], int at, int n, float share = 1.0f) const noexcept { for (auto& y : x) for (int i = 0; i < n; ++i) y[i] *= 1.0f + share * song.at (at + i); }
    static void soften (std::array<Section, 1>& s, float (&x)[2][kCell], int n) noexcept
    {
        Double2 y[kCell];
        toPairs (x[0], x[1], y, n);
        Section::run (s, y, n);
        fromPairs (y, x[0], x[1], n);
    }
    void filter (Tone& t, float (&x)[2][kCell], int at, int n) const noexcept
    {
        Double2 a = t.top, b = t.bottom;
        for (int i = 0; i < n; ++i)
        {
            a += (sd::pair ((double) x[0][i], (double) x[1][i]) - a) * sd::pair ((double) topShare.at (at + i));
            b += (a - b) * sd::pair ((double) bottomShare.at (at + i));
            const Double2 y = a - b;
            x[0][i] = (float) sd::first (y);
            x[1][i] = (float) sd::second (y);
        }
        t = { a, b };
    }
    /** The lows of both sides become those of the middle. */
    void centreLows (Section& high, float (&x)[2][kCell], int at, int n) const noexcept
    {
        auto s = high;
        for (int i = 0; i < n; ++i)
        {
            const double m = 0.5 * ((double) x[0][i] + x[1][i]), side = 0.5 * ((double) x[0][i] - x[1][i]);
            const double o = side + apart.at (at + i) * (sd::first (s.tick (sd::pair (side))) - side);
            x[0][i] = (float) (m + o);
            x[1][i] = (float) (m - o);
        }
        high = s;
    }
    /** n samples from the one `first` after the next on, which is number `at` of the cell. */
    void read (float (&x)[2][kCell], int at, int n, const Off& place) const noexcept { read (x[0], x[1], at, 0, n, place); }
    void read (float* l, float* r, int at, int first, int n, const Off& o) const noexcept
    {
        const auto start = tape.getWritten() + first;
        const double v = speed, a = (nextSpeed - speed) * 0.5 / kCell;
        const bool alike = juce::exactlyEqual (o.from[0], o.from[1]) && juce::exactlyEqual (o.to[0], o.to[1]);
        const auto& between = Between::get();
        float* const x[2] = { l, r };
        for (int c = 0; c < (alike ? 1 : 2); ++c)
        {
            const double place = o.from[c], step = (o.to[c] - place) / kCell;
            for (int i = 0; i < n; ++i)
            {
                const double t = (double) (at + first + i + 1);
                const double p = (double) (start + i) - std::max ((double) kNearest, distance + (v + a * t) * t + place + step * t);
                const auto whole = (std::int64_t) std::floor (p);
                const float* const found = tape.around (whole);
                if (found == nullptr) { x[c][i] = 0.0f; if (alike) r[i] = 0.0f; continue; }
                sd::Float4 w1, w2;
                between.weights ((float) (p - (double) whole), w1, w2);
                const float* const a0 = found + c * Tape::kRoom;
                x[c][i] = sd::sum (w1 * sd::load4 (a0) + w2 * sd::load4 (a0 + 4));
                if (alike) r[i] = sd::sum (w1 * sd::load4 (a0 + Tape::kRoom) + w2 * sd::load4 (a0 + Tape::kRoom + 4));
            }
        }
        if (! contact.still() || contact.to < 1.0f) for (auto* y : { l, r }) for (int i = 0; i < n; ++i) y[i] *= contact.at (at + first + i);
    }

    double fs = 48000.0, goal = 100.0, distance = 100.0;        // distance: from the writing to the reading head, samples, at the start of the cell
    double speed = 0.0, nextSpeed = 0.0, ease = 0.1;            // samples per sample: at the start and the end of the cell
    double spareTime = 100.0;                                   // samples: how far beyond its place a head may ever read
    int travelled = 0, ahead = 1;                               // how much of the cell has been played; samples between those that soften the top
    Tape tape;

    DelayType type = DelayType::tape, former = DelayType::tape;
    bool starts = true;                                         // the present type has not run yet
    float blended = 1.0f;
    Ramp blend { 1.0f, 1.0f, 0.0f };                            // from the former type to the present one
    Unsteady unsteady;
    std::array<Off, (size_t) DelayType::count> off;             // of the heads, by type
    TapePass tapePass;
    BucketPass bucketPass;
    Smear<2> early;                                             // what is heard goes through a little of it,
    Smear<4> later;                                             // what goes round again through a lot
    Off offEarly, offLater;
    std::array<std::array<Section, 1>, 2> ended;                // and both lose their highs behind it
    double lastTop = -1.0;
    Ramp solid;

    Tone tones[2];                                              // of what is heard, of what goes round
    float lastTone = 0.0f, lastFloor = 0.0f, floorHz = 10.0f;
    Ramp song, topShare, bottomShare, feedback, width, contact { 1.0f, 1.0f, 0.0f };
    Ramp sides, centre, apart, across;                          // the way back: gains, how much of the side is treated, the all-pass that turns it over
    double turned = 0.0;
    std::array<Section, 3> highs;                               // of the side: of what comes in, of what the stages made for the listener and for the loop
    Follow playing;
    float usual = 0.0f, stepsBack = 0.0f;                       // loudness of the input lately; 0..1
    int since = 0;                                              // samples since anything has come in
    Ramp duck { 1.0f, 1.0f, 0.0f };
    Mix mix;
};
}

std::unique_ptr<Unit> makeDelay() { return std::make_unique<Delay>(); }
}
