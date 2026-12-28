#pragma once
#include "../Params.h"

/*  Notes, scales and chords. Pure functions, no allocation in those marked "audio": used by the Performer and by the pictures. */

namespace stsynth
{

/** A chord as pitch classes: which of the twelve sound (bit 0 = C), the root and the lowest one ("C/E": root C, bass E). */
struct Chord
{
    int root = 0, bass = 0;
    std::uint16_t mask = 0;
    bool isEmpty() const noexcept { return mask == 0; }
    bool has (int pc) const noexcept { return (mask >> (((pc % 12) + 12) % 12)) & 1; }
    bool operator== (const Chord&) const = default;
};

namespace theory
{
    constexpr int kMaxChordNotes = 8;

    /** "C", "C#" ... or with flats when the key asks for them. */
    juce::String pitchName (int pitchClass, bool flats = false);
    /** Middle C (60) is C3. */
    juce::String noteName (int midiNote, bool flats = false);
    bool prefersFlats (int key, int scale) noexcept;

    /** Bits of a scale relative to its root (index = the "scale" parameter). (audio) */
    std::uint16_t scaleMask (int scale) noexcept;
    /** The nearest note of the scale; ties go down. (audio) */
    int snapToScale (int note, int key, int scale) noexcept;
    /** The chord a single key stands for: thirds stacked in the scale from the (snapped) note. size = 3, 7, 9 or 11. (audio) */
    Chord diatonic (int note, int key, int scale, int size) noexcept;
    /** The same shape on another root. (audio) */
    Chord transposed (const Chord&, int semitones) noexcept;

    /** Notes of a chord, low to high, at most kMaxChordNotes; returns how many. `lowest`: the bass goes to its first place at or above it.
        spread 0..1 opens the voicing (0 = close; 1 = tenths and drop voicings over about two octaves), inversion 0..5 lifts the lowest notes
        one by one, doubling 0 none, 1 bass an octave down, 2 top an octave up, 3 both. (audio) */
    int voice (const Chord&, int lowest, float spread, int inversion, int doubling, int* notes) noexcept;

    /** "Am7", "Fmaj9", "C/E", "E7#9"; a mask that is no known chord gets its closest name with what was added. */
    juce::String chordName (const Chord&, bool flats = false);
    /** What it is in a key: "A minor, i7". */
    juce::String chordDetail (const Chord&, int key, int scale);
    /** Finds root and name for notes that are held: the best reading of `mask` with `bass` lowest. (audio) */
    Chord analyse (std::uint16_t mask, int bass) noexcept;
    /** Three chords that go on well from `current` in the key (functional harmony, voice leading), in the chord size asked for. */
    std::array<Chord, 3> suggest (const Chord& current, int key, int scale, int size);
}

} // namespace stsynth
