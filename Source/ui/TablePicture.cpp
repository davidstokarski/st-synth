#include "TablePicture.h"

namespace stsynth
{
using namespace style;

namespace
{

using Kind = TablePicture::Kind;

juce::Colour ground() { return st::Theme::get().silkWell; }
constexpr float kRadius = 8.0f;                 // of the display's corners

/** Where the relief of a table stands. Frames run from the front (t = 0) to the back (t = 1), each higher, further right and narrower. */
struct Relief
{
    float x, y, w, h, across, up, amp;
    int lines, points;

    Relief (Kind k, float width, float height)
    {
        if (k == Kind::large)     { x = 34.0f; y = 6.0f;  w = width - 76.0f; h = height - 4.0f;  across = 0.22f; up = 0.55f; amp = 0.62f; lines = 26; points = 130; }
        else if (k == Kind::card) { x = 8.0f;  y = 8.0f;  w = width - 14.0f; h = height - 12.0f; across = 0.2f;  up = 0.5f;  amp = 0.6f;  lines = 16; points = 80; }
        else                      { x = 8.0f;  y = 11.0f; w = width - 16.0f; h = height - 12.0f; across = 0.2f;  up = 0.45f; amp = 0.5f;  lines = 12; points = 64; }
        across *= w;
        up *= h;
        amp *= h - up;
    }
    static float size (float t) noexcept { return 1.0f - 0.14f * t; }
    float width (float t) const noexcept { return (w - across) * size (t); }
    float left (float t) const noexcept  { return x + across * t + (w - across) * (1.0f - size (t)) * 0.5f; }
    float base (float t) const noexcept  { return y + h - amp * 1.25f - up * t; }
    float yOf (float t, float value) const noexcept { return base (t) - value * amp * size (t); }
};

/** The cycle at `position` (0..1): n + 1 points of -1..1. Each is an average of its surroundings, so that steep edges neither ring nor
    fall between two points. */
void readCycle (const Wavetable& t, float position, int n, float* out)
{
    const float at = position * (float) (t.numFrames - 1);
    const int a = juce::jlimit (0, t.numFrames - 1, (int) at), b = juce::jmin (a + 1, t.numFrames - 1);
    const float mix = at - (float) a;
    const float *p = t.cycle (a, 1), *q = t.cycle (b, 1);
    const int reach = Wavetable::kSize * 9 / (4 * n), mask = Wavetable::kSize - 1;
    const float total = 1.0f / (float) ((reach + 1) * (reach + 1));
    for (int i = 0; i <= n; ++i)
    {
        const int middle = i * Wavetable::kSize / n;
        float sum = 0.0f;
        for (int d = -reach; d <= reach; ++d) { const auto k = (size_t) ((middle + d) & mask); sum += (float) (reach + 1 - std::abs (d)) * (p[k] + mix * (q[k] - p[k])); }
        out[i] = sum * total;
    }
}

/** The lines of a relief, kept so that the frame being read knows what stands in front of it. */
struct ReliefLines
{
    std::vector<float> values;                  // [line][points + 1]
    float gain = 1.0f;                          // loud tables are drawn a little lower, so that the back stays inside
    const float* line (const Relief& r, int i) const noexcept { return values.data() + (size_t) (i * (r.points + 1)); }
    void read (const Wavetable& t, const Relief& r)
    {
        values.resize ((size_t) (r.lines * (r.points + 1)));
        for (int i = 0; i < r.lines; ++i) readCycle (t, (float) i / (float) (r.lines - 1), r.points, values.data() + (size_t) (i * (r.points + 1)));
        gain = 1.0f;
        for (int i = 0; i < r.lines; ++i)
        {
            const float back = (float) i / (float) (r.lines - 1);
            const auto range = juce::FloatVectorOperations::findMinAndMax (line (r, i), r.points + 1);
            const float most = juce::jmax (0.01f, range.getEnd(), -range.getStart()), above = (r.base (back) - 2.0f) / (r.amp * r.size (back) * juce::jmax (0.01f, range.getEnd()));
            gain = juce::jmin (gain, 0.82f / most, above);
        }
        for (float& v : values) v *= gain;
    }
};

void paintRelief (juce::Graphics& g, const Relief& r, const ReliefLines& lines, juce::Colour c)
{
    for (int i = r.lines - 1; i >= 0; --i)
    {
        const float t = (float) i / (float) (r.lines - 1), left = r.left (t), step = r.width (t) / (float) r.points;
        const float* v = lines.line (r, i);
        juce::Path line;
        line.preallocateSpace (3 * r.points + 16);
        for (int j = 0; j <= r.points; ++j) { const float x = left + step * (float) j, y = r.yOf (t, v[j]); if (j == 0) line.startNewSubPath (x, y); else line.lineTo (x, y); }
        auto area = line;                       // hides what is behind it
        area.lineTo (left + r.width (t), r.base (t) + r.amp * 1.1f);
        area.lineTo (left, r.base (t) + r.amp * 1.1f);
        area.closeSubPath();
        g.setColour (ground().withAlpha (0.62f));
        g.fillPath (area);
        g.setColour (c.withAlpha (0.62f - 0.4f * t));
        g.strokePath (line, juce::PathStrokeType (0.9f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
}

/** The frame being read, as if it stood in the relief: where lines in front rise above it, it shows through them only faintly. */
void paintReading (juce::Graphics& g, const Wavetable& table, const Relief& r, const ReliefLines& lines, float t, juce::Colour c, juce::Colour mark)
{
    std::array<float, 131> value {}, x {}, y {}, seen {}, front {};
    const int n = r.points;
    readCycle (table, t, n, value.data());
    const float left = r.left (t), width = r.width (t), base = r.base (t);
    for (int j = 0; j <= n; ++j) { const auto k = (size_t) j; x[k] = left + width * (float) j / (float) n; y[k] = r.yOf (t, value[k] * lines.gain); seen[k] = 1.0f; front[k] = 1.0e6f; }
    for (int i = 0; i < r.lines; ++i)
    {
        const float s = (float) i / (float) (r.lines - 1);
        if (s >= t) break;
        const float* v = lines.line (r, i);
        const float from = r.left (s), perPoint = (float) n / r.width (s), foot = r.base (s) + r.amp * 1.1f;
        for (int j = 0; j <= n; ++j)
        {
            const auto k = (size_t) j;
            const float at = (x[k] - from) * perPoint;
            if (at < 0.0f || at >= (float) n) continue;
            const int a = (int) at;
            const float top = r.yOf (s, v[a] + (at - (float) a) * (v[a + 1] - v[a]));
            front[k] = juce::jmin (front[k], top);
            if (y[k] < foot) seen[k] *= 1.0f - 0.62f * juce::jlimit (0.0f, 1.0f, (y[k] - top) * 0.6f);
        }
    }
    if (front[(size_t) n] > 1.0e5f) front[(size_t) n] = front[(size_t) n - 1];     // no line in front reaches the last point: without this a needle hangs there
    juce::Path area;
    // between the curve and its zero line, down to what stands in front
    for (int j = 0; j <= n; ++j) { const auto k = (size_t) j; const float top = juce::jmin (y[k], base); if (j == 0) area.startNewSubPath (x[k], top); else area.lineTo (x[k], top); }
    for (int j = n; j >= 0; --j) { const auto k = (size_t) j; const float top = juce::jmin (y[k], base); area.lineTo (x[k], juce::jlimit (top, juce::jmax (top, front[k]), juce::jmax (y[k], base))); }
    area.closeSubPath();
    g.setColour (c.withAlpha (0.28f));
    g.fillPath (area);

    // full where it is seen, in two steps where it shows through; one stroke for each is much cheaper than a gradient along the line
    const juce::PathStrokeType glow (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), pen (1.9f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    static constexpr std::array<float, 4> steps { 1.01f, 0.85f, 0.45f, 0.12f }, strengths { 1.0f, 0.6f, 0.25f, 0.0f };
    for (size_t step = 0; step < 3; ++step)
    {
        juce::Path part;
        bool open = false;
        for (int j = 0; j < n; ++j)
        {
            const auto k = (size_t) j;
            const float now = 0.5f * (seen[k] + seen[k + 1]);
            const bool here = now < steps[step] && now >= steps[step + 1];
            if (here && ! open) part.startNewSubPath (x[k], y[k]);
            if (here) part.lineTo (x[k + 1], y[k + 1]);
            open = here;
        }
        if (part.isEmpty()) continue;
        if (step == 0) { g.setColour (c.withAlpha (0.25f)); g.strokePath (part, glow); }
        g.setColour (mark.withMultipliedAlpha (strengths[step]));
        g.strokePath (part, pen);
    }
}

/** The same frame alone and large. */
void paintCycle (juce::Graphics& g, const Wavetable& table, juce::Rectangle<float> r, float t, juce::Colour c, juce::Colour mark)
{
    constexpr int n = 160;
    std::array<float, n + 1> value;
    readCycle (table, t, n, value.data());
    juce::Path line;
    line.preallocateSpace (3 * n + 16);
    for (int j = 0; j <= n; ++j)
    {
        const float x = r.getX() + r.getWidth() * (float) j / (float) n, y = -value[(size_t) j] * r.getHeight() * 0.5f;
        if (j == 0) line.startNewSubPath (x, y); else line.lineTo (x, y);
    }
    const float middle = r.getCentreY();
    auto at = [middle] (float k) { return juce::AffineTransform (1.0f, 0.0f, 0.0f, 0.0f, k, middle); };
    auto area = line;
    area.lineTo (r.getRight(), 0.0f);
    area.lineTo (r.getX(), 0.0f);
    area.closeSubPath();
    g.setColour (c.withAlpha (0.16f));
    g.fillPath (area, at (1.0f));
    for (int i = 4; i > 0; --i)
    {
        g.setColour (c.withAlpha (0.5f - 0.08f * (float) i));
        g.strokePath (line, juce::PathStrokeType (0.8f, juce::PathStrokeType::curved), at (1.0f - 0.2f * (float) i));
    }
    g.setColour (c.withAlpha (0.25f));
    g.strokePath (line, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), at (1.0f));
    g.setColour (mark);
    g.strokePath (line, juce::PathStrokeType (1.9f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), at (1.0f));
}

juce::Rectangle<float> placeOfCycle (Kind k, float w, float h)
{
    return k == Kind::large ? juce::Rectangle<float> (14.0f, 25.0f, w - 42.0f, h - 37.0f) : k == Kind::card ? juce::Rectangle<float> (10.0f, 16.0f, w - 20.0f, h - 32.0f) : juce::Rectangle<float> (8.0f, 17.0f, w - 16.0f, h - 24.0f);
}

//==============================================================================
// How the sound runs through the picture. Distances over the relief are parts of its depth.
constexpr float kAtOnce = 0.1f;                 // what is closer to the bright line goes along with it nearly at once
constexpr float kAway = 0.3f;                   // where the shape of the sound has become that of the frames
constexpr float kFadesAt = 0.069f;              // loudness (-45 dBFS) below which the relief goes back to rest
constexpr float kSwell = 0.36f, kAskew = 0.45f; // height of the swell in heights of a line, and by how much of a cycle it is later at the right
constexpr float kFlatSwell = 0.07f;             // the same of the large cycle
constexpr float kEnds = 0.08f;                  // of the width: towards both ends a line keeps to its place at rest, like a string
constexpr float kFlatHeight = 1.1f;             // of the large cycle at full loudness, in heights it has at rest; in proportion to the dB
constexpr int kEchoes = 5;                      // lines within the large cycle
constexpr float kEchoSeconds = 0.3f;            // from the bright line to the middle
constexpr double kEchoesPerTurn = 3.0;          // how many set out while the note makes a turn (LiveSound::getTravel)

float smooth (float x) noexcept { x = juce::jlimit (0.0f, 1.0f, x); return x * x * (3.0f - 2.0f * x); }
/** How long ago what is seen at a distance from the bright line was heard, in seconds. */
float ageAt (float away) noexcept { return (float) Presence::kWay * (std::sqrt (away * away + kAtOnce * kAtOnce) - kAtOnce); }

/** What was heard `age` seconds ago. Like a ring on water a sudden change grows wider the further it has run. */
struct Heard
{
    float loud, risen;                          // 0..1; how much louder it has just become there, 0..1
    Heard (const LiveSound& s, float age)
    {
        const float wide = 0.18f * age;
        auto at = [&] (float x) { return s.getLoudness ((double) juce::jmax (0.0f, age + x * wide)); };
        const float newer = 0.5f * at (-0.5f) + at (-1.0f), older = 0.5f * at (0.5f) + at (1.0f);
        loud = (at (0.0f) + newer + older) * 0.25f;
        const float before = s.getLoudness ((double) (age + wide + 0.04f)), after = s.getLoudness ((double) juce::jmax (0.0f, age - wide - 0.02f));
        risen = juce::jmax (0.0f, after - before);
    }
};
/** The first few harmonics of a cycle, about 1 high: what the lines of a relief can show of it without tearing apart. If the sound has
    little of them they are as small as they are in it, and its strongest higher one is seen in their stead: finer, lower and slower. */
struct Swell
{
    static constexpr size_t kHarmonics = 5, kHighest = 20;
    static constexpr float kLeast = 0.1f, kFine = 0.35f;        // part of the power that makes the whole swell; height of the fine one
    std::array<float, kHarmonics + 1> re {}, im {};             // the last one is the fine one
    size_t fine = 0;                                            // which harmonic that is, 0 = none
    explicit Swell (const std::array<float, (size_t) LiveSound::kPoints + 1>& cycle) noexcept
    {
        constexpr auto size = (size_t) LiveSound::kPoints;
        static constexpr std::array<float, kHarmonics> weights { 1.0f, 0.7f, 0.4f, 0.2f, 0.08f };
        static const auto turn = [] { std::array<float, size> c; for (size_t i = 0; i < size; ++i) c[i] = (float) std::cos (juce::MathConstants<double>::twoPi * (double) i / (double) size); return c; }();
        auto read = [&] (size_t harmonic, float& c, float& s) { for (size_t i = 0; i < size; ++i) { const auto a = i * harmonic; c += cycle[i] * turn[a % size]; s += cycle[i] * turn[(a + size * 3 / 4) % size]; } };
        float all = 1.0e-6f, low = 0.0f, sum = 1.0e-6f;
        for (size_t i = 0; i < size; ++i) all += 0.5f * (float) size * cycle[i] * cycle[i];
        for (size_t k = 0; k < kHarmonics; ++k)
        {
            read (k + 1, re[k], im[k]);
            low += re[k] * re[k] + im[k] * im[k];
            re[k] *= weights[k];
            im[k] *= weights[k];
            sum += re[k] * re[k] + im[k] * im[k];
        }
        const float whole = juce::jmin (1.0f, std::sqrt (low / (kLeast * all))), unit = whole / std::sqrt (sum);
        for (size_t k = 0; k < kHarmonics; ++k) { re[k] *= unit; im[k] *= unit; }
        if (whole > 0.99f) return;
        float most = 1.0e-3f * all;
        for (size_t h = kHarmonics + 1; h <= kHighest; ++h)
        {
            float c = 0.0f, s = 0.0f;
            read (h, c, s);
            if (const float power = c * c + s * s; power > most) { most = power; fine = h; re[kHarmonics] = c; im[kHarmonics] = s; }
        }
        if (fine > 0) { const float k = (1.0f - whole) * kFine / std::sqrt (most); re[kHarmonics] *= k; im[kHarmonics] *= k; }
    }
    /** Adds it to n + 1 heights: from `phase` on (in cycles), `step` further from one to the next. */
    void add (double phase, double step, float height, int n, float* out) const noexcept
    {
        for (size_t k = 0; k <= kHarmonics; ++k)
        {
            if (k == kHarmonics && fine == 0) return;
            const auto harmonic = (double) (k < kHarmonics ? k + 1 : fine), turns = k < kHarmonics ? harmonic : 2.0;     // in phase: more than a few a second would flicker
            const double from = juce::MathConstants<double>::twoPi * turns * (phase - std::floor (phase)), by = juce::MathConstants<double>::twoPi * harmonic * step;
            float c = (float) std::cos (from), s = (float) std::sin (from);
            const float dc = (float) std::cos (by), ds = (float) std::sin (by), a = height * re[k], b = height * im[k];
            for (int j = 0; j <= n; ++j)
            {
                out[j] += a * c + b * s;
                const float next = c * dc - s * ds;
                s = s * dc + c * ds;
                c = next;
            }
        }
    }
};
/** The glow of a line gives way to the frame. */
float inside (float y, float height) noexcept { return smooth (juce::jmin (y - 1.0f, height - 1.0f - y) / 9.0f); }
/** 0 at both ends of a line, 1 within: how far a point goes along with the sound. */
float loose (int j, int n) noexcept { return smooth ((float) juce::jmin (j, n - j) / (kEnds * (float) n)); }
/** The cycle of a moment at n + 1 points. What has run some way has grown softer, along the line and over time: without that the little
    that never holds still in detuned sounds would tangle the lines. */
void readSound (const LiveSound& s, float age, int n, float* out)
{
    constexpr int size = LiveSound::kPoints;
    std::array<float, (size_t) size + 1> c, d;
    s.readCycle ((double) age, c.data());
    if (const float wide = 0.02f + 0.18f * age; age > 0.0f)
    {
        for (auto [when, share] : { std::pair { juce::jmax (0.0f, age - wide), 1.0f / 3.0f }, { age + wide, 0.25f } })
        {
            s.readCycle ((double) when, d.data());
            for (size_t i = 0; i < c.size(); ++i) c[i] += share * (d[i] - c[i]);
        }
    }
    const float soft = 0.12f + 0.13f * juce::jmin (1.0f, age * 8.0f);               // of each neighbour, twice
    for (int pass = 0; pass < 2; ++pass)
    {
        d = c;
        for (size_t i = 0; i < (size_t) size; ++i) c[i] = d[i] + soft * (d[(i + size - 1) % size] + d[i + 1] - 2.0f * d[i]);
        c[size] = c[0];
    }
    for (int i = 0; i <= n; ++i)
    {
        const float at = (float) i * (float) size / (float) n;
        const auto a = (size_t) juce::jmin (size - 1, (int) at);
        out[i] = c[a] + (at - (float) a) * (c[a + 1] - c[a]);
    }
}

}

//==============================================================================
/** Lines whose points are evenly spaced in x, and areas under them, straight into the pixels of an image: as paths the lines of a relief take
    several times as long as a frame may. Every pixel is as strong as its distance from the line makes it. */
class TablePicture::Canvas
{
public:
    /** The empty display, in the pixels it has in `g`. */
    void begin (juce::Graphics& g, float width, float height)
    {
        const float now = g.getInternalContext().getPhysicalPixelScaleFactor();
        const int across = juce::jmax (1, juce::roundToInt (width * now)), down = juce::jmax (1, juce::roundToInt (height * now));
        if (across != w || down != h || std::abs (now - scale) > 0.001f)
        {
            w = across;
            h = down;
            scale = now;
            // plain memory on every system, because its pixels are written directly
            image = juce::Image (juce::Image::ARGB, w, h, true, juce::SoftwareImageType());
            {
                juce::Graphics p (image);
                p.addTransform (juce::AffineTransform::scale (scale));
                well (p, { 0.0f, 0.0f, width, height }, kRadius);
            }
            empty.resize ((size_t) (w * h));
            const juce::Image::BitmapData from (image, juce::Image::BitmapData::readOnly);
            for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) std::memcpy (&empty[(size_t) (x * h + y)], from.getPixelPointer (x, y), sizeof (juce::uint32));
            nearest.resize ((size_t) h);
        }
        field = empty;
        deepest.assign ((size_t) w, 0);
    }
    void end (juce::Graphics& g, float opacity)
    {
        {
            const juce::Image::BitmapData to (image, juce::Image::BitmapData::writeOnly);
            constexpr int block = 16;
            for (int y0 = 0; y0 < h; y0 += block)
                for (int x0 = 0; x0 < w; x0 += block)
                    for (int y = y0; y < juce::jmin (h, y0 + block); ++y)
                    {
                        auto* row = reinterpret_cast<juce::uint32*> (to.getLinePointer (y));
                        const auto* from = field.data() + y;
                        for (int x = x0; x < juce::jmin (w, x0 + block); ++x) row[x] = from[x * h];
                    }
        }
        const juce::Graphics::ScopedSaveState saved (g);
        g.setImageResamplingQuality (juce::Graphics::lowResamplingQuality);         // pixel for pixel
        g.setOpacity (opacity);
        g.drawImageTransformed (image, juce::AffineTransform::scale (1.0f / scale));
    }

    /** n + 1 heights, the first at `left`. `strength`, if any: 0..1 at every point. `soft`: over how much of the width it fades out. */
    void line (float left, float step, const float* y, int n, float width, juce::Colour c, float alpha, const float* strength = nullptr, float soft = 0.0f)
    {
        const float edge = juce::jmax (1.0f, soft * scale), fall = 1.0f / edge, half = 0.5f * width * scale, reach = half + 0.5f * edge, most = juce::jmin (1.0f, 2.0f * half), x0 = left * scale, dx = step * scale;
        const Ink ink (c);
        points.resize ((size_t) n + 1);
        for (int i = 0; i <= n; ++i) points[(size_t) i] = y[i] * scale;
        pieces.resize ((size_t) n + 2);                     // one more at each end
        for (int i = 0; i < n; ++i)
        {
            const float slope = (points[(size_t) i + 1] - points[(size_t) i]) / dx;
            pieces[(size_t) i + 1] = { slope, 1.0f / std::sqrt (1.0f + slope * slope) };
        }
        pieces.front() = pieces.back() = { 1.0e6f, 0.0f };
        const int from = juce::jmax (0, (int) std::floor (x0 - reach)), to = juce::jmin (w, (int) std::ceil (x0 + (float) n * dx + reach));
        for (int px = from; px < to; ++px)
        {
            const float cx = (float) px + 0.5f;
            float a = alpha * 256.0f;
            if (strength != nullptr)
            {
                const float at = juce::jlimit (0.0f, (float) n - 0.001f, (cx - x0) / dx);
                const int i = (int) at;
                a *= strength[i] + (at - (float) i) * (strength[i + 1] - strength[i]);
                if (a < 1.0f) continue;
            }
            auto* column = field.data() + px * h;
            const int first = juce::jlimit (0, n - 1, (int) ((cx - reach - x0) / dx)), last = juce::jlimit (0, n - 1, (int) ((cx + reach - x0) / dx));
            if (last <= first + 1 && cx > x0 + reach && cx < x0 + (float) n * dx - reach && std::abs (pieces[(size_t) first + 1].slope - pieces[(size_t) last + 1].slope) < 0.12f)
            {
                // as good as straight: nearly all of a relief
                const auto& piece = pieces[(size_t) first + 1];
                const float middle = points[(size_t) last] + ((cx - x0) - (float) last * dx) * piece.slope - 0.5f, tall = reach / piece.level;
                const int r0 = juce::jmax (0, (int) std::ceil (middle - tall)), r1 = juce::jmin (h - 1, (int) std::floor (middle + tall));
                for (int r = r0; r <= r1; ++r) column[r] = ink.over (column[r], (juce::uint32) (juce::jmin (most, juce::jmax (0.0f, reach - std::abs ((float) r - middle) * piece.level) * fall) * a + 0.5f));
                deepest[(size_t) px] = juce::jmax (deepest[(size_t) px], r1 + 1);
                continue;
            }
            int lo = h, hi = 0;
            for (int pass = 0; pass < 2; ++pass)
            {
                for (int k = first; k <= last; ++k)
                {
                    // the part of this piece that this column of pixels can see
                    const float ax = x0 + (float) k * dx, ay = points[(size_t) k], dy = points[(size_t) k + 1] - ay;
                    const float u = ay + dy * juce::jlimit (0.0f, 1.0f, (cx - reach - ax) / dx), v = ay + dy * juce::jlimit (0.0f, 1.0f, (cx + reach - ax) / dx);
                    const int r0 = juce::jlimit (0, h, (int) std::floor (juce::jmin (u, v) - reach)), r1 = juce::jlimit (0, h, (int) std::ceil (juce::jmax (u, v) + reach));
                    if (pass == 0) { lo = juce::jmin (lo, r0); hi = juce::jmax (hi, r1); continue; }
                    const float ex = cx - ax, per = 1.0f / (dx * dx + dy * dy), along = ex * dx * per, top = 0.5f - ay;
                    float* d = nearest.data();
                    for (int r = r0; r < r1; ++r)
                    {
                        const float ey = (float) r + top;
                        float t = along + ey * (dy * per);
                        t = t < 0.0f ? 0.0f : t;
                        t = t > 1.0f ? 1.0f : t;
                        const float qx = ex - t * dx, qy = ey - t * dy, q = qx * qx + qy * qy;
                        d[r] = q < d[r] ? q : d[r];
                    }
                }
                if (pass == 0) { if (lo >= hi) break; std::fill (nearest.begin() + lo, nearest.begin() + hi, 1.0e9f); }
            }
            deepest[(size_t) px] = juce::jmax (deepest[(size_t) px], hi);
            for (int r = lo; r < hi; ++r)
            {
                const float cover = juce::jmin (most, (reach - std::sqrt (nearest[(size_t) r])) * fall);
                if (cover > 0.0f) column[r] = ink.over (column[r], (juce::uint32) (cover * a + 0.5f));
            }
        }
    }
    /** What has been drawn so far disappears by `alpha` behind the area under a line, down to `foot`. */
    void hide (float left, float step, const float* top, float foot, int n, juce::Colour ground, float alpha)
    {
        fill (left, step, n, ground, alpha, nullptr, true, [&] (int i, float t) { return std::pair { top[i] + t * (top[i + 1] - top[i]), foot }; });
    }
    /** Between two rows of heights at the same places; where the second lies above the first, nothing. */
    void area (float left, float step, const float* top, const float* bottom, int n, juce::Colour c, float alpha, const float* strength = nullptr)
    {
        fill (left, step, n, c, alpha, strength, false, [&] (int i, float t) { return std::pair { top[i] + t * (top[i + 1] - top[i]), bottom[i] + t * (bottom[i + 1] - bottom[i]) }; });
    }

private:
    juce::Image image;
    std::vector<juce::uint32> field, empty;     // pixels, column after column: nearly all the work goes up and down
    std::vector<int> deepest;                   // of each column: the row below which nothing has been drawn
    std::vector<float> points, nearest;         // of the line being drawn; of one column of pixels: the square of the distance to it
    struct Piece { float slope, level; };       // level: cosine of the slope
    std::vector<Piece> pieces;
    float scale = 0.0f;
    int w = 0, h = 0;

    template <typename Span>
    void fill (float left, float step, int n, juce::Colour c, float alpha, const float* strength, bool onlyDrawn, Span&& span)
    {
        const float x0 = left * scale, dx = step * scale;
        const Ink ink (c);
        const int from = juce::jmax (0, (int) std::ceil (x0 - 0.5f)), to = juce::jmin (w, (int) std::ceil (x0 + (float) n * dx - 0.5f));
        for (int px = from; px < to; ++px)
        {
            const float place = juce::jlimit (0.0f, (float) n - 0.001f, ((float) px + 0.5f - x0) / dx);
            const int i = (int) place;
            const float t = place - (float) i, strongest = alpha * 256.0f * (strength != nullptr ? strength[i] + t * (strength[i + 1] - strength[i]) : 1.0f);
            const auto [upper, lower] = span (i, t);
            auto& deep = deepest[(size_t) px];
            const float a = upper * scale, b = onlyDrawn ? juce::jmin (lower * scale, (float) deep) : lower * scale;
            if (b - a < 0.01f || strongest < 1.0f) continue;
            auto* column = field.data() + px * h;
            auto edge = [&] (int r) { if (r >= 0 && r < h) column[r] = ink.over (column[r], (juce::uint32) (strongest * (juce::jmin (b, (float) r + 1.0f) - juce::jmax (a, (float) r)) + 0.5f)); };
            const int first = (int) std::floor (a), last = (int) std::floor (b), end = juce::jmin (h, last);
            edge (first);
            if (last > first) edge (last);
            const auto whole = (juce::uint32) (strongest + 0.5f);
            for (int r = juce::jmax (0, first + 1); r < end; ++r) column[r] = ink.over (column[r], whole);
            deep = juce::jmax (deep, juce::jmin (h, last + 1));
        }
    }
    /** Two channels at a time, whatever their order. */
    struct Ink
    {
        juce::uint32 even, odd;
        explicit Ink (juce::Colour c)
        {
            const auto p = c.withAlpha (1.0f).getPixelARGB();
            juce::uint32 all;
            std::memcpy (&all, &p, sizeof (all));
            even = all & 0xff00ffu;
            odd = (all >> 8) & 0xff00ffu;
        }
        juce::uint32 over (juce::uint32 d, juce::uint32 a) const noexcept       // a: 0..256
        {
            const auto rest = 256u - a;
            return (((((d & 0xff00ffu) * rest + even * a + 0x800080u) >> 8) & 0xff00ffu)) | ((((d >> 8) & 0xff00ffu) * rest + odd * a + 0x800080u) & 0xff00ff00u);
        }
    };
};

//==============================================================================
/** One line of the relief as it is now, or the bright one: heights in y. */
struct Strand { float left, step, base, foot, light, moved; std::array<float, 131> y; };        // the most points a relief has, and the one that closes it
struct TablePicture::Lines : ReliefLines { std::vector<Strand> now; };

TablePicture::TablePicture (Kind k) : kind (k), lines (std::make_unique<Lines>()), canvas (std::make_unique<Canvas>()) {}
TablePicture::~TablePicture() = default;
void TablePicture::forget() noexcept { lines->values.clear(); }

void TablePicture::paintStill (juce::Graphics& g, const Wavetable& table, bool flat, float w, float h, juce::Colour c)
{
    if (flat) return;
    const Relief r (kind, w, h);
    if (lines->values.empty()) lines->read (table, r);
    paintRelief (g, r, *lines, c);
}
void TablePicture::paint (juce::Graphics& g, const Wavetable& table, const LiveSound& sound, bool flat, float w, float h, float position, Colours c)
{
    const Relief r (kind, w, h);
    if (! flat && lines->values.empty()) lines->read (table, r);
    const float now = presence.get();
    if (flat && now <= 0.0f) paintCycle (g, table, placeOfCycle (kind, w, h), position, c.source, c.mark);
    if (! flat && now < 1.0f) paintReading (g, table, r, *lines, position, c.source, c.mark);
    if (now <= 0.0f) return;
    canvas->begin (g, w, h);
    if (flat) drawCycles (table, sound, w, h, position, c);
    else drawRelief (table, sound, w, h, position, c);
    canvas->end (g, flat ? 1.0f : now);             // the large cycle finds its own way back
}

void TablePicture::drawRelief (const Wavetable& table, const LiveSound& sound, float w, float h, float position, Colours c)
{
    const Relief r (kind, w, h);
    const int n = r.points;
    const auto row = (size_t) n + 1;
    using Row = std::array<float, 131>;
    const float grows = juce::jlimit (0.5f, 1.0f, 1.3f / lines->gain - 1.0f);
    Row bound;
    for (size_t j = 0; j < row; ++j) bound[j] = loose ((int) j, n);
    const auto text = kind == Kind::large ? juce::Rectangle<float> (0.0f, 0.0f, 92.0f, 23.0f) : kind == Kind::strip ? juce::Rectangle<float> (0.0f, 0.0f, w, 15.0f) : juce::Rectangle<float>();

    /** How far a line whose zero is at `level` has to move so that it stays inside the frame and off the text: the ground gives way under
        what is too tall. Where the still line already stands out it may stay. */
    auto room = [&] (const Strand& s, const float* still, float size, float ground, float level, float aside)
    {
        struct Reach { float all = -10.0f, corner = -10.0f, low = 10.0f; } was, is;
        for (size_t j = 0; j < row; ++j)
        {
            const bool under = s.left + s.step * (float) j < text.getRight();
            for (auto [v, to] : { std::pair { still[j], &was }, { s.y[j], &is } })
            {
                to->all = juce::jmax (to->all, v);
                to->low = juce::jmin (to->low, v);
                if (under) to->corner = juce::jmax (to->corner, v);
            }
        }
        auto lack = [] (float over) { constexpr float soft = 3.0f; return soft * std::log1p (std::exp (juce::jlimit (-20.0f, 20.0f, over / soft))); };
        auto below = [&] (float roof, float up, float upStill)
        {
            const float top = level - up * size, topStill = ground - upStill * size, least = juce::jmin (roof, topStill + aside);
            return juce::jmax (lack (roof - top) - lack (roof - topStill), least - top);
        };
        const float roof = 2.5f + aside;
        const float down = juce::jmax (0.0f, below (roof, is.all, was.all), below (text.getBottom(), is.corner, was.corner));
        const float floor = h - 4.0f, bottom = level + down - is.low * size, bottomStill = ground - was.low * size;
        return down - juce::jmax (0.0f, lack (bottom - floor) - lack (bottomStill - floor), bottom - juce::jmax (floor, bottomStill));
    };
    auto shape = [&] (float t, const float* still, Strand& s, bool reading)
    {
        const float away = std::abs (t - position), age = ageAt (away), size = r.amp * Relief::size (t), further = 1.0f - 0.3f * away;
        const Heard x (sound, age);
        const float tall = Presence::heightOf (x.loud), near = smooth (x.loud / kFadesAt) * (1.0f - smooth (away / kAway));
        Row v;
        if (near > 0.0f) readSound (sound, age, n, v.data());
        // the table never falls below its resting height, the sound itself does: that is how one sees that it is quiet
        const float own = (1.0f - near) * (1.0f + grows * tall * further), heard = near * lines->gain * (0.95f + 0.95f * grows) * tall * further;
        for (size_t j = 0; j < row; ++j) s.y[j] = still[j] * own + (near > 0.0f ? v[j] * heard : 0.0f);
        // the bright line stays where it is read, the others rise where it has just become louder, and with the swell
        const float free = reading ? 0.0f : away / (away + 0.06f);
        float swell = 0.0f;
        if (free * x.loud > 0.001f)
        {
            std::array<float, (size_t) LiveSound::kPoints + 1> cycle;
            sound.readCycle ((double) age, cycle.data());
            const Swell wave (cycle);
            const double phase = sound.getTravel ((double) age);
            wave.add (phase, (double) -kAskew / n, free * kSwell * tall, n, s.y.data());
            wave.add (phase - 0.5 * (double) kAskew, 0.0, tall, 0, &swell);
        }
        const float level = r.base (t) - size * free * 0.16f * x.risen;
        s.step = r.width (t) / (float) n;
        s.left = r.left (t);
        s.base = level + room (s, still, size, r.base (t), level, 2.5f * near);         // the bright line is the thickest: it and those around it stay further away
        s.moved = s.base - r.base (t);
        s.foot = s.base + r.amp * 1.1f * (1.0f + 0.3f * tall);
        for (size_t j = 0; j < row; ++j) s.y[j] = r.base (t) - still[j] * size + bound[j] * (s.moved - (s.y[j] - still[j]) * size);
        s.light = juce::jlimit (0.0f, 1.0f, (0.9f * tall + 0.3f * swell) * (1.0f - 0.4f * away) + 0.8f * x.risen);
    };

    auto& all = lines->now;
    all.resize ((size_t) r.lines);
    for (int i = r.lines - 1; i >= 0; --i)
    {
        const float t = (float) i / (float) (r.lines - 1), alpha = 0.62f - 0.4f * t;
        auto& s = all[(size_t) i];
        shape (t, lines->line (r, i), s, false);
        canvas->hide (s.left, s.step, s.y.data(), s.foot, n, ground(), 0.62f);
        canvas->line (s.left, s.step, s.y.data(), n, 0.9f + 0.25f * s.light, c.source.interpolatedWith (juce::Colours::white, 0.4f * s.light), alpha + (1.0f - alpha) * 0.65f * s.light);
    }

    // the one that is read, as paintReading() has it
    Strand s;
    Row value {}, seen {}, front {}, top {}, bottom {};
    readCycle (table, position, n, value.data());
    for (size_t j = 0; j < row; ++j) value[j] *= lines->gain;
    shape (position, value.data(), s, true);
    const float here = smooth (sound.getLoudness() / kFadesAt);
    seen.fill (1.0f);
    front.fill (1.0e6f);
    for (int i = 0; i < r.lines; ++i)
    {
        if ((float) i / (float) (r.lines - 1) >= position) break;
        const auto& f = all[(size_t) i];
        for (size_t j = 0; j < row; ++j)
        {
            const float at = (s.left + s.step * (float) j - f.left) / f.step;
            if (at < 0.0f || at >= (float) n) continue;
            const auto a = (size_t) at;
            const float edge = f.y[a] + (at - (float) a) * (f.y[a + 1] - f.y[a]);
            front[j] = juce::jmin (front[j], edge);
            if (s.y[j] < f.foot) seen[j] *= 1.0f - 0.62f * juce::jlimit (0.0f, 1.0f, (s.y[j] - edge - here) * 0.6f);
        }
    }
    if (front[row - 1] > 1.0e5f) front[row - 1] = front[row - 2];                  // as in paintReading()
    for (size_t j = 0; j < row; ++j)
    {
        const float zero = r.base (position) + bound[j] * s.moved;
        top[j] = juce::jmin (s.y[j], zero);
        bottom[j] = juce::jlimit (top[j], juce::jmax (top[j], front[j]), juce::jmax (s.y[j], zero));
    }
    Row strength, glow;
    canvas->area (s.left, s.step, top.data(), bottom.data(), n, c.source, 0.28f + 0.2f * s.light);
    for (size_t j = 0; j < row; ++j)
    {
        strength[j] = juce::jmax (0.7f * here, juce::jlimit (0.0f, 1.0f, juce::jmap (seen[j], 0.12f, 0.88f, 0.1f, 1.0f)));
        glow[j] = juce::jmax (0.5f * here, smooth ((seen[j] - 0.6f) * 4.0f)) * inside (s.y[j], h);
    }
    const float wide = kind == Kind::large ? 1.0f : 0.5f;
    canvas->line (s.left, s.step, s.y.data(), n, 5.0f + 3.0f * wide * s.light, c.source, 0.25f + 0.55f * s.light, glow.data(), 9.0f * wide * s.light);
    canvas->line (s.left, s.step, s.y.data(), n, 1.9f + 0.3f * s.light, c.mark, 1.0f, strength.data());
}

void TablePicture::drawCycles (const Wavetable& table, const LiveSound& sound, float w, float h, float position, Colours c)
{
    constexpr int n = 160;
    const auto r = placeOfCycle (kind, w, h);
    const float step = r.getWidth() / (float) n, middle = r.getCentreY(), tall = r.getHeight() * 0.5f;
    // there is one line all the time: when the sound is over it goes from where it was heard last to where it rests
    const float lives = smooth (presence.get());
    std::array<float, n + 1> still, v, y;
    readCycle (table, position, n, still.data());
    auto put = [&] (float age, float size)
    {
        const float loud = sound.getLoudness ((double) age);
        readSound (sound, age, n, v.data());
        for (float& x : v) x *= kFlatHeight * std::sqrt (loud);
        if (loud > 0.0f)
        {
            std::array<float, n + 1> swell {};
            std::array<float, (size_t) LiveSound::kPoints + 1> cycle;
            sound.readCycle ((double) age, cycle.data());
            Swell (cycle).add (sound.getTravel ((double) age), (double) -kAskew / n, kFlatSwell * Presence::heightOf (loud), n, swell.data());
            for (size_t j = 0; j < v.size(); ++j) v[j] += loose ((int) j, n) * swell[j];
        }
        for (size_t j = 0; j < y.size(); ++j) y[j] = middle - tall * size * (still[j] + lives * (v[j] - still[j]));
    };
    const double sent = kEchoesPerTurn * sound.getTravel();
    const float flow = (float) (sent - std::floor (sent)), light = lives * Presence::heightOf (sound.getLoudness());
    put (0.0f, 1.0f);
    const auto line = y;
    std::array<float, n + 1> high, low;
    for (size_t j = 0; j < y.size(); ++j) { high[j] = juce::jmin (y[j], middle); low[j] = juce::jmax (y[j], middle); }
    canvas->area (r.getX(), step, high.data(), low.data(), n, c.source, 0.16f + 0.2f * light);
    // the lines within: at rest they stand still (paintCycle), with the sound they are on their way
    for (int i = 4; lives < 1.0f && i > 0; --i)
    {
        for (size_t j = 0; j < y.size(); ++j) y[j] = middle + (line[j] - middle) * (1.0f - 0.2f * (float) i);
        canvas->line (r.getX(), step, y.data(), n, 0.8f, c.source, (0.5f - 0.08f * (float) i) * (1.0f - lives));
    }
    const auto ink = c.source.interpolatedWith (juce::Colours::white, 0.3f * light);
    for (int i = kEchoes - 1; i >= 0; --i)
    {
        const float q = ((float) i + flow) / (float) kEchoes, age = q * kEchoSeconds, was = Presence::heightOf (sound.getLoudness ((double) age));
        const float alpha = lives * (0.65f - 0.45f * q + 0.35f * was) * juce::jmin (1.0f, q * (float) kEchoes, (1.0f - q) * (float) kEchoes) * smooth (4.0f * was);
        if (alpha < 0.01f) continue;
        put (age, 1.0f - q);
        canvas->line (r.getX(), step, y.data(), n, 0.8f + 0.7f * was, ink, juce::jmin (1.0f, alpha));
    }
    const float wide = kind == Kind::large ? 1.0f : 0.5f;
    std::array<float, n + 1> glow;
    for (size_t j = 0; j < glow.size(); ++j) glow[j] = inside (line[j], h);
    canvas->line (r.getX(), step, line.data(), n, 5.0f + 3.0f * wide * light, c.source, 0.25f + 0.5f * light, glow.data(), 9.0f * wide * light);
    canvas->line (r.getX(), step, line.data(), n, 1.9f + 0.3f * light, c.mark, 1.0f);
}

} // namespace stsynth
