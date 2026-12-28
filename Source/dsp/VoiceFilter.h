#pragma once
#include "Settings.h"

namespace stsynth
{

/** A voice's filter: 14 kinds, stereo, with drive in front (or inside, where the kind has a loop). Real-time safe. */
class VoiceFilter
{
public:
    struct Params { FilterType type = FilterType::low24; float cutoffHz = 1000.0f, resonance = 0.0f, drive = 0.0f, mix = 1.0f; };   // 0..1

    VoiceFilter();
    ~VoiceFilter();
    void prepare (double oversampledRate);
    void reset() noexcept;
    /** In place, n <= kMaxChunk. Glides from the last chunk's cutoff, resonance, drive and mix to these. Resonance 1 rings long but
        never runs away; a change of type does not click. The cutoff travels at up to 5 octaves per millisecond: a longer jump arrives
        a little later instead of clicking. The first call after reset() starts where it is told to, without a glide. */
    void process (const Params& both, float* left, float* right, int n) noexcept { process (both, both, left, right, n); }
    /** The same with settings for each side, for hardly more than one filter costs. The kind is that of the left side. */
    void process (const Params& onLeft, const Params& onRight, float* left, float* right, int n) noexcept;
    /** For pictures: gain in dB at hz of the linear part, without drive. Any thread. Exact at 96 kHz (48 kHz, 2x); other rates differ
        by about 1 dB at most up to 5 kHz, at 1x by more above. */
    static float responseDb (FilterType, float cutoffHz, float resonance, float mix, float hz) noexcept;
private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};

} // namespace stsynth
