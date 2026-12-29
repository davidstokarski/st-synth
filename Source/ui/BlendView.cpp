#include "ModBinder.h"
#include "Panels.h"
#include "Silk.h"

/*  The Blend page: a map with a hill for each source. Every note runs along a path over it and hears a source the louder the nearer its
    hill is. To the right a card for each source, below the map the path and the first filter. */

namespace stsynth
{
using namespace style;

namespace
{
using Point = juce::Point<float>;
using st::params::Ref;
constexpr float kMapW = 930.0f, kMapH = 498.0f;

Point toMap (MapPoint p) { return { p.x * kMapW, p.y * kMapH }; }
MapPoint fromMap (Point p) { return { juce::jlimit (0.0f, 1.0f, p.x / kMapW), juce::jlimit (0.0f, 1.0f, p.y / kMapH) }; }
juce::Rectangle<float> around (Point c, float r) { return { c.x - r, c.y - r, 2.0f * r, 2.0f * r }; }

//==============================================================================
/** What the parts of the page share: the parameters of the map, the path, the sources' names, and the edits that go across all of it. */
class Model : private juce::ChangeListener, private juce::ValueTree::Listener
{
public:
    explicit Model (Services& s) : services (s), proc (s.getProcessor())
    {
        static const char* const axes[] = { "ax", "ay", "bx", "by", "cx", "cy", "dx", "dy" };
        for (size_t i = 0; i < 8; ++i) place[i].bind (proc.apvts, ids::blend (axes[i]));
        for (int i = 0; i < kNumSources; ++i)
        {
            const auto n = (size_t) i;
            level[n].bind (proc.apvts, ids::source (i, "level"));
            on[n].bind (proc.apvts, ids::source (i, "on"));
            type[n].bind (proc.apvts, ids::source (i, "type"));
        }
        mapOn.bind (proc.apvts, ids::blend ("on"));
        mode.bind (proc.apvts, ids::blend ("mode"));
        pathType.bind (proc.apvts, ids::blend ("path"));
        smooth.bind (proc.apvts, ids::blend ("smooth"));
        offset.bind (proc.apvts, ids::blend ("offset"));
        focus.bind (proc.apvts, ids::blend ("focus"));
        proc.patch.addChangeListener (this);
        proc.library.addChangeListener (this);
        proc.apvts.state.addListener (this);
        if (proc.uiState[soloPreset].toString() != proc.presets.getCurrentName()) forgetSolo();
        tick();
    }
    ~Model() override
    {
        proc.apvts.state.removeListener (this);
        proc.library.removeChangeListener (this);
        proc.patch.removeChangeListener (this);
    }

    Services& services;
    StSynthProcessor& proc;
    std::array<Ref, 8> place;                                       // x and y of each hill
    std::array<Ref, kNumSources> level, on, type;
    Ref mapOn, mode, pathType, smooth, offset, focus;

    void tick()
    {
        std::array<int, kNumSources> types;
        for (size_t i = 0; i < types.size(); ++i) types[i] = type[i].getInt();
        if (! stale && types == namedTypes) return;
        stale = false;
        namedTypes = types;
        path = proc.patch.getPath();
        for (int i = 0; i < kNumSources; ++i) names[(size_t) i] = proc.library.describe (i, getType (i));
        ++version;
    }
    /** Goes up when the path or a name has changed. */
    int getVersion() const noexcept { return version; }
    const PathData& getPath() const noexcept { return path; }
    void setPath (const PathData& p) { proc.patch.setPath (p); path = p; ++version; }
    const juce::String& getName (int s) const { return names[(size_t) s]; }
    SourceType getType (int s) const { return (SourceType) type[(size_t) s].getInt(); }
    PathType getPathType() const { return (PathType) pathType.getInt(); }
    bool isVector() const { return (BlendMode) mode.getInt() == BlendMode::vector; }

    blend::Peaks getPeaks() const
    {
        blend::Peaks p;
        for (size_t i = 0; i < p.size(); ++i) p[i] = { place[2 * i].get(), place[2 * i + 1].get() };
        return p;
    }
    void setPeak (int s, MapPoint p)
    {
        for (int k = 0; k < 2; ++k) { auto& prm = *place[(size_t) (2 * s + k)].param; prm.setValueNotifyingHost (prm.convertTo0to1 (k == 0 ? p.x : p.y)); }
    }
    void resetPeak (int s)
    {
        const UndoStep step (proc, "Blend " + letter (s) + " to its place");
        for (int k = 0; k < 2; ++k) setWhole (place[(size_t) (2 * s + k)], place[(size_t) (2 * s + k)].param->convertFrom0to1 (place[(size_t) (2 * s + k)].param->getDefaultValue()));
    }
    void switchOn() { if (! mapOn.getBool()) setWhole (mapOn, 1.0f); }

    /** New places for the hills, well apart, and a new loop around the middle. */
    void randomise()
    {
        auto& r = juce::Random::getSystemRandom();
        blend::Peaks p;
        for (float apart = 330.0f; ; apart *= 0.97f)
        {
            for (auto& q : p) q = { 0.1f + 0.8f * r.nextFloat(), 0.17f + 0.68f * r.nextFloat() };
            bool good = true;
            for (size_t i = 0; i < p.size(); ++i) for (size_t j = 0; j < i; ++j) good = good && toMap (p[i]).getDistanceFrom (toMap (p[j])) > apart;
            if (good) break;
        }
        PathData loop;
        loop.count = 5 + r.nextInt (4);
        const float turn = r.nextFloat(), x = 0.42f + 0.16f * r.nextFloat(), y = 0.44f + 0.12f * r.nextFloat();
        for (int i = 0; i < loop.count; ++i)
        {
            const float a = juce::MathConstants<float>::twoPi * (turn + ((float) i + 0.5f * r.nextFloat()) / (float) loop.count), far = 0.16f + 0.22f * r.nextFloat();
            loop.points[(size_t) i] = { x + far * std::cos (a), y + 1.15f * far * std::sin (a) };
        }
        const UndoStep step (proc, "Random blend");
        for (size_t i = 0; i < p.size(); ++i) { setWhole (place[2 * i], p[i].x); setWhole (place[2 * i + 1], p[i].y); }
        setWhole (pathType, (float) (int) PathType::drawn);
        switchOn();
        setPath (loop);
    }
    void clearPath() { const UndoStep step (proc, "Clear blend path"); setPath (Patch::defaultPath()); }

    // ---- solo: the others are switched off, which of them were on is kept in the session
    unsigned getAudible() const { unsigned bits = 0; for (size_t i = 0; i < on.size(); ++i) if (on[i].getBool()) bits |= 1u << i; return bits; }
    /** The source that is heard alone, or -1. Over as soon as another one is switched on, however that happens. */
    int getSolo() const
    {
        const int s = proc.uiState.getProperty (solo, -1);
        return juce::isPositiveAndBelow (s, kNumSources) && getAudible() == 1u << s ? s : -1;
    }
    void toggleSolo (int s)
    {
        const int now = getSolo();
        const auto before = now >= 0 ? (unsigned) (int) proc.uiState[soloBefore] : getAudible();
        const UndoStep step (proc, now == s ? "Solo off" : "Solo " + letter (s));
        const auto next = now == s ? before : 1u << s;
        for (size_t i = 0; i < on.size(); ++i) setWhole (on[i], (float) ((next >> i) & 1u));
        // still known after the end, so that undo of it finds the solo again
        proc.uiState.setProperty (solo, now == s && before == 1u << s ? -1 : s, nullptr);
        proc.uiState.setProperty (soloBefore, (int) before, nullptr);
        proc.uiState.setProperty (soloPreset, proc.presets.getCurrentName(), nullptr);
    }

    /** How much of each source sounds (they add up to 1): of the newest note, or without one at the start of the path. */
    std::array<float, kNumSources> getShares() const
    {
        std::array<float, kNumSources> g {};
        const auto& f = proc.engine.feedback;
        if (f.newest.load (std::memory_order_relaxed) >= 0) for (size_t i = 0; i < g.size(); ++i) g[i] = f.blendGain[i].load (std::memory_order_relaxed);
        else g = blend::gains ((BlendMode) mode.getInt(), getPeaks(), getAudible(), blend::along (getPathType(), path, 0.0, smooth.get() * 0.01f), focus.get() * 0.01f);
        for (auto& v : g) v *= v;
        return g;
    }

private:
    static inline const juce::Identifier solo { "blend_solo" }, soloBefore { "blend_solo_before" }, soloPreset { "blend_solo_preset" };
    PathData path;
    std::array<juce::String, kNumSources> names;
    std::array<int, kNumSources> namedTypes {};
    bool stale = true;
    int version = 0;

    void setWhole (const Ref& r, float plain) { if (! juce::approximatelyEqual (r.get(), plain)) proc.setPlain (r.param->getParameterID(), plain); }
    void forgetSolo() { if (proc.uiState.hasProperty (solo)) proc.uiState.setProperty (solo, -1, nullptr); }
    void changeListenerCallback (juce::ChangeBroadcaster*) override { stale = true; }
    /** Another preset, the other side of A/B or a session: which sources were on before a solo no longer means anything. */
    void valueTreeRedirected (juce::ValueTree&) override { forgetSolo(); stale = true; }
};

//==============================================================================
/** The ground of the map: four hills over gentle waves, drawn as contour lines in the colours of the hills. Every pixel asks the height
    field how far away the next line is, so lines are smooth and unbroken at any scale and take the same time wherever the hills are. */
class Landscape
{
public:
    struct Hill { Point at; float height = 0.0f, colour = 0.0f; };          // colour 0 = grey

    /** Fills the whole image, which covers the map at `scale` pixels per unit. */
    void draw (juce::Image& image, float scale, const std::array<Hill, kNumSources>& hills)
    {
        survey (hills);
        const int w = image.getWidth(), h = image.getHeight();
        if (w != width || ! juce::exactlyEqual (scale, columnScale)) measureColumns (w, scale);
        const juce::Image::BitmapData out (image, juce::Image::BitmapData::writeOnly);
        const float unit = 1.0f / (float) cell, halfLine = 0.575f * scale + 0.5f;
        for (int py = 0; py < h; ++py)
        {
            const float y = ((float) py + 0.5f) / scale * unit;
            const int j = juce::jlimit (0, ny - 4, (int) y);
            readRow (j, y - (float) j);
            auto* row = reinterpret_cast<juce::uint32*> (out.getLinePointer (py));
            for (int i = 0; i + 1 < (int) starts.size(); ++i)
                if (const int from = starts[(size_t) i], n = starts[(size_t) i + 1] - from; n > 0) paintCell (i, row + from, part.data() + from, noise[(size_t) (py & 3)].data() + from, n, scale, halfLine);
        }
    }

private:
    // heights are kept on a grid, a node further out on every side than the map, and read through a cubic spline
    static constexpr int cell = 8, nx = 120, ny = 67, channels = 6;         // channels: the ground's colour, then the way from it to a line's
    float height[ny][nx], colours[channels][ny][nx];
    float across[nx], slopeAcross[nx], tint[channels][nx];                  // the row being drawn
    int width = 0;
    float columnScale = 0.0f;
    std::vector<int> starts;                                                // first pixel of each cell
    std::vector<float> part;                                                // of each pixel: place in its cell
    std::array<std::vector<float>, 4> noise;                                // of four rows: less than a step of a colour, so that the wide soft glows show no bands

    void survey (const std::array<Hill, kNumSources>& hills)
    {
        const auto& t = st::Theme::get();
        const auto base = t.bg0.interpolatedWith (t.bg1, 0.45f), grey = dim();
        auto rgb = [] (juce::Colour c) { return std::array<float, 3> { (float) c.getRed(), (float) c.getGreen(), (float) c.getBlue() }; };
        const auto baseC = rgb (base), greyC = rgb (grey);
        std::array<std::array<float, 3>, kNumSources> hillC;
        std::array<std::array<float, 4>, kNumSources> bend;
        for (int k = 0; k < kNumSources; ++k)
        {
            hillC[(size_t) k] = rgb (source (k));
            const auto a = (float) k;
            bend[(size_t) k] = { 0.13f * std::cos (2.0f * a), 0.13f * std::sin (2.0f * a), 0.07f * std::cos (a), 0.07f * std::sin (a) };
        }
        static constexpr float reach[] = { 124.0f, 120.0f, 122.0f, 112.0f };
        for (int j = 0; j < ny; ++j)
            for (int i = 0; i < nx; ++i)
            {
                const float x = (float) ((i - 1) * cell), y = (float) ((j - 1) * cell);
                std::array<float, kNumSources> far;
                float v = 0.09f * std::sin ((x + 12.0f) / 71.0f + (y + 50.0f) / 97.0f) + 0.06f * std::sin ((x + 12.0f) / 43.0f - (y + 50.0f) / 61.0f) + 0.05f;
                for (size_t k = 0; k < hills.size(); ++k)
                {
                    const float dx = x - hills[k].at.x, dy = y - hills[k].at.y, d = std::sqrt (dx * dx + dy * dy) + 1.0e-4f;
                    far[k] = d;
                    const float c = dx / d, s = dy / d, s2 = s * s, c2 = c * c;
                    const float sin3 = s * (3.0f - 4.0f * s2), cos3 = c * (4.0f * c2 - 3.0f), sin5 = s * (16.0f * s2 * s2 - 20.0f * s2 + 5.0f), cos5 = c * (16.0f * c2 * c2 - 20.0f * c2 + 5.0f);
                    const auto& b = bend[k];
                    const float r = reach[k] * (1.0f + sin3 * b[0] + cos3 * b[1] + sin5 * b[2] + cos5 * b[3]);
                    const float q = (0.8836f * dx * dx + 1.1664f * dy * dy) / (r * r);
                    if (q < 14.0f) v += hills[k].height * std::exp (-0.75f * q);
                }
                height[j][i] = v;
                const float strength = 0.45f + 0.5f * juce::jlimit (0.0f, 1.0f, v);
                for (size_t n = 0; n < 3; ++n)
                {
                    float ground = baseC[n];
                    for (size_t k = 0; k < hills.size(); ++k)
                    {
                        const float a = far[k] / 270.0f, glow = a < 0.5f ? 0.32f - 0.44f * a : juce::jmax (0.0f, 0.2f - 0.2f * a);
                        ground += hills[k].colour * glow * (hillC[k][n] - ground);
                    }
                    float line = ground + 0.27f * (greyC[n] - ground);
                    for (size_t k = 0; k < hills.size(); ++k)
                    {
                        const float a = far[k] / 215.0f, glow = a < 0.55f ? 1.0f - a * (0.15f / 0.55f) : juce::jmax (0.0f, (1.0f - a) * (0.85f / 0.45f));
                        line += hills[k].colour * strength * glow * (hillC[k][n] - line);
                    }
                    colours[n][j][i] = ground;
                    colours[n + 3][j][i] = line - ground;
                }
            }
    }
    void measureColumns (int w, float scale)
    {
        width = w;
        columnScale = scale;
        part.resize ((size_t) w);
        static constexpr float dither[4][4] = { { 0.03f, 0.53f, 0.16f, 0.66f }, { 0.78f, 0.28f, 0.91f, 0.41f }, { 0.22f, 0.72f, 0.09f, 0.59f }, { 0.97f, 0.47f, 0.84f, 0.34f } };
        for (size_t row = 0; row < noise.size(); ++row)
        {
            noise[row].resize ((size_t) w);
            for (size_t px = 0; px < (size_t) w; ++px) noise[row][px] = dither[row][px & 3];
        }
        starts.assign (1, 0);
        int last = 0;
        for (int px = 0; px < w; ++px)
        {
            const float x = ((float) px + 0.5f) / scale / (float) cell;
            const int i = juce::jlimit (0, nx - 4, (int) x);
            part[(size_t) px] = x - (float) i;
            for (; last < i; ++last) starts.push_back (px);
        }
        starts.push_back (w);
    }
    void readRow (int j, float t)
    {
        const float u = 1.0f - t, t2 = t * t;
        const float w0 = u * u * u / 6.0f, w1 = (4.0f - 6.0f * t2 + 3.0f * t2 * t) / 6.0f, w3 = t2 * t / 6.0f, w2 = 1.0f - w0 - w1 - w3;
        const float s0 = -0.5f * u * u, s1 = 1.5f * t2 - 2.0f * t, s3 = 0.5f * t2, s2 = -s0 - s1 - s3;
        const float *a = height[j], *b = height[j + 1], *c = height[j + 2], *d = height[j + 3];
        for (int i = 0; i < nx; ++i) across[i] = w0 * a[i] + w1 * b[i] + w2 * c[i] + w3 * d[i];
        for (int i = 0; i < nx; ++i) slopeAcross[i] = s0 * a[i] + s1 * b[i] + s2 * c[i] + s3 * d[i];
        for (int n = 0; n < channels; ++n)
        {
            const float *from = colours[n][j + 1], *to = colours[n][j + 2];
            for (int i = 0; i < nx; ++i) tint[n][i] = from[i] + t * (to[i] - from[i]);
        }
    }
    /** The pixels of one row that lie in one cell of the grid. In one loop, which the compiler turns into vectors. */
    void paintCell (int i, juce::uint32* __restrict out, const float* __restrict t, const float* __restrict d, int n, float scale, float halfLine) const
    {
        struct Cubic { float a, b, c, d; };
        auto spline = [] (const float* p) { return Cubic { (p[0] + 4.0f * p[1] + p[2]) / 6.0f, 0.5f * (p[2] - p[0]), 0.5f * (p[0] - 2.0f * p[1] + p[2]), (p[3] - p[0] + 3.0f * (p[1] - p[2])) / 6.0f }; };
        const auto h = spline (across + i), s = spline (slopeAcross + i);
        float from[channels], by[channels];
        for (int k = 0; k < channels; ++k) { from[k] = tint[k][i + 1]; by[k] = tint[k][i + 2] - from[k]; }
        const float r0 = from[0], g0 = from[1], b0 = from[2], lr0 = from[3], lg0 = from[4], lb0 = from[5], r1 = by[0], g1 = by[1], b1 = by[2], lr1 = by[3], lg1 = by[4], lb1 = by[5];
        const float perUnit = scale * (float) cell;
        for (int px = 0; px < n; ++px)
        {
            const float x = t[px];
            const float v = h.a + x * (h.b + x * (h.c + x * h.d)), dx = h.b + x * (2.0f * h.c + x * 3.0f * h.d), dy = s.a + x * (s.b + x * (s.c + x * s.d));
            // lines lie at -0.02, 0.05 .. 0.26, 0.34 .. 0.98, and further apart above, where hills have come together
            const bool low = v < 0.26f, high = v > 0.98f;
            const float first = low ? -0.02f : high ? 0.98f : 0.26f, gap = low ? 0.07f : high ? 0.27f : 0.08f, perGap = low ? 1.0f / 0.07f : high ? 1.0f / 0.27f : 1.0f / 0.08f;
            const float at = std::floor ((v - first) * perGap + 0.5f), nearest = at < 0.0f ? 0.0f : at;
            const float away = std::abs (v - first - nearest * gap) * perUnit / std::sqrt (dx * dx + dy * dy + 1.0e-9f);
            const float over = halfLine - away, cover = over < 0.0f ? 0.0f : over > 1.0f ? 1.0f : over;
            const auto red = (juce::uint32) (int) (r0 + x * r1 + cover * (lr0 + x * lr1) + d[px]), green = (juce::uint32) (int) (g0 + x * g1 + cover * (lg0 + x * lg1) + d[px]),
                       blue = (juce::uint32) (int) (b0 + x * b1 + cover * (lb0 + x * lb1) + d[px]);
            out[px] = 0xff000000u | (red << 16) | (green << 8) | blue;
        }
    }
};

//==============================================================================
/** What is drawn by hand becomes a loop of at most 16 points: those the line needs most (Douglas-Peucker). */
PathData simplified (const std::vector<Point>& stroke)
{
    std::vector<size_t> kept;
    for (float tolerance = 4.0f; ; tolerance *= 1.3f)
    {
        kept = { 0 };
        const std::function<void (size_t, size_t)> split = [&] (size_t a, size_t b)
        {
            const juce::Line<float> line (stroke[a], stroke[b]);
            float most = tolerance;
            size_t at = 0;
            for (size_t i = a + 1; i < b; ++i)
            {
                Point nearest;
                const float d = line.getLength() > 1.0f ? line.getDistanceFromPoint (stroke[i], nearest) : stroke[i].getDistanceFrom (stroke[a]);
                if (d > most) { most = d; at = i; }
            }
            if (at > 0) { split (a, at); split (at, b); }
            else kept.push_back (b);
        };
        split (0, stroke.size() - 1);
        if (kept.size() <= 16) break;
    }
    if (kept.size() > 3 && stroke[kept.back()].getDistanceFrom (stroke.front()) < 45.0f) kept.pop_back();      // it closes by itself
    PathData p;
    for (auto i : kept) p.points[(size_t) p.count++] = fromMap (stroke[i]);
    return p;
}

/** The map: drag the hills and the points of the path; the notes that sound run along it. */
class Map : public juce::Component, public juce::TooltipClient
{
public:
    explicit Map (Model& m) : model (m), proc (m.proc)
    {
        setComponentID ("blend-map");
        setTitle ("Blend map");
        setSize ((int) kMapW, (int) kMapH);
        setMouseClickGrabsKeyboardFocus (false);
    }
    ~Map() override { letGo(); }

    /** The next stroke on the map becomes the path. */
    void setDrawing (bool b)
    {
        if (drawing == b) return;
        drawing = b;
        stroke.clear();
        hover = {};
        chosen = -1;
        if (b && isShowing()) { setWantsKeyboardFocus (true); grabKeyboardFocus(); }       // for Esc
        updateCursor();
        groundChanged();
    }
    bool isDrawing() const noexcept { return drawing; }

    void tick (double dt)
    {
        clock += dt;
        const bool vector = model.isVector();
        const auto peaks = model.getPeaks();
        bool changed = false;
        for (int i = 0; i < kNumSources; ++i)
        {
            auto& h = hills[(size_t) i];
            const bool on = model.on[(size_t) i].getBool();
            // the height follows the level, like the fourth part of its loudness; what is off has sunk
            const float size = 1.12f * std::pow (model.level[(size_t) i].get() * 0.01f, 0.33f);
            const auto at = vector ? corner (i) : toMap (peaks[(size_t) i]);
            h.x.setTarget (at.x);
            h.y.setTarget (at.y);
            h.height.setTarget (on ? size : 0.35f * size);
            h.colour.setTarget (on ? 1.0f : 0.0f);
            if (! opened || (held.what == What::hill && held.index == i)) { h.x.snap (at.x); h.y.snap (at.y); }
            if (! opened) { h.height.snap (h.height.target); h.colour.snap (h.colour.target); }
            h.x.tick (dt, 16.0f);
            h.y.tick (dt, 16.0f);
            h.height.tick (dt, 12.0f);
            h.colour.tick (dt, 12.0f);
            const Landscape::Hill now { { h.x, h.y }, h.height, h.colour };
            auto& last = drawn[(size_t) i];
            if (now.at != last.at || ! juce::exactlyEqual (now.height, last.height) || ! juce::exactlyEqual (now.colour, last.colour)) { last = now; landValid = false; changed = true; }
        }
        lit.setTarget (model.mapOn.getBool() ? 1.0f : 0.0f);
        if (! opened) lit.snap (lit.target);
        lit.tick (dt, 14.0f);
        opened = true;

        const PathState path { model.getVersion(), model.getPathType(), model.smooth.get() };
        if (! (path == shownPath)) { shownPath = path; samplePath(); shapePath(); measureNames(); groundValid = false; changed = true; }
        if (! juce::exactlyEqual (lit.current, shownLit)) { shownLit = lit; groundValid = false; changed = true; }
        if (changed) { placeNames(); repaint(); }
        tickNotes (dt);
    }

    //==============================================================================
    void paint (juce::Graphics& g) override
    {
        const float scale = g.getInternalContext().getPhysicalPixelScaleFactor();
        if (land.isNull() || std::abs (scale - landScale) > 0.001f)
        {
            landScale = scale;
            const int w = juce::jmax (1, juce::roundToInt (kMapW * scale)), h = juce::jmax (1, juce::roundToInt (kMapH * scale));
            land = juce::Image (juce::Image::ARGB, w, h, false);
            ground = juce::Image (juce::Image::ARGB, w, h, true);
            landValid = false;
        }
        if (! landValid) { landscape.draw (land, scale, drawn); landValid = true; groundValid = false; }
        if (! groundValid) { paintGround (scale); groundValid = true; }
        g.drawImageTransformed (ground, juce::AffineTransform::scale (kMapW / (float) ground.getWidth(), kMapH / (float) ground.getHeight()));

        for (int i = 0; i < kNumSources; ++i) if (g.clipRegionIntersects (hillArea (i))) paintHill (g, i);
        paintHover (g);
        for (auto& n : notes) if (n.on && g.clipRegionIntersects (n.area)) paintNote (g, n);
        for (auto& l : labels) if (g.clipRegionIntersects (l.area.getSmallestIntegerContainer())) text (g, l.text, l.area.getX(), l.area.getBottom() - 3.4f, 12.0f, white().withAlpha (l.strength));
    }

    //==============================================================================
    void mouseMove (const juce::MouseEvent& e) override { setHover (drawing ? Hit() : hitAt (e.position), e.position); }
    void mouseExit (const juce::MouseEvent&) override { setHover ({}, {}); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto hit = drawing ? Hit() : hitAt (e.position);
        if (e.mods.isPopupMenu()) { showMenuFor (hit, e.position); return; }
        letGo();
        if (drawing) { stroke = { inside (e.position) }; repaint(); return; }
        if (! model.mapOn.getBool()) { step = std::make_unique<UndoStep> (proc, "Blend on"); model.switchOn(); }
        if (hit.what == What::hill && (e.mods.isCommandDown() || e.mods.isAltDown())) { if (! model.isVector()) model.resetPeak (hit.index); return; }
        choose (hit.what == What::point ? hit.index : -1);
        if (hit.what == What::hill && model.isVector()) return;
        held = hit;
        moved = false;
        pointer = e.position;
        heldAt = placeOf (hit);
        before = model.getPath();
        keepLeft();
        setHover (hit, e.position);
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (drawing)
        {
            if (stroke.empty()) return;
            if (const auto p = inside (e.position); p.getDistanceFrom (stroke.back()) > 2.0f) { stroke.push_back (p); repaint(); }
            return;
        }
        if (held.what == What::nothing || held.what == What::line) return;
        if (! isAsLeft()) { letGo(); return; }
        if (! moved)
        {
            if (e.position.getDistanceFrom (pointer) < 2.0f) return;
            moved = true;
            if (step == nullptr) step = std::make_unique<UndoStep> (proc, held.what == What::hill ? "Blend " + letter (held.index) + " place" : juce::String ("Blend path"));
            if (held.what == What::hill) for (int k = 0; k < 2; ++k) model.place[(size_t) (2 * held.index + k)].param->beginChangeGesture();
        }
        heldAt += (e.position - pointer) * (e.mods.isShiftDown() ? 0.2f : 1.0f);
        pointer = e.position;
        const Point to { juce::jlimit (0.0f, kMapW, heldAt.x), juce::jlimit (0.0f, kMapH, heldAt.y) };
        if (held.what == What::hill) model.setPeak (held.index, fromMap (to));
        else if (held.what == What::size) model.setPath (sizedTo (std::abs (to.x / kMapW - 0.5f)));
        else
        {
            auto p = proc.patch.getPath();
            p.points[(size_t) held.index] = fromMap (to);
            model.setPath (p);
        }
        keepLeft();
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (drawing) { finishStroke(); return; }
        letGo();
        setHover (hitAt (e.position), e.position);
    }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (drawing || e.mods.isPopupMenu()) return;
        const auto hit = hitAt (e.position);
        letGo();
        if (hit.what == What::hill) model.services.showSource (hit.index);
        else if (hit.what == What::point) removePoint (hit.index);
        else if (hit.what == What::line) addPoint (e.position);
    }
    bool keyPressed (const juce::KeyPress& k) override
    {
        if (k == juce::KeyPress::escapeKey && drawing) { setDrawing (false); return true; }
        if ((k == juce::KeyPress::deleteKey || k == juce::KeyPress::backspaceKey) && chosen >= 0) { removePoint (chosen); return true; }
        return false;
    }
    void focusLost (FocusChangeType) override { choose (-1); }

    juce::String getTooltip() override
    {
        if (held.what != What::nothing) return {};
        if (drawing) return "Draw a line. It becomes the path and closes by itself";
        switch (hover.what)
        {
            case What::hill:  return model.isVector() ? juce::String ("In Vector mode the sources stay in the corners. Double-click opens the source in Home")
                                                      : juce::String ("Drag to move the source. Double-click opens it in Home, ") + st::platform::kCmdKey + "-click puts it back";
            case What::point: return model.getPathType() == PathType::still ? "Drag the point where all notes sound" : "Drag to bend the path. Double-click removes the point";
            case What::line:  return "Double-click adds a point";
            case What::size:  return "Drag to change the size";
            case What::nothing: break;
        }
        return model.mapOn.getBool() ? juce::String() : juce::String ("Click to switch the map on");
    }

private:
    enum class What { nothing, hill, point, size, line };
    struct Hit { What what = What::nothing; int index = 0; bool operator== (const Hit&) const = default; };
    struct PathState
    {
        int version = -1; PathType type = PathType::still; float smooth = 0.0f;
        bool operator== (const PathState& o) const { return version == o.version && type == o.type && juce::exactlyEqual (smooth, o.smooth); }
    };
    struct Moving { st::Animated x, y, height, colour; };
    struct Name
    {
        juce::String title, kind;
        float width = 0.0f, x = 0.0f, titleY = 0.0f, kindY = 0.0f;
        bool operator== (const Name& o) const { return title == o.title && kind == o.kind && juce::exactlyEqual (x, o.x) && juce::exactlyEqual (titleY, o.titleY) && juce::exactlyEqual (kindY, o.kindY); }
    };
    struct Writing
    {
        Name name;
        float on = 0.0f, strength = 0.0f;
        bool operator== (const Writing& o) const { return name == o.name && juce::exactlyEqual (on, o.on) && juce::exactlyEqual (strength, o.strength); }
    };
    struct Note
    {
        bool on = false;
        int note = -1;
        Point at;
        float strength = 0.0f;
        std::vector<std::pair<Point, double>> trail;            // where it was, and when
        int side = -1;                                          // where its name is (see sides)
        Point namePlace;                                        // the middle of it, seen from the dot
        juce::Rectangle<int> area;
    };
    struct Label { juce::String text; juce::Rectangle<float> area; float strength; };
    static constexpr float edge = 9.0f;                         // markers stay this far inside
    const juce::Rectangle<float> switches { 7.0f, 12.0f, 204.0f, 22.0f }, chance { 860.0f, 12.0f, 58.0f, 22.0f };     // the buttons on the map
    static constexpr double trailSeconds = 0.8;
    static constexpr float longestTrail = 240.0f;               // of the fast ones

    Model& model;
    StSynthProcessor& proc;
    Landscape landscape;
    juce::Image land, ground;                                   // the hills; and with the path on them
    float landScale = 0.0f, shownLit = -1.0f;
    bool landValid = false, groundValid = false, opened = false;
    std::array<Moving, kNumSources> hills;
    std::array<Landscape::Hill, kNumSources> drawn;
    std::array<Name, kNumSources> names;
    std::array<RestingPicture<Writing>, kNumSources> writing;   // the names; their dark edge takes long to draw
    st::Animated lit;                                           // the map is on
    PathState shownPath;
    std::vector<Point> line;                                    // the path, closed
    juce::Path band, dots;                                      // and drawn
    std::vector<size_t> knots;                                  // where in `line` its points lie
    std::array<Note, kMaxVoices> notes;
    std::vector<Label> labels;
    std::map<juce::String, float> nameWidths;                   // of the notes' names: measuring takes longer than drawing
    double clock = 0.0;

    Hit hover, held;
    Point hoverAt, pointer, heldAt;
    PathData before, leftPath;                                  // the path when it was taken hold of; as the last move left it
    MapPoint leftPeak {};                                       // the same of the hill
    bool moved = false, drawing = false;
    int chosen = -1;                                            // the point that Delete removes
    std::vector<Point> stroke;
    std::unique_ptr<UndoStep> step;

    static Point corner (int s) { return { s == 0 || s == 3 ? 100.0f : kMapW - 100.0f, s < 2 ? 100.0f : kMapH - 96.0f }; }
    static Point inside (Point p) { return { juce::jlimit (edge, kMapW - edge, p.x), juce::jlimit (edge, kMapH - edge, p.y) }; }
    /** Where a hill's marker is drawn and taken hold of: beside the buttons if the hill lies under them. */
    Point hillPlace (int i) const
    {
        constexpr float room = 14.0f;
        const auto p = inside (drawn[(size_t) i].at);
        for (const auto& r : { switches.expanded (room), chance.expanded (room) })
        {
            if (! r.contains (p)) continue;
            Point best (p.x, r.getBottom());
            for (const auto x : { r.getX(), r.getRight() }) if (x >= edge && x <= kMapW - edge && std::abs (x - p.x) < best.getDistanceFrom (p)) best = { x, p.y };
            return best;
        }
        return p;
    }
    void groundChanged() { groundValid = false; repaint(); }
    void updateCursor()
    {
        const bool grab = hover.what == What::point || (hover.what == What::hill && ! model.isVector());
        setMouseCursor (drawing ? juce::MouseCursor::CrosshairCursor : grab ? juce::MouseCursor::DraggingHandCursor : hover.what == What::size ? juce::MouseCursor::LeftRightResizeCursor
                        : hover.what != What::nothing || ! model.mapOn.getBool() ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    }

    //==============================================================================
    void samplePath()
    {
        line.clear();
        knots.clear();
        const auto& p = model.getPath();
        const auto type = shownPath.type;
        if (chosen >= p.count) chosen = -1;
        if (type == PathType::still || type == PathType::wander) return;
        constexpr int n = 420;
        line.reserve ((size_t) n);
        for (int i = 0; i < n; ++i) line.push_back (toMap (blend::along (type, p, (double) i / n, shownPath.smooth * 0.01f)));
        if (type != PathType::drawn) return;
        // the line goes through every point: from one to the next, the first place that is as near as it gets
        float length = 0.0f;
        for (size_t i = 0; i < line.size(); ++i) length += line[i].getDistanceFrom (line[(i + 1) % line.size()]);
        const float near = 0.8f * length / (float) n + 0.5f;
        size_t at = 0;
        for (int k = 0; k < p.count; ++k)
        {
            const auto q = toMap (p.points[(size_t) k]);
            size_t i = at;
            while (i < line.size() && line[i].getDistanceFrom (q) > near) ++i;
            if (i < line.size()) { while (i + 1 < line.size() && line[i + 1].getDistanceFrom (q) < line[i].getDistanceFrom (q)) ++i; at = i; }
            knots.push_back (at);
        }
    }
    /** Circle and figure eight: the furthest point to the right shows their size and is dragged to change it. */
    Point sizeHandle() const { return toMap (blend::along (shownPath.type, model.getPath(), 0.25, 1.0f)); }
    /** Their size is how far the points of the path lie from the middle: moves those until it is `radius`. */
    PathData sizedTo (float radius) const
    {
        auto p = before;
        for (int round = 0; round < 6; ++round)
        {
            const float now = blend::along (shownPath.type, p, 0.25, 1.0f).x - 0.5f, by = juce::jlimit (0.2f, 5.0f, juce::jlimit (0.06f, 0.48f, radius) / juce::jmax (0.01f, now));
            if (std::abs (by - 1.0f) < 0.002f) break;
            for (int i = 0; i < p.count; ++i)
            {
                auto& q = p.points[(size_t) i];
                q = { juce::jlimit (0.0f, 1.0f, 0.5f + (q.x - 0.5f) * by), juce::jlimit (0.0f, 1.0f, 0.5f + (q.y - 0.5f) * by) };
            }
        }
        return p;
    }
    int numHandles() const { return shownPath.type == PathType::drawn ? model.getPath().count : shownPath.type == PathType::still ? juce::jmin (1, model.getPath().count) : 0; }
    Point placeOf (Hit h) const
    {
        if (h.what == What::hill) return toMap (model.getPeaks()[(size_t) h.index]);
        if (h.what == What::point && h.index < model.getPath().count) return toMap (model.getPath().points[(size_t) h.index]);
        return h.what == What::size ? sizeHandle() : Point();
    }
    Hit hitAt (Point p) const
    {
        Hit best;
        float least = 14.0f;
        for (int i = 0; i < kNumSources; ++i) if (const float d = hillPlace (i).getDistanceFrom (p); d < least) { least = d; best = { What::hill, i }; }
        least = juce::jmin (least, 10.0f);
        for (int i = 0; i < numHandles(); ++i) if (const float d = toMap (model.getPath().points[(size_t) i]).getDistanceFrom (p); d < least) { least = d; best = { What::point, i }; }
        if (shownPath.type == PathType::circle || shownPath.type == PathType::eight) if (sizeHandle().getDistanceFrom (p) < least) return { What::size, 0 };
        if (best.what == What::nothing && shownPath.type == PathType::drawn && ! line.empty() && nearestOnLine (p).getDistanceFrom (p) < 7.0f) return { What::line, 0 };
        return best;
    }
    size_t nearestIndex (Point p) const { return (size_t) std::distance (line.begin(), std::min_element (line.begin(), line.end(), [p] (Point a, Point b) { return a.getDistanceSquaredFrom (p) < b.getDistanceSquaredFrom (p); })); }
    Point nearestOnLine (Point p) const { return line[nearestIndex (p)]; }

    void setHover (Hit h, Point at)
    {
        if (h.what == What::line) at = nearestOnLine (at);
        if (h == hover && (h.what != What::line || at == hoverAt)) return;
        repaintHover();
        hover = h;
        hoverAt = h.what == What::line ? at : placeOf (h);
        if (h.what == What::hill) hoverAt = hillPlace (h.index);
        repaintHover();
        updateCursor();
    }
    void repaintHover() { if (hover.what != What::nothing) repaint (around (hoverAt, 18.0f).getSmallestIntegerContainer()); }
    void choose (int point)
    {
        if (point >= 0) { setWantsKeyboardFocus (true); grabKeyboardFocus(); }
        if (point == chosen) return;
        chosen = point;
        repaint();
    }
    void keepLeft()
    {
        if (held.what == What::hill) leftPeak = model.getPeaks()[(size_t) held.index]; else leftPath = proc.patch.getPath();
    }
    /** Whether what is held is where the hand has left it: a preset or an undo may have put something else there. */
    bool isAsLeft() const
    {
        auto same = [] (MapPoint a, MapPoint b) { return std::abs (a.x - b.x) + std::abs (a.y - b.y) < 1.0e-4f; };
        if (held.what == What::hill) return same (leftPeak, model.getPeaks()[(size_t) held.index]);
        const auto now = proc.patch.getPath();
        bool all = now.count == leftPath.count && (held.what != What::point || held.index < now.count);
        for (int i = 0; all && i < now.count; ++i) all = same (now.points[(size_t) i], leftPath.points[(size_t) i]);
        return all;
    }
    void letGo()
    {
        if (moved && held.what == What::hill) for (int k = 0; k < 2; ++k) model.place[(size_t) (2 * held.index + k)].param->endChangeGesture();
        held = {};
        moved = false;
        step.reset();
    }

    //==============================================================================
    void addPoint (Point p)
    {
        auto path = model.getPath();
        if (path.count >= kMaxPathPoints || line.empty()) return;
        const auto i = nearestIndex (p);
        const auto at = (int) std::distance (knots.begin(), std::upper_bound (knots.begin(), knots.end(), i));
        for (int k = path.count; k > at; --k) path.points[(size_t) k] = path.points[(size_t) k - 1];
        path.points[(size_t) at] = fromMap (line[i]);
        ++path.count;
        const UndoStep s (proc, "Add path point");
        model.setPath (path);
        choose (at);
    }
    void removePoint (int i)
    {
        auto path = model.getPath();
        if (shownPath.type != PathType::drawn || path.count <= 2 || i >= path.count) return;
        for (int k = i; k + 1 < path.count; ++k) path.points[(size_t) k] = path.points[(size_t) k + 1];
        --path.count;
        const UndoStep s (proc, "Remove path point");
        model.setPath (path);
        choose (-1);
        setHover ({}, {});
    }
    void finishStroke()
    {
        float length = 0.0f;
        for (size_t i = 1; i < stroke.size(); ++i) length += stroke[i].getDistanceFrom (stroke[i - 1]);
        if (length < 30.0f) { stroke.clear(); repaint(); return; }          // a click: still waiting for the line
        {
            const UndoStep s (proc, "Draw blend path");
            model.setPath (simplified (stroke));
            proc.setPlain (ids::blend ("path"), (float) (int) PathType::drawn);
            model.switchOn();
        }
        setDrawing (false);
    }
    void showMenuFor (Hit hit, Point p)
    {
        juce::PopupMenu m;
        auto item = [&m, safe = juce::Component::SafePointer<Map> (this)] (const juce::String& t, bool enabled, bool ticked, std::function<void (Map&)> f)
        {
            m.addItem (t, enabled, ticked, [safe, f] { if (safe != nullptr) f (*safe); });
        };
        if (hit.what == What::hill)
        {
            const int s = hit.index;
            m.addSectionHeader (letter (s) + "   " + model.getName (s));
            item ("On", true, model.on[(size_t) s].getBool(), [s] (Map& v) { const UndoStep now (v.proc, letter (s) + " on or off"); v.proc.setPlain (ids::source (s, "on"), v.model.on[(size_t) s].getBool() ? 0.0f : 1.0f); });
            item ("Solo", true, model.getSolo() == s, [s] (Map& v) { v.model.toggleSolo (s); });
            m.addSeparator();
            item ("Sound...", true, false, [s] (Map& v) { if (v.onChooseSound) v.onChooseSound (s); });
            item ("Open in Home", true, false, [s] (Map& v) { v.model.services.showSource (s); });
            item ("Reset place", ! model.isVector(), false, [s] (Map& v) { v.model.resetPeak (s); });
            m.addSeparator();
        }
        else if (hit.what == What::point && shownPath.type == PathType::drawn) item ("Remove point", model.getPath().count > 2, false, [i = hit.index] (Map& v) { v.removePoint (i); });
        else if (hit.what == What::line) item ("Add point", model.getPath().count < kMaxPathPoints, false, [p] (Map& v) { v.addPoint (p); });
        item ("Map on", true, model.mapOn.getBool(), [] (Map& v) { const UndoStep now (v.proc, "Blend on or off"); v.proc.setPlain (ids::blend ("on"), v.model.mapOn.getBool() ? 0.0f : 1.0f); });
        item ("Draw path", true, drawing, [] (Map& v) { v.setDrawing (! v.drawing); });
        item ("Clear path", true, false, [] (Map& v) { v.model.clearPath(); });
        item ("Random", true, false, [] (Map& v) { v.model.randomise(); });
        st::showMenu (m, this, {}, true);
    }

public:
    std::function<void (int source)> onChooseSound;

private:
    //==============================================================================
    void paintGround (float scale)
    {
        const juce::Rectangle<float> all (0.0f, 0.0f, kMapW, kMapH);
        if (juce::approximatelyEqual (lit.current, 1.0f))
        {
            const juce::Image::BitmapData from (land, juce::Image::BitmapData::readOnly);
            const juce::Image::BitmapData to (ground, juce::Image::BitmapData::writeOnly);
            for (int y = 0; y < to.height; ++y) std::memcpy (to.getLinePointer (y), from.getLinePointer (y), (size_t) to.width * (size_t) to.pixelStride);
        }
        if (lit < 1.0f)
        {
            juce::Graphics g (ground);
            g.addTransform (juce::AffineTransform::scale (scale));
            g.setColour (st::Theme::get().bg0);
            g.fillRect (all);
            g.setOpacity (0.5f + 0.5f * lit);
            g.drawImageTransformed (land, juce::AffineTransform::scale (kMapW / (float) land.getWidth(), kMapH / (float) land.getHeight()));
        }
        dissolve();
        juce::Graphics g (ground);                              // its handles can be dragged up to the edge, so they stay bright there
        g.addTransform (juce::AffineTransform::scale (scale));
        paintPath (g);
    }
    /** Towards its edges the map goes over into the sheet it lies on. */
    void dissolve()
    {
        const juce::Image::BitmapData out (ground, juce::Image::BitmapData::readWrite);
        auto shades = [] (int n, float size, float fadeIn, float fadeOut)
        {
            std::vector<int> v ((size_t) n);
            for (int i = 0; i < n; ++i)
            {
                const float x = ((float) i + 0.5f) * size / (float) n, a = juce::jlimit (0.0f, 1.0f, x / fadeIn), b = juce::jlimit (0.0f, 1.0f, (size - x) / fadeOut);
                v[(size_t) i] = juce::roundToInt (256.0f * a * a * (3.0f - 2.0f * a) * b * b * (3.0f - 2.0f * b));
            }
            return v;
        };
        const auto sideways = shades (out.width, kMapW, 44.0f, 62.0f), upright = shades (out.height, kMapH, 42.0f, 58.0f);
        for (int y = 0; y < out.height; ++y)
        {
            auto* pixel = reinterpret_cast<juce::PixelARGB*> (out.getLinePointer (y));
            for (int x = 0; x < out.width; ++x)
                if (const int a = sideways[(size_t) x] * upright[(size_t) y]; a < 65536) pixel[x].multiplyAlpha (a >> 8);
        }
    }
    /** The path as shapes to fill: a soft band, and dots with round ends, 1 long and 5 apart. */
    void shapePath()
    {
        band.clear();
        dots.clear();
        if (line.empty()) return;
        auto loop = lineThrough (line);
        loop.closeSubPath();
        juce::PathStrokeType (7.0f, juce::PathStrokeType::curved).createStrokedPath (band, loop);
        juce::Path dashes;
        float left = 0.0f;
        for (size_t i = 0; i < line.size(); ++i)
        {
            const auto a = line[i], b = line[(i + 1) % line.size()];
            const float d = a.getDistanceFrom (b);
            for (; left < d; left += 6.0f)
            {
                const auto p = a + (b - a) * (left / d);
                dashes.startNewSubPath (p);
                dashes.lineTo (p + (b - a) / d);
            }
            left -= d;
        }
        juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded).createStrokedPath (dots, dashes, {}, 4.0f);
    }
    void paintPath (juce::Graphics& g) const
    {
        const float strength = (0.35f + 0.65f * lit) * (drawing ? 0.35f : 1.0f);
        g.setColour (white().withAlpha (0.08f * strength));
        g.fillPath (band);
        g.setColour (white().withAlpha (strength));
        g.fillPath (dots);
        if (drawing) return;
        const bool still = shownPath.type == PathType::still;
        for (int i = 0; i < numHandles(); ++i)
        {
            const auto p = toMap (model.getPath().points[(size_t) i]);
            if (still) { g.setColour (white().withAlpha (0.08f * strength)); g.fillEllipse (around (p, 17.0f)); }
            paintHandle (g, p, still ? 5.0f : 3.5f, strength);
        }
        if (shownPath.type == PathType::circle || shownPath.type == PathType::eight) paintHandle (g, sizeHandle(), 3.5f, strength);
    }
    static void paintHandle (juce::Graphics& g, Point p, float r, float strength)
    {
        g.setColour (st::Theme::get().silkFace);
        g.fillEllipse (around (p, r));
        g.setColour (white().withAlpha (0.15f + 0.85f * strength));
        g.drawEllipse (around (p, r), 1.3f);
    }
    void paintHover (juce::Graphics& g)
    {
        if (chosen >= 0 && chosen < numHandles()) node (g, toMap (model.getPath().points[(size_t) chosen]), ivory(), 4.0f, true);
        const auto h = held.what != What::nothing ? held : hover;
        if (h.what == What::point && h.index < numHandles()) node (g, placeOf (h), white(), 4.0f, true);
        else if (h.what == What::size) node (g, sizeHandle(), white(), 4.0f, true);
        else if (h.what == What::line && held.what == What::nothing) { g.setColour (white().withAlpha (0.6f)); g.drawEllipse (around (hoverAt, 3.5f), 1.3f); }
        if (stroke.size() > 1)
        {
            const auto p = lineThrough (stroke);
            g.setColour (white().withAlpha (0.14f));
            g.strokePath (p, juce::PathStrokeType (8.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (white());
            g.strokePath (p, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }

    //==============================================================================
    void measureNames()
    {
        for (int i = 0; i < kNumSources; ++i)
        {
            auto& n = names[(size_t) i];
            n.title = model.getName (i);
            if (width (n.title, 15.0f, Weight::bold) > 170.0f)
            {
                while (n.title.length() > 1 && width (n.title + "...", 15.0f, Weight::bold) > 170.0f) n.title = n.title.dropLastCharacters (1);
                n.title = n.title.trimEnd() + "...";
            }
            n.kind = sourceTypeNames()[(int) model.getType (i)];
            n.width = juce::jmax (width (n.title, 15.0f, Weight::bold), width (n.kind, 11.0f));
        }
        placeNames();
    }
    /** Above the marker; or below, right or left of it, where nothing is in the way: the buttons, other markers and their names. */
    void placeNames()
    {
        for (int i = 0; i < kNumSources; ++i)
        {
            auto& n = names[(size_t) i];
            const auto p = hillPlace (i);
            const float half = 0.5f * n.width, aside = half + 17.0f;
            const Point places[] = { { p.x, p.y - 34.0f }, { p.x, p.y + 25.0f }, { p.x + aside, p.y - 2.0f }, { p.x - aside, p.y - 2.0f }, { p.x, 54.0f } };
            Name best = n;
            float least = 1.0e9f;
            for (int k = 0; k < 5; ++k)
            {
                n.x = juce::jlimit (half + 8.0f, kMapW - half - 8.0f, places[k].x);
                n.titleY = places[k].y;
                n.kindY = n.titleY + 15.0f;
                const auto area = nameArea (i);
                float cost = (float) k;
                auto covers = [&cost, &area] (juce::Rectangle<float> r) { const auto c = area.getIntersection (r); if (! c.isEmpty()) cost += 20.0f + c.getWidth() * c.getHeight(); };
                covers (switches);
                covers (chance);
                for (int o = 0; o < kNumSources; ++o) { covers (around (hillPlace (o), 9.0f)); if (o < i) covers (nameArea (o)); }
                if (area.getY() < 2.0f || area.getBottom() > kMapH - 2.0f) cost += 5000.0f;
                if (cost < least) { least = cost; best = n; }
            }
            n = best;
        }
    }
    juce::Rectangle<float> nameArea (int i) const { const auto& n = names[(size_t) i]; return { n.x - 0.5f * n.width - 3.0f, n.titleY - 15.0f, n.width + 6.0f, 35.0f }; }
    juce::Rectangle<int> hillArea (int i) const { return nameArea (i).getUnion (around (hillPlace (i), 18.0f)).getSmallestIntegerContainer(); }
    void paintHill (juce::Graphics& g, int i)
    {
        paintMarker (g, i);
        const auto& n = names[(size_t) i];
        const float on = drawn[(size_t) i].colour, strength = 0.6f + 0.4f * lit;
        writing[(size_t) i].draw (g, *this, hillArea (i), { n, on, strength }, [&] (juce::Graphics& p)
        {
            outlined (p, n.title, n.x, n.titleY, 15.0f, dim().interpolatedWith (white(), on).withAlpha (strength), Weight::bold);
            outlined (p, n.kind, n.x, n.kindY, 11.0f, dim().interpolatedWith (ink(), on).withAlpha (strength), Weight::semibold);
        });
    }
    void paintMarker (juce::Graphics& g, int i)
    {
        const auto p = hillPlace (i);
        const float on = drawn[(size_t) i].colour, strength = 0.6f + 0.4f * lit;
        const auto c = dim().interpolatedWith (source (i), on);
        const auto h = held.what != What::nothing ? held : hover;
        if (h == Hit { What::hill, i }) { g.setColour (c.withAlpha (0.25f)); g.fillEllipse (around (p, 15.0f)); }
        g.setColour (st::Theme::get().bg0);
        g.fillEllipse (around (p, 9.0f));
        g.setColour (c.withAlpha (strength));
        g.drawEllipse (around (p, 9.0f), 2.0f);
        g.fillEllipse (around (p, 3.0f));
    }
    /** Text with a dark edge, readable on the lines. */
    static void outlined (juce::Graphics& g, const juce::String& t, float x, float baseline, float em, juce::Colour c, Weight w)
    {
        juce::GlyphArrangement glyphs;
        glyphs.addLineOfText (font (em, w), t, 0.0f, 0.0f);
        juce::Path shape;
        glyphs.createPath (shape);
        const auto to = juce::AffineTransform::translation (x - 0.5f * glyphs.getBoundingBox (0, -1, true).getWidth(), baseline);
        const auto& theme = st::Theme::get();
        g.setColour (theme.bg1.interpolatedWith (theme.bg2, 0.5f).withAlpha (0.55f));
        g.strokePath (shape, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved), to);
        text (g, t, x, baseline, em, c, Anchor::centre, w);
    }

    //==============================================================================
    void tickNotes (double dt)
    {
        const auto& feedback = proc.engine.feedback;
        std::array<juce::Rectangle<int>, kMaxVoices> were;
        std::array<bool, kMaxVoices> changed {};
        bool any = false;
        for (size_t i = 0; i < notes.size(); ++i)
        {
            auto& n = notes[i];
            const auto& v = feedback.voices[i];
            were[i] = n.on ? n.area : juce::Rectangle<int>();
            const bool on = lit > 0.0f && v.sounding.load (std::memory_order_relaxed);      // without the map notes have no place on it
            if (! on) { changed[i] = n.on; any = any || n.on; n.on = false; n.trail.clear(); n.side = -1; continue; }
            const int note = v.note.load (std::memory_order_relaxed);
            const auto to = inside (toMap ({ v.mapX.load (std::memory_order_relaxed), v.mapY.load (std::memory_order_relaxed) }));
            // the sound says it once per block: between those the dot glides
            const bool fresh = ! n.on || (note != n.note && n.at.getDistanceFrom (to) > 40.0f);
            const auto at = fresh || n.at.getDistanceFrom (to) < 0.05f ? to : n.at + (to - n.at) * (1.0f - std::exp (-45.0f * (float) dt));
            const float strength = lit * (float) juce::roundToInt (32.0f * juce::jlimit (0.0f, 1.0f, 3.0f * v.level.load (std::memory_order_relaxed))) / 32.0f;
            if (fresh) n.trail.clear();
            if (n.trail.empty() || n.trail.back().first.getDistanceFrom (at) > 1.0f) n.trail.emplace_back (at, clock);
            const auto kept = std::find_if (n.trail.begin(), n.trail.end(), [this] (auto& t) { return t.second > clock - trailSeconds; });
            const bool shorter = kept != n.trail.begin() && n.trail.size() > 1;
            n.trail.erase (n.trail.begin(), kept);
            float length = 0.0f;
            for (size_t k = n.trail.size(); k-- > 1;)
                if ((length += n.trail[k].first.getDistanceFrom (n.trail[k - 1].first)) > longestTrail) { n.trail.erase (n.trail.begin(), n.trail.begin() + (std::ptrdiff_t) k); break; }
            changed[i] = fresh || shorter || at != n.at || note != n.note || ! juce::exactlyEqual (strength, n.strength);
            any = any || changed[i];
            n.on = true;
            n.note = note;
            n.at = at;
            n.strength = strength;
        }
        if (! any && ! namesMove) return;
        const auto old = labels;
        nameNotes (dt);
        for (size_t i = 0; i < labels.size() || i < old.size(); ++i)
        {
            const bool same = i < labels.size() && i < old.size() && labels[i].area == old[i].area && labels[i].text == old[i].text && juce::exactlyEqual (labels[i].strength, old[i].strength);
            if (same) continue;
            if (i < old.size()) repaint (old[i].area.expanded (1.0f).getSmallestIntegerContainer());
            if (i < labels.size()) repaint (labels[i].area.expanded (1.0f).getSmallestIntegerContainer());
        }
        for (size_t i = 0; i < notes.size(); ++i)
        {
            if (! changed[i]) continue;
            auto& n = notes[i];
            auto area = around (n.at, 14.0f);
            for (auto& t : n.trail) area = area.getUnion (around (t.first, 2.5f));
            n.area = area.getSmallestIntegerContainer();
            if (! were[i].isEmpty()) repaint (were[i]);
            if (n.on) repaint (n.area);
        }
    }
    bool namesMove = false;

    /** Writes the notes' names next to their dots: on the side that points away from the middle of the path, or where nothing else is.
        Dots in one place share a line. */
    void nameNotes (double dt)
    {
        labels.clear();
        namesMove = false;
        Point middle (0.5f * kMapW, 0.5f * kMapH);
        if (! line.empty()) middle = std::accumulate (line.begin(), line.end(), Point()) / (float) line.size();
        const bool flats = theory::prefersFlats (proc.getChoice (ids::key), proc.getChoice (ids::scale));
        std::array<bool, kMaxVoices> named {};
        for (size_t i = 0; i < notes.size(); ++i)
        {
            auto& n = notes[i];
            if (! n.on || named[i]) continue;
            std::vector<int> together { n.note };
            float strength = n.strength;
            for (size_t k = i + 1; k < notes.size(); ++k)
                if (notes[k].on && ! named[k] && notes[k].at.getDistanceFrom (n.at) < 6.0f) { named[k] = true; together.push_back (notes[k].note); strength = juce::jmax (strength, notes[k].strength); }
            std::sort (together.begin(), together.end());
            together.erase (std::unique (together.begin(), together.end()), together.end());
            juce::StringArray words;
            for (int k : together) if (words.size() < 6) words.add (signs (theory::noteName (k, flats)));
            if (together.size() > 6) words.add ("+" + juce::String (together.size() - 6));
            const auto t = words.joinIntoString ("  ");
            auto known = nameWidths.find (t);
            if (known == nameWidths.end()) known = nameWidths.emplace (t, width (t, 12.0f)).first;
            const float w = known->second, h = 15.0f;
            const Point sides[] = { { 0.0f, -23.0f }, { 18.0f + 0.5f * w, 0.0f }, { 0.0f, 23.0f }, { -18.0f - 0.5f * w, 0.0f },
                                    { 12.0f + 0.5f * w, -15.0f }, { 12.0f + 0.5f * w, 15.0f }, { -12.0f - 0.5f * w, 15.0f }, { -12.0f - 0.5f * w, -15.0f } };
            const auto out = n.at - middle;
            const int natural = out.x > std::abs (out.y) ? 1 : out.y > std::abs (out.x) ? 2 : 0;
            int best = 0;
            float least = 1.0e9f;
            for (int s = 0; s < 8; ++s)
            {
                const auto r = juce::Rectangle<float> (w, h).withCentre (n.at + sides[s]);
                float cost = (s == n.side ? 0.0f : 30.0f) + (s == natural ? 0.0f : 20.0f) + (float) s;
                auto covers = [&] (juce::Rectangle<float> o, float weight) { const auto c = r.getIntersection (o); cost += weight * juce::jmax (0.0f, c.getWidth()) * juce::jmax (0.0f, c.getHeight()); };
                for (auto& l : labels) covers (l.area, 3.0f);
                for (size_t k = 0; k < notes.size(); ++k) if (k != i && notes[k].on) covers (around (notes[k].at, 8.0f), 2.0f);
                for (int k = 0; k < kNumSources; ++k) { covers (nameArea (k), 1.0f); covers (around (hillPlace (k), 9.0f), 1.0f); }
                for (int k = 0; k < numHandles(); ++k) covers (around (toMap (model.getPath().points[(size_t) k]), 5.0f), 0.5f);
                for (size_t k = 0; k < line.size(); k += 2) if (r.contains (line[k])) { cost += 60.0f; break; }
                if (! juce::Rectangle<float> (4.0f, 4.0f, kMapW - 8.0f, kMapH - 8.0f).contains (r)) cost += 5000.0f;
                if (cost < least) { least = cost; best = s; }
            }
            if (n.side < 0) n.namePlace = sides[best];
            n.side = best;
            const auto rest = sides[best] - n.namePlace;
            if (rest.getDistanceFromOrigin() < 0.1f) n.namePlace = sides[best];
            else { n.namePlace += rest * (1.0f - std::exp (-18.0f * (float) dt)); namesMove = true; }
            labels.push_back ({ t, juce::Rectangle<float> (w, h).withCentre (n.at + n.namePlace), strength });
        }
    }

    void paintNote (juce::Graphics& g, const Note& n) const
    {
        // the way it came, fading: in pieces, each with a strength of its own
        const int points = (int) n.trail.size(), pieces = juce::jmin (8, points - 1);
        for (int k = 0; k < pieces; ++k)
        {
            juce::Path p;
            const int from = k * (points - 1) / pieces, to = (k + 1) * (points - 1) / pieces;
            p.startNewSubPath (n.trail[(size_t) from].first);
            for (int i = from + 1; i <= to; ++i) p.lineTo (n.trail[(size_t) i].first);
            if (k + 1 == pieces) p.lineTo (n.at);
            g.setColour (white().withAlpha (0.5f * n.strength * (float) (k + 1) / (float) pieces));
            g.strokePath (p, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved));
        }
        g.setColour (white().withAlpha (0.16f * n.strength));
        g.fillEllipse (around (n.at, 13.0f));
        g.setColour (ivory().withAlpha (n.strength));
        g.fillEllipse (around (n.at, 6.5f));
    }
};

//==============================================================================

/** Blend, Morph or Vector. While the map is off none is lit, and a press on any switches it on. */
class ModeChip : public ParamChip
{
public:
    ModeChip (Model& m, int i, const char* name, const char* tip) : ParamChip (m.services, ids::blend ("mode"), i, name, ivory()), model (m), index (i), text (name)
    {
        setComponentID ("blend-mode-" + juce::String (i));
        setTooltip (tip);
    }
    void tick() { if (const bool now = model.mapOn.getBool(); now != wasOn) { wasOn = now; repaint(); } }
    void paint (juce::Graphics& g) override
    {
        if (model.mapOn.getBool()) { ParamChip::paint (g); return; }
        const auto r = getLocalBounds().toFloat();
        slot (g, r, isMouseOver());
        style::text (g, text, r.getCentreX(), r.getCentreY() + 3.8f, 10.5f, isMouseOver() ? white() : isOn() ? quiet() : dim(), Anchor::centre);
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (model.mapOn.getBool() || e.mods.isPopupMenu()) { ParamChip::mouseDown (e); return; }
        UndoStep step (model.proc, "Blend on, " + text);
        model.switchOn();
        step.set (param, param.convertTo0to1 ((float) index));
    }
private:
    Model& model;
    const int index;
    const juce::String text;
    bool wasOn = true;
};

/** A dial on a choice: a slow drag gets to the next entry, too. */
class ChoiceDial : public Dial
{
public:
    ChoiceDial (Services& s, const juce::String& id, const juce::String& caption, juce::Colour c, float pixels) : Dial (s, id, caption, c), travel (pixels) {}
    void mouseDown (const juce::MouseEvent& e) override { Dial::mouseDown (e); at = normValue; last = e.position; }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! gestureActive) return;
        const auto d = e.position - last;
        last = e.position;
        at = juce::jlimit (0.0f, 1.0f, at + (0.35f * d.x - d.y) / travel);
        setNormalisedDuringEdit (at);
    }
private:
    const float travel;                         // pixels from the first to the last entry
    float at = 0.0f;
    Point last;
};

/** A dial of a card. Some mean nothing until something else is chosen (a warp, a loop): such a one is dim, and a press opens that menu. */
class CardDial : public Dial
{
public:
    CardDial (Model& m, int s, const char* suffix, const juce::String& captionToUse, const char* neededSuffix)
        : Dial (m.services, ids::source (s, suffix), captionToUse, source (s)), model (m), index (s), name (captionToUse), neededId (neededSuffix != nullptr ? ids::source (s, neededSuffix) : juce::String())
    {
        setComponentID ("blend-" + ids::source (s, suffix));
        if (neededId.isEmpty()) return;
        needed.bind (m.proc.apvts, neededId);
        extendContextMenu = [this] (juce::PopupMenu& menu) { juce::PopupMenu sub; addChoices (sub); menu.addSubMenu (needed.param->getName (32).fromFirstOccurrenceOf (" ", false, false), sub); };
    }
    void tick()
    {
        const int now = neededId.isEmpty() ? 1 : needed.getInt();
        if (now == shown) return;
        shown = now;
        const auto w = (Warp) now;
        setCaptionColour (now == 0 && ! isTone() ? dim() : ink());
        setColour (now == 0 && ! isTone() ? dim() : source (index));
        const bool named = now > 0 && isWarp() && ! (isTone() && (w == Warp::lowCut || w == Warp::highCut));
        setCaption (named ? shortName (w) : name);
        setTooltip (named && shortName (w) != warpNames()[now] ? warpNames()[now]
                    : now > 0 || isTone() ? juce::String() : isWarp() ? juce::String ("Click to choose a warp") : juce::String ("Click to choose a loop"));
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (isIdle() && ! isTone() && ! e.mods.isPopupMenu()) { juce::PopupMenu m; addChoices (m); st::showMenu (m, this); return; }
        Dial::mouseDown (e);
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (gestureActive && isIdle() && e.getDistanceFromDragStart() > 1) model.proc.setPlain (neededId, (float) (int) Warp::highCut);       // in the same undo step
        Dial::mouseDrag (e);
    }
    void mouseDoubleClick (const juce::MouseEvent& e) override { if (! isIdle() || isTone()) Dial::mouseDoubleClick (e); }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override { if (! isIdle()) Dial::mouseWheelMove (e, w); }
private:
    Model& model;
    const int index;
    const juce::String name, neededId;
    Ref needed;
    int shown = -1;
    /** Fits between its neighbours with the mark of a modulation. */
    static juce::String shortName (Warp w)
    {
        if (w == Warp::quantise) return "Quant";
        if (w == Warp::highCut) return "Hi Cut";
        if (w == Warp::ringSub) return "Ring";
        return warpNames()[(int) w].replace (" from ", " ").replace (" with ", " ");
    }
    bool isTone() const { return name == "Tone"; }
    bool isWarp() const { return neededId.endsWith ("t"); }
    bool isIdle() const { return neededId.isNotEmpty() && needed.getInt() == 0; }
    void addChoices (juce::PopupMenu& m)
    {
        const auto names = needed.param->getAllValueStrings();
        auto add = [this, &names] (juce::PopupMenu& to, int i)
        {
            to.addItem (names[i], true, i == needed.getInt(), [safe = juce::Component::SafePointer<CardDial> (this), i]
            {
                if (safe == nullptr) return;
                const UndoStep step (safe->model.proc, safe->needed.param->getName (32) + "  " + safe->needed.param->getAllValueStrings()[i]);
                safe->model.proc.setPlain (safe->neededId, (float) i);
            });
        };
        if (isWarp()) addWarps (m, model.getType (index), index, add);
        else for (int i = 0; i < names.size(); ++i) add (m, i);
    }
};

/** How much of the source is in the blend right now. */
class Share : public juce::Component
{
public:
    Share (Model& m, int s) : model (m), index (s) { setInterceptsMouseClicks (false, false); setComponentID ("blend-share-" + letter (s)); }
    void tick (double dt, float share)
    {
        const bool on = model.mapOn.getBool();
        amount.setTarget (on ? share : 0.0f);
        if (percent < 0) amount.snap (amount.target);
        amount.tick (dt, 20.0f);
        const int now = on ? juce::roundToInt (100.0f * amount) : 1000, bar = juce::roundToInt (4.0f * barWidth * amount);
        if (now == percent && bar == length) return;
        percent = now;
        length = bar;
        repaint();
    }
    void paint (juce::Graphics& g) override
    {
        text (g, "In the blend", 0.0f, 13.0f, 10.0f, quiet());
        const bool on = percent <= 100;
        text (g, on ? juce::String (percent) + "%" : juce::String ("Off"), barWidth, 13.0f, 11.0f, on ? white() : dim(), Anchor::right);
        levelBar (g, { 0.0f, 22.0f, barWidth, 5.0f }, (float) length / (4.0f * barWidth), source (index));
    }
private:
    static constexpr float barWidth = 170.0f;
    Model& model;
    const int index;
    st::Animated amount;
    int percent = -1, length = 0;
};

/** One source: what it plays, its four most important dials and its share of the blend. */
class Card : public View
{
public:
    Card (Model& m, int s)
        : model (m), index (s), power (m.services, ids::source (s, "on"), source (s)), content (m.services, s), solo ("Solo", [&m, s] { m.toggleSolo (s); }),
          home ("Open in Home", [&m, s] { m.services.showSource (s); }), picture (m.services, s, SourceDisplay::Kind::card), share (m, s)
    {
        for (juce::Component* c : std::initializer_list<juce::Component*> { &power, &content, &solo, &home, &picture, &share }) addAndMakeVisible (c);
        setComponentID ("blend-card-" + letter (s));
        setTitle ("Source " + letter (s));
        power.setComponentID ("blend-power-" + letter (s));
        solo.setComponentID ("blend-solo-" + letter (s));
        home.setComponentID ("blend-home-" + letter (s));
        power.setBounds (6, 5, 18, 18);
        content.setBounds (46, 4, 150, 20);
        solo.setBounds (202, 4, 34, 20);
        solo.setEm (10.0f);
        solo.isLit = [&m, s] { return m.getSolo() == s; };
        solo.setTooltip ("Switches the other sources off. A second click brings them back");
        home.setBounds (240, 4, 72, 20);
        home.setEm (9.5f);
        picture.setBounds (8, 34, 126, 103);
        share.setBounds (142, 100, 170, 30);
        followType();
    }
    void tick (double dt, float shareNow)
    {
        followType();
        content.tick();
        for (auto& d : dials) d->tick();
        if (const bool on = model.on[(size_t) index].getBool(); on != wasOn) { wasOn = on; stillChanged(); }
        solo.refresh();
        share.tick (dt, shareNow);
        picture.tick (dt);
    }
    void tick (double) override {}
    void paintStill (juce::Graphics& g) override { text (g, letter (index), 28.0f, 18.5f, 13.0f, wasOn ? source (index) : dim(), Anchor::left, Weight::bold); }
    void showSounds() { model.services.showContentMenu (index, model.getType (index), content); }
private:
    Model& model;
    const int index;
    Switch power;
    ContentStepper content;
    Chip solo, home;
    SourceDisplay picture;
    Share share;
    std::vector<std::unique_ptr<CardDial>> dials;
    int shownType = -1;
    bool wasOn = true;

    void followType()
    {
        const auto t = model.getType (index);
        if ((int) t == shownType) return;
        const bool first = shownType < 0;
        shownType = (int) t;
        dials.clear();
        auto add = [this] (const char* suffix, const char* caption, const char* needs = nullptr)
        {
            auto& d = *dials.emplace_back (std::make_unique<CardDial> (model, index, suffix, caption, needs));
            addAndMakeVisible (d);
            d.centreAt (159.0f + 45.0f * (float) (dials.size() - 1), 62.0f, 52);
            d.tick();
        };
        if (t == SourceType::granular)    { add ("pos", "Scan"); add ("size", "Size"); add ("spray", "Spray"); }
        else if (t == SourceType::sample) { add ("pos", "Start"); add ("w1", "Tone", "w1t"); add ("lstart", "Loop", "loop"); }
        else                              { add ("pos", "Position"); add ("w1", "Warp 1", "w1t"); add ("w2", "Warp 2", "w2t"); }
        add ("level", "Level");
        if (! first) model.services.getMods().refresh();
    }
};

//==============================================================================
/** Says what the path does with the notes. */
class Hint : public juce::Component
{
public:
    Hint() { setInterceptsMouseClicks (false, false); setComponentID ("blend-hint"); }
    void set (const juce::String& t) { if (t != getName()) { setName (t); repaint(); } }
    void paint (juce::Graphics& g) override { text (g, getName(), (float) getWidth(), 14.0f, 10.5f, quiet(), Anchor::right, Weight::semibold, (float) getWidth()); }
};

/** "Filter 1": its name switches it. */
class FilterTitle : public Control
{
public:
    FilterTitle (StSynthProcessor& p) : Control (p.param (ids::filter (0, "on")), p.undoManager)
    {
        setComponentID ("blend-filter-on");
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        setTooltip ("Switches the filter on or off");
    }
    bool isOn() const noexcept { return normValue >= 0.5f; }
    void paint (juce::Graphics& g) override { text (g, "Filter 1", 4.0f, 14.0f, 11.5f, isMouseOver() ? ivory() : isOn() ? white() : dim()); }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu()) { showContextMenu ({}); return; }
        setNormalisedAsGesture (isOn() ? 0.0f : 1.0f);
    }
};

class PathPanel : public View
{
public:
    PathPanel (Model& m, Map& v)
        : model (m), map (v), type (m.services, ids::blend ("path")), draw ("Draw", [&v] { v.setDrawing (! v.isDrawing()); }), clear ("Clear", [&m, &v] { v.setDrawing (false); m.clearPath(); }),
          filterTitle (m.proc), filterType (m.services, ids::filter (0, "type"))
    {
        for (juce::Component* c : std::initializer_list<juce::Component*> { &type, &draw, &clear, &hint, &filterTitle, &filterType }) addAndMakeVisible (c);
        type.setComponentID ("blend-path");
        type.setBounds (12, 32, 112, 24);
        draw.setComponentID ("blend-draw");
        draw.setBounds (12, 64, 54, 24);
        draw.isLit = [&v] { return v.isDrawing(); };
        draw.setTooltip ("The next line you draw on the map becomes the path");
        clear.setComponentID ("blend-clear");
        clear.setBounds (70, 64, 54, 24);
        clear.setTooltip ("Back to the first loop");
        hint.setBounds (300, 5, 388, 20);

        dial<ChoiceDial> (rate, m.services, "div", "Rate", 260.0f);
        dial<Dial> (offset, m.services, "offset", "Offset");
        dial<Dial> (smooth, m.services, "smooth", "Smooth");
        dial<Dial> (focus, m.services, "focus", "Focus");
        dial<Dial> (wander, m.services, "wander", "Wander");
        dial<ChoiceDial> (follow, m.services, "follow", "Follow", 110.0f);
        rate->setTooltip ("How long one round takes");
        offset->setTooltip ("How far behind each other the notes run along the path");
        smooth->setTooltip ("Rounds the corners of the drawn path");
        focus->setTooltip ("Up: only what is near sounds. Down: everything mixes");
        wander->setTooltip ("Lets every note stray from the path");
        follow->setTooltip ("Pitch or velocity moves the note along the path");

        filterTitle.setBounds (714, 5, 52, 20);
        filterType.setComponentID ("blend-filter-type");
        filterType.setBounds (768, 5, 152, 20);
        filterType.drawGlyph = [this] (juce::Graphics& g, Point at) { glyph (g, glyphOf ((FilterType) filterType.getIndex()), at, ivory()); };
        filterType.buildMenu = [] (juce::PopupMenu& menu, const std::function<void (juce::PopupMenu&, int)>& add)
        {
            for (int i = 0; i < (int) FilterType::count; ++i)
            {
                if (i == (int) FilterType::high12 || i == (int) FilterType::combPlus) menu.addSeparator();
                add (menu, i);
            }
        };
        static constexpr std::pair<const char*, const char*> knobs[] = { { "cutoff", "Cutoff" }, { "reso", "Reso" }, { "drive", "Drive" }, { "mix", "Mix" } };
        for (auto [id, caption] : knobs)
        {
            auto& d = *filter.emplace_back (std::make_unique<Dial> (m.services, ids::filter (0, id), caption, ivory()));
            addAndMakeVisible (d);
            d.setFace (34.0f);
            d.centreAt (740.0f + 54.0f * (float) (filter.size() - 1), 57.0f, 54, 31.0f);
        }
        tick (0.0);
    }
    void tick (double) override
    {
        draw.refresh();
        const auto t = model.getPathType();
        const bool on = model.mapOn.getBool(), runs = t != PathType::still;
        hint.set (map.isDrawing() ? "Draw a line on the map, it becomes the path"
                  : ! on ? "Click the map to switch it on"
                  : t == PathType::still ? "Every note sounds at the point"
                  : t == PathType::wander ? "The notes wander over the map"
                  : model.offset.get() < 0.5f ? "All held notes run along the path together" : "Each held note starts further along the same path");
        // what does nothing with this path steps back
        enable (*rate, runs);
        enable (*offset, runs);
        enable (*smooth, t == PathType::drawn && model.getPath().count > 2);
        for (auto& d : filter) enable (*d, filterTitle.isOn());
    }
    void paintStill (juce::Graphics& g) override
    {
        text (g, "Path", 12.0f, 19.0f, 11.5f, white());
        st::paint::fadedLine (g, { 704.0f, 10.0f }, { 704.0f, 94.0f }, juce::Colours::white.withAlpha (0.16f), 1.0f, 0.18f);
    }
private:
    Model& model;
    Map& map;
    Drop type;
    Chip draw, clear;
    Hint hint;
    std::unique_ptr<Dial> rate, offset, smooth, focus, wander, follow;
    FilterTitle filterTitle;
    Drop filterType;
    std::vector<std::unique_ptr<Dial>> filter;
    int placed = 0;

    template <typename Kind, typename... More> void dial (std::unique_ptr<Dial>& d, Services& s, const char* id, const char* caption, More... more)
    {
        d = std::make_unique<Kind> (s, ids::blend (id), caption, ivory(), more...);
        d->setComponentID ("blend-" + juce::String (id));
        d->setFace (34.0f);
        d->setShowsValue (true);
        addAndMakeVisible (*d);
        d->centreAt (174.0f + 92.0f * (float) placed++, 51.0f, 84, 31.0f);
    }
    static void enable (juce::Component& c, bool b) { c.setAlpha (b ? 1.0f : 0.42f); }
};

//==============================================================================
class BlendView : public View
{
public:
    explicit BlendView (Services& s)
        : model (s), silk (s.getProcessor(), Silk::Page::blend, *this), map (model), path (model, map), on (s, ids::blend ("on"), ivory()), random ("Random", [this] { map.setDrawing (false); model.randomise(); })
    {
        setOpaque (true);
        addAndMakeVisible (map);
        map.setTopLeftPosition (12, 6);
        map.onChooseSound = [this] (int source) { cards[(size_t) source]->showSounds(); };

        on.setComponentID ("blend-on");
        on.setTooltip ("The map on or off. Off, each source is as loud as its own level");
        on.setBounds (7, 14, 18, 18);
        map.addAndMakeVisible (on);
        static constexpr std::pair<const char*, const char*> names[] = { { "Blend", "All sources sound, the nearer the louder" },
                                                                         { "Morph", "Only the two nearest sources sound" },
                                                                         { "Vector", "The sources sit in the four corners" } };
        for (int i = 0; i < 3; ++i)
        {
            auto& c = *modes.emplace_back (std::make_unique<ModeChip> (model, i, names[i].first, names[i].second));
            c.setBounds (29 + 62 * i, 12, 58, 22);
            map.addAndMakeVisible (c);
        }
        random.setComponentID ("blend-random");
        random.setTooltip ("New places for the sources and a new path");
        random.setBounds (860, 12, 58, 22);
        map.addAndMakeVisible (random);

        addAndMakeVisible (path);
        path.setBounds (12, 510, 930, 104);
        for (int i = 0; i < kNumSources; ++i)
        {
            auto& c = *cards.emplace_back (std::make_unique<Card> (model, i));
            addAndMakeVisible (c);
            c.setBounds (948, 6 + 151 * i + i / 2, 320, 146);
           #if JUCE_MAC                                         // the four share the height of the page. Elsewhere letters stand on whole pixels:
            if (i % 2 == 1) c.setTransform (juce::AffineTransform::translation (0.0f, 0.5f));       // at half a one they would jump
           #endif
        }
    }
    void tick (double dt) override
    {
        model.tick();
        map.tick (dt);
        for (auto& c : modes) c->tick();
        const auto shares = model.getShares();
        for (size_t i = 0; i < cards.size(); ++i) cards[i]->tick (dt, shares[i]);
        path.tick (dt);
        silk.setShares (shares);
        if (silk.tick (dt)) repaint (silk.getArea());
    }
    void visibilityChanged() override { if (! isVisible()) map.setDrawing (false); }
    void paintStill (juce::Graphics& g) override
    {
        {
            const juce::Graphics::ScopedSaveState state (g);
            g.addTransform (juce::AffineTransform::translation (0.0f, -44.0f));
            window (g, { 0.0f, 0.0f, 1280.0f, 800.0f });
        }
        silk.paintSheet (g);
    }
    void paintLive (juce::Graphics& g) override { silk.paint (g); }
    juce::Rectangle<int> getCovered() const override { return silk.getArea(); }
private:
    Model model;
    Silk silk;
    Map map;
    PathPanel path;
    std::vector<std::unique_ptr<Card>> cards;
    Switch on;
    std::vector<std::unique_ptr<ModeChip>> modes;
    Chip random;
};

}

std::unique_ptr<View> makeBlendView (Services& s) { return std::make_unique<BlendView> (s); }

} // namespace stsynth
