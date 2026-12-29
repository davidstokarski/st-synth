#pragma once
#include "Patch.h"
#include "dsp/Content.h"

/*  Keeps the sources supplied with what the patch names. References (SourceContent): "factory:<name>", "drawn:<harmonics>"
    (tables and spectra, see convert::tableFromHarmonics) or the full path of an audio file.

    Factory and drawn content is there when refresh() returns; files are decoded on a thread of its own. The audio thread gets a
    new ContentSet through take(); sets it no longer uses are freed on the message thread, never by it. */

namespace stsynth
{

class Library : public juce::ChangeBroadcaster, private juce::Thread, private juce::ChangeListener, private juce::Timer
{
public:
    explicit Library (Patch&);
    ~Library() override;

    /** Loads what `state` names. Called by itself when the patch changes or a session arrives; any thread but the audio thread. */
    void refresh (const juce::ValueTree& state);

    /** Audio thread: the newest set, or null if there is none that it has not had. The one it got before is given back with it, but
        stays whole for about two more seconds in which this is called: voices may still fade out of it. */
    const ContentSet* take() noexcept;
    /** Rendering offline: waits until everything named has arrived. Never call it in real time. */
    bool waitUntilReady (int milliseconds);
    bool isReady() const noexcept;

    /** For pictures (message thread): never null inside, except a file that is missing or still loading. */
    SourceData get (int source) const;
    /** Name to show for what the source plays with this type: "Vowel Fold", "Drawn", "my loop.wav". */
    juce::String describe (int source, SourceType) const;
    /** A file that could not be read or found, or an empty string. */
    juce::String getProblem (int source, SourceType) const;

    /** Points the source at something else (one undo step). For spectral, granular and sample, files are any audio; for wavetable
        a file is cut into cycles. A built-in recording brings its root note with it. */
    void choose (int source, SourceType, const juce::String& reference);
    /** Next (+1) or previous (-1): the factory list, or the audio files in the folder of the current file. */
    void step (int source, SourceType, int direction);
    static juce::String referenceOf (const SourceContent&, SourceType);
    static bool isAudioFile (const juce::File&);
    /** The same files as patterns for a file dialog. */
    static juce::String wildcard();

private:
    struct State;
    std::unique_ptr<State> state;
    Patch& patch;
    void load (const std::array<SourceContent, kNumSources>&, bool tryAgain);   // any thread but the audio thread
    void followPatch();                                                         // message thread: if the patch names something else now
    void run() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Library)
};

} // namespace stsynth
