#include "Harness.h"
#include <st_shell/testing/st_gestures.h>
#include <ui/Panels.h>
#if JUCE_MAC
 #include <objc/message.h>
 #include <objc/runtime.h>
#endif

// What the hand can do in the wrong moment: a second press, a preset or an undo in the middle of a drag, the wheel in a drag,
// Shift pressed on the way, a window that closes. And what every control says of itself.
using namespace stsynth;
using st::testing::click;
using st::testing::doubleClick;
using st::testing::mouseEvent;
using test::check;

namespace
{
// ---- native menus: read instead of opened; the entry with the path `pick` ("A/B") is chosen
juce::String pick;
juce::StringArray offered;
int menusShown = 0;
#if JUCE_MAC
template <typename R, typename... A> R send (id o, const char* s, A... a) { return reinterpret_cast<R (*) (id, SEL, A...)> (objc_msgSend) (o, sel_registerName (s), a...); }
void readMenu (id menu, const juce::String& before)
{
    const long n = send<long> (menu, "numberOfItems");
    for (long i = 0; i < n; ++i)
    {
        id item = send<id> (menu, "itemAtIndex:", i);
        if (send<BOOL> (item, "isSeparatorItem")) continue;
        const auto title = before + juce::String::fromUTF8 (send<const char*> (send<id> (item, "title"), "UTF8String"));
        if (id sub = send<id> (item, "submenu")) readMenu (sub, title + "/");
        else if (offered.add (title); pick.isNotEmpty() && title == pick) send<void> (send<id> (item, "target"), "itemChosen:", item);
    }
}
BOOL popUp (id menu, SEL, id, CGPoint, id) { ++menusShown; offered.clear(); readMenu (menu, {}); return YES; }
void catchMenus()
{
    static bool done = false;
    if (std::exchange (done, true)) return;
    if (Method m = class_getInstanceMethod ((Class) objc_getClass ("NSMenu"), sel_registerName ("popUpMenuPositioningItem:atLocation:inView:"))) method_setImplementation (m, reinterpret_cast<IMP> (&popUp));
}
#else
void catchMenus() {}                    // the menus are windows of JUCE there: what is in them is checked on macOS
#endif

/** Hears what a host hears: values that change outside of a gesture, gestures within gestures or left open. */
struct Host : juce::AudioProcessorListener
{
    explicit Host (StSynthProcessor& s) : p (s) { p.addListener (this); }
    ~Host() override { p.removeListener (this); }
    void audioProcessorParameterChanged (juce::AudioProcessor*, int i, float) override { if (open[i] <= 0) ++outside; }
    void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails&) override {}
    void audioProcessorParameterChangeGestureBegin (juce::AudioProcessor*, int i) override { if (++open[i] > 1) ++nested; }
    void audioProcessorParameterChangeGestureEnd (juce::AudioProcessor*, int i) override { --open[i]; }
    int left() const { int n = 0; for (auto& [i, k] : open) n += std::abs (k); return n; }
    bool isClean() const { return outside == 0 && nested == 0 && left() == 0; }
    juce::String text() const { return juce::String (outside) + " outside, " + juce::String (nested) + " nested, " + juce::String (left()) + " left open"; }
    std::map<int, int> open;
    int outside = 0, nested = 0;
    StSynthProcessor& p;
};

struct Win
{
    test::InitSynth p;
    std::unique_ptr<StSynthEditor> ed;
    explicit Win (int preset = 1, ViewKind view = ViewKind::home)
    {
        catchMenus();
        test::open (p);
        p.presets.loadPreset (preset);
        test::pumpUntilReady (p);
        ed.reset (dynamic_cast<StSynthEditor*> (p.createEditor()));
        ed->setSize (StSynthEditor::designWidth, StSynthEditor::designHeight);
        if (view != ViewKind::home) ed->showView (view);
        settle();
        forget();
    }
    void forget() { st::StateUndoManager::takeValuesOf (&p.undoManager); p.undoManager.clearUndoHistory(); }
    void settle (int ms = 40, int frames = 8)
    {
        st::pumpMessages (0.001 * ms);
        for (int i = 0; i < frames; ++i) { block(); ed->tick (1.0 / 60.0); }
        st::pumpMessages (0.002);
    }
    void block() { juce::AudioBuffer<float> b (2, 400); juce::MidiBuffer m; p.processBlock (b, m); }
    int steps() { st::StateUndoManager::takeValuesOf (&p.undoManager); return p.undoManager.getUndoDescriptions().size(); }
    static juce::Component* look (juce::Component& root, const juce::String& id)
    {
        if (root.getComponentID() == id) return &root;
        for (auto* c : root.getChildren()) if (auto* f = look (*c, id)) return f;
        return nullptr;
    }
    juce::Component& find (const juce::String& id) { auto* c = look (*ed, id); check (c != nullptr, id + " is there"); return c != nullptr ? *c : *ed; }
    template <typename T> std::vector<T*> all()
    {
        std::vector<T*> found;
        std::vector<juce::Component*> s { ed.get() };
        while (! s.empty()) { auto* c = s.back(); s.pop_back(); if (auto* t = dynamic_cast<T*> (c)) found.push_back (t); for (auto* k : c->getChildren()) s.push_back (k); }
        return found;
    }
    juce::Component& controlOf (const juce::String& id)
    {
        for (auto* c : all<st::ParameterControl>()) if (c->getParameter().getParameterID() == id) return *c;
        check (false, id + " has a control");
        return *ed;
    }
};

juce::Point<float> middle (juce::Component& c) { return c.getLocalBounds().toFloat().getCentre(); }
juce::MouseEvent at (juce::Component& c, juce::Point<float> p, juce::Point<float> from, int mods = 0)
{
    const auto now = juce::Time::getCurrentTime();
    return { juce::Desktop::getInstance().getMainMouseSource(), p, juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | mods), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, now, from, now, 1, p != from };
}
constexpr int shift = juce::ModifierKeys::shiftModifier, command = juce::ModifierKeys::commandModifier;
/** As JUCE delivers it: the component, then the window as its listener, and messages while the button is down. */
void press (Win& w, juce::Component& c, juce::Point<float> p)
{
    c.mouseDown (at (c, p, p));
    w.ed->mouseDown (at (c, p, p));
    w.settle (30, 2);
    c.mouseUp (at (c, p, p));
    w.ed->mouseUp (at (c, p, p));
    w.settle (30, 2);
}
void wheel (juce::Component& c, juce::Point<float> p, float dy, bool reversed = false, bool smooth = true) { c.mouseWheelMove (mouseEvent (c, p), { 0.0f, dy, reversed, smooth, false }); }
juce::String tipOf (juce::Component& c) { auto* t = dynamic_cast<juce::TooltipClient*> (&c); return t != nullptr ? t->getTooltip() : juce::String(); }
int differing (const juce::Image& a, const juce::Image& b)
{
    int n = 0;
    for (int y = 0; y < a.getHeight(); ++y) for (int x = 0; x < a.getWidth(); ++x) n += a.getPixelAt (x, y) != b.getPixelAt (x, y) ? 1 : 0;
    return n;
}
juce::Image pictureOf (juce::Component& c) { return c.createComponentSnapshot (c.getLocalBounds(), true, 2.0f); }

/** Eight drawn frames in the editor of A; `before`: what one undo goes back to. */
juce::Component& openFrames (Win& w, const juce::String& before = {})
{
    test::set (w.p, "a_type", 0.0f);
    w.settle();
    if (before.isNotEmpty()) { w.p.library.choose (0, SourceType::wavetable, before); w.settle(); }
    juce::String eight = "drawn:";
    for (int i = 0; i < 8; ++i) eight << (i ? ";" : "") << "1,0." << (i + 1);
    w.p.library.choose (0, SourceType::wavetable, eight);
    w.ed->showContentEditor (0);
    w.settle();
    return w.find ("frames");
}
juce::Point<float> tile (int i) { return { 80.0f * (float) i + 30.0f, 20.0f }; }
}

//==============================================================================
static test::Suite roomy ("Window: every control of a panel has its room", []
{
    Win w;
    std::vector<std::pair<juce::String, std::function<void()>>> panels {
        { "clip", [&] { w.ed->showClip(); } },
        { "arp", [&] { press (w, *w.all<PlayStrip>().front(), { 100.0f, 37.0f }); } }, { "source D", [&] { press (w, w.find ("d_open"), middle (w.find ("d_open"))); } } };
    for (int f = 0; f < kNumFx; ++f) panels.emplace_back ("effect " + juce::String (f), [&w, f] { w.ed->showEffect ((Fx) f, *w.ed); });
    for (int t = 0; t < 4; ++t) panels.emplace_back ("editor " + sourceTypeNames()[t], [&w, t] { test::set (w.p, "a_type", (float) t); w.settle(); w.ed->showContentEditor (0); });
    for (auto& [name, open] : panels)
    {
        open();
        w.settle();
        int controls = 0;
        juce::StringArray cut;
        std::function<void (juce::Component&)> walk = [&] (juce::Component& c)
        {
            if (! c.isVisible()) return;
            const bool dial = dynamic_cast<Dial*> (&c) != nullptr;                          // has room for a caption, also where it shows none
            if (dynamic_cast<Control*> (&c) != nullptr || dial)
            {
                ++controls;
                if (c.getHeight() < 14 || c.getWidth() < 14 || (! dial && ! c.getParentComponent()->getLocalBounds().contains (c.getBounds()))) cut.add (c.getTitle() + " " + c.getBounds().toString());
            }
            for (auto* k : c.getChildren()) walk (*k);
        };
        for (auto* panel : w.all<st::Popover>()) walk (*panel);
        check (controls > 0 && cut.isEmpty(), name + ": " + juce::String (controls) + " controls, cut: " + cut.joinIntoString ("; "));
        w.ed->closePopover();
        w.settle();
    }
});

static test::Suite toggles ("Gestures: a second press on what opened a panel closes it", []
{
    Win w;
    auto& strip = *w.all<PlayStrip>().front();
    struct { juce::Component& part; juce::Point<float> at; const char* key; } parts[] = {
        { strip, { 100.0f, 15.0f }, "clip" }, { strip, { 100.0f, 37.0f }, "arp" }, { w.find ("a_edit"), middle (w.find ("a_edit")), "content0" }, { w.find ("d_open"), middle (w.find ("d_open")), "d_panel" } };
    for (auto& p : parts)
    {
        press (w, p.part, p.at);
        check (w.ed->isPopoverOpen (p.key), juce::String (p.key) + " opens");
        press (w, p.part, p.at);
        check (! w.ed->isPopoverOpen (p.key), juce::String (p.key) + " closes with the second press");
        press (w, p.part, p.at);
        check (w.ed->isPopoverOpen (p.key), juce::String (p.key) + " opens again with the third");
        w.ed->closePopover();
        w.settle();
    }
    strip.mouseDown (at (strip, { 100.0f, 37.0f }, { 100.0f, 37.0f }));
    strip.mouseUp (at (strip, { 420.0f, -200.0f }, { 100.0f, 37.0f }));
    w.settle();
    check (! w.ed->isPopoverOpen ("clip") && ! w.ed->isPopoverOpen ("arp"), "a press that is let go elsewhere opens nothing");
});

#if JUCE_MAC
static test::Suite drawInside ("Gestures: Draw... in the open editor", []
{
    Win w;
    test::set (w.p, "a_type", 0.0f);
    w.settle();
    w.ed->showContentEditor (0);
    w.settle();
    ContentStepper* name = nullptr;
    for (auto* c : w.find ("contentEditor").getChildren()) if (auto* s = dynamic_cast<ContentStepper*> (c)) name = s;
    check (name != nullptr, "the editor shows the name");
    if (name == nullptr) return;
    const int before = menusShown;
    pick = "Draw...";
    press (w, *name, middle (*name));
    pick = {};
    check (menusShown > before, "its menu opens");
    check (w.ed->isPopoverOpen ("content0"), "the editor stays open");
});
#endif

static test::Suite closedMeanwhile ("Gestures: the plug-in goes while the scale menu is open", []
{
    auto w = std::make_unique<Win>();
    auto& strip = *w->all<PlayStrip>().front();
    pick = "Dorian";
    strip.mouseUp (at (strip, { 100.0f, 59.0f }, { 100.0f, 59.0f }));
    // the menu is posted, and so is what was chosen: the plug-in goes in between
    struct Close : juce::CallbackMessage { std::unique_ptr<Win>& w; explicit Close (std::unique_ptr<Win>& x) : w (x) {} void messageCallback() override { w = nullptr; } };
    (new Close (w))->post();
    st::pumpMessages (0.2);
    pick = {};
    check (w == nullptr, "nothing asks for it any more");
});

//==============================================================================
static test::Suite framesUndo ("Gestures: undo takes frames away under a dragged tile", []
{
    for (int i : { 1, 5, 7 })
    {
        Win w;
        auto& row = openFrames (w, "drawn:1,0.5;1,0.2");
        const auto from = tile (i), to = from.translated (i == 1 ? 400.0f : 60.0f, 0.0f);
        row.mouseDown (at (row, from, from));
        row.mouseDrag (at (row, to, from));
        w.p.undoLastStep();
        w.settle();
        pictureOf (row);
        row.mouseDrag (at (row, to, from));
        row.mouseUp (at (row, to, from));
        w.settle();
        check (w.p.patch.getContent (0).table == "drawn:1,0.5;1,0.2", "tile " + juce::String (i + 1) + ": the two frames stay as undo brought them: " + w.p.patch.getContent (0).table);
    }
});
static test::Suite framesDelete ("Gestures: Delete while a tile is dragged", []
{
    for (auto [i, by] : { std::pair { 7, -20.0f }, { 1, 480.0f } })
    {
        Win w;
        auto& row = openFrames (w);
        const auto from = tile (i), to = from.translated (by, 0.0f);
        row.mouseDown (at (row, from, from));
        row.mouseDrag (at (row, to, from));
        w.find ("contentEditor").keyPressed (juce::KeyPress (juce::KeyPress::backspaceKey));
        pictureOf (row);
        row.mouseUp (at (row, to, from));
        w.settle();
        const auto frames = juce::StringArray::fromTokens (w.p.patch.getContent (0).table.fromFirstOccurrenceOf (":", false, false), ";", "");
        check (frames.size() == 7 || frames.size() == 8, "whole frames are left: " + juce::String (frames.size()));
    }
});
static test::Suite boxPaste ("Gestures: notes arrive while a box is drawn in the roll", []
{
    // what the box knows of the notes ends before the new ones: these keep their own selection
    for (bool outside : { false, true })
    {
        Win w;
        Clip c;
        c.bars = 8; c.count = 16;
        for (int i = 0; i < 16; ++i) c.notes[(size_t) i] = { (float) i, 0.5f, 60 + i % 4, 0.8f };
        const int slot = w.p.getChoice (ids::clipSlot);
        w.p.patch.setClip (slot, c);
        w.settle();
        w.ed->showClip();
        w.settle();
        auto& roll = w.find ("roll");
        const juce::Point<float> from (60.0f, 17.0f);
        auto to = [&] (float d) { return at (roll, from.translated (d, d), from, shift); };
        roll.mouseDown (at (roll, from, from, shift));
        roll.mouseDrag (to (2.0f));
        if (outside)
        {
            for (int i = 0; i < 16; ++i) { c.notes[(size_t) (16 + i)] = c.notes[(size_t) i]; c.notes[(size_t) (16 + i)].start += 16.0f; }
            c.count = 32;
            w.p.patch.beginStep ("Clip");
            w.p.patch.setClip (slot, c);
        }
        else roll.keyPressed (juce::KeyPress ('d', command, 0));
        w.settle();
        roll.mouseDrag (to (3.0f));
        roll.mouseUp (to (3.0f));
        w.settle();
        check (w.p.patch.getClip (slot).count == 32, "sixteen notes more: " + juce::String (w.p.patch.getClip (slot).count));
        roll.keyPressed (juce::KeyPress (juce::KeyPress::deleteKey));
        w.settle();
        const int left = w.p.patch.getClip (slot).count;
        check (left == (outside ? 32 : 16), juce::String (outside ? "from outside, unselected" : "duplicated, selected") + ": Delete leaves " + juce::String (left));
    }
});

static test::Suite padsMeanwhile ("Gestures: chords go while a pad is held", []
{
    const juce::Point<float> grip { 80.0f, 40.0f };
    {
        Win w (1, ViewKind::chord);
        const int last = (int) w.p.patch.getChords().size() - 1;
        auto& pad = w.find ("pad" + juce::String (last));
        pad.mouseDown (at (pad, grip, grip));
        w.settle();
        w.p.presets.loadPreset (0);
        w.settle();
        const auto now = w.p.patch.getChords();
        check ((int) now.size() < last, "the other preset has fewer chords");
        pad.mouseDrag (at (pad, grip.translated (20.0f, 0.0f), grip));
        w.settle();
        pad.mouseUp (at (pad, grip.translated (20.0f, 0.0f), grip));
        w.settle();
        check (w.p.patch.getChords() == now, "the chords of the preset stay as they are");
        int keys = 0;
        for (int k = 0; k < 128; ++k) keys += w.p.engine.getPerformer().isKeyDown (k) ? 1 : 0;
        check (keys == 0, "no key hangs");
    }
    {
        Win w (1, ViewKind::chord);
        const auto chords = w.p.patch.getChords();
        auto& pad = w.find ("pad" + juce::String ((int) chords.size()));
        click (pad, grip);                                  // Add chord
        w.settle();
        check (w.p.patch.getChords().size() == chords.size() + 1, "a chord is added");
        pad.mouseDown (at (pad, grip, grip));
        w.settle();
        w.p.undoLastStep();                                 // the press has selected: undo takes the chord itself
        w.settle();
        pad.mouseDrag (at (pad, grip.translated (-20.0f, 0.0f), grip));
        pad.mouseUp (at (pad, grip.translated (-20.0f, 0.0f), grip));
        w.settle();
        check (w.p.patch.getChords() == chords, "undo in the middle: the chords are those of before");
    }
});

static test::Suite mapMeanwhile ("Gestures: a preset while a point of the path is held", []
{
    Win w (1, ViewKind::blend);
    auto& map = w.find ("blend-map");
    const auto s = w.p.patch.getPath();
    const juce::Point<float> from { s.points[0].x * (float) map.getWidth(), s.points[0].y * (float) map.getHeight() };
    map.mouseMove (at (map, from, from));
    map.mouseDown (at (map, from, from));
    map.mouseDrag (at (map, from.translated (8.0f, 5.0f), from));
    w.p.presets.loadPreset (0);
    w.settle();
    const auto was = w.p.patch.getPath();
    map.mouseDrag (at (map, from.translated (30.0f, -9.0f), from));
    w.settle();
    map.mouseUp (at (map, from.translated (30.0f, -9.0f), from));
    w.settle();
    const auto now = w.p.patch.getPath();
    bool same = was.count == now.count;
    for (int k = 0; same && k < now.count; ++k) same = juce::Point<float> (was.points[(size_t) k].x, was.points[(size_t) k].y).getDistanceFrom ({ now.points[(size_t) k].x, now.points[(size_t) k].y }) < 1.0e-4f;
    check (same, "the path of the preset stays as it is");
});

//==============================================================================
static test::Suite wheelTurns ("Gestures: one turn of the wheel is one undo step", []
{
    Win home;
    test::set (home.p, "a_random", 50.0f); test::set (home.p, "f1_cutoff", 900.0f);
    Win chord (1, ViewKind::chord);
    struct Case { Win& w; juce::Component& c; juce::Point<float> at; const char* id; };
    const Case cases[] = { { home, home.find ("a_fine"), { 20.0f, 8.0f }, "a_fine" }, { home, home.find ("a_coarse"), { 20.0f, 8.0f }, "a_coarse" }, { home, home.find ("a_oct"), { 20.0f, 8.0f }, "a_oct" },
                           { home, home.find ("a_random"), middle (home.find ("a_random")), "a_random" }, { home, home.find ("f1_curve"), middle (home.find ("f1_curve")), "f1_curve" },
                           { home, home.find ("a_pos"), middle (home.find ("a_pos")), "a_pos" }, { home, home.find ("velocityCurve"), { 20.0f, 20.0f }, "velocityCurve" }, { home, home.find ("velocityAmount"), { 30.0f, 7.0f }, "velocityAmount" },
                           { home, home.find ("fxBar4"), { 10.0f, 5.0f }, "fxBar4" }, { home, home.find ("fxBar5"), { 10.0f, 5.0f }, "fxBar5" }, { chord, chord.find ("level0"), { 90.0f, 9.0f }, "level0" } };
    for (auto& c : cases)
    {
        c.w.settle();
        c.w.forget();
        Host host (c.w.p);
        for (int i = 0; i < 16; ++i) { wheel (c.c, c.at, i < 10 ? -0.05f : 0.03f); st::pumpMessages (0.005); }
        check (c.w.steps() == 1, juce::String (c.id) + ": " + juce::String (c.w.steps()) + " steps");
        check (host.isClean(), juce::String (c.id) + ": " + host.text());
    }

    home.ed->showEffect (Fx::eq, home.find ("fxTile5"));
    test::set (home.p, ids::fx (Fx::eq, "midfreq"), 1000.0f);
    test::set (home.p, ids::fx (Fx::eq, "midgain"), 0.0f);
    home.settle();
    home.forget();
    auto& curve = home.find ("eqCurve");
    const juce::Point<float> node ((float) curve.getWidth() * std::log2 (50.0f) / 9.9657843f, (float) curve.getHeight() * 0.5f);
    for (int i = 0; i < 16; ++i) wheel (curve, node, 0.02f);
    check (home.steps() == 1, "EQ curve: " + juce::String (home.steps()) + " steps");
});

static test::Suite oneFeel ("Gestures: every drag and every wheel is as slow as the family's", []
{
    Win home, chord (1, ViewKind::chord);
    struct Case { Win& w; juce::Component& c; juce::Point<float> at; const char* id; float sign; bool sideways; };
    const Case cases[] = { { home, home.controlOf ("a_pan"), middle (home.controlOf ("a_pan")), "a_pan", 1.0f, false }, { home, home.find ("a_fine"), { 20.0f, 8.0f }, "a_fine", 1.0f, false },
                           { home, home.find ("a_random"), middle (home.find ("a_random")), "a_random", 1.0f, false }, { home, home.find ("a_pos"), { 150.0f, 60.0f }, "a_pos", 1.0f, false },
                           { home, home.find ("velocityCurve"), { 20.0f, 20.0f }, "velocityCurve", -1.0f, false }, { home, home.find ("velocityAmount"), { 30.0f, 7.0f }, "velocityAmount", 1.0f, false },
                           { home, home.find ("fxBar4"), { 10.0f, 5.0f }, "fxBar4", 1.0f, true }, { home, home.controlOf ("v_tuning"), middle (home.controlOf ("v_tuning")), "v_tuning", 1.0f, false },
                           { chord, chord.find ("slope"), middle (chord.find ("slope")), "slope", 1.0f, false } };
    for (auto& c : cases)
    {
        auto& prm = dynamic_cast<st::ParameterControl&> (c.c).getParameter();
        const auto& range = prm.getNormalisableRange();
        const float close = 0.0015f + range.interval / (range.end - range.start), share = 96.0f / st::feel::pixelsFor (prm);
        const juce::String name = prm.getName (48);
        prm.setValueNotifyingHost (0.5f);
        c.w.settle();
        auto moved = [&] { const float by = prm.getValue() - 0.5f; prm.setValueNotifyingHost (0.5f); c.w.settle(); return by * c.sign; };
        auto drag = [&] (juce::Point<float> by, int mods)
        {
            c.c.mouseDown (at (c.c, c.at, c.at, mods));
            for (int i = 1; i <= 8; ++i) c.c.mouseDrag (at (c.c, c.at + by * (0.125f * (float) i), c.at, mods));
            c.c.mouseUp (at (c.c, c.at + by, c.at, mods));
            return moved();
        };
        for (auto way : { juce::Point<float> (0.0f, -96.0f), juce::Point<float> (96.0f, 0.0f) })
            if (way.x < 1.0f || c.sideways)
            {
                const float all = drag (way, 0), fine = drag (way, shift);
                check (std::abs (all - share) < close, name + ", 96 px: " + juce::String (all, 4) + " for " + juce::String (share, 4));
                check (std::abs (fine - share * st::feel::fine) < close, name + ", with Shift: " + juce::String (fine, 4));
            }
        const float notch = st::feel::wheelTarget (prm, 0.5f, 1.0f) - 0.5f;
        wheel (c.c, c.at, 0.3f, false, false);
        const float once = moved();
        check (std::abs (once - notch) < close, name + ", a notch: " + juce::String (once, 4) + " for " + juce::String (notch, 4));
        c.c.mouseWheelMove (mouseEvent (c.c, c.at), { 0.0f, 0.2f, false, true, true });
        check (juce::exactlyEqual (moved(), 0.0f), name + ": nothing once the fingers have left");
    }
});

static test::Suite smallThings ("Gestures: decibels, handles under the pointer, small moves of the wheel", []
{
    Win w;
    auto& out = w.controlOf (ids::outGain);
    test::set (w.p, ids::outGain, 0.0f);
    w.settle();
    wheel (out, middle (out), 0.3f, false, false);
    check (std::abs (test::get (w.p, ids::outGain) - 0.2f) < 0.001f, "Out, a notch is 0.2 dB: " + juce::String (test::get (w.p, ids::outGain)));
    test::set (w.p, ids::outGain, 0.0f);
    w.settle();
    out.mouseDown (at (out, middle (out), middle (out)));
    out.mouseDrag (at (out, middle (out).translated (0.0f, -60.0f), middle (out)));
    out.mouseUp (at (out, middle (out).translated (0.0f, -60.0f), middle (out)));
    check (std::abs (test::get (w.p, ids::outGain) - 6.0f) < 0.01f, "a pixel is 0.1 dB: " + juce::String (test::get (w.p, ids::outGain)));

    // the slider beside the picture of a source goes with the pointer, up and down only
    auto& picture = w.find ("a_picture");
    test::set (w.p, "a_pos", 50.0f);
    w.settle();
    const float tall = (float) picture.getHeight() - 28.0f;
    const juce::Point<float> cap ((float) picture.getWidth() - 9.0f, 20.0f + 0.5f * tall);
    picture.mouseDown (at (picture, cap, cap));
    picture.mouseDrag (at (picture, cap.translated (-60.0f, 0.0f), cap));
    const float aside = test::get (w.p, "a_pos");
    picture.mouseDrag (at (picture, cap.translated (-60.0f, -0.25f * tall), cap));
    picture.mouseUp (at (picture, cap.translated (-60.0f, -0.25f * tall), cap));
    check (std::abs (aside - 50.0f) < 0.01f && std::abs (test::get (w.p, "a_pos") - 75.0f) < 0.01f, "the slider of Position: " + juce::String (aside) + " aside, " + juce::String (test::get (w.p, "a_pos")) + " a quarter up");

    // two fingers, slowly, with Shift: less than a hundredth each time
    auto& coarse = w.find ("a_coarse");
    test::set (w.p, "a_coarse", 0.0f);
    w.settle();
    for (int i = 0; i < 40; ++i) coarse.mouseWheelMove (mouseEvent (coarse, { 20.0f, 8.0f }, 1, shift), { 0.0f, 0.0005f, false, true, false });
    check (std::abs (test::get (w.p, "a_coarse") - 0.16f) < 0.011f, "small moves over Coarse add up: " + juce::String (test::get (w.p, "a_coarse")));
});

static test::Suite wheelResting ("Gestures: the wheel stays with the point it began on while the mouse rests", []
{
    Win w;
    w.ed->showEffect (Fx::eq, w.find ("fxTile5"));
    const auto low = ids::fx (Fx::eq, "lowgain"), mid = ids::fx (Fx::eq, "midgain"), q = ids::fx (Fx::eq, "midq");
    test::set (w.p, low, 0.0f); test::set (w.p, mid, 0.0f);
    test::set (w.p, ids::fx (Fx::eq, "lowfreq"), 120.0f); test::set (w.p, ids::fx (Fx::eq, "midfreq"), 1000.0f);
    w.settle();
    w.forget();
    auto& curve = w.find ("eqCurve");
    auto pointAt = [&] (float hz) { return juce::Point<float> ((float) curve.getWidth() * std::log2 (hz / 20.0f) / 9.9657843f, (float) curve.getHeight() * 0.5f); };
    auto turn = [&] (juce::Point<float> p) { wheel (curve, p, 0.25f, false, false); curve.mouseMove (mouseEvent (curve, p)); w.ed->tick (1.0 / 60.0); };
    for (int i = 0; i < 60; ++i) turn (pointAt (120.0f));
    check (std::abs (test::get (w.p, low) - 12.0f) < 0.02f && w.steps() == 1, "60 notches: " + juce::String (test::get (w.p, low)) + " dB in " + juce::String (w.steps()) + " steps");
    const float wide = test::get (w.p, q);
    curve.mouseMove (mouseEvent (curve, pointAt (1000.0f)));
    turn (pointAt (1000.0f));
    check (test::get (w.p, q) > wide * 1.01f && std::abs (test::get (w.p, low) - 12.0f) < 0.02f, "over another point, at once: that one");

    // a depth in the matrix: undone in the middle of a turn, what follows is a step with its name
    const auto routes = w.p.patch.getRoutes();
    for (size_t i = 10; i < routes.size(); ++i) w.p.patch.removeRoute (routes[i].source, routes[i].target);      // (a longer table takes the wheel itself)
    w.p.patch.setRoute ({ srcLfo, target::indexOf ("a_pan"), 0.3f });
    w.ed->showMatrix();
    w.settle (350);
    w.forget();
    auto& row = w.find ("route" + juce::String ((int) w.p.patch.getRoutes().size()));
    const juce::Point<float> depth (430.0f, 12.0f);
    row.mouseMove (mouseEvent (row, depth));
    wheel (row, depth, 0.25f, false, false);
    w.p.undoLastStep();
    w.settle (5);
    wheel (row, depth, 0.25f, false, false);
    check (w.steps() == 1 && w.p.undoManager.getUndoDescription() == "Modulation depth", "the step is called \"" + w.p.undoManager.getUndoDescription() + "\"");
});

static test::Suite wheelReversed ("Gestures: the wheel turns every control the same way", []
{
    // a mouse with "natural" scrolling: the system turns the sign and says so
    Win w;
    for (auto* id : { "a_pan", "a_fine", "a_coarse", "a_oct", "a_random" })
    {
        auto& c = juce::String (id) == "a_pan" ? w.controlOf (id) : w.find (id);
        const float rest = juce::String (id) == "a_random" ? 50.0f : 0.0f;
        const auto p = juce::String (id) == "a_pan" ? dynamic_cast<st::Knob&> (c).getDialBounds().getCentre() : juce::Point<float> (20.0f, 8.0f);
        for (bool reversed : { false, true })
        {
            test::set (w.p, id, rest);
            w.settle();
            wheel (c, p, 0.3f, reversed, false);
            const float moved = test::get (w.p, id) - rest;
            check (reversed ? moved < 0.0f : moved > 0.0f, juce::String (id) + (reversed ? ", reversed: " : ": ") + juce::String (moved));
        }
    }
});

static test::Suite wheelChoices ("Gestures: the wheel on dials of a few steps", []
{
    for (auto v : { ViewKind::home, ViewKind::chord, ViewKind::blend })
    {
        Win w (1, v);
        for (auto* k : w.all<st::Knob>())
        {
            auto& prm = k->getParameter();
            if (tipOf (*k).startsWith ("Click to choose")) continue;         // rests until something is chosen for it
            prm.setValueNotifyingHost (0.0f);
            w.block();
            const auto p = k->getDialBounds().getCentre();
            for (int i = 0; i < 20; ++i) wheel (*k, p, 0.2f);
            check (prm.getValue() > 1.0e-4f, prm.getName (48) + " follows the wheel");
        }
    }
    // two points a frame, a tenth of a second long: a small move of two fingers
    Win w (1, ViewKind::blend);
    auto& prm = w.p.param (ids::blend ("div"));
    prm.setValueNotifyingHost (0.0f);
    w.settle();
    auto& c = w.find ("blend-div");
    for (int i = 0; i < 12; ++i) { wheel (c, middle (c), 0.004f); st::pumpMessages (0.008); }
    check (juce::roundToInt (prm.convertFrom0to1 (prm.getValue())) <= 2, "a small move goes a step or two, not to " + prm.getCurrentValueAsText());
});

static test::Suite wheelInDrag ("Gestures: the wheel in the middle of a drag", []
{
    Win w;
    w.ed->showEffect (Fx::eq, w.find ("fxTile5"));
    test::set (w.p, ids::fx (Fx::eq, "midfreq"), 1000.0f);
    test::set (w.p, ids::fx (Fx::eq, "midgain"), 0.0f);
    w.settle();
    auto& curve = w.find ("eqCurve");
    const juce::Point<float> node ((float) curve.getWidth() * std::log2 (50.0f) / 9.9657843f, (float) curve.getHeight() * 0.5f);
    const float q = test::get (w.p, ids::fx (Fx::eq, "midq"));
    w.forget();
    {
        Host host (w.p);
        curve.mouseDown (at (curve, node, node));
        curve.mouseDrag (at (curve, node.translated (10.0f, -5.0f), node));
        for (int i = 0; i < 5; ++i) wheel (curve, node.translated (10.0f, -5.0f), 0.05f);
        curve.mouseDrag (at (curve, node.translated (30.0f, -15.0f), node));
        curve.mouseUp (at (curve, node.translated (30.0f, -15.0f), node));
        check (host.isClean(), "EQ point: " + host.text());
        check (std::abs (test::get (w.p, ids::fx (Fx::eq, "midq")) - q) > 0.01f, "the wheel sets the width of the held point");
        check (w.steps() == 1, "it is one step with the drag: " + juce::String (w.steps()));
    }
    w.ed->closePopover();
    w.settle();
    for (auto* id : { "fxBar4", "fxBar5" })
    {
        auto& bar = w.find (id);
        Host host (w.p);
        bar.mouseDown (at (bar, { 10.0f, 5.0f }, { 10.0f, 5.0f }));
        bar.mouseDrag (at (bar, { 20.0f, 5.0f }, { 10.0f, 5.0f }));
        wheel (bar, { 20.0f, 5.0f }, 0.05f);
        bar.mouseDrag (at (bar, { 30.0f, 5.0f }, { 10.0f, 5.0f }));
        bar.mouseUp (at (bar, { 30.0f, 5.0f }, { 10.0f, 5.0f }));
        check (host.isClean(), juce::String (id) + ": " + host.text());
    }
});

static test::Suite shiftOnTheWay ("Gestures: Shift pressed in the middle of a drag", []
{
    Win w;
    Win chord (1, ViewKind::chord);
    /** The step the value (0..1) makes with one more pixel, Shift held, after a drag of `far`. */
    auto jump = [] (Win& win, juce::Component& c, juce::Point<float> from, juce::Point<float> far, const std::function<float()>& value)
    {
        c.mouseMove (at (c, from, from));
        c.mouseDown (at (c, from, from));
        c.mouseDrag (at (c, from + far * 0.5f, from));
        c.mouseDrag (at (c, from + far, from));
        const float before = value();
        const auto more = from + far + far / far.getDistanceFromOrigin();
        c.mouseDrag (at (c, more, from, shift));
        const float after = value();
        c.mouseUp (at (c, more, from, shift));
        win.settle();
        return std::abs (after - before);
    };
    auto valueOf = [] (Win& win, const juce::String& id) { return [&prm = win.p.param (id)] { return prm.getValue(); }; };
    test::set (w.p, "f1_cutoff", 200.0f); test::set (w.p, "v_tuning", 430.0f); test::set (chord.p, "a_level", 80.0f);
    w.settle(); chord.settle();
    auto& cut = w.find ("f1_curve");
    check (jump (w, cut, middle (cut), { 80.0f, 0.0f }, valueOf (w, "f1_cutoff")) < 0.02f, "the filter's curve goes on from where it is");
    auto& tuning = w.controlOf ("v_tuning");
    check (jump (w, tuning, middle (tuning), { 0.0f, -60.0f }, valueOf (w, "v_tuning")) < 0.02f, "a field of the footer");
    auto& level = chord.find ("level0");
    check (jump (chord, level, { 12.0f + 122.0f * chord.p.param ("a_level").getValue(), 9.0f }, { -60.0f, 0.0f }, valueOf (chord, "a_level")) < 0.02f, "the levels on the Chord view");

    const auto s = w.p.patch.getShape (0);
    int inner = -1;
    for (int i = 1; i + 1 < s.count && inner < 0; ++i) if (s.points[(size_t) i].y > 0.3f) inner = i;
    if (inner > 0)
    {
        auto& shape = w.find ("lfo-shape");
        const juce::Point<float> from { 10.0f + 280.0f * s.points[(size_t) inner].x, 88.0f - 78.0f * s.points[(size_t) inner].y };
        check (jump (w, shape, from, { 0.0f, 30.0f }, [&] { return w.p.patch.getShape (0).points[(size_t) inner].y; }) < 0.04f, "a point of an LFO");
    }
    Clip c;
    c.bars = 1; c.count = 1;
    c.notes[0] = { 1.0f, 0.5f, 62, 0.9f };
    const int slot = w.p.getChoice (ids::clipSlot);
    w.p.patch.setClip (slot, c);
    w.settle();
    w.ed->showClip();
    w.settle();
    auto& roll = w.find ("roll");
    juce::Point<float> bar;
    for (float x = 20.0f; x < (float) roll.getWidth() && bar.isOrigin(); x += 1.0f)
        for (float y = (float) roll.getHeight() - 8.0f; y > (float) roll.getHeight() - 60.0f && bar.isOrigin(); y -= 4.0f)
        {
            click (roll, { x, y }, command);                // resets the bar it meets
            w.settle (0, 1);
            if (std::abs (w.p.patch.getClip (slot).notes[0].velocity - 0.8f) < 0.01f) bar = { x, y };
        }
    check (! bar.isOrigin(), "the bar of the note is there");
    float before = 0.0f, after = 0.0f;
    auto velocity = [&] { w.settle (60, 12); return w.p.patch.getClip (slot).notes[0].velocity; };
    roll.mouseDown (at (roll, bar, bar));
    roll.mouseDrag (at (roll, bar.translated (0.0f, 20.0f), bar));
    before = velocity();
    roll.mouseDrag (at (roll, bar.translated (0.0f, 21.0f), bar, shift));
    after = velocity();
    roll.mouseUp (at (roll, bar.translated (0.0f, 21.0f), bar, shift));
    check (before < 0.75f && std::abs (after - before) < 0.05f, "a velocity: " + juce::String (before, 3) + " to " + juce::String (after, 3));
});

//==============================================================================
static test::Suite filterSteps ("Gestures: steps of the filter's curve", []
{
    Win w;
    auto& c = w.find ("f1_curve");
    const auto m = middle (c);
    test::set (w.p, "f1_cutoff", 900.0f); test::set (w.p, "f1_reso", 60.0f);
    w.settle(); w.forget();
    click (c, m, command);
    check (w.steps() == 1, "Cmd-click is one step: " + w.p.undoManager.getUndoDescriptions().joinIntoString (" | "));
    test::set (w.p, "f1_cutoff", 900.0f); test::set (w.p, "f1_reso", 20.0f);
    w.settle(); w.forget();
    c.mouseDown (at (c, m, m));
    c.mouseDrag (at (c, m.translated (0.0f, -30.0f), m));
    c.mouseUp (at (c, m.translated (0.0f, -30.0f), m));
    check (w.p.undoManager.getUndoDescription().contains ("Reso"), "a drag straight up is named after the resonance: " + w.p.undoManager.getUndoDescription());
});

/** Two quick Cmd-clicks are two resets: no field opens, on no control. */
static test::Suite quickResets ("Gestures: a double-click with a modifier types nothing", []
{
    for (auto view : { ViewKind::home, ViewKind::chord, ViewKind::blend })
    {
        Win w (1, view);
        std::vector<juce::Component*> parts;
        for (auto* c : w.all<Dial>()) parts.push_back (c);
        for (auto* c : w.all<NumberSlot>()) parts.push_back (c);
        for (auto* id : { "v_warmth", "v_tuning", ids::outGain.toRawUTF8() }) parts.push_back (&w.controlOf (id));
        if (view == ViewKind::home) for (auto* id : { "env1_s", "velocityAmount", "fxBar2" }) parts.push_back (&w.find (id));
        int opened = 0, plain = 0;
        for (auto* c : parts)
            for (int mods : { command, (int) juce::ModifierKeys::altModifier, 0 })
            {
                if (! c->isVisible() || ! c->isEnabled()) continue;
                // (a click on the name below a dial, where the arc of a modulation isn't)
                const auto p = middle (*c);
                click (*c, p, mods);
                click (*c, p, mods);
                c->mouseDoubleClick (mouseEvent (*c, p, 2, mods));
                auto* field = st::testing::openField (*c);
                const bool open = field != nullptr && field->isVisible();
                if (mods == 0) plain += open; else if (open) { ++opened; check (false, c->getComponentID() + " " + c->getTitle() + " opens a field"); }
                if (field != nullptr && field->onEscapeKey) field->onEscapeKey();
                w.settle (4, 1);
            }
        check (opened == 0 && plain > 8, juce::String (plain) + " controls of " + juce::String ((int) parts.size()) + " type with a plain one, " + juce::String (opened) + " with a modifier");
    }
});

/** The first place on a picture, along lines of it, whose tooltip begins like this. */
static juce::Point<float> placeOf (juce::Component& c, const juce::String& tip)
{
    for (float y = 4.0f; y < (float) c.getHeight(); y += 3.0f)
        for (float x = 4.0f; x < (float) c.getWidth(); x += 3.0f)
        {
            c.mouseMove (at (c, { x, y }, { x, y }));
            if (tipOf (c).startsWith (tip)) return { x, y };
        }
    check (false, "there is a place for " + tip);
    return {};
}

/** Alt: a click resets what is under it, as everywhere; a drag bends the line. */
static test::Suite envelopeAlt ("Gestures: Alt on the envelope", []
{
    Win w;
    constexpr int alt = juce::ModifierKeys::altModifier;
    auto& env = w.find ("env-curve");
    for (auto [tip, id, away] : { std::tuple ("Attack", "env1_a", 300.0f), { "Decay", "env1_d", 700.0f }, { "Sustain", "env1_s", 40.0f }, { "Release", "env1_r", 900.0f }, { "Drag up or down to bend", "env1_dc", 40.0f } })
    {
        auto& p = *w.p.apvts.getParameter (id);
        test::set (w.p, id, away);
        w.settle (40, 60); w.forget();
        const auto place = placeOf (env, tip);
        Host host (w.p);
        click (env, place, alt);
        check (std::abs (p.getValue() - p.getDefaultValue()) < 1.0e-4f && w.steps() == 1 && host.isClean(), p.getName (64) + ": Alt-click resets it: " + w.p.undoManager.getUndoDescriptions().joinIntoString (" | ") + ", " + host.text());
    }
    test::set (w.p, "env1_a", 300.0f);
    w.settle (40, 60); w.forget();
    const auto place = placeOf (env, "Attack");
    Host host (w.p);
    env.mouseDown (at (env, place, place, alt));
    env.mouseDrag (at (env, place.translated (0.0f, 2.0f), place, alt));
    check (w.steps() == 0, "a hand that is not quite still still clicks");
    env.mouseDrag (at (env, place.translated (0.0f, 30.0f), place, alt));
    env.mouseUp (at (env, place.translated (0.0f, 30.0f), place, alt));
    check (std::abs (test::get (w.p, "env1_a") - 300.0f) < 0.5f && std::abs (test::get (w.p, "env1_ac")) > 1.0f && w.steps() == 1 && host.isClean(), "Alt-drag bends and resets nothing: " + juce::String (test::get (w.p, "env1_ac")) + ", " + host.text());
});

static test::Suite handleMenus ("Gestures: a handle in a picture answers like a knob", []
{
    Win w;
    auto& c = w.find ("f1_curve");
    test::set (w.p, "f1_cutoff", 900.0f); test::set (w.p, "f1_reso", 60.0f);
    auto moved = [&] { return std::abs (test::get (w.p, "f1_cutoff") - 900.0f) < 1.0f && std::abs (test::get (w.p, "f1_reso") - 60.0f) < 0.1f; };
    auto& cutoff = *w.p.apvts.getParameter ("f1_cutoff");
    auto& reso = *w.p.apvts.getParameter ("f1_reso");
    auto reset = [&] { return std::abs (cutoff.getValue() - cutoff.getDefaultValue()) < 1.0e-4f && std::abs (reso.getValue() - reso.getDefaultValue()) < 1.0e-4f; };
    w.settle(); w.forget();
    doubleClick (c, middle (c));
    check (reset() && w.steps() == 1, "the filter goes both ways, a double-click resets it: " + w.p.undoManager.getUndoDescriptions().joinIntoString (" | "));
    w.p.undoLastStep();
    w.settle();
    check (moved(), "one undo brings both back");
    check (tipOf (c).contains ("Double-click or " + juce::String (st::platform::kCmdKey) + "-click resets"), tipOf (c));

   #if JUCE_MAC
    constexpr int right = juce::ModifierKeys::rightButtonModifier;
    auto menuAt = [&] (juce::Component& on, juce::Point<float> p, const juce::String& choose = {}) { pick = choose; offered.clear(); click (on, p, right); w.settle(); pick.clear(); };
    auto offers = [&] (juce::RangedAudioParameter& p, const juce::String& entry)
    {
        check (offered[0] == p.getName (64) && offered.contains (entry) && offered.contains ("Reset to default"), p.getName (64) + ": " + offered.joinIntoString (", "));
    };
    Host host (w.p);
    w.forget();
    menuAt (c, middle (c));
    offers (cutoff, "Reset to default");
    check (moved() && host.isClean() && w.steps() == 0, "a right-click drags nothing: " + host.text());
    menuAt (c, middle (c), "Reset to default");
    check (reset() && w.steps() == 1, "and resets by its menu");

    auto& env = w.find ("env-curve");
    test::set (w.p, "env1_a", 300.0f);
    w.settle (40, 60); w.forget();
    menuAt (env, placeOf (env, "Attack"), "Reset to default");
    offers (*w.p.apvts.getParameter ("env1_a"), "Enter attack...");
    check (std::abs (test::get (w.p, "env1_a") - 300.0f) > 1.0f && w.steps() == 1, "a point of the envelope is reset by its menu: " + juce::String (test::get (w.p, "env1_a")));
    menuAt (env, placeOf (env, "Drag up or down to bend"));
    check (offered.contains ("Straight") && offered.contains ("Reset to default"), "a line of it: " + offered.joinIntoString (", "));
    const bool whole = std::any_of (offered.begin(), offered.end(), [] (auto& o) { return o.contains ("/Paste"); });
    menuAt (env, placeOf (env, "Drag the points"));
    check (whole && offered.contains ("Paste") && ! offered.contains ("Reset to default"), "beside them, all of it: " + offered.joinIntoString (", "));

    w.ed->showEffect (Fx::eq, w.find ("fxTile" + juce::String ((int) Fx::eq)));
    test::set (w.p, ids::fx (Fx::eq, "midfreq"), 1000.0f);
    test::set (w.p, ids::fx (Fx::eq, "midgain"), 0.0f);
    test::set (w.p, ids::fx (Fx::eq, "midq"), 4.0f);
    w.settle();
    auto& eq = w.find ("eqCurve");
    menuAt (eq, { std::log2 (50.0f) * (float) eq.getWidth() / std::log2 (1000.0f), (float) eq.getHeight() * 0.5f }, "Reset to default");
    offers (*w.p.apvts.getParameter (ids::fx (Fx::eq, "midgain")), "Enter gain or frequency...");
    check (std::abs (test::get (w.p, ids::fx (Fx::eq, "midq")) - 0.9f) < 0.01f, "a point of the EQ is reset by its menu");
    w.ed->closePopover();

    test::set (w.p, "a_type", (float) SourceType::sample);
    w.settle();
    w.ed->showContentEditor (0);
    test::set (w.p, "a_loop", 1.0f); test::set (w.p, "a_lstart", 25.0f); test::set (w.p, "a_lend", 80.0f);
    for (int i = 0; i < 50 && ! offered.contains ("Enter value..."); ++i) menuAt (w.find ("wave"), { 6.34f * 25.0f, 180.0f });      // (the recording is read first)
    offers (*w.p.apvts.getParameter ("a_lstart"), "Enter value...");
    menuAt (w.find ("Start"), { 20.0f, 8.0f });
    offers (*w.p.apvts.getParameter ("a_pos"), "Enter value...");
   #endif
});

static test::Suite harmonics ("Gestures: a double-click on a harmonic only opens its field", []
{
    Win w;
    test::set (w.p, "a_type", 0.0f);
    w.p.library.choose (0, SourceType::wavetable, "drawn:1,0.5,0.5,0.5,0.5,0.5,0.5,0.5");
    w.settle();
    w.ed->showContentEditor (0);
    w.settle(); w.forget();
    auto& bars = w.find ("bars");
    const auto before = w.p.patch.getContent (0).table;
    doubleClick (bars, { 28.0f + 12.7f * 4.5f, 120.0f });
    w.settle();
    auto* field = st::testing::openField (bars);
    check (field != nullptr && field->getText().contains ("6.0"), "a field opens with the level from before: " + (field != nullptr ? field->getText() : juce::String()));
    if (field != nullptr && field->onEscapeKey) field->onEscapeKey();
    w.settle();
    check (w.p.patch.getContent (0).table == before, "Esc leaves the harmonic as it was: " + w.p.patch.getContent (0).table);
    check (w.steps() == 0, "nothing to undo");

    test::set (w.p, "a_pos", 0.0f);
    doubleClick (w.find ("frames"), tile (1));              // the plus behind the only frame
    w.settle();
    check (test::get (w.p, "a_pos") < 0.1f, "a double-click on the plus leaves Position alone: " + juce::String (test::get (w.p, "a_pos")));
});

static test::Suite modeStep ("Gestures: a mode of the blend map switches it on", []
{
    Win w (1, ViewKind::blend);
    test::set (w.p, ids::blend ("on"), 0.0f);
    w.settle(); w.forget();
    Host host (w.p);
    auto& chip = w.find ("blend-mode-2");
    click (chip, { 20.0f, 10.0f });
    check (test::get (w.p, ids::blend ("mode")) == 2.0f && w.p.isOn (ids::blend ("on")), "the map is on, with the mode");
    check (host.isClean(), host.text());
    check (w.steps() == 1, "one step for both: " + juce::String (w.steps()));
});

static test::Suite bendBack ("Gestures: the window closes while the pitch wheel is held", []
{
    Win w;
    auto& wheels = *w.all<Wheels>().front();
    const juce::Point<float> grip (9.0f, 37.0f);
    wheels.mouseDown (at (wheels, grip, grip));
    wheels.mouseDrag (at (wheels, grip.translated (0.0f, -20.0f), grip));
    w.block();
    check (w.p.getBend() > 0.7f, "bent: " + juce::String (w.p.getBend()));
    w.ed = nullptr;
    for (int i = 0; i < 4; ++i) w.block();
    check (std::abs (w.p.getBend() - 0.5f) < 0.01f, "the pitch goes back: " + juce::String (w.p.getBend()));
});

//==============================================================================
static test::Suite tipsFollow ("Gestures: tooltips say what the next click does", []
{
    {
        Win w;
        auto& t = w.find ("fxTile2");
        const juce::Point<float> name { 40.0f, 72.0f };
        t.mouseMove (at (t, name, name));
        for (int i = 0; i < 2; ++i)
        {
            click (t, name);
            w.settle();
            const bool on = w.p.isOn (ids::fx (Fx::phaser, "on"));
            check (tipOf (t).contains (on ? "switch it off" : "switch it on"), juce::String ("effect ") + (on ? "on: " : "off: ") + tipOf (t));
        }
    }
    {
        Win w (1, ViewKind::chord);
        auto& c = w.find ("circle");
        const float turn = juce::MathConstants<float>::twoPi * 11.0f / 12.0f;
        const juce::Point<float> b (228.0f + 178.0f * std::sin (turn), 228.0f - 178.0f * std::cos (turn));
        c.mouseMove (at (c, b, b));
        for (int i = 0; i < 2; ++i)
        {
            click (c, b);
            w.settle();
            const bool has = w.p.patch.getChords()[(size_t) w.p.patch.getSelectedChord()].has (11);
            check (tipOf (c).contains (has ? "take" : "add"), "circle: " + tipOf (c));
        }
    }
    {
        Win w;
        w.ed->showMatrix();
        w.settle();
        auto& row = w.find ("route1");
        for (juce::Point<float> p : { juce::Point<float> { 557.0f, 12.0f }, { 11.0f, 12.0f } })
        {
            row.mouseEnter (at (row, p, p));
            row.mouseMove (at (row, p, p));
            const auto before = tipOf (row);
            click (row, p);
            w.settle();
            check (before.isNotEmpty() && tipOf (row) != before, "matrix: " + before + " | " + tipOf (row));
        }
    }
});

#if JUCE_MAC
static test::Suite sameRouteMenu ("Gestures: a route offers the same at its knob and in the matrix", []
{
    Win w;
    const int cutoff = target::filter (0, target::cutoff);
    auto depth = [&] { return w.p.patch.getRoute (srcLfo, cutoff)->depth; };
    const float before = depth();
    juce::Component* found = nullptr;
    for (auto* k : w.all<Dial>()) if (k->getParameter().getParameterID() == ids::filter (0, "cutoff")) found = k;
    if (check (found != nullptr, "the cutoff has a dial"); found == nullptr) return;
    auto& knob = *found;
    click (knob, middle (knob), juce::ModifierKeys::rightButtonModifier);
    w.settle();
    juce::StringArray atKnob, inMatrix;
    juce::String way;
    for (auto& o : offered) if (o.contains ("LFO 1") && o.contains ("%/") && ! o.contains ("Depth/")) { atKnob.add (o.fromLastOccurrenceOf ("/", false, false)); way = o.upToLastOccurrenceOf ("/", true, false); }
    check (atKnob.joinIntoString (", ") == "On, Both directions, Turn around, Remove", "at the knob: " + atKnob.joinIntoString (", "));
    pick = way + "Turn around";
    click (knob, middle (knob), juce::ModifierKeys::rightButtonModifier);
    w.settle();
    pick = {};
    check (juce::approximatelyEqual (depth(), -before), "turned around: " + juce::String (before) + " to " + juce::String (depth()));
    w.p.undoManager.undo();
    check (juce::approximatelyEqual (depth(), before), "one undo brings it back");

    w.ed->showMatrix();
    w.settle();
    auto& row = w.find ("route1");
    click (row, { 300.0f, 12.0f }, juce::ModifierKeys::rightButtonModifier);
    w.settle();
    for (auto& o : offered) if (! o.containsChar ('/') && ! o.startsWith ("Enter") && ! o.startsWith ("Remove all")) inMatrix.add (o);
    check (! atKnob.isEmpty() && inMatrix.joinIntoString (", ").endsWith (atKnob.joinIntoString (", ")), "in the matrix: " + inMatrix.joinIntoString (", "));
});
#endif

static test::Suite footerTips ("Gestures: the footer explains its words", []
{
    Win w;
    int n = 0;
    for (auto* c : w.all<Footer>().front()->getChildren())
        if (auto* tip = dynamic_cast<juce::TooltipClient*> (c)) { ++n; check (tip->getTooltip().isNotEmpty(), c->getTitle() + " says what it is"); }
    check (n == 8, juce::String (n) + " fields");
});

static test::Suite footerRoom ("Gestures: the footer has room for its longest words", []
{
    Win w;
    auto& footer = *w.all<Footer>().front();
    for (auto [id, v] : { std::pair ("v_voices", 16.0f), { "v_mode", 1.0f }, { "v_glide", 1999.0f }, { "v_bend", 24.0f }, { "v_tuning", 444.4f }, { "v_warmth", 100.0f }, { "v_quality", 2.0f } }) test::set (w.p, id, v);
    test::set (w.p, ids::outGain, -47.9f);
    w.settle();
    w.p.engine.feedback.numSounding = 16;
    footer.tick (1.0);
    std::vector<juce::Rectangle<int>> fields;
    for (auto* c : footer.getChildren()) fields.push_back (c->getBounds());
    std::sort (fields.begin(), fields.end(), [] (auto& a, auto& b) { return a.getX() < b.getX(); });
    juce::StringArray places;
    bool free = true;
    for (size_t i = 0; i < fields.size(); ++i) { places.add (fields[i].toString()); free = free && (i == 0 || fields[i].getX() >= fields[i - 1].getRight() + 12); }
    check (free, "no field touches the next: " + places.joinIntoString (" | "));
    // what is only read stands between the last two; the processor's load may take two figures more than now
    const auto image = pictureOf (footer);
    const int from = fields[fields.size() - 2].getRight();
    int first = from;
    auto lit = [&] (int x) { for (int y = 28; y < 68; ++y) if (image.getPixelAt (x, y).getBrightness() > 0.4f) return true; return false; };
    while (first < fields.back().getX() && ! lit (2 * first)) ++first;
    check (first - from > 60, juce::String (first - from) + " px between the fields and what is only read");
});

static test::Suite warmth ("Gestures: warmth in the footer", []
{
    Win w;
    auto& field = w.controlOf ("v_warmth");
    auto& tuning = w.controlOf ("v_tuning");
    auto& quality = w.controlOf ("v_quality");
    check (tuning.getX() < field.getX() && field.getX() < quality.getX(), "between tuning and oversampling");
    check (tipOf (field) == "Softens the highs and adds body to the whole sound", tipOf (field));
    check (field.getTitle() == "Warmth", "a screen reader says " + field.getTitle());
    test::set (w.p, "v_warmth", 40.0f);
    w.settle();
    w.forget();
    const auto from = middle (field);
    field.mouseDown (at (field, from, from));
    for (int i = 1; i <= 4; ++i) field.mouseDrag (at (field, from.translated (0.0f, -24.0f * (float) i), from));
    field.mouseUp (at (field, from.translated (0.0f, -96.0f), from));
    w.settle();
    check (std::abs (test::get (w.p, "v_warmth") - 60.0f) < 0.6f, "96 px up are 20 %: " + juce::String (test::get (w.p, "v_warmth")));
    check (w.steps() == 1 && w.p.undoManager.getUndoDescription().startsWith ("Warmth"), "one step: " + w.p.undoManager.getUndoDescription());
    w.p.undoLastStep();
    w.settle();
    check (std::abs (test::get (w.p, "v_warmth") - 40.0f) < 0.1f, "and back");
    doubleClick (field, middle (field));
    auto* entry = st::testing::openField (field);
    check (entry != nullptr, "a double click opens a field");
    if (entry != nullptr) { entry->setText ("72", false); if (entry->onReturnKey) entry->onReturnKey(); }
    w.settle();
    check (std::abs (test::get (w.p, "v_warmth") - 72.0f) < 0.1f, "to type in: " + juce::String (test::get (w.p, "v_warmth")));
    click (field, middle (field), command);
    check (std::abs (test::get (w.p, "v_warmth") - 35.0f) < 0.1f, "Cmd-click resets");
});

#if JUCE_MAC
static test::Suite typeMenus ("Gestures: the types of the effects in their menus", []
{
    Win w;
    for (auto f : { Fx::drive, Fx::chorus, Fx::delay, Fx::reverb })
    {
        const auto id = ids::fx (f, "type");
        const auto names = w.p.param (id).getAllValueStrings();
        w.ed->showEffect (f, w.find ("fxTile" + juce::String ((int) f)));
        w.settle();
        auto& menu = w.find ("fxType");
        for (int t = names.size(); --t >= 0;)
        {
            if (w.p.getChoice (id) == t) continue;
            w.forget();
            pick = names[t];
            click (menu, middle (menu));
            w.settle();
            pick = {};
            check (offered == names, "offered: " + offered.joinIntoString (", "));
            check (w.p.getChoice (id) == t && w.steps() == 1 && w.p.undoManager.getUndoDescription().startsWith (fxNames()[(int) f] + " Type") && w.p.undoManager.getUndoDescription().contains (names[t]), "chosen, one step: " + w.p.undoManager.getUndoDescription());
        }
        w.ed->closePopover();
        w.settle();
    }
    // Duck is modulated like the others and can be found in the table
    w.ed->showMatrix();
    w.settle();
    click (w.find ("route1"), { 300.0f, 12.0f });
    w.settle();
    check (offered.contains ("Effects/Delay/Duck") && offered.contains ("Effects/Reverb/Duck"), "targets: " + offered.joinIntoString (", "));
});
#endif

static test::Suite restingRoutes ("Gestures: the matrix says which routes nobody hears", []
{
    Win w (0);                                                      // without routes of its own
    w.p.patch.setRoute ({ srcMacro, target::fx (target::chorusDepth), 0.3f, false, true });
    test::set (w.p, ids::fx (Fx::chorus, "on"), 1.0f);
    w.ed->showMatrix();
    w.settle();
    const auto routes = w.p.patch.getRoutes();
    int number = 0;
    for (size_t i = 0; i < routes.size(); ++i) if (routes[i].target == target::fx (target::chorusDepth)) number = (int) i + 1;
    auto& row = w.find ("route" + juce::String (number));
    auto told = [&]
    {
        for (float x = 0.0f; x < (float) row.getWidth(); x += 4.0f) { row.mouseMove (at (row, { x, 12.0f }, { x, 12.0f })); if (tipOf (row).startsWith ("Nothing is heard")) return tipOf (row); }
        return juce::String();
    };
    check (told().isEmpty(), "with the chorus on nothing is said: " + told());
    test::set (w.p, ids::fx (Fx::chorus, "on"), 0.0f);
    w.settle();
    check (told().contains ("Chorus is off"), "with the chorus off: " + told());
});

#if JUCE_MAC
static test::Suite ownLetter ("Gestures: a source can modulate its own frequency", []
{
    // a sine with FM from its own letter is the noise of this synth
    Win w;
    auto& kind = w.find ("a_w1t");
    pick = "FM from/FM from A";
    click (kind, middle (kind));
    w.settle();
    pick = {};
    check (offered.contains ("FM from/FM from A"), "it is offered: " + offered.joinIntoString (", ").substring (0, 300));
    check (! offered.contains ("Ring with/Ring with A"), "a ring with itself is not");
    check (w.p.getChoice ("a_w1t") == (int) Warp::fmA, "and can be chosen");
});
#endif

static test::Suite hostRests ("Gestures: the pictures follow the knobs when the host has stopped", []
{
    Win w;
    w.p.playNote (60, 0.8f, true);
    w.settle (20, 30);
    w.p.releaseResources();
    auto wait = [&] { for (int i = 0; i < 45; ++i) { st::pumpMessages (0.001); w.ed->tick (1.0 / 60.0); } };
    wait();
    auto& tile = w.find ("fxTile0");
    const auto before = pictureOf (tile);
    test::set (w.p, ids::fx (Fx::drive, "amount"), test::get (w.p, ids::fx (Fx::drive, "amount")) > 50.0f ? 0.0f : 100.0f);
    wait();
    const int n = differing (before, pictureOf (tile));
    check (n > 50, "Drive's picture changes by " + juce::String (n) + " pixels");
    check (w.p.engine.feedback.newest.load() < 0, "no voice is shown any more");
});

static test::Suite stripFits ("Gestures: the strip has room for what it says", []
{
    Win w;
    auto& strip = *w.all<PlayStrip>().front();
    std::set<juce::String> scales;
    auto fits = [&] (int row) { const auto t = strip.getShown (row); check (t.isNotEmpty() && style::width (t, 10.5f) <= PlayStrip::roomIn (row), t + ": " + juce::String (style::width (t, 10.5f), 1) + " of " + juce::String (PlayStrip::roomIn (row), 1)); return t; };
    for (int k = 0; k < 12; ++k) for (int s = 0; s < w.p.param (ids::scale).getAllValueStrings().size(); ++s) { w.p.setPlain (ids::key, (float) k); w.p.setPlain (ids::scale, (float) s); scales.insert (fits (2)); }
    check ((int) scales.size() == 12 * w.p.param (ids::scale).getAllValueStrings().size(), "no two scales read the same");
    for (int m = 0; m < w.p.param (ids::arp ("mode")).getAllValueStrings().size(); ++m)
        for (int d = 0; d < w.p.param (ids::arp ("div")).getAllValueStrings().size(); ++d) { w.p.setPlain (ids::arp ("mode"), (float) m); w.p.setPlain (ids::arp ("div"), (float) d); fits (1); }
    Clip c;
    c.bars = 8; c.count = kMaxClipNotes;
    for (int i = 0; i < c.count; ++i) c.notes[(size_t) i] = { 0.25f * (float) i, 0.21f, 48 + i % 24, 0.7f };
    for (int slot = 0; slot < w.p.param (ids::clipSlot).getAllValueStrings().size(); ++slot) { w.p.patch.setClip (slot, c); w.p.setPlain (ids::clipSlot, (float) slot); fits (0); }
});

static test::Suite typedKeys ("Gestures: the computer's keys play", []
{
    Win w;
    auto& keys = *w.all<Keyboard>().front();
    std::set<char> down;
    bool modifier = false;
    auto hands = [&] { keys.playFromKeys ([&] (char k) { return down.count (k) > 0; }, modifier); w.block(); };
    auto sounding = [&] { juce::String s; for (int n = 0; n < 128; ++n) if (w.p.engine.getPerformer().isKeyDown (n)) s << n << " "; return s.trim(); };
    down = { 'a' }; hands();
    const int first = sounding().getIntValue();
    check (first > 0, "a plays " + sounding());
    modifier = true; hands();
    down.clear(); hands();
    check (sounding().isEmpty(), "let go while Cmd is held: nothing hangs: " + sounding());
    modifier = false; down = { 'x' }; hands(); down = { 'a' }; hands();
    check (sounding().getIntValue() == first + 12, "x: an octave up, " + sounding());
    down = { 'a', 'z' }; hands();
    down = {}; hands();
    check (sounding().isEmpty(), "the octave changed while a was held: it ends all the same: " + sounding());
    down = { 'a' }; hands();
    check (sounding().getIntValue() == first, "and the next one is an octave lower: " + sounding());
    down = {}; hands();
});

static test::Suite saysItsName ("Gestures: every control has a name for a screen reader", []
{
    int all = 0;
    std::set<juce::String> without;
    std::function<void (juce::Component&)> walk = [&] (juce::Component& c)
    {
        bool self = false, children = false;
        c.getInterceptsMouseClicks (self, children);
        if (self && (dynamic_cast<st::ParameterControl*> (&c) != nullptr || c.getComponentID().isNotEmpty()))
        {
            ++all;
            auto* b = dynamic_cast<juce::Button*> (&c);
            auto* k = dynamic_cast<st::ParameterControl*> (&c);
            if (c.getTitle().isEmpty() && (b == nullptr || b->getButtonText().isEmpty())) without.insert (k != nullptr ? k->getParameter().getParameterID() + " (" + c.getComponentID() + ")" : c.getComponentID());
        }
        for (auto* child : c.getChildren()) if (child->isVisible()) walk (*child);
    };
    Win w;
    for (auto v : { ViewKind::chord, ViewKind::blend, ViewKind::home }) { w.ed->showView (v); w.settle(); walk (*w.ed); }
    auto inside = [&] (const std::function<void()>& open) { open(); w.settle(); walk (*w.ed); w.ed->closePopover(); w.settle(); };
    inside ([&] { w.ed->showClip(); });
    inside ([&] { w.ed->showMatrix(); });
    inside ([&] { press (w, *w.all<PlayStrip>().front(), { 100.0f, 37.0f }); });
    inside ([&] { press (w, w.find ("d_open"), middle (w.find ("d_open"))); });
    for (float t : { 0.0f, 1.0f, 2.0f, 3.0f }) inside ([&] { test::set (w.p, "a_type", t); w.settle(); w.ed->showContentEditor (0); });
    for (int f = 0; f < kNumFx; ++f) inside ([&] { w.ed->showEffect ((Fx) f, w.find ("fxTile" + juce::String (f))); });
    juce::StringArray names;
    for (auto& n : without) names.add (n);
    for (auto* c : w.all<st::ParameterControl>())
        if (c->getParameter().getParameterID() == "a_level")
        {
            const auto handler = accessibleValue (*c, c->getParameter(), &w.p.undoManager);
            check (handler->getValueInterface()->getCurrentValueAsString() == c->getParameter().getCurrentValueAsText(), "a value is told as it is shown");
            handler->getValueInterface()->setValueAsString ("-12");
            check (c->getParameter().getCurrentValueAsText().contains ("12.0"), "and set as it is typed: " + c->getParameter().getCurrentValueAsText());
        }
    check (names.isEmpty(), juce::String (names.size()) + " of " + juce::String (all) + " have none: " + names.joinIntoString (", "));
});

static test::Suite undoKeys ("Gestures: undo and redo from the computer keyboard", []
{
    // Linux names the letters by the small ones when Shift is not held, the other systems always by the capitals
    for (int z : { 'z', 'Z' })
    {
        Win w;
        test::set (w.p, "a_pan", 0.0f);
        w.settle();
        w.forget();
        auto& c = w.controlOf ("a_pan");
        for (int i = 0; i < 5; ++i) wheel (c, dynamic_cast<st::Knob&> (c).getDialBounds().getCentre(), 0.1f);
        w.settle();
        const float moved = test::get (w.p, "a_pan");
        check (moved > 1.0f, "the wheel moves it: " + juce::String (moved));
        check (w.ed->keyPressed (juce::KeyPress (z, command, 0)), "the key is taken");
        w.settle();
        check (std::abs (test::get (w.p, "a_pan")) < 0.01f, juce::String::charToString ((juce::juce_wchar) z) + " takes it back: " + juce::String (test::get (w.p, "a_pan")));
        w.ed->keyPressed (juce::KeyPress (z, command | shift, 0));
        w.settle();
        check (std::abs (test::get (w.p, "a_pan") - moved) < 0.01f, "with Shift it comes again: " + juce::String (test::get (w.p, "a_pan")));
    }
});

static test::Suite wheelSideways ("Gestures: Shift and the wheel move a clip sideways", []
{
    Win w;
    Clip c;
    c.bars = 8; c.count = 16;
    for (int i = 0; i < 16; ++i) c.notes[(size_t) i] = { (float) (i * 7), 2.0f, 60 + i % 4, 0.8f };
    w.p.patch.setClip (w.p.getChoice (ids::clipSlot), c);
    w.settle();
    w.ed->showClip();
    w.settle();
    auto& roll = w.find ("roll");
    auto turn = [&] (float dy, int mods) { const auto p = middle (roll); roll.mouseWheelMove (at (roll, p, p, mods), { 0.0f, dy, false, false, false }); w.settle(); };
    turn (0.5f, command);
    const auto before = pictureOf (roll);
    turn (-0.25f, shift);
    check (differing (before, pictureOf (roll)) > 100, "it shows another place");
    turn (0.25f, shift);
    check (differing (before, pictureOf (roll)) < 100, "and the same one again");
});

#if JUCE_WINDOWS
static test::Suite wheelParts ("Gestures: a touchpad on Windows sends parts of a notch", []
{
    Win w (1, ViewKind::blend);
    auto& prm = w.p.param (ids::blend ("div"));
    auto now = [&] { return juce::roundToInt (prm.convertFrom0to1 (prm.getValue())); };
    prm.setValueNotifyingHost (0.0f);
    w.settle();
    auto& c = w.find ("blend-div");
    for (int i = 0; i < 12; ++i) wheel (c, middle (c), 0.234375f / 12.0f, false, false);
    check (now() <= 1, "twelve twelfths are one step at most: " + prm.getCurrentValueAsText());
    prm.setValueNotifyingHost (0.0f);
    w.settle();
    for (int i = 0; i < 3; ++i) wheel (c, middle (c), 0.234375f, false, false);
    check (now() == 3, "three notches are three: " + prm.getCurrentValueAsText());
});
#endif
