#include "Controls.h"
#include "ModBinder.h"

namespace stsynth
{

using namespace style;

namespace
{
    juce::RangedAudioParameter& find (Services& s, const juce::String& id) { return s.getProcessor().param (id); }
    juce::UndoManager& undoOf (Services& s) { return s.getProcessor().undoManager; }
}

//==============================================================================
void View::paint (juce::Graphics& g)
{
    {
        const juce::Graphics::ScopedSaveState state (g);
        if (const auto covered = getCovered(); ! covered.isEmpty()) g.excludeClipRegion (covered.reduced (1));     // (its border may lie within a pixel)
        still.draw (g, *this, getLocalBounds(), version, [this] (juce::Graphics& p) { paintStill (p); });
    }
    paintLive (g);
}

namespace
{
/** See keepPicture(). */
class KeptPicture : public juce::CachedComponentImage
{
public:
    explicit KeptPicture (juce::Component& c) : owner (c) {}
    void paint (juce::Graphics& g) override
    {
        if (owner.getAlpha() < 1.0f) owner.paintEntireComponent (g, false);
        else still.draw (g, owner, owner.getLocalBounds(), version, [this] (juce::Graphics& p) { owner.paintEntireComponent (p, true); });
    }
    bool invalidateAll() override { ++version; return true; }
    bool invalidate (const juce::Rectangle<int>&) override { return invalidateAll(); }
    void releaseResources() override { still.clear(); }
private:
    juce::Component& owner;
    RestingPicture<int> still;
    int version = 0;
};

/** See keepFrame(). */
class KeptFrame : public juce::CachedComponentImage
{
public:
    explicit KeptFrame (st::Popover& p) : popover (p) {}
    void paint (juce::Graphics& g) override
    {
        still.draw (g, popover, popover.getLocalBounds(), version, [this] (juce::Graphics& p) { popover.paint (p); });
        for (auto* c : popover.getChildren())
        {
            const juce::Graphics::ScopedSaveState state (g);
            if (! c->isVisible() || ! g.reduceClipRegion (c->getBounds())) continue;
            g.setOrigin (c->getPosition());
            if (auto* own = c->getCachedComponentImage()) own->paint (g);
            else c->paintEntireComponent (g, false);
        }
    }
    bool invalidateAll() override { ++version; return true; }
    bool invalidate (const juce::Rectangle<int>&) override { return true; }             // one of the controls
    void releaseResources() override { still.clear(); }
private:
    st::Popover& popover;
    RestingPicture<int> still;
    int version = 0;
};
bool kept = true;
}
void keepPicture (juce::Component& c) { c.setCachedComponentImage (new KeptPicture (c)); }
void keepFrame (st::Popover& p) { p.setCachedComponentImage (new KeptFrame (p)); }
bool arePicturesKept() { return kept; }
void setPicturesKept (bool b) { kept = b; }

//==============================================================================
namespace
{
/** A knob whose wheel was turned a moment ago would go on with its undo step, whatever has been done since. */
struct ShellTurn : st::ParameterControl { static void end() { wheelTurn = nullptr; } };
}
UndoStep::UndoStep (StSynthProcessor& p, const juce::String& name) : proc (p)
{
    st::ValueEntry::closeAny();
    ShellTurn::end();
    proc.patch.beginStep (name);
}
UndoStep::~UndoStep() { st::StateUndoManager::takeValuesOf (&proc.undoManager); }
void UndoStep::set (juce::RangedAudioParameter& p, float n)
{
    if (juce::approximatelyEqual (p.getValue(), n)) return;
    p.beginChangeGesture();
    p.setValueNotifyingHost (n);
    p.endChangeGesture();
}
void setAsStep (StSynthProcessor& proc, const juce::String& id, float plain)
{
    auto& p = proc.param (id);
    const float n = p.convertTo0to1 (plain);
    UndoStep (proc, p.getName (48) + "  " + p.getText (n, 32)).set (p, n);
}

//==============================================================================
float WheelTurn::amount (const juce::MouseWheelDetails& w) { return (std::abs (w.deltaY) > std::abs (w.deltaX) ? w.deltaY : -w.deltaX) * (w.isReversed ? -1.0f : 1.0f); }
int WheelTurn::steps (const juce::MouseWheelDetails& w)
{
    const float by = amount (w);
    if (juce::approximatelyEqual (by, 0.0f) || w.isInertial) return 0;          // what is counted does not run on after the hand
    bool parts = w.isSmooth;
   #if JUCE_WINDOWS
    parts = parts || std::abs (by) < 0.23f;                                     // a touchpad sends parts of a notch (0.234) and does not say so
   #endif
    if (! parts) return by > 0.0f ? 1 : -1;
    const float each = w.isSmooth ? 0.04f : 0.234f;
    const double now = juce::Time::getMillisecondCounterHiRes();
    if (now - std::exchange (lastStep, now) > 600.0 || by * rest < 0.0f) rest = 0.0f;
    const int whole = (int) ((rest += by) / each);
    rest -= each * (float) whole;
    return whole;
}
void WheelTurn::begin()
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    if (std::exchange (current, this) == this && now - std::exchange (last, now) < 600.0 && undo.getCurrentTransactionName() == step) return;
    last = now;
    st::ValueEntry::closeAny();
    ShellTurn::end();
    st::StateUndoManager::takeValuesOf (&undo);
    undo.beginNewTransaction();
    step = undo.getCurrentTransactionName();
    moved = nullptr;
}
void WheelTurn::name (const juce::String& n)
{
    st::StateUndoManager::takeValuesOf (&undo);
    if (undo.getNumActionsInCurrentTransaction() > 0) undo.setCurrentTransactionName (n);
    step = undo.getCurrentTransactionName();
}
void WheelTurn::set (juce::RangedAudioParameter& p, float n)
{
    begin();
    n = p.convertTo0to1 (p.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, n)));
    if (juce::approximatelyEqual (p.getValue(), n)) return;
    p.beginChangeGesture();
    p.setValueNotifyingHost (n);
    p.endChangeGesture();
    st::gesture::nameStep (p, &undo);
    step = undo.getCurrentTransactionName();
}
void WheelTurn::move (juce::RangedAudioParameter& p, float by)
{
    begin();
    if (moved != &p || ! juce::exactlyEqual (written, p.getValue())) place = p.getValue();
    moved = &p;
    place = juce::jlimit (0.0f, 1.0f, place + by);
    set (p, place);
    written = p.getValue();
}

//==============================================================================
std::unique_ptr<juce::AccessibilityHandler> accessibleValue (juce::Component& c, juce::RangedAudioParameter& p, juce::UndoManager* undo)
{
    struct Value : juce::AccessibilityValueInterface
    {
        Value (juce::RangedAudioParameter& q, juce::UndoManager* u) : param (q), history (u) {}
        bool isReadOnly() const override { return false; }
        double getCurrentValue() const override { return param.convertFrom0to1 (param.getValue()); }
        juce::String getCurrentValueAsString() const override { return param.getCurrentValueAsText(); }
        void setValue (double v) override
        {
            st::StateUndoManager::takeValuesOf (history);
            if (history != nullptr) history->beginNewTransaction();
            param.beginChangeGesture();
            param.setValueNotifyingHost (param.convertTo0to1 ((float) v));
            param.endChangeGesture();
            st::gesture::nameStep (param, history);
        }
        void setValueAsString (const juce::String& t) override { if (const auto v = st::params::readValue (param, t)) setValue (param.convertFrom0to1 (*v)); }
        AccessibleValueRange getRange() const override
        {
            const auto& r = param.getNormalisableRange();
            return { { r.start, r.end }, r.interval > 0.0f ? r.interval : 0.01 * (r.end - r.start) };
        }
        juce::RangedAudioParameter& param;
        juce::UndoManager* history;
    };
    return std::make_unique<juce::AccessibilityHandler> (c, juce::AccessibilityRole::slider, juce::AccessibilityActions(), juce::AccessibilityHandler::Interfaces (std::make_unique<Value> (p, undo)));
}

//==============================================================================
Dial::Dial (Services& s, const juce::String& id, const juce::String& c, juce::Colour col)
    : Knob (find (s, id), &undoOf (s), c), services (s), caption (c), colour (col), captionColour (ink()), modTarget (target::indexOf (id)), turn (undoOf (s))
{
    setTitle (param.getName (64));
    setSize (Size::mini);               // no caption of the shell's
    bipolar = param.getNormalisableRange().start < 0.0f && param.getNormalisableRange().end > 0.0f;
}
void Dial::setFace (float d)       { face = d; }
void Dial::setShowsValue (bool b)  { showsValue = b; }
void Dial::setCentreValue (bool b) { centreValue = b; }
void Dial::setCaption (const juce::String& c) { if (c != caption) { caption = c; repaint(); } }
void Dial::centreAt (float x, float y, int width, float captionBelow)
{
    // the radius that gives the shell's knob a face of our size, so that its zones lie where we draw; above it, room for the arc's dot
    const float radius = face * 0.5f / 0.96f + 3.5f;
    const int middle = (int) std::ceil (face * 0.5f + 6.5f);
    captionBase = (float) middle + (captionBelow > 0.0f ? captionBelow : face * 0.5f + 13.0f);
    const int height = (int) std::ceil (captionBase) + (caption.isEmpty() ? 0 : showsValue ? 18 : 4);
    setDialSize (2.0f * radius);
    setCaptionOverlap ((float) (2 * middle - height));
    setBounds (juce::roundToInt (x) - width / 2, juce::roundToInt (y) - middle, width, height);
}
juce::String Dial::getShownValue() const { return valueText ? valueText() : tidy (param.getCurrentValueAsText()); }
void Dial::showModulation (std::function<st::ModulationDisplay()> f) { modulation = f; setModulationSource (std::move (f)); }
st::ModulationDisplay Dial::getModulation() const { return modulation ? modulation() : modTarget >= 0 ? services.getMods().getDisplay (modTarget, normValue) : st::ModulationDisplay(); }
bool Dial::isOnArc (juce::Point<float> p) const
{
    // the shell's own zone, see Knob::zoneAt()
    const float d = p.getDistanceFrom (getDialBounds().getCentre()), radius = getDialBounds().getWidth() * 0.5f;
    return onModulationDepthDrag != nullptr && d >= radius - juce::jmax (2.0f, radius * 0.07f) - 2.0f && d <= radius + 4.0f && getModulation().active;
}
bool Dial::hitTest (int x, int y) { return y >= 2 && Knob::hitTest (x, y); }                // (the room for the dot belongs to what is above)
void Dial::mouseMove (const juce::MouseEvent& e) { onArc = isOnArc (e.position); Knob::mouseMove (e); }
void Dial::mouseDown (const juce::MouseEvent& e) { onArc = dragsArc = isOnArc (e.position); Knob::mouseDown (e); }
void Dial::mouseUp (const juce::MouseEvent& e) { dragsArc = false; onArc = isOnArc (e.position); Knob::mouseUp (e); }
void Dial::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (gestureActive) return;
    const auto& range = param.getNormalisableRange();
    if (range.interval <= 0.0f || range.end - range.start > 40.0f * range.interval) { Knob::mouseWheelMove (e, w); return; }
    if (const int n = turn.steps (w); n != 0) turn.set (param, param.convertTo0to1 (juce::jlimit (range.start, range.end, param.convertFrom0to1 (normValue) + range.interval * (float) n)));
}
void Dial::itemDragEnter (const SourceDetails& d) { takes = true; Knob::itemDragEnter (d); }
void Dial::itemDragExit (const SourceDetails& d) { takes = false; Knob::itemDragExit (d); }
void Dial::itemDropped (const SourceDetails& d) { takes = false; Knob::itemDropped (d); }
bool Dial::Look::operator== (const Look& o) const
{
    return juce::exactlyEqual (value, o.value) && active == o.active && down == o.down && depth == o.depth && enabled == o.enabled && modulated == o.modulated && takes == o.takes
           && dragSource == o.dragSource && colour == o.colour && captionColour == o.captionColour && modColour == o.modColour && text == o.text && below == o.below;
}
namespace
{
float angleOf (float v) { return juce::degreesToRadians (280.0f * juce::jlimit (0.0f, 1.0f, v) - 140.0f); }
void arc (juce::Graphics& g, juce::Point<float> c, float radius, float a, float b, float lineWidth, juce::Colour colour)
{
    juce::Path p;
    p.addCentredArc (c.x, c.y, radius, radius, 0.0f, juce::jmin (a, b), juce::jmax (a, b), true);
    g.setColour (colour);
    g.strokePath (p, juce::PathStrokeType (lineWidth, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}
}
void Dial::paint (juce::Graphics& g)
{
    const auto mod = getModulation();
    const bool active = isShowingValue(), depth = active && (onArc || dragsArc);
    Look look { normValue, active, isMouseButtonDown(), depth, isEnabled(), mod.active, takes, onModulationDropped != nullptr ? services.getMods().getDragSource() : -1, colour, captionColour, mod.colour, {}, {} };
    if (depth) look.text = minus (juce::String (juce::roundToInt ((mod.hi - mod.lo) * 100.0f))) + "%";
    else if (caption.isNotEmpty()) look.text = active && ! showsValue && ! centreValue ? getShownValue() : caption;
    if (showsValue) look.below = getShownValue();
    still.draw (g, *this, getLocalBounds(), look, [&] (juce::Graphics& p) { paintStill (p, look); });

    if (! mod.active) return;
    const auto c = getDialBounds().getCentre();
    const float r = face * 0.5f + 4.0f;
    if (depth) arc (g, c, r, angleOf (0.0f), angleOf (1.0f), 1.8f, mod.colour.withMultipliedAlpha (0.2f));
    arc (g, c, r, angleOf (juce::jmin (mod.lo, mod.hi)), angleOf (juce::jmax (mod.lo, mod.hi)) + 0.001f, depth ? 2.8f : 1.8f, mod.colour);
    g.setColour (white());
    g.fillEllipse (juce::Rectangle<float> (4.8f, 4.8f).withCentre (c.getPointOnCircumference (r, angleOf (mod.current))));
}
void Dial::paintStill (juce::Graphics& g, const Look& look) const
{
    const auto c = getDialBounds().getCentre();
    const float r = face * 0.5f;
    const auto& theme = st::Theme::get();
    auto circle = [c] (float radius) { return juce::Rectangle<float> (2.0f * radius, 2.0f * radius).withCentre (c); };
    {
        // the shadow of the face, blurred by 3.5 px and 3 px below it
        const float outer = r + 9.0f, y = c.y + 3.0f;
        juce::ColourGradient shade (juce::Colours::black.withAlpha (0.45f), c.x, y, juce::Colours::black.withAlpha (0.0f), c.x + outer, y, true);
        for (auto [at, a] : { std::pair { -7.0f, 0.44f }, { -3.5f, 0.378f }, { 0.0f, 0.225f }, { 3.5f, 0.071f }, { 7.0f, 0.01f } }) shade.addColour ((double) ((r + at) / outer), juce::Colours::black.withAlpha (a));
        g.setGradientFill (shade);
        g.fillEllipse (circle (outer).translated (0.0f, 3.0f));
    }
    if (look.dragSource >= 0 && look.enabled)
    {
        g.setColour (style::modSource (look.dragSource).withAlpha (look.takes ? 0.4f : 0.14f));
        g.fillEllipse (circle (r + 5.0f));
    }
    const auto lift = juce::Colours::white.withAlpha (! look.enabled || ! look.active || look.depth ? 0.0f : look.down ? 0.07f : 0.045f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2e2c33).overlaidWith (lift), 0.0f, c.y - r, juce::Colour (0xff17161a).overlaidWith (lift), 0.0f, c.y + r, false));
    g.fillEllipse (circle (r - 1.0f));
    arc (g, c, r, angleOf (0.0f), angleOf (1.0f), 1.1f, theme.silkOutline.withAlpha (look.enabled ? 1.0f : 0.45f));
    const float least = juce::degreesToRadians (3.0f), from = bipolar ? 0.0f : angleOf (0.0f), to = angleOf (look.value);
    const bool resting = std::abs (to - from) < least;                  // a short dash, or a dot at the beginning
    arc (g, c, r - 3.0f, resting && bipolar ? -least : from, resting ? from + (bipolar ? least : 0.01f) : to, 2.4f, look.enabled ? look.colour : theme.textFaint);

    if (centreValue) text (g, juce::String (juce::roundToInt (look.value * 100.0f)), c.x, c.y + 3.9f, 10.5f, white(), Anchor::centre);
    if (caption.isEmpty()) return;
    const float room = (float) getWidth(), w = juce::jmin (style::width (look.text, 10.0f), room);
    text (g, look.text, c.x - (look.modulated ? 2.0f : 0.0f), captionBase, 10.0f, look.depth ? look.modColour : look.active ? white() : look.captionColour, Anchor::centre, Weight::semibold, room);
    if (look.modulated) { g.setColour (look.modColour); g.fillEllipse (juce::Rectangle<float> (4.8f, 4.8f).withCentre ({ c.x + w * 0.5f + 3.0f, captionBase - 4.0f })); }
    if (showsValue) text (g, look.below, c.x, captionBase + 14.0f, 10.0f, look.active ? white() : quiet(), Anchor::centre, Weight::semibold, room);
}

//==============================================================================
Drop::Drop (Services& s, const juce::String& id, float e) : Control (find (s, id), undoOf (s)), em (e), colour (ink()) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
int Drop::getIndex() const { return juce::roundToInt (param.convertFrom0to1 (normValue)); }
void Drop::choose (int i) { setNormalisedAsGesture (param.convertTo0to1 ((float) i)); }
void Drop::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    const bool over = isMouseOver();
    if (! bare) slot (g, r, over);
    float x = bare ? 0.0f : 8.0f;
    if (drawGlyph) { drawGlyph (g, { x + 4.0f, r.getCentreY() }); x += 14.0f; }
    const float arrowX = r.getRight() - (bare ? 4.0f : 10.0f);
    const auto t = textFor ? textFor() : minus (param.getCurrentValueAsText());
    if (bare)
    {
        text (g, t, arrowX - 9.0f, r.getCentreY() + em * 0.36f, em, over ? white() : colour, Anchor::right, Weight::semibold, arrowX - 9.0f - x);
        menuArrow (g, { arrowX, r.getCentreY() }, over ? white() : quiet());
        return;
    }
    text (g, t, x, r.getCentreY() + em * 0.36f, em, over ? white() : colour, Anchor::left, Weight::semibold, arrowX - 7.0f - x);
    menuArrow (g, { arrowX, r.getCentreY() }, over ? white() : quiet());
}
void Drop::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu()) { showContextMenu ({}); return; }
    juce::PopupMenu menu;
    const auto names = param.getAllValueStrings();
    const int now = getIndex();
    juce::Component::SafePointer<Drop> safe (this);
    const std::function<void (juce::PopupMenu&, int)> add = [&, safe] (juce::PopupMenu& m, int i)
    {
        if (juce::isPositiveAndBelow (i, names.size())) m.addItem (names[i], true, i == now, [safe, i] { if (safe != nullptr) safe->choose (i); });
    };
    if (buildMenu) buildMenu (menu, add);
    else for (int i = 0; i < names.size(); ++i) add (menu, i);
    st::showMenu (menu, this);
}
void Drop::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    if (const int n = turn.steps (w); n != 0) turn.set (param, param.convertTo0to1 ((float) juce::jlimit (0, param.getAllValueStrings().size() - 1, getIndex() - n)));       // up the list
}

//==============================================================================
NumberSlot::NumberSlot (Services& s, const juce::String& id, const juce::String& c) : Control (find (s, id), undoOf (s)), caption (c)
{
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
}
void NumberSlot::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    const bool over = isMouseOver (true) || gestureActive;
    const auto shown = textFor ? textFor (param.convertFrom0to1 (normValue)) : minus (param.getCurrentValueAsText());
    if (look == Look::stepper)
    {
        slot (g, r, over, {}, 6.0f);
        text (g, shown, r.getCentreX() - 4.0f, r.getCentreY() + 4.0f, 12.0f, white(), Anchor::centre);
        const float x = r.getRight() - 7.0f, y = r.getCentreY();
        juce::Path p;
        for (float way : { -1.0f, 1.0f }) { p.startNewSubPath (x - 3.0f, y + 2.0f * way); p.lineTo (x, y + 5.0f * way); p.lineTo (x + 3.0f, y + 2.0f * way); }
        g.setColour (over ? white() : quiet());
        g.strokePath (p, juce::PathStrokeType (1.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        return;
    }
    if (look == Look::bare) { captioned (g, caption, shown, 0.0f, r.getCentreY() + 3.8f, 10.5f, over ? ivory() : white()); return; }
    slot (g, r, over, {}, 5.0f);
    text (g, caption, 8.0f, r.getCentreY() + 3.8f, 10.0f, quiet(), Anchor::left, Weight::medium);
    text (g, shown, r.getRight() - 7.0f, r.getCentreY() + 3.8f, 10.5f, white(), Anchor::right);
}
float NumberSlot::stepped (int steps) const
{
    const auto& range = param.getNormalisableRange();
    const float interval = range.interval > 0.0f ? range.interval : (range.end - range.start) / 200.0f;
    return param.convertTo0to1 (juce::jlimit (range.start, range.end, param.convertFrom0to1 (normValue) + interval * (float) steps));
}
void NumberSlot::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu()) { showContextMenu ({}); return; }
    if (e.mods.isCommandDown() || e.mods.isAltDown()) { resetToDefault(); return; }
    if (look == Look::stepper && e.position.x > (float) getWidth() - 17.0f) { setNormalisedAsGesture (stepped (e.position.y < (float) getHeight() * 0.5f ? 1 : -1)); return; }
    dragFrom = normValue;
    dragged = 0.0f;
    beginEdit();
}
void NumberSlot::mouseDrag (const juce::MouseEvent& e)
{
    if (! gestureActive) return;
    const auto& range = param.getNormalisableRange();
    const float steps = range.interval > 0.0f ? (range.end - range.start) / range.interval : 200.0f;
    const float perPixel = juce::jmax (0.005f, 1.0f / (steps * 7.0f)) * (e.mods.isShiftDown() ? 0.2f : 1.0f);
    const float now = (float) -e.getDistanceFromDragStartY();
    dragFrom += (now - dragged) * perPixel;
    dragged = now;
    setNormalisedDuringEdit (juce::jlimit (0.0f, 1.0f, dragFrom));
}
void NumberSlot::mouseUp (const juce::MouseEvent&) { endEdit(); }
void NumberSlot::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (look == Look::stepper && e.position.x > (float) getWidth() - 17.0f) return;
    endEdit();
    openValueEntry (getLocalBounds());
}
void NumberSlot::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    if (gestureActive) return;
    if (const int n = turn.steps (w); n != 0) turn.set (param, stepped (n));
}

//==============================================================================
Switch::Switch (Services& s, const juce::String& id, juce::Colour c, Look l) : Control (find (s, id), undoOf (s)), colour (c), look (l) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
void Switch::paint (juce::Graphics& g)
{
    const auto c = getLocalBounds().toFloat().getCentre();
    if (look == Look::power) { power (g, c, colour, isOn(), isMouseOver()); return; }
    const juce::Rectangle<float> r (c.x - 10.0f, c.y - 5.5f, 20.0f, 11.0f);
    const bool on = isOn();
    g.setColour (on ? colour.withAlpha (0.45f) : juce::Colour (0xff121115));
    g.fillRoundedRectangle (r, 5.5f);
    g.setColour (on ? colour : st::Theme::get().silkTick.brighter (isMouseOver() ? 0.4f : 0.0f));
    g.drawRoundedRectangle (r.reduced (0.5f), 5.0f, 1.0f);
    g.setColour (on ? white() : juce::Colour (0xff77747f));
    g.fillEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre ({ r.getX() + (on ? 14.5f : 5.5f), c.y }));
}
void Switch::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu()) { showContextMenu ({}); return; }
    setNormalisedAsGesture (isOn() ? 0.0f : 1.0f);
}

//==============================================================================
namespace
{
    void paintChip (juce::Graphics& g, juce::Rectangle<float> r, bool lit, bool over, bool bare, juce::Colour colour, const juce::String& t, float em,
                    const std::optional<Glyph>& gl, const std::optional<st::icons::Icon>& ic, bool arrow)
    {
        if (! bare) slot (g, r, over, lit ? colour : juce::Colour());
        const auto c = lit || over ? white() : quiet();
        const auto centre = r.getCentre();
        if (gl)      glyph (g, *gl, centre, c, r.getHeight() > 22.0f ? 16.0f : 10.6f, r.getHeight() > 22.0f ? 1.3f : 1.5f);
        else if (ic) st::icons::draw (g, *ic, juce::Rectangle<float> (13.0f, 13.0f).withCentre (centre), c, 1.4f);
        else if (arrow)
        {
            text (g, t, 8.0f, centre.y + em * 0.36f, em, c, Anchor::left, Weight::semibold, r.getWidth() - 25.0f);
            menuArrow (g, { r.getRight() - 10.0f, centre.y }, c);
        }
        else text (g, t, centre.x, centre.y + em * 0.36f, em, c, Anchor::centre, Weight::semibold, r.getWidth() - 4.0f);
    }
}
ParamChip::ParamChip (Services& s, const juce::String& id, int i, const juce::String& t, juce::Colour c)
    : Control (find (s, id), undoOf (s)), index (i), text (t), colour (c) { if (i >= 0) setTitle (getTitle() + " " + t); setMouseCursor (juce::MouseCursor::PointingHandCursor); }
bool ParamChip::isOn() const noexcept { return index < 0 ? normValue >= 0.5f : juce::roundToInt (param.convertFrom0to1 (normValue)) == index; }
void ParamChip::paint (juce::Graphics& g) { paintChip (g, getLocalBounds().toFloat(), isOn(), isMouseOver(), false, colour, text, em, glyph, {}, false); }
void ParamChip::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu()) { showContextMenu ({}); return; }
    setNormalisedAsGesture (index < 0 ? (isOn() ? 0.0f : 1.0f) : param.convertTo0to1 ((float) index));
}

Chip::Chip (const juce::String& t, std::function<void()> f, juce::Colour c) : text (t), press (std::move (f)), colour (c.isTransparent() ? ivory() : c) { keepPicture (*this); setTitle (t); setMouseCursor (juce::MouseCursor::PointingHandCursor); }
void Chip::refresh() { if (const bool lit = isLit && isLit(); lit != wasLit) { wasLit = lit; repaint(); } }
void Chip::paint (juce::Graphics& g)
{
    wasLit = isLit && isLit();
    paintChip (g, getLocalBounds().toFloat(), wasLit, isEnabled() && isMouseOver(), bare, colour, text, em, glyph, icon, arrow);
}
void Chip::mouseUp (const juce::MouseEvent& e) { if (isEnabled() && press && getLocalBounds().contains (e.getPosition())) { const auto f = press; repaint(); f(); } }

//==============================================================================
ContentStepper::ContentStepper (Services& s, int i) : services (s), source (i)
{
    keepPicture (*this);
    setTitle ("Source " + letter (i) + " sound");
    services.getProcessor().library.addChangeListener (this);
    services.getProcessor().patch.addChangeListener (this);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}
void ContentStepper::tick() { if (const int t = (int) type(); t != shownType) { shownType = t; repaint(); } }
ContentStepper::~ContentStepper()
{
    services.getProcessor().library.removeChangeListener (this);
    services.getProcessor().patch.removeChangeListener (this);
}
SourceType ContentStepper::type() const { return (SourceType) services.getProcessor().getChoice (ids::source (source, "type")); }
void ContentStepper::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    slot (g, r, isMouseOver());
    const float mx = isMouseOver() ? (float) getMouseXYRelative().x : -1.0f;
    const bool left = mx >= 0.0f && mx < 18.0f, right = mx > r.getRight() - 18.0f, name = mx >= 0.0f && ! left && ! right;
    st::icons::draw (g, st::icons::Icon::chevronLeft, juce::Rectangle<float> (13.0f, 13.0f).withCentre ({ 10.0f, r.getCentreY() }), left ? white() : quiet(), 1.4f);
    st::icons::draw (g, st::icons::Icon::chevronRight, juce::Rectangle<float> (13.0f, 13.0f).withCentre ({ r.getRight() - 10.0f, r.getCentreY() }), right ? white() : quiet(), 1.4f);
    auto& lib = services.getProcessor().library;
    const bool missing = lib.getProblem (source, type()).isNotEmpty();
    text (g, lib.describe (source, type()), r.getCentreX(), r.getCentreY() + 4.0f, 11.0f, missing ? st::Theme::get().danger : name ? ivory() : white(), Anchor::centre, Weight::semibold, r.getWidth() - 38.0f);
}
void ContentStepper::mouseUp (const juce::MouseEvent& e)
{
    if (! getLocalBounds().contains (e.getPosition())) return;
    if (! e.mods.isPopupMenu() && e.x < 18) services.getProcessor().library.step (source, type(), -1);
    else if (! e.mods.isPopupMenu() && e.x > getWidth() - 18) services.getProcessor().library.step (source, type(), 1);
    else services.showContentMenu (source, type(), *this);
}
bool ContentStepper::isInterestedInFileDrag (const juce::StringArray& f) { return f.size() > 0 && Library::isAudioFile (juce::File (f[0])); }
void ContentStepper::filesDropped (const juce::StringArray& f, int, int) { if (isInterestedInFileDrag (f)) services.getProcessor().library.choose (source, type(), f[0]); }

//==============================================================================
Socket::Socket (Services& s, int src) : services (s), modSource (src)
{
    keepPicture (*this);
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    setTitle (modSourceName (src));
    setTooltip ("Drag onto a knob to let " + s.getProcessor().patch.getSourceName (src) + " move it");
}
void Socket::refresh() { if (const bool u = services.getMods().isUsed (modSource); u != used) { used = u; repaint(); } }
void Socket::paint (juce::Graphics& g) { socket (g, getLocalBounds().toFloat().getCentre(), style::modSource (modSource), used, isMouseOver()); }
void Socket::mouseDrag (const juce::MouseEvent& e)
{
    if (e.getDistanceFromDragStart() < 4) return;
    auto* container = juce::DragAndDropContainer::findParentDragContainerFor (this);
    if (container == nullptr || container->isDragAndDropActive()) return;
    juce::Image ghost (juce::Image::ARGB, 44, 44, true);
    {
        juce::Graphics p (ghost);
        p.addTransform (juce::AffineTransform::scale (2.0f));
        socket (p, { 11.0f, 11.0f }, style::modSource (modSource), true, true);
    }
    services.getMods().setDragSource (modSource);
    const juce::Point<int> middle (-11, -11);
    container->startDragging (st::Knob::makeModulationDragDescription (modSource, style::modSource (modSource)), this, juce::ScaledImage (ghost, 2.0), false, &middle, &e.source);
}
void Socket::mouseUp (const juce::MouseEvent& e) { if (e.getDistanceFromDragStart() < 4 && onClick) onClick(); }

} // namespace stsynth
