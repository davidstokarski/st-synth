#pragma once
#include "Panels.h"
#include "Presence.h"

/*  The picture of a wavetable, as a relief of all its frames or as the one that is read. In silence it is the table; while the source
    sounds, the sound itself runs through it.

    The bright line is the cycle that sounds now, as high as it is loud. From there the sound runs to the front and to the back like a ring
    on water: a line further away shows what sounded a moment earlier (Presence::kWay seconds from one end of the table to the other). Near
    the bright line the lines have the shape of the sound; further out they are the frames of the table again, and only their height, their
    light and their swell come from the sound. The swell is the same cycle once more, without its finer parts and in slow motion: it is what
    moves while a note is held, larger the louder and faster the higher that is (LiveSound::getTravel). The ends of all lines stay where they
    are at rest, so the relief keeps its outline.

    Lying flat, the lines within the bright one are the cycles before it, on their way to the middle.

    Everything grows out of the still picture and returns to it: at loudness 0 the live one draws what the still one does. */

namespace stsynth
{

class TablePicture
{
public:
    using Kind = SourceDisplay::Kind;
    explicit TablePicture (Kind);
    ~TablePicture();

    /** The table or the size is another one from now on. */
    void forget() noexcept;
    /** Once per frame, after LiveSound::update(). */
    void follow (const LiveSound& s, double dt) noexcept { presence.update (s, dt); }
    void rest() noexcept { presence = {}; }
    const Presence& getPresence() const noexcept { return presence; }
    bool isMoving() const noexcept { return presence.isMoving(); }

    struct Colours { juce::Colour source, mark; };
    /** What only the table and the size change. Nothing if the picture lies flat. */
    void paintStill (juce::Graphics&, const Wavetable&, bool flat, float w, float h, juce::Colour source);
    /** What stands over it at `position`. All of it, with the ground, as far as the sound is present. */
    void paint (juce::Graphics&, const Wavetable&, const LiveSound&, bool flat, float w, float h, float position, Colours);

private:
    const Kind kind;
    struct Lines;
    class Canvas;
    std::unique_ptr<Lines> lines;
    std::unique_ptr<Canvas> canvas;
    Presence presence;
    void drawRelief (const Wavetable&, const LiveSound&, float w, float h, float position, Colours);
    void drawCycles (const Wavetable&, const LiveSound&, float w, float h, float position, Colours);
};

} // namespace stsynth
