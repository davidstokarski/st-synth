#include "RecordingPicture.h"

namespace stsynth
{

namespace
{
    /** How strong a grain is drawn. It is one of many, and its voice one of several: at -15 dB it is as good as loud. */
    float seen (float loudness) noexcept { const float x = 2.2f * loudness; return x / std::cbrt (1.0f + x * x * x); }
}

void Waveform::read (const SampleData& d, int points)
{
    up.assign ((size_t) points + 1, 0.0f);
    down = up;
    const int length = d.length(), channels = d.audio.getNumChannels();
    float most = 1.0e-5f;
    for (int i = 0; i <= points && length > 0; ++i)
    {
        const auto from = (juce::int64) length * juce::jmax (0, 2 * i - 1) / (2 * points), to = juce::jmin ((juce::int64) length, (juce::int64) length * (2 * i + 1) / (2 * points));
        // of a long recording a few stretches of each part are enough
        constexpr int stretch = 256, pieces = 16;
        const auto stride = juce::jmax ((juce::int64) stretch, (to - from) / pieces);
        for (auto at = from; at < juce::jmax (to, from + 1); at += stride)
            for (int c = 0; c < channels; ++c)
            {
                const auto range = juce::FloatVectorOperations::findMinAndMax (d.audio.getReadPointer (c, (int) juce::jmin (at, (juce::int64) length - 1)), (int) juce::jlimit ((juce::int64) 1, (juce::int64) stretch, juce::jmin (to, (juce::int64) length) - at));
                up[(size_t) i] = juce::jmax (up[(size_t) i], range.getEnd());
                down[(size_t) i] = juce::jmax (down[(size_t) i], -range.getStart());
            }
        most = juce::jmax (most, up[(size_t) i], down[(size_t) i]);
    }
    for (auto* v : { &up, &down }) for (auto& x : *v) x /= most;
}

//==============================================================================
RecordingPicture::RecordingPicture (Kind k) : kind (k) { rest(); }
void RecordingPicture::forget() { wave = {}; rest(); }
void RecordingPicture::rest() noexcept
{
    presence = {};
    crowd = 1.0f;
    lit.assign ((size_t) points() + 1, 0.0f);
    trail = lit;
    before.fill (-1.0f);
    voiced.fill (0.0f);
}
void RecordingPicture::read (const SampleData& d) { if (wave.up.empty()) wave.read (d, points()); }

juce::Rectangle<float> RecordingPicture::placeOfWave (float w, float h) const noexcept
{
    return kind == Kind::large ? juce::Rectangle<float> (4.0f, 4.0f, w - 24.0f, h - 6.0f) : kind == Kind::card ? juce::Rectangle<float> (4.0f, 4.0f, w - 8.0f, h - 8.0f) : juce::Rectangle<float> (4.0f, 12.0f, w - 8.0f, h - 10.0f);
}

void RecordingPicture::paintStill (juce::Graphics& g, const SampleData& d, float w, float h, juce::Colour c)
{
    read (d);
    paintWave (g, placeOfWave (w, h), c, false);
}

void RecordingPicture::paintWave (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c, bool live) const
{
    const int n = (int) wave.up.size() - 1;
    if (n < 1) return;
    juce::Path top, bottom;
    auto x = [&] (int i) { return r.getX() + r.getWidth() * (float) i / (float) n; };
    const float middle = r.getCentreY(), tall = r.getHeight() * 0.42f;
    // what is lit is higher as well, the loudest places least: there is not much more room
    const float room = kind == Kind::strip ? 1.02f : 1.17f;
    auto height = [&] (const std::vector<float>& v, int i) { const float a = v[(size_t) i]; return live ? a + lit[(size_t) i] * (0.09f + a) * (room - a) * 0.95f : a; };
    // but not into the text: under it the outline comes up to it at most, softly
    auto above = [&] (int i)
    {
        const float still = tall * wave.up[(size_t) i], full = tall * height (wave.up, i), free = juce::jlimit (0.0f, 1.0f, (x (i) - 148.0f) / 30.0f);
        if (kind != Kind::large || free >= 1.0f) return full;
        const float left = juce::jmax (0.01f, middle - 26.0f - still), low = still - left * std::expm1 (-(full - still) / left);
        return low + free * (full - low);
    };
    for (int i = 0; i <= n; ++i)
    {
        const float a = live ? middle - above (i) : middle - tall * wave.up[(size_t) i], b = middle + tall * height (wave.down, i);
        if (i == 0) { top.startNewSubPath (x (i), a); bottom.startNewSubPath (x (i), b); }
        else        { top.lineTo (x (i), a); bottom.lineTo (x (i), b); }
    }
    auto area = top;
    for (int i = n; i >= 0; --i) area.lineTo (x (i), middle + tall * height (wave.down, i));
    area.closeSubPath();
    auto fill = [&] (auto&& colourAt)
    {
        if (! live) { g.setColour (colourAt (0.0f)); return; }
        juce::ColourGradient along (colourAt (lit.front()), r.getX(), 0.0f, colourAt (lit.back()), r.getRight(), 0.0f, false);
        for (int i = 2; i < n - 1; i += 2) along.addColour ((double) i / n, colourAt (lit[(size_t) i]));
        g.setGradientFill (along);
    };
    fill ([c] (float light) { return c.withAlpha (0.32f + 0.36f * light); });
    g.fillPath (area);
    fill ([c] (float light) { return c.interpolatedWith (juce::Colours::white, 0.75f * light); });
    const juce::PathStrokeType pen (1.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    g.strokePath (top, pen);
    g.strokePath (bottom, pen);
}

//==============================================================================
/** Light on the outline around a place, `reach` in parts of its width. */
void RecordingPicture::shine (float place, float amount, float reach) noexcept
{
    const float n = (float) (lit.size() - 1), middle = place * n, unit = 1.0f / juce::jmax (1.5f, reach * n);
    const int from = juce::jmax (0, (int) std::ceil (middle - 2.5f / unit)), to = juce::jmin ((int) n, (int) (middle + 2.5f / unit));
    for (int i = from; i <= to; ++i)
    {
        const float x = ((float) i - middle) * unit, y = amount * std::exp (-0.9f * x * x);
        auto& l = lit[(size_t) i];
        l += y - l * y;                                                     // many of them never add up to more than 1
    }
}
float RecordingPicture::getLight (float place) const noexcept
{
    const float at = juce::jlimit (0.0f, 1.0f, place) * (float) (lit.size() - 1);
    const auto a = (size_t) at, b = juce::jmin (lit.size() - 1, a + 1);
    return lit[a] + (at - (float) a) * (lit[b] - lit[a]);
}

void RecordingPicture::updateGrains (const LiveSound& s, const SampleData& d, double dt)
{
    read (d);
    float sum = 0.0f;
    for (int i = 0; i < s.getNumGrains(); ++i) sum += seen (s.getGrains()[i].loudness);
    crowd += (1.0f / std::sqrt (1.0f + juce::jmax (0.0f, sum - 5.0f) / 7.0f) - crowd) * (float) -std::expm1 (-dt / 0.15);
    std::fill (lit.begin(), lit.end(), 0.0f);
    for (int i = 0; i < s.getNumGrains(); ++i) { const auto& g = s.getGrains()[i]; shine (g.place, 0.85f * seen (g.loudness) * crowd, 0.03f); }
}

void RecordingPicture::paintSpray (juce::Graphics& g, const Grains& look, float w, float h, Colours c) const
{
    const auto r = placeOfWave (w, h);
    const float reach = 0.5f * look.spray * look.spray;                                     // as the voice spreads them
    const float a = r.getX() + r.getWidth() * juce::jmax (0.0f, look.position - reach), b = r.getX() + r.getWidth() * juce::jmin (1.0f, look.position + reach);
    g.setColour (c.source.withAlpha (0.14f));
    g.fillRect (a, 0.0f, b - a, h);
    g.setColour (c.source.withAlpha (0.7f));
    g.fillRect (a - 0.5f, 0.0f, 1.0f, h);
    g.fillRect (b - 0.5f, 0.0f, 1.0f, h);
}
void RecordingPicture::paintScan (juce::Graphics& g, const Grains& look, float w, float h, Colours c) const
{
    const auto r = placeOfWave (w, h);
    g.setColour (c.mark);
    g.fillRect (r.getX() + r.getWidth() * look.position - 0.75f, 0.0f, 1.5f, h);
}

void RecordingPicture::paintGrains (juce::Graphics& g, const SampleData& d, const Grains& look, float w, float h, Colours c)
{
    auto marks = [&] (juce::Graphics& to)
    {
        if (kind == Kind::strip) to.reduceClipRegion (0, 15, (int) w, (int) h);
        paintSpray (to, look, w, h, c);
        paintScan (to, look, w, h, c);
    };
    if (presence.get() < 1.0f) { const juce::Graphics::ScopedSaveState saved (g); marks (g); }
    if (presence.get() <= 0.0f) return;
    canvas.begin (g, w, h);
    canvas.draw ([&] (juce::Graphics& p) { read (d); paintWave (p, placeOfWave (w, h), c.source, true); marks (p); });
    canvas.end (g, presence.get());
}

//==============================================================================
void RecordingPicture::updatePlaces (const LiveSound& s, const SampleData& d, const Places& now, const std::array<float, kMaxVoices>& level, double dt)
{
    read (d);
    // what is heard is the sum of all; each voice has its part of it by its envelope and by how loud the recording is where it reads
    const int n = points();
    auto lightOf = [] (float power) { return Presence::heightOf (LiveSound::scale (power)); };
    std::array<float, kMaxVoices> part {};
    float all = 0.0f;
    for (size_t v = 0; v < kMaxVoices; ++v)
        if (now.at[v] >= 0.0f)
        {
            const auto i = (size_t) juce::jlimit (0, n, juce::roundToInt (now.at[v] * (float) n));
            const float x = juce::jmax (1.0e-4f, level[v]) * juce::jmax (0.01f, wave.up[i], wave.down[i]);
            all += part[v] = x * x;
        }
    constexpr int most = 200;
    std::array<float, most> power;                      // of the last Presence::kWay seconds
    jassert (n < most);
    for (int i = 0; i <= n; ++i) power[(size_t) i] = LiveSound::powerOf (s.getLoudness (Presence::kWay * i / n));
    if (s.getNote() != std::exchange (note, s.getNote()) && now.newest >= 0) since[(size_t) now.newest] = -dt;       // also in a voice that was taken from another note
    const float fade = (float) std::exp (-dt / 0.3), least = (float) std::exp (-dt / 0.1);
    const auto shown = lit;
    for (float& x : trail) x *= fade;
    for (size_t v = 0; v < kMaxVoices; ++v)
    {
        const float at = now.at[v], was = std::exchange (before[v], at);
        since[v] = at >= 0.0f && was >= 0.0f ? since[v] + dt : 0.0;
        voiced[v] = at >= 0.0f ? lightOf (power[0] * part[v] / all) : 0.0f;
        if (at < 0.0f || was < 0.0f || std::abs (at - was) > 0.08f) continue;                           // it has just begun, or jumped back in its loop
        const float lo = juce::jmin (at, was) * (float) n, hi = juce::jmax (at, was) * (float) n;
        for (int i = juce::jmax (0, (int) std::ceil (lo)); i <= juce::jmin (n, (int) hi); ++i) trail[(size_t) i] = juce::jmax (trail[(size_t) i], voiced[v]);
    }
    for (size_t i = 0; i < lit.size(); ++i) lit[i] = 0.6f * trail[i];
    for (size_t v = 0; v < kMaxVoices; ++v)
    {
        if (now.at[v] < 0.0f) continue;
        const float place = now.at[v] * (float) n, front = (float) ((since[v] + dt) / Presence::kWay) * (float) n;
        for (int i = 0; i <= n; ++i)
        {
            const float away = std::abs ((float) i - place), reached = juce::jlimit (0.0f, 1.0f, (front - away) * 0.15f);
            if (reached <= 0.0f) continue;
            const float loud = lightOf (power[(size_t) juce::jmin (n, juce::roundToInt (away))] * part[v] / all);
            auto& l = lit[(size_t) i];
            l += (1.0f - l) * 0.85f * loud * reached * std::exp (-4.0f * away / (float) n);
        }
        if (voiced[v] > 0.0f) shine (now.at[v], voiced[v], 0.02f);
    }
    for (size_t i = 0; i < lit.size(); ++i) lit[i] = juce::jmax (lit[i], least * shown[i]);             // a voice may end at once, its light does not
}

/** What the settings leave out lies in the dark, wherever a single note begins; the loop is marked. */
void RecordingPicture::paintRange (juce::Graphics& g, const Places& p, float w, float h, Colours c) const
{
    const auto r = placeOfWave (w, h);
    auto x = [&] (float place) { return r.getX() + r.getWidth() * juce::jlimit (0.0f, 1.0f, place); };
    g.setColour (st::Theme::get().silkWell.withAlpha (0.6f));
    if (p.set > 0.002f) g.fillRect (0.0f, above(), x (p.set), h);
    if (p.end < 0.998f) g.fillRect (x (p.end), above(), w - x (p.end), h);
    if (! p.looped) return;
    const float a = x (p.loopFrom), b = x (p.loopTo);
    g.setColour (c.source.withAlpha (0.12f));
    g.fillRect (a, above(), b - a, h);
    g.setColour (c.source.withAlpha (0.7f));
    g.fillRect (a - 0.5f, above(), 1.0f, h);
    g.fillRect (b - 0.5f, above(), 1.0f, h);
}

void RecordingPicture::paintPlaces (juce::Graphics& g, const SampleData& d, const Places& p, float w, float h, Colours c)
{
    const auto r = placeOfWave (w, h);
    auto x = [&] (float place) { return r.getX() + r.getWidth() * juce::jlimit (0.0f, 1.0f, place); };
    const float top = kind == Kind::strip ? 19.0f : kind == Kind::large ? 25.0f : 8.0f, tall = h - top - (kind == Kind::strip ? 5.0f : 8.0f);
    // a place that is read is seen even where the recording is silent; the louder, the brighter
    auto weight = [&] (size_t v) { return presence.getHold() * ((int) v == p.newest ? 1.0f : 0.6f); };
    auto halo = [&] (size_t v) { return juce::jmin (1.0f, 0.1f + 0.5f * voiced[v]) * weight (v); };
    auto line = [&] (size_t v) { return juce::jmin (1.0f, 0.3f + 0.9f * voiced[v]) * weight (v); };
    auto start = [&] (juce::Graphics& to)
    {
        to.setColour (c.mark);
        to.fillRoundedRectangle (x (p.position) - 0.65f, top - 0.65f, 1.3f, tall + 1.3f, 0.65f);
    };
    if (presence.get() < 1.0f)
    {
        paintRange (g, p, w, h, c);
        for (size_t v = 0; v < kMaxVoices; ++v)
        {
            if (p.at[v] < 0.0f) continue;
            g.setColour (c.source.withAlpha (halo (v)));
            g.fillRoundedRectangle (x (p.at[v]) - 2.5f, top, 5.0f, tall, 2.5f);
            g.setColour (c.mark.withAlpha (line (v)));
            g.fillRect (x (p.at[v]) - 0.5f, top, 1.0f, tall);
        }
        start (g);
    }
    if (presence.get() <= 0.0f) return;

    canvas.begin (g, w, h);
    canvas.draw ([&] (juce::Graphics& q) { read (d); paintWave (q, r, c.source, true); paintRange (q, p, w, h, c); });
    for (size_t v = 0; v < kMaxVoices; ++v)
    {
        if (p.at[v] < 0.0f) continue;
        canvas.bar (x (p.at[v]), top, top + tall, 5.0f, c.source.withAlpha (halo (v)));
        canvas.bar (x (p.at[v]), top, top + tall, 1.0f, c.mark.withAlpha (line (v)));
    }
    canvas.draw (start);
    canvas.end (g, presence.get());
}

} // namespace stsynth
