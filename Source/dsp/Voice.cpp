#include "Voice.h"

namespace stsynth
{

namespace
{
    constexpr double kSwitchSeconds = 0.005;            // sources and filters that go on or off, routes that change, stolen voices
    constexpr double kEdgeSeconds = 0.001;              // the fastest the amp may rise or fall from nothing to full
    constexpr double kSettleSeconds = 0.008;            // for voices that sound, when the common LFOs begin again
    constexpr float kLoudness = 1.19f;                  // brings one source at its default level to about -18 dBFS rms
    constexpr float kSilence = 1.0e-5f;
    constexpr float kLoopMost = 1.5f;                   // peak of what comes back through a loop: a ring warp in one would grow without end (a steady tone has 0.25 rms)

    /** At most one step further. An x that is no number is at the goal at once. */
    float approach (float x, float goal, float step) noexcept { const float d = goal - x; return d > step ? x + step : d < -step ? x - step : goal; }
    float eased (float x) noexcept { return x * x * (3.0f - 2.0f * x); }

    /** -1..1, a new direction about every 1 / `perSecond` seconds. */
    float slowRandom (std::uint32_t seed, double seconds, double perSecond) noexcept
    {
        const double at = seconds * perSecond;
        const auto k = (std::int64_t) at;
        const float t = (float) (at - (double) k), a = dice (seed, k), b = dice (seed, k + 1);
        return 2.0f * (a + (b - a) * t * t * (3.0f - 2.0f * t)) - 1.0f;
    }

    /** Cutoffs move in octaves. */
    float cutoffBetween (float a, float b, float t) noexcept { return juce::exactlyEqual (a, b) ? b : a * st::dsp::quickExp (t * st::dsp::quickLog (b / a)); }

    /** d += x * gain, the gain on its way from g0 to g1. */
    void add (float* d, const float* x, int n, float g0, float g1) noexcept
    {
        if (juce::exactlyEqual (g0, g1)) { for (int i = 0; i < n; ++i) d[i] += x[i] * g0; return; }
        const float step = (g1 - g0) / (float) n;
        for (int i = 0; i < n; ++i) d[i] += x[i] * (g0 + step * (float) (i + 1));
    }

    float peakOf (const float* x, int n) noexcept
    {
        using namespace st::dsp;
        Float4 m = four (0.0f), next = m;
        int i = 0;
        for (; i + 8 <= n; i += 8) { m = larger (m, magnitude (load4 (x + i))); next = larger (next, magnitude (load4 (x + i + 4))); }
        m = larger (m, next);
        float p = juce::jmax (juce::jmax (lane (m, 0), lane (m, 1)), juce::jmax (lane (m, 2), lane (m, 3)));
        for (; i < n; ++i) p = juce::jmax (p, std::abs (x[i]));
        return p;
    }

    int carrierOf (Warp w) noexcept
    {
        if (w >= Warp::fmA && w <= Warp::fmSub) return (int) w - (int) Warp::fmA;
        if (w >= Warp::ringA && w <= Warp::ringSub) return (int) w - (int) Warp::ringA;
        return Wiring::none;
    }
}

void between (const Flow& a, const Flow& b, float t, Flow& out) noexcept
{
    if (t >= 1.0f) { if (&out != &b) out = b; return; }
    const float* x = a.data();
    const float* y = b.data();
    float* o = out.data();
    for (int i = 0; i < Flow::size(); ++i) o[i] = x[i] + (y[i] - x[i]) * t;
    for (size_t i = 0; i < (size_t) kNumFilters; ++i)
    {
        const auto &p = a.filter[i].side, &q = b.filter[i].side;
        auto& to = out.filter[i].side;
        to[0].cutoffHz = cutoffBetween (p[0].cutoffHz, q[0].cutoffHz, t);
        const bool alike = juce::exactlyEqual (p[0].cutoffHz, p[1].cutoffHz) && juce::exactlyEqual (q[0].cutoffHz, q[1].cutoffHz);
        to[1].cutoffHz = alike ? to[0].cutoffHz : cutoffBetween (p[1].cutoffHz, q[1].cutoffHz, t);
    }
}

//==============================================================================
void Wiring::set (const Settings& s, const ModMatrix& matrix) noexcept
{
    std::uint32_t wide = 0;
    for (int i = 0; i < kNumLfos; ++i) if (s.lfos[(size_t) i].stereo > 0.0f) wide |= 1u << (srcLfo + i);
    for (int i = 0; i < kNumFilters; ++i) apart.filter[(size_t) i] = matrix.hears (target::filter (i, target::cutoff), target::filter (i, target::numPerFilter), wide);
    apart.map = matrix.hears (target::firstBlend, target::firstFx, wide);
    apart.output = matrix.hears (target::outGain, target::outGain + 1, wide);
    apart.voices = matrix.hears (target::firstSource, target::firstEnv, wide);

    audible = 0;
    for (size_t i = 0; i < (size_t) kNumSources; ++i)
    {
        on[i] = s.sources[i].on;
        if (on[i]) audible |= 1u << i;
        carrier[i] = { carrierOf (s.sources[i].warp1), carrierOf (s.sources[i].warp2) };
    }
    on[(size_t) sub] = s.sub.on;

    // whatever feeds something that sounds has to run, and so has what feeds that
    carries.fill (false);
    for (int pass = 0; pass < kNumSources; ++pass)
        for (size_t i = 0; i < (size_t) kNumSources; ++i)
            if (on[i] || carries[i]) for (int c : carrier[i]) if (c != none) carries[(size_t) c] = true;

    std::array<bool, kNumSources> placed {};
    loops = false;
    for (int k = 0; k < kNumSources; ++k)
    {
        auto waits = [&] (size_t i) { for (int c : carrier[i]) if (c != none && c != sub && ! placed[(size_t) c]) return true; return false; };
        int pick = -1;
        for (int i = 0; i < kNumSources && pick < 0; ++i) if (! placed[(size_t) i] && ! waits ((size_t) i)) pick = i;
        for (int i = 0; i < kNumSources && pick < 0; ++i) if (! placed[(size_t) i]) pick = i;       // a ring: somebody has to begin
        const auto p = (size_t) pick;
        for (size_t w = 0; w < 2; ++w)
        {
            const int c = carrier[p][w];
            late[p][w] = c != none && c != sub && ! placed[(size_t) c];
            loops = loops || (late[p][w] && (on[p] || carries[p]));
        }
        placed[p] = true;
        order[(size_t) k] = pick;
    }

    // a filter that is off is not there: what is sent to it goes on to whatever would have come behind it
    const bool f1 = s.filters[0].on, f2 = s.filters[1].on;
    const bool to2 = f2 && s.filters[1].takesOther, to1 = f1 && s.filters[0].takesOther && ! to2;
    auto route = [&] (Route r) -> std::array<float, kNumDests>
    {
        switch (r)
        {
            case Route::filter1: return f1 ? std::array { 1.0f, 0.0f, 0.0f } : to2 ? std::array { 0.0f, 1.0f, 0.0f } : std::array { 0.0f, 0.0f, 1.0f };
            case Route::filter2: return f2 ? std::array { 0.0f, 1.0f, 0.0f } : to1 ? std::array { 1.0f, 0.0f, 0.0f } : std::array { 0.0f, 0.0f, 1.0f };
            case Route::both:    return { f1 ? 1.0f : 0.0f, f2 ? 1.0f : 0.0f, f1 || f2 ? 0.0f : 1.0f };
            case Route::direct:  break;
        }
        return { 0.0f, 0.0f, 1.0f };
    };
    for (size_t i = 0; i < (size_t) kNumSources; ++i) dest[i] = route (s.sources[i].route);
    dest[(size_t) sub] = route (s.sub.route);
    firstFilter = to1 ? 1 : 0;
    toOther = { f1 && to2 ? 1.0f : 0.0f, f2 && to1 ? 1.0f : 0.0f };
    toOut = { f1 && ! to2 ? 1.0f : 0.0f, f2 && ! to1 ? 1.0f : 0.0f };
}

//==============================================================================
void Motion::prepare (double rate) noexcept
{
    for (auto& e : envs) e.prepare (rate);
    for (auto& l : lfos) l.prepare (rate);
}
void Motion::startLfo (int index, std::uint32_t seed, const Lfo* running) noexcept
{
    auto& l = lfos[(size_t) index];
    l.start (seed);
    if (running != nullptr) l.phase = running->phase;
}

//==============================================================================
void Voice::prepare (double r) noexcept
{
    rate = r;
    for (auto& m : motions) m.prepare (r);
    stop();
}

void Voice::begin (const Frame& f, const Start& start) noexcept
{
    current = 0;
    auto& m = motions[0];
    active = held = true;
    silent = false;
    note = start.note; velocity = start.velocity; seed = start.seed; number = start.number; slot = slot0 = start.slot; side = start.side;
    random = dice (seed, 77);
    tailPeak = 1.0f;
    ampNow = 0.0f;

    const bool goesOn = start.goesOnFrom != nullptr && start.goesOnFrom->isActive();
    for (size_t i = 0; i < (size_t) kNumEnvs; ++i)
    {
        if (goesOn) m.envs[i] = start.goesOnFrom->motion().envs[i]; else m.envs[i].reset();
        m.envs[i].start (goesOn);
    }
    for (int i = 0; i < kNumLfos; ++i) m.startLfo (i, reseed (seed, 40 + i), f.s.lfos[(size_t) i].mode == LfoMode::free ? &f.lfos[(size_t) i] : nullptr);
    m.seconds = 0.0;
    m.glideFrom = start.fromPitch; m.glideTo = note;
    m.glidePlace = juce::exactlyEqual (m.glideFrom, m.glideTo) ? 1.0 : 0.0;
    m.pitch = m.glideFrom;
    m.dying = -1.0;
    m.ampHeld = 0.0f;
    m.pressure = f.keyPressure[(size_t) note];
    m.fresh = true;
    m.settling = 0.0f;
    m.swing.fill (1.0f);
    m.sources.fill (0.0f);
    fill (f, m);
    move (f, 0, m, nullptr);
    read (f, 0, m, from);
    m.fresh = false;
    now = to = from;
}

void Voice::moveTo (int newNote, bool glide) noexcept
{
    auto& m = motions[(size_t) current];
    note = newNote;
    held = true;
    m.glideFrom = m.pitch;
    m.glideTo = newNote;
    m.glidePlace = glide ? 0.0 : 1.0;
    if (! glide) m.pitch = newNote;
}

void Voice::release() noexcept
{
    held = false;
    for (auto& e : motions[(size_t) current].envs) e.release();
}

void Voice::fadeOut() noexcept
{
    auto& m = motions[(size_t) current];
    if (m.dying < 0.0) m.dying = 0.0;
    held = false;
    slot = -1;
}

void Voice::lfosRestart() noexcept
{
    auto& m = motions[(size_t) current];
    if (m.seconds <= 0.0) return;                       // began at this very sample
    lfosBefore = { m.sources, m.swing, m.lfoRight };
    m.settling = 1.0f;
}

bool Voice::isOver() const noexcept
{
    const auto& m = motion();
    if (m.dying >= 0.0) return m.dying >= kSwitchSeconds;
    return ! m.envs[0].isActive() && ampNow <= 0.0f;
}

void Voice::plan (const Frame& end) noexcept
{
    auto& m = motions[(size_t) (1 - current)];
    m = motions[(size_t) current];
    from = now;
    amp[0] = ampNow;
    move (end, kChunk, m, amp.data() + 1);
    read (end, kChunk, m, to);
    silent = std::all_of (amp.begin(), amp.end(), [] (float a) { return a <= 0.0f; });
}

void Voice::cut (const Frame& at, int done) noexcept
{
    ampNow = ampAt (done);
    auto& m = motions[(size_t) (1 - current)];
    m = motions[(size_t) current];
    std::array<float, kNumKnots> unused;
    move (at, done, m, unused.data());
    read (at, done, m, to);                 // only for what m keeps: the sound goes on from `now`
    current = 1 - current;
}

void Voice::commit() noexcept
{
    ampNow = amp.back();
    now = to;
    current = 1 - current;
}

const Flow& Voice::moveOn (int end) noexcept
{
    if (end >= kChunk) return to;
    between (from, to, (float) end / (float) kChunk, next);
    return next;
}
void Voice::arrive (int end) noexcept { now = end >= kChunk ? to : next; }

float Voice::ampAt (int sample) const noexcept
{
    const int k = juce::jlimit (0, kNumKnots - 1, sample / kKnot);
    return amp[(size_t) k] + (amp[(size_t) k + 1] - amp[(size_t) k]) * ((float) (sample - k * kKnot) / (float) kKnot);
}

void Voice::addTo (float* left, float* right, const Scratch& x, int start, int end, int factor) const noexcept
{
    for (int at = start; at < end;)
    {
        const int stop = juce::jmin (end, (at / kKnot + 1) * kKnot), n = (stop - at) * factor, offset = (at - start) * factor;
        const float a = ampAt (at), b = ampAt (stop);
        if (a > 0.0f || b > 0.0f)
        {
            add (left + offset, x.out[0] + offset, n, a, b);
            add (right + offset, x.out[1] + offset, n, a, b);
        }
        at = stop;
    }
}

//==============================================================================
void Voice::fill (const Frame& f, Motion& m) const noexcept
{
    auto& v = m.sources;
    std::copy (f.common.begin() + srcMacro, f.common.begin() + srcVelocity, v.begin() + srcMacro);
    v[srcVelocity] = velocityCurve (velocity, f.s.voice.curve);
    v[srcNote] = juce::jlimit (-1.0f, 1.0f, (float) (m.pitch - 60.0) / 60.0f);
    v[srcWheel] = f.common[srcWheel];
    v[srcPressure] = juce::jmax (f.common[srcPressure], m.pressure);
    v[srcRandom] = random;
    v[srcBend] = f.common[srcBend];
}

/** Everything that has a time of its own goes on by n samples. */
void Voice::move (const Frame& f, int n, Motion& m, float* knots) noexcept
{
    const auto& s = f.s;
    const double seconds = (double) n / f.rate;
    f.matrix.apply (f.base, f.knobs, m.sources, m.swing, target::firstEnv, target::firstBlend, values);     // times and rates follow what was last read

    // with drift no two notes have the same envelope: each is a little faster or slower as a whole, and each stage by itself
    const float drift = s.voice.drift, stretch = 0.22f * (2.0f * dice (seed, 1) - 1.0f);
    for (int e = 0; e < kNumEnvs; ++e)
    {
        auto at = [&] (target::EnvT t) { return values[(size_t) target::env (e, t)]; };
        auto off = [&] (int stage) { return drift > 0.0f ? (float) st::dsp::quickExp2 ((double) (drift * (stretch + 0.16f * (2.0f * dice (seed, 100 + 4 * e + stage) - 1.0f)))) : 1.0f; };
        const Envelope::Times times { at (target::attack) * off (0), at (target::hold), at (target::decay) * off (1), at (target::sustain) * 0.01f,
                                      at (target::release) * off (2), s.envs[(size_t) e] };
        auto& env = m.envs[(size_t) e];
        if (e > 0 || n == 0) { m.sources[(size_t) (srcEnv + e)] = env.advance (times, n); continue; }

        const float level = 1.0f - s.voice.velocityToLevel * (1.0f - m.sources[srcVelocity]);
        m.velocityGain = approach (m.velocityGain, level * level, (float) (seconds / kSwitchSeconds));
        for (int done = 0, k = 0; done < n; ++k)
        {
            const int len = juce::jmin (kKnot, n - done);
            const double part = (double) len / f.rate;
            m.ampHeld = approach (m.ampHeld, env.advance (times, len), (float) (part / kEdgeSeconds));
            float fade = 1.0f;
            if (m.dying >= 0.0)
            {
                m.dying += part;
                const float x = (float) juce::jmax (0.0, 1.0 - m.dying / kSwitchSeconds);
                fade = x * x * (3.0f - 2.0f * x);
            }
            knots[k] = m.ampHeld * m.velocityGain * fade * kLoudness;
            done += len;
        }
        m.sources[srcEnv] = env.getValue();
    }
    if (m.fresh) { const float level = 1.0f - s.voice.velocityToLevel * (1.0f - m.sources[srcVelocity]); m.velocityGain = level * level; }

    m.settling = juce::jmax (0.0f, m.settling - (float) (seconds / kSettleSeconds));
    for (int i = 0; i < kNumLfos; ++i)
    {
        const auto l = (size_t) i;
        const auto& fixed = s.lfos[l];
        if (fixed.perVoice && (f.matrix.reads (srcLfo + i) || number == f.shown)) m.lfos[l].advance (fixed, s.patch.shapes[l], values[(size_t) target::lfoRate (i)], f.transport, f.beat, n);
        const auto& lfo = fixed.perVoice ? m.lfos[l] : f.lfos[l];
        m.sources[(size_t) (srcLfo + i)] = lfo.left();
        m.lfoRight[l] = lfo.right();
        m.swing[(size_t) (srcLfo + i)] = Motion::swingOf (lfo);
        if (m.settling > 0.0f && ! fixed.perVoice && fixed.mode != LfoMode::free)
        {
            const float share = eased (m.settling);
            auto glide = [share] (float& x, float before) { x += share * (before - x); };
            glide (m.sources[(size_t) (srcLfo + i)], lfosBefore.sources[(size_t) (srcLfo + i)]);
            glide (m.swing[(size_t) (srcLfo + i)], lfosBefore.swing[(size_t) (srcLfo + i)]);
            glide (m.lfoRight[l], lfosBefore.right[l]);
        }
    }

    if (m.glidePlace < 1.0)
    {
        m.glidePlace = s.voice.glideMs > 0.0f ? juce::jmin (1.0, m.glidePlace + seconds * 1000.0 / (double) s.voice.glideMs) : 1.0;
        m.pitch = m.glideFrom + (m.glideTo - m.glideFrom) * m.glidePlace;
    }
    m.pressure += (f.keyPressure[(size_t) note] - m.pressure) * (float) -std::expm1 (-seconds / 0.012);
    m.seconds += seconds;
    fill (f, m);
}

/** What the sound is to be at this moment. */
void Voice::read (const Frame& f, int n, Motion& m, Flow& out) noexcept
{
    const auto& s = f.s;
    f.matrix.apply (f.base, f.knobs, m.sources, m.swing, target::firstSource, target::firstEnv, values);
    const float step = m.fresh ? std::numeric_limits<float>::infinity() : (float) ((double) n / f.rate / kSwitchSeconds);
    auto aim = [step] (float& x, float goal) { x = approach (x, goal, step); };

    // the right side reads an LFO with Stereo at a place of its own
    const auto& apart = f.wiring.apart;
    SourceValues ahead;
    if (apart.voices || apart.map) { ahead = m.sources; std::copy (m.lfoRight.begin(), m.lfoRight.end(), ahead.begin() + srcLfo); }
    if (apart.voices) f.matrix.apply (f.base, f.knobs, ahead, m.swing, target::firstSource, target::firstEnv, valuesRight);
    const Values& onRight = apart.voices ? valuesRight : values;

    // ---- drift: every voice a little off for good, and wandering
    const float drift = s.voice.drift;
    double common = m.pitch + (double) (m.sources[srcBend] * (float) s.voice.bendRange);
    float cutoffDrift = 0.0f;
    if (drift > 0.0f)
    {
        common += (double) (drift * (0.05f * (2.0f * dice (seed, 2) - 1.0f) + 0.04f * slowRandom (reseed (seed, 1), m.seconds, 0.7)));
        // in steps of 5 ms, far too small to hear: a filter that stands still in between costs less
        cutoffDrift = drift * (0.2f * (2.0f * dice (seed, 3) - 1.0f) + 0.12f * slowRandom (reseed (seed, 2), std::floor (m.seconds * 200.0) * 0.005, 0.5));
    }

    // ---- how loud each source is
    if (s.blend.on)
    {
        const double rounds = f.beat / divisionBeats (s.blend.division);
        auto gainsAt = [&] (const SourceValues& sources, MapPoint& p)
        {
            f.matrix.apply (f.base, f.knobs, sources, m.swing, target::firstBlend, target::firstFx, values);
            double phase = rounds + (double) slot0 * (double) values[(size_t) target::blend (target::blOffset)] * 0.01;
            if (s.blend.follow == Follow::pitch) phase += (m.pitch - 60.0) / 48.0;                  // an octave is a quarter of the way round
            if (s.blend.follow == Follow::velocity) phase += 0.5 * (double) sources[srcVelocity];
            if (s.blend.path != PathType::wander) phase -= std::floor (phase);
            p = blend::along (s.blend.path, s.patch.path, phase, s.blend.smooth);
            if (const float wander = values[(size_t) target::blend (target::blWander)] * 0.01f; wander > 0.0f)
            {
                const auto w = blend::along (PathType::wander, s.patch.path, rounds, 0.0f, (std::uint32_t) slot0 + 1);
                p.x = juce::jlimit (0.0f, 1.0f, p.x + wander * (w.x - 0.5f));
                p.y = juce::jlimit (0.0f, 1.0f, p.y + wander * (w.y - 0.5f));
            }
            return blend::gains (s.blend.mode, s.blend.peaks, f.wiring.audible, p, values[(size_t) target::blend (target::blFocus)] * 0.01f);
        };
        MapPoint placeRight;
        const auto g = gainsAt (m.sources, m.place), gRight = apart.map ? gainsAt (ahead, placeRight) : g;
        for (size_t i = 0; i < (size_t) kNumSources; ++i) { aim (m.mapGain[0][i], g[i]); aim (m.mapGain[1][i], gRight[i]); }
    }
    else for (auto& gains : m.mapGain) for (auto& g : gains) aim (g, 1.0f);

    for (int i = 0; i < kNumInputs; ++i)
    {
        const auto k = (size_t) i;
        const bool isSub = i == Wiring::sub;
        aim (m.onGain[k], f.wiring.on[k] ? 1.0f : 0.0f);
        for (size_t d = 0; d < (size_t) kNumDests; ++d) aim (m.destGain[k][d], f.wiring.dest[k][d]);

        const auto level = (size_t) (isSub ? target::subLevel : target::source (i, target::level));
        float l = m.onGain[k] * (isSub ? 1.0f : m.mapGain[0][k]), r = m.onGain[k] * (isSub ? 1.0f : m.mapGain[1][k]);
        if (l + r > 0.0f)
        {
            l *= levelGain (values[level]);
            r *= levelGain (onRight[level]);
            if (! isSub)
            {
                auto placed = [&] (const Values& v) -> std::array<float, 2>                         // equal power, 1 in the middle
                {
                    const float pan = juce::jlimit (-1.0f, 1.0f, v[(size_t) target::source (i, target::pan)] * 0.01f + side * s.voice.spread);
                    if (std::abs (pan) <= 1.0e-6f) return { 1.0f, 1.0f };
                    const float angle = (pan + 1.0f) * 0.25f * juce::MathConstants<float>::pi;
                    return { juce::MathConstants<float>::sqrt2 * std::cos (angle), juce::MathConstants<float>::sqrt2 * std::sin (angle) };
                };
                const auto sides = placed (values);
                l *= sides[0];
                r *= apart.voices ? placed (onRight)[1] : sides[1];
            }
        }
        for (size_t d = 0; d < (size_t) kNumDests; ++d) { out.gain[k][d][0] = l * m.destGain[k][d]; out.gain[k][d][1] = r * m.destGain[k][d]; }
    }

    // ---- the sources
    const double top = juce::jmin (30000.0, 0.49 * f.rate);
    auto hz = [&] (double semitones, double tuning) { return (float) juce::jlimit (0.01, top, tuning * st::dsp::quickExp2 ((semitones - 69.0) / 12.0)); };
    for (int i = 0; i < kNumSources; ++i)
    {
        const auto k = (size_t) i;
        const auto& fixed = s.sources[k];
        auto& o = out.source[k];
        auto at = [&] (target::SourceT t) { return values[(size_t) target::source (i, t)]; };
        double own = 12.0 * fixed.octave + fixed.semitones + (double) at (target::coarse) + 0.01 * (double) at (target::fine);
        if (drift > 0.0f) own += (double) (drift * 0.03f * slowRandom (reseed (seed, 10 + i), m.seconds, 0.9));
        // Off the keys a source knows neither note nor glide nor bend, only its root: a recording then keeps the pitch it was made at, a
        // table or a spectrum plays that note, in tune with the other sources.
        const bool recorded = fixed.type == SourceType::granular || fixed.type == SourceType::sample;
        if (fixed.followKeys) o.hz = hz (common + own, (double) s.voice.tuning);
        else                  o.hz = hz ((double) fixed.root + own, recorded ? 440.0 : (double) s.voice.tuning);
        o.position = at (target::pos) * 0.01f;
        o.detune = at (target::detune) * 0.01f;
        o.blend = at (target::blendAmt) * 0.01f;
        o.phase = at (target::phase) / 360.0f;
        o.sizeMs = at (target::size);
        o.spray = at (target::spray) * 0.01f;
        o.warp1 = at (target::warp1) * 0.01f;
        o.warp2 = at (target::warp2) * 0.01f;
    }
    out.subHz = hz (common + 12.0 * s.sub.octave, (double) s.voice.tuning);

    // ---- the filters
    for (int i = 0; i < kNumFilters; ++i)
    {
        const auto k = (size_t) i;
        auto& o = out.filter[k];
        auto toneOf = [&] (const Values& v) -> Flow::Tone
        {
            auto at = [&] (target::FilterT t) { return v[(size_t) target::filter (i, t)]; };
            const float octaves = at (target::keys) * 0.01f * (float) (m.pitch - 60.0) / 12.0f + cutoffDrift;
            const float hertz = std::abs (octaves) > 1.0e-6f ? at (target::cutoff) * std::exp2 (octaves) : at (target::cutoff);
            return { juce::jlimit (10.0f, 24000.0f, hertz), at (target::reso) * 0.01f, at (target::drive) * 0.01f, at (target::mix) * 0.01f };
        };
        o.side[0] = toneOf (values);
        o.side[1] = apart.filter[k] ? toneOf (onRight) : o.side[0];
        aim (m.toOther[k], f.wiring.toOther[k]);
        aim (m.toOut[k], f.wiring.toOut[k]);
        o.toOther = m.toOther[k];
        o.toOut = m.toOut[k];
    }
}

//==============================================================================
void VoiceSound::prepare (double rate, int oversampling, const std::shared_ptr<source::Workbench>& bench)
{
    factor = oversampling;
    for (auto& s : sources) s.prepare (rate * oversampling, bench);
    for (auto& f : filters) f.prepare (rate * oversampling);
    sub.prepare (rate * oversampling);
}

SourceBlock VoiceSound::block (int source, const Settings& s, const ContentSet* content, const Flow& at) const noexcept
{
    const auto& f = at.source[(size_t) source];
    SourceBlock b;
    b.fixed = &s.sources[(size_t) source];
    b.type = b.fixed->type;
    b.data = content != nullptr ? &content->sources[(size_t) source] : nullptr;
    b.hz = (double) f.hz;
    b.position = f.position; b.detune = f.detune; b.blend = f.blend; b.phase = f.phase; b.spray = f.spray;
    b.warp1 = f.warp1; b.warp2 = f.warp2; b.sizeMs = f.sizeMs;
    b.drift = s.voice.drift;
    return b;
}

void VoiceSound::start (const Frame& f, const ContentSet* content, const Flow& at, std::uint32_t newSeed, bool legato) noexcept
{
    seed = newSeed;
    for (int i = 0; i < kNumSources; ++i)
    {
        const auto k = (size_t) i;
        const bool wanted = f.wiring.on[k] || f.wiring.carries[k];
        if (wanted && ! (legato && ! running[k])) sources[k].start (block (i, f.s, content, at), reseed (seed, 20 + i), legato);
        if (! legato) running[k] = wanted;
    }
    sub.start (legato);
    if (legato) return;
    filtering.fill (false);
    for (auto& p : past) p.fill (0.0f);
}

float VoiceSound::render (const Settings& s, const Wiring& wiring, const ContentSet* content, const Flow& a, const Flow& b, int start, int n, Scratch& x, Peaks& peaks) noexcept
{
    std::array<bool, kNumInputs> heard;
    for (int i = 0; i < kNumInputs; ++i) heard[(size_t) i] = a.isHeard (i) || b.isHeard (i);

    // ---- oscillators. One that nobody hears stands still, unless something is modulated by it or it is a recording that has to end
    std::array<bool, kNumInputs> runs;
    for (size_t i = 0; i < (size_t) kNumSources; ++i)
        runs[i] = heard[i] || wiring.carries[i] || (wiring.on[i] && s.sources[i].type == SourceType::sample);
    runs[(size_t) Wiring::sub] = heard[(size_t) Wiring::sub] || wiring.carries[(size_t) Wiring::sub];
    // one that was switched off and still fades keeps what modulates it: the wiring knows nothing of it any more
    auto carries = wiring.carries;
    bool loops = wiring.loops, fades = false;
    for (size_t i = 0; i < (size_t) kNumSources; ++i) fades = fades || (runs[i] && ! wiring.on[i] && ! wiring.carries[i]);
    for (int pass = 0; fades && pass < kNumSources; ++pass)
        for (size_t i = 0; i < (size_t) kNumSources; ++i)
            for (size_t w = 0; runs[i] && w < 2; ++w)
                if (const int c = wiring.carrier[i][w]; c != Wiring::none) { carries[(size_t) c] = runs[(size_t) c] = true; loops = loops || wiring.late[i][w]; }

    if (runs[(size_t) Wiring::sub]) sub.render (s.sub.shape, (double) b.subHz, x.source[Wiring::sub][0], n);
    const int slice = loops ? kLoopSlice * factor : n;
    for (int at = 0; at < n; at += slice)
    {
        const int len = juce::jmin (slice, n - at);
        Flow part;
        if (at + len < n) between (a, b, (float) (at + len) / (float) n, part);
        const Flow& end = at + len < n ? part : b;
        for (int i : wiring.order)
        {
            const auto k = (size_t) i;
            if (! runs[k]) continue;
            auto block = this->block (i, s, content, end);
            if (! running[k]) { sources[k].start (block, reseed (seed, 20 + i), false); running[k] = true; }
            auto feed = [&] (size_t w) -> const float*
            {
                const int c = wiring.carrier[k][w];
                if (c == Wiring::none || ! runs[(size_t) c]) return nullptr;
                if (c == Wiring::sub) return x.source[Wiring::sub][0] + at;
                return wiring.late[k][w] ? past[(size_t) c].data() : x.carrier[c] + at;
            };
            block.carrier1 = feed (0);
            block.carrier2 = feed (1);
            float* l = x.source[i][0] + at;
            float* r = x.source[i][1] + at;
            sources[k].render (block, l, r, len);
            if (carries[k]) for (int j = 0; j < len; ++j) x.carrier[i][at + j] = 0.5f * (l[j] + r[j]);
        }
        if (loops)
            for (int i = 0; i < kNumSources; ++i)
            {
                if (! runs[(size_t) i] || ! carries[(size_t) i]) continue;
                auto& p = past[(size_t) i];
                std::memmove (p.data(), p.data() + len, (size_t) (slice - len) * sizeof (float));
                for (int j = 0; j < len; ++j) p[(size_t) (slice - len + j)] = juce::jlimit (-kLoopMost, kLoopMost, x.carrier[i][at + j]);
            }
    }
    for (int i = 0; i < kNumSources; ++i) running[(size_t) i] = running[(size_t) i] && (runs[(size_t) i] || wiring.on[(size_t) i]);

    // ---- into the filters and past them
    std::array<bool, kNumDests> fed {};
    auto clearOnce = [&] (int d)
    {
        if (fed[(size_t) d]) return;
        fed[(size_t) d] = true;
        auto& bus = d < kNumFilters ? x.in[d] : x.out;
        std::memset (bus[0], 0, (size_t) n * sizeof (float));
        std::memset (bus[1], 0, (size_t) n * sizeof (float));
    };
    for (int i = 0; i < kNumInputs; ++i)
    {
        if (! heard[(size_t) i]) continue;
        const bool isSub = i == Wiring::sub;
        float loudest[2] {};
        for (int d = 0; d < kNumDests; ++d)
        {
            const float* g0 = a.gain[i][d];
            const float* g1 = b.gain[i][d];
            for (int c = 0; c < 2; ++c) loudest[c] = juce::jmax (loudest[c], g1[c]);
            if (g0[0] + g0[1] + g1[0] + g1[1] <= 0.0f) continue;
            clearOnce (d);
            auto& bus = d < kNumFilters ? x.in[d] : x.out;
            add (bus[0], x.source[i][0], n, g0[0], g1[0]);
            add (bus[1], x.source[i][isSub ? 0 : 1], n, g0[1], g1[1]);
        }
        if (! isSub) for (size_t c = 0; c < 2; ++c) peaks[(size_t) i][c] = loudest[c] * peakOf (x.source[i][c], n);
    }
    clearOnce (kNumFilters);

    for (int j = 0; j < kNumFilters; ++j)
    {
        const int i = j == 0 ? wiring.firstFilter : 1 - wiring.firstFilter;
        const auto k = (size_t) i;
        const auto& g0 = a.filter[k];
        const auto& g1 = b.filter[k];
        const bool audible = g0.toOut + g0.toOther + g1.toOut + g1.toOther > 0.0f;
        if (! audible || (! fed[k] && ! (filtering[k] && filterPeak[k] > kSilence * 0.1f))) { filtering[k] = false; continue; }
        clearOnce (i);
        if (! filtering[k]) { filters[k].reset(); filtering[k] = true; }
        // a cutoff that moves fast is given at every knot of the chunk: the filter's own way between two settings is only nearly right
        auto isFast = [&] (size_t c) { return std::abs (g1.side[c].cutoffHz - g0.side[c].cutoffHz) * (float) (kChunk * factor) > 0.01f * g0.side[c].cutoffHz * (float) n; };
        const bool fast = isFast (0) || isFast (1);
        for (int at = 0, knot = kKnot * factor; at < n;)
        {
            const int stop = fast ? juce::jmin (n, ((start * factor + at) / knot + 1) * knot - start * factor) : n;
            const float t = (float) stop / (float) n;
            auto settings = [&] (size_t c) -> VoiceFilter::Params
            {
                const auto &p = g0.side[c], &q = g1.side[c];
                auto way = [t] (float from, float to) { return from + (to - from) * t; };
                return { s.filters[k].type, stop < n ? cutoffBetween (p.cutoffHz, q.cutoffHz, t) : q.cutoffHz, way (p.resonance, q.resonance), way (p.drive, q.drive), way (p.mix, q.mix) };
            };
            filters[k].process (settings (0), settings (1), x.in[i][0] + at, x.in[i][1] + at, stop - at);
            at = stop;
        }
        filterPeak[k] = fed[k] ? 1.0f : juce::jmax (peakOf (x.in[i][0], n), peakOf (x.in[i][1], n));
        if (g0.toOut + g1.toOut > 0.0f) for (int c = 0; c < 2; ++c) add (x.out[c], x.in[i][c], n, g0.toOut, g1.toOut);
        if (j == 0 && g0.toOther + g1.toOther > 0.0f)
        {
            clearOnce (1 - i);
            for (int c = 0; c < 2; ++c) add (x.in[1 - i][c], x.in[i][c], n, g0.toOther, g1.toOther);
        }
    }
    return juce::jmax (peakOf (x.out[0], n), peakOf (x.out[1], n));
}

bool VoiceSound::isFinished (const Wiring& wiring) const noexcept
{
    if (wiring.on[(size_t) Wiring::sub]) return false;
    bool any = false;
    for (size_t i = 0; i < (size_t) kNumSources; ++i)
        if (wiring.on[i]) { any = true; if (! running[i] || ! sources[i].isFinished()) return false; }
    return any;
}

} // namespace stsynth
