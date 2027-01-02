#include "ModBinder.h"
#include "Panels.h"
#include "../dsp/Modulators.h"

namespace stsynth
{
using namespace style;

namespace
{

constexpr const char* suffixes[] = { "rate", "div", "sync", "mode", "shape", "voice", "rise", "delay", "smooth", "phase", "stereo" };

//==============================================================================
// shapes

bool same (const ShapePoint& a, const ShapePoint& b) { return juce::exactlyEqual (a.x, b.x) && juce::exactlyEqual (a.y, b.y) && juce::exactlyEqual (a.curve, b.curve); }
bool same (const Shape& a, const Shape& b)
{
    for (int i = 0; i < a.count; ++i) if (! same (a.points[(size_t) i], b.points[(size_t) i])) return false;
    return a.count == b.count;
}
void add (Shape& s, float x, float y, float bend = 0.0f) { if (s.count < kMaxShapePoints) s.points[(size_t) s.count++] = { x, y, bend }; }
Shape shapeOf (std::initializer_list<ShapePoint> points) { Shape s; for (auto& p : points) add (s, p.x, p.y, p.curve); return s; }
/** Equal steps, each as wide as the others. */
Shape stairs (const std::vector<float>& levels)
{
    Shape s;
    const float n = (float) levels.size();
    for (size_t i = 0; i < levels.size(); ++i)
    {
        if (i > 0 && juce::approximatelyEqual (levels[i], levels[i - 1])) { s.points[(size_t) s.count - 1].x = (float) (i + 1) / n; continue; }
        add (s, (float) i / n, levels[i]);
        add (s, (float) (i + 1) / n, levels[i]);
    }
    return s;
}

/** The bend that takes a segment through `share` of its way at `t`. */
float bendThrough (float t, float share)
{
    float lo = -1.0f, hi = 1.0f;
    for (int i = 0; i < 18; ++i) { const float mid = 0.5f * (lo + hi); (curved (t, mid) > share ? lo : hi) = mid; }
    const float bend = 0.5f * (lo + hi);
    return std::abs (bend) < 0.02f ? 0.0f : bend;
}

/** One of the ready shapes as points, for the first edit of it. */
Shape drawnCopy (LfoShape kind, const Shape& drawn)
{
    if (kind == LfoShape::drawn) return drawn;
    const auto at = [&] (float x) { return juce::jlimit (0.0f, 1.0f, Lfo::shapeAt (kind, drawn, x)); };
    if (kind == LfoShape::square || kind == LfoShape::steps)
    {
        std::vector<float> levels (kind == LfoShape::square ? 2 : 8);
        for (size_t i = 0; i < levels.size(); ++i) levels[i] = at (((float) i + 0.5f) / (float) levels.size());
        return stairs (levels);
    }
    const int parts = kind == LfoShape::sine ? 4 : kind == LfoShape::triangle ? 2 : kind == LfoShape::drift ? 16 : 1;
    Shape s;
    for (int i = 0; i <= parts; ++i)
    {
        const float x = (float) i / (float) parts, y = at (x), way = at ((float) (i + 1) / (float) parts) - y;
        const float middle = i < parts && std::abs (way) > 0.01f ? (at (((float) i + 0.5f) / (float) parts) - y) / way : 0.5f;
        add (s, x, y, bendThrough (0.5f, juce::jlimit (0.1f, 0.9f, middle)));
    }
    return s;
}

struct Ready { const char* name; std::function<Shape()> make; };
const std::vector<Ready>& readyShapes()
{
    static const std::vector<Ready> list {
        { "Sine",         [] { return shapeOf ({ { 0, 0, 0.22f }, { 0.25f, 0.5f, -0.22f }, { 0.5f, 1, 0.22f }, { 0.75f, 0.5f, -0.22f }, { 1, 0, 0 } }); } },
        { "Triangle",     [] { return shapeOf ({ { 0, 0, 0 }, { 0.5f, 1, 0 }, { 1, 0, 0 } }); } },
        { "Saw",          [] { return shapeOf ({ { 0, 1, 0 }, { 1, 0, 0 } }); } },
        { "Ramp",         [] { return shapeOf ({ { 0, 0, 0 }, { 1, 1, 0 } }); } },
        { "Square",       [] { return stairs ({ 1, 0 }); } },
        { "Pump",         [] { return shapeOf ({ { 0, 0, 0.1f }, { 0.25f, 0.4f, -0.3f }, { 0.75f, 1, 0 }, { 1, 1, 0 } }); } },
        { "Trance Gate",  [] { return stairs ({ 1, 0, 1, 1, 0, 1, 1, 0, 1, 0, 1, 1, 0, 1, 0, 1 }); } },
        { "Stairs 4",     [] { return stairs ({ 0, 1.0f / 3, 2.0f / 3, 1 }); } },
        { "Stairs 8",     [] { std::vector<float> v; for (int i = 0; i < 8; ++i) v.push_back ((float) i / 7.0f); return stairs (v); } },
        { "Swell",        [] { return shapeOf ({ { 0, 0, 0.35f }, { 0.85f, 1, -0.3f }, { 1, 0, 0 } }); } },
        { "Bounce",       [] { return shapeOf ({ { 0, 1, 0.3f }, { 0.22f, 0, -0.3f }, { 0.4f, 0.6f, 0.3f }, { 0.58f, 0, -0.3f }, { 0.69f, 0.34f, 0.3f }, { 0.8f, 0, -0.3f },
                                                 { 0.87f, 0.16f, 0.3f }, { 0.94f, 0, 0 }, { 1, 0, 0 } }); } },
        { "Pluck",        [] { return shapeOf ({ { 0, 1, -0.5f }, { 1, 0, 0 } }); } },
        { "Shark Fin",    [] { return shapeOf ({ { 0, 0, -0.4f }, { 0.6f, 1, -0.45f }, { 1, 0, 0 } }); } },
        { "Random Steps", [] { std::vector<float> v; for (int i = 0; i < 8; ++i) v.push_back ((float) juce::Random::getSystemRandom().nextInt (21) / 20.0f); return stairs (v); } } };
    return list;
}

Shape flipped (Shape s) { for (int i = 0; i < s.count; ++i) s.points[(size_t) i].y = 1.0f - s.points[(size_t) i].y; return s; }
Shape reversed (const Shape& s)
{
    Shape r;
    for (int i = s.count; --i >= 0;) add (r, 1.0f - s.points[(size_t) i].x, s.points[(size_t) i].y, i > 0 ? -s.points[(size_t) i - 1].curve : 0.0f);
    return r;
}
/** Two rounds in the time of one; nothing if there are too many points for that. */
std::optional<Shape> doubled (const Shape& s)
{
    const auto& last = s.points[(size_t) s.count - 1];
    const bool closes = juce::approximatelyEqual (last.y, s.points[0].y);
    if (2 * s.count - (closes ? 1 : 0) > kMaxShapePoints) return {};
    Shape r;
    for (int round = 0; round < 2; ++round)
        for (int i = 0; i < s.count - (round == 0 && closes ? 1 : 0); ++i) add (r, 0.5f * (s.points[(size_t) i].x + (float) round), s.points[(size_t) i].y, s.points[(size_t) i].curve);
    return r;
}
std::optional<Shape>& copiedShape() { static std::optional<Shape> s; return s; }

//==============================================================================
/** One round of the LFO. A drawn shape is edited by its points and the lines between them; any other becomes a drawn copy of itself with
    the first edit. What the menu does is also there as a command (perform). */
class ShapeEditor : public juce::Component, public juce::SettableTooltipClient, private juce::ChangeListener
{
public:
    enum Command { removePoint = 1, typePoint, addHere, straighten, linkEnds, flip, reverse, twice, copy, paste, firstReady = 100 };

    ShapeEditor (Services& s, int l) : services (s), proc (s.getProcessor()), lfoIndex (l), colour (lfo (l)), kindValue (proc.apvts.getRawParameterValue (ids::lfo (l, "shape")))
    {
        setComponentID ("lfo-shape");
        setTitle ("LFO shape");
        proc.patch.addChangeListener (this);
        reload();
        setHover ({});
    }
    ~ShapeEditor() override { proc.patch.removeChangeListener (this); }

    /** Points stick to so many steps in a round; 0: none. */
    void setGrid (int steps) { gridSteps = steps; }
    void tick (double dt)
    {
        if (stale || kind != kindNow()) reload();
        tickDots (dt);
    }
    void addReadyItems (juce::PopupMenu& m) { for (size_t i = 0; i < readyShapes().size(); ++i) addItem (m, readyShapes()[i].name, firstReady + (int) i); }
    void handleCommandMessage (int command) override { perform (command); }

    void paint (juce::Graphics& g) override
    {
        still.draw (g, *this, getLocalBounds(), revision, [this] (juce::Graphics& p) { curve (p, points, base, colour, 5); });
        const bool isDrawn = kind == LfoShape::drawn;
        if (hover.segment >= 0 && ! isFlat (hover.segment)) node (g, place (middleOf (hover.segment)), colour, 2.4f, true);
        if (isDrawn || isInside)
            for (int i = 0; i < shape.count; ++i) node (g, place (shape.points[(size_t) i]), isDrawn ? colour : colour.withAlpha (0.55f), 3.5f, hover.point == i);
        if (hover.adds) { g.setColour (colour.withAlpha (0.55f)); g.drawEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre (place (hover.at)), 1.2f); }
        for (auto& d : dots) if (d.on && ! d.newest) paintDot (g, d);
        for (auto& d : dots) if (d.on && d.newest) paintDot (g, d);
    }

    void mouseMove (const juce::MouseEvent& e) override { setHover (hoverAt (e)); }
    void mouseEnter (const juce::MouseEvent& e) override { isInside = true; setHover (hoverAt (e)); repaint(); }
    void mouseExit (const juce::MouseEvent&) override { isInside = false; if (grab == Grab::none) setHover ({}); repaint(); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.getNumberOfClicks() < 2) justAdded = false;
        reload();                                                   // what changed since the last frame counts
        if (e.mods.isPopupMenu()) { showMenu (e.position); return; }
        path.begin (e);
        const bool bendOnly = e.mods.isAltDown();
        held = bendOnly ? -1 : pointAt (e.position);
        const int segment = held < 0 ? segmentAt (e.position, bendOnly) : -1;
        moved = false;
        if (held >= 0) { proc.patch.beginStep (name() + " point"); grab = Grab::point; }
        else if (segment >= 0)
        {
            if (e.mods.isCommandDown()) { edit ("straight line", [segment] (Shape& s) { s.points[(size_t) segment].curve = 0.0f; }); return; }
            proc.patch.beginStep (name() + " line");
            held = segment;
            grab = isFlat (segment) ? Grab::level : Grab::bend;
        }
        else if (! bendOnly && shape.count < kMaxShapePoints)
        {
            proc.patch.beginStep (name() + " point");
            held = insert (e.position, ! e.mods.isCommandDown());
            grab = Grab::point;
            justAdded = moved = true;
        }
        before = shape;
        setHover (hoverAt (e));
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (grab == Grab::none || (! moved && e.getDistanceFromDragStart() < 3)) return;
        moved = true;
        const auto by = path.move (e);
        const bool sticks = gridSteps > 0 && ! e.mods.isCommandDown();
        auto s = before;
        auto& p = s.points[(size_t) held];
        if (grab == Grab::bend)
        {
            const auto& q = s.points[(size_t) held + 1];
            const float t = juce::jlimit (0.2f, 0.8f, (xAt (e.mouseDownPosition.x) - p.x) / juce::jmax (1.0e-4f, q.x - p.x));
            const float height = juce::jmax (24.0f, std::abs (q.y - p.y) * (base - top)) * (q.y > p.y ? -1.0f : 1.0f);      // up is on the way up
            p.curve = bendThrough (t, curved (t, p.curve) + by.y / height);
        }
        else
        {
            const float y = levelNear (p.y - by.y / (base - top), sticks);
            if (grab == Grab::level) { setLevel (s, held, y); setLevel (s, held + 1, y); }
            else
            {
                setLevel (s, held, y);
                if (held > 0 && held < s.count - 1)
                {
                    const float x = p.x + by.x / (right - left);
                    const bool sideways = std::abs (by.x) >= 4.0f || justAdded;                // so that a level can be set beside the grid
                    p.x = juce::jlimit (s.points[(size_t) held - 1].x, s.points[(size_t) held + 1].x, ! sticks ? x : sideways ? stepNear (x) : p.x);
                }
            }
        }
        commit (s);
        setHover (hoverAt (e));
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        const auto was = std::exchange (grab, Grab::none);
        // a click on a line that did not bend it puts a point there; the line stays as it is
        if ((was == Grab::bend || was == Grab::level) && ! moved && shape.count < kMaxShapePoints)
        {
            insert (e.position, false, true);
            justAdded = true;
        }
        held = -1;
        setHover (contains (e.getPosition()) ? hoverAt (e) : Hover());
    }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const int i = pointAt (e.position);
        if (std::exchange (justAdded, false) || ! isInner (i) || ! isPlain (e)) return;      // (the first of the two clicks has just made this one)
        menuPoint = i;
        perform (removePoint);
        setHover (hoverAt (e));
    }

private:
    enum class Grab { none, point, bend, level };
    struct Hover
    {
        int point = -1, segment = -1;
        bool adds = false;
        ShapePoint at;                                              // where a click would add one
        bool operator== (const Hover& o) const { return point == o.point && segment == o.segment && adds == o.adds && same (at, o.at); }
    };
    struct Dot { bool on = false, newest = false; float phase = 0.0f, tail = 0.0f; juce::Rectangle<int> area; };
    static constexpr float left = 10.0f, right = 290.0f, top = 10.0f, base = 88.0f;

    Services& services;
    StSynthProcessor& proc;
    const int lfoIndex;
    const juce::Colour colour;
    std::atomic<float>* kindValue;
    LfoShape kind = LfoShape::drawn;
    Shape shape, before;                                            // the points that can be edited; the same when the drag began
    bool stale = true;                                              // the patch has changed
    int gridSteps = 16, revision = 0;
    std::vector<juce::Point<float>> points;                         // of the picture
    st::StillPicture<int> still;
    std::array<Dot, kMaxVoices> dots;
    Hover hover;
    Grab grab = Grab::none;
    int held = -1, menuPoint = -1, menuSegment = -1;                // held: the point, or the point a line begins at
    juce::Point<float> menuAt;
    st::PointerTrail path;
    bool moved = false, justAdded = false, isInside = false;
    st::ValueEntry entry;

    void changeListenerCallback (juce::ChangeBroadcaster*) override { stale = true; }
    LfoShape kindNow() const { return (LfoShape) juce::roundToInt (kindValue->load (std::memory_order_relaxed)); }
    juce::String name() const { return modSourceName (srcLfo + lfoIndex); }

    void reload()
    {
        stale = false;
        const auto k = kindNow();
        const auto now = drawnCopy (k, proc.patch.getShape (lfoIndex));
        if (k == kind && same (now, shape) && ! points.empty()) return;
        kind = k;
        shape = now;
        grab = Grab::none;                                          // a preset or undo: what was held is no longer there
        trace();
    }
    void trace()
    {
        points.clear();
        if (kind == LfoShape::drawn || kind == LfoShape::square || kind == LfoShape::steps)
            for (int i = 0; i < shape.count; ++i)
            {
                points.push_back (place (shape.points[(size_t) i]));
                if (i + 1 == shape.count || isFlat (i) || std::abs (shape.points[(size_t) i].curve) < 0.001f) continue;
                const auto &a = shape.points[(size_t) i], &b = shape.points[(size_t) i + 1];
                const int steps = juce::jlimit (4, 64, juce::roundToInt ((b.x - a.x) * 140.0f));
                for (int k = 1; k < steps; ++k) points.push_back (place (along (i, (float) k / (float) steps)));
            }
        else for (int i = 0; i <= 140; ++i) points.push_back (place ({ (float) i / 140.0f, valueAt ((float) i / 140.0f), 0.0f }));
        ++revision;
        repaint();
    }

    // ---- places
    juce::Point<float> place (const ShapePoint& p) const { return { left + (right - left) * p.x, base - (base - top) * p.y }; }
    static float xAt (float px) { return juce::jlimit (0.0f, 1.0f, (px - left) / (right - left)); }
    static float yAt (float px) { return juce::jlimit (0.0f, 1.0f, (base - px) / (base - top)); }
    float valueAt (float x) const { return kind == LfoShape::drawn ? shape.at (x) : juce::jlimit (0.0f, 1.0f, Lfo::shapeAt (kind, shape, x)); }
    ShapePoint along (int segment, float t) const
    {
        const auto &a = shape.points[(size_t) segment], &b = shape.points[(size_t) segment + 1];
        return { a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * curved (t, a.curve), 0.0f };
    }
    ShapePoint middleOf (int segment) const { return along (segment, 0.5f); }
    bool isFlat (int segment) const { return std::abs (shape.points[(size_t) segment].y - shape.points[(size_t) segment + 1].y) < 0.004f; }
    bool isInner (int point) const { return point > 0 && point < shape.count - 1; }
    float stepNear (float x) const { return std::round (x * (float) gridSteps) / (float) gridSteps; }
    static float levelNear (float y, bool sticks)
    {
        const float quarter = std::round (y * 4.0f) * 0.25f;
        return juce::jlimit (0.0f, 1.0f, sticks && std::abs (y - quarter) < 0.035f ? quarter : y);
    }
    int pointAt (juce::Point<float> p) const
    {
        int best = -1;
        float nearest = 8.0f;
        for (int i = 0; i < shape.count; ++i)
        {
            const auto at = place (shape.points[(size_t) i]);
            const float d = at.getDistanceFrom (p);
            if (d < nearest || (best >= 0 && d < nearest + 0.01f && p.x > at.x)) { nearest = d; best = i; }     // of two on one place the one on the pointer's side
        }
        return best;
    }
    int segmentAt (juce::Point<float> p, bool anywhere) const
    {
        const float x = xAt (p.x);
        int at = -1;
        for (int i = 0; i + 1 < shape.count; ++i)
            if (const float a = shape.points[(size_t) i].x, b = shape.points[(size_t) i + 1].x; b > a && x >= a && x <= b) at = i;
        if (anywhere || at < 0) return at;
        for (size_t i = 0; i + 1 < points.size(); ++i)
        {
            juce::Point<float> on;
            if (std::abs (points[i].x - points[i + 1].x) > 0.01f && juce::Line<float> (points[i], points[i + 1]).getDistanceFromPoint (p, on) < 5.0f) return at;
        }
        return -1;
    }
    Hover hoverAt (const juce::MouseEvent& e) const
    {
        Hover h;
        if (grab == Grab::point) h.point = held;
        else if (grab != Grab::none) h.segment = held;
        else if ((h.point = e.mods.isAltDown() ? -1 : pointAt (e.position)) < 0 && (h.segment = segmentAt (e.position, e.mods.isAltDown())) < 0 && ! e.mods.isAltDown())
        {
            h.adds = shape.count < kMaxShapePoints;
            if (h.adds) h.at = { gridSteps > 0 && ! e.mods.isCommandDown() ? stepNear (xAt (e.position.x)) : xAt (e.position.x), yAt (e.position.y), 0.0f };
        }
        return h;
    }
    void setHover (const Hover& h)
    {
        if (h == hover && getTooltip().isNotEmpty()) return;
        hover = h;
        setMouseCursor (h.point >= 0 ? (isInner (h.point) ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::UpDownResizeCursor)
                        : h.segment >= 0 ? juce::MouseCursor::UpDownResizeCursor : h.adds ? juce::MouseCursor::CrosshairCursor : juce::MouseCursor::NormalCursor);
        setTooltip (h.point >= 0 ? (isInner (h.point) ? juce::String ("Drag to move, double-click to remove. Hold ") + st::platform::kCmdKey + " to leave the grid." : juce::String ("Drag up or down. The ends move together while they are on one level."))
                    : h.segment >= 0 ? juce::String ("Drag up or down to bend, click to add a point, ") + st::platform::kCmdKey + "-click for a straight line."
                                     : "Click to add a point. Right-click for ready shapes.");
        repaint();
    }

    // ---- edits
    /** Writes the points into the patch, in the undo step that is open. */
    void commit (const Shape& s)
    {
        if (kind != LfoShape::drawn)
        {
            proc.setPlain (ids::lfo (lfoIndex, "shape"), 0.0f);
            st::StateUndoManager::takeValuesOf (&proc.undoManager);
        }
        else if (same (s, shape)) return;
        proc.patch.setShape (lfoIndex, s);
        kind = LfoShape::drawn;
        shape = proc.patch.getShape (lfoIndex);                     // as it is kept, rounded
        trace();
    }
    void edit (const juce::String& what, const std::function<void (Shape&)>& change)
    {
        auto s = shape;
        change (s);
        proc.patch.beginStep (name() + " " + what);
        commit (s);
    }
    bool endsLinked() const { return services.getShown ("lfolink", 1) != 0; }
    /** The ends go together, so that a round closes, as long as they are on one level. */
    void setLevel (Shape& s, int point, float y) const
    {
        const auto last = (size_t) s.count - 1;
        const bool both = (point == 0 || point == (int) last) && endsLinked() && juce::approximatelyEqual (before.points[0].y, before.points[last].y);
        s.points[(size_t) point].y = y;
        if (both) s.points[0].y = s.points[last].y = y;
    }
    /** Adds a point; the line it falls into keeps its bend on both sides of it. Returns its index. */
    int insert (juce::Point<float> p, bool sticks, bool onLine = false)
    {
        auto s = shape;
        const float x = xAt (p.x);
        int i = 1;
        while (i < s.count - 1 && s.points[(size_t) i].x <= x) ++i;
        auto& a = s.points[(size_t) i - 1];
        const auto& b = s.points[(size_t) i];
        ShapePoint made { juce::jlimit (a.x, b.x, sticks && gridSteps > 0 ? stepNear (x) : x), levelNear (yAt (p.y), sticks && gridSteps > 0), 0.0f };
        if (onLine) made.y = s.at (made.x);
        const float share = b.x > a.x ? (made.x - a.x) / (b.x - a.x) : 0.0f;
        made.curve = a.curve * (1.0f - share);
        a.curve *= share;
        for (int k = s.count++; k > i; --k) s.points[(size_t) k] = s.points[(size_t) k - 1];
        s.points[(size_t) i] = made;
        commit (s);
        return i;
    }
    void perform (int command)
    {
        reload();
        const auto last = (size_t) shape.count - 1;
        switch (command)
        {
            case removePoint:
                if (isInner (menuPoint)) edit ("point removed", [this] (Shape& s) { for (int k = menuPoint; k + 1 < s.count; ++k) s.points[(size_t) k] = s.points[(size_t) k + 1]; --s.count; });
                break;
            case typePoint:  if (menuPoint >= 0) type (menuPoint); break;
            case addHere:    if (shape.count < kMaxShapePoints) { proc.patch.beginStep (name() + " point"); insert (menuAt, menuSegment < 0, menuSegment >= 0); } break;
            case straighten: if (menuSegment >= 0) edit ("straight line", [this] (Shape& s) { s.points[(size_t) menuSegment].curve = 0.0f; }); break;
            case linkEnds:
            {
                const bool link = ! (endsLinked() && juce::approximatelyEqual (shape.points[0].y, shape.points[last].y));
                services.setShown ("lfolink", link ? 1 : 0);
                if (link) edit ("ends linked", [last] (Shape& s) { s.points[last].y = s.points[0].y; });
                break;
            }
            case flip:       edit ("flipped", [] (Shape& s) { s = flipped (s); }); break;
            case reverse:    edit ("reversed", [] (Shape& s) { s = reversed (s); }); break;
            case twice:      if (const auto d = doubled (shape)) edit ("doubled", [&] (Shape& s) { s = *d; }); break;
            case copy:       copiedShape() = shape; break;
            case paste:      if (copiedShape()) edit ("shape", [] (Shape& s) { s = *copiedShape(); }); break;
            default:
                if (const int i = command - firstReady; juce::isPositiveAndBelow (i, (int) readyShapes().size()))
                    edit (juce::String (readyShapes()[(size_t) i].name).toLowerCase(), [i] (Shape& s) { s = readyShapes()[(size_t) i].make(); });
        }
    }
    void type (int i)
    {
        const auto p = shape.points[(size_t) i];
        const auto area = juce::Rectangle<int> (76, 18).withCentre (place (p).toInt()).constrainedWithin (getLocalBounds().reduced (3));
        auto percent = [] (float v) { return juce::String (juce::roundToInt (v * 100.0f)); };
        entry.open (*this, area, percent (p.x) + ", " + percent (p.y), [this, i] (const juce::String& text)
        {
            const auto n = juce::StringArray::fromTokens (text.replaceCharacter (';', ','), ",", "");
            if (n.size() < 2 || ! n[0].containsAnyOf ("0123456789") || ! n[1].containsAnyOf ("0123456789")) return;
            reload();
            if (i >= shape.count) return;
            before = shape;
            edit ("point", [&] (Shape& s)
            {
                auto& q = s.points[(size_t) i];
                if (isInner (i)) q.x = juce::jlimit (s.points[(size_t) i - 1].x, s.points[(size_t) i + 1].x, n[0].getFloatValue() * 0.01f);
                setLevel (s, i, juce::jlimit (0.0f, 1.0f, n[1].getFloatValue() * 0.01f));
            });
        });
    }
    void addItem (juce::PopupMenu& m, const juce::String& text, int command, bool enabled = true, bool ticked = false)
    {
        m.addItem (text, enabled, ticked, [safe = juce::Component::SafePointer<ShapeEditor> (this), command] { if (safe != nullptr) safe->perform (command); });
    }
    void showMenu (juce::Point<float> at)
    {
        menuAt = at;
        menuPoint = pointAt (at);
        menuSegment = menuPoint < 0 ? segmentAt (at, false) : -1;
        juce::PopupMenu m, ready;
        if (menuPoint >= 0)
        {
            addItem (m, "Delete point", removePoint, isInner (menuPoint));
            addItem (m, "Enter place and level...", typePoint);
        }
        else
        {
            addItem (m, "Add point", addHere, shape.count < kMaxShapePoints);
            if (menuSegment >= 0) addItem (m, "Straight line", straighten, std::abs (shape.points[(size_t) menuSegment].curve) > 0.001f);
        }
        m.addSeparator();
        addReadyItems (ready);
        m.addSubMenu ("Ready shapes", ready);
        m.addSeparator();
        addItem (m, "Flip", flip);
        addItem (m, "Reverse", reverse);
        addItem (m, "Double", twice, doubled (shape).has_value());
        addItem (m, "Link the ends", linkEnds, true, endsLinked() && juce::approximatelyEqual (shape.points[0].y, shape.points[(size_t) shape.count - 1].y));
        m.addSeparator();
        addItem (m, "Copy shape", copy);
        addItem (m, "Paste shape", paste, copiedShape().has_value());
        st::showMenu (m, this, {}, true);
    }

    // ---- where the notes are
    void tickDots (double dt)
    {
        const auto& f = proc.engine.feedback;
        const int newest = f.newest.load (std::memory_order_relaxed);
        const float newestPhase = newest >= 0 ? f.voices[(size_t) newest].lfoPhase[(size_t) lfoIndex].load (std::memory_order_relaxed) : -1.0f;
        for (size_t i = 0; i < dots.size(); ++i)
        {
            const auto& v = f.voices[i];
            const auto was = dots[i];
            auto& d = dots[i];
            const float phase = juce::jlimit (0.0f, 1.0f, v.lfoPhase[(size_t) lfoIndex].load (std::memory_order_relaxed));
            d.newest = (int) i == newest;
            // voices that go together (one LFO for all) are one dot
            d.on = v.sounding.load (std::memory_order_relaxed) && (d.newest || std::abs (phase - newestPhase) > 0.002f);
            float way = was.on ? phase - was.phase : 0.0f;
            if (way < -0.5f) way += 1.0f;
            const float tail = dt > 0.0 ? juce::jlimit (0.0f, 0.1f, 0.1f * way / (float) dt) : 0.0f;
            d.phase = phase;
            d.tail = was.on ? was.tail + (tail - was.tail) * 0.2f : 0.0f;
            if (d.tail < 0.002f && tail < 0.002f) d.tail = 0.0f;
            if (d.on == was.on && (! d.on || (d.newest == was.newest && std::abs (d.phase - was.phase) < 0.0003f && std::abs (d.tail - was.tail) < 0.0005f)))
            {
                d.phase = was.phase;
                continue;
            }
            if (was.on) repaint (was.area);
            d.area = areaOf (d);
            if (d.on) repaint (d.area);
        }
    }
    juce::Path tailOf (const Dot& d) const
    {
        const float from = juce::jmax (0.0f, d.phase - d.tail), a = left + (right - left) * from, b = left + (right - left) * d.phase;
        std::vector<juce::Point<float>> line { place ({ from, valueAt (from), 0.0f }) };
        for (auto& p : points) if (p.x > a && p.x < b) line.push_back (p);
        line.push_back (place ({ d.phase, valueAt (d.phase), 0.0f }));
        return lineThrough (line);
    }
    juce::Rectangle<int> areaOf (const Dot& d) const { return tailOf (d).getBounds().expanded (9.0f).getSmallestIntegerContainer(); }
    void paintDot (juce::Graphics& g, const Dot& d) const
    {
        const auto at = place ({ d.phase, valueAt (d.phase), 0.0f });
        const float x = left + (right - left) * juce::jmax (0.0f, d.phase - d.tail);
        if (at.x - x > 0.5f)
        {
            g.setGradientFill (juce::ColourGradient (white().withAlpha (0.0f), x, 0.0f, white().withAlpha (d.newest ? 0.6f : 0.3f), at.x, 0.0f, false));
            g.strokePath (tailOf (d), juce::PathStrokeType (d.newest ? 3.0f : 2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        liveDot (g, at, white(), d.newest ? 1.0f : 0.55f, d.newest ? 3.6f : 2.6f);
    }
};

//==============================================================================
/** How many steps the points stick to: a matter of the window, no parameter. */
class GridDrop : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit GridDrop (Services& s) : services (s)
    {
        keepPicture (*this);
        setComponentID ("lfo-grid");
        setTitle ("Grid of the shape");
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        setTooltip (juce::String ("Points stick to these steps. Hold ") + st::platform::kCmdKey + " to place them freely.");
    }
    static int read (Services& s) { return juce::jlimit (0, 32, s.getShown ("lfogrid", 16)); }
    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        const int steps = read (services);
        const bool over = isMouseOver();
        slot (g, r, over);
        text (g, steps > 0 ? "Grid " + juce::String (steps) : juce::String ("Grid off"), 8.0f, r.getCentreY() + 3.8f, 10.5f, over ? white() : ink());
        menuArrow (g, { r.getRight() - 10.0f, r.getCentreY() }, over ? white() : quiet());
    }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDown (const juce::MouseEvent&) override
    {
        juce::PopupMenu m;
        for (int n : { 0, 4, 8, 12, 16, 24, 32 })
            m.addItem (n > 0 ? juce::String (n) : juce::String ("Off"), true, n == read (services), [safe = juce::Component::SafePointer<GridDrop> (this), n]
            {
                if (safe == nullptr) return;
                safe->services.setShown ("lfogrid", n);
                safe->repaint();
            });
        st::showMenu (m, this);
    }
private:
    Services& services;
};

/** In time with the song or not. */
class SyncButton : public Control
{
public:
    SyncButton (Services& s, int l) : Control (s.getProcessor().param (ids::lfo (l, "sync")), s.getProcessor().undoManager), colour (lfo (l))
    {
        setComponentID (ids::lfo (l, "sync"));
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        setTooltip ("In time with the song. Off: a rate in Hz, which can be modulated.");
    }
    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        const bool on = normValue >= 0.5f;
        slot (g, r, isMouseOver(), on ? colour : juce::Colour(), 5.0f);
        text (g, "Sync", r.getCentreX(), r.getCentreY() + 3.3f, 9.0f, on || isMouseOver() ? white() : quiet(), Anchor::centre);
    }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu()) showContextMenu ({});
        else setNormalisedAsGesture (normValue >= 0.5f ? 0.0f : 1.0f);
    }
private:
    juce::Colour colour;
};

/** Copy, paste and reset of a whole LFO, its drawn shape included. */
void addLfoItems (juce::PopupMenu& m, StSynthProcessor& proc, int l, juce::Component* owner)
{
    struct Copied { std::array<float, std::size (suffixes)> values {}; Shape shape; };
    static std::optional<Copied> copied;
    const juce::Component::SafePointer<juce::Component> safe (owner);
    const auto name = modSourceName (srcLfo + l);
    auto put = [safe, &proc, l] (const juce::String& step, const Copied& c)
    {
        if (safe == nullptr) return;
        UndoStep now (proc, step);
        for (size_t i = 0; i < c.values.size(); ++i) now.set (proc.param (ids::lfo (l, suffixes[i])), c.values[i]);
        proc.patch.setShape (l, c.shape);
    };
    m.addItem ("Copy " + name, [safe, &proc, l]
    {
        if (safe == nullptr) return;
        copied.emplace();
        for (size_t i = 0; i < copied->values.size(); ++i) copied->values[i] = proc.param (ids::lfo (l, suffixes[i])).getValue();
        copied->shape = proc.patch.getShape (l);
    });
    m.addItem ("Paste", copied.has_value(), false, [put, name] { put ("Paste into " + name, *copied); });
    m.addItem ("Reset " + name, [put, name, &proc, l]
    {
        Copied c;
        for (size_t i = 0; i < c.values.size(); ++i) c.values[i] = proc.param (ids::lfo (l, suffixes[i])).getDefaultValue();
        c.shape = Patch::defaultShape();
        put ("Reset " + name, c);
    });
}

/** The chosen one is written out and lit, the others are numbers. */
class LfoTabs : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit LfoTabs (Services& s) : services (s)
    {
        keepPicture (*this);
        setComponentID ("lfo-tabs");
        setTitle ("LFOs 1 to 8");
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        for (int i = 0; i < kNumLfos; ++i)
        {
            auto& k = *sockets.emplace_back (std::make_unique<Socket> (s, srcLfo + i));
            k.onClick = [this, i] { services.setShown ("lfo", i); };
            addAndMakeVisible (k);
        }
    }
    void tick (int nowShown)
    {
        for (auto& k : sockets) k->refresh();
        if (nowShown == shown) return;
        shown = nowShown;
        for (int i = 0; i < kNumLfos; ++i) sockets[(size_t) i]->setBounds (juce::Rectangle<int> (22, 22).withCentre ({ xOf (i) + (i == shown ? 52 : 32), 11 }));
        repaint();
    }
    void paint (juce::Graphics& g) override
    {
        const int over = isMouseOver() ? tabAt (getMouseXYRelative().x) : -1;
        for (int i = 0; i < kNumLfos; ++i)
        {
            const float x = (float) xOf (i);
            if (i == shown)
            {
                const juce::Rectangle<float> r (x, 0.0f, 63.0f, 23.0f);
                g.setColour (st::Theme::get().bg4.overlaidWith (juce::Colours::white.withAlpha (0.02f)));
                g.fillRoundedRectangle (r, 6.0f);
                g.setColour (juce::Colours::white.withAlpha (0.12f));
                g.drawRoundedRectangle (r.reduced (0.5f), 5.5f, 1.0f);
            }
            text (g, i == shown ? modSourceName (srcLfo + i) : juce::String (i + 1), x + 8.0f, 15.0f, 11.0f, i == shown ? white() : i == over ? ink() : quiet());
        }
    }
    void mouseMove (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const int i = tabAt (e.x);
        if (! e.mods.isPopupMenu()) { services.setShown ("lfo", i); return; }
        juce::PopupMenu m;
        addLfoItems (m, services.getProcessor(), i, this);
        st::showMenu (m, this, {}, true);
    }
    /** What the menu of a tab does, without the menu: 10 x tab + which of its items. */
    void handleCommandMessage (int command) override
    {
        juce::PopupMenu m;
        addLfoItems (m, services.getProcessor(), command / 10, this);
        int n = 0;
        for (juce::PopupMenu::MenuItemIterator it (m); it.next();)
            if (auto& item = it.getItem(); n++ == command % 10 && item.isEnabled && item.action) { const auto act = item.action; act(); return; }
    }
private:
    Services& services;
    std::vector<std::unique_ptr<Socket>> sockets;
    int shown = -1;
    int xOf (int i) const { return 49 * i + (i > shown ? 16 : 0); }
    int tabAt (int x) const { int i = kNumLfos - 1; while (i > 0 && x < xOf (i)) --i; return i; }
};

/** Everything of one LFO: made anew when another one is shown. */
class LfoPage : public juce::Component
{
public:
    LfoPage (Services& s, int l)
        : services (s), index (l), picture (s, l), shape (s, ids::lfo (l, "shape")), mode (s, ids::lfo (l, "mode")), grid (s), voice (s, ids::lfo (l, "voice"), lfo (l), Switch::Look::slide),
          sync (s, l), isSynced (s.getProcessor().apvts.getRawParameterValue (ids::lfo (l, "sync")))
    {
        setInterceptsMouseClicks (false, true);
        addAndMakeVisible (picture);
        picture.setBounds (8, 34, 300, 96);
        int y = 34;
        for (juce::Component* c : std::initializer_list<juce::Component*> { &shape, &mode, &grid })
        {
            addAndMakeVisible (*c);
            c->setBounds (314, y, 94, 20);
            y += 24;
        }
        shape.setComponentID (ids::lfo (l, "shape"));
        shape.setTooltip ("The shape of one round. Any of them can be drawn on.");
        shape.buildMenu = [this] (juce::PopupMenu& m, const std::function<void (juce::PopupMenu&, int)>& addChoice)
        {
            for (int i = 0; i < (int) LfoShape::count; ++i) { addChoice (m, i); if (i == 0) m.addSeparator(); }
            juce::PopupMenu ready;
            picture.addReadyItems (ready);
            m.addSeparator();
            m.addSubMenu ("Draw from", ready);
        };
        mode.setComponentID (ids::lfo (l, "mode"));
        mode.setTooltip ("Retrigger starts with every note, Free runs with the song, Envelope goes round once.");
        addAndMakeVisible (voice);
        voice.setBounds (383, 108, 28, 19);
        voice.setTooltip ("On: every note has an LFO of its own. Off: one for all notes.");

        auto add = [&] (const char* id, const char* caption, float x, const char* tip) -> Dial&
        {
            auto& d = *dials.emplace_back (std::make_unique<Dial> (s, ids::lfo (l, id), caption, lfo (l)));
            d.setComponentID (ids::lfo (l, id));
            d.setFace (26.0f);
            d.setShowsValue (true);
            d.setTooltip (tip);
            addAndMakeVisible (d);
            d.centreAt (x, 153.0f, 60, 29.0f);
            return d;
        };
        rate = &add ("rate", "Rate", 40.0f, "How fast it goes round");
        division = &add ("div", "Rate", 40.0f, "How long one round takes, in the time of the song");
        for (auto* d : { rate, division }) d->extendContextMenu = [this, d] (juce::PopupMenu& m) { addRateItems (m, d == division); };
        division->onModulationDropped = [this] (int source) { modulateRate (source); };
        addAndMakeVisible (sync);
        sync.setBounds (60, 146, 28, 15);
        auto time = [&s] (Dial& d) { d.valueText = [v = s.getProcessor().apvts.getRawParameterValue (d.getParameter().getParameterID())] { return timeText (v->load (std::memory_order_relaxed)); }; };
        time (add ("rise", "Rise", 107.0f, "Fades it in over this time"));
        time (add ("delay", "Delay", 174.0f, "Waits so long after the note begins"));
        add ("smooth", "Smooth", 241.0f, "Rounds off edges and corners");
        add ("phase", "Phase", 308.0f, "Where in the round it begins");
        add ("stereo", "Stereo", 375.0f, "Lets the right side run ahead of the left in levels, pan, blend, filters and output. Pitch, position, warps and effects move as one.");
        followSync();
    }
    void tick (double dt, int gridSteps)
    {
        picture.setGrid (gridSteps);
        picture.tick (dt);
        followSync();
    }
private:
    Services& services;
    const int index;
    ShapeEditor picture;
    Drop shape, mode;
    GridDrop grid;
    Switch voice;
    SyncButton sync;
    std::vector<std::unique_ptr<Dial>> dials;
    Dial *rate = nullptr, *division = nullptr;                      // on one place; the one that counts is shown
    std::atomic<float>* isSynced;
    bool isModulated = false;
    int dragSource = -1;

    /** The modulation belongs to the rate in Hz. In sync the dial shows it at rest, and what is dropped there goes to that rate. */
    void followSync()
    {
        const bool on = isSynced->load (std::memory_order_relaxed) >= 0.5f;
        rate->setVisible (! on);
        division->setVisible (on);
        auto& mods = services.getMods();
        const auto shown = mods.getDisplay (target::lfoRate (index), division->getNormalised());
        if (shown.active != isModulated)
        {
            isModulated = shown.active;
            if (isModulated) division->showModulation ([this]
            {
                auto d = services.getMods().getDisplay (target::lfoRate (index), division->getNormalised());
                d.current = division->getNormalised();
                d.colour = d.colour.withAlpha (0.55f);
                return d;
            });
            else division->showModulation ({});
            division->setTooltip (isModulated ? "How long one round takes. Its modulation rests until Sync is off." : "How long one round takes, in the time of the song");
        }
        if (const int d = mods.getDragSource(); d != dragSource)
        {
            dragSource = d;
            division->setModulationDropHint (d >= 0, d >= 0 ? modSource (d) : juce::Colour());
        }
    }
    void modulateRate (int source)
    {
        auto& mods = services.getMods();
        auto& proc = services.getProcessor();
        {
            UndoStep now (proc, {});                                // gets its name from the connection
            mods.connect (source, target::lfoRate (index));
            now.set (proc.param (ids::lfo (index, "sync")), 0.0f);
        }
        mods.setDragSource (-1);
    }
    void addRateItems (juce::PopupMenu& m, bool synced)
    {
        const juce::Component::SafePointer<LfoPage> safe (this);
        auto set = [safe] (const char* what, const juce::String& step, float value)
        {
            if (safe == nullptr) return;
            auto& proc = safe->services.getProcessor();
            UndoStep (proc, step).set (proc.param (ids::lfo (safe->index, what)), value);
        };
        const auto name = modSourceName (srcLfo + index);
        m.addItem ("In time with the song", true, synced, [set, name, synced] { set ("sync", name + (synced ? " free" : " in time"), synced ? 0.0f : 1.0f); });
        if (! synced) return;
        juce::PopupMenu divisions;
        const auto names = divisionNames();
        const int now = juce::roundToInt (division->getParameter().convertFrom0to1 (division->getNormalised()));
        for (int i = 0; i < names.size(); ++i)
            divisions.addItem (names[i], true, i == now, [set, i, step = name + " " + names[i], max = names.size() - 1] { set ("div", step, (float) i / (float) max); });
        m.addSubMenu ("Length", divisions);
        services.getMods().addMenuItems (m, target::lfoRate (index));
    }
};

class LfoPanel : public View
{
public:
    explicit LfoPanel (Services& s) : services (s), tabs (s)
    {
        setComponentID ("lfos");
        setTitle ("LFOs");
        addAndMakeVisible (tabs);
        tabs.setBounds (4, 3, 410, 23);
        follow();
    }
    void tick (double dt) override { follow(); page->tick (dt, gridSteps); }
    void paintStill (juce::Graphics& g) override
    {
        const juce::Rectangle<float> r (8.0f, 34.0f, 300.0f, 96.0f);
        well (g, r);
        // the paper of the points: steps and quarters lie where they stick
        const int steps = gridSteps > 0 ? gridSteps : 4;
        for (int i = 1; i < steps; ++i)
        {
            g.setColour (juce::Colours::white.withAlpha (i * 4 % steps == 0 ? 0.1f : 0.04f));
            g.fillRect (r.getX() + 10.0f + 280.0f * (float) i / (float) steps - 0.5f, r.getY() + 3.0f, 1.0f, r.getHeight() - 6.0f);
        }
        g.setColour (juce::Colours::white.withAlpha (0.045f));
        for (int i = 1; i < 4; ++i) g.fillRect (r.getX() + 3.0f, r.getY() + 88.0f - 19.5f * (float) i - 0.5f, r.getWidth() - 6.0f, 1.0f);
        text (g, "Per voice", 316.0f, 121.0f, 10.5f, ink());
    }
private:
    Services& services;
    LfoTabs tabs;
    std::unique_ptr<LfoPage> page;
    int shown = -1, gridSteps = -1;
    void follow()
    {
        if (const int steps = GridDrop::read (services); steps != gridSteps) { gridSteps = steps; stillChanged(); }
        const int now = juce::jlimit (0, kNumLfos - 1, services.getShown ("lfo"));
        tabs.tick (now);
        if (now == shown) return;
        shown = now;
        page = std::make_unique<LfoPage> (services, now);
        page->setBounds (0, 0, 416, 206);
        addAndMakeVisible (*page, 0);
        services.getMods().refresh();
    }
};

}

std::unique_ptr<View> makeLfoPanel (Services& s) { return std::make_unique<LfoPanel> (s); }

} // namespace stsynth
