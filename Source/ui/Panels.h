#pragma once
#include "Controls.h"

/*  The parts of the window, each made in a file of its own. A panel's component covers exactly its rectangle (0, 0 = its top-left
    corner); the page behind it (HomeView, Silk) has drawn the sheet they all stand on and the lines between them. Panels draw what stands still in paintStill()
    and move only in tick(). */

namespace stsynth
{

// Home
std::unique_ptr<View> makeSubPanel (Services&);                         // SubPanel.cpp        120 x 120
std::unique_ptr<View> makeSmallSourcePanel (Services&, int source);     // SourcePanel.cpp     120 x 160 (source D)
std::unique_ptr<View> makeSourcePanel (Services&, int source);          // SourcePanel.cpp     374 x 286
std::unique_ptr<View> makeFilterPanel (Services&, int filter);          // FilterPanel.cpp     246 x 206
std::unique_ptr<View> makeEnvelopePanel (Services&);                    // EnvelopePanel.cpp   330 x 206
std::unique_ptr<View> makeLfoPanel (Services&);                         // LfoPanel.cpp        416 x 206
std::unique_ptr<View> makeMacroPanel (Services&);                       // MacroPanel.cpp      498 x 104
std::unique_ptr<View> makeEffectsPanel (Services&);                     // EffectsPanel.cpp    498 x 104
std::unique_ptr<View> makeVoicePanel (Services&);                       // VoicePanel.cpp      248 x 104

// whole pages, 1280 x 616 (window y 44..660)
std::unique_ptr<View> makeHomeView (Services&);                         // HomeView.cpp
std::unique_ptr<View> makeChordView (Services&);                        // ChordView.cpp
std::unique_ptr<View> makeBlendView (Services&);                        // BlendView.cpp

// panels that open over the window; `size` receives the size of the panel without its margin
std::unique_ptr<st::Popover> makeMatrix (Services&, juce::Point<int>& size);                            // Matrix.cpp
std::unique_ptr<st::Popover> makeContentEditor (Services&, int source, juce::Point<int>& size);         // ContentEditor.cpp
std::unique_ptr<st::Popover> makeClipEditor (Services&, juce::Point<int>& size);                        // ClipEditor.cpp
std::unique_ptr<st::Popover> makeEffectEditor (Services&, Fx, juce::Point<int>& size);                  // EffectsPanel.cpp

/** What a warp of a source may be (Home and the cards of Blend offer the same). "FM from" its own letter: it modulates itself, up to noise. */
bool isWarpOffered (int warp, SourceType, int source);
/** Adds them to a menu, in groups, each through `add (menu, warp)`. */
void addWarps (juce::PopupMenu&, SourceType, int source, const std::function<void (juce::PopupMenu&, int)>& add);

/** Popovers that move while they are open take part in the window's frames through this. */
struct Ticking { virtual ~Ticking() = default; virtual void tick (double dt) = 0; };

/** The picture of what a source plays, with its position and where the sounding notes read: relief of the table, partials, grains or
    waveform, by the source's type. Dragging up and down moves the position (Cmd-click resets, double-click types). */
class SourceDisplay : public juce::Component, private juce::ChangeListener, private juce::AsyncUpdater
{
public:
    enum class Kind { large, card, strip };                             // Home A..C, Blend cards, the small panel of D
    SourceDisplay (Services&, int source, Kind);
    ~SourceDisplay() override;
    void tick (double dt);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    struct Impl;
private:
    std::unique_ptr<Impl> impl;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void handleAsyncUpdate() override;
};

} // namespace stsynth
