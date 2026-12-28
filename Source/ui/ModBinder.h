#pragma once
#include "Controls.h"

namespace stsynth
{

/** Connects every st::Knob in the window whose parameter is a modulation target with the patch: the arc and live dot, dropping a source
    on it, dragging the depth, and the menu. Knobs are found by themselves (also those made later) or bound by hand. */
class ModBinder : private juce::ChangeListener
{
public:
    ModBinder (StSynthProcessor&, juce::Component& root);
    ~ModBinder() override;

    /** Looks for new knobs below `root`. The window calls it a few times a second. */
    void refresh();
    st::ModulationDisplay getDisplay (int target, float baseNormalised) const;
    /** Adds a route with a depth that shows (+40 %, or 25 % for pitch) as one undo step; an existing one stays. */
    void connect (int modSource, int target);
    /** The "Modulation" part of a target's menu: depth, bipolar, on, remove, add. */
    void addMenuItems (juce::PopupMenu&, int target);
    /** While a source is dragged every knob that takes it is lit. -1: over. */
    void setDragSource (int modSource);
    int getDragSource() const noexcept { return dragSource; }
    bool isUsed (int modSource) const noexcept { return used[(size_t) modSource]; }
    int getNumRoutes() const noexcept { return (int) routes.size(); }
private:
    StSynthProcessor& proc;
    juce::Component& root;
    struct Bound { juce::Component::SafePointer<st::Knob> knob; int target; };
    std::vector<Bound> bound;
    std::vector<ModRoute> routes;
    std::array<bool, (size_t) kNumModSources> used {};
    int dragSource = -1;
    void bind (st::Knob&, int target);
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    JUCE_DECLARE_WEAK_REFERENCEABLE (ModBinder)
};

} // namespace stsynth
