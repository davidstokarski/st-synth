#pragma once
#include "../Params.h"

/*  ST Synth's part of the ST family look (st-shell docs/DESIGN.md, "Silk style"). Sizes of text are the em sizes of the design
    (docs/design/mockup): style::font (10) is what the drawing calls font-size 10. */

namespace stsynth::style
{
    /** Sets the shared ST tokens. Called once from the processor's constructor. */
    void applyTheme();

    // ---- colours -------------------------------------------------------------------------------------------
    juce::Colour ivory();                       // neutral value colour: filters, voice, effects, keys
    juce::Colour white();                       // marks and names of what is on
    juce::Colour ink();                         // captions
    juce::Colour quiet();                       // secondary text, icons
    juce::Colour dim();                         // things that are off
    juce::Colour green();                       // small "on" lights
    juce::Colour envelope();                    // yellow
    juce::Colour source (int s);                // A orange, B purple, C blue, D green
    juce::Colour lfo (int l);                   // cyan, pink, ...
    juce::Colour macro (int m);
    juce::Colour modSource (int modSource);     // colour of any modulation source

    // ---- text ----------------------------------------------------------------------------------------------
    using Weight = st::fonts::Weight;
    juce::Font font (float em, Weight = Weight::semibold);
    enum class Anchor { left, centre, right };
    /** One line placed by its baseline, cut with an ellipsis when wider than maxWidth (0 = no limit). */
    void text (juce::Graphics&, const juce::String&, float x, float baseline, float em, juce::Colour, Anchor = Anchor::left, Weight = Weight::semibold, float maxWidth = 0.0f);
    float width (const juce::String&, float em, Weight = Weight::semibold);
    /** What went wrong with a sound, shortened in the middle: the reason ("... was not found") stands at the end. */
    juce::String shortened (const juce::String&, float em, float room, Weight = Weight::semibold);
    /** "Voices 8": the caption quiet, the value in `value`'s colour. Returns the x behind it. */
    float captioned (juce::Graphics&, const juce::String& caption, const juce::String& value, float x, float baseline, float em, juce::Colour value_);
    /** With true minus signs. */
    juce::String minus (const juce::String&);
    /** "C#m7b5", "Bb minor, bVII" with true sharps and flats. */
    juce::String signs (const juce::String&);
    /** A value for a narrow place: true minus signs, no needless zeros ("-3.00 dB" is "−3 dB"). */
    juce::String tidy (const juce::String&);
    /** "340 ms", "0.9 s": short enough to stand under a dial. */
    juce::String timeText (float ms);

    // ---- surfaces ------------------------------------------------------------------------------------------
    /** The window behind everything: gradient, header strip, footer strip. */
    void window (juce::Graphics&, juce::Rectangle<float>);
    /** Panel with a soft shadow, for what lies over a view; `tint` lights its edge and face. */
    void panel (juce::Graphics&, juce::Rectangle<float>, juce::Colour tint = {});
    /** Something large to press: a quiet face without edge or shadow, lit from below in `tint`. */
    void pad (juce::Graphics&, juce::Rectangle<float>, juce::Colour tint = {});
    /** Dark display area. */
    void well (juce::Graphics&, juce::Rectangle<float>, float radius = 8.0f);
    /** Dark slot of menus, steppers and buttons; `on` lights it in that colour. */
    void slot (juce::Graphics&, juce::Rectangle<float>, bool hover = false, juce::Colour on = {}, float radius = 5.5f);
    /** Graph paper of a display: `columns` (every fourth stronger) and `rows`. */
    void grid (juce::Graphics&, juce::Rectangle<float>, int columns, int rows);
    /** The family's curve: a line over fainter copies of itself sinking to `baseY`, filled below. */
    void curve (juce::Graphics&, const std::vector<juce::Point<float>>&, float baseY, juce::Colour, int copies = 5, float lineWidth = 2.0f, float fill = 0.3f);
    juce::Path lineThrough (const std::vector<juce::Point<float>>&);
    /** A point to drag: ring on dark, with a halo when hovered or held. */
    void node (juce::Graphics&, juce::Point<float>, juce::Colour, float radius = 3.6f, bool hover = false);
    /** Where something is right now: white dot in a halo of `c`. */
    void liveDot (juce::Graphics&, juce::Point<float>, juce::Colour, float strength = 1.0f, float radius = 3.6f);
    /** A thin slot filled up to `amount` (0..1) from the left or, if taller than wide, from the bottom. */
    void levelBar (juce::Graphics&, juce::Rectangle<float>, float amount, juce::Colour);

    // ---- glyphs --------------------------------------------------------------------------------------------
    /** The small triangle of what opens a menu, 8 px wide. */
    void menuArrow (juce::Graphics&, juce::Point<float> centre, juce::Colour);
    enum class Glyph { home, chord, blend, wavetable, spectral, granular, sample, lowPass, highPass, bandPass, notch, comb, vowel, phase, sine, triangle, saw, square, pencil, dice };
    /** Line glyph, `size` pixels wide and high around `centre`, its line `stroke` pixels wide at any size. */
    void glyph (juce::Graphics&, Glyph, juce::Point<float> centre, juce::Colour, float size = 10.6f, float stroke = 1.5f);
    Glyph glyphOf (SourceType);
    Glyph glyphOf (FilterType);
    /** Power button: a ring with a lit middle. */
    void power (juce::Graphics&, juce::Point<float> centre, juce::Colour, bool on, bool hover = false);
    /** The socket a modulation source is dragged from. */
    void socket (juce::Graphics&, juce::Point<float> centre, juce::Colour, bool used, bool hover = false);
}
