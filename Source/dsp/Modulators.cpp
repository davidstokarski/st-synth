#include "ModMatrix.h"

namespace stsynth
{

//==============================================================================
void Envelope::start (bool fromCurrent) noexcept
{
    if (! fromCurrent) value = 0.0f;
    stage = Stage::attack;
    from = 0.0f;
    place = value > 0.0f ? -1.0 : 0.0;
}

void Envelope::release() noexcept
{
    if (stage == Stage::idle || stage == Stage::release) return;
    stage = Stage::release;
    from = value;
    place = 0.0;
}

float Envelope::advance (const Times& t, int n) noexcept
{
    double left = (double) n;
    // true: the stage is over, and `left` is what remains of the n samples for the next one
    auto passes = [&] (float ms)
    {
        const double length = (double) ms * 0.001 * sampleRate;
        if (! (length > 1.0e-6)) return true;
        place += left / length;
        if (place < 1.0) return false;
        left = (place - 1.0) * length;
        return true;
    };
    auto enter = [this] (Stage s) { stage = s; place = 0.0; };
    const float sustain = juce::jlimit (0.0f, 1.0f, t.sustain);

    if (stage == Stage::attack)
    {
        if (place < 0.0)        // where on the curve the present value lies: the attack goes on from there, as a charging capacitor would
        {
            const double k = 8.0 * (double) t.curves.attackCurve, v = juce::jlimit (0.0, 1.0, (double) value);
            place = std::abs (k) < 0.008 ? v : std::log1p (v * std::expm1 (k)) / k;
        }
        if (! passes (t.attackMs)) return value = curved ((float) place, t.curves.attackCurve);
        enter (Stage::hold);
    }
    if (stage == Stage::hold)
    {
        value = 1.0f;
        if (! passes (t.holdMs)) return value;
        enter (Stage::decay);
    }
    if (stage == Stage::decay)
    {
        if (! passes (t.decayMs)) return value = 1.0f + (sustain - 1.0f) * curved ((float) place, t.curves.decayCurve);
        enter (Stage::sustain);
    }
    if (stage == Stage::sustain) return value = sustain;
    if (stage == Stage::release)
    {
        if (! passes (t.releaseMs)) return value = from * (1.0f - curved ((float) place, t.curves.releaseCurve));
        enter (Stage::idle);
    }
    return value = 0.0f;
}

//==============================================================================
namespace
{
    constexpr int kSteps = 8, kDriftKnots = 4;      // per round

    float shapeValue (LfoShape shape, const Shape& drawn, std::int64_t round, float x, std::uint32_t seed) noexcept
    {
        switch (shape)
        {
            case LfoShape::drawn:       return juce::jlimit (0.0f, 1.0f, drawn.at (x));
            case LfoShape::sine:        return 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * x);
            case LfoShape::triangle:    return 1.0f - std::abs (2.0f * x - 1.0f);
            case LfoShape::saw:         return 1.0f - x;
            case LfoShape::ramp:        return x;
            case LfoShape::square:      return x < 0.5f ? 1.0f : 0.0f;
            case LfoShape::steps:       return dice (seed, round * kSteps + juce::jlimit (0, kSteps - 1, (int) (x * (float) kSteps)));
            case LfoShape::drift:
            {
                const float at = x * (float) kDriftKnots;
                const int k = juce::jlimit (0, kDriftKnots - 1, (int) at);
                const float t = at - (float) k;
                const auto knot = [&] (int i) { return dice (seed, round * kDriftKnots + k + i); };
                const float a = knot (-1), b = knot (0), c = knot (1), d = knot (2);
                return juce::jlimit (0.0f, 1.0f, b + 0.5f * t * (c - a + t * (2.0f * a - 5.0f * b + 4.0f * c - d + t * (3.0f * (b - c) + d - a))));
            }
            case LfoShape::count:       break;
        }
        return 0.0f;
    }
    bool hasEdges (LfoShape s) noexcept { return s == LfoShape::drawn || s == LfoShape::saw || s == LfoShape::ramp || s == LfoShape::square || s == LfoShape::steps; }
}

void Lfo::start (std::uint32_t s) noexcept { const double rate = sampleRate; *this = Lfo (rate); seed = s; }

float Lfo::shapeAt (LfoShape shape, const Shape& drawn, float x) noexcept { return shapeValue (shape, drawn, 0, juce::jlimit (0.0f, 1.0f, x), 1); }

void Lfo::advance (const Settings::Lfo& s, const Shape& drawn, float rateHz, const Transport& t, double beat, int n) noexcept
{
    const double beats = divisionBeats (s.division);
    const double rounds = s.sync ? t.bpm / (60.0 * beats) : (double) rateHz;                    // per second
    const double ms = 1000.0 * (double) n / sampleRate;
    const double late = juce::jmax (0.0, (double) s.delayMs - age);                             // of the delay, still to come
    age += ms;
    // one that starts with the note waits for its delay; one that runs with the song only stays silent
    if (s.mode == LfoMode::free) phase = s.sync ? beat / beats : phase + ms * 0.001 * rounds;
    else phase += juce::jmax (0.0, ms - late) * 0.001 * rounds;
    if (s.mode == LfoMode::envelope) phase = juce::jmin (phase, 1.0);

    const double since = age - (double) s.delayMs;
    swing = since < 0.0 || (since <= 0.0 && s.delayMs > 0.0f) ? 0.0f : s.riseMs > 0.0f ? (float) juce::jmin (1.0, since / (double) s.riseMs) : 1.0f;

    auto value = [&] (double offset, float* shown)
    {
        const double at = phase + offset;
        double round = std::floor (at);
        float x = (float) (at - round);
        if (s.mode == LfoMode::envelope && at >= 1.0) { round = 0.0; x = 1.0f; }                // the end of the pass, and it stays there
        if (shown != nullptr) *shown = x;
        return shapeValue (s.shape, drawn, (std::int64_t) round, x, seed);
    };
    // Smooth: a share of the round, so that it means the same at every rate. An edge always takes about a millisecond
    const double tau = juce::jmax (0.35 * (double) (s.smooth * s.smooth) / juce::jmax (1.0e-3, rounds), hasEdges (s.shape) ? 0.0007 : 0.0);
    const float take = first || tau < 1.0e-5 ? 1.0f : (float) -std::expm1 (-0.001 * ms / tau);
    const float l = value ((double) s.phase, &shownPhase);
    smoothed[0] = first ? l : smoothed[0] + (l - smoothed[0]) * take;
    if (s.stereo > 0.0f)
    {
        const float r = value ((double) s.phase + 0.5 * (double) s.stereo, nullptr);
        smoothed[1] = first ? r : smoothed[1] + (r - smoothed[1]) * take;
    }
    else smoothed[1] = smoothed[0];
    first = false;
    outL = smoothed[0] * swing;
    outR = smoothed[1] * swing;
}

//==============================================================================
namespace
{
    float share (const ModRoute& r, const SourceValues& v) noexcept
    {
        const float x = v[(size_t) r.source];
        return r.depth * (r.bipolar && ! isNaturallyBipolar (r.source) ? 2.0f * x - 1.0f : x);
    }
    bool isUsable (const ModRoute& r) noexcept
    {
        return r.on && r.source >= 0 && r.source < kNumModSources && r.target >= 0 && r.target < target::count && std::isfinite (r.depth);
    }
}

void modulate (const Settings& s, const SourceValues& v, int first, int last, Values& out) noexcept
{
    for (int t = first; t < last; ++t) out[(size_t) t] = s.base[(size_t) t];
    if (s.patch.numRoutes <= 0) return;
    Values sums;
    std::array<bool, (size_t) target::count> touched {};
    for (int i = 0; i < juce::jmin (kMaxRoutes, s.patch.numRoutes); ++i)
    {
        const auto& r = s.patch.routes[(size_t) i];
        if (! isUsable (r) || r.target < first || r.target >= last) continue;
        const auto t = (size_t) r.target;
        if (! touched[t]) sums[t] = s.norm[t];
        touched[t] = true;
        sums[t] += share (r, v);
    }
    const auto& ranges = TargetRanges::get();
    for (int t = first; t < last; ++t) if (touched[(size_t) t]) out[(size_t) t] = ranges.toPlain (t, sums[(size_t) t]);
}

float modulatedNorm (const Settings& s, const SourceValues& v, int t) noexcept
{
    float x = s.norm[(size_t) t];
    for (int i = 0; i < juce::jmin (kMaxRoutes, s.patch.numRoutes); ++i)
    {
        const auto& r = s.patch.routes[(size_t) i];
        if (r.target == t && isUsable (r)) x += share (r, v);
    }
    return juce::jlimit (0.0f, 1.0f, x);
}

float highestValue (const Settings& s, int t) noexcept
{
    float x = s.norm[(size_t) t];
    bool touched = false;
    for (int i = 0; i < juce::jmin (kMaxRoutes, s.patch.numRoutes); ++i)
    {
        const auto& r = s.patch.routes[(size_t) i];
        if (r.target != t || ! isUsable (r)) continue;
        touched = true;
        if (r.source >= srcMacro && r.source < srcVelocity) { const float m = s.macros[(size_t) (r.source - srcMacro)]; x += r.depth * (r.bipolar ? 2.0f * m - 1.0f : m); }
        else x += r.bipolar || isNaturallyBipolar (r.source) ? std::abs (r.depth) : juce::jmax (0.0f, r.depth);
    }
    return touched ? TargetRanges::get().toPlain (t, x) : s.base[(size_t) t];
}

//==============================================================================
ModMatrix::ModMatrix()
{
    const auto& all = TargetRanges::get();
    for (size_t t = 0; t < (size_t) target::count; ++t)
    {
        const auto& a = all.r[t];
        ranges[t] = a.logarithmic ? Range { a.lo, std::log (a.hi / a.lo), 1.0f, 1 }
                  : juce::approximatelyEqual (a.skew, 1.0f) ? Range { a.lo, a.hi - a.lo, 1.0f, 0 }
                                                            : Range { a.lo, a.hi - a.lo, 1.0f / a.skew, 2 };
    }
}

void ModMatrix::set (const PatchData& p) noexcept
{
    const int count = juce::jlimit (0, kMaxRoutes, p.numRoutes);
    const auto same = [] (const ModRoute& a, const ModRoute& b)
    {
        return a.source == b.source && a.target == b.target && juce::exactlyEqual (a.depth, b.depth) && a.bipolar == b.bipolar && a.on == b.on;
    };
    if (count == numKnown && std::equal (known.begin(), known.begin() + count, p.routes.begin(), same)) return;
    numKnown = count;
    std::copy (p.routes.begin(), p.routes.begin() + count, known.begin());

    used = 0;
    int numTerms = 0, numGroups = 0;
    for (int t = 0; t < target::count; ++t)
    {
        groupAt[(size_t) t] = (std::uint8_t) numGroups;
        const int firstTerm = numTerms;
        for (int i = 0; i < count; ++i)
        {
            const auto& r = known[(size_t) i];
            if (r.target != t || ! isUsable (r)) continue;
            const bool around = r.bipolar && ! isNaturallyBipolar (r.source);
            terms[(size_t) numTerms++] = { r.source, around ? 2.0f * r.depth : r.depth, around ? -r.depth : 0.0f };
            used |= 1u << r.source;
        }
        if (numTerms > firstTerm) groups[(size_t) numGroups++] = { t, firstTerm, numTerms };
    }
    groupAt[(size_t) target::count] = (std::uint8_t) numGroups;
}

bool ModMatrix::hears (int first, int last, std::uint32_t sources) const noexcept
{
    if ((used & sources) == 0) return false;
    for (int k = groupAt[(size_t) first]; k < groupAt[(size_t) last]; ++k)
        for (int i = groups[(size_t) k].first; i < groups[(size_t) k].last; ++i) if ((sources >> terms[(size_t) i].source & 1u) != 0) return true;
    return false;
}

float ModMatrix::sum (const Group& g, const SourceValues& v, const SourceValues& swing) const noexcept
{
    float x = 0.0f;
    for (int i = g.first; i < g.last; ++i)
    {
        const auto& t = terms[(size_t) i];
        x += v[(size_t) t.source] * t.scale + swing[(size_t) t.source] * t.offset;
    }
    return x;
}

float ModMatrix::norm (int t, float knob, const SourceValues& v, const SourceValues& swing) const noexcept
{
    return reaches (t, t + 1) ? juce::jlimit (0.0f, 1.0f, knob + sum (groups[groupAt[(size_t) t]], v, swing)) : knob;
}

float ModMatrix::toPlain (int t, float n) const noexcept
{
    const auto& r = ranges[(size_t) t];
    n = juce::jlimit (0.0f, 1.0f, n);
    if (r.kind == 1) return r.lo * st::dsp::quickExp (r.span * n);
    if (r.kind == 2 && n > 1.0e-30f) n = st::dsp::quickExp (r.power * st::dsp::quickLog (n));
    return r.lo + r.span * n;
}

void ModMatrix::apply (const Values& base, const Values& knobs, const SourceValues& v, const SourceValues& swing, int first, int last, Values& out) const noexcept
{
    std::copy (base.begin() + first, base.begin() + last, out.begin() + first);
    for (int i = groupAt[(size_t) first]; i < groupAt[(size_t) last]; ++i)
    {
        const auto& g = groups[(size_t) i];
        out[(size_t) g.target] = toPlain (g.target, knobs[(size_t) g.target] + sum (g, v, swing));
    }
}

} // namespace stsynth
