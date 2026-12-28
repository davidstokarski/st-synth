#pragma once
#include "Style.h"

/*  A display that is drawn anew thirty times a second while its source sounds. Dozens of soft edged paths would cost several milliseconds
    a frame; bars, discs and light are therefore put into the pixels of one image by hand, which goes to the window in one piece.
    Units are those of the display, from its upper left corner; the alpha of a colour is how strong it is. Message thread. */

namespace stsynth
{

class LiveCanvas
{
public:
    /** The empty display, in the pixels it has in `g`. */
    void begin (juce::Graphics& g, float width, float height);
    /** With paths. */
    template <typename Paint> void draw (Paint&& paint)
    {
        juce::Graphics g (image);
        g.addTransform (juce::AffineTransform::scale (scale));
        paint (g);
    }
    /** Nothing is put above `y` from now on until the next begin(). */
    void keepClear (float y) noexcept { first = juce::jlimit (0, high, juce::roundToInt (y * scale)); }
    /** Upright, with round ends; `x` is its middle. */
    void bar (float x, float top, float bottom, float width, juce::Colour) noexcept;
    void disc (float x, float y, float radius, juce::Colour fill, juce::Colour ring) noexcept;
    /** Falls off from the middle to nothing at `radius`. */
    void light (float x, float y, float radius, juce::Colour) noexcept;
    void end (juce::Graphics&, float opacity);

private:
    juce::Image image, empty;
    float scale = 0.0f;
    int wide = 0, high = 0, first = 0;
    std::uint8_t* pixels = nullptr;
    int stride = 0;
    std::vector<std::uint8_t> strengths;                // of a row that is being drawn

    struct Area { int x0, x1, y0, y1; };
    Area around (float x, float y, float reachX, float reachY) const noexcept;
    std::uint32_t* row (int x, int y) const noexcept { return reinterpret_cast<std::uint32_t*> (pixels + y * stride) + x; }
    void blend (int x, int y, int count, const std::uint8_t* strength, juce::PixelARGB) noexcept;
    void blend (int x, int y, int count, std::uint8_t strength, juce::PixelARGB) noexcept;
};

} // namespace stsynth
