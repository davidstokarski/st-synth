#include "SourceParts.h"

/*  Recordings, read through a windowed sinc of 16 points, or longer ones with a lower corner when a recording is played so much
    higher that its top would fold back into what can be heard. */

namespace stsynth::source
{
namespace
{
    struct Kernel
    {
        static constexpr int kRows = 256;
        int taps = 16;
        std::vector<float> rows;                            // [kRows + 1][taps]: how far between two frames
        void make (int count, double corner)
        {
            taps = count;
            rows.resize ((size_t) ((kRows + 1) * taps));
            constexpr double beta = 7.0, pi = juce::MathConstants<double>::pi;
            auto bessel = [] (double x) { double sum = 1.0, term = 1.0; for (int k = 1; k < 40; ++k) { term *= x * x / (4.0 * k * k); sum += term; } return sum; };
            for (int row = 0; row <= kRows; ++row)
            {
                float* w = rows.data() + row * taps;
                double sum = 0.0;
                for (int j = 0; j < taps; ++j)
                {
                    const double x = (double) (j - taps / 2 + 1) - (double) row / kRows, y = 2.0 * x / taps, s = pi * corner * x;
                    const double v = (std::abs (s) < 1.0e-9 ? 1.0 : std::sin (s) / s) * bessel (beta * std::sqrt (juce::jmax (0.0, 1.0 - y * y)));
                    w[j] = (float) v;
                    sum += v;
                }
                for (int j = 0; j < taps; ++j) w[j] /= (float) sum;
            }
        }
    };
    /** Half an octave apart: corner at 1, 0.71, 0.5, 0.35, 0.25 of what the recording holds. */
    struct Kernels
    {
        static constexpr double stop[] = { 0.635, 0.444, 0.318, 0.222, 0.159 };         // where each is down for good, in parts of the recording's rate
        std::array<Kernel, 5> all;
        Kernels() { const int taps[] = { 16, 24, 32, 48, 64 }; for (int k = 0; k < 5; ++k) all[(size_t) k].make (taps[k], std::pow (0.5, 0.5 * k)); }
    };
    const Kernels& kernels() { static const Kernels k; return k; }

    /** One or two channels at a frame between frames; silence outside of the recording. */
    template <bool stereo> inline void read (const Kernel& kernel, const float* x0, const float* x1, int length, double frame, float& y0, float& y1) noexcept
    {
        const int taps = kernel.taps;
        const double whole = std::floor (frame);
        const int from = (int) whole - taps / 2 + 1;
        float rest;
        const float* a = kernel.rows.data() + rowOf ((float) (frame - whole), Kernel::kRows, rest) * taps;
        const Float4 u = four (rest);
        const float* b = a + taps;
        alignas (16) float copy[2][64];
        const float* p0 = x0 + from;
        const float* p1 = x1 + from;
        if (from < 0 || from + taps > length)
        {
            if (from + taps <= 0 || from >= length) { y0 = y1 = 0.0f; return; }
            for (int j = 0; j < taps; ++j) { const int k = from + j; const bool in = k >= 0 && k < length; copy[0][j] = in ? x0[k] : 0.0f; copy[1][j] = in ? x1[k] : 0.0f; }
            p0 = copy[0];
            p1 = copy[1];
        }
        Float4 s0 = four (0.0f), s1 = four (0.0f);
        for (int j = 0; j < taps; j += 4)
        {
            const Float4 wa = load4 (a + j), w = wa + u * (load4 (b + j) - wa);
            s0 += w * load4 (p0 + j);
            if constexpr (stereo) s1 += w * load4 (p1 + j);
        }
        y0 = sum (s0);
        y1 = stereo ? sum (s1) : y0;
    }
    double rootHz (const Chunk& c) noexcept { return 440.0 * quickExp2 ((c.fixed->root - 69) / 12.0); }
    float eased (double t) noexcept { const float x = juce::jlimit (0.0f, 1.0f, (float) t); return x * x * (3.0f - 2.0f * x); }
}

void SampleVoice::prepare (double r)
{
    rate = r;
    kernels();
    finished = true;
}

SampleVoice::Way SampleVoice::planWay (const Settings::Source& s, float position, const SampleData& d) const noexcept
{
    Way w;
    const double length = d.length(), least = juce::jmin (length, juce::jmax (64.0, 0.002 * d.sampleRate));
    double start = juce::jlimit (0.0, length - least, (double) position * length);
    const double end = juce::jlimit (start + least, length, (double) s.end * length);
    double a = juce::jlimit (0.0, 1.0, (double) juce::jmin (s.loopStart, s.loopEnd)) * length, b = juce::jlimit (0.0, 1.0, (double) juce::jmax (s.loopStart, s.loopEnd)) * length;
    b = juce::jmax (b, least);
    if (b > end && end - a >= least) b = end;
    a = juce::jmin (a, b - least);
    w.reverse = s.reverse;
    w.loop = s.loop;
    w.last = length - 1.0;
    w.from = w.reverse ? length - end : start;
    w.to = w.reverse ? length - start : end;
    w.loopFrom = w.reverse ? length - b : a;
    w.loopTo = w.reverse ? length - a : b;
    const double before = w.loopFrom, after = length - w.loopTo, size = w.loopTo - w.loopFrom;
    if (w.loop == Loop::forward)
    {
        const double wanted = juce::jmin (0.5 * size, 0.01 * d.sampleRate);
        w.crossAfter = before < wanted && after > before;
        w.cross = juce::jmin (wanted, w.crossAfter ? after : before);
    }
    else if (w.loop == Loop::pingPong)
    {
        // it turns round while both ways are heard, for which there must be something behind the turn
        const double half = juce::jmin (0.2 * size, 0.002 * d.sampleRate);
        w.cross = 2.0 * half;
        w.loopFrom = juce::jmax (w.loopFrom, half);
        w.loopTo = juce::jmin (w.loopTo, length - 1.0 - half);
    }
    if (w.cross < 4.0) w.cross = 0.0;
    return w;
}

void SampleVoice::start (const Chunk& c, const SampleData& d, const Unison& unison, Random& random) noexcept
{
    startedAt = c.position.to;
    way = planWay (*c.fixed, startedAt, d);
    level = levelFor (d.loudness);
    const double hz = rootHz (c), speed = c.hzTo / hz * d.sampleRate / rate;
    std::array<float, kMaxUnison> cycles {};
    for (int u = 0; u < kMaxUnison; ++u)
    {
        const auto k = (size_t) u;
        // copies begin up to one period of the root apart, or they would all be one at first
        cycles[k] = c.phase.to + (unison.count > 1 ? c.fixed->randomPhase * random.unit() : 0.0f);
        at[k] = way.from + (double) cycles[k] * d.sampleRate / hz;
        step[k] = speed * unison.ratio (u, c.detune.to);
        looped[k] = false;
    }
    unison.weigh (c.blend.to, gainLeft.data(), gainRight.data());
    inStep.begin (cycles.data(), gainLeft.data(), unison.count);
    for (int u = 0; u < unison.count; ++u) { gainLeft[(size_t) u] *= level * inStep.gain; gainRight[(size_t) u] *= level * inStep.gain; }
    age = 0;
    slope = lastShift = 0.0f;
    fadeIn = at[0] >= 1.0 || way.reverse;
    finished = false;
    shown = juce::jlimit (0.0f, 1.0f, (float) (way.frame (at[0]) / d.length()));
}

void SampleVoice::replan (const Chunk& c, const SampleData& d) noexcept
{
    const Way old = way;
    way = planWay (*c.fixed, startedAt, d);
    for (size_t k = 0; k < at.size(); ++k)
    {
        double place = at[k];
        if (old.loop == Loop::pingPong && place > old.loopTo) place = 2.0 * old.loopTo - place;                 // on its way back
        place = way.reverse ? way.last - old.frame (place) : old.frame (place);
        at[k] = juce::jlimit (0.0, (double) d.length(), place);
        looped[k] = false;
    }
}

/** Adds one copy. False when it has run out. */
template <bool stereo> bool SampleVoice::copy (const Chunk& c, const SampleData& d, int u, double stepTo, float toLeft, float toRight, float* l, float* r) noexcept
{
    const auto index = (size_t) u;
    const int n = c.n, length = d.length();
    const float* const x0 = d.audio.getReadPointer (0);
    const float* const x1 = stereo ? d.audio.getReadPointer (1) : x0;
    double v = at[index], by = step[index];
    const double bend = (stepTo - by) / n, size = way.loopTo - way.loopFrom;

    // the recording's top may pass half the rate as long as it folds back above what is heard: the first kernel that ends below that
    const double limit = 1.1 * (1.0 - juce::jmin (22000.0, 0.42 * rate) / rate) / juce::jmax (1.0e-9, juce::jmax (by, stepTo) * (1.0 + 0.8 * (double) slope * rate / c.hzTo));
    size_t choice = 0;
    while (choice < 4 && Kernels::stop[choice] > limit) ++choice;
    const Kernel& kernel = kernels().all[choice];

    const float gl1 = (toLeft - gainLeft[index]) / (float) n, gr1 = (toRight - gainRight[index]) / (float) n;
    float gl = gainLeft[index], gr = gainRight[index];
    const double perCycle = d.sampleRate / rootHz (c), fadeOut = 1.0 / juce::jmax (1.0e-9, 0.002 * rate * by);
    bool going = true;
    for (int i = 0; i < n; ++i)
    {
        const double ahead = c.shift != nullptr ? (double) c.shift[i] * perCycle : 0.0;
        float y0 = 0.0f, y1 = 0.0f, z0 = 0.0f, z1 = 0.0f, g = 1.0f;
        auto at0 = [&] (double place, float& a, float& b) { read<stereo> (kernel, x0, x1, length, way.frame (place + ahead), a, b); };
        if (way.loop == Loop::off)
        {
            if (v >= way.to) { going = false; break; }
            g = (float) juce::jmin (1.0, (way.to - v) * fadeOut);
            at0 (v, y0, y1);
        }
        else if (way.loop == Loop::forward)
        {
            if (v >= way.loopTo) { v = way.loopFrom + std::fmod (v - way.loopFrom, size); looped[index] = true; }
            at0 (v, y0, y1);
            if (! way.crossAfter && v > way.loopTo - way.cross)
            {
                const float w = eased ((v - way.loopTo + way.cross) / way.cross);
                at0 (v - size, z0, z1);
                y0 += w * (z0 - y0);
                y1 += w * (z1 - y1);
            }
            else if (way.crossAfter && looped[index] && v < way.loopFrom + way.cross)
            {
                const float w = eased ((v - way.loopFrom) / way.cross);
                at0 (v + size, z0, z1);
                y0 = z0 + w * (y0 - z0);
                y1 = z1 + w * (y1 - z1);
            }
        }
        else
        {
            if (v >= way.loopFrom + 2.0 * size) { v = way.loopFrom + std::fmod (v - way.loopFrom, 2.0 * size); looped[index] = true; }
            const double t = v - way.loopFrom, half = 0.5 * way.cross;
            at0 (t < size ? v : 2.0 * way.loopTo - v, y0, y1);
            if (std::abs (t - size) < half)                     // both ways at once around the turn
            {
                const float w = eased ((t - size + half) / way.cross);
                at0 (t < size ? 2.0 * way.loopTo - v : v, z0, z1);
                const float mine = t < size ? 1.0f - w : w;
                y0 = z0 + mine * (y0 - z0);
                y1 = z1 + mine * (y1 - z1);
            }
            else if (const double s = t > size ? t - 2.0 * size : t; std::abs (s) < half && (looped[index] || s < 0.0))
            {
                const float w = eased ((s + half) / way.cross);
                at0 (way.loopFrom - std::abs (s), z0, z1);
                const float mine = s < 0.0 ? 1.0f - w : w;
                y0 = z0 + mine * (y0 - z0);
                y1 = z1 + mine * (y1 - z1);
            }
        }
        gl += gl1;
        gr += gr1;
        l[i] += g * gl * y0;
        r[i] += g * gr * y1;
        by += bend;
        v += by;
    }
    at[index] = v;
    step[index] = stepTo;
    gainLeft[index] = toLeft;
    gainRight[index] = toRight;
    return going;
}

void SampleVoice::render (const Chunk& c, const SampleData& d, const Unison& unison, float* l, float* r) noexcept
{
    const int n = c.n;
    std::fill (l, l + n, 0.0f);
    std::fill (r, r + n, 0.0f);
    if (finished) return;
    std::array<float, kMaxUnison> gl, gr;
    unison.weigh (c.blend.to, gl.data(), gr.data());
    const double hz = rootHz (c), speed = juce::jmin (64.0, c.hzTo / hz * d.sampleRate / rate);
    const float gain = level * inStep.after (c.hzTo / rate * n, unison.spread (c.detune.to, gl.data()));
    const bool stereo = d.audio.getNumChannels() > 1;
    if (c.shift != nullptr) for (int i = 0; i < n; ++i) { slope += 0.002f * (std::abs (c.shift[i] - lastShift) - slope); lastShift = c.shift[i]; }
    bool going = false;
    for (int u = 0; u < unison.count; ++u)
    {
        const double to = speed * unison.ratio (u, c.detune.to);
        const float toLeft = gl[(size_t) u] * gain, toRight = gr[(size_t) u] * gain;
        going = (stereo ? copy<true> (c, d, u, to, toLeft, toRight, l, r) : copy<false> (c, d, u, to, toLeft, toRight, l, r)) || going;
    }
    finished = ! going;
    if (fadeIn)
    {
        const int length = juce::jmax (4, (int) (0.001 * rate));
        for (int i = 0; i < n && age < length; ++i) { const float y = eased ((double) ++age / length); l[i] *= y; r[i] *= y; }
        fadeIn = age < length;
    }
    double place = at[(size_t) (unison.count / 2)];
    if (way.loop == Loop::pingPong && place > way.loopTo) place = 2.0 * way.loopTo - place;
    shown = juce::jlimit (0.0f, 1.0f, (float) (way.frame (place) / d.length()));
}

} // namespace stsynth::source
