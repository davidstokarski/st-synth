#pragma once
#include "Settings.h"

/*  What the sources really play, for the pictures.

    For each source the sound of ONE voice, the one that leads there: the middle of left and right as it leaves the source, with its
    level, pan, place on the blend map and the voice's amp envelope and velocity, before filters and effects. Beside it the power of ALL
    voices in that source, the pitch the leading one is meant to play at, and the grains that sound.

    The voice that leads is the one effects follow, the newest that is held: a short note over a held bass takes the picture only for as
    long as it lasts. In a source that plays a spectrum it is the lowest that is about as loud as the others: its partials reach furthest,
    so a chord never shows fewer than its lowest note alone.

    It is handed over in cells of kCell samples at 25 to 50 kHz (the host's rate, halved until it is there). A cell begins where the last
    one ended, silence included, as long as the host calls and something, if only an echo, is to be heard; in between nothing is written.

    Threads: the audio thread writes, anybody reads, nobody waits. Everything shared is an atomic of its own, so there are no data races;
    what could go wrong is a reader that is overtaken and gets half of an old cell and half of a new one. The writer therefore announces a
    cell (`begun`) before it touches it and says so (`written`) when it is done. A reader copies and then looks at `begun`: if any value it
    has copied came from a later cell, the fences make sure that it sees the announcement of that cell too, and throws the copy away.
    The grains are one list per source that is written over and over: their `version` is odd while that happens. */

namespace stsynth
{

struct Flow;
struct Scratch;
class Voice;
class VoiceSound;

struct SoundingGrain
{
    float place = 0.0f, loudness = 0.0f;                // 0..1: where it reads in the recording, how loud it is now
    float seconds = 0.0f, pan = 0.0f;                   // how long it lasts, -1..1
    std::uint32_t id = 0;                               // the same for all its life; the grains of a voice are counted
};

class SourceTap
{
public:
    static constexpr int kCell = 32;                    // samples
    static constexpr int kCells = 512;                  // that are kept: at least 0.32 s
    static constexpr int kMaxGrains = 64;

    // ---- whoever looks -------------------------------------------------------------------------------------------
    /** As long as one of these lives (one per window) the audio thread writes. */
    class Watch
    {
    public:
        explicit Watch (SourceTap& t) noexcept : tap (t) { tap.watchers.fetch_add (1, std::memory_order_relaxed); }
        ~Watch() { tap.watchers.fetch_sub (1, std::memory_order_relaxed); }
        Watch (const Watch&) = delete;
        Watch& operator= (const Watch&) = delete;
    private:
        SourceTap& tap;
    };
    struct Cell
    {
        std::array<float, (size_t) kCell> sound;        // full scale = 1
        float power;                                    // of all voices: mean square, the mean of left and right
        float hz;                                       // of the voice that leads, at the end of the cell; the last one known while none does
        std::uint32_t note;                             // another number whenever another voice takes the lead (each note is one); 0 = none
    };
    /** Where the voice that leads reads: its slot in Feedback::voices (-1 = none) and what modulation makes of these settings for it, 0..1. */
    struct Reading { int slot = -1; float position = 0.0f, spray = 0.0f, warp1 = 0.0f, warp2 = 0.0f; };
    /** Samples per second in the cells. */
    double getRate() const noexcept         { return rate.load (std::memory_order_relaxed); }
    /** Cells since the beginning; the last kCells of them can be read. */
    std::uint64_t getWritten() const noexcept { return written.load (std::memory_order_acquire); }
    /** Copies cells `from` .. `from + count` - 1. False: they are not (or no longer) there, or have been overwritten meanwhile. */
    bool read (int source, std::uint64_t from, int count, Cell* out) const noexcept;
    /** False: the engine is silent or the host has stopped calling. No cells come then. */
    bool isRunning() const noexcept         { return running.load (std::memory_order_relaxed); }
    /** The grains of all voices in no particular order; loudness = window x gain of the voice in this source (0..1). When there are more
        than kMaxGrains, each voice shows some of its own, the same ones for as long as they live. -1: ask again, they were just being written. */
    int readGrains (int source, SoundingGrain* out) const noexcept;
    /** Its parts may be of two blocks that follow each other. */
    Reading getReading (int source) const noexcept;

    // ---- the engine ----------------------------------------------------------------------------------------------
    /** Not while the audio thread is at work. */
    void prepare (double hostRate) noexcept;
    /** Once per block: whether anybody looks. */
    bool open() noexcept;
    /** What was heard until now has nothing to do with what comes. */
    void forget() noexcept;
    /** Before a piece: which voices lead. `held`: number of the one that effects follow, -1 = none. */
    void choose (const Settings&, const Voice*, int numVoices, std::int64_t held) noexcept;
    /** Number of the voice that leads in a source, -1 = none. */
    std::int64_t getLeader (int source) const noexcept { return leader[(size_t) source]; }
    /** A piece of a voice, from sample `start` to `end` of the chunk, just rendered into the Scratch on the way from `a` to `b`. */
    void add (const Settings&, const Voice&, const Scratch&, const Flow& a, const Flow& b, int start, int end, int factor) noexcept;
    /** All voices of the piece have been added: `length` samples of the host. */
    void advance (int length, int factor) noexcept;
    void setReading (int source, const Reading&) noexcept;
    /** After every block that is not silent. */
    void takeGrains (const Settings&, const Voice*, const VoiceSound*, int numVoices, int blockSize) noexcept;
    /** Any thread. */
    void showSilence() noexcept             { running.store (false, std::memory_order_relaxed); }

private:
    static constexpr int kMostTaps = 256, kReach = 16;  // the filter reaches over kReach samples of what comes out
    template <typename T, size_t n> using Atomics = std::array<std::atomic<T>, n>;

    struct Slot
    {
        std::array<Atomics<float, (size_t) kCell>, kNumSources> sound {};
        Atomics<float, kNumSources> power {}, hz {};
        Atomics<std::uint32_t, kNumSources> note {};
    };
    std::array<Slot, (size_t) kCells> slots;
    std::atomic<std::uint64_t> begun { 0 }, written { 0 };
    struct Grains
    {
        std::atomic<std::uint32_t> version { 0 };
        std::atomic<int> count { 0 };
        Atomics<float, (size_t) kMaxGrains> place {}, loudness {}, seconds {}, pan {};
        Atomics<std::uint32_t, (size_t) kMaxGrains> id {};
    };
    std::array<Grains, kNumSources> grains;
    struct Place { std::atomic<int> slot { -1 }; std::atomic<float> position { 0.0f }, spray { 0.0f }, warp1 { 0.0f }, warp2 { 0.0f }; };
    std::array<Place, kNumSources> readings;
    std::atomic<int> watchers { 0 };
    std::atomic<bool> running { false };
    std::atomic<double> rate { 48000.0 };

    // ---- from here on the audio thread's own
    /** The way down from an oversampled rate: every how many samples one is taken, and the filter in front of that. */
    struct Way { int every = 1, taps = 1; std::array<float, (size_t) kMostTaps> h {}; };
    std::array<Way, 3> ways;
    std::array<std::array<float, (size_t) (kMostTaps + kMaxChunk)>, kNumSources> past {};
    std::array<int, kNumSources> ringing {};            // samples until the filter has forgotten the last sound
    int wayNow = 0, phase = 0;                          // samples since one was taken

    std::array<std::array<float, (size_t) kMaxChunk>, kNumSources> lead {};         // of the piece that is being rendered
    std::array<bool, kNumSources> leadHeard {};
    std::array<float, kNumSources> energy {}, hz {};
    std::array<std::int64_t, kNumSources> leader { -1, -1, -1, -1 };
    std::array<std::uint32_t, kNumSources> note {};
    std::uint32_t notes = 0;
    std::int64_t lowestLeads = -1;                      // of the sources that play a spectrum

    std::array<std::array<float, (size_t) kCell>, kNumSources> cell {};             // the one that is being filled
    std::array<float, kNumSources> cellPower {};
    int filled = 0;
    bool wasWatched = false;
    int sinceGrains = 0, grainsEvery = 192;
    std::array<int, kNumSources> grainsShown {};

    void hand() noexcept;
    void putGrains (int source, const SoundingGrain*, int count) noexcept;
};

} // namespace stsynth
