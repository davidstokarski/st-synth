#pragma once
#include "Style.h"

class StSynthProcessor;

/*  The one sheet that all parts of a view stand on, and the light in it. Design: docs/design/silk, drawing maths: docs/design/mockup/silk.js.

    Home: every source hangs a veil of its colour from its display to the filters it is routed to. Blend: one runs out of the map through the
    card of each source, stronger the more of it is heard. Chord: no veils, its rings are the light there.
    A veil is drawn like a spectrum of the family: a fine outline on top, a body that fades to nothing under it, contours inside, and colours
    that melt where two lie over each other. It drifts and brightens with the loudness of its source, and settles back into the same folds
    when that has gone: in silence nothing moves and the window looks as it did before.

    Units are those of the view (its upper left corner is 0, 44 of the window). Message thread. */

namespace stsynth
{

class Silk
{
public:
    enum class Page { home, chord, blend };
    /** `view`: whose units they are. Its place says where the pixels of the window lie. */
    Silk (StSynthProcessor&, Page, const juce::Component& view);

    /** What never moves: the sheet, its rim, and the lines between the sections. */
    void paintSheet (juce::Graphics&) const;

    /** Blend: how much of each source is heard, 0..1. */
    void setShares (const std::array<float, kNumSources>& s) { shares = s; }
    /** Once per frame. True: getArea() has to be drawn again. 20 pictures a second while a veil brightens or fades, 15 while they only drift:
        that is less than half a pixel from one to the next. */
    bool tick (double dt);
    juce::Rectangle<int> getArea() const noexcept { return area; }
    /** Over the sheet, below everything else. */
    void paint (juce::Graphics&);

    static constexpr int kSub = kNumSources;                    // as a source of a veil
    /** How bright a veil is, 0 = none (tests). `filter`: 0, 1; Blend: 0. */
    float getStrength (int source, int filter) const noexcept;

private:
    using Point = juce::Point<float>;
    struct Veil
    {
        int source, filter;
        juce::Colour colour;
        Point outline, faded;                                   // Home: where its outline and its last line hang; Blend: only the height counts
        Point end;                                              // where all of it runs to
        float phase, waves, body;
        float shown = 0.0f, loud = 0.0f, turn = 0.0f;           // 0..1 each, and an angle
        struct Wave { float height = 1.0f, back = 0.0f; };      // of a wave sin (x): height * sin (x - back)
        Wave slow {}, quick {};
    };
    struct Glow { float x, y, reachX, reachY, strength; juce::Colour colour; };
    struct Line { float x0, y0, x1, y1, strength; };

    /** Whole pixels of the window over a part of the view: a picture of them is copied, not smoothed, and has no soft border. */
    struct Pixels
    {
        float scale = 0.0f;                                     // pixels per unit
        Point phase;                                            // how far into a pixel the view's corner lies
        juce::Rectangle<int> area;                              // counted from that pixel
        bool isSame (const Pixels& o) const { return area == o.area && std::abs (scale - o.scale) < 0.001f && phase.getDistanceFrom (o.phase) < 0.02f; }
        juce::AffineTransform toPicture() const { return juce::AffineTransform::scale (scale).translated (phase - area.getPosition().toFloat()); }
        juce::Image makeImage() const { return { juce::Image::ARGB, area.getWidth(), area.getHeight(), false, juce::SoftwareImageType() }; }
        void draw (juce::Graphics&, const juce::Image&) const;
    };

    StSynthProcessor& proc;
    const Page page;
    const juce::Component& view;
    std::vector<Veil> veils;
    std::vector<Glow> glows;
    std::vector<Line> lines;
    juce::Rectangle<int> area;                                  // that the veils reach
    std::array<float, kNumSources> shares {};
    double since = 1.0;
    bool opened = false, stale = true, changing = false;

    // the picture: a grid of colours of kCell units, spread over the pixels, and the lines on top
    static constexpr int kCell = 2, kLines = 14, kSteps = 72;
    juce::Image image;
    Pixels pixels;
    std::vector<float> ground, colours, light, edge;

    float wishFor (const Veil&) const;
    Point at (const Veil&, float s, float p) const noexcept;
    /** How strong a veil is along its way: Home by the height, Blend by the distance from the left. */
    float along (float v) const noexcept;
    float lineAlong (float v) const noexcept;
    std::array<float, 3> groundAt (float x, float y) const noexcept;
    Pixels pixelsFor (juce::Graphics&, juce::Rectangle<float>) const;
    /** Spreads a grid of colours (3 floats each, for the middle of its cells), which begins at `corner`, evenly over the pixels. */
    static void spread (const std::vector<float>& grid, int columns, int rows, float cell, Point corner, const Pixels&, const juce::Image::BitmapData& out);
    void redraw();
    void lay (const Veil&);
    /** By hand like all else, so that they are the same in both pictures. */
    void drawLines (const juce::Image::BitmapData& out, const Pixels&) const;
};

} // namespace stsynth
