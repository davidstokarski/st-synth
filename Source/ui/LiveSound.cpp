#include "LiveSound.h"

/*  How a cycle is found: the last periods of the leading voice (at least two, about 20 ms) are read from the tap at places that are evenly
    spread over its phase, so that glides and vibrato do not smear them, and transformed under a window. What stands at whole numbers of
    vibrations per period is the cycle; it closes by itself, whatever else was in the sound. It is then turned until it lies on the one before.

    Detuned copies, noise and inharmonic warps turn the phases of the higher harmonics round many times between two frames: drawn as they
    are they would flicker and look like no table at all. So each harmonic has the strength of all that sounds around it, but its phase
    counts only as far as it holds still for some 50 ms; for the rest it is that of the reference (or stays). What repeats itself is drawn
    exactly. */

namespace stsynth
{

namespace
{
    constexpr double kTwoPi = juce::MathConstants<double>::twoPi;
    constexpr int kCell = SourceTap::kCell;
    constexpr int kCycleOrder = 10, kPartialOrder = 11, kTurnOrder = 8, kShapeOrder = 7;
    static_assert (LiveSound::kPoints == 1 << kShapeOrder);
    constexpr int kHarmonics = 57;                      // of a cycle: what kPoints can show without steps
    constexpr double kLowest = 10.0;                    // Hz: below that there is no pitch: the cycle is the reference, a period a piece of 1 / kLowest seconds
    constexpr double kCycleSeconds = 0.02, kPartialSeconds = 0.035, kLoudSeconds = 0.024;
    constexpr double kPhaseSeconds = 0.05, kStrengthSeconds = 0.045;    // in which the phases and strengths of the harmonics go along while a note lasts
    constexpr float kNothing = 1.0e-9f;                 // mean square of a cell that is silent
    constexpr float kFloor = 1.0e-6f, kFloorDb = -60.0f, kTopDb = -3.0f;        // loudness 0 (as mean square) and 1
    constexpr double kLatest = 0.25;                    // seconds behind the sound, at which the clock leaves something out: longer than any usual block
    constexpr double kGap = 1.0 / LiveSound::kSteps;

    /** Between two samples: a windowed sinc, flat to 0.4 of the rate. */
    struct Reader
    {
        static constexpr int kTaps = 16, kHalf = kTaps / 2, kPlaces = 256;
        std::array<float, (size_t) ((kPlaces + 1) * kTaps)> h {};
        Reader()
        {
            for (int p = 0; p <= kPlaces; ++p)
            {
                double sum = 0.0;
                auto* row = h.data() + p * kTaps;
                for (int i = 0; i < kTaps; ++i)
                {
                    const double t = (double) (i - kHalf + 1) - (double) p / kPlaces, x = juce::MathConstants<double>::pi * t;
                    const double w = std::abs (t) < kHalf ? std::pow (std::cos (0.5 * x / kHalf), 1.6) : 0.0;
                    const double v = (std::abs (x) < 1.0e-9 ? 1.0 : std::sin (x) / x) * w;
                    row[i] = (float) v;
                    sum += v;
                }
                for (int i = 0; i < kTaps; ++i) row[i] = (float) (row[i] / sum);
            }
        }
        /** x[at], at >= kHalf - 1; kHalf samples are read behind it. */
        float operator() (const float* x, double at) const noexcept
        {
            using namespace st::dsp;
            const auto whole = (std::int64_t) at;
            const float* p = x + whole - (kHalf - 1);
            const float* row = h.data() + kTaps * (int) ((at - (double) whole) * kPlaces + 0.5);
            Float4 sum = four (0.0f);
            for (int i = 0; i < kTaps; i += 4) sum += load4 (p + i) * load4 (row + i);
            return lane (sum, 0) + lane (sum, 1) + lane (sum, 2) + lane (sum, 3);
        }
    };
    const Reader& reader() { static const Reader r; return r; }

    /** What brings steep edges to the size of a point: neither do they ring nor do they fall between two. */
    float softened (int harmonic) noexcept
    {
        const double x = juce::MathConstants<double>::pi * harmonic * 2.25 / LiveSound::kPoints, y = x < 1.0e-9 ? 1.0 : std::sin (x) / x;
        return (float) (y * y);
    }
    double wrapped (double cycles) noexcept { return cycles - std::floor (cycles); }
    /** Two cycles apart from each other by at most half a turn, 0..1. */
    double apart (double a, double b) noexcept { const double d = wrapped (a - b); return 2.0 * juce::jmin (d, 1.0 - d); }

    /** Cosine and sine of 1, 2 .. kHarmonics times an angle. */
    struct Turns
    {
        std::array<double, (size_t) kHarmonics + 1> re, im;
        explicit Turns (double cycles) noexcept
        {
            const double c = std::cos (kTwoPi * cycles), s = std::sin (kTwoPi * cycles);
            re[0] = 1.0;
            im[0] = 0.0;
            for (size_t i = 1; i <= (size_t) kHarmonics; ++i) { re[i] = re[i - 1] * c - im[i - 1] * s; im[i] = re[i - 1] * s + im[i - 1] * c; }
        }
    };
    struct Harmonics
    {
        std::array<float, (size_t) kHarmonics + 1> re {}, im {};        // [1 .. kHarmonics]
        bool any = false;
        void turn (double cycles) noexcept
        {
            const Turns by (cycles);
            for (size_t i = 1; i <= (size_t) kHarmonics; ++i)
            {
                const float c = (float) by.re[i], s = (float) by.im[i], x = re[i];
                re[i] = x * c - im[i] * s;
                im[i] = x * s + im[i] * c;
            }
        }
        void toLengthOne() noexcept
        {
            float sum = 0.0f;
            for (size_t i = 1; i <= (size_t) kHarmonics; ++i) sum += re[i] * re[i] + im[i] * im[i];
            any = sum > 1.0e-20f;
            const float g = any ? 1.0f / std::sqrt (sum) : 0.0f;
            for (size_t i = 1; i <= (size_t) kHarmonics; ++i) { re[i] *= g; im[i] *= g; }
        }
    };
}

struct LiveSound::Tools
{
    st::dsp::RealFft cycle { kCycleOrder }, partial { kPartialOrder }, turn { kTurnOrder }, shape { kShapeOrder };
    std::array<float, 1 << kPartialOrder> points {}, hannLong {};
    std::array<float, 1 << kCycleOrder> hann {};
    std::array<float, 1 << (kPartialOrder - 1)> re {}, im {};
    std::array<float, 1 << kTurnOrder> along {};
    std::array<float, (size_t) kHarmonics + 1> soft {};
    std::array<float, (size_t) kPoints + 1> resting {};     // what is read as long as nothing has been heard
    Harmonics last, reference;                              // of length 1
    /** Of the last cycle that was kept: the direction of each harmonic, averaged (1 long if it stands still), and its strength. */
    struct Course { std::array<float, (size_t) kHarmonics + 1> re {}, im {}, size {}; } course;

    Tools()
    {
        for (size_t i = 0; i < hann.size(); ++i) hann[i] = (float) (0.5 - 0.5 * std::cos (kTwoPi * (double) i / (double) hann.size()));
        for (size_t i = 0; i < hannLong.size(); ++i) hannLong[i] = (float) (0.5 - 0.5 * std::cos (kTwoPi * (double) i / (double) hannLong.size()));
        for (int k = 1; k <= kHarmonics; ++k) soft[(size_t) k] = softened (k);
        rest (nullptr, 0);
    }
    void rest (const float* x, int n)
    {
        float most = 0.0f;
        for (size_t i = 0; i < (size_t) kPoints; ++i)
        {
            const double at = (double) i / kPoints;
            if (x == nullptr) resting[i] = (float) std::sin (kTwoPi * at);
            else
            {
                const double place = at * n;
                const int a = juce::jmin (n - 1, (int) place), b = (a + 1) % n;
                resting[i] = x[a] + (float) (place - a) * (x[b] - x[a]);
            }
            most = juce::jmax (most, std::abs (resting[i]));
        }
        for (auto& v : resting) v *= most > 1.0e-6f ? 1.0f / most : 0.0f;
        resting[(size_t) kPoints] = resting[0];
    }

    /** The turn (cycles) that lays `h` best on `on`. `expected`: where it should be if the pitch is exactly what it is meant to be (below 0:
        nobody knows); a sound with two places that are nearly as good stays where it is. */
    double turnFor (const Harmonics& h, const Harmonics& on, double expected) noexcept
    {
        constexpr int size = 1 << kTurnOrder;
        std::fill_n (re.begin(), size / 2, 0.0f);
        std::fill_n (im.begin(), size / 2, 0.0f);
        float length = 0.0f;
        for (size_t k = 1; k <= (size_t) kHarmonics; ++k)
        {
            re[k] = h.re[k] * on.re[k] + h.im[k] * on.im[k];
            im[k] = h.im[k] * on.re[k] - h.re[k] * on.im[k];
            length += h.re[k] * h.re[k] + h.im[k] * h.im[k];
        }
        Harmonics product;                                  // the transform overwrites them
        std::copy_n (re.begin(), product.re.size(), product.re.begin());
        std::copy_n (im.begin(), product.im.size(), product.im.begin());
        turn.inverse (re.data(), im.data(), along.data());
        const float unit = (float) size * 0.5f / std::sqrt (juce::jmax (1.0e-20f, length));             // now -1..1: how alike they are
        int best = 0;
        float most = -10.0f;
        for (int j = 0; j < size; ++j)
        {
            const float d = expected < 0.0 ? 0.0f : (float) apart ((double) j / size, expected), score = along[(size_t) j] * unit - 0.1f * d * d;
            if (score > most) { most = score; best = j; }
        }
        if (expected >= 0.0 && along[(size_t) best] * unit < 0.3f) return expected;
        double at = (double) best / size;
        for (int pass = 0; pass < 3; ++pass)
        {
            double slope = 0.0, bend = 0.0;
            const Turns by (at);
            for (size_t k = 1; k <= (size_t) kHarmonics; ++k)
            {
                const double x = (double) product.re[k], y = (double) product.im[k];
                slope -= (double) k * (x * by.im[k] + y * by.re[k]);
                bend -= (double) (k * k) * (x * by.re[k] - y * by.im[k]);
            }
            if (bend >= 0.0) break;
            at -= juce::jlimit (-1.0 / size, 1.0 / size, slope / bend / kTwoPi);
        }
        return wrapped (at);
    }
};

//==============================================================================
LiveSound::LiveSound (const SourceTap& t, int s, unsigned w)
    : tap (t), source (s), wishes (w), past ((size_t) kMoments), incoming ((size_t) SourceTap::kCells), sound ((size_t) (kKept * kCell)), cells ((size_t) kKept), tools (std::make_unique<Tools>())
{
    reader();
    reset();
}
LiveSound::~LiveSound() = default;
void LiveSound::setWishes (unsigned w) noexcept { wishes = w; if ((w & grains) == 0) numGrains = 0; }

void LiveSound::reset() noexcept
{
    clear();
    moving = wasRunning = false;
    base = seen = valid = tap.isRunning() ? 0 : tap.getWritten();       // in silence all there is belongs to notes that are over
    rate = 0.0;
}
/** Rest: all of the past is silence in the resting shape. */
void LiveSound::clear() noexcept
{
    now.loudness = now.peak = 0.0f;
    now.travel = 0.0;
    now.cycle = tools->resting;
    now.power.fill (0.0f);
    now.time = time;
    for (int k = 0; k < kMoments; ++k)
    {
        auto& m = past[(size_t) ((newest - k + kMoments) % kMoments)];
        m = now;
        m.time = time - k * kGap;
    }
    tools->last.any = false;
    cycleNote = partialNote = note = 0;
    hz = 0.0f;
    steadiness = 1.0f;
    silentFor = kRest;
    numGrains = 0;
}

float LiveSound::scale (float meanSquare) noexcept
{
    if (meanSquare <= kFloor) return 0.0f;
    const float x = juce::jlimit (0.0f, 1.0f, (10.0f * std::log10 (meanSquare) - kFloorDb) / (kTopDb - kFloorDb));
    return x * x;
}
float LiveSound::powerOf (float loudness) noexcept { return loudness > 0.0f ? std::pow (10.0f, 0.1f * (kFloorDb + (kTopDb - kFloorDb) * std::sqrt (loudness))) : 0.0f; }

void LiveSound::setReference (const float* x, int n) noexcept
{
    auto& t = *tools;
    if (x == nullptr || n < 2) { t.reference.any = false; t.rest (nullptr, 0); }
    else
    {
        t.rest (x, n);
        std::copy_n (t.resting.begin(), kPoints, t.points.begin());
        t.shape.forward (t.points.data(), t.re.data(), t.im.data());
        for (size_t k = 1; k <= (size_t) kHarmonics; ++k) { t.reference.re[k] = t.re[k]; t.reference.im[k] = t.im[k]; }
        t.reference.toLengthOne();
    }
    if (! moving) clear();
}

//==============================================================================
/** Copies what is new. */
void LiveSound::take() noexcept
{
    constexpr auto most = (std::uint64_t) SourceTap::kCells;
    const auto written = tap.getWritten();
    if (const double r = tap.getRate(); ! juce::exactlyEqual (r, rate))
    {
        if (rate > 0.0) base = seen = valid = written;
        rate = r;
    }
    // a little room, so that the writer does not catch up while this reads
    if (written - seen > most - 64) base = seen = valid = written - (most - 64);
    const auto count = written - seen;
    if (count == 0) return;
    if (! tap.read (source, seen, (int) count, incoming.data())) { base = seen = valid = written; return; }
    if (seen - base + count > (std::uint64_t) kKept)
    {
        const auto drop = (size_t) (seen - base - most), kept = (size_t) most;
        std::memmove (sound.data(), sound.data() + drop * (size_t) kCell, kept * (size_t) kCell * sizeof (float));
        std::copy_n (cells.begin() + (std::ptrdiff_t) drop, kept, cells.begin());
        base += drop;
    }
    for (size_t i = 0; i < (size_t) count; ++i)
    {
        const auto k = (size_t) (seen - base) + i;
        const auto& c = incoming[i];
        std::copy (c.sound.begin(), c.sound.end(), sound.begin() + (std::ptrdiff_t) (k * (size_t) kCell));
        cells[k] = { c.power, c.hz, c.note };
    }
    seen = written;
    valid = juce::jmax (valid, base);
}

bool LiveSound::update (double dt) noexcept
{
    const bool running = tap.isRunning();
    if (! running && ! moving) { wasRunning = false; return false; }
    dt = juce::jlimit (0.0, 1.0, dt);
    double step = dt;
    if (running)
    {
        const auto before = seen;
        const bool first = rate <= 0.0;
        take();
        if (! wasRunning && ! first) valid = juce::jmax (base, before);         // what is older belongs to another time
        const double end = (double) seen * kCell, late = (end - clock) / rate - dt;
        const bool left = valid > before || first;                              // something was missed, as when the picture was out of sight
        if (left || ! wasRunning || late > kLatest || end < clock) { clock = end; spare = 0.0; }
        else
        {
            // as close behind as the host's blocks allow without having to wait for one
            spare = juce::jmin (late, spare + 0.02 * dt);
            const double next = juce::jmin (end, clock + dt * rate * (1.0 + juce::jlimit (0.0, 0.2, 0.5 * (spare - 0.003))));
            step = (next - clock) / rate;
            clock = next;
        }
        if (left)
        {
            // the past anew, as far as it is still known
            const bool was = moving;
            clear();
            moving = was;
            const double known = juce::jmin (0.3, (clock - (double) valid * kCell) / rate);
            for (auto& m : past) m.time -= known;
        }
    }
    wasRunning = running;
    time += step;

    float loudest = 0.0f;
    while (time - past[(size_t) newest].time >= kGap)
    {
        const double at = past[(size_t) newest].time + kGap;
        const auto& before = past[(size_t) newest];
        auto& m = past[(size_t) ((newest + 1) % kMoments)];
        m = before;
        m.time = at;
        look (m, clock - (time - at) * rate, true);
        newest = (newest + 1) % kMoments;
        loudest = juce::jmax (loudest, m.loudness);
    }
    now = past[(size_t) newest];
    now.time = time;
    const bool heard = running && powerAt (clock) > kFloor;
    look (now, clock, false);
    if (heard || (! moving && loudest > 0.0f)) { moving = true; silentFor = 0.0; }
    else if (! moving) return false;
    else
    {
        const double was = kRest - silentFor;
        silentFor += dt;
        if (silentFor >= kRest) { clear(); moving = false; return true; }
        const float left = (float) ((kRest - silentFor) / was);
        for (auto& m : past) { m.loudness *= left; m.peak *= left; }
        now.loudness *= left;
        now.peak *= left;
    }
    if ((wishes & grains) != 0) takeGrains (dt);
    return moving;
}

/** Mean square of the whole source just before a position. The silence in front of a sound does not count: an attack is there at once. */
float LiveSound::powerAt (double position) const noexcept
{
    const auto end = (std::int64_t) juce::jmin ((double) seen, std::ceil (position / kCell)) - (std::int64_t) base;
    const auto from = juce::jmax ((std::int64_t) (valid - base), end - (std::int64_t) (kLoudSeconds * rate / kCell));
    float sum = 0.0f;
    int count = 0;
    for (auto i = from; i < end; ++i)
    {
        const float p = cells[(size_t) i].power;
        if (count > 0 || p > kNothing) { sum += p; ++count; }
    }
    return count > 0 ? sum / (float) count : 0.0f;
}

/** Fills a moment, a copy of the last one that was kept, with what is heard at a position. */
void LiveSound::look (Moment& m, double position, bool keep) noexcept
{
    const auto& before = past[(size_t) newest];
    const float falling = (float) std::exp (-(m.time - before.time) / kFall), least = before.loudness * falling;
    m.loudness = least > 0.002f ? least : 0.0f;
    if (! wasRunning || rate <= 0.0 || position <= (double) valid * kCell) return;
    m.loudness = juce::jmax (m.loudness, scale (powerAt (position)));
    if (m.loudness <= 0.0f) return;

    position = juce::jmin (position, (double) seen * kCell - Reader::kHalf);
    const int cell = (int) ((std::int64_t) std::floor (position / kCell) - (std::int64_t) base), first = (int) (valid - base);
    if (cell <= first || cells[(size_t) cell].note == 0) return;
    const auto& c = cells[(size_t) cell];
    if (! keep) { hz = c.hz; note = c.note; }
    m.travel = before.travel + travelBetween (position - (m.time - before.time) * rate, position);
    if ((wishes & (cycles | partials)) == 0) return;

    // the sound of this note alone: the cell it began in is not all its own
    const double period = rate / juce::jmax (kLowest, (double) c.hz);
    const int most = (int) (juce::jmax (4.0 * period, kPartialSeconds * rate * 1.1) / kCell) + 2;
    int from = cell;
    while (from > first && cell - from < most && cells[(size_t) from - 1].note == c.note) --from;
    const int available = juce::jmax (0, (int) (position - (double) (base + (std::uint64_t) from + 1) * kCell));
    if ((wishes & cycles) != 0) findCycle (m, before, position, cell, available, keep);
    if ((wishes & partials) != 0) findPartials (m, before, position, cell, available, keep);
}

/** `of`: what a pitch in Hz adds in a second. */
template <typename PerSecond> double LiveSound::sumBetween (double from, double to, PerSecond&& of) const noexcept
{
    double sum = 0.0;
    from = juce::jmax (from, (double) valid * kCell);
    while (from < to)
    {
        const auto cell = (std::int64_t) std::floor (from / kCell);
        const double stop = juce::jmin (to, (double) (cell + 1) * kCell);
        const auto i = (size_t) juce::jlimit ((std::int64_t) 0, (std::int64_t) (seen - base) - 1, cell - (std::int64_t) base);
        if (cells[i].note != 0) sum += (stop - from) * of ((double) cells[i].hz) / rate;
        from = stop;
    }
    return sum;
}
double LiveSound::phaseBetween (double from, double to) const noexcept { return sumBetween (from, to, [] (double f) { return f; }); }
double LiveSound::travelBetween (double from, double to) const noexcept { return sumBetween (from, to, [] (double f) { return kPace * std::sqrt (juce::jlimit (16.0, 8000.0, f) / 440.0); }); }

void LiveSound::unroll (int cell, double end, double periods, float* out, int n) const noexcept
{
    const auto& read = reader();
    const double origin = (double) base * kCell, step = periods / n;
    auto paceOf = [this] (int i)                                    // cycles per sample, in the middle of a cell
    {
        const auto& c = cells[(size_t) i];
        const double h = i > 0 && cells[(size_t) i - 1].note == c.note ? 0.5 * ((double) c.hz + (double) cells[(size_t) i - 1].hz) : (double) c.hz;
        return juce::jmax (kLowest, h) / rate;
    };
    double upper = end - origin, done = 0.0, pace = paceOf (cell), lower = (double) cell * kCell;
    double way = (upper - lower) * pace;                            // cycles in this cell
    for (int i = n; --i >= 0;)
    {
        const double d = (double) (n - i) * step;
        while (d - done > way && cell > 0)
        {
            done += way;
            upper = lower;
            pace = paceOf (--cell);
            lower = (double) cell * kCell;
            way = kCell * pace;
        }
        out[i] = read (sound.data(), juce::jmax ((double) Reader::kHalf, upper - (d - done) / pace));
    }
}

void LiveSound::findCycle (Moment& m, const Moment& before, double position, int cell, int available, bool keep) noexcept
{
    auto& t = *tools;
    constexpr int n = 1 << kCycleOrder;
    if ((double) cells[(size_t) cell].hz < kLowest) { m.cycle = t.resting; m.peak = std::sqrt (powerAt (position)); return; }
    const double pitch = (double) cells[(size_t) cell].hz, period = rate / pitch;
    const int wanted = juce::jmax (2, juce::roundToInt (kCycleSeconds * pitch)), periods = juce::jmin (wanted, (int) ((double) available / period));
    if (periods < 1) return;
    const int harmonics = juce::jmin (kHarmonics, (int) (0.45 * period), (n / 2 - 1) / periods);
    if (harmonics < 1) return;
    unroll (cell, position, periods, t.points.data(), n);

    float all = 0.0f;
    if (periods > 1) for (size_t i = 0; i < (size_t) n; ++i) t.points[i] *= t.hann[i];
    for (size_t i = 0; i < (size_t) n; ++i) all += t.points[i] * t.points[i];
    if (all < 1.0e-10f * (float) n) return;                         // this voice is silent, though others may sound
    t.cycle.forward (t.points.data(), t.re.data(), t.im.data());
    const float unit = (periods > 1 ? 4.0f : 2.0f) / (float) n;
    auto power = [&t] (int bin) { return t.re[(size_t) bin] * t.re[(size_t) bin] + t.im[(size_t) bin] * t.im[(size_t) bin]; };
    const int half = (periods - 1) / 2;
    Harmonics h;
    for (int k = 1; k <= harmonics; ++k)
    {
        const auto i = (size_t) k, bin = (size_t) (k * periods);
        float size = unit * t.soft[i];
        if (periods > 2)
        {
            // as strong as all of its band: what modulates at another ratio stands beside the harmonics, not on them. The power of a tone
            // lies in three places under the window, 1.5 times that of the middle one; what is below the first harmonic belongs to it.
            const int middle = k * periods, last = juce::jmin (n / 2 - 1, middle + half);
            float sum = 0.0f;
            for (int b = k == 1 ? 1 : middle - half; b <= last; ++b) sum += power (b);
            if ((periods & 1) == 0) sum += 0.5f * ((k > 1 ? power (middle - periods / 2) : 0.0f) + (middle + periods / 2 < n / 2 ? power (middle + periods / 2) : 0.0f));
            const float at = power (middle);
            size *= at > 1.0e-12f * sum ? std::sqrt (sum / (1.5f * at)) : 0.0f;
        }
        h.re[i] = t.re[bin] * size;
        h.im[i] = t.im[bin] * size;
    }
    const bool goesOn = cycleNote == cells[(size_t) cell].note && t.last.any;
    const double expected = goesOn ? wrapped (turned - phaseBetween (cyclePosition, position)) : -1.0;
    double turn = 0.0;
    if (t.last.any || t.reference.any)
    {
        // on the one before; the reference pulls gently, at the start of a note firmly
        auto on = t.last.any ? t.last : t.reference;
        if (t.last.any && t.reference.any)
        {
            const float pull = goesOn ? 0.2f : 2.0f;
            for (size_t k = 1; k <= (size_t) kHarmonics; ++k) { on.re[k] += pull * t.reference.re[k]; on.im[k] += pull * t.reference.im[k]; }
            on.toLengthOne();
        }
        turn = t.turnFor (h, on, expected);
    }
    else
    {
        size_t k = 1;
        auto size = [&h] (size_t i) { return h.re[i] * h.re[i] + h.im[i] * h.im[i]; };
        for (size_t i = 2; i <= (size_t) harmonics; ++i) if (size (i) > 16.0f * size (k)) k = i;        // the fundamental, unless there is none
        turn = wrapped (-(std::atan2 ((double) h.im[k], (double) h.re[k]) / kTwoPi + 0.25) / (double) k);
    }
    h.turn (turn);

    // strengths as they are, phases as far as they hold still
    auto course = t.course;
    const auto seconds = m.time - before.time;
    const float phaseShare = (float) -std::expm1 (-seconds / kPhaseSeconds), sizeShare = (float) -std::expm1 (-seconds / kStrengthSeconds);
    float still = 0.0f, whole = 1.0e-20f;
    for (size_t k = 1; k <= (size_t) kHarmonics; ++k)
    {
        const float size = std::sqrt (h.re[k] * h.re[k] + h.im[k] * h.im[k]);
        const float x = size > 1.0e-9f ? h.re[k] / size : 0.0f, y = size > 1.0e-9f ? h.im[k] / size : 0.0f;
        auto &u = course.re[k], &v = course.im[k];
        if (goesOn) { u += phaseShare * (x - u); v += phaseShare * (y - v); course.size[k] += sizeShare * (size - course.size[k]); }
        else        { u = 0.5f * x; v = 0.5f * y; course.size[k] = size; }
        const float length = std::sqrt (u * u + v * v), sure = juce::jmin (1.0f, length * length);
        const auto& other = t.reference.any && std::abs (t.reference.re[k]) + std::abs (t.reference.im[k]) > 0.002f ? t.reference : t.last;
        const float far = std::sqrt (other.re[k] * other.re[k] + other.im[k] * other.im[k]);
        float a = x, b = y;                                         // the first time, and nothing to go by
        if (other.any && far > 1.0e-6f && length > 1.0e-6f)
        {
            a = sure * u / length + (1.0f - sure) * other.re[k] / far;
            b = sure * v / length + (1.0f - sure) * other.im[k] / far;
            const float g = std::sqrt (a * a + b * b);
            if (g > 1.0e-3f) { a /= g; b /= g; } else { a = other.re[k] / far; b = other.im[k] / far; }
        }
        h.re[k] = course.size[k] * a;
        h.im[k] = course.size[k] * b;
        still += sure * course.size[k] * course.size[k];
        whole += course.size[k] * course.size[k];
    }

    std::fill_n (t.re.begin(), kPoints / 2, 0.0f);
    std::fill_n (t.im.begin(), kPoints / 2, 0.0f);
    for (size_t k = 1; k <= (size_t) kHarmonics; ++k) { t.re[k] = h.re[k] * 0.5f * kPoints; t.im[k] = h.im[k] * 0.5f * kPoints; }
    t.shape.inverse (t.re.data(), t.im.data(), t.points.data());
    const auto range = juce::FloatVectorOperations::findMinAndMax (t.points.data(), kPoints);
    const float peak = juce::jmax (range.getEnd(), -range.getStart());
    if (peak < 1.0e-5f) return;
    m.peak = peak;
    for (size_t i = 0; i < (size_t) kPoints; ++i) m.cycle[i] = t.points[i] / peak;
    m.cycle[(size_t) kPoints] = m.cycle[0];
    if (! keep) { steadiness = still / whole; return; }
    t.course = course;
    t.last = h;
    t.last.toLengthOne();
    cycleNote = cells[(size_t) cell].note;
    cyclePosition = position;
    turned = turn;
}

void LiveSound::findPartials (Moment& m, const Moment& before, double position, int cell, int available, bool keep) noexcept
{
    auto& t = *tools;
    constexpr int n = 1 << kPartialOrder;                           // at three periods room for more partials than a spectrum has
    const double pitch = juce::jmax (kLowest, (double) cells[(size_t) cell].hz), period = rate / pitch;
    const int periods = juce::jmin (juce::jmax (3, juce::roundToInt (kPartialSeconds * pitch)), (int) ((double) available / period));
    if (periods < 1) return;
    unroll (cell, position, periods, t.points.data(), n);
    float all = 0.0f;
    const bool window = periods > 1;
    if (window) for (size_t i = 0; i < (size_t) n; ++i) t.points[i] *= t.hannLong[i];
    for (size_t i = 0; i < (size_t) n; ++i) all += t.points[i] * t.points[i];
    if (all < 1.0e-10f * (float) n) return;
    t.partial.forward (t.points.data(), t.re.data(), t.im.data());
    // the power of a tone lies in three places under the window; with less than three periods they are its neighbours' as well
    const bool bands = periods > 2;
    const float unit = (window && ! bands ? 1.5f : 1.0f) * 2.0f / ((float) n * all);
    const float share = partialNote == cells[(size_t) cell].note ? (float) -std::expm1 (-(m.time - before.time) / 0.03) : 1.0f;
    auto power = [&t] (int bin) { return bin < n / 2 ? t.re[(size_t) bin] * t.re[(size_t) bin] + t.im[(size_t) bin] * t.im[(size_t) bin] : 0.0f; };
    const int most = juce::jmin (kPartials, (int) (0.45 * period)), half = bands ? (periods - 1) / 2 : 0;
    for (int k = 1; k <= kPartials; ++k)
    {
        float sum = 0.0f;
        if (k <= most)
        {
            const int middle = k * periods;
            for (int i = middle - half; i <= middle + half; ++i) sum += power (i);
            if (bands && (periods & 1) == 0) sum += 0.5f * (power (middle - periods / 2) + power (middle + periods / 2));      // half way to the next one
            sum *= unit;
        }
        const auto i = (size_t) (k - 1);
        m.power[i] = before.power[i] + share * (sum - before.power[i]);
    }
    if (keep) partialNote = cells[(size_t) cell].note;
}

//==============================================================================
void LiveSound::takeGrains (double dt) noexcept
{
    std::array<SoundingGrain, (size_t) SourceTap::kMaxGrains> list;
    int found = -1;
    for (int tries = 0; tries < 4 && found < 0; ++tries) found = tap.readGrains (source, list.data());
    const float rise = (float) -std::expm1 (-dt / 0.02), fall = (float) std::exp (-dt / 0.06);
    std::array<bool, (size_t) SourceTap::kMaxGrains> known {};
    std::array<bool, (size_t) kMostGrains> gone {};
    int kept = 0;
    for (int i = 0; i < numGrains; ++i)
    {
        auto g = grainList[(size_t) i];
        float goal = 0.0f;
        bool still = found < 0;
        for (int j = 0; j < found; ++j)
        {
            const auto& x = list[(size_t) j];
            if (known[(size_t) j] || x.id != g.id) continue;
            known[(size_t) j] = true;
            goal = std::sqrt (x.loudness);
            still = true;
            const float shown = g.loudness;
            g = x;
            g.loudness = shown;
            break;
        }
        g.loudness = goal > g.loudness ? g.loudness + rise * (goal - g.loudness) : juce::jmax (goal, found < 0 ? g.loudness : g.loudness * fall);
        if (g.loudness > 0.01f || still) { gone[(size_t) kept] = ! still; grainList[(size_t) kept++] = g; }
    }
    for (int j = 0; j < found; ++j)
    {
        if (known[(size_t) j]) continue;
        int to = kept;
        if (to < kMostGrains) ++kept;
        else                                            // the faintest one that is over makes room
        {
            to = -1;
            for (int i = 0; i < kMostGrains; ++i) if (gone[(size_t) i] && (to < 0 || grainList[(size_t) i].loudness < grainList[(size_t) to].loudness)) to = i;
            if (to < 0) break;
        }
        gone[(size_t) to] = false;
        grainList[(size_t) to] = list[(size_t) j];
        grainList[(size_t) to].loudness = rise * std::sqrt (list[(size_t) j].loudness);
    }
    numGrains = kept;
}

//==============================================================================
LiveSound::Between LiveSound::at (double age) const noexcept
{
    const double since = now.time - past[(size_t) newest].time;
    if (age <= 0.0) return { &now, &now, 0.0f };
    if (age < since) return { &now, &past[(size_t) newest], (float) (age / since) };
    const double x = juce::jmin ((double) (kMoments - 2), (age - since) * kSteps);
    const int k = juce::jmin (kMoments - 2, (int) x);
    return { &back (k), &back (k + 1), (float) (x - k) };
}
float LiveSound::getLoudness (double age) const noexcept { const auto m = at (age); return m.a->loudness + m.t * (m.b->loudness - m.a->loudness); }
float LiveSound::getPeak (double age) const noexcept { const auto m = at (age); return m.a->peak + m.t * (m.b->peak - m.a->peak); }
double LiveSound::getTravel (double age) const noexcept { const auto m = at (age); return m.a->travel + (double) m.t * (m.b->travel - m.a->travel); }
void LiveSound::readCycle (double age, float* out) const noexcept
{
    const auto m = at (age);
    for (size_t i = 0; i <= (size_t) kPoints; ++i) out[i] = m.a->cycle[i] + m.t * (m.b->cycle[i] - m.a->cycle[i]);
}
void LiveSound::readPartials (double age, float* out) const noexcept
{
    const auto m = at (age);
    for (size_t i = 0; i < (size_t) kPartials; ++i) out[i] = std::sqrt (juce::jmax (0.0f, m.a->power[i] + m.t * (m.b->power[i] - m.a->power[i])));
}

} // namespace stsynth
