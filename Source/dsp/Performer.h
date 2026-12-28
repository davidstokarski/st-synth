#pragma once
#include "Settings.h"
#include <bit>

/*  From the keys to the notes that sound: holding to a scale, chord keys and one-finger chords, strumming, the arpeggiator, clips and
    the sustain pedal. Real-time safe, no allocation. */

namespace stsynth
{

struct NoteEvent
{
    int offset = 0;                 // sample in the block
    bool on = false;
    int note = 60;                  // 0..127
    float velocity = 0.0f;          // 0..1, before the velocity curve
};

/** A chord pad of the window going down or up. It travels among the keys, so that their order stays what it was, as a system message:
    the processor lets none of a host's in. */
struct PadMessage
{
    static constexpr int size = 5;
    std::array<std::uint8_t, size> bytes;
    /** velocity 1..127, 0 = up */
    PadMessage (int pad, int velocity) noexcept : bytes { 0xf0, 0x7d, (std::uint8_t) (pad & 7), (std::uint8_t) (velocity & 127), 0xf7 } {}
    static bool is (const std::uint8_t* data, int numBytes) noexcept { return numBytes == size && data[0] == 0xf0 && data[1] == 0x7d; }
};

/*  Order:  key -> clip (transposed by the key; while a clip is on, a held key plays the clip) -> hold to scale -> chords -> arp or strum -> pedal.

    Chords:  * one finger (ch_one): every key becomes the chord theory::diatonic() (followScale) or the fixed shape of the selected colour.
             * chord keys: the patch's chords lie on the white keys from C1 (36, 38, 40, 41, 43, 45, 47, 48); those keys play them while
               ch_keys or ch_one is on. Voicing is theory::voice() with the lowest note at or above C2 (48).
             * a pad pressed in the window (PadMessage) plays its chord whatever the keys do.
             With one finger the bass lies on the key itself, so every octave has chords of its own.
             A chord ends with its key. A note two chords share is struck by both and keeps sounding until both have gone.
    Strum:   notes follow each other over st_time in st_order; lean < 0 bunches them at the start, > 0 at the end; loose scatters the times a
             little; slope makes later notes softer (< 0) or louder (> 0). repeat strums again on every arp division while held.
             Only chords are strummed; single keys sound at once.
    Arp:     steps on the song's grid (Transport), gate, swing on every second step, octaves; `chord` plays all notes together. A key
             that comes a moment after a step (at most 0.12 quarter notes) still plays it. The pedal holds what the arp has played.
    Clip:    runs with the song, whenever the key comes; notes under way sound with the key. Velocity: the note's, down to half with a soft key.
    Grid:    while the song stands still there is none to keep to: the first key begins one, so the arp sounds at once and a clip starts
             at its beginning.
    Changes under held keys (arp, clip or slot on or off): what is held plays on in the new way. Chord settings: at the next strike. */
class Performer
{
public:
    static constexpr int kMaxEvents = 1024;

    void prepare (double sampleRate) noexcept;
    void reset() noexcept;
    /** A key or controller at `offset` of the coming block. Handles note on/off, sustain (64), all notes off (123), all sound off (120). */
    void handle (const juce::MidiMessage&, int offset) noexcept;
    /** Pad `index` of the patch goes down, or up (velocity 0). */
    void handlePad (int index, int velocity, int offset) noexcept;
    /** Works out the block; events come sorted by offset, note offs before note ons at the same place. */
    void process (int numSamples, const Settings&, const Transport&) noexcept;
    const NoteEvent* begin() const noexcept { return events.data(); }
    const NoteEvent* end() const noexcept { return events.data() + numEvents; }
    bool isIdle() const noexcept;                       // nothing held, nothing scheduled

    // ---- pictures (any thread) --------------------------------------------------------------------------------
    bool isKeyDown (int note) const noexcept { return (keysDown[(size_t) (note >> 5)].load (std::memory_order_relaxed) >> (note & 31)) & 1u; }
    /** Notes sent to the engine that have not ended yet. */
    bool isSounding (int note) const noexcept { return (soundingBits[(size_t) (note >> 5)].load (std::memory_order_relaxed) >> (note & 31)) & 1u; }
    /** Which chord key played last (-1 none), and the chord that sounds or sounded last as root, bass, mask. */
    int getChordKey() const noexcept { return chordKey.load (std::memory_order_relaxed); }
    Chord getChord() const noexcept { const auto v = chordBits.load (std::memory_order_relaxed); return { (int) (v & 15u), (int) ((v >> 4) & 15u), (std::uint16_t) (v >> 8) }; }
    /** Whether that chord was strummed: keys played by hand and the arp are not. */
    bool isStrummed() const noexcept { return (chordBits.load (std::memory_order_relaxed) >> 31) != 0; }
    /** The notes that chord is played with, lowest first, at most theory::kMaxChordNotes; returns how many. */
    int getVoicing (int* notes) const noexcept;
    /** Place in the clip in quarter notes, or -1. */
    float getClipBeat() const noexcept { return clipBeat.load (std::memory_order_relaxed); }
    /** This key is down because its pad was pressed in the window. */
    bool isPadDown (int note) const noexcept { return (padsDown.load (std::memory_order_relaxed) >> chordKeyAt (note)) & 1u; }
    /** The key that chord key `index` lies on, and back (kMaxChords: none). */
    static int chordKeyNote (int index) noexcept { static constexpr int k[kMaxChords] = { 36, 38, 40, 41, 43, 45, 47, 48 }; return k[juce::jlimit (0, kMaxChords - 1, index)]; }
    static int chordKeyAt (int note) noexcept { int i = 0; while (i < kMaxChords && chordKeyNote (i) != note) ++i; return i; }

private:
    std::array<NoteEvent, kMaxEvents> events;
    int numEvents = 0;
    std::array<std::atomic<std::uint32_t>, 4> keysDown {}, soundingBits {}, voicingBits {};
    std::atomic<std::uint32_t> padsDown { 0 };                  // one bit for each pad
    std::atomic<int> chordKey { -1 };
    std::atomic<std::uint32_t> chordBits { 0 };
    std::atomic<float> clipBeat { -1.0f };
    double sampleRate = 48000.0;

    struct Input { int offset; std::uint8_t status, data1, data2; };
    static constexpr std::uint8_t kKeyOn = 0x90, kPadOn = 0x91, kKeyOff = 0x80, kControl = 0xb0;     // Input::status
    std::array<Input, 512> inputs {};
    int numInputs = 0;
    bool lostInput = false;                                     // more came than fit: everything is let go

    /** 128 bits, one per note. */
    struct NoteSet
    {
        std::uint64_t w[2] {};
        void add (int n) noexcept { w[n >> 6] |= std::uint64_t (1) << (n & 63); }
        void remove (int n) noexcept { w[n >> 6] &= ~(std::uint64_t (1) << (n & 63)); }
        bool has (int n) const noexcept { return (w[n >> 6] >> (n & 63)) & 1u; }
        bool any() const noexcept { return (w[0] | w[1]) != 0; }
        int size() const noexcept { return std::popcount (w[0]) + std::popcount (w[1]); }
        /** The first one at or above n, or 128. */
        int next (int n) const noexcept
        {
            for (int k = n >> 6; k < 2; ++k, n = k << 6) if (const auto v = w[k] >> (n & 63)) return n + std::countr_zero (v);
            return 128;
        }
        void clear() noexcept { w[0] = w[1] = 0; }
        void add (const NoteSet& o) noexcept { w[0] |= o.w[0]; w[1] |= o.w[1]; }
    };

    /** A key, or a note of a clip a key plays, with the notes it stands for. It remembers what it started, so whatever the settings
        have become meanwhile, exactly that ends with it. */
    struct Press
    {
        int key = 0, note = 60;
        float velocity = 0.0f;
        std::uint32_t order = 0, harmony = 0;
        bool fromClip = false, isNew = false;
        double end = 0.0, struck = 0.0;                         // song beats: where a clip's note ends; the last strum
        Chord chord;                                            // empty: a single note
        int numNotes = 0, numHeld = 0, numPending = 0;
        std::array<std::int8_t, theory::kMaxChordNotes> notes {}, held {};
        struct Pending { std::int64_t at; float velocity; std::int8_t note; };
        std::array<Pending, theory::kMaxChordNotes> pending {};
    };
    static constexpr int kMaxPresses = 128;                     // either one for each key or, while a clip is on, its notes
    std::array<Press, kMaxPresses> presses {};
    int numPresses = 0;
    std::uint32_t nextOrder = 1;

    // keys
    NoteSet down;
    std::array<float, 128> keyVelocity {};
    std::array<std::uint32_t, 128> keyOrder {};
    bool pedal = false;

    // time: samples since reset, and the song's grid in this block
    std::int64_t blockStart = 0;
    double beat0 = 0.0, beatsPerSample = 0.0, expectedBeat = 0.0;
    bool songStands = false;
    double ownGrid = 0.0;                                       // while it does: quarter notes that ours is ahead of the transport's
    double clipDone = 0.0, stepDone = 0.0;                      // up to here the song has been worked through
    bool hasClock = false;

    // the settings of the last block, to see what has changed
    bool hadSettings = false, arpWasOn = false, clipWasOn = false;
    int clipWas = 0;
    struct Harmony
    {
        bool oneFinger = false, follow = true, hold = false, keysOn = false;
        int size = 7, inversion = 0, doubling = 0, key = 0, scale = 0, numChords = 0;
        std::uint32_t spread = 0;                               // the float's bits: only equal or not matters
        std::array<Chord, kMaxChords> chords {};
        bool operator== (const Harmony&) const = default;
    } harmony;
    std::uint32_t harmonyVersion = 1;

    // arpeggiator
    NoteSet arpNotes;
    std::array<double, 128> arpEnd {};
    int arpIndex = 0, arpLast = -1, arpShift = 0;
    bool arpWaits = false;                                      // keys have come, no step has played them yet
    double arpStepAt = 0.0, arpStepEnd = 0.0;                   // the last step, in song beats

    // what goes out: how many hold each note, and what the engine has been told
    std::array<std::uint16_t, 128> holders {};
    std::array<float, 128> strikeVelocity {};
    NoteSet sent, struck, touched, cut, tail, owed;
    std::int64_t tailAt = 0;                                    // notes that ended where they began last one sample
    std::uint32_t random = 1;

    double beatAt (int sample) const noexcept;
    int sampleOf (double beat, int from, int numSamples) const noexcept;
    float nextRandom() noexcept;

    bool startClock (const Settings&, const Transport&) noexcept;
    bool applyChanges (const Settings&, bool jumped) noexcept;
    int nextInstant (int from, int numSamples, int input, const Settings&) const noexcept;
    void runInstant (int sample, bool last, int& input, const Settings&) noexcept;
    void keyDown (int note, float velocity, bool isPad, const Settings&) noexcept;
    void beginGrid() noexcept;
    void keyUp (int note) noexcept;
    void letGo() noexcept;

    void begin (int key, int note, float velocity, bool fromClip, double end, const Settings&) noexcept;
    void finish (int press) noexcept;
    void finishAll() noexcept;
    void pressAgain (const Settings&) noexcept;
    void strikeFor (Press&, int note, float velocity) noexcept;
    void showChord (const Press&, const Settings&) noexcept;
    void workOut (Press&, const Settings&) noexcept;
    void strum (Press&, const Settings&, bool again) noexcept;
    void playClipUnderWay (int key, const Settings&) noexcept;

    void playStep (std::int64_t step, bool late, const Settings&) noexcept;
    void joinStep (const Settings&) noexcept;
    void strikeArp (int note, float velocity, double end) noexcept;
    void stopArp() noexcept;

    void strike (int note, float velocity) noexcept;
    void drop (int note) noexcept;
    void flush (int sample) noexcept;

    std::int64_t instant = 0;                                   // blockStart + the sample being worked out
    double instantBeat = 0.0;
};

} // namespace stsynth
