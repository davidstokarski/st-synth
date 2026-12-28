#pragma once
#include "../Params.h"

/*  What the sources play. Everything here is built off the audio thread, never changes afterwards, and is read by the audio thread
    and the pictures alike. */

namespace stsynth
{

/** Single cycles in a row (frames), each in band-limited versions (levels). */
struct Wavetable
{
    static constexpr int kSize = 2048;          // samples of a cycle
    static constexpr int kLevels = 11;          // level L holds the harmonics up to 1024 >> L (level 10: the fundamental alone)
    static constexpr int kGuard = 4;            // samples repeated after the end of a cycle, so that interpolation needs no wrapping
    static constexpr int kMaxFrames = 256;

    juce::String name;
    int numFrames = 0;
    std::vector<float> data;                    // [frame][level][kSize + kGuard]; peak 1 at level 0, no DC
    std::vector<float> rms;                     // [frame] of level 0: divide by it for equal loudness

    const float* cycle (int frame, int level) const noexcept
    {
        return data.data() + ((size_t) frame * (size_t) kLevels + (size_t) level) * (size_t) (kSize + kGuard);
    }
    /** The first level without anything above half the sample rate when a cycle advances `increment` (cycles per sample). */
    static int levelFor (double increment) noexcept;

    /** From cycles of any length (each at least 2 samples; at most kMaxFrames are used). */
    static std::shared_ptr<const Wavetable> build (const juce::String& name, const std::vector<std::vector<float>>& cycles);
};

/** Partials over time: `position` walks through the frames. */
struct Spectrum
{
    static constexpr int kPartials = 256;       // partial k (0-based) sounds at (k + 1) x the fundamental, before warps
    static constexpr int kMaxFrames = 256;

    juce::String name;
    int numFrames = 0;
    std::vector<float> magnitude;               // [frame][kPartials], linear; each frame's power sums to about 1
    std::vector<float> noise;                   // [frame][kPartials] 0..1: how much of a partial is breath rather than tone

    const float* frame (int f) const noexcept   { return magnitude.data() + (size_t) f * (size_t) kPartials; }
    const float* breath (int f) const noexcept  { return noise.data() + (size_t) f * (size_t) kPartials; }
};

/** How loud a recording is, as a whole and along the way: the voices bring it to their level by this. */
struct Loudness
{
    float loudest = 0.25f, peak = 0.25f;        // rms of its loudest 400 ms; highest sample
    int cell = 1;                               // frames between two entries below
    std::vector<double> power;                  // mean square of the channels, summed up to the start of each cell and to the end of the last
    std::vector<float> peaks;                   // [cell]

    /** All the power before a frame. */
    double upTo (double frame) const noexcept
    {
        const double x = juce::jlimit (0.0, (double) peaks.size(), frame / cell);
        const auto i = juce::jmin ((size_t) x, peaks.size() - 1);
        return power[i] + (x - (double) i) * (power[i + 1] - power[i]);
    }
};

/** A recording. */
struct SampleData
{
    juce::String name;
    juce::AudioBuffer<float> audio;             // 1 or 2 channels
    double sampleRate = 48000.0;
    int root = 60;                              // the note it was played at, as far as known
    Loudness loudness;
    double period = 0.0;                        // frames after which it repeats, whatever `root` says; 0 = it has no pitch, or is not measured

    int length() const noexcept { return audio.getNumSamples(); }
    /** Fills `loudness` and `period` when the audio is there. A recording without it is played as it is. */
    void measure();
};

struct SourceData
{
    std::shared_ptr<const Wavetable> table;
    std::shared_ptr<const Spectrum> spectrum;
    std::shared_ptr<const SampleData> sample;
};
/** What all four sources play right now. */
struct ContentSet { std::array<SourceData, kNumSources> sources; };

//==============================================================================
/** Sounds that come with the plug-in, made by calculation when first asked for and then kept. Any thread but the audio thread.
    All names are our own. An unknown name gives the first one. */
namespace factory
{
    juce::StringArray tableNames();             // "Basic Shapes", "Vowel Fold", ... at least 16; 32..64 frames each
    juce::StringArray spectrumNames();          // "Glass Choir", ... at least 10
    juce::StringArray sampleNames();            // "Felt Room", "Dust", ... at least 10; stereo, 48 kHz, 2..6 s
    std::shared_ptr<const Wavetable>  table (const juce::String& name);
    std::shared_ptr<const Spectrum>   spectrum (const juce::String& name);
    std::shared_ptr<const SampleData> sample (const juce::String& name);
}

/** Turning audio into content. Not for the audio thread. */
namespace convert
{
    /** `cycleLength` 0: found by itself (a chunk of 2048 per frame when the length divides by it, else by pitch). */
    std::shared_ptr<const Wavetable> tableFromAudio (const juce::String& name, const juce::AudioBuffer<float>&, double sampleRate, int cycleLength = 0);
    std::shared_ptr<const Spectrum>  spectrumFromAudio (const juce::String& name, const juce::AudioBuffer<float>&, double sampleRate);
    /** Frames given as harmonics: "0.9,0.2,0.1;1,0,0.3" = two frames. At most 32 harmonics of 0..1 in up to 8 frames. */
    std::shared_ptr<const Wavetable> tableFromHarmonics (const juce::String& frames);
    std::shared_ptr<const Spectrum>  spectrumFromHarmonics (const juce::String& frames);
}

} // namespace stsynth
