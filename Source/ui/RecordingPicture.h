#pragma once
#include "SpectrumPicture.h"

/*  The picture of a recording, for a source that plays it as it is and for one that plays grains of it.

    In silence: its outline, what of it is played, and a cloud of circles as large and as many as the settings make the grains.

    While the source sounds, the outline is lit and swells where it is read, as much as is heard from there. The circles are the grains that
    sound: across, where each of them reads; as large as it is long and loud; their height only tells them apart. From the place where a
    note reads, its loudness runs along the outline to both sides, weaker with the distance: what one sees further away was heard a moment
    earlier (Presence::kWay seconds from one end to the other). A place that a note has passed glows for a moment. */

namespace stsynth
{

/** A recording as an outline above and below the middle, 0..1 of its loudest place. */
struct Waveform
{
    std::vector<float> up, down;
    void read (const SampleData&, int points);
};

class RecordingPicture
{
public:
    using Kind = SourceDisplay::Kind;
    RecordingPicture (Kind, int source);
    ~RecordingPicture();

    struct Grains { float position, spray, size; int count; };      // 0..1, 0..1, ms
    struct Places
    {
        float position, end, loopFrom, loopTo;                      // 0..1
        bool looped;
        int newest;                                                 // of `at`, -1 = none
        std::array<float, kMaxVoices> at;                           // where notes read, below 0 = none
        float set = 0.0f;                                           // where the setting has them begin; `position` is where the last one did
    };
    struct Colours { juce::Colour source, mark; };

    /** It is another recording from now on. */
    void forget();
    /** For a picture that has not been drawn for a while, or shows something else from now on. */
    void rest() noexcept;
    const Presence& getPresence() const noexcept { return presence; }
    bool isMoving() const noexcept { return presence.isMoving() || gathered < 1.0f; }

    /** What only the recording changes. */
    void paintStill (juce::Graphics&, const SampleData&, float w, float h, juce::Colour);

    /** Once per frame, after LiveSound::update(), and then one of the two updates. */
    void follow (const LiveSound& s, double dt) noexcept { presence.update (s, dt); }
    void updateGrains (const LiveSound&, const SampleData&, double dt);
    void paintGrains (juce::Graphics&, const SampleData&, const Grains&, const LiveSound&, float w, float h, Colours);

    /** `level`: of each voice, envelope and velocity. */
    void updatePlaces (const LiveSound&, const SampleData&, const Places&, const std::array<float, kMaxVoices>& level, double dt);
    void paintPlaces (juce::Graphics&, const SampleData&, const Places&, float w, float h, Colours);

    struct Circle { float x, y, radius, strength; std::uint32_t id; };
    /** A grain as it is drawn, in a display of w x h. Strength 0: it is left out. */
    Circle circleOf (const SoundingGrain&, const Grains&, float w, float h) const noexcept;
    /** How bright the outline is there, 0..1. */
    float getLight (float place) const noexcept;

private:
    const Kind kind;
    Waveform wave;
    class Cloud;
    std::unique_ptr<Cloud> cloud;
    Presence presence;
    LiveCanvas canvas;
    float gathered = 0.0f;                          // how much of the cloud is there: none while grains sound
    float crowd = 1.0f;                             // smaller, the more grains sound at once
    float share = 1.0f;                             // of the grains that are drawn: on a card they would be too many and too small
    std::vector<float> lit, trail;                  // along the outline: lit now; what notes have left behind
    std::array<float, kMaxVoices> before {}, voiced {};         // of the voices: where they were, how loud they are now
    std::array<double, kMaxVoices> since {};                    // seconds since they began
    std::uint32_t note = 0;                                     // LiveSound::getNote() of the last frame

    int points() const noexcept { return kind == Kind::large ? 170 : kind == Kind::card ? 70 : 60; }
    juce::Rectangle<float> placeOfWave (float w, float h) const noexcept;
    void read (const SampleData&);
    void shine (float place, float amount, float reach) noexcept;
    void paintWave (juce::Graphics&, juce::Rectangle<float>, juce::Colour, bool live) const;
    void paintSpray (juce::Graphics&, const Grains&, float w, float h, Colours) const;
    void paintScan (juce::Graphics&, const Grains&, float w, float h, Colours) const;
    void paintRange (juce::Graphics&, const Places&, float w, float h, Colours) const;
    float above() const noexcept { return kind == Kind::strip ? 15.0f : 0.0f; }         // the name stands there
};

} // namespace stsynth
