#pragma once
#include "FxParts.h"

namespace stsynth::fx
{
struct Kind;

/*  The room that the reverb puts a sound into: ten kinds of it (ReverbType), wet only, at a rate between 44.1 and 70 kHz.

        in ─► pre-delay ─► reflections (taps, darker the later) ───────────────────────────► + ─► tone, sides ─► out
                  │                 └──────────┐                                             ▲
                  └────────────────────────────┴─► diffuser ──► 16 lines ────────────────────┤
                                                       ▲          │  ▲ mixing, allpass,      │
                                                       │          ▼  │ four bands of decay   │
                                              Halo: an octave up ◄┴──┴───────────────────────┘

    The diffuser takes the sound through three steps of 16 delays that are mixed with each other: some 4000 echoes with no colour of
    their own, so that the tail starts smooth and swells as slowly as its spans are long. The lines let it ring: what comes out of each
    goes back into all of them. How long each band rings is worked out from the decay, exactly for 1 kHz; the air takes the highs of a
    long tail sooner than those of a short one. The lines and what is heard of each move slowly, irregularly and independently.
    The lines' lengths glide to another size; whatever comes before them changes over from one set of delays to the next.

    Another kind starts in a second room while the first rings out. */
class Space
{
public:
    struct Wish
    {
        int kind = 3;                                           // ReverbType
        float decay = 2.5f, size = 0.6f, predelay = 0.0f, tone = 0.0f;      // s, 0..1, s, -1..1
        bool same (const Wish& o) const noexcept
        {
            return kind == o.kind && juce::exactlyEqual (decay, o.decay) && juce::exactlyEqual (size, o.size) && juce::exactlyEqual (predelay, o.predelay) && juce::exactlyEqual (tone, o.tone);
        }
    };
    Space();
    ~Space();
    /** cellSeconds: from one run() to the next. */
    void prepare (double rate, double cellSeconds);
    void reset() noexcept;
    /** `jump`: nothing sounds yet, take it over at once. */
    void aim (const Wish&, bool jump) noexcept;
    /** One cell: n samples, a multiple of four, at most kCell. */
    void run (const float* inL, const float* inR, float* outL, float* outR, int n) noexcept;
    /** Nothing goes in and nothing rings any more. */
    bool isSilent() const noexcept { return silent; }
    /** Seconds by which the largest room of this kind sounds longer than its decay says: until its tail has built up. */
    static double onset (int kind) noexcept;

private:
    struct Room;
    struct Shared;
    std::unique_ptr<Shared> shared;                             // the sound that goes in
    std::array<std::unique_ptr<Room>, 2> rooms;
    size_t current = 0;
    Wish wish;
    float logDecay = 0.0f, size = 0.0f, tone = 0.0f;            // on their way
    double rate = 48000.0, cell = 0.0;
    int quietIn = 0, quietOut = 0;                              // samples
    bool silent = true, untouched = false;                      // nothing has gone in since it took over everything at once
};

} // namespace stsynth::fx
