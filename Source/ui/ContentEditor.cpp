#include "Panels.h"

/*  The editor behind the pencil of a source, by its type: a sound drawn as harmonics in up to eight frames (wavetable, spectral), or
    the recording with its start, end and loop (granular, sample). It follows the source when its type or its sound changes. */

namespace stsynth
{
using namespace style;

namespace
{

constexpr int kBodyWidth = 634, kBodyHeight = 312;
constexpr double kSendEvery = 1.0 / 15.0;           // s; what is being drawn is heard this often

bool isRecording (SourceType t) { return t == SourceType::granular || t == SourceType::sample; }

//==============================================================================
// Drawn sounds
constexpr int kHarmonics = 32, kMaxFrames = 8;
const juce::String kDrawn = "drawn:";
/** Levels of the harmonics, 0..1. */
using Frame = std::array<float, (size_t) kHarmonics>;
using Frames = std::vector<Frame>;

juce::String textOf (const Frames& frames)
{
    juce::StringArray rows;
    for (auto& f : frames)
    {
        size_t used = f.size();
        while (used > 1 && f[used - 1] < 0.0005f) --used;
        juce::StringArray levels;
        for (size_t h = 0; h < used; ++h) levels.add (f[h] < 0.0005f ? "0" : juce::String (f[h], 3).trimCharactersAtEnd ("0").trimCharactersAtEnd ("."));
        rows.add (levels.joinIntoString (","));
    }
    return kDrawn + rows.joinIntoString (";");
}
Frame onlyFundamental() { Frame f {}; f[0] = 1.0f; return f; }
Frames framesFrom (const juce::String& reference)
{
    Frames frames;
    for (auto& row : juce::StringArray::fromTokens (reference.fromFirstOccurrenceOf (kDrawn, false, false), ";", ""))
    {
        if (row.trim().isEmpty() || (int) frames.size() == kMaxFrames) continue;
        Frame f {};
        size_t h = 0;
        for (auto& v : juce::StringArray::fromTokens (row, ",", "")) if (h < f.size()) { const float level = v.getFloatValue(); f[h++] = std::isfinite (level) ? juce::jlimit (0.0f, 1.0f, level) : 0.0f; }
        frames.push_back (f);
    }
    if (frames.empty()) frames.push_back (onlyFundamental());
    return frames;
}
/** The loudest harmonic at 1; what cannot be heard beside it is gone. */
Frame normalised (Frame f)
{
    const float top = *std::max_element (f.begin(), f.end());
    if (top > 1.0e-6f) for (auto& v : f) { v /= top; if (v < 0.001f) v = 0.0f; }
    return f;
}
/** Something to start from: the first harmonics at up to eight places of what the source plays. */
Frames firstHarmonics (int numFrames, const std::function<Frame (int)>& at)
{
    Frames out;
    const int n = juce::jmin (kMaxFrames, numFrames);
    for (int i = 0; i < n; ++i) out.push_back (normalised (at (n > 1 ? juce::roundToInt ((float) i * (float) (numFrames - 1) / (float) (n - 1)) : 0)));
    if (out.empty()) out.push_back (onlyFundamental());
    return out;
}
Frames firstHarmonics (const Wavetable* t)
{
    static_assert (Wavetable::kSize == 1 << 11);
    st::dsp::RealFft fft (11);
    std::vector<float> re ((size_t) Wavetable::kSize / 2), im (re.size());
    return firstHarmonics (t != nullptr ? t->numFrames : 0, [&] (int i)
    {
        Frame f {};
        fft.forward (t->cycle (i, 0), re.data(), im.data());
        for (size_t h = 0; h < f.size(); ++h) f[h] = std::hypot (re[h + 1], im[h + 1]);
        return f;
    });
}
Frames firstHarmonics (const Spectrum* s)
{
    return firstHarmonics (s != nullptr ? s->numFrames : 0, [&] (int i) { Frame f {}; std::copy_n (s->frame (i), f.size(), f.begin()); return f; });
}

/** One cycle of a frame as a line of n + 1 points through `r`, its peak at the edge. */
std::vector<juce::Point<float>> cycleOf (const Frame& f, juce::Rectangle<float> r, int n)
{
    std::vector<float> y ((size_t) n + 1, 0.0f);
    float top = 1.0e-4f;
    for (size_t i = 0; i < y.size(); ++i)
    {
        for (size_t h = 0; h < f.size(); ++h) if (f[h] > 0.0f) y[i] += f[h] * std::sin (juce::MathConstants<float>::twoPi * (float) (h + 1) * (float) i / (float) n);
        top = juce::jmax (top, std::abs (y[i]));
    }
    std::vector<juce::Point<float>> line;
    for (size_t i = 0; i < y.size(); ++i) line.push_back ({ r.getX() + r.getWidth() * (float) i / (float) n, r.getCentreY() - 0.5f * r.getHeight() * y[i] / top });
    return line;
}

/** The frames as they are being drawn. They are read from what the source plays; nothing goes into the patch before something is
    changed, and then as one undo step per gesture. */
class DrawnSound : private juce::ChangeListener
{
public:
    DrawnSound (Services& s, int src) : proc (s.getProcessor()), source (src)
    {
        proc.patch.addChangeListener (this);
        proc.library.addChangeListener (this);
        follow();
    }
    ~DrawnSound() override
    {
        end();
        proc.patch.removeChangeListener (this);
        proc.library.removeChangeListener (this);
    }
    const Frames& getFrames() const noexcept { return frames; }
    int count() const noexcept               { return (int) frames.size(); }
    int getSelected() const noexcept         { return selected; }
    const Frame& getFrame() const noexcept   { return frames[(size_t) selected]; }
    bool isDrawn() const                     { return known.startsWith (kDrawn); }
    /** Goes up with everything there is to see. */
    int getVersion() const noexcept          { return version; }
    void select (int i) { i = juce::jlimit (0, count() - 1, i); if (i != selected) { selected = i; ++version; } }

    void begin (const juce::String& name) { end(); step = name; open = true; begun = false; }
    void set (Frames f, int nowSelected)
    {
        if (! open || f.empty()) return;            // (something else has come in between)
        if (f != frames) { frames = std::move (f); unsent = true; ++version; }
        select (nowSelected);
    }
    void setFrame (const Frame& f) { auto all = frames; all[(size_t) selected] = f; set (std::move (all), selected); }
    void end() { send(); open = false; }
    /** Undoes the last gesture, if it is still the last thing that was done. */
    void takeBack()
    {
        end();
        if (! begun || proc.undoManager.getUndoDescription() != step) return;
        begun = false;
        proc.undoLastStep();
        follow();
    }
    void edit (const juce::String& name, Frames f, int nowSelected) { begin (name); set (std::move (f), nowSelected); end(); }
    /** Changes the selected frame, or all of them. */
    void edit (const juce::String& name, bool all, const std::function<Frame (const Frame&)>& change)
    {
        auto f = frames;
        for (int i = 0; i < count(); ++i) if (all || i == selected) f[(size_t) i] = change (f[(size_t) i]);
        edit (name, std::move (f), selected);
    }
    void insert (int at, const Frame& f, const juce::String& name)
    {
        if (count() >= kMaxFrames) return;
        auto all = frames;
        all.insert (all.begin() + at, f);
        edit (name, std::move (all), at);
    }
    void duplicate() { insert (selected + 1, getFrame(), "Duplicate frame"); }
    void remove (int i)
    {
        if (count() < 2 || ! juce::isPositiveAndBelow (i, count())) return;
        auto all = frames;
        all.erase (all.begin() + i);
        edit ("Delete frame", std::move (all), selected > i || selected == count() - 1 ? selected - 1 : selected);
    }
    void move (int from, int to)
    {
        if (! juce::isPositiveAndBelow (from, count()) || ! juce::isPositiveAndBelow (to, count())) return;
        auto all = frames;
        const auto f = all[(size_t) from];
        all.erase (all.begin() + from);
        all.insert (all.begin() + to, f);
        edit ("Move frame", std::move (all), to);
    }
    void tick (double dt)
    {
        if (stale || (SourceType) proc.getChoice (ids::source (source, "type")) != type) follow();
        sinceSent += dt;
        if (unsent && sinceSent >= kSendEvery) send();
    }
private:
    StSynthProcessor& proc;
    const int source;
    SourceType type = SourceType::wavetable;
    Frames frames;
    int selected = 0, version = 0;
    juce::String known, step;                       // the reference that `frames` stand for; name of the gesture
    const void* origin = nullptr;                   // the factory sound or file they were taken from
    bool open = false, begun = false, unsent = false, stale = false;
    double sinceSent = 1.0;

    void changeListenerCallback (juce::ChangeBroadcaster*) override { stale = true; }
    void follow()
    {
        stale = false;
        const auto now = (SourceType) proc.getChoice (ids::source (source, "type"));
        if (isRecording (now)) return;
        const auto reference = Library::referenceOf (proc.patch.getContent (source), now);
        const auto data = proc.library.get (source);
        const bool drawn = reference.startsWith (kDrawn);
        const void* from = drawn ? nullptr : now == SourceType::spectral ? (const void*) data.spectrum.get() : (const void*) data.table.get();
        if (! frames.empty() && now == type && reference == known && from == origin) return;
        type = now;
        known = reference;
        origin = from;
        frames = drawn ? framesFrom (reference) : now == SourceType::spectral ? firstHarmonics (data.spectrum.get()) : firstHarmonics (data.table.get());
        selected = juce::jlimit (0, count() - 1, selected);
        open = unsent = false;
        ++version;
    }
    void send()
    {
        if (! unsent) return;
        unsent = false;
        sinceSent = 0.0;
        auto c = proc.patch.getContent (source);
        auto& reference = type == SourceType::spectral ? c.spectrum : c.table;
        if (reference != known) { stale = true; open = false; return; }         // a preset came in between: it stays as it is
        known = textOf (frames);
        origin = nullptr;
        if (reference == known) return;
        if (! begun) { proc.patch.beginStep (step); begun = true; }
        reference = known;
        proc.patch.setContent (source, c);
    }
};

//==============================================================================
struct StartShape { const char* name; Frame (*make)(); };
Frame made (const std::function<float (float)>& levelOf) { Frame f {}; for (size_t h = 0; h < f.size(); ++h) f[h] = levelOf ((float) (h + 1)); return normalised (f); }
float bump (float h, float centre, float width) { const float d = (h - centre) / width; return std::exp (-d * d); }
bool isOdd (float h) { return juce::roundToInt (h) % 2 == 1; }
const StartShape kShapes[] = {
    { "Sine",     [] { return onlyFundamental(); } },
    { "Triangle", [] { return made ([] (float h) { return isOdd (h) ? 1.0f / (h * h) : 0.0f; }); } },
    { "Saw",      [] { return made ([] (float h) { return 1.0f / h; }); } },
    { "Square",   [] { return made ([] (float h) { return isOdd (h) ? 1.0f / h : 0.0f; }); } },
    { "Pulse",    [] { return made ([] (float h) { return std::abs (std::sin (juce::MathConstants<float>::pi * h * 0.14f)) / h; }); } },       // 14 % wide
    { "Vowel",    [] { return made ([] (float h) { return 0.25f / h + bump (h, 5.0f, 1.6f) + 0.55f * bump (h, 9.0f, 1.7f) + 0.3f * bump (h, 20.0f, 2.6f); }); } },
    { "Organ",    [] { Frame f {}; for (auto [h, v] : { std::pair { 1, 1.0f }, { 2, 0.8f }, { 3, 0.6f }, { 4, 0.5f }, { 6, 0.3f }, { 8, 0.36f }, { 10, 0.12f }, { 12, 0.16f }, { 16, 0.2f } }) f[(size_t) h - 1] = v; return f; } },
    { "Random",   [] { return made ([] (float h) { const float r = juce::Random::getSystemRandom().nextFloat(); return r * r / std::pow (h, 0.6f); }); } } };

struct Tool { const char* name; const char* tip; Frame (*change) (const Frame&); };
const Tool kTools[] = {
    { "Normalise", "Raises the frame until its loudest harmonic is full", [] (const Frame& f) { return normalised (f); } },
    { "Smooth", "Evens out neighbouring harmonics", [] (const Frame& f)
        {
            Frame out {};
            for (size_t h = 0; h < f.size(); ++h) out[h] = 0.25f * f[h == 0 ? 0 : h - 1] + 0.5f * f[h] + 0.25f * f[juce::jmin (h + 1, f.size() - 1)];
            return out;
        } },
    { "Odd only", "Takes out harmonics 2, 4, 6 ...: hollow, like a square", [] (const Frame& f) { auto out = f; for (size_t h = 1; h < f.size(); h += 2) out[h] = 0.0f; return out; } },
    { "Clear", "Leaves only the fundamental", [] (const Frame&) { return onlyFundamental(); } } };

/** Levels are drawn by their square root, as the synth's level knobs read: quiet high harmonics stay in reach. */
float heightOf (float level) { return std::sqrt (juce::jlimit (0.0f, 1.0f, level)); }
/** "−7.5 dB", "off" */
juce::String levelText (float level)
{
    if (level <= 0.0f) return "off";
    const float db = juce::Decibels::gainToDecibels (level);
    return minus (juce::String (db < -0.05f ? db : 0.0f, 1)) + " dB";
}

std::optional<Frame>& copiedFrame() { static std::optional<Frame> f; return f; }

void showFrameMenu (DrawnSound& sound, juce::Component& c, std::function<void()> listen)
{
    juce::Component::SafePointer<juce::Component> safe (&c);
    auto then = [safe, &sound] (std::function<void (DrawnSound&)> f) { return [safe, &sound, f] { if (safe != nullptr) f (sound); }; };
    juce::PopupMenu m;
    m.addSectionHeader ("Frame " + juce::String (sound.getSelected() + 1));
    m.addItem ("Duplicate", sound.count() < kMaxFrames, false, then ([] (DrawnSound& s) { s.duplicate(); }));
    m.addItem ("Delete", sound.count() > 1, false, then ([] (DrawnSound& s) { s.remove (s.getSelected()); }));
    m.addSeparator();
    m.addItem ("Copy harmonics", then ([] (DrawnSound& s) { copiedFrame() = s.getFrame(); }));
    m.addItem ("Paste harmonics", copiedFrame().has_value(), false, then ([] (DrawnSound& s) { s.edit ("Paste harmonics", false, [] (const Frame&) { return *copiedFrame(); }); }));
    m.addSeparator();
    m.addItem ("Set Position to this frame", sound.count() > 1, false, [safe, listen] { if (safe != nullptr) listen(); });
    st::showMenu (m, &c, {}, true);
}

/** 32 bars to paint. */
class HarmonicBars : public View, public juce::SettableTooltipClient
{
public:
    HarmonicBars (DrawnSound& d, juce::Colour c) : sound (d), colour (c)
    {
        setComponentID ("bars");
        setTitle ("Harmonics");
        setMouseCursor (juce::MouseCursor::CrosshairCursor);
        setTooltip (juce::String ("Drag across to paint the harmonics. Shift draws a straight line, ") + st::platform::kCmdKey + "-click takes one out, double-click types its level.");
    }
    std::function<void()> onListen;                 // "Set Position to this frame"
    void tick (double) override { if (sound.getVersion() != seen) { seen = sound.getVersion(); repaint(); } }
    void paintStill (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        well (g, r);
        for (auto [db, name] : { std::pair { 0.0f, "0" }, { -6.0f, "-6" }, { -12.0f, "-12" }, { -24.0f, "-24" } })
        {
            const float y = yOf (juce::Decibels::decibelsToGain (db));
            g.setColour (juce::Colours::white.withAlpha (0.045f));
            g.fillRect (kLeft - 3.0f, y - 0.5f, r.getWidth() - kLeft - 7.0f, 1.0f);
            text (g, minus (name), kLeft - 8.0f, y + 3.0f, 8.5f, dim(), Anchor::right, Weight::medium);
        }
        for (int h : { 1, 2, 4, 8, 12, 16, 24, 32 }) text (g, juce::String (h), xOf (h - 1), r.getHeight() - 6.0f, 8.5f, dim(), Anchor::centre, Weight::medium);
        for (int h : { 8, 16, 24 }) { g.setColour (juce::Colours::white.withAlpha (0.05f)); g.fillRect (xOf (h) - step() * 0.5f - 0.5f, kTop, 1.0f, base() - kTop); }
    }
    void paintLive (juce::Graphics& g) override
    {
        const auto& f = sound.getFrame();
        if (hover >= 0) { g.setColour (juce::Colours::white.withAlpha (0.045f)); g.fillRect (xOf (hover) - step() * 0.5f, kTop - 4.0f, step(), base() - kTop + 4.0f); }
        g.setGradientFill (juce::ColourGradient (colour.withAlpha (0.95f), 0.0f, kTop, colour.withAlpha (0.42f), 0.0f, base(), false));
        for (int h = 0; h < kHarmonics; ++h)
            if (f[(size_t) h] > 0.0f) { const float y = juce::jmin (base() - 1.5f, yOf (f[(size_t) h])); g.fillRoundedRectangle (xOf (h) - 4.0f, y, 8.0f, base() - y, 1.5f); }
        for (int h = 0; h < kHarmonics; ++h)
        {
            const bool on = f[(size_t) h] > 0.0f;
            g.setColour (h == hover ? white() : on ? colour.interpolatedWith (juce::Colours::white, 0.55f) : dim().withAlpha (0.35f));
            g.fillRect (xOf (h) - 4.0f, on ? juce::jmin (base() - 1.5f, yOf (f[(size_t) h])) : base() - 1.0f, 8.0f, on ? 1.6f : 1.0f);
        }
        const float w = (float) getWidth() - 9.0f;
        if (hover < 0) { text (g, "Harmonics", w, 14.5f, 10.0f, quiet(), Anchor::right, Weight::medium); return; }
        const float level = f[(size_t) hover];
        text (g, levelText (level), w, 14.5f, 10.0f, white(), Anchor::right);
        text (g, "Harmonic " + juce::String (hover + 1), w - 48.0f, 14.5f, 10.0f, quiet(), Anchor::right, Weight::medium);
    }
    void mouseMove (const juce::MouseEvent& e) override { setHover (harmonicAt (e.position.x)); }
    void mouseExit (const juce::MouseEvent&) override { setHover (-1); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        painting = waiting = false;
        if (e.mods.isPopupMenu()) { showFrameMenu (sound, *this, onListen); return; }
        entry.close();
        from = last = e.position;
        waiting = e.getNumberOfClicks() > 1 && ! e.mods.isAnyModifierKeyDown();
        if (! waiting) begin (e);
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (waiting && e.position.getDistanceFrom (from) >= 3.0f) { waiting = false; begin (e); }
        else if (painting) stroke (e);
    }
    void mouseUp (const juce::MouseEvent&) override { waiting = false; if (painting) { painting = false; sound.end(); } }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (e.mods.isAnyModifierKeyDown()) return;
        const int h = harmonicAt (e.position.x);
        sound.takeBack();                                   // the first click has painted
        entry.open (*this, juce::Rectangle<int> (58, 18).withCentre ({ juce::jlimit (36, getWidth() - 36, juce::roundToInt (xOf (h))), 32 }),
                    levelText (before[(size_t) h]), [this, h] (const juce::String& typed)
        {
            const bool off = typed.containsIgnoreCase ("off") || typed.containsIgnoreCase ("inf");
            if (! off && ! typed.containsAnyOf ("0123456789")) return;
            sound.edit ("Harmonic " + juce::String (h + 1), false, [&] (const Frame& f) { auto out = f; out[(size_t) h] = off ? 0.0f : juce::jlimit (0.0f, 1.0f, juce::Decibels::decibelsToGain (st::params::parseDb (typed))); return out; });
        });
    }
private:
    static constexpr float kLeft = 28.0f, kTop = 24.0f;
    DrawnSound& sound;
    const juce::Colour colour;
    int seen = -1, hover = -1;
    bool painting = false, waiting = false;                 // waiting: a second press, which paints only if it moves
    Frame before {};                                        // when the last stroke began
    juce::Point<float> from, last;
    st::ValueEntry entry;

    float base() const { return (float) getHeight() - 18.0f; }
    float step() const { return ((float) getWidth() - kLeft - 8.0f) / (float) kHarmonics; }
    float xOf (int h) const { return kLeft + step() * ((float) h + 0.5f); }
    float yOf (float level) const { return base() - (base() - kTop) * heightOf (level); }
    int harmonicAt (float x) const { return juce::jlimit (0, kHarmonics - 1, (int) std::floor ((x - kLeft) / step())); }
    float levelAt (float y) const { const float t = juce::jlimit (0.0f, 1.0f, (base() - y) / (base() - kTop)); return t < 0.02f ? 0.0f : t * t; }
    void setHover (int h) { if (h != hover) { hover = h; repaint(); } }
    void begin (const juce::MouseEvent& e)
    {
        painting = true;
        before = sound.getFrame();
        sound.begin ("Draw harmonics");
        stroke (e);
    }
    /** Every harmonic between two points gets the level of the line there. */
    void draw (Frame& f, juce::Point<float> a, juce::Point<float> b, bool erase) const
    {
        const int i = harmonicAt (a.x), k = harmonicAt (b.x);
        for (int h = juce::jmin (i, k); h <= juce::jmax (i, k); ++h)
        {
            const float t = i == k ? 1.0f : juce::jlimit (0.0f, 1.0f, (xOf (h) - a.x) / (b.x - a.x));
            f[(size_t) h] = erase ? 0.0f : levelAt (a.y + (b.y - a.y) * t);
        }
    }
    void stroke (const juce::MouseEvent& e)
    {
        const bool straight = e.mods.isShiftDown();
        auto f = straight ? before : sound.getFrame();
        draw (f, straight ? from : last, e.position, e.mods.isCommandDown() || e.mods.isAltDown());
        last = e.position;
        hover = harmonicAt (e.position.x);
        sound.setFrame (f);
        repaint();
    }
};

/** What the harmonics of the selected frame add up to. */
class CycleCurve : public View
{
public:
    CycleCurve (DrawnSound& d, juce::Colour c) : sound (d), colour (c) { setComponentID ("cycle"); setInterceptsMouseClicks (false, false); }
    void tick (double) override { if (sound.getVersion() != seen) { seen = sound.getVersion(); repaint(); } }
    void paintStill (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        well (g, r);
        grid (g, r, 8, 4);
    }
    void paintLive (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (10.0f, 0.0f).withTop (30.0f).withBottom ((float) getHeight() - 16.0f);
        const auto p = cycleOf (sound.getFrame(), r, 160);
        const auto line = lineThrough (p);
        const float middle = r.getCentreY();
        auto area = line;
        area.lineTo (r.getRight(), middle);
        area.lineTo (r.getX(), middle);
        area.closeSubPath();
        g.setColour (colour.withAlpha (0.14f));
        g.fillPath (area);
        for (int i = 1; i <= 3; ++i)
        {
            const float k = 1.0f - 0.25f * (float) i;
            g.setColour (colour.withAlpha (0.4f - 0.08f * (float) i));
            g.strokePath (line, juce::PathStrokeType (0.8f, juce::PathStrokeType::curved), juce::AffineTransform (1.0f, 0.0f, 0.0f, 0.0f, k, middle * (1.0f - k)));
        }
        g.setColour (colour);
        g.strokePath (line, juce::PathStrokeType (1.9f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        captioned (g, "Frame", juce::String (sound.getSelected() + 1) + " / " + juce::String (sound.count()), 9.0f, 14.5f, 10.0f, white());
    }
private:
    DrawnSound& sound;
    const juce::Colour colour;
    int seen = -1;
};

/** The frames as small cycles. A click selects, dragging sorts, the empty place at the end adds one. */
class FrameRow : public juce::Component, public juce::SettableTooltipClient
{
public:
    static constexpr int kTile = 74, kStep = 80;
    FrameRow (DrawnSound& d, juce::Colour c) : sound (d), colour (c)
    {
        setComponentID ("frames");
        setTitle ("Frames");
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        setTooltip ("Click to draw a frame, drag to move it, double-click to let Position go there");
        for (size_t i = 0; i < places.size(); ++i) places[i] = (float) i;
    }
    std::function<void()> onListen;
    void tick (double dt)
    {
        keepHold();
        bool moving = false;
        for (int i = 0; i < sound.count(); ++i)
        {
            if (i == dragged) continue;
            auto& p = places[(size_t) i];
            const float aim = (float) placeOf (i), next = std::abs (aim - p) < 0.004f ? aim : p + (aim - p) * (1.0f - std::exp (-(float) dt * 22.0f));
            if (! juce::exactlyEqual (next, p)) { p = next; moving = true; }
        }
        if (moving || sound.getVersion() != seen) { seen = sound.getVersion(); repaint(); }
    }
    void paint (juce::Graphics& g) override
    {
        keepHold();
        for (int i = 0; i < sound.count(); ++i) if (i != dragged) drawTile (g, i);
        if (const int n = sound.count(); n < kMaxFrames)
        {
            const juce::Rectangle<float> r ((float) (n * kStep), 0.0f, (float) kTile, (float) getHeight());
            juce::Path edge, dashes;
            edge.addRoundedRectangle (r.reduced (0.5f), 6.0f);
            const float pattern[] = { 3.0f, 3.0f };
            juce::PathStrokeType (1.0f).createDashedStroke (dashes, edge, pattern, 2);
            g.setColour (hover == n ? white().withAlpha (0.6f) : dim().withAlpha (0.5f));
            g.fillPath (dashes);
            st::icons::draw (g, st::icons::Icon::plus, juce::Rectangle<float> (13.0f, 13.0f).withCentre (r.getCentre()), hover == n ? white() : quiet(), 1.4f);
        }
        if (dragged >= 0) drawTile (g, dragged);
    }
    void mouseMove (const juce::MouseEvent& e) override { setHover (tileAt (e.position)); }
    void mouseExit (const juce::MouseEvent&) override { setHover (-1); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const int i = tileAt (e.position);
        pressed = dragged = -1;
        if (e.getNumberOfClicks() < 2) justAdded = false;
        if (i < 0) return;
        if (i == sound.count()) { if (! e.mods.isPopupMenu()) { sound.insert (i, onlyFundamental(), "Add frame"); places[(size_t) i] = (float) i; justAdded = true; } return; }
        sound.select (i);
        repaint();
        if (e.mods.isPopupMenu()) { showFrameMenu (sound, *this, onListen); return; }
        pressed = i;
        pressedAt = e.position.x;
        whenPressed = sound.getFrames();
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        keepHold();
        if (pressed < 0 || (dragged < 0 && std::abs (e.position.x - pressedAt) < 5.0f)) return;
        dragged = pressed;
        places[(size_t) dragged] = juce::jlimit (0.0f, (float) (sound.count() - 1), (float) pressed + (e.position.x - pressedAt) / (float) kStep);
        target = juce::roundToInt (places[(size_t) dragged]);
        repaint();
    }
    void mouseUp (const juce::MouseEvent&) override
    {
        keepHold();
        if (dragged >= 0)
        {
            auto from = places;                     // the pictures go on from where they are
            for (int i = 0; i < sound.count(); ++i) if (i != dragged) places[(size_t) placeOf (i)] = from[(size_t) i];
            places[(size_t) target] = from[(size_t) dragged];
            const int was = dragged;
            dragged = -1;
            if (target != was) sound.move (was, target);
        }
        dragged = pressed = -1;
        repaint();
    }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (std::exchange (justAdded, false)) return;               // two clicks on the plus: the second one met the new frame
        if (const int i = tileAt (e.position); i >= 0 && i < sound.count() && ! e.mods.isPopupMenu() && onListen) onListen();
    }
private:
    DrawnSound& sound;
    const juce::Colour colour;
    int seen = -1, hover = -1, pressed = -1, dragged = -1, target = 0;
    bool justAdded = false;
    Frames whenPressed;
    float pressedAt = 0.0f;
    std::array<float, (size_t) kMaxFrames> places {};           // where each frame is drawn, in tiles: gliding

    /** Other frames under the hand (Delete, undo, a preset): what was held is no longer there. */
    void keepHold() { if (pressed >= 0 && sound.getFrames() != whenPressed) pressed = dragged = -1; }
    /** Where a frame belongs while another one is held over the row. */
    int placeOf (int i) const { return dragged < 0 || i == dragged ? i : i > dragged && i <= target ? i - 1 : i < dragged && i >= target ? i + 1 : i; }
    int tileAt (juce::Point<float> p) const
    {
        const int i = (int) (p.x / (float) kStep);
        return p.x >= 0.0f && p.x - (float) (i * kStep) < (float) kTile && i <= juce::jmin (sound.count(), kMaxFrames - 1) ? i : -1;
    }
    void setHover (int i) { if (i != hover) { hover = i; repaint(); } }
    void drawTile (juce::Graphics& g, int i) const
    {
        const juce::Rectangle<float> r (places[(size_t) i] * (float) kStep, 0.0f, (float) kTile, (float) getHeight());
        const bool on = i == sound.getSelected(), over = i == hover || i == dragged;
        slot (g, r, over, on ? colour : juce::Colour(), 6.0f);
        const auto line = cycleOf (sound.getFrames()[(size_t) i], r.reduced (9.0f, 0.0f).withTop (15.0f).withBottom (r.getBottom() - 7.0f), 72);
        g.setColour (on ? white() : colour.withAlpha (over ? 1.0f : 0.8f));
        g.strokePath (lineThrough (line), juce::PathStrokeType (1.3f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        text (g, juce::String (i + 1), r.getX() + 7.0f, 11.5f, 8.5f, on ? white() : quiet());
    }
};

/** Position under the frames: where the knob stands and where the notes that sound read. */
class PositionTrack : public Control
{
public:
    PositionTrack (Services& s, int src, DrawnSound& d, juce::Colour c)
        : Control (s.getProcessor().param (ids::source (src, "pos")), s.getProcessor().undoManager), proc (s.getProcessor()), source (src), sound (d), colour (c)
    {
        setComponentID ("position");
        setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
        setTooltip ("Position: walks from the first frame to the last");
    }
    void tick()
    {
        std::array<int, (size_t) kMaxVoices> now {};
        for (size_t v = 0; v < now.size(); ++v)
        {
            const auto& voice = proc.engine.feedback.voices[v];
            now[v] = voice.sounding.load (std::memory_order_relaxed) ? juce::roundToInt (2.0f * xOf (voice.position[(size_t) source].load (std::memory_order_relaxed))) : -1;
        }
        if (now != live || sound.count() != frames) { live = now; frames = sound.count(); repaint(); }
    }
    void paint (juce::Graphics& g) override
    {
        const bool used = frames > 1, over = isMouseOver() || gestureActive;
        const float y = (float) getHeight() * 0.5f;
        g.setColour (juce::Colour (0xff0c0b0e));
        g.fillRoundedRectangle (xOf (0.0f) - 2.0f, y - 1.5f, juce::jmax (4.0f, xOf (1.0f) - xOf (0.0f) + 4.0f), 3.0f, 1.5f);
        if (! used) return;
        const float x = xOf (normValue);
        g.setColour (colour.withAlpha (0.75f));
        g.fillRoundedRectangle (xOf (0.0f) - 2.0f, y - 1.5f, x - xOf (0.0f) + 4.0f, 3.0f, 1.5f);
        for (int i = 0; i < frames; ++i) { g.setColour (white().withAlpha (0.3f)); g.fillRect (xOf ((float) i / (float) (frames - 1)) - 0.5f, y - 3.0f, 1.0f, 6.0f); }
        for (int v : live) if (v >= 0) liveDot (g, { 0.5f * (float) v, y }, colour, 0.8f, 2.4f);
        g.setColour (over ? white() : ink());
        g.fillRoundedRectangle (x - 2.5f, y - 5.5f, 5.0f, 11.0f, 2.5f);
    }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu()) { showContextMenu ({}); return; }
        if (e.mods.isCommandDown() || e.mods.isAltDown()) { resetToDefault(); return; }
        if (frames < 2) return;
        beginEdit();
        // beside the cap: it comes to the pointer first
        grabbed = std::abs (e.position.x - xOf (normValue)) < 7.0f ? xOf (normValue) : e.position.x;
        trail.begin (e);
        mouseDrag (e);
    }
    void mouseDrag (const juce::MouseEvent& e) override { if (gestureActive) setNormalisedDuringEdit (juce::jlimit (0.0f, 1.0f, (grabbed + trail.move (e).x - xOf (0.0f)) / (xOf (1.0f) - xOf (0.0f)))); }
    void mouseUp (const juce::MouseEvent&) override { endEdit(); }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override { if (frames > 1) turnWheel (param, e, w); }
    void mouseDoubleClick (const juce::MouseEvent&) override { endEdit(); openValueEntry (getLocalBounds().withSizeKeepingCentre (60, getHeight()).withX (juce::jlimit (0, getWidth() - 60, juce::roundToInt (xOf (normValue)) - 30))); }
    /** Goes to where the selected frame is read alone. */
    void listen() { if (sound.count() > 1) setNormalisedAsGesture ((float) sound.getSelected() / (float) (sound.count() - 1)); }
private:
    StSynthProcessor& proc;
    const int source;
    DrawnSound& sound;
    const juce::Colour colour;
    std::array<int, (size_t) kMaxVoices> live {};               // half pixels, -1 = silent
    int frames = 0;
    st::PointerTrail trail;
    float grabbed = 0.0f;                                       // where the cap was when the drag began
    /** Under the middle of the frame that is read. */
    float xOf (float position) const { return (float) FrameRow::kTile * 0.5f + position * (float) (FrameRow::kStep * juce::jmax (0, sound.count() - 1)); }
};

/** What stands in the popover for a type; the keys go through it. */
struct Body : public View { virtual bool key (const juce::KeyPress&) { return false; } };

class DrawnBody : public Body
{
public:
    DrawnBody (Services& s, int src)
        : sound (s, src), bars (sound, style::source (src)), cycle (sound, style::source (src)), row (sound, style::source (src)),
          position (s, src, sound, style::source (src)),
          copy ("Duplicate", [this] { sound.duplicate(); }), remove ("Delete", [this] { sound.remove (sound.getSelected()); }),
          keys (s, ids::source (src, "keys"), -1, "Follow keys", style::source (src)), note (s, ids::source (src, "root"), "Note")
    {
        bars.setBounds (0, 0, 442, 166);
        cycle.setBounds (450, 0, 184, 166);
        copy.setBounds (508, 174, 68, 16);
        remove.setBounds (580, 174, 54, 16);
        row.setBounds (0, 195, kBodyWidth, 48);
        position.setBounds (0, 245, kBodyWidth, 16);
        copy.setEm (10.0f); remove.setEm (10.0f);
        copy.setComponentID ("duplicate"); remove.setComponentID ("delete");
        for (juce::Component* c : std::initializer_list<juce::Component*> { &bars, &cycle, &row, &position, &copy, &remove }) addAndMakeVisible (c);
        keys.setBounds (kBodyWidth - 78, 292, 78, 20);
        note.setBounds (kBodyWidth - 78 - 6 - 74, 292, 74, 20);
        keys.setComponentID ("keys"); note.setComponentID ("root");
        keys.setTooltip ("On: the keys play it higher and lower. Off: every key plays the same note.");
        note.setTooltip ("The note that every key plays. Octave, Semi, Fine and Coarse still move it.");
        note.textFor = [] (float v) { return signs (theory::noteName (juce::roundToInt (v))); };
        addAndMakeVisible (keys);
        addChildComponent (note);
        bars.onListen = row.onListen = [this] { position.listen(); };

        int x = kChips;
        for (auto& shape : kShapes)
        {
            auto& c = chip (shape.name, x, 268, [this, &shape] { sound.edit ("Shape: " + juce::String (shape.name), juce::ModifierKeys::currentModifiers.isShiftDown(), [&] (const Frame&) { return shape.make(); }); });
            c.setTooltip ("Starts the frame from this shape. Shift-click: all frames.");
            x += kChipStep;
        }
        x = kChips;
        for (auto& tool : kTools)
        {
            auto& c = chip (tool.name, x, 292, [this, &tool] { sound.edit (tool.name, juce::ModifierKeys::currentModifiers.isShiftDown(), tool.change); });
            c.setTooltip (juce::String (tool.tip) + ". Shift-click: all frames.");
            x += kChipStep;
        }
    }
    void tick (double dt) override
    {
        sound.tick (dt);
        bars.tick (dt);
        cycle.tick (dt);
        row.tick (dt);
        position.tick();
        if (note.isVisible() == keys.isOn()) note.setVisible (! keys.isOn());
        if (sound.isDrawn() != drawn) { drawn = sound.isDrawn(); repaint (0, 172, kBodyWidth, 20); }
    }
    void paintStill (juce::Graphics& g) override
    {
        text (g, "Frames", 0.0f, 186.0f, 11.0f, white());
        text (g, "Shape", 0.0f, 281.8f, 10.5f, quiet());
        text (g, "Tools", 0.0f, 305.8f, 10.5f, quiet());
    }
    void paintLive (juce::Graphics& g) override
    {
        text (g, drawn ? "Position walks from the first to the last. Shift-click a shape or tool to change all of them." : "The first 32 harmonics of what it plays. A stroke makes them your own.",
              46.0f, 186.0f, 10.0f, quiet(), Anchor::left, Weight::medium, 456.0f);
    }
    bool key (const juce::KeyPress& k) override
    {
        if (k == juce::KeyPress::deleteKey || k == juce::KeyPress::backspaceKey) { sound.remove (sound.getSelected()); return true; }
        if (k == juce::KeyPress ('d', juce::ModifierKeys::commandModifier, 0)) { sound.duplicate(); return true; }
        if (k == juce::KeyPress::leftKey || k == juce::KeyPress::rightKey) { sound.select (sound.getSelected() + (k == juce::KeyPress::leftKey ? -1 : 1)); return true; }
        return false;
    }
private:
    static constexpr int kChips = 48, kChipStep = 73;
    DrawnSound sound;
    HarmonicBars bars;
    CycleCurve cycle;
    FrameRow row;
    PositionTrack position;
    Chip copy, remove;
    ParamChip keys;
    NumberSlot note;
    std::vector<std::unique_ptr<Chip>> chips;
    bool drawn = false;
    Chip& chip (const juce::String& name, int x, int y, std::function<void()> press)
    {
        auto& c = *chips.emplace_back (std::make_unique<Chip> (name, std::move (press)));
        c.setComponentID (name);
        c.setBounds (x, y, 69 + (x == kChips + 7 * kChipStep ? 6 : 0), 20);
        addAndMakeVisible (c);
        return c;
    }
};

//==============================================================================
// Recordings

/** "0.250 s" */
juce::String secondsText (double s) { return juce::String (s, s < 100.0 ? 3 : 2) + " s"; }

/** Start, end and loop of a recording, each 0..1 of its length. They stay in order: start, loop, end. Grains know only the start
    (where they are taken from) and how far around it they are strewn. */
class Places
{
public:
    enum Which { start, loopStart, loopEnd, end, spray, numPlaces };
    Places (Services& s, int src) : proc (s.getProcessor()), source (src)
    {
        static constexpr const char* id[] = { "pos", "lstart", "lend", "end", "spray" };
        for (size_t i = 0; i < links.size(); ++i) { params[i] = &proc.param (ids::source (src, id[i])); links[i] = std::make_unique<juce::ParameterAttachment> (*params[i], [] (float) {}, &proc.undoManager); }
    }
    ~Places() { finish(); }
    juce::UndoManager& getUndoManager() const { return proc.undoManager; }
    bool isGranular() const { return (SourceType) proc.getChoice (ids::source (source, "type")) == SourceType::granular; }
    bool loops() const { return ! isGranular() && (Loop) proc.getChoice (ids::source (source, "loop")) != Loop::off; }
    /** How far to each side of the start grains are taken: the engine's own curve. */
    float reach() const { return 0.5f * get (spray) * get (spray); }
    static float sprayFor (float reach) { return std::sqrt (2.0f * juce::jlimit (0.0f, 0.5f, reach)); }
    float get (Which w) const { return params[(size_t) w]->getValue(); }
    juce::RangedAudioParameter& param (Which w) const { return *params[(size_t) w]; }
    /** As near to `v` as the others allow. While nothing loops, the loop is in nobody's way. */
    float limited (Which w, float v) const
    {
        const bool loop = loops();
        float lo = 0.0f, hi = 1.0f;
        if (! isGranular()) switch (w)
        {
            case start:     hi = loop ? get (loopStart) : get (end) - kGap; break;
            case loopStart: lo = get (start); hi = get (loopEnd) - kGap; break;
            case loopEnd:   lo = get (loopStart) + kGap; hi = get (end); break;
            case end:       lo = loop ? get (loopEnd) : get (start) + kGap; break;
            case spray: case numPlaces: break;
        }
        return juce::jmax (0.0f, juce::jmin (1.0f, juce::jmax (lo, juce::jmin (juce::jmax (lo, hi), v))));
    }
    void begin (Which w) { finish(); st::gesture::begin (*links[(size_t) w], &proc.undoManager); held[(size_t) w] = true; }
    void move (Which w, float v) { if (held[(size_t) w]) put (w, limited (w, v)); }
    void set (Which w, float v) { st::gesture::set (*params[(size_t) w], *links[(size_t) w], &proc.undoManager, limited (w, v)); }
    void reset (Which w) { set (w, params[(size_t) w]->getDefaultValue()); }
    /** Both ends of the loop at once: one step. */
    void beginLoop() { begin (loopStart); links[loopEnd]->beginGesture(); held[loopEnd] = true; loopFrom = { get (loopStart), get (loopEnd) }; }
    void moveLoop (float by)
    {
        if (! held[loopStart] || ! held[loopEnd]) return;
        by = juce::jlimit (juce::jmin (0.0f, get (start) - loopFrom.getStart()), juce::jmax (0.0f, get (end) - loopFrom.getEnd()), by);
        put (loopStart, loopFrom.getStart() + by);
        put (loopEnd, loopFrom.getEnd() + by);
    }
    void finish()
    {
        if (held[loopStart] && held[loopEnd]) { links[loopEnd]->endGesture(); held[loopEnd] = false; }
        for (size_t i = 0; i < held.size(); ++i) if (held[i]) { held[i] = false; st::gesture::end (*params[i], *links[i], &proc.undoManager); }
    }
private:
    static constexpr float kGap = 0.0005f;
    StSynthProcessor& proc;
    const int source;
    std::array<juce::RangedAudioParameter*, (size_t) numPlaces> params {};
    std::array<std::unique_ptr<juce::ParameterAttachment>, (size_t) numPlaces> links;
    std::array<bool, (size_t) numPlaces> held {};
    juce::Range<float> loopFrom;
    void put (Which w, float v) { links[(size_t) w]->setValueAsPartOfGesture (params[(size_t) w]->convertFrom0to1 (v)); }
};

/** Lowest and highest sample of a stretch. */
struct Peak
{
    float low = 1.0e9f, high = -1.0e9f;
    void add (const Peak& o) noexcept { low = juce::jmin (low, o.low); high = juce::jmax (high, o.high); }
};
/** The peaks of any stretch of a recording, both channels together. */
class Peaks
{
public:
    explicit Peaks (std::shared_ptr<const SampleData> s) : sample (std::move (s))
    {
        blocks.resize ((size_t) (length() / kBlock));
        for (size_t i = 0; i < blocks.size(); ++i) blocks[i] = scan ((int) i * kBlock, kBlock);
        const auto all = over (0, length());
        loudest = juce::jmax (0.02f, -all.low, all.high);
    }
    const SampleData* get() const noexcept { return sample.get(); }
    int length() const noexcept { return sample != nullptr ? sample->length() : 0; }
    double seconds() const noexcept { return sample != nullptr ? (double) length() / sample->sampleRate : 0.0; }
    float getLoudest() const noexcept { return loudest; }
    /** At least one sample. */
    Peak over (int from, int to) const
    {
        from = juce::jlimit (0, juce::jmax (0, length() - 1), from);
        to = juce::jlimit (juce::jmin (length(), from + 1), length(), to);
        const int a = (from + kBlock - 1) / kBlock, b = to / kBlock;
        if (b <= a) return scan (from, to - from);
        auto p = scan (from, a * kBlock - from);
        p.add (scan (b * kBlock, to - b * kBlock));
        for (int i = a; i < b; ++i) p.add (blocks[(size_t) i]);
        return p;
    }
private:
    static constexpr int kBlock = 128;
    std::shared_ptr<const SampleData> sample;
    std::vector<Peak> blocks;
    float loudest = 1.0f;
    Peak scan (int from, int n) const
    {
        Peak p;
        if (n > 0)
            for (int c = 0; c < sample->audio.getNumChannels(); ++c)
            {
                const auto r = juce::FloatVectorOperations::findMinAndMax (sample->audio.getReadPointer (c, from), n);
                p.add ({ r.getStart(), r.getEnd() });
            }
        return p;
    }
};

/** The part of the recording that is shown, 0..1 of its length. */
struct Window
{
    double from = 0.0, span = 1.0;
    bool operator== (const Window& o) const noexcept { return juce::exactlyEqual (from, o.from) && juce::exactlyEqual (span, o.span); }
    bool isAll() const noexcept { return span > 0.999; }
    void place (double newFrom, double newSpan, double least) { span = juce::jlimit (juce::jmin (1.0, least), 1.0, newSpan); from = juce::jlimit (0.0, 1.0 - span, newFrom); }
};

/** The waveform in `r`, its loudest sample at the edge. */
void paintWave (juce::Graphics& g, const Peaks& peaks, const Window& window, juce::Rectangle<float> r, juce::Colour c, float lineWidth)
{
    const double length = peaks.length(), first = window.from * length, perPixel = window.span * length / r.getWidth();
    if (length < 1.0) return;
    const float middle = r.getCentreY(), half = 0.5f * r.getHeight() / peaks.getLoudest();
    std::vector<juce::Point<float>> high, low;
    if (perPixel < 3.0)                                         // near enough to see the samples themselves
    {
        for (int i = juce::jmax (0, (int) first - 1); i < peaks.length() && (double) i < first + window.span * length + 2.0; ++i)
        {
            const auto p = peaks.over (i, i + 1);
            high.push_back ({ r.getX() + (float) (((double) i - first) / perPixel), middle - half * 0.5f * (p.low + p.high) });
        }
        g.setColour (c);
        g.strokePath (lineThrough (high), juce::PathStrokeType (1.4f, juce::PathStrokeType::curved));
        return;
    }
    for (int x = 0; x <= (int) r.getWidth(); ++x)
    {
        const auto p = peaks.over ((int) (first + perPixel * x), (int) (first + perPixel * (x + 1)) + 1);      // (one more: the columns touch)
        high.push_back ({ r.getX() + (float) x, middle - half * p.high });
        low.push_back ({ r.getX() + (float) x, middle - half * p.low });
    }
    auto area = lineThrough (high);
    for (auto p = low.rbegin(); p != low.rend(); ++p) area.lineTo (*p);
    area.closeSubPath();
    g.setColour (c.withAlpha (0.32f));
    g.fillPath (area);
    g.setColour (c);
    g.strokePath (lineThrough (high), juce::PathStrokeType (lineWidth, juce::PathStrokeType::curved));
    g.strokePath (lineThrough (low), juce::PathStrokeType (lineWidth, juce::PathStrokeType::curved));
}

/** The recording, large: handles, loop, and where the sounding notes read. */
class WaveView : public View, public juce::SettableTooltipClient
{
public:
    WaveView (Services& s, int src, Places& p, Window& w, juce::Colour c) : proc (s.getProcessor()), source (src), places (p), window (w), colour (c)
    {
        setComponentID ("wave");
        setTitle ("Recording");
       #if JUCE_LINUX                                       // knows no pinch
        setTooltip ("Drag the handles. The wheel zooms, double-click shows everything or types the place of a handle.");
       #else
        setTooltip ("Drag the handles. Wheel or pinch zooms, double-click shows everything or types the place of a handle.");
       #endif
    }
    std::function<void()> onWindow;                 // the shown part has changed
    void setPeaks (const Peaks* p) { peaks = p; stillChanged(); }
    void windowChanged() { stillChanged(); }
    /** Shown in place of a recording that is not there. */
    void setMessage (const juce::String& m, bool isProblem) { if (m != message || isProblem != problem) { message = m; problem = isProblem; repaint(); } }

    void tick (double) override
    {
        State now;
        for (size_t i = 0; i < now.place.size(); ++i) now.place[i] = places.get ((Places::Which) i);
        now.loop = places.loops();
        now.granular = places.isGranular();
        if (now != state) { state = now; repaint(); }

        std::array<int, (size_t) kMaxVoices> lines {};
        for (size_t v = 0; v < lines.size(); ++v)
        {
            const auto& voice = proc.engine.feedback.voices[v];
            lines[v] = -1;
            if (peaks == nullptr || ! voice.sounding.load (std::memory_order_relaxed)) continue;
            const float x = xOf (voice.position[(size_t) source].load (std::memory_order_relaxed));
            if (x >= 0.0f && x <= (float) getWidth()) lines[v] = juce::roundToInt (2.0f * x);
        }
        for (size_t v = 0; v < lines.size(); ++v)
            if (lines[v] != reading[v]) for (int x : { lines[v], reading[v] }) if (x >= 0) repaint (x / 2 - 5, 0, 11, getHeight());
        reading = lines;
    }
    void paintStill (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        well (g, r);
        if (peaks == nullptr || peaks->length() == 0) return;
        clipToWell (g);
        // a line every so often, at a round number of seconds
        const double shown = peaks->seconds() * window.span, first = peaks->seconds() * window.from;
        double each = 1.0e-4;
        for (int i = 0; shown / each > 9.0; ++i) each *= i % 3 == 1 ? 2.5 : 2.0;
        for (double t = std::ceil (first / each) * each; t < first + shown; t += each)
        {
            const float x = (float) ((t - first) / shown) * r.getWidth();
            g.setColour (juce::Colours::white.withAlpha (0.05f));
            g.fillRect (x - 0.5f, 3.0f, 1.0f, r.getHeight() - 6.0f);
            const bool seconds = each >= 0.099, whole = each >= (seconds ? 0.99 : 0.00099);
            const double value = seconds ? t : t * 1000.0;
            const auto time = (whole ? juce::String (juce::roundToInt (value)) : juce::String (value, 1)) + (seconds ? " s" : " ms");
            if (x > 1.0f && x + style::width (time, 8.5f) < r.getWidth() - 8.0f) text (g, time, x + 4.0f, r.getHeight() - 5.0f, 8.5f, dim(), Anchor::left, Weight::medium);
        }
        paintWave (g, *peaks, window, waveArea(), colour, window.span * peaks->length() / r.getWidth() < 200.0 ? 1.1f : 0.9f);
    }
    void paintLive (juce::Graphics& g) override
    {
        const float w = (float) getWidth(), h = (float) getHeight();
        if (peaks == nullptr || peaks->length() == 0)
        {
            text (g, shortened (message, 12.0f, w - 40.0f), w * 0.5f, h * 0.5f - (problem ? 4.0f : -4.0f), 12.0f, problem ? st::Theme::get().danger : quiet(), Anchor::centre, Weight::semibold, w - 40.0f);
            if (problem) text (g, "Load another file, or choose a sound above", w * 0.5f, h * 0.5f + 15.0f, 10.5f, quiet(), Anchor::centre, Weight::medium);
            return;
        }
        const float foot = h - 15.0f;                           // lines end above the row of times
        const juce::Graphics::ScopedSaveState saved (g);
        clipToWell (g);
        if (! state.granular)
        {
            const float a = xOf (state.place[Places::start]), b = xOf (state.place[Places::end]);
            g.setColour (juce::Colour (0xff0c0b0e).withAlpha (0.68f));
            if (a > 0.0f) g.fillRect (0.0f, 0.0f, a, h);
            if (b < w) g.fillRect (b, 0.0f, w - b, h);
        }
        if (state.loop || state.granular)                       // what goes round, or where the grains come from
        {
            const float l = xOf (regionFrom()), m = xOf (regionTo());
            const auto bar = regionBar();
            const bool both = over == Places::spray;
            g.setColour (colour.withAlpha (0.12f));
            g.fillRect (l, 0.0f, m - l, h);
            g.setColour (colour.withAlpha (over == kRegion ? 0.5f : 0.34f));
            g.fillRect (bar);
            if (bar.getWidth() > (state.granular ? 74.0f : 38.0f)) text (g, state.granular ? "Spray" : "Loop", juce::jmax (0.0f, l) + 8.0f, bar.getCentreY() + 3.2f, 8.5f, white());
            for (auto [x, lit, side] : { std::tuple { l, both || over == Places::loopStart, 0.0f }, { m, both || over == Places::loopEnd, -4.0f } })
            {
                g.setColour (lit ? white() : colour);
                g.fillRect (x - 0.5f, 0.0f, 1.0f, foot);
                g.fillRoundedRectangle (x + side, bar.getY(), 4.0f, bar.getHeight(), 1.5f);
            }
        }
        for (auto which : { Places::end, Places::start })
        {
            if (state.granular && which == Places::end) continue;
            const float x = xOf (state.place[(size_t) which]);
            const auto flag = flagOf (which);
            g.setColour (white().withAlpha (over == which ? 1.0f : 0.8f));
            g.fillRect (x - 0.6f, 0.0f, 1.2f, foot);
            g.setColour (over == which ? white() : ivory());
            g.fillRoundedRectangle (flag, 3.0f);
            text (g, nameOf (which), flag.getCentreX(), flag.getCentreY() + 3.2f, 8.5f, st::Theme::get().silkFace, Anchor::centre);
        }
        for (int x : reading)
            if (x >= 0)
            {
                g.setColour (white().withAlpha (0.16f));
                g.fillRect (0.5f * (float) x - 2.5f, 0.0f, 5.0f, foot);
                g.setColour (white());
                g.fillRect (0.5f * (float) x - 0.6f, 0.0f, 1.2f, foot);
            }
    }
    void mouseMove (const juce::MouseEvent& e) override { setOver (partAt (e.position)); }
    void mouseExit (const juce::MouseEvent&) override { setOver (kNothing); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        entry.close();
        drag = kNothing;
        if (peaks == nullptr) return;
        const int part = partAt (e.position);
        setOver (part);
        if (e.mods.isPopupMenu()) { showMenu (part); return; }
        downAt = e.position.x;
        trail.begin (e);
        if (part >= 0 && (e.mods.isCommandDown() || e.mods.isAltDown())) { places.reset ((Places::Which) part); return; }
        drag = part == kRegion && state.granular ? (int) Places::start : part;
        if (drag == kRegion) places.beginLoop();
        else if (part == Places::spray) places.begin (Places::spray);
        else if (drag >= 0) { grab = downAt - xOf (places.get ((Places::Which) drag)); places.begin ((Places::Which) drag); }
        else windowFrom = window.from;
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (peaks == nullptr) return;
        const float way = trail.move (e).x;
        if (drag == kRegion) places.moveLoop ((float) (way / (float) getWidth() * window.span));
        else if (drag == Places::spray) places.move (Places::spray, Places::sprayFor (std::abs (placeAt (downAt + way) - places.get (Places::start))));
        else if (drag >= 0) places.move ((Places::Which) drag, placeAt (downAt + way - grab));
        else if (! window.isAll()) show (windowFrom - (e.position.x - downAt) / (float) getWidth() * window.span, window.span);
    }
    void mouseUp (const juce::MouseEvent&) override { places.finish(); drag = kNothing; }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (peaks == nullptr || e.mods.isAnyModifierKeyDown()) return;
        if (const int part = partAt (e.position); part >= 0) { if (part != Places::spray) type ((Places::Which) part); return; }
        if (! window.isAll()) { show (0.0, 1.0); return; }
        const double a = state.granular ? regionFrom() : state.place[Places::start], b = state.granular ? regionTo() : state.place[Places::end], room = 0.02 * (b - a);
        show (a - room, juce::jmax (0.02, b - a) + 2.0 * room);
    }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        if (std::abs (w.deltaX) > std::abs (w.deltaY)) show (window.from - w.deltaX * 0.8 * window.span, window.span);
        else zoom (std::exp (-2.0 * w.deltaY), e.position.x);
    }
    void mouseMagnify (const juce::MouseEvent& e, float scale) override { if (scale > 0.0f) zoom (1.0 / scale, e.position.x); }
    void show (double from, double span)
    {
        if (peaks == nullptr) return;
        const auto before = window;
        window.place (from, span, 48.0 / juce::jmax (1, peaks->length()));
        if (window != before) { windowChanged(); if (onWindow) onWindow(); }
    }
private:
    static constexpr int kNothing = -2, kRegion = -1;           // parts of the picture; 0.. = Places::Which
    struct State
    {
        std::array<float, (size_t) Places::numPlaces> place {};
        bool loop = false, granular = false;
        bool operator== (const State&) const = default;
    };
    StSynthProcessor& proc;
    const int source;
    Places& places;
    Window& window;
    const juce::Colour colour;
    const Peaks* peaks = nullptr;
    juce::String message;
    bool problem = false;
    State state;
    std::array<int, (size_t) kMaxVoices> reading { -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 };      // half pixels
    int over = kNothing, drag = kNothing;
    float downAt = 0.0f, grab = 0.0f;
    st::PointerTrail trail;
    double windowFrom = 0.0;
    st::ValueEntry entry;

    juce::Rectangle<float> waveArea() const { return getLocalBounds().toFloat().withTop (26.0f).withBottom ((float) getHeight() - 36.0f); }
    void clipToWell (juce::Graphics& g) const { juce::Path p; p.addRoundedRectangle (getLocalBounds().toFloat(), 8.0f); g.reduceClipRegion (p); }
    float xOf (float place) const { return (float) (((double) place - window.from) / window.span) * (float) getWidth(); }
    float placeAt (float x) const { return (float) (window.from + (double) x / (double) getWidth() * window.span); }
    juce::String nameOf (Places::Which w) const { return w == Places::end ? "End" : state.granular ? "Scan" : "Start"; }
    juce::Rectangle<float> flagOf (Places::Which w) const
    {
        const float x = xOf (state.place[(size_t) w]), width = style::width (nameOf (w), 8.5f) + 9.0f;
        return { w == Places::end ? x - width : x, 5.0f, width, 13.0f };
    }
    /** The loop, or the part that grains are taken from. */
    float regionFrom() const { return state.granular ? juce::jmax (0.0f, state.place[Places::start] - 0.5f * state.place[Places::spray] * state.place[Places::spray]) : state.place[Places::loopStart]; }
    float regionTo() const { return state.granular ? juce::jmin (1.0f, state.place[Places::start] + 0.5f * state.place[Places::spray] * state.place[Places::spray]) : state.place[Places::loopEnd]; }
    juce::Rectangle<float> regionBar() const
    {
        const float a = xOf (regionFrom()), b = xOf (regionTo());
        return { a, (float) getHeight() - 30.0f, juce::jmax (1.0f, b - a), 12.0f };
    }
    int partAt (juce::Point<float> p) const
    {
        if (peaks == nullptr) return kNothing;
        for (auto w : { Places::start, Places::end }) if (! (state.granular && w == Places::end) && flagOf (w).expanded (1.0f).contains (p)) return w;
        const bool low = p.y > (float) getHeight() * 0.6f;      // where two lines lie together, the region's are taken below
        int best = kNothing;
        float nearest = 6.0f;
        auto offer = [&] (int part, float place, bool ofRegion)
        {
            const float d = std::abs (xOf (place) - p.x) + (ofRegion == low ? 0.0f : 2.5f);
            if (d < nearest) { nearest = d; best = part; }
        };
        offer (Places::start, state.place[Places::start], false);
        if (! state.granular) offer (Places::end, state.place[Places::end], false);
        if (state.granular || state.loop)
        {
            offer (state.granular ? Places::spray : Places::loopStart, regionFrom(), true);
            offer (state.granular ? Places::spray : Places::loopEnd, regionTo(), true);
        }
        return best == kNothing && (state.granular || state.loop) && regionBar().contains (p) ? kRegion : best;
    }
    void setOver (int part)
    {
        if (drag != kNothing) return;
        setMouseCursor (part >= 0 ? juce::MouseCursor::LeftRightResizeCursor : part == kRegion || ! window.isAll() ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
        if (part != over) { over = part; repaint(); }
    }
    void zoom (double factor, float x)
    {
        const double span = juce::jlimit (0.0, 1.0, window.span * factor), at = window.from + (double) x / getWidth() * window.span;
        show (at - (double) x / getWidth() * span, span);
    }
    void type (Places::Which w)
    {
        const int x = juce::jlimit (34, getWidth() - 34, juce::roundToInt (xOf (places.get (w))));
        entry.open (*this, juce::Rectangle<int> (64, 18).withCentre ({ x, 32 }), secondsText (places.get (w) * peaks->seconds()), [this, w] (const juce::String& t)
        {
            if (peaks == nullptr) return;
            if (const auto v = readPlace (t, peaks->seconds())) places.set (w, *v);
        });
    }
    void showMenu (int part)
    {
        juce::Component::SafePointer<WaveView> safe (this);
        juce::PopupMenu m;
        if (part >= 0)
        {
            const auto w = (Places::Which) part;
            m.addSectionHeader (places.param (w).getName (64));
            if (w != Places::spray) m.addItem ("Enter value...", [safe, w] { if (safe != nullptr && safe->peaks != nullptr) safe->type (w); });
            m.addItem ("Reset to default", [safe, w] { if (safe != nullptr) safe->places.reset (w); });
            m.addSeparator();
        }
        m.addItem ("Show all", ! window.isAll(), false, [safe] { if (safe != nullptr) safe->show (0.0, 1.0); });
        m.addItem (state.granular ? "Zoom to the grains" : "Zoom to the loop", state.loop || state.granular, false, [safe]
        {
            if (safe == nullptr) return;
            const double a = safe->regionFrom(), b = safe->regionTo();
            safe->show (a - 0.05 * (b - a), juce::jmax (0.01, 1.1 * (b - a)));
        });
        st::showMenu (m, this, {}, true);
    }
public:
    /** "0.25", "0.25 s", "250 ms" or "12 %" -> 0..1 of the length. */
    static std::optional<float> readPlace (const juce::String& typed, double seconds)
    {
        const auto t = st::params::plainNumbers (typed);
        if (! t.containsAnyOf ("0123456789")) return {};
        const double v = t.getDoubleValue();
        if (typed.containsChar ('%')) return (float) juce::jlimit (0.0, 1.0, v * 0.01);
        return (float) juce::jlimit (0.0, 1.0, v * (typed.containsIgnoreCase ("ms") ? 0.001 : 1.0) / juce::jmax (0.001, seconds));
    }
};

/** All of the recording in a strip, with the part that is shown above: drag it along. */
class Overview : public View, public juce::SettableTooltipClient
{
public:
    Overview (WaveView& w, Window& win, juce::Colour c) : wave (w), window (win), colour (c)
    {
        setComponentID ("overview");
        setTitle ("The whole recording");
        setTooltip ("The whole recording. Drag to move what is shown above.");
    }
    void setPeaks (const Peaks* p) { peaks = p; stillChanged(); }
    void tick (double) override {}
    void paintStill (juce::Graphics& g) override
    {
        well (g, getLocalBounds().toFloat(), 5.0f);
        if (peaks != nullptr) paintWave (g, *peaks, {}, getLocalBounds().toFloat().reduced (1.0f, 3.0f), colour.withAlpha (0.7f), 0.7f);
    }
    void paintLive (juce::Graphics& g) override
    {
        setMouseCursor (window.isAll() ? juce::MouseCursor::NormalCursor : juce::MouseCursor::DraggingHandCursor);
        if (window.isAll() || peaks == nullptr) return;
        const auto r = getLocalBounds().toFloat();
        const auto lit = r.withX ((float) window.from * r.getWidth()).withWidth (juce::jmax (6.0f, (float) window.span * r.getWidth()));
        g.setColour (juce::Colour (0xff0c0b0e).withAlpha (0.6f));
        juce::Path shade;
        shade.addRoundedRectangle (r, 5.0f);
        shade.addRoundedRectangle (lit, 4.0f);
        shade.setUsingNonZeroWinding (false);
        g.fillPath (shade);
        g.setColour (white().withAlpha (isMouseOverOrDragging() ? 0.9f : 0.6f));
        g.drawRoundedRectangle (lit.reduced (0.5f), 4.0f, 1.0f);
    }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const double at = e.position.x / (double) getWidth();
        grab = at >= window.from && at <= window.from + window.span ? at - window.from : 0.5 * window.span;
        mouseDrag (e);
    }
    void mouseDrag (const juce::MouseEvent& e) override { if (! window.isAll()) wave.show (e.position.x / (double) getWidth() - grab, window.span); }
    void mouseDoubleClick (const juce::MouseEvent&) override { wave.show (0.0, 1.0); }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override { wave.show (window.from - (w.deltaX + w.deltaY) * 0.3, window.span); }
private:
    WaveView& wave;
    Window& window;
    const juce::Colour colour;
    const Peaks* peaks = nullptr;
    double grab = 0.0;
};

/** "Loop start   0.600 s": the same places as numbers. */
class PlaceSlot : public juce::Component, public juce::SettableTooltipClient
{
public:
    PlaceSlot (Places& p, Places::Which w, const juce::String& c) : places (p), which (w), caption (c), turn (p.getUndoManager())
    {
        setComponentID (c);
        setTitle (p.param (w).getName (64));
        setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
    }
    void setCaption (const juce::String& c) { if (c != caption) { caption = c; repaint(); } }
    void tick (double length)
    {
        const float now = places.get (which);
        const bool on = (which != Places::loopStart && which != Places::loopEnd) || places.loops();
        if (juce::exactlyEqual (now, shown) && on == active && juce::exactlyEqual (length, seconds)) return;
        shown = now; active = on; seconds = length;
        repaint();
    }
    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        slot (g, r, isMouseOver (true) || dragging, {}, 5.0f);
        text (g, caption, 8.0f, r.getCentreY() + 3.8f, 10.0f, active ? quiet() : dim(), Anchor::left, Weight::medium);
        text (g, seconds > 0.0 ? secondsText (shown * seconds) : juce::String (shown * 100.0f, 1) + "%", r.getRight() - 7.0f, r.getCentreY() + 3.8f, 10.5f, active ? white() : dim(), Anchor::right);
    }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        entry.close();
        if (e.mods.isPopupMenu())
        {
            juce::Component::SafePointer<PlaceSlot> safe (this);
            juce::PopupMenu m;
            m.addSectionHeader (places.param (which).getName (64));
            m.addItem ("Enter value...", [safe] { if (safe != nullptr) safe->type(); });
            m.addItem ("Reset to default", [safe] { if (safe != nullptr) safe->places.reset (safe->which); });
            st::showMenu (m, this, {}, true);
            return;
        }
        if (e.mods.isCommandDown() || e.mods.isAltDown()) { places.reset (which); return; }
        value = places.get (which);
        drag.begin (*this, e, value, st::feel::travel);
        dragging = true;
        places.begin (which);
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! dragging) return;
        drag.move (e);
        places.move (which, value = places.limited (which, value + drag.getLastStep()));
    }
    void mouseUp (const juce::MouseEvent& e) override { if (dragging) { dragging = false; places.finish(); repaint(); } drag.end (e); }
    void mouseDoubleClick (const juce::MouseEvent& e) override { if (! e.mods.isAnyModifierKeyDown()) type(); }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        const float steps = st::feel::wheelSteps (e, w);
        if (! dragging && ! juce::exactlyEqual (steps, 0.0f)) turn.set (places.param (which), places.limited (which, st::feel::wheelTarget (places.param (which), places.get (which), steps)));
    }
private:
    Places& places;
    const Places::Which which;
    juce::String caption;
    WheelTurn turn;
    st::ValueDrag drag;
    float shown = -1.0f, value = 0.0f;
    double seconds = 0.0;
    bool active = true, dragging = false;
    st::ValueEntry entry;
    void type()
    {
        entry.open (*this, getLocalBounds(), seconds > 0.0 ? secondsText (places.get (which) * seconds) : juce::String (places.get (which) * 100.0f, 1) + "%",
                    [this] (const juce::String& t) { if (const auto v = WaveView::readPlace (t, seconds > 0.0 ? seconds : 100.0)) places.set (which, *v); });
    }
};

class RecordingBody : public Body, private juce::ChangeListener
{
public:
    RecordingBody (Services& s, int src)
        : proc (s.getProcessor()), source (src), places (s, src), wave (s, src, places, window, style::source (src)), overview (wave, window, style::source (src)),
          loopOff (s, ids::source (src, "loop"), (int) Loop::off, "Off", style::source (src)), loopOn (s, ids::source (src, "loop"), (int) Loop::forward, "Loop", style::source (src)),
          loopPong (s, ids::source (src, "loop"), (int) Loop::pingPong, "Ping-pong", style::source (src)),
          reverse (s, ids::source (src, "reverse"), -1, "Reverse", style::source (src)), keys (s, ids::source (src, "keys"), -1, "Follow keys", style::source (src)),
          root (s, ids::source (src, "root"), "Root"), size (s, ids::source (src, "size"), "Size"), grains (s, ids::source (src, "grains"), "Grains"), spray (s, ids::source (src, "spray"), "Spray"), found ({}, [this] { setAsStep (proc, ids::source (source, "root"), (float) foundRoot); }),
          slots { PlaceSlot { places, Places::start, "Start" }, PlaceSlot { places, Places::loopStart, "Loop start" }, PlaceSlot { places, Places::loopEnd, "Loop end" }, PlaceSlot { places, Places::end, "End" } }
    {
        wave.setBounds (0, 0, kBodyWidth, 220);
        overview.setBounds (0, 226, kBodyWidth, 22);
        loopOff.setBounds (36, 260, 38, 20);
        loopOn.setBounds (78, 260, 46, 20);
        loopPong.setBounds (128, 260, 68, 20);
        size.setBounds (120, 290, 114, 20);
        grains.setBounds (240, 290, 114, 20);
        spray.setBounds (360, 290, 114, 20);
        int x = 0;
        for (auto& f : slots) { f.setBounds (x, 290, 114, 20); x += 120; addAndMakeVisible (f); }
        loopOn.setComponentID ("loopOn"); reverse.setComponentID ("reverse"); keys.setComponentID ("keys"); root.setComponentID ("root"); found.setComponentID ("found");
        loopOff.setTooltip ("Plays once, up to the end");
        loopOn.setTooltip ("Goes round between the loop's ends while the key is held");
        loopPong.setTooltip ("Runs to the loop's end and back while the key is held");
        reverse.setTooltip ("Plays from the end to the start");
        keys.setTooltip ("On: the keys play it higher and lower. Off: every key plays it as it was recorded.");
        root.setTooltip ("The key that plays it as it was recorded");
        found.setTooltip ("The note that was found in the recording: click to make it the root");
        size.setTooltip ("How long each grain lasts");
        grains.setTooltip ("How many grains sound at once");
        spray.setTooltip ("How far around Scan the grains are taken, and how unevenly");
        size.setComponentID ("size"); grains.setComponentID ("grains"); spray.setComponentID ("spray");
        for (auto* c : { &size, &grains, &spray }) addChildComponent (c);
        root.textFor = [] (float v) { return signs (theory::noteName (juce::roundToInt (v))); };
        for (juce::Component* c : std::initializer_list<juce::Component*> { &wave, &overview, &loopOff, &loopOn, &loopPong, &reverse, &keys, &root }) addAndMakeVisible (c);
        addChildComponent (found);
        wave.onWindow = [this] { overview.repaint(); };
        proc.library.addChangeListener (this);
        proc.patch.addChangeListener (this);
        look();
    }
    ~RecordingBody() override
    {
        proc.library.removeChangeListener (this);
        proc.patch.removeChangeListener (this);
    }
    void tick (double dt) override
    {
        const auto now = (SourceType) proc.getChoice (ids::source (source, "type"));
        if (stale || now != type) look();
        wave.tick (dt);
        for (auto& f : slots) f.tick (peaks != nullptr ? peaks->seconds() : 0.0);
        const bool suggest = foundRoot >= 0 && foundRoot != proc.getChoice (ids::source (source, "root"));
        if (suggest != found.isVisible()) found.setVisible (suggest);
    }
    void paintStill (juce::Graphics& g) override { text (g, type == SourceType::granular ? "Grains" : "Loop", 0.0f, 273.8f, 10.5f, quiet()); }
    void paintLive (juce::Graphics& g) override { text (g, about, (float) kBodyWidth, 303.8f, 10.0f, quiet(), Anchor::right, Weight::medium, 150.0f); }
private:
    StSynthProcessor& proc;
    const int source;
    SourceType type = SourceType::sample;
    Places places;
    Window window;
    std::unique_ptr<Peaks> peaks;
    WaveView wave;
    Overview overview;
    ParamChip loopOff, loopOn, loopPong, reverse, keys;
    NumberSlot root, size, grains, spray;
    Chip found;
    std::array<PlaceSlot, 4> slots;
    juce::String about;
    int foundRoot = -1;
    bool stale = false;

    void changeListenerCallback (juce::ChangeBroadcaster*) override { stale = true; }
    /** A loop and an end mean nothing to grains: their own settings stand there instead. */
    void arrange()
    {
        const bool granular = type == SourceType::granular;
        slots[Places::start].setCaption (granular ? "Scan" : "Start");
        for (auto* c : { &loopOff, &loopOn, &loopPong }) c->setVisible (! granular);
        for (auto w : { Places::loopStart, Places::loopEnd, Places::end }) slots[(size_t) w].setVisible (! granular);
        for (auto* c : { &size, &grains, &spray }) c->setVisible (granular);
        int x = granular ? 46 : 212;
        for (auto [c, w, gap] : std::initializer_list<std::tuple<juce::Component*, int, int>> { { &reverse, 62, 4 }, { &keys, 78, 16 }, { &root, 82, 6 }, { &found, 78, 0 } }) { c->setBounds (x, 260, w, 20); x += w + gap; }
        stillChanged();
    }
    /** Takes what the library has now. */
    void look()
    {
        stale = false;
        type = (SourceType) proc.getChoice (ids::source (source, "type"));
        arrange();
        const auto problem = proc.library.getProblem (source, type);
        wave.setMessage (problem.isNotEmpty() ? problem : juce::String ("Loading..."), problem.isNotEmpty());
        const auto sample = proc.library.get (source).sample;
        if (sample.get() == (peaks != nullptr ? peaks->get() : nullptr)) return;
        wave.setPeaks (nullptr);
        overview.setPeaks (nullptr);
        peaks = sample != nullptr ? std::make_unique<Peaks> (sample) : nullptr;
        window = {};
        wave.setPeaks (peaks.get());
        overview.setPeaks (peaks.get());
        about = {};
        foundRoot = -1;
        if (sample != nullptr)
        {
            about = juce::String (peaks->seconds(), 2) + " s, " + juce::String (sample->sampleRate * 0.001, 1).trimCharactersAtEnd ("0").trimCharactersAtEnd (".") + " kHz, " + (sample->audio.getNumChannels() > 1 ? "stereo" : "mono");
            foundRoot = sample->root;
            found.setText ("Found " + signs (theory::noteName (foundRoot)));
        }
        repaint();
    }
};

//==============================================================================
class ContentEditor : public st::Popover, public Ticking, public juce::FileDragAndDropTarget
{
public:
    ContentEditor (Services& s, int src)
        : Popover ("Source " + letter (src)), services (s), proc (s.getProcessor()), source (src),
          type (s, ids::source (src, "type")), sound (s, src), load ("Load file...", [this] { services.browse (source, typeNow()); })
    {
        setComponentID ("contentEditor");
        juce::Component::setTitle ("Sound of source " + letter (src));
        setTint (style::source (src));
        type.setColour (white());
        type.drawGlyph = [this] (juce::Graphics& g, juce::Point<float> at) { glyph (g, glyphOf (typeNow()), at, style::source (source)); };
        load.setComponentID ("load");
        load.setTooltip ("Any recording. For a wavetable it is cut into cycles.");
        for (juce::Component* c : std::initializer_list<juce::Component*> { &type, &sound, &load }) addAndMakeVisible (c);
        change();
    }
    void tick (double dt) override
    {
        if (typeNow() != shown) change();
        sound.tick();
        body->tick (dt);
        const auto path = Library::referenceOf (proc.patch.getContent (source), shown);
        if (path != named) { named = path; sound.setTooltip (juce::File::isAbsolutePath (path) ? path : juce::String ("The sound this source plays. Click for all of them, or drop a file on it.")); }
    }
    bool keyPressed (const juce::KeyPress& k) override { return body->key (k) || Popover::keyPressed (k); }
    bool isInterestedInFileDrag (const juce::StringArray& f) override { return f.size() > 0 && Library::isAudioFile (juce::File (f[0])); }
    void filesDropped (const juce::StringArray& f, int, int) override { if (isInterestedInFileDrag (f)) proc.library.choose (source, typeNow(), f[0]); }
private:
    Services& services;
    StSynthProcessor& proc;
    const int source;
    SourceType shown = SourceType::wavetable;
    Drop type;
    ContentStepper sound;
    Chip load;
    std::unique_ptr<Body> body;
    juce::String named { "?" };

    SourceType typeNow() const { return (SourceType) proc.getChoice (ids::source (source, "type")); }
    /** The part for the type that the source has now. */
    void change()
    {
        const auto now = typeNow();
        if (body == nullptr || isRecording (now) != isRecording (shown))
        {
            body.reset();
            if (isRecording (now)) body = std::make_unique<RecordingBody> (services, source);
            else body = std::make_unique<DrawnBody> (services, source);
            addAndMakeVisible (*body);
            body->setBounds (getContentBounds().withSize (kBodyWidth, kBodyHeight));
            body->tick (0.0);               // complete before the first picture and the first click
        }
        shown = now;
        sound.repaint();
    }
    void layoutContent (juce::Rectangle<int> r) override
    {
        const auto h = getHeaderBounds().withSizeKeepingCentre (getHeaderBounds().getWidth(), 20);
        type.setBounds (h.getX(), h.getY(), 108, 20);
        load.setBounds (h.getRight() - 78, h.getY(), 78, 20);
        sound.setBounds (juce::Rectangle<int>::leftTopRightBottom (h.getX() + 114, h.getY(), load.getX() - 6, h.getY() + 20));
        body->setBounds (r.withSize (kBodyWidth, kBodyHeight));
    }
};

}

std::unique_ptr<st::Popover> makeContentEditor (Services& s, int source, juce::Point<int>& size)
{
    size = { kBodyWidth + 36, kBodyHeight + 62 };           // the popover's own padding and title
    return std::make_unique<ContentEditor> (s, source);
}

} // namespace stsynth
