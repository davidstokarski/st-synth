#pragma once
#include "Settings.h"
#include "Content.h"

/*  One voice's sources: a wavetable, a spectrum, grains or a recording, with unison and two warps, and the sub oscillator.
    All of it runs at the oversampled rate, in chunks of at most kMaxChunk samples, real-time safe after prepare(). */

namespace stsynth
{

/** What a source shall do until the end of this chunk. Continuous values are where they should be at the END of the chunk; the
    source glides there from where the last chunk left them. */
struct SourceBlock
{
    SourceType type = SourceType::wavetable;
    const SourceData* data = nullptr;                   // may be null, and so may what it holds: silence
    double hz = 440.0;                                  // pitch with everything in it (glide, bend, octave ... coarse, drift); off the keys only its own tuning
    float position = 0.0f, detune = 0.0f, blend = 0.75f, phase = 0.0f, spray = 0.0f, warp1 = 0.0f, warp2 = 0.0f;     // 0..1
    float sizeMs = 60.0f;
    float drift = 0.0f;                                 // 0..1: how much the copies stray from their places, and notes from each other. 0 = exact
    const Settings::Source* fixed = nullptr;            // everything that is not modulated (never null while rendering)
    const float* carrier1 = nullptr;                    // for the FM and ring warps: the other source, mono, n samples (null = silence)
    const float* carrier2 = nullptr;
};

namespace source { struct Workbench; }
struct SoundingGrain;                                   // SourceTap.h

class SourceVoice
{
public:
    SourceVoice();
    ~SourceVoice();
    /** `bench`: transforms and working space, the greater part of what a voice needs. All voices that only ever run on one thread at a
        time may have the same one; null = one of its own. Allocates. */
    void prepare (double oversampledRate, std::shared_ptr<source::Workbench> bench = {});
    static std::shared_ptr<source::Workbench> makeWorkbench();
    /** A note begins. `seed` differs from note to note. `legato`: keep phases and grains where they are. */
    void start (const SourceBlock&, std::uint32_t seed, bool legato) noexcept;
    /** Overwrites left and right with n samples. Loudness: a steady tone is about -12 dBFS rms whatever the type, unison or warp;
        grains are 4 dB softer, because their peaks are higher. */
    void render (const SourceBlock&, float* left, float* right, int n) noexcept;
    /** True when a recording has run out and nothing more will come. */
    bool isFinished() const noexcept;
    /** Where it reads, 0..1 (pictures): position of the table or spectrum, place in the recording. */
    float getReadPosition() const noexcept;
    /** Places (0..1) and loudness of the grains that sound now (pictures); returns how many. */
    int getGrains (float* places, float* loudness, int max) const noexcept;
    /** The same with all there is to a grain; loudness is how far its window is open. If there are more than `slots`, their numbers decide:
        an even choice, the same ones for as long as they live. */
    int getGrains (SoundingGrain*, int slots) const noexcept;
private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};

/** Sine, triangle, saw and square without folding back; mono. */
class SubVoice
{
public:
    void prepare (double oversampledRate) noexcept { rate = oversampledRate; phase = 0.0; lastHz = 0.0; }
    void start (bool legato) noexcept { if (! legato) { phase = 0.0; lastHz = 0.0; } }
    void render (SubShape, double hz, float* mono, int n) noexcept;     // overwrites; -12 dBFS rms
private:
    static constexpr int kFade = 256;       // samples from one shape to the next
    double rate = 48000.0, phase = 0.0, lastHz = 0.0;
    SubShape lastShape = SubShape::sine, before = SubShape::sine;
    int faded = kFade;
};

/** For pictures: one cycle of a table with the phase and level warps of the source applied, `n` points of -1..1. Message thread. */
void drawCycle (const Wavetable&, float position, Warp, float amount1, Warp, float amount2, float* out, int n);
/** For pictures: the partials of a spectrum with the spectral warps applied: frequency (x fundamental) and level (0..1) of each. */
int drawPartials (const Spectrum&, float position, Warp, float amount1, Warp, float amount2, float* ratio, float* level, int max);

} // namespace stsynth
