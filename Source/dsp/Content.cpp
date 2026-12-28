#include "Content.h"

/*  From audio to tables and spectra: find the pitch along the recording, then cut a cycle or measure the partials at places spread
    over the part that sounds. */

namespace stsynth
{
namespace
{
constexpr double kTau = juce::MathConstants<double>::twoPi;
constexpr int kFramesFromAudio = 128;           // as many places as a recording is looked at

std::vector<float> monoOf (const juce::AudioBuffer<float>& b)
{
    const int n = b.getNumSamples(), channels = juce::jmin (2, b.getNumChannels());
    std::vector<float> x ((size_t) n, 0.0f);
    if (channels == 0) return x;
    auto at = [&b] (int c, int i) { const float v = b.getSample (c, i); return std::isfinite (v) ? juce::jlimit (-1000.0f, 1000.0f, v) : 0.0f; };
    double left = 0.0, right = 0.0, both = 0.0;
    if (channels == 2)
        for (int i = 0; i < n; ++i) { const double l = at (0, i), r = at (1, i); left += l * l; right += r * r; both += 0.25 * (l + r) * (l + r); }
    const bool together = channels == 2 && both > 0.1 * juce::jmax (left, right);        // else the sides cancel: the louder one
    const int louder = channels == 2 && right > left ? 1 : 0;
    for (int i = 0; i < n; ++i) x[(size_t) i] = together ? 0.5f * (at (0, i) + at (1, i)) : at (louder, i);
    return x;
}

/** Period and level at a place, by the normalised square difference of the sound with itself. */
struct Pitch { double period = 0.0; float clarity = 0.0f, level = 0.0f; };
class PitchFinder
{
public:
    PitchFinder (const std::vector<float>& signal, double sampleRate)
        : x (signal), fs (sampleRate), order (orderFor (sampleRate)), size (1 << order), window (size / 2), fft (order),
          time ((size_t) size), re ((size_t) size / 2), im ((size_t) size / 2) {}

    Pitch at (double centre)
    {
        Pitch p;
        const int from = (int) std::lround (centre) - window / 2;
        double mean = 0.0, power = 0.0;
        for (int i = 0; i < window; ++i) { const float v = sampleAt (from + i); time[(size_t) i] = v; mean += v; }
        mean /= window;
        for (int i = 0; i < window; ++i) { auto& v = time[(size_t) i]; v -= (float) mean; power += (double) v * v; }
        p.level = (float) std::sqrt (power / window);
        if (power < 1.0e-9 * window) return p;
        std::vector<float>& own = copy;
        own.assign (time.begin(), time.begin() + window);
        std::fill (time.begin() + window, time.end(), 0.0f);
        fft.forward (time.data(), re.data(), im.data());
        re[0] *= re[0];
        im[0] *= im[0];
        for (size_t k = 1; k < re.size(); ++k) { re[k] = re[k] * re[k] + im[k] * im[k]; im[k] = 0.0f; }
        fft.inverse (re.data(), im.data(), time.data());

        const int shortest = juce::jmax (4, (int) (fs / 2400.0)), longest = juce::jmin (window * 2 / 3, (int) (fs / 26.0));
        auto& n = time;                                         // becomes 2 r / m
        double m = 2.0 * power;
        for (int lag = 0; lag <= longest + 1; ++lag)
        {
            if (lag > 0) m -= (double) own[(size_t) (lag - 1)] * own[(size_t) (lag - 1)] + (double) own[(size_t) (window - lag)] * own[(size_t) (window - lag)];
            n[(size_t) lag] = m > 1.0e-12 ? (float) (2.0 * n[(size_t) lag] / m) : 0.0f;
        }
        int lag = 1;
        while (lag < longest && n[(size_t) lag] > 0.0f) ++lag;   // down from the peak at 0
        struct Top { int lag; float height; };
        std::array<Top, 64> tops {};
        int count = 0;
        float best = 0.0f;
        for (; lag < longest; ++lag)
        {
            const float v = n[(size_t) lag];
            if (lag < shortest || v <= 0.0f || v < n[(size_t) lag - 1] || v <= n[(size_t) lag + 1]) continue;
            if (count > 0 && lag - tops[(size_t) count - 1].lag < shortest) { if (v > tops[(size_t) count - 1].height) tops[(size_t) count - 1] = { lag, v }; }
            else if (count < (int) tops.size()) tops[(size_t) count++] = { lag, v };
            best = juce::jmax (best, v);
        }
        for (int i = 0; i < count; ++i)
        {
            const auto [l, v] = tops[(size_t) i];
            if (v < 0.9f * best) continue;
            const double a = n[(size_t) l - 1], b = v, c = n[(size_t) l + 1], bend = a - 2.0 * b + c;
            p.period = l + (bend < -1.0e-9 ? juce::jlimit (-0.5, 0.5, 0.5 * (a - c) / bend) : 0.0);
            p.clarity = juce::jmin (1.0f, v);
            break;
        }
        return p;
    }

private:
    const std::vector<float>& x;
    double fs;
    int order, size, window;
    st::dsp::RealFft fft;
    std::vector<float> time, re, im, copy;
    static int orderFor (double fs) { int o = 11; while (o < 18 && (1 << o) < fs * 0.17) ++o; return o; }       // 18: a rate of 1.5 MHz
    float sampleAt (int i) const noexcept { return i >= 0 && i < (int) x.size() ? x[(size_t) i] : 0.0f; }
};

/** The part of a recording that sounds, and what its pitch does there. */
struct Course
{
    double from = 0.0, to = 0.0;                // samples
    bool pitched = false;
    double median = 0.0;                        // period
    float steady = 0.0f;                        // share of the sounding places whose pitch is within a semitone of it
    std::vector<double> place, period;          // period: never 0 when pitched, gaps are filled from beside

    double periodAt (double at) const noexcept
    {
        if (place.empty()) return median;
        const auto it = std::lower_bound (place.begin(), place.end(), at);
        if (it == place.begin()) return period.front();
        if (it == place.end()) return period.back();
        const size_t i = (size_t) (it - place.begin());
        const double u = (at - place[i - 1]) / juce::jmax (1.0e-9, place[i] - place[i - 1]);
        // from one note to the next there is no pitch in between
        return std::abs (std::log2 (period[i] / period[i - 1])) > 0.08 ? (u < 0.5 ? period[i - 1] : period[i]) : period[i - 1] + (period[i] - period[i - 1]) * u;
    }
};
/** The one period most places of a recording agree on, 0 if they do not. Several notes together have one as well: the time after which all
    of them come round. A place that hears an octave or a twelfth of it counts for it. */
double commonPeriod (const std::vector<float>& x, double fs)
{
    constexpr int kPlaces = 24;
    PitchFinder finder (x, fs);
    std::array<Pitch, kPlaces> found;
    float loudest = 0.0f;
    for (size_t i = 0; i < found.size(); ++i) { found[i] = finder.at (((double) i + 0.5) * (double) x.size() / kPlaces); loudest = juce::jmax (loudest, found[i].level); }
    if (loudest < 1.0e-5f) return 0.0;
    int sounding = 0, most = 0;
    double best = 0.0;
    auto counts = [&] (const Pitch& p) { return p.period > 0.0 && p.clarity > 0.45f && p.level >= 0.02f * loudest; };
    for (auto& p : found) sounding += p.level >= 0.02f * loudest;
    for (auto& goal : found)
    {
        if (! counts (goal)) continue;
        int agree = 0;
        double sum = 0.0;
        for (auto& p : found)
            if (const double times = counts (p) ? std::round (goal.period / p.period) : 0.0; times >= 1.0 && times <= 4.0 && std::abs (p.period * times / goal.period - 1.0) < 0.006)
            {
                ++agree;
                sum += p.period * times;
            }
        if (agree > most || (agree == most && sum / agree < 0.9 * best)) { most = agree; best = sum / agree; }
    }
    return most >= juce::jmax (1, (sounding + 1) / 2) ? best : 0.0;
}

Course follow (const std::vector<float>& x, double fs)
{
    Course c;
    const double n = (double) x.size();
    const int places = juce::jlimit (1, 400, (int) (n / (0.012 * fs)));
    PitchFinder finder (x, fs);
    std::vector<Pitch> found;
    float loudest = 0.0f;
    for (int i = 0; i < places; ++i)
    {
        c.place.push_back ((i + 0.5) * n / places);
        found.push_back (finder.at (c.place.back()));
        loudest = juce::jmax (loudest, found.back().level);
    }
    int first = 0, last = places - 1;
    while (first < last && found[(size_t) first].level < 0.004f * loudest) ++first;
    while (last > first && found[(size_t) last].level < 0.004f * loudest) --last;
    c.from = first == 0 ? 0.0 : c.place[(size_t) first];
    c.to = last == places - 1 ? n : c.place[(size_t) last];

    std::vector<double> clear;
    int sounding = 0;
    auto isClear = [&] (const Pitch& p) { return p.period > 0.0 && p.clarity > 0.8f && p.level >= 0.01f * loudest; };
    for (auto& p : found) { sounding += p.level >= 0.05f * loudest; if (isClear (p)) clear.push_back (p.period); }
    c.pitched = loudest > 1.0e-5f && ! clear.empty() && (double) clear.size() >= 0.35 * juce::jmax (1, sounding);
    if (! c.pitched) return c;
    std::nth_element (clear.begin(), clear.begin() + (std::ptrdiff_t) (clear.size() / 2), clear.end());
    c.median = clear[clear.size() / 2];

    // Octaves sounding together make the finder waver between them. One fundamental for all: the lower one, if it is there often
    // enough to be more than a slip. (The higher note has its place over it, as its even partials.)
    const auto below = std::count_if (clear.begin(), clear.end(), [&] (double p) { return std::abs (std::log2 (p / c.median) - 1.0) < 0.06; });
    if (below * 5 >= (std::ptrdiff_t) clear.size()) c.median *= 2.0;
    for (auto& p : found)
        if (isClear (p))
            if (const double octaves = std::log2 (p.period / c.median), whole = std::round (octaves); std::abs (whole) > 0.5 && std::abs (octaves - whole) < 0.06) p.period *= std::exp2 (-whole);

    // a single place that says something else than those around it is a slip as well
    c.period.assign ((size_t) places, 0.0);
    for (size_t i = 0; i < (size_t) places; ++i) if (isClear (found[i])) c.period[i] = found[i].period;
    auto smooth = c.period;
    for (int i = 0; i < places; ++i)
    {
        std::array<double, 5> near {};
        size_t k = 0;
        for (int d = -2; d <= 2; ++d) if (i + d >= 0 && i + d < places && c.period[(size_t) (i + d)] > 0.0) near[k++] = c.period[(size_t) (i + d)];
        if (k == 0 || c.period[(size_t) i] <= 0.0) continue;
        std::sort (near.begin(), near.begin() + (std::ptrdiff_t) k);
        if (std::abs (std::log2 (c.period[(size_t) i] / near[k / 2])) > 0.06) smooth[(size_t) i] = near[k / 2];
    }
    double before = 0.0;
    for (auto& p : smooth) { if (p > 0.0) before = p; else p = before; }
    before = 0.0;
    for (size_t i = smooth.size(); i-- > 0;) { if (smooth[i] > 0.0) before = smooth[i]; else smooth[i] = before; }
    c.period = smooth;
    int near = 0;
    for (auto& p : found) near += isClear (p) && p.level >= 0.05f * loudest && std::abs (std::log2 (p.period / c.median)) < 1.0 / 12.0;
    c.steady = (float) near / (float) juce::jmax (1, sounding);
    return c;
}

/** Reads between the samples without dulling: 32 points of a windowed sinc. */
class Reader
{
public:
    explicit Reader (const std::vector<float>& signal) : x (signal), kernel ((size_t) ((kSteps + 1) * kPoints))
    {
        for (int s = 0; s <= kSteps; ++s)
        {
            const double u = (double) s / kSteps;
            double sum = 0.0;
            for (int i = 0; i < kPoints; ++i)
            {
                const double d = i - (kPoints / 2 - 1) - u, w = 0.5 + 0.5 * std::cos (kTau * d / (kPoints + 1));
                const double v = (std::abs (d) < 1.0e-9 ? 1.0 : std::sin (0.5 * kTau * d) / (0.5 * kTau * d)) * w;
                kernel[(size_t) (s * kPoints + i)] = (float) v;
                sum += v;
            }
            for (int i = 0; i < kPoints; ++i) kernel[(size_t) (s * kPoints + i)] /= (float) sum;
        }
    }
    float operator() (double at) const noexcept
    {
        const double whole = std::floor (at), fine = (at - whole) * kSteps;
        const int k = (int) whole - (kPoints / 2 - 1), s = juce::jmin (kSteps - 1, (int) fine);      // just below a whole number, fine rounds up to kSteps
        const float u = (float) (fine - s);
        const float* a = kernel.data() + s * kPoints;
        const float* b = a + kPoints;
        if (k < 0 || k + kPoints > (int) x.size())
        {
            float v = 0.0f;
            for (int i = 0; i < kPoints; ++i) if (k + i >= 0 && k + i < (int) x.size()) v += x[(size_t) (k + i)] * (a[i] + u * (b[i] - a[i]));
            return v;
        }
        float v = 0.0f;
        for (int i = 0; i < kPoints; ++i) v += x[(size_t) (k + i)] * (a[i] + u * (b[i] - a[i]));
        return v;
    }
private:
    static constexpr int kPoints = 32, kSteps = 128;
    const std::vector<float>& x;
    std::vector<float> kernel;
};

/** Takes out what lies above the last harmonic (`tops`) a cycle can have, and turns each so that it lies as closely as possible on the
    one before: what morphs between them adds up instead of cancelling. */
void align (std::vector<std::vector<float>>& cycles, const std::vector<int>& tops)
{
    constexpr int size = Wavetable::kSize;
    constexpr size_t half = size / 2;
    st::dsp::RealFft fft (11);
    std::vector<float> re (half), im (half), re0 (half), im0 (half), t ((size_t) size);
    bool any = false;
    for (size_t f = 0; f < cycles.size(); ++f)
    {
        auto& c = cycles[f];
        fft.forward (c.data(), re.data(), im.data());
        re[0] = im[0] = 0.0f;
        for (size_t k = (size_t) juce::jlimit (1, (int) half - 1, tops[f]) + 1; k < half; ++k) re[k] = im[k] = 0.0f;
        std::vector<float> r2 = re, i2 = im;
        fft.inverse (r2.data(), i2.data(), c.data());
        int turn = 0;
        if (! any)
        {
            // the first begins where its fundamental does
            const double phase = std::atan2 (re[1], -im[1]);
            turn = (int) std::lround (-phase / kTau * size);
        }
        else
        {
            std::vector<float> pr (half), pi (half);
            for (size_t k = 1; k < half; ++k) { pr[k] = re[k] * re0[k] + im[k] * im0[k]; pi[k] = im[k] * re0[k] - re[k] * im0[k]; }
            fft.inverse (pr.data(), pi.data(), t.data());
            turn = (int) (std::max_element (t.begin(), t.end()) - t.begin());
        }
        turn = ((turn % size) + size) % size;
        std::rotate (c.begin(), c.begin() + turn, c.end());
        fft.forward (c.data(), re.data(), im.data());
        double power = 0.0;
        for (size_t k = 1; k < half; ++k) power += (double) re[k] * re[k] + (double) im[k] * im[k];
        if (power > 1.0e-9) { re0 = re; im0 = im; any = true; }
    }
}

/** "0.9,0.2;1,0" -> levels per frame. */
std::vector<std::vector<float>> drawn (const juce::String& text)
{
    std::vector<std::vector<float>> frames;
    for (auto& row : juce::StringArray::fromTokens (text, ";", ""))
    {
        if (row.trim().isEmpty() || frames.size() == 8) continue;
        std::vector<float> f;
        for (auto& v : juce::StringArray::fromTokens (row, ",", ""))
        {
            if (f.size() == 32) break;
            const float level = v.getFloatValue();
            f.push_back (std::isfinite (level) ? juce::jlimit (0.0f, 1.0f, level) : 0.0f);
        }
        frames.push_back (std::move (f));
    }
    if (frames.empty()) frames.push_back ({ 1.0f });
    return frames;
}

/** Bins to either side of a peak that belong to its tone. A pitch that moves smears the high partials: they get more. */
int reachOf (int partial, double spacing) noexcept { return juce::jmax (2, (int) juce::jmin (0.012 * partial * spacing, 0.16 * spacing)); }

/** Brings the power of a frame to 1; one that is silent stays so. */
void level (float* magnitude) noexcept
{
    double power = 0.0;
    for (int k = 0; k < Spectrum::kPartials; ++k) power += (double) magnitude[k] * magnitude[k];
    if (power < 1.0e-20) return;
    const float g = (float) (1.0 / std::sqrt (power));
    for (int k = 0; k < Spectrum::kPartials; ++k) magnitude[k] *= g;
}
}

//==============================================================================
void SampleData::measure()
{
    const int n = length(), channels = audio.getNumChannels();
    loudness = {};
    period = 0.0;
    if (n <= 0 || channels <= 0) return;
    if (sampleRate > 0.0) period = commonPeriod (monoOf (audio), sampleRate);
    loudness.cell = juce::jlimit (1, juce::jmax (1, n), (int) (0.005 * sampleRate));
    const int cells = (n + loudness.cell - 1) / loudness.cell;
    loudness.power.assign (1, 0.0);
    loudness.peak = 0.0f;
    double sum = 0.0;
    for (int k = 0; k < cells; ++k)
    {
        const int from = k * loudness.cell, count = juce::jmin (loudness.cell, n - from);
        float peak = 0.0f;
        for (int c = 0; c < channels; ++c)
        {
            const float* x = audio.getReadPointer (c, from);
            for (int i = 0; i < count; ++i) { sum += (double) x[i] * x[i] / channels; peak = juce::jmax (peak, std::abs (x[i])); }
        }
        loudness.power.push_back (sum);
        loudness.peaks.push_back (peak);
        loudness.peak = juce::jmax (loudness.peak, peak);
    }
    // what is shorter than 400 ms counts as a whole
    const int window = juce::jmin (cells, juce::jmax (1, (int) (0.4 * sampleRate) / loudness.cell));
    double most = 0.0;
    for (size_t k = (size_t) window; k < loudness.power.size(); ++k) most = juce::jmax (most, loudness.power[k] - loudness.power[k - (size_t) window]);
    loudness.loudest = (float) std::sqrt (most / juce::jmin ((double) n, (double) window * loudness.cell));
}

namespace convert
{
std::shared_ptr<const Wavetable> tableFromAudio (const juce::String& name, const juce::AudioBuffer<float>& audio, double fs, int cycleLength)
{
    constexpr int size = Wavetable::kSize, most = Wavetable::kMaxFrames;
    const auto x = monoOf (audio);
    const int n = (int) x.size();
    std::vector<std::vector<float>> cycles;
    std::vector<int> tops;
    if (n < 2) return Wavetable::build (name, {});
    if (! (fs > 0.0)) fs = 48000.0;

    if (cycleLength <= 0 && n <= size) cycleLength = n;                                     // so short: a single cycle
    if (cycleLength <= 0 && n % size == 0 && n / size <= most) cycleLength = size;          // a table as it is commonly saved
    if (cycleLength > 0)
    {
        cycleLength = juce::jlimit (2, n, cycleLength);
        const int there = n / cycleLength, count = juce::jmin (most, there);
        for (int f = 0; f < count; ++f)
        {
            const int from = (count < 2 ? 0 : (int) ((juce::int64) f * (there - 1) / (count - 1))) * cycleLength;
            cycles.emplace_back (x.begin() + from, x.begin() + from + cycleLength);
        }
        return Wavetable::build (name, cycles);
    }

    const auto course = follow (x, fs);
    const double usual = course.pitched ? course.median : (double) size;
    const int count = juce::jlimit (1, kFramesFromAudio, (int) ((course.to - course.from) / usual) - 1);
    const Reader read (x);
    for (int f = 0; f < count; ++f)
    {
        const double first = course.from + usual, last = juce::jmax (first, course.to - usual), at = count < 2 ? 0.5 * (first + last) : first + (last - first) * f / (count - 1);
        const double period = course.pitched ? course.periodAt (at) : usual;
        // two cycles fading into each other close without a seam
        std::vector<float> c ((size_t) size, 0.0f);
        for (int i = 0; i < 2 * size; ++i)
            c[(size_t) (i % size)] += (float) (0.5 - 0.5 * std::cos (kTau * i / (2.0 * size))) * read (at + ((double) i / size - 1.0) * period);
        cycles.push_back (std::move (c));
        tops.push_back ((int) (0.5 * period));
    }
    align (cycles, tops);
    return Wavetable::build (name, cycles);
}

std::shared_ptr<const Spectrum> spectrumFromAudio (const juce::String& name, const juce::AudioBuffer<float>& audio, double fs)
{
    constexpr int partials = Spectrum::kPartials;
    const auto x = monoOf (audio);
    if (! (fs > 0.0)) fs = 48000.0;
    auto s = std::make_shared<Spectrum>();
    s->name = name;
    s->numFrames = 1;
    s->magnitude.assign ((size_t) partials, 0.0f);
    s->noise = s->magnitude;
    if (x.size() < 2) return s;

    const auto course = follow (x, fs);
    const double usual = course.pitched ? course.median : fs / 65.406;                      // noise is laid out over a low C
    int order = 11;
    while ((1 << order) < 12.0 * usual && order < 15) ++order;
    const int size = 1 << order, half = size / 2;
    const int count = juce::jlimit (1, kFramesFromAudio, (int) ((course.to - course.from) / (0.01 * fs)));
    st::dsp::RealFft fft (order);
    std::vector<float> time ((size_t) size), re ((size_t) half), im ((size_t) half), window ((size_t) size);
    std::vector<double> power ((size_t) half);
    for (int i = 0; i < size; ++i) window[(size_t) i] = (float) (0.5 - 0.5 * std::cos (kTau * i / size));
    std::vector<std::array<double, (size_t) partials>> band ((size_t) count), tone ((size_t) count);
    std::vector<double> total ((size_t) count, 0.0);

    for (int f = 0; f < count; ++f)
    {
        const double at = course.from + (course.to - course.from) * (f + 0.5) / count;
        const int from = (int) std::lround (at) - half;
        for (int i = 0; i < size; ++i) time[(size_t) i] = from + i >= 0 && from + i < (int) x.size() ? window[(size_t) i] * x[(size_t) (from + i)] : 0.0f;
        fft.forward (time.data(), re.data(), im.data());
        power[0] = 0.0;
        for (size_t k = 1; k < (size_t) half; ++k) power[k] = (double) re[k] * re[k] + (double) im[k] * im[k];

        double spacing = size / (course.pitched ? course.periodAt (at) : usual);            // bins from partial to partial
        if (course.pitched)
        {
            // the low partials say more exactly where the high ones are
            double top = 0.0, bottom = 0.0;
            for (int h = 1; h <= 12 && (h + 0.5) * spacing < half - 2; ++h)
            {
                int best = juce::jmax (1, (int) (h * spacing - 0.25 * spacing));
                for (int k = best; k <= (int) (h * spacing + 0.25 * spacing); ++k) if (power[(size_t) k] > power[(size_t) best]) best = k;
                if (best < 2 || power[(size_t) best] <= power[(size_t) best - 1] || power[(size_t) best] <= power[(size_t) best + 1]) continue;
                const double a = std::log (power[(size_t) best - 1] + 1.0e-30), b = std::log (power[(size_t) best] + 1.0e-30), c = std::log (power[(size_t) best + 1] + 1.0e-30);
                const double where = best + juce::jlimit (-0.5, 0.5, 0.5 * (a - c) / juce::jmin (-1.0e-9, a - 2.0 * b + c)), weight = std::sqrt (power[(size_t) best]);
                top += weight * h * where;
                bottom += weight * h * h;
            }
            if (bottom > 0.0 && std::abs (top / bottom / spacing - 1.0) < 0.04) spacing = top / bottom;
        }
        for (int h = 1; h <= partials; ++h)
        {
            auto& all = band[(size_t) f][(size_t) (h - 1)];
            auto& peak = tone[(size_t) f][(size_t) (h - 1)];
            all = peak = 0.0;
            const int lo = juce::jmax (1, (int) std::ceil ((h - 0.5) * spacing)), hi = juce::jmin (half - 1, (int) std::ceil ((h + 0.5) * spacing) - 1);
            if (lo > hi || (h - 0.25) * spacing > half) continue;
            int best = lo;
            for (int k = lo; k <= hi; ++k) { all += power[(size_t) k]; if (power[(size_t) k] > power[(size_t) best]) best = k; }
            const int reach = reachOf (h, spacing);
            for (int k = juce::jmax (lo, best - reach); k <= juce::jmin (hi, best + reach); ++k) peak += power[(size_t) k];
            total[(size_t) f] += all;
        }
    }

    const double loudest = *std::max_element (total.begin(), total.end());
    s->numFrames = count;
    s->magnitude.assign ((size_t) (count * partials), 0.0f);
    s->noise = s->magnitude;
    if (loudest <= 1.0e-20) return s;
    const double spacing = size / usual;
    int good = (int) (std::find_if (total.begin(), total.end(), [&] (double t) { return t > 1.0e-5 * loudest; }) - total.begin());
    for (int f = 0; f < count; ++f)
    {
        // where it is all but silent, the last place that was not goes on
        if (total[(size_t) f] > 1.0e-5 * loudest) good = f;
        float* m = s->magnitude.data() + f * partials;
        float* b = s->noise.data() + f * partials;
        for (int h = 0; h < partials; ++h)
        {
            double all = 0.0, peak = 0.0;
            for (int d = -1; d <= 1; ++d)
            {
                const int g = juce::jlimit (0, count - 1, good + d);
                if (total[(size_t) g] <= 1.0e-5 * loudest) continue;
                const double w = (d == 0 ? 0.5 : 0.25) / total[(size_t) g];
                all += w * band[(size_t) g][(size_t) h];
                peak += w * tone[(size_t) g][(size_t) h];
            }
            m[h] = all > 1.0e-9 ? (float) std::sqrt (all) : 0.0f;
            // of plain noise the highest bins hold this much as well
            const double plain = juce::jmin (0.85, 1.7 * (2.0 * reachOf (h + 1, spacing) + 1.0) / spacing);
            const double share = all > 1.0e-12 ? (1.0 - peak / all) / (1.0 - plain) : 0.0;
            b[h] = (float) juce::jlimit (0.0, 1.0, share < 0.04 ? 0.0 : share);
        }
        level (m);
    }
    return s;
}

std::shared_ptr<const Wavetable> tableFromHarmonics (const juce::String& text)
{
    std::vector<std::vector<float>> cycles;
    for (auto& f : drawn (text))
    {
        std::vector<float> c ((size_t) Wavetable::kSize, 0.0f);
        for (size_t h = 0; h < f.size(); ++h)
            if (f[h] > 0.0f)
                for (size_t i = 0; i < c.size(); ++i) c[i] += f[h] * (float) std::sin (kTau * (double) ((h + 1) * i % (size_t) Wavetable::kSize) / Wavetable::kSize);
        cycles.push_back (std::move (c));
    }
    return Wavetable::build ("Drawn", cycles);
}

std::shared_ptr<const Spectrum> spectrumFromHarmonics (const juce::String& text)
{
    const auto frames = drawn (text);
    auto s = std::make_shared<Spectrum>();
    s->name = "Drawn";
    s->numFrames = (int) frames.size();
    s->magnitude.assign (frames.size() * (size_t) Spectrum::kPartials, 0.0f);
    s->noise = s->magnitude;
    for (size_t f = 0; f < frames.size(); ++f)
    {
        float* m = s->magnitude.data() + f * (size_t) Spectrum::kPartials;
        std::copy (frames[f].begin(), frames[f].end(), m);
        level (m);
    }
    return s;
}

int noteOf (const juce::AudioBuffer<float>&, double);         // for Library.cpp
/** The note a recording holds, if it holds one for most of its length; -1 = no single note. */
int noteOf (const juce::AudioBuffer<float>& audio, double fs)
{
    const auto x = monoOf (audio);
    if (x.size() < 1024 || ! (fs > 0.0)) return -1;
    const auto course = follow (x, fs);
    if (! course.pitched || course.steady < 0.7f) return -1;
    const int note = juce::roundToInt (69.0 + 12.0 * std::log2 (fs / course.median / 440.0));
    return juce::isPositiveAndBelow (note, 128) ? note : -1;
}
}

} // namespace stsynth
