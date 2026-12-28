#pragma once
#include "dsp/BlendMath.h"
#include "dsp/Theory.h"

/*  What a preset holds besides its parameters: modulation routes, drawn LFO shapes, the blend path, chord keys, clips, the order of
    the effects, macro names and which sounds the sources play. The truth is apvts.state (so presets, A/B, sessions and undo carry it);
    Patch reads and edits it on the message thread and hands the audio thread a plain copy, PatchData. */

namespace stsynth
{

struct ModRoute
{
    int source = -1, target = -1;     // ModSource, target::
    float depth = 0.0f;               // -1..1 of the parameter's travel
    bool bipolar = false;             // the source swings around the knob instead of upwards from it
    bool on = true;
    bool operator== (const ModRoute&) const = default;
};

/** A drawn shape: points from x = 0 to x = 1, y 0..1; `curve` (-1..1) bends the way to the next point (see curved()). */
struct ShapePoint { float x = 0.0f, y = 0.0f, curve = 0.0f; bool operator== (const ShapePoint&) const = default; };
constexpr int kMaxShapePoints = 32;
struct Shape
{
    int count = 0;
    std::array<ShapePoint, kMaxShapePoints> points {};
    float at (float x) const noexcept;                       // x 0..1
};

/** One note of a clip; times in quarter notes. `note` 60 = the key that plays the clip. */
struct ClipNote { float start = 0.0f, length = 0.25f; int note = 60; float velocity = 0.8f; bool operator== (const ClipNote&) const = default; };
constexpr int kMaxClipNotes = 128;
struct Clip
{
    int bars = 1;                                            // 1, 2, 4 or 8 bars of 4/4
    int count = 0;                                           // sorted by start
    std::array<ClipNote, kMaxClipNotes> notes {};
};

/** Everything the audio thread needs of it. Plain data, copied. */
struct PatchData
{
    int numRoutes = 0;
    std::array<ModRoute, kMaxRoutes> routes {};              // only those that are on
    std::array<Shape, kNumLfos> shapes {};
    PathData path;
    int numChords = 0;
    std::array<Chord, kMaxChords> chords {};
    std::array<Clip, kNumClips> clips {};
    std::array<int, kNumFx> fxOrder { 0, 1, 2, 3, 4, 5, 6, 7 };
};

/** What a source plays: a table for wavetable, a spectrum for spectral, a sample for granular and sample.
    "factory:<name>" or the full path of a file. */
struct SourceContent { juce::String table, spectrum, sample; bool operator== (const SourceContent&) const = default; };

//==============================================================================
/** Message thread, except take(). Edits are undoable; call beginStep() once at the start of a gesture. Sends a change message
    (asynchronously) after any edit, undo, preset or session. */
class Patch : public juce::ChangeBroadcaster, private juce::ValueTree::Listener, private st::SessionListener
{
public:
    Patch (juce::AudioProcessorValueTreeState&, juce::UndoManager&);
    ~Patch() override;

    void beginStep (const juce::String& name);

    // ---- modulation
    std::vector<ModRoute> getRoutes() const;                                    // all, also those that are off
    std::vector<ModRoute> getRoutesTo (int target) const;
    std::vector<ModRoute> getRoutesFrom (int source) const;
    std::optional<ModRoute> getRoute (int source, int target) const;
    /** Adds or changes the route between route.source and route.target. False: full, or not a route. */
    bool setRoute (const ModRoute&);
    void removeRoute (int source, int target);
    void removeRoutesTo (int target);
    void removeRoutesFrom (int source);

    // ---- the rest
    Shape getShape (int lfo) const;                 void setShape (int lfo, const Shape&);
    PathData getPath() const;                       void setPath (const PathData&);
    std::vector<Chord> getChords() const;           void setChords (const std::vector<Chord>&);     // at most kMaxChords
    int getSelectedChord() const;                   void setSelectedChord (int);                    // no undo step
    Clip getClip (int slot) const;                  void setClip (int slot, const Clip&);
    std::array<int, kNumFx> getFxOrder() const;     void setFxOrder (const std::array<int, kNumFx>&);
    juce::String getMacroName (int macro) const;    void setMacroName (int macro, const juce::String&);     // "" = "Macro 3"
    SourceContent getContent (int source) const;    void setContent (int source, const SourceContent&);
    /** The key at which a recording sounds as it was made: part of the step that brings the recording. */
    void setRoot (int source, int note);
    /** "Macro 1" by its own name, everything else as modSourceName(). */
    juce::String getSourceName (int modSource) const;

    /** Audio thread: copies the newest state into `data` if there is one that it has not seen. Never waits. */
    bool take (PatchData& data) noexcept;
    /** The same from any state tree (a session on its way, a preset). */
    static PatchData read (const juce::ValueTree& state);
    static SourceContent readContent (const juce::ValueTree& state, int source);
    /** For factory presets: writes into a plain state tree without undo. */
    static void writeRoute (juce::ValueTree& state, const ModRoute&);
    static void writeShape (juce::ValueTree& state, int lfo, const Shape&);
    static void writePath (juce::ValueTree& state, const PathData&);
    static void writeChords (juce::ValueTree& state, const std::vector<Chord>&);
    static void writeClip (juce::ValueTree& state, int slot, const Clip&);
    static void writeFxOrder (juce::ValueTree& state, const std::array<int, kNumFx>&);
    static void writeMacroName (juce::ValueTree& state, int macro, const juce::String&);
    static void writeContent (juce::ValueTree& state, int source, const SourceContent&);

    static Shape defaultShape();                    // a triangle
    static PathData defaultPath();
    static SourceContent defaultContent (int source);

    /** Another state as a whole: called with it before whoever brought it goes on, so that a host may render right away. A session on
        the host's thread comes here before apvts.state has it (see st::SessionListener); a session, preset or A/B on the message
        thread when apvts.state is it. */
    std::function<void (const juce::ValueTree& state)> onStateArrived;

private:
    juce::AudioProcessorValueTreeState& apvts;
    juce::UndoManager& undo;
    juce::CriticalSection publishLock;              // between publishing threads
    juce::SpinLock handover;                        // the audio thread only tries it
    PatchData pending;
    std::atomic<bool> fresh { false };

    void publish (const juce::ValueTree& state);
    void changed();
    void sessionArrived (const juce::ValueTree& state) override;
    static bool isOurs (const juce::ValueTree&);
    void valueTreePropertyChanged (juce::ValueTree& t, const juce::Identifier&) override { if (isOurs (t)) changed(); }
    void valueTreeChildAdded (juce::ValueTree& p, juce::ValueTree& c) override           { if (isOurs (p) || isOurs (c)) changed(); }
    void valueTreeChildRemoved (juce::ValueTree& p, juce::ValueTree& c, int) override    { if (isOurs (p) || isOurs (c)) changed(); }
    void valueTreeRedirected (juce::ValueTree&) override { changed(); if (onStateArrived) onStateArrived (apvts.state); }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Patch)
};

} // namespace stsynth
