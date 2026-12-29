#include "Finish.h"
#include "FxParts.h"

/*  Three layers: what is added to the sound (bump and density), three shelves behind each other (the two bands that listen, and the soft top),
    and a gain that makes up for the loudness all of it costs. Everything is the sound itself plus something that goes to nothing with
    the amount, so there is nothing to cross-fade at 0, and no phase is turned that need not be. */

namespace stsynth
{
using namespace fx;
using sd::Float4;
using sd::four;

namespace
{
constexpr float kNormal = 0.03f;                                // power of a sound at its usual level, for the density
constexpr float kHighest = 1.0e12f;                             // power: no sound, but still a number

/** The two bands that listen, at 35 %: highs above `from` Hz that come nearer to the body than `free` dB are lowered by `share`
    of what is too much, `most` dB at the utmost, from around `turn` Hz on. */
struct Band { float from, free, share, most; double turn; };
constexpr std::array<Band, 2> kBands { { { 6000.0f, -21.0f, 0.68f, 11.0f, 5800.0 }, { 8000.0f, -24.0f, 0.35f, 6.0f, 10500.0 } } };
constexpr float kKnee = 6.0f;                                   // dB

/** Four filters side by side, 12 dB per octave, each with a frequency of its own. */
struct Quad
{
    Float4 k = four (0.0f), a1 = four (0.0f), a2 = four (0.0f), a3 = four (0.0f), s1 = four (0.0f), s2 = four (0.0f);
    Float4 low = four (0.0f), band = four (0.0f), high = four (0.0f);       // band: 1 at its middle

    void set (const std::array<float, 4>& hz, const std::array<float, 4>& q, double fs) noexcept
    {
        float v[4][4];
        for (size_t i = 0; i < 4; ++i)
        {
            const double g = std::tan (sd::kPi * std::min ((double) hz[i], 0.45 * fs) / fs), damping = 1.0 / (double) q[i], a = 1.0 / (1.0 + g * (g + damping));
            v[0][i] = (float) damping; v[1][i] = (float) a; v[2][i] = (float) (g * a); v[3][i] = (float) (g * g * a);
        }
        k = sd::load4 (v[0]); a1 = sd::load4 (v[1]); a2 = sd::load4 (v[2]); a3 = sd::load4 (v[3]);
    }
    void reset() noexcept { s1 = s2 = low = band = high = four (0.0f); }
    void tick (Float4 x) noexcept
    {
        const Float4 v3 = x - s2, v1 = a1 * s1 + a2 * v3, v2 = s2 + a2 * s1 + a3 * v3;
        s1 = v1 + v1 - s1;
        s2 = v2 + v2 - s2;
        low = v2;
        band = k * v1;
        high = x - band - v2;
    }
};

float smooth (float x) noexcept { x = juce::jlimit (0.0f, 1.0f, x); return x * x * (3.0f - 2.0f * x); }
float powerDb (float p) noexcept { return 0.5f * sd::quickGainToDb (p + 1.0e-14f, -300.0f); }
/** What lies above 0, with a knee. */
float above (float db) noexcept
{
    const float t = std::min (std::max (db + 0.5f * kKnee, 0.0f), kKnee);
    return t * t / (2.0f * kKnee) + std::max (db - 0.5f * kKnee, 0.0f);
}
/** Left and right of both halves together, for a cell. */
float firstHalf (Float4 sum) noexcept  { return std::min ((sd::lane (sum, 0) + sd::lane (sum, 1)) * (0.5f / (float) kCell), kHighest); }
float secondHalf (Float4 sum) noexcept { return std::min ((sd::lane (sum, 2) + sd::lane (sum, 3)) * (0.5f / (float) kCell), kHighest); }
}

struct Finish::Impl
{
    void prepare (double r)
    {
        fs = r > 0.0 ? r : 48000.0;
        auto share = [this] (double seconds) { return (float) (1.0 - std::exp (-kCell / (seconds * fs))); };
        levelShare = share (0.012);
        moreShare = share (0.13);
        lessShare = share (0.30);
        attackShare = share (0.002);
        ringShare = share (0.045);
        meanShare = share (0.060);
        earShare = share (0.050);
        louderShare = share (0.05);
        softerShare = share (1.5);
        referenceFall = (float) (12.0 * kCell / fs);
        step = (float) (kCell / (0.025 * fs));
        depthStep = (float) (1.0 / (0.025 * fs));
        peakShare = (float) (1.0 - std::exp (-1.0 / (0.070 * fs)));
        meanOfBent = (float) (1.0 - std::exp (-2.0 * sd::kPi * 12.0 / fs));
        memory = (int) (0.06 * fs);
        rundown = (int) (0.01 * fs);

        highs.set ({ kBands[0].from, kBands[0].from, kBands[1].from, kBands[1].from }, { 0.7071f, 0.7071f, 0.7071f, 0.7071f }, fs);
        lows.set ({ 90.0f, 90.0f, 80.0f, 80.0f }, { 0.7f, 0.7f, 0.6f, 0.6f }, fs);
        mids.set ({ 2000.0f, 2000.0f, 3500.0f, 3500.0f }, { 0.7071f, 0.7071f, 0.6f, 0.6f }, fs);
        ear.set ({ 38.135f, 38.135f, 38.135f, 38.135f }, { 0.5f, 0.5f, 0.5f, 0.5f }, fs);
        const auto c = sd::BiquadCoeffs::design (sd::BiquadType::highShelf, fs, 1681.97, 0.7072, 4.0);
        head = { four ((float) c.b0), four ((float) c.b1), four ((float) c.b2), four ((float) c.a1), four ((float) c.a2) };
        for (size_t b = 0; b < 2; ++b) turn[b] = 1.0 / std::tan (sd::kPi * std::min (kBands[b].turn, 0.45 * fs) / fs);
        reset();
    }

    /** As if nothing had ever sounded. */
    void forget() noexcept
    {
        for (auto* q : { &highs, &lows, &mids, &ear }) q->reset();
        for (auto& s : shelves) s.reset();
        bent = mean = head1 = head2 = sumHighs = sumBody = sumEar = four (0.0f);
        level = {};
        slow = held = {};
        attack = earIn = earOut = loudest = 0.0f;
        attackMean = reference = -200.0f;
        usual = kNormal;
        at = quiet = idle = 0;
        asleep = true;
    }
    void reset() noexcept
    {
        forget();
        off = false;
        depth = peak = 0.0f;
    }

    //==========================================================================
    /** `db` more above the frequency that `t` (cot of half its angle) stands for, half of it there, and no bump beside it. */
    static Section::Set shelf (float db, double t) noexcept
    {
        const double a = (double) sd::quickDbToGain (0.5f * db), w = std::sqrt (a) * t / 0.6, t2 = t * t, n = 1.0 / (t2 + w + a);
        return Section::Set::both ({ a * (a * t2 + w + 1.0) * n, 2.0 * a * (1.0 - a * t2) * n, a * (a * t2 - w + 1.0) * n, 2.0 * (a - t2) * n, (t2 - w + a) * n });
    }
    /** The fixed part: -0.5 dB at 8 kHz and -2.5 at 16 for 35 %, -1.4 and -6 with all of it, at any sample rate. */
    void aimTop (bool jump) noexcept
    {
        if (! jump && juce::exactlyEqual (now, topIsFor)) { shelves[2].hold(); return; }
        topIsFor = now;
        sd::EqBandSpec s;
        s.shape = sd::EqShape::highShelf;
        s.freq = 16000.0;
        s.gainDb = (double) (now * (3.6f * now - 15.6f));
        s.q = 0.6;
        shelves[2].aim (Section::Set::both (now > 0.0f ? sd::eq::designDigital (s, fs).sections[0] : sd::BiquadCoeffs()), jump);
    }

    /** What the last cell was like, and how much of the highs has to go. */
    void listen() noexcept
    {
        const float all = firstHalf (sumHighs), top = secondHalf (sumHighs);
        // the body: half up to 2 kHz, half up to where the highs begin (the filters' powers add up to the whole)
        const float body = 0.5f * (firstHalf (sumBody) + std::max (0.0f, secondHalf (sumBody) - all));
        const float in = firstHalf (sumEar), out = secondHalf (sumEar);
        sumHighs = sumBody = sumEar = four (0.0f);
        level[0] += (all - level[0]) * levelShare;
        level[1] += (top - level[1]) * levelShare;
        level[2] += (body - level[2]) * levelShare;
        earIn += (in - earIn) * earShare;
        earOut += (out - earOut) * earShare;
        if (in > 1.0e-6f) usual += (in - usual) * (in > usual ? louderShare : softerShare);

        // slowly, and in dB: what is there half of the time counts half, however loud it is; what is dying away counts for nothing
        const float bodyDb = powerDb (level[2]), loudDb = std::max (bodyDb, powerDb (level[0]));
        reference = std::max (loudDb, reference - referenceFall);
        const float weight = loudDb < -90.0f ? 0.0f : juce::jlimit (0.0f, 1.0f, (loudDb - reference + 36.0f) / 18.0f);
        for (size_t b = 0; b < 2; ++b)
        {
            const float excess = above (powerDb (level[b]) - bodyDb - kBands[b].free);
            slow[b] += (excess - slow[b]) * (excess > slow[b] ? moreShare : lessShare) * weight;
        }

        // an attack: highs well above where they have just been. For as long as it lasts most of them go through
        attack += (all - attack) * (all > attack ? attackShare : ringShare);
        const float attackDb = powerDb (attack);
        attackMean = std::max (attackMean + (attackDb - attackMean) * meanShare, attackDb - 14.0f);
        const float strength = now * (3.37f - 1.47f * now) * (1.0f - 0.85f * smooth ((attackDb - attackMean - 3.0f) / 8.0f));
        for (size_t b = 0; b < 2; ++b) held[b] += 0.5f * (kBands[b].most * sd::quickTanh (kBands[b].share * slow[b] / kBands[b].most) * strength - held[b]);
    }

    /** Start of a cell. `jump`: nothing has sounded yet. */
    void aim (bool jump) noexcept
    {
        if (! jump)
        {
            now = goal > now ? std::min (goal, now + step) : std::max (goal, now - step);
            listen();
        }
        for (size_t b = 0; b < 2; ++b) shelves[b].aim (shelf (-held[b], turn[b]), jump);
        aimTop (jump);
        bump.aim (sd::quickDbToGain (1.6f * now) - 1.0f, jump);
        // density by how loud it is at the moment against how loud it mostly is, two thirds of the way: presets differ by 20 dB in here
        const float room = std::pow (juce::jlimit (0.02f, 8.0f, kNormal / usual), 0.67f);
        cube.aim (-0.72f * now * room, jump);
        square.aim (0.05f * now * std::sqrt (room), jump);
        const float lost = std::sqrt ((earIn + 1.0e-10f) / (earOut + 1.0e-10f));
        makeup.aim (1.0f + (juce::jlimit (0.6f, 2.5f, lost) - 1.0f) * smooth (10.0f * now), jump);
    }

    void run (float* l, float* r, int n) noexcept
    {
        Float4 in[kCell];
        Double2 x[kCell];
        {
            Quad h = highs, b = lows, m = mids;                 // (so that the compiler keeps them in registers)
            Float4 e = bent, average = mean, sH = sumHighs, sB = sumBody;
            const Float4 averageShare = four (meanOfBent), one = four (1.0f);
            for (int i = 0; i < n; ++i)
            {
                const Double2 both = sd::pair ((double) l[i], (double) r[i]);
                const Float4 dry = sd::narrow (both, both);
                in[i] = dry;
                h.tick (dry);                                   // above 6 kHz | above 8 kHz
                sH += h.high * h.high;
                b.tick (dry);                                   // around 90 Hz | above 80 Hz
                m.tick (sd::joinPairs (sd::swapHalves (b.high), e));    // 80 Hz to 2 kHz | what the curve made of it a sample ago, up to 3.5 kHz
                const Float4 y = m.low, u = y * y;
                sB += sd::joinPairs (u, b.high * b.high);
                // y^2 and y^3 while it is small, never more than two thirds of itself
                const Float4 c = four (cube.at (at + i)), s = four (square.at (at + i));
                e = sd::swapHalves (u * (s + c * y) / (one - four (1.5f) * c * u));
                average += (y - average) * averageShare;
                Double2 rest;
                sd::widen (dry + b.band * four (bump.at (at + i)) + sd::swapHalves (y - average), x[i], rest);
            }
            highs = h; lows = b; mids = m; bent = e; mean = average; sumHighs = sH; sumBody = sB;
        }
        Section::run (shelves, x, n);

        // both as the ear weighs them: what goes in | what comes out
        Quad low = ear;
        const auto c = head;
        Float4 z1 = head1, z2 = head2, sE = sumEar;
        for (int i = 0; i < n; ++i)
        {
            const Float4 out = sd::narrow (x[i], x[i]);
            low.tick (sd::joinPairs (in[i], out));
            const Float4 y = c[0] * low.high + z1;
            z1 = c[1] * low.high - c[3] * y + z2;
            z2 = c[2] * low.high - c[4] * y;
            sE += y * y;
            const float g = makeup.at (at + i);
            l[i] = g * sd::lane (out, 0);
            r[i] = g * sd::lane (out, 1);
        }
        ear = low; head1 = z1; head2 = z2; sumEar = sE;
    }

    void process (float* l, float* r, int n, float warmth) noexcept
    {
        goal = warmth > 0.0f ? std::min (warmth, 1.0f) : 0.0f;
        depthGoal = smooth (5.0f * goal);
        int i = 0;
        if (asleep)
        {
            if (goal <= 0.0f) { off = true; return; }
            auto sounds = [&] (int k) { return ! (std::abs (l[k]) < kQuiet && std::abs (r[k]) < kQuiet); };
            // switched on in the middle of a sound it comes in from nothing. (A sine is 0 now and then; a note that begins has more zeros in front)
            bool running = false;
            for (int k = 0; off && k < std::min (n, 8); ++k) running = running || sounds (k);
            off = false;
            while (! running && i < n && ! sounds (i)) ++i;
            if (i == n) return;
            now = running ? 0.0f : goal;
            if (! running) depth = depthGoal;
            asleep = false;
            wakes = true;
        }
        while (i < n)
        {
            if (at == 0)
            {
                idle = now <= 0.0f && goal <= 0.0f ? idle + kCell : 0;
                if (idle > rundown) { forget(); off = true; return; }
                aim (wakes);
                wakes = false;
            }
            const int m = std::min (n - i, kCell - at);
            loudest = std::max ({ loudest, sd::peakOf (l + i, m), sd::peakOf (r + i, m) });
            run (l + i, r + i, m);
            loudest = std::max ({ loudest, sd::peakOf (l + i, m), sd::peakOf (r + i, m) });
            at += m;
            i += m;
            if (at < kCell) return;
            at = 0;
            quiet = loudest < kQuiet ? quiet + kCell : 0;
            loudest = 0.0f;
            if (quiet > memory) { forget(); peak = 0.0f; process (l + i, r + i, n - i, warmth); return; }     // the next note may begin in the rest
        }
    }

    /** A gain that is there with the peak and goes slowly: the first crest is rounded, the next ones only lowered. */
    void round (float* l, float* r, int n) noexcept
    {
        constexpr float start = 0.70794578f, room = 1.0f - start;       // -3 dBFS, and what is left up to full scale
        if (depth <= 0.0f && depthGoal <= 0.0f) { peak = 0.0f; return; }
        if (peak <= 0.0f && juce::exactlyEqual (depth, depthGoal) && std::max (sd::peakOf (l, n), sd::peakOf (r, n)) <= start) return;
        float p = peak, part = depth;
        for (int i = 0; i < n; ++i)
        {
            const float a = std::max (std::abs (l[i]), std::abs (r[i]));
            part = part < depthGoal ? std::min (depthGoal, part + depthStep) : std::max (depthGoal, part - depthStep);
            p = part > 0.0f ? p - p * peakShare : 0.0f;
            if (a > start) p = std::max (p, 1.0f - (start + room * sd::quickTanh ((a - start) / room)) / a);
            else if (p < 1.0e-5f) p = 0.0f;
            const float g = 1.0f - part * p;
            l[i] *= g;
            r[i] *= g;
        }
        peak = p;
        depth = part;
    }

    double fs = 48000.0;
    float levelShare = 0.0f, moreShare = 0.0f, lessShare = 0.0f, attackShare = 0.0f, ringShare = 0.0f, meanShare = 0.0f, earShare = 0.0f, louderShare = 0.0f, softerShare = 0.0f;    // per cell
    float referenceFall = 0.0f, step = 0.0f;                    // per cell: dB, amount
    float depthStep = 0.0f, peakShare = 0.0f, meanOfBent = 0.0f;                                            // per sample
    std::array<double, 2> turn {};
    int memory = 0, rundown = 0;                                // samples until it may rest: after the sound, after the amount has come to 0

    bool asleep = true, wakes = false, off = false;             // off: the amount was 0 the last time
    float now = 0.0f, goal = 0.0f, topIsFor = -1.0f;            // the amount
    int at = 0, quiet = 0, idle = 0;                            // place in the cell; samples of silence, and at 0
    float loudest = 0.0f;

    Quad highs, lows, mids, ear;
    std::array<Float4, 5> head;                                 // the ear's other filter: b0 b1 b2 a1 a2
    std::array<Section, 3> shelves;
    Float4 bent = four (0.0f), mean = four (0.0f), head1 = four (0.0f), head2 = four (0.0f), sumHighs = four (0.0f), sumBody = four (0.0f), sumEar = four (0.0f);
    std::array<float, 3> level {};                              // powers: the two bands, the body
    std::array<float, 2> slow {}, held {};                      // dB: too much for how long already; what is taken away
    float attack = 0.0f, attackMean = -200.0f, reference = -200.0f, earIn = 0.0f, earOut = 0.0f, usual = kNormal;
    Ramp bump, square, cube, makeup;
    float depth = 0.0f, depthGoal = 0.0f, peak = 0.0f;          // of the rounding: how much of it, and what it takes away (0..1)
};

Finish::Finish() : impl (std::make_unique<Impl>()) {}
Finish::~Finish() = default;
void Finish::prepare (double fs) { impl->prepare (fs); }
void Finish::reset() noexcept { impl->reset(); }
void Finish::process (float* l, float* r, int n, float warmth) noexcept { impl->process (l, r, n, warmth); }
void Finish::round (float* l, float* r, int n) noexcept { impl->round (l, r, n); }
bool Finish::isSilent() const noexcept { return impl->asleep; }
float Finish::getHighsDb() const noexcept { return -impl->held[0]; }
float Finish::getTopDb() const noexcept { return -impl->held[1]; }

} // namespace stsynth
