#include "Harness.h"
#include <st_shell/testing/st_gestures.h>

/*  The bottom row of Home, the settings of the effects and the table of the modulations: what the mouse does to the sound, that one
    step of undo takes it back, and that they follow what is changed elsewhere. */

using namespace stsynth;

namespace
{
struct Window
{
    test::InitSynth p;
    std::unique_ptr<juce::AudioProcessorEditor> ed;
    explicit Window (int preset = 1)
    {
        test::open (p);
        p.presets.loadPreset (preset);
        ed.reset (p.createEditor());
        ed->setSize (StSynthEditor::designWidth, StSynthEditor::designHeight);
        settle();
    }
    StSynthEditor& editor() { return dynamic_cast<StSynthEditor&> (*ed); }
    void frames (int n) { for (int i = 0; i < n; ++i) editor().tick (1.0 / 60.0); }
    /** Lets change messages arrive and everything come to rest. */
    void settle() { st::pumpMessages (0.01); frames (60); }
    juce::Component* look (const juce::String& id)
    {
        std::vector<juce::Component*> stack { ed.get() };
        while (! stack.empty())
        {
            auto* c = stack.back();
            stack.pop_back();
            if (c->getComponentID() == id) return c;
            for (auto* child : c->getChildren()) stack.push_back (child);
        }
        return nullptr;
    }
    juce::Component& find (const juce::String& id)
    {
        auto* c = look (id);
        test::check (c != nullptr, id + " is there");
        return c != nullptr ? *c : *ed;
    }
    juce::Component& tile (Fx f) { return find ("fxTile" + juce::String ((int) f)); }
    juce::Component& bar (Fx f) { return find ("fxBar" + juce::String ((int) f)); }
    float get (const juce::String& id) { return test::get (p, id); }
    void undo() { p.undoLastStep(); settle(); }
};
juce::MouseEvent event (juce::Component& c, juce::Point<float> at, juce::Point<float> down, int mods, bool dragged)
{
    const auto now = juce::Time::getCurrentTime();
    return { juce::Desktop::getInstance().getMainMouseSource(), at, juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | mods), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, now, down, now, 1, dragged };
}
void drag (juce::Component& c, juce::Point<float> from, juce::Point<float> by, int mods = 0, bool letGo = true)
{
    // the events of a real mouse stay where they are in the window, also when the component moves with it
    const auto start = c.getPosition().toFloat();
    auto here = [&] (juce::Point<float> p) { return p + start - c.getPosition().toFloat(); };
    c.mouseMove (event (c, from, from, 0, false));
    c.mouseDown (event (c, from, from, mods, false));
    for (int i = 1; i <= 8; ++i) c.mouseDrag (event (c, here (from + by * ((float) i / 8.0f)), here (from), mods, true));
    if (letGo) c.mouseUp (event (c, here (from + by), here (from), mods, true));
}
void press (juce::Component& c, juce::Point<float> p, int mods = 0)
{
    c.mouseMove (event (c, p, p, 0, false));
    st::testing::click (c, p, mods);
}
void typeInto (juce::Component& c, const juce::String& t)
{
    auto* field = st::testing::openField (c);
    test::check (field != nullptr, "a field opens for " + t);
    if (field == nullptr) return;
    field->setText (t, false);
    if (field->onReturnKey) field->onReturnKey();
    st::pumpMessages (0.01);
}
bool near (float a, float b, float by = 0.01f) { return std::abs (a - b) <= by; }
bool same (const ModRoute& a, const ModRoute& b) { return a.source == b.source && a.target == b.target && near (a.depth, b.depth, 0.0001f) && a.bipolar == b.bipolar && a.on == b.on; }
bool hasTypes (Fx f) { return f == Fx::drive || f == Fx::chorus || f == Fx::delay || f == Fx::reverb; }
constexpr int cmd = juce::ModifierKeys::commandModifier;
constexpr juce::Point<float> picture { 40.0f, 36.0f }, name { 40.0f, 72.0f };       // in a tile
}

static test::Suite macros ("Macros", []
{
    Window w;
    auto& patch = w.p.patch;
    auto& m = w.find ("macroName1");
    st::testing::doubleClick (m, { 25.0f, 7.0f });
    typeInto (m, "Brightness");
    test::check (patch.getMacroName (0) == "Brightness", "a double click writes another name");
    w.undo();
    test::check (patch.getMacroName (0) == "Open", "one step back");
    m.handleCommandMessage (2);
    test::check (patch.getMacroName (0) == "Macro 1", "its original name");
    w.undo();

    const auto before = patch.getRoutes().size();
    test::check (! w.find ("macroSocket7").isVisible() && w.find ("macroSocket1").isVisible(), "only used macros show their ring");
    w.find ("macroName2").handleCommandMessage (3);
    w.settle();
    test::check (patch.getRoutesFrom (srcMacro + 1).empty() && patch.getRoutes().size() == before - 2 && ! w.find ("macroSocket2").isVisible(), "its routes are removed together");
    w.undo();
    test::check (patch.getRoutes().size() == before && w.find ("macroSocket2").isVisible(), "and come back together");

    auto& link = w.find ("matrixLink");
    press (link, { 10.0f, 8.0f });
    test::check (w.editor().isPopoverOpen ("matrix"), "the words open the table");
    w.editor().closePopover();
    w.settle();
});

static test::Suite tiles ("Effect tiles", []
{
    Window w;
    auto& p = w.p;
    const auto order = p.patch.getFxOrder();
    press (w.tile (Fx::drive), name);
    w.settle();
    test::check (w.get (ids::fx (Fx::drive, "on")) < 0.5f && ! w.editor().isPopoverOpen ("fx0"), "a click on the name switches it off");
    w.undo();
    test::check (w.get (ids::fx (Fx::drive, "on")) > 0.5f, "one step back");
    {
        // what was done before a press stays when the press is taken back
        auto& dial = w.find ("a_pos");
        auto pressAfterTurning = [&] (const juce::String& what, const juce::String& id, juce::Component& c, juce::Point<float> at)
        {
            drag (dial, dial.getLocalBounds().toFloat().getCentre(), { 0.0f, -9.0f });
            const float turned = w.get ("a_pos"), before = w.get (id);
            press (c, at);
            w.settle();
            test::check (! near (w.get (id), before), what + " does something");
            w.undo();
            test::check (near (w.get (id), before) && near (w.get ("a_pos"), turned, 0.5f), what + " is an undo step of its own");
        };
        pressAfterTurning ("the name of a tile", ids::fx (Fx::drive, "on"), w.tile (Fx::drive), name);
        pressAfterTurning ("a source in a filter", ids::source (0, "route"), w.find (ids::filter (1, "routes")), { 10.0f, 8.0f });
        pressAfterTurning ("a filter behind the other", ids::filter (1, "from"), w.find (ids::filter (1, "routes")), { 203.0f, 8.0f });
    }

    press (w.tile (Fx::delay), picture);
    test::check (w.editor().isPopoverOpen ("fx3") && w.get (ids::fx (Fx::delay, "on")) > 0.5f, "a click on the picture opens the settings");
    w.editor().closePopover();
    w.settle();

    auto& drive = w.tile (Fx::drive);
    const auto home = drive.getPosition();
    drag (drive, picture, { 125.0f, 6.0f }, 0, false);
    test::check (p.patch.getFxOrder() == order && drive.getX() == home.x + 125, "a held tile follows the pointer; the sound waits");
    w.frames (60);
    test::check (w.tile (Fx::chorus).getX() == home.x && w.tile (Fx::delay).getX() == home.x + 180, "the others make room");
    drive.mouseUp (event (drive, picture, picture, 0, true));
    const auto moved = p.patch.getFxOrder();
    test::check (moved[0] == 1 && moved[1] == 2 && moved[2] == 0 && moved[3] == 3, "let go, it is the third");
    w.settle();
    test::check (drive.getPosition() == home.translated (120, 0), "and comes to rest there");
    w.undo();
    test::check (p.patch.getFxOrder() == order && drive.getPosition() == home, "one step back");

    const auto step = p.undoManager.getUndoDescription();
    drag (drive, picture, { 40.0f, 0.0f }, 0, false);
    drag (drive, picture, { -10.0f, 0.0f });
    w.settle();
    test::check (p.patch.getFxOrder() == order && p.undoManager.getUndoDescription() == step, "back at its place it leaves no step");

    drag (drive, picture, { 125.0f, 0.0f }, 0, false);
    p.presets.loadPreset (0);
    w.settle();
    drive.mouseDrag (event (drive, picture.translated (30.0f, 0.0f), picture, 0, true));
    drive.mouseUp (event (drive, picture, picture, 0, true));
    w.settle();
    test::check (p.patch.getFxOrder() == order, "a preset that arrives meanwhile keeps its own order");
});

static test::Suite bars ("Effect bars", []
{
    Window w;
    auto& p = w.p;
    const auto mix = ids::fx (Fx::reverb, "mix");
    const float before = w.get (mix);
    drag (w.bar (Fx::reverb), { 10.0f, 5.0f }, { 0.5f * st::feel::travel, 0.0f });
    test::check (near (w.get (mix), before + 50.0f, 0.6f), "half the travel of a dial is half the mix: " + juce::String (w.get (mix)));
    w.undo();
    test::check (near (w.get (mix), before), "one step back");
    press (w.bar (Fx::reverb), { 10.0f, 5.0f }, cmd);
    test::check (near (p.param (mix).getValue(), p.param (mix).getDefaultValue()), "Cmd-click resets");
    st::testing::doubleClick (w.bar (Fx::reverb), { 10.0f, 5.0f });
    typeInto (w.tile (Fx::reverb), "64%");
    test::check (near (w.get (mix), 64.0f, 0.1f), "a double click types");
    drag (w.bar (Fx::width), { 10.0f, 5.0f }, { 0.6f * st::feel::travel, 0.0f });
    test::check (near (w.get (ids::fx (Fx::width, "width")), 200.0f), "the width has a bar, too");

    // the equaliser: three gains with one hand
    const juce::String gains[] = { ids::fx (Fx::eq, "lowgain"), ids::fx (Fx::eq, "midgain"), ids::fx (Fx::eq, "highgain") };
    test::set (p, gains[0], 6.0f); test::set (p, gains[1], -4.0f); test::set (p, gains[2], 2.0f);
    w.settle();
    auto& eq = w.bar (Fx::eq);
    drag (eq, { 50.0f, 5.0f }, { -0.5f * st::feel::travel, 0.0f });
    w.settle();
    test::check (near (w.get (gains[0]), 3.0f, 0.06f) && near (w.get (gains[1]), -2.0f, 0.06f) && near (w.get (gains[2]), 1.0f, 0.06f), "half as strong");
    drag (eq, { 20.0f, 5.0f }, { -1.1f * st::feel::travel, 0.0f });
    w.settle();
    test::check (near (w.get (gains[0]), 0.0f), "down to nothing");
    drag (eq, { 5.0f, 5.0f }, { 1.1f * st::feel::travel, 0.0f });
    w.settle();
    test::check (near (w.get (gains[0]), 6.0f, 0.06f) && near (w.get (gains[1]), -4.0f, 0.06f), "and back to where they were");
    w.undo();
    test::check (near (w.get (gains[0]), 0.0f) && near (w.get (gains[1]), 0.0f), "one step for all three");

    for (auto& id : gains) test::set (p, id, 0.0f);
    w.settle();
    press (eq, { 20.0f, 5.0f });
    test::check (w.editor().isPopoverOpen ("fx5") && near (w.get (gains[0]), 0.0f), "with nothing set the bar opens the settings");
    w.editor().closePopover();
    w.settle();

    const int target = target::fx (target::phaserMix);
    w.editor().getMods().connect (srcLfo, target);
    test::check (p.patch.getRoute (srcLfo, target).has_value(), "a ring can go to a mix");
});

static test::Suite settings ("Effect settings", []
{
    Window w;
    auto& p = w.p;
    int gestures = 0;
    auto all = [&] { std::vector<float> v; for (auto* x : p.getParameters()) v.push_back (x->getValue()); return v; };
    for (int f = 0; f < kNumFx; ++f)
    {
        w.editor().showEffect ((Fx) f, w.tile ((Fx) f));
        w.settle();
        auto& panel = w.find ("fxEditor");
        gestures += st::testing::checkGestures (panel, [] (bool ok, const juce::String& what) { if (! ok) test::check (false, what); });
        const auto on = ids::fx ((Fx) f, "on");
        std::set<int> types;
        int starts = 0;
        for (;; ++starts)
        {
            const int n = starts;
            test::set (p, on, 0.0f);
            st::StateUndoManager::takeValuesOf (&p.undoManager);
            const auto values = all();
            panel.handleCommandMessage (n);
            if (w.get (on) < 0.5f) break;
            if (hasTypes ((Fx) f)) types.insert (p.getChoice (ids::fx ((Fx) f, "type")));
            p.undoLastStep();
            const auto after = all();
            test::check (std::equal (after.begin(), after.end(), values.begin(), [] (float a, float b) { return near (a, b, 1.0e-5f); }), fxNames()[f] + ": one step takes back all of starting point " + juce::String (n + 1));
        }
        test::check (starts >= 5, fxNames()[f] + ": " + juce::String (starts) + " starting points switch it on");
        if (hasTypes ((Fx) f) && (Fx) f != Fx::reverb) test::check ((int) types.size() == p.param (ids::fx ((Fx) f, "type")).getAllValueStrings().size(), fxNames()[f] + ": " + juce::String (types.size()) + " types among them");
        if ((Fx) f == Fx::reverb) for (auto t : { ReverbType::halo, ReverbType::nebula }) test::check (types.count ((int) t) == 1, reverbTypeNames()[(int) t] + " is among them");
        p.presets.loadPreset (f % 2);
        w.settle();
        test::check (w.editor().isPopoverOpen ("fx" + juce::String (f)), "it stays open when a preset arrives");
        w.editor().closePopover();
        w.settle();
    }
    test::check (gestures == target::numFxT, "every dial of the effects: " + juce::String (gestures));

    w.editor().showEffect (Fx::delay, w.tile (Fx::delay));
    test::set (p, ids::fx (Fx::delay, "sync"), 0.0f);
    w.settle();
    test::check (w.find (ids::fx (Fx::delay, "time")).isVisible() && ! w.find ("fxDivision").isVisible(), "free time: a dial");
    press (w.find ("fxSync"), { 5.0f, 5.0f });
    w.settle();
    test::check (! w.find (ids::fx (Fx::delay, "time")).isVisible() && w.find ("fxDivision").isVisible(), "in step: a menu of divisions");
    w.editor().closePopover();
    w.settle();

    w.editor().showEffect (Fx::eq, w.tile (Fx::eq));
    test::set (p, ids::fx (Fx::eq, "midfreq"), 1000.0f);
    test::set (p, ids::fx (Fx::eq, "midgain"), 0.0f);
    w.settle();
    auto& curve = w.find ("eqCurve");
    const float width = (float) curve.getWidth(), height = (float) curve.getHeight(), octave = width / std::log2 (1000.0f), db = (height * 0.5f - 10.0f) / 20.0f;
    const juce::Point<float> node (std::log2 (50.0f) * octave, height * 0.5f);
    drag (curve, node, { octave, -6.0f * db });
    test::check (near (w.get (ids::fx (Fx::eq, "midfreq")), 2000.0f, 20.0f) && near (w.get (ids::fx (Fx::eq, "midgain")), 6.0f, 0.1f), "a point is dragged to 2 kHz, +6 dB");
    w.undo();
    test::check (near (w.get (ids::fx (Fx::eq, "midfreq")), 1000.0f, 2.0f) && near (w.get (ids::fx (Fx::eq, "midgain")), 0.0f), "one step for both");
    st::testing::doubleClick (curve, node);
    typeInto (curve, "400 Hz");
    test::check (near (w.get (ids::fx (Fx::eq, "midfreq")), 400.0f, 1.0f), "a frequency is typed");
});

static test::Suite startsAnew ("Effect settings: a starting point leaves nothing of what was before", []
{
    Window w;
    auto& p = w.p;
    for (int f = 0; f < kNumFx; ++f)
    {
        w.editor().showEffect ((Fx) f, w.tile ((Fx) f));
        w.settle();
        auto& panel = w.find ("fxEditor");
        std::vector<juce::RangedAudioParameter*> all;
        for (auto* q : p.getParameters()) if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (q); r != nullptr && r->getParameterID().startsWith (ids::fx ((Fx) f, ""))) all.push_back (r);
        const auto on = ids::fx ((Fx) f, "on");
        for (int n = 0; n < 20; ++n)
        {
            std::array<std::vector<float>, 2> after;
            for (size_t from = 0; from < 2; ++from)
            {
                for (auto* r : all) if (r->getParameterID() != on) r->setValueNotifyingHost ((float) from);
                test::set (p, on, 0.0f);
                panel.handleCommandMessage (n);
                const bool inStep = (Fx) f == Fx::delay && p.isOn (ids::fx (Fx::delay, "sync"));
                for (auto* r : all) if (! (r->getParameterID() == ids::fx (Fx::delay, inStep ? "time" : "div"))) after[from].push_back (r->getValue());
            }
            if (w.get (on) < 0.5f) break;
            test::check (std::equal (after[0].begin(), after[0].end(), after[1].begin(), after[1].end(), [] (float a, float b) { return near (a, b, 1.0e-5f); }), fxNames()[f] + ", " + juce::String (n + 1));
        }
        w.editor().closePopover();
        w.settle();
    }
});

/** Pixels that differ clearly. */
static int changed (const juce::Image& a, const juce::Image& b)
{
    int n = 0;
    for (int y = 0; y < a.getHeight(); ++y) for (int x = 0; x < a.getWidth(); ++x) n += std::abs (a.getPixelAt (x, y).getBrightness() - b.getPixelAt (x, y).getBrightness()) > 0.12f;
    return n;
}
static test::Suite typePictures ("Effect settings: every type shows what it is", []
{
    Window w;
    auto& p = w.p;
    for (auto f : { Fx::drive, Fx::chorus, Fx::delay, Fx::reverb })
    {
        const auto type = ids::fx (f, "type");
        const auto names = p.param (type).getAllValueStrings();
        w.editor().showEffect (f, w.tile (f));
        w.settle();
        auto& menu = w.find ("fxType");
        test::check (menu.getTitle() == fxNames()[(int) f] + " Type", "a screen reader says " + menu.getTitle());
        std::vector<juce::Image> inRow, inPanel;
        juce::StringArray tips;
        for (int t = 0; t < names.size(); ++t)
        {
            test::set (p, type, (float) t);
            w.settle();
            auto& display = w.find ("fxPicture");
            inRow.push_back (w.tile (f).createComponentSnapshot ({ 13, 16, 54, 40 }, true, 2.0f));
            inPanel.push_back (display.createComponentSnapshot (display.getLocalBounds(), true, 1.0f));
            const auto tip = dynamic_cast<juce::SettableTooltipClient&> (menu).getTooltip();
            test::check (tip.startsWith (names[t] + ": "), "the menu says what it is like: " + tip);
        }
        // the rooms of the first eight reverbs look alike: they differ in what is heard
        for (int a = 0; a < names.size(); ++a) for (int b = 0; b < a; ++b)
            if (f != Fx::reverb || a >= (int) ReverbType::halo)
            {
                const int small = changed (inRow[(size_t) a], inRow[(size_t) b]), large = changed (inPanel[(size_t) a], inPanel[(size_t) b]);
                test::check (small > 60 && large > 150, names[a] + " looks different from " + names[b] + ": " + juce::String (small) + ", " + juce::String (large));
            }
        w.editor().closePopover();
        w.settle();
    }
});

static test::Suite ducking ("Effect settings: ducking", []
{
    Window w;
    auto& p = w.p;
    for (auto f : { Fx::delay, Fx::reverb })
    {
        w.editor().showEffect (f, w.tile (f));
        test::set (p, ids::fx (f, "duck"), 0.0f);
        test::set (p, ids::fx (f, f == Fx::delay ? "feedback" : "decay"), f == Fx::delay ? 80.0f : 4.0f);
        w.settle();
        auto& duck = w.find (ids::fx (f, "duck"));
        test::check (dynamic_cast<juce::SettableTooltipClient&> (duck).getTooltip() == "Steps back while you play, comes forward in the gaps", "it says what it does");
        for (int k = target::fx (f == Fx::delay ? target::delayTime : target::reverbDecay), n = 0; n < 6; ++n)
        {
            auto& other = w.find (target::id (k + n));
            const bool mix = &other == &w.find (ids::fx (f, "mix"));
            test::check (mix || ! other.isVisible() || other.getX() < w.find (ids::fx (f, "mix")).getX(), "the mix stands last, after " + other.getTitle());
        }
        // light in the picture where the sound still plays and long after it
        auto light = [&]
        {
            auto& c = w.find ("fxPicture");
            const auto image = c.createComponentSnapshot (c.getLocalBounds(), true, 1.0f);
            const int left = f == Fx::delay ? 8 : (int) (0.44f * (float) image.getWidth()) + 20, near = f == Fx::delay ? 50 : 22;
            std::array<float, 2> sum {};
            for (int x = left; x < image.getWidth() - 40; ++x) for (int y = 0; y < image.getHeight(); ++y)
                if (x < left + near || x > left + 3 * near) sum[x < left + near ? 0 : 1] += image.getPixelAt (x, y).getBrightness();
            return sum;
        };
        const auto before = light();
        test::set (p, ids::fx (f, "duck"), 100.0f);
        w.settle();
        const auto after = light();
        test::check (after[0] < 0.9f * before[0] && after[1] > 0.97f * before[1], fxNames()[(int) f] + ": it steps back only near the sound, " + juce::String (after[0] / before[0], 2) + " and " + juce::String (after[1] / before[1], 2));
        w.editor().closePopover();
        w.settle();
    }
});

static test::Suite delay ("Effect settings: the delay and the song", []
{
    struct Head : juce::AudioPlayHead
    {
        double bpm = 120.0;
        juce::Optional<PositionInfo> getPosition() const override { PositionInfo i; i.setBpm (bpm); return i; }
    } head;
    Window w;
    auto& p = w.p;
    p.setPlayHead (&head);
    auto at = [&] (double bpm)
    {
        head.bpm = bpm;
        juce::AudioBuffer<float> b (2, 512);
        juce::MidiBuffer none;
        p.processBlock (b, none);
        w.settle();
    };
    /** Columns of the picture in which an echo stands above the middle, and whether anything is written at the bottom left. */
    struct Seen { std::vector<int> echoes; bool words = false; };
    auto look = [&]
    {
        auto& c = w.find ("fxPicture");
        const auto image = c.createComponentSnapshot (c.getLocalBounds(), true, 1.0f);
        Seen s;
        bool was = false;
        for (int x = 4; x < image.getWidth() - 40; ++x) { const bool is = image.getPixelAt (x, image.getHeight() / 2 - 4).getBrightness() > 0.3f; if (is && ! was) s.echoes.push_back (x); was = is; }
        int bright = 0;
        for (int x = 8; x < 200; ++x) for (int y = image.getHeight() - 17; y < image.getHeight() - 7; ++y) bright += image.getPixelAt (x, y).getBrightness() > 0.45f;
        s.words = bright > 60;
        return s;
    };
    auto& tile = w.tile (Fx::delay);
    auto tip = [&] { tile.mouseExit (event (tile, picture, picture, 0, false)); tile.mouseMove (event (tile, picture, picture, 0, false)); return dynamic_cast<juce::SettableTooltipClient&> (tile).getTooltip(); };
    test::set (p, ids::fx (Fx::delay, "sync"), 1.0f);
    test::set (p, ids::fx (Fx::delay, "feedback"), 60.0f);
    test::set (p, ids::fx (Fx::delay, "width"), 0.0f);
    test::set (p, ids::fx (Fx::delay, "div"), (float) divisionIndex ("1/8"));
    w.editor().showEffect (Fx::delay, tile);
    at (120.0);
    test::check (near ((float) p.getTempo(), 120.0f), "the window knows the tempo");
    const auto normal = look();
    at (60.0);
    const auto slow = look();
    test::set (p, ids::fx (Fx::delay, "div"), (float) divisionIndex ("1/4"));
    at (120.0);
    const auto longer = look();
    test::check (normal.echoes.size() > 3 && slow.echoes.size() > 3 && slow.echoes[1] - slow.echoes[0] > normal.echoes[1] - normal.echoes[0], "in a slow song the echoes are further apart");
    test::check (slow.echoes == longer.echoes, "1/8 at 60 bpm looks like 1/4 at 120");
    test::check (! normal.words && ! slow.words && ! tip().contains ("Too long"), "there is nothing to say about them");
    test::set (p, ids::fx (Fx::delay, "div"), (float) divisionIndex ("8 bars"));
    at (10.0);                                                              // 192 s
    test::check (look().words && tip().startsWith ("Too long at 10 bpm: an echo comes every "), "a division longer than the line is named: " + tip());
    test::set (p, ids::fx (Fx::delay, "sync"), 0.0f);
    at (10.0);
    test::check (! look().words && ! tip().contains ("Too long"), "a time of its own always fits");
    p.setPlayHead (nullptr);
});

static test::Suite voice ("Voice panel", []
{
    Window w;
    const auto bend = ids::voice ("curve"), amount = ids::voice ("vel");
    auto& curve = w.find ("velocityCurve");
    test::set (w.p, bend, 0.0f);
    w.settle();
    drag (curve, { 24.0f, 24.0f }, { 0.0f, -120.0f });
    test::check (near (w.get (bend), -50.0f, 1.0f), "upwards: loud sooner, " + juce::String (w.get (bend)));
    w.undo();
    test::check (near (w.get (bend), 0.0f), "one step back");
    const float before = w.get (amount);
    drag (w.find ("velocityAmount"), { 30.0f, 7.0f }, { 0.0f, before > 50.0f ? 96.0f : -96.0f });
    test::check (near (std::abs (w.get (amount) - before), 20.0f, 0.5f), "the caption sets how much of it reaches the level");
    st::testing::doubleClick (w.find ("velocityAmount"), { 30.0f, 7.0f });
    typeInto (w.find ("velocityAmount"), "35");
    test::check (near (w.get (amount), 35.0f), "or is typed");
    const float legato = w.get (ids::voice ("legato"));
    press (w.find ("legato"), { 13.0f, 8.0f });
    test::check (! near (w.get (ids::voice ("legato")), legato), "legato switches");
});

static test::Suite matrix ("Modulation matrix", []
{
    Window w;
    auto& patch = w.p.patch;
    const auto routes = patch.getRoutes();
    w.editor().showMatrix();
    w.settle();
    auto shown = [&] { int n = 0; for (int i = 1; i <= kMaxRoutes; ++i) if (auto* r = w.look ("route" + juce::String (i))) n += r->isVisible() ? 1 : 0; return n; };
    auto route = [&] (int s, int t) { return patch.getRoute (s, t).value_or (ModRoute()); };
    const int src = routes[0].source, dst = routes[0].target;
    const int all = (int) routes.size();
    test::check (shown() == all && all > 0, "a row for every route");
    auto& row = w.find ("route1");
    constexpr juce::Point<float> light { 11.0f, 12.0f }, depth { 442.0f, 12.0f }, both { 557.0f, 12.0f }, away { 581.0f, 12.0f };

    press (row, light);
    test::check (! route (src, dst).on, "off");
    w.undo();
    test::check (route (src, dst).on, "one step back");
    press (row, both);
    test::check (route (src, dst).bipolar != routes[0].bipolar, "the other way of moving");
    w.undo();
    drag (row, depth, { 20.0f, 0.0f });
    test::check (near (route (src, dst).depth, routes[0].depth + 2.0f * 20.0f / st::feel::travel, 0.002f), "dragged deeper: " + juce::String (route (src, dst).depth));
    w.undo();
    test::check (near (route (src, dst).depth, routes[0].depth, 0.0001f), "in one step");
    st::testing::doubleClick (row, depth);
    typeInto (row, juce::String::fromUTF8 ("\xe2\x88\x92") + "35%");
    test::check (near (route (src, dst).depth, -0.35f, 0.0001f), "typed, with a minus sign as it is shown");
    // the wheel over it belongs to the list while that is longer than its view
    const float typed = route (src, dst).depth;
    row.mouseMove (event (row, depth, depth, 0, false));
    test::check (all > 14, "the preset has more routes than fit: " + juce::String (all));
    row.mouseWheelMove (event (row, depth, depth, 0, false), { 0.0f, 0.25f, false, false, false });
    test::check (near (route (src, dst).depth, typed, 0.0f), "a longer table: no depth turns");
    // in a short one small moves add up, and one turn is one step
    patch.beginStep ("Shorter");
    for (int i = 10; i < all; ++i) patch.removeRoute (routes[(size_t) i].source, routes[(size_t) i].target);
    w.settle();
    for (int i = 0; i < 32; ++i) row.mouseWheelMove (event (row, depth, depth, 0, false), { 0.0f, 1.0f / 512.0f, false, true, false });
    for (int i = 0; i < 8; ++i) row.mouseWheelMove (event (row, depth, depth, 0, false), { 0.0f, 0.1f, false, true, true });
    test::check (near (route (src, dst).depth, typed + 2.0f * 2.0f * st::feel::wheelStep, 0.0011f), "the wheel, two notches long: " + juce::String (route (src, dst).depth));
    w.undo();
    test::check (near (route (src, dst).depth, typed, 0.0001f), "one step back");
    w.undo();
    test::check (shown() == all, "all of them again");
    press (row, depth, cmd);
    test::check (near (route (src, dst).depth, 0.4f, 0.0001f), "Cmd-click: the usual depth");
    w.undo(); w.undo();

    const int free = target::outGain;
    row.handleCommandMessage (2000 + free);
    w.settle();
    auto now = patch.getRoutes();
    test::check (now.size() == routes.size() && now[0].target == free && near (now[0].depth, routes[0].depth, 0.0001f) && now[1].target == routes[1].target, "another target, the same place in the table");
    w.undo();
    now = patch.getRoutes();
    test::check (now.size() == routes.size() && same (now[0], routes[0]) && same (now.back(), routes.back()), "one step back for the whole table");

    press (row, away);
    w.settle();
    test::check (shown() == all - 1 && ! patch.getRoute (src, dst).has_value(), "removed");
    w.undo();
    test::check (shown() == all, "and back");

    auto& panel = w.find ("matrix");
    panel.handleCommandMessage (1000 + srcWheel);
    test::check ((int) patch.getRoutes().size() == all, "a source alone is no route yet");
    panel.handleCommandMessage (2000 + free);
    w.settle();
    test::check (shown() == all + 1 && patch.getRoute (srcWheel, free).has_value(), "with a target it is there");
    w.undo();
    test::check (shown() == all, "one step back");

    press (w.find ("sortTarget"), { 10.0f, 10.0f });
    w.settle();
    drag (row, depth, { 10.0f, 0.0f });
    now = patch.getRoutes();
    const auto least = std::min_element (now.begin(), now.end(), [] (auto& a, auto& b) { return std::pair (a.target, a.source) < std::pair (b.target, b.source); });
    const auto was = std::find_if (routes.begin(), routes.end(), [&] (auto& r) { return r.source == least->source && r.target == least->target; });
    test::check (was != routes.end() && near (least->depth, was->depth + 2.0f * 10.0f / st::feel::travel, 0.002f), "sorted by target the first row is the lowest target");
    press (w.find ("sortOrder"), { 10.0f, 10.0f });

    // a preset arrives while a depth is held
    drag (row, depth, { 10.0f, 0.0f }, 0, false);
    w.p.presets.loadPreset (0);
    w.settle();
    row.mouseDrag (event (row, depth.translated (-30.0f, 0.0f), depth, 0, true));
    row.mouseUp (event (row, depth, depth, 0, true));
    w.settle();
    test::check (patch.getRoutes().empty() && shown() == 0, "the new preset's table, empty as it is");

    for (int s = 0; s < kNumModSources; ++s) for (int t = 0; t < 3; ++t) patch.setRoute ({ s, t, 0.1f });
    w.settle();
    test::check (patch.getRoutes().size() == kMaxRoutes && shown() == kMaxRoutes, "64 are the most");
});

/** What a panel costs while it plays, and that it lets the window rest when nothing moves. */
static test::Suite cost ("Rack at work and at rest", []
{
    struct Counter : juce::CachedComponentImage
    {
        int& n;
        explicit Counter (int& c) : n (c) {}
        void paint (juce::Graphics&) override {}
        bool invalidateAll() override { ++n; return true; }
        bool invalidate (const juce::Rectangle<int>&) override { ++n; return true; }
        void releaseResources() override {}
    };
    Window w;
    auto& f = w.p.engine.feedback;
    auto& levels = const_cast<std::array<std::atomic<float>, kNumFx>&> (w.p.engine.getFxLevels());
    int repaints = 0;
    for (auto* id : { "macroName1", "fxTile0", "legato" })
    {
        auto& panel = *w.find (id).getParentComponent();
        panel.setCachedComponentImage (new Counter (repaints));
        w.frames (5);
        repaints = 0;
        w.frames (120);
        test::check (repaints == 0, juce::String (id) + "'s panel at rest: " + juce::String (repaints) + " repaints in two seconds");
        panel.setCachedComponentImage (nullptr);

        juce::Image image (juce::Image::ARGB, panel.getWidth() * 2, panel.getHeight() * 2, true);
        double total = 0.0;
        for (int i = 0; i < 130; ++i)
        {
            f.newest = 0;
            for (size_t v = 0; v < 8; ++v) { f.voices[v].sounding = true; f.voices[v].level = 0.5f + 0.4f * std::sin (0.1f * (float) i + (float) v); }
            for (int t = target::firstFx; t < target::count; ++t) f.values[(size_t) t] = 0.5f + 0.3f * std::sin (0.07f * (float) i + (float) t);
            for (size_t x = 0; x < (size_t) kNumFx; ++x) levels[x] = 0.5f + 0.4f * std::sin (0.2f * (float) i);
            const double start = test::threadMs();
            dynamic_cast<View&> (panel).tick (1.0 / 60.0);
            juce::Graphics g (image);
            g.addTransform (juce::AffineTransform::scale (2.0f));
            panel.paintEntireComponent (g, false);
            if (i >= 10) total += test::threadMs() - start;
        }
        std::cout << "    " << id << "'s panel, all of it drawn with every value moving: " << juce::String (total / 120.0, 3) << " ms per frame" << std::endl;
        f.newest = -1;
        for (auto& v : f.voices) v.sounding = false;
        for (size_t x = 0; x < (size_t) kNumFx; ++x) levels[x] = 0.0f;
        w.settle();
    }
    auto rests = [&] (const char* id, const juce::String& what)
    {
        w.settle();
        auto& panel = w.find (id);
        panel.setCachedComponentImage (new Counter (repaints));
        w.frames (5);
        repaints = 0;
        w.frames (60);
        test::check (repaints == 0, what + " at rest: " + juce::String (repaints) + " repaints in a second");
        panel.setCachedComponentImage (nullptr);
        w.editor().closePopover();
        w.settle();
    };
    for (int e = 0; e < kNumFx; ++e)
    {
        const auto types = hasTypes ((Fx) e) ? w.p.param (ids::fx ((Fx) e, "type")).getAllValueStrings() : juce::StringArray ("");
        for (int t = 0; t < types.size(); ++t)
        {
            if (hasTypes ((Fx) e)) test::set (w.p, ids::fx ((Fx) e, "type"), (float) t);
            w.editor().showEffect ((Fx) e, w.tile ((Fx) e));
            rests ("fxEditor", fxNames()[e] + " " + types[t]);
        }
    }
    w.editor().showMatrix();
    rests ("matrix", "the table");

    // the panels over the window, below their header: what moves in them must not draw the frame and its shadow again
    auto costOf = [] (juce::Component& panel, int frame = 30)
    {
        juce::Image image (juce::Image::ARGB, panel.getWidth() * 2, panel.getHeight() * 2, true);
        double start = 0.0;
        for (int i = 0; i < 105; ++i)
        {
            if (i == 5) start = test::threadMs();
            juce::Graphics g (image);
            g.addTransform (juce::AffineTransform::scale (2.0f));
            g.reduceClipRegion (panel.getLocalBounds().reduced (frame).withTrimmedTop (frame));
            if (auto* kept = panel.getCachedComponentImage()) kept->paint (g); else panel.paintEntireComponent (g, false);
        }
        return (test::threadMs() - start) / 100.0;
    };
    w.editor().showMatrix();
    w.settle();
    const double table = costOf (w.find ("matrix"));
    std::cout << "    all of the table: " << juce::String (table, 3) << " ms" << std::endl;
    w.editor().closePopover();
    w.settle();
    w.editor().showEffect (Fx::eq, w.tile (Fx::eq));
    w.settle();
    const double eq = costOf (w.find ("fxEditor"));
    std::cout << "    all of the equaliser: " << juce::String (eq, 3) << " ms" << std::endl;
    test::check (table < 12.0 && eq < 12.0, "without the frame: it alone takes several times as long");
    w.editor().closePopover();
    w.settle();

    // the most there is to draw of each type; the first, a chorus of seven waves with their copies, is the measure for the others
    std::optional<std::pair<double, double>> most;
    test::set (w.p, ids::fx (Fx::delay, "sync"), 0.0f);
    for (auto* id : { "fx_chorus_mix", "fx_chorus_depth", "fx_delay_feedback", "fx_reverb_decay" }) w.p.param (id).setValueNotifyingHost (1.0f);
    test::set (w.p, ids::fx (Fx::delay, "time"), 1.0f);
    test::set (w.p, ids::fx (Fx::reverb, "size"), 0.0f);
    for (auto fx : { Fx::chorus, Fx::delay, Fx::reverb })
    {
        const auto names = w.p.param (ids::fx (fx, "type")).getAllValueStrings();
        for (int t = 0; t < names.size(); ++t)
        {
            test::set (w.p, ids::fx (fx, "type"), (float) t);
            w.editor().showEffect (fx, w.tile (fx));
            w.settle();
            const double large = costOf (w.find ("fxPicture"), 0), small = costOf (w.tile (fx), 0);
            std::cout << "    " << fxNames()[(int) fx] << " " << names[t] << ": picture " << juce::String (large, 3) << " ms, tile " << juce::String (small, 3) << " ms" << std::endl;
            if (! most.has_value()) most = std::pair (large, small);
            else
            {
               #if JUCE_MAC
                const double share = 1.0;
               #else
                const double share = 8.0;                       // without a graphics card what is soft costs many times what is drawn in lines
               #endif
                test::check (large < share * most->first && small < share * most->second, names[t] + " costs no more than the chorus");
            }
            w.editor().closePopover();
            w.settle();
        }
    }
});
