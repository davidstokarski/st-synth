#include "VoiceFilter.h"
#include <complex>

/*  Every kind is a small struct of the same shape, solved without a delay in its loop (trapezoidal integrators):
      One                what glides: plain numbers worked out once per chunk by design()
      Set                the same for both sides, each number with a lane for left and right, read per sample on a straight line
      run <moving>()     stereo, in place; the steady version keeps the numbers of the chunk's end
      response (one, w)  the linear part, from the same numbers, so that picture and sound cannot differ
    Curves inside loops are never iterated: the gain a curve has at this sample (curve (v) / v) is taken from where the states are
    heading, then the loop is solved exactly as a linear one. That comes as close to a much higher sample rate as iterating to the
    end does (what is left is the integrators' own error), and since all gains stay between 0 and 1, nothing can run away.

    In sums of two products the one that is ready last stands first: compilers make a fused multiply-add of that one, and these
    loops are as fast as their longest chain of operations. */

namespace stsynth
{
namespace
{
using namespace st::dsp;
using Complex = std::complex<double>;

constexpr double pictureRate = 96000.0;                         // responseDb() shows the filter at this rate: 48 kHz, 2x
constexpr double fadeSeconds = 0.005;                           // one kind into another
constexpr double fastest = 5000.0;                              // octaves per second a cutoff can travel: from end to end in 2 ms, without a click

inline double cube (double x) noexcept { return x * x * x; }
inline double dbGain (double db) noexcept { return std::exp (db * 0.11512925464970228); }
/** Where a bilinear integrator puts the frequency w (radians per sample), with g = tan (cutoff / 2): j tan (w / 2) / g. */
inline Complex place (double w, double g) noexcept { return { 0.0, std::tan (0.5 * juce::jmin (w, 3.1)) / g }; }

/** Straight line from the last chunk's number to this one's. */
template <bool moving, class Number> inline Number at (Number from, Number to, Number t) noexcept { if constexpr (moving) return from + t * (to - from); else return to; }

/** Two sides' numbers as one Set. Both are nothing but numbers, in the same order. */
template <class Set, class One> void join (const One& left, const One& right, Set& s) noexcept
{
    constexpr size_t count = sizeof (One) / sizeof (double);
    static_assert (sizeof (Set) == count * sizeof (Double2));
    double l[count], r[count];
    Double2 both[count];
    std::memcpy (l, &left, sizeof (l));
    std::memcpy (r, &right, sizeof (r));
    for (size_t i = 0; i < count; ++i) both[i] = pair (l[i], r[i]);
    std::memcpy (&s, both, sizeof (s));
}

/** What bilinear integrators lose towards half the sample rate, given back by zeros: a pole 1 / (1 + s) becomes
    (1 + air s) / (1 + s), as loud as the analogue one between a quarter of the sample rate and the top. */
double airOf (double w0, double g) noexcept
{
    const double w = juce::jlimit (0.5 * juce::MathConstants<double>::pi, 3.0, 0.5 * (w0 + juce::MathConstants<double>::pi));
    const double t = std::tan (0.5 * w) / g, a = w / w0;
    return std::sqrt (juce::jmax (0.0, ((1.0 + t * t) / (1.0 + a * a) - 1.0) / (t * t)));
}

/** Height of a resonance over the flat filter, resonance 0..1 -> gain: 16 dB in the middle, 46 dB at the end. */
inline double peakGain (double reso) noexcept { return dbGain (32.0 * reso + 14.0 * juce::square (juce::square (juce::square (reso)))); }

//==============================================================================
/** Low, high, band, notch, peak: one or two state-variable stages. The poles are the analogue filter's own (e^sT) and the mix of
    the three outputs matches its gain at 0, the cutoff and the top, so the curve does not cramp at high cutoffs.
    The second stage carries the resonance. Its damping grows with the level of the band output towards that of the same filter
    without resonance: a loud peak sings at about the level of the signal, and the lows are never pushed down by it. */
struct StateVariable
{
    template <class Number> struct Stage { Number g, k, high, band, low; };
    template <class Number> struct Numbers { Stage<Number> first, main; Number spare; };        // first: only of kinds with two stages
    using One = Numbers<double>;
    using Set = Numbers<Double2>;
    static bool hasTwo (FilterType t) noexcept { return t == FilterType::low24 || t == FilterType::high24 || t == FilterType::band24; }
    static constexpr double bite = 0.4;                         // how early the damping grows, 1 / level^2

    Double2 a1 {}, a2 {}, b1 {}, b2 {}, loud {};
    void clear() noexcept { *this = {}; }

    enum class Out { low, high, band };
    static Stage<double> matched (Out out, double w, double k, double gain) noexcept
    {
        const double e = std::exp (-0.5 * k * w), lost = -std::expm1 (-0.5 * k * w);
        const double turn = std::sin (0.5 * w * std::sqrt (juce::jmax (0.0, 1.0 - 0.25 * k * k)));
        const double p2 = e * e, atZero = lost * lost + 4.0 * e * turn * turn, atTop = 1.0 + 2.0 * e * (1.0 - 2.0 * turn * turn) + p2;   // denominator at 0 and at half the rate
        const double d = 4.0 / atTop;
        Stage<double> s {};
        s.g = 0.5 * std::sqrt (d * atZero);
        s.k = 0.5 * d * (1.0 - p2) / s.g;
        const double sine = std::sin (0.5 * w), hi = sine * sine, lo = 1.0 - hi;
        const double a0 = atZero * atZero, a1 = atTop * atTop, a2 = -4.0 * p2;
        const double size = a0 * lo + a1 * hi + 4.0 * a2 * lo * hi;             // |denominator|^2 at the cutoff
        if (out == Out::low)
        {
            const double top = std::sqrt (juce::jmax (0.0, (size / (k * k) - a0 * lo) / hi));
            s.low = gain;
            s.high = gain * 0.25 * d * top;
            s.band = gain * 0.25 * d * (atZero + top) / s.g;
        }
        else if (out == Out::high)
        {
            s.low = s.band = 0.0;
            s.high = gain * d * std::sqrt (size) / (4.0 * hi * k);
        }
        else
        {
            const double slope = a1 - a0 + 4.0 * (lo - hi) * a2;
            const double n2 = (size - slope * hi) / (4.0 * hi * hi), n1 = juce::jmax (0.0, slope + 4.0 * (hi - lo) * n2);
            const double z1 = -0.5 * std::sqrt (n1), z0 = 0.5 * (std::sqrt (juce::jmax (0.0, n2 + z1 * z1)) - z1);
            s.low = 0.0;
            s.high = gain * -0.5 * d * z1;
            s.band = gain * 0.5 * d * (2.0 * z0 + z1) / s.g;
        }
        return s;
    }
    static Stage<double> plain (double w, double k, double band) noexcept
    {
        const double wide = w / std::sin (w);                   // keeps the bandwidth
        return { std::tan (0.5 * w), k * wide, 1.0, band * wide, 1.0 };
    }

    static One design (FilterType type, double hz, double reso, double, double fs) noexcept
    {
        const double w = juce::MathConstants<double>::twoPi * hz / fs, peak = peakGain (reso), loud = 1.25 * std::pow (peak, 0.75);     // of a band: narrower is louder, or it would vanish
        constexpr double flat = 1.4142135623730951, flatA = 1.8477590650225735, flatB = 0.7653668647301796;    // Butterworth, 2 and 4 poles
        One s {};
        auto main = [&] (Out o, double k, double gain) { s.main = matched (o, w, k / peak, gain); s.spare = k - k / peak; };
        if (type == FilterType::low24 || type == FilterType::high24)
        {
            const auto out = type == FilterType::low24 ? Out::low : Out::high;
            s.first = matched (out, w, flatA, 1.0);
            main (out, flatB, 1.0);
        }
        else if (type == FilterType::band24)
        {
            s.first = matched (Out::band, w, 1.5 / std::pow (peak, 0.25), 1.0);
            main (Out::band, 1.5, loud);
        }
        else if (type == FilterType::low12)  main (Out::low, flat, 1.0);
        else if (type == FilterType::high12) main (Out::high, flat, 1.0);
        else if (type == FilterType::band12) main (Out::band, 1.8, loud);
        else if (type == FilterType::notch)  s.main = plain (w, 2.0 * dbGain (-24.0 * reso), 0.0);
        else { s.main = plain (w, 1.0 / peak, 1.0); s.spare = 1.0 - 1.0 / peak; }                       // peak
        return s;
    }
    static Complex response (FilterType type, const One& s, double w) noexcept
    {
        auto one = [w] (const Stage<double>& x) { const auto t = place (w, x.g); return (x.high * t * t + x.band * t + x.low) / (t * t + x.k * t + 1.0); };
        return hasTwo (type) ? one (s.first) * one (s.main) : one (s.main);
    }

    template <bool moving> void run (FilterType type, const Set& from, const Set& to, float* l, float* r, int n) noexcept
    {
        if (hasTwo (type)) go<moving, true> (from, to, l, r, n);
        else               go<moving, false> (from, to, l, r, n);
    }
    template <bool moving, bool two> void go (const Set& from, const Set& to, float* l, float* r, int n) noexcept
    {
        const Set f = from, e = to;                             // copies: vectors behind a reference might lie under the sound, for all the compiler knows
        auto s1 = a1, s2 = a2, m1 = b1, m2 = b2, loud1 = loud;
        const Double2 one = pair (1.0), twice = pair (2.0), biting = pair (bite), step = pair (1.0 / n);
        Double2 t = pair (0.0);
        const Double2 pushA = one / (one + e.first.g * (e.first.g + e.first.k)), perGA = one / e.first.g, perG = one / e.main.g;
        for (int i = 0; i < n; ++i)
        {
            t += step;
            Double2 x = pair (l[i], r[i]);
            if constexpr (two)
            {
                const Double2 g = at<moving> (f.first.g, e.first.g, t), k = at<moving> (f.first.k, e.first.k, t);
                const Double2 band = (moving ? one / (one + g * (g + k)) : pushA) * (s1 + g * (x - s2)), low = s2 + g * band;
                const Double2 high = (band - s1) * (moving ? one / g : perGA);
                s1 = twice * band - s1;
                s2 = (g + g) * band + s2;
                x = at<moving> (f.first.high, e.first.high, t) * high + at<moving> (f.first.band, e.first.band, t) * band + at<moving> (f.first.low, e.first.low, t) * low;
            }
            const Double2 g = at<moving> (f.main.g, e.main.g, t), k = at<moving> (f.main.k, e.main.k, t), more = at<moving> (f.spare, e.spare, t);
            // damping = k + more * level / (1 + level), level = bite * band^2 of one sample ago: the loop does not wait for the division
            const Double2 still = one + g * (g + k);
            const Double2 push = (one + biting * loud1) / (still + ((still + g * more) * biting) * loud1);
            loud1 = m1 * m1;
            const Double2 band = (m1 + g * (x - m2)) * push;
            const Double2 low = m2 + g * band;
            const Double2 high = (band - m1) * (moving ? one / g : perG);
            m1 = twice * band - m1;
            m2 = (g + g) * band + m2;
            const Double2 y = at<moving> (f.main.high, e.main.high, t) * high + at<moving> (f.main.band, e.main.band, t) * band + at<moving> (f.main.low, e.main.low, t) * low;
            l[i] = (float) first (y);
            r[i] = (float) second (y);
        }
        a1 = s1; a2 = s2; b1 = m1; b2 = m2; loud = loud1;
    }
};

//==============================================================================
/** Four one-pole stages, each a transistor pair with its own soft limit, and a loop around them. Below 4 the loop gain rings, above
    it sings by itself. */
struct Ladder
{
    template <class Number> struct Numbers { Number g, k, in, out[5]; };
    using One = Numbers<double>;
    using Set = Numbers<Double2>;
    static constexpr double room = 1.4;                         // level at which a pair bends

    Double2 s[4] {}, before[4] {};                              // before: -1/2 x the states one sample earlier
    void clear() noexcept { *this = {}; }

    static double loop (double reso) noexcept
    {
        return 4.0 * (1.0 - std::pow (1.0 - juce::jmin (1.0, reso / 0.96), 1.6)) + 0.4 * juce::square (juce::jmax (0.0, (reso - 0.88) / 0.12));
    }
    static One design (FilterType, double hz, double reso, double push, double fs) noexcept
    {
        const double w = juce::MathConstants<double>::twoPi * hz / fs;
        One s {};
        s.k = loop (reso);
        // singing, the pairs give way and the corner sinks by 95 cents per unit of loop gain above 4: tuned back
        s.g = std::tan (0.5 * w) * (1.0 + 0.0564 * juce::jmax (0.0, s.k - 4.0));
        const double lows = std::sqrt (1.0 + 0.65 * s.k);       // the loop takes 1 / (1 + k) from the lows: most of it comes back, half before and half behind
        s.in = lows * push;
        const double air = airOf (w, s.g), rest = 1.0 - air;
        double share = lows / push;
        const double times[5] = { 1.0, 4.0, 6.0, 4.0, 1.0 };
        for (int i = 4; i >= 0; --i)
            s.out[i] = share * times[i] * std::pow (rest, i) * std::pow (air, 4 - i);
        return s;
    }
    static Complex response (FilterType, const One& s, double w) noexcept
    {
        const auto pole = 1.0 / (1.0 + place (w, s.g));
        const auto two = pole * pole, sum = s.out[0] + pole * (s.out[1] + pole * (s.out[2] + pole * (s.out[3] + pole * s.out[4])));
        return s.in * sum / (1.0 + s.k * two * two);
    }
    template <bool moving> void run (FilterType, const Set& from, const Set& to, float* l, float* r, int n) noexcept
    {
        const Set f = from, e = to;
        // a pair's gain at v is n / d = (27 + z) / (27 + 9 z), z = (v / room)^2: tanh (v / room) * room / v within 2.5 % up to 3 x room.
        // n and d are times room^2 here, and d = 9 n - 8 * 27 room^2.
        auto s1 = s[0], s2 = s[1], s3 = s[2], s4 = s[3], o1 = before[0], o2 = before[1], o3 = before[2], o4 = before[3];
        auto spark = [] (double k) { return k > 4.0 ? 2.0e-3 : 0.0; };
        if (std::abs (first (s1)) + std::abs (second (s1)) < 1.0e-5) s1 += pair (spark (first (e.k)), spark (second (e.k)));       // something to start singing from
        const Double2 whole = pair (27.0 * room * room), less = pair (-8.0 * 27.0 * room * room), nine = pair (9.0), one = pair (1.0), two = pair (2.0);
        const Double2 ahead = pair (1.5), half = pair (-0.5), step = pair (1.0 / n);
        Double2 t = pair (0.0);
        for (int i = 0; i < n; ++i)
        {
            t += step;
            const Double2 g = at<moving> (f.g, e.g, t), k = at<moving> (f.k, e.k, t);
            const Double2 x = pair (l[i], r[i]) * at<moving> (f.in, e.in, t);
            const Double2 e1 = o1 + ahead * s1, e2 = o2 + ahead * s2, e3 = o3 + ahead * s3, e4 = o4 + ahead * s4, e0 = x - k * e4;
            o1 = half * s1; o2 = half * s2; o3 = half * s3; o4 = half * s4;
            const Double2 n0 = whole + e0 * e0, n1 = whole + e1 * e1, n2 = whole + e2 * e2, n3 = whole + e3 * e3, n4 = whole + e4 * e4;
            const Double2 r0 = nine * n0 + less, r1 = nine * n1 + less, r2 = nine * n2 + less, r3 = nine * n3 + less, r4 = nine * n4 + less;
            const Double2 g9 = g + nine, d1 = g9 * n1 + less, d2 = g9 * n2 + less, d3 = g9 * n3 + less, d4 = g9 * n4 + less;
            // A stage holds y = r / d (s + g c) and passes on its curve c = n / d (s + g c), c from the stage before. So s + g c in front of
            // each is a + b c0, over the product of all d before it: put like this, c0 waits for a single division.
            const Double2 p1 = g * n1, p2 = g * n2, p3 = g * n3, d12 = d1 * d2, d123 = d12 * d3, all = d123 * d4, back = -(k * r4);
            const Double2 a2 = p1 * s1 + d1 * s2, a3 = p2 * a2 + d12 * s3, a4 = p3 * a3 + d123 * s4, b2 = p1 * g, b3 = p2 * b2, b4 = p3 * b3;
            const Double2 c0 = (n0 * (back * a4 + all * x)) / (r0 * all - (n0 * back) * b4);
            const Double2 q1 = one / d1, q12 = q1 * (one / d2), q123 = q12 * (one / d3), q1234 = q123 * (one / d4);
            const Double2 f1 = r1 * q1, f2 = r2 * q12, f3 = r3 * q123, f4 = r4 * q1234;
            const Double2 h1 = f1 * s1, h2 = f2 * a2, h3 = f3 * a3, h4 = f4 * a4, w1 = f1 * g, w2 = f2 * b2, w3 = f3 * b3, w4 = f4 * b4;
            const Double2 y1 = h1 + w1 * c0, y2 = h2 + w2 * c0, y3 = h3 + w3 * c0, y4 = h4 + w4 * c0;
            s1 = (two * w1) * c0 + (two * h1 - s1);
            s2 = (two * w2) * c0 + (two * h2 - s2);
            s3 = (two * w3) * c0 + (two * h3 - s3);
            s4 = (two * w4) * c0 + (two * h4 - s4);
            const Double2 y = at<moving> (f.out[4], e.out[4], t) * y4 + at<moving> (f.out[3], e.out[3], t) * y3 + at<moving> (f.out[2], e.out[2], t) * y2
                                + at<moving> (f.out[1], e.out[1], t) * y1 + at<moving> (f.out[0], e.out[0], t) * c0;
            l[i] = (float) first (y);
            r[i] = (float) second (y);
        }
        s[0] = s1; s[1] = s2; s[2] = s3; s[3] = s4;
        before[0] = o1; before[1] = o2; before[2] = o3; before[3] = o4;
    }
};

//==============================================================================
/** Four capacitors on two strings of diodes: every stage loads the one before, so the knee is lazy and the slope steep. The loop
    is strong and its curve stands in front of everything, so a loud signal takes the resonance away and gives it back as it fades:
    the squelch. It only just does not sing by itself. */
struct Acid
{
    template <class Number> struct Numbers { Number g, k, in, out[5]; };
    using One = Numbers<double>;
    using Set = Numbers<Double2>;
    static constexpr double turn = 0.7071067811865476, limit = 17.0;        // the loop turns by 180 degrees here (x corner of a stage) and sings from there
    static constexpr double room = 1.0;

    Double2 s[4] {}, before[4] {};
    void clear() noexcept { *this = {}; }

    static One design (FilterType, double hz, double reso, double push, double fs) noexcept
    {
        One s {};
        s.k = limit * 0.985 * (1.0 - std::pow (1.0 - reso, 1.8));
        // without resonance the lazy knee would sit three octaves too low: the corner starts higher and comes down to where it sings
        const double w = juce::jmin (2.9, juce::MathConstants<double>::twoPi * hz / fs * (1.0 + 1.7 * cube (1.0 - s.k / limit)));
        s.g = std::tan (0.5 * w) / turn;
        const double lows = 1.0 + 0.8 * s.k;                    // the loop takes 1 / (1 + k) from the lows
        s.in = 0.7 * std::pow (lows, 0.4) * push;               // more in front: tamer resonance, more growl
        // (1 + air p)^4 on the last stage, p = d/dt in units of the corner, written with the stages it is made of
        const double air = airOf (w / turn, s.g);
        double v[5] = { 0.0, 0.0, 0.0, 0.0, 1.0 };              // input, stage 1..4
        for (int i = 0; i < 4; ++i)
        {
            const double d[5] = { v[1], v[2] * 0.5 - v[1], v[1] + 0.5 * v[3] - v[2], 0.5 * (v[2] + v[4]) - v[3], 0.5 * v[3] - v[4] };
            for (int j = 0; j < 5; ++j) v[j] += air * d[j];
        }
        for (int j = 0; j < 5; ++j) s.out[j] = v[j] * lows / s.in;
        return s;
    }
    static Complex response (FilterType, const One& s, double w) noexcept
    {
        const auto p = place (w, s.g);
        const Complex y4 = 1.0, y3 = 2.0 * p + 2.0, y2 = (2.0 * p + 2.0) * y3 - y4, y1 = (2.0 * p + 2.0) * y2 - y3, c0 = (p + 1.0) * y1 - y2;
        const auto x = c0 + s.k;
        return s.in * (s.out[0] * c0 + s.out[1] * y1 + s.out[2] * y2 + s.out[3] * y3 + s.out[4] * y4) / x;
    }
    template <bool moving> void run (FilterType, const Set& from, const Set& to, float* l, float* r, int n) noexcept
    {
        const Set f = from, e = to;
        auto s1 = s[0], s2 = s[1], s3 = s[2], s4 = s[3], o1 = before[0], o2 = before[1], o3 = before[2], o4 = before[3];
        const Double2 whole = pair (27.0 * room * room), less = pair (-8.0 * 27.0 * room * room), nine = pair (9.0), one = pair (1.0), two = pair (2.0);
        const Double2 ahead = pair (1.5), half = pair (-0.5), step = pair (1.0 / n);
        Double2 t = pair (0.0);
        for (int i = 0; i < n; ++i)
        {
            t += step;
            const Double2 g = at<moving> (f.g, e.g, t), h = pair (0.5) * g, k = at<moving> (f.k, e.k, t);
            const Double2 x = pair (l[i], r[i]) * at<moving> (f.in, e.in, t);
            const Double2 e1 = o1 + ahead * s1, e2 = o2 + ahead * s2, e3 = o3 + ahead * s3, e4 = o4 + ahead * s4;
            o1 = half * s1; o2 = half * s2; o3 = half * s3; o4 = half * s4;
            auto bent = [&] (Double2 v) { const Double2 m = whole + v * v; return (h * m) / (less + nine * m); };           // h x gain of a diode pair at v
            const Double2 h1 = bent (e1 - e2), h2 = bent (e2 - e3), h3 = bent (e3 - e4), h4 = bent (e4), g1 = h1 + h1;
            const Double2 e0 = x - k * e4, n0 = whole + e0 * e0, stiff = (less + nine * n0) / n0;
            // y1 (1 + g1) - y2 g1 = s1 + g c0;  -y1 h1 + y2 (1 + h1 + h2) - y3 h2 = s2;  and so on: three diagonals, solved with one
            // division by the products of its corners (j from the top, k from the bottom). Everything is (states) + (share) * c0 again.
            const Double2 h12 = one + h2, m2 = h12 + h1, m3 = h12 + h3, k4 = one + h3 + h4, j1 = one + g1;
            const Double2 h22 = h2 * h2, g1h1 = g1 * h1;
            const Double2 j2 = m2 * j1 - g1h1, j3 = m3 * j2 - h22 * j1, k3 = m3 * k4 - h3 * h3, k2 = m2 * k3 - h22 * k4;
            const Double2 all = j1 * k2 - g1h1 * k3, per = one / all;
            const Double2 e12 = h1 * s1 + j1 * s2, e13 = h2 * e12 + j2 * s3, up3 = h3 * s4 + k4 * s3, up2 = h2 * up3 + k3 * s2;
            const Double2 a1 = g1 * up2 + k2 * s1, a2 = k3 * e12 + (j1 * h2) * up3, a3 = k4 * e13 + (j2 * h3) * s4, a4 = h3 * e13 + j3 * s4;
            const Double2 gh = g * h1, b1 = k2 * g, b2 = k3 * gh, b3 = (k4 * h2) * gh, b4 = (h3 * h2) * gh;
            const Double2 c0 = (x * all - k * a4) / (all * stiff + k * b4);
            const Double2 y1 = (a1 + b1 * c0) * per, y2 = (a2 + b2 * c0) * per, y3 = (a3 + b3 * c0) * per, y4 = (a4 + b4 * c0) * per;
            s1 = two * y1 - s1;
            s2 = two * y2 - s2;
            s3 = two * y3 - s3;
            s4 = two * y4 - s4;
            const Double2 y = at<moving> (f.out[4], e.out[4], t) * y4 + at<moving> (f.out[3], e.out[3], t) * y3 + at<moving> (f.out[2], e.out[2], t) * y2
                                + at<moving> (f.out[1], e.out[1], t) * y1 + at<moving> (f.out[0], e.out[0], t) * c0;
            l[i] = (float) first (y);
            r[i] = (float) second (y);
        }
        s[0] = s1; s[1] = s2; s[2] = s3; s[3] = s4;
        before[0] = o1; before[1] = o2; before[2] = o3; before[3] = o4;
    }
};

//==============================================================================
/** A string: a delay as long as one period of the cutoff (half a period and upside down for `minus`, which leaves the odd harmonics),
    fed back through a gentle low-pass and a very low high-pass. The delay is shorter by what these two take. */
struct Comb
{
    template <class Number> struct Numbers { Number delay[2], back, damp, floor, level; };                   // delay: plus, minus
    using One = Numbers<double>;
    using Set = Numbers<Double2>;
    static constexpr double through = 0.5;                      // share of the delayed sound that is heard directly: the comb without resonance
    static constexpr double lowestHz = 15.0;

    std::vector<float> line;                                    // left, right, left ... ; the first frames once more behind the end
    int size = 0, mask = 0, write = 0, known = 0;               // known: frames behind `write` that are this sound's
    double minus = -1.0, turnStep = 0.0;                        // 0 = plus .. 1 = minus; -1 = nothing played yet
    Double2 low {}, slow {};

    void prepare (double fs)
    {
        size = juce::nextPowerOfTwo ((int) (fs / lowestHz) + kMaxChunk + 8);
        mask = size - 1;
        line.assign ((size_t) (2 * (size + 4)), 0.0f);
        turnStep = 1.0 / (fadeSeconds * fs);
        clear();
    }
    void clear() noexcept { write = known = 0; minus = -1.0; low = slow = {}; }

    static Complex losses (const One& s, double w) noexcept
    {
        const auto z = std::polar (1.0, -w);
        return s.damp / (1.0 - (1.0 - s.damp) * z) * ((1.0 - s.floor) * (1.0 - z) / (1.0 - (1.0 - s.floor) * z));
    }
    static One design (FilterType, double hz, double reso, double, double fs) noexcept
    {
        constexpr double twoPi = juce::MathConstants<double>::twoPi;
        const double w = twoPi * hz / fs;
        One s {};
        s.back = 1.0 - std::pow (10.0, -2.3 * std::pow (reso, 1.8));
        s.damp = 1.0 - std::exp (-twoPi * juce::jmin (0.45, (8000.0 + 6.0 * hz) / fs));
        s.floor = 1.0 - std::exp (-0.004 * w);
        s.level = std::pow (1.0 - s.back, 0.25);
        const double turned = std::arg (losses (s, w));
        s.delay[0] = juce::jmax (1.0, (twoPi + turned) / w);
        s.delay[1] = juce::jmax (1.0, (0.5 * twoPi + turned) / w);
        return s;
    }
    static Complex response (FilterType type, const One& s, double w) noexcept
    {
        const bool isMinus = type == FilterType::combMinus;
        const auto loop = losses (s, w) * std::polar (1.0, -w * s.delay[isMinus ? 1 : 0]) * (isMinus ? -1.0 : 1.0);
        return s.level / (1.0 + through) * (1.0 + through * loop) / (1.0 - s.back * loop);
    }

    /** The line `delay` frames ago, 1 <= delay, between frames by a cubic (a straight line where the cubic would need the future). */
    Double2 tap (double delay) const noexcept
    {
        const int whole = (int) delay;
        const float f = (float) (delay - whole);
        if (whole < 2)
        {
            const float* a = line.data() + 2 * ((write - whole - 1) & mask);
            return pair (a[2] + f * (a[0] - a[2]), a[3] + f * (a[1] - a[3]));
        }
        const float* a = line.data() + 2 * ((write - whole - 2) & mask);
        const float c2 = (f + 1.0f) * f * (f - 1.0f) * (1.0f / 6.0f), c1 = -0.5f * (f + 1.0f) * f * (f - 2.0f);
        const float c0 = 0.5f * (f + 1.0f) * (f - 1.0f) * (f - 2.0f), cm = f * (f - 1.0f) * (f - 2.0f) * (-1.0f / 6.0f);
        const Float4 y = load4 (a) * firstPairs (four (c2), four (c1)) + load4 (a + 4) * firstPairs (four (c0), four (cm));
        Double2 lo, hi;
        widen (y + swapHalves (y), lo, hi);
        return lo;
    }
    void put (Double2 x) noexcept
    {
        const float a = (float) first (x), b = (float) second (x);
        float* p = line.data() + 2 * write;
        p[0] = a; p[1] = b;
        if (write < 4) { p[2 * size] = a; p[2 * size + 1] = b; }
        write = (write + 1) & mask;
    }
    /** Silence as far back as this chunk will look: a new note need not clear the whole line. */
    void reach (double delay) noexcept
    {
        const int need = juce::jmin (size - 1, (int) delay + 4);
        for (; known < need; ++known)
        {
            const int i = (write - known - 1) & mask;
            line[(size_t) (2 * i)] = line[(size_t) (2 * i + 1)] = 0.0f;
            if (i < 4) line[(size_t) (2 * (i + size))] = line[(size_t) (2 * (i + size) + 1)] = 0.0f;
        }
    }

    template <bool moving> void run (FilterType type, const Set& from, const Set& to, float* l, float* r, int n) noexcept
    {
        const Set f = from, e = to;
        const bool toMinus = type == FilterType::combMinus;
        const double goal = toMinus ? 1.0 : 0.0;
        if (minus < 0.0) minus = goal;
        // a tap that moves by more than a quarter frame per frame is not played faster, it cross-fades to where it goes
        struct Way { double from, to; bool jumps; };
        auto way = [n] (double a, double b) { return Way { a, b, std::abs (b - a) > 0.25 * n }; };
        const Way ways[2][2] = { { way (first (f.delay[0]), first (e.delay[0])), way (second (f.delay[0]), second (e.delay[0])) },
                                 { way (first (f.delay[1]), first (e.delay[1])), way (second (f.delay[1]), second (e.delay[1])) } };       // plus, minus: left, right
        const bool alike = juce::exactlyEqual (ways[0][0].from, ways[0][1].from) && juce::exactlyEqual (ways[0][0].to, ways[0][1].to);
        reach (juce::jmax (ways[0][0].from, ways[0][0].to, ways[0][1].from, ways[0][1].to));
        const double step = 1.0 / n;
        double t = 0.0;
        for (int i = 0; i < n; ++i)
        {
            t += step;
            auto place = [&] (const Way& w)
            {
                if constexpr (! moving) return tap (w.to);
                else if (w.jumps)       return pair (1.0 - t) * tap (w.from) + pair (t) * tap (w.to);
                else                    return tap (at<true> (w.from, w.to, t));
            };
            auto read = [&] (int which) { const Double2 x = place (ways[which][0]); return alike ? x : pair (first (x), second (place (ways[which][1]))); };
            Double2 v {};
            if (! juce::exactlyEqual (minus, goal)) minus = toMinus ? juce::jmin (1.0, minus + turnStep) : juce::jmax (0.0, minus - turnStep);
            if (minus < 1.0) v = pair (1.0 - minus) * read (0);
            if (minus > 0.0) v = v - pair (minus) * read (1);
            const Double2 now = pair (t);
            low += at<moving> (f.damp, e.damp, now) * (v - low);
            slow += at<moving> (f.floor, e.floor, now) * (low - slow);
            v = low - slow;
            const Double2 level = at<moving> (f.level, e.level, now);
            const Double2 z = (v * v) * (pair (0.5) * level * level);        // the loop bends where the output gets loud
            v = v * (pair (27.0) + z) / (pair (27.0) + pair (9.0) * z);
            const Double2 x = pair (l[i], r[i]) + at<moving> (f.back, e.back, now) * v;
            put (x);
            const Double2 y = (x + pair (through) * v) * (level * pair (1.0 / (1.0 + through)));
            l[i] = (float) first (y);
            r[i] = (float) second (y);
        }
        known = juce::jmin (size - 1, known + n);
    }
};

//==============================================================================
/** Four formants side by side that move through a, e, i, o, u while the cutoff goes from 20 Hz to 20 kHz. */
struct Vowel
{
    struct One { Float4 g, k, band, high; };                    // a lane per formant
    struct Set { One left, right; };
    struct Voice { float hz[4], db[4]; };                       // where they are, how loud they are for a saw

    Float4 s1[2] {}, s2[2] {};                                  // per channel
    void clear() noexcept { *this = {}; }

    static One design (FilterType, double hz, double reso, double, double fs) noexcept
    {
        static constexpr Voice voices[5] = { { { 750, 1150, 2600, 3500 }, { 14, 10, -4, -12 } },
                                             { { 430, 2000, 2650, 3500 }, { 11, 6, 0, -13 } },
                                             { { 290, 2250, 2950, 3600 }, { 11, 4.5, 0, -11 } },
                                             { { 450, 850, 2550, 3400 }, { 12, 5.5, -10, -18 } },
                                             { { 320, 720, 2400, 3300 }, { 11.5, 3.5, -13, -21 } } };
        static constexpr float widths[4] = { 80, 100, 140, 200 };               // Hz at half resonance
        const float x = 4.0f * juce::jlimit (0.0f, 1.0f, (float) std::log (hz * 0.05) * 0.14476482730108395f);       // 20 Hz..20 kHz
        const int i = juce::jmin (3, (int) x);
        const float part = x - (float) i, mix = part * part * (3.0f - 2.0f * part);         // rests at every vowel for a moment
        const float wide = std::pow (10.0f, 0.45f - 0.95f * (float) reso);
        const Float4 low = load4 (voices[i].hz), centre = low * quickExp (four (mix) * quickLog (load4 (voices[i + 1].hz) / low));
        const Float4 db = load4 (voices[i].db) + four (mix) * (load4 (voices[i + 1].db) - load4 (voices[i].db));
        const Float4 a = centre * four ((float) (juce::MathConstants<double>::pi / fs)), a2 = a * a;
        One s;
        s.g = a * (four (1.0f) + a2 * (four (1.0f / 3.0f) + a2 * (four (2.0f / 15.0f) + a2 * four (17.0f / 315.0f))));      // tan
        s.k = load4 (widths) * four (wide) / centre;
        constexpr float signs[4] = { 1.0f, -1.0f, 1.0f, -1.0f };               // neighbours would cancel between their peaks otherwise
        s.band = load4 (signs) * quickDbToGain (db) * s.k * four (1.0f / std::sqrt (wide));
        s.high = s.band * a * four (0.8f);                      // the top that bilinear integrators lose
        return s;
    }
    static Complex response (FilterType, const One& s, double w) noexcept
    {
        Complex sum;
        for (int i = 0; i < 4; ++i)
        {
            const auto p = place (w, lane (s.g, i));
            sum += p * ((double) lane (s.band, i) + (double) lane (s.high, i) * p) / (p * p + (double) lane (s.k, i) * p + 1.0);
        }
        return sum;
    }
    template <bool moving> void run (FilterType, const Set& from, const Set& to, float* l, float* r, int n) noexcept
    {
        const Set f = from, e = to;
        Float4 a1 = s1[0], a2 = s2[0], b1 = s1[1], b2 = s2[1];
        const Float4 one = four (1.0f), twice = four (2.0f);
        struct Now { One x; Float4 push; };
        auto ready = [one] (const One& x) { return Now { x, one / (one + x.g * (x.g + x.k)) }; };
        auto wayOf = [] (const One& a, const One& b) { return One { b.g - a.g, b.k - a.k, b.band - a.band, b.high - a.high }; };
        auto along = [] (const One& a, const One& way, Float4 t) { return One { a.g + t * way.g, a.k + t * way.k, a.band + t * way.band, a.high + t * way.high }; };
        const One wayL = wayOf (f.left, e.left), wayR = wayOf (f.right, e.right);
        Now p = ready (e.left), q = ready (e.right);
        const float step = 1.0f / (float) n;
        for (int i = 0; i < n; ++i)
        {
            if constexpr (moving)
            {
                const Float4 t = four ((float) (i + 1) * step);
                p = ready (along (f.left, wayL, t));
                q = ready (along (f.right, wayR, t));
            }
            const Float4 x = four (l[i]), y = four (r[i]);
            const Float4 ab = p.push * (a1 + p.x.g * (x - a2)), al = a2 + p.x.g * ab, bb = q.push * (b1 + q.x.g * (y - b2)), bl = b2 + q.x.g * bb;
            a1 = twice * ab - a1; a2 = (p.x.g + p.x.g) * ab + a2;
            b1 = twice * bb - b1; b2 = (q.x.g + q.x.g) * bb + b2;
            l[i] = sum (p.x.band * ab + p.x.high * (x - p.x.k * ab - al));
            r[i] = sum (q.x.band * bb + q.x.high * (y - q.x.k * bb - bl));
        }
        s1[0] = a1; s2[0] = a2; s1[1] = b1; s2[1] = b2;
    }
};
inline void join (const Vowel::One& left, const Vowel::One& right, Vowel::Set& s) noexcept { s = { left, right }; }

//==============================================================================
/** Eight all-pass stages around the cutoff with feedback: four notches, and between them peaks that grow with the resonance. */
struct Phaser
{
    template <class Number> struct Numbers { Number turn, back, level; };       // turn = 1 + a, a the coefficient of the all-passes
    using One = Numbers<double>;
    using Set = Numbers<Double2>;
    Double2 s[8] {}, last {};
    void clear() noexcept { *this = {}; }

    static One design (FilterType, double hz, double reso, double, double fs) noexcept
    {
        const double g = std::tan (juce::MathConstants<double>::pi * hz / fs);
        One s {};
        s.turn = 2.0 * g / (1.0 + g);
        s.back = 0.9 * (1.0 - std::pow (1.0 - reso, 1.5));
        s.level = 0.6 * std::pow (1.0 - s.back, 0.45);
        return s;
    }
    static Complex response (FilterType, const One& s, double w) noexcept
    {
        const auto p = place (w, s.turn / (2.0 - s.turn));
        auto turn = (1.0 - p) / (1.0 + p);
        turn *= turn; turn *= turn; turn *= turn;
        return s.level * (1.0 + turn) / (1.0 - s.back * turn);
    }
    template <bool moving> void run (FilterType, const Set& from, const Set& to, float* l, float* r, int n) noexcept
    {
        const Set f = from, e = to;
        Double2 z[8];
        for (int j = 0; j < 8; ++j) z[j] = s[j];
        auto y = last;
        const Double2 one = pair (1.0), step = pair (1.0 / n);
        Double2 t = pair (0.0);
        for (int i = 0; i < n; ++i)
        {
            // one stage: out = a in + (1 - a) z, z' = (1 + a) in - a z
            t += step;
            const Double2 a = at<moving> (f.turn, e.turn, t) - one, aa = a * a, a4 = aa * aa, back = at<moving> (f.back, e.back, t), b = one - a, c = one + a;
            const Double2 r0 = b * (z[1] + a * z[0]), r1 = b * (z[3] + a * z[2]), r2 = b * (z[5] + a * z[4]), r3 = b * (z[7] + a * z[6]);     // what two stages add
            const Double2 rest = a4 * (r1 + aa * r0) + (r3 + aa * r2);
            const Double2 bent = one + pair (0.06) * (y * y);                   // the loop gives way when it gets loud
            const Double2 u = (pair (l[i], r[i]) * bent + back * rest) * (one / (bent - back * a4 * a4));
            Double2 v = u;
            auto two = [&] (Double2& p, Double2& q, Double2 add)
            {
                const Double2 mid = a * v + b * p;
                p = c * v - a * p;
                q = c * mid - a * q;
                v = aa * v + add;
            };
            two (z[0], z[1], r0); two (z[2], z[3], r1); two (z[4], z[5], r2); two (z[6], z[7], r3);
            y = v;
            const Double2 sumUp = (u + v) * at<moving> (f.level, e.level, t);
            l[i] = (float) first (sumUp);
            r[i] = (float) second (sumUp);
        }
        for (int j = 0; j < 8; ++j) s[j] = z[j];
        last = y;
    }
};

//==============================================================================
/** A tube in front: up to 30 dB into it, and as loud behind it as before for what a voice has there: a source at its default level,
    -17 dBFS rms. What comes in louder is held back, what comes in softer is lifted. */
struct Tube
{
    static constexpr double most = 30.0;                        // dB
    static constexpr int points = 32;
    static constexpr double usual = 0.245;                      // peak of a saw of that level
    analog::Curve curve = analog::triode (-0.5f, 0.7f);
    float back[points + 2] {};                                  // gain behind, by drive

    Tube() noexcept
    {
        for (int i = 0; i <= points + 1; ++i)
        {
            const double gain = dbGain (most * i / points);
            double mean = 0.0, power = 0.0, dry = 0.0;
            constexpr int n = 256;
            for (int j = 0; j < n; ++j)
            {
                const double x = usual * (2.0 * (j + 0.5) / n - 1.0), y = curve.at ((float) (gain * x));
                mean += y / n; power += y * y / n; dry += x * x / n;
            }
            back[i] = (float) std::sqrt (dry / (power - mean * mean));
        }
    }
    static const Tube& get() noexcept { static const Tube t; return t; }
    float behind (float drive) const noexcept
    {
        const float x = drive * points;
        const int i = juce::jmin (points - 1, (int) x);
        return back[i] + (x - (float) i) * (back[i + 1] - back[i]);
    }
};
struct Drive                                                    // of one side
{
    struct Set { float gain = 1.0f, behind = 1.0f, share = 0.0f, soft = 0.0f; };
    analog::Bend bend;
    float still = 0.0f, slowly = 0.0f;                          // an uneven curve moves the resting point: taken out below 8 Hz
    float past[2] {};
    bool running = false, roomAbove = false;

    void prepare (double fs) noexcept { slowly = analog::approachHz (8.0, fs); roomAbove = fs > 80000.0; }
    /** `again`: another curve follows. What the tube made above 20 kHz would fold back there, so it is averaged away over three samples
        (when oversampled: -1 dB at 10 kHz), which takes 15 to 25 dB off the folding. */
    Set design (float drive, bool again) const noexcept
    {
        const float in = juce::jmin (1.0f, drive * 16.0f);
        return { (float) dbGain (Tube::most * drive), Tube::get().behind (drive), in * in * (3.0f - 2.0f * in), again && roomAbove ? 1.0f : 0.0f };
    }
    void run (const Set& f, const Set& e, float* x, int n) noexcept
    {
        if (f.share + e.share <= 0.0f) { running = false; return; }
        const auto& curve = Tube::get().curve;
        if (! running) { bend.reset (curve); still = past[0] = past[1] = 0.0f; }
        running = true;
        const float step = 1.0f / (float) n;
        // both gains together go in a straight line, or a soft sound would swell half way between two drives
        const float both = f.gain * f.behind, more = e.gain * e.behind - both, gainMore = e.gain - f.gain;
        const bool turned = ! juce::exactlyEqual (gainMore, 0.0f);
        float memory[kMaxChunk + 2], *y = memory + 2;           // the last two samples in front
        memory[0] = past[0];
        memory[1] = past[1];
        for (int i = 0; i < n; ++i) y[i] = x[i] * (f.gain + (float) (i + 1) * step * gainMore);
        bend.run (curve, y, n);
        past[0] = y[n - 2];
        past[1] = y[n - 1];
        if (f.soft + e.soft > 0.0f)
        {
            for (int i = 0; i < n; ++i)
                memory[i] = memory[i + 2] + (f.soft + (float) (i + 1) * step * (e.soft - f.soft)) * (0.25f * memory[i] + 0.5f * memory[i + 1] - 0.75f * memory[i + 2]);
            y = memory;
        }
        float rest[kMaxChunk];
        for (int i = 0; i < n; ++i) rest[i] = still = slowly * y[i] + (1.0f - slowly) * still;
        for (int i = 0; i < n; ++i)
        {
            const float t = (float) (i + 1) * step;
            x[i] += (f.share + t * (e.share - f.share)) * ((y[i] - rest[i]) * (turned ? (both + t * more) / (f.gain + t * gainMore) : e.behind) - x[i]);
        }
    }
};

//==============================================================================
enum class Family { state, ladder, acid, comb, vowel, phaser };
Family familyOf (FilterType t) noexcept
{
    return t == FilterType::ladder ? Family::ladder : t == FilterType::acid ? Family::acid : t == FilterType::vowel ? Family::vowel : t == FilterType::phase ? Family::phaser
         : t == FilterType::combPlus || t == FilterType::combMinus ? Family::comb : Family::state;
}
/** Kinds with a curve of their own that everything goes through. */
inline bool bends (FilterType t) noexcept { const auto f = familyOf (t); return f == Family::ladder || f == Family::acid; }
/** The loops of ladder and acid are driven harder too, by up to 6 dB. */
inline double pushOf (double drive) noexcept { return dbGain (6.0 * drive); }
double usable (double hz, double fs) noexcept { return juce::jlimit (Comb::lowestHz + 1.0, 0.46 * fs, hz); }

/** Settings that can be worked with, left and right. */
struct Sides
{
    float hz[2] {}, reso[2] {}, drive[2] {};
    static bool same (const Sides& a, int i, const Sides& b, int j) noexcept { return juce::exactlyEqual (a.hz[i], b.hz[j]) && juce::exactlyEqual (a.reso[i], b.reso[j]) && juce::exactlyEqual (a.drive[i], b.drive[j]); }
};

/** One kind at work, with what it remembers. */
struct Unit
{
    template <class Kind> struct Held { Kind kind; typename Kind::Set now {}; };
    FilterType type = FilterType::low24;
    bool fresh = true;
    Sides known;                                                // what the sets were worked out for
    Held<StateVariable> state;
    Held<Ladder> ladder;
    Held<Acid> acid;
    Held<Vowel> vowel;
    Held<Phaser> phaser;
    Comb::Set comb {};

    void start (FilterType t, Comb& line) noexcept
    {
        type = t;
        fresh = true;
        switch (familyOf (t))
        {
            case Family::state:  state.kind.clear(); break;
            case Family::ladder: ladder.kind.clear(); break;
            case Family::acid:   acid.kind.clear(); break;
            case Family::comb:   line.clear(); break;
            case Family::vowel:  vowel.kind.clear(); break;
            case Family::phaser: phaser.kind.clear(); break;
        }
    }
    template <class Kind> void glide (Kind& kind, typename Kind::Set& now, const Sides& p, double fs, float* l, float* r, int n) noexcept
    {
        if (fresh || ! Sides::same (p, 0, known, 0) || ! Sides::same (p, 1, known, 1))
        {
            auto design = [&] (int side) { return Kind::design (type, usable (p.hz[side], fs), p.reso[side], pushOf (p.drive[side]), fs); };
            const auto left = design (0);
            typename Kind::Set next;
            join (left, Sides::same (p, 0, p, 1) ? left : design (1), next);
            if (! fresh) { kind.template run<true> (type, now, next, l, r, n); now = next; return; }
            now = next;
        }
        kind.template run<false> (type, now, now, l, r, n);
    }
    void run (const Sides& p, Comb& line, double fs, float* l, float* r, int n) noexcept
    {
        switch (familyOf (type))
        {
            case Family::state:  glide (state.kind, state.now, p, fs, l, r, n); break;
            case Family::ladder: glide (ladder.kind, ladder.now, p, fs, l, r, n); break;
            case Family::acid:   glide (acid.kind, acid.now, p, fs, l, r, n); break;
            case Family::comb:   glide (line, comb, p, fs, l, r, n); break;
            case Family::vowel:  glide (vowel.kind, vowel.now, p, fs, l, r, n); break;
            case Family::phaser: glide (phaser.kind, phaser.now, p, fs, l, r, n); break;
        }
        fresh = false;
        known = p;
    }
};
} // namespace

//==============================================================================
struct VoiceFilter::Impl
{
    double fs = 96000.0;
    Unit units[2];
    int active = 0;
    double leaving = 0.0;                                       // share of the kind before, 0 = it is gone
    bool fresh = true;
    Comb comb;                                                  // one line: a comb never fades into a comb, it turns its sign
    struct Side { Drive drive; Drive::Set driven; float mix = 1.0f, cutoff = 1000.0f; };
    Side sides[2];
};

VoiceFilter::VoiceFilter() : impl (std::make_unique<Impl>()) { Tube::get(); }
VoiceFilter::~VoiceFilter() = default;

void VoiceFilter::prepare (double oversampledRate)
{
    impl->fs = oversampledRate;
    impl->comb.prepare (oversampledRate);
    for (auto& s : impl->sides) s.drive.prepare (oversampledRate);
    reset();
}

void VoiceFilter::reset() noexcept
{
    impl->fresh = true;
    impl->leaving = 0.0;
}

void VoiceFilter::process (const Params& onLeft, const Params& onRight, float* left, float* right, int n) noexcept
{
    auto& m = *impl;
    jassert (n <= kMaxChunk);
    if (n <= 0 || n > kMaxChunk || m.comb.size == 0) return;
    const FastNoDenormals guard;
    const Params* const given[2] = { &onLeft, &onRight };
    float* const io[2] = { left, right };
    const auto type = onLeft.type;
    if (m.fresh) m.units[m.active].start (type, m.comb);

    // what goes into the filter at the end of this chunk
    auto unit = [] (float x, float otherwise) { return std::isfinite (x) ? juce::jlimit (0.0f, 1.0f, x) : otherwise; };
    Sides p;
    float mix[2];
    for (int c = 0; c < 2; ++c)
    {
        auto& side = m.sides[c];
        p.hz[c] = std::isfinite (given[c]->cutoffHz) ? (float) usable (given[c]->cutoffHz, m.fs) : side.cutoff;
        p.reso[c] = unit (given[c]->resonance, 0.0f);
        p.drive[c] = unit (given[c]->drive, 0.0f);
        mix[c] = unit (given[c]->mix, 1.0f);
        if (m.fresh)
        {
            side.driven = side.drive.design (p.drive[c], bends (type));
            side.drive.running = false;
            side.mix = mix[c];
            side.cutoff = p.hz[c];
        }
        if (! juce::exactlyEqual (side.cutoff, p.hz[c]))
        {
            const auto far = (float) std::exp2 (fastest * n / m.fs);
            side.cutoff = p.hz[c] = juce::jlimit (side.cutoff / far, side.cutoff * far, p.hz[c]);
        }
    }
    m.fresh = false;

    auto* now = &m.units[m.active];
    if (now->type != type)
    {
        if (familyOf (now->type) == Family::comb && familyOf (type) == Family::comb) now->type = type;
        else if (m.leaving <= 0.0)                              // a change during a change waits for its turn
        {
            m.active ^= 1;
            now = &m.units[m.active];
            now->start (type, m.comb);
            m.leaving = 1.0;
        }
    }

    float dry[2][kMaxChunk], old[2][kMaxChunk];
    bool blend[2];
    for (int c = 0; c < 2; ++c)
    {
        auto& side = m.sides[c];
        blend[c] = side.mix < 1.0f || mix[c] < 1.0f;
        if (blend[c]) std::copy (io[c], io[c] + n, dry[c]);
        const auto driven = side.drive.design (p.drive[c], bends (now->type));
        side.drive.run (side.driven, driven, io[c], n);
        side.driven = driven;
    }

    if (m.leaving > 0.0)
    {
        std::copy (left, left + n, old[0]);
        std::copy (right, right + n, old[1]);
        m.units[m.active ^ 1].run (p, m.comb, m.fs, old[0], old[1], n);
        now->run (p, m.comb, m.fs, left, right, n);
        const double step = 1.0 / (fadeSeconds * m.fs);
        for (int i = 0; i < n; ++i)
        {
            m.leaving = juce::jmax (0.0, m.leaving - step);
            const auto g = (float) (m.leaving * m.leaving * (3.0 - 2.0 * m.leaving));
            left[i] += g * (old[0][i] - left[i]);
            right[i] += g * (old[1][i] - right[i]);
        }
    }
    else now->run (p, m.comb, m.fs, left, right, n);

    for (int c = 0; c < 2; ++c)
    {
        auto& from = m.sides[c].mix;
        const float step = (mix[c] - from) / (float) n;
        if (blend[c]) for (int i = 0; i < n; ++i) io[c][i] = dry[c][i] + (from + (float) (i + 1) * step) * (io[c][i] - dry[c][i]);
        from = mix[c];
    }

    // something broken came in (NaN, infinity): silence instead, and none of it is kept
    Float4 check {};
    float tail = 0.0f;
    int i = 0;
    for (; i + 4 <= n; i += 4) check += (load4 (left + i) + load4 (right + i)) * four (0.0f);
    for (; i < n; ++i) tail += (left[i] + right[i]) * 0.0f;
    if (! std::isfinite (sum (check) + tail))
    {
        std::fill (left, left + n, 0.0f);
        std::fill (right, right + n, 0.0f);
        reset();
    }
}

float VoiceFilter::responseDb (FilterType type, float cutoffHz, float resonance, float mix, float hz) noexcept
{
    const double fs = pictureRate, w = juce::MathConstants<double>::twoPi * juce::jlimit (1.0, 0.49 * fs, (double) hz) / fs;
    const double cutoff = usable (cutoffHz, fs), reso = juce::jlimit (0.0f, 1.0f, resonance);
    auto of = [&] (auto kind) -> Complex { using Kind = decltype (kind); return Kind::response (type, Kind::design (type, cutoff, reso, 1.0, fs), w); };
    Complex h;
    switch (familyOf (type))
    {
        case Family::state:  h = of (StateVariable()); break;
        case Family::ladder: h = of (Ladder()); break;
        case Family::acid:   h = of (Acid()); break;
        case Family::comb:   h = of (Comb()); break;
        case Family::vowel:  h = of (Vowel()); break;
        case Family::phaser: h = of (Phaser()); break;
    }
    return (float) (20.0 * std::log10 (juce::jmax (1.0e-10, std::abs (1.0 - (double) mix + (double) mix * h))));
}

} // namespace stsynth
