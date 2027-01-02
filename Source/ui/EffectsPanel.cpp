#include "ModBinder.h"
#include "Panels.h"
#include "../dsp/Effects.h"
#include "../dsp/FxParts.h"

/*  The effects: eight tiles in the order they are heard in, and the settings of each. The pictures are drawn from the values as they
    are heard, modulation included, and move only while something sounds. */

namespace stsynth
{
using namespace style;

namespace
{

constexpr int numValues = 7;                    // at most, of one effect
struct Span { target::FxT first; int count; int main; };        // main: what the bar of the tile sets, -1 = see EqStrength
constexpr std::array<Span, (size_t) kNumFx> spans { {
    { target::driveAmount, 3, 2 }, { target::chorusRate, 4, 3 }, { target::phaserRate, 5, 4 }, { target::delayTime, 6, 4 },
    { target::reverbDecay, 6, 4 }, { target::eqLowGain, 7, -1 }, { target::compAmount, 4, 3 }, { target::widthWidth, 2, 0 } } };
const Span& spanOf (Fx f) { return spans[(size_t) f]; }
/** Target of the k-th value of an effect. */
int targetOf (Fx f, int k) { return target::fx ((target::FxT) (spanOf (f).first + k)); }
juce::String nameOf (Fx f) { static const auto names = fxNames(); return names[(int) f]; }
juce::String popoverKey (Fx f) { return "fx" + juce::String ((int) f); }
bool hasTypes (Fx f) { return f == Fx::drive || f == Fx::chorus || f == Fx::delay || f == Fx::reverb; }
juce::Colour lineColour (bool on) { return on ? ivory() : dim().withAlpha (0.74f); }

/** What the picture of an effect shows. Compared to know whether it has to be drawn again. */
struct Scene
{
    bool on = false, lively = false;            // lively: its waves are moving
    int type = 0;                               // DriveType, ChorusType, DelayType or ReverbType
    int division = -1;                          // of the delay; -1 = free time
    std::array<float, numValues> v {};          // plain units, in the order of target::FxT
    std::array<float, 2> moving {};             // where its waves are (0..1 of a turn); reduction of the compressor (dB, above 0)
    int apartMs = 0;                            // delay: from one echo to the next, at the song's tempo
    int tooLongAt = 0;                          // and that tempo (tenths of a bpm) if its division is longer than the line, else 0
    bool operator== (const Scene&) const = default;
};
class SceneReader
{
public:
    SceneReader (StSynthProcessor& p, Fx f) : proc (p), fx (f), on (&p.param (ids::fx (f, "on")))
    {
        for (int k = 0; k < spanOf (f).count; ++k) values[(size_t) k] = &p.param (target::id (targetOf (f, k)));
        if (hasTypes (f)) type = &p.param (ids::fx (f, "type"));
        if (f == Fx::delay) { division = &p.param (ids::fx (f, "div")); sync = &p.param (ids::fx (f, "sync")); }
    }
    Scene read (double dt)
    {
        const auto& heard = proc.engine.feedback;
        Scene s;
        const bool playing = heard.newest.load (std::memory_order_relaxed) >= 0;
        s.on = on->getValue() >= 0.5f;
        if (type != nullptr) s.type = juce::roundToInt (type->convertFrom0to1 (type->getValue()));
        if (sync != nullptr && sync->getValue() >= 0.5f) s.division = juce::roundToInt (division->convertFrom0to1 (division->getValue()));
        for (int k = 0; k < spanOf (fx).count; ++k)
        {
            const float n = playing ? heard.values[(size_t) targetOf (fx, k)].load (std::memory_order_relaxed) : values[(size_t) k]->getValue();
            s.v[(size_t) k] = values[(size_t) k]->convertFrom0to1 (juce::jlimit (0.0f, 1.0f, n));
        }
        if (fx == Fx::chorus || fx == Fx::phaser)
        {
            s.lively = s.on && playing;
            if (s.lively) turn += dt * (double) s.v[0];
            turn -= std::floor (turn);
            s.moving[0] = (float) turn;
        }
        if (fx == Fx::delay)
        {
            const double bpm = proc.getTempo(), beats = divisionBeats (s.division), seconds = fx::delaySeconds (s.division >= 0, beats, bpm, (double) s.v[0]);
            s.apartMs = juce::roundToInt (1000.0 * seconds);
            if (s.division >= 0 && seconds < 0.99 * beats * 60.0 / bpm) s.tooLongAt = juce::roundToInt (10.0 * bpm);
        }
        // in steps of a twentieth of a dB: finer than the picture can show
        if (fx == Fx::comp && s.on) s.moving[1] = 0.05f * std::round (20.0f * juce::jmax (0.0f, -proc.engine.getCompGainDb()));
        return s;
    }
private:
    StSynthProcessor& proc;
    const Fx fx;
    juce::RangedAudioParameter* on;
    juce::RangedAudioParameter* type = nullptr;
    juce::RangedAudioParameter* division = nullptr;
    juce::RangedAudioParameter* sync = nullptr;
    std::array<juce::RangedAudioParameter*, numValues> values {};
    double turn = 0.0;
};

//==============================================================================
// Pictures. Each fills a dark display of any size; `u` is the design's pixel (the tiles are 54 x 40 of them).
void stroke (juce::Graphics& g, const juce::Path& p, float width) { g.strokePath (p, juce::PathStrokeType (width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)); }
template <typename Y> juce::Path plot (float x0, float x1, int steps, Y&& y)
{
    juce::Path p;
    for (int i = 0; i <= steps; ++i)
    {
        const float t = (float) i / (float) steps, x = x0 + (x1 - x0) * t;
        if (i == 0) p.startNewSubPath (x, y (t)); else p.lineTo (x, y (t));
    }
    return p;
}

/** A tone as the chosen curve leaves it, over two paler ones that were driven less. */
void drawDriven (juce::Graphics& g, juce::Rectangle<float> r, const Scene& s, float u)
{
    const auto type = (DriveType) s.type;
    const float amount = s.v[0] * 0.01f, middle = r.getCentreY(), height = r.getHeight() * 0.33f, left = r.getX() + 7.0f * u, right = r.getRight() - 7.0f * u;
    const float cycles = juce::jmax (2.0f, (right - left) / (24.0f * u)), c = juce::MathConstants<float>::twoPi * cycles;
    const int steps = juce::roundToInt (juce::jmin (260.0f, 36.0f * cycles));
    for (int copy = 2; copy >= 0; --copy)
    {
        const float a = amount * (1.0f - 0.25f * (float) copy);
        float top = 0.05f;
        for (int i = 0; i <= 40; ++i) top = juce::jmax (top, std::abs (Effects::driveCurve (type, a, (float) i * 0.05f - 1.0f)));
        const float h = height * (1.0f - 0.2f * (float) copy) / top;
        const auto line = plot (left, right, steps, [&] (float t) { return middle - h * Effects::driveCurve (type, a, std::sin (c * t)); });
        g.setColour (lineColour (s.on).withMultipliedAlpha (copy == 0 ? 1.0f : 0.4f - 0.07f * (float) copy));
        stroke (g, line, (copy == 0 ? 1.5f : 0.8f) * juce::jmin (1.3f, u));
    }
}
/** The curve itself: what goes in from left to right, what comes out upwards. */
void drawTransfer (juce::Graphics& g, juce::Rectangle<float> r, const Scene& s)
{
    const auto type = (DriveType) s.type;
    const float amount = s.v[0] * 0.01f, mix = s.v[2] * 0.01f;
    st::paint::fadedLine (g, { r.getCentreX(), r.getY() + 4.0f }, { r.getCentreX(), r.getBottom() - 4.0f }, juce::Colours::white.withAlpha (0.12f));
    st::paint::fadedLine (g, { r.getX() + 4.0f, r.getCentreY() }, { r.getRight() - 4.0f, r.getCentreY() }, juce::Colours::white.withAlpha (0.12f));
    float top = 0.05f;
    for (int i = 0; i <= 80; ++i) top = juce::jmax (top, std::abs (Effects::driveCurve (type, amount, (float) i * 0.025f - 1.0f)));
    const float w = r.getWidth() * 0.5f - 10.0f, h = r.getHeight() * 0.5f - 12.0f;
    auto y = [&] (float x, float wet) { return r.getCentreY() - h * (x + wet * (Effects::driveCurve (type, amount, x) / top - x)); };
    const float x0 = r.getCentreX() - w, x1 = r.getCentreX() + w;
    g.setColour (lineColour (s.on).withMultipliedAlpha (0.35f));
    stroke (g, plot (x0, x1, 2, [&] (float t) { return y (2.0f * t - 1.0f, 0.0f); }), 0.9f);
    g.setColour (lineColour (s.on));
    stroke (g, plot (x0, x1, 200, [&] (float t) { return y (2.0f * t - 1.0f, mix); }), 1.8f);
}
/** The dry sound and its copies. Ensemble: as many as are mixed in, as far apart as they are bent. Dimension: a still wave between pairs
    that lie above and below it like the edges of a thick pane. Vintage: two soft copies, one coming while the other goes. */
void drawChorus (juce::Graphics& g, juce::Rectangle<float> r, const Scene& s, float u)
{
    const auto type = (ChorusType) s.type;
    const float depth = s.v[1] * 0.01f, delay = s.v[2], mix = s.v[3] * 0.01f, turn = s.moving[0];
    const float left = r.getX() + 7.0f * u, right = r.getRight() - 7.0f * u, middle = r.getCentreY(), height = r.getHeight() * 0.27f;
    const float cycles = juce::jmax (1.0f, 0.5f * (right - left) / (40.0f * u)), c = juce::MathConstants<float>::twoPi * cycles;
    const float thin = 0.9f * juce::jmin (1.4f, u), full = 1.5f * juce::jmin (1.4f, u);
    const auto colour = lineColour (s.on);
    auto wave = [&] (float tall, float lift, float late) { return plot (left, right, juce::roundToInt (32.0f * cycles), [&] (float t) { return middle + lift - tall * height * std::sin (c * (t - late)); }); };
    if (type == ChorusType::dimension)
    {
        const int pairs = mix > 0.0f ? 1 + juce::roundToInt (3.0f * mix) : 0;
        const float swing = std::sin (juce::MathConstants<float>::twoPi * turn), late = delay * 0.0022f / cycles;
        for (int i = pairs; i > 0; --i)
        {
            const float lift = (float) i * (1.1f + 0.9f * depth) * u, sway = 0.22f * depth * swing, place = (float) i / (float) pairs;
            g.setColour (colour.withMultipliedAlpha (0.85f - 0.6f * place));
            stroke (g, wave (0.8f, -lift * (1.0f + sway), -late * place), thin);
            stroke (g, wave (0.8f,  lift * (1.0f - sway),  late * place), thin);
        }
        g.setColour (colour);
        stroke (g, wave (0.8f, 0.0f, 0.0f), full);
        return;
    }
    if (type == ChorusType::vintage)
    {
        const float swing = std::sin (juce::MathConstants<float>::twoPi * (turn + 0.12f)), strength = juce::jmin (1.0f, 1.6f * mix);
        for (float side : { -1.0f, 1.0f })
        {
            const auto copy = wave (0.86f, side * 1.6f * u * depth, (0.004f * delay + 0.13f * depth * (1.0f + side * swing)) / cycles);
            g.setColour (colour.withMultipliedAlpha (0.2f * strength));
            stroke (g, copy, 4.2f * juce::jmin (1.6f, u));
            g.setColour (colour.withMultipliedAlpha (0.5f * strength));
            stroke (g, copy, 1.3f * thin);
        }
        g.setColour (colour);
        stroke (g, wave (1.0f, 0.0f, 0.0f), full);
        return;
    }
    const int waves = 1 + juce::roundToInt (juce::jmax (mix > 0.0f ? 1.0f : 0.0f, mix * 6.0f));
    juce::Path pale;
    for (int i = 0; i < waves; ++i)
    {
        const float place = waves == 1 ? 0.0f : (float) i / (float) (waves - 1) * 2.0f - 1.0f;                 // -1..1
        const float swing = s.lively || turn > 0.0f ? std::cos (juce::MathConstants<float>::twoPi * (turn + 0.12f * (float) i)) : 1.0f;
        const float lift = place * 7.5f * u * depth * (0.55f + 0.45f * swing), late = place * (delay * 0.003f + depth * 0.05f * (1.0f - swing)) / cycles;
        for (int copy = 1; copy <= 3; ++copy) pale.addPath (wave (1.0f - 0.22f * (float) copy, lift, late));
        const bool main = i == waves / 2;
        g.setColour (colour.withMultipliedAlpha (main ? 1.0f : 0.92f));
        stroke (g, wave (1.0f, lift, late), main ? full : thin);
    }
    g.setColour (colour.withMultipliedAlpha (0.24f));
    stroke (g, pale, 0.8f);
}
/** Waves that slide against each other: closer together around a high centre, taller with depth. */
void drawPhaser (juce::Graphics& g, juce::Rectangle<float> r, const Scene& s, float u)
{
    const float depth = s.v[1] * 0.01f, mix = s.v[4] * 0.01f, back = s.v[3] * 0.01f;
    const int waves = 1 + juce::roundToInt (juce::jmax (mix > 0.0f ? 1.0f : 0.0f, mix * 4.0f));
    const float left = r.getX() + 7.0f * u, right = r.getRight() - 7.0f * u, height = juce::jmin (15.0f * depth + 1.0f, 13.5f) * u;
    const float c = 0.16f / u * (right - left) * std::pow (s.v[2] / 800.0f, 0.25f);
    for (int i = waves - 1; i >= 0; --i)
    {
        const float shift = 0.7f * (float) i * (1.0f + back * 0.5f) + juce::MathConstants<float>::twoPi * s.moving[0] * (i % 2 == 0 ? 1.0f : -1.0f);
        g.setColour (lineColour (s.on).withMultipliedAlpha (juce::jmax (0.2f, 1.0f - 0.3f * (float) i)));
        stroke (g, plot (left, right, juce::roundToInt (juce::jlimit (28.0f, 220.0f, c * 5.0f)), [&] (float t) { return r.getCentreY() + height * std::sin (c * t + shift); }), (i == 0 ? 1.5f : 0.9f) * juce::jmin (1.4f, u));
    }
}
/** What there is to say about a division that does not fit into the line. */
juce::String tooLong (const Scene& s) { return s.tooLongAt > 0 ? "Too long at " + tidy (juce::String (0.1 * s.tooLongAt, 1)) + " bpm: an echo comes every " + timeText ((float) s.apartMs) : juce::String(); }
/** What ducking leaves of an effect `after` the sound it stands behind (1: about as long as it takes to come forward again). */
float ducked (float percent, float after) { return 1.0f - 0.008f * percent * std::exp (-after); }
/** The echoes one after the other: feedback says how fast they fade, time how far apart they are. With `sides`, those that go to the
    right hang below the middle. Clean: each like the one before. Tape: softer each time. Bucket: in slices, the outer ones lost first.
    Cloud: wider and paler until they run into each other. */
void drawDelay (juce::Graphics& g, juce::Rectangle<float> r, const Scene& s, float u, bool sides)
{
    const auto type = (DelayType) s.type;
    const float back = s.v[1] * 0.01f, width = s.v[3] * 0.01f, line = 2.5f * juce::jmin (1.3f, u);
    const float apart = juce::jlimit (4.5f, 16.0f, 9.0f * std::pow ((float) s.apartMs / 375.0f, 0.35f)) * u;
    const float base = sides ? r.getCentreY() : r.getBottom() - 8.0f * u, full = sides ? r.getHeight() * 0.36f : 24.0f * u;
    float x = r.getX() + 9.0f * u;
    for (int i = 0; x < r.getRight() - 8.0f * u; ++i, x += apart)
    {
        const float size = back > 0.0f || i == 0 ? std::pow (juce::jmax (0.001f, back), 0.42f * (float) i) : 0.0f;
        if (full * size < 0.7f) break;
        const float h = full * size * ducked (s.v[5], 0.8f * (float) i), worn = 1.0f - std::pow (0.7f, (float) i);     // worn: 0..1, by going round
        const float up = ! sides ? h : h * (i % 2 == 0 ? 1.0f : 1.0f - width), down = ! sides ? 0.0f : h * (i % 2 == 1 ? 1.0f : 1.0f - width);
        const float shown = juce::jmax (0.18f, 1.0f - (sides ? 0.07f : 0.16f) * (float) i);
        const auto colour = lineColour (s.on).withMultipliedAlpha (shown);
        // `core`: how much of its width is as bright as its middle
        auto soft = [&] (float wide, float core, float strength)
        {
            const juce::Rectangle<float> area (x - 0.5f * wide, base - up - 0.5f * line, wide, up + down + line);
            juce::ColourGradient across (colour.withMultipliedAlpha (0.0f), area.getX(), 0.0f, colour.withMultipliedAlpha (0.0f), area.getRight(), 0.0f, false);
            across.addColour (0.5 - 0.5 * core, colour.withMultipliedAlpha (strength));
            across.addColour (0.5 + 0.5 * core, colour.withMultipliedAlpha (strength));
            g.setGradientFill (across);
            g.fillRoundedRectangle (area, 0.5f * juce::jmin (wide, area.getHeight()));
        };
        if (type == DelayType::bucket)
        {
            const float slice = 3.4f * juce::jmin (1.3f, u), tall = juce::jmax (1.0f, up, down);
            for (float y = -std::floor (up / slice) * slice; y <= down; y += slice)
            {
                g.setColour (colour.withMultipliedAlpha (1.0f - 0.75f * worn * std::abs (y) / tall));
                g.fillRoundedRectangle (juce::Rectangle<float> (line * 1.12f, slice * 0.6f).withCentre ({ x, base + y }), 0.7f * juce::jmin (1.3f, u));
            }
        }
        else if (type == DelayType::clean || i == 0)
        {
            juce::Path p;
            p.startNewSubPath (x, base - up);
            p.lineTo (x, base + down);
            g.setColour (colour);
            stroke (g, p, line);
        }
        else if (type == DelayType::cloud) soft (juce::jmin (1.7f * apart, line * (1.4f + 6.5f * worn)), 0.35f * (1.0f - worn), 1.0f - 0.35f * worn);
        else soft (line * (1.1f + 1.6f * worn), 0.62f - 0.5f * worn, 1.0f - 0.12f * worn);
    }
}
/** Halo: a bright ring at a distance from the sound, paler ones behind it. Nebula: long rings, each turned a little further, so that they
    gather into arms. */
void drawGlow (juce::Graphics& g, juce::Rectangle<float> r, const Scene& s, float u, float apart, float fade, float line)
{
    const bool halo = (ReverbType) s.type == ReverbType::halo;
    const auto from = r.getCentre(), room = juce::Point<float> (0.5f * r.getWidth() - 3.0f * u, 0.5f * r.getHeight() - 2.5f * u);
    const auto colour = lineColour (s.on);
    const float first = halo ? (4.5f + 0.055f * s.v[1]) * u : 2.6f * u, step = halo ? 1.9f * u : 0.5f * apart;
    const float last = halo ? room.y : juce::jmin (1.3f * room.y, room.x / 1.35f);
    for (int i = 0; i < 24; ++i)
    {
        const float radius = first + step * (float) i, far = radius / room.y;
        const float kept = std::pow (juce::jmax (0.0f, 1.0f - fade), (halo ? 1.8f : 0.7f) * (float) i) * ducked (s.v[5], 0.35f * (float) i), a = kept * (halo ? (i == 0 ? 1.0f : 0.55f) : 1.0f - 0.5f * far);
        if (a < 0.07f || radius > last) break;
        juce::Path p;
        p.addEllipse (juce::Rectangle<float> (radius * (halo ? 2.0f : 2.7f), radius * (halo ? 2.0f : 1.05f)).withCentre (from));
        if (! halo) p.applyTransform (juce::AffineTransform::rotation (-0.75f + 0.55f * far, from.x, from.y));
        if (halo && i == 0) { g.setColour (colour.withMultipliedAlpha (0.16f * a)); stroke (g, p, 4.5f * line); }
        g.setColour (colour.withMultipliedAlpha (a));
        stroke (g, p, halo && i == 0 ? 1.4f * line : 0.85f * line);
    }
    g.setColour (colour);
    g.fillEllipse (juce::Rectangle<float> (3.0f * u, 3.0f * u).withCentre (from));
}
/** Rings from where the sound is: the larger the room the wider apart, the longer it rings the more of them. */
void drawReverb (juce::Graphics& g, juce::Rectangle<float> r, const Scene& s, float u)
{
    const auto type = (ReverbType) s.type;
    const float apart = (2.5f + 0.05f * s.v[1]) * u, fade = 0.17f * std::pow (2.5f / juce::jmax (0.1f, s.v[0]), 0.7f), line = 1.2f * juce::jmin (1.3f, u);
    if (type == ReverbType::halo || type == ReverbType::nebula) { drawGlow (g, r, s, u, apart, fade, line); return; }
    const juce::Point<float> from (r.getCentreX(), r.getBottom() - 7.0f * u);
    constexpr float open = 65.0f * juce::MathConstants<float>::pi / 180.0f;
    for (int i = 0; i < 24; ++i)
    {
        const float a = 1.0f - fade * (float) i, radius = 4.0f * u + apart * (float) i;
        if (a < 0.12f || radius > from.y - r.getY() - 2.0f * u) break;
        juce::Path p;
        p.addCentredArc (from.x, from.y, radius, radius, 0.0f, -open, open, true);
        g.setColour (lineColour (s.on).withMultipliedAlpha (a * ducked (s.v[5], 0.55f * (float) i)));
        stroke (g, p, line);
    }
}
/** The same room over time: pre-delay, then the tail. */
void drawTail (juce::Graphics& g, juce::Rectangle<float> r, const Scene& s)
{
    const auto type = (ReverbType) s.type;
    const bool swells = type == ReverbType::bloom || type == ReverbType::halo || type == ReverbType::nebula;
    const float decay = s.v[0] * 1000.0f, before = s.v[2], all = juce::jmax (600.0f, before + decay * 1.1f), left = r.getX() + 8.0f, w = r.getWidth() - 16.0f, base = r.getBottom() - 8.0f, h = r.getHeight() - 18.0f;
    const float rise = swells ? 0.06f * decay : 8.0f + 0.6f * s.v[1];
    auto risen = [&] (float ms) { return swells ? 1.0f - 0.85f * std::exp (-ms / rise) : juce::jmin (1.0f, 0.75f + 0.25f * ms / rise); };
    auto xOf = [&] (float ms) { return left + w * ms / all; };
    std::vector<juce::Point<float>> line { { xOf (before), base } };
    for (int i = 0; i <= 60; ++i)
    {
        const float t = (float) i / 60.0f * (all - before);
        line.push_back ({ xOf (before + t), base - h * std::pow (10.0f, -1.5f * t / decay) * risen (t) * ducked (s.v[5], t / (0.14f * decay + 60.0f)) });
    }
    curve (g, line, base, lineColour (s.on), 4, 1.6f, 0.26f);
    g.setColour (lineColour (s.on));
    stroke (g, plot (left, left + 0.01f, 1, [&] (float t) { return base - h * t; }), 1.8f);        // the sound itself
}
Values eqValues (const Scene& s)
{
    Values v {};
    for (int k = 0; k < spanOf (Fx::eq).count; ++k) v[(size_t) targetOf (Fx::eq, k)] = s.v[(size_t) k];
    return v;
}
void drawEq (juce::Graphics& g, juce::Rectangle<float> r, const Scene& s, float u)
{
    const auto v = eqValues (s);
    // small moves are what an EQ is used for: they show, and 18 dB still fit
    auto y = [&] (float t) { return r.getCentreY() - 15.0f * u * std::tanh (Effects::eqResponseDb (v, 30.0f * std::pow (600.0f, t), 48000.0) / 9.0f); };
    g.setColour (lineColour (s.on));
    stroke (g, plot (r.getX() + 6.0f * u, r.getRight() - 6.0f * u, 42, y), 1.6f);
}

/** The compressor's one knob as its curve (the same numbers as in dsp/FxTone.cpp), without the gain that makes up for it. */
struct CompCurve
{
    explicit CompCurve (const Scene& s)
    {
        const float a = s.v[0] * 0.01f;
        threshold = -8.0f - 19.0f * a;
        slope = 1.0f - 1.0f / (1.0f + 6.5f * std::pow (a, 1.4f));
        knee = 14.0f - 6.0f * a;
        mix = s.v[3] * 0.01f;
    }
    float over (float db) const { const float t = juce::jlimit (0.0f, knee, db - threshold + 0.5f * knee); return slope * (t * t / (2.0f * knee) + juce::jmax (db - threshold - 0.5f * knee, 0.0f)); }
    float out (float db) const { return db + juce::Decibels::gainToDecibels (1.0f - mix + mix * juce::Decibels::decibelsToGain (-over (db)), -80.0f); }
    /** The level that is held down by so many dB; nothing held: where it would begin. */
    float levelFor (float reduction) const
    {
        if (reduction < 0.05f || slope < 0.01f) return threshold;
        float lo = threshold - 0.5f * knee, hi = 0.0f;
        for (int i = 0; i < 12; ++i) { const float m = 0.5f * (lo + hi); (over (m) < reduction ? lo : hi) = m; }
        return hi;
    }
    float threshold, slope, knee, mix;
};
void drawComp (juce::Graphics& g, juce::Rectangle<float> r, const Scene& s, float u)
{
    const CompCurve c (s);
    const float left = r.getX() + 8.0f * u, right = r.getRight() - 7.0f * u, base = r.getBottom() - 7.0f * u, perDb = 0.72f * u;
    auto at = [&] (float db) { return juce::Point<float> (left + (right - left) * (db + 40.0f) / 40.0f, base - perDb * (c.out (db) + 40.0f)); };
    g.setColour (lineColour (s.on));
    stroke (g, plot (left, right, 40, [&] (float t) { return at (40.0f * t - 40.0f).y; }), 1.6f);
    g.setColour (s.on ? white() : dim());
    g.fillEllipse (juce::Rectangle<float> (5.0f, 5.0f).withCentre (at (c.levelFor (s.moving[1]))));
}
/** How far it opens, 100 % being a right angle or so; the stem is what stays in the middle. */
void drawWidth (juce::Graphics& g, juce::Rectangle<float> r, const Scene& s, float u, bool stem)
{
    const float w = s.v[0] * 0.01f, angle = juce::degreesToRadians (w <= 1.0f ? 36.5f * w : 36.5f + 20.0f * (w - 1.0f)), sine = std::sin (angle), cosine = std::cos (angle);
    const float low = stem ? 18.0f * std::log (s.v[1] / 20.0f) / std::log (25.0f) * u : 0.0f;
    const juce::Point<float> from (r.getCentreX(), r.getBottom() - 7.0f * u - low);
    const float reach = juce::jmin (28.6f * u, from.y - r.getY() - 3.0f * u) , radius = 18.0f * u * juce::jmin (1.0f, reach / (24.0f * u));
    juce::Path p;
    p.startNewSubPath (from.x - reach * sine, from.y - reach * cosine);
    p.lineTo (from);
    p.lineTo (from.x + reach * sine, from.y - reach * cosine);
    g.setColour (lineColour (s.on));
    stroke (g, p, 1.4f * juce::jmin (1.4f, u));
    if (stem) stroke (g, plot (from.x, from.x + 0.01f, 1, [&] (float t) { return from.y + t * low; }), 2.6f);
    juce::Path span;
    span.addCentredArc (from.x, from.y, radius, radius, 0.0f, -angle, angle, true);
    stroke (g, span, 1.1f * juce::jmin (1.3f, u));
}
void draw (juce::Graphics& g, Fx f, const Scene& s, juce::Rectangle<float> r, float u)
{
    switch (f)
    {
        case Fx::drive:  drawDriven (g, r, s, u); break;
        case Fx::chorus: drawChorus (g, r, s, u); break;
        case Fx::phaser: drawPhaser (g, r, s, u); break;
        case Fx::delay:  drawDelay (g, r, s, u, false); break;
        case Fx::reverb: drawReverb (g, r, s, u); break;
        case Fx::eq:     drawEq (g, r, s, u); break;
        case Fx::comp:   drawComp (g, r, s, u); break;
        case Fx::width:  drawWidth (g, r, s, u, false); break;
    }
}

//==============================================================================
/** Several parameters moved by one drag: one gesture each, one undo step together. (UndoStep is for what happens at once.) */
class Together
{
public:
    Together (StSynthProcessor& p, std::vector<juce::RangedAudioParameter*> l) : undo (p.undoManager), list (std::move (l)), turn (undo) {}
    ~Together() { if (active) end ({}); }
    bool isActive() const noexcept { return active; }
    void begin()
    {
        if (active) return;
        st::ValueEntry::closeAny();
        st::StateUndoManager::takeValuesOf (&undo);
        undo.beginNewTransaction();
        take();
    }
    void set (size_t i, float plain)
    {
        const float n = juce::jlimit (0.0f, 1.0f, list[i]->convertTo0to1 (plain));
        if (! juce::approximatelyEqual (n, list[i]->getValue())) list[i]->setValueNotifyingHost (n);
    }
    float get (size_t i) const { return list[i]->convertFrom0to1 (list[i]->getValue()); }
    juce::RangedAudioParameter& param (size_t i) const { return *list[i]; }
    void end (const juce::String& step)
    {
        if (! active) return;
        release();
        st::StateUndoManager::takeValuesOf (&undo);
        if (step.isNotEmpty() && undo.getNumActionsInCurrentTransaction() > 0) undo.setCurrentTransactionName (step);
    }
    /** Moves one of them by notches of the wheel, as a part of the drag that holds them or of a wheel(). */
    void nudge (size_t i, float steps)
    {
        auto& p = *list[i];
        const float n = st::feel::wheelTarget (p, p.getValue(), steps);
        if (! juce::approximatelyEqual (n, p.getValue())) p.setValueNotifyingHost (n);
    }
    /** Whether this event goes on with the turn of these by the wheel, or reports the mouse resting under it (st::WheelTurn). */
    bool goesOn (const juce::MouseEvent& e) { return turn.goesOn (e); }
    bool isResting (const juce::MouseEvent& e) const { return turn.isResting (e); }
    /** An event of a wheel: `change` sets what it moves, `step` names the turn. While a drag holds the parameters it is not heard. */
    template <typename Change, typename Name> void wheel (Change&& change, Name&& step)
    {
        if (active) return;
        turn.begin (this);
        take();
        change();
        release();
        turn.name (step());
    }
private:
    juce::UndoManager& undo;
    std::vector<juce::RangedAudioParameter*> list;
    WheelTurn turn;
    bool active = false;
    void take() { active = true; for (auto* p : list) p->beginChangeGesture(); }
    void release() { active = false; for (auto* p : list) p->endChangeGesture(); }
};

/** What a type is like, in a sentence. */
juce::String typeTip (Fx f, int type)
{
    static const std::array<std::vector<const char*>, (size_t) kNumFx> all { {
        { "Tube: round and warm, with an octave that grows with the level", "Tape: dense, a little fuller below and softer at the top the more you give it", "Transformer: weight in the bass, clean above", "Diode: nearly clean at first, then it pushes the middle forward and bites", "Soft: holds a chord together, with the least colour of its own", "Fold: turns back at the ceiling, metallic", "Crush: coarse steps, an old converter" },
        { "Ensemble: many copies in slow circles, lush", "Dimension: wide without any wobble", "Vintage: two soft copies that sway" },
        {},
        { "Tape: rounder and darker each time, never quite steady", "Bucket: soft and dark, the longer the time the darker", "Clean: every echo like the first", "Cloud: echoes that melt into each other" },
        { "Room: small and close", "Chamber: dense, without a place of its own", "Plate: bright and dense at once", "Hall: wide and slow to fill", "Cathedral: huge, with a long dark tail", "Spring: a coil that shakes", "Ambience: only the first reflections", "Bloom: swells before it fades", "Halo: a glow of octaves above the sound", "Nebula: vast, slow and always moving" },
        {}, {}, {} } };
    const auto& own = all[(size_t) f];
    return juce::isPositiveAndBelow (type, (int) own.size()) ? own[(size_t) type] : "";
}

/** Settings to begin with. The effect is on afterwards. */
struct Start { const char* name; std::vector<std::pair<const char*, float>> values; };
const std::vector<Start>& startsOf (Fx f)
{
    auto type = [] (auto t) { return (float) (int) t; };
    auto div = [] (const char* n) { return (float) divisionIndex (n); };
    static const std::array<std::vector<Start>, (size_t) kNumFx> all { {
        { { "Warm edge",      { { "type", type (DriveType::tube) }, { "amount", 24 }, { "tone", -8 }, { "mix", 100 } } },
          { "Worn tape",      { { "type", type (DriveType::tape) }, { "amount", 42 }, { "tone", -18 }, { "mix", 100 } } },
          { "Quiet push",     { { "type", type (DriveType::soft) }, { "amount", 30 }, { "tone", 0 }, { "mix", 100 } } },
          { "Iron core",      { { "type", type (DriveType::transformer) }, { "amount", 35 }, { "tone", 6 }, { "mix", 80 } } },
          { "Broken speaker", { { "type", type (DriveType::diode) }, { "amount", 72 }, { "tone", -30 }, { "mix", 100 } } },
          { "Paper folds",    { { "type", type (DriveType::fold) }, { "amount", 38 }, { "tone", 0 }, { "mix", 60 } } },
          { "Old converter",  { { "type", type (DriveType::crush) }, { "amount", 55 }, { "tone", -12 }, { "mix", 70 } } } },
        { { "Slow shimmer",   { { "type", type (ChorusType::ensemble) }, { "rate", 0.25f }, { "depth", 45 }, { "delay", 9 }, { "mix", 45 } } },
          { "Wide ensemble",  { { "type", type (ChorusType::ensemble) }, { "rate", 0.6f }, { "depth", 60 }, { "delay", 14 }, { "mix", 60 } } },
          { "Glass rotor",    { { "type", type (ChorusType::ensemble) }, { "rate", 5.2f }, { "depth", 22 }, { "delay", 4 }, { "mix", 50 } } },
          { "Thin doubling",  { { "type", type (ChorusType::dimension) }, { "rate", 0.12f }, { "depth", 18 }, { "delay", 22 }, { "mix", 40 } } },
          { "Still and wide", { { "type", type (ChorusType::dimension) }, { "rate", 0.3f }, { "depth", 50 }, { "delay", 10 }, { "mix", 65 } } },
          { "Dusty pair",     { { "type", type (ChorusType::vintage) }, { "rate", 0.45f }, { "depth", 50 }, { "delay", 6 }, { "mix", 50 } } },
          { "Seasick",        { { "type", type (ChorusType::vintage) }, { "rate", 0.9f }, { "depth", 100 }, { "delay", 12 }, { "mix", 100 } } } },
        { { "Slow sweep",     { { "rate", 0.1f }, { "depth", 70 }, { "centre", 700 }, { "feedback", 35 }, { "mix", 50 } } },
          { "Deep water",     { { "rate", 0.06f }, { "depth", 55 }, { "centre", 320 }, { "feedback", 60 }, { "mix", 50 } } },
          { "Bright flicker", { { "rate", 3.4f }, { "depth", 35 }, { "centre", 2400 }, { "feedback", 20 }, { "mix", 45 } } },
          { "Hollow ring",    { { "rate", 0.3f }, { "depth", 40 }, { "centre", 900 }, { "feedback", -75 }, { "mix", 50 } } },
          { "Barely there",   { { "rate", 0.2f }, { "depth", 40 }, { "centre", 1100 }, { "feedback", 0 }, { "mix", 25 } } } },
        { { "Dotted walk",    { { "type", type (DelayType::tape) }, { "sync", 1 }, { "div", div ("1/8 D") }, { "feedback", 42 }, { "tone", -20 }, { "width", 70 }, { "mix", 25 }, { "duck", 0 } } },
          { "Slapback",       { { "type", type (DelayType::tape) }, { "sync", 0 }, { "time", 95 }, { "feedback", 8 }, { "tone", -5 }, { "width", 0 }, { "mix", 30 }, { "duck", 0 } } },
          { "Worn loop",      { { "type", type (DelayType::tape) }, { "sync", 1 }, { "div", div ("1/4 D") }, { "feedback", 66 }, { "tone", -35 }, { "width", 40 }, { "mix", 32 }, { "duck", 20 } } },
          { "Out of the way", { { "type", type (DelayType::tape) }, { "sync", 1 }, { "div", div ("1/8 D") }, { "feedback", 48 }, { "tone", -15 }, { "width", 80 }, { "mix", 32 }, { "duck", 60 } } },
          { "Dark tunnel",    { { "type", type (DelayType::bucket) }, { "sync", 1 }, { "div", div ("1/4 D") }, { "feedback", 78 }, { "tone", -65 }, { "width", 50 }, { "mix", 35 }, { "duck", 0 } } },
          { "Hand to hand",   { { "type", type (DelayType::bucket) }, { "sync", 0 }, { "time", 240 }, { "feedback", 55 }, { "tone", -20 }, { "width", 60 }, { "mix", 30 }, { "duck", 0 } } },
          { "Quarter echo",   { { "type", type (DelayType::clean) }, { "sync", 1 }, { "div", div ("1/4") }, { "feedback", 35 }, { "tone", -10 }, { "width", 30 }, { "mix", 22 }, { "duck", 0 } } },
          { "Fast corners",   { { "type", type (DelayType::clean) }, { "sync", 1 }, { "div", div ("1/16") }, { "feedback", 55 }, { "tone", 15 }, { "width", 100 }, { "mix", 28 }, { "duck", 0 } } },
          { "Into the mist",  { { "type", type (DelayType::cloud) }, { "sync", 1 }, { "div", div ("1/4") }, { "feedback", 68 }, { "tone", -25 }, { "width", 100 }, { "mix", 38 }, { "duck", 30 } } } },
        { { "Wooden room",    { { "type", type (ReverbType::room) }, { "decay", 0.6f }, { "size", 30 }, { "predelay", 4 }, { "tone", -10 }, { "mix", 25 }, { "duck", 0 } } },
          { "Bright plate",   { { "type", type (ReverbType::plate) }, { "decay", 1.8f }, { "size", 50 }, { "predelay", 12 }, { "tone", 20 }, { "mix", 28 }, { "duck", 0 } } },
          { "Long hall",      { { "type", type (ReverbType::hall) }, { "decay", 3.6f }, { "size", 75 }, { "predelay", 24 }, { "tone", -8 }, { "mix", 32 }, { "duck", 0 } } },
          { "Behind the player", { { "type", type (ReverbType::hall) }, { "decay", 4.5f }, { "size", 80 }, { "predelay", 40 }, { "tone", -15 }, { "mix", 34 }, { "duck", 55 } } },
          { "Stone nave",     { { "type", type (ReverbType::cathedral) }, { "decay", 8.0f }, { "size", 95 }, { "predelay", 45 }, { "tone", -20 }, { "mix", 38 }, { "duck", 0 } } },
          { "Wire and coil",  { { "type", type (ReverbType::spring) }, { "decay", 2.2f }, { "size", 45 }, { "predelay", 0 }, { "tone", 5 }, { "mix", 30 }, { "duck", 0 } } },
          { "Slow bloom",     { { "type", type (ReverbType::bloom) }, { "decay", 6.0f }, { "size", 85 }, { "predelay", 0 }, { "tone", -5 }, { "mix", 50 }, { "duck", 0 } } },
          { "Gold rim",       { { "type", type (ReverbType::halo) }, { "decay", 5.0f }, { "size", 75 }, { "predelay", 20 }, { "tone", -10 }, { "mix", 38 }, { "duck", 15 } } },
          { "Among the stars", { { "type", type (ReverbType::nebula) }, { "decay", 12.0f }, { "size", 100 }, { "predelay", 10 }, { "tone", -15 }, { "mix", 45 }, { "duck", 30 } } } },
        { { "Air and weight", { { "lowgain", 3 }, { "lowfreq", 90 }, { "midgain", -2 }, { "midfreq", 450 }, { "midq", 0.8f }, { "highgain", 3.5f }, { "highfreq", 9000 } } },
          { "Clear middle",   { { "lowgain", -2 }, { "lowfreq", 160 }, { "midgain", -4 }, { "midfreq", 320 }, { "midq", 1.1f }, { "highgain", 1.5f }, { "highfreq", 6000 } } },
          { "Soft top",       { { "lowgain", 1 }, { "lowfreq", 120 }, { "midgain", 1.5f }, { "midfreq", 900 }, { "midq", 0.6f }, { "highgain", -6 }, { "highfreq", 5000 } } },
          { "Small radio",    { { "lowgain", -18 }, { "lowfreq", 420 }, { "midgain", 6 }, { "midfreq", 1600 }, { "midq", 1.2f }, { "highgain", -16 }, { "highfreq", 3800 } } },
          { "Presence",       { { "lowgain", 0 }, { "lowfreq", 120 }, { "midgain", 3 }, { "midfreq", 3200 }, { "midq", 0.9f }, { "highgain", 2 }, { "highfreq", 11000 } } },
          { "Flat",           { { "lowgain", 0 }, { "lowfreq", 120 }, { "midgain", 0 }, { "midfreq", 1000 }, { "midq", 0.9f }, { "highgain", 0 }, { "highfreq", 7000 } } } },
        { { "Gentle hold",    { { "amount", 25 }, { "attack", 20 }, { "release", 180 }, { "mix", 100 } } },
          { "Even chords",    { { "amount", 45 }, { "attack", 8 }, { "release", 120 }, { "mix", 100 } } },
          { "Hard front",     { { "amount", 65 }, { "attack", 35 }, { "release", 70 }, { "mix", 100 } } },
          { "Tight lid",      { { "amount", 80 }, { "attack", 0.5f }, { "release", 60 }, { "mix", 100 } } },
          { "Weight below",   { { "amount", 95 }, { "attack", 2 }, { "release", 90 }, { "mix", 40 } } } },
        { { "As it is",       { { "width", 100 }, { "mono", 20 } } },
          { "A little wider", { { "width", 125 }, { "mono", 120 } } },
          { "Very wide",      { { "width", 170 }, { "mono", 180 } } },
          { "Narrow",         { { "width", 50 }, { "mono", 120 } } },
          { "Middle only",    { { "width", 0 }, { "mono", 120 } } } } } };
    return all[(size_t) f];
}
void choose (StSynthProcessor& p, Fx f, const Start& s)
{
    UndoStep now (p, nameOf (f) + "  " + s.name);
    now.set (p.param (ids::fx (f, "on")), 1.0f);
    for (auto& [what, plain] : s.values) { auto& prm = p.param (ids::fx (f, what)); now.set (prm, prm.convertTo0to1 (plain)); }
}
/** `owner`: what the menu belongs to; it may be gone, and the plug-in with it, before something is chosen. */
void addStarts (juce::PopupMenu& m, juce::Component& owner, StSynthProcessor& p, Fx f)
{
    for (auto& s : startsOf (f))
    {
        const bool same = std::all_of (s.values.begin(), s.values.end(), [&] (auto& v)
        {
            auto& prm = p.param (ids::fx (f, v.first));
            return std::abs (prm.getValue() - prm.convertTo0to1 (v.second)) < 1.0e-3f;
        });
        m.addItem (s.name, true, same, [safe = juce::Component::SafePointer<juce::Component> (&owner), &p, f, &s] { if (safe != nullptr) choose (p, f, s); });
    }
}

//==============================================================================
/** The EQ has no mix: its bar makes all three gains smaller, and brings them back to where they were. */
class EqStrength
{
public:
    explicit EqStrength (StSynthProcessor& p) : gains (p, { &p.param (ids::fx (Fx::eq, "lowgain")), &p.param (ids::fx (Fx::eq, "midgain")), &p.param (ids::fx (Fx::eq, "highgain")) }) {}
    /** 0..1 of the gains as they were set by anything but this. */
    float get()
    {
        const auto now = read();
        bool ours = true;
        for (size_t i = 0; i < 3; ++i) ours = ours && std::abs (now[i] - full[i] * strength) < 0.02f;
        if (! ours) { full = now; strength = 1.0f; }
        return isFlat() ? 0.0f : strength;
    }
    bool isFlat() const { return std::all_of (full.begin(), full.end(), [] (float g) { return std::abs (g) < 0.02f; }); }
    void begin() { gains.begin(); }
    void set (float s)
    {
        strength = juce::jlimit (0.0f, 1.0f, s);
        for (size_t i = 0; i < 3; ++i) gains.set (i, full[i] * strength);
    }
    void end() { gains.end (step()); }
    void wheel (float by) { get(); gains.wheel ([&] { set (strength + by); }, [this] { return step(); }); }
private:
    juce::String step() const { return "EQ Gains  " + juce::String (juce::roundToInt (strength * 100.0f)) + "%"; }
    Together gains;
    std::array<float, 3> full {};
    float strength = 1.0f;
    std::array<float, 3> read() const { return { gains.get (0), gains.get (1), gains.get (2) }; }
};

/** The slim bar below a tile: the effect's mix (width: its width; EQ: the strength of its gains). What comes out of the effect
    shimmers in it. */
class FxBar : public Control
{
public:
    FxBar (Services& s, Fx f)
        : Control (s.getProcessor().param (f == Fx::eq ? ids::fx (f, "midgain") : target::id (targetOf (f, spanOf (f).main))), s.getProcessor().undoManager),
          services (s), fx (f)
    {
        if (f == Fx::eq) { strength = std::make_unique<EqStrength> (s.getProcessor()); setTitle ("EQ Gains"); }
        setComponentID ("fxBar" + juce::String ((int) f));
        setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
        setTooltip (f == Fx::eq ? "Drag: how strong the three gains are" : f == Fx::width ? "Drag: width" : "Drag: mix");
    }
    std::function<void()> onActivity;           // hovered, held or changed: the value is shown elsewhere
    bool isActive() const { return isMouseOver() || gestureActive || holding; }
    int getTarget() const { return strength != nullptr ? -1 : targetOf (fx, spanOf (fx).main); }
    juce::String getShownValue() { return strength != nullptr ? (strength->isFlat() ? juce::String ("Flat") : juce::String (juce::roundToInt (state.amount * 100.0f)) + "%") : tidy (param.getCurrentValueAsText()); }
    void tick (bool on)
    {
        const float heard = services.getProcessor().engine.getFxLevels()[(size_t) fx].load (std::memory_order_relaxed);
        State now;
        now.on = on;
        now.amount = strength != nullptr ? strength->get() : normValue;
        now.level = on ? juce::roundToInt (27.0f * std::sqrt (juce::jlimit (0.0f, 1.0f, heard))) : 0;
        if (const int t = getTarget(); t >= 0)
            if (const auto m = services.getMods().getDisplay (t, normValue); m.active) { now.mark = juce::roundToInt (108.0f * juce::jlimit (0.0f, 1.0f, m.current)); now.colour = m.colour; }
        if (now == state) return;
        const bool moved = ! juce::exactlyEqual (now.amount, state.amount);
        state = now;
        repaint();
        if (moved && isActive() && onActivity) onActivity();
    }
    void paint (juce::Graphics& g) override
    {
        const float h = isActive() ? 5.0f : 3.0f;
        const auto r = juce::Rectangle<float> (3.0f, 4.5f - h * 0.5f, 54.0f, h);
        levelBar (g, r, state.amount, lineColour (state.on));
        if (state.level > 0)
        {
            const auto lit = r.withWidth (juce::jmax (h, r.getWidth() * state.amount * (float) state.level / 27.0f));
            juce::ColourGradient shimmer (juce::Colours::white.withAlpha (0.55f), lit.getX(), 0.0f, juce::Colours::white.withAlpha (0.0f), lit.getRight(), 0.0f, false);
            shimmer.addColour (0.6, juce::Colours::white.withAlpha (0.45f));
            g.setGradientFill (shimmer);
            g.fillRoundedRectangle (lit, h * 0.5f);
        }
        if (state.mark < 0) return;
        g.setColour (state.colour);
        g.fillRoundedRectangle (juce::Rectangle<float> (2.4f, h + 2.4f).withCentre ({ r.getX() + 1.2f + (r.getWidth() - 2.4f) * (float) state.mark / 108.0f, r.getCentreY() }), 1.2f);
    }
    void mouseEnter (const juce::MouseEvent&) override { touched(); }
    void mouseExit (const juce::MouseEvent&) override { touched(); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu()) { if (strength == nullptr) showContextMenu ({}); else if (onMenu) onMenu(); return; }
        if (strength != nullptr && strength->isFlat()) { flat = true; return; }         // nothing to make smaller yet
        if (e.mods.isCommandDown() || e.mods.isAltDown())
        {
            if (strength != nullptr) { strength->begin(); strength->set (1.0f); strength->end(); }
            else resetToDefault();
            return;
        }
        if (strength != nullptr) strength->begin(); else beginEdit();
        drag.begin (*this, e, strength != nullptr ? strength->get() : normValue, strength != nullptr ? st::feel::travel : st::feel::pixelsFor (param), st::ValueDrag::Axis::both);
        holding = true;
        touched();
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! holding) return;
        const float to = drag.move (e);
        if (strength != nullptr) strength->set (to); else setNormalisedDuringEdit (to);
    }
    void mouseUp (const juce::MouseEvent& e) override { if (std::exchange (flat, false) && onOpen) onOpen(); release(); drag.end (e); }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (! isPlain (e)) return;
        release();
        if (onType && ! (strength != nullptr && strength->isFlat())) onType();
    }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        if (strength == nullptr) { turnWheel (param, e, w); return; }
        const float steps = st::feel::wheelSteps (e, w);
        if (! holding && ! strength->isFlat() && ! juce::exactlyEqual (steps, 0.0f)) strength->wheel (steps * st::feel::wheelStep);
    }
    std::function<void()> onType;               // a double click: the tile has the room for a text field
    std::function<void()> onMenu, onOpen;       // EQ: the menu of the tile; its settings, while there is no gain to scale
    juce::String getTypedText() { return strength != nullptr ? getShownValue() : param.getCurrentValueAsText(); }
    void setTyped (const juce::String& t)
    {
        if (strength == nullptr) { if (const auto v = st::params::readValue (param, t)) setNormalisedAsGesture (*v); return; }
        if (! t.containsAnyOf ("0123456789")) return;
        strength->begin();
        strength->set (t.getFloatValue() * 0.01f);
        strength->end();
    }
private:
    struct State
    {
        bool on = false;
        float amount = -1.0f;
        int level = 0, mark = -1;               // steps of half a pixel
        juce::Colour colour;
        bool operator== (const State& o) const { return on == o.on && juce::exactlyEqual (amount, o.amount) && level == o.level && mark == o.mark && colour == o.colour; }
    };
    Services& services;
    const Fx fx;
    std::unique_ptr<EqStrength> strength;
    State state;
    bool holding = false, flat = false;
    void touched() { repaint(); if (onActivity) onActivity(); }
    void release()
    {
        if (! holding) return;
        holding = false;
        if (strength != nullptr) strength->end(); else endEdit();
        touched();
    }
};

//==============================================================================
/** One effect in the row: picture (a click opens the settings), light and name (a click switches it), bar. Dragging any of these but
    the bar moves it to another place. A modulation ring dropped here goes to what the bar sets. */
class Tile : public juce::Component, public juce::SettableTooltipClient, public juce::DragAndDropTarget
{
public:
    static constexpr int width = 60, height = 82, margin = 10;          // margin: room for the shadow while it is lifted
    Tile (Services& s, Fx f) : fx (f), services (s), proc (s.getProcessor()), reader (proc, f), bar (s, f), key (popoverKey (f))
    {
        setComponentID ("fxTile" + juce::String ((int) f));
        setTitle (nameOf (f));
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        addAndMakeVisible (bar);
        bar.onActivity = [this] { repaint (nameArea().expanded (2)); };
        bar.onType = [this]
        {
            field.open (*this, nameArea().withTrimmedLeft (4).withWidth (54), bar.getTypedText(), [this] (const juce::String& t) { bar.setTyped (t); });
            repaint();
        };
        bar.onMenu = [this] { showMenu(); };
        bar.onOpen = [this] { if (! services.isPopoverOpen (key)) services.showEffect (fx, *this); };
        place (0);
    }
    const Fx fx;
    std::function<void (Tile&, float x)> onDrag;                        // x: how far the pointer is from where it took hold
    std::function<void (Tile&)> onDrop;
    std::function<void (juce::PopupMenu&, Fx)> addOrderItems;

    void place (int x)
    {
        at = x;
        setBounds (juce::Rectangle<int> (x, 22, width, height).expanded (margin, 0).withTrimmedTop (-margin).withTrimmedBottom (-margin));
        bar.setBounds (margin, barTop(), width, 14);
    }
    int getPlace() const noexcept { return at; }
    bool isHeld() const noexcept { return held; }
    void letGo() { held = false; pressed = false; }                     // the order has changed under the hand
    bool hitTest (int x, int y) override { return juce::Rectangle<int> (margin, margin + 4, width, height - 6).contains (x, y); }

    void tick (double dt)
    {
        // small pictures: half the frames are enough, one half of the tiles after the other
        waited += dt;
        if ((++frame + (int) fx) % 2 == 0)
        {
            const auto now = reader.read (std::exchange (waited, 0.0));
            if (! (now == scene))
            {
                const bool all = now.on != scene.on;
                scene = now;
                repaint (all ? getLocalBounds() : pictureArea());
            }
        }
        bar.tick (scene.on);
        lift.setTarget (held ? 1.0f : 0.0f);
        if (lift.tick (dt, 20.0f)) { bar.setTopLeftPosition (margin, barTop()); repaint(); }
        const int hint = bar.getTarget() >= 0 ? services.getMods().getDragSource() : -1;
        if (const bool nowOpen = services.isPopoverOpen (key); nowOpen != open || hint != offered) { open = nowOpen; offered = hint; repaint(); }
    }
    void paint (juce::Graphics& g) override
    {
        g.addTransform (juce::AffineTransform::translation ((float) margin, (float) margin - 3.0f * lift));
        const float raised = lift;
        if (raised > 0.01f)
        {
            juce::Path p;
            p.addRoundedRectangle (0.5f, 1.5f, (float) width - 1.0f, (float) height - 6.0f, 8.0f);
            juce::DropShadow (juce::Colours::black.withAlpha (0.55f * raised), 8, { 0, 4 }).drawForPath (g, p);
            g.setColour (st::Theme::get().silkFaceTop.withAlpha (raised));
            g.fillPath (p);
            g.setColour (juce::Colours::white.withAlpha (0.14f * raised));
            g.strokePath (p, juce::PathStrokeType (1.0f));
        }
        const juce::Rectangle<float> r (3.0f, 6.0f, 54.0f, 40.0f);
        const bool over = isMouseOver() && ! held, overPicture = over && zoneAt (getMouseXYRelative()) == Zone::picture, overName = over && ! overPicture;
        if (g.clipRegionIntersects (r.getSmallestIntegerContainer().expanded (1)))
        {
            well (g, r, 6.0f);
            const bool taking = offered >= 0;
            if (overPicture || open || taking)
            {
                g.setColour (taking ? modSource (offered).withAlpha (dropping ? 1.0f : 0.45f) : juce::Colours::white.withAlpha (open ? 0.32f : 0.18f));
                g.drawRoundedRectangle (r.reduced (0.5f), 5.5f, taking && dropping ? 1.6f : 1.0f);
            }
            const juce::Graphics::ScopedSaveState state (g);
            g.reduceClipRegion (r.reduced (1.0f).getSmallestIntegerContainer());
            draw (g, fx, scene, r, 1.0f);
        }
        if (field.isOpen() || ! g.clipRegionIntersects (nameArea().translated (-margin, -margin))) return;
        g.setColour (scene.on ? green() : st::Theme::get().silkTick);
        g.fillEllipse (juce::Rectangle<float> (5.2f, 5.2f).withCentre ({ 8.0f, 61.5f }));
        const bool showsValue = bar.isActive();
        text (g, showsValue ? bar.getShownValue() : nameOf (fx), 14.0f, 65.0f, 10.0f, showsValue || overName ? white() : scene.on ? ink() : dim(), Anchor::left, Weight::semibold, 45.0f);
    }

    void mouseEnter (const juce::MouseEvent& e) override { mouseMove (e); repaint(); }
    void mouseExit (const juce::MouseEvent&) override { zone = Zone::none; repaint(); }
    void mouseMove (const juce::MouseEvent& e) override
    {
        const auto now = zoneAt (e.getPosition());
        if (now == zone) return;
        zone = now;
        repaint();
    }
    juce::String getTooltip() override
    {
        if (zone == Zone::none) return {};
        if (zone == Zone::name) return proc.isOn (ids::fx (fx, "on")) ? "Click: switch it off" : "Click: switch it on";
        return (scene.tooLongAt > 0 ? tooLong (scene) + ". " : juce::String()) + "Click: settings. Drag: another place in the chain.";
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu()) { showMenu(); return; }
        pressed = true;
        wasOpen = services.isPopoverOpen (key);                         // the press itself closes an open one
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! pressed) return;
        const auto moved = e.getEventRelativeTo (getParentComponent()).getOffsetFromDragStart();
        if (! held && std::abs (moved.x) < 5) return;
        if (! held) { held = true; setMouseCursor (juce::MouseCursor::DraggingHandCursor); repaint(); }
        if (onDrag) onDrag (*this, (float) moved.x);
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (! pressed) return;
        pressed = false;
        if (held)
        {
            held = false;
            setMouseCursor (juce::MouseCursor::PointingHandCursor);
            if (onDrop) onDrop (*this);
            return;
        }
        if (! hitTest (e.x, e.y)) return;
        if (zoneAt (e.getMouseDownPosition()) == Zone::picture)
        {
            if (wasOpen) services.closePopover();
            else services.showEffect (fx, *this);
        }
        else toggle();
    }

    bool isInterestedInDragSource (const SourceDetails& d) override { int s = 0; juce::Colour c; return bar.getTarget() >= 0 && st::Knob::parseModulationDrag (d.description, s, c); }
    void itemDragEnter (const SourceDetails&) override { dropping = true; repaint(); }
    void itemDragExit (const SourceDetails&) override { dropping = false; repaint(); }
    void itemDropped (const SourceDetails& d) override
    {
        dropping = false;
        int s = -1;
        juce::Colour c;
        if (st::Knob::parseModulationDrag (d.description, s, c)) services.getMods().connect (s, bar.getTarget());
        services.getMods().setDragSource (-1);
        repaint();
    }
private:
    enum class Zone { none, picture, name };
    Services& services;
    StSynthProcessor& proc;
    SceneReader reader;
    FxBar bar;
    const juce::String key;
    Scene scene;
    st::ValueEntry field;
    st::Animated lift;
    Zone zone = Zone::none;
    int at = 0, offered = -1;
    bool pressed = false, held = false, open = false, wasOpen = false, dropping = false;
    int frame = 0;
    double waited = 0.0;                                                // since the picture was last looked at

    int barTop() const { return margin + 68 - juce::roundToInt (3.0f * lift); }

    static juce::Rectangle<int> pictureArea() { return { margin + 3, margin + 3, 54, 43 }; }
    static juce::Rectangle<int> nameArea() { return { margin, margin + 52, width, 17 }; }
    static Zone zoneAt (juce::Point<int> p) { return p.y < margin + 48 ? Zone::picture : Zone::name; }
    void toggle() { setAsStep (proc, ids::fx (fx, "on"), scene.on ? 0.0f : 1.0f); }
    void showMenu()
    {
        juce::Component::SafePointer<Tile> safe (this);
        juce::PopupMenu m, starts;
        m.addSectionHeader (nameOf (fx));
        m.addItem ("On", true, scene.on, [safe] { if (safe != nullptr) safe->toggle(); });
        m.addItem ("Settings...", [safe] { if (safe != nullptr && ! safe->services.isPopoverOpen (safe->key)) safe->services.showEffect (safe->fx, *safe); });
        addStarts (starts, *this, proc, fx);
        m.addSubMenu ("Starting points", starts);
        m.addSeparator();
        if (addOrderItems) addOrderItems (m, fx);
        st::showMenu (m, this, {}, true);
    }
};

class EffectsPanel : public View, private juce::ChangeListener
{
public:
    explicit EffectsPanel (Services& s) : patch (s.getProcessor().patch), order (patch.getFxOrder())
    {
        for (int f = 0; f < kNumFx; ++f)
        {
            auto& t = *tiles.emplace_back (std::make_unique<Tile> (s, (Fx) f));
            addAndMakeVisible (t);
            t.onDrag = [this] (Tile& tile, float moved) { drag (tile, moved); };
            t.onDrop = [this] (Tile&) { if (order != patch.getFxOrder()) commit (order); };
            t.addOrderItems = [this] (juce::PopupMenu& m, Fx fx) { addOrderItems (m, fx); };
        }
        for (int i = 0; i < kNumFx; ++i) x[(size_t) order[(size_t) i]].snap (placeOf (i));
        for (int f = 0; f < kNumFx; ++f) tiles[(size_t) f]->place (juce::roundToInt ((float) x[(size_t) f]));
        patch.addChangeListener (this);
    }
    ~EffectsPanel() override { patch.removeChangeListener (this); }
    void tick (double dt) override
    {
        for (int i = 0; i < kNumFx; ++i)
        {
            const auto f = (size_t) order[(size_t) i];
            auto& t = *tiles[f];
            if (! t.isHeld())
            {
                x[f].setTarget (placeOf (i));
                x[f].tick (dt, 17.0f);
                if (const int now = juce::roundToInt ((float) x[f]); now != t.getPlace()) t.place (now);
            }
            t.tick (dt);
        }
    }
    void paintStill (juce::Graphics& g) override
    {
        text (g, "Effects", 12.0f, 19.0f, 11.5f, white());
        text (g, "Drag to reorder", 486.0f, 19.0f, 10.5f, quiet(), Anchor::right);
    }
private:
    Patch& patch;
    std::vector<std::unique_ptr<Tile>> tiles;                           // by Fx
    std::array<int, kNumFx> order;                                      // as shown: while a tile is held, with it where it would go
    std::array<st::Animated, kNumFx> x;                                 // by Fx

    static float placeOf (int i) { return 7.0f + 60.0f * (float) i; }
    int indexOf (Fx f) const { return (int) (std::find (order.begin(), order.end(), (int) f) - order.begin()); }
    static void move (std::array<int, kNumFx>& o, int from, int to)
    {
        if (from < to) std::rotate (o.begin() + from, o.begin() + from + 1, o.begin() + to + 1);
        else           std::rotate (o.begin() + to, o.begin() + from, o.begin() + from + 1);
    }
    void drag (Tile& t, float moved)
    {
        if (grabbed != (int) t.fx) { grabbed = (int) t.fx; grabbedAt = placeOf (indexOf (t.fx)); t.toFront (false); }
        const float now = juce::jlimit (placeOf (0) - 5.0f, placeOf (kNumFx - 1) + 5.0f, grabbedAt + moved);
        x[(size_t) t.fx].snap (now);
        t.place (juce::roundToInt (now));
        const int from = indexOf (t.fx), to = juce::jlimit (0, kNumFx - 1, juce::roundToInt ((now - placeOf (0)) / 60.0f));
        if (from != to) move (order, from, to);
    }
    int grabbed = -1;
    float grabbedAt = 0.0f;
    void commit (const std::array<int, kNumFx>& wanted)
    {
        grabbed = -1;
        patch.beginStep ("Order of the effects");
        patch.setFxOrder (wanted);
    }
    void addOrderItems (juce::PopupMenu& m, Fx f)
    {
        juce::Component::SafePointer<EffectsPanel> safe (this);
        const int i = indexOf (f);
        auto step = [safe, i] (int by) { return [safe, i, by] { if (safe != nullptr) { auto o = safe->patch.getFxOrder(); move (o, i, i + by); safe->commit (o); } }; };
        m.addItem ("Earlier in the chain", i > 0, false, step (-1));
        m.addItem ("Later in the chain", i < kNumFx - 1, false, step (1));
        const std::array<int, kNumFx> original { 0, 1, 2, 3, 4, 5, 6, 7 };
        m.addItem ("Original order", order != original, false, [safe, original] { if (safe != nullptr) safe->commit (original); });
    }
    void changeListenerCallback (juce::ChangeBroadcaster*) override
    {
        const bool holding = std::any_of (tiles.begin(), tiles.end(), [] (auto& t) { return t->isHeld(); });
        const auto now = patch.getFxOrder();
        if (holding && now == known) return;                            // a change of something else
        known = now;
        if (now == order) return;
        for (auto& t : tiles) t->letGo();
        grabbed = -1;
        order = now;
    }
    std::array<int, kNumFx> known { order };                            // the patch's, when it last spoke
};

//==============================================================================
/** The large picture in the settings: what the tile shows, and beside it what it does to the sound. */
class FxDisplay : public juce::Component
{
public:
    explicit FxDisplay (Fx f) : fx (f) { setInterceptsMouseClicks (false, false); }
    void show (const Scene& s) { if (! (s == scene)) { scene = s; repaint(); } }
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        auto frame = [&g] (juce::Rectangle<float> a) { well (g, a, 7.0f); };
        const float u = r.getHeight() / 44.0f;
        switch (fx)
        {
            case Fx::drive:
            {
                const auto left = r.removeFromLeft (r.getHeight() + 8.0f);
                r.removeFromLeft (8.0f);
                frame (left); frame (r);
                drawTransfer (g, left, scene);
                drawDriven (g, r, scene, u);
                break;
            }
            case Fx::reverb:
            {
                const auto left = r.removeFromLeft (r.getWidth() * 0.44f);
                r.removeFromLeft (8.0f);
                frame (left); frame (r);
                drawReverb (g, left, scene, u);
                drawTail (g, r, scene);
                break;
            }
            case Fx::delay:
            {
                const auto room = r.withTrimmedBottom (scene.tooLongAt > 0 ? 14.0f : 0.0f);
                frame (r);
                st::paint::fadedLine (g, { r.getX() + 6.0f, room.getCentreY() }, { r.getRight() - 6.0f, room.getCentreY() }, juce::Colours::white.withAlpha (0.14f));
                drawDelay (g, room, scene, u, true);
                text (g, "Left", r.getRight() - 9.0f, r.getY() + 16.0f, 9.0f, dim(), Anchor::right);
                text (g, "Right", r.getRight() - 9.0f, r.getBottom() - 9.0f, 9.0f, dim(), Anchor::right);
                text (g, tooLong (scene), r.getX() + 10.0f, r.getBottom() - 9.0f, 9.0f, quiet());
                break;
            }
            case Fx::width:
                frame (r);
                drawWidth (g, r, scene, u, true);
                text (g, "Left", r.getX() + 10.0f, r.getBottom() - 9.0f, 9.0f, dim());
                text (g, "Right", r.getRight() - 10.0f, r.getBottom() - 9.0f, 9.0f, dim(), Anchor::right);
                break;
            case Fx::chorus: case Fx::phaser: case Fx::eq: case Fx::comp:
                frame (r);
                draw (g, fx, scene, r, u);
                break;
        }
    }
private:
    const Fx fx;
    Scene scene;
};

/** The compressor's curve with the level on it, and beside it what it has taken away in the last seconds. */
class CompDisplay : public juce::Component
{
public:
    CompDisplay() { setInterceptsMouseClicks (false, false); }
    void show (const Scene& s, double dt)
    {
        bool moved = ! (s == scene);
        scene = s;
        for (since += dt; since >= interval; since -= interval)
        {
            // at rest there is nothing to push along
            if (s.moving[1] <= 0.0f && std::all_of (past.begin(), past.end(), [] (float v) { return v <= 0.0f; })) { since = 0.0; break; }
            std::rotate (past.begin(), past.begin() + 1, past.end());
            past.back() = s.moving[1];
            moved = true;
        }
        if (moved) repaint();
    }
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        const auto left = r.removeFromLeft (r.getHeight() + 14.0f);
        r.removeFromLeft (8.0f);
        well (g, left, 7.0f);
        well (g, r, 7.0f);
        const auto colour = lineColour (scene.on);
        const CompCurve c (scene);
        const auto a = left.reduced (10.0f);
        auto at = [&] (float in, float out) { return juce::Point<float> (a.getX() + a.getWidth() * (in + 40.0f) / 40.0f, a.getBottom() - a.getHeight() * (out + 40.0f) / 40.0f); };
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        for (float db : { -30.0f, -20.0f, -10.0f }) { g.fillRect (a.getX(), at (db, db).y - 0.5f, a.getWidth(), 1.0f); g.fillRect (at (db, db).x - 0.5f, a.getY(), 1.0f, a.getHeight()); }
        st::paint::fadedLine (g, at (-40.0f, -40.0f), at (0.0f, 0.0f), juce::Colours::white.withAlpha (0.2f));
        std::vector<juce::Point<float>> line;
        for (int i = 0; i <= 80; ++i) line.push_back (at (0.5f * (float) i - 40.0f, c.out (0.5f * (float) i - 40.0f)));
        curve (g, line, a.getBottom(), colour, 4, 1.8f, 0.2f);
        const float level = c.levelFor (scene.moving[1]);
        if (scene.on) liveDot (g, at (level, c.out (level)), ivory());
        // it hangs from the top: 0 dB
        const auto b = r.reduced (10.0f);
        line.clear();
        for (size_t i = 0; i < past.size(); ++i) line.push_back ({ b.getX() + b.getWidth() * (float) i / (float) (past.size() - 1), b.getY() + 14.0f + (b.getHeight() - 14.0f) * juce::jmin (1.0f, past[i] / 18.0f) });
        curve (g, line, b.getY() + 14.0f, colour, 3, 1.5f, 0.22f);
        text (g, "Reduction", b.getX(), b.getY() + 5.0f, 9.5f, dim());
        text (g, minus (scene.moving[1] > 0.04f ? "-" : "") + juce::String (scene.moving[1], 1) + " dB", b.getRight(), b.getY() + 5.0f, 9.5f, scene.on ? ink() : dim(), Anchor::right);
    }
private:
    static constexpr double interval = 0.02;
    Scene scene;
    std::array<float, 150> past {};
    double since = 0.0;
};

/** The EQ's curve with a handle for each band: sideways frequency, up and down gain, wheel over the middle one its width. */
class EqDisplay : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit EqDisplay (Services& s) : services (s), proc (s.getProcessor())
    {
        setComponentID ("eqCurve");
        setTitle ("EQ curve");
        setTooltip (juce::String ("Drag a point: frequency and gain. Wheel: width of the middle band, gain of the others. ") + st::platform::kCmdKey + "-click resets, double-click types.");
        static constexpr const char* const parts[][3] = { { "lowgain", "lowfreq", nullptr }, { "midgain", "midfreq", "midq" }, { "highgain", "highfreq", nullptr } };
        for (auto& b : parts)
        {
            std::vector<juce::RangedAudioParameter*> list;
            for (auto* id : b) if (id != nullptr) list.push_back (&proc.param (ids::fx (Fx::eq, id)));
            bands.emplace_back (std::make_unique<Together> (proc, list));
        }
    }
    void show (const Scene& heard)
    {
        Scene own = heard;
        for (size_t b = 0, k = 0; b < 3; ++b) for (size_t i = 0; i < (b == 1 ? 3u : 2u); ++i) own.v[k++] = bands[b]->get (i);
        if (own == set && heard == live) return;
        set = own;
        live = heard;
        repaint();
    }
    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        well (g, r, 7.0f);
        for (float hz : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
        {
            const bool strong = hz == 100.0f || hz == 1000.0f || hz == 10000.0f;
            g.setColour (juce::Colours::white.withAlpha (strong ? 0.09f : 0.04f));
            g.fillRect (xOf (hz) - 0.5f, 4.0f, 1.0f, r.getHeight() - 8.0f);
            if (strong) text (g, hz < 1000.0f ? "100" : hz < 10000.0f ? "1k" : "10k", xOf (hz) + 4.0f, r.getBottom() - 7.0f, 8.5f, dim());
        }
        for (float db : { -12.0f, 12.0f })
        {
            g.setColour (juce::Colours::white.withAlpha (0.045f));
            g.fillRect (3.0f, yOf (db) - 0.5f, r.getWidth() - 6.0f, 1.0f);
            text (g, minus (db > 0.0f ? "+12" : "-12"), 7.0f, yOf (db) - 4.0f, 8.5f, dim());
        }
        st::paint::fadedLine (g, { 4.0f, yOf (0.0f) }, { r.getRight() - 4.0f, yOf (0.0f) }, juce::Colours::white.withAlpha (0.16f), 1.0f, 0.1f);
        auto points = [&] (const Scene& s)
        {
            const auto v = eqValues (s);
            std::vector<juce::Point<float>> p;
            for (float x = 1.0f; x <= r.getRight() - 1.0f; x += 2.0f) p.push_back ({ x, yOf (Effects::eqResponseDb (v, hzAt (x), 48000.0)) });
            return p;
        };
        const auto colour = lineColour (set.on);
        curve (g, points (set), yOf (0.0f), colour, 4, 2.0f, 0.24f);
        if (live.v != set.v)
        {
            // where the modulation has it at the moment
            auto c = white();
            for (int k = 0; k < spanOf (Fx::eq).count; ++k) if (const auto m = services.getMods().getDisplay (targetOf (Fx::eq, k), 0.5f); m.active) { c = m.colour; break; }
            g.setColour (c.withAlpha (0.8f));
            stroke (g, lineThrough (points (live)), 1.2f);
        }
        for (int b = 0; b < 3; ++b) node (g, placeOf (b), colour, 4.6f, b == held || (held < 0 && b == over));
        if (const int b = held >= 0 ? held : over; b >= 0 && ! field.isOpen())
        {
            static constexpr const char* const names[] = { "Low", "Middle", "High" };
            const auto& band = *bands[(size_t) b];
            const auto words = juce::String (names[b]) + "   " + st::params::formatHz (band.get (1)) + "   " + st::params::formatDb (band.get (0), 1) + (b == 1 ? "   Q " + juce::String (band.get (2), 2) : juce::String());
            text (g, words, r.getRight() - 9.0f, 15.0f, 9.5f, white(), Anchor::right);
        }
    }
    void mouseMove (const juce::MouseEvent& e) override { if (turned < 0 || ! bands[(size_t) turned]->isResting (e)) point (bandAt (e.position)); }
    void mouseExit (const juce::MouseEvent&) override { point (-1); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const int b = bandAt (e.position);
        point (b);
        if (b < 0) return;
        auto& band = *bands[(size_t) b];
        if (e.mods.isPopupMenu()) { showMenu (b); return; }
        if (e.mods.isCommandDown() || e.mods.isAltDown()) { reset (b); return; }
        held = b;
        at = { std::log2 (band.get (1)), band.get (0) };
        last = e.position;
        band.begin();
        repaint();
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (held < 0) return;
        const float fine = e.mods.isShiftDown() ? st::feel::fine : 1.0f;
        at.x += fine * (e.position.x - last.x) / (float) getWidth() * octaves;
        at.y = juce::jlimit (-18.0f, 18.0f, at.y - fine * (e.position.y - last.y) / perDb());
        last = e.position;
        auto& band = *bands[(size_t) held];
        band.set (1, std::exp2 (at.x));
        band.set (0, at.y);
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (held < 0) return;
        bands[(size_t) held]->end (step (held));
        held = -1;
        point (bandAt (e.position));
        repaint();
    }
    void mouseDoubleClick (const juce::MouseEvent& e) override { if (const int b = bandAt (e.position); b >= 0 && isPlain (e)) type (b); }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        const float steps = st::feel::wheelSteps (e, w);
        if (juce::exactlyEqual (steps, 0.0f)) return;
        bool on = false;
        for (auto& band : bands) on |= band->goesOn (e);                // (each has to know where its turn begins)
        if (! on) turned = bandAt (e.position);
        const int b = held >= 0 ? held : turned;
        if (b < 0) return;
        auto& band = *bands[(size_t) b];
        auto turn = [&] { band.nudge (b == 1 ? 2 : 0, steps); };
        if (held < 0) band.wheel (turn, [&] { return step (b); });
        else { turn(); at.y = band.get (0); }                           // a part of the drag
    }
    juce::Point<float> placeOf (int b) const { return { xOf (set.v[(size_t) (b == 0 ? 1 : b == 1 ? 3 : 6)]), yOf (set.v[(size_t) (b == 0 ? 0 : b == 1 ? 2 : 5)]) }; }
private:
    static constexpr float octaves = 9.9657843f;                        // 20 Hz to 20 kHz
    Services& services;
    StSynthProcessor& proc;
    std::vector<std::unique_ptr<Together>> bands;                       // gain, frequency (, Q)
    Scene set, live;                                                    // as set, and with modulation
    st::ValueEntry field;
    int over = -1, held = -1, turned = -1;                              // turned: by the wheel, which takes the point away from under the pointer
    juce::Point<float> at, last;

    float perDb() const { return ((float) getHeight() * 0.5f - 10.0f) / 20.0f; }
    float xOf (float hz) const { return (float) getWidth() * std::log2 (hz / 20.0f) / octaves; }
    float hzAt (float x) const { return 20.0f * std::exp2 (octaves * x / (float) getWidth()); }
    float yOf (float db) const { return (float) getHeight() * 0.5f - perDb() * db; }
    int bandAt (juce::Point<float> p) const
    {
        int best = -1;
        float nearest = 16.0f;
        for (int b = 0; b < 3; ++b) if (const float d = placeOf (b).getDistanceFrom (p); d < nearest) { nearest = d; best = b; }
        return best;
    }
    void point (int b)
    {
        if (b == over) return;
        over = b;
        setMouseCursor (b >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
        repaint();
    }
    juce::String step (int b) const
    {
        static constexpr const char* const names[] = { "EQ Low", "EQ Mid", "EQ High" };
        return juce::String (names[b]) + "  " + st::params::formatDb (bands[(size_t) b]->get (0), 1) + ", " + st::params::formatHz (bands[(size_t) b]->get (1));
    }
    void reset (int b)
    {
        static constexpr float defaults[][3] = { { 0.0f, 120.0f, 0.0f }, { 0.0f, 1000.0f, 0.9f }, { 0.0f, 7000.0f, 0.0f } };
        auto& band = *bands[(size_t) b];
        band.begin();
        for (size_t i = 0; i < (b == 1 ? 3u : 2u); ++i) band.set (i, defaults[b][i]);
        band.end (step (b));
    }
    void type (int b)
    {
        const auto p = placeOf (b).toInt();
        const auto area = juce::Rectangle<int> (78, 20).withCentre (p.translated (0, p.y < 40 ? 22 : -20)).constrainedWithin (getLocalBounds().reduced (4));
        field.open (*this, area, st::params::formatDb (bands[(size_t) b]->get (0), 1), [this, b] (const juce::String& t)
        {
            if (! t.containsAnyOf ("0123456789")) return;
            auto& band = *bands[(size_t) b];
            band.begin();
            // "400 Hz" and "2k" are places, everything else a gain
            if (t.containsIgnoreCase ("k") || t.containsIgnoreCase ("hz")) band.set (1, st::params::parseHz (t));
            else band.set (0, st::params::parseDb (t));
            band.end (step (b));
        });
        repaint();
    }
    void showMenu (int b)
    {
        juce::Component::SafePointer<EqDisplay> safe (this);
        st::showParameterMenu (*this, bands[(size_t) b]->param (0), [safe, b] { if (safe != nullptr) safe->reset (b); }, [&] (juce::PopupMenu& m)
        {
            m.addItem ("Enter gain or frequency...", [safe, b] { if (safe != nullptr) safe->type (b); });
            if (b != 1) return;
            juce::PopupMenu q;
            for (float v : { 0.3f, 0.5f, 0.7f, 0.9f, 1.4f, 2.0f, 4.0f, 8.0f })
                q.addItem ("Q " + juce::String (v, 1), true, std::abs (bands[1]->get (2) - v) < 0.02f, [safe, v]
                {
                    if (safe == nullptr) return;
                    auto& band = *safe->bands[1];
                    band.begin();
                    band.set (2, v);
                    band.end (safe->step (1));
                });
            m.addSubMenu ("Width", q);
        });
    }
};

/** Everything of one effect: picture, menus and dials, its switch and a few settings to begin with. */
class EffectEditor : public st::Popover, public Ticking
{
public:
    EffectEditor (Services& s, Fx f)
        : Popover (f == Fx::comp ? juce::String ("Compressor") : nameOf (f)), proc (s.getProcessor()), fx (f), reader (proc, f),
          on (s, ids::fx (f, "on"), green(), Switch::Look::slide), starts ("Starting points", [this] { showStarts(); })
    {
        setComponentID ("fxEditor");
        juce::Component::setTitle (nameOf (f));
        starts.setArrow (true);
        starts.setComponentID ("fxStarts");
        on.setComponentID ("fxOn");
        on.setTooltip ("On or off");
        addAndMakeVisible (on);
        addAndMakeVisible (starts);
        if (f == Fx::eq)        { eq = std::make_unique<EqDisplay> (s); addAndMakeVisible (*eq); }
        else if (f == Fx::comp) { comp = std::make_unique<CompDisplay>(); addAndMakeVisible (*comp); }
        else                    { picture = std::make_unique<FxDisplay> (f); picture->setComponentID ("fxPicture"); addAndMakeVisible (*picture); }
        if (hasTypes (f))
        {
            type = std::make_unique<Drop> (s, ids::fx (f, "type"));
            type->setComponentID ("fxType");
            addAndMakeVisible (*type);
        }
        if (f == Fx::delay)
        {
            division = std::make_unique<Drop> (s, ids::fx (f, "div"));
            division->setComponentID ("fxDivision");
            addAndMakeVisible (*division);
            sync = std::make_unique<ParamChip> (s, ids::fx (f, "sync"), -1, "Sync", ivory());
            sync->setTooltip ("Echoes in step with the song, or at a time of their own");
            sync->setComponentID ("fxSync");
            addAndMakeVisible (*sync);
        }
        static constexpr const char* duck = "Steps back while you play, comes forward in the gaps";
        static const std::array<std::vector<std::pair<const char*, const char*>>, (size_t) kNumFx> captions { {
            { { "Amount", nullptr }, { "Tone", "Darker to the left, brighter to the right" }, { "Mix", nullptr } },
            { { "Rate", nullptr }, { "Depth", nullptr }, { "Delay", "How far behind the copies are" }, { "Mix", nullptr } },
            { { "Rate", nullptr }, { "Depth", nullptr }, { "Centre", "The frequency it sweeps around" }, { "Feedback", "Sharper peaks; below 0 it sounds hollow" }, { "Mix", nullptr } },
            { { "Time", nullptr }, { "Feedback", nullptr }, { "Tone", "Each echo darker or thinner than the one before" }, { "Width", "Echoes from one side to the other" }, { "Mix", nullptr }, { "Duck", duck } },
            { { "Decay", nullptr }, { "Size", nullptr }, { "Pre-delay", nullptr }, { "Tone", nullptr }, { "Mix", nullptr }, { "Duck", duck } },
            { { "Gain", nullptr }, { "Freq", nullptr }, { "Gain", nullptr }, { "Freq", nullptr }, { "Q", "Higher is narrower" }, { "Gain", nullptr }, { "Freq", nullptr } },
            { { "Amount", "Lowers the threshold and raises the ratio; the level stays" }, { "Attack", nullptr }, { "Release", nullptr }, { "Mix", nullptr } },
            { { "Width", "100% leaves the sides as they are" }, { "Mono below", "Under this frequency everything is in the middle" } } } };
        int k = 0;
        for (auto& [caption, tip] : captions[(size_t) f])
        {
            auto& d = *dials.emplace_back (std::make_unique<Dial> (s, target::id (targetOf (f, k++)), caption, ivory()));
            d.setShowsValue (true);
            if (tip != nullptr) d.setTooltip (tip);
            d.setComponentID (d.getParameter().getParameterID());
            addAndMakeVisible (d);
        }
        tick (0.0);
    }
    static juce::Point<int> pictureSize (Fx f)
    {
        switch (f)
        {
            case Fx::delay:  return { 464, 96 };
            case Fx::reverb: return { 396, 96 };
            case Fx::eq:     return { 424, 168 };
            case Fx::comp:   return { 332, 112 };
            case Fx::drive: case Fx::chorus: case Fx::phaser: case Fx::width: break;
        }
        return { 332, 96 };
    }
    static juce::Point<int> panelSize (Fx f) { const auto p = pictureSize (f); return { p.x + 36, 48 + p.y + (f == Fx::eq ? 96 : 80) + 10 }; }

    /** One of the starting points, by number. */
    void handleCommandMessage (int n) override { if (juce::isPositiveAndBelow (n, (int) startsOf (fx).size())) choose (proc, fx, startsOf (fx)[(size_t) n]); }
    void tick (double dt) override
    {
        const auto now = reader.read (dt);
        if (eq != nullptr) eq->show (now);
        if (comp != nullptr) comp->show (now, dt);
        if (picture != nullptr) picture->show (now);
        if (type != nullptr && now.type != std::exchange (typeTold, now.type)) type->setTooltip (typeTip (fx, now.type));
        if (sync == nullptr) return;
        const bool inStep = now.division >= 0;
        if (inStep != division->isVisible() || inStep == dials[0]->isVisible())
        {
            division->setVisible (inStep);
            dials[0]->setVisible (! inStep);
            repaint();
        }
    }
private:
    StSynthProcessor& proc;
    const Fx fx;
    SceneReader reader;
    Switch on;
    Chip starts;
    std::unique_ptr<FxDisplay> picture;
    std::unique_ptr<CompDisplay> comp;
    std::unique_ptr<EqDisplay> eq;
    std::unique_ptr<Drop> type, division;
    std::unique_ptr<ParamChip> sync;
    std::vector<std::unique_ptr<Dial>> dials;
    int typeTold = -1;                                                  // whose tooltip it has
    std::vector<float> groups;                                          // EQ: where each band's dials begin and end

    void layoutContent (juce::Rectangle<int> r) override
    {
        auto head = getHeaderBounds();
        on.setBounds (head.removeFromRight (30).withSizeKeepingCentre (26, 18));
        head.removeFromRight (8);
        starts.setBounds (head.removeFromRight (108).withSizeKeepingCentre (108, 20));
        const auto size = pictureSize (fx);
        const auto top = r.removeFromTop (size.y);
        for (juce::Component* c : { (juce::Component*) picture.get(), (juce::Component*) comp.get(), (juce::Component*) eq.get() }) if (c != nullptr) c->setBounds (top);
        const float y = (float) top.getBottom() + (fx == Fx::eq ? 47.0f : 31.0f), left = (float) r.getX(), w = (float) r.getWidth();
        if (fx == Fx::eq)
        {
            groups = { left, left + w * 2.0f / 7.0f, left + w * 5.0f / 7.0f, left + w };
            for (size_t i = 0; i < dials.size(); ++i) dials[i]->centreAt (left + w * ((float) i + 0.5f) / 7.0f, y, 58);
            return;
        }
        float x = left;
        if (type != nullptr)
        {
            const int wide = fx == Fx::drive ? 104 : fx == Fx::chorus ? 88 : fx == Fx::reverb ? 82 : 72;
            type->setBounds ((int) x, (int) y - 11, wide, 22);
            x += (float) wide + 6.0f;
        }
        if (sync != nullptr)
        {
            x += 6.0f;
            sync->setBounds ((int) x, (int) y - 11, 42, 22);
            x += 48.0f;
            division->setBounds ((int) x, (int) y - 11, 66, 22);
            dials[0]->centreAt (x + 33.0f, y, 60);                      // the time stands in the same place
            x += 70.0f;
        }
        // the mix comes last, whatever the order of the parameters
        std::vector<Dial*> row;
        for (size_t i = sync != nullptr ? 1 : 0; i < dials.size(); ++i) row.push_back (dials[i].get());
        if (fx == Fx::delay || fx == Fx::reverb) std::swap (row[row.size() - 1], row[row.size() - 2]);
        const float apart = (left + w - x) / (float) row.size();
        for (size_t i = 0; i < row.size(); ++i) row[i]->centreAt (x + apart * ((float) i + 0.5f), y, juce::jmin (74, (int) apart));
    }
    void paintContent (juce::Graphics& g) override
    {
        auto below = [&g] (const Drop* d, const char* caption) { if (d != nullptr && d->isVisible()) text (g, caption, d->getBounds().toFloat().getCentreX(), (float) d->getBounds().getCentreY() + 28.0f, 10.0f, ink(), Anchor::centre); };
        below (type.get(), "Type");
        below (division.get(), "Time");
        if (groups.empty()) return;
        static constexpr const char* const names[] = { "Low", "Middle", "High" };
        const float y = (float) eq->getBottom() + 20.0f;
        for (size_t i = 0; i < 3; ++i)
        {
            text (g, names[i], (groups[i] + groups[i + 1]) * 0.5f, y, 10.5f, quiet(), Anchor::centre);
            if (i > 0) st::paint::fadedLine (g, { groups[i], y - 6.0f }, { groups[i], y + 66.0f }, juce::Colours::white.withAlpha (0.14f));
        }
    }
    void showStarts()
    {
        juce::PopupMenu m;
        addStarts (m, *this, proc, fx);
        st::showMenu (m, &starts);
    }
};

}

std::unique_ptr<View> makeEffectsPanel (Services& s) { return std::make_unique<EffectsPanel> (s); }
std::unique_ptr<st::Popover> makeEffectEditor (Services& s, Fx f, juce::Point<int>& size)
{
    size = EffectEditor::panelSize (f);
    return std::make_unique<EffectEditor> (s, f);
}

} // namespace stsynth
