#include "FxParts.h"

/*  Delay and reverb. */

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

/** A tape loop: what moves when the time changes is the head, at no more than twice and no less than a quarter of the speed. Where it
    would be on its way for seconds it is lifted off and put down again. Every round goes through the tone filter and a soft limit.
    `width` moves the input to the left and the way back to the other side. */
class Delay : public Unit
{
public:
    void prepare (double r) override
    {
        fs = r;
        Between::get();
        tape.prepare ((int) (kMaxDelay * r) + 4 * kCell, (int) (4.0 * r));
        lowRate = (float) (1.0 - std::exp (-sd::kTwoPi * 10.0 / r));
        ease = 1.0 - std::exp (-kCell / (0.009 * r));
        reset();
    }
    void reset() noexcept override
    {
        tape.clear();
        for (int c = 0; c < 2; ++c) top[c] = bottom[c] = 0.0f;
        speed = nextSpeed = 0.0;
        distance = goal;
    }
    void aim (const Scene& s, bool jump) noexcept override
    {
        goal = std::max ((double) (kCell + 8), delaySeconds (s.delaySync, s.delayBeats, s.bpm, (double) s.goal[(size_t) target::delayTime]) * fs);
        distance += (speed + nextSpeed) * 0.5 * travelled;
        travelled = 0;
        speed = nextSpeed;
        const double farthest = 2.1 * fs;                       // more than the time knob can move
        if (std::abs (goal - distance) > farthest && contact.to <= 0.0f) distance = goal;
        const double left = goal - distance;
        const bool lifts = std::abs (left) > farthest || ! tape.holds (tape.getWritten() - (std::int64_t) distance - 1);
        contact.aim (jump ? 1.0f : juce::jlimit (0.0f, 1.0f, contact.to + (lifts ? -1.0f : 1.0f) * (float) (kCell / (0.005 * fs))), jump);
        if (jump || (std::abs (left) < 2.0e-3 && std::abs (speed) < 1.0e-4)) { distance = goal; speed = nextSpeed = 0.0; }
        else nextSpeed = speed + ((lifts ? 0.0 : juce::jlimit (-1.0, 0.75, left / (0.035 * fs))) - speed) * ease;
        tape.forget (tape.getWritten() - (std::int64_t) distance - 2 * kCell);

        const float tone = juce::jlimit (-1.0f, 1.0f, s.unit (target::delayTone));
        auto share = [this] (float hz) { return (float) (1.0 - std::exp (-sd::kTwoPi * hz / fs)); };
        if (jump || ! juce::exactlyEqual (tone, lastTone))
        {
            // dark: the highs go, down to 700 Hz; bright: the lows go, up to 1.8 kHz. In the middle nothing but direct current goes
            topShare.aim (tone < 0.0f ? 1.0f + std::min (1.0f, -20.0f * tone) * (share (26000.0f * std::exp2 (5.2f * tone)) - 1.0f) : 1.0f, jump);
            bottomShare.aim (std::max (lowRate, tone > 0.0f ? share (10.0f * std::exp2 (7.5f * tone)) : 0.0f), jump);
        }
        else { topShare.aim (topShare.to, true); bottomShare.aim (bottomShare.to, true); }
        lastTone = tone;
        feedback.aim (juce::jlimit (0.0f, 1.0f, s.unit (target::delayFeedback)), jump);
        width.aim (juce::jlimit (0.0f, 1.0f, s.unit (target::delayWidth)), jump);
        mix.aim (s.unit (target::delayMix), jump);
    }
    void run (float* l, float* r, int at, int n) noexcept override
    {
        float echo[2][kCell];
        read (echo[0], echo[1], at, n);
        if (! contact.still() || contact.to < 1.0f) for (auto& e : echo) for (int i = 0; i < n; ++i) e[i] *= contact.at (at + i);
        for (int c = 0; c < 2; ++c)
        {
            float a = top[c], b = bottom[c];
            for (int i = 0; i < n; ++i)
            {
                a += (echo[c][i] - a) * topShare.at (at + i);
                b += (a - b) * bottomShare.at (at + i);
                echo[c][i] = a - b;
            }
            top[c] = a;
            bottom[c] = b;
        }
        float in[2][kCell];
        for (int i = 0; i < n; ++i)
        {
            const float w = width.at (at + i), f = feedback.at (at + i), a = held (echo[0][i]), b = held (echo[1][i]);
            // the middle goes to the left alone, but as loud as it was on two sides
            in[0][i] = l[i] + w * (0.70710678f * (l[i] + r[i]) - l[i]) + f * (a + w * (b - a));
            in[1][i] = r[i] - w * r[i] + f * (b + w * (a - b));
        }
        tape.write (in[0], in[1], n);
        for (int i = 0; i < n; ++i)
        {
            const float dry = mix.dry.at (at + i), wet = mix.wet.at (at + i);
            l[i] = dry * l[i] + wet * echo[0][i];
            r[i] = dry * r[i] + wet * echo[1][i];
        }
        travelled = at + n;
    }
    int memory() const noexcept override { return (int) (std::max (distance, goal) + 0.05 * fs); }

private:
    /** Tape gives way softly: 0.3 dB at half of full level, never above 2. */
    static float held (float x) noexcept { return x / std::sqrt (1.0f + 0.25f * x * x); }
    void read (float* l, float* r, int at, int n) const noexcept
    {
        const auto start = tape.getWritten();
        const double v = speed, a = (nextSpeed - speed) * 0.5 / kCell;
        const bool still = juce::exactlyEqual (speed, 0.0) && juce::exactlyEqual (nextSpeed, 0.0);
        const auto& between = Between::get();
        auto place = [&] (int i) { const double t = (double) (at + i + 1); return still ? distance : distance + (v + a * t) * t; };
        for (int i = 0; i < n; ++i)
        {
            const double p = (double) (start + i) - std::max ((double) (kCell + 5), place (i));
            const auto whole = (std::int64_t) std::floor (p);
            const float* const a0 = tape.around (whole);
            if (a0 == nullptr) { l[i] = r[i] = 0.0f; continue; }
            const float* const a1 = a0 + Tape::kRoom;
            sd::Float4 w1, w2;
            between.weights ((float) (p - (double) whole), w1, w2);
            l[i] = sd::sum (w1 * sd::load4 (a0) + w2 * sd::load4 (a0 + 4));
            r[i] = sd::sum (w1 * sd::load4 (a1) + w2 * sd::load4 (a1 + 4));
        }
    }

    double fs = 48000.0, goal = 100.0, distance = 100.0;        // distance: from the writing to the reading head, samples, at the start of the cell
    double speed = 0.0, nextSpeed = 0.0, ease = 0.1;            // samples per sample: at the start and the end of the cell
    int travelled = 0;                                          // how much of the cell has been played
    Tape tape;
    float top[2] {}, bottom[2] {}, lowRate = 0.001f, lastTone = 0.0f;
    Ramp topShare, bottomShare, feedback, width, contact { 1.0f, 1.0f, 0.0f };
    Mix mix;
};

//==============================================================================
/** The shared reverb works on whole cells, so what it gives is one cell late: that much is taken off its pre-delay. */
class Reverb : public Unit
{
public:
    void prepare (double r) override
    {
        fs = r;
        reverb.prepare (r, r < 70000.0 ? 1 : r < 140000.0 ? 2 : 4, kCell);
        fresh = true;
        clearCell();
    }
    void reset() noexcept override
    {
        if (! fresh) reverb.reset();
        fresh = true;
        clearCell();
    }
    void aim (const Scene& s, bool jump) noexcept override
    {
        sd::Reverb::Params p;
        p.type = (sd::Reverb::Type) juce::jlimit (0, sd::Reverb::kNumTypes - 1, s.reverbType);
        p.decaySeconds = s.goal[(size_t) target::reverbDecay];
        p.size = s.goal[(size_t) target::reverbSize] * 0.01f;
        p.predelayMs = std::max (0.0f, s.goal[(size_t) target::reverbPredelay] - (float) (1000.0 * kCell / fs));
        p.tone = s.goal[(size_t) target::reverbTone] * 0.01f;
        p.width = 1.0f;
        p.modulation = 0.4f;
        const std::array<float, 5> wanted { (float) (int) p.type, p.decaySeconds, p.size, p.predelayMs, p.tone };
        if (wanted != given)
        {
            given = wanted;
            reverb.setParams (p);
            stale = jump && fresh;
        }
        mix.aim (s.unit (target::reverbMix), jump);
    }
    void run (float* l, float* r, int at, int n) noexcept override
    {
        if (fresh && stale) reverb.reset();                     // nothing has sounded yet: takes the settings over at once
        fresh = stale = false;
        std::copy (l, l + n, in[0] + at);
        std::copy (r, r + n, in[1] + at);
        for (int i = 0; i < n; ++i)
        {
            const float dry = mix.dry.at (at + i), wet = mix.wet.at (at + i);
            l[i] = dry * l[i] + wet * loudness * out[0][at + i];
            r[i] = dry * r[i] + wet * loudness * out[1][at + i];
        }
        if (at + n < kCell) return;
        reverb.process (in[0], in[1], out[0], out[1], kCell);
        quiet = reverb.isSilent() ? quiet + 1 : 0;
    }
    int memory() const noexcept override { return quiet > 1 ? 2 * kCell : std::numeric_limits<int>::max(); }

private:
    static constexpr float loudness = 0.8f;                     // chords ring up to about 2 dB above themselves, whatever the type
    void clearCell() noexcept
    {
        for (auto* x : { in[0], in[1], out[0], out[1] }) std::fill (x, x + kCell, 0.0f);
        quiet = 0;
    }
    double fs = 48000.0;
    sd::Reverb reverb;
    std::array<float, 5> given {};
    float in[2][kCell] {}, out[2][kCell] {};
    Mix mix;
    int quiet = 0;                                              // cells since it has fallen silent
    bool stale = false, fresh = true;                           // fresh: nothing has gone in since the last reset
};
}

std::unique_ptr<Unit> makeDelay()  { return std::make_unique<Delay>(); }
std::unique_ptr<Unit> makeReverb() { return std::make_unique<Reverb>(); }
}
