#pragma once
#include "Library.h"
#include "Patch.h"
#include "dsp/Engine.h"

/** ST Synth: four sources, a sub, two filters, four envelopes, eight LFOs, chords, an arpeggiator, clips and eight effects. */
class StSynthProcessor : public st::ProcessorBase
{
public:
    StSynthProcessor();
    ~StSynthProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer& m) override { process (b, m, false); }
    /** Silence: notes end when it begins and none starts meanwhile. Wheels are followed all the time. */
    void processBlockBypassed (juce::AudioBuffer<float>& b, juce::MidiBuffer& m) override { process (b, m, true); }
    using AudioProcessor::processBlock;
    using AudioProcessor::processBlockBypassed;
    void reset() override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    bool acceptsMidi() const override { return true; }
    double getTailLengthSeconds() const override { return tail.load (std::memory_order_relaxed); }
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;

    stsynth::Patch patch { apvts, undoManager };
    stsynth::Library library { patch };
    stsynth::Engine engine;

    // ---- playing from the window (message thread -> audio thread, lock-free) ---------------------------------
    void playNote (int note, float velocity, bool on);
    /** Chord pad `index` of the patch, whether or not it lies on a key. */
    void playPad (int index, float velocity, bool on);
    void setBend (float minusOneToOne);
    void setModWheel (float zeroToOne);
    void allNotesOff();
    /** Last positions of the wheels, wherever they were moved (0..1; bend 0.5 = centre). */
    float getBend() const noexcept     { return bendSeen.load (std::memory_order_relaxed); }
    float getModWheel() const noexcept { return wheelSeen.load (std::memory_order_relaxed); }

    // ---- pictures --------------------------------------------------------------------------------------------
    /** The newest n samples (mono) of the output, oldest first; n <= scopeSize. Message thread. */
    static constexpr int scopeSize = 4096;
    void readScope (float* destination, int n) const noexcept;
    /** Beats per minute of the last block: the song's, or 120. */
    double getTempo() const noexcept { return tempo.load (std::memory_order_relaxed); }
    /** Share of the time there is that the sound takes, 0..1. */
    float getCpuLoad() const noexcept { return (float) load.getLoadAsProportion(); }
    /** Sets a parameter to a plain value (message thread) as one gesture. */
    void setPlain (const juce::String& id, float plain);
    float getPlain (const juce::String& id) const { return apvts.getRawParameterValue (id)->load(); }
    int getChoice (const juce::String& id) const { return juce::roundToInt (getPlain (id)); }
    bool isOn (const juce::String& id) const { return getPlain (id) >= 0.5f; }

private:
    st::params::ChangeWatcher changes { apvts };
    stsynth::SettingsReader reader { apvts };
    stsynth::Settings settings;
    stsynth::Transport transport;
    std::atomic<bool> prepared { false };
    bool bypassed = false;                      // the last block was
    std::vector<float> spare;                   // right channel when the output is mono
    juce::MidiBuffer midiIn, midiPiece;         // what the next block plays, the window's and the host's; a part of it for a block that is too long
    bool midiLost = false;                      // more came than there is room for
    juce::AudioProcessLoadMeasurer load;
    std::atomic<double> tail { 1.0 }, tempo { 120.0 };
    std::atomic<float> bendSeen { 0.5f }, wheelSeen { 0.0f };
    std::array<std::atomic<float>, scopeSize> scope {};
    std::atomic<int> scopeAt { 0 };

    void process (juce::AudioBuffer<float>&, juce::MidiBuffer&, bool isBypassed);
    void take (const std::uint8_t* bytes, int size, int at, bool noteOns);
    void add (const std::uint8_t* bytes, int size, int at);

    struct WindowEvent { std::uint8_t status = 0, data1 = 0, data2 = 0; };          // status 0: a pad, its index, its velocity
    juce::AbstractFifo windowFifo { 512 };
    std::array<WindowEvent, 512> windowEvents;
    std::atomic<bool> windowLost { false };     // a key did not fit in there
    std::atomic<int> windowBend { -1 }, windowWheel { -1 };     // where the window has put them since the last block (14 and 7 bits), -1 = nowhere
    void push (WindowEvent);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StSynthProcessor)
};
