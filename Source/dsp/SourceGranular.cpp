#include "SourceParts.h"
#include "SourceTap.h"

/*  Grains: short windowed pieces of a recording around a place in it. Each keeps what it was given when it began (place, length,
    pan, its share of the pitch) and only follows the note's pitch, so nothing that is turned can click.

    A tone cut into pieces that begin anywhere in its period is no tone any more: the pieces fight each other, it flutters and hisses. So
    every copy has a clock that runs through the period of the recording, and a grain begins at the place nearest to the one it was given
    where the recording is at that point of its period. A recording without a pitch is cut anywhere. Pieces that agree are louder than
    strangers, by how much depends on the recording, so the sum is looked at now and then and brought to its level. */

namespace stsynth::source
{
namespace
{
    double rootHz (const Chunk& c) noexcept { return 440.0 * quickExp2 ((c.fixed->root - 69) / 12.0); }

    /** Four points of a channel around k; `inside`: all of them are known to be there, else silence outside of the recording. */
    template <bool inside> inline Float4 around (const float* x, int k, int length) noexcept
    {
        if (inside || (k >= 1 && k + 2 < length)) return load4 (x + k - 1);
        float y[4];
        for (int j = 0; j < 4; ++j) { const int i = k - 1 + j; y[j] = i >= 0 && i < length ? x[i] : 0.0f; }
        return load4 (y);
    }
    inline Float4 hermite (Float4 a, Float4 b, Float4 c, Float4 d, Float4 u) noexcept
    {
        return b + four (0.5f) * u * (c - a + u * (four (2.0f) * a - four (5.0f) * b + four (4.0f) * c - d + u * (four (3.0f) * (b - c) + d - a)));
    }

    constexpr double kInStep = 2.0;                         // periods, for recordings with something faint an octave below their pitch
    constexpr double kLookSeconds = 0.02;                   // from one look at how loud the grains are together to the next
    constexpr float kOne = 131072.0f;                       // places within a chunk: 1 / 2^17 of a frame

    /** Samples first .. last of a grain, added. */
    struct Piece
    {
        const float* x0; const float* x1;
        int length, origin;                                 // frames; the frame that places count from
        std::int32_t place, step, bend;
        const std::int32_t* shift;                          // FM, per sample
        float t, tStep, left, right;

        template <bool inside, bool stereo, bool shifted> void run (float* l, float* r, int first, int last) const noexcept
        {
            const float count[4] = { 0.0f, 1.0f, 2.0f, 3.0f };
            const Float4 t4 = four (4.0f * tStep), one = four (1.0f), gl = four (left), gr = four (right);
            Float4 at = four (t) + load4 (count) * four (tStep);
            std::int32_t p = place, by = step;
            for (int i = first; i < last; i += 4)
            {
                int k[4];
                float f[4];
                for (int j = 0; j < 4; ++j)
                {
                    const std::int32_t q = shifted ? p + shift[i + j] : p;
                    k[j] = origin + (q >> 17);
                    f[j] = (float) (q & 131071) * (1.0f / kOne);
                    p += by;
                    by += bend;
                }
                const Float4 u = load4 (f), w = hann (smaller (at, one));
                auto channel = [&] (const float* x) noexcept
                {
                    Float4 a = around<inside> (x, k[0], length), b = around<inside> (x, k[1], length), c = around<inside> (x, k[2], length), d = around<inside> (x, k[3], length);
                    transpose (a, b, c, d);
                    return hermite (a, b, c, d, u) * w;
                };
                const Float4 yl = channel (x0), yr = stereo ? channel (x1) : yl;
                if (i + 4 <= last) { store4 (l + i, load4 (l + i) + yl * gl); store4 (r + i, load4 (r + i) + yr * gr); }
                else for (int j = 0; i + j < last; ++j) { l[i + j] += lane (yl * gl, j); r[i + j] += lane (yr * gr, j); }
                at += t4;
            }
        }
    };

    /** Frames in which the clock of a copy goes round; 0 = its grains are strangers. */
    double roundOf (const SampleData& d) noexcept { const double round = kInStep * d.period; return (double) d.length() > 4.0 * round ? round : 0.0; }

    /** How long a grain lasts, output samples: no longer than the recording does. `pitch` on top of the note's. */
    double lasts (const Chunk& c, const SampleData& d, double rate, float t, double pitch) noexcept
    {
        const double hz = c.hzFrom + (c.hzTo - c.hzFrom) * (double) t, speed = juce::jmin (64.0, hz / rootHz (c) * d.sampleRate / rate * pitch);
        return juce::jmin (juce::jmax (0.005, (double) c.size.at (t) * 0.001) * rate, juce::jmax (16.0, (double) d.length() / speed));
    }

    /** What brings `span` frames from `from` on, under the window, to the usual level, wherever in the recording they are: a decay is as
        loud at its end as at its start. Only what lies more than 36 dB below the loudest part stays softer, by as much as it is further
        down, because in the end that is noise. `share`: of a grain in the sum of all. */
    float levelAt (const Loudness& d, double from, double span, float share) noexcept
    {
        if (d.peaks.empty()) return share;
        constexpr double least = 2.5e-4;
        static constexpr double weight[8] = { 0.000483, 0.031753, 0.159320, 0.308447, 0.308447, 0.159320, 0.031753, 0.000483 };    // the window's power, by eighths
        double power = 0.0, before = d.upTo (from);
        for (int k = 0; k < 8; ++k)
        {
            const double next = d.upTo (from + span * (k + 1) * 0.125);
            power += weight[k] * (next - before);
            before = next;
        }
        const double loudest = (double) juce::jmax (d.loudest, 0.25f * kSteady);
        return share * kSteady / (float) std::sqrt (power * 8.0 / span + least * loudest * loudest);
    }
}

void GranularVoice::start (const Chunk& c, const SampleData& d, const Unison& unison, Random& random) noexcept
{
    reset();
    turn = (int) (random.next() % (std::uint32_t) unison.count);
    faded = 0;
    frames = d.length();
    // the copies are strangers to each other even when nothing is random, as grains are: together at first they would leave a hole behind
    std::array<float, kMaxUnison> cycles, gl, gr;
    for (size_t u = 0; u < clock.size(); ++u) { cycles[u] = c.phase.to + (u == 0 ? c.fixed->randomPhase : 1.0f) * random.unit(); clock[u] = (double) cycles[u] * d.period; }
    unison.weigh (c.blend.to, gl.data(), gr.data());
    inStep.begin (cycles.data(), gl.data(), unison.count);
    // as if it had been running: all the grains are there at once, each at another place in its window
    const int sounding = juce::jlimit (1, kGrains, c.fixed->grains * unison.count);
    for (int k = 0; k < sounding; ++k) spawn (c, d, unison, random, 1.0f, 0, ((float) k + 0.2f + 0.3f * random.unit()) / (float) sounding);
    wait = lasts (c, d, rate, 1.0f, 1.0) / sounding * 0.6;
    power = together (c, d, unison.count, 0);
    gain = roundOf (d) > 0.0 ? inStep.gain / std::sqrt (power) : 1.0f;
    gainStep = 0.0f;
    untilLook = (int) (kLookSeconds * rate);
}

/** Power of the grains of each copy together, `ahead` samples into the chunk, as part of what it would be if they were strangers: from a
    few points over the time in which the recording's period comes back. Copies among each other may beat as they like. */
float GranularVoice::together (const Chunk& c, const SampleData& d, int copies, int ahead) const noexcept
{
    constexpr int kLooks = 24;
    const int length = d.length();
    const float* const x0 = d.audio.getReadPointer (0);
    const float* const x1 = d.audio.getNumChannels() > 1 ? d.audio.getReadPointer (1) : x0;
    const double hz = c.hzFrom + (c.hzTo - c.hzFrom) * (double) ahead / juce::jmax (1, c.n), speed = hz / rootHz (c) * d.sampleRate / rate;
    const double apart = roundOf (d) / kLooks;
    if (apart <= 0.0) return 1.0f;
    float all = 1.0e-12f, each = 1.0e-12f;
    for (int u = 0; u < copies; ++u)
    {
        std::array<float, kLooks> l {}, r {};
        int count = 0;
        for (const auto& g : grains)
        {
            const float t = g.t + g.tStep * (float) (ahead - g.wait);
            if (! g.on || g.copy != u || g.wait > ahead || t >= 1.0f) continue;
            ++count;
            const float w = lane (hann (four (t)), 0), gl = w * g.left, gr = w * g.right;
            const double from = g.at + 0.5 + juce::jmin (64.0, speed * (double) g.pitch) * (double) g.speed * (ahead - g.wait), by = apart * (double) (g.pitch * g.speed);
            for (int k = 0; k < kLooks; ++k)
            {
                const double at = from + by * k;
                if (at < 0.0 || at >= (double) length) continue;
                const float a = gl * x0[(int) at], b = gr * x1[(int) at];
                l[(size_t) k] += a;
                r[(size_t) k] += b;
                each += a * a + b * b;
            }
        }
        if (count > 0) for (size_t k = 0; k < (size_t) kLooks; ++k) all += l[k] * l[k] + r[k] * r[k];
    }
    return juce::jlimit (0.5f, 64.0f, all / each);
}

void GranularVoice::spawn (const Chunk& c, const SampleData& d, const Unison& unison, Random& random, float t, int from, float window) noexcept
{
    Grain* g = nullptr;
    for (auto& x : grains) if (! x.on) { g = &x; break; }
    if (g == nullptr) return;
    const float detune = c.detune.at (t), blend = c.blend.at (t), spray = c.spray.at (t);
    std::array<float, kMaxUnison> gl, gr;
    unison.weigh (blend, gl.data(), gr.data());
    if (++turn >= unison.count) turn = 0;
    const auto u = (size_t) turn;

    // a hair to one side in pitch, more when the copies are far apart
    g->copy = turn;
    g->pitch = (float) (unison.ratio (turn, detune) * quickExp2 (random.swing() * ((double) (spray * detune * detune) * (1.0 / 12.0) + 0.003 * (double) std::sqrt (spray))));
    const double hz = c.hzFrom + (c.hzTo - c.hzFrom) * (double) t, speed = juce::jmin (64.0, hz / rootHz (c) * d.sampleRate / rate * g->pitch);
    const int length = d.length();
    const double samples = lasts (c, d, rate, t, (double) g->pitch);
    const double span = samples * speed, room = juce::jmax (0.0, (double) length - span);
    double place = (double) c.position.at (t) * room + (double) (random.swing() * spray * spray) * 0.5 * (double) length;
    if (place < 0.0) place = -place;
    if (place > room) place = juce::jmax (0.0, 2.0 * room - place);
    const bool reverse = c.fixed->reverse;
    g->at = reverse ? place + span * (1.0 - (double) window) : place + span * (double) window;
    if (const double period = roundOf (d); period > 0.0)
    {
        // to where the recording is as far in its period as this copy is now
        const double steady = c.hzFrom / rootHz (c) * d.sampleRate / rate, moving = c.n > 0 ? 0.5 * (c.hzTo - c.hzFrom) / rootHz (c) * d.sampleRate / rate * from / c.n : 0.0;
        const double now = (clock[u] + (steady + moving) * unison.ratio (turn, detune) * from) * (reverse ? -1.0 : 1.0);
        double by = now - g->at;
        by -= period * std::round (by / period);
        if (place + by < 0.0) by += period;
        if (place + by > room) by -= period;
        g->at += by;
        place += by;
    }
    g->t = window;
    g->tStep = (float) (1.0 / samples);
    g->speed = reverse ? -1.0f : 1.0f;
    g->wait = from;

    // strangers add up by power: 3/8 is the mean square of the window
    const float sounding = (float) juce::jlimit (1, kGrains, c.fixed->grains * unison.count);
    const float loud = levelAt (d.loudness, place, span, std::sqrt ((float) unison.count / (0.375f * sounding)));
    const float angle = random.swing() * (0.55f * spray + 0.35f * std::sqrt (spray)) * blend * (kPi1 * 0.25f), co = std::cos (angle), si = std::sin (angle);      // a little to one side
    g->left = loud * gl[u] * (co - si);
    g->right = loud * gr[u] * (co + si);
    g->id = ++born;
    g->on = true;
}

void GranularVoice::render (const Chunk& c, const SampleData& d, const Unison& unison, Random& random, float* l, float* r) noexcept
{
    const int n = c.n, length = d.length(), sounding = juce::jlimit (1, kGrains, c.fixed->grains * unison.count);
    frames = length;
    usual = sounding;
    std::fill (l, l + n, 0.0f);
    std::fill (r, r + n, 0.0f);
    while (wait < (double) n)
    {
        const int from = juce::jlimit (0, n - 1, (int) wait);
        const float t = (float) from / (float) n;
        spawn (c, d, unison, random, t, from, 0.0f);
        // never quite regular, or the rate of the grains would be heard as a tone
        const double gap = lasts (c, d, rate, t, 1.0) / sounding;
        wait += juce::jmax (1.0, gap * (1.0 + (0.15 + 0.6 * (double) c.spray.at (t)) * (double) random.swing()));
    }
    wait -= (double) n;
    // the level: where it is at each sample until the next look
    std::array<float, kMaxUnison> gl, gr;
    unison.weigh (c.blend.to, gl.data(), gr.data());
    inStep.after (c.hzTo / rate * n, unison.spread (c.detune.to, gl.data()));
    const double round = roundOf (d);
    float level[kRoom];
    for (int i = 0; i < n; ++i)
    {
        if (untilLook-- <= 0)
        {
            const int every = juce::jmax (1, (int) (kLookSeconds * rate));
            power += 0.4f * (together (c, d, unison.count, i) - power);
            gainStep = ((round > 0.0 ? inStep.gain / std::sqrt (power) : 1.0f) - gain) / (float) every;
            untilLook = every - 1;
        }
        gain += gainStep;
        level[i] = gain;
    }

    const double scale = d.sampleRate / (rate * rootHz (c)), from = c.hzFrom * scale, to = c.hzTo * scale;
    const bool stereo = d.audio.getNumChannels() > 1;
    std::int32_t ahead[2][kRoom];                                   // FM moves the place by cycles of the note, forwards and backwards
    double furthest = 0.0;                                          // frames
    if (c.shift != nullptr)
    {
        const float perCycle = (float) (d.sampleRate / rootHz (c));
        float most = 0.0f;
        for (int i = 0; i < n + 3; ++i)
        {
            const float by = juce::jmin (4000.0f, juce::jmax (-4000.0f, c.shift[juce::jmin (n - 1, i)] * perCycle));        // (NaN: the lowest)
            most = juce::jmax (most, std::abs (by));
            ahead[0][i] = (std::int32_t) (by * kOne);
            ahead[1][i] = -ahead[0][i];
        }
        furthest = (double) most;
    }
    for (auto& g : grains)
    {
        if (! g.on) continue;
        const int first = g.wait, last = juce::jmin (n, first + (int) std::ceil ((1.0f - g.t) / g.tStep));
        g.wait = 0;
        const double speed0 = juce::jlimit (0.0, 64.0, from * g.pitch) * g.speed, speed1 = juce::jlimit (0.0, 64.0, to * g.pitch) * g.speed;
        const double base = std::floor (g.at), count = last - first, mean = speed0 + (speed1 - speed0) * 0.5 * (double) (first + last) / n;
        Piece piece;
        piece.x0 = d.audio.getReadPointer (0);
        piece.x1 = stereo ? d.audio.getReadPointer (1) : piece.x0;
        piece.length = length;
        piece.origin = (int) base;
        piece.place = (std::int32_t) ((g.at - base) * (double) kOne);
        piece.step = (std::int32_t) std::lrint ((speed0 + (speed1 - speed0) * first / n) * (double) kOne);
        piece.bend = (std::int32_t) std::lrint ((speed1 - speed0) / n * (double) kOne);
        piece.shift = ahead[g.speed < 0.0f ? 1 : 0];
        piece.t = g.t;
        piece.tStep = g.tStep;
        piece.left = g.left;
        piece.right = g.right;
        g.at += mean * count;
        const double reach = 8.0 + 3.0 * std::abs (mean) + furthest, lowest = juce::jmin (base, g.at) - reach, highest = juce::jmax (base, g.at) + reach;
        auto run = [&]<bool inside> (std::bool_constant<inside>)
        {
            if (c.shift != nullptr) { if (stereo) piece.run<inside, true, true> (l, r, first, last);  else piece.run<inside, false, true> (l, r, first, last); }
            else                    { if (stereo) piece.run<inside, true, false> (l, r, first, last); else piece.run<inside, false, false> (l, r, first, last); }
        };
        if (lowest >= 0.0 && highest < (double) length) run (std::true_type()); else run (std::false_type());
        g.t += g.tStep * (float) count;
        if (g.t >= 1.0f - 1.0e-6f) g.on = false;
    }
    if (round > 0.0) for (int u = 0; u < unison.count; ++u) { auto& at = clock[(size_t) u]; at += 0.5 * (from + to) * unison.ratio (u, c.detune.to) * n; at -= round * std::floor (at / round); }
    for (int i = 0; i < n; ++i) { l[i] *= level[i]; r[i] *= level[i]; }
    const int fadeLength = juce::jmax (4, (int) (0.002 * rate));
    for (int i = 0; i < n && faded < fadeLength; ++i)
    {
        const float x = (float) ++faded / (float) fadeLength, y = x * x * (3.0f - 2.0f * x);
        l[i] *= y;
        r[i] *= y;
    }
}

int GranularVoice::getGrains (float* places, float* loudness, int max) const noexcept
{
    int n = 0;
    for (auto& g : grains)
        if (g.on && n < max)
        {
            places[n] = juce::jlimit (0.0f, 1.0f, (float) (g.at / juce::jmax (1, frames)));
            loudness[n++] = lane (hann (four (juce::jlimit (0.0f, 1.0f, g.t))), 0);
        }
    return n;
}
/** With more grains than room their numbers decide which are shown: an even choice from every stretch of time, or what is shown would swell
    and fade together, which the sound does not. */
int GranularVoice::getGrains (SoundingGrain* out, int slots) const noexcept
{
    int n = 0, sounding = 0;
    for (const auto& g : grains) sounding += g.on ? 1 : 0;
    const double share = juce::jmax (sounding, usual) <= slots ? 1.0 : (double) juce::jmax (1, slots - 2) / juce::jmax (1, usual);
    for (const auto& g : grains)
    {
        if (! g.on || n >= slots) continue;
        if (const double x = g.id * 0.7548776662; x - std::floor (x) >= share) continue;
        const float sides = std::abs (g.left) + std::abs (g.right);
        out[n++] = { juce::jlimit (0.0f, 1.0f, (float) (g.at / juce::jmax (1, frames))), lane (hann (four (juce::jlimit (0.0f, 1.0f, g.t))), 0),
                     (float) (1.0 / ((double) g.tStep * rate)), sides > 0.0f ? (std::abs (g.right) - std::abs (g.left)) / sides : 0.0f, g.id };
    }
    return n;
}

} // namespace stsynth::source
