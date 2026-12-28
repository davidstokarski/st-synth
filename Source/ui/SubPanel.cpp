#include "Panels.h"

namespace stsynth
{
using namespace style;

namespace
{

/** "−1 oct" at the right of the title: drag it. */
class OctaveText : public NumberSlot
{
public:
    explicit OctaveText (Services& s) : NumberSlot (s, ids::sub ("oct"), {}) { setTooltip ("Drag up or down: how far the sub lies below the note"); }
    void paint (juce::Graphics& g) override
    {
        text (g, minus (param.getCurrentValueAsText()), (float) getWidth(), (float) getHeight() * 0.5f + 4.0f, 10.0f, isMouseOver (true) || gestureActive ? white() : quiet(), Anchor::right);
    }
};

/** "To Direct": a press opens the routes. */
class RouteName : public Drop
{
public:
    explicit RouteName (Services& s) : Drop (s, ids::sub ("route")) { setTooltip ("Where the sub goes"); }
    void paint (juce::Graphics& g) override
    {
        const bool over = isMouseOver();
        const float right = captioned (g, "To", param.getCurrentValueAsText(), 0.0f, (float) getHeight() * 0.5f + 3.8f, 10.5f, over ? ivory() : white());
        if (over) menuArrow (g, { right + 9.0f, (float) getHeight() * 0.5f }, white());
    }
};

class SubPanel : public View
{
public:
    explicit SubPanel (Services& s) : on (s, ids::sub ("on"), ivory()), octave (s), level (s, ids::sub ("level"), "Level", ivory()), route (s)
    {
        auto add = [this] (juce::Component& c, const char* suffix) { addAndMakeVisible (c); c.setComponentID (ids::sub (suffix)); };
        add (on, "on");          on.setBounds (6, 5, 18, 18);
        add (octave, "oct");     octave.setBounds (66, 5, 46, 18);
        static constexpr std::pair<Glyph, const char*> kinds[] = { { Glyph::sine, "Sine" }, { Glyph::triangle, "Triangle" }, { Glyph::saw, "Saw" }, { Glyph::square, "Square" } };
        for (int i = 0; i < 4; ++i)
        {
            auto& c = *shapes.emplace_back (std::make_unique<ParamChip> (s, ids::sub ("shape"), i, kinds[i].second, ivory()));
            addAndMakeVisible (c);
            c.setComponentID (ids::sub ("shape") + juce::String (i));
            c.setGlyph (kinds[i].first);
            c.setTooltip (kinds[i].second);
            c.setBounds (8 + 28 * (i % 2), 36 + 28 * (i / 2), 25, 24);
        }
        add (level, "level");    level.centreAt (90.0f, 56.0f, 48);
        add (route, "route");    route.setBounds (10, 95, 100, 18);
    }
    void tick (double) override {}
    void paintStill (juce::Graphics& g) override { text (g, "Sub", 28.0f, 18.0f, 11.5f, white()); }
private:
    Switch on;
    OctaveText octave;
    std::vector<std::unique_ptr<ParamChip>> shapes;
    Dial level;
    RouteName route;
};

}

std::unique_ptr<View> makeSubPanel (Services& s) { return std::make_unique<SubPanel> (s); }

} // namespace stsynth
