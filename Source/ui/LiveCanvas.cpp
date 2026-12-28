#include "LiveCanvas.h"

namespace stsynth
{

namespace
{
    constexpr float kRadius = 8.0f;                     // of the display's corners
    inline float within (float lo, float hi, float x) noexcept { return x < lo ? lo : (x > hi ? hi : x); }
}

void LiveCanvas::begin (juce::Graphics& g, float width, float height)
{
    const float now = g.getInternalContext().getPhysicalPixelScaleFactor();
    const int w = juce::jmax (1, juce::roundToInt (width * now)), h = juce::jmax (1, juce::roundToInt (height * now));
    if (w != wide || h != high || std::abs (now - scale) > 0.001f || ! image.isValid())
    {
        wide = w;
        high = h;
        scale = now;
        // plain memory on every system, because its pixels are written directly
        empty = juce::Image (juce::Image::ARGB, w, h, true, juce::SoftwareImageType());
        image = juce::Image (juce::Image::ARGB, w, h, true, juce::SoftwareImageType());
        juce::Graphics p (empty);
        p.addTransform (juce::AffineTransform::scale (scale));
        style::well (p, { 0.0f, 0.0f, width, height }, kRadius);
        strengths.resize ((size_t) w);
    }
    first = 0;
    const juce::Image::BitmapData from (empty, juce::Image::BitmapData::readOnly), to (image, juce::Image::BitmapData::writeOnly);
    for (int y = 0; y < high; ++y) std::memcpy (to.getLinePointer (y), from.getLinePointer (y), (size_t) wide * 4);
    pixels = to.data;                                   // stays where it is as long as the image is ours alone
    stride = to.lineStride;
}

void LiveCanvas::end (juce::Graphics& g, float opacity)
{
    // what has been drawn over the round corners goes
    const int r = juce::jmin (high / 2, wide / 2, (int) std::ceil (kRadius * scale));
    {
        const juce::Image::BitmapData shape (empty, juce::Image::BitmapData::readOnly);
        for (int y : { 0, high - r })
            for (int j = y; j < y + r; ++j)
                for (int x : { 0, wide - r })
                    for (int i = x; i < x + r; ++i)
                    {
                        const auto a = reinterpret_cast<const juce::PixelARGB*> (shape.getPixelPointer (i, j))->getAlpha();
                        auto& p = *reinterpret_cast<juce::PixelARGB*> (pixels + j * stride + i * 4);
                        if (p.getAlpha() == a) continue;
                        p.setAlpha (255);
                        p.multiplyAlpha ((int) a);
                    }
    }
    const juce::Graphics::ScopedSaveState saved (g);
    g.setImageResamplingQuality (juce::Graphics::lowResamplingQuality);             // pixel for pixel
    g.setOpacity (opacity);
    g.drawImageTransformed (image, juce::AffineTransform::scale (1.0f / scale));
}

LiveCanvas::Area LiveCanvas::around (float x, float y, float reachX, float reachY) const noexcept
{
    return { juce::jlimit (0, wide, (int) std::floor (x - reachX)), juce::jlimit (0, wide, (int) std::ceil (x + reachX) + 1),
             juce::jlimit (first, high, (int) std::floor (y - reachY)), juce::jlimit (first, high, (int) std::ceil (y + reachY) + 1) };
}

void LiveCanvas::blend (int x, int y, int count, const std::uint8_t* strength, juce::PixelARGB colour) noexcept
{
    auto* p = row (x, y);
    const auto c = colour.getNativeARGB(), odd = (c >> 8) & 0xff00ffu, even = c & 0xff00ffu;       // two channels at a time
    for (int i = 0; i < count; ++i)
    {
        const std::uint32_t a = (std::uint32_t) strength[i] + (strength[i] >> 7), b = 256 - a, q = p[i];
        p[i] = ((((q >> 8) & 0xff00ffu) * b + odd * a) & 0xff00ff00u) | (((((q & 0xff00ffu) * b + even * a)) >> 8) & 0xff00ffu);
    }
}
void LiveCanvas::blend (int x, int y, int count, std::uint8_t strength, juce::PixelARGB colour) noexcept
{
    auto* p = row (x, y);
    const std::uint32_t a = (std::uint32_t) strength + (strength >> 7), b = 256 - a, c = colour.getNativeARGB(), odd = ((c >> 8) & 0xff00ffu) * a, even = (c & 0xff00ffu) * a;
    for (int i = 0; i < count; ++i)
        p[i] = ((((p[i] >> 8) & 0xff00ffu) * b + odd) & 0xff00ff00u) | (((((p[i] & 0xff00ffu) * b + even)) >> 8) & 0xff00ffu);
}

void LiveCanvas::bar (float x, float top, float bottom, float width, juce::Colour colour) noexcept
{
    x *= scale; top *= scale; bottom *= scale;
    const float r = 0.5f * width * scale, a = 255.0f * colour.getFloatAlpha(), upper = juce::jmin (top + r, bottom - r), lower = juce::jmax (upper, bottom - r);
    const auto at = around (x, 0.0f, r + 0.5f, 0.0f);
    const int n = at.x1 - at.x0, y0 = juce::jlimit (first, high, (int) std::floor (top - 0.5f)), y1 = juce::jlimit (first, high, (int) std::ceil (bottom + 0.5f));
    if (n <= 0) return;
    const auto ink = colour.withAlpha (1.0f).getPixelARGB();
    bool straight = false;                              // the row before was one without an end in it: they are all alike
    for (int y = y0; y < y1; ++y)
    {
        const float at_y = (float) y + 0.5f, dy = at_y < upper ? upper - at_y : at_y > lower ? at_y - lower : 0.0f;
        if (dy > 0.0f || ! straight)
            for (int i = 0; i < n; ++i)
            {
                const float dx = (float) (at.x0 + i) + 0.5f - x;
                strengths[(size_t) i] = (std::uint8_t) (a * within (0.0f, 1.0f, r + 0.5f - std::sqrt (dx * dx + dy * dy)));
            }
        straight = dy <= 0.0f;
        blend (at.x0, y, n, strengths.data(), ink);
    }
}

void LiveCanvas::disc (float x, float y, float radius, juce::Colour fill, juce::Colour ring) noexcept
{
    x *= scale; y *= scale;
    const float r = radius * scale, pen = 0.4f * scale, a = fill.getFloatAlpha(), b = ring.getFloatAlpha();
    const auto at = around (x, y, r + pen + 0.5f, r + pen + 0.5f);
    if (at.x1 <= at.x0) return;
    const auto ink = fill.withAlpha (1.0f).getPixelARGB();
    const float outer = juce::square (r + pen + 0.5f), inner = juce::square (juce::jmax (0.0f, r - pen - 0.5f));
    for (int j = at.y0; j < at.y1; ++j)
    {
        const float dy = (float) j + 0.5f - y, dy2 = dy * dy;
        if (dy2 >= outer) continue;
        // only the pixels at the ring have to be looked at one by one
        const float reach = std::sqrt (outer - dy2), flat = dy2 < inner ? std::sqrt (inner - dy2) : 0.0f;
        const int x0 = juce::jmax (at.x0, (int) std::floor (x - reach)), x1 = juce::jmin (at.x1, (int) std::ceil (x + reach) + 1);
        const int f0 = juce::jlimit (x0, x1, (int) std::ceil (x - flat)), f1 = flat > 1.0f ? juce::jlimit (f0, x1, (int) std::floor (x + flat)) : f0;
        auto atRing = [&] (int from, int to)
        {
            for (int i = from; i < to; ++i)
            {
                const float dx = (float) i + 0.5f - x, d = std::sqrt (dx * dx + dy2) - r;
                const float inside = within (0.0f, 1.0f, 0.5f - d), edge = within (0.0f, 1.0f, pen + 0.5f - std::abs (d));
                strengths[(size_t) (i - from)] = (std::uint8_t) (255.0f * (1.0f - (1.0f - a * inside) * (1.0f - b * edge)));
            }
            blend (from, j, to - from, strengths.data(), ink);
        };
        atRing (x0, f0);
        blend (f0, j, f1 - f0, (std::uint8_t) (255.0f * a), ink);
        atRing (f1, x1);
    }
}

void LiveCanvas::light (float x, float y, float radius, juce::Colour colour) noexcept
{
    x *= scale; y *= scale;
    const float r = juce::jmax (0.5f, radius * scale), unit = 1.0f / (r * r), a = 255.0f * colour.getFloatAlpha();
    const auto at = around (x, y, r, r);
    const int n = at.x1 - at.x0;
    if (n <= 0) return;
    const auto ink = colour.withAlpha (1.0f).getPixelARGB();
    for (int j = at.y0; j < at.y1; ++j)
    {
        const float dy = (float) j + 0.5f - y, dy2 = dy * dy;
        for (int i = 0; i < n; ++i)
        {
            const float dx = (float) (at.x0 + i) + 0.5f - x, left = within (0.0f, 1.0f, 1.0f - (dx * dx + dy2) * unit);
            strengths[(size_t) i] = (std::uint8_t) (a * left * left);
        }
        blend (at.x0, j, n, strengths.data(), ink);
    }
}

} // namespace stsynth
