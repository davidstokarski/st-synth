#include "Style.h"

namespace stsynth::style
{

using juce::Colour;

void applyTheme()
{
    // the graphite of ST EQ, ST Sat and ST Sample; warm white accent, so the sources' colours are the hues
    auto& t = st::Theme::get();
    t.style = st::Theme::Style::silk;
    t.bg0 = Colour (0xff111013);
    t.bg1 = Colour (0xff18171b);
    t.bg2 = Colour (0xff1f1e23);
    t.bg3 = Colour (0xff29282e);
    t.bg4 = Colour (0xff36353c);
    t.stroke = Colour (0xff36353b);
    t.strokeSoft = Colour (0xff201f24);
    t.displayTop = Colour (0xff27252c);
    t.displayGlow = Colour (0xff3b3a43);
    t.glassPanel = Colour (0xa8292830);
    t.text = Colour (0xffeeedf1);
    t.textDim = Colour (0xffa3a1aa);
    t.textFaint = Colour (0xff8f8d97);
    t.accent = t.accent2 = Colour (0xffe6dccd);
    t.spectrum = Colour (0xffd9d7e0);
    t.curve = Colour (0xfff5f1ec);
}

Colour ivory()    { return Colour (0xffeee6d6); }
Colour white()    { return Colour (0xfff4f1f8); }
Colour ink()      { return Colour (0xffdddce2); }
Colour quiet()    { return Colour (0xffa5a2ae); }
Colour dim()      { return Colour (0xff8d8a96); }
Colour green()    { return Colour (0xff4cd07d); }
Colour envelope() { return Colour (0xffd8d04f); }
Colour source (int s)
{
    static constexpr juce::uint32 c[] = { 0xfff09a3d, 0xffa66ff2, 0xff5a9cf0, 0xff4cd07d };
    return Colour (c[juce::jlimit (0, 3, s)]);
}
Colour lfo (int l)
{
    static constexpr juce::uint32 c[] = { 0xff4fd6e0, 0xffe06fc8, 0xff6fd08f, 0xffe58a5c, 0xff8fa6ff, 0xffc7d05a, 0xffb98af0, 0xff62b8c8 };
    return Colour (c[juce::jlimit (0, 7, l)]);
}
Colour macro (int m)
{
    static constexpr juce::uint32 c[] = { 0xff4cd07d, 0xffd8d04f, 0xffe06fc8, 0xff5a9cf0, 0xfff09a3d, 0xff4fd6e0, 0xffa66ff2, 0xffeee6d6 };
    return Colour (c[juce::jlimit (0, 7, m)]);
}
Colour modSource (int s)
{
    if (s >= srcEnv && s < srcLfo)         return envelope();
    if (s >= srcLfo && s < srcMacro)       return lfo (s - srcLfo);
    if (s >= srcMacro && s < srcVelocity)  return macro (s - srcMacro);
    return ivory();
}

//==============================================================================
juce::Font font (float em, Weight w) { return st::fonts::make (em * 1.21f, w); }     // Inter: height (ascent + descent) = 1.21 em
namespace
{
constexpr juce::juce_wchar kSharp = 0x266f, kFlat = 0x266d;
/** A sharp or flat sign for a font of 1 px. Our font has none, and what each system would take instead differs in size and place. */
struct Sign
{
    explicit Sign (juce::juce_wchar c)
    {
        if (c == kSharp)
        {
            shape.addRectangle (0.278f, -0.80f, 0.043f, 0.87f);
            shape.addRectangle (0.543f, -0.85f, 0.043f, 0.87f);
            for (float y : { -0.49f, -0.126f }) shape.addQuadrilateral (0.1f, y, 0.1f, y - 0.07f, 0.764f, y - 0.166f, 0.764f, y - 0.096f);
        }
        else
        {
            shape.addRectangle (0.1f, -0.83f, 0.047f, 0.9f);
            shape.startNewSubPath (0.12f, -0.38f);
            shape.cubicTo (0.2f, -0.49f, 0.31f, -0.525f, 0.4f, -0.48f);
            shape.cubicTo (0.51f, -0.42f, 0.51f, -0.27f, 0.39f, -0.15f);
            shape.cubicTo (0.31f, -0.07f, 0.2f, -0.01f, 0.13f, 0.07f);
            shape.closeSubPath();
            shape.startNewSubPath (0.147f, -0.01f);                             // the other way round: a hole
            shape.cubicTo (0.24f, -0.08f, 0.31f, -0.14f, 0.36f, -0.22f);
            shape.cubicTo (0.42f, -0.32f, 0.41f, -0.41f, 0.34f, -0.44f);
            shape.cubicTo (0.27f, -0.465f, 0.19f, -0.41f, 0.147f, -0.33f);
            shape.closeSubPath();
        }
        advance = shape.getBounds().getRight() + 0.07f;
    }
    static const Sign* of (juce::juce_wchar c)
    {
        static const Sign sharp (kSharp), flat (kFlat);
        return c == kSharp ? &sharp : c == kFlat ? &flat : nullptr;
    }
    static bool isIn (const juce::String& s) { return s.containsChar (kSharp) || s.containsChar (kFlat); }
    juce::Path shape;
    float advance = 0.0f;
};
/** The signs one by one, and what is between them. */
juce::StringArray runsOf (const juce::String& s)
{
    juce::StringArray runs;
    for (int i = 0; i < s.length(); ++i)
        if (i == 0 || Sign::of (s[i]) != nullptr || Sign::of (s[i - 1]) != nullptr) runs.add (s.substring (i, i + 1));
        else runs.getReference (runs.size() - 1) << s.substring (i, i + 1);
    return runs;
}
}
float width (const juce::String& s, float em, Weight w)
{
    if (! Sign::isIn (s)) return st::fonts::stringWidth (font (em, w), s);
    float all = 0.0f;
    for (auto& run : runsOf (s)) { const auto* sign = Sign::of (run[0]); all += sign != nullptr ? sign->advance * em : width (run, em, w); }
    return all;
}
juce::String shortened (const juce::String& t, float em, float room, Weight w)
{
    if (width (t, em, w) <= room) return t;
    const auto tail = t.substring (juce::jmax (0, t.lastIndexOf (" was "), t.lastIndexOf (" could ")));
    for (int n = t.length() - tail.length(); n > 2; --n)
        if (const auto now = t.substring (0, n).trimEnd() + "..." + tail; width (now, em, w) <= room) return now;
    return tail.trim();
}
void text (juce::Graphics& g, const juce::String& s, float x, float baseline, float em, Colour c, Anchor a, Weight w, float maxWidth)
{
    if (s.isEmpty()) return;
    if (Sign::isIn (s))
    {
        const float all = maxWidth > 0.0f ? juce::jmin (maxWidth, width (s, em, w)) : width (s, em, w);
        x -= a == Anchor::left ? 0.0f : a == Anchor::right ? all : all * 0.5f;
        const float end = x + (maxWidth > 0.0f ? maxWidth : all + 1.0f);
        for (auto& run : runsOf (s))
        {
            const auto* sign = Sign::of (run[0]);
            const float wide = sign != nullptr ? sign->advance * em : width (run, em, w);
            if (sign != nullptr)
            {
                if (x + wide > end) break;
                g.setColour (c);
                g.fillPath (sign->shape, juce::AffineTransform::scale (em).translated (x, baseline));
            }
            else if (end - x > em * 0.5f) text (g, run, x, baseline, em, c, Anchor::left, w, end - x);
            x += wide;
        }
        return;
    }
    juce::GlyphArrangement line;
    if (maxWidth > 0.0f) line.addCurtailedLineOfText (font (em, w), s, 0.0f, 0.0f, maxWidth, true);
    else                 line.addLineOfText (font (em, w), s, 0.0f, 0.0f);
    if (a != Anchor::left) x -= line.getBoundingBox (0, -1, true).getWidth() * (a == Anchor::centre ? 0.5f : 1.0f);
    g.setColour (c);
   #if ! JUCE_MAC
    baseline -= 0.01f;                                      // letters stand on whole pixels there: half a one is always rounded the same way, also in a picture
   #endif
    line.draw (g, juce::AffineTransform::translation (x, baseline));
}
float captioned (juce::Graphics& g, const juce::String& caption, const juce::String& value, float x, float baseline, float em, Colour c)
{
    text (g, caption, x, baseline, em, quiet(), Anchor::left, Weight::medium);
    x += width (caption + " ", em, Weight::medium);
    text (g, value, x, baseline, em, c);
    return x + width (value, em);
}
juce::String minus (const juce::String& t) { return t.replaceCharacter ('-', (juce::juce_wchar) 0x2212); }
juce::String signs (const juce::String& t)
{
    juce::String out;
    for (int i = 0; i < t.length(); ++i)
    {
        const juce::juce_wchar c = t[i], before = i > 0 ? t[i - 1] : ' ', after = t[i + 1];
        const bool flat = c == 'b' && ((before >= 'A' && before <= 'G') || (after >= '0' && after <= '9') || (before == ' ' && juce::String ("IViv").containsChar (after)));
        out << juce::String::charToString (c == '#' ? kSharp : flat ? kFlat : c);
    }
    return out;
}
juce::String tidy (const juce::String& t)
{
    const auto number = t.initialSectionContainingOnly ("+-0123456789.");
    return minus (number.containsChar ('.') ? number.trimCharactersAtEnd ("0").trimCharactersAtEnd (".") + t.substring (number.length()) : t);
}
juce::String timeText (float ms)
{
    if (ms >= 500.0f) return tidy (juce::String (ms * 0.001f, 2) + " s");
    return tidy ((ms < 9.95f ? juce::String (ms, 1) : juce::String (juce::roundToInt (ms))) + " ms");
}

//==============================================================================
void window (juce::Graphics& g, juce::Rectangle<float> r)
{
    juce::ColourGradient base (Colour (0xff232228), 0.0f, 0.0f, Colour (0xff0f0e11), 0.0f, r.getBottom(), false);
    base.addColour (0.4, Colour (0xff17161a));
    g.setGradientFill (base);
    g.fillRect (r);
    const auto head = r.withHeight (43.0f), foot = r.withTop (752.0f);
    g.setGradientFill (juce::ColourGradient (Colour (0xff1d1c20), 0.0f, 0.0f, Colour (0xff161519), 0.0f, 43.0f, false));
    g.fillRect (head);
    g.setGradientFill (juce::ColourGradient (Colour (0xff1c1b1f), 0.0f, foot.getY(), Colour (0xff141317), 0.0f, foot.getBottom(), false));
    g.fillRect (foot);
    g.setColour (juce::Colours::white.withAlpha (0.07f));
    g.fillRect (head.withTop (43.0f).withHeight (1.0f));
    g.fillRect (foot.withHeight (1.0f));
}
void panel (juce::Graphics& g, juce::Rectangle<float> r, Colour tint)
{
    juce::Path p;
    p.addRoundedRectangle (r, 9.0f);
    juce::DropShadow (juce::Colours::black.withAlpha (0.32f), 7, { 0, 3 }).drawForPath (g, p);
    g.setGradientFill (juce::ColourGradient (Colour (0xff29272e), 0.0f, r.getY(), Colour (0xff1b1a1f), 0.0f, r.getBottom(), false));
    g.fillPath (p);
    const bool lit = ! tint.isTransparent();
    if (lit) { g.setColour (tint.withAlpha (0.12f)); g.fillPath (p); }
    juce::ColourGradient edge ((lit ? tint : Colour (0xff8a8794)).withAlpha (lit ? 0.6f : 0.42f), 0.0f, r.getY(), Colour (0xff55525c).withAlpha (0.22f), 0.0f, r.getBottom(), false);
    edge.addColour (0.35, (lit ? tint : Colour (0xff6a6773)).withAlpha (0.24f));
    g.setGradientFill (edge);
    g.drawRoundedRectangle (r.reduced (0.5f), 8.5f, 1.0f);
}
void pad (juce::Graphics& g, juce::Rectangle<float> r, Colour tint)
{
    g.setGradientFill (juce::ColourGradient (Colour (0xff2a2930), 0.0f, r.getY(), Colour (0xff1f1e23), 0.0f, r.getBottom(), false));
    g.fillRoundedRectangle (r, 9.0f);
    if (tint.isTransparent()) return;
    g.setGradientFill (juce::ColourGradient (tint.withAlpha (0.07f), 0.0f, r.getY(), tint.withAlpha (0.22f), 0.0f, r.getBottom(), false));
    g.fillRoundedRectangle (r, 9.0f);
    g.setColour (tint.withAlpha (0.8f));
    g.fillRoundedRectangle (r.withTop (r.getBottom() - 1.4f).reduced (14.0f, 0.0f), 0.7f);
}
void well (juce::Graphics& g, juce::Rectangle<float> r, float radius)
{
    g.setColour (st::Theme::get().silkWell);
    g.fillRoundedRectangle (r, radius);
    g.setColour (juce::Colours::white.withAlpha (0.05f));
    g.drawRoundedRectangle (r.reduced (0.5f), radius - 0.5f, 1.0f);
}
void slot (juce::Graphics& g, juce::Rectangle<float> r, bool hover, Colour on, float radius)
{
    const bool lit = ! on.isTransparent();
    g.setColour (Colour (0xff131216));
    g.fillRoundedRectangle (r, radius);
    if (lit) { g.setColour (on.withAlpha (hover ? 0.32f : 0.24f)); g.fillRoundedRectangle (r, radius); }
    else if (hover) { g.setColour (juce::Colours::white.withAlpha (0.045f)); g.fillRoundedRectangle (r, radius); }
    g.setColour (lit ? on.withAlpha (0.8f) : juce::Colours::white.withAlpha (hover ? 0.16f : 0.085f));
    g.drawRoundedRectangle (r.reduced (0.5f), radius - 0.5f, 1.0f);
}
void grid (juce::Graphics& g, juce::Rectangle<float> r, int columns, int rows)
{
    for (int i = 1; i < columns; ++i)
    {
        g.setColour (juce::Colours::white.withAlpha (i % 4 == 0 ? 0.1f : 0.04f));
        g.fillRect (r.getX() + r.getWidth() * (float) i / (float) columns - 0.5f, r.getY() + 3.0f, 1.0f, r.getHeight() - 6.0f);
    }
    g.setColour (juce::Colours::white.withAlpha (0.045f));
    for (int i = 1; i < rows; ++i) g.fillRect (r.getX() + 3.0f, r.getY() + r.getHeight() * (float) i / (float) rows - 0.5f, r.getWidth() - 6.0f, 1.0f);
}
juce::Path lineThrough (const std::vector<juce::Point<float>>& p)
{
    juce::Path path;
    for (size_t i = 0; i < p.size(); ++i) { if (i == 0) path.startNewSubPath (p[i]); else path.lineTo (p[i]); }
    return path;
}
/** The area between a curve and its base, fading from `alphaTop` at the curve's highest point to `alphaBase`. Written pixel by pixel:
    a gradient through a path costs the system eight times as much, and several of these move at the same time. The points go from left
    to right. */
static void fillUnder (juce::Graphics& g, const std::vector<juce::Point<float>>& p, float baseY, Colour c, float alphaTop, float alphaBase)
{
    const float s = g.getInternalContext().getPhysicalPixelScaleFactor();
    float top = baseY, bottom = baseY;
    for (auto& q : p) { top = juce::jmin (top, q.y); bottom = juce::jmax (bottom, q.y); }
    const int x0 = (int) std::floor (p.front().x * s), x1 = (int) std::ceil (p.back().x * s), y0 = (int) std::floor (top * s), y1 = (int) std::ceil (bottom * s);
    if (x1 <= x0 || y1 <= y0 || x1 - x0 > 8192 || y1 - y0 > 8192) return;
    juce::Image image (juce::Image::ARGB, x1 - x0, y1 - y0, true);
    {
        juce::Image::BitmapData pixels (image, juce::Image::BitmapData::readWrite);
        std::vector<juce::PixelARGB> shade ((size_t) (y1 - y0));
        for (size_t y = 0; y < shade.size(); ++y)
        {
            const float k = juce::jlimit (0.0f, 1.0f, (((float) y0 + (float) y + 0.5f) / s - top) / juce::jmax (0.1f, baseY - top));
            shade[y] = c.withMultipliedAlpha (alphaTop + (alphaBase - alphaTop) * k).getPixelARGB();
        }
        size_t i = 1;
        for (int x = 0; x < x1 - x0; ++x)
        {
            const float at = ((float) (x0 + x) + 0.5f) / s;
            if (at < p.front().x || at > p.back().x) continue;
            while (i + 1 < p.size() && p[i].x < at) ++i;
            const auto a = p[i - 1], b = p[i];
            const float y = b.x > a.x ? a.y + (b.y - a.y) * juce::jlimit (0.0f, 1.0f, (at - a.x) / (b.x - a.x)) : b.y;
            const float from = juce::jmin (y, baseY) * s - (float) y0, to = juce::jmax (y, baseY) * s - (float) y0;
            const int first = juce::jmax (0, (int) from), last = juce::jmin (y1 - y0, (int) std::ceil (to));
            auto* out = pixels.getPixelPointer (x, first);
            for (int r = first; r < last; ++r, out += pixels.lineStride)
            {
                auto shadeHere = shade[(size_t) r];
                if (r == first || r == last - 1) shadeHere.multiplyAlpha (juce::jlimit (0.0f, 1.0f, juce::jmin (to, (float) r + 1.0f) - juce::jmax (from, (float) r)));
                *reinterpret_cast<juce::PixelARGB*> (out) = shadeHere;
            }
        }
    }
    const juce::Graphics::ScopedSaveState saved (g);
    g.setOpacity (1.0f);
    g.drawImageTransformed (image, juce::AffineTransform::translation ((float) x0, (float) y0).scaled (1.0f / s));
}
void curve (juce::Graphics& g, const std::vector<juce::Point<float>>& p, float baseY, Colour c, int copies, float lineWidth, float fill)
{
    if (p.size() < 2) return;
    const auto line = lineThrough (p);
    fillUnder (g, p, baseY, c.withAlpha (1.0f), fill, 0.03f);
    for (int i = 1; i <= copies; ++i)
    {
        const float k = 1.0f - (float) i / (float) (copies + 1);
        g.setColour (c.withAlpha (0.42f * k + 0.06f));
        g.strokePath (line, juce::PathStrokeType (0.8f, juce::PathStrokeType::curved), juce::AffineTransform (1.0f, 0.0f, 0.0f, 0.0f, k, baseY * (1.0f - k)));
    }
    g.setColour (c);
    g.strokePath (line, juce::PathStrokeType (lineWidth, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}
static juce::Rectangle<float> around (juce::Point<float> c, float r) { return { c.x - r, c.y - r, 2.0f * r, 2.0f * r }; }
void node (juce::Graphics& g, juce::Point<float> p, Colour c, float r, bool hover)
{
    if (hover) { g.setColour (c.withAlpha (0.25f)); g.fillEllipse (around (p, r + 5.0f)); }
    g.setColour (st::Theme::get().silkFace);
    g.fillEllipse (around (p, r));
    g.setColour (c);
    g.drawEllipse (around (p, r), 1.6f);
}
void liveDot (juce::Graphics& g, juce::Point<float> p, Colour c, float strength, float r)
{
    g.setColour (c.withAlpha (0.25f * strength));
    g.fillEllipse (around (p, r * 2.2f));
    g.setColour (white().withAlpha (strength));
    g.fillEllipse (around (p, r));
}
void levelBar (juce::Graphics& g, juce::Rectangle<float> r, float amount, Colour c)
{
    const float radius = juce::jmin (r.getWidth(), r.getHeight()) * 0.5f;
    g.setColour (Colour (0xff0c0b0e));
    g.fillRoundedRectangle (r, radius);
    amount = juce::jlimit (0.0f, 1.0f, amount);
    if (amount <= 0.001f) return;
    const auto lit = r.getWidth() >= r.getHeight() ? r.withWidth (juce::jmax (2.0f * radius, r.getWidth() * amount)) : r.withTop (juce::jmin (r.getBottom() - 2.0f * radius, r.getBottom() - r.getHeight() * amount));
    g.setColour (c);
    g.fillRoundedRectangle (lit, radius);
}

//==============================================================================
Glyph glyphOf (SourceType t) { static constexpr Glyph g[] = { Glyph::wavetable, Glyph::spectral, Glyph::granular, Glyph::sample }; return g[juce::jlimit (0, 3, (int) t)]; }
Glyph glyphOf (FilterType t)
{
    switch (t)
    {
        case FilterType::high12: case FilterType::high24: return Glyph::highPass;
        case FilterType::band12: case FilterType::band24: case FilterType::peak: return Glyph::bandPass;
        case FilterType::notch: return Glyph::notch;
        case FilterType::combPlus: case FilterType::combMinus: return Glyph::comb;
        case FilterType::vowel: return Glyph::vowel;
        case FilterType::phase: return Glyph::phase;
        case FilterType::low12: case FilterType::low24: case FilterType::ladder: case FilterType::acid: case FilterType::count: break;
    }
    return Glyph::lowPass;
}
void menuArrow (juce::Graphics& g, juce::Point<float> c, Colour col)
{
    juce::Path p;
    p.addTriangle (c.x - 4.0f, c.y - 2.2f, c.x + 4.0f, c.y - 2.2f, c.x, c.y + 2.6f);
    g.setColour (col);
    g.fillPath (p);
}
void glyph (juce::Graphics& g, Glyph k, juce::Point<float> c, Colour col, float size, float stroke)
{
    // drawn in a 20 x 20 box
    static const char* const lines[] = {
        "M3.500 10l6.500-6 6.500 6M5.500 8.500v7.500h9v-7.500",                                                        // home
        "M10 3.500l6.500 5.500-2.500 7.500h-8l-2.500-7.500z",                                                         // chord
        "M10 3a7 7 0 1 0 0 14a7 7 0 1 0 0-14zM10 6.500a3.500 3.500 0 1 0 0 7a3.500 3.500 0 1 0 0-7z",   // blend
        "M2 12c2-8 4-8 5.500-1s3.500 7 5 0 3-6 5.500-1",                                                              // wavetable
        "M4 16V6M7 16V9M10 16V4M13 16v-5M16 16v-3",                                                                   // spectral
        "M4 7v6M7 5v10M10 8v4M13 4v12M16 7v6",                                                                        // granular
        "M3 10h2l1.500-5 2.500 10 2.500-8 1.500 5 1.500-2H17",                                                        // sample
        "M2 7h7c3 0 3.500 2 5 8",                                                                                     // low pass
        "M18 7h-7c-3 0-3.500 2-5 8",                                                                                  // high pass
        "M3 16c4 0 4-10 7-10s3 10 7 10",                                                                              // band pass
        "M2 6h4c3 0 2.500 9 4 9s1-9 4-9h4",                                                                           // notch
        "M2 15c1.500 0 1.500-9 2.700-9s1.200 9 2.700 9 1.500-9 2.700-9 1.200 9 2.700 9 1.500-9 2.700-9",              // comb
        "M2 15c2 0 2-7 3.500-7s1.500 6 3 6 1.500-9 3-9 1.500 10 6.500 10",                                            // vowel
        "M2 9c2 0 2 6 3.500 6s1.500-9 3-9 1.500 9 3 9 1.500-6 6.500-6",                                               // phase
        "M2.500 10c2.500-7.500 5-7.500 7.500 0s5 7.500 7.500 0",                                                      // sine
        "M2.500 10l3.700-5.500 7.600 11 3.700-5.500",                                                                  // triangle
        "M2.500 4.500l15 11",                                                                                         // saw
        "M2.500 5h7.500v10h7.500",                                                                                    // square
        "M4 16l1-4 8.500-8.500 3 3L8 15zM12 5l3 3",                                                                   // pencil
        "M4 4h12v12h-12zM7.200 7.200v.1M12.800 12.800v.1M12.800 7.200v.1M7.200 12.800v.1" };                          // dice
    static const auto paths = [] { std::vector<juce::Path> p; for (auto* l : lines) p.push_back (juce::Drawable::parseSVGPath (l)); return p; }();
    const float s = size / 16.0f;
    g.setColour (col);
    g.strokePath (paths[(size_t) k], juce::PathStrokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded),
                  juce::AffineTransform::translation (-10.0f, -10.0f).scaled (s).translated (c.x, c.y));
}
void power (juce::Graphics& g, juce::Point<float> c, Colour col, bool on, bool hover)
{
    g.setColour (on ? col.withAlpha (0.25f) : Colour (0xff121115));
    g.fillEllipse (around (c, 6.5f));
    g.setColour (on ? col : st::Theme::get().silkTick.brighter (hover ? 0.5f : 0.0f));
    g.drawEllipse (around (c, 6.0f), 1.4f);
    if (on) g.fillEllipse (around (c, hover ? 3.0f : 2.5f));
}
void socket (juce::Graphics& g, juce::Point<float> c, Colour col, bool used, bool hover)
{
    if (hover) { g.setColour (col.withAlpha (0.22f)); g.fillEllipse (around (c, 8.5f)); }
    g.setColour (Colour (0xff131216));
    g.fillEllipse (around (c, 5.0f));
    g.setColour (used || hover ? col : st::Theme::get().silkTick);
    g.drawEllipse (around (c, 5.0f), 1.5f);
    if (used) g.fillEllipse (around (c, 2.0f));
}

} // namespace stsynth::style
