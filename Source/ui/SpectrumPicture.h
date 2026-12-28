#pragma once
#include "LiveCanvas.h"
#include "Panels.h"
#include "Presence.h"

/*  The picture of a spectrum: its partials as bars, the loudest one of all frames as high as there is room. In silence they are those of
    the frame that is read, and behind them stand the frames that come next.

    While the source sounds light stands in the bars: the partials that are heard, each as high as it is loud. It is measured in the sound,
    so whatever changes it is seen. Behind it stands that of a moment ago, further back the longer ago: an attack runs through it to the
    back. The bars themselves stay as they are in silence, only of a deeper colour where they are lit, so sound is always more than silence,
    and a note that is quiet, or so high that few of its partials lie below 20 kHz, is seen as a part of a whole. */

namespace stsynth
{

class SpectrumPicture
{
public:
    using Kind = SourceDisplay::Kind;
    explicit SpectrumPicture (Kind k) : kind (k) {}
    /** It is another spectrum from now on. */
    void forget() noexcept { last = audible = 0; }
    /** Once per frame, after LiveSound::update(). */
    void follow (const LiveSound& s, double dt) noexcept { presence.update (s, dt); }
    void rest() noexcept { presence = {}; }
    const Presence& getPresence() const noexcept { return presence; }
    bool isMoving() const noexcept { return presence.isMoving(); }
    void paint (juce::Graphics&, const Spectrum&, const LiveSound&, float w, float h, float position, bool deep, juce::Colour);
    /** How many partials are heard in any frame. */
    int countAudible (const Spectrum& s) { read (s); return audible; }

    /** One bar for each partial or, if there are more, for some that are neighbours. */
    static constexpr int kMostBars = 96;
    struct Bars { int count = 0; std::array<float, (size_t) kMostBars> height {}; };        // 0..1
    /** The bars that are drawn for what is heard now, `age` seconds ago. */
    Bars hear (const Spectrum&, const LiveSound&, double age = 0.0);

private:
    const Kind kind;
    int last = 0, audible = 0;                  // up to the highest partial that is heard in any frame, and how many are
    float loudest = 1.0f;
    Presence presence;
    LiveCanvas canvas;

    /** Where the bars stand: rows are further back the larger t is. */
    struct Place { float left, step, wide, foot, high; int bars, partials; };
    Place place (float w, float h) const noexcept;
    void read (const Spectrum&);
    void gather (const float* partials, int known, const Place&, float* out) const noexcept;
    void readFrame (const Spectrum&, float position, const Place&, float* out) const noexcept;
    void paintStill (juce::Graphics&, const Spectrum&, const Place&, float position, bool deep, juce::Colour);
    /** The same bars on the canvas, ready for the light of what is heard. */
    void drawStill (const Spectrum&, const Place&, const Bars& heard, float position, bool deep, juce::Colour);
    void paintLive (const Spectrum&, const LiveSound&, const Place&, float position, bool deep, juce::Colour);
};

} // namespace stsynth
