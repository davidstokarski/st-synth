#include "Panels.h"

/*  The clips A..D as a piano roll: a held key plays the clip that is chosen, transposed; row 0 is that key. */

namespace stsynth
{
using namespace style;

namespace
{

constexpr int kWidth = 724, kHeight = 374;
constexpr double kSendEvery = 1.0 / 15.0;           // s; what is being moved is heard this often
constexpr int kRoot = 60;                           // the note of a clip that stands for the key that plays it
constexpr float kShortest = 1.0f / 32.0f;           // quarter notes

struct Grid { const char* name; float beats; };
constexpr Grid kGrids[] = { { "1/4", 1.0f }, { "1/8", 0.5f }, { "1/8 T", 1.0f / 3.0f }, { "1/16", 0.25f }, { "1/16 T", 1.0f / 6.0f }, { "1/32", 0.125f }, { "Off", 0.0f } };

//==============================================================================
// Ready patterns: start and length in sixteenths, steps from the key, velocity
struct Step { float start, length; int step; float velocity; };
struct Pattern { const char* group; const char* name; int bars; std::vector<Step> steps; };
void chordAt (std::vector<Step>& s, float start, float length, std::initializer_list<int> steps, float velocity) { for (int n : steps) s.push_back ({ start, length, n, velocity }); }
const std::vector<Pattern>& patterns()
{
    static const auto all = []
    {
        std::vector<Pattern> p;
        auto add = [&p] (const char* group, const char* name, int bars) -> std::vector<Step>& { p.push_back ({ group, name, bars, {} }); return p.back().steps; };
        {
            auto& s = add ("Bass lines", "Octave Pulse", 1);
            for (int i = 0; i < 8; ++i) s.push_back ({ 2.0f * (float) i, 1.5f, i % 2 ? 12 : 0, i % 2 ? 0.66f : i % 4 ? 0.8f : 0.95f });
        }
        {
            auto& s = add ("Bass lines", "Rolling Sixteenths", 1);
            for (int i = 0; i < 16; ++i) if (i % 4) s.push_back ({ (float) i, 0.8f, i == 15 ? 12 : i == 11 ? 7 : 0, i % 4 == 2 ? 0.95f : 0.68f });
        }
        {
            auto& s = add ("Bass lines", "Late Offbeat", 1);
            for (int i = 0; i < 4; ++i) s.push_back ({ 4.0f * (float) i + 2.0f, 1.8f, 0, 0.9f });
            s.push_back ({ 15.0f, 0.8f, 7, 0.6f });
        }
        add ("Bass lines", "Leaning Forward", 2) = { { 0, 2.6f, 0, 0.95f }, { 3, 2.6f, 0, 0.75f }, { 6, 1.6f, 12, 0.85f }, { 8, 1, 0, 0.6f }, { 10, 3.6f, 0, 0.9f }, { 14, 1.6f, 10, 0.7f },
                                                     { 16, 2.6f, 0, 0.95f }, { 19, 2.6f, 0, 0.75f }, { 22, 1.6f, 7, 0.85f }, { 24, 1, 5, 0.65f }, { 26, 2.6f, 3, 0.85f }, { 30, 1.6f, -2, 0.75f } };
        {
            auto& s = add ("Arpeggios", "Minor Staircase", 1);
            const int n[] = { 0, 3, 7, 12, 15, 12, 7, 3 };
            for (int i = 0; i < 16; ++i) s.push_back ({ (float) i, 0.9f, n[i % 8], i % 4 == 0 ? 0.92f : i % 2 ? 0.58f : 0.72f });
        }
        {
            auto& s = add ("Arpeggios", "Open Fifths", 2);
            const int n[] = { 0, 7, 12, 14, 19, 14, 12, 7, 0, 7, 12, 15, 19, 24, 19, 12 };
            for (int i = 0; i < 16; ++i) s.push_back ({ 2.0f * (float) i, 2.6f, n[i], i % 8 == 0 ? 0.95f : 0.68f + 0.01f * (float) n[i] });
        }
        {
            auto& s = add ("Arpeggios", "Triplet Fall", 1);
            const int n[] = { 19, 12, 7, 15, 12, 3, 12, 7, 0, 7, 3, 0 };
            for (int i = 0; i < 12; ++i) s.push_back ({ 4.0f * (float) i / 3.0f, 1.2f, n[i], i % 3 == 0 ? 0.92f : 0.66f });
        }
        {
            auto& s = add ("Chords", "Offbeat Stabs", 1);
            for (int i = 0; i < 4; ++i) chordAt (s, 4.0f * (float) i + 2.0f, 1.2f, { 0, 3, 7, 10 }, i % 2 ? 0.76f : 0.9f);
        }
        {
            auto& s = add ("Chords", "Three Three Two", 2);
            for (float at : { 0.0f, 3.0f, 6.0f, 8.0f, 11.0f, 14.0f }) chordAt (s, at, 1.4f, { 0, 3, 7, 12 }, at < 1.0f ? 0.95f : 0.74f);
            for (float at : { 16.0f, 19.0f, 22.0f, 24.0f, 27.0f, 30.0f }) chordAt (s, at, 1.4f, { -2, 2, 5, 10 }, at < 17.0f ? 0.95f : 0.74f);
        }
        {
            auto& s = add ("Chords", "Slow Turn", 4);
            chordAt (s, 0, 15.5f, { 0, 7, 10, 15 }, 0.82f);
            chordAt (s, 16, 15.5f, { -4, 3, 7, 12 }, 0.76f);
            chordAt (s, 32, 15.5f, { -9, 3, 7, 10 }, 0.8f);
            chordAt (s, 48, 11.5f, { -2, 2, 5, 9 }, 0.76f);
            chordAt (s, 60, 3.6f, { -5, 2, 5, 10 }, 0.88f);
        }
        return p;
    }();
    return all;
}

//==============================================================================
struct Note : ClipNote { bool selected = false; };

/** The clip as it is being edited, and its way into the patch (one undo step per gesture) and back. */
class ClipModel : private juce::ChangeListener
{
public:
    explicit ClipModel (StSynthProcessor& p) : proc (p) { proc.patch.addChangeListener (this); read(); }
    ~ClipModel() override { commit(); proc.patch.removeChangeListener (this); }

    std::vector<Note> notes;
    int bars = 1;
    /** Goes up with everything there is to see. */
    int version = 0;

    int getSlot() const noexcept { return slot; }
    float length() const noexcept { return 4.0f * (float) bars; }
    int numSelected() const { return (int) std::count_if (notes.begin(), notes.end(), [] (auto& n) { return n.selected; }); }
    bool isOpen() const noexcept { return open; }
    void selectOnly (int index) { for (size_t i = 0; i < notes.size(); ++i) notes[i].selected = (int) i == index; ++version; }

    void begin (const juce::String& name) { commit(); earlier = notes; step = name; open = true; begun = false; }
    /** Something is different now. It is sent a little later, or with commit(). */
    void changed() { unsent = true; ++version; }
    void commit()
    {
        if (unsent)
        {
            // two notes in the same place are one
            for (size_t i = notes.size(); i-- > 0;)
                for (size_t k = 0; k < notes.size(); ++k)
                    if (k != i && notes[k].note == notes[i].note && std::abs (notes[k].start - notes[i].start) < 0.01f && (! notes[i].selected || notes[k].selected)) { notes.erase (notes.begin() + (std::ptrdiff_t) i); break; }
            std::erase_if (notes, [this] (auto& n) { return n.start >= length(); });
            for (auto& n : notes) n.length = juce::jmin (n.length, length() - n.start);
            send();
        }
        open = false;
    }
    enum class News { none, changed, otherSlot };
    /** Says when the clip has become another one by itself: undo, a preset, the other slot. */
    News tick (double dt)
    {
        sinceSent += dt;
        const bool other = proc.getChoice (ids::clipSlot) != slot;
        if (other || (stale && ! same (proc.patch.getClip (slot), known))) { read(); return other ? News::otherSlot : News::changed; }
        stale = false;
        if (unsent && sinceSent >= kSendEvery) send();
        return News::none;
    }
private:
    StSynthProcessor& proc;
    int slot = 0;
    Clip known;                                     // as the patch has it
    std::vector<Note> earlier;                      // before the last gesture: undo gives back what was selected then
    juce::String step;
    bool open = false, begun = false, unsent = false, stale = false;
    double sinceSent = 1.0;

    void changeListenerCallback (juce::ChangeBroadcaster*) override { stale = true; }
    static bool same (const Clip& a, const Clip& b)
    {
        auto equal = [] (const ClipNote& x, const ClipNote& y) { return juce::exactlyEqual (x.start, y.start) && juce::exactlyEqual (x.length, y.length) && x.note == y.note && juce::exactlyEqual (x.velocity, y.velocity); };
        return a.bars == b.bars && a.count == b.count && std::equal (a.notes.begin(), a.notes.begin() + a.count, b.notes.begin(), equal);
    }
    void read()
    {
        auto before = notes;
        const int now = proc.getChoice (ids::clipSlot);
        const bool sameSlot = now == slot;
        slot = now;
        known = proc.patch.getClip (slot);
        bars = known.bars;
        notes.clear();
        for (int i = 0; i < known.count; ++i)
        {
            Note n { known.notes[(size_t) i], false };
            for (auto* list : { &before, &earlier })
                for (auto& b : *list) n.selected = n.selected || (sameSlot && b.selected && b.note == n.note && std::abs (b.start - n.start) < 0.001f);
            notes.push_back (n);
        }
        open = unsent = stale = false;
        ++version;
    }
    void send()
    {
        unsent = false;
        sinceSent = 0.0;
        auto sorted = notes;
        std::stable_sort (sorted.begin(), sorted.end(), [] (auto& a, auto& b) { return a.start < b.start; });
        Clip c;
        c.bars = bars;
        for (auto& n : sorted)
            if (c.count < kMaxClipNotes && n.start < length() - kShortest * 0.5f)
            {
                c.notes[(size_t) c.count] = n;
                auto& out = c.notes[(size_t) c.count++];
                out.length = juce::jmin (n.length, length() - n.start);
            }
        if (same (c, known)) return;
        if (! same (proc.patch.getClip (slot), known)) { stale = true; open = false; return; }          // a preset came in between: it stays as it is
        if (! begun) { proc.patch.beginStep (step); begun = true; }
        proc.patch.setClip (slot, c);
        known = proc.patch.getClip (slot);          // as it comes back: rounded
    }
};

std::vector<Note>& copiedNotes() { static std::vector<Note> n; return n; }

/** Place in the clip while it plays: a thin component of its own, so that nothing else is painted for it. */
struct Playhead : public juce::Component
{
    Playhead() { setInterceptsMouseClicks (false, false); }
    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        g.setColour (white().withAlpha (0.14f));
        g.fillRect (r.reduced (1.0f, 0.0f));
        g.setColour (white());
        g.fillRect (r.getCentreX() - 0.6f, 0.0f, 1.2f, r.getHeight());
    }
};

//==============================================================================
/** Keys, notes and velocities. */
class Roll : public View, public juce::TooltipClient
{
public:
    static constexpr int kKeys = 44, kRuler = 14, kRow = 8, kRows = 38, kBar = 12, kLane = 50;
    Roll (Services& s, ClipModel& m) : services (s), proc (s.getProcessor()), clip (m)
    {
        setComponentID ("roll");
        setTitle ("Notes of the clip");
        setWantsKeyboardFocus (true);
        addChildComponent (playhead);
        showNotes();
    }
    ~Roll() override { press (-1); }

    float getGrid() const { return grid; }
    void setGrid (float beats) { grid = beats; lastLength = beats > 0.0f ? beats : 0.25f; stillChanged(); }
    /** Lets go of everything: these are other notes now. */
    void letGo() { drag = Drag::none; hoverNote = -1; press (-1); entry.close(); }
    /** Another clip is there: all of its length, and its notes in the middle. */
    void clipReplaced()
    {
        letGo();
        shownBars = clip.bars;
        from = 0.0f;
        span = clip.length();
        showNotes();
        stillChanged();
    }
    /** The same clip has other notes (undo): the view stays, unless they are all out of it. */
    void notesReplaced()
    {
        letGo();
        if (std::none_of (clip.notes.begin(), clip.notes.end(), [this] (auto& n) { return n.note >= low && n.note < low + kRows; })) showNotes();
    }
    /** True for a moment after a note had no more room. */
    bool isFull() const { return fullFor > 0.0; }

    void tick (double dt) override
    {
        fullFor = juce::jmax (0.0, fullFor - dt);
        if (clip.bars != shownBars) { shownBars = clip.bars; from = 0.0f; span = clip.length(); stillChanged(); }
        if (clip.version != seen) { seen = clip.version; repaint(); }
        const float beat = proc.isOn (ids::clipOn) && ! services.isHostResting() ? proc.engine.getPerformer().getClipBeat() : -1.0f;
        const int x = beat < 0.0f ? -1 : juce::roundToInt (xOf (beat));
        const bool visible = x >= kKeys && x <= right();
        if (visible) playhead.setBounds (x - 3, kRuler - 4, 7, getHeight() - kRuler + 4);
        if (visible != playhead.isVisible()) playhead.setVisible (visible);
    }

    //==============================================================================
    void paintStill (juce::Graphics& g) override
    {
        const auto rows = roll().toFloat(), velocity = lane().toFloat();
        well (g, rows.expanded (0.0f, 1.0f), 4.0f);
        well (g, velocity, 4.0f);
        for (int i = 0; i < kRows; ++i)
        {
            const int note = low + i;
            const auto r = rowOf (note);
            if (isBlack (note)) { g.setColour (juce::Colours::black.withAlpha (0.28f)); g.fillRect (r); }
            else if (note != kRoot) { g.setColour (juce::Colours::white.withAlpha (0.022f)); g.fillRect (r); }
            if (note == kRoot) { g.setColour (ivory().withAlpha (0.13f)); g.fillRect (r); }
            if ((note - kRoot) % 12 == 0) { g.setColour (juce::Colours::white.withAlpha (0.09f)); g.fillRect (r.withTop (r.getBottom() - 0.5f).withHeight (1.0f)); }
        }
        const float perBeat = rows.getWidth() / span;
        const float each = grid > 0.0f && grid * perBeat >= 4.0f ? grid : 1.0f;
        for (int i = 0; (float) i * each < clip.length(); ++i)
        {
            const float beat = (float) i * each, x = xOf (beat);
            if (i == 0 || x <= rows.getX() + 0.5f || x >= rows.getRight() - 0.5f) continue;
            const bool whole = isMultiple (beat, 1.0f), bar = isMultiple (beat, 4.0f);
            g.setColour (juce::Colours::white.withAlpha (bar ? 0.2f : whole ? 0.1f : 0.045f));
            g.fillRect (x - 0.5f, rows.getY(), 1.0f, rows.getHeight());
            g.fillRect (x - 0.5f, velocity.getY() + 1.0f, 1.0f, velocity.getHeight() - 2.0f);
        }
        for (int b = 0; b < clip.bars * 4; ++b)
        {
            const float x = xOf ((float) b);
            if (x < rows.getX() - 0.5f || x > rows.getRight() - 6.0f) continue;
            const bool bar = b % 4 == 0;
            if (bar) text (g, juce::String (b / 4 + 1), x + 4.0f, 9.5f, 9.0f, quiet());
            else if (perBeat > 40.0f) text (g, juce::String (b / 4 + 1) + "." + juce::String (b % 4 + 1), x + 4.0f, 9.5f, 8.5f, dim(), Anchor::left, Weight::medium);
            g.setColour (juce::Colours::white.withAlpha (bar ? 0.28f : 0.12f));
            g.fillRect (x - 0.5f, bar ? 2.0f : 8.0f, 1.0f, bar ? 11.0f : 5.0f);
        }
        paintKeys (g);
        text (g, "Velocity", (float) kKeys - 6.0f, velocity.getY() + 11.0f, 9.0f, quiet(), Anchor::right, Weight::medium);
    }
    void paintLive (juce::Graphics& g) override
    {
        const auto dirty = g.getClipBounds().toFloat();
        if (clip.notes.empty())
        {
            const float x = roll().toFloat().getCentreX(), y = roll().toFloat().getCentreY();
            text (g, "Click to add notes, or take one of the patterns above", x, y - 2.0f, 11.5f, ink(), Anchor::centre);
            text (g, "While Clip is on, a held key plays them: row 0 is that key", x, y + 15.0f, 10.5f, quiet(), Anchor::centre, Weight::medium);
        }
        {
            const juce::Graphics::ScopedSaveState saved (g);
            g.reduceClipRegion (roll().getUnion (lane()));
            // the lane first from the quiet to the loud, so that no bar hides another
            for (const bool selected : { false, true })
                for (size_t i = 0; i < clip.notes.size(); ++i)
                {
                    const auto& n = clip.notes[i];
                    if (n.selected != selected || xOf (n.start) > dirty.getRight() + 8.0f || xOf (n.start + n.length) < dirty.getX() - 8.0f) continue;
                    paintVelocity (g, n, (int) i == hoverNote);
                    if (n.note >= low && n.note < low + kRows) paintNote (g, n, (int) i == hoverNote);
                }
            if (drag == Drag::box)
            {
                g.setColour (white().withAlpha (0.08f));
                g.fillRect (box());
                g.setColour (white().withAlpha (0.6f));
                g.drawRect (box(), 1.0f);
            }
        }
        paintScroll (g);
        const int key = pressed >= 0 ? pressed : hoverRow;
        if (key >= low && key < low + kRows)
        {
            const auto r = rowOf (key).withX (0.0f).withWidth ((float) kKeys);
            g.setColour (pressed >= 0 ? ivory() : juce::Colour (0xff4a4752));
            g.fillRoundedRectangle (r.reduced (0.5f, 0.0f), 2.0f);
            text (g, stepName (key), (float) kKeys - 5.0f, r.getBottom() - 1.2f, 8.5f, pressed >= 0 ? st::Theme::get().silkFace : white(), Anchor::right, Weight::bold);
        }
    }

    //==============================================================================
    juce::String getTooltip() override
    {
        switch (zoneAt (getMouseXYRelative().toFloat()))
        {
            case Zone::keys: return "Steps from the key that plays the clip. Press one to hear it; the wheel shows higher and lower ones.";
            case Zone::lane: return "How hard each note is played: drag the bars, double-click types a value";
            case Zone::roll: return juce::String ("Click adds a note, double-click removes it. Drag moves, the right end sets the length, Shift leaves the grid. ")
                                    #if JUCE_LINUX             // where Alt-drag may be the desktop's own way to move a window
                                     + "Hold " + st::platform::kAltKey + " while dragging to copy, "
                                    #else
                                     + st::platform::kAltKey + "-drag copies, "
                                    #endif
                                     + "Shift-drag on an empty place selects.";
            case Zone::scroll: case Zone::none: break;
        }
        return {};
    }
    void mouseMove (const juce::MouseEvent& e) override { look (e.position); }
    void mouseExit (const juce::MouseEvent&) override { hoverNote = hoverRow = -1; repaint(); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        entry.close();
        if (e.getNumberOfClicks() < 2) added = false;
        drag = Drag::none;
        down = last = e.position;
        moved = false;
        origin = clip.notes;
        grabKeyboardFocus();
        switch (zoneAt (e.position))
        {
            case Zone::keys:   if (! e.mods.isPopupMenu()) { drag = Drag::keys; press (noteAt (e.position.y), 0.8f); } break;
            case Zone::scroll: if (! e.mods.isPopupMenu()) { drag = Drag::scroll; scrollFrom = low; } break;
            case Zone::lane:   if (! e.mods.isPopupMenu()) velocityDown (e); break;
            case Zone::roll:   rollDown (e); break;
            case Zone::none:   break;
        }
        repaint();
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (drag == Drag::none) return;
        moved = moved || e.position.getDistanceFrom (down) >= 3.0f;
        const bool needsClip = drag == Drag::add || drag == Drag::move || drag == Drag::length || drag == Drag::velocity || drag == Drag::sweep;
        if (needsClip && ! clip.isOpen()) { drag = Drag::none; press (-1); return; }          // it was replaced meanwhile
        switch (drag)
        {
            case Drag::keys:     press (juce::jlimit (low, low + kRows - 1, noteAt (e.position.y)), 0.8f); break;
            case Drag::scroll:   setLow (scrollFrom + juce::roundToInt ((down.y - e.position.y) * 128.0f / (float) roll().getHeight())); break;
            case Drag::add:      if (moved) dragNew (e); break;
            case Drag::move:     if (moved) dragNotes (e); break;
            case Drag::length:   if (moved) dragLength (e); break;
            case Drag::box:      dragBox (e); break;
            case Drag::velocity: if (moved) dragVelocity (e); break;
            case Drag::sweep:    sweepVelocity (e); break;
            case Drag::none:     break;
        }
        last = e.position;
        repaint();
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        press (-1);
        if (drag == Drag::none) return;
        const auto was = std::exchange (drag, Drag::none);
        if (was != Drag::keys && was != Drag::scroll && was != Drag::box) clip.commit();
        look (e.position);
        repaint();
    }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (e.mods.isAnyModifierKeyDown() || e.mods.isPopupMenu()) return;
        const auto zone = zoneAt (e.position);
        if (zone == Zone::lane) { if (const int i = barAt (e.position); i >= 0) typeVelocity (i); return; }
        if (zone != Zone::roll || added) return;                // the first of the two clicks has just put it there
        if (const int i = noteAt (e.position); i >= 0)
        {
            clip.begin ("Remove note");
            clip.notes.erase (clip.notes.begin() + i);
            hoverNote = -1;
            clip.changed();
            clip.commit();
        }
    }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        if (e.mods.isCommandDown()) { zoom (std::exp (-2.0f * w.deltaY), e.position.x); return; }
        // Shift turns the wheel sideways; macOS does that by itself
        if (e.mods.isShiftDown() && juce::exactlyEqual (w.deltaX, 0.0f)) { show (from - w.deltaY * 0.8f * span, span); return; }
        if (std::abs (w.deltaX) > std::abs (w.deltaY)) { show (from - w.deltaX * 0.8f * span, span); return; }
        turned += w.deltaY * 24.0f;
        const int rows = (int) turned;
        turned -= (float) rows;
        setLow (low + rows);
    }
    void mouseMagnify (const juce::MouseEvent& e, float scale) override { if (scale > 0.0f) zoom (1.0f / scale, e.position.x); }
    bool keyPressed (const juce::KeyPress& k) override
    {
        const bool cmd = k.getModifiers().isCommandDown(), shift = k.getModifiers().isShiftDown();
        const auto letter = juce::CharacterFunctions::toLowerCase ((juce::juce_wchar) k.getKeyCode());
        if (k.isKeyCode (juce::KeyPress::deleteKey) || k.isKeyCode (juce::KeyPress::backspaceKey)) { removeSelected ("Remove notes"); return true; }
        if (cmd && ! shift && letter == 'a') { for (auto& n : clip.notes) n.selected = true; ++clip.version; return true; }
        if (cmd && ! shift && letter == 'd') { duplicate(); return true; }
        if (cmd && ! shift && letter == 'c') { copy(); return true; }
        if (cmd && ! shift && letter == 'x') { copy(); removeSelected ("Cut notes"); return true; }
        if (cmd && ! shift && letter == 'v') { paste(); return true; }
        if (cmd) return false;
        if (k.isKeyCode (juce::KeyPress::upKey))    { nudge (0.0f, shift ? 12 : 1); return true; }
        if (k.isKeyCode (juce::KeyPress::downKey))  { nudge (0.0f, shift ? -12 : -1); return true; }
        if (k.isKeyCode (juce::KeyPress::rightKey)) { nudge (grid > 0.0f ? grid : 0.0625f, 0); return true; }
        if (k.isKeyCode (juce::KeyPress::leftKey))  { nudge (grid > 0.0f ? -grid : -0.0625f, 0); return true; }
        return false;
    }

    //==============================================================================
    /** Notes to work on: those selected, or all if none is. */
    bool takes (const Note& n) const { return n.selected || clip.numSelected() == 0; }
    void removeSelected (const juce::String& name)
    {
        if (clip.numSelected() == 0) return;
        clip.begin (name);
        std::erase_if (clip.notes, [] (auto& n) { return n.selected; });
        hoverNote = -1;
        clip.changed();
        clip.commit();
    }
    /** Puts the same notes behind themselves. */
    void duplicate()
    {
        std::vector<Note> group;
        for (auto& n : clip.notes) if (takes (n)) group.push_back (n);
        if (group.empty()) return;
        float first = clip.length(), end = 0.0f;
        for (auto& n : group) { first = juce::jmin (first, n.start); end = juce::jmax (end, n.start + n.length); }
        const float unit = grid > 0.0f ? grid : 0.25f, by = juce::jmax (unit, std::ceil ((end - first) / unit - 0.01f) * unit);
        for (auto& n : group) n.start += by;
        add (std::move (group), "Duplicate notes");
    }
    void copy() { copiedNotes().clear(); for (auto& n : clip.notes) if (takes (n)) copiedNotes().push_back (n); }
    void paste() { add (copiedNotes(), "Paste notes"); }

private:
    enum class Drag { none, keys, scroll, add, move, length, box, velocity, sweep };
    enum class Zone { none, keys, roll, scroll, lane };
    Services& services;
    StSynthProcessor& proc;
    ClipModel& clip;
    Playhead playhead;
    int low = 48, shownBars = 0, seen = -1;             // the lowest row
    float from = 0.0f, span = 4.0f;                     // quarter notes that are shown
    float grid = 0.25f, lastLength = 0.25f, turned = 0.0f;
    double fullFor = 0.0;
    Drag drag = Drag::none;
    bool moved = false, added = false;
    st::PointerTrail path;                                              // of the velocities
    juce::Point<float> down, last;
    std::vector<Note> origin;                           // the notes when the gesture began
    int grabbed = -1, hoverNote = -1, hoverRow = -1, pressed = -1, scrollFrom = 0;
    st::ValueEntry entry;

    //==============================================================================
    static bool isBlack (int note) { const int n = note % 12; return n == 1 || n == 3 || n == 6 || n == 8 || n == 10; }
    static bool isMultiple (float beat, float of) { const float k = beat / of; return std::abs (k - std::round (k)) < 0.01f; }
    static juce::String stepName (int note) { const int s = note - kRoot; return (s > 0 ? "+" : "") + minus (juce::String (s)); }
    int right() const { return getWidth() - kBar; }
    juce::Rectangle<int> roll() const { return { kKeys, kRuler, right() - kKeys, kRows * kRow }; }
    juce::Rectangle<int> lane() const { return { kKeys, getHeight() - kLane, right() - kKeys, kLane }; }
    float xOf (float beat) const { return (float) kKeys + (beat - from) / span * (float) (right() - kKeys); }
    float beatAt (float x) const { return from + (x - (float) kKeys) / (float) (right() - kKeys) * span; }
    juce::Rectangle<float> rowOf (int note) const { return { (float) kKeys, (float) (kRuler + (kRows - 1 - (note - low)) * kRow), (float) (right() - kKeys), (float) kRow }; }
    int noteAt (float y) const { return low + kRows - 1 - (int) std::floor ((y - (float) kRuler) / (float) kRow); }
    float levelAt (float y) const { return juce::jlimit (1.0f / 127.0f, 1.0f, ((float) lane().getBottom() - 4.0f - y) / ((float) kLane - 10.0f)); }
    float yOfLevel (float v) const { return (float) lane().getBottom() - 4.0f - v * ((float) kLane - 10.0f); }
    juce::Rectangle<float> boundsOf (const Note& n) const
    {
        const float x = xOf (n.start), end = xOf (juce::jmin (clip.length(), n.start + n.length));
        return rowOf (n.note).withX (x + 0.5f).withRight (juce::jmax (x + 2.5f, end - 0.5f)).reduced (0.0f, 0.5f);
    }
    juce::Rectangle<float> box() const { return juce::Rectangle<float> (down, last); }
    Zone zoneAt (juce::Point<float> p) const
    {
        const auto i = p.toInt();
        if (roll().contains (i)) return Zone::roll;
        if (lane().contains (i)) return Zone::lane;
        if (i.y >= kRuler && i.y < roll().getBottom()) return i.x < kKeys ? Zone::keys : Zone::scroll;
        return Zone::none;
    }
    /** The one on top; `atEnd`: near its right end. */
    int noteAt (juce::Point<float> p, bool* atEnd = nullptr) const
    {
        for (int i = (int) clip.notes.size(); --i >= 0;)
        {
            const auto r = boundsOf (clip.notes[(size_t) i]);
            const float reach = juce::jmin (5.0f, r.getWidth() * 0.35f);
            if (! r.expanded (0.5f, 0.5f).withRight (r.getRight() + 1.0f).contains (p)) continue;
            if (atEnd != nullptr) *atEnd = p.x > r.getRight() - reach;
            return i;
        }
        return -1;
    }
    /** The velocity bar nearest to a point: of a chord the selected one, or the one that is as high. */
    int barAt (juce::Point<float> p) const
    {
        int best = -1;
        float nearest = 1.0e9f;
        for (size_t i = 0; i < clip.notes.size(); ++i)
        {
            const auto& n = clip.notes[i];
            const float dx = std::abs (xOf (n.start) + 2.0f - p.x);
            if (dx > 5.0f) continue;
            const float d = 4.0f * dx + std::abs (yOfLevel (n.velocity) - p.y) - (n.selected ? 20.0f : 0.0f);
            if (d < nearest) { nearest = d; best = (int) i; }
        }
        return best;
    }
    void look (juce::Point<float> p)
    {
        const auto zone = zoneAt (p);
        bool atEnd = false;
        const int n = zone == Zone::roll ? noteAt (p, &atEnd) : zone == Zone::lane ? barAt (p) : -1;
        const int row = zone == Zone::roll || zone == Zone::keys ? noteAt (p.y) : -1;
        setMouseCursor (zone == Zone::keys ? juce::MouseCursor::PointingHandCursor : zone == Zone::scroll ? juce::MouseCursor::UpDownResizeCursor
                        : zone == Zone::lane ? (n >= 0 ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::CrosshairCursor)
                        : zone == Zone::roll ? (n < 0 ? juce::MouseCursor::CrosshairCursor : atEnd ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::DraggingHandCursor)
                                             : juce::MouseCursor::NormalCursor);
        if (n != hoverNote || row != hoverRow) { hoverNote = n; hoverRow = row; repaint(); }
    }

    //==============================================================================
    void setLow (int l) { l = juce::jlimit (0, 128 - kRows, l); if (l != low) { low = l; stillChanged(); } }
    void show (float newFrom, float newSpan)
    {
        const float s = juce::jlimit (1.0f, clip.length(), newSpan), f = juce::jlimit (0.0f, clip.length() - s, newFrom);
        if (juce::exactlyEqual (s, span) && juce::exactlyEqual (f, from)) return;
        span = s;
        from = f;
        stillChanged();
    }
    void zoom (float factor, float x) { const float at = beatAt (x), s = juce::jlimit (1.0f, clip.length(), span * factor); show (at - (at - from) * s / span, s); }
    void showNotes()
    {
        if (clip.notes.empty()) { setLow (kRoot - 12); return; }
        const auto [lo, hi] = std::minmax_element (clip.notes.begin(), clip.notes.end(), [] (auto& a, auto& b) { return a.note < b.note; });
        const int a = juce::jmin (kRoot, lo->note), b = hi->note;               // with the root in sight, if it can be
        if (b - a >= kRows) setLow (lo->note - 2);
        else if (a < low || b >= low + kRows) setLow ((a + b) / 2 - kRows / 2);
    }
    float snapped (float beat) const { return grid > 0.0f ? std::round (beat / grid) * grid : beat; }
    /** Plays a note while the mouse is down; -1: silence. */
    void press (int note, float velocity = 0.8f)
    {
        if (note == pressed) return;
        if (pressed >= 0) proc.playNote (pressed, 0.0f, false);
        pressed = note >= 0 && note < 128 ? note : -1;
        if (pressed >= 0) proc.playNote (pressed, velocity, true);
        repaint();
    }
    /** For a note that is put or moved. With the clip on, its key would start the whole clip. */
    void hear (const Note& n) { if (! proc.isOn (ids::clipOn)) press (n.note, n.velocity); }
    void sayFull() { fullFor = 2.5; }

    //==============================================================================
    void rollDown (const juce::MouseEvent& e)
    {
        bool atEnd = false;
        const int i = noteAt (e.position, &atEnd);
        if (e.mods.isPopupMenu())
        {
            if (i >= 0 && ! clip.notes[(size_t) i].selected) clip.selectOnly (i);
            showMenu();
            return;
        }
        const bool more = e.mods.isShiftDown() || e.mods.isCommandDown();
        if (i >= 0)
        {
            auto& n = clip.notes[(size_t) i];
            if (more) { n.selected = ! n.selected; ++clip.version; if (! n.selected) return; }
            else if (! n.selected) clip.selectOnly (i);
            origin = clip.notes;
            grabbed = i;
            drag = atEnd ? Drag::length : Drag::move;
            lastLength = n.length;
            clip.begin (atEnd ? "Note length" : e.mods.isAltDown() ? "Copy notes" : "Move notes");
            hear (n);
            return;
        }
        if (more)
        {
            if (! e.mods.isShiftDown()) clip.selectOnly (-1);
            origin = clip.notes;
            drag = Drag::box;
            return;
        }
        if ((int) clip.notes.size() >= kMaxClipNotes) { sayFull(); return; }
        const float beat = beatAt (e.position.x), start = juce::jlimit (0.0f, clip.length() - kShortest, grid > 0.0f ? std::floor (beat / grid + 0.001f) * grid : beat);
        clip.begin ("Add note");
        clip.selectOnly (-1);
        clip.notes.push_back ({ { start, juce::jmin (lastLength, clip.length() - start), juce::jlimit (0, 127, noteAt (e.position.y)), 0.8f }, true });
        grabbed = (int) clip.notes.size() - 1;
        origin = clip.notes;
        drag = Drag::add;
        added = true;
        clip.changed();
        hear (clip.notes.back());
    }
    void dragNew (const juce::MouseEvent& e)
    {
        auto& n = clip.notes[(size_t) grabbed];
        const float beat = beatAt (e.position.x), step = grid > 0.0f && ! e.mods.isShiftDown() ? grid : kShortest;
        n.length = lastLength = juce::jlimit (kShortest, clip.length() - n.start, juce::jmax (step, std::ceil ((beat - n.start) / step) * step));
        clip.changed();
    }
    void dragNotes (const juce::MouseEvent& e)
    {
        const bool copying = e.mods.isAltDown(), onGrid = grid > 0.0f && ! e.mods.isShiftDown();
        const auto& held = origin[(size_t) grabbed];
        float by = beatAt (e.position.x) - beatAt (down.x);
        int steps = noteAt (e.position.y) - noteAt (down.y);
        if (onGrid) by = std::abs (by) < 0.5f * grid ? 0.0f : snapped (held.start + by) - held.start;
        // the group stays whole at the edges
        float first = clip.length(), latest = 0.0f;
        int lowest = 127, highest = 0;
        for (auto& n : origin) if (n.selected) { first = juce::jmin (first, n.start); latest = juce::jmax (latest, n.start); lowest = juce::jmin (lowest, n.note); highest = juce::jmax (highest, n.note); }
        by = juce::jlimit (-first, juce::jmax (0.0f, clip.length() - juce::jmax (kShortest, onGrid ? grid : 0.0f) - latest), by);
        steps = juce::jlimit (-lowest, 127 - highest, steps);

        const int wasNote = clip.notes[(size_t) grabbed].note;
        clip.notes = origin;
        std::vector<Note> stay;
        for (auto& n : clip.notes) if (n.selected) { if (copying) { stay.push_back (n); stay.back().selected = false; } n.start += by; n.note += steps; }
        if (copying)
        {
            if ((int) (clip.notes.size() + stay.size()) > kMaxClipNotes) { sayFull(); clip.notes = origin; }
            else clip.notes.insert (clip.notes.end(), stay.begin(), stay.end());                // (behind: `grabbed` stays the same)
        }
        clip.changed();
        const auto& n = clip.notes[(size_t) grabbed];
        if (n.note != wasNote) { hear (n); setLow (juce::jlimit (n.note - kRows + 1, n.note, low)); }
    }
    void dragLength (const juce::MouseEvent& e)
    {
        const auto& held = origin[(size_t) grabbed];
        const bool onGrid = grid > 0.0f && ! e.mods.isShiftDown();
        const float end = held.start + held.length, aim = end + beatAt (e.position.x) - beatAt (down.x);
        const float by = (onGrid ? juce::jmax (held.start + grid, snapped (aim)) : aim) - end;
        for (size_t i = 0; i < clip.notes.size(); ++i)
            if (auto& n = clip.notes[i]; n.selected) n.length = juce::jlimit (kShortest, juce::jmax (kShortest, clip.length() - n.start), origin[i].length + by);
        lastLength = clip.notes[(size_t) grabbed].length;
        clip.changed();
    }
    void dragBox (const juce::MouseEvent& e)
    {
        last = e.position;
        if (origin.size() != clip.notes.size()) { drag = Drag::none; return; }          // Cmd-V, Delete, undo meanwhile
        for (size_t i = 0; i < clip.notes.size(); ++i) clip.notes[i].selected = origin[i].selected || box().intersects (boundsOf (clip.notes[i]));
        ++clip.version;
    }

    //==============================================================================
    void velocityDown (const juce::MouseEvent& e)
    {
        grabbed = barAt (e.position);
        clip.begin ("Velocity");
        if (grabbed < 0) { drag = Drag::sweep; return; }
        auto& n = clip.notes[(size_t) grabbed];
        if (! n.selected) clip.selectOnly (grabbed);
        if (e.mods.isCommandDown() || e.mods.isAltDown())
        {
            for (auto& k : clip.notes) if (k.selected) k.velocity = 0.8f;
            clip.changed();
            clip.commit();
            return;
        }
        origin = clip.notes;
        path.begin (e);
        drag = Drag::velocity;
    }
    void dragVelocity (const juce::MouseEvent& e)
    {
        const float by = -path.move (e).y / ((float) kLane - 10.0f);
        for (size_t i = 0; i < clip.notes.size(); ++i) if (clip.notes[i].selected) clip.notes[i].velocity = juce::jlimit (1.0f / 127.0f, 1.0f, origin[i].velocity + by);
        clip.changed();
    }
    /** From an empty place: every bar the mouse passes takes its height. */
    void sweepVelocity (const juce::MouseEvent& e)
    {
        const float a = juce::jmin (last.x, e.position.x) - 2.0f, b = juce::jmax (last.x, e.position.x) + 2.0f;
        for (auto& n : clip.notes)
            if (const float x = xOf (n.start) + 2.0f; x >= a && x <= b)
            {
                const float t = std::abs (e.position.x - last.x) < 1.0f ? 1.0f : juce::jlimit (0.0f, 1.0f, (x - last.x) / (e.position.x - last.x));
                n.velocity = levelAt (last.y + (e.position.y - last.y) * t);
                clip.changed();
            }
    }
    void typeVelocity (int i)
    {
        const auto n = clip.notes[(size_t) i];
        const int x = juce::jlimit (kKeys + 22, right() - 22, juce::roundToInt (xOf (n.start)));
        entry.open (*this, juce::Rectangle<int> (40, 18).withCentre ({ x, lane().getCentreY() }), juce::String (juce::roundToInt (n.velocity * 127.0f)), [this, n] (const juce::String& typed)
        {
            if (! typed.containsAnyOf ("0123456789")) return;
            const float v = juce::jlimit (1.0f, 127.0f, st::params::plainNumbers (typed).getFloatValue()) / 127.0f;
            clip.begin ("Velocity");
            for (auto& k : clip.notes) if (k.note == n.note && std::abs (k.start - n.start) < 0.001f) k.velocity = v;
            clip.changed();
            clip.commit();
        });
    }

    //==============================================================================
    /** Adds notes and selects them; what lies behind the end is left out. */
    void add (std::vector<Note> group, const juce::String& name)
    {
        std::erase_if (group, [this] (auto& n) { return n.start > clip.length() - kShortest; });
        if (group.empty()) return;
        if (clip.notes.size() + group.size() > (size_t) kMaxClipNotes) { sayFull(); return; }
        clip.begin (name);
        for (auto& n : clip.notes) n.selected = false;
        for (auto n : group) { n.selected = true; n.length = juce::jmin (n.length, clip.length() - n.start); clip.notes.push_back (n); }
        clip.changed();
        clip.commit();
    }
    void nudge (float beats, int steps)
    {
        if (clip.numSelected() == 0) return;
        for (auto& n : clip.notes) if (n.selected && (n.start + beats < -0.0001f || n.start + beats > clip.length() - kShortest || n.note + steps < 0 || n.note + steps > 127)) return;
        clip.begin ("Move notes");
        for (auto& n : clip.notes) if (n.selected) { n.start = juce::jmax (0.0f, n.start + beats); n.note += steps; }
        clip.changed();
        clip.commit();
        for (auto& n : clip.notes) if (n.selected) { setLow (juce::jlimit (n.note - kRows + 1, n.note, low)); break; }
    }
    void showMenu()
    {
        juce::Component::SafePointer<Roll> safe (this);
        auto then = [safe] (void (Roll::*f)()) { return [safe, f] { if (safe != nullptr) (safe.getComponent()->*f)(); }; };
        const bool any = clip.numSelected() > 0;
        juce::PopupMenu m;
        m.addItem ("Remove", any, false, [safe] { if (safe != nullptr) safe->removeSelected ("Remove notes"); });
        m.addItem ("Duplicate", ! clip.notes.empty(), false, then (&Roll::duplicate));
        m.addItem ("Copy", ! clip.notes.empty(), false, then (&Roll::copy));
        m.addItem ("Paste", ! copiedNotes().empty(), false, then (&Roll::paste));
        m.addSeparator();
        m.addItem ("Select all", ! clip.notes.empty(), false, [safe] { if (safe != nullptr) { for (auto& n : safe->clip.notes) n.selected = true; ++safe->clip.version; } });
        m.addItem ("Octave up", any, false, [safe] { if (safe != nullptr) safe->nudge (0.0f, 12); });
        m.addItem ("Octave down", any, false, [safe] { if (safe != nullptr) safe->nudge (0.0f, -12); });
        st::showMenu (m, this, {}, true);
    }

    //==============================================================================
    static juce::Colour colourOf (float velocity) { return juce::Colour (0xff4b4740).interpolatedWith (ivory(), juce::jlimit (0.0f, 1.0f, velocity)); }
    void paintNote (juce::Graphics& g, const Note& n, bool over) const
    {
        const auto r = boundsOf (n);
        const float radius = juce::jmin (2.2f, r.getWidth() * 0.4f);
        g.setColour (colourOf (n.velocity));
        g.fillRoundedRectangle (r, radius);
        if (r.getWidth() > 9.0f) { g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRect (r.getRight() - 3.2f, r.getY() + 1.6f, 1.0f, r.getHeight() - 3.2f); }
        if (! n.selected && ! over) return;
        g.setColour (n.selected ? source (0) : white().withAlpha (0.7f));
        g.drawRoundedRectangle (r, radius, n.selected ? 1.5f : 1.0f);
    }
    void paintVelocity (juce::Graphics& g, const Note& n, bool over) const
    {
        const float x = xOf (n.start) + 0.5f, y = yOfLevel (n.velocity), base = (float) lane().getBottom() - 3.0f;
        const auto c = n.selected ? source (0) : over ? white() : colourOf (n.velocity);
        g.setColour (c.withAlpha (0.55f));
        g.fillRect (x, y, 2.6f, base - y);
        g.setColour (c);
        g.fillRoundedRectangle (x - 1.2f, y - 1.5f, 5.0f, 3.0f, 1.5f);
    }
    void paintKeys (juce::Graphics& g) const
    {
        for (int i = 0; i < kRows; ++i)
        {
            const int note = low + i, step = note - kRoot;
            const auto r = rowOf (note).withX (0.0f).withWidth ((float) kKeys);
            g.setColour (step == 0 ? ivory() : juce::Colour (0xff2e2c33));
            g.fillRect (r.reduced (0.5f, 0.0f).withTrimmedTop (0.6f));
            if (isBlack (note)) { g.setColour (juce::Colour (0xff100f13)); g.fillRoundedRectangle (r.withWidth ((float) kKeys * 0.56f), 1.5f); }
            if (step % 12 == 0 || ((step % 12) + 12) % 12 == 7)
                text (g, stepName (note), (float) kKeys - 5.0f, r.getBottom() - 1.2f, 8.5f, step == 0 ? st::Theme::get().silkFace : step % 12 == 0 ? ink() : dim(), Anchor::right, step % 12 == 0 ? Weight::bold : Weight::medium);
        }
    }
    /** All 128 rows in a strip at the right, with the notes and the part that is shown. */
    void paintScroll (juce::Graphics& g) const
    {
        const juce::Rectangle<float> r ((float) right() + 5.0f, (float) kRuler, (float) kBar - 5.0f, (float) roll().getHeight());
        g.setColour (juce::Colour (0xff0c0b0e));
        g.fillRoundedRectangle (r, 3.0f);
        const float each = r.getHeight() / 128.0f;
        g.setColour (white().withAlpha (drag == Drag::scroll ? 0.3f : 0.15f));
        g.fillRoundedRectangle (r.withTop (r.getBottom() - (float) (low + kRows) * each).withHeight ((float) kRows * each), 3.0f);
        g.setColour (ivory().withAlpha (0.8f));
        for (auto& n : clip.notes) g.fillRect (r.getX() + 1.5f, r.getBottom() - ((float) n.note + 1.0f) * each, r.getWidth() - 3.0f, 1.2f);
    }
};

//==============================================================================
/** "A", with a dot while the clip has notes. */
class SlotChip : public ParamChip
{
public:
    SlotChip (Services& s, int i) : ParamChip (s, ids::clipSlot, i, letter (i), ivory()), proc (s.getProcessor()), slot (i)
    {
        setComponentID ("slot" + letter (i));
        setTooltip ("Clip " + letter (i));
    }
    void look() { if (const bool now = proc.patch.getClip (slot).count > 0; now != filled) { filled = now; repaint(); } }
    void paint (juce::Graphics& g) override
    {
        ParamChip::paint (g);
        if (filled) { g.setColour (isOn() ? white() : ivory().withAlpha (0.7f)); g.fillEllipse ((float) getWidth() - 6.5f, 3.5f, 3.0f, 3.0f); }
    }
private:
    StSynthProcessor& proc;
    const int slot;
    bool filled = false;
};

class ClipEditor : public st::Popover, public Ticking, private juce::ChangeListener
{
public:
    explicit ClipEditor (Services& s)
        : Popover ("Clip"), services (s), proc (s.getProcessor()), clip (proc), roll (s, clip), on (s, ids::clipOn, ivory(), Switch::Look::slide),
          gridChip ({}, [this] { showGrids(); }), patternChip ("Patterns", [this] { showPatterns(); })
    {
        setComponentID ("clipEditor");
        juce::Component::setTitle ("Clip");
        for (int i = 0; i < kNumClips; ++i) addAndMakeVisible (*slots.emplace_back (std::make_unique<SlotChip> (s, i)));
        for (int b : { 1, 2, 4, 8 })
        {
            auto& c = *lengths.emplace_back (std::make_unique<Chip> (juce::String (b), [this, b] { setBars (b); }));
            c.isLit = [this, b] { return clip.bars == b; };
            c.setComponentID ("bars" + juce::String (b));
            c.setTooltip (b == 1 ? juce::String ("One bar long") : juce::String (b) + " bars long");
            addAndMakeVisible (c);
        }
        on.setTooltip ("On: a held key plays the clip, transposed");
        on.setComponentID ("on");
        gridChip.setArrow (true);
        gridChip.setTooltip ("Where notes snap to");
        gridChip.setComponentID ("grid");
        patternChip.setArrow (true);
        patternChip.setTooltip ("Ready patterns, and what can be done with the whole clip");
        patternChip.setComponentID ("patterns");
        for (juce::Component* c : std::initializer_list<juce::Component*> { &on, &gridChip, &patternChip, &roll }) addAndMakeVisible (c);
        setGrid (juce::jlimit (0, (int) std::size (kGrids) - 1, services.getShown ("clipgrid", 3)));
        roll.clipReplaced();
        proc.patch.addChangeListener (this);
        lookAtSlots();
    }
    ~ClipEditor() override { proc.patch.removeChangeListener (this); }

    void tick (double dt) override
    {
        if (const auto news = clip.tick (dt); news == ClipModel::News::otherSlot) roll.clipReplaced();
        else if (news == ClipModel::News::changed) roll.notesReplaced();
        roll.tick (dt);
        for (auto& c : lengths) c->refresh();
        if (stale) { stale = false; lookAtSlots(); }
        const int n = (int) clip.notes.size();
        const bool full = roll.isFull();
        const auto now = full ? "Full: " + juce::String (kMaxClipNotes) + " notes are the most" : n == 0 ? juce::String ("Empty") : juce::String (n) + (n == 1 ? " note" : " notes");
        if (now != status) { status = now; warning = full; repaint(); }
    }
    void paintContent (juce::Graphics& g) override
    {
        const auto h = getHeaderBounds().toFloat();
        text (g, "Bars", barsAt, h.getCentreY() + 3.8f, 10.5f, quiet());
        text (g, status, h.getRight(), h.getCentreY() + 3.8f, 10.5f, warning ? envelope() : quiet(), Anchor::right, Weight::semibold, h.getRight() - (float) patternChip.getRight() - 8.0f);
    }
    bool keyPressed (const juce::KeyPress& k) override { return roll.keyPressed (k) || Popover::keyPressed (k); }

    /** What the menu "Patterns" does, by its numbers. */
    enum { kDouble = 1, kHalf, kHumanise, kClear, kFirstPattern = 100 };
    void handleCommandMessage (int what) override
    {
        switch (what)
        {
            case kDouble:   makeDouble(); return;
            case kHalf:     makeHalf(); return;
            case kHumanise: humanise(); return;
            case kClear:    clear(); return;
            default:        break;
        }
        if (what >= kFirstPattern && what < kFirstPattern + (int) patterns().size()) usePattern (patterns()[(size_t) (what - kFirstPattern)]);
    }

private:
    Services& services;
    StSynthProcessor& proc;
    ClipModel clip;
    Roll roll;
    Switch on;
    std::vector<std::unique_ptr<SlotChip>> slots;
    std::vector<std::unique_ptr<Chip>> lengths;
    Chip gridChip, patternChip;
    int gridIndex = 3;
    float barsAt = 0.0f;
    juce::String status;
    bool warning = false, stale = false;

    void setGrid (int i)
    {
        gridIndex = i;
        services.setShown ("clipgrid", i);
        roll.setGrid (kGrids[i].beats);
        gridChip.setText ("Grid " + juce::String (kGrids[i].name).toLowerCase().replace ("t", "T"));
    }
    void setBars (int bars)
    {
        if (bars == clip.bars) return;
        clip.begin ("Clip length");
        clip.bars = bars;
        clip.changed();
        clip.commit();
    }
    void usePattern (const Pattern& p)
    {
        clip.begin ("Pattern " + juce::String (p.name));
        clip.bars = p.bars;
        clip.notes.clear();
        for (auto& s : p.steps) clip.notes.push_back ({ { s.start * 0.25f, s.length * 0.25f, kRoot + s.step, s.velocity }, false });
        clip.changed();
        clip.commit();
        roll.clipReplaced();
    }
    void clear()
    {
        clip.begin ("Clear clip");
        clip.notes.clear();
        clip.changed();
        clip.commit();
    }
    /** Twice as long, the notes repeated. */
    void makeDouble()
    {
        if (! canDouble()) return;
        const float by = clip.length();
        clip.begin ("Double clip");
        clip.bars *= 2;
        for (size_t i = 0, n = clip.notes.size(); i < n; ++i) { auto copy = clip.notes[i]; copy.start += by; copy.selected = false; clip.notes.push_back (copy); }
        clip.changed();
        clip.commit();
    }
    /** The first half alone. */
    void makeHalf()
    {
        if (clip.bars < 2) return;
        clip.begin ("Half clip");
        clip.bars /= 2;
        clip.changed();
        clip.commit();
    }
    void humanise()
    {
        auto& random = juce::Random::getSystemRandom();
        auto about = [&random] { return random.nextFloat() - random.nextFloat(); };
        clip.begin ("Humanise clip");
        for (auto& n : clip.notes)
            if (roll.takes (n))
            {
                n.start = juce::jlimit (0.0f, clip.length() - kShortest, n.start + 0.03f * about());
                n.velocity = juce::jlimit (0.1f, 1.0f, n.velocity + 0.12f * about());
            }
        clip.changed();
        clip.commit();
    }
    bool canDouble() const { return clip.bars < 8 && 2 * (int) clip.notes.size() <= kMaxClipNotes; }
    void changeListenerCallback (juce::ChangeBroadcaster*) override { stale = true; }
    void lookAtSlots() { for (auto& c : slots) c->look(); }
    void showGrids()
    {
        juce::Component::SafePointer<ClipEditor> safe (this);
        juce::PopupMenu m;
        for (int i = 0; i < (int) std::size (kGrids); ++i) m.addItem (kGrids[i].name, true, i == gridIndex, [safe, i] { if (safe != nullptr) safe->setGrid (i); });
        st::showMenu (m, &gridChip);
    }
    void showPatterns()
    {
        juce::PopupMenu m;
        juce::String group;
        for (size_t i = 0; i < patterns().size(); ++i)
        {
            const auto& p = patterns()[i];
            if (group != p.group) { group = p.group; m.addSectionHeader (group); }
            m.addItem (kFirstPattern + (int) i, p.name);
        }
        m.addSeparator();
        const bool any = ! clip.notes.empty();
        m.addItem (kDouble, "Double, notes repeated", any && canDouble());
        m.addItem (kHalf, "Half, first part kept", clip.bars > 1);
        m.addItem (kHumanise, "Humanise", any);
        m.addItem (kClear, "Clear", any);
        juce::Component::SafePointer<ClipEditor> safe (this);
        st::showMenu (m, &patternChip, [safe] (int chosen) { if (safe != nullptr) safe->handleCommandMessage (chosen); });
    }
    void layoutContent (juce::Rectangle<int> r) override
    {
        const auto h = getHeaderBounds();
        const int y = h.getCentreY() - 10;
        int x = h.getX();
        on.setBounds (x - 4, y + 1, 24, 18); x += 30;
        for (auto& c : slots) { c->setBounds (x, y, 26, 20); x += 29; }
        barsAt = (float) (x + 11); x += 40;
        for (auto& c : lengths) { c->setBounds (x, y, 22, 20); x += 25; }
        x += 11;
        gridChip.setBounds (x, y, 84, 20); x += 90;
        patternChip.setBounds (x, y, 80, 20);
        roll.setBounds (r.withSize (kWidth, kHeight));
    }
};

}

std::unique_ptr<st::Popover> makeClipEditor (Services& s, juce::Point<int>& size)
{
    size = { kWidth + 36, kHeight + 62 };                   // the popover's own padding and title
    return std::make_unique<ClipEditor> (s);
}

} // namespace stsynth
