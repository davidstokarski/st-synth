#pragma once
#include "ui/Frame.h"
#include "ui/ModBinder.h"
#include "ui/Panels.h"

/** The window: header, one of three views (Home, Chord, Blend), wheels and keys, footer. */
class StSynthEditor : public st::EditorBase, public stsynth::Services
{
public:
    explicit StSynthEditor (StSynthProcessor&);
    ~StSynthEditor() override;
    static constexpr int designWidth = 1280, designHeight = 800;

    StSynthProcessor& getProcessor() override { return proc; }
    stsynth::ModBinder& getMods() override { return *mods; }
    bool isHostResting() const override { return sinceBlock > kResting; }
    void showView (stsynth::ViewKind) override;
    void showSource (int s) override;
    int getShown (const juce::String& what, int fallback) const override;
    void setShown (const juce::String& what, int index) override;
    void openPopover (const juce::String& key, std::unique_ptr<st::Popover>, juce::Rectangle<int> panelArea) override;
    void closePopover() override;
    bool isPopoverOpen (const juce::String& key) const override { return popover != nullptr && popoverKey == key; }
    void showClip() override;
    void showMatrix() override;
    void showContentEditor (int source) override;
    void showEffect (stsynth::Fx, juce::Component& near) override;
    void browse (int source, stsynth::SourceType) override;
    void showContentMenu (int source, stsynth::SourceType, juce::Component& target) override;

    /** One frame by hand (snapshots, tests). */
    void tick (double dt);
    void openMultiView();

    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;
    bool keyStateChanged (bool isKeyDown) override;

private:
    StSynthProcessor& proc;
    const stsynth::SourceTap::Watch looking { proc.engine.feedback.tap };
    std::unique_ptr<stsynth::ModBinder> mods;
    stsynth::ViewTabs tabs;
    stsynth::ScopeAndMeter scope;
    stsynth::Wheels wheels;
    stsynth::PlayStrip strip;
    stsynth::Keyboard keyboard;
    stsynth::Footer footer;
    std::array<std::unique_ptr<stsynth::View>, 3> views;
    stsynth::ViewKind shown = stsynth::ViewKind::home;
    std::unique_ptr<st::Popover> popover;
    std::vector<std::unique_ptr<st::Popover>> leaving;      // closed, but perhaps still in the middle of the click that did it
    juce::String popoverKey, closedByPress;                 // the latter until the button is let go
    std::unique_ptr<st::MultiView> multiView;
    std::unique_ptr<juce::FileChooser> chooser;
    std::uint32_t blockSeen = 0;                            // calls of the host, and the seconds since the last one was seen
    static constexpr double kResting = 0.5;
    double sinceBlock = 0.0;
    double sinceBinding = 1.0, pointedFor = 0.0, sinceFrame = 0.0, handAtWork = 0.0;
    juce::Point<int> pointer;
    int pointedAt = -1;
    struct Changes { bool gathering = false; juce::Rectangle<int> area; } changes;      // see GatheredChanges
    class GatheredChanges;
    std::unique_ptr<st::FrameClock> clock;
    stsynth::RestingPicture<int> ground;

    stsynth::View& view (stsynth::ViewKind);
    void frame (double dt);
    void watchHost (double dt);
    void place (juce::Component&, juce::Rectangle<int> panelArea);
    void layout (juce::Rectangle<int>) override;
    void paintBackground (juce::Graphics&, juce::Rectangle<int>) override;
    void paintOverlay (juce::Graphics&, juce::Rectangle<int>) override;
    void dragOperationEnded (const juce::DragAndDropTarget::SourceDetails&) override;
};
