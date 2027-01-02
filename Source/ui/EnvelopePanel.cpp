#include "ModBinder.h"
#include "Panels.h"
#include "../dsp/Modulators.h"

namespace stsynth
{
using namespace style;

namespace
{

enum Part { attack, hold, decay, sustain, release, attackBend, decayBend, releaseBend, numParts };
constexpr const char* suffixes[] = { "a", "h", "d", "s", "r", "ac", "dc", "rc" };
constexpr const char* names[] = { "Attack", "Hold", "Decay", "Sustain", "Release" };

/** Sustain is a share of the peak; it reads in dB below it. */
juce::String levelText (float percent)
{
    if (percent < 0.05f) return minus ("-inf dB");
    const float db = 20.0f * std::log10 (percent * 0.01f);
    return db > -0.05f ? juce::String ("0 dB") : tidy (juce::String (db, 1) + " dB");
}
/** Reads "-6 dB", "-6", "-inf" and "50 %", "50" (0..1). */
std::optional<float> readLevel (const juce::RangedAudioParameter& p, const juce::String& typed)
{
    const auto t = st::params::plainNumbers (typed);
    if (t.containsIgnoreCase ("inf")) return p.convertTo0to1 (0.0f);
    if (t.containsAnyOf ("0123456789") && ! t.containsChar ('%') && (t.containsIgnoreCase ("db") || t.containsChar ('-')))
        return p.convertTo0to1 (100.0f * juce::Decibels::decibelsToGain (juce::jmin (0.0f, st::params::parseDb (t)), -120.0f));
    return st::params::readValue (p, typed);
}

/** Copy, paste and reset of a whole envelope, for the menus of the tabs and the curve. */
void addEnvelopeItems (juce::PopupMenu& m, StSynthProcessor& proc, int env, juce::Component* owner)
{
    static std::optional<std::array<float, numParts>> copied;
    const juce::Component::SafePointer<juce::Component> safe (owner);
    const auto name = modSourceName (srcEnv + env);
    const auto all = [safe, &proc, env] (const juce::String& step, const std::function<float (size_t, juce::RangedAudioParameter&)>& value)
    {
        if (safe == nullptr) return;
        UndoStep now (proc, step);
        for (size_t i = 0; i < numParts; ++i) { auto& p = proc.param (ids::env (env, suffixes[i])); now.set (p, value (i, p)); }
    };
    m.addItem ("Copy " + name, [safe, &proc, env]
    {
        if (safe == nullptr) return;
        copied.emplace();
        for (size_t i = 0; i < numParts; ++i) (*copied)[i] = proc.param (ids::env (env, suffixes[i])).getValue();
    });
    m.addItem ("Paste", copied.has_value(), false, [all, name] { all ("Paste into " + name, [] (size_t i, auto&) { return (*copied)[i]; }); });
    m.addItem ("Reset " + name, [all, name] { all ("Reset " + name, [] (size_t, auto& p) { return p.getDefaultValue(); }); });
}

/** The bend that takes a segment through `share` of its way at `t`. */
float bendThrough (float t, float share)
{
    float lo = -1.0f, hi = 1.0f;
    for (int i = 0; i < 18; ++i) { const float mid = 0.5f * (lo + hi); (curved (t, mid) > share ? lo : hi) = mid; }
    const float bend = 0.5f * (lo + hi);
    return std::abs (bend) < 0.02f ? 0.0f : bend;
}

//==============================================================================
/** The envelope with one scale of time for all its segments, so that they compare; the sustain, which has no length, is a plateau of a
    fixed width. The scale eases to the length of the whole, and stands still while a point is dragged. */
class EnvelopeCurve : public juce::Component, public juce::SettableTooltipClient
{
public:
    EnvelopeCurve (Services& s, int e) : proc (s.getProcessor()), env (e)
    {
        for (size_t i = 0; i < numParts; ++i)
        {
            const auto id = ids::env (env, suffixes[i]);
            params[i] = &proc.param (id);
            values[i] = proc.apvts.getRawParameterValue (id);
            links[i] = std::make_unique<juce::ParameterAttachment> (*params[i], [] (float) {}, &proc.undoManager);
        }
        setComponentID ("env-curve");
        setTitle ("Envelope curve");
        dots.fill ({ -100.0f, 0.0f });
        readValues();
        span.snap (std::log (length()));
        tick (0.0);
        setHover ({});
    }
    ~EnvelopeCurve() override { endGrab(); }

    void tick (double dt)
    {
        const auto before = look;
        readValues();
        if (isGrabbed()) span.snap (std::log (juce::jmax (grabSpan, lengthInView())));
        else
        {
            span.setTarget (std::log (length()));
            span.tick (dt, 11.0f);
        }
        look.span = std::exp ((float) span);
        if (points.empty() || ! (look == before)) { trace(); repaint(); }
        tickDots (dt);
    }

    void paint (juce::Graphics& g) override
    {
        still.draw (g, *this, getLocalBounds(), look, [this] (juce::Graphics& p)
        {
            juce::Path rounded;
            rounded.addRoundedRectangle (getLocalBounds().toFloat(), 8.0f);
            p.reduceClipRegion (rounded);
            curve (p, points, base, envelope(), 6);
        });
        if (hover.segment >= 0) node (g, middleOf (hover.segment), envelope(), 2.4f, true);
        if (corner (holdEnd).x - corner (peak).x > 1.0f) node (g, corner (holdEnd), envelope(), 3.6f, hover.corner == holdEnd);
        for (int c : { sustainEnd, decayEnd, releaseEnd, peak }) node (g, corner (c), envelope(), 3.6f, hover.corner == c);
        for (size_t v = 0; v < dots.size(); ++v) if ((int) v != newest && dots[v].x >= 0.0f) liveDot (g, dots[v], white(), 0.5f, 2.6f);
        if (newest >= 0 && dots[(size_t) newest].x >= 0.0f) liveDot (g, dots[(size_t) newest], envelope());
    }

    void mouseMove (const juce::MouseEvent& e) override { setHover (hitAt (e.position, e.mods.isAltDown())); }
    void mouseExit (const juce::MouseEvent&) override   { if (! isGrabbed()) setHover ({}); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        tick (0.0);                                                 // what changed since the last frame counts
        const auto hit = hitAt (e.position, e.mods.isAltDown());
        setHover (hit);
        if (e.mods.isPopupMenu()) { showMenu (hit); return; }
        alt = e.mods.isAltDown() && ! e.mods.isCommandDown() ? hitAt (e.position, false) : Hit();
        if (hit.isNothing()) return;
        if (e.mods.isCommandDown()) { reset (hit); return; }
        from = look;
        path.begin (e);
        grabSpan = look.span;
        grabAt = hit.corner >= 0 ? corner (hit.corner) : e.position;
        const auto parts = partsOf (hit);
        for (size_t i = 0; i < parts.size(); ++i)
        {
            auto& link = *links[(size_t) parts[i]];
            if (i == 0) st::gesture::begin (link, &proc.undoManager); else link.beginGesture();
        }
        grabbed = parts;
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! alt.isNothing() && e.getDistanceFromDragStart() <= 3) return;     // still a click
        alt = {};
        if (! isGrabbed()) return;
        const auto moved = path.move (e);
        for (int p : grabbed)
        {
            if (p >= attackBend) bend (p, moved.y);
            else if (p == sustain) change (p, from.v[sustain] - 100.0f * moved.y / (base - top));
            else change (p, timeAt (grabAt.x + moved.x, grabAt.x - from.v[(size_t) p] * room / grabSpan));
        }
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        endGrab();
        if (const auto hit = std::exchange (alt, {}); ! hit.isNothing()) reset (hit);
        setHover (contains (e.getPosition()) ? hitAt (e.position, e.mods.isAltDown()) : Hit());
    }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (! isPlain (e)) return;
        tick (0.0);
        const auto hit = hitAt (e.position, false);
        if (hit.segment >= 0) set (attackBend + hit.segment, 0.5f);
        else if (hit.corner >= 0) type (partsOf (hit)[0], corner (hit.corner));
    }

private:
    enum Corner { peak, holdEnd, decayEnd, sustainEnd, releaseEnd };
    struct Hit
    {
        int corner = -1, segment = -1;      // segment: attack, decay, release
        bool operator== (const Hit&) const = default;
        bool isNothing() const { return corner < 0 && segment < 0; }
    };
    struct Look { std::array<float, numParts> v {}; float span = 0.0f; ST_EQUAL_IF_ALL_MEMBERS_ARE (Look) };
    static constexpr float left = 8.0f, right = 304.0f, top = 9.0f, base = 91.0f, plateau = 64.0f, room = right - left - plateau;

    StSynthProcessor& proc;
    const int env;
    std::array<juce::RangedAudioParameter*, numParts> params {};
    std::array<std::atomic<float>*, numParts> values {};
    std::array<std::unique_ptr<juce::ParameterAttachment>, numParts> links;
    Look look, from;                                                // what is drawn; the same when the drag began
    st::Animated span;                                              // natural logarithm of the ms that `room` shows
    std::vector<juce::Point<float>> points;
    std::array<std::pair<size_t, size_t>, 3> segments;              // first and last point of attack, decay, release
    st::StillPicture<Look> still;
    Hit hover, alt;                                                 // alt: what an Alt-click resets; an Alt-drag bends
    std::vector<int> grabbed;                                       // parts being dragged
    float grabSpan = 1.0f;
    st::PointerTrail path;
    juce::Point<float> grabAt;
    std::array<juce::Point<float>, kMaxVoices> dots;                // x < 0: none
    std::array<double, kMaxVoices> sustained {};                    // seconds
    int newest = -1;
    st::ValueEntry entry;

    void readValues() { for (size_t i = 0; i < numParts; ++i) look.v[i] = values[i]->load (std::memory_order_relaxed); }
    float length() const { return juce::jmax (10.0f, look.v[attack] + look.v[hold] + look.v[decay] + look.v[release]); }
    bool isGrabbed() const { return ! grabbed.empty(); }

    float yOf (float value) const { return base - (base - top) * value; }
    juce::Point<float> corner (int c) const
    {
        const float px = room / look.span;
        float x = left + look.v[attack] * px;
        if (c == peak) return { x, top };
        x += look.v[hold] * px;
        if (c == holdEnd) return { x, top };
        x += look.v[decay] * px;
        if (c == decayEnd) return { x, yOf (look.v[sustain] * 0.01f) };
        x += plateau;
        if (c == sustainEnd) return { x, yOf (look.v[sustain] * 0.01f) };
        return { x + look.v[release] * px, base };
    }
    /** Ends of a bent segment. */
    std::pair<juce::Point<float>, juce::Point<float>> ends (int segment) const
    {
        if (segment == 0) return { { left, base }, corner (peak) };
        return segment == 1 ? std::pair (corner (holdEnd), corner (decayEnd)) : std::pair (corner (sustainEnd), corner (releaseEnd));
    }
    juce::Point<float> along (int segment, float t) const
    {
        const auto [a, b] = ends (segment);
        return { a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * curved (t, look.v[(size_t) (attackBend + segment)] * 0.01f) };
    }
    juce::Point<float> middleOf (int segment) const { return along (segment, 0.5f); }

    void trace()
    {
        points.assign (1, { left, base });
        for (int s = 0; s < 3; ++s)
        {
            const auto [a, b] = ends (s);
            if (s > 0) points.push_back (a);
            segments[(size_t) s].first = points.size() - 1;
            const int steps = std::abs (look.v[(size_t) (attackBend + s)]) < 0.1f ? 1 : juce::jlimit (6, 64, juce::roundToInt ((b.x - a.x) * 0.5f));
            for (int i = 1; i <= steps; ++i) points.push_back (along (s, (float) i / (float) steps));
            segments[(size_t) s].second = points.size() - 1;
        }
    }

    // ---- where the notes are
    void tickDots (double dt)
    {
        const auto& f = proc.engine.feedback;
        const int nowNewest = f.newest.load (std::memory_order_relaxed);
        for (size_t i = 0; i < dots.size(); ++i)
        {
            const auto& v = f.voices[i];
            const auto stage = v.sounding.load (std::memory_order_relaxed) ? (Envelope::Stage) v.envStage[(size_t) env].load (std::memory_order_relaxed) : Envelope::Stage::idle;
            const float place = juce::jlimit (0.0f, 1.0f, v.envPlace[(size_t) env].load (std::memory_order_relaxed));
            juce::Point<float> at (-100.0f, 0.0f);
            auto between = [&] (float a, float b) { at = { a + (b - a) * place, yOf (juce::jlimit (0.0f, 1.0f, v.env[(size_t) env].load (std::memory_order_relaxed))) }; };
            // a held note has no place on the plateau: it glides over it once and comes to rest before its end
            sustained[i] = stage == Envelope::Stage::sustain ? juce::jmin (10.0, sustained[i] + dt) : 0.0;
            switch (stage)
            {
                case Envelope::Stage::attack:  between (left, corner (peak).x); break;
                case Envelope::Stage::hold:    between (corner (peak).x, corner (holdEnd).x); break;
                case Envelope::Stage::decay:   between (corner (holdEnd).x, corner (decayEnd).x); break;
                case Envelope::Stage::sustain: between (0.0f, 0.0f); at.x = corner (decayEnd).x + plateau * 0.8f * (float) -std::expm1 (-sustained[i] / 0.9); break;
                case Envelope::Stage::release: between (corner (sustainEnd).x, corner (releaseEnd).x); break;
                case Envelope::Stage::idle:    break;
            }
            const bool changesRole = nowNewest != newest && ((int) i == nowNewest || (int) i == newest);
            if (at.getDistanceFrom (dots[i]) < 0.1f && ! changesRole) continue;
            for (auto p : { dots[i], at }) if (p.x >= 0.0f) repaint (juce::Rectangle<float> (18.0f, 18.0f).withCentre (p).getSmallestIntegerContainer());
            dots[i] = at;
        }
        newest = nowNewest;
    }

    // ---- hands
    Hit hitAt (juce::Point<float> p, bool bendOnly) const
    {
        Hit hit;
        if (! bendOnly)
        {
            float nearest = 9.0f;                                   // of points that lie on each other the first one counts
            for (int c : { peak, releaseEnd, decayEnd, sustainEnd, holdEnd })
                if (const float d = corner (c).getDistanceFrom (p); d < nearest - 0.5f) { nearest = d; hit.corner = c; }
            if (hit.corner >= 0) return hit;
        }
        float nearest = bendOnly ? 1000.0f : 6.0f;
        for (int s = 0; s < 3; ++s)
        {
            const auto [a, b] = ends (s);
            if (b.x - a.x < 4.0f || (bendOnly && (p.x < a.x || p.x > b.x))) continue;
            for (size_t i = segments[(size_t) s].first; i < segments[(size_t) s].second; ++i)
            {
                juce::Point<float> on;
                if (const float d = juce::Line<float> (points[i], points[i + 1]).getDistanceFromPoint (p, on); d < nearest) { nearest = d; hit.segment = s; }
            }
        }
        if (hit.isNothing() && std::abs (p.y - corner (sustainEnd).y) < 6.0f && p.x > corner (decayEnd).x && p.x < corner (sustainEnd).x) hit.corner = sustainEnd;
        return hit;
    }
    void setHover (Hit h)
    {
        if (h == hover && getTooltip().isNotEmpty()) return;
        hover = h;
        const bool level = h.corner == sustainEnd || h.segment >= 0;
        setMouseCursor (h.isNothing() ? juce::MouseCursor::NormalCursor : level ? juce::MouseCursor::UpDownResizeCursor
                        : h.corner == decayEnd ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::LeftRightResizeCursor);
        static constexpr const char* tips[] = { "Attack", "Hold", "Decay and sustain", "Sustain", "Release" };
        setTooltip (h.segment >= 0 ? "Drag up or down to bend. Double-click makes it straight."
                    : h.corner >= 0 ? juce::String (tips[h.corner]) + ". Double-click types it, " + st::platform::kCmdKey + "-click resets it."
                                    : "Drag the points, or the lines between them to bend them.");
        repaint();
    }
    static std::vector<int> partsOf (Hit h)
    {
        if (h.segment >= 0) return { attackBend + h.segment };
        if (h.corner == decayEnd) return { decay, sustain };
        return { h.corner == peak ? attack : h.corner == holdEnd ? hold : h.corner == releaseEnd ? release : sustain };
    }
    void endGrab()
    {
        if (! isGrabbed()) return;
        const auto parts = std::exchange (grabbed, {});
        for (size_t i = parts.size(); --i > 0;) links[(size_t) parts[i]]->endGesture();
        st::gesture::end (*params[(size_t) parts[0]], *links[(size_t) parts[0]], &proc.undoManager);
    }
    void change (int part, float plain)
    {
        const auto& r = params[(size_t) part]->getNormalisableRange();
        links[(size_t) part]->setValueAsPartOfGesture (juce::jlimit (r.start, r.end, plain));
    }
    void set (int part, float normalised) { st::gesture::set (*params[(size_t) part], *links[(size_t) part], &proc.undoManager, normalised); }

    /** The time a pointer at x asks for, in a segment that begins at `start`. Beyond the right edge it runs ahead, faster and faster. */
    float timeAt (float x, float start) const
    {
        const float over = juce::jmax (0.0f, x - right);
        return (juce::jmin (x, right) - start + over * std::exp (juce::jmin (6.0f, over / 80.0f))) * grabSpan / room;
    }
    /** The span that keeps the dragged point inside the picture. */
    float lengthInView() const
    {
        float ms = look.v[attack];
        if (grabbed[0] == release) return length();
        if (grabbed[0] != attack) ms += look.v[hold];
        if (grabbed[0] == decay) ms += look.v[decay];
        return grabbed[0] <= decay ? ms * room / (right - left) : 0.0f;
    }
    void bend (int part, float dy)
    {
        const auto [a, b] = ends (part - attackBend);
        const float t = juce::jlimit (0.2f, 0.8f, (grabAt.x - a.x) / juce::jmax (1.0f, b.x - a.x));
        const float height = juce::jmax (24.0f, std::abs (b.y - a.y)) * (part == attackBend ? -1.0f : 1.0f);    // up is on its way up
        change (part, 100.0f * bendThrough (t, curved (t, from.v[(size_t) part] * 0.01f) + dy / height));
    }

    void type (int part, juce::Point<float> at)
    {
        auto& p = *params[(size_t) part];
        const auto area = juce::Rectangle<int> (64, 18).withCentre (at.toInt()).constrainedWithin (getLocalBounds().reduced (3));
        entry.open (*this, area, part == sustain ? levelText (look.v[sustain]) : p.getCurrentValueAsText(), [this, part, &p] (const juce::String& text)
        {
            if (const auto v = part == sustain ? readLevel (p, text) : st::params::readValue (p, text)) set (part, *v);
        });
    }
    void reset (Hit hit)
    {
        UndoStep now (proc, "Reset " + params[(size_t) partsOf (hit)[0]]->getName (48));
        for (int p : partsOf (hit)) now.set (*params[(size_t) p], params[(size_t) p]->getDefaultValue());
    }
    void showMenu (Hit hit)
    {
        juce::PopupMenu whole;
        addEnvelopeItems (whole, proc, env, this);
        if (hit.isNothing()) { st::showMenu (whole, this, {}, true); return; }
        st::showParameterMenu (*this, *params[(size_t) partsOf (hit)[0]], [this, hit] { reset (hit); }, [&] (juce::PopupMenu& m) { addItems (m, hit); m.addSubMenu (modSourceName (srcEnv + env), whole); });
    }
    void addItems (juce::PopupMenu& m, Hit hit)
    {
        const juce::Component::SafePointer<EnvelopeCurve> safe (this);
        if (hit.segment >= 0)
        {
            const int part = attackBend + hit.segment;
            const float now = look.v[(size_t) part];
            for (auto [name, value] : { std::pair ("Fast at first", -50.0f), std::pair ("Straight", 0.0f), std::pair ("Slow at first", 50.0f) })
                m.addItem (name, true, std::abs (now - value) < 0.5f, [safe, part, v = value] { if (safe != nullptr) safe->set (part, safe->params[(size_t) part]->convertTo0to1 (v)); });
        }
        else
        {
            auto parts = partsOf (hit);
            if (hit.corner == peak) parts.push_back (hold);         // it hides behind the peak as long as it is 0
            for (int p : parts)
                m.addItem ("Enter " + juce::String (names[p]).toLowerCase() + "...", [safe, p, c = hit.corner] { if (safe != nullptr) safe->type (p, safe->corner (c)); });
        }
    }
};

//==============================================================================
/** Sustain is kept in percent and shown in dB: typing goes by what is shown. */
class SustainDial : public Dial
{
public:
    SustainDial (Services& s, const juce::String& id) : Dial (s, id, names[sustain], envelope()) { valueText = [this] { return levelText (param.convertFrom0to1 (normValue)); }; }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (! e.mods.isPopupMenu()) { Dial::mouseDown (e); return; }
        showContextMenu ([safe = juce::Component::SafePointer<SustainDial> (this)] (juce::PopupMenu& m) { m.addItem ("Enter value...", [safe] { if (safe != nullptr) safe->type(); }); });
    }
    void mouseDoubleClick (const juce::MouseEvent& e) override { if (isPlain (e)) type(); }
private:
    void type()
    {
        valueEntry.open (*this, getLocalBounds().removeFromBottom (20), valueText(), [this] (const juce::String& t) { if (const auto v = readLevel (param, t)) setNormalisedAsGesture (*v); });
        repaint();
    }
};

/** The Amp envelope always shapes the level: its socket is lit without a route, too. */
class AmpSocket : public Socket
{
public:
    using Socket::Socket;
    void paint (juce::Graphics& g) override { socket (g, getLocalBounds().toFloat().getCentre(), envelope(), true, isMouseOver()); }
};

class EnvelopeTabs : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit EnvelopeTabs (Services& s) : services (s)
    {
        keepPicture (*this);
        setComponentID ("env-tabs");
        setTitle ("Envelopes 1 to 4");
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        for (int i = 0; i < kNumEnvs; ++i)
        {
            auto& k = *sockets.emplace_back (i == 0 ? std::make_unique<AmpSocket> (s, srcEnv) : std::make_unique<Socket> (s, srcEnv + i));
            k.onClick = [this, i] { services.setShown ("env", i); };
            addAndMakeVisible (k);
            k.setBounds (juce::Rectangle<int> (22, 22).withCentre ({ i * step + 65, 11 }));
        }
    }
    void tick (int nowShown)
    {
        for (auto& k : sockets) k->refresh();
        if (nowShown != shown) { shown = nowShown; repaint(); }
    }
    void paint (juce::Graphics& g) override
    {
        const int over = isMouseOver() ? tabAt (getMouseXYRelative().x) : -1;
        for (int i = 0; i < kNumEnvs; ++i)
        {
            const juce::Rectangle<float> r ((float) (i * step), 0.0f, 78.0f, 23.0f);
            if (i == shown)
            {
                g.setColour (st::Theme::get().bg4.overlaidWith (juce::Colours::white.withAlpha (0.02f)));
                g.fillRoundedRectangle (r, 6.0f);
                g.setColour (juce::Colours::white.withAlpha (0.12f));
                g.drawRoundedRectangle (r.reduced (0.5f), 5.5f, 1.0f);
            }
            text (g, modSourceName (srcEnv + i), r.getX() + 10.0f, 15.0f, 11.0f, i == shown ? white() : i == over ? ink() : quiet());
        }
    }
    void mouseMove (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const int i = tabAt (e.x);
        if (! e.mods.isPopupMenu()) { services.setShown ("env", i); return; }
        juce::PopupMenu m;
        addEnvelopeItems (m, services.getProcessor(), i, this);
        st::showMenu (m, this, {}, true);
    }
    /** What the menu of a tab does, without the menu: 10 x tab + which of its items. */
    void handleCommandMessage (int command) override
    {
        juce::PopupMenu m;
        addEnvelopeItems (m, services.getProcessor(), command / 10, this);
        int n = 0;
        for (juce::PopupMenu::MenuItemIterator it (m); it.next();)
            if (auto& item = it.getItem(); n++ == command % 10 && item.isEnabled && item.action) { const auto act = item.action; act(); return; }
    }
private:
    static constexpr int step = 81;
    Services& services;
    std::vector<std::unique_ptr<Socket>> sockets;
    int shown = -1;
    static int tabAt (int x) { return juce::jlimit (0, kNumEnvs - 1, x / step); }
};

/** Everything of one envelope: made anew when another one is shown. */
class EnvelopePage : public juce::Component
{
public:
    EnvelopePage (Services& s, int e) : picture (s, e)
    {
        setInterceptsMouseClicks (false, true);
        addAndMakeVisible (picture);
        picture.setBounds (8, 34, 314, 96);
        for (int i = attack; i <= release; ++i)
        {
            const auto id = ids::env (e, suffixes[i]);
            auto& d = *dials.emplace_back (i == sustain ? std::make_unique<SustainDial> (s, id) : std::make_unique<Dial> (s, id, names[i], envelope()));
            if (i != sustain) d.valueText = [v = s.getProcessor().apvts.getRawParameterValue (id)] { return timeText (v->load (std::memory_order_relaxed)); };
            d.setComponentID (id);
            d.setFace (26.0f);
            d.setShowsValue (true);
            addAndMakeVisible (d);
            d.centreAt (std::floor (38.0f + 63.5f * (float) i), 153.0f, i % 2 ? 61 : 60, 29.0f);     // (an odd width puts the middle on half a pixel)
        }
        dials[hold]->setTooltip ("How long the peak is held before the decay");
    }
    void tick (double dt) { picture.tick (dt); }
private:
    EnvelopeCurve picture;
    std::vector<std::unique_ptr<Dial>> dials;
};

class EnvelopePanel : public View
{
public:
    explicit EnvelopePanel (Services& s) : services (s), tabs (s)
    {
        setComponentID ("envelopes");
        setTitle ("Envelopes");
        addAndMakeVisible (tabs);
        tabs.setBounds (4, 3, 322, 23);
        follow();
    }
    void tick (double dt) override { follow(); page->tick (dt); }
    void paintStill (juce::Graphics& g) override
    {
        well (g, { 8.0f, 34.0f, 314.0f, 96.0f });
        grid (g, { 8.0f, 34.0f, 314.0f, 96.0f }, 12, 4);
    }
private:
    Services& services;
    EnvelopeTabs tabs;
    std::unique_ptr<EnvelopePage> page;
    int shown = -1;
    void follow()
    {
        const int now = juce::jlimit (0, kNumEnvs - 1, services.getShown ("env"));
        tabs.tick (now);
        if (now == shown) return;
        shown = now;
        page = std::make_unique<EnvelopePage> (services, now);
        page->setBounds (0, 0, 330, 206);
        addAndMakeVisible (*page, 0);
        services.getMods().refresh();
    }
};

}

std::unique_ptr<View> makeEnvelopePanel (Services& s) { return std::make_unique<EnvelopePanel> (s); }

} // namespace stsynth
