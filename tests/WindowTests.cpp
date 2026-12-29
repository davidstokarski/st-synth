#include "Harness.h"
#include <st_shell/testing/st_gestures.h>
#include <st_shell/testing/st_pictures.h>

/*  The window as a whole: panels over it, its three views, presets, sizes, being closed at a bad moment, undo from one view to the
    next, and what a frame costs in each. What a single panel does is tested in the other *UiTests. */

using namespace stsynth;
using test::check;

namespace
{
constexpr ViewKind kViews[] = { ViewKind::home, ViewKind::chord, ViewKind::blend };
const char* const kNames[] = { "Home", "Chord", "Blend" };

juce::Component* find (juce::Component& c, const juce::String& id)
{
    if (c.getComponentID() == id) return &c;
    for (auto* child : c.getChildren()) if (auto* f = find (*child, id)) return f;
    return nullptr;
}
juce::MouseEvent event (juce::Component& c, juce::Point<float> at, juce::Point<float> from, bool moved)
{
    const auto now = juce::Time::getCurrentTime();
    return { juce::Desktop::getInstance().getMainMouseSource(), at, juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, now, from, now, 1, moved };
}
/** Presses and moves; the button stays down. */
void grab (juce::Component& c, juce::Point<float> from, juce::Point<float> by)
{
    c.mouseDown (event (c, from, from, false));
    for (int i = 1; i <= 4; ++i) c.mouseDrag (event (c, from + by * ((float) i / 4.0f), from, true));
}
void letGo (juce::Component& c, juce::Point<float> at, juce::Point<float> from) { c.mouseUp (event (c, at, from, true)); }

/** A panel over the window by the key it is opened with, and how. */
struct Panel { juce::String key; std::function<void (StSynthEditor&)> open; };
const std::vector<Panel>& panels()
{
    static const auto all = []
    {
        std::vector<Panel> p { { "clip", [] (StSynthEditor& e) { e.showClip(); } }, { "matrix", [] (StSynthEditor& e) { e.showMatrix(); } } };
        for (int s = 0; s < 4; ++s) p.push_back ({ "content" + juce::String (s), [s] (StSynthEditor& e) { e.showContentEditor (s); } });
        for (int f = 0; f < kNumFx; ++f)
            p.push_back ({ "fx" + juce::String (f), [f] (StSynthEditor& e) { if (auto* tile = find (e, "fxTile" + juce::String (f))) e.showEffect ((Fx) f, *tile); } });
        return p;
    }();
    return all;
}

struct Window
{
    test::InitSynth p;
    std::unique_ptr<StSynthEditor> e;
    explicit Window (int preset = 1) { test::open (p); p.presets.loadPreset (preset); open(); }
    void open()
    {
        e = nullptr;
        e.reset (dynamic_cast<StSynthEditor*> (p.createEditor()));
        settle();
    }
    /** Messages delivered, some sound made, some frames drawn. */
    void settle (int frames = 12)
    {
        for (int k = 0; k < 2; ++k)
        {
            st::pumpMessages (0.004);
            juce::AudioBuffer<float> b (2, 512);
            juce::MidiBuffer none;
            p.processBlock (b, none);
            for (int i = 0; i < frames; ++i) e->tick (1.0 / 60.0);
        }
    }
    st::Popover* panel()
    {
        std::vector<juce::Component*> stack { e.get() };
        while (! stack.empty())
        {
            auto* c = stack.back();
            stack.pop_back();
            if (auto* found = dynamic_cast<st::Popover*> (c); found != nullptr && c->isVisible()) return found;
            for (auto* child : c->getChildren()) stack.push_back (child);
        }
        return nullptr;
    }
    /** All that is to be heard: the parameters, and the patch without them. */
    std::vector<float> values() const { std::vector<float> v; for (auto* q : p.getParameters()) v.push_back (q->getValue()); return v; }
    juce::String patch()
    {
        auto s = p.apvts.copyState();
        for (int i = s.getNumChildren(); --i >= 0;) if (s.getChild (i).hasProperty ("value")) s.removeChild (i, nullptr);
        return s.toXmlString();
    }
};
bool same (const std::vector<float>& a, const std::vector<float>& b)
{
    return a.size() == b.size() && std::equal (a.begin(), a.end(), b.begin(), [] (float x, float y) { return std::abs (x - y) < 1.0e-4f; });
}

/** Counts gestures that began and did not end: a host would go on writing automation. */
struct Gestures : juce::AudioProcessorListener
{
    explicit Gestures (juce::AudioProcessor& proc) : p (proc) { p.addListener (this); }
    ~Gestures() override { p.removeListener (this); }
    void audioProcessorParameterChanged (juce::AudioProcessor*, int, float) override {}
    void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails&) override {}
    void audioProcessorParameterChangeGestureBegin (juce::AudioProcessor*, int i) override { ++open[i]; ++begun; }
    void audioProcessorParameterChangeGestureEnd (juce::AudioProcessor*, int i) override { --open[i]; }
    juce::String left() const
    {
        juce::String s;
        for (auto [i, n] : open) if (n != 0) s << p.getParameters()[i]->getName (40) << " (" << n << ") ";
        return s;
    }
    juce::AudioProcessor& p;
    std::map<int, int> open;
    int begun = 0;
};
}

static test::Suite popovers ("Window: panels open and close", []
{
    Window w;
    auto& e = *w.e;
    for (int v = 0; v < 3; ++v)
    {
        e.showView (kViews[v]);
        w.settle();
        for (auto& panel : panels())
        {
            const auto name = juce::String (kNames[v]) + ", " + panel.key;
            if (panel.key.startsWith ("fx") && v > 0) continue;                                 // their tiles are on Home
            panel.open (e);
            w.settle (3);
            auto* shown = w.panel();
            check (e.isPopoverOpen (panel.key) && shown != nullptr, name + " opens");
            if (shown == nullptr) continue;
            const auto area = e.getLocalArea (shown, shown->getPanelBounds());
            check (e.getLocalBounds().contains (area), name + " lies inside the window: " + area.toString());
            for (auto* c : shown->getChildren())
                check (! c->isVisible() || shown->getPanelBounds().expanded (1).contains (c->getBounds()) || c->getBounds() == shown->getLocalBounds(),
                       name + ": " + c->getComponentID() + " " + c->getBounds().toString() + " lies inside the panel");

            panel.open (e);
            w.settle (1);
            check (! e.isPopoverOpen (panel.key) && w.panel() == nullptr, name + " closes when it is asked for again");
            panel.open (e);
            w.settle (1);
            e.keyPressed (juce::KeyPress (juce::KeyPress::escapeKey));
            w.settle (1);
            check (w.panel() == nullptr, name + " closes with Esc");
            panel.open (e);
            w.settle (1);
            if (auto* again = w.panel()) again->onClose();
            w.settle (1);
            check (w.panel() == nullptr, name + " closes with its cross");
            panel.open (e);
            w.settle (1);
            e.mouseDown (event (e, { 4.0f, 60.0f }, { 4.0f, 60.0f }, false));
            w.settle (1);
            check (w.panel() == nullptr, name + " closes with a click beside it");
        }
    }
    // one after the other without a pause: only the last is there
    e.showView (ViewKind::home);
    for (int round = 0; round < 3; ++round) for (auto& panel : panels()) panel.open (e);
    check (e.isPopoverOpen (panels().back().key), "the last of many stays");
    w.settle();
    int count = 0;
    for (auto* c : w.panel()->getParentComponent()->getChildren()) count += dynamic_cast<st::Popover*> (c) != nullptr ? 1 : 0;
    check (count == 1, "and is the only one: " + juce::String (count));
});

static test::Suite views ("Window: views change under an open panel", []
{
    Window w;
    auto& e = *w.e;
    for (auto& panel : panels())
        for (int v = 0; v < 3; ++v)
        {
            e.showView (ViewKind::home);
            panel.open (e);
            w.settle (1);
            e.showView (kViews[v]);
            check (w.panel() == nullptr, panel.key + " closes when the view changes to " + kNames[v]);
            w.settle (1);
        }
    e.showView (ViewKind::blend);
    w.open();
    check (find (*w.e, "blend-map") != nullptr && find (*w.e, "blend-map")->getParentComponent()->isVisible(), "a new window shows the view of the last");
});

static test::Suite presets ("Window: presets arrive in every view", []
{
    Window w;
    const int count = (int) w.p.presets.getPresets().size();
    for (int v = 0; v < 3; ++v)
    {
        w.e->showView (kViews[v]);
        for (int i = 0; i < count; ++i)
        {
            // with a panel open, another one each time
            const auto& panel = panels()[(size_t) i % panels().size()];
            if (v == 0 || ! panel.key.startsWith ("fx")) panel.open (*w.e);
            w.settle (2);
            w.p.presets.loadPreset (i);
            const auto values = w.values();
            const auto patch = w.patch();
            w.settle (4);
            check (same (values, w.values()) && w.patch() == patch, juce::String (kNames[v]) + ", " + panel.key + ": the window changes nothing in " + w.p.presets.getPresets()[(size_t) i].name);
            w.e->closePopover();
        }
    }
    w.e->showView (ViewKind::home);
    for (int i = 0; i < 2 * count; ++i) w.p.presets.loadNext();
    w.settle();
    check (w.panel() == nullptr, "stepping through them without a pause does no harm");
});

static test::Suite readable ("Window: values and names of the factory presets can be read", []
{
    Window w;
    juce::StringArray digits, cut;
    auto tooLong = [] (const juce::String& t) { return t.contains (".") && t.fromFirstOccurrenceOf (".", false, false).indexOfAnyOf ("0123456789") == 0 && t.fromFirstOccurrenceOf (".", false, false).initialSectionContainingOnly ("0123456789").length() > 2; };
    for (int i = 0; i < (int) w.p.presets.getPresets().size(); ++i)
    {
        w.p.presets.loadPreset (i);
        const auto preset = w.p.presets.getPresets()[(size_t) i].name + ": ";
        for (auto* q : w.p.getParameters()) if (const auto t = q->getCurrentValueAsText(); tooLong (t)) digits.add (preset + q->getName (40) + " " + t);
        w.settle (2);
        std::function<void (juce::Component&)> walk = [&] (juce::Component& c)
        {
            if (c.getComponentID().startsWith ("macroName"))
                if (auto* tip = dynamic_cast<juce::TooltipClient*> (&c); tip != nullptr && ! tip->getTooltip().startsWith ("Double-click")) cut.add (preset + tip->getTooltip());
            if (auto* slot = dynamic_cast<NumberSlot*> (&c); slot != nullptr && slot->textFor)      // a slot writes its number itself
                if (const auto t = slot->textFor (slot->getParameter().convertFrom0to1 (slot->getParameter().getValue())); tooLong (t)) digits.add (preset + c.getComponentID() + " " + t);
            for (auto* k : c.getChildren()) walk (*k);
        };
        walk (*w.e);
    }
    check (digits.isEmpty(), juce::String (digits.size()) + " values with more than two decimals: " + digits.joinIntoString (", ").substring (0, 300));
    check (cut.isEmpty(), "macro names that are cut: " + cut.joinIntoString (", "));
    for (float ms = 0.0f; ms < 3000.0f; ms = 1.03f * ms + 0.013f) check (! tooLong (style::timeText (ms)), "a time reads " + style::timeText (ms));
    for (auto* q : w.p.getParameters())
        for (int k = 0; k <= 40; ++k)
            if (const auto t = q->getText ((float) k / 40.0f, 64); tooLong (t)) { check (false, q->getName (40) + " reads " + t); break; }
});

static test::Suite sizes ("Window: from 60 % to 200 %", []
{
    Window w;
    for (float scale : { 0.6f, 0.75f, 1.37f, 2.0f, 1.0f })
        for (int v = 0; v < 3; ++v)
        {
            w.e->showView (kViews[v]);
            w.e->setScale (scale);
            w.settle (2);
            check (w.e->getWidth() == juce::roundToInt (1280.0f * scale) && w.e->getHeight() == juce::roundToInt (800.0f * scale), "the window is as large as it was told");
            for (auto& panel : { panels()[0], panels()[1], panels()[2], panels()[5] })
            {
                panel.open (*w.e);
                w.settle (1);
                if (auto* shown = w.panel())
                    check (w.e->getLocalBounds().contains (w.e->getLocalArea (shown, shown->getPanelBounds())), panel.key + " fits at " + juce::String (scale));
            }
            w.e->closePopover();
            const auto image = w.e->createComponentSnapshot (w.e->getLocalBounds(), true, 1.0f);
            // the last rows and columns are drawn, too, and the page is not empty
            const auto corner = image.getPixelAt (image.getWidth() - 2, image.getHeight() / 2);
            std::set<juce::uint32> colours;
            for (int x = 0; x < image.getWidth(); x += 3) colours.insert (image.getPixelAt (x, image.getHeight() * 2 / 5).getARGB());
            check (corner.isOpaque() && colours.size() > 20, juce::String (kNames[v]) + " is drawn at " + juce::String (scale) + ": " + juce::String ((int) colours.size()) + " colours in a line");
        }
});

static test::Suite closing ("Window: closed in the middle of a drag", []
{
    Window w;
    Gestures gestures (w.p);
    int held = 0;
    auto closeWhileHolding = [&] (const juce::String& where, const std::vector<juce::Component*>& parts)
    {
        const int before = gestures.begun;
        for (auto* c : parts)
        {
            const auto at = c->getLocalBounds().toFloat().getCentre();
            grab (*c, at, { 6.0f, -14.0f });
            ++held;
        }
        w.e->tick (1.0 / 60.0);
        w.e = nullptr;
        st::pumpMessages (0.01);
        const auto left = gestures.left();
        check (left.isEmpty(), where + ": gestures that never ended: " + left);
        gestures.open.clear();
        check (gestures.begun > before || parts.empty(), where + ": something was held");
        w.open();
    };
    for (int v = 0; v < 3; ++v)
    {
        // every dial of the view, one of them at a time and then all together
        auto dials = [&]
        {
            w.e->showView (kViews[v]);
            w.settle();
            std::vector<juce::Component*> found, stack { w.e.get() };
            while (! stack.empty())
            {
                auto* c = stack.back();
                stack.pop_back();
                if (! c->isVisible() && c != w.e.get()) continue;                       // (the window itself is on no screen)
                // (a loop that is off: its dial opens a menu instead)
                if (dynamic_cast<st::Knob*> (c) != nullptr && c->isEnabled() && c->getComponentID() != "blend-d_lstart") found.push_back (c);
                for (auto* child : c->getChildren()) stack.push_back (child);
            }
            return found;
        };
        auto all = dials();
        check (all.size() >= 10, juce::String (kNames[v]) + " has dials: " + juce::String ((int) all.size()));
        if (all.empty()) continue;
        closeWhileHolding (juce::String (kNames[v]) + ", the first dial", { dials().front() });
        closeWhileHolding (juce::String (kNames[v]) + ", the last dial", { dials().back() });
        closeWhileHolding (juce::String (kNames[v]) + ", all dials", dials());
    }
    // what is no dial
    struct Part { ViewKind view; const char* id; int panel; };
    for (auto [view, id, panel] : { Part { ViewKind::home, "env-curve", -1 }, { ViewKind::home, "lfo-shape", -1 }, { ViewKind::home, "a_display", -1 }, { ViewKind::home, "c_display", -1 }, { ViewKind::home, "velocityCurve", -1 }, { ViewKind::home, "f1_curve", -1 },
                                    { ViewKind::home, "fxTile1", -1 }, { ViewKind::home, "fxBar1", -1 }, { ViewKind::home, "macroSocket1", -1 }, { ViewKind::chord, "circle", -1 }, { ViewKind::chord, "strum", -1 },
                                    { ViewKind::chord, "slope", -1 }, { ViewKind::chord, "level0", -1 }, { ViewKind::blend, "blend-map", -1 }, { ViewKind::home, "roll", 0 }, { ViewKind::home, "route1", 1 },
                                    { ViewKind::home, "position", 2 }, { ViewKind::home, "bars", 2 }, { ViewKind::home, "wave", 5 }, { ViewKind::home, "eqCurve", 2 + 4 + (int) Fx::eq } })
    {
        w.e->showView (view);
        if (panel >= 0) panels()[(size_t) panel].open (*w.e);
        w.settle();
        auto* c = find (*w.e, id);
        check (c != nullptr, juce::String (id) + " is there");
        if (c == nullptr) continue;
        grab (*c, c->getLocalBounds().toFloat().getCentre(), { 8.0f, -10.0f });
        ++held;
        w.e->tick (1.0 / 60.0);
        w.e = nullptr;
        st::pumpMessages (0.01);
        check (gestures.left().isEmpty(), juce::String (id) + ": gestures that never ended: " + gestures.left());
        gestures.open.clear();
        w.open();
    }
    // everything is gone before a panel that was just closed has been taken down
    for (auto& panel : panels())
    {
        {
            Window other;
            panel.open (*other.e);
            other.e->closePopover();
        }
        {
            Window other;
            panel.open (*other.e);
        }
        st::pumpMessages (0.004);
    }
    // the button comes up over another view, or after the panel is gone
    w.e->showView (ViewKind::home);
    w.settle();
    auto& curve = *find (*w.e, "env-curve");
    grab (curve, curve.getLocalBounds().toFloat().getCentre(), { 8.0f, -10.0f });
    w.e->showView (ViewKind::chord);
    w.settle();
    letGo (curve, { 20.0f, 20.0f }, curve.getLocalBounds().toFloat().getCentre());
    check (gestures.left().isEmpty(), "a view that changes under the mouse leaves no gesture: " + gestures.left());
    w.p.presets.loadPreset (0);
    w.settle();
    std::cout << "    " << held << " things held while the window closed" << std::endl;
});

static test::Suite history ("Window: undo and redo across the views", []
{
    Window w;
    w.p.undoManager.clearUndoHistory();
    struct State { std::vector<float> values; juce::String patch; };
    auto now = [&] { return State { w.values(), w.patch() }; };
    auto equal = [] (const State& a, const State& b) { return same (a.values, b.values) && a.patch == b.patch; };
    std::vector<State> states { now() };
    auto step = [&] (const juce::String& what, ViewKind view, const std::function<void()>& change)
    {
        w.e->showView (view);
        w.settle();
        change();
        w.settle();
        check (! equal (now(), states.back()), what + " changes something");
        states.push_back (now());
    };
    auto dragPart = [&] (const juce::String& id, juce::Point<float> by)
    {
        auto* c = find (*w.e, id);
        check (c != nullptr, id + " is there");
        if (c == nullptr) return;
        const auto from = c->getLocalBounds().toFloat().getCentre();
        grab (*c, from, by);
        letGo (*c, from + by, from);
    };
    step ("a macro on Home", ViewKind::home, [&] { dragPart (ids::macro (0), { 0.0f, -30.0f }); });
    step ("the path", ViewKind::blend, [&] { dragPart ("blend-offset", { 0.0f, -30.0f }); });
    step ("a macro on Chord", ViewKind::chord, [&] { dragPart ("macro1", { 0.0f, 30.0f }); });
    step ("the chords", ViewKind::chord, [&] { auto c = w.p.patch.getChords(); c.pop_back(); w.p.patch.beginStep ("Remove Chord"); w.p.patch.setChords (c); });
    step ("a route", ViewKind::home, [&] { w.p.patch.beginStep ("Remove modulation"); w.p.patch.removeRoute (w.p.patch.getRoutes()[0].source, w.p.patch.getRoutes()[0].target); });
    step ("an envelope", ViewKind::home, [&] { dragPart (ids::env (0, "a"), { 0.0f, -30.0f }); });

    for (int round = 0; round < 2; ++round)
    {
        for (int i = (int) states.size() - 1; --i >= 0;)
        {
            w.e->showView (kViews[(i + round) % 3]);
            w.settle (2);
            w.p.undoLastStep();
            w.settle (4);
            check (equal (now(), states[(size_t) i]), "undo " + juce::String (i) + " in round " + juce::String (round) + " gives what was there");
        }
        check (! w.p.undoManager.canUndo(), "nothing else was put into the history");
        for (int i = 1; i < (int) states.size(); ++i)
        {
            w.e->showView (kViews[(i + round + 1) % 3]);
            w.settle (2);
            w.p.redoLastStep();
            w.settle (4);
            check (equal (now(), states[(size_t) i]), "redo " + juce::String (i) + " in round " + juce::String (round));
        }
        check (! w.p.undoManager.canRedo(), "and that is all of it");
    }
    // with a panel open that shows what is taken back
    for (int k : { 0, 1, 2, 5, 6 })
    {
        w.e->showView (ViewKind::home);
        panels()[(size_t) k].open (*w.e);
        w.settle (2);
        for (int i = 0; i < 6; ++i) { w.p.undoLastStep(); w.settle (1); }
        check (equal (now(), states.front()), panels()[(size_t) k].key + " open: all of it back");
        for (int i = 0; i < 6; ++i) { w.p.redoLastStep(); w.settle (1); }
        check (equal (now(), states.back()), panels()[(size_t) k].key + " open: and there again");
        w.e->closePopover();
    }
});

static test::Suite pictures ("Window: kept pictures are never old", []
{
    Window w;
    auto& e = *w.e;
    e.setVisible (true);
    auto draw = [&] { return e.createComponentSnapshot (e.getLocalBounds(), true, 1.0f); };
    int seen = 0, bad = 0;
    auto compare = [&] (const juce::String& after)
    {
        test::pumpUntilReady (w.p);
        w.settle (4);
        for (int i = 0; i < 6; ++i) draw();                             // a picture is made when a thing has stood still for a while
        const auto kept = draw();
        setPicturesKept (false);
        const auto anew = draw();
        setPicturesKept (true);
        const juce::Image::BitmapData a (kept, juce::Image::BitmapData::readOnly), b (anew, juce::Image::BitmapData::readOnly);
        int count = 0;
        juce::Rectangle<int> where;
        juce::Point<int> first;
        for (int y = 0; y < a.height; ++y)
            for (int x = 0; x < a.width; ++x)
                for (int c = 0; c < a.pixelStride; ++c)
                    if (std::abs ((int) a.getPixelPointer (x, y)[c] - (int) b.getPixelPointer (x, y)[c]) > 10)
                    {
                        if (count++ == 0) first = { x, y };
                        where = where.isEmpty() ? juce::Rectangle<int> (x, y, 1, 1) : where.getUnion ({ x, y, 1, 1 });
                    }
        ++seen;
        // (an edge that lies exactly on a pixel may be drawn a hair beside it in a picture)
        const bool fine = count == 0 || st::testing::apartByAFraction (kept, anew);
        if (! fine) st::testing::saveDifference (kept, anew, first, after);
        if (! fine && ++bad > 12) return;
        check (fine, "after " + after + " " + juce::String (count) + " values are old, first at " + first.toString() + ", in " + where.toString());
    };
    juce::Random random (7);
    auto shuffle = [&] (int from, int step)
    {
        const auto& all = w.p.getParameters();
        for (int i = from; i < all.size(); i += step) all[i]->setValueNotifyingHost (random.nextFloat());
    };
    for (int v = 0; v < 3; ++v)
    {
        const juce::String name (kNames[v]);
        e.showView (kViews[v]);
        w.p.presets.loadPreset (1);
        compare (name + ": opening");
        for (int i = 0; i < (int) w.p.presets.getPresets().size(); ++i) { w.p.presets.loadPreset (i); compare (name + ": preset " + juce::String (i)); }
        for (int part = 0; part < 6; ++part) { shuffle (part, 6); compare (name + ": sixth " + juce::String (part) + " of the parameters"); }
        w.p.undoLastStep();
        compare (name + ": undo");
        w.p.presets.loadPreset (1);
        compare (name + ": the preset again");
        for (int m = 0; m < 8; ++m) w.p.patch.setMacroName (m, "Name " + juce::String (m));
        compare (name + ": new names of macros");
        for (auto& route : w.p.patch.getRoutes()) w.p.patch.removeRoute (route.source, route.target);
        compare (name + ": no routes");
        e.getMods().setDragSource (srcLfo);
        compare (name + ": a source on its way");
        e.getMods().setDragSource (-1);
        compare (name + ": and gone");
        for (int s = 0; s < 4; ++s) w.p.library.step (s, (SourceType) w.p.getChoice (ids::source (s, "type")), 1);
        compare (name + ": other sounds");
        for (int n : { 60, 64, 67 }) w.p.playNote (n, 0.8f, true);
        compare (name + ": three notes");
        for (int n : { 60, 64, 67 }) w.p.playNote (n, 0.0f, false);
        compare (name + ": let go");
        for (auto& panel : panels())
        {
            if (v > 0 && panel.key.startsWith ("fx")) continue;
            w.p.presets.loadPreset (1);
            panel.open (e);
            compare (name + ": " + panel.key);
            shuffle (v, 3);
            compare (name + ": " + panel.key + " and other parameters");
            w.p.presets.loadPreset (0);
            compare (name + ": " + panel.key + " and another preset");
            e.closePopover();
        }
    }
    std::cout << "    " << seen << " times compared" << std::endl;
});

/** When a host stops calling (its transport stopped, a track switched off) nothing sounds any more, though keys may still be held:
    all pictures say so, as in a window in which nothing has been played. Only the keys that are down stay lit. */
static test::Suite hostStops ("Window: the host stops in the middle of a chord", []
{
    for (auto v : kViews)
        for (const bool byPad : { false, true })
        {
            const auto name = juce::String (kNames[(int) v]) + (byPad ? ", a chord key" : ", four keys");
            const std::vector<int> keys = byPad ? std::vector<int> { Performer::chordKeyNote (1) } : std::vector<int> { 57, 64, 72, 79 };
            Window played, quiet;
            for (auto* w : { &played, &quiet })
            {
                w->e->setVisible (true);
                test::pumpUntilReady (w->p);
                if (byPad) test::set (w->p, ids::chord ("one"), 1.0f);
                w->e->showView (v);
                w->settle();
            }
            for (int k : keys) played.p.playNote (k, 0.8f, true);
            for (int i = 0; i < 20; ++i) { played.settle (2); quiet.settle (2); }
            /** Pixels that differ from the quiet window, by component, and where in it. */
            auto differing = [&]
            {
                const auto a = played.e->createComponentSnapshot (played.e->getLocalBounds(), true, 1.0f), b = quiet.e->createComponentSnapshot (quiet.e->getLocalBounds(), true, 1.0f);
                const juce::Image::BitmapData p (a, juce::Image::BitmapData::readOnly), q (b, juce::Image::BitmapData::readOnly);
                std::map<juce::String, std::pair<int, juce::Rectangle<int>>> where;
                for (int y = 0; y < p.height; ++y)
                    for (int x = 0; x < p.width; ++x)
                        for (int c = 0; c < 3; ++c)
                            if (std::abs ((int) p.getPixelPointer (x, y)[c] - (int) q.getPixelPointer (x, y)[c]) > 12)
                            {
                                auto* at = played.e->getComponentAt (x, y);
                                while (at != nullptr && at->getComponentID().isEmpty() && at->getTitle().isEmpty()) at = at->getParentComponent();
                                auto& [n, area] = where[at == nullptr ? juce::String ("window") : at->getTitle()];
                                area = n++ == 0 ? juce::Rectangle<int> (x, y, 1, 1) : area.getUnion ({ x, y, 1, 1 });
                                break;
                            }
                return where;
            };
            int whileItSounds = 0;
            for (auto& [what, found] : differing()) if (what != "Keyboard") whileItSounds += found.first;
            check (whileItSounds > 1000, name + ": while it sounds the pictures show it, " + juce::String (whileItSounds));
            for (int i = 0; i < 240; ++i) { if (i % 20 == 0) st::pumpMessages (0.001); for (auto* w : { &played, &quiet }) w->e->tick (1.0 / 60.0); }
            for (auto& [what, found] : differing())
            {
                const auto& [n, area] = found;
                // the last velocity stays; the chorus and the rings behind the circle stand still wherever they were
                if (what == "Velocity Curve" || what == "Chorus" || (v == ViewKind::chord && (what == "window" || n < 120))) continue;
                if (what == "Keyboard") check (area.getWidth() <= (byPad ? 26 : 23 * 26), name + ": only what is held stays lit on the keys, " + area.toString());
                else check (false, name + ": " + what + " still shows " + juce::String (n) + " pixels of it in " + area.toString());
            }
            for (int i = 0; i < 6; ++i) { played.settle (2); quiet.settle (2); }
            check (played.p.engine.feedback.numSounding.load() > 0, name + ": the host goes on, and so does the sound");
        }
});

static test::Suite signs ("Window: sharps, flats and minus signs", []
{
    const juce::String sharp = juce::String::charToString (0x266f), flat = juce::String::charToString (0x266d), minus = juce::String::charToString (0x2212);
    check (style::signs ("F# blues, Bbm7b5, bVII, Abadd9") == "F" + sharp + " blues, B" + flat + "m7" + flat + "5, " + flat + "VII, A" + flat + "add9", "names of notes and chords: " + style::signs ("F# blues, Bbm7b5, bVII, Abadd9"));
    check (style::tidy ("-3.00 dB") == minus + "3 dB" && style::minus ("-12") == minus + "12", "numbers");
    for (const juce::String& name : { "C" + sharp + " minor", "B" + flat, juce::String ("A minor"), sharp })
        for (float em : { 10.5f, 32.0f })
        {
            juce::Image image (juce::Image::ARGB, 600, 100, true);
            { juce::Graphics g (image); g.addTransform (juce::AffineTransform::scale (2.0f)); style::text (g, name, 250.0f, 40.0f, em, juce::Colours::white, style::Anchor::right); }
            int first = 600, last = 0;
            for (int x = 0; x < 600; ++x) for (int y = 0; y < 100; ++y) if (image.getPixelAt (x, y).getAlpha() > 60) { first = juce::jmin (first, x); last = juce::jmax (last, x); }
            const float wide = 0.5f * (float) (last - first + 1);
            check (std::abs (wide - style::width (name, em)) < 0.14f * em + 1.0f && std::abs (0.5f * (float) last - 250.0f) < 0.12f * em + 1.0f, name + " is as wide as it says and ends where it should: " + juce::String (wide, 1) + " of " + juce::String (style::width (name, em), 1));
        }
});

/** In a real window macOS does every step of the drawing once for each place that has changed: with forty small ones a frame took five times as
    long as with one large one, which no drawing into an image shows. */
static test::Suite onePlace ("Window: what a frame changes is one place", []
{
    struct Counter : juce::CachedComponentImage
    {
        Counter (int& n, juce::Component& c) : calls (n), owner (c) {}
        void paint (juce::Graphics& g) override { owner.paintEntireComponent (g, true); }
        bool invalidateAll() override { ++calls; return true; }
        bool invalidate (const juce::Rectangle<int>&) override { ++calls; return true; }
        void releaseResources() override {}
        int& calls;
        juce::Component& owner;
    };
    juce::Component host;                                           // stands around the editor as a plug-in's own window does
    Window w;
    host.setSize (w.e->getWidth(), w.e->getHeight());
    host.setVisible (true);
    host.addAndMakeVisible (*w.e);
    int calls = 0;
    host.setCachedComponentImage (new Counter (calls, host));
    auto count = [&] (int frames, int& drawn)
    {
        int most = 0;
        drawn = 0;
        for (int i = 0; i < frames; ++i)
        {
            juce::AudioBuffer<float> b (2, 800);
            juce::MidiBuffer none;
            w.p.processBlock (b, none);
            if (i % 6 == 0) st::pumpMessages (0.001);
            calls = 0;
            w.e->tick (1.0 / 60.0);
            most = juce::jmax (most, calls);
            drawn += calls > 0 ? 1 : 0;
        }
        return most;
    };
    for (int v = 0; v < 3; ++v)
    {
        w.e->showView (kViews[v]);
        w.settle();
        for (int n : { 48, 55, 64 }) w.p.playNote (n, 0.8f, true);
        int drawn = 0;
        [[maybe_unused]] const int most = count (60, drawn);
       #if ! JUCE_LINUX                                          // draws all the places in one go
        check (most == 1, juce::String (kNames[v]) + ": " + juce::String (most) + " places in one frame");
       #endif
        check (drawn >= 55, juce::String (kNames[v]) + ": " + juce::String (drawn) + " of 60 frames move while it sounds");
        for (int n : { 48, 55, 64 }) w.p.playNote (n, 0.0f, false);
    }
    w.e->showView (ViewKind::home);
    panels()[1].open (*w.e);
    w.settle();
   #if ! JUCE_LINUX
    int drawn = 0;
    check (count (30, drawn) <= 1, "nor more with a panel open");
   #endif
    host.setCachedComponentImage (nullptr);
    host.removeChildComponent (w.e.get());
});

static test::Suite cost ("Window: what a frame costs", []
{
    struct Recorder : juce::CachedComponentImage
    {
        Recorder (juce::RectangleList<int>& r, juce::Component& c) : list (r), owner (c) {}
        void paint (juce::Graphics& g) override { owner.paintEntireComponent (g, true); }
        bool invalidateAll() override { list.add (owner.getLocalBounds()); return true; }
        bool invalidate (const juce::Rectangle<int>& r) override { list.add (r.getIntersection (owner.getLocalBounds())); return true; }
        void releaseResources() override {}
        juce::RectangleList<int>& list;
        juce::Component& owner;
    };
    Window w;
    auto& e = *w.e;
    for (int n : { 48, 52, 55, 60, 64, 67, 71, 74 }) w.p.playNote (n, 0.8f, true);
    juce::RectangleList<int> dirty;
    e.setVisible (true);                                            // or it passes nothing on that wants to be drawn
    e.setCachedComponentImage (new Recorder (dirty, e));
    juce::Image screen (juce::Image::ARGB, 2560, 1600, true);
    // as macOS does it: one area around all that has changed, at two pixels a point
    auto measure = [&] (const juce::String& name, double most)
    {
        double sum = 0.0, ticks = 0.0, worst = 0.0, area = 0.0, work = 0.0;
        for (int i = 0; i < 200; ++i)
        {
            juce::AudioBuffer<float> b (2, 400);
            juce::MidiBuffer none;
            w.p.processBlock (b, none);
            w.p.processBlock (b, none);
            if (i % 6 == 0) st::pumpMessages (0.001);
            dirty.clear();
            const double done = test::millionInstructions();
            const double t0 = test::threadMs();
            e.tick (1.0 / 60.0);
            const double t1 = test::threadMs();
            if (! dirty.isEmpty())
            {
                juce::Graphics g (screen);
                g.addTransform (juce::AffineTransform::scale (2.0f));
                g.reduceClipRegion (dirty.getBounds());
                e.paintEntireComponent (g, true);
            }
            const double ms = test::threadMs() - t0;
            if (i < 40) continue;
            work += (test::millionInstructions() - done) / 160.0;
            sum += ms / 160.0;
            ticks += (t1 - t0) / 160.0;
            worst = juce::jmax (worst, ms);
            area += (double) dirty.getBounds().getWidth() * dirty.getBounds().getHeight() / (160.0 * 1280.0 * 800.0);
        }
        std::cout << "    " << name << ": " << juce::String (sum, 2) << " ms a frame (" << juce::String (ticks, 2) << " of them without drawing), at most " << juce::String (worst, 1) << ", " << juce::String (work, 1) << " million instructions"
                  << ", " << juce::roundToInt (100.0 * area) << " % of the window" << std::endl;
        check (area > 0.005, name + ": something is drawn at all");
        // An M-series core with nothing else to do gets through some 14 million of them in a millisecond. Counted that way the result
        // is the same while the machine is busy.
        check (work > 0.0 ? work < 14.0 * most : sum < most, name + ": a frame takes " + juce::String (sum, 2) + " ms, " + juce::String (work, 1) + " million instructions");
    };
    for (int v = 0; v < 3; ++v)
    {
        e.showView (kViews[v]);
        w.settle();
        measure (kNames[v], 8.0);
    }
    test::set (w.p, ids::chord ("one"), 1.0f);
    e.showView (ViewKind::chord);
    measure ("Chord with one finger", 8.0);
    e.showView (ViewKind::home);
    for (int k : { 0, 1, 2, 5 })
    {
        panels()[(size_t) k].open (e);
        w.settle();
        measure ("Home with " + panels()[(size_t) k].key, 12.0);
        e.closePopover();
        w.settle();
    }
    e.setCachedComponentImage (nullptr);
});
