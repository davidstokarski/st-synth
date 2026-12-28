#pragma once
#include "Services.h"

/*  The small controls of a dense page, all drawn like the design. Those bound to a parameter bring the family's gestures: double-click
    types, Cmd-click resets, right-click opens the menu, wheel nudges, every gesture one undo step. */

namespace stsynth
{

/** Keeps a picture of a component that mostly stands still; all it shows has to go through its repaint(). macOS merges what moves in
    a frame into one area, often most of the window: without this every control inside would be drawn anew each time. */
void keepPicture (juce::Component&);
/** The same for the frame, the title and paintContent() of a popover; its controls are drawn as they are. When paintContent() shows
    something else, call repaint() for all of it. */
void keepFrame (st::Popover&);
/** What happens while it lives is one undo step of that name: values and the rest of the patch together. A field that is being typed in
    is closed before. (Where a step lasts as long as a drag, Patch::beginStep() starts it and the next step ends it.) */
class UndoStep
{
public:
    UndoStep (StSynthProcessor&, const juce::String& name);
    ~UndoStep();
    /** Sets a parameter (0..1) with a gesture of its own; one that is there already is left alone. */
    void set (juce::RangedAudioParameter&, float normalised);
private:
    StSynthProcessor& proc;
    JUCE_DECLARE_NON_COPYABLE (UndoStep)
};
/** The press of a button: a parameter to a plain value, as an undo step named after both. */
void setAsStep (StSynthProcessor&, const juce::String& id, float plain);

/** One turn of a mouse wheel or one stroke on a trackpad. It arrives as many events, which together are one undo step; the turn is
    over when they pause for a moment or something else has been done. */
class WheelTurn
{
public:
    explicit WheelTurn (juce::UndoManager& u) : undo (u) {}
    /** What the event moves by, up being positive. The system's scroll direction is taken out, as in the shell's knobs. */
    static float amount (const juce::MouseWheelDetails&);
    /** Whole steps for things that are counted: one for each notch of a wheel, one for some twenty points of a trackpad. */
    int steps (const juce::MouseWheelDetails&);
    /** Moves a parameter by this much of its range (0..1). What is too small for one of its steps adds up. */
    void move (juce::RangedAudioParameter&, float by);
    void set (juce::RangedAudioParameter&, float normalised);
    /** For what is not a single parameter: begin() before an event's change, name() after it. */
    void begin();
    void name (const juce::String& step);
private:
    juce::UndoManager& undo;
    juce::RangedAudioParameter* moved = nullptr;
    float place = 0.0f, written = 0.0f, rest = 0.0f;        // of `moved`, 0..1; of steps()
    double last = 0.0, lastStep = 0.0;                      // ms
    juce::String step;                                      // the name of the transaction this turn has made
    static inline const WheelTurn* current = nullptr;       // message thread
};

/** How far a drag has gone, in pixels. With Shift it goes on slowly from where it is, instead of jumping to where it would be. */
class DragPath
{
public:
    void start (const juce::MouseEvent& e) { last = e.position; sum = {}; }
    juce::Point<float> to (const juce::MouseEvent& e, float fine = 0.2f)
    {
        sum += (e.position - last) * (e.mods.isShiftDown() ? fine : 1.0f);
        last = e.position;
        return sum;
    }
private:
    juce::Point<float> last, sum;
};

/** A parameter for screen readers: its value as text and as a number that can be set. */
std::unique_ptr<juce::AccessibilityHandler> accessibleValue (juce::Component&, juce::RangedAudioParameter&, juce::UndoManager*);

/** Knob with its caption below: 30 px face, value in place of the caption while hovered, modulation arc around it, and a dot in the
    modulator's colour behind the caption. ModBinder finds it by itself. Set it up (setFace, setShowsValue ...), then centreAt().
    The shell's knob does the gestures; the picture is the design's, which is finer than the shell's at this size. */
class Dial : public st::Knob
{
public:
    Dial (Services&, const juce::String& paramId, const juce::String& caption, juce::Colour);
    /** Diameter of the face (30 in the design's rows, 26 for envelopes and LFOs, 28 for warps, 34 for macros). */
    void setFace (float diameter);
    /** Places it with the middle of its face at x, y of the parent. The caption's baseline lies `captionBelow` under that
        (0 = the design's usual distance: half the face + 13). `width`: room for the caption. */
    void centreAt (float x, float y, int width = 46, float captionBelow = 0.0f);
    /** A second, quiet line below the caption that always shows the value (envelopes, LFOs). */
    void setShowsValue (bool);
    /** The value in the middle of the face (macros). */
    void setCentreValue (bool);
    void setCaption (const juce::String&);
    const juce::String& getCaption() const noexcept { return caption; }
    void setCaptionColour (juce::Colour c) { captionColour = c; repaint(); }
    void setColour (juce::Colour c) { colour = c; repaint(); }
    /** Shows this modulation instead of the one its own parameter has in the patch. Empty: back to that. */
    void showModulation (std::function<st::ModulationDisplay()>);
    void paint (juce::Graphics&) override;
    bool hitTest (int x, int y) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    /** A parameter with few entries takes one for each notch. */
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void itemDragEnter (const SourceDetails&) override;
    void itemDragExit (const SourceDetails&) override;
    void itemDropped (const SourceDetails&) override;
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override { return accessibleValue (*this, param, undo); }
    /** Text for the value; empty = the parameter's own, shortened. */
    std::function<juce::String()> valueText;
    juce::String getShownValue() const;
private:
    Services& services;
    juce::String caption;
    juce::Colour colour, captionColour;
    float face = 30.0f, captionBase = 0.0f;
    bool showsValue = false, centreValue = false, bipolar = false;
    bool onArc = false, dragsArc = false, takes = false;        // the pointer is on the modulation arc, moves it, brings a source
    int modTarget;
    WheelTurn turn;
    std::function<st::ModulationDisplay()> modulation;
    /** All that shows but the modulation's arc, which may move in every frame. */
    struct Look
    {
        float value;
        bool active, down, depth, enabled, modulated, takes;
        int dragSource;
        juce::Colour colour, captionColour, modColour;
        juce::String text, below;
        bool operator== (const Look&) const;
    };
    RestingPicture<Look> still;
    st::ModulationDisplay getModulation() const;
    bool isOnArc (juce::Point<float>) const;
    void paintStill (juce::Graphics&, const Look&) const;
};

/** Base of our own controls on a parameter. A drag ends with the control: the window may be closed in the middle of it, and a host
    would go on writing automation. */
class Control : public st::ParameterControl
{
public:
    Control (juce::RangedAudioParameter& p, juce::UndoManager& u) : ParameterControl (p, &u), turn (u) { keepPicture (*this); setTitle (p.getName (64)); }
    ~Control() override { endEdit(); }
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override { return accessibleValue (*this, param, undo); }
protected:
    WheelTurn turn;
};

/** Choice from a menu in a dark slot, with an optional glyph. */
class Drop : public Control
{
public:
    Drop (Services&, const juce::String& paramId, float em = 10.5f);
    /** Leaves out or groups entries: gets the menu and an "add (index)" function. Default: all in order. */
    std::function<void (juce::PopupMenu&, const std::function<void (juce::PopupMenu&, int)>& add)> buildMenu;
    std::function<void (juce::Graphics&, juce::Point<float> centre)> drawGlyph;     // room of 20 px at the left
    /** Shown text instead of the choice's name. */
    std::function<juce::String()> textFor;
    void setColour (juce::Colour c) { colour = c; repaint(); }
    /** Text and arrow without a slot. */
    void setBare (bool b) { bare = b; repaint(); }
    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    int getIndex() const;
private:
    float em;
    juce::Colour colour;
    bool bare = false;
    void choose (int index);
};

/** "Octave   +1": drag up and down, double-click types. */
class NumberSlot : public Control
{
public:
    NumberSlot (Services&, const juce::String& paramId, const juce::String& caption);
    enum class Look { slot, bare, stepper };     // bare: "Oct 0" without a slot; stepper: the number with small arrows (unison)
    void setLook (Look l) { look = l; repaint(); }
    std::function<juce::String (float plain)> textFor;
    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
private:
    juce::String caption;
    Look look = Look::slot;
    float dragFrom = 0.0f, dragged = 0.0f;
    float stepped (int steps) const;            // 0..1
};

/** Round switch, or a small sliding one. */
class Switch : public Control
{
public:
    enum class Look { power, slide };
    Switch (Services&, const juce::String& paramId, juce::Colour, Look = Look::power);
    bool isOn() const noexcept { return normValue >= 0.5f; }
    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDown (const juce::MouseEvent&) override;
private:
    juce::Colour colour;
    Look look;
};

/** One entry of a choice parameter as a button, or a switch parameter as a button with a text. */
class ParamChip : public Control
{
public:
    /** `index` < 0: a bool parameter. */
    ParamChip (Services&, const juce::String& paramId, int index, const juce::String& text, juce::Colour);
    bool isOn() const noexcept;
    void setEm (float e) { em = e; repaint(); }
    void setGlyph (style::Glyph g) { glyph = g; repaint(); }
    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDown (const juce::MouseEvent&) override;
private:
    int index;
    juce::String text;
    juce::Colour colour;
    std::optional<style::Glyph> glyph;
    float em = 10.5f;
};

/** Button that belongs to no parameter; lit while `isLit` says so. */
class Chip : public juce::Component, public juce::SettableTooltipClient
{
public:
    Chip (const juce::String& text, std::function<void()> onPress, juce::Colour litColour = {});
    std::function<bool()> isLit;                // asked while painting; call refresh() per frame to follow it
    void setText (const juce::String& t) { if (t != text) { text = t; setTitle (t); repaint(); } }
    void setEm (float e) { em = e; repaint(); }
    void setGlyph (style::Glyph g) { glyph = g; repaint(); }
    void setIcon (st::icons::Icon i) { icon = i; repaint(); }
    void setBare (bool b) { bare = b; repaint(); }      // no slot: text or glyph alone
    void setArrow (bool b) { arrow = b; repaint(); }    // opens a menu
    void refresh();
    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseUp (const juce::MouseEvent&) override;
private:
    juce::String text;
    std::function<void()> press;
    juce::Colour colour;
    std::optional<style::Glyph> glyph;
    std::optional<st::icons::Icon> icon;
    float em = 10.5f;
    bool bare = false, arrow = false, wasLit = false;
};

/** < name >: what a source plays. A press on the name opens the menu, files can be dropped on it. */
class ContentStepper : public juce::Component, public juce::SettableTooltipClient, public juce::FileDragAndDropTarget, private juce::ChangeListener
{
public:
    ContentStepper (Services&, int source);
    ~ContentStepper() override;
    void tick();                                // per frame: the source may play another kind of sound
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseUp (const juce::MouseEvent&) override;
    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int, int) override;
private:
    Services& services;
    int source;
    int shownType = -1;
    SourceType type() const;
    void changeListenerCallback (juce::ChangeBroadcaster*) override { repaint(); }
};

/** Ring to drag a modulation source from, onto any knob. A click calls onClick. */
class Socket : public juce::Component, public juce::SettableTooltipClient
{
public:
    Socket (Services&, int modSource);
    std::function<void()> onClick;
    void refresh();                             // per frame: lights up when the source has routes
    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
private:
    Services& services;
    int modSource;
    bool used = false;
};

} // namespace stsynth
