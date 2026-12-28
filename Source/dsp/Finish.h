#pragma once
#include <memory>

namespace stsynth
{

/** The last stage, which every sound goes through: what a good console and a good tape do to a mix without being asked.
    Highs that stand still (buzz, hiss, the fizz of saws) are held back in two bands, by how much too strong they are for the body of the
    sound; attacks pass. Above that a soft top, some density in the low mids, a little more weight around 90 Hz, and no corners on what
    would clip. As loud as before whatever the amount. Stereo, both sides alike, no latency, real-time safe.
    At 0 it is not there: every sample goes through as it is, at no cost. */
class Finish
{
public:
    Finish();
    ~Finish();
    void prepare (double sampleRate);
    void reset() noexcept;
    /** Tone, in place, behind the effects and before the output gain. `warmth` 0..1 is read once every 32 samples and glides. */
    void process (float* left, float* right, int n, float warmth) noexcept;
    /** Peaks, in place, behind the output gain, where full scale is; the same samples process() had. */
    void round (float* left, float* right, int n) noexcept;
    /** True while it has nothing to say: at 0, or once nothing sounds in it any more. process() and round() can then be left out until
        there is sound again. */
    bool isSilent() const noexcept;
    /** How far the highs are held back at the moment, in dB (0 or below): around 6 kHz, and what is added to it above 10 kHz. */
    float getHighsDb() const noexcept;
    float getTopDb() const noexcept;
private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};

} // namespace stsynth
