#include "Panels.h"

namespace stsynth
{

/** Everything a patch needs on one page: sources, filters, modulators, macros, effects, voice. */
class HomeView : public View
{
public:
    explicit HomeView (Services& s)
    {
        setOpaque (true);
        add (makeSubPanel (s), { 12, 6, 120, 120 }, true);
        add (makeSmallSourcePanel (s, 3), { 12, 132, 120, 160 }, true);
        for (int i = 0; i < 3; ++i) add (makeSourcePanel (s, i), { 138 + 378 * i, 6, 374, 286 }, true);
        for (int i = 0; i < 2; ++i) add (makeFilterPanel (s, i), { 12 + 252 * i, 298, 246, 206 }, true);
        add (makeEnvelopePanel (s), { 516, 298, 330, 206 }, true);
        add (makeLfoPanel (s), { 852, 298, 416, 206 }, true);
        add (makeMacroPanel (s), { 12, 510, 498, 104 }, false);
        add (makeEffectsPanel (s), { 516, 510, 498, 104 }, false);
        add (makeVoicePanel (s), { 1020, 510, 248, 104 }, false);
    }
    void tick (double dt) override { for (auto& p : panels) p.view->tick (dt); }
    void paintStill (juce::Graphics& g) override
    {
        {
            const juce::Graphics::ScopedSaveState state (g);
            g.addTransform (juce::AffineTransform::translation (0.0f, -44.0f));
            style::window (g, { 0.0f, 0.0f, 1280.0f, 800.0f });
        }
        for (auto& p : panels)
        {
            const auto r = p.view->getBounds().toFloat();
            style::panel (g, r);
            if (p.strip) style::titleStrip (g, r);
        }
    }
private:
    struct Panel { std::unique_ptr<View> view; bool strip; };
    std::vector<Panel> panels;
    void add (std::unique_ptr<View> v, juce::Rectangle<int> r, bool strip) { addAndMakeVisible (*v); v->setBounds (r); panels.push_back ({ std::move (v), strip }); }
};

std::unique_ptr<View> makeHomeView (Services& s) { return std::make_unique<HomeView> (s); }

} // namespace stsynth
