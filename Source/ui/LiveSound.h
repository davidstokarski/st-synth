#pragma once
#include "../dsp/Content.h"
#include "../dsp/SourceTap.h"

/*  What a source plays, ready for a picture. One object per display; message thread; update() once per frame, then read.

    Everything is a function of age: 0 = now, up to kReach seconds back, continuous in between (kSteps moments a second are worked out
    from the sound itself, however seldom frames come). "Now" is a clock of its own that runs evenly behind the last block the host has
    asked for, so that large blocks do not make the past move in jerks. Reading allocates nothing and may be done as often as one likes.

    Loudness is that of the whole source, all voices together: LiveSound::scale turns dBFS (rms) into 0..1. It rises at once and falls
    no faster than kFall. The shape, partials, pitch and travel are those of the voice that leads (SourceTap). When a source falls silent
    all of its past fades within kRest seconds; then isMoving() is false, everything reads 0 and the resting picture is the right one. */

namespace stsynth
{

class LiveSound
{
public:
    static constexpr int kPoints = 128;                 // of a cycle, from phase 0; one more closes it
    static constexpr int kPartials = Spectrum::kPartials;
    static constexpr double kReach = 1.2;               // seconds that can be looked back
    static constexpr int kSteps = 60;                   // moments per second
    static constexpr double kRest = 0.4, kFall = 0.08;  // seconds until all is still; seconds in which the loudness falls to 1/e at most
    static constexpr double kPace = 1.3;                // turns a second that getTravel() makes for an A4

    /** What of it is worked out; the loudness always is. */
    enum Wish : unsigned { cycles = 1, partials = 2, grains = 4 };

    LiveSound (const SourceTap&, int source, unsigned wishes);
    ~LiveSound();
    void setWishes (unsigned) noexcept;

    /** Once per frame, `dt` in seconds. True: the picture has to be drawn (also once more when everything has come to rest). */
    bool update (double dt) noexcept;
    /** False: silence, and the last of it has faded. Nothing is to be drawn but the resting picture. */
    bool isMoving() const noexcept { return moving; }
    /** Forgets everything at once: for a display that comes back into view after it has not been updated for a while. If something sounds,
        the next update() knows the last 0.3 s of it. */
    void reset() noexcept;

    // ---- loudness
    /** Mean square -> 0..1: 0 at -60 dBFS rms and below, 1 at -3 dBFS (a sine at full scale) and above, the square of a straight line in dB
        in between. Under a chord half of the sources in the factory presets reach -18 dBFS (0.54), a quarter -14 (0.65), a few -6 (0.90). */
    static float scale (float meanSquare) noexcept;
    /** The way back: loudness -> mean square. */
    static float powerOf (float loudness) noexcept;
    float getLoudness (double age = 0.0) const noexcept;

    // ---- the cycle (Wish::cycles)
    /** kPoints + 1 values of -1..1, the highest or lowest at 1. It stands still as long as the sound does. Before the first cycle has been
        heard: the reference, or a sine. */
    void readCycle (double age, float* out) const noexcept;
    /** Peak of that cycle as it is heard, full scale = 1. */
    float getPeak (double age = 0.0) const noexcept;
    /** One cycle (`count` points, without the first one again at the end) the sound shall lie on as well as it can, such as that of the
        resting picture: decides where a cycle begins. Null = none: it begins where the fundamental rises through 0. */
    void setReference (const float* points, int count) noexcept;
    /** How much of the cycle holds still: 1 = every period is like the one before; near 0 = noise, or no pitch that is known. Of the rest
        only the strength of each harmonic is that of the sound (of all there is around it, a band as wide as the pitch); its phase is that
        of the reference, so that nothing flickers. */
    float getSteadiness() const noexcept { return steadiness; }

    // ---- partials (Wish::partials)
    /** kPartials values: amplitude of partial k + 1 (a band as wide as the pitch around it) as part of the whole; the squares of all add up
        to 1 at most. For a spectrum these are the values of Spectrum::frame(). */
    void readPartials (double age, float* out) const noexcept;

    // ---- the voice that leads
    float getHz() const noexcept { return hz; }
    std::uint32_t getNote() const noexcept { return note; }                 // another one for each note
    /** How far a wave of the leading voice has come since the source began to sound, in slow motion: in cycles, without wrapping. Two octaves
        up it runs twice as fast. In proportion to the pitch a bass would stand still, or a high note would seem to run backwards. */
    double getTravel (double age = 0.0) const noexcept;

    // ---- grains (Wish::grains)
    /** All that sound, at most kMostGrains. Loudness 0..1: the square root of window x gain of the voice, which goes with the scale above; it
        falls softly even when a grain is gone sooner than one can see. The low 16 bits of the ids count the grains of a voice one by one:
        times 0.618 and without the whole part they are evenly spread. */
    static constexpr int kMostGrains = 96;
    const SoundingGrain* getGrains() const noexcept { return grainList.data(); }
    int getNumGrains() const noexcept { return numGrains; }

private:
    const SourceTap& tap;
    const int source;
    unsigned wishes;
    bool moving = false;
    float hz = 0.0f, steadiness = 1.0f;
    std::uint32_t note = 0;

    struct Moment
    {
        double time = 0.0, travel = 0.0;
        float loudness = 0.0f, peak = 0.0f;
        std::array<float, (size_t) kPoints + 1> cycle {};
        std::array<float, (size_t) kPartials> power {};         // squares of what is read
    };
    static constexpr int kMoments = (int) (kReach * kSteps) + 3;
    std::vector<Moment> past;                                   // a ring; newest at `newest`
    int newest = 0;
    Moment now;
    /** The moments around an age and how far it lies between them. */
    struct Between { const Moment *a, *b; float t; };
    Between at (double age) const noexcept;
    const Moment& back (int k) const noexcept { return past[(size_t) ((newest - k + kMoments) % kMoments)]; }

    // ---- the sound, copied from the tap
    static constexpr int kKept = 2 * SourceTap::kCells;
    std::vector<SourceTap::Cell> incoming;
    std::vector<float> sound;                                   // [kKept * kCell]
    struct Info { float power, hz; std::uint32_t note; };
    std::vector<Info> cells;                                    // [kKept]
    std::uint64_t base = 0, seen = 0, valid = 0;                // cells: the first one kept, those read so far, the first one of what sounds now
    double rate = 0.0;                                          // samples per second in there
    double clock = 0.0;                                         // in samples: what is shown now
    double spare = 0.0;                                         // seconds it has lately been behind the sound at the least
    double time = 0.0;                                          // seconds since the beginning
    double silentFor = 0.0;
    bool wasRunning = false;

    void take() noexcept;
    void look (Moment&, double position, bool keep) noexcept;
    float powerAt (double position) const noexcept;
    void clear() noexcept;
    void takeGrains (double dt) noexcept;

    // ---- the work on a cycle
    struct Tools;
    std::unique_ptr<Tools> tools;
    /** The last `periods` periods before a position, evenly spread over n points. */
    void unroll (int endCell, double end, double periods, float* out, int n) const noexcept;
    double phaseBetween (double from, double to) const noexcept;        // vibrations
    double travelBetween (double from, double to) const noexcept;
    template <typename PerSecond> double sumBetween (double from, double to, PerSecond&&) const noexcept;
    void findCycle (Moment&, const Moment& before, double position, int cell, int available, bool keep) noexcept;
    void findPartials (Moment&, const Moment& before, double position, int cell, int available, bool keep) noexcept;
    std::uint32_t cycleNote = 0, partialNote = 0;               // of the last ones that were found
    double cyclePosition = 0.0, turned = 0.0;                   // of the last cycle that was kept: where it ended, and by how much it was turned

    std::array<SoundingGrain, (size_t) kMostGrains> grainList {};
    int numGrains = 0;
};

} // namespace stsynth
