#include "ModBinder.h"
#include "Panels.h"

namespace stsynth
{
using namespace style;

namespace
{

/** "Matrix, 14 routes": words that open the table. */
class MatrixLink : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit MatrixLink (Services& s) : services (s)
    {
        keepPicture (*this);
        setComponentID ("matrixLink");
        setTitle ("Modulation matrix");
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        setTooltip ("Every modulation in one table");
    }
    /** Its right end and its baseline stay where they are. */
    void tick()
    {
        const int n = services.getMods().getNumRoutes();
        const bool nowOpen = services.isPopoverOpen ("matrix");
        if (n == routes && nowOpen == open) return;
        routes = n;
        open = nowOpen;
        words = n == 0 ? "Matrix" : "Matrix, " + juce::String (n) + (n == 1 ? " route" : " routes");
        const int w = (int) std::ceil (style::width (words, 10.5f)) + 8;
        setBounds (486 - w, 8, w, 16);
        repaint();
    }
    void paint (juce::Graphics& g) override { text (g, words, (float) getWidth(), 11.0f, 10.5f, open || isMouseOver() ? white() : quiet(), Anchor::right); }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDown (const juce::MouseEvent&) override { closes = services.isPopoverOpen ("matrix"); }     // the press itself closes an open one
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (! getLocalBounds().contains (e.getPosition())) return;
        if (closes) services.closePopover();
        else services.showMatrix();
    }
private:
    Services& services;
    juce::String words;
    int routes = -1;
    bool open = false, closes = false;
};

/** A macro's name below its dial: a double click writes another one in its place. */
class MacroName : public juce::Component, public juce::SettableTooltipClient
{
public:
    MacroName (Services& s, int m) : services (s), macro (m) { keepPicture (*this); setComponentID ("macroName" + juce::String (m + 1)); setTitle ("Name of macro " + juce::String (m + 1)); }
    /** `centre`: where the middle of the text lies in here. A longer name than `room` is written smaller, then cut. */
    void set (const juce::String& n, bool isUsed, float centre, float maxWidth)
    {
        name = n;
        used = isUsed;
        middle = centre;
        room = maxWidth;
        size = 10.0f * juce::jlimit (smallest, 1.0f, room / juce::jmax (1.0f, style::width (name, 10.0f)));
        const bool cut = style::width (name, size) > room + 0.5f;
        setTooltip ((cut ? name + ". " : juce::String()) + "Double-click to rename");
        repaint();
    }
    void paint (juce::Graphics& g) override
    {
        if (field.isOpen()) return;
        text (g, name, middle, 10.0f, size, isMouseOver() ? white() : used ? ink() : dim(), Anchor::centre, Weight::semibold, room + 0.5f);
    }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDown (const juce::MouseEvent& e) override { if (e.mods.isPopupMenu()) showMenu(); }
    void mouseDoubleClick (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) rename(); }
    void rename()
    {
        auto& patch = services.getProcessor().patch;
        field.open (*this, getLocalBounds(), patch.getMacroName (macro), [this, &patch] (const juce::String& typed)
        {
            const auto wanted = typed.trim();
            if (wanted == patch.getMacroName (macro)) return;
            patch.beginStep ("Macro name");
            patch.setMacroName (macro, wanted == modSourceName (srcMacro + macro) ? juce::String() : wanted);
        });
        repaint();
    }
    /** The entries of its menu: 1 rename, 2 the original name, 3 remove its routes. */
    void handleCommandMessage (int command) override
    {
        auto& patch = services.getProcessor().patch;
        if (command == 1) { rename(); return; }
        patch.beginStep (command == 2 ? juce::String ("Macro name") : "Remove the routes of " + patch.getMacroName (macro));
        if (command == 2) patch.setMacroName (macro, {});
        else patch.removeRoutesFrom (srcMacro + macro);
    }
private:
    Services& services;
    const int macro;
    juce::String name;
    bool used = false;
    static constexpr float smallest = 0.76f;
    float middle = 0.0f, room = 0.0f, size = 10.0f;
    st::ValueEntry field;

    void showMenu()
    {
        auto& patch = services.getProcessor().patch;
        juce::Component::SafePointer<MacroName> safe (this);
        juce::PopupMenu m;
        m.addSectionHeader (patch.getMacroName (macro));
        auto command = [safe] (int c) { return [safe, c] { if (safe != nullptr) safe->handleCommandMessage (c); }; };
        m.addItem ("Rename...", command (1));
        m.addItem ("Original name", patch.getMacroName (macro) != modSourceName (srcMacro + macro), false, command (2));
        m.addSeparator();
        m.addItem ("Remove its routes", used, false, command (3));
        st::showMenu (m, this, {}, true);
    }
};

class MacroPanel : public View, private juce::ChangeListener
{
public:
    explicit MacroPanel (Services& s) : services (s), link (s)
    {
        addAndMakeVisible (link);
        for (int i = 0; i < kNumMacros; ++i)
        {
            auto& u = units.emplace_back (s, i);
            u.dial->setFace (34.0f);
            u.dial->centreAt (middleOf (i), 53.0f, 58, 22.0f);
            u.name->setBounds ((int) middleOf (i) - 30, 78, 60, 14);
            addAndMakeVisible (*u.dial);
            addAndMakeVisible (*u.name);
            addChildComponent (*u.socket);
        }
        services.getProcessor().patch.addChangeListener (this);
    }
    ~MacroPanel() override { services.getProcessor().patch.removeChangeListener (this); }
    void tick (double) override
    {
        link.tick();
        const auto& mods = services.getMods();
        const int over = isMouseOver (true) ? getMouseXYRelative().x : -1000;
        for (int i = 0; i < kNumMacros; ++i)
        {
            auto& u = units[(size_t) i];
            const int source = srcMacro + i;
            if (const bool used = mods.isUsed (source); used != u.used || ! named) { u.used = used; dress (i); }
            // the ring of a macro that moves nothing yet comes with the pointer
            const bool near = std::abs ((float) over - middleOf (i)) < 30.5f;
            u.socket->setVisible (u.used || near || mods.getDragSource() == source);
            u.socket->refresh();
            if (const bool shown = u.used || u.dial->isShowingValue(); shown != u.numbered) { u.numbered = shown; u.dial->setCentreValue (shown); u.dial->repaint(); }
        }
        named = true;
    }
    void paintStill (juce::Graphics& g) override { text (g, "Macros", 12.0f, 19.0f, 11.5f, white()); }
private:
    struct Unit
    {
        std::unique_ptr<Dial> dial;
        std::unique_ptr<MacroName> name;
        std::unique_ptr<Socket> socket;
        bool used = false, numbered = false;
        Unit (Services& s, int i)
            : dial (std::make_unique<Dial> (s, ids::macro (i), juce::String(), macro (i))), name (std::make_unique<MacroName> (s, i)), socket (std::make_unique<Socket> (s, srcMacro + i))
        {
            dial->setComponentID (ids::macro (i));
            socket->setComponentID ("macroSocket" + juce::String (i + 1));
        }
    };
    Services& services;
    MatrixLink link;
    std::vector<Unit> units;
    bool named = false;                         // false: the names have to be read again

    static float middleOf (int i) { return 36.0f + 61.0f * (float) i; }
    void changeListenerCallback (juce::ChangeBroadcaster*) override { named = false; }
    void dress (int i)
    {
        auto& u = units[(size_t) i];
        const auto name = services.getProcessor().patch.getMacroName (i);
        u.dial->setColour (u.used ? macro (i) : dim().withAlpha (0.82f));
        u.dial->setTooltip (name);
        const float centre = u.used ? 25.0f : 30.0f, room = u.used ? 40.0f : 58.0f;
        u.name->set (name, u.used, centre, room);
        // the ring follows the name; without routes it stands beside the middle of the next gap
        const float x = middleOf (i) - 30.0f + centre + juce::jmin (room, style::width (name, 10.0f)) * 0.5f + 10.0f;
        u.socket->setBounds (juce::roundToInt (juce::jmin (x, middleOf (i) + 28.0f) - 8.5f), 76, 17, 17);
        u.socket->setTooltip ("Drag onto a knob to let " + name + " move it");
    }
};

}

std::unique_ptr<View> makeMacroPanel (Services& s) { return std::make_unique<MacroPanel> (s); }

} // namespace stsynth
