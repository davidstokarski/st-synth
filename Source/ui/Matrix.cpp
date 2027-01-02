#include "ModBinder.h"
#include "Panels.h"

/*  The table of everything that is modulated. It shows the patch as it is, whoever changes it; what is dragged here goes to the patch
    at once, one undo step per gesture. */

namespace stsynth
{
using namespace style;

namespace
{

constexpr int rowHeight = 25, rowWidth = 594, visibleRows = 14;

juce::String depthText (float depth)
{
    const int percent = juce::roundToInt (depth * 100.0f);
    return (percent > 0 ? "+" : "") + minus (juce::String (percent)) + "%";
}
bool sameWay (const ModRoute& a, const ModRoute& b) noexcept { return a.source == b.source && a.target == b.target; }
bool same (const ModRoute& a, const ModRoute& b) noexcept { return sameWay (a, b) && juce::exactlyEqual (a.depth, b.depth) && a.bipolar == b.bipolar && a.on == b.on; }
bool swings (const ModRoute& r) noexcept { return r.bipolar || isNaturallyBipolar (r.source); }
juce::String targetName (StSynthProcessor& p, int t) { return p.param (target::id (t)).getName (48); }
/** The first target of each effect. */
constexpr target::FxT firstOf[] = { target::driveAmount, target::chorusRate, target::phaserRate, target::delayTime, target::reverbDecay, target::eqLowGain, target::compAmount, target::widthWidth, target::numFxT };
/** What ModBinder gives a new route. */
float usualDepth (int t) noexcept
{
    const int k = t % target::numPerSource;
    return t < target::subLevel && (k == target::coarse || k == target::fine) ? 0.25f : 0.4f;
}

/** Why nothing would be heard of a route to `t` as things are, or empty. */
juce::String restsBecause (const StSynthProcessor& p, int t)
{
    if (t < target::subLevel)
    {
        const int s = t / target::numPerSource, k = t % target::numPerSource;
        if (! p.isOn (ids::source (s, "on"))) return "source " + letter (s) + " is off";
        if ((k == target::warp1 || k == target::warp2) && p.getChoice (ids::source (s, k == target::warp1 ? "w1t" : "w2t")) == (int) Warp::off) return k == target::warp1 ? "warp 1 is off" : "warp 2 is off";
        if ((k == target::size || k == target::spray) && (SourceType) p.getChoice (ids::source (s, "type")) != SourceType::granular) return "source " + letter (s) + " is not granular";
        return {};
    }
    if (t == target::subLevel) return p.isOn (ids::sub ("on")) ? juce::String() : juce::String ("the sub is off");
    for (int f = 0; f < kNumFilters; ++f)
        if (const int k = t - target::filter (f, target::cutoff); juce::isPositiveAndBelow (k, (int) target::numPerFilter) && ! p.isOn (ids::filter (f, "on"))) return "filter " + juce::String (f + 1) + " is off";
    if (const int l = t - target::firstLfo; juce::isPositiveAndBelow (l, kNumLfos) && p.isOn (ids::lfo (l, "sync"))) return "LFO " + juce::String (l + 1) + " runs in time with the song";
    if (juce::isPositiveAndBelow (t - target::firstBlend, (int) target::numBlend) && ! p.isOn (ids::blend ("on"))) return "the blend map is off";
    if (t == target::fx (target::delayTime) && p.isOn (ids::fx (Fx::delay, "sync"))) return "the delay runs in time with the song";
    if (const int k = t - target::firstFx; juce::isPositiveAndBelow (k, (int) target::numFxT))
    {
        int f = kNumFx - 1;
        while (f > 0 && k < firstOf[f]) --f;
        if (! p.isOn (ids::fx ((Fx) f, "on"))) return fxNames()[f] + " is off";
    }
    return {};
}

constexpr int pickSource = 1000, pickTarget = 2000;       // command messages: what was chosen in a menu, plus its index
using AddItem = std::function<void (juce::PopupMenu&, int index, const juce::String& name)>;
void addSources (juce::PopupMenu& m, StSynthProcessor& p, int current, const AddItem& add)
{
    static constexpr std::tuple<const char*, int, int> groups[] = { { "Envelopes", srcEnv, srcLfo }, { "LFOs", srcLfo, srcMacro }, { "Macros", srcMacro, srcVelocity }, { "Played", srcVelocity, kNumModSources } };
    for (auto [name, first, last] : groups)
    {
        juce::PopupMenu sub;
        for (int s = first; s < last; ++s) add (sub, s, p.patch.getSourceName (s));
        m.addSubMenu (name, sub, true, nullptr, current >= first && current < last);
    }
}
void addTargets (juce::PopupMenu& m, StSynthProcessor& p, int current, const AddItem& add)
{
    // "Filter 1 Cutoff" is "Cutoff" below "Filter 1"
    auto group = [&] (juce::PopupMenu& into, const juce::String& name, int first, int count, bool wholeNames = false)
    {
        juce::StringArray names;
        for (int t = first; t < first + count; ++t) names.add (targetName (p, t));
        int shared = names[0].length();
        for (auto& n : names) while (! n.startsWith (names[0].substring (0, shared))) --shared;
        shared = wholeNames || count < 2 ? 0 : names[0].substring (0, shared).lastIndexOfChar (' ') + 1;
        juce::PopupMenu sub;
        for (int i = 0; i < count; ++i) add (sub, first + i, names[i].substring (shared));
        into.addSubMenu (name, sub, true, nullptr, current >= first && current < first + count);
    };
    for (int s = 0; s < kNumSources; ++s) group (m, "Source " + letter (s), target::source (s, target::pos), target::numPerSource);
    add (m, target::subLevel, targetName (p, target::subLevel));
    m.addSeparator();
    for (int f = 0; f < kNumFilters; ++f) group (m, "Filter " + juce::String (f + 1), target::filter (f, target::cutoff), target::numPerFilter);
    m.addSeparator();
    for (int e = 0; e < kNumEnvs; ++e) group (m, modSourceName (srcEnv + e), target::env (e, target::attack), target::numPerEnv);
    group (m, "LFO rates", target::firstLfo, kNumLfos, true);
    group (m, "Blend", target::firstBlend, target::numBlend);
    m.addSeparator();
    juce::PopupMenu effects;
    const auto names = fxNames();
    for (int f = 0; f < kNumFx; ++f) group (effects, names[f], target::fx (firstOf[f]), firstOf[f + 1] - firstOf[f]);
    m.addSubMenu ("Effects", effects, true, nullptr, current >= target::firstFx && current < target::outGain);
    add (m, target::outGain, targetName (p, target::outGain));
}

//==============================================================================
/** One route. Everything in it is drawn and hit by itself: 64 of them stay light. */
class RouteRow : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit RouteRow (StSynthProcessor& p) : proc (p) {}
    /** `from` became `to`: the table changes the patch and stays in the same place. */
    std::function<void (const ModRoute& from, const ModRoute& to, const juce::String& step)> onChange;
    std::function<void (const ModRoute&)> onRemove;
    std::function<bool()> isScrolling;                          // the list is on its way: the wheel belongs to it

    enum class Zone { none, on, source, live, target, depth, value, both, remove };
    static juce::Rectangle<int> areaOf (Zone z)
    {
        switch (z)
        {
            case Zone::on:     return { 0, 0, 22, rowHeight };
            case Zone::source: return { 22, 0, 128, rowHeight };
            case Zone::live:   return { 154, 0, 48, rowHeight };
            case Zone::target: return { 210, 0, 172, rowHeight };
            case Zone::depth:  return { 386, 0, 112, rowHeight };
            case Zone::value:  return { 498, 0, 44, rowHeight };
            case Zone::both:   return { 544, 0, 26, rowHeight };
            case Zone::remove: return { 570, 0, 22, rowHeight };
            case Zone::none:   break;
        }
        return {};
    }
    const ModRoute& getRoute() const noexcept { return route; }
    void show (const ModRoute& r)
    {
        const auto src = proc.patch.getSourceName (r.source), dst = targetName (proc, r.target);
        if (same (r, route) && src == sourceText && dst == targetText) return;
        if (! sameWay (r, route)) letGo();
        route = r;
        sourceText = src;
        targetText = dst;
        rests = restsBecause (proc, r.target);
        setTitle (src + " to " + dst);
        repaint();
    }
    /** Another route comes under the hand, or none: what was being done to this one is over. */
    void letGo()
    {
        dragging = false;
        replaced = true;
        field.close();
        replaced = false;
    }
    void flash() { glow.snap (1.0f); glow.setTarget (0.0f); repaint(); }
    void tick (double dt)
    {
        if (glow.tick (dt, 2.5f)) repaint();
        // half pixels of the meter: finer steps cannot be seen
        if (const auto now = restsBecause (proc, route.target); now != rests) { rests = now; repaint (areaOf (Zone::target)); }
        if (const int now = juce::roundToInt (sourceValue() * 80.0f); now != live) { live = now; repaint (areaOf (Zone::live)); repaint (areaOf (Zone::depth)); }
    }

    void paint (juce::Graphics& g) override
    {
        const auto colour = modSource (route.source).withMultipliedAlpha (route.on ? 1.0f : 0.4f);
        const float middle = (float) rowHeight * 0.5f, base = middle + 3.6f, light = glow;
        if (hovered || light > 0.0f)
        {
            g.setColour (juce::Colours::white.withAlpha ((hovered ? 0.05f : 0.0f) + 0.12f * light));
            g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (0.0f, 1.0f), 5.0f);
        }
        auto touches = [&g] (Zone z) { return g.clipRegionIntersects (areaOf (z)); };
        auto words = [&] (Zone z, const juce::String& t, float x)
        {
            const bool over = zone == z;
            text (g, t, x, base, 10.5f, over ? white() : ! route.on || (z == Zone::target && rests.isNotEmpty()) ? dim() : ink(), Anchor::left, Weight::semibold, (float) areaOf (z).getRight() - x - 12.0f);
            if (! over) return;
            juce::Path p;
            const float ax = (float) areaOf (z).getRight() - 9.0f;
            p.addTriangle (ax - 3.0f, middle - 1.5f, ax + 3.0f, middle - 1.5f, ax, middle + 2.5f);
            g.setColour (quiet());
            g.fillPath (p);
        };
        if (touches (Zone::on))
        {
            const auto dot = juce::Rectangle<float> (6.4f, 6.4f).withCentre ({ 11.0f, middle });
            if (route.on) { g.setColour (green()); g.fillEllipse (dot); }
            if (! route.on || zone == Zone::on) { g.setColour (zone == Zone::on ? white() : dim()); g.drawEllipse (dot.expanded (zone == Zone::on ? 1.2f : 0.0f), 1.0f); }
        }
        if (touches (Zone::source))
        {
            g.setColour (colour);
            g.fillEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre ({ 31.0f, middle }));
            words (Zone::source, sourceText, 41.0f);
        }
        if (touches (Zone::live)) paintLive (g, colour, middle);
        if (touches (Zone::target)) words (Zone::target, targetText, 214.0f);
        if (touches (Zone::depth)) paintDepth (g, colour, middle);
        if (touches (Zone::value) && ! field.isOpen())
            text (g, depthText (route.depth), 538.0f, base, 10.5f, ! route.on ? dim() : zone == Zone::value || zone == Zone::depth || dragging ? white() : ink(), Anchor::right);
        if (touches (Zone::both)) paintDirection (g, middle);
        if (touches (Zone::remove)) st::icons::draw (g, st::icons::Icon::close, juce::Rectangle<float> (10.0f, 10.0f).withCentre ({ 581.0f, middle }), zone == Zone::remove ? white() : hovered ? quiet() : dim().withAlpha (0.5f));
    }

    juce::String getTooltip() override
    {
        switch (zone)
        {
            case Zone::on:     return route.on ? "On. Click: off" : "Off. Click: on";
            case Zone::live:   return "Where the source is right now";
            case Zone::target: return rests.isEmpty() ? juce::String() : "Nothing is heard of it: " + rests;
            case Zone::depth: case Zone::value: return "Drag: how far it moves the knob. Double-click types.";
            case Zone::both:   return isNaturallyBipolar (route.source) ? "This source always goes both ways" : route.bipolar ? "Both ways around the knob. Click: one way only" : "One way from the knob. Click: both ways around it";
            case Zone::remove: return "Remove";
            case Zone::source: case Zone::none: break;
        }
        return {};
    }
    void mouseEnter (const juce::MouseEvent& e) override { hovered = true; point (e.getPosition()); repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hovered = false; if (! dragging) zone = Zone::none; repaint(); }
    void mouseMove (const juce::MouseEvent& e) override { point (e.getPosition()); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        point (e.getPosition());
        st::ValueEntry::closeAny();
        if (e.mods.isPopupMenu()) { showMenu(); return; }
        if (zone != Zone::depth && zone != Zone::value) return;
        if (e.mods.isCommandDown() || e.mods.isAltDown()) { edit ("Modulation depth", [] (ModRoute& r) { r.depth = usualDepth (r.target); }); return; }
        dragging = true;
        stepped = false;
        drag.begin (*this, e, 0.5f + 0.5f * route.depth, st::feel::travel, st::ValueDrag::Axis::both);
    }
    void mouseDrag (const juce::MouseEvent& e) override { if (dragging && setDepth (2.0f * drag.move (e) - 1.0f, ! stepped)) stepped = true; }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        if ((zone != Zone::depth && zone != Zone::value) || (isScrolling && isScrolling())) { juce::Component::mouseWheelMove (e, w); return; }
        const float steps = st::feel::wheelSteps (e, w);
        if (dragging || juce::exactlyEqual (steps, 0.0f)) return;
        st::ValueEntry::closeAny();
        if (wheel.begins (this) || std::abs (turned - route.depth) > 0.001f) { turned = route.depth; stepped = false; }      // (an undo moves it, too)
        turned = juce::jlimit (-1.0f, 1.0f, turned + 2.0f * st::feel::wheelStep * steps);
        if (setDepth (turned, ! stepped)) stepped = true;
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (drag.isActive())                                    // (also when the route has gone meanwhile: the pointer comes back)
        {
            dragging = false;
            drag.end (e);
            point (e.mouseWasDraggedSinceMouseDown() ? e.getMouseDownPosition() : e.getPosition());
            repaint();
            return;
        }
        if (e.mods.isPopupMenu() || ! e.mouseWasClicked() || ! areaOf (zone).contains (e.getPosition())) return;
        switch (zone)
        {
            case Zone::on:     edit ("Modulation on or off", [] (ModRoute& r) { r.on = ! r.on; }); break;
            case Zone::both:   if (! isNaturallyBipolar (route.source)) edit ("Modulation direction", [] (ModRoute& r) { r.bipolar = ! r.bipolar; }); break;
            case Zone::remove: if (onRemove) onRemove (route); break;
            case Zone::source: chooseSource(); break;
            case Zone::target: chooseTarget(); break;
            case Zone::none: case Zone::live: case Zone::depth: case Zone::value: break;
        }
    }
    void mouseDoubleClick (const juce::MouseEvent&) override
    {
        if (zone != Zone::depth && zone != Zone::value) return;
        dragging = false;
        type();
    }
    /** The entries of its menus: another source or target. */
    void handleCommandMessage (int command) override
    {
        const bool isSource = command < pickTarget;
        edit (isSource ? "Modulation source" : "Modulation target", [&] (ModRoute& r) { (isSource ? r.source : r.target) = command - (isSource ? pickSource : pickTarget); });
    }
private:
    static constexpr float halfBar = 50.0f, barMiddle = 442.0f;
    StSynthProcessor& proc;
    ModRoute route;
    juce::String sourceText, targetText, rests;                 // rests: see restsBecause()
    st::ValueEntry field;
    st::Animated glow;
    Zone zone = Zone::none;
    bool hovered = false, dragging = false, stepped = false, replaced = false;
    st::ValueDrag drag;
    st::WheelTurn wheel;
    float turned = 0.0f;                                        // where the wheel has got to: small moves add up
    int live = 0;

    /** -1..1 (note, bend) or 0..1. Without a note: what is set by hand. */
    float sourceValue() const
    {
        const int s = route.source;
        if (s >= srcMacro && s < srcVelocity) return proc.param (ids::macro (s - srcMacro)).getValue();
        if (s == srcWheel) return proc.getModWheel();
        if (s == srcBend) return proc.getBend() * 2.0f - 1.0f;
        const auto& f = proc.engine.feedback;
        if (s < 0 || f.newest.load (std::memory_order_relaxed) < 0) return 0.0f;
        return juce::jlimit (-1.0f, 1.0f, f.sources[(size_t) s].load (std::memory_order_relaxed));
    }
    void paintLive (juce::Graphics& g, juce::Colour colour, float middle) const
    {
        const auto r = juce::Rectangle<float> (40.0f, 3.0f).withCentre ({ 178.0f, middle });
        const float v = (float) live / 80.0f;
        if (! isNaturallyBipolar (route.source)) { levelBar (g, r, v, colour); return; }
        levelBar (g, r, 0.0f, colour);
        g.setColour (colour);
        const float x = r.getCentreX() + 20.0f * v;
        g.fillRoundedRectangle (juce::Rectangle<float>::leftTopRightBottom (juce::jmin (x, r.getCentreX() - 1.0f), r.getY(), juce::jmax (x, r.getCentreX() + 1.0f), r.getBottom()), 1.5f);
    }
    void paintDepth (juce::Graphics& g, juce::Colour colour, float middle) const
    {
        const bool active = zone == Zone::depth || dragging;
        const float h = active ? 5.0f : 3.0f, to = barMiddle + halfBar * route.depth, from = swings (route) ? barMiddle - halfBar * route.depth : barMiddle;
        levelBar (g, juce::Rectangle<float> (2.0f * halfBar, h).withCentre ({ barMiddle, middle }), 0.0f, colour);
        g.setColour (juce::Colours::white.withAlpha (0.22f));
        g.fillRect (barMiddle - 0.5f, middle - 4.5f, 1.0f, 9.0f);
        g.setColour (colour.withMultipliedAlpha (swings (route) ? 0.75f : 1.0f));
        g.fillRoundedRectangle (juce::Rectangle<float>::leftTopRightBottom (juce::jmin (from, to), middle - h * 0.5f, juce::jmax (from, to), middle + h * 0.5f), h * 0.5f);
        g.setColour (route.on ? white() : dim());
        g.fillRoundedRectangle (juce::Rectangle<float> (2.4f, h + 5.0f).withCentre ({ to, middle }), 1.2f);
        // where the source has it right now
        const float v = (float) live / 80.0f, at = route.bipolar && ! isNaturallyBipolar (route.source) ? 2.0f * v - 1.0f : v;
        if (route.on && live != 0) { g.setColour (white()); g.fillEllipse (juce::Rectangle<float> (4.4f, 4.4f).withCentre ({ barMiddle + halfBar * route.depth * at, middle })); }
    }
    /** An arrow to one side, or to both. */
    void paintDirection (juce::Graphics& g, float middle) const
    {
        const bool both = swings (route), fixed = isNaturallyBipolar (route.source);
        const float x = (float) areaOf (Zone::both).getCentreX(), reach = 6.5f;
        juce::Path p;
        p.startNewSubPath (x - reach, middle); p.lineTo (x + reach, middle);
        p.startNewSubPath (x + reach - 3.0f, middle - 3.0f); p.lineTo (x + reach, middle); p.lineTo (x + reach - 3.0f, middle + 3.0f);
        if (both) { p.startNewSubPath (x - reach + 3.0f, middle - 3.0f); p.lineTo (x - reach, middle); p.lineTo (x - reach + 3.0f, middle + 3.0f); }
        g.setColour (fixed || ! route.on ? dim() : zone == Zone::both ? white() : both ? ivory() : quiet());
        g.strokePath (p, juce::PathStrokeType (1.3f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    void point (juce::Point<int> p)
    {
        if (dragging) return;
        auto now = Zone::none;
        for (auto z : { Zone::on, Zone::source, Zone::target, Zone::depth, Zone::value, Zone::both, Zone::remove, Zone::live }) if (areaOf (z).contains (p)) now = z;
        if (now == zone) return;
        zone = now;
        const bool slides = zone == Zone::depth || zone == Zone::value, still = zone == Zone::none || zone == Zone::live || (zone == Zone::both && isNaturallyBipolar (route.source));
        setMouseCursor (slides ? juce::MouseCursor::LeftRightResizeCursor : still ? juce::MouseCursor::NormalCursor : juce::MouseCursor::PointingHandCursor);
        repaint();
    }
    bool setDepth (float d, bool newStep)
    {
        d = std::round (d * 1000.0f) * 0.001f;
        if (juce::exactlyEqual (d, route.depth)) return false;
        if (newStep) proc.patch.beginStep ("Modulation depth");
        auto r = route;
        r.depth = d;
        proc.patch.setRoute (r);
        route = r;
        repaint();
        return true;
    }
    template <typename Change> void edit (const juce::String& step, Change&& change)
    {
        st::WheelTurn::endAny();
        auto r = route;
        change (r);
        if (onChange && ! same (r, route)) onChange (route, r, step);
    }
    void type()
    {
        field.open (*this, areaOf (Zone::value).expanded (4, 0).reduced (0, 2), depthText (route.depth), [this] (const juce::String& t)
        {
            const auto typed = st::params::plainNumbers (t);
            if (! replaced && typed.containsAnyOf ("0123456789")) edit ("Modulation depth", [&] (ModRoute& r) { r.depth = juce::jlimit (-1.0f, 1.0f, typed.getFloatValue() * 0.01f); });
        });
        repaint();
    }
    AddItem item (bool isSource)
    {
        juce::Component::SafePointer<RouteRow> safe (this);
        return [safe, isSource, from = route] (juce::PopupMenu& m, int index, const juce::String& name)
        {
            const bool current = index == (isSource ? from.source : from.target);
            const bool there = safe->proc.patch.getRoute (isSource ? index : from.source, isSource ? from.target : index).has_value();
            m.addItem (name, current || ! there, current, [safe, isSource, index, from] { if (safe != nullptr && sameWay (safe->route, from)) safe->handleCommandMessage ((isSource ? pickSource : pickTarget) + index); });
        };
    }
    void chooseSource() { juce::PopupMenu m; addSources (m, proc, route.source, item (true)); st::showMenu (m, this, {}, true); }
    void chooseTarget() { juce::PopupMenu m; addTargets (m, proc, route.target, item (false)); st::showMenu (m, this, {}, true); }
    void showMenu()
    {
        juce::Component::SafePointer<RouteRow> safe (this);
        auto change = [safe, from = route] (const juce::String& step, std::function<void (ModRoute&)> f)
        {
            return [safe, from, step, f] { if (safe != nullptr && sameWay (safe->route, from)) safe->edit (step, f); };
        };
        juce::PopupMenu m, src, dst;
        m.addSectionHeader (sourceText + " to " + targetText);
        m.addItem ("On", true, route.on, change ("Modulation on or off", [] (ModRoute& r) { r.on = ! r.on; }));
        m.addItem ("Both directions", ! isNaturallyBipolar (route.source), swings (route), change ("Modulation direction", [] (ModRoute& r) { r.bipolar = ! r.bipolar; }));
        m.addItem ("Turn around", change ("Modulation depth", [] (ModRoute& r) { r.depth = -r.depth; }));
        m.addItem ("Enter depth...", [safe] { if (safe != nullptr) safe->type(); });
        addSources (src, proc, route.source, item (true));
        addTargets (dst, proc, route.target, item (false));
        m.addSeparator();
        m.addSubMenu ("Source", src);
        m.addSubMenu ("Target", dst);
        m.addSeparator();
        auto all = [safe] (const juce::String& step, std::function<void (Patch&)> f) { return [safe, step, f] { if (safe != nullptr) { auto& p = safe->proc.patch; p.beginStep (step); f (p); } }; };
        m.addItem ("Remove", [safe, from = route] { if (safe != nullptr && safe->onRemove) safe->onRemove (from); });
        m.addItem ("Remove all from " + sourceText, all ("Remove modulation", [s = route.source] (Patch& p) { p.removeRoutesFrom (s); }));
        m.addItem ("Remove all to " + targetText, all ("Remove modulation", [t = route.target] (Patch& p) { p.removeRoutesTo (t); }));
        st::showMenu (m, this, {}, true);
    }
};

//==============================================================================
class Matrix : public st::Popover, public Ticking, private juce::ChangeListener
{
public:
    static constexpr int panelWidth = 640, panelHeight = 48 + 20 + visibleRows * rowHeight + 10 + 24 + 14;
    explicit Matrix (Services& s)
        : Popover ("Modulation"), services (s), proc (s.getProcessor()),
          addSource ("Source", [this] { chooseSource(); }), addTarget ("Target", [this] { chooseTarget(); })
    {
        setComponentID ("matrix");
        juce::Component::setTitle ("Modulation matrix");
        static constexpr const char* const names[] = { "Order", "Source", "Target" };
        static constexpr const char* const tips[] = { "In the order they were made", "By what moves", "By what is moved" };
        for (int i = 0; i < 3; ++i)
        {
            auto& c = *sorts.emplace_back (std::make_unique<Chip> (names[i], [this, i] { services.setShown ("matrixSort", i); rebuild(); }, ivory()));
            c.isLit = [this, i] { return services.getShown ("matrixSort") == i; };
            c.setTooltip (tips[i]);
            c.setComponentID ("sort" + juce::String (names[i]));
            addAndMakeVisible (c);
        }
        for (auto* c : { &addSource, &addTarget }) { c->setArrow (true); addAndMakeVisible (c); }
        addSource.setComponentID ("addSource");
        addTarget.setComponentID ("addTarget");
        viewport.setViewedComponent (&list, false);
        viewport.setScrollBarsShown (true, false);
        viewport.setScrollBarThickness (8);
        addAndMakeVisible (viewport);
        proc.patch.addChangeListener (this);
        rebuild();
    }
    ~Matrix() override { proc.patch.removeChangeListener (this); }
    void tick (double dt) override
    {
        const auto visible = viewport.getViewArea();
        for (auto& r : rows) if (r->isVisible() && r->getBounds().intersects (visible)) r->tick (dt);
        for (auto& c : sorts) c->refresh();
    }
private:
    Services& services;
    StSynthProcessor& proc;
    juce::Component list;                                               // before the viewport that shows it
    struct Scroll : juce::Viewport                                      // knows when it was moved last
    {
        void visibleAreaChanged (const juce::Rectangle<int>&) override { movedAt = juce::Time::getMillisecondCounterHiRes(); }
        double movedAt = 0.0;
    } viewport;
    std::vector<std::unique_ptr<RouteRow>> rows;                        // as many as were ever needed
    std::vector<std::unique_ptr<Chip>> sorts;
    Chip addSource, addTarget;
    int count = 0, newSource = -1, newTarget = -1;                      // of the route that is being made

    void changeListenerCallback (juce::ChangeBroadcaster*) override { rebuild(); }
    void rebuild()
    {
        auto routes = proc.patch.getRoutes();
        if (const int sort = services.getShown ("matrixSort"); sort > 0)
            std::stable_sort (routes.begin(), routes.end(), [sort] (auto& a, auto& b) { return sort == 1 ? std::pair (a.source, a.target) < std::pair (b.source, b.target) : std::pair (a.target, a.source) < std::pair (b.target, b.source); });
        while (rows.size() < routes.size())
        {
            auto& r = *rows.emplace_back (std::make_unique<RouteRow> (proc));
            r.setComponentID ("route" + juce::String (rows.size()));
            r.setBounds (0, (int) (rows.size() - 1) * rowHeight, rowWidth, rowHeight);
            r.onChange = [this] (auto& from, auto& to, auto& step) { change (from, to, step); };
            r.isScrolling = [this] { return juce::Time::getMillisecondCounterHiRes() - viewport.movedAt < 300.0; };
            r.onRemove = [this] (auto& route) { proc.patch.beginStep ("Remove modulation"); proc.patch.removeRoute (route.source, route.target); rebuild(); };
            list.addChildComponent (r);
        }
        for (size_t i = 0; i < rows.size(); ++i)
        {
            if (i < routes.size()) rows[i]->show (routes[i]); else rows[i]->letGo();
            rows[i]->setVisible (i < routes.size());
        }
        if (count != (int) routes.size()) { count = (int) routes.size(); repaint(); }
        list.setSize (rowWidth, juce::jmax (1, count * rowHeight));
        const bool room = count < kMaxRoutes;
        for (auto* c : { &addSource, &addTarget }) { c->setEnabled (room); c->setAlpha (room ? 1.0f : 0.4f); }
    }
    /** Another source or target makes it another route to the patch. So that it keeps its place, those after it are put behind it again. */
    void change (const ModRoute& from, const ModRoute& to, const juce::String& step)
    {
        auto& patch = proc.patch;
        patch.beginStep (step);
        if (! sameWay (from, to))
        {
            const auto all = patch.getRoutes();
            auto i = std::find_if (all.begin(), all.end(), [&] (auto& r) { return sameWay (r, from); });
            if (i == all.end()) return;
            for (auto k = i; k != all.end(); ++k) patch.removeRoute (k->source, k->target);
            patch.setRoute (to);
            for (auto k = i + 1; k != all.end(); ++k) patch.setRoute (*k);
        }
        else patch.setRoute (to);
        rebuild();
        if (! sameWay (from, to)) reveal (to);
    }
    void reveal (const ModRoute& route)
    {
        for (int i = 0; i < count; ++i)
        {
            auto& r = *rows[(size_t) i];
            if (! sameWay (r.getRoute(), route)) continue;
            const int y = viewport.getViewPositionY(), room = viewport.getViewHeight();
            if (r.getY() < y || r.getBottom() > y + room) viewport.setViewPosition (0, juce::jlimit (0, juce::jmax (0, list.getHeight() - room), r.getY() - room / 2));
            r.flash();
        }
    }
    void chooseSource()
    {
        juce::PopupMenu m;
        addSources (m, proc, newSource, choice (newSource, newTarget, true));
        st::showMenu (m, &addSource);
    }
    void chooseTarget()
    {
        juce::PopupMenu m;
        addTargets (m, proc, newTarget, choice (newTarget, newSource, false));
        st::showMenu (m, &addTarget);
    }
    AddItem choice (int chosen, int other, bool isSource)
    {
        juce::Component::SafePointer<Matrix> safe (this);
        return [safe, chosen, other, isSource] (juce::PopupMenu& m, int index, const juce::String& name)
        {
            const bool there = other >= 0 && safe->proc.patch.getRoute (isSource ? index : other, isSource ? other : index).has_value();
            m.addItem (name, ! there, chosen == index, [safe, isSource, index] { if (safe != nullptr) safe->handleCommandMessage ((isSource ? pickSource : pickTarget) + index); });
        };
    }
    /** One end of a new route. As soon as both are known it is there. */
    void handleCommandMessage (int command) override
    {
        (command < pickTarget ? newSource : newTarget) = command - (command < pickTarget ? pickSource : pickTarget);
        if (newSource >= 0 && newTarget >= 0)
        {
            const ModRoute made { newSource, newTarget };
            newSource = newTarget = -1;
            services.getMods().connect (made.source, made.target);
            rebuild();
            reveal (made);
        }
        addSource.setText (newSource >= 0 ? proc.patch.getSourceName (newSource) : juce::String ("Source"));
        addTarget.setText (newTarget >= 0 ? targetName (proc, newTarget) : juce::String ("Target"));
    }
    void layoutContent (juce::Rectangle<int> r) override
    {
        auto head = getHeaderBounds();
        head.removeFromRight (4);
        for (size_t i = sorts.size(); i-- > 0;) { sorts[i]->setBounds (head.removeFromRight (52).withSizeKeepingCentre (52, 20)); head.removeFromRight (4); }
        r.removeFromTop (20);
        viewport.setBounds (r.removeFromTop (visibleRows * rowHeight));
        r.removeFromTop (10);
        auto row = r.removeFromTop (24);
        row.removeFromLeft (76);
        addSource.setBounds (row.removeFromLeft (140));
        row.removeFromLeft (24);
        addTarget.setBounds (row.removeFromLeft (180));
    }
    void paintContent (juce::Graphics& g) override
    {
        text (g, "Sort by", (float) sorts.front()->getX() - 8.0f, (float) sorts.front()->getBounds().getCentreY() + 3.6f, 10.5f, quiet(), Anchor::right);
        const auto r = getContentBounds();
        const float x = (float) r.getX(), base = (float) viewport.getY() - 9.0f;
        if (count > 0) for (auto [name, at] : { std::pair ("Source", 41.0f), std::pair ("Now", 158.0f), std::pair ("Target", 214.0f), std::pair ("Depth", 392.0f) }) text (g, name, x + at, base, 9.5f, dim());
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        g.fillRect (x, (float) viewport.getY() - 2.0f, (float) r.getWidth(), 1.0f);
        g.fillRect (x, (float) viewport.getBottom() + 3.0f, (float) r.getWidth(), 1.0f);
        const float line = (float) addSource.getBounds().getCentreY() + 3.6f;
        text (g, "New route", x + 6.0f, line, 10.5f, quiet());
        text (g, "to", (float) addSource.getRight() + 12.0f, line, 10.5f, quiet(), Anchor::centre);
        text (g, count == kMaxRoutes ? "All 64 routes are in use" : juce::String (count) + " of " + juce::String (kMaxRoutes), x + (float) r.getWidth() - 6.0f, line, 10.5f, quiet(), Anchor::right);
        if (count == 0) text (g, "Drag a ring from an envelope, LFO or macro onto any knob, and it shows up here.", x + (float) r.getWidth() * 0.5f, (float) viewport.getBounds().getCentreY(), 11.5f, quiet(), Anchor::centre);
    }
};

}

std::unique_ptr<st::Popover> makeMatrix (Services& s, juce::Point<int>& size)
{
    size = { Matrix::panelWidth, Matrix::panelHeight };
    return std::make_unique<Matrix> (s);
}

} // namespace stsynth
