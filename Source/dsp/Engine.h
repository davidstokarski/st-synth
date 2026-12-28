#pragma once
#include "Settings.h"
#include "Content.h"
#include "Modulators.h"
#include "Performer.h"
#include "SourceTap.h"

namespace stsynth
{

/** What the pictures may know about the sound. Written by the audio thread once per block, read anywhere; single values, never locks. */
struct Feedback
{
    struct Voice
    {
        std::atomic<bool> sounding { false };
        std::atomic<int> note { -1 };
        std::atomic<float> level { 0.0f };                                      // amp envelope x velocity
        std::array<std::atomic<float>, kNumEnvs> env {};                        // value
        std::array<std::atomic<int>, kNumEnvs> envStage {};                     // Envelope::Stage
        std::array<std::atomic<float>, kNumEnvs> envPlace {};
        std::array<std::atomic<float>, kNumLfos> lfoPhase {};
        std::atomic<float> mapX { 0.5f }, mapY { 0.5f };                        // on the blend map
        std::array<std::atomic<float>, kNumSources> position {};                // where each source reads, 0..1
    };
    std::array<Voice, kMaxVoices> voices;
    std::atomic<int> numSounding { 0 };
    std::atomic<int> newest { -1 };                                             // index into voices, -1 = none
    std::array<std::atomic<float>, (size_t) target::count> values {};           // 0..1 with modulation: of the newest voice; effects and output as they are
    std::array<std::atomic<float>, (size_t) kNumModSources> sources {};         // values of the modulation sources, of the newest voice
    std::array<std::atomic<float>, kNumSources> sourceLevel {}, sourceLevelRight {};    // peak of each source, all voices, left and right, 0..1
    std::array<std::atomic<float>, kNumSources> blendGain {};                   // what the map gives each source for the newest voice, 0..1
    std::atomic<std::uint32_t> blocks { 0 };                                    // goes up with every block: whether the host still calls
    std::atomic<bool> modulating { false };                                     // some voice or LFO is running: worth looking again
    SourceTap tap;                                                              // the sound itself, while a window looks
    std::atomic<int> restarts { 0 };                                            // how often something came out that was no number, and all began anew: a fault (tests)
};

/** The instrument: keys in, stereo out. Knows no AudioProcessor. */
class Engine
{
public:
    Engine();
    ~Engine();
    /** Allocates. Not for the audio thread. */
    void prepare (double sampleRate, int maxBlock);
    void reset() noexcept;                                                      // silence at once, nothing held
    /** Audio thread: what the sources play from now on. Notes that sound change over without a click. The set outlives its successor's arrival. */
    void setContent (const ContentSet*) noexcept;
    /** Overwrites left and right. MIDI: notes, pedal, bend, mod wheel (1), channel and key pressure. */
    void process (float* left, float* right, int n, const juce::MidiBuffer&, const Settings&, const Transport&) noexcept;
    /** Samples of delay by the oversampling filter: at every factor that of the longest, since a host that hears of another latency may
        stop the sound for a moment, and a preset brings its factor along. */
    int getLatency() const noexcept;
    /** The longest it can go on after the last key, with all that the routes can do to release, delay and reverb. */
    double getTailSeconds (const Settings&) const noexcept;
    Performer& getPerformer() noexcept;
    Feedback feedback;
    const std::array<std::atomic<float>, kNumFx>& getFxLevels() const noexcept;
    float getCompGainDb() const noexcept;
    /** Message thread: the host has stopped calling in the middle of a note, so the feedback says that nothing sounds. The next block says it anew. */
    void showSilence() noexcept;
private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};

} // namespace stsynth
