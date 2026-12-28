#pragma once
#include "Content.h"
#include "ModMatrix.h"
#include "Sources.h"
#include "VoiceFilter.h"

/*  One voice of the engine, in two halves:

    Voice       the note: envelopes, LFOs, glide, drift, the blend map, and what follows from them. It is read once per chunk, for the
                END of the chunk; between two readings everything glides in a straight line.
    VoiceSound  what makes it audible at one oversampling factor: oscillators and filters.

    An LFO with Stereo has two values, and the right one runs ahead. Left and right are read apart, each with its own, for the level and pan
    of the sources, the level of the sub, the blend map, everything about the filters, and (in the Engine) the output. One value, the left
    one, holds for both sides in pitch, position, warps and whatever else a source is made of: its copies are rendered once and only then
    placed left and right, a second rendering would double its price. The same goes for times and rates, and for the effects, which are one
    chain with one set of values. (Half a round ahead a pan does not wander, it swells: the right side is where the left one will be.)

    A chunk is always planned in full. The end of a host block only splits its rendering, along the same lines, so the size of the host's
    blocks changes nothing. A note that begins or ends inside a chunk cuts it short: the voices go back to its start, move on by what
    has been heard, and plan anew. */

namespace stsynth
{

constexpr int kNumInputs = kNumSources + 1;             // A..D and the sub
constexpr int kNumDests = kNumFilters + 1;              // filter 1, filter 2, out
constexpr int kKnot = 8;                                // samples between two readings of the amp envelope
constexpr int kNumKnots = kChunk / kKnot;
constexpr int kLoopSlice = 4;                           // samples (before oversampling) that FM or ring feedback comes late

/** Everything that glides in a voice, at one moment. Only floats. */
struct Flow
{
    struct Source { float hz, position, detune, blend, phase, sizeMs, spray, warp1, warp2; };
    struct Tone { float cutoffHz, resonance, drive, mix; };
    struct Filter { Tone side[2]; float toOther, toOut; };                  // left and right: alike unless Wiring::apart says otherwise
    std::array<Source, kNumSources> source {};
    float subHz = 0.0f;
    float gain[kNumInputs][kNumDests][2] {};            // of each input into each filter or past them, left and right
    std::array<Filter, kNumFilters> filter {};

    static constexpr int size() noexcept { return (int) (sizeof (Flow) / sizeof (float)); }
    const float* data() const noexcept { return reinterpret_cast<const float*> (this); }
    float* data() noexcept { return reinterpret_cast<float*> (this); }
    bool isHeard (int input) const noexcept { float sum = 0.0f; for (auto& d : gain[input]) sum += d[0] + d[1]; return sum > 0.0f; }
};
/** The way from a to b, t 0..1; exactly b at 1. */
void between (const Flow& a, const Flow& b, float t, Flow& out) noexcept;

/** Who feeds whom: worked out once per block. */
struct Wiring
{
    static constexpr int none = -1, sub = kNumSources;
    std::array<int, kNumSources> order { 0, 1, 2, 3 };                      // carriers before those they modulate
    std::array<std::array<int, 2>, kNumSources> carrier {};                 // of warp 1 and 2: none, a source, or the sub
    std::array<std::array<bool, 2>, kNumSources> late {};                   // the carrier comes later or is the source itself
    std::array<bool, kNumInputs> on {}, carries {};                         // carries: something that sounds is modulated by it
    bool loops = false;
    unsigned audible = 0;                                                   // bit 0 = A ..: takes part in the blend
    std::array<std::array<float, kNumDests>, kNumInputs> dest {};           // 0 or 1
    std::array<float, kNumFilters> toOther {}, toOut {};
    int firstFilter = 0;
    /** Where an LFO with Stereo is routed to, so that left and right need values of their own. */
    struct Apart { bool voices = false; std::array<bool, kNumFilters> filter {}; bool map = false, output = false; } apart;    // voices: any target of theirs
    void set (const Settings&, const ModMatrix&) noexcept;
};

/** What all voices share when they are read. */
struct Frame
{
    const Settings& s;
    const ModMatrix& matrix;
    const Wiring& wiring;
    const Values& base;                                 // the knobs, smoothed: plain and 0..1
    const Values& knobs;
    const std::array<Lfo, kNumLfos>& lfos;              // those that run for all voices, and those that run free
    const SourceValues& common;                         // macros, wheel, bend, channel pressure
    const std::array<float, 128>& keyPressure;
    const Transport& transport;
    double beat;                                        // at the moment that is read
    double rate;                                        // of the host
    std::int64_t shown;                                 // number of the voice the pictures follow: only there do LFOs run that nothing hears
};

/** What moves by itself. Copied, so that a chunk can be taken back. */
struct Motion
{
    std::array<Envelope, kNumEnvs> envs;
    std::array<Lfo, kNumLfos> lfos;
    SourceValues sources {}, swing {};
    std::array<float, kNumLfos> lfoRight {};
    double seconds = 0.0;                               // since the start
    double glideFrom = 60.0, glideTo = 60.0, glidePlace = 1.0, pitch = 60.0;        // semitones
    double dying = -1.0;                                // seconds since it was stolen, below 0: it was not
    float ampHeld = 0.0f, velocityGain = 1.0f, pressure = 0.0f;
    float settling = 0.0f;                              // 1..0: what is left of the way to where the common LFOs have begun again
    std::array<float, kNumInputs> onGain {};
    std::array<std::array<float, kNumSources>, 2> mapGain {};       // left, right
    std::array<std::array<float, kNumDests>, kNumInputs> destGain {};
    std::array<float, kNumFilters> toOther {}, toOut {};
    MapPoint place;
    bool fresh = true;                                  // nothing has been heard yet: values are taken as they are

    void prepare (double rate) noexcept;
    /** `running`: goes on with the phase of an LFO that runs free. */
    void startLfo (int index, std::uint32_t seed, const Lfo* running) noexcept;
    static void restart (Lfo& l) noexcept { l.age = 0.0; }        // delay and rise begin again, the phase runs on
    static float swingOf (const Lfo& l) noexcept { return l.swing; }
};

/** Working space for one voice at a time. */
struct Scratch
{
    alignas (16) float source[kNumInputs][2][kMaxChunk];
    alignas (16) float carrier[kNumInputs][kMaxChunk];
    alignas (16) float in[kNumFilters][2][kMaxChunk];
    alignas (16) float out[2][kMaxChunk];
};

class VoiceSound
{
public:
    using Peaks = std::array<std::array<float, 2>, kNumSources>;    // left, right
    void prepare (double rate, int oversampling, const std::shared_ptr<source::Workbench>&);
    void start (const Frame&, const ContentSet*, const Flow& at, std::uint32_t seed, bool legato) noexcept;
    /** The next `n` oversampled samples on the way from `a` to `b`, into scratch.out; `start`: where in the chunk, in samples of the host.
        Returns the peak. `peaks`: those of each source, with its level and pan. */
    float render (const Settings&, const Wiring&, const ContentSet*, const Flow& a, const Flow& b, int start, int n, Scratch&, Peaks& peaks) noexcept;
    /** Every source that is on is a recording that has run out. */
    bool isFinished (const Wiring&) const noexcept;
    float getReadPosition (int source) const noexcept { return sources[(size_t) source].getReadPosition(); }
    int getGrains (int source, SoundingGrain* out, int slots) const noexcept { return sources[(size_t) source].getGrains (out, slots); }
private:
    std::array<SourceVoice, kNumSources> sources;
    SubVoice sub;
    std::array<VoiceFilter, kNumFilters> filters;
    std::array<bool, kNumSources> running {};
    std::array<bool, kNumFilters> filtering {};
    std::array<float, kNumFilters> filterPeak {};
    std::array<std::array<float, kLoopSlice * kMaxFactor>, kNumInputs> past {};     // the last slice of each carrier
    int factor = 1;
    std::uint32_t seed = 1;
    SourceBlock block (int source, const Settings&, const ContentSet*, const Flow&) const noexcept;
};

class Voice
{
public:
    void prepare (double rate) noexcept;
    void stop() noexcept { active = false; slot = -1; }

    struct Start
    {
        int note = 60; float velocity = 0.8f; std::uint32_t seed = 1; std::int64_t number = 0;
        int slot = 0;                       // place among the sounding ones (pictures, blend offset)
        float side = 0.0f;                  // -1..1 x Spread
        double fromPitch = 60.0;            // where a glide begins; the same as the note without one
        const Voice* goesOnFrom = nullptr;  // mono: the envelopes rise from where this one is
    };
    void begin (const Frame&, const Start&) noexcept;
    /** Mono legato: another key, the same note going on. */
    void moveTo (int note, bool glide) noexcept;
    void release() noexcept;                // the key is let go
    void fadeOut() noexcept;                // stolen: gone within 5 ms
    void lfosRestart() noexcept;            // those for all voices are about to: this one, which sounds, glides to where they begin

    void plan (const Frame& end) noexcept;              // for the next kChunk samples
    void cut (const Frame& at, int done) noexcept;      // only `done` of them were heard
    void commit() noexcept;                             // all of them were

    bool isActive() const noexcept  { return active; }
    bool isHeld() const noexcept    { return active && held && ! isDying(); }
    bool isDying() const noexcept   { return motion().dying >= 0.0; }
    bool isSilent() const noexcept  { return silent; }  // over the whole chunk
    /** Nothing more will come from the envelope. */
    bool isOver() const noexcept;
    int getNote() const noexcept    { return note; }
    int getSlot() const noexcept    { return slot; }
    std::int64_t getNumber() const noexcept { return number; }
    float getLevel() const noexcept { return ampNow; }
    float getLevelAt (int sample) const noexcept { return ampAt (sample); }    // of the chunk that has been planned
    double getPitch() const noexcept { return motion().pitch; }
    const Motion& motion() const noexcept { return motions[(size_t) current]; }
    const Motion& planned() const noexcept { return motions[(size_t) (1 - current)]; }

    /** The next piece: from where the last one ended to sample `end` of the chunk. */
    const Flow& getNow() const noexcept { return now; }
    const Flow& moveOn (int end) noexcept;              // returns the end of the piece ...
    void arrive (int end) noexcept;                     // ... and this makes it the start of the next
    /** scratch.out x the amp envelope onto the bus: base samples start..end of the chunk. */
    void addTo (float* left, float* right, const Scratch&, int start, int end, int factor) const noexcept;
    std::uint32_t seed = 1;
    float tailPeak = 1.0f;                              // of the last piece, for recordings that have run out

private:
    double rate = 48000.0;
    std::array<Motion, 2> motions;
    int current = 0;
    Flow from, to, now, next;
    std::array<float, kNumKnots + 1> amp {};
    float ampNow = 0.0f;
    bool active = false, held = false, silent = true;
    int note = 60, slot = -1, slot0 = 0;                // slot0: the one it began with, for the map
    float velocity = 0.8f, side = 0.0f, random = 0.0f;
    std::int64_t number = 0;
    Values values {}, valuesRight {};                   // the second only where Wiring::apart.voices
    struct Heard { SourceValues sources, swing; std::array<float, kNumLfos> right; } lfosBefore {};     // when they began again

    void fill (const Frame&, Motion&) const noexcept;       // the sources that are simply there
    void move (const Frame&, int n, Motion&, float* knots) noexcept;
    void read (const Frame&, int n, Motion&, Flow&) noexcept;
    float ampAt (int sample) const noexcept;
};

} // namespace stsynth
