#pragma once
#include "Settings.h"

/*  Envelopes, LFOs, drift and the sum of the modulation. Read once per chunk; real-time safe, no allocation at all. */

namespace stsynth
{

/** Attack, hold, decay, sustain, release with bent segments. */
class Envelope
{
public:
    enum class Stage { idle, attack, hold, decay, sustain, release };
    struct Times { float attackMs = 2.0f, holdMs = 0.0f, decayMs = 600.0f, sustain = 0.8f, releaseMs = 120.0f; Settings::Env curves; };   // sustain 0..1

    void prepare (double rate) noexcept { sampleRate = rate; reset(); }
    void reset() noexcept { stage = Stage::idle; value = from = 0.0f; place = 0.0; }
    void start (bool fromCurrent) noexcept;             // fromCurrent: attack goes on from the present value (legato, stolen voice)
    void release() noexcept;
    /** Moves on by n samples and returns the value there. Times may change while it runs. */
    float advance (const Times&, int n) noexcept;
    float getValue() const noexcept { return value; }
    Stage getStage() const noexcept { return stage; }
    float getPlace() const noexcept { return (float) juce::jmax (0.0, place); }        // 0..1 inside the stage
    bool isActive() const noexcept { return stage != Stage::idle; }
private:
    double sampleRate = 48000.0, place = 0.0;           // place below 0: an attack that has yet to find where the present value lies on it
    float value = 0.0f, from = 0.0f;
    Stage stage = Stage::idle;
};

/** One LFO of a voice, or one for all voices. Values 0..1. */
class Lfo
{
public:
    void prepare (double rate) noexcept { sampleRate = rate; reset(); }
    void reset() noexcept { *this = Lfo (sampleRate); }
    Lfo() = default;
    void start (std::uint32_t seed) noexcept;
    /** Moves on by n samples. `rateHz`: used when not in sync. `beat`: song position at the end of these n samples (free + sync: the
        phase is that of the song). left / right differ by the LFO's Stereo. */
    void advance (const Settings::Lfo&, const Shape&, float rateHz, const Transport&, double beat, int n) noexcept;
    float left() const noexcept { return outL; }
    float right() const noexcept { return outR; }
    float getPhase() const noexcept { return shownPhase; }           // 0..1 (pictures)
    /** A shape without its history: what the picture draws. x 0..1 -> 0..1 */
    static float shapeAt (LfoShape, const Shape& drawn, float x) noexcept;
private:
    friend struct Motion;
    explicit Lfo (double rate) : sampleRate (rate) {}
    double sampleRate = 48000.0, phase = 0.0, age = 0.0;            // phase in rounds, counting on; age in ms since the start
    float outL = 0.0f, outR = 0.0f, shownPhase = 0.0f;
    float swing = 1.0f;                                             // 0..1: how far delay and rise let it out. A bipolar route needs it: its rest is the middle
    std::uint32_t seed = 1;
    std::array<float, 2> smoothed {};
    bool first = true;
};

using SourceValues = std::array<float, (size_t) kNumModSources>;     // 0..1, note and bend -1..1

/** Values of the targets first..last-1 with all routes added in 0..1 travel and turned back into plain units. A route with
    bipolar on swings a 0..1 source around the knob (-1..1). Targets without a route get their base value. */
void modulate (const Settings&, const SourceValues&, int first, int last, Values& out) noexcept;
/** The same for one target, in 0..1 (pictures). */
float modulatedNorm (const Settings&, const SourceValues&, int target) noexcept;
/** The most its routes can make of a target, in plain units: macros count as they stand, everything else as far up as it goes. */
float highestValue (const Settings&, int target) noexcept;

} // namespace stsynth
