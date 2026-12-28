#include "Harness.h"
#include "dsp/ModMatrix.h"

using namespace stsynth;

namespace
{
    constexpr double fs = 48000.0;
    juce::String str (double v, int decimals = 3) { return juce::String (v, decimals); }

    Lfo makeLfo (std::uint32_t seed = 5) { Lfo l; l.prepare (fs); l.start (seed); return l; }
    Settings::Lfo lfoSettings (LfoShape shape, LfoMode mode = LfoMode::retrigger, bool sync = false)
    {
        Settings::Lfo s;
        s.shape = shape; s.mode = mode; s.sync = sync;
        return s;
    }
}

static test::Suite envelopeTimes ("modulators: envelope segments last as long as they say", []
{
    const Envelope::Times t { 10.0f, 5.0f, 20.0f, 0.4f, 30.0f, { 0.0f, 0.0f, 0.0f } };
    for (int step : { 1, 7, 32, 100, 5000 })
    {
        Envelope e;
        e.prepare (fs);
        e.start (false);
        int now = 0;
        float worst = 0.0f;
        auto expected = [] (double ms) { return ms < 10.0 ? ms / 10.0 : ms < 15.0 ? 1.0 : ms < 35.0 ? 1.0 - 0.6 * (ms - 15.0) / 20.0 : 0.4; };
        while (now < 4800) { now += step; worst = juce::jmax (worst, std::abs (e.advance (t, step) - (float) expected (now * 1000.0 / fs))); }
        test::check (worst < 1.0e-4f, "attack, hold, decay in steps of " + juce::String (step) + ": off by " + str (worst, 6));
        test::check (e.getStage() == Envelope::Stage::sustain, "sustain is reached");
        e.release();
        e.advance (t, 720);
        test::check (std::abs (e.getValue() - 0.2f) < 1.0e-4f, "half way through the release: " + str (e.getValue()));
        e.advance (t, 719);
        test::check (e.isActive(), "one sample before its end the release still runs");
        e.advance (t, 2);
        test::check (! e.isActive() && juce::exactlyEqual (e.getValue(), 0.0f), "then it is over");
    }
});

static test::Suite envelopeEdges ("modulators: envelope at its edges", []
{
    Envelope e;
    e.prepare (fs);
    Envelope::Times t { 0.0f, 0.0f, 100.0f, 0.5f, 50.0f, {} };
    e.start (false);
    test::check (juce::exactlyEqual (e.advance (t, 0), 1.0f), "attack 0 stands at full at once");

    // again from the present value: no jump, and the rest of the curve takes the rest of the time
    for (float curve : { -0.7f, 0.0f, 0.6f })
    {
        Envelope::Times slow { 100.0f, 0.0f, 100.0f, 0.5f, 100.0f, { curve, -0.5f, -0.5f } };
        Envelope a, b;
        a.prepare (fs); b.prepare (fs);
        a.start (false);
        a.advance (slow, 1920);                                                     // 40 ms into the attack
        const float v = a.getValue();
        b = a;
        b.start (true);
        test::check (std::abs (b.advance (slow, 0) - v) < 1.0e-5f, "curve " + str (curve, 1) + ": started again it stands where it was");
        a.advance (slow, 1000); b.advance (slow, 1000);
        test::check (std::abs (a.getValue() - b.getValue()) < 1.0e-4f, "and goes on along the same curve");
    }
    // a time that changes on the way does not make it jump
    e.start (false);
    t = { 100.0f, 0.0f, 1000.0f, 0.0f, 200.0f, { 0.0f, -0.5f, -0.5f } };
    float last = 0.0f, jump = 0.0f;
    juce::Random rng (4);
    for (int i = 0; i < 3000; ++i)
    {
        t.attackMs = 20.0f + 400.0f * rng.nextFloat(); t.decayMs = 200.0f + 4000.0f * rng.nextFloat(); t.releaseMs = 200.0f + 1000.0f * rng.nextFloat();
        if (i == 1500) e.release();
        const float v = e.advance (t, 32);
        jump = juce::jmax (jump, std::abs (v - last));
        last = v;
    }
    test::check (jump < 0.06f && jump > 0.0f, "largest step with times that dance: " + str (jump));
    // the curves bend the right way
    e.prepare (fs);
    t = { 100.0f, 0.0f, 100.0f, 0.0f, 100.0f, { -0.5f, -0.5f, 0.0f } };
    e.start (false);
    test::check (e.advance (t, 2400) > 0.8f, "a bend below 0 is fast at first");
    e.advance (t, 2400);
    test::check (e.advance (t, 2400) < 0.2f, "the decay too");
});

static test::Suite lfoShapes ("modulators: LFO shapes, rate and song position", []
{
    const Shape drawn = Patch::defaultShape();
    Transport transport { 120.0, 0.0, true };
    // free rate: counts its rounds
    for (float hz : { 0.5f, 3.0f, 11.0f })
    {
        auto l = makeLfo();
        auto s = lfoSettings (LfoShape::triangle);
        double rounds = 0.0, last = 0.0;
        for (int i = 0; i < 15000; ++i)                                                         // 10 s
        {
            l.advance (s, drawn, hz, transport, 0.0, 32);
            const double step = (double) l.getPhase() - last;
            rounds += step - std::floor (step);
            last = l.getPhase();
        }
        test::check (std::abs (rounds - 10.0 * (double) hz) < 0.001, "10 s at " + str (hz, 1) + " Hz: " + str (rounds) + " rounds");
    }
    // free + sync: where the song is, whatever happened before
    {
        auto l = makeLfo();
        auto s = lfoSettings (LfoShape::sine, LfoMode::free, true);
        s.division = divisionIndex ("1/4");
        for (double beat : { 0.0, 3.25, 17.5, 2.75, -0.5 })
        {
            l.advance (s, drawn, 1.0f, transport, beat, 32);
            const double p = beat - std::floor (beat);
            test::check (std::abs (l.getPhase() - (float) p) < 1.0e-5f && std::abs (l.left() - (float) (0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * p))) < 1.0e-4f, "beat " + str (beat, 2) + " gives phase " + str (l.getPhase()));
        }
    }
    // sync: a quarter at 120 bpm is half a second
    {
        auto l = makeLfo();
        auto s = lfoSettings (LfoShape::ramp, LfoMode::retrigger, true);
        s.division = divisionIndex ("1/4");
        for (int i = 0; i < 375; ++i) l.advance (s, drawn, 1.0f, transport, 0.0, 32);       // a quarter of a second
        test::check (std::abs (l.getPhase() - 0.5f) < 1.0e-4f, "synced phase after 250 ms: " + str (l.getPhase()));
    }
    // envelope: one pass, then the last value
    {
        auto l = makeLfo();
        auto s = lfoSettings (LfoShape::drawn, LfoMode::envelope);
        Shape shape;
        shape.count = 3;
        shape.points[0] = { 0.0f, 0.0f, 0.0f }; shape.points[1] = { 0.5f, 1.0f, 0.0f }; shape.points[2] = { 1.0f, 0.3f, 0.0f };
        float top = 0.0f;
        for (int i = 0; i < 6000; ++i) { l.advance (s, shape, 2.0f, transport, 0.0, 32); top = juce::jmax (top, l.left()); }
        test::check (top > 0.98f && std::abs (l.left() - 0.3f) < 1.0e-4f && l.getPhase() > 0.999f, "one pass holds its end: " + str (l.left()));
    }
    // delay and rise
    {
        auto l = makeLfo();
        auto s = lfoSettings (LfoShape::square);
        s.delayMs = 100.0f; s.riseMs = 200.0f;
        float early = 0.0f, middle = 0.0f, late = 0.0f;
        for (int i = 0; i < 900; ++i)
        {
            l.advance (s, drawn, 40.0f, transport, 0.0, 32);
            const float ms = (float) (i + 1) * 32.0f / 48.0f;
            if (ms < 99.0f) early = juce::jmax (early, l.left());
            else if (ms > 180.0f && ms < 210.0f) middle = juce::jmax (middle, l.left());
            else if (ms > 320.0f) late = juce::jmax (late, l.left());
        }
        test::check (juce::exactlyEqual (early, 0.0f) && middle > 0.38f && middle < 0.58f && late > 0.99f, "delay, then rise: " + str (early) + ", " + str (middle) + ", " + str (late));
    }
    // steps and drift: random, but always the same for a seed; new values every round
    for (auto shape : { LfoShape::steps, LfoShape::drift })
    {
        auto a = makeLfo (9), b = makeLfo (9), c = makeLfo (10);
        auto s = lfoSettings (shape);
        double same = 0.0, other = 0.0, mean = 0.0, first = 0.0;
        std::vector<float> history;
        for (int i = 0; i < 6000; ++i)
        {
            a.advance (s, drawn, 1.0f, transport, 0.0, 32); b.advance (s, drawn, 1.0f, transport, 0.0, 32); c.advance (s, drawn, 1.0f, transport, 0.0, 32);
            same += std::abs (a.left() - b.left()); other += std::abs (a.left() - c.left()); mean += a.left();
            test::check (a.left() >= 0.0f && a.left() <= 1.0f, "in range");
            history.push_back (a.left());
        }
        for (size_t i = 1500; i < 6000; ++i) first += std::abs (history[i] - history[i - 1500]);
        test::check (same <= 0.0 && other / 6000.0 > 0.1 && first / 4500.0 > 0.1 && std::abs (mean / 6000.0 - 0.5) < 0.15, "random but repeatable: " + str (same) + ", " + str (other / 6000.0) + ", " + str (first / 4500.0) + ", mean " + str (mean / 6000.0));
    }
    // edges are softened, stereo turns the right side
    {
        auto l = makeLfo();
        auto s = lfoSettings (LfoShape::square);
        s.stereo = 1.0f;
        float step = 0.0f, last = 0.0f, apart = 0.0f;
        for (int i = 0; i < 3000; ++i)
        {
            l.advance (s, drawn, 2.0f, transport, 0.0, 32);
            if (i > 0) step = juce::jmax (step, std::abs (l.left() - last));
            last = l.left();
            apart += std::abs (l.left() + l.right() - 1.0f) / 3000.0f;
        }
        test::check (step < 0.7f, "a square's edge in one chunk: " + str (step));
        test::check (apart < 0.02f, "Stereo 100 % is half a round: " + str (apart));
    }
    test::check (juce::exactlyEqual (Lfo::shapeAt (LfoShape::saw, drawn, 0.25f), 0.75f) && juce::exactlyEqual (Lfo::shapeAt (LfoShape::ramp, drawn, 0.25f), 0.25f)
                 && std::abs (Lfo::shapeAt (LfoShape::drawn, drawn, 0.25f) - 0.5f) < 1.0e-5f, "the pictures' shapes");
});

static test::Suite modulationSum ("modulators: routes add up in travel", []
{
    auto s = Settings::defaults();
    const auto& ranges = TargetRanges::get();
    SourceValues v {}, full;
    full.fill (1.0f);
    const int cutoff = target::filter (0, target::cutoff);
    auto knob = [&] (int t, float norm) { s.norm[(size_t) t] = norm; s.base[(size_t) t] = ranges.toPlain (t, norm); };
    auto route = [&] (int source, int t, float depth, bool bipolar = false) { s.patch.routes[(size_t) s.patch.numRoutes++] = { source, t, depth, bipolar, true }; };
    knob (cutoff, 0.5f);
    route (srcEnv + 1, cutoff, 0.25f);
    route (srcVelocity, cutoff, 0.2f, true);
    route (srcBend, cutoff, 0.1f, true);
    v[srcEnv + 1] = 0.8f; v[srcVelocity] = 0.25f; v[srcBend] = -0.5f;
    const float expected = 0.5f + 0.2f - 0.1f - 0.05f;
    Values out {};
    modulate (s, v, 0, target::count, out);
    test::check (std::abs (out[(size_t) cutoff] / ranges.toPlain (cutoff, expected) - 1.0f) < 1.0e-5f, "unipolar, bipolar and bend: " + str (out[(size_t) cutoff], 2) + " Hz");
    test::check (std::abs (modulatedNorm (s, v, cutoff) - expected) < 1.0e-6f, "the picture agrees");
    bool untouched = true;
    for (int t = 0; t < target::count; ++t) if (t != cutoff) untouched = untouched && juce::exactlyEqual (out[(size_t) t], s.base[(size_t) t]);
    test::check (untouched, "everything else keeps its knob");

    // how far up the routes can take it: macros as they stand, the others all the way
    {
        auto h = Settings::defaults();
        h.norm[(size_t) cutoff] = 0.3f; h.base[(size_t) cutoff] = ranges.toPlain (cutoff, 0.3f);
        auto add = [&h] (int source, float depth, bool bipolar) { h.patch.routes[(size_t) h.patch.numRoutes++] = { source, cutoff, depth, bipolar, true }; };
        auto highest = [&] { return ranges.toNorm (cutoff, highestValue (h, cutoff)); };
        h.patch.numRoutes = 0;
        test::check (juce::exactlyEqual (highestValue (h, cutoff), h.base[(size_t) cutoff]), "without a route: the knob");
        h.macros[1] = 0.25f;
        add (srcMacro + 1, 0.4f, false); add (srcMacro + 1, 0.2f, true); add (srcEnv + 1, 0.1f, false); add (srcEnv + 2, -0.5f, false); add (srcLfo, -0.05f, true); add (srcBend, -0.1f, false);
        test::check (std::abs (highest() - (0.3f + 0.1f - 0.1f + 0.1f + 0.05f + 0.1f)) < 1.0e-4f, "routes of all kinds: " + str (highest()));
        // a depth that is no number is no route
        add (srcEnv + 1, std::numeric_limits<float>::quiet_NaN(), false);
        test::check (std::abs (highest() - 0.55f) < 1.0e-4f && std::isfinite (modulatedNorm (h, v, cutoff)), "a broken route is left out");
        ModMatrix broken;
        broken.set (h.patch);
        test::check (std::isfinite (broken.norm (cutoff, 0.3f, v, full)), "in the engine as well");
        // who listens to whom
        test::check (broken.hears (cutoff, cutoff + 1, 1u << srcLfo) && ! broken.hears (cutoff, cutoff + 1, 1u << (srcLfo + 1)) && ! broken.hears (cutoff + 1, target::count, 1u << srcLfo), "one LFO, one target");
    }

    // the sorted form gives the same for any set of routes and all targets
    juce::Random rng (8);
    ModMatrix m;
    double worst = 0.0;
    for (int round = 0; round < 40; ++round)
    {
        s.patch.numRoutes = 0;
        for (int t = 0; t < target::count; ++t) knob (t, rng.nextFloat());
        for (int i = 0; i < kMaxRoutes; ++i) route (rng.nextInt (kNumModSources), rng.nextInt (target::count), 2.0f * rng.nextFloat() - 1.0f, rng.nextBool());
        for (int i = 0; i < kNumModSources; ++i) v[(size_t) i] = isNaturallyBipolar (i) ? 2.0f * rng.nextFloat() - 1.0f : rng.nextFloat();
        Values a {}, b {};
        modulate (s, v, 0, target::count, a);
        m.set (s.patch);
        m.apply (s.base, s.norm, v, full, 0, target::count, b);
        for (int t = 0; t < target::count; ++t)
        {
            const float na = ranges.toNorm (t, a[(size_t) t]), nb = ranges.toNorm (t, b[(size_t) t]);
            worst = juce::jmax (worst, (double) std::abs (na - nb), (double) std::abs (modulatedNorm (s, v, t) - m.norm (t, s.norm[(size_t) t], v, full)));
        }
    }
    test::check (worst < 1.0e-4, "two ways to the same values: " + str (worst, 7));

    // speed
    Values o {};
    float keep = 0.0f;
    double t0 = test::threadMs();
    for (int i = 0; i < 200000; ++i) { v[0] = (float) (i & 255) / 256.0f; m.apply (s.base, s.norm, v, full, 0, target::count, o); keep += o[3]; }
    const double full64 = (test::threadMs() - t0) * 1.0e6 / 200000.0;
    s.patch.numRoutes = 0;
    m.set (s.patch);
    t0 = test::threadMs();
    for (int i = 0; i < 200000; ++i) { m.apply (s.base, s.norm, v, full, 0, target::count, o); keep += o[3]; }
    std::cout << "  all targets: " << juce::roundToInt (full64) << " ns with 64 routes, " << juce::roundToInt ((test::threadMs() - t0) * 1.0e6 / 200000.0) << " ns without (" << (std::isfinite (keep) ? "" : "!") << ")" << std::endl;
});
