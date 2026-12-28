#include "Panels.h"

namespace stsynth
{
using namespace style;

namespace
{

/** How hard a key has to be played: velocity from left to right, what comes of it upwards. Dragging bends the line towards the
    pointer; the dot is the newest note. */
class VelocityCurve : public Control
{
public:
    explicit VelocityCurve (Services& s) : Control (s.getProcessor().param (ids::voice ("curve")), s.getProcessor().undoManager), proc (s.getProcessor())
    {
        setComponentID ("velocityCurve");
        setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
        setTooltip ("Drag up or down: a softer or a harder touch. Right-click: how much of it reaches the level.");
        extendContextMenu = [this] (juce::PopupMenu& m) { addAmounts (m); };
    }
    bool isActive() const { return isMouseOver() || gestureActive; }
    void tick()
    {
        const auto& f = proc.engine.feedback;
        State now { param.convertFrom0to1 (normValue) * 0.01f, proc.getPlain (ids::voice ("vel")) * 0.01f, state.velocity };
        // the source is behind the curve already: back to the key
        if (f.newest.load (std::memory_order_relaxed) >= 0)
        {
            const float v = juce::jlimit (0.0f, 1.0f, f.sources[srcVelocity].load (std::memory_order_relaxed)), k = now.bend * 8.0f;
            now.velocity = std::abs (now.bend) < 0.001f ? v : std::log (1.0f + v * (std::exp (k) - 1.0f)) / k;
        }
        if (now == state) return;
        state = now;
        repaint();
    }
    void paint (juce::Graphics& g) override
    {
        std::vector<juce::Point<float>> line;
        auto at = [this] (float t) { return juce::Point<float> (4.0f + 40.0f * t, 44.0f - 40.0f * velocityCurve (t, state.bend)); };
        for (int i = 0; i <= 32; ++i) line.push_back (at ((float) i / 32.0f));
        curve (g, line, 46.0f, isActive() ? white() : ivory(), 3, 1.6f, 0.5f * state.amount);
        if (state.velocity < 0.0f) return;
        g.setColour (white());
        g.fillEllipse (juce::Rectangle<float> (6.0f, 6.0f).withCentre (at (state.velocity)));
    }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu()) { showContextMenu ({}); return; }
        if (e.mods.isCommandDown() || e.mods.isAltDown()) { resetToDefault(); return; }
        from = normValue;
        last = e.position.y;
        beginEdit();
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! gestureActive) return;
        from = juce::jlimit (0.0f, 1.0f, from + (e.position.y - last) / (e.mods.isShiftDown() ? 800.0f : 120.0f));
        last = e.position.y;
        setNormalisedDuringEdit (from);
    }
    void mouseUp (const juce::MouseEvent&) override { endEdit(); }
    void mouseDoubleClick (const juce::MouseEvent&) override { endEdit(); openValueEntry ({ 0, 14, 48, 20 }); }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override { if (! gestureActive) turn.move (param, -WheelTurn::amount (w) * 0.15f); }
private:
    struct State
    {
        float bend = -2.0f, amount = 0.0f, velocity = -1.0f;            // velocity < 0: nothing has been played yet
        bool operator== (const State& o) const { return juce::exactlyEqual (bend, o.bend) && juce::exactlyEqual (amount, o.amount) && juce::exactlyEqual (velocity, o.velocity); }
    };
    StSynthProcessor& proc;
    State state;
    float from = 0.0f, last = 0.0f;

    void addAmounts (juce::PopupMenu& m)
    {
        juce::PopupMenu amounts;
        const int now = juce::roundToInt (proc.getPlain (ids::voice ("vel")));
        for (int v : { 0, 20, 40, 60, 80, 100 })
            amounts.addItem (juce::String (v) + "%", true, v == now, [safe = juce::Component::SafePointer<VelocityCurve> (this), v] { if (safe != nullptr) setAsStep (safe->proc, ids::voice ("vel"), (float) v); });
        m.addSubMenu ("Velocity to level", amounts);
    }
};

/** "Velocity": the caption is a control, too, for how much of the velocity reaches the level. */
class VelocityAmount : public Control
{
public:
    explicit VelocityAmount (Services& s) : Control (s.getProcessor().param (ids::voice ("vel")), s.getProcessor().undoManager)
    {
        setComponentID ("velocityAmount");
        setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
        setTooltip ("Drag: how much the velocity moves the level");
    }
    /** What stands here while the curve above is held; empty: the caption. */
    void show (const juce::String& t) { if (t != other) { other = t; repaint(); } }
    void paint (juce::Graphics& g) override
    {
        const bool active = isMouseOver() || gestureActive;
        const auto t = other.isNotEmpty() ? other : active ? "Level " + param.getCurrentValueAsText() : juce::String ("Velocity");
        text (g, t, (float) getWidth() * 0.5f, 10.0f, 10.0f, active || other.isNotEmpty() ? white() : ink(), Anchor::centre, Weight::semibold, (float) getWidth());
    }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu()) { showContextMenu ({}); return; }
        if (e.mods.isCommandDown() || e.mods.isAltDown()) { resetToDefault(); return; }
        from = normValue;
        last = e.position.y;
        beginEdit();
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! gestureActive) return;
        from = juce::jlimit (0.0f, 1.0f, from - (e.position.y - last) / (e.mods.isShiftDown() ? 1200.0f : 160.0f));
        last = e.position.y;
        setNormalisedDuringEdit (from);
    }
    void mouseUp (const juce::MouseEvent&) override { endEdit(); repaint(); }
    void mouseDoubleClick (const juce::MouseEvent&) override { endEdit(); openValueEntry (getLocalBounds()); }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override { if (! gestureActive) turn.move (param, WheelTurn::amount (w) * 0.15f); }
private:
    juce::String other;
    float from = 0.0f, last = 0.0f;
};

/** A light for each voice there is, as bright as the voice is loud, and the count in words. */
class VoiceLights : public juce::Component
{
public:
    explicit VoiceLights (Services& s) : proc (s.getProcessor()) { keepPicture (*this); setInterceptsMouseClicks (false, false); }
    void tick()
    {
        const auto& f = proc.engine.feedback;
        State now;
        now.mono = proc.getChoice (ids::voice ("mode")) == 1;
        now.count = now.mono ? 1 : juce::jlimit (1, kMaxVoices, proc.getChoice (ids::voice ("voices")));
        std::array<int, kMaxVoices> late {};
        int waiting = 0;
        for (int i = 0; i < kMaxVoices; ++i)
        {
            const auto& v = f.voices[(size_t) i];
            if (! v.sounding.load (std::memory_order_relaxed)) continue;
            // 1..8: steps that can be told apart, so that a slow release does not draw every frame
            const int light = 1 + juce::jlimit (0, 7, juce::roundToInt (v.level.load (std::memory_order_relaxed) * 12.0f));
            if (i < now.count) now.light[(size_t) i] = light;
            else late[(size_t) waiting++] = light;              // from a time with more voices: shown where there is room
        }
        for (int i = 0; i < now.count && waiting > 0; ++i) if (now.light[(size_t) i] == 0) now.light[(size_t) i] = late[(size_t) --waiting];
        if (now == state) return;
        state = now;
        repaint();
    }
    void paint (juce::Graphics& g) override
    {
        int lit = 0;
        const float apart = juce::jmin (14.0f, 134.0f / (float) juce::jmax (1, state.count - 1)), y = 6.0f;
        for (int i = 0; i < state.count; ++i)
        {
            const float x = 7.0f + apart * (float) i;
            const int light = state.light[(size_t) i];
            lit += light > 0 ? 1 : 0;
            if (light > 0)
            {
                g.setColour (ivory().withAlpha (0.68f + 0.04f * (float) light));
                g.fillEllipse (juce::Rectangle<float> (7.2f, 7.2f).withCentre ({ x, y }));
                continue;
            }
            g.setColour (st::Theme::get().silkWell);
            g.fillEllipse (juce::Rectangle<float> (7.2f, 7.2f).withCentre ({ x, y }));
            g.setColour (dim().withAlpha (0.74f));
            g.drawEllipse (juce::Rectangle<float> (7.2f, 7.2f).withCentre ({ x, y }), 1.0f);
        }
        const auto words = state.mono ? juce::String ("Mono") : juce::String (lit) + " of " + juce::String (state.count) + (state.count == 1 ? " voice" : " voices");
        text (g, words, (float) getWidth(), 9.5f, 10.0f, quiet(), Anchor::right);
    }
private:
    struct State
    {
        bool mono = false;
        int count = 0;
        std::array<int, kMaxVoices> light {};
        bool operator== (const State&) const = default;
    };
    StSynthProcessor& proc;
    State state;
};

class VoicePanel : public View
{
public:
    explicit VoicePanel (Services& s)
        : legato (s, ids::voice ("legato"), ivory(), Switch::Look::slide), touch (s), amount (s), lights (s)
    {
        for (juce::Component* c : std::initializer_list<juce::Component*> { &legato, &touch, &amount, &lights }) addAndMakeVisible (c);
        legato.setComponentID ("legato");
        legato.setTooltip ("Mono: a note played before the last one is let go takes over its sound, and envelopes and LFOs run on. Mono and Poly: only such notes glide.");
        legato.setBounds (155, 7, 26, 17);
        touch.setBounds (188, 12, 48, 48);
        amount.setBounds (180, 64, 64, 14);
        lights.setBounds (8, 88, 228, 13);
        static constexpr std::tuple<const char*, const char*, const char*> dials[] = { { "glide", "Glide", "How long a note slides from the last one" },
            { "drift", "Drift", "Every voice a little out of tune and time, never the same twice" }, { "spread", "Spread", "Notes placed from left to right" } };
        float x = 29.0f;
        for (auto [id, caption, tip] : dials)
        {
            auto& d = *knobs.emplace_back (std::make_unique<Dial> (s, ids::voice (id), caption, ivory()));
            d.setComponentID (id);
            d.setTooltip (tip);
            addAndMakeVisible (d);
            d.centreAt (x, 47.0f, 48);
            x += 48.0f;
        }
    }
    void tick (double) override
    {
        touch.tick();
        amount.show (touch.isActive() ? touch.getParameter().getCurrentValueAsText() : juce::String());
        lights.tick();
    }
    void paintStill (juce::Graphics& g) override
    {
        text (g, "Voice", 12.0f, 19.0f, 11.5f, white());
        text (g, "Legato", 152.0f, 19.0f, 10.5f, quiet(), Anchor::right);
        well (g, { 188.0f, 12.0f, 48.0f, 48.0f }, 6.0f);
    }
private:
    Switch legato;
    VelocityCurve touch;
    VelocityAmount amount;
    VoiceLights lights;
    std::vector<std::unique_ptr<Dial>> knobs;
};

}

std::unique_ptr<View> makeVoicePanel (Services& s) { return std::make_unique<VoicePanel> (s); }

} // namespace stsynth
