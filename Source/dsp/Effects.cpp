#include "FxParts.h"
#include "Modulators.h"
#include "Space.h"

/*  The chain: who comes after whom, who is on, and the glides between one setting and the next. The effects are in Fx*.cpp. */

namespace stsynth
{
using namespace fx;

namespace
{
constexpr size_t kValues = (size_t) target::numFxT;
constexpr double kSwitchSeconds = 0.016;                        // on, off or to another place

/** The effects' values on their way: two gentle steps in a row, frequencies and times by ratio. */
struct Glide
{
    std::array<float, kValues> raw {}, goal {}, half {}, now {}, lo {}, hi {};
    std::array<bool, kValues> byRatio {};
    float share = 1.0f;
    bool moving = false;

    void prepare (double fs)
    {
        const auto& ranges = TargetRanges::get();
        for (size_t k = 0; k < kValues; ++k)
        {
            const auto& r = ranges.r[(size_t) target::firstFx + k];
            lo[k] = r.lo;
            hi[k] = r.hi;
            byRatio[k] = r.logarithmic || k == (size_t) target::compAttack || k == (size_t) target::compRelease;
            raw[k] = half[k] = now[k] = std::numeric_limits<float>::quiet_NaN();     // unlike any value: all of them are new
        }
        share = (float) (1.0 - std::exp (-kCell / (0.0035 * fs)));
    }
    void take (const Values& v, Scene& s) noexcept
    {
        for (size_t k = 0; k < kValues; ++k)
        {
            const float x = v[(size_t) target::firstFx + k];
            if (juce::exactlyEqual (x, raw[k])) continue;
            raw[k] = x;
            s.goal[k] = x > lo[k] ? std::min (x, hi[k]) : lo[k];                    // (NaN: the lowest)
            goal[k] = byRatio[k] ? std::log2 (s.goal[k]) : s.goal[k];
            moving = true;
        }
    }
    void step (Scene& s, bool jump) noexcept
    {
        if (! moving) return;
        moving = false;
        for (size_t k = 0; k < kValues; ++k)
        {
            if (juce::exactlyEqual (now[k], goal[k]) && juce::exactlyEqual (half[k], goal[k])) continue;
            half[k] += (goal[k] - half[k]) * share;
            now[k] += (half[k] - now[k]) * share;
            const float close = 1.0e-4f * (byRatio[k] ? 1.0f : hi[k] - lo[k]);
            if (jump || std::isnan (now[k]) || std::abs (goal[k] - now[k]) + std::abs (goal[k] - half[k]) < close)
            {
                half[k] = now[k] = goal[k];
                s.now[k] = s.goal[k];
                continue;
            }
            s.now[k] = byRatio[k] ? std::exp2 (now[k]) : now[k];
            moving = true;
        }
    }
};

/** An effect in its place. `phase` 0..1 is how far it is in: first its input opens, then it takes over from the dry signal. */
struct Place
{
    std::unique_ptr<Unit> unit;
    bool present = false, asleep = true;
    float phase = 0.0f, meter = 0.0f, peak = 0.0f;
    int quiet = 0;                                              // samples since anything went in or came out
    Ramp input, output;

    static float ease (float x) noexcept { x = juce::jlimit (0.0f, 1.0f, x); return x * x * (3.0f - 2.0f * x); }
    void aim (float to, bool jump) noexcept
    {
        phase = to;
        input.aim (ease (to * 4.0f), jump);
        output.aim (ease ((to - 0.25f) / 0.75f), jump);
    }
    bool whole() const noexcept { return output.from >= 1.0f && output.to >= 1.0f; }
};

bool isOrder (const std::array<int, kNumFx>& o) noexcept
{
    int seen = 0;
    for (int f : o) if (f >= 0 && f < kNumFx) seen |= 1 << f;
    return seen == (1 << kNumFx) - 1;
}
/** Which effects have to step out so that the others are in the wanted order already: those that say the least while they are gone. */
int whoMoves (const std::array<int, kNumFx>& from, const std::array<int, kNumFx>& to, int present) noexcept
{
    static constexpr int weight[kNumFx] = { 4, 4, 4, 12, 16, 3, 5, 3 };                      // by Fx: a gap in a tail is what one hears first
    int best = present, least = std::numeric_limits<int>::max();
    for (int out = 0; out < (1 << kNumFx); ++out)
    {
        if ((out & ~present) != 0) continue;
        int cost = 0;
        for (int f = 0; f < kNumFx; ++f) if (out & (1 << f)) cost += weight[f];
        if (cost >= least) continue;
        const int stay = present & ~out;
        size_t a = 0, b = 0;
        bool same = true;
        for (;;)
        {
            while (a < kNumFx && ! (stay & (1 << from[a]))) ++a;
            while (b < kNumFx && ! (stay & (1 << to[b]))) ++b;
            if (a == kNumFx || b == kNumFx) break;
            if (from[a++] != to[b++]) { same = false; break; }
        }
        if (same) { best = out; least = cost; }
    }
    return best;
}
}

struct Effects::Impl
{
    explicit Impl (Effects& o) : owner (o)
    {
        places[(size_t) Fx::drive].unit  = makeDrive();
        places[(size_t) Fx::chorus].unit = makeChorus();
        places[(size_t) Fx::phaser].unit = makePhaser();
        places[(size_t) Fx::delay].unit  = makeDelay();
        places[(size_t) Fx::reverb].unit = makeReverb();
        places[(size_t) Fx::eq].unit     = makeEq();
        places[(size_t) Fx::comp].unit   = makeComp (o.compGainDb);
        places[(size_t) Fx::width].unit  = makeWidth();
    }

    void reset() noexcept
    {
        for (auto& p : places)
        {
            p.unit->reset();
            p.present = false;
            p.asleep = true;
            p.quiet = 0;
            p.meter = p.peak = 0.0f;
            p.aim (0.0f, true);
        }
        at = 0;
        loudest = 0.0f;
        resting = true;
        moves = 0;
        for (auto& l : owner.level) l.store (0.0f, std::memory_order_relaxed);
        owner.compGainDb.store (0.0f, std::memory_order_relaxed);
    }

    /** Start of a cell. */
    void aim (const Settings& s) noexcept
    {
        resting = loudest < kQuiet;
        for (auto& p : places) resting = resting && (! p.present || p.asleep);
        loudest = 0.0f;

        const auto& wanted = s.patch.fxOrder;
        if (wanted == order || ! isOrder (wanted)) { moves = 0; comingFor = -1; }
        else
        {
            int present = 0;
            for (size_t f = 0; f < kNumFx; ++f) if (places[f].present) present |= 1 << f;
            if (wanted != coming || present != comingFor) { moves = whoMoves (order, wanted, present); coming = wanted; comingFor = present; }
            bool ready = true;
            for (size_t f = 0; f < kNumFx; ++f) ready = ready && ((moves & (1 << f)) == 0 || places[f].phase <= 0.0f);
            if (ready || resting) { order = wanted; moves = 0; comingFor = -1; }
        }

        glide.step (scene, resting);
        for (size_t f = 0; f < kNumFx; ++f)
        {
            auto& p = places[f];
            const float goal = s.fxOn[f] && (moves & (1 << f)) == 0 ? 1.0f : 0.0f;
            const bool enters = ! p.present && goal > 0.0f;
            if (! enters && ! p.present) continue;
            if (enters)
            {
                p.unit->reset();
                p.present = p.asleep = true;
                p.quiet = 0;
            }
            if (! s.fxOn[f] && (resting || p.phase <= 0.0f))
            {
                p.aim (0.0f, true);
                p.present = false;                              // from here on it costs nothing
                if (f == (size_t) Fx::comp) owner.compGainDb.store (0.0f, std::memory_order_relaxed);
                continue;
            }
            p.aim (goal > p.phase ? std::min (goal, p.phase + fade) : std::max (goal, p.phase - fade), false);
            if (resting) p.aim (goal, true);
            p.unit->aim (scene, resting || p.asleep);
        }
    }

    void run (float* l, float* r, int n) noexcept
    {
        float before = std::max (sd::peakOf (l, n), sd::peakOf (r, n));
        loudest = std::max (loudest, before);
        for (int f : order)
        {
            auto& p = places[(size_t) f];
            if (! p.present) continue;
            if (p.asleep)
            {
                if (before < kQuiet) { p.unit->skip (n); continue; }
                p.asleep = false;
                p.quiet = 0;
            }
            float inside;
            if (p.whole())
            {
                inside = before;                                // what goes in may come out much later
                p.unit->run (l, r, at, n);
                before = std::max (sd::peakOf (l, n), sd::peakOf (r, n));
                inside = std::max (inside, before);
            }
            else
            {
                float x[2][kCell];
                for (int i = 0; i < n; ++i) { const float g = p.input.at (at + i); x[0][i] = g * l[i]; x[1][i] = g * r[i]; }
                p.unit->run (x[0], x[1], at, n);
                inside = std::max (sd::peakOf (x[0], n), sd::peakOf (x[1], n));
                for (int i = 0; i < n; ++i) { const float g = p.output.at (at + i); l[i] += g * (x[0][i] - l[i]); r[i] += g * (x[1][i] - r[i]); }
                inside = std::max (inside, before);
                before = std::max (sd::peakOf (l, n), sd::peakOf (r, n));
            }
            p.peak = std::max (p.peak, before);
            p.quiet = std::max (inside, before) < kQuiet ? std::min (p.quiet + n, 1 << 30) : 0;
            if (p.quiet > p.unit->memory()) { p.asleep = true; p.unit->sleep(); }
        }
    }

    void process (float* l, float* r, int n, const Settings& s, const Values& v, const Transport& t) noexcept
    {
        glide.take (v, scene);
        scene.driveType = (DriveType) juce::jlimit (0, 6, (int) s.driveType);
        scene.chorusType = (ChorusType) juce::jlimit (0, (int) ChorusType::count - 1, (int) s.chorusType);
        scene.delayType = (DelayType) juce::jlimit (0, (int) DelayType::count - 1, (int) s.delayType);
        scene.reverbType = juce::jlimit (0, (int) ReverbType::count - 1, s.reverbType);
        scene.delaySync = s.delaySync;
        scene.delayBeats = divisionBeats (s.delayDivision);
        scene.bpm = t.bpm;
        bpm.store (t.bpm, std::memory_order_relaxed);
        while (n > 0)
        {
            if (at == 0) aim (s);
            const int m = std::min (n, kCell - at);
            bool any = false;
            for (auto& p : places) any = any || p.present;
            if (any && ! sane (l, r, m)) clean (l, r, m);
            run (l, r, m);
            at = (at + m) % kCell;
            l += m;
            r += m;
            n -= m;
            if (at == 0) for (auto& p : places) { p.meter = std::max (p.peak, p.meter * fall); p.peak = 0.0f; }
        }
        for (size_t f = 0; f < kNumFx; ++f)
            owner.level[f].store (std::min (1.0f, places[f].present ? places[f].meter : 0.0f), std::memory_order_relaxed);
    }

    /** Nothing that isn't a number, and nothing above +36 dBFS, gets into a loop. */
    static bool sane (const float* l, const float* r, int n) noexcept
    {
        int bad = 0;
        for (int i = 0; i < n; ++i) bad |= (int) ! (std::abs (l[i]) <= 64.0f) | (int) ! (std::abs (r[i]) <= 64.0f);
        return bad == 0;
    }
    static void clean (float* l, float* r, int n) noexcept
    {
        for (auto* x : { l, r }) for (int i = 0; i < n; ++i) x[i] = std::isfinite (x[i]) ? juce::jlimit (-64.0f, 64.0f, x[i]) : 0.0f;
    }

    Effects& owner;
    std::array<Place, kNumFx> places;                           // by Fx
    std::array<int, kNumFx> order { 0, 1, 2, 3, 4, 5, 6, 7 }, coming = order;
    int moves = 0, comingFor = -1;                              // bit f: effect f steps out, so that the order can change
    Glide glide;
    Scene scene;
    int at = 0;                                                 // place in the cell
    float fade = 0.05f, fall = 1.0f, loudest = 0.0f;
    bool resting = true;                                        // nothing sounds: whatever is new holds at once
    std::atomic<double> bpm { 120.0 };
};

Effects::Effects() : impl (std::make_unique<Impl> (*this)) {}
Effects::~Effects() = default;

void Effects::prepare (double fs, int)
{
    fs = fs > 0.0 ? fs : 48000.0;
    impl->glide.prepare (fs);
    impl->fade = (float) (kCell / (kSwitchSeconds * fs));
    impl->fall = (float) std::exp (-kCell / (0.13 * fs));       // 20 dB in 0.3 s
    for (auto& p : impl->places) p.unit->prepare (fs);
    impl->reset();
}
void Effects::reset() noexcept { impl->reset(); }

void Effects::process (float* l, float* r, int n, const Settings& s, const Values& v, const Transport& t) noexcept
{
    const sd::FastNoDenormals noDenormals;
    impl->process (l, r, n, s, v, t);
}

void Effects::rest() noexcept { impl->at = 0; impl->loudest = 0.0f; }

bool Effects::isSilent() const noexcept
{
    // (the meters, too, have to have come down: after this nobody may call process() for a while)
    for (auto& p : impl->places) if (p.present && (! p.asleep || p.meter > 0.001f)) return false;
    return true;
}

double Effects::getTailSeconds (const Settings& s) const noexcept
{
    auto value = [&s] (target::FxT t) { return (double) highestValue (s, target::fx (t)); };
    double tail = 0.0;
    if (s.fxOn[(size_t) Fx::chorus]) tail += 0.05;
    if (s.fxOn[(size_t) Fx::phaser]) tail += 0.3;
    if (s.fxOn[(size_t) Fx::delay])
    {
        const double back = juce::jlimit (0.0, 0.995, value (target::delayFeedback) * 0.01);
        const double t = delaySeconds (s.delaySync, divisionBeats (s.delayDivision), impl->bpm.load (std::memory_order_relaxed), value (target::delayTime));
        if (s.delayType == DelayType::cloud) tail += 0.02 + 0.45 * std::min (0.51, t);      // its stages ring on after the beat
        tail += t * (back > 0.001 ? 1.0 + std::log (0.001) / std::log (back) : 1.0);        // 60 dB
    }
    if (s.fxOn[(size_t) Fx::reverb]) tail += 1.15 * value (target::reverbDecay) + 0.001 * value (target::reverbPredelay) + Space::onset (s.reverbType);
    return std::min (tail, 120.0);
}
}
