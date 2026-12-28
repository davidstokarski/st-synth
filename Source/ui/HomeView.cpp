#include "Panels.h"
#include "Silk.h"

namespace stsynth
{

/** Everything a patch needs on one page: sources, filters, modulators, macros, effects, voice. */
class HomeView : public View
{
public:
    explicit HomeView (Services& s) : silk (s.getProcessor(), Silk::Page::home, *this)
    {
        setOpaque (true);
        add (makeSubPanel (s), { 12, 6, 120, 120 });
        add (makeSmallSourcePanel (s, 3), { 12, 132, 120, 160 });
        for (int i = 0; i < 3; ++i) add (makeSourcePanel (s, i), { 138 + 378 * i, 6, 374, 286 });
        for (int i = 0; i < 2; ++i) add (makeFilterPanel (s, i), { 12 + 252 * i, 298, 246, 206 });
        add (makeEnvelopePanel (s), { 516, 298, 330, 206 });
        add (makeLfoPanel (s), { 852, 298, 416, 206 });
        add (makeMacroPanel (s), { 12, 510, 498, 104 });
        add (makeEffectsPanel (s), { 516, 510, 498, 104 });
        add (makeVoicePanel (s), { 1020, 510, 248, 104 });
    }
    void tick (double dt) override
    {
        for (auto& p : panels) p->tick (dt);
        if (silk.tick (dt)) repaint (silk.getArea());
    }
    void paintStill (juce::Graphics& g) override
    {
        {
            const juce::Graphics::ScopedSaveState state (g);
            g.addTransform (juce::AffineTransform::translation (0.0f, -44.0f));
            style::window (g, { 0.0f, 0.0f, 1280.0f, 800.0f });
        }
        silk.paintSheet (g);
    }
    void paintLive (juce::Graphics& g) override { silk.paint (g); }
    juce::Rectangle<int> getCovered() const override { return silk.getArea(); }
private:
    Silk silk;
    std::vector<std::unique_ptr<View>> panels;
    void add (std::unique_ptr<View> v, juce::Rectangle<int> r) { addAndMakeVisible (*v); v->setBounds (r); panels.push_back (std::move (v)); }
};

std::unique_ptr<View> makeHomeView (Services& s) { return std::make_unique<HomeView> (s); }

} // namespace stsynth
