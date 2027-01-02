#include "Panels.h"
#include "ModBinder.h"

/*  A source's controls: the large panel of A, B and C, the small one of D, and D's large one in a popover. Which controls there are
    depends on the source's type; all of them exist all the time and only the right ones are visible, so that a change of type (by hand,
    preset, undo or automation) is one repaint. */

namespace stsynth
{
using namespace style;

bool isWarpOffered (int i, SourceType type, int source) { return i >= 0 && i < (int) Warp::count && warpSuits ((Warp) i, type) && i != (int) Warp::ringA + source; }
void addWarps (juce::PopupMenu& m, SourceType type, int source, const std::function<void (juce::PopupMenu&, int)>& add)
{
    auto group = [&] (juce::PopupMenu& to, Warp first, Warp final) { for (int i = (int) first; i <= (int) final; ++i) if (isWarpOffered (i, type, source)) add (to, i); };
    add (m, (int) Warp::off);
    if (type == SourceType::wavetable || type == SourceType::spectral) { m.addSectionHeader ("Shape"); group (m, Warp::bend, Warp::comb); }
    m.addSectionHeader ("Tone");
    group (m, Warp::lowCut, Warp::crush);
    m.addSectionHeader ("With another source");
    juce::PopupMenu fm, ring;
    group (fm, Warp::fmA, Warp::fmSub);
    group (ring, Warp::ringA, Warp::ringSub);
    m.addSubMenu ("FM from", fm);
    m.addSubMenu ("Ring with", ring);
}

namespace
{

/** "+1", "0", "−4.25": without needless zeros. */
juce::String withSign (float v, int decimals)
{
    auto t = decimals > 0 ? juce::String (v, decimals) : juce::String (juce::roundToInt (v));     // juce writes every digit there is when asked for none
    if (decimals > 0) t = t.trimCharactersAtEnd ("0").trimCharactersAtEnd (".");
    if (t.getFloatValue() == 0.0f) return "0";
    return v > 0.0f ? "+" + t : minus (t);
}
bool isTone (Warp w) { return w == Warp::lowCut || w == Warp::highCut; }
/** The same as warpNames(), but short enough for the small panel's dial. */
juce::String shortName (Warp w)
{
    if (w == Warp::off || isTone (w)) return "Tone";
    if (w >= Warp::fmA && w <= Warp::ringSub)
    {
        const bool ring = w >= Warp::ringA;
        const int from = (int) w - (int) (ring ? Warp::ringA : Warp::fmA);
        return from < 4 ? (ring ? "Ring " : "FM ") + letter (from) : juce::String (ring ? "Ring" : "FM Sub");
    }
    return w == Warp::quantise ? "Quant" : w == Warp::squeeze ? "Pinch" : warpNames()[(int) w];
}
juce::String positionName (SourceType t, bool brief)
{
    return t == SourceType::granular ? "Scan" : t == SourceType::sample ? "Start" : brief ? "Pos" : "Position";
}

//==============================================================================
/** Tuning that can be modulated: takes a source dropped on it like the dials, and offers the same menu. */
class PitchSlot : public NumberSlot, public juce::DragAndDropTarget
{
public:
    PitchSlot (Services& s, int source, target::SourceT t, const juce::String& name) : NumberSlot (s, target::id (target::source (source, t)), name), mods (s.getMods()), aim (target::source (source, t)), caption (name)
    {
        extendContextMenu = [this] (juce::PopupMenu& m) { mods.addMenuItems (m, aim); };
    }
    /** Shows by whom it is moved, and that it takes what is being dragged. */
    void tick()
    {
        const auto d = mods.getDisplay (aim, normValue);
        const auto now = over >= 0 ? style::modSource (over) : d.active ? d.colour : juce::Colour();
        if (now != dot || (mods.getDragSource() >= 0) != wanted) { dot = now; wanted = mods.getDragSource() >= 0; repaint(); }
    }
    void paint (juce::Graphics& g) override
    {
        NumberSlot::paint (g);
        const float h = (float) getHeight(), x = 8.0f + style::width (caption, 10.0f, Weight::medium) + 5.0f;
        const float value = (float) getWidth() - 7.0f - style::width (textFor ? textFor (param.convertFrom0to1 (normValue)) : param.getCurrentValueAsText(), 10.5f);
        if (! dot.isTransparent() && x + 4.0f < value) { g.setColour (dot); g.fillEllipse (juce::Rectangle<float> (4.0f, 4.0f).withCentre ({ x, h * 0.5f + 0.5f })); }
        if (! wanted) return;
        g.setColour (style::modSource (mods.getDragSource()).withAlpha (over >= 0 ? 1.0f : 0.45f));
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.75f), 5.0f, over >= 0 ? 1.5f : 1.0f);
    }
    bool isInterestedInDragSource (const SourceDetails& d) override { return sourceOf (d) >= 0; }
    void itemDragEnter (const SourceDetails& d) override { over = sourceOf (d); tick(); }
    void itemDragExit (const SourceDetails&) override { over = -1; tick(); }
    void itemDropped (const SourceDetails& d) override { over = -1; mods.connect (sourceOf (d), aim); mods.setDragSource (-1); tick(); }
private:
    ModBinder& mods;
    const int aim;
    const juce::String caption;
    int over = -1;
    bool wanted = false;
    juce::Colour dot;
    static int sourceOf (const SourceDetails& d) { int index = 0; juce::Colour c; return st::Knob::parseModulationDrag (d.description, index, c) ? index : -1; }
};

/** Coarse tuning goes in whole semitones; Shift finds the places between them. */
class CoarseSlot : public PitchSlot
{
public:
    CoarseSlot (Services& s, int source) : PitchSlot (s, source, target::coarse, "Coarse") {}
    void mouseDrag (const juce::MouseEvent& e) override { if (gestureActive) setNormalisedDuringEdit (rounded (param.convertFrom0to1 (drag.move (e)), e)); }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        const float steps = st::feel::wheelSteps (e, w);
        if (gestureActive || juce::exactlyEqual (steps, 0.0f)) return;
        turn.begin (&param);
        const float by = e.mods.isShiftDown() ? steps : (float) turn.entries (&param, steps);
        if (juce::exactlyEqual (by, 0.0f)) return;
        const float now = param.convertFrom0to1 (param.getValue());
        if (std::abs (turned - now) > 0.0051f) turned = now;                    // moved by something else, or to a whole semitone
        turn.set (param, rounded (turned = juce::jlimit (-48.0f, 48.0f, turned + by), e));
    }
private:
    WheelTurn turn { *undo };
    float turned = 0.0f;                        // where the wheel has got to: small moves add up between hundredths
    float rounded (float semitones, const juce::MouseEvent& e) const { return param.convertTo0to1 (juce::jlimit (-48.0f, 48.0f, e.mods.isShiftDown() ? std::round (semitones * 100.0f) * 0.01f : std::round (semitones))); }
};

/** A small number with arrows (unison, grains). */
class CountSlot : public NumberSlot
{
public:
    CountSlot (Services& s, const juce::String& id) : NumberSlot (s, id, {}) { setLook (Look::stepper); }
};

/** The pencil in the corner of the display. */
class EditButton : public Chip
{
public:
    using Chip::Chip;
    void paint (juce::Graphics& g) override { style::glyph (g, Glyph::pencil, getLocalBounds().toFloat().getCentre(), isMouseOver() ? white() : quiet(), 9.9f, 1.4f); }
};

/** Which way a recording is read: "Fwd", or lit "Rev". */
class Direction : public Control
{
public:
    Direction (Services& s, int source) : Control (s.getProcessor().param (ids::source (source, "reverse")), s.getProcessor().undoManager)
    {
        setComponentID (ids::source (source, "reverse"));
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        setTooltip ("Reads the recording forwards or in reverse");
    }
    void paint (juce::Graphics& g) override
    {
        const bool reverse = normValue >= 0.5f, over = isMouseOver();
        slot (g, getLocalBounds().toFloat(), over, reverse ? ivory() : juce::Colour());
        text (g, reverse ? "Rev" : "Fwd", (float) getWidth() * 0.5f, (float) getHeight() * 0.5f + 3.4f, 9.0f, reverse || over ? white() : quiet(), Anchor::centre);
    }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu()) { showContextMenu ({}); return; }
        setNormalisedAsGesture (normValue >= 0.5f ? 0.0f : 1.0f);
    }
};

/** How much of the phase chance decides, as a small sign behind the caption of Phase: a press switches it, a drag sets it. */
class RandomSign : public Control
{
public:
    RandomSign (Services& s, int source) : Control (s.getProcessor().param (ids::source (source, "random")), s.getProcessor().undoManager), colour (style::source (source))
    {
        setComponentID (ids::source (source, "random"));
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        setTooltip ("Random phase: lit, every note starts at another place in the cycle; off, all start at Phase. Press to switch, drag up or down for something between.");
    }
    bool isShowingValue() const { return gestureActive || isMouseOver(); }
    juce::String getShownValue() const { return param.getCurrentValueAsText(); }
    void paint (juce::Graphics& g) override
    {
        // a die; Glyph::dice has too much in it for this size
        const auto c = getLocalBounds().toFloat().getCentre();
        const bool lit = normValue > 0.0f;
        g.setColour (lit ? colour.withAlpha (isShowingValue() ? 1.0f : 0.75f) : isShowingValue() ? quiet() : dim().withAlpha (0.75f));
        g.drawRoundedRectangle (juce::Rectangle<float> (7.5f, 7.5f).withCentre (c), 2.2f, 1.0f);
        for (float d : { -1.5f, 1.5f }) g.fillEllipse (juce::Rectangle<float> (1.7f, 1.7f).withCentre (c.translated (d, -d)));
    }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        pressed = false;
        if (e.mods.isPopupMenu())
        {
            showContextMenu ([this] (juce::PopupMenu& m)
            {
                for (int v : { 0, 25, 50, 75, 100 })
                    m.addItem (juce::String (v) + "%", true, v == juce::roundToInt (normValue * 100.0f), [safe = juce::Component::SafePointer<RandomSign> (this), v] { if (safe != nullptr) safe->setNormalisedAsGesture (0.01f * (float) v); });
                m.addSeparator();
            });
            return;
        }
        if (e.mods.isCommandDown() || e.mods.isAltDown()) { resetToDefault(); return; }
        pressed = true;
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! pressed || (! gestureActive && e.getDistanceFromDragStart() < 3)) return;
        if (! gestureActive) beginDrag (e.withNewPosition (e.mouseDownPosition));       // a press is no drag: the pointer stays
        moveDrag (e);
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (gestureActive) { repaint(); endDrag (e); }
        else if (pressed && getLocalBounds().contains (e.getPosition())) setNormalisedAsGesture (normValue > 0.0f ? 0.0f : 1.0f);
        pressed = false;
    }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override { turnWheel (param, e, w); }
private:
    const juce::Colour colour;
    bool pressed = false;
};

class WarpDrop : public Drop
{
public:
    WarpDrop (Services& s, int src, const juce::String& paramId) : Drop (s, paramId, 10.0f), proc (s.getProcessor()), source (src)
    {
        buildMenu = [this] (juce::PopupMenu& m, const std::function<void (juce::PopupMenu&, int)>& add)
        {
            addWarps (m, type(), source, add);
        };
        textFor = [this] { return shown(); };
    }
    bool isOffered (int i) const { return isWarpOffered (i, type(), source); }
    juce::String shown() const
    {
        const auto name = warpNames()[getIndex()];
        return style::width (name, 10.0f) <= 58.0f ? name : name.replace ("with ", "").replace ("from ", "");
    }
    /** One that does nothing to this type of source is written faintly. */
    void refresh() { if (const bool now = warpSuits ((Warp) getIndex(), type()); now != suits) { suits = now; setColour (now ? ink() : dim().withAlpha (0.6f)); } }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        const float steps = st::feel::wheelSteps (e, w);
        if (juce::exactlyEqual (steps, 0.0f)) return;
        turn.begin (&param);
        int left = turn.entries (&param, steps), to = getIndex();
        const int by = left > 0 ? -1 : 1;
        for (int i = to + by; left != 0 && i >= 0 && i < (int) Warp::count; i += by) if (isOffered (i)) { to = i; left += by; }
        if (to != getIndex()) turn.set (param, param.convertTo0to1 ((float) to));
    }
private:
    StSynthProcessor& proc;
    const int source;
    WheelTurn turn { *undo };
    bool suits = true;
    SourceType type() const { return (SourceType) proc.getChoice (ids::source (source, "type")); }
};

/** Amount and kind of one warp; the value stands in place of the name while the dial is used. */
class WarpBox : public juce::Component
{
public:
    WarpBox (Services& s, int source, int i)
        : number (i), kind (s, source, ids::source (source, i == 0 ? "w1t" : "w2t")), amount (s, ids::source (source, i == 0 ? "w1" : "w2"), {}, style::source (source))
    {
        setInterceptsMouseClicks (false, true);
        kind.setComponentID (ids::source (source, i == 0 ? "w1t" : "w2t"));
        amount.setComponentID (ids::source (source, i == 0 ? "w1" : "w2"));
        addAndMakeVisible (kind);
        addAndMakeVisible (amount);
        amount.setFace (28.0f);
        amount.centreAt (21.0f, 23.0f, 40);
        kind.setBounds (41, 21, 84, 18);
    }
    void tick()
    {
        kind.refresh();
        const auto now = amount.isShowingValue() ? amount.getShownValue() : "Warp " + juce::String (number + 1);
        if (now != caption) { caption = now; repaint (41, 0, 86, 20); }
    }
    void paint (juce::Graphics& g) override
    {
        still.draw (g, *this, getLocalBounds(), { caption, amount.isShowingValue() }, [this] (juce::Graphics& p)
        {
            p.setColour (juce::Colour (0xff131216).withAlpha (0.7f));
            p.fillRoundedRectangle (getLocalBounds().toFloat(), 7.0f);
            text (p, caption, 43.0f, 15.0f, 9.5f, amount.isShowingValue() ? white() : quiet());
        });
    }
private:
    const int number;
    WarpDrop kind;
    Dial amount;
    juce::String caption;
    RestingPicture<std::pair<juce::String, bool>> still;
};

/** How loud the source is, left and right. */
class SourceMeter : public juce::Component
{
public:
    SourceMeter (Services& s, int src) : proc (s.getProcessor()), source (src) { setInterceptsMouseClicks (false, false); }
    void tick (double dt)
    {
        const auto& f = proc.engine.feedback;
        const float now[] = { place (f.sourceLevel[(size_t) source].load (std::memory_order_relaxed)), place (f.sourceLevelRight[(size_t) source].load (std::memory_order_relaxed)) };
        for (size_t i = 0; i < 2; ++i)
        {
            const float to = now[i], rate = to > level[i] ? 60.0f : 7.0f;
            level[i] += (to - level[i]) * (1.0f - std::exp (-rate * (float) dt));
            if (level[i] < 0.002f && to <= 0.0f) level[i] = 0.0f;
            const float y = std::round (level[i] * (float) getHeight() * 2.0f) * 0.5f;      // half pixels are as fine as it shows
            if (! juce::exactlyEqual (y, shown[i])) { shown[i] = y; repaint (8 * (int) i, 0, 5, getHeight()); }
        }
    }
    void paint (juce::Graphics& g) override
    {
        const float h = (float) getHeight();
        for (size_t i = 0; i < 2; ++i) levelBar (g, { 8.0f * (float) i, 0.0f, 5.0f, h }, shown[i] / h, style::source (source).withAlpha (0.8f));
    }
private:
    StSynthProcessor& proc;
    const int source;
    std::array<float, 2> level {}, shown {};
    static float place (float gain) { return juce::jlimit (0.0f, 1.0f, 1.0f + juce::Decibels::gainToDecibels (gain, -100.0f) / 48.0f); }
};

//==============================================================================
class SourcePanel : public View
{
public:
    SourcePanel (Services& s, int i)
        : services (s), proc (s.getProcessor()), source (i), colour (style::source (i)), on (s, id ("on"), colour), type (s, id ("type")), content (s, i), route (s, id ("route"), 10.0f),
          octave (s, id ("oct"), "Octave"), semi (s, id ("semi"), "Semi"), fine (s, i, target::fine, "Fine"), coarse (s, i),
          display (s, i, SourceDisplay::Kind::large), direction (s, i),
          deep ("3D", [this] { services.setShown (id ("flat"), isFlat() ? 0 : 1); }), edit ({}, [this] { services.showContentEditor (source); }),
          unison (s, id ("unison")), grains (s, id ("grains")), random (s, i), loop (s, id ("loop")), warp1 (s, i, 0), warp2 (s, i, 1), meter (s, i)
    {
        auto add = [this] (juce::Component& c, const char* name, juce::Rectangle<int> r) { addAndMakeVisible (c); if (c.getComponentID().isEmpty()) c.setComponentID (id (name)); c.setBounds (r); };
        add (on, "on", { 6, 5, 18, 18 });
        add (type, "type", { 44, 4, 102, 20 });
        type.drawGlyph = [this] (juce::Graphics& g, juce::Point<float> at) { glyph (g, glyphOf ((SourceType) type.getIndex()), at, colour); };
        add (content, "content", { 152, 4, 136, 20 });
        content.setTooltip ("What the source plays. Press the name for the list; sound files can be dropped here.");
        add (route, "route", { 294, 4, 72, 20 });
        route.setTooltip ("Where the source goes");

        int x = 8;
        for (auto [slot, name] : { std::pair<NumberSlot*, const char*> { &octave, "oct" }, { &semi, "semi" }, { &fine, "fine" }, { &coarse, "coarse" } }) { add (*slot, name, { x, 34, 87, 18 }); x += 90; }
        for (auto* n : { &octave, &semi }) n->textFor = [] (float v) { return withSign (v, 0); };
        fine.textFor = [] (float v) { return withSign (v, 0); };
        coarse.textFor = [] (float v) { return withSign (v, 2); };
        fine.setTooltip ("Fine tuning in cents");
        coarse.setTooltip ("Tuning in semitones that modulation can move. Shift finds the places between them.");

        add (display, "display", { 8, 57, 358, 112 });
        add (direction, "reverse", { 15, 63, 26, 15 });
        add (deep, "3d", { 15, 63, 26, 15 });
        deep.setEm (9.0f);
        deep.isLit = [this] { return ! isFlat(); };
        deep.setTooltip ("All frames in depth, or the one that is read alone");
        deep.setTitle ("Source " + letter (i) + " in depth");
        add (edit, "edit", { 345, 60, 15, 15 });
        edit.setTooltip ("Edit what the source plays");
        edit.setTitle ("Edit source " + letter (i));

        dial ("pos", positionName (SourceType::wavetable, false), 30.0f, 191.0f);
        dial ("detune", "Detune", 134.0f, 191.0f);
        dial ("size", "Size", 134.0f, 191.0f);
        dial ("blend", "Blend", 186.0f, 191.0f);
        dial ("spray", "Spray", 186.0f, 191.0f);
        dial ("phase", "Phase", 238.0f, 191.0f);
        dial ("pan", "Pan", 305.0f, 191.0f);
        dial ("level", "Level", 305.0f, 246.0f).valueText = [this] { return minus (proc.param (id ("level")).getCurrentValueAsText()); };
        add (random, "random", { 258, 209, 14, 13 });                               // behind the dot of what moves Phase
        for (auto* n : { &unison, &grains }) { add (*n, n == &unison ? "unison" : "grains", { 63, 180, 38, 22 }); }
        unison.setTooltip ("How many voices play each note");
        grains.setTooltip ("How many grains sound at once");
        add (loop, "loop", { 213, 180, 50, 22 });
        loop.textFor = [this] { static const char* const names[] = { "Off", "On", "Ping" }; return juce::String (names[juce::jlimit (0, 2, loop.getIndex())]); };
        loop.setTooltip ("Whether the marked part repeats while the note is held");
        add (warp1, "warp1", { 8, 225, 129, 46 });
        add (warp2, "warp2", { 141, 225, 129, 46 });
        add (meter, "meter", { 340, 176, 13, 85 });
        arrange();
    }
    void tick (double dt) override
    {
        if (type.getIndex() != (int) shown || on.isOn() != wasOn) { arrange(); stillChanged(); }
        display.tick (dt);
        content.tick();
        dials["phase"]->setCaption (random.isVisible() && random.isShowingValue() ? random.getShownValue() : juce::String ("Phase"));
        deep.refresh();
        fine.tick();
        coarse.tick();
        warp1.tick();
        warp2.tick();
        meter.tick (dt);
    }
    void paintStill (juce::Graphics& g) override
    {
        text (g, letter (source), 28.0f, 18.5f, 13.0f, colour.withAlpha (wasOn ? 1.0f : 0.5f), Anchor::left, Weight::bold);
        st::paint::fadedLine (g, { 276.0f, 176.0f }, { 276.0f, 278.0f }, juce::Colours::white.withAlpha (0.16f), 1.0f, 0.18f);
        text (g, shown == SourceType::granular ? "Grains" : "Unison", 82.0f, 219.0f, 10.0f, ink(), Anchor::centre);
        if (shown == SourceType::sample) text (g, "Loop", 238.0f, 219.0f, 10.0f, ink(), Anchor::centre);
    }
private:
    Services& services;
    StSynthProcessor& proc;
    const int source;
    const juce::Colour colour;
    SourceType shown = SourceType::wavetable;
    bool wasOn = true;
    Switch on;
    Drop type;
    ContentStepper content;
    Drop route;
    NumberSlot octave, semi;
    PitchSlot fine;
    CoarseSlot coarse;
    SourceDisplay display;
    Direction direction;
    Chip deep;
    EditButton edit;
    CountSlot unison, grains;
    RandomSign random;
    Drop loop;
    WarpBox warp1, warp2;
    SourceMeter meter;
    std::map<juce::String, std::unique_ptr<Dial>> dials;

    juce::String id (const char* suffix) const { return ids::source (source, suffix); }
    bool isFlat() const { return services.getShown (id ("flat"), 0) != 0; }
    Dial& dial (const char* suffix, const juce::String& caption, float x, float y)
    {
        auto& d = *(dials[suffix] = std::make_unique<Dial> (services, id (suffix), caption, colour));
        d.setComponentID (id (suffix));
        addAndMakeVisible (d);
        d.centreAt (x, y, 50);
        return d;
    }
    /** Shows the controls of the type there is now. */
    void arrange()
    {
        shown = (SourceType) type.getIndex();
        wasOn = on.isOn();
        const bool granular = shown == SourceType::granular, sample = shown == SourceType::sample, recorded = granular || sample;
        dials["pos"]->setCaption (positionName (shown, false));
        dials["detune"]->centreAt (granular ? 238.0f : 134.0f, 191.0f, 50);
        for (auto* c : { (juce::Component*) &unison, (juce::Component*) dials["blend"].get() }) c->setVisible (! granular);
        for (auto* c : { (juce::Component*) &grains, (juce::Component*) dials["size"].get(), (juce::Component*) dials["spray"].get() }) c->setVisible (granular);
        for (auto* c : { (juce::Component*) dials["phase"].get(), (juce::Component*) &random }) c->setVisible (! recorded);
        loop.setVisible (sample);
        direction.setVisible (recorded);
        deep.setVisible (! recorded);
    }
};

//==============================================================================
/** All of D, over the window: Home has only room for its small panel. */
class LargePanelPopover : public st::Popover, public Ticking
{
public:
    static constexpr int width = 394, height = 330;
    LargePanelPopover (Services& s, int source) : Popover ("Source " + letter (source)), panel (makeSourcePanel (s, source))
    {
        setTint (style::source (source));
        addAndMakeVisible (*panel);
        setSize (width + 2 * margin, height + 2 * margin);
    }
    void tick (double dt) override { panel->tick (dt); }
private:
    std::unique_ptr<View> panel;
    void layoutContent (juce::Rectangle<int>) override { panel->setBounds (getPanelBounds().getX() + 10, getPanelBounds().getY() + 38, 374, 286); }
};

/** Type of the source in the title strip: text and arrow, no slot. */
class TypeName : public Drop
{
public:
    using Drop::Drop;
    void paint (juce::Graphics& g) override
    {
        const auto c = isMouseOver() ? ivory() : white();
        text (g, param.getCurrentValueAsText(), 0.0f, (float) getHeight() * 0.5f + 4.0f, 11.0f, c, Anchor::left, Weight::semibold, (float) getWidth() - 12.0f);
        menuArrow (g, { (float) getWidth() - 5.0f, (float) getHeight() * 0.5f }, isMouseOver() ? white() : quiet());
    }
};

/** The letter of the source, which opens its large panel. */
class LetterButton : public juce::Component, public juce::SettableTooltipClient
{
public:
    LetterButton (int i, std::function<void()> f) : source (i), press (std::move (f))
    {
        keepPicture (*this);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        setTooltip ("Opens all controls of source " + letter (i));
        setTitle ("Source " + letter (i));
    }
    void paint (juce::Graphics& g) override
    {
        const bool over = isMouseOver();
        const float h = (float) getHeight();
        if (over) { g.setColour (style::source (source).withAlpha (0.2f)); g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f, 1.5f), 4.0f); }
        text (g, letter (source), (float) getWidth() * 0.5f, h * 0.5f + 4.0f, 11.5f, over ? white() : style::source (source).withAlpha (lit ? 1.0f : 0.5f), Anchor::centre, Weight::bold);
    }
    void setLit (bool b) { if (b != lit) { lit = b; repaint(); } }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseUp (const juce::MouseEvent& e) override { if (getLocalBounds().contains (e.getPosition())) press(); }
private:
    const int source;
    std::function<void()> press;
    bool lit = true;
};

/** Name of the content over the strip; a press opens the list. Takes files as well, since it covers a part of the display. */
class ContentName : public juce::Component, public juce::SettableTooltipClient, public juce::FileDragAndDropTarget, private juce::ChangeListener
{
public:
    ContentName (Services& s, int i) : services (s), proc (s.getProcessor()), source (i)
    {
        keepPicture (*this);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        setTooltip ("What the source plays. Press for the list.");
        setTitle ("Source " + letter (i) + " sound");
        proc.library.addChangeListener (this);
        proc.patch.addChangeListener (this);
        refresh();
    }
    ~ContentName() override { proc.library.removeChangeListener (this); proc.patch.removeChangeListener (this); }
    void refresh()
    {
        const auto t = type();
        const auto now = proc.library.describe (source, t);
        const bool missing = proc.library.getProblem (source, t).isNotEmpty();
        if (now == name && missing == wasMissing) return;
        name = now;
        wasMissing = missing;
        repaint();
    }
    void paint (juce::Graphics& g) override
    {
        text (g, name, 6.0f, 12.0f, 9.5f, wasMissing ? st::Theme::get().danger : isMouseOver() || fileOver ? white() : ink(), Anchor::left, Weight::semibold, (float) getWidth() - 12.0f);
    }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseUp (const juce::MouseEvent& e) override { if (getLocalBounds().contains (e.getPosition())) services.showContentMenu (source, type(), *this); }
    bool isInterestedInFileDrag (const juce::StringArray& f) override { return f.size() > 0 && Library::isAudioFile (juce::File (f[0])); }
    void fileDragEnter (const juce::StringArray&, int, int) override { fileOver = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { fileOver = false; repaint(); }
    void filesDropped (const juce::StringArray& f, int, int) override { fileOver = false; repaint(); proc.library.choose (source, type(), f[0]); }
private:
    Services& services;
    StSynthProcessor& proc;
    const int source;
    juce::String name;
    bool wasMissing = false, fileOver = false;
    SourceType type() const { return (SourceType) proc.getChoice (ids::source (source, "type")); }
    void changeListenerCallback (juce::ChangeBroadcaster*) override { refresh(); }
};

/** Steps through the routes; as wide as its name needs, from the right. */
class RouteStep : public Control
{
public:
    RouteStep (Services& s, const juce::String& id, juce::Point<int> topRight) : Control (s.getProcessor().param (id), s.getProcessor().undoManager), corner (topRight)
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        setTooltip ("Where the source goes. A press takes the next, a right-click shows all.");
        valueChanged();
    }
    void paint (juce::Graphics& g) override
    {
        slot (g, getLocalBounds().toFloat(), isMouseOver());
        text (g, name(), (float) getWidth() * 0.5f, (float) getHeight() * 0.5f + 3.5f, 9.5f, isMouseOver() ? white() : quiet(), Anchor::centre);
    }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
        {
            showContextMenu ([this] (juce::PopupMenu& m)
            {
                const auto names = routeNames();
                for (int i = 0; i < names.size(); ++i)
                    m.addItem (names[i], true, i == index(), [safe = juce::Component::SafePointer<RouteStep> (this), i] { if (safe != nullptr) safe->setNormalisedAsGesture (safe->param.convertTo0to1 ((float) i)); });
                m.addSeparator();
            });
            return;
        }
        if (e.mods.isCommandDown() || e.mods.isAltDown()) { resetToDefault(); return; }
        setNormalisedAsGesture (param.convertTo0to1 ((float) ((index() + 1) % 4)));
    }
private:
    const juce::Point<int> corner;
    int index() const { return juce::roundToInt (param.convertFrom0to1 (normValue)); }
    juce::String name() const { static const char* const names[] = { "F1", "F2", "F1 + F2", "Direct" }; return names[juce::jlimit (0, 3, index())]; }
    void valueChanged() override
    {
        const int w = juce::jmax (28, juce::roundToInt (style::width (name(), 9.5f)) + 12);
        setBounds (corner.x - w, corner.y, w, 15);
        repaint();
    }
};

/** Amount of warp 1. With no warp chosen it is a tone control: turned up, it takes the high cut. */
class ToneDial : public Dial
{
public:
    ToneDial (Services& s, int source, juce::Colour c) : Dial (s, ids::source (source, "w1"), "Tone", c), kind (s.getProcessor().param (ids::source (source, "w1t"))) {}
    void mouseDown (const juce::MouseEvent& e) override { byHand = true; Dial::mouseDown (e); }
    void mouseUp (const juce::MouseEvent& e) override { Dial::mouseUp (e); byHand = false; }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override { byHand = true; Dial::mouseWheelMove (e, w); byHand = false; }
private:
    juce::RangedAudioParameter& kind;
    bool byHand = false;
    void valueChanged() override
    {
        // while the gesture runs, so that both are one undo step; a typed value has no gesture of its own to join
        if (normValue > 0.0f && (byHand || valueEntry.isOpen()) && (Warp) juce::roundToInt (kind.convertFrom0to1 (kind.getValue())) == Warp::off)
        {
            kind.beginChangeGesture();
            kind.setValueNotifyingHost (kind.convertTo0to1 ((float) (int) Warp::highCut));
            kind.endChangeGesture();
        }
        Dial::valueChanged();
    }
};

class SmallSourcePanel : public View
{
public:
    SmallSourcePanel (Services& s, int i)
        : services (s), proc (s.getProcessor()), source (i), on (s, id ("on"), style::source (i)), open (i, [this] { showAll(); }), type (s, id ("type"), 11.0f),
          display (s, i, SourceDisplay::Kind::strip), name (s, i), position (s, id ("pos"), "Start", style::source (i)), tone (s, i, style::source (i)), level (s, id ("level"), "Level", style::source (i)),
          octave (s, id ("oct"), "Oct"), route (s, id ("route"), { 112, 140 })
    {
        auto add = [this] (juce::Component& c, const char* suffix) { addAndMakeVisible (c); c.setComponentID (id (suffix)); };
        add (on, "on");        on.setBounds (6, 5, 18, 18);
        add (open, "open");    open.setBounds (24, 5, 15, 18);
        add (type, "type");    type.setBounds (41, 4, 73, 20);
        type.buildMenu = [this] (juce::PopupMenu& m, const std::function<void (juce::PopupMenu&, int)>& addItem)
        {
            for (int t = 0; t < 4; ++t) addItem (m, t);
            m.addSeparator();
            m.addItem ("All controls...", [safe = juce::Component::SafePointer<SmallSourcePanel> (this)] { if (safe != nullptr) safe->showAll(); });
        };
        add (display, "display"); display.setBounds (6, 33, 108, 52);
        add (name, "content");    name.setBounds (6, 33, 108, 15);
        float x = 26.0f;
        for (auto [d, suffix] : { std::pair<Dial*, const char*> { &position, "pos" }, { &tone, "w1" }, { &level, "level" } }) { add (*d, suffix); d->centreAt (x, 109.0f, 42); x += 34.0f; }
        level.valueText = [this] { return minus (proc.param (id ("level")).getCurrentValueAsText().upToFirstOccurrenceOf (" ", false, false)); };       // the neighbour is close
        add (octave, "oct");   octave.setBounds (10, 140, 46, 15);
        octave.setLook (NumberSlot::Look::bare);
        octave.textFor = [] (float v) { return withSign (v, 0); };
        add (route, "route");
        tick (0.0);
    }
    void tick (double dt) override
    {
        const auto t = (SourceType) type.getIndex();
        const auto w = (Warp) proc.getChoice (id ("w1t"));
        position.setCaption (positionName (t, true));
        tone.setCaption (shortName (w));
        if (const auto tip = w == Warp::off ? juce::String ("Turned up it takes off the highs. The other warps are in the large panel.") : "Warp 1: " + warpNames()[(int) w]; tip != tone.getTooltip()) tone.setTooltip (tip);
        open.setLit (on.isOn());
        if (t != shown) { shown = t; name.refresh(); }
        display.tick (dt);
    }
private:
    Services& services;
    StSynthProcessor& proc;
    const int source;
    SourceType shown = SourceType::sample;
    Switch on;
    LetterButton open;
    TypeName type;
    SourceDisplay display;
    ContentName name;
    Dial position;
    ToneDial tone;
    Dial level;
    NumberSlot octave;
    RouteStep route;

    juce::String id (const char* suffix) const { return ids::source (source, suffix); }
    void showAll() { services.openPopover (id ("panel"), std::make_unique<LargePanelPopover> (services, source), { 138, 90, LargePanelPopover::width, LargePanelPopover::height }); }
};

}

std::unique_ptr<View> makeSourcePanel (Services& s, int source) { return std::make_unique<SourcePanel> (s, source); }
std::unique_ptr<View> makeSmallSourcePanel (Services& s, int source) { return std::make_unique<SmallSourcePanel> (s, source); }

} // namespace stsynth
