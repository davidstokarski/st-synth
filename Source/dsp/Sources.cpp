#include "SourceParts.h"

namespace stsynth
{
using namespace source;

namespace source
{
//==============================================================================
void Unison::arrange (int copies) noexcept
{
    copies = juce::jlimit (1, kMaxUnison, copies);
    if (copies == count) return;
    count = copies;
    float mean = 0.0f;
    for (int u = 0; u < count; ++u)
    {
        const size_t k = (size_t) u;
        const float x = count > 1 ? -1.0f + 2.0f * (float) u / (float) (count - 1) : 0.0f, a = std::abs (x);
        const int pair = juce::jmin (u, count - 1 - u);
        // closer together in the middle, and none twice as far as another, so that no beat repeats soon
        const float turns = 0.973f * (float) ((u + 1) * (u + 2)), irregular = 2.0f * (turns - std::floor (turns)) - 1.0f;
        place[k] = std::copysign (std::pow (a, 1.4f), x) + (count > 2 ? (a < 0.01f ? 0.15f : 0.35f) / (float) (count - 1) * irregular : 0.0f);
        mean += place[k] / (float) count;
        centre[k] = pair == (count - 1) / 2;
        const float side = a * 0.9f * (((pair & 1) == 0) == (x < 0.0f) ? -1.0f : 1.0f), angle = (side + 1.0f) * 0.25f * kPi1;
        panLeft[k] = 1.4142136f * std::cos (angle);
        panRight[k] = 1.4142136f * std::sin (angle);
    }
    float widest = 1.0e-9f;
    for (int u = 0; u < count; ++u) { place[(size_t) u] -= mean; widest = juce::jmax (widest, std::abs (place[(size_t) u])); }
    if (count > 1) for (int u = 0; u < count; ++u) place[(size_t) u] /= widest;
}
void Unison::stray (const Wander& wander, float drift, float detune) noexcept
{
    const float amount = drift * (2.0f - drift), outer = 100.0f * detune * detune;      // most of it is there early on; cents
    if (count < 2 || amount * outer <= 0.0f) { if (strays > 0.0f) still(); return; }
    const float reach = amount * 10.0f * outer / (outer + 8.0f) * (1.0f / 1200.0f), loud = 0.12f * amount, aside = 0.25f * amount;
    strays = 0.4f * reach;
    for (int u = 0; u < count; ++u)
    {
        const auto k = (size_t) u;
        const float level = 1.0f + loud * wander.at (Wander::level, u), side = aside * wander.at (Wander::side, u);
        strayed[k] = reach * wander.at (Wander::pitch, u);
        strayLeft[k] = level * (1.0f - side);
        strayRight[k] = level * (1.0f + side);
    }
}
void Unison::weigh (float blend, float* gl, float* gr) const noexcept
{
    if (count == 1) { gl[0] = gr[0] = 1.0f; return; }
    const float angle = juce::jlimit (0.0f, 1.0f, blend) * (kPi1 / 3.0f), middle = std::cos (angle), sides = std::sin (angle);      // equal at 0.75
    float pl = 1.0e-9f, pr = 1.0e-9f;
    for (int u = 0; u < count; ++u)
    {
        const size_t k = (size_t) u;
        const float g = centre[k] ? middle : sides;
        gl[u] = g * panLeft[k] * strayLeft[k];
        gr[u] = g * panRight[k] * strayRight[k];
        pl += gl[u] * gl[u];
        pr += gr[u] * gr[u];
    }
    pl = 1.0f / std::sqrt (pl);
    pr = 1.0f / std::sqrt (pr);
    for (int u = 0; u < count; ++u) { gl[u] *= pl; gr[u] *= pr; }
}
float Unison::spread (float detune, const float* gains) const noexcept
{
    float power = 1.0e-9f, mean = 0.0f, square = 0.0f;
    for (int u = 0; u < count; ++u)
    {
        const float w = gains[u] * gains[u], x = place[(size_t) u];
        power += w;
        mean += w * x;
        square += w * x * x;
    }
    mean /= power;
    return std::sqrt (juce::jmax (0.0f, square / power - mean * mean)) * detune * detune * 0.05776227f + 0.6931472f * strays;     // ln 2 / 12
}

float Wander::Walk::value() const noexcept
{
    const float u = 1.0f - t, t2 = t * t, t3 = t2 * t;              // a cubic B-spline: no corners, and it never rests on a point
    return (u * u * u * points[0] + (3.0f * t3 - 6.0f * t2 + 4.0f) * points[1] + (3.0f * (t + t2 - t3) + 1.0f) * points[2] + t3 * points[3]) * (1.0f / 6.0f);
}
void Wander::step (Walk& w) noexcept
{
    w.t += w.pace;
    if (w.t >= 1.0f)
    {
        w.t -= 1.0f;
        std::copy (w.points.begin() + 1, w.points.end(), w.points.begin());
        w.points[3] = random.swing();
        w.pace = 0.005f * (1.0f + 2.0f * random.unit());
    }
    w.from = w.to;
    w.to = w.value();
}
void Wander::advance (int n, int copies) noexcept
{
    for (; begun < copies; ++begun)
        for (auto& w : walks[(size_t) begun])
        {
            for (auto& p : w.points) p = random.swing();
            w.t = random.unit();
            w.pace = 0.005f * (1.0f + 2.0f * random.unit());
            w.to = w.value();
            step (w);
        }
    for (done += n; done >= every; done -= every)
        for (int u = 0; u < copies; ++u) for (auto& w : walks[(size_t) u]) step (w);
}

void InStep::begin (const float* phases, const float* gains, int count) noexcept
{
    drifted = 0.0f;
    float together = 0.0f, weights = 0.0f;
    for (int h = 1; h <= 4; ++h)                            // a wave with harmonics falling like 1 / h stands for all of them
    {
        float re = 0.0f, im = 0.0f;
        for (int u = 0; u < count; ++u)
        {
            const float x = kTwoPi1 * (float) h * phases[u];
            re += gains[u] * std::cos (x);
            im += gains[u] * std::sin (x);
        }
        const float w = 1.0f / (float) (h * h);
        together += w * (re * re + im * im);
        weights += w;
    }
    excess = juce::jmax (0.25f, together / weights) - 1.0f;
    gain = 1.0f / std::sqrt (1.0f + excess);
}
void InStep::beginEqual (float randomness, const float* gains, int count) noexcept
{
    drifted = 0.0f;
    float all = 0.0f;
    for (int u = 0; u < count; ++u) all += gains[u];
    const float x = kPi1 * randomness, s = x > 0.001f ? std::sin (x) / x : 1.0f;
    excess = juce::jmax (0.0f, all * all - 1.0f) * s * s;
    gain = 1.0f / std::sqrt (1.0f + excess);
}
float InStep::after (double cycles, float spread) noexcept
{
    drifted = juce::jmin (100.0f, drifted + kTwoPi1 * spread * (float) cycles);
    // twice as fast as the fundamental falls apart, because harmonics do so sooner; a bright start is right, a hole after it is not
    return gain = 1.0f / std::sqrt (1.0f + excess * quickExp (-2.0f * drifted * drifted));
}

void sinesOf (const float* cycles, float* sine, float* cosine, int count) noexcept
{
    for (int i = 0; i < count; ++i)
    {
        // a quarter turn around the nearest half turn; the half turns only change signs
        const float t = cycles[i] * 2.0f + 12582912.0f, half = t - 12582912.0f, x = cycles[i] * 2.0f - half, z = x * x;
        const float sign = 1.0f - 2.0f * (float) (std::bit_cast<std::int32_t> (t) & 1);
        sine[i] = sign * x * (3.1415927f + z * (-5.1677128f + z * (2.5501640f + z * (-0.5992645f + z * (0.0821459f - z * 0.0073704f)))));
        cosine[i] = sign * (1.0f + z * (-4.9348022f + z * (4.0587121f + z * (-1.3352628f + z * (0.2353306f - z * (0.0258069f - z * 0.0019296f))))));
    }
}

void Rounding::aim (float f) noexcept
{
    if (juce::exactlyEqual (f, hz)) return;
    hz = f;
    const float rate = f * (float) Wavetable::kSize;                // of the points
    apart = juce::jlimit (1, kMostApart, (int) (rate / 64000.0f));
    // a parabola over the cosine that is right at three frequencies
    constexpr float at[3] = { 4000.0f, 13000.0f, 20000.0f };
    float x[3], y[3];
    for (int k = 0; k < 3; ++k)
    {
        const float place = juce::jmin (at[k], (0.13f + 0.05f * (float) k) * rate);
        x[k] = (float) quickSine (0.25 + (double) (place * (float) apart / rate));
        y[k] = topOf (place) * lift (place / rate);
    }
    const float a = (y[1] - y[0]) / (x[1] - x[0]), b = ((y[2] - y[1]) / (x[2] - x[1]) - a) / (x[2] - x[0]);
    const float linear = a - b * (x[0] + x[1]), constant = y[0] - a * x[0] + b * x[0] * x[1];
    outer = 0.25f * b;
    inner = 0.5f * linear;
    middle = constant + 0.5f * b;
}

const analog::Curve& driveCurve() noexcept
{
    static const auto curve = analog::soft (0.12f);
    return curve;
}
std::complex<double> cutResponse (Warp w, float amount, double hz) noexcept
{
    const std::complex<double> s (0.0, hz / (double) cutHz (w, amount)), d = s * s + 1.4142135623730951 * s + 1.0;
    const double wet = cutWet (amount);
    return 1.0 - wet + wet * (w == Warp::lowCut ? s * s : std::complex<double> (1.0)) / d;
}
} // namespace source

//==============================================================================
namespace
{
    /** Loudness of the drive curve for something like a tone of kSteady rms, pushed by 0..36 dB: what to multiply it by. */
    struct DriveHold
    {
        std::array<float, 38> gain;
        DriveHold()
        {
            const auto& curve = driveCurve();
            for (size_t k = 0; k < gain.size(); ++k)
            {
                const float push = quickDbToGain ((float) k);
                float sum = 0.0f;
                for (int i = 0; i < 512; ++i) { const float y = curve.at (push * kSteady * 1.7320508f * (2.0f * ((float) i + 0.5f) / 512.0f - 1.0f)); sum += y * y; }
                gain[k] = kSteady / std::sqrt (sum / 512.0f);
            }
        }
        float at (float amount) const noexcept { const float x = juce::jlimit (0.0f, 36.0f, amount * 36.0f); const auto k = (size_t) x; return gain[k] + (x - (float) k) * (gain[k + 1] - gain[k]); }
    };
    const DriveHold& driveHold() { static const DriveHold hold; return hold; }

    /** The drive curve on one channel at twice the rate, unless that is high already. A sine of 2.6 kHz pushed all the way
        folds back at -72 dB this way, and at -46 dB without. */
    class Driver
    {
    public:
        void reset() noexcept
        {
            bend.reset (driveCurve());
            std::fill (std::begin (input), std::end (input), 0.0f);
            std::fill (std::begin (twice), std::end (twice), 0.0f);
        }
        void run (Span amount, bool alreadyHigh, float* x, int n) noexcept
        {
            const float push0 = drivePush (amount.from), push1 = (drivePush (amount.to) - push0) / (float) n, hold0 = driveHold().at (amount.from), hold1 = (driveHold().at (amount.to) - hold0) / (float) n;
            const float wet0 = amount.from * 20.0f, wet1 = (amount.to - amount.from) * 20.0f / (float) n;
            alignas (16) float y[kRoom];
            std::copy (x, x + n, input + kBefore);
            const float* const now = input + kBefore;
            const int late = alreadyHigh ? 0 : 6;                       // samples from in to out
            if (alreadyHigh)
            {
                for (int i = 0; i < n; ++i) y[i] = x[i] * (push0 + push1 * (float) i);
                bend.run (driveCurve(), y, n);
            }
            else
            {
                float* const up = twice + kTaps - 1;
                for (int i = 0; i < n; ++i)
                {
                    const float* p = now + i - 7;                       // the last eight; what is new lies half way between the middle two
                    const float push = push0 + push1 * (float) i;
                    up[2 * i] = push * p[3];
                    up[2 * i + 1] = push * (0.609011f * (p[3] + p[4]) - 0.140895f * (p[2] + p[5]) + 0.038062f * (p[1] + p[6]) - 0.006278f * (p[0] + p[7]));
                }
                bend.run (driveCurve(), up, 2 * n);
                for (int i = 0; i < n; ++i)
                {
                    const float* p = up + 2 * i + 2 - kTaps;
                    y[i] = 0.491845f * p[5] + 0.299262f * (p[4] + p[6]) + 0.00622f * (p[3] + p[7]) - 0.059513f * (p[2] + p[8]) - 0.002975f * (p[1] + p[9]) + 0.009835f * (p[0] + p[10]);
                }
                std::copy (up + 2 * n - (kTaps - 1), up + 2 * n, twice);
            }
            for (int i = 0; i < n; ++i)
            {
                const float dry = now[i - late], wet = juce::jmin (1.0f, wet0 + wet1 * (float) i);
                x[i] = dry + wet * (y[i] * (hold0 + hold1 * (float) i) - dry);
            }
            std::copy (input + n, input + n + kBefore, input);
        }
    private:
        static constexpr int kBefore = 8, kTaps = 11;
        analog::Bend bend;
        float input[kBefore + kRoom] {}, twice[2 * kRoom + kTaps] {};
    };

    /** A warp of the finished sound: cuts, drive, crush, ring. */
    class OutsideWarp
    {
    public:
        void reset() noexcept
        {
            z1 = z2 = pair (0.0);
            driver[0].reset();
            driver[1].reset();
            crushPhase = 1.0f;
            for (int ch = 0; ch < 2; ++ch) held[ch] = last[ch] = delayed[ch] = 0.0f;
        }
        void run (Warp w, Span amount, double rate, const float* carrier, float* l, float* r, int n) noexcept
        {
            if (w == Warp::lowCut || w == Warp::highCut) cut (w, amount, rate, l, r, n);
            else if (w == Warp::drive) { driver[0].run (amount, rate > 170000.0, l, n); driver[1].run (amount, rate > 170000.0, r, n); }
            else if (w == Warp::crush) crush (amount, rate, l, r, n);
            else if (w >= Warp::ringA && w <= Warp::ringSub) ring (amount, carrier, l, r, n);
        }
    private:
        void cut (Warp w, Span amount, double rate, float* l, float* r, int n) noexcept
        {
            auto angle = [&] (float a) { return std::tan (juce::MathConstants<double>::pi * juce::jmin (0.45, (double) cutHz (w, a) / rate)); };
            const double g0 = angle (amount.from), g1 = juce::exactlyEqual (amount.from, amount.to) ? g0 : angle (amount.to);
            constexpr int kStep = 8;                        // samples between two settings while it moves
            for (int at = 0; at < n; at += kStep)
            {
                const float t = (float) at / (float) n;
                const double g = g0 + (g1 - g0) * (double) t, k = 1.4142135623730951, a1 = 1.0 / (1.0 + g * (g + k));
                // A trapezoidal state-variable filter with its two states written as sums of input and states, so that a sample waits for
                // two additions of the one before instead of five. Band and low are the means of a state before and after.
                const Double2 in1 = pair (2.0 * g * a1), in2 = pair (2.0 * g * g * a1), keep1 = pair (2.0 * a1 - 1.0), keep2 = pair (1.0 - 2.0 * g * g * a1);
                const float wetNow = cutWet (amount.at (t));
                const bool high = w == Warp::highCut;           // cuts the highs: the low output; else what is left without band and low
                const Double2 toX = pair (high ? 1.0 - (double) wetNow : 1.0), toBand = pair (high ? 0.0 : -0.5 * k * (double) wetNow), toLow = pair (high ? 0.5 * (double) wetNow : -0.5 * (double) wetNow);
                for (int i = at; i < juce::jmin (n, at + kStep); ++i)
                {
                    const Double2 x = pair ((double) l[i], (double) r[i]), s1 = z1, s2 = z2;
                    z1 = in1 * x - in1 * s2 + keep1 * s1;
                    z2 = in2 * x + in1 * s1 + keep2 * s2;
                    const Double2 y = toX * x + toBand * (z1 + s1) + toLow * (z2 + s2);
                    l[i] = (float) first (y);
                    r[i] = (float) second (y);
                }
            }
        }
        /** Holds the sound still and rounds it. The steps are drawn as steps between two samples, or they would add a whistle of their own. */
        void crush (Span amount, double rate, float* l, float* r, int n) noexcept
        {
            const float step0 = juce::jmin (0.5f, crushRate (amount.from) / (float) rate), step1 = juce::jmin (0.5f, crushRate (amount.to) / (float) rate);
            const float levels = crushLevels (amount.to) * 2.0f, size = 1.0f / levels;
            for (int i = 0; i < n; ++i)
            {
                const float t = (float) i / (float) n, step = step0 + (step1 - step0) * t, wet = juce::jmin (1.0f, amount.at (t) * 20.0f);
                float* const io[2] = { l + i, r + i };
                crushPhase += step;
                const bool jump = crushPhase >= 1.0f;
                if (jump) crushPhase -= 1.0f;
                const float since = jump ? juce::jlimit (0.0f, 1.0f, crushPhase / step) : 0.0f;       // samples from the step to now
                for (int ch = 0; ch < 2; ++ch)
                {
                    const float x = *io[ch];
                    float now = held[ch], before = delayed[ch];
                    if (jump)
                    {
                        const float y = std::round ((x + (last[ch] - x) * since) * levels) * size, d = y - held[ch];
                        before += d * 0.5f * (1.0f - since) * (1.0f - since);
                        now = y - d * 0.5f * since * since;
                        held[ch] = y;
                    }
                    delayed[ch] = now;
                    *io[ch] = last[ch] + wet * (before - last[ch]);     // one sample late, both alike
                    last[ch] = x;
                }
            }
        }
        static void ring (Span amount, const float* carrier, float* l, float* r, int n) noexcept
        {
            for (int i = 0; i < n; ++i)
            {
                const float a = amount.at ((float) i / (float) n), b = 1.0f - a, hold = 1.0f / std::sqrt (a * a + b * b);
                const float g = hold * (b + (carrier != nullptr ? a * carrier[i] * (1.0f / kSteady) : 0.0f));
                l[i] *= g;
                r[i] *= g;
            }
        }

        Double2 z1 = pair (0.0), z2 = pair (0.0);
        Driver driver[2];
        float crushPhase = 1.0f, held[2] {}, last[2] {}, delayed[2] {};
    };

    /** Another table, type or number of copies in the middle of a note: what was heard goes on by itself for 5 ms, repeating its last
        periods, while the new sound comes in. Needs nothing of the old content, which may be gone by now. */
    class Changeover
    {
    public:
        void prepare (double r)
        {
            rate = r;
            size = 1024;
            while ((double) size < 0.03 * r) size *= 2;
            for (auto& p : past) p.assign ((size_t) size, 0.0f);
            length = juce::jmax (8, (int) (0.005 * r));
            clear();
        }
        void clear() noexcept { filled = write = 0; age = length; }
        void begin (double hz) noexcept
        {
            if (filled < 8) return;
            age = 0;
            origin = write;
            const double period = rate / juce::jmax (1.0, hz);
            back = std::ceil ((double) length / period) * period;
            mirrored = back + 4.0 > (double) juce::jmin (filled, size - length - 8);
            for (int ch = 0; ch < 2; ++ch) { error[ch] = 0.0f; error[ch] = past[ch][(size_t) ((origin - 1) & (size - 1))] - heard (ch, 0); }
        }
        void run (float* l, float* r, int n) noexcept
        {
            float* const io[2] = { l, r };
            for (int ch = 0; ch < 2; ++ch)
            {
                float* x = io[ch];
                for (int i = 0, k = age; i < n && k < length; ++i, ++k)
                {
                    const float t = (float) (k + 1) / (float) (length + 1), in = t * t * (3.0f - 2.0f * t);
                    x[i] = in * x[i] + (1.0f - in) * heard (ch, k + 1);
                }
                const int first = juce::jmin (n, size - write);
                std::copy (x, x + first, past[ch].begin() + write);
                std::copy (x + first, x + n, past[ch].begin());
            }
            age = juce::jmin (length, age + n);
            write = (write + n) & (size - 1);
            filled = juce::jmin (size, filled + n);
        }
    private:
        /** k samples after the last one that was heard. */
        float heard (int ch, int k) const noexcept
        {
            const auto& p = past[ch];
            const float joint = error[ch] * juce::jmax (0.0f, 1.0f - (float) k * 4.0f / (float) length);
            if (mirrored) return p[(size_t) ((origin - 1 - juce::jmin (k, filled - 1)) & (size - 1))] + joint;
            const double at = (double) k - 1.0 - back;
            const auto whole = (int) std::floor (at);
            const float u = (float) (at - whole), a = p[(size_t) ((origin + whole) & (size - 1))], b = p[(size_t) ((origin + whole + 1) & (size - 1))];
            return a + u * (b - a) + joint;
        }
        double rate = 48000.0, back = 0.0;
        std::vector<float> past[2];
        int size = 0, length = 1, filled = 0, write = 0, age = 1, origin = 0;
        bool mirrored = false;
        float error[2] {};
    };

    bool isShift (Warp w) noexcept { return w >= Warp::fmA && w <= Warp::fmSub; }
    /** FM: cycles of the note per unit of the carrier, up to +-3 for a sine at the usual level. */
    float shiftDepth (float amount) noexcept { return amount * amount * (3.0f / 0.3552f); }
}

//==============================================================================
struct SourceVoice::Impl
{
    /** What a voice cannot glide to: when one of these changes, the old sound fades out and the new one in. */
    struct Kind
    {
        SourceType type = SourceType::wavetable;
        const void* content = nullptr;
        Warp warp1 = Warp::off, warp2 = Warp::off;
        int unison = 1;
        bool operator== (const Kind&) const = default;
    };
    struct Ends
    {
        Loop loop = Loop::off;
        float end = 1.0f, from = 0.0f, to = 1.0f;
        bool reverse = false;
        bool operator== (const Ends& o) const noexcept
        {
            return loop == o.loop && reverse == o.reverse && juce::exactlyEqual (end, o.end) && juce::exactlyEqual (from, o.from) && juce::exactlyEqual (to, o.to);
        }
    };

    double rate = 96000.0;
    std::shared_ptr<Workbench> bench;
    Kind kind;
    Ends ends;
    Unison unison;
    Wander wander;
    Random random;
    Chunk chunk;
    WavetableVoice wavetable;
    SpectralVoice spectral;
    GranularVoice granular;
    SampleVoice sample;
    OutsideWarp outside[2];
    Changeover changeover;
    bool started = false;
    alignas (16) std::array<float, kRoom> shift {};

    const Wavetable& table() const noexcept         { return *static_cast<const Wavetable*> (kind.content); }
    const Spectrum& spectrum() const noexcept       { return *static_cast<const Spectrum*> (kind.content); }
    const SampleData& recording() const noexcept    { return *static_cast<const SampleData*> (kind.content); }

    static const void* contentOf (const SourceBlock& b) noexcept
    {
        if (b.data == nullptr) return nullptr;
        if (b.type == SourceType::wavetable) { const auto* t = b.data->table.get();    return t != nullptr && t->numFrames > 0 ? t : nullptr; }
        if (b.type == SourceType::spectral)  { const auto* s = b.data->spectrum.get(); return s != nullptr && s->numFrames > 0 ? s : nullptr; }
        const auto* d = b.data->sample.get();
        return d != nullptr && d->length() > 0 && d->audio.getNumChannels() > 0 && d->sampleRate > 0.0 ? d : nullptr;
    }
    static Kind kindOf (const SourceBlock& b) noexcept { return { b.type, contentOf (b), b.fixed->warp1, b.fixed->warp2, juce::jlimit (1, kMaxUnison, b.fixed->unison) }; }
    static Ends endsOf (const SourceBlock& b) noexcept { return { b.fixed->loop, b.fixed->end, b.fixed->loopStart, b.fixed->loopEnd, b.fixed->reverse }; }
    double hzOf (const SourceBlock& b) const noexcept { return std::isfinite (b.hz) ? juce::jlimit (0.5, 0.45 * rate, b.hz) : 440.0; }

    void aim (const SourceBlock& b, bool jump) noexcept
    {
        auto& c = chunk;
        auto to = [jump] (Span& s, float v, float hi = 1.0f) { v = v >= 0.0f ? juce::jmin (hi, v) : 0.0f; if (jump) s.jumpTo (v); else s.glideTo (v); };
        c.rate = rate;
        c.drift = b.drift > 0.0f ? juce::jmin (1.0f, b.drift) : 0.0f;
        c.fixed = b.fixed;
        c.hzFrom = c.hzTo;
        c.hzTo = hzOf (b);
        if (jump) c.hzFrom = c.hzTo;
        to (c.position, b.position);
        to (c.detune, b.detune);
        to (c.blend, b.blend);
        to (c.phase, b.phase);
        to (c.spray, b.spray);
        to (c.size, b.sizeMs, 2000.0f);
        to (c.amount[0], b.warp1);
        to (c.amount[1], b.warp2);
        c.warp[0] = b.fixed->warp1;
        c.warp[1] = b.fixed->warp2;
    }
    /** The copies go on wandering, n samples. */
    void roam (int n) noexcept
    {
        if (chunk.drift > 0.0f && kind.unison > 1) wander.advance (n, kind.unison);
        unison.stray (wander, chunk.drift, chunk.detune.to);
    }
    void startGenerator() noexcept
    {
        if (kind.content == nullptr) return;
        if (kind.type == SourceType::wavetable)     wavetable.start (chunk, table(), unison, random);
        else if (kind.type == SourceType::spectral) spectral.start (chunk, spectrum(), unison, random);
        else if (kind.type == SourceType::granular) granular.start (chunk, recording(), unison, random);
        else                                        sample.start (chunk, recording(), unison, random);
    }
    /** The chunk's settings may differ in kind from what sounded so far. */
    void follow (const SourceBlock& b) noexcept
    {
        const Kind old = kind, wanted = kindOf (b);
        const Ends wantedEnds = endsOf (b);
        const bool endsChanged = wanted.type == SourceType::sample && ! (wantedEnds == ends);
        ends = wantedEnds;
        if (wanted == kind && ! endsChanged) return;
        changeover.begin (chunk.hzFrom);
        kind = wanted;
        if (old.warp1 != kind.warp1) { chunk.amount[0].jumpTo (chunk.amount[0].to); outside[0].reset(); }
        if (old.warp2 != kind.warp2) { chunk.amount[1].jumpTo (chunk.amount[1].to); outside[1].reset(); }
        unison.arrange (kind.unison);

        const bool sameVoice = old.type == kind.type && old.content != nullptr && kind.content != nullptr && old.unison == kind.unison;
        const bool sameContent = old.content == kind.content;
        if (sameVoice && kind.type == SourceType::wavetable) wavetable.refresh();                               // the same oscillators read another table
        else if (sameVoice && sameContent && kind.type == SourceType::sample) sample.replan (chunk, recording());
        else if (sameVoice && sameContent && kind.type == SourceType::granular) {}
        else startGenerator();
    }
};

SourceVoice::SourceVoice() : impl (std::make_unique<Impl>()) { driveHold(); }
SourceVoice::~SourceVoice() = default;

std::shared_ptr<source::Workbench> SourceVoice::makeWorkbench() { return std::make_shared<Workbench>(); }

void SourceVoice::prepare (double r, std::shared_ptr<source::Workbench> bench)
{
    auto& s = *impl;
    s.bench = bench != nullptr ? std::move (bench) : makeWorkbench();
    s.rate = juce::jlimit (8000.0, 1.6e6, r);
    s.wavetable.prepare (s.rate, *s.bench);
    s.spectral.prepare (s.rate, *s.bench);
    s.granular.prepare (s.rate);
    s.sample.prepare (s.rate);
    s.changeover.prepare (s.rate);
    s.wander.prepare (s.rate);
    for (auto& w : s.outside) w.reset();
    s.started = false;
}

void SourceVoice::start (const SourceBlock& b, std::uint32_t seed, bool legato) noexcept
{
    auto& s = *impl;
    if (legato && s.started && ! (s.kind.type == SourceType::sample && s.sample.isFinished())) return;
    const FastNoDenormals guard;
    s.random.seed (seed);
    s.kind = Impl::kindOf (b);
    s.ends = Impl::endsOf (b);
    s.unison.arrange (s.kind.unison);
    s.aim (b, true);
    s.wander.start (seed ^ 0x6c8e9cf5u);
    s.roam (0);
    s.chunk.n = 0;
    s.chunk.shift = nullptr;
    s.changeover.clear();
    for (auto& w : s.outside) w.reset();
    s.startGenerator();
    s.started = true;
}

void SourceVoice::render (const SourceBlock& b, float* l, float* r, int n) noexcept
{
    if (n <= 0) return;
    if (n > kMaxChunk)
    {
        // not in the contract, but no reason to write past the buffers: the rest stays where the first part ended
        SourceBlock rest = b;
        render (b, l, r, kMaxChunk);
        if (rest.carrier1 != nullptr) rest.carrier1 += kMaxChunk;
        if (rest.carrier2 != nullptr) rest.carrier2 += kMaxChunk;
        render (rest, l + kMaxChunk, r + kMaxChunk, n - kMaxChunk);
        return;
    }
    const FastNoDenormals guard;
    auto& s = *impl;
    if (! s.started) start (b, 1, false);
    auto& c = s.chunk;
    c.n = n;
    s.aim (b, false);
    s.follow (b);
    s.roam (n);
    if (s.kind.content == nullptr)
    {
        std::fill (l, l + n, 0.0f);
        std::fill (r, r + n, 0.0f);
        s.changeover.run (l, r, n);
        return;
    }

    const float* const carriers[2] = { b.carrier1, b.carrier2 };
    c.shift = nullptr;
    for (int k = 0; k < 2; ++k)
    {
        if (! isShift (c.warp[k])) continue;
        if (c.shift == nullptr) std::fill (s.shift.begin(), s.shift.end(), 0.0f);
        c.shift = s.shift.data();
        const float d0 = shiftDepth (c.amount[k].from), d = (shiftDepth (c.amount[k].to) - d0) / (float) n;
        if (const float* x = carriers[k]) for (int i = 0; i < n; ++i) s.shift[(size_t) i] += (d0 + d * (float) (i + 1)) * juce::jlimit (-4.0f, 4.0f, x[i]);
    }

    if (s.kind.type == SourceType::wavetable)     s.wavetable.render (c, s.table(), s.unison, l, r);
    else if (s.kind.type == SourceType::spectral) s.spectral.render (c, s.spectrum(), s.unison, s.random, l, r);
    else if (s.kind.type == SourceType::granular) s.granular.render (c, s.recording(), s.unison, s.random, l, r);
    else                                          s.sample.render (c, s.recording(), s.unison, l, r);
    for (int k = 0; k < 2; ++k)
        if (c.warp[k] != Warp::off && ! (s.kind.type == SourceType::wavetable && WavetableVoice::drivesInside (c.warp, k)))
            s.outside[k].run (c.warp[k], c.amount[k], s.rate, carriers[k], l, r, n);
    if (s.kind.type == SourceType::granular) for (int i = 0; i < n; ++i) { l[i] *= kGrainTrim; r[i] *= kGrainTrim; }
    s.changeover.run (l, r, n);
}

bool SourceVoice::isFinished() const noexcept
{
    const auto& s = *impl;
    return s.started && s.kind.type == SourceType::sample && s.kind.content != nullptr && s.sample.isFinished();
}
float SourceVoice::getReadPosition() const noexcept
{
    const auto& s = *impl;
    return s.kind.type == SourceType::sample ? s.sample.getPlace() : s.chunk.position.to;
}
int SourceVoice::getGrains (float* places, float* loudness, int max) const noexcept
{
    const auto& s = *impl;
    return s.kind.type == SourceType::granular && s.kind.content != nullptr ? s.granular.getGrains (places, loudness, max) : 0;
}
int SourceVoice::getGrains (SoundingGrain* out, int slots) const noexcept
{
    const auto& s = *impl;
    return s.kind.type == SourceType::granular && s.kind.content != nullptr ? s.granular.getGrains (out, slots) : 0;
}

//==============================================================================
namespace
{
    /*  Steps and corners as a cubic B-spline draws them: four samples wide, the same as running the ideal shape through that window
        before sampling it. What would fold back to f is weakened by sinc^4 at (rate - f). t = samples since the step or corner. */
    float stepError (float t) noexcept
    {
        const float a = std::abs (t);
        if (a >= 2.0f) return 0.0f;
        const float b = 2.0f - a, y = a >= 1.0f ? b * b * b * b * (1.0f / 24.0f) : 0.5f + a * (-2.0f / 3.0f + a * a * (1.0f / 3.0f - a * 0.125f));
        return t < 0.0f ? y : -y;                           // for a step of +1
    }
    float cornerError (float t) noexcept
    {
        const float a = std::abs (t);
        if (a >= 2.0f) return 0.0f;
        const float b = 2.0f - a;
        return a >= 1.0f ? b * b * b * b * b * (1.0f / 120.0f) : 7.0f / 30.0f + a * (-0.5f + a * (1.0f / 3.0f + a * a * (-1.0f / 12.0f + a * (1.0f / 40.0f))));
    }
    /** Sum of the errors of all steps (or corners) at `where` in the cycle that are near enough. */
    template <float (*error) (float) noexcept> float errorsAt (float phase, float where, float step) noexcept
    {
        float d = phase - where;
        d -= std::round (d);
        const float t = d / step, next = 1.0f / step;
        float y = error (t);
        for (float k = next; k < 2.0f + 0.5f * next; k += next) y += error (t + k) + error (t - k);
        return y;
    }
    float drawEdged (SubShape s, float x, float d) noexcept
    {
        if (s == SubShape::triangle)
            return 0.43506f * ((x < 0.25f ? 4.0f * x : x < 0.75f ? 2.0f - 4.0f * x : 4.0f * x - 4.0f) + 8.0f * d * (errorsAt<cornerError> (x, 0.75f, d) - errorsAt<cornerError> (x, 0.25f, d)));
        if (s == SubShape::saw)
            return 0.43506f * ((x < 0.5f ? 2.0f * x : 2.0f * x - 2.0f) - 2.0f * errorsAt<stepError> (x, 0.5f, d));
        return 0.25119f * ((x < 0.5f ? 1.0f : -1.0f) + 2.0f * (errorsAt<stepError> (x, 0.0f, d) - errorsAt<stepError> (x, 0.5f, d)));
    }
    /** `wide`: how much wider than four samples the edges are. */
    void drawSub (SubShape s, const double* at, const double* by, float wide, float* y, int n) noexcept
    {
        if (s == SubShape::sine) for (int i = 0; i < n; ++i) y[i] = 0.35523f * (float) quickSine (at[i]);
        else                     for (int i = 0; i < n; ++i) y[i] = drawEdged (s, (float) at[i], juce::jmax (1.0e-7f, wide * (float) by[i]));
    }
}

void SubVoice::render (SubShape shape, double hz, float* m, int n) noexcept
{
    if (n <= 0) return;
    hz = std::isfinite (hz) ? juce::jlimit (0.0, 0.45 * rate, hz) : 0.0;
    if (lastHz <= 0.0) { lastHz = hz; lastShape = shape; faded = kFade; }
    if (shape != lastShape && faded >= kFade) { before = lastShape; lastShape = shape; faded = 0; }     // one change after the other
    if (n > kMaxChunk) { render (shape, lastHz + (hz - lastHz) * kMaxChunk / n, m, kMaxChunk); render (shape, hz, m + kMaxChunk, n - kMaxChunk); return; }
    const double bend = (hz - lastHz) / rate / n;
    double at[kMaxChunk], by[kMaxChunk];                    // place in the cycle and cycles per sample
    double p = phase, step = lastHz / rate;
    for (int i = 0; i < n; ++i)
    {
        at[i] = p;
        by[i] = step;
        step += bend;
        p += step;
        p -= std::floor (p);
    }
    phase = p;
    const float wide = juce::jmax (1.0f, (float) rate * 1.8e-5f);       // edges of 72 microseconds: about what topOf() leaves of the other sources
    drawSub (lastShape, at, by, wide, m, n);
    if (faded < kFade)
    {
        float old[kMaxChunk];
        drawSub (before, at, by, wide, old, n);
        for (int i = 0; i < n && faded < kFade; ++i)
        {
            const float t = (float) ++faded / (float) kFade;
            m[i] += (1.0f - t * t * (3.0f - 2.0f * t)) * (old[i] - m[i]);
        }
    }
    lastHz = hz;
}

} // namespace stsynth
