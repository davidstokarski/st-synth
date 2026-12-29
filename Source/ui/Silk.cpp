#include "Silk.h"
#include "Presence.h"
#include "../PluginProcessor.h"

namespace stsynth
{

namespace
{
constexpr float kTau = juce::MathConstants<float>::twoPi, kPeriod = 16.0f;                      // seconds of a wave, at the loudness of a chord
constexpr float kTop = 44.0f;                                                                   // of the view, in the window
const juce::Rectangle<float> kSheet { 6.0f, 4.0f, 1268.0f, 612.0f };
constexpr float kRound = 14.0f;

float smooth (float a, float b, float x) noexcept { x = juce::jlimit (0.0f, 1.0f, (x - a) / (b - a)); return x * x * (3.0f - 2.0f * x); }
float mix (float a, float b, float t) noexcept { return a + (b - a) * t; }

/** Less than a step of a colour, so that the wide soft glows show no bands. */
constexpr int kNoise = 64;
const std::array<float, (size_t) (kNoise * kNoise)>& noise()
{
    static const auto table = []
    {
        std::array<float, (size_t) (kNoise * kNoise)> n;
        juce::Random r (7);
        for (auto& v : n) v = r.nextFloat();
        return n;
    }();
    return table;
}

/** A row of pixels between two rows of colours. Plain loops over plain arrays: the compiler makes several pixels at a time of them. */
void mixRow (juce::uint32* __restrict out, const float* __restrict upper, const float* __restrict lower, float down, const float* __restrict grain, size_t n)
{
    const float *__restrict g0 = upper + n, *__restrict b0 = upper + 2 * n, *__restrict g1 = lower + n, *__restrict b1 = lower + 2 * n;
    for (size_t x = 0; x < n; ++x)
    {
        const auto red = (juce::uint32) (int) (upper[x] + (lower[x] - upper[x]) * down + grain[x]), green = (juce::uint32) (int) (g0[x] + (g1[x] - g0[x]) * down + grain[x]),
                   blue = (juce::uint32) (int) (b0[x] + (b1[x] - b0[x]) * down + grain[x]);
        out[x] = 0xff000000u | (red << 16) | (green << 8) | blue;
    }
}

/** A piece of a thin line over what is there, in pixels. Pieces that follow each other share no pixel. */
void thread (const juce::Image::BitmapData& out, juce::Point<float> a, juce::Point<float> b, float half, juce::Colour colour, float alpha)
{
    const bool flat = std::abs (b.x - a.x) >= std::abs (b.y - a.y);                 // along the longer axis
    if (! flat) { std::swap (a.x, a.y); std::swap (b.x, b.y); }
    if (b.x < a.x) std::swap (a, b);
    const int length = flat ? out.width : out.height, across = flat ? out.height : out.width;
    const float slope = b.x - a.x > 1.0e-4f ? (b.y - a.y) / (b.x - a.x) : 0.0f, thick = half * std::sqrt (1.0f + slope * slope);
    const int first = juce::jmax (0, (int) std::ceil (a.x - 0.5f)), last = juce::jmin (length, (int) std::ceil (b.x - 0.5f));
    const float r = (float) colour.getRed(), gr = (float) colour.getGreen(), bl = (float) colour.getBlue();
    for (int i = first; i < last; ++i)
    {
        const float lo = a.y + slope * ((float) i + 0.5f - a.x) - thick, hi = lo + 2.0f * thick;
        for (int j = juce::jmax (0, (int) std::floor (lo)); j < across && (float) j < hi; ++j)
        {
            const float o = alpha * (juce::jmin ((float) j + 1.0f, hi) - juce::jmax ((float) j, lo));
            auto& p = *reinterpret_cast<juce::PixelARGB*> (out.getPixelPointer (flat ? i : j, flat ? j : i));
            auto over = [o] (juce::uint8 was, float ink) { return (juce::uint8) ((float) was + (ink - (float) was) * o + 0.5f); };
            p = juce::PixelARGB (255, over (p.getRed(), r), over (p.getGreen(), gr), over (p.getBlue(), bl));
        }
    }
}
}

//==============================================================================
Silk::Silk (StSynthProcessor& p, Page which, const juce::Component& v) : proc (p), page (which), view (v)
{
    using namespace style;
    const auto orange = source (0), purple = source (1), blue = source (2), green = source (3);
    auto down = [this] (float x, float from, float to, float strength = 0.15f) { lines.push_back ({ x, from - kTop, x, to - kTop, strength }); };
    auto across = [this] (float y, float from, float to, float strength = 0.13f) { lines.push_back ({ from, y - kTop, to, y - kTop, strength }); };
    auto glow = [this] (float x, float y, juce::Colour c, float reachX, float reachY, float strength) { glows.push_back ({ x, y - kTop, reachX, reachY, strength, c }); };

    if (page == Page::home)
    {
        for (float x : { 135.0f, 513.0f, 891.0f }) down (x, 60.0f, 300.0f);
        for (float x : { 261.0f, 513.0f }) down (x, 372.0f, 540.0f);
        down (849.0f, 356.0f, 540.0f);
        for (float x : { 513.0f, 1017.0f }) down (x, 566.0f, 650.0f);
        across (551.0f, 16.0f, 1264.0f);
        across (173.0f, 18.0f, 128.0f);
        for (int i = 0; i < 3; ++i) glow (325.0f + 378.0f * (float) i, 190.0f, source (i), 300.0f, 250.0f, 0.06f);
        glow (72.0f, 250.0f, green, 170.0f, 170.0f, 0.05f);
        glow (681.0f, 450.0f, envelope(), 260.0f, 120.0f, 0.022f);
        glow (1060.0f, 450.0f, lfo (0), 320.0f, 130.0f, 0.022f);

        for (int s = 0; s <= kSub; ++s)
            for (int f = 0; f < 2; ++f)
            {
                const auto n = (float) s;
                const bool small = s >= 3;                                          // D and Sub hang at the left edge and run to the right
                const Point outline = small ? Point (22.0f, 218.0f) : Point (486.0f + 382.0f * n, 175.0f), faded = small ? Point (124.0f, 218.0f) : Point (150.0f + 384.0f * n, 175.0f);
                veils.push_back ({ s, f, s == kSub ? ivory() : source (s), outline, faded, { 37.5f + 38.6f * n + 252.0f * (float) f, 458.0f - kTop },
                                   std::fmod (0.31f * n + 0.16f * (float) f, 1.0f), 1.1f + 0.25f * (float) ((s + 2 * f) % 3), s == 3 ? 0.8f : s == kSub ? 0.6f : 1.0f });
            }
        area = { 10, 256 - (int) kTop, 1260, 142 };
    }
    else if (page == Page::blend)
    {
        for (int i = 1; i < 4; ++i) across (47.0f + 151.5f * (float) i, 952.0f, 1264.0f);
        down (945.0f, 556.0f, 650.0f);
        glow (480.0f, 610.0f, ivory(), 480.0f, 80.0f, 0.02f);
        for (int i = 0; i < kNumSources; ++i)
        {
            const float y = 128.0f + 151.5f * (float) i;
            glow (1110.0f, y, source (i), 230.0f, 90.0f, 0.05f);
            veils.push_back ({ i, 0, source (i), { 884.0f, y - kTop - 55.0f }, { 884.0f, y - kTop + 77.0f }, { 1268.0f, y - kTop }, 0.13f + 0.27f * (float) i, 0.9f + 0.13f * (float) i, 1.0f });
        }
        area = { 884, 10, 384, 598 };                          // clear of the round corners
    }
    else
    {
        for (float x : { 166.0f, 1114.0f }) down (x, 64.0f, 536.0f);
        across (270.5f, 16.0f, 156.0f);
        across (270.5f, 1124.0f, 1264.0f);
        across (554.0f, 16.0f, 1264.0f);
        glow (90.0f, 330.0f, orange, 190.0f, 330.0f, 0.035f);
        glow (1190.0f, 330.0f, purple.interpolatedWith (blue, 0.2f), 190.0f, 330.0f, 0.035f);
    }
}

Silk::Pixels Silk::pixelsFor (juce::Graphics& g, juce::Rectangle<float> r) const
{
    Pixels p;
    p.scale = g.getInternalContext().getPhysicalPixelScaleFactor();
    const auto* top = view.getTopLevelComponent();
    const auto corner = top->getLocalPoint (&view, Point());
    const float perUnit = top->getLocalPoint (&view, Point (100.0f, 0.0f)).getDistanceFrom (corner) / 100.0f;
    auto within = [&p, perUnit] (float v) { v *= p.scale / perUnit; v -= std::floor (v); return v > 0.99f || v < 0.01f ? 0.0f : v; };
    if (perUnit > 0.0f) p.phase = { within (corner.x), within (corner.y) };
    p.area = (r * p.scale + p.phase).getSmallestIntegerContainer();
    return p;
}
void Silk::Pixels::draw (juce::Graphics& g, const juce::Image& picture) const
{
    const juce::Graphics::ScopedSaveState state (g);
    g.setImageResamplingQuality (juce::Graphics::lowResamplingQuality);
    g.setOpacity (1.0f);
    g.drawImageTransformed (picture, juce::AffineTransform::translation ((float) area.getX() - phase.x + st::paint::pastThePixel, (float) area.getY() - phase.y + st::paint::pastThePixel).scaled (1.0f / scale));
}

void Silk::spread (const std::vector<float>& grid, int columns, int rows, float cell, Point corner, const Pixels& p, const juce::Image::BitmapData& out)
{
    const auto width = (size_t) out.width;
    // where a pixel lies between two cells
    std::vector<int> left (width);
    std::vector<float> part (width), grain (width);
    for (size_t x = 0; x < width; ++x)
    {
        const float at = (((float) (p.area.getX() + (int) x) + 0.5f - p.phase.x) / p.scale - corner.x) / cell - 0.5f;
        const int i = juce::jlimit (0, columns - 2, (int) std::floor (at));
        left[x] = 3 * i;
        part[x] = juce::jlimit (0.0f, 1.0f, at - (float) i);
    }
    // a row of cells over the whole width: red, then green, then blue. Two of them lie around a row of pixels.
    std::array<std::vector<float>, 2> wide { std::vector<float> (3 * width), std::vector<float> (3 * width) };
    std::array<int, 2> known { -1, -1 };
    auto widened = [&] (int j) -> const float*
    {
        auto& row = wide[(size_t) (j & 1)];
        if (std::exchange (known[(size_t) (j & 1)], j) != j)
        {
            const auto* c = grid.data() + (size_t) j * (size_t) columns * 3;
            for (size_t k = 0; k < 3; ++k)
                for (size_t x = 0; x < width; ++x) { const float a = c[left[x] + (int) k]; row[k * width + x] = a + (c[left[x] + (int) k + 3] - a) * part[x]; }
        }
        return row.data();
    };
    for (int y = 0; y < out.height; ++y)
    {
        const float at = (((float) (p.area.getY() + y) + 0.5f - p.phase.y) / p.scale - corner.y) / cell - 0.5f;
        const int j = juce::jlimit (0, rows - 2, (int) std::floor (at));
        const float down = juce::jlimit (0.0f, 1.0f, at - (float) j);
        const auto* less = noise().data() + ((p.area.getY() + y) & (kNoise - 1)) * kNoise;       // the same in every picture of the window
        for (size_t x = 0, from = (size_t) (p.area.getX() & (kNoise - 1)); x < width; from = 0)
        {
            const auto n = juce::jmin (width - x, (size_t) kNoise - from);
            std::copy_n (less + from, n, grain.data() + x);
            x += n;
        }
        mixRow (reinterpret_cast<juce::uint32*> (out.getLinePointer (y)), widened (j), widened (j + 1), down, grain.data(), width);
    }
}

std::array<float, 3> Silk::groundAt (float x, float y) const noexcept
{
    const float v = juce::jlimit (0.0f, 1.0f, (y - kSheet.getY()) / kSheet.getHeight());
    std::array<float, 3> c { mix (38.0f, 25.0f, v), mix (36.0f, 24.0f, v), mix (43.0f, 29.0f, v) };
    for (auto& g : glows)
    {
        const float dx = (x - g.x) / g.reachX, dy = (y - g.y) / g.reachY, left = 1.0f - dx * dx - dy * dy;
        if (left <= 0.0f) continue;
        const float o = g.strength * left * left;
        c[0] = mix (c[0], (float) g.colour.getRed(), o);
        c[1] = mix (c[1], (float) g.colour.getGreen(), o);
        c[2] = mix (c[2], (float) g.colour.getBlue(), o);
    }
    return c;
}

void Silk::drawLines (const juce::Image::BitmapData& out, const Pixels& p) const
{
    for (auto& l : lines)
    {
        const bool upright = l.x1 <= l.x0;
        const float middle = upright ? l.x0 : l.y0, from = upright ? l.y0 : l.x0, to = upright ? l.y1 : l.x1;
        const float along = upright ? p.phase.y - (float) p.area.getY() : p.phase.x - (float) p.area.getX(), aside = upright ? p.phase.x - (float) p.area.getX() : p.phase.y - (float) p.area.getY();
        const float lo = (middle - 0.5f) * p.scale + aside, hi = lo + p.scale;
        const int length = upright ? out.height : out.width, across = upright ? out.width : out.height;
        const int first = juce::jmax (0, (int) std::floor (from * p.scale + along)), last = juce::jmin (length, (int) std::ceil (to * p.scale + along));
        for (int j = juce::jmax (0, (int) std::floor (lo)); j < across && (float) j < hi; ++j)
        {
            const float cover = l.strength * (juce::jmin ((float) j + 1.0f, hi) - juce::jmax ((float) j, lo));
            for (int i = first; i < last; ++i)
            {
                const float t = (((float) i + 0.5f - along) / p.scale - from) / (to - from), o = cover * juce::jlimit (0.0f, 1.0f, juce::jmin (t, 1.0f - t) / 0.18f);
                auto& c = *reinterpret_cast<juce::PixelARGB*> (out.getPixelPointer (upright ? j : i, upright ? i : j));
                auto lit = [o] (juce::uint8 was) { return (juce::uint8) ((float) was + (255.0f - (float) was) * o + 0.5f); };
                c = juce::PixelARGB (255, lit (c.getRed()), lit (c.getGreen()), lit (c.getBlue()));
            }
        }
    }
}

void Silk::paintSheet (juce::Graphics& g) const
{
    juce::Path shape;
    shape.addRoundedRectangle (kSheet, kRound);
    juce::DropShadow (juce::Colours::black.withAlpha (0.34f), 14, { 0, 4 }).drawForPath (g, shape);
    {
        const int columns = (int) kSheet.getWidth() / kCell, rows = (int) kSheet.getHeight() / kCell;
        std::vector<float> grid;
        grid.reserve ((size_t) (columns * rows * 3));
        for (int y = 0; y < rows; ++y)
            for (int x = 0; x < columns; ++x)
                for (float c : groundAt (kSheet.getX() + ((float) x + 0.5f) * (float) kCell, kSheet.getY() + ((float) y + 0.5f) * (float) kCell)) grid.push_back (c);
        const auto all = pixelsFor (g, kSheet);
        auto sheet = all.makeImage();
        {
            const juce::Image::BitmapData out (sheet, juce::Image::BitmapData::readWrite);
            spread (grid, columns, rows, (float) kCell, kSheet.getPosition(), all, out);
            drawLines (out, all);
        }
        const juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (shape);
        all.draw (g, sheet);
    }
    juce::ColourGradient rim (juce::Colour (0xff8a8794).withAlpha (0.4f), 0.0f, kSheet.getY(), juce::Colour (0xff55525c).withAlpha (0.14f), 0.0f, kSheet.getBottom(), false);
    rim.addColour (0.3, juce::Colour (0xff6a6773).withAlpha (0.18f));
    g.setGradientFill (rim);
    g.drawRoundedRectangle (kSheet.reduced (0.5f), kRound - 0.5f, 1.0f);
}

//==============================================================================
float Silk::getStrength (int source, int filter) const noexcept
{
    for (auto& v : veils) if (v.source == source && v.filter == filter) return v.shown;
    return 0.0f;
}

float Silk::wishFor (const Veil& v) const
{
    const bool on = proc.isOn (v.source == kSub ? ids::sub ("on") : ids::source (v.source, "on"));
    if (! on) return 0.0f;
    if (page == Page::blend) return juce::jlimit (0.0f, 1.0f, 0.5f + 1.5f * shares[(size_t) v.source]);
    const auto route = (Route) proc.getChoice (v.source == kSub ? ids::sub ("route") : ids::source (v.source, "route"));
    if (route == Route::both) return 0.62f;
    return route == (v.filter == 0 ? Route::filter1 : Route::filter2) ? 1.0f : 0.0f;
}

bool Silk::tick (double dt)
{
    if (veils.empty()) return false;
    since += dt;
    if (opened && since < (changing ? 0.049 : 0.065)) return false;
    const auto step = (float) juce::jmin (0.25, std::exchange (since, 0.0));
    const auto& feedback = proc.engine.feedback;
    bool moves = ! opened;
    changing = false;
    for (auto& v : veils)
    {
        auto go = [&moves, step, this] (float& value, float to, float rise, float fall)
        {
            if (juce::exactlyEqual (value, to)) return;
            const float before = value;
            value = opened ? value + (to - value) * (1.0f - std::exp (-step * (to > value ? rise : fall))) : to;
            if (std::abs (to - value) < 0.003f) value = to;
            moves = true;
            changing = changing || std::abs (value - before) > 0.01f;
        };
        go (v.shown, wishFor (v), 6.0f, 6.0f);
        float peak = 0.0f;
        if (v.source == kSub)                                   // a sine: as loud as its envelope and its knob say
        {
            for (auto& voice : feedback.voices) peak = juce::jmax (peak, voice.level.load (std::memory_order_relaxed));
            peak *= feedback.values[(size_t) target::subLevel].load (std::memory_order_relaxed);
        }
        else peak = juce::jmax (feedback.sourceLevel[(size_t) v.source].load (std::memory_order_relaxed), feedback.sourceLevelRight[(size_t) v.source].load (std::memory_order_relaxed));
        go (v.loud, Presence::heightOf (LiveSound::scale (0.3f * peak * peak)), 7.0f, 1.6f);
        if (v.loud > 0.0f) { v.turn = std::fmod (v.turn + step * kTau / kPeriod * 1.5f * v.loud, kTau); moves = moves || v.shown > 0.0f; }
        else v.turn = 0.0f;
        // between the wave at rest and the one that has moved on: (1 - h) sin (x) + h sin (x - turn), as one wave
        const float h = smooth (0.0f, 0.25f, v.loud);
        auto between = [h] (float turn) { const float c = 1.0f - h + h * std::cos (turn), s = h * std::sin (turn); return Veil::Wave { std::sqrt (c * c + s * s), std::atan2 (s, c) }; };
        v.slow = between (v.turn);
        v.quick = between (2.0f * v.turn);
    }
    opened = true;
    if (moves) stale = true;
    return moves;
}

//==============================================================================
Silk::Point Silk::at (const Veil& v, float s, float p) const noexcept
{
    const float height = 0.8f + 0.3f * v.loud;
    auto waves = [&] (float way, float a, float b) { return height * (a * v.slow.height * std::sin (kTau * (v.waves * way + 0.34f * s + v.phase) - v.slow.back) + b * v.quick.height * std::sin (kTau * (v.waves * 1.9f * way - 0.55f * s + 2.0f * v.phase) - v.quick.back)); };
    const float g = p * p * (3.0f - 2.0f * p);
    if (page == Page::blend)
        return { mix (v.outline.x, v.end.x, p), v.end.y + (s - 0.42f) * mix (v.faded.y - v.outline.y, 22.0f, g) + std::sin (juce::MathConstants<float>::pi * (0.12f + 0.88f * p)) * waves (p, 6.0f, 2.8f) };
    const float q = 1.0f - p, fall = v.end.y - v.outline.y, end = v.end.x + (v.outline.x > v.faded.x ? 0.5f - s : s - 0.5f) * 18.0f, free = std::sin (juce::MathConstants<float>::pi * juce::jmin (1.0f, p * 1.06f));
    return { mix (mix (v.outline.x, v.faded.x, s), end, g), v.outline.y + fall * (3.0f * q * q * p * 0.62f + 3.0f * q * p * p * 0.45f + p * p * p) + free * free * waves (g, 7.0f, 3.2f) };
}
float Silk::along (float v) const noexcept
{
    if (page == Page::blend) return smooth (890.0f, 950.0f, v) * (1.0f - smooth (1090.0f, 1262.0f, v));
    return smooth (258.0f - kTop, 334.0f - kTop, v) * (1.0f - smooth (346.0f - kTop, 397.0f - kTop, v));       // rises under the knobs, goes out in the filters
}
float Silk::lineAlong (float v) const noexcept
{
    auto between = [v] (std::initializer_list<Point> stops)
    {
        const Point* last = nullptr;
        for (auto& s : stops)
        {
            if (v < s.x) return last == nullptr ? s.y : mix (last->y, s.y, (v - last->x) / (s.x - last->x));
            last = &s;
        }
        return last->y;
    };
    if (page == Page::blend) return between ({ { 884.0f, 0.0f }, { 930.0f, 0.6f }, { 961.0f, 1.0f }, { 1095.0f, 0.8f }, { 1191.0f, 0.3f }, { 1268.0f, 0.0f } });
    return between ({ { 206.0f, 0.0f }, { 248.0f, 0.16f }, { 284.0f, 0.9f }, { 298.0f, 1.0f }, { 322.0f, 0.6f }, { 348.0f, 0.1f }, { 354.0f, 0.0f } });
}

/** Lays the body of a veil into the grid of light: for every row (Blend: column) where each of its lines crosses it, and between two lines
    what is between them. */
void Silk::lay (const Veil& v)
{
    const bool sideways = page == Page::blend;
    const int columns = area.getWidth() / kCell, rows = area.getHeight() / kCell, n = sideways ? columns : rows, across = sideways ? rows : columns;
    const float from = (float) (sideways ? area.getX() : area.getY()), side = (float) (sideways ? area.getY() : area.getX()), none = -1.0e6f;
    std::fill (edge.begin(), edge.end(), none);
    for (int i = 0; i <= kLines; ++i)
    {
        auto place = [&] (int k) { auto p = at (v, (float) i / (float) kLines, (float) k / (float) kSteps); if (sideways) std::swap (p.x, p.y); return p; };
        auto a = place (0);
        for (int k = 1; k <= kSteps; ++k)
        {
            const auto b = place (k);
            if (b.y > a.y)
                for (int j = juce::jmax (0, (int) std::ceil ((a.y - from) / (float) kCell - 0.5f)); j < n; ++j)
                {
                    const float y = from + ((float) j + 0.5f) * (float) kCell;
                    if (y > b.y) break;
                    edge[(size_t) (i * n + j)] = mix (a.x, b.x, (y - a.y) / (b.y - a.y));
                }
            a = b;
        }
    }
    const float bright = 0.195f * v.shown * v.body * (0.66f + 0.5f * v.loud);
    const float ink[] = { (float) v.colour.getRed(), (float) v.colour.getGreen(), (float) v.colour.getBlue() };
    std::array<float, (size_t) kLines + 1> fold;
    for (int j = 0; j < n; ++j)
    {
        const float y = from + ((float) j + 0.5f) * (float) kCell, strength = bright * along (y);
        if (strength < 0.0005f) continue;
        for (int i = 0; i <= kLines; ++i)
        {
            const float s = (float) i / (float) kLines;
            fold[(size_t) i] = strength * smooth (0.0f, 0.13f, s + 0.03f) * 1.12f * std::pow (1.0f - s, 1.6f) * (1.0f + 0.3f * v.slow.height * std::sin (kTau * (1.4f * s + 0.9f * (y - from) / 256.0f + v.phase) - v.slow.back));
        }
        for (int i = 0; i < kLines; ++i)
        {
            float a = edge[(size_t) (i * n + j)], b = edge[(size_t) ((i + 1) * n + j)], fa = fold[(size_t) i], fb = fold[(size_t) i + 1];
            if (a <= none || b <= none) continue;
            if (a > b) { std::swap (a, b); std::swap (fa, fb); }
            const float lo = (a - side) / (float) kCell, hi = (b - side) / (float) kCell, unit = 1.0f / juce::jmax (0.001f, hi - lo);
            for (int x = juce::jmax (0, (int) std::floor (lo)); x < across && (float) x < hi; ++x)
            {
                const float cover = juce::jmin (hi, (float) x + 1.0f) - juce::jmax (lo, (float) x), o = cover * mix (fa, fb, juce::jlimit (0.0f, 1.0f, ((float) x + 0.5f - lo) * unit));
                auto* l = light.data() + 4 * (size_t) (sideways ? x * columns + j : j * columns + x);
                for (int k = 0; k < 3; ++k) l[k] += ink[k] * o;
                l[3] += o;
            }
        }
    }
}

void Silk::redraw()
{
    stale = false;
    const int columns = area.getWidth() / kCell, rows = area.getHeight() / kCell;
    const auto cells = (size_t) (columns * rows);
    if (ground.empty())
    {
        ground.reserve (cells * 3);
        for (int y = 0; y < rows; ++y)
            for (int x = 0; x < columns; ++x)
                for (float c : groundAt ((float) area.getX() + ((float) x + 0.5f) * (float) kCell, (float) area.getY() + ((float) y + 0.5f) * (float) kCell)) ground.push_back (c);
        colours.resize (cells * 3);
        light.resize (cells * 4);
        edge.resize ((size_t) ((kLines + 1) * juce::jmax (columns, rows)));
    }
    std::fill (light.begin(), light.end(), 0.0f);
    for (auto& v : veils) if (v.shown > 0.0f) lay (v);
    for (size_t i = 0; i < cells; ++i)
    {
        const auto *g = ground.data() + 3 * i, *l = light.data() + 4 * i;
        const float keep = 1.0f / (1.0f + l[3]);                                    // many veils over each other never get loud
        for (size_t k = 0; k < 3; ++k) colours[3 * i + k] = (g[k] + l[k]) * keep;
    }

    if (image.getBounds() != pixels.area.withZeroOrigin()) image = pixels.makeImage();
    const auto place = pixels.toPicture();
    {
        const juce::Image::BitmapData out (image, juce::Image::BitmapData::readWrite);
        spread (colours, columns, rows, (float) kCell, area.getPosition().toFloat(), pixels, out);
        static constexpr std::pair<float, float> contours[] = { { 0.02f, 0.8f }, { 0.1f, 0.56f }, { 0.2f, 0.46f }, { 0.32f, 0.38f }, { 0.46f, 0.3f }, { 0.62f, 0.22f }, { 0.8f, 0.14f } };
        for (auto& v : veils)
        {
            const float bright = 0.21f * v.shown * v.body * (0.66f + 0.5f * v.loud);
            if (bright < 0.004f) continue;
            for (auto [s, strength] : contours)
            {
                auto a = at (v, s, 0.0f);
                for (int k = 1; k <= 2 * kSteps; ++k)
                {
                    const auto b = at (v, s, 0.5f * (float) k / (float) kSteps);
                    if (const float o = bright * strength * lineAlong (page == Page::blend ? 0.5f * (a.x + b.x) : 0.5f * (a.y + b.y)); o > 0.003f)
                        thread (out, a.transformedBy (place), b.transformedBy (place), (s < 0.05f ? 0.475f : 0.35f) * pixels.scale, v.colour, o);
                    a = b;
                }
            }
        }
        drawLines (out, pixels);
    }
}

void Silk::paint (juce::Graphics& g)
{
    if (veils.empty() || ! g.clipRegionIntersects (area)) return;
    if (const auto now = pixelsFor (g, area.toFloat()); stale || image.isNull() || ! now.isSame (pixels)) { pixels = now; redraw(); }
    pixels.draw (g, image);
}

} // namespace stsynth
