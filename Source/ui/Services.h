#pragma once
#include "../PluginProcessor.h"
#include "Style.h"

/*  What the parts of the window ask of it, so that they need not know the editor. */

namespace stsynth
{

class ModBinder;
enum class ViewKind { home, chord, blend };

class Services
{
public:
    virtual ~Services() = default;
    virtual StSynthProcessor& getProcessor() = 0;
    virtual ModBinder& getMods() = 0;
    /** The host has not called for half a second: nothing sounds, whatever the last block has left behind. */
    virtual bool isHostResting() const = 0;

    virtual void showView (ViewKind) = 0;
    /** Goes to Home and points out source `s` for a moment. */
    virtual void showSource (int s) = 0;
    /** The LFO or envelope shown on Home (kept in the session). */
    virtual int getShown (const juce::String& what, int fallback = 0) const = 0;      // "env", "lfo"
    virtual void setShown (const juce::String& what, int index) = 0;

    /** Opens a panel over the window, `panelArea` in window units (1280 x 800; moved inside if it sticks out). One is open at a time;
        the same `key` again closes it. It closes with Esc, its cross, or a click outside. */
    virtual void openPopover (const juce::String& key, std::unique_ptr<st::Popover>, juce::Rectangle<int> panelArea) = 0;
    virtual void closePopover() = 0;
    virtual bool isPopoverOpen (const juce::String& key) const = 0;
    // the panels that open over the window (each closes again if it is already open)
    virtual void showClip() = 0;
    virtual void showMatrix() = 0;
    virtual void showContentEditor (int source) = 0;
    virtual void showEffect (Fx, juce::Component& near) = 0;

    /** Lets the user pick a file for the source; what is chosen goes to Library::choose. */
    virtual void browse (int source, SourceType) = 0;
    /** Menu of the factory sounds (and the folder of a file, "Load file...") for a source, below `target`. */
    virtual void showContentMenu (int source, SourceType, juce::Component& target) = 0;
};

/** Tests compare the kept pictures with the same drawn anew. */
bool arePicturesKept();
void setPicturesKept (bool);

/** Keeps a picture of what rarely changes. `State` holds everything it depends on (operator==). The picture is made when it has been
    drawn a few times without a change: made anew for every second frame it would cost more than it saves. */
template <typename State>
class RestingPicture
{
public:
    template <typename Paint>
    void draw (juce::Graphics& g, const juce::Component& c, juce::Rectangle<int> area, const State& state, Paint&& paint)
    {
        if (! known.has_value() || ! (*known == state)) { known = state; ++version; drawn = 0; }
        if (drawn < 3 || ! arePicturesKept()) { ++drawn; paint (g); return; }
        // its pixels lie on the window's: nothing to be smoothed, which takes several times as long
        const juce::Graphics::ScopedSaveState saved (g);
        g.setImageResamplingQuality (juce::Graphics::lowResamplingQuality);
        still.draw (g, c, area, version, paint);
    }
    void clear() { still.clear(); }
private:
    std::optional<State> known;
    st::StillPicture<int> still;
    int version = 0, drawn = 0;
};

/** One of the three views, or a part of the window that lives in all of them. Draws in window units. */
class View : public juce::Component
{
public:
    /** Everything that moves: called once per frame while the view is showing. Repaint only what changed. */
    virtual void tick (double dt) = 0;
    /** What stands still behind the children (panels, titles, captions). Kept as a picture; call stillChanged() when it has to be drawn anew. */
    virtual void paintStill (juce::Graphics&) {}
    /** What is drawn over the still part on every paint, below the children. */
    virtual void paintLive (juce::Graphics&) {}
    /** Where paintLive() leaves nothing of the still part to be seen, which is then not drawn there. */
    virtual juce::Rectangle<int> getCovered() const { return {}; }
    void stillChanged() { ++version; repaint(); }
    void paint (juce::Graphics&) final;
private:
    RestingPicture<int> still;
    int version = 0;
};

} // namespace stsynth
