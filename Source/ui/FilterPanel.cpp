#include "ModBinder.h"
#include "Panels.h"
#include "../dsp/VoiceFilter.h"

namespace stsynth
{
using namespace style;

namespace
{

/** The filter's response, following the newest note. Drag it: sideways cutoff, up and down resonance; a double-click resets both. */
class FilterCurve : public juce::Component, public juce::SettableTooltipClient
{
public:
    FilterCurve (Services& s, int f)
        : services (s), proc (s.getProcessor()), filter (f), cutoff (proc.param (ids::filter (f, "cutoff"))), reso (proc.param (ids::filter (f, "reso"))),
          cutoffLink (cutoff, [] (float) {}, &proc.undoManager), resoLink (reso, [] (float) {}, &proc.undoManager)
    {
        setTitle ("Filter " + juce::String (f + 1) + " curve");
        setMouseCursor (juce::MouseCursor::DraggingHandCursor);
        setTooltip (juce::String ("Drag: cutoff and resonance. Wheel: resonance. Double-click or ") + st::platform::kCmdKey + "-click resets.");
        setComponentID (ids::filter (f, "curve"));
    }
    ~FilterCurve() override { finish(); }
    void tick()
    {
        const auto& values = proc.engine.feedback.values;
        const bool playing = proc.engine.feedback.newest.load (std::memory_order_relaxed) >= 0;
        auto live = [&] (target::FilterT t, juce::RangedAudioParameter& p)
        {
            const int i = target::filter (filter, t);
            return p.convertFrom0to1 (playing ? juce::jlimit (0.0f, 1.0f, values[(size_t) i].load (std::memory_order_relaxed)) : p.getValue());
        };
        State now;
        now.type = proc.getChoice (ids::filter (filter, "type"));
        now.on = proc.isOn (ids::filter (filter, "on"));
        now.cutoff = live (target::cutoff, cutoff);
        now.reso = live (target::reso, reso);
        now.mix = live (target::mix, proc.param (ids::filter (filter, "mix")));
        if (now == state) return;
        state = now;
        points.clear();
        const float w = (float) getWidth(), h = (float) getHeight();
        const int steps = juce::jmax (1, (FilterType) now.type == FilterType::vowel ? getWidth() : getWidth() / 2);     // the peaks of a vowel are a few pixels wide
        auto at = [&] (float x) { return juce::Point<float> (x, yOf (VoiceFilter::responseDb ((FilterType) now.type, now.cutoff, now.reso * 0.01f, now.mix * 0.01f, hzAt (x / w)), h)); };
        for (int i = 0; i <= steps; ++i) points.push_back (at (w * (float) i / (float) steps));
        if ((FilterType) now.type != FilterType::vowel)
        {
            // the tip of the peak, wherever it lies between two of them
            const float tip = juce::jlimit (0.0f, w, w * placeOf (now.cutoff));
            points.insert (std::upper_bound (points.begin(), points.end(), tip, [] (float x, const juce::Point<float>& p) { return x < p.x; }), at (tip));
        }
        else
        {
            // where its bands overlap they cancel in cuts a pixel wide, which say nothing about how it sounds
            const auto sharp = points;
            for (size_t i = 3; i + 3 < points.size(); ++i) points[i].y = (sharp[i - 3].y + 2.0f * sharp[i - 2].y + 3.0f * sharp[i - 1].y + 4.0f * sharp[i].y + 3.0f * sharp[i + 1].y + 2.0f * sharp[i + 2].y + sharp[i + 3].y) / 16.0f;
        }
        repaint();
    }
    void paint (juce::Graphics& g) override
    {
        if (points.empty()) return;
        juce::Path rounded;
        rounded.addRoundedRectangle (getLocalBounds().toFloat(), 7.0f);
        g.reduceClipRegion (rounded);
        const auto c = state.on ? ivory() : dim();
        const float h = (float) getHeight();
        curve (g, points, h, c, 4, 1.8f, 0.22f);
        const float x = (float) getWidth() * placeOf (state.cutoff);
        const juce::Point<float> at (juce::jlimit (7.0f, (float) getWidth() - 7.0f, x), juce::jlimit (7.0f, h - 7.0f, yOf (VoiceFilter::responseDb ((FilterType) state.type, state.cutoff, state.reso * 0.01f, state.mix * 0.01f, state.cutoff), h)));
        const auto mod = services.getMods().getDisplay (target::filter (filter, target::cutoff), cutoff.getValue());
        g.setColour ((mod.active ? mod.colour : c).withAlpha (isMouseOverOrDragging() ? 0.34f : 0.22f));
        g.fillEllipse (juce::Rectangle<float> (18.0f, 18.0f).withCentre (at));
        g.setColour (st::Theme::get().silkFace);
        g.fillEllipse (juce::Rectangle<float> (9.0f, 9.0f).withCentre (at));
        g.setColour (state.on ? white() : dim());
        g.drawEllipse (juce::Rectangle<float> (9.0f, 9.0f).withCentre (at), 1.8f);
    }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu()) { st::showParameterMenu (*this, cutoff, [this] { reset(); }); return; }
        if (e.mods.isCommandDown() || e.mods.isAltDown()) { reset(); return; }
        from = { cutoff.getValue(), reso.getValue() };
        path.begin (e);
        st::gesture::begin (cutoffLink, &proc.undoManager);
        resoLink.beginGesture();
        dragging = true;
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! dragging) return;
        const auto by = path.move (e);
        cutoffLink.setValueAsPartOfGesture (cutoff.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, from.x + by.x / (float) getWidth())));
        resoLink.setValueAsPartOfGesture (reso.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, from.y - by.y / (1.6f * (float) getHeight()))));
    }
    void mouseUp (const juce::MouseEvent&) override { finish(); }
    void mouseDoubleClick (const juce::MouseEvent& e) override { if (isPlain (e)) reset(); }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override { if (! dragging) turn.turn (reso, &proc.undoManager, e, w); }
private:
    struct State
    {
        int type = -1;
        bool on = false;
        float cutoff = 0.0f, reso = 0.0f, mix = 0.0f;
        bool operator== (const State& o) const
        {
            return type == o.type && on == o.on && juce::exactlyEqual (cutoff, o.cutoff) && juce::exactlyEqual (reso, o.reso) && juce::exactlyEqual (mix, o.mix);
        }
    };
    Services& services;
    StSynthProcessor& proc;
    const int filter;
    juce::RangedAudioParameter& cutoff;
    juce::RangedAudioParameter& reso;
    juce::ParameterAttachment cutoffLink, resoLink;
    State state;
    std::vector<juce::Point<float>> points;
    juce::Point<float> from;                // cutoff and resonance when the drag began, 0..1
    st::PointerTrail path;
    st::WheelTurn turn;
    bool dragging = false;

    void reset()
    {
        UndoStep now (proc, "Reset filter " + juce::String (filter + 1));
        now.set (cutoff, cutoff.getDefaultValue());
        now.set (reso, reso.getDefaultValue());
    }
    void finish()
    {
        if (! dragging) return;
        dragging = false;
        resoLink.endGesture();
        const bool onlyReso = juce::approximatelyEqual (cutoff.getValue(), from.x);
        st::gesture::end (onlyReso ? reso : cutoff, cutoffLink, &proc.undoManager);
    }
    static float hzAt (float place) { return 20.0f * std::pow (1000.0f, place); }
    static float placeOf (float hz) { return std::log (hz / 20.0f) / std::log (1000.0f); }
    static float yOf (float db, float h) { return juce::jmap (juce::jlimit (-54.0f, 30.0f, db), -54.0f, 30.0f, h + 2.0f, 4.0f); }
};

/** Lets a source into the filter, or takes it out: one letter, lit in the source's colour. */
class RouteChips : public juce::Component, public juce::SettableTooltipClient
{
public:
    RouteChips (Services& s, int f) : proc (s.getProcessor()), filter (f)
    {
        keepPicture (*this);
        setComponentID (ids::filter (f, "routes"));
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        setTooltip ("What goes into this filter");
        setTitle ("Filter " + juce::String (f + 1) + " inputs");
    }
    void tick() { if (const auto now = read(); now != lit) { lit = now; repaint(); } }
    void paint (juce::Graphics& g) override
    {
        const int over = isMouseOver() ? chipAt (getMouseXYRelative().x) : -1;
        for (int i = 0; i < 6; ++i)
        {
            const juce::Rectangle<float> r ((float) i * 38.6f, 0.0f, 36.5f, 17.0f);
            const bool on = (lit >> i) & 1;
            slot (g, r, over == i, on ? (i < 4 ? source (i) : ivory()) : juce::Colour());
            const auto name = i < 4 ? letter (i) : i == 4 ? juce::String ("Sub") : juce::String (filter == 0 ? "F2" : "F1");
            text (g, name, r.getCentreX(), r.getCentreY() + 3.6f, 10.0f, on || over == i ? white() : quiet(), Anchor::centre);
        }
    }
    void mouseMove (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const int i = chipAt (e.x);
        if (i < 0) return;
        const bool on = ! ((lit >> i) & 1);
        if (i == 5)
        {
            auto &own = proc.param (ids::filter (filter, "from")), &other = proc.param (ids::filter (1 - filter, "from"));
            UndoStep now (proc, own.getName (48) + "  " + own.getText (on ? 1.0f : 0.0f, 32));
            if (on) now.set (other, 0.0f);                                          // one behind the other, not in a circle
            now.set (own, on ? 1.0f : 0.0f);
            return;
        }
        const auto id = i < 4 ? ids::source (i, "route") : ids::sub ("route");
        const auto now = (Route) proc.getChoice (id);
        bool f1 = now == Route::filter1 || now == Route::both, f2 = now == Route::filter2 || now == Route::both;
        (filter == 0 ? f1 : f2) = on;
        setAsStep (proc, id, (float) (int) (f1 && f2 ? Route::both : f1 ? Route::filter1 : f2 ? Route::filter2 : Route::direct));
    }
private:
    StSynthProcessor& proc;
    const int filter;
    int lit = -1;
    static int chipAt (int x) { const int i = (int) ((float) x / 38.6f); return i < 6 ? i : -1; }
    int read() const
    {
        int bits = proc.isOn (ids::filter (filter, "from")) ? 32 : 0;
        for (int i = 0; i < 5; ++i)
        {
            const auto r = (Route) proc.getChoice (i < 4 ? ids::source (i, "route") : ids::sub ("route"));
            if (r == Route::both || r == (filter == 0 ? Route::filter1 : Route::filter2)) bits |= 1 << i;
        }
        return bits;
    }
};

class FilterPanel : public View
{
public:
    FilterPanel (Services& s, int f)
        : filter (f), on (s, ids::filter (f, "on"), ivory()), type (s, ids::filter (f, "type")), response (s, f), chips (s, f)
    {
        for (juce::Component* c : std::initializer_list<juce::Component*> { &on, &type, &response, &chips }) addAndMakeVisible (c);
        on.setBounds (6, 5, 18, 18);
        type.setBounds (82, 4, 156, 20);
        type.setColour (white());
        type.drawGlyph = [this] (juce::Graphics& g, juce::Point<float> at) { glyph (g, glyphOf ((FilterType) type.getIndex()), at, ivory()); };
        type.buildMenu = [] (juce::PopupMenu& m, const std::function<void (juce::PopupMenu&, int)>& add)
        {
            for (int i = 0; i < (int) FilterType::count; ++i)
            {
                if (i == (int) FilterType::high12 || i == (int) FilterType::combPlus) m.addSeparator();
                add (m, i);
            }
        };
        response.setBounds (8, 34, 230, 78);
        chips.setBounds (8, 118, 230, 17);
        static constexpr std::pair<const char*, const char*> dials[] = { { "cutoff", "Cutoff" }, { "reso", "Reso" }, { "drive", "Drive" }, { "mix", "Mix" }, { "keys", "Keys" } };
        float x = 30.0f;
        for (auto [id, caption] : dials)
        {
            auto& d = *knobs.emplace_back (std::make_unique<Dial> (s, ids::filter (f, id), caption, ivory()));
            addAndMakeVisible (d);
            d.centreAt (x, 163.0f);
            x += 46.5f;
        }
    }
    void tick (double) override { response.tick(); chips.tick(); }
    void paintStill (juce::Graphics& g) override
    {
        text (g, "Filter " + juce::String (filter + 1), 28.0f, 18.0f, 11.5f, white());
        well (g, { 8.0f, 34.0f, 230.0f, 78.0f }, 7.0f);
        grid (g, { 8.0f, 34.0f, 230.0f, 78.0f }, 8, 4);
    }
private:
    const int filter;
    Switch on;
    Drop type;
    FilterCurve response;
    RouteChips chips;
    std::vector<std::unique_ptr<Dial>> knobs;
};

}

std::unique_ptr<View> makeFilterPanel (Services& s, int filter) { return std::make_unique<FilterPanel> (s, filter); }

} // namespace stsynth
