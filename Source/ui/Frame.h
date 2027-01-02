#pragma once
#include "Controls.h"

/*  What surrounds the views: tabs, scope and meter in the header; wheels, clip / arp / scale and keys below; the footer. */

namespace stsynth
{

/** Home, Chord, Blend: lies over the header between the brand and the undo buttons. */
class ViewTabs : public juce::Component, public juce::TooltipClient
{
public:
    explicit ViewTabs (Services&);
    void setShown (ViewKind v) { shown = v; repaint(); }
    juce::String getTooltip() override;
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDown (const juce::MouseEvent&) override;
    static constexpr int tabWidth = 82, step = 88;
private:
    Services& services;
    ViewKind shown = ViewKind::home;
};

/** The output as a wave (it holds still: each picture starts at a rise through zero) and its level, left over right. */
class ScopeAndMeter : public juce::Component
{
public:
    explicit ScopeAndMeter (Services&);
    void tick (double dt);
    void paint (juce::Graphics&) override;
private:
    Services& services;
    std::vector<juce::Point<float>> wave;
    std::array<float, 2> level {};
    float hold = 0.0f;                          // the loudest of both
    double held = 0.0;
    bool silent = true;
};

/** Pitch bend (springs back) and modulation wheel. */
class Wheels : public juce::Component, public juce::TooltipClient
{
public:
    explicit Wheels (Services&);
    ~Wheels() override;
    juce::String getTooltip() override { return getMouseXYRelative().x < 22 ? "Pitch bend: springs back when you let go" : "Modulation wheel: moves what the sound connects to it, and stays where you leave it"; }
    void tick();
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
private:
    Services& services;
    float bend = 0.5f, wheel = 0.0f, from = 0.0f;
    int dragging = -1;
};

/** Clip, Arp, Scale: a switch, a name, and what is set; the right half opens the settings. */
class PlayStrip : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit PlayStrip (Services&);
    void tick();
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseUp (const juce::MouseEvent&) override;
    /** What is set, in full: there is little room for it in the strip. */
    juce::String getTooltip() override;
    /** What stands in a row: the value, in short where there is no room for all of it. */
    juce::String getShown (int row) const;
    static float roomIn (int row);
private:
    Services& services;
    Switch clip, arp, scale;
    std::array<juce::String, 3> shown;
    std::array<bool, 3> on {};
    juce::String valueOf (int row) const;
    /** The row whose right half is at this place, or -1. */
    static int rowAt (juce::Point<int>);
    void open (int row);
};

/** Six octaves from C0. Keys that are held light up ivory (orange where they play chords), the notes that a chord, the
    arp or a clip adds in dim orange. */
class Keyboard : public juce::Component
{
public:
    explicit Keyboard (Services&);
    ~Keyboard() override;
    void tick (double dt);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    /** The computer keyboard plays too (a w s e d f t g y h u j k; z x change the octave). Returns true if the key is one of them. */
    bool playFromKeys();
    /** The same with `isDown` telling which keys are pressed. With Cmd, Shift ... they are shortcuts: notes end, but none begins. */
    bool playFromKeys (const std::function<bool (char)>& isDown, bool withModifier);
    static constexpr int lowest = 24, octaves = 6;
private:
    Services& services;
    std::array<float, octaves * 12> glow {};
    enum class Part : char { none, held, chord, added };        // held: a key that is down; chord: one that plays a chord
    std::array<Part, octaves * 12> parts {};
    juce::Image keys;
    float keysScale = 0.0f;
    int playing = -1, hover = -1, keyOctave = 3;
    std::array<int, 16> typed {};
    std::array<bool, 2> octaveKeys {};          // z, x are down
    int scaleShown = -1;
    juce::Rectangle<float> boundsOf (int note) const;
    int noteAt (juce::Point<float>, float* velocity = nullptr) const;
    bool playsChord (int note) const;
    void drawKeys (juce::Graphics&) const;
    void press (int note, float velocity);
};

/** Voices, mode, glide, bend, tuning, warmth, oversampling at the left; what is playing, processor load and output at the right. */
class Footer : public juce::Component
{
public:
    explicit Footer (Services&);
    void tick (double dt);
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    /** "Voices 8 v": a menu or a value to drag, as text. */
    class Field : public Control
    {
    public:
        Field (Services&, const juce::String& id, const juce::String& caption, bool menu);
        std::function<juce::String (float)> textFor;
        float idealWidth() const;
        void paint (juce::Graphics&) override;
        void mouseEnter (const juce::MouseEvent&) override { over = true; repaint(); }
        void mouseExit (const juce::MouseEvent&) override { over = false; valueChanged(); }         // (now it may become shorter)
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent& e) override { endDrag (e); }
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
        std::function<void()> onTextChanged;
        bool over = false;
    private:
        juce::String caption;
        bool menu;
        juce::String shownText() const { return textFor ? textFor (param.convertFrom0to1 (normValue)) : style::minus (param.getCurrentValueAsText()); }
        void valueChanged() override { repaint(); if (onTextChanged) onTextChanged(); }
    };
    Services& services;
    std::vector<std::unique_ptr<Field>> fields;
    Field out;
    int playing = -1, cpu = -1;
    double sinceLook = 1.0;
    juce::Rectangle<int> right;
    void place();
};

} // namespace stsynth
