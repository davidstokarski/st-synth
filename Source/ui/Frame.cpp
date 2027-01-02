#include "Frame.h"
#include "ModBinder.h"

namespace stsynth
{

using namespace style;
using juce::Colour;

//==============================================================================
ViewTabs::ViewTabs (Services& s) : services (s) { keepPicture (*this); setTitle ("Home, Chord, Blend"); setMouseCursor (juce::MouseCursor::PointingHandCursor); }
void ViewTabs::paint (juce::Graphics& g)
{
    static constexpr const char* names[] = { "Home", "Chord", "Blend" };
    const int over = isMouseOver() ? getMouseXYRelative().x / step : -1;
    for (int i = 0; i < 3; ++i)
    {
        const juce::Rectangle<float> r ((float) (i * step), 7.0f, (float) tabWidth, 29.0f);
        const bool on = (int) shown == i, lit = on || over == i;
        if (on)
        {
            g.setGradientFill (juce::ColourGradient (Colour (0xff3a3841), 0.0f, r.getY(), Colour (0xff29272e), 0.0f, r.getBottom(), false));
            g.fillRoundedRectangle (r, 8.0f);
            g.setColour (juce::Colours::white.withAlpha (0.16f));
            g.drawRoundedRectangle (r.reduced (0.5f), 7.5f, 1.0f);
            g.setColour (white());
            g.fillRoundedRectangle (r.getX() + 19.0f, 42.0f, r.getWidth() - 38.0f, 2.0f, 1.0f);
        }
        glyph (g, (Glyph) i, { r.getX() + 19.0f, 21.5f }, lit ? white() : quiet(), 12.8f, 1.6f);
        text (g, names[i], r.getX() + 33.0f, 25.8f, 12.5f, lit ? white() : quiet());
    }
}
juce::String ViewTabs::getTooltip()
{
    static constexpr const char* tips[] = { "The four sources and all that shapes them", "Chords: pads, voicing, strum and what comes next", "A map on which every held note moves between the four sources" };
    const int x = getMouseXYRelative().x;
    return x % step < tabWidth && x / step < 3 ? tips[x / step] : "";
}
void ViewTabs::mouseDown (const juce::MouseEvent& e) { if (e.x % step < tabWidth && e.x / step < 3) services.showView ((ViewKind) (e.x / step)); }

//==============================================================================
ScopeAndMeter::ScopeAndMeter (Services& s) : services (s) { setInterceptsMouseClicks (false, false); }
void ScopeAndMeter::tick (double dt)
{
    auto& p = services.getProcessor();
    const auto r = p.outputMeter.read();
    bool moving = false;
    for (size_t c = 0; c < 2; ++c)
    {
        const float db = juce::Decibels::gainToDecibels (r.peak[juce::jmin (c, (size_t) r.numChannels - 1)], -60.0f);
        const float now = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 63.0f);
        const float before = level[c];
        level[c] = juce::jmax (now, level[c] - (float) dt * 0.55f);
        moving = moving || std::abs (level[c] - before) > 0.001f;
    }
    if (const float top = juce::jmax (level[0], level[1]); top >= hold) { hold = top; held = 0.0; }
    else if ((held += dt) > 1.2) hold = juce::jmax (top, hold - (float) dt * 0.4f);
    moving = moving || hold > 0.001f;
    if (! moving && silent) return;
    silent = ! moving;

    std::array<float, 2048> in {};
    p.readScope (in.data(), (int) in.size());
    constexpr int shown = 900;
    size_t start = 0;
    float best = 0.0f;                                  // the steepest rise through zero in the first half
    for (size_t i = 1; i + shown < in.size(); ++i) if (in[i - 1] <= 0.0f && in[i] > 0.0f && in[i] - in[i - 1] > best * 1.05f) { best = in[i] - in[i - 1]; start = i; }
    float top = 0.05f;
    for (size_t i = 0; i < (size_t) shown; ++i) top = juce::jmax (top, std::abs (in[start + i]));
    wave.clear();
    for (int x = 0; x <= 110; ++x) wave.push_back ({ 6.0f + (float) x, 14.0f - 10.0f * in[start + (size_t) (x * (shown - 1) / 110)] / juce::jmax (top, 0.25f) });
    repaint();
}
void ScopeAndMeter::paint (juce::Graphics& g)
{
    well (g, { 0.0f, 0.0f, 122.0f, 28.0f }, 8.0f);
    if (wave.size() > 1 && ! silent) { g.setColour (ivory().withAlpha (0.85f)); g.strokePath (lineThrough (wave), juce::PathStrokeType (1.2f, juce::PathStrokeType::curved)); }
    else st::paint::fadedLine (g, { 6.0f, 14.0f }, { 116.0f, 14.0f }, ivory().withAlpha (0.35f), 1.0f, 0.3f);
    const float x = 134.0f, w = 76.0f;
    for (size_t c = 0; c < 2; ++c)
    {
        const juce::Rectangle<float> r (x, 6.0f + 10.0f * (float) c, w, 5.0f);
        g.setColour (Colour (0xff0c0b0e));
        g.fillRoundedRectangle (r, 2.5f);
        if (level[c] > 0.01f)
        {
            juce::ColourGradient fill (green(), x, 0.0f, st::Theme::get().danger, x + w, 0.0f, false);
            fill.addColour (0.8, envelope());
            fill.addColour (0.93, envelope());
            g.setGradientFill (fill);
            g.fillRoundedRectangle (r.withWidth (juce::jmax (5.0f, w * level[c])), 2.5f);
        }
    }
    if (hold > 0.02f) { g.setColour (white().withAlpha (0.7f)); g.fillRoundedRectangle (x + w * hold - 1.0f, 2.5f, 1.4f, 22.0f, 0.7f); }
}

//==============================================================================
Wheels::Wheels (Services& s) : services (s) { keepPicture (*this); setTitle ("Pitch bend and modulation wheel"); setMouseCursor (juce::MouseCursor::UpDownResizeCursor); }
Wheels::~Wheels() { if (dragging == 0) services.getProcessor().setBend (0.0f); }         // the window is closed under the hand
void Wheels::tick()
{
    auto& p = services.getProcessor();
    if (dragging == 0) return;
    const float b = p.getBend(), w = dragging == 1 ? wheel : p.getModWheel();
    if (std::abs (b - bend) > 0.002f || std::abs (w - wheel) > 0.002f) { bend = b; wheel = w; repaint(); }
}
void Wheels::paint (juce::Graphics& g)
{
    for (int i = 0; i < 2; ++i)
    {
        const juce::Rectangle<float> r ((float) (i * 24), 0.0f, 19.0f, 74.0f);
        const float v = i == 0 ? bend : wheel;
        g.setColour (Colour (0xff0f0e11));
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.drawRoundedRectangle (r.reduced (0.5f), 5.5f, 1.0f);
        for (int k = 1; k < 10; ++k)
        {
            const float a = juce::MathConstants<float>::pi * (float) k / 10.0f;
            g.setColour (juce::Colours::white.withAlpha (0.05f + 0.12f * std::sin (a)));
            g.fillRect (r.getX() + 4.0f, 74.0f * (0.5f - 0.5f * std::cos (a)), 11.0f, 1.0f);
        }
        if (i == 1 && v > 0.004f)
        {
            const float top = 59.0f * (1.0f - v) + 7.0f;
            g.setGradientFill (juce::ColourGradient (ivory().withAlpha (0.4f), 0.0f, top, ivory().withAlpha (0.05f), 0.0f, 72.0f, false));
            g.fillRoundedRectangle (r.reduced (6.0f, 0.0f).withTop (top).withBottom (71.0f), 3.0f);
        }
        const juce::Rectangle<float> cap (r.getX() + 2.0f, 2.0f + 59.0f * (1.0f - v), 15.0f, 11.0f);
        g.setColour (dragging == i ? Colour (0xff5b5864) : Colour (0xff4a4752));
        g.fillRoundedRectangle (cap, 3.0f);
        g.setColour (quiet());
        g.drawRoundedRectangle (cap.reduced (0.4f), 2.6f, 0.7f);
    }
}
void Wheels::mouseDown (const juce::MouseEvent& e)
{
    dragging = e.x < 22 ? 0 : 1;
    if (dragging == 1 && (e.mods.isCommandDown() || e.mods.isAltDown())) { wheel = 0.0f; services.getProcessor().setModWheel (0.0f); dragging = -1; repaint(); return; }
    from = dragging == 0 ? bend : wheel;
    repaint();
}
void Wheels::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging < 0) return;
    const float v = juce::jlimit (0.0f, 1.0f, from - (float) e.getDistanceFromDragStartY() / 59.0f);
    if (dragging == 0) { bend = v; services.getProcessor().setBend (2.0f * v - 1.0f); }
    else               { wheel = v; services.getProcessor().setModWheel (v); }
    repaint();
}
void Wheels::mouseUp (const juce::MouseEvent&)
{
    if (dragging == 0) { bend = 0.5f; services.getProcessor().setBend (0.0f); }
    dragging = -1;
    repaint();
}

//==============================================================================
namespace
{
    /** Settings of the clip, the arpeggiator or the scale in rows. */
    class ArpPanel : public st::Popover
    {
    public:
        explicit ArpPanel (Services& s) : Popover ("Arpeggiator"), mode (s, ids::arp ("mode")), div (s, ids::arp ("div")), octaves (s, ids::arp ("oct"), "Octaves"),
            gate (s, ids::arp ("gate"), "Gate", ivory()), swing (s, ids::arp ("swing"), "Swing", ivory())
        {
            for (juce::Component* c : std::initializer_list<juce::Component*> { &mode, &div, &octaves, &gate, &swing }) addAndMakeVisible (c);
            gate.setShowsValue (true);
            swing.setShowsValue (true);
        }
        void layoutContent (juce::Rectangle<int> r) override
        {
            auto left = r.removeFromLeft (124);
            mode.setBounds (left.removeFromTop (22)); left.removeFromTop (6);
            div.setBounds (left.removeFromTop (22)); left.removeFromTop (6);
            octaves.setBounds (left.removeFromTop (20));
            r.removeFromLeft (12);
            gate.centreAt ((float) r.getX() + 28.0f, (float) r.getY() + 24.0f);
            swing.centreAt ((float) r.getX() + 80.0f, (float) r.getY() + 24.0f);
        }
    private:
        Drop mode, div;
        NumberSlot octaves;
        Dial gate, swing;
    };
}

PlayStrip::PlayStrip (Services& s) : services (s), clip (s, ids::clipOn, ivory(), Switch::Look::slide), arp (s, ids::arp ("on"), ivory(), Switch::Look::slide), scale (s, ids::scaleOn, ivory(), Switch::Look::slide)
{
    keepPicture (*this);
    setTitle ("Clip, arpeggiator and scale");
    addAndMakeVisible (clip); addAndMakeVisible (arp); addAndMakeVisible (scale);
    clip.setTooltip ("A held key plays the clip, transposed");
    arp.setTooltip ("Plays held notes one after the other, in time with the song");
    scale.setTooltip ("Moves every key to the nearest note of the scale");
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}
void PlayStrip::resized() { int y = 10; for (auto* s : { &clip, &arp, &scale }) { s->setBounds (8, y - 3, 24, 17); y += 22; } }
juce::String PlayStrip::valueOf (int row) const
{
    auto& p = services.getProcessor();
    if (row == 0)
    {
        const int bars = p.patch.getClip (p.getChoice (ids::clipSlot)).bars;
        return p.param (ids::clipSlot).getCurrentValueAsText() + ", " + juce::String (bars) + (bars == 1 ? " bar" : " bars");
    }
    if (row == 1) return p.param (ids::arp ("mode")).getCurrentValueAsText() + ", " + p.param (ids::arp ("div")).getCurrentValueAsText();
    return signs (p.param (ids::key).getCurrentValueAsText()) + " " + p.param (ids::scale).getCurrentValueAsText().toLowerCase();
}
static constexpr const char* rowNames[] = { "Clip", "Arp", "Scale" };
float PlayStrip::roomIn (int row) { return 122.0f - 36.0f - width (rowNames[row], 11.0f) - 5.0f; }
juce::String PlayStrip::getShown (int row) const
{
    static constexpr const char* const modes[] = { "Up", "Down", "Up/Dn", "Played", "Rnd", "Chord" };
    static constexpr const char* const shorter[] = { "Up", "Down", "U/D", "Play", "Rnd", "Chord" };
    static constexpr const char* const scales[] = { "major", "minor", "dorian", "phryg", "lydian", "mixo", "harm", "mel", "maj 5", "min 5", "blues", "all" };
    auto& p = services.getProcessor();
    juce::StringArray ways { valueOf (row) };
    if (row == 1)
    {
        const int mode = juce::jlimit (0, 5, p.getChoice (ids::arp ("mode")));
        const auto div = p.param (ids::arp ("div")).getCurrentValueAsText(), close = div.replace ("bars", "bar").removeCharacters (" ");
        for (auto* const* names : { modes, shorter }) for (auto& d : { ", " + div, " " + close }) ways.add (names[mode] + d);
    }
    if (row == 2) ways.add (signs (p.param (ids::key).getCurrentValueAsText()) + " " + scales[juce::jlimit (0, 11, p.getChoice (ids::scale))]);
    for (auto& w : ways) if (width (w, 10.5f) <= roomIn (row)) return w;
    return ways[ways.size() - 1];
}
juce::String PlayStrip::getTooltip()
{
    static constexpr const char* const names[] = { "Clip ", "Arpeggiator: ", "Scale: " };
    const int row = rowAt (getMouseXYRelative());
    return row < 0 ? juce::String() : names[row] + valueOf (row);
}
int PlayStrip::rowAt (juce::Point<int> p) { return p.x > 62 && p.y >= 5 && p.y < 71 ? (p.y - 5) / 22 : -1; }
void PlayStrip::tick()
{
    bool changed = false;
    const std::array<bool, 3> now { clip.isOn(), arp.isOn(), scale.isOn() };
    for (int i = 0; i < 3; ++i) if (auto v = valueOf (i); v != shown[(size_t) i]) { shown[(size_t) i] = v; changed = true; }
    if (changed || now != on) { on = now; repaint(); }
}
void PlayStrip::paint (juce::Graphics& g)
{
    const int over = isMouseOver() ? rowAt (getMouseXYRelative()) : -1;
    for (int i = 0; i < 3; ++i)
    {
        const float y = 10.0f + 22.0f * (float) i;
        const bool lit = on[(size_t) i];
        text (g, rowNames[i], 36.0f, y + 9.5f, 11.0f, lit ? white() : quiet());
        text (g, getShown (i), 122.0f, y + 9.5f, 10.5f, over == i ? white() : lit ? ink() : dim(), Anchor::right, Weight::semibold, roomIn (i));
        menuArrow (g, { 131.0f, y + 6.0f }, over == i ? white() : quiet());
    }
}
void PlayStrip::mouseUp (const juce::MouseEvent& e)
{
    if (const int row = rowAt (e.getMouseDownPosition()); row >= 0 && getLocalBounds().contains (e.getPosition())) open (row);
}
void PlayStrip::open (int row)
{
    if (row == 0) { services.showClip(); return; }
    if (row == 1) { services.openPopover ("arp", std::make_unique<ArpPanel> (services), { 66, 520, 268, 140 }); return; }
    auto& p = services.getProcessor();
    auto set = [safe = juce::Component::SafePointer<PlayStrip> (this)] (const juce::String& id, int i) { return [safe, id, i] { if (safe != nullptr) setAsStep (safe->services.getProcessor(), id, (float) i); }; };
    juce::PopupMenu m, keys;
    auto& key = p.param (ids::key);
    auto& kind = p.param (ids::scale);
    for (int i = 0; i < key.getAllValueStrings().size(); ++i) keys.addItem (signs (key.getAllValueStrings()[i]), true, p.getChoice (ids::key) == i, set (ids::key, i));
    m.addSubMenu ("Key: " + signs (key.getCurrentValueAsText()), keys);
    m.addSeparator();
    for (int i = 0; i < kind.getAllValueStrings().size(); ++i) m.addItem (kind.getAllValueStrings()[i], true, p.getChoice (ids::scale) == i, set (ids::scale, i));
    st::showMenu (m, this);
}

//==============================================================================
namespace
{
    bool isBlack (int note) { const int n = note % 12; return n == 1 || n == 3 || n == 6 || n == 8 || n == 10; }
    int whitesBelow (int note) { static constexpr int w[] = { 0, 1, 1, 2, 2, 3, 4, 4, 5, 5, 6, 6 }; return (note - Keyboard::lowest) / 12 * 7 + w[note % 12]; }
    constexpr const char* keysToPlay = "awsedftgyhujkolp";
}
Keyboard::Keyboard (Services& s) : services (s) { keepPicture (*this); setTitle ("Keyboard"); typed.fill (-1); setMouseCursor (juce::MouseCursor::PointingHandCursor); }
Keyboard::~Keyboard() { press (-1, 0.0f); for (auto& n : typed) if (n >= 0) services.getProcessor().playNote (n, 0.0f, false); }
juce::Rectangle<float> Keyboard::boundsOf (int note) const
{
    const float w = (float) getWidth() / (float) (octaves * 7), h = (float) getHeight(), x = w * (float) whitesBelow (note);
    if (! isBlack (note)) return { x + 0.75f, 0.0f, w - 1.5f, h };
    return { x - w * 0.3f, 0.0f, w * 0.6f, h * 0.61f };
}
int Keyboard::noteAt (juce::Point<float> p, float* velocity) const
{
    for (const bool black : { true, false })
        for (int n = lowest; n < lowest + octaves * 12; ++n)
            if (isBlack (n) == black)
                if (const auto r = boundsOf (n).expanded (0.75f, 0.0f); r.contains (p))
                {
                    if (velocity != nullptr) *velocity = juce::jlimit (0.15f, 1.0f, 0.3f + 0.75f * p.y / r.getHeight());
                    return n;
                }
    return -1;
}
void Keyboard::drawKeys (juce::Graphics& g) const
{
    auto& p = services.getProcessor();
    const bool showScale = p.isOn (ids::scaleOn);
    const auto mask = theory::scaleMask (p.getChoice (ids::scale));
    const int key = p.getChoice (ids::key);
    auto inScale = [&] (int note) { return ! showScale || ((mask >> ((note - key + 120) % 12)) & 1); };
    for (const bool black : { false, true })
        for (int n = lowest; n < lowest + octaves * 12; ++n)
        {
            if (isBlack (n) != black) continue;
            const auto r = boundsOf (n);
            const float radius = black ? 2.5f : 3.0f;
            juce::Path shape;
            shape.addRoundedRectangle (r.getX(), r.getY(), r.getWidth(), r.getHeight(), radius, radius, false, false, true, true);
            if (black) g.setColour (juce::Colour (0xff100f13));
            else       g.setGradientFill (juce::ColourGradient (juce::Colour (0xff211f25), 0.0f, 0.0f, juce::Colour (0xff2e2c33), 0.0f, r.getBottom(), false));
            g.fillPath (shape);
            if (black) { g.setColour (juce::Colour (0xff08070a)); g.strokePath (shape, juce::PathStrokeType (1.0f)); }
            if (! inScale (n)) { g.setColour (juce::Colour (0xff0c0b0e).withAlpha (black ? 0.5f : 0.6f)); g.fillPath (shape); }
            if (! black && n % 12 == 0) text (g, theory::noteName (n), r.getCentreX(), r.getBottom() - 7.0f, 9.0f, dim(), Anchor::centre);
        }
}
bool Keyboard::playsChord (int n) const
{
    auto& p = services.getProcessor();
    return p.isOn (ids::chord ("one")) || (p.isOn (ids::chord ("keys")) && Performer::chordKeyAt (n) < (int) p.patch.getChords().size());
}
void Keyboard::tick (double dt)
{
    auto& p = services.getProcessor();
    auto& perf = p.engine.getPerformer();
    const bool resting = services.isHostResting();
    bool changed = false;
    for (size_t i = 0; i < glow.size(); ++i)
    {
        const int n = lowest + (int) i;
        const bool down = perf.isKeyDown (n) && (! perf.isPadDown (n) || playsChord (n)), sounds = ! resting && perf.isSounding (n);
        const float aim = down ? 1.0f : sounds ? 1.0f : 0.0f;
        const float next = aim > glow[i] ? aim : juce::jmax (aim, glow[i] - (float) dt * 5.0f);
        auto part = parts[i];                           // one that is let go fades in the colour it had
        if (down) { if (part != Part::held && part != Part::chord) part = playsChord (n) ? Part::chord : Part::held; }
        else if (sounds) part = Part::added;
        else if (next <= 0.0f) part = Part::none;
        if (std::abs (next - glow[i]) > 0.001f || parts[i] != part) { glow[i] = next; parts[i] = part; changed = true; }
    }
    const int scale = p.isOn (ids::scaleOn) ? 1 + p.getChoice (ids::key) + 12 * p.getChoice (ids::scale) : 0;
    if (scale != scaleShown) { scaleShown = scale; keys = {}; changed = true; }
    if (changed) repaint();
}
void Keyboard::paint (juce::Graphics& g)
{
    const float scale = g.getInternalContext().getPhysicalPixelScaleFactor();
    if (keys.isNull() || std::abs (scale - keysScale) > 0.001f)
    {
        keysScale = scale;
        keys = juce::Image (juce::Image::ARGB, juce::jmax (1, juce::roundToInt ((float) getWidth() * scale)), juce::jmax (1, juce::roundToInt ((float) getHeight() * scale)), true);
        juce::Graphics k (keys);
        k.addTransform (juce::AffineTransform::scale (scale));
        drawKeys (k);
    }
    g.drawImageTransformed (keys, juce::AffineTransform::scale (1.0f / scale));
    auto lit = [&] (int n, float amount, Colour c)
    {
        const auto r = boundsOf (n);
        juce::Path shape;
        const float radius = isBlack (n) ? 2.5f : 3.0f;
        shape.addRoundedRectangle (r.getX(), r.getY(), r.getWidth(), r.getHeight(), radius, radius, false, false, true, true);
        const juce::Graphics::ScopedSaveState state (g);
        if (! isBlack (n))                              // the black keys lie over it
        {
            juce::Path visible;
            visible.addRectangle (r.expanded (1.0f));
            for (int b : { n - 1, n + 1 }) if (b >= lowest && b < lowest + octaves * 12 && isBlack (b)) visible.addRoundedRectangle (boundsOf (b).expanded (0.5f), 3.0f);
            visible.setUsingNonZeroWinding (false);
            g.reduceClipRegion (visible);
        }
        g.setGradientFill (juce::ColourGradient (c.withMultipliedAlpha (0.55f * amount), 0.0f, 0.0f, c.withMultipliedAlpha (amount), 0.0f, r.getBottom(), false));
        g.fillPath (shape);
        if (! isBlack (n) && n % 12 == 0) text (g, theory::noteName (n), r.getCentreX(), r.getBottom() - 7.0f, 9.0f, dim().interpolatedWith (juce::Colour (0xff19181c), amount), Anchor::centre);
    };
    for (size_t i = 0; i < glow.size(); ++i)
        if (glow[i] > 0.01f) lit (lowest + (int) i, glow[i], parts[i] == Part::held ? ivory() : parts[i] == Part::chord ? source (0) : Colour (0xffb98a55));
    if (hover >= 0 && playing < 0) lit (hover, 0.12f, white());
}
void Keyboard::press (int note, float velocity)
{
    if (note == playing) return;
    if (playing >= 0) services.getProcessor().playNote (playing, 0.0f, false);
    playing = note;
    if (note >= 0) services.getProcessor().playNote (note, velocity, true);
    repaint();
}
void Keyboard::mouseDown (const juce::MouseEvent& e) { float v = 0.8f; const int n = noteAt (e.position, &v); press (n, v); }
void Keyboard::mouseDrag (const juce::MouseEvent& e) { float v = 0.8f; const int n = noteAt (e.position, &v); press (n, v); }
void Keyboard::mouseUp (const juce::MouseEvent&) { press (-1, 0.0f); }
void Keyboard::mouseMove (const juce::MouseEvent& e) { if (const int n = noteAt (e.position); n != hover) { hover = n; repaint(); } }
void Keyboard::mouseExit (const juce::MouseEvent&) { hover = -1; repaint(); }
bool Keyboard::playFromKeys()
{
    return playFromKeys ([] (char k) { return juce::KeyPress::isKeyCurrentlyDown (k) || juce::KeyPress::isKeyCurrentlyDown (juce::CharacterFunctions::toUpperCase ((juce::juce_wchar) k)); },
                         juce::ModifierKeys::currentModifiers.isAnyModifierKeyDown());
}
bool Keyboard::playFromKeys (const std::function<bool (char)>& isDown, bool withModifier)
{
    bool any = false;
    for (size_t i = 0; i < 2; ++i)
    {
        const bool down = isDown (i == 0 ? 'z' : 'x') && ! withModifier;
        if (down && ! octaveKeys[i]) keyOctave = juce::jlimit (0, octaves - 2, keyOctave + (i == 0 ? -1 : 1));
        octaveKeys[i] = down;
        any = any || down;
    }
    for (int i = 0; keysToPlay[i] != 0; ++i)
    {
        const bool down = isDown (keysToPlay[i]);
        auto& n = typed[(size_t) i];
        any = any || (down && ! withModifier);
        if (down && n < 0 && ! withModifier) { n = lowest + keyOctave * 12 + i; services.getProcessor().playNote (n, 0.8f, true); }
        else if (! down && n >= 0) { services.getProcessor().playNote (n, 0.0f, false); n = -1; }
    }
    return any;
}

//==============================================================================
Footer::Field::Field (Services& s, const juce::String& id, const juce::String& c, bool m) : Control (s.getProcessor().param (id), s.getProcessor().undoManager), caption (c), menu (m)
{
    setMouseCursor (m ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::UpDownResizeCursor);
}
float Footer::Field::idealWidth() const { return width (caption + " ", 12.0f, Weight::medium) + width (shownText(), 12.0f) + (menu ? 18.0f : 0.0f); }
void Footer::Field::paint (juce::Graphics& g)
{
    const bool over = isMouseOver() || gestureActive;
    const float base = (float) getHeight() * 0.5f + 4.5f;
    const float end = captioned (g, caption, shownText(), 0.0f, base, 12.0f, over ? ivory() : white());
    if (menu) menuArrow (g, { end + 13.0f, base - 4.0f }, over ? white() : quiet());
}
void Footer::Field::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu()) { showContextMenu ({}); return; }
    if (menu)
    {
        juce::PopupMenu m;
        juce::Component::SafePointer<Field> safe (this);
        const auto& range = param.getNormalisableRange();
        const auto names = param.getAllValueStrings();
        const int now = juce::roundToInt (param.convertFrom0to1 (normValue));
        for (int i = juce::roundToInt (range.start); i <= juce::roundToInt (range.end); ++i)
            m.addItem (textFor ? textFor ((float) i) : names.size() > i ? names[i] : juce::String (i), true, i == now, [safe, i] { if (safe != nullptr) safe->setNormalisedAsGesture (safe->param.convertTo0to1 ((float) i)); });
        st::showMenu (m, this);
        return;
    }
    if (e.mods.isCommandDown() || e.mods.isAltDown()) { resetToDefault(); return; }
    beginDrag (e);
}
void Footer::Field::mouseDrag (const juce::MouseEvent& e) { moveDrag (e); }
void Footer::Field::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (menu) wheelTurn.turnBy (param, undo, -st::feel::wheelSteps (e, w)); else turnWheel (param, e, w);      // up the list, like a Drop
}
void Footer::Field::mouseDoubleClick (const juce::MouseEvent& e) { if (! menu && isPlain (e)) { endEdit(); openValueEntry (getLocalBounds().withSizeKeepingCentre (juce::jmax (70, getWidth()), 22)); } }

Footer::Footer (Services& s) : services (s), out (s, ids::outGain, "Out", false)
{
    keepPicture (*this);
    auto add = [&] (const char* id, const char* caption, bool menu, const char* tip) -> Field& { fields.push_back (std::make_unique<Field> (s, ids::voice (id), caption, menu)); addAndMakeVisible (*fields.back()); fields.back()->setTooltip (tip); fields.back()->onTextChanged = [this] { place(); }; return *fields.back(); };
    add ("voices", "Voices", true, "How many notes sound at once. One more takes the place of an old one").textFor = [] (float v) { return juce::String (juce::roundToInt (v)); };
    add ("mode", "Mode", true, "Many notes at once, or one after the other");
    add ("glide", "Glide", false, "How long a note takes to slide up or down from the one before");
    add ("bend", "Bend", false, "How many semitones the pitch wheel bends up and down").textFor = [] (float v) { return juce::String::fromUTF8 ("\xc2\xb1") + juce::String (juce::roundToInt (v)); };
    add ("tuning", "Tuning", false, "The pitch of the A above middle C").textFor = [] (float v) { return tidy (juce::String (v, 1) + " Hz"); };
    add ("warmth", "Warmth", false, "Softens the highs and adds body to the whole sound");
    add ("quality", "Oversampling", true, "Computes the sound at a multiple of the sample rate: cleaner highs for more CPU");
    addAndMakeVisible (out);
    out.setTooltip ("The level of the whole sound");
    out.onTextChanged = [this] { place(); };
}
void Footer::place()
{
    // (one under the pointer keeps its room, or its end would leave the pointer that turns it)
    auto room = [] (const Field& f, int more) { const int w = (int) std::ceil (f.idealWidth()) + more; return f.over ? juce::jmax (w, f.getWidth()) : w; };
    int x = 28;
    for (auto& f : fields) { const int w = room (*f, 4); f->setBounds (x, 8, w, 32); x += w + 24; }
    const int w = room (out, 2);
    out.setBounds (1248 - w, 8, w, 32);
    right = { 860, 0, 1248 - w - 28 - 860, getHeight() };
    repaint (right);
}
void Footer::resized() { place(); }
void Footer::tick (double dt)
{
    if ((sinceLook += dt) < 0.12) return;
    sinceLook = 0.0;
    auto& p = services.getProcessor();
    const int n = p.engine.feedback.numSounding.load (std::memory_order_relaxed), c = services.isHostResting() ? 0 : juce::roundToInt (p.getCpuLoad() * 100.0f);
    if (n != playing || c != cpu) { playing = n; cpu = c; repaint (right); }
}
void Footer::paint (juce::Graphics& g)
{
    float x = (float) right.getRight();
    auto pair = [&] (const juce::String& a, const juce::String& b)
    {
        const float w = width (a + " ", 12.0f, Weight::medium) + width (b, 12.0f);
        captioned (g, a, b, x - w, 28.5f, 12.0f, white());
        x -= w + 28.0f;
    };
    pair ("CPU", juce::String (juce::jmax (0, cpu)) + "%");
    pair ("Playing", juce::String (juce::jmax (0, playing)));
}

} // namespace stsynth
