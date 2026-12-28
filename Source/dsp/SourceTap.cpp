#include "SourceTap.h"
#include "Voice.h"

namespace stsynth
{

namespace
{
    constexpr auto relaxed = std::memory_order_relaxed;

    /** The gains of a source, left and right, wherever it goes. With a route to both filters it is heard twice, but it is one sound. */
    std::array<float, 2> gainsOf (const Flow& f, int source) noexcept
    {
        std::array<float, 2> g {};
        for (const auto& d : f.gain[source]) for (size_t c = 0; c < 2; ++c) g[c] = juce::jmax (g[c], d[c]);
        return g;
    }

    /** m = l * gl + r * gr, gains in a straight line; returns the sum of the squares of both parts. m may be null. */
    float mix (const float* l, const float* r, float* m, int n, float gl, float glTo, float gr, float grTo) noexcept
    {
        using namespace st::dsp;
        const float dl = (glTo - gl) / (float) n, dr = (grTo - gr) / (float) n;
        const float count[4] = { 1.0f, 2.0f, 3.0f, 4.0f };
        Float4 a = four (gl) + load4 (count) * four (dl), b = four (gr) + load4 (count) * four (dr), sum = four (0.0f);
        const Float4 da = four (4.0f * dl), db = four (4.0f * dr);
        int i = 0;
        for (; i + 4 <= n; i += 4)
        {
            const Float4 x = load4 (l + i) * a, y = load4 (r + i) * b;
            sum += x * x + y * y;
            if (m != nullptr) store4 (m + i, x + y);
            a += da;
            b += db;
        }
        float total = lane (sum, 0) + lane (sum, 1) + lane (sum, 2) + lane (sum, 3);
        for (; i < n; ++i)
        {
            const float x = l[i] * (gl + dl * (float) (i + 1)), y = r[i] * (gr + dr * (float) (i + 1));
            total += x * x + y * y;
            if (m != nullptr) m[i] = x + y;
        }
        return total;
    }

    float dot (const float* a, const float* b, int n) noexcept          // n: a multiple of 16
    {
        using namespace st::dsp;
        Float4 s0 = four (0.0f), s1 = s0, s2 = s0, s3 = s0;
        for (int i = 0; i < n; i += 16)
        {
            s0 += load4 (a + i) * load4 (b + i);
            s1 += load4 (a + i + 4) * load4 (b + i + 4);
            s2 += load4 (a + i + 8) * load4 (b + i + 8);
            s3 += load4 (a + i + 12) * load4 (b + i + 12);
        }
        const Float4 sum = (s0 + s1) + (s2 + s3);
        return lane (sum, 0) + lane (sum, 1) + lane (sum, 2) + lane (sum, 3);
    }
}

//==============================================================================
bool SourceTap::read (int source, std::uint64_t from, int count, Cell* out) const noexcept
{
    const auto end = written.load (std::memory_order_acquire);
    if (count < 1 || from + (std::uint64_t) count > end || end - from > (std::uint64_t) kCells) return false;
    const auto s = (size_t) source;
    for (int i = 0; i < count; ++i)
    {
        const auto& x = slots[(size_t) ((from + (std::uint64_t) i) % (std::uint64_t) kCells)];
        auto& o = out[i];
        for (size_t k = 0; k < (size_t) kCell; ++k) o.sound[k] = x.sound[s][k].load (relaxed);
        o.power = x.power[s].load (relaxed);
        o.hz = x.hz[s].load (relaxed);
        o.note = x.note[s].load (relaxed);
    }
    std::atomic_thread_fence (std::memory_order_acquire);
    return begun.load (relaxed) <= from + (std::uint64_t) kCells;       // cell n goes where n - kCells was
}

int SourceTap::readGrains (int source, SoundingGrain* out) const noexcept
{
    if (! isRunning()) return 0;
    const auto& g = grains[(size_t) source];
    const auto before = g.version.load (std::memory_order_acquire);
    if ((before & 1u) != 0) return -1;
    const int n = juce::jlimit (0, kMaxGrains, g.count.load (relaxed));
    for (size_t i = 0; i < (size_t) n; ++i)
        out[i] = { g.place[i].load (relaxed), g.loudness[i].load (relaxed), g.seconds[i].load (relaxed), g.pan[i].load (relaxed), g.id[i].load (relaxed) };
    std::atomic_thread_fence (std::memory_order_acquire);
    return g.version.load (relaxed) == before ? n : -1;
}

SourceTap::Reading SourceTap::getReading (int source) const noexcept
{
    if (! isRunning()) return {};
    const auto& r = readings[(size_t) source];
    return { r.slot.load (relaxed), r.position.load (relaxed), r.spray.load (relaxed), r.warp1.load (relaxed), r.warp2.load (relaxed) };
}
void SourceTap::setReading (int source, const Reading& x) noexcept
{
    auto& r = readings[(size_t) source];
    r.slot.store (x.slot, relaxed);
    r.position.store (x.position, relaxed);
    r.spray.store (x.spray, relaxed);
    r.warp1.store (x.warp1, relaxed);
    r.warp2.store (x.warp2, relaxed);
}

//==============================================================================
void SourceTap::prepare (double hostRate) noexcept
{
    double r = hostRate > 0.0 ? hostRate : 48000.0;
    int halved = 1;
    while (r > 50000.0) { r *= 0.5; halved *= 2; }
    rate.store (r, relaxed);
    grainsEvery = (int) (0.004 * hostRate);
    for (int f = 0; f < (int) ways.size(); ++f)
    {
        auto& w = ways[(size_t) f];
        w.every = (1 << f) * halved;
        w.taps = w.every == 1 ? 1 : juce::jmin (kMostTaps, kReach * w.every);
        if (w.every == 1) { w.h[0] = 1.0f; continue; }
        // half way down at half the new rate; flat to 0.4 of it, and what folds back below that is 55 dB down
        auto bessel = [] (double x) { double sum = 1.0, term = 1.0; for (int k = 1; k < 24; ++k) { term *= (0.5 * x / k) * (0.5 * x / k); sum += term; } return sum; };
        double sum = 0.0;
        for (int i = 0; i < w.taps; ++i)
        {
            const double t = i - 0.5 * (w.taps - 1), x = juce::MathConstants<double>::pi * t / w.every, y = 2.0 * t / w.taps;
            const double v = std::sin (x) / x * bessel (5.0 * std::sqrt (juce::jmax (0.0, 1.0 - y * y)));     // t is never 0: an even number of taps
            w.h[(size_t) i] = (float) v;
            sum += v;
        }
        for (auto& v : w.h) v = (float) (v / sum);
    }
    forget();
}

void SourceTap::forget() noexcept
{
    for (auto& p : past) p.fill (0.0f);
    for (auto& c : cell) c.fill (0.0f);
    ringing.fill (0);
    cellPower.fill (0.0f);
    energy.fill (0.0f);
    leadHeard.fill (false);
    phase = filled = 0;
    leader.fill (-1);
    lowestLeads = -1;
    note.fill (0);
    sinceGrains = grainsEvery;
}

bool SourceTap::open() noexcept
{
    const bool watched = watchers.load (relaxed) > 0;
    if (watched != wasWatched)
    {
        wasWatched = watched;
        forget();
        if (! watched) showSilence();
    }
    return watched;
}

void SourceTap::choose (const Settings& s, const Voice* voices, int numVoices, std::int64_t held) noexcept
{
    auto lowest = held;
    if (std::any_of (s.sources.begin(), s.sources.end(), [] (const auto& source) { return source.type == SourceType::spectral; }))
    {
        // about as loud: a fifth of the loudest will do, and who leads goes on until it is down to a tenth
        float loudest = 0.0f;
        for (int i = 0; i < numVoices; ++i) if (voices[i].isActive() && ! voices[i].isDying()) loudest = juce::jmax (loudest, voices[i].getLevel());
        const Voice* best = nullptr;
        for (int i = 0; i < numVoices; ++i)
        {
            const auto& v = voices[i];
            if (! v.isActive() || v.isDying() || v.getLevel() < loudest * (v.getNumber() == lowestLeads ? 0.1f : 0.2f)) continue;
            if (best == nullptr || v.getNote() < best->getNote() || (v.getNote() == best->getNote() && v.getNumber() > best->getNumber())) best = &v;
        }
        if (best != nullptr) lowest = best->getNumber();
    }
    lowestLeads = lowest;
    for (size_t k = 0; k < (size_t) kNumSources; ++k)
    {
        const auto now = s.sources[k].type == SourceType::spectral ? lowest : held;
        if (now == leader[k]) continue;
        leader[k] = now;
        if (now >= 0 && ++notes == 0) notes = 1;
        note[k] = now >= 0 ? notes : 0;
        // what is left of the voice before would only blur the beginning of this one
        std::fill_n (cell[k].begin(), filled, 0.0f);
        past[k].fill (0.0f);
        ringing[k] = 0;
    }
}

void SourceTap::add (const Settings&, const Voice& v, const Scratch& x, const Flow& a, const Flow& b, int start, int end, int factor) noexcept
{
    const int n = (end - start) * factor;
    for (int i = 0; i < kNumSources; ++i)
    {
        const auto k = (size_t) i;
        const bool leads = v.getNumber() == leader[k];
        if (leads) hz[k] = b.source[k].hz;
        const auto g0 = gainsOf (a, i), g1 = gainsOf (b, i);
        if (g0[0] + g0[1] + g1[0] + g1[1] <= 0.0f) continue;            // and its part of the Scratch is not its own
        float sum = 0.0f;
        for (int at = start; at < end;)                                 // the envelope is a line from knot to knot; for the power alone the ends will do
        {
            const int stop = leads ? juce::jmin (end, (at / kKnot + 1) * kKnot) : end, offset = (at - start) * factor, m = (stop - at) * factor;
            const float e0 = 0.5f * v.getLevelAt (at), e1 = 0.5f * v.getLevelAt (stop), t0 = (float) offset / (float) n, t1 = (float) (offset + m) / (float) n;
            auto gain = [&] (size_t c, float t) { return g0[c] + (g1[c] - g0[c]) * t; };
            sum += mix (x.source[i][0] + offset, x.source[i][1] + offset, leads ? lead[k].data() + offset : nullptr, m, gain (0, t0) * e0, gain (0, t1) * e1, gain (1, t0) * e0, gain (1, t1) * e1);
            at = stop;
        }
        energy[k] += 2.0f * sum;                                        // the gains were halved for the middle
        if (leads) leadHeard[k] = true;
    }
}

void SourceTap::advance (int length, int factor) noexcept
{
    const int n = length * factor, w = factor >= 4 ? 2 : factor >= 2 ? 1 : 0;
    const auto& way = ways[(size_t) w];
    if (w != wayNow)
    {
        wayNow = w;
        phase = 0;
        for (auto& c : cell) std::fill (c.begin(), c.begin() + filled, 0.0f);
        for (auto& p : past) p.fill (0.0f);
        ringing.fill (0);
    }

    const int first = way.every - 1 - phase, count = first < n ? 1 + (n - 1 - first) / way.every : 0, before = way.taps - 1;
    phase = (phase + n) % way.every;
    alignas (16) std::array<std::array<float, (size_t) kChunk>, kNumSources> out;
    for (size_t k = 0; k < (size_t) kNumSources; ++k)
    {
        const bool heard = leadHeard[k];
        if (way.every == 1)
        {
            if (heard) std::copy_n (lead[k].begin(), n, out[k].begin()); else std::fill_n (out[k].begin(), count, 0.0f);
            continue;
        }
        if (! heard && ringing[k] <= 0) { std::fill_n (out[k].begin(), count, 0.0f); continue; }
        ringing[k] = heard ? way.taps : ringing[k] - n;
        float* const p = past[k].data();
        if (heard) std::copy_n (lead[k].begin(), n, p + before); else std::fill_n (p + before, n, 0.0f);
        for (int i = 0; i < count; ++i) out[k][(size_t) i] = dot (way.h.data(), p + first + i * way.every, way.taps);
        std::memmove (p, p + n, (size_t) before * sizeof (float));
    }

    for (int done = 0; done < count;)
    {
        const int m = juce::jmin (count - done, kCell - filled);
        for (size_t k = 0; k < (size_t) kNumSources; ++k)
        {
            std::copy_n (out[k].begin() + done, m, cell[k].begin() + filled);
            cellPower[k] += energy[k] / (float) n * (float) m;
        }
        done += m;
        if ((filled += m) == kCell) hand();
    }
    energy.fill (0.0f);
    leadHeard.fill (false);
}

void SourceTap::hand() noexcept
{
    const auto number = written.load (relaxed);         // only this thread changes it
    begun.store (number + 1, relaxed);
    std::atomic_thread_fence (std::memory_order_release);
    auto& s = slots[(size_t) (number % (std::uint64_t) kCells)];
    for (size_t k = 0; k < (size_t) kNumSources; ++k)
    {
        for (size_t i = 0; i < (size_t) kCell; ++i) s.sound[k][i].store (cell[k][i], relaxed);
        s.power[k].store (cellPower[k] / (float) kCell, relaxed);
        s.hz[k].store (hz[k], relaxed);
        s.note[k].store (note[k], relaxed);
    }
    written.store (number + 1, std::memory_order_release);
    cellPower.fill (0.0f);
    filled = 0;
}

//==============================================================================
void SourceTap::takeGrains (const Settings& s, const Voice* voices, const VoiceSound* sounds, int numVoices, int blockSize) noexcept
{
    running.store (true, relaxed);
    if ((sinceGrains += blockSize) < grainsEvery) return;               // far more often than anybody looks
    sinceGrains = 0;
    auto sounding = [] (const Voice& v) { return v.isActive() && ! v.isDying() && ! v.isSilent(); };
    int heard = 0;
    for (int i = 0; i < numVoices; ++i) heard += sounding (voices[i]) ? 1 : 0;
    const int slotsEach = kMaxGrains / juce::jmax (1, heard);
    for (int k = 0; k < kNumSources; ++k)
    {
        std::array<SoundingGrain, (size_t) kMaxGrains> list;
        int count = 0;
        if (s.sources[(size_t) k].type == SourceType::granular)
            for (int i = 0; i < numVoices && count + slotsEach <= kMaxGrains; ++i)
            {
                const auto& v = voices[i];
                if (! sounding (v)) continue;
                const auto g = gainsOf (v.getNow(), k);
                const float gain = juce::jmax (g[0], g[1]) * v.getLevel();
                if (gain <= 0.0f) continue;
                const int found = sounds[i].getGrains (k, list.data() + count, slotsEach);
                for (int j = count; j < count + found; ++j)
                {
                    auto& x = list[(size_t) j];
                    x.loudness = juce::jmin (1.0f, x.loudness * gain);
                    x.id = ((std::uint32_t) v.getNumber() << 16) | (x.id & 0xffffu);
                }
                count += found;
            }
        putGrains (k, list.data(), count);
    }
}

void SourceTap::putGrains (int source, const SoundingGrain* x, int count) noexcept
{
    auto& shown = grainsShown[(size_t) source];
    if (count == 0 && shown == 0) return;
    shown = count;
    auto& g = grains[(size_t) source];
    const auto version = g.version.load (relaxed);
    g.version.store (version + 1, relaxed);
    std::atomic_thread_fence (std::memory_order_release);
    g.count.store (count, relaxed);
    for (size_t i = 0; i < (size_t) count; ++i)
    {
        g.place[i].store (x[i].place, relaxed);
        g.loudness[i].store (x[i].loudness, relaxed);
        g.seconds[i].store (x[i].seconds, relaxed);
        g.pan[i].store (x[i].pan, relaxed);
        g.id[i].store (x[i].id, relaxed);
    }
    g.version.store (version + 2, std::memory_order_release);
}

} // namespace stsynth
