#include "SpectrumPicture.h"

namespace stsynth
{

SpectrumPicture::Place SpectrumPicture::place (float w, float h) const noexcept
{
    if (kind == Kind::large)
    {
        const int bars = juce::jmin (kMostBars, last);
        const float step = 314.5f / (float) juce::jmax (24, bars);
        return { 18.0f, step, juce::jlimit (1.2f, 3.4f, step * 0.541f), h - 10.0f, h - 34.0f, bars, last };
    }
    const int bars = juce::jmin (kind == Kind::card ? 27 : 24, last);
    const float step = (w - 13.0f) / (float) juce::jmax (12, bars);
    return { 7.0f, step, step * 0.6f, h - (kind == Kind::card ? 8.0f : 6.0f), h - 22.0f, bars, bars };
}

void SpectrumPicture::read (const Spectrum& s)
{
    if (last > 0) return;
    std::array<float, Spectrum::kPartials> most {};
    for (int f = 0; f < s.numFrames; ++f) for (int k = 0; k < Spectrum::kPartials; ++k) most[(size_t) k] = juce::jmax (most[(size_t) k], s.frame (f)[k]);
    loudest = juce::jmax (1.0e-6f, *std::max_element (most.begin(), most.end()));
    last = audible = 0;
    for (int k = 0; k < Spectrum::kPartials; ++k) if (most[(size_t) k] > loudest * 0.0025f) { ++audible; last = k + 1; }
}

/** The heights of the bars; partials that share one are shown by the loudest of them. */
void SpectrumPicture::gather (const float* v, int known, const Place& p, float* out) const noexcept
{
    for (int i = 0; i < p.bars; ++i)
    {
        float most = 0.0f;
        for (int k = i * p.partials / p.bars; k < juce::jmax (i * p.partials / p.bars + 1, (i + 1) * p.partials / p.bars) && k < known; ++k) most = juce::jmax (most, v[k]);
        out[i] = std::pow (juce::jlimit (0.0f, 1.0f, most / loudest), 0.42f);           // quiet ones are heard, so they are seen
    }
}
void SpectrumPicture::readFrame (const Spectrum& s, float position, const Place& p, float* out) const noexcept
{
    const float at = position * (float) (s.numFrames - 1);
    const int a = juce::jlimit (0, s.numFrames - 1, (int) at), b = juce::jmin (a + 1, s.numFrames - 1);
    const float mix = at - (float) a;
    const float *u = s.frame (a), *v = s.frame (b);
    std::array<float, Spectrum::kPartials> now;
    for (size_t k = 0; k < now.size(); ++k) now[k] = u[k] + mix * (v[k] - u[k]);
    gather (now.data(), Spectrum::kPartials, p, out);
}

SpectrumPicture::Bars SpectrumPicture::hear (const Spectrum& s, const LiveSound& live, double age)
{
    read (s);
    Bars b;
    const auto p = place (358.0f, 112.0f);              // how many bars there are does not depend on the size
    b.count = p.bars;
    std::array<float, (size_t) LiveSound::kPartials> v;
    live.readPartials (age, v.data());
    gather (v.data(), LiveSound::kPartials, p, b.height.data());
    const float high = Presence::heightOf (live.getLoudness (age));
    for (float& x : b.height) x *= high;
    return b;
}

//==============================================================================
void SpectrumPicture::paint (juce::Graphics& g, const Spectrum& s, const LiveSound& live, float w, float h, float position, bool deep, juce::Colour c)
{
    read (s);
    if (last == 0) return;
    const auto p = place (w, h);
    const float now = presence.get();
    if (now < 1.0f) paintStill (g, s, p, position, deep, c);
    if (now <= 0.0f) return;
    canvas.begin (g, w, h);
    paintLive (s, live, p, position, deep, c);
    canvas.end (g, now);
}

void SpectrumPicture::paintStill (juce::Graphics& g, const Spectrum& s, const Place& p, float position, bool deep, juce::Colour c)
{
    std::array<float, (size_t) kMostBars> v;
    if (kind != Kind::large)
    {
        readFrame (s, position, p, v.data());
        for (int q = 0; q < p.bars; ++q)
        {
            const float tall = juce::jmax (1.0f, p.high * v[(size_t) q]);
            g.setColour (c.withAlpha (0.45f + 0.5f * v[(size_t) q]));
            g.fillRoundedRectangle (p.left + p.step * (float) q, p.foot - tall, p.wide, tall, juce::jmin (1.3f, tall * 0.5f));
        }
        return;
    }
    for (int t = deep ? 6 : 0; t >= 0; t -= 2)
    {
        // behind stand the frames that come next (turning back at the end of the spectrum)
        float at = position + 0.045f * (float) t;
        if (at > 1.0f) at = 2.0f - at;
        readFrame (s, at, p, v.data());
        const float foot = p.foot - 5.0f * (float) t, high = p.high * (1.0f - 0.05f * (float) t), thick = t == 0 ? p.wide : 1.0f;
        g.setColour (t == 0 ? c.interpolatedWith (juce::Colours::white, 0.38f).withAlpha (0.95f) : c.withAlpha (0.34f - 0.035f * (float) t));
        juce::RectangleList<float> thin;
        for (int q = 0; q < p.bars; ++q)
        {
            const float x = p.left + p.step * (float) q + 2.5f * (float) t, tall = high * v[(size_t) q];
            if (t == 0) g.fillRoundedRectangle (x - 0.5f * thick, foot - tall - 0.5f * thick, thick, tall + thick, 0.5f * thick);
            else if (tall > 0.5f) thin.addWithoutMerging ({ x - 0.5f, foot - tall, 1.0f, tall });
        }
        g.fillRectList (thin);
    }
}

void SpectrumPicture::drawStill (const Spectrum& s, const Place& p, const Bars& heard, float position, bool deep, juce::Colour c)
{
    std::array<float, (size_t) kMostBars> v;
    const bool large = kind == Kind::large;
    for (int t = large && deep ? 6 : 0; t >= 0; t -= 2)
    {
        float at = position + 0.045f * (float) t;
        if (at > 1.0f) at = 2.0f - at;
        readFrame (s, at, p, v.data());
        const float foot = p.foot - 5.0f * (float) t, high = p.high * (1.0f - 0.05f * (float) t);
        for (int q = 0; q < p.bars; ++q)
        {
            const float x = p.left + p.step * (float) q + 2.5f * (float) t, tall = high * v[(size_t) q], light = juce::jlimit (0.0f, 1.0f, heard.height[(size_t) q] / juce::jmax (0.05f, v[(size_t) q]));
            if (! large) canvas.bar (x + 0.5f * p.wide, foot - juce::jmax (1.0f, tall), foot, p.wide, c.withAlpha ((0.45f + 0.5f * v[(size_t) q]) * (1.0f - 0.3f * light)));
            else if (t > 0) { if (tall > 0.5f) canvas.bar (x, foot - tall, foot, 1.0f, c.withAlpha ((0.34f - 0.035f * (float) t) * (1.0f - 0.3f * light))); }
            else canvas.bar (x, foot - tall - 0.5f * p.wide, foot + 0.5f * p.wide, p.wide, c.interpolatedWith (juce::Colours::white, 0.38f * (1.0f - light)).withAlpha (0.95f * (1.0f - 0.2f * light)));
        }
    }
}

void SpectrumPicture::paintLive (const Spectrum& s, const LiveSound& live, const Place& p, float position, bool deep, juce::Colour c)
{
    const bool large = kind == Kind::large;
    const float middle = large ? 0.0f : 0.5f * p.wide, end = large ? 0.5f * p.wide : 0.0f;          // of a bar: from its place, and how far its round end sticks out
    const auto now = hear (s, live), before = hear (s, live, 0.05);
    drawStill (s, p, now, position, deep, c);
    if (large && deep)
        for (int t = 6; t > 0; t -= 2)
        {
            const auto then = hear (s, live, 0.05 * t);
            const float foot = p.foot - 5.0f * (float) t, high = p.high * (1.0f - 0.05f * (float) t);
            for (int q = 0; q < p.bars; ++q)
                if (const float x = then.height[(size_t) q], tall = high * x; tall > 0.5f)
                    canvas.bar (p.left + p.step * (float) q + 2.5f * (float) t, foot - tall, foot, 1.0f, c.interpolatedWith (juce::Colours::white, 0.35f * x).withAlpha ((0.35f + 0.6f * x) * (1.0f - 0.1f * (float) t)));
        }
    for (int q = 0; q < p.bars; ++q)
    {
        const float a = now.height[(size_t) q], rise = juce::jlimit (0.0f, 1.0f, 2.5f * (a - before.height[(size_t) q])), tall = p.high * a, x = p.left + middle + p.step * (float) q;
        if (tall < 0.25f) continue;
        const float top = p.foot - tall;
        if (large) canvas.light (x, top, 7.0f + 4.0f * a + 4.0f * rise, c.withAlpha (juce::jmin (1.0f, 0.75f * a + 0.4f * rise)));
        canvas.bar (x, top - end, p.foot + end, p.wide, c.interpolatedWith (juce::Colours::white, juce::jmin (0.95f, 0.7f + 0.2f * a + 0.2f * rise)).withAlpha (juce::jmin (1.0f, 0.75f + 0.5f * a)));
    }
}

} // namespace stsynth
