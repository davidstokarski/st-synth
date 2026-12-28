#pragma once
#include "LiveSound.h"

namespace stsynth
{

/** What the pictures of all types have in common while their source sounds: how they go from rest to sound and back, how high a loudness is,
    and how fast what was heard runs on through a picture.

    A picture belongs to the sound at once, as soon as that is clearly heard, and goes back softly, so slowly that the still picture does not
    shine through between short notes; that ends a little later than LiveSound does. */
class Presence
{
public:
    static constexpr double kWay = 0.6;                 // seconds from one end of a relief or of a recording to the other

    void update (const LiveSound& s, double dt) noexcept
    {
        const float loudness = s.isMoving() ? s.getLoudness() : 0.0f;
        value = juce::jmax (juce::jmin (1.0f, loudness / 0.045f), value - (float) dt / 0.45f);          // all of it from -48 dBFS
        held = loudness > 0.015f ? 1.0f : juce::jmax (0.0f, held - (float) dt / 0.3f);
    }
    /** How much of what is seen comes from the sound, 0..1. */
    float get() const noexcept { return value; }
    /** Where between the setting (0) and what the note makes of it (1) the picture stands. Even the quietest note stands at 1. */
    float getHold() const noexcept { return held * held * (3.0f - 2.0f * held); }
    bool isMoving() const noexcept { return value > 0.0f || held > 0.0f; }

    /** Loudness -> how much of a picture's room it takes, in height or light: -3 dBFS: all, -6: 0.93, -14: 0.74, -18: 0.65, -25: 0.51,
        -35: 0.32, -45: 0.15, nothing at -60. Nowhere so flat that a tremolo or a harder key would not be seen. */
    static float heightOf (float loudness) noexcept { return std::pow (loudness, 0.7f); }

private:
    float value = 0.0f, held = 0.0f;
};

} // namespace stsynth
