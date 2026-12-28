#include "Harness.h"
#include "ui/RecordingPicture.h"
#include "ui/TablePicture.h"
#include "dsp/SourceParts.h"
#include "dsp/Voice.h"
#include <map>

/*  The pictures of the sources while they sound: what is drawn is what is heard; in silence nothing has changed. */

using namespace stsynth;
using test::check;
using test::set;

namespace
{
    using Kind = SourceDisplay::Kind;
    constexpr double kFs = 48000.0, kFrame = 1.0 / 30.0;
    constexpr float kWide = 358.0f, kHigh = 112.0f;
    juce::String str (double v, int decimals = 2) { return juce::String (v, decimals); }

    const ContentSet& content()
    {
        static const ContentSet all = []
        {
            auto spectrum = std::make_shared<Spectrum>();
            spectrum->numFrames = 2;
            spectrum->magnitude.assign (2 * Spectrum::kPartials, 0.0f);
            spectrum->noise.assign (2 * Spectrum::kPartials, 0.0f);
            for (int f = 0; f < 2; ++f)
            {
                float power = 0.0f;
                auto* m = spectrum->magnitude.data() + f * Spectrum::kPartials;
                for (int k = 0; k < 40; ++k) { m[k] = f == 0 ? (k % 3 == 1 ? 0.3f : 1.0f) / (float) (k + 1) : (k % 5 == 0 ? 1.0f : 0.1f) / std::sqrt ((float) (k + 1)); power += m[k] * m[k]; }
                for (int k = 0; k < 40; ++k) m[k] /= std::sqrt (power);
            }
            // six seconds: a tone that dies away in the first half, silence in the second
            auto tone = std::make_shared<SampleData>();
            tone->audio.setSize (1, 288000);
            for (int i = 0; i < 288000; ++i) tone->audio.setSample (0, i, i < 144000 ? 0.6f * (1.0f - (float) i / 144000.0f) * (float) std::sin (juce::MathConstants<double>::twoPi * 261.6256 * i / kFs) : 0.0f);
            tone->measure();
            ContentSet c;
            for (auto& s : c.sources) { s.spectrum = spectrum; s.sample = tone; }
            return c;
        }();
        return all;
    }

    /** An engine with source A alone, and what a display has. */
    struct Rig
    {
        explicit Rig (SourceType t, unsigned wishes) : watch (engine.feedback.tap), live (engine.feedback.tap, 0, wishes)
        {
            engine.prepare (kFs, 512);
            engine.setContent (&content());
            s = Settings::defaults();
            for (auto& x : s.sources) { x.on = false; x.warp1 = x.warp2 = Warp::off; x.randomPhase = 0.0f; }
            s.sources[0].on = true;
            s.sources[0].type = t;
            s.voice.drift = 0.0f;
            s.filters[0].on = s.filters[1].on = s.sub.on = false;
            s.patch.numRoutes = 0;
            knob (target::source (0, target::pos), 0.0f);
            knob (target::env (0, target::attack), 0.0f);
        }
        void knob (int t, float value) { s.base[(size_t) t] = value; s.norm[(size_t) t] = TargetRanges::get().toNorm (t, value); }
        void on (int note) { midi.addEvent (juce::MidiMessage::noteOn (1, note, 1.0f), 0); }
        void off (int note) { midi.addEvent (juce::MidiMessage::noteOff (1, note), 0); }
        /** One frame of the window: 1600 samples. */
        void frame()
        {
            for (int k = 0; k < 5; ++k)
            {
                std::array<float, 320> l {}, r {};
                engine.process (l.data(), r.data(), 320, midi, s, { 120.0, (double) now * 2.0 / kFs, true });
                midi.clear();
                now += 320;
            }
            live.update (kFrame);
        }
        Engine engine;
        SourceTap::Watch watch;
        LiveSound live;
        Settings s;
        juce::MidiBuffer midi;
        std::int64_t now = 0;
    };

    template <typename Paint> juce::Image drawn (float w, float h, Paint&& paint)
    {
        juce::Image image (juce::Image::ARGB, (int) (2.0f * w), (int) (2.0f * h), true);
        juce::Graphics g (image);
        g.addTransform (juce::AffineTransform::scale (2.0f));
        paint (g);
        return image;
    }
    bool same (const juce::Image& a, const juce::Image& b)
    {
        if (a.getBounds() != b.getBounds()) return false;
        const juce::Image::BitmapData x (a, juce::Image::BitmapData::readOnly), y (b, juce::Image::BitmapData::readOnly);
        for (int j = 0; j < a.getHeight(); ++j) for (int i = 0; i < a.getWidth(); ++i) if (x.getPixelColour (i, j) != y.getPixelColour (i, j)) return false;
        return true;
    }
    /** Mean difference of brightness in 1/1000. */
    double apart (const juce::Image& a, const juce::Image& b)
    {
        const juce::Image::BitmapData x (a, juce::Image::BitmapData::readOnly), y (b, juce::Image::BitmapData::readOnly);
        double sum = 0.0;
        for (int j = 0; j < a.getHeight(); ++j) for (int i = 0; i < a.getWidth(); ++i) sum += std::abs (x.getPixelColour (i, j).getBrightness() - y.getPixelColour (i, j).getBrightness());
        return 1000.0 * sum / (a.getWidth() * a.getHeight());
    }
}

//==============================================================================
static test::Suite pictureBars ("picture: the bars are the partials that are heard", []
{
    const auto& spectrum = *content().sources[0].spectrum;
    for (float position : { 0.0f, 100.0f })
        for (int note : { 40, 57, 69, 93 })
        {
            Rig r (SourceType::spectral, LiveSound::partials);
            r.knob (target::source (0, target::pos), position);
            SpectrumPicture picture (Kind::large);
            r.on (note);
            for (int i = 0; i < 24; ++i) { r.frame(); picture.follow (r.live, kFrame); }
            const auto bars = picture.hear (spectrum, r.live);
            const float* frame = spectrum.frame (position > 0.0f ? 1 : 0);
            float loudest = 0.0f;
            for (int k = 0; k < 40; ++k) loudest = juce::jmax (loudest, spectrum.frame (0)[k], spectrum.frame (1)[k]);
            const double hz = 440.0 * std::pow (2.0, (note - 69) / 12.0);
            // what is above the highest pitch that sounds has been left out by the voice, and the top is soft, so the rest is a larger part of the whole
            auto heardOf = [&] (int k) { return frame[k] * source::topOf ((float) (hz * (k + 1))); };
            float power = 0.0f;
            int heard = 0;
            for (int k = 0; k < 40; ++k) if (hz * (k + 1) < 19000.0) { power += heardOf (k) * heardOf (k); ++heard; }
            check (bars.count == 40, "a bar for each partial: " + juce::String (bars.count));
            const float high = Presence::heightOf (r.live.getLoudness());
            float worst = 0.0f;
            for (int k = 0; k < 40; ++k)
            {
                if (std::abs (hz * (k + 1) - 20500.0) < 1600.0) continue;       // on the way out
                const float should = k < heard ? high * std::pow (juce::jmin (1.0f, heardOf (k) / std::sqrt (power) / loudest), 0.42f) : 0.0f;
                worst = juce::jmax (worst, std::abs (bars.height[(size_t) k] - should));
            }
            check (worst < 0.02f && high > 0.5f, "note " + juce::String (note) + " at " + str (position, 0) + " %: bars as high as they should be to " + str (worst, 3) + " of " + str (high));

            // and as high in the picture: a bar ends where the light in its middle, which is nearly white, ends
            const auto image = drawn (kWide, kHigh, [&] (juce::Graphics& g) { picture.paint (g, spectrum, r.live, kWide, kHigh, position * 0.01f, false, juce::Colour (0xffa06cd5)); });
            const float step = 314.5f / 40.0f;
            double off = 0.0;
            for (int k = 0; k < juce::jmin (12, heard); ++k)
            {
                const float tall = (kHigh - 34.0f) * bars.height[(size_t) k];
                if (tall < 6.0f) continue;
                const int x = juce::roundToInt (2.0f * (18.0f + step * (float) k));
                int y = 2 * (int) (kHigh - 12.0f);
                while (y > 0 && image.getPixelAt (x, y).getGreen() > 165) --y;
                off = juce::jmax (off, std::abs (0.5 * y - (double) (kHigh - 10.0f - tall)));
            }
            check (off < 2.5, "drawn as high to " + str (off) + " px");
        }
});

static test::Suite pictureBarsMove ("picture: bars rise with the first frame, fall with the note and run to the back", []
{
    const auto& spectrum = *content().sources[0].spectrum;
    Rig r (SourceType::spectral, LiveSound::partials);
    r.knob (target::env (0, target::sustain), 0.0f);
    r.knob (target::env (0, target::decay), 900.0f);
    SpectrumPicture picture (Kind::large);
    auto step = [&] { r.frame(); picture.follow (r.live, kFrame); };
    for (int i = 0; i < 5; ++i) step();
    check (picture.getPresence().get() <= 0.0f, "nothing comes from the sound before there is one");
    r.on (45);
    step();
    const float first = picture.hear (spectrum, r.live).height[0], then = picture.hear (spectrum, r.live, 0.1).height[0];
    check (picture.getPresence().get() >= 1.0f && first > 0.6f && then < 0.01f, "the attack is there at once: " + str (first) + ", behind it nothing yet: " + str (then));
    for (int i = 0; i < 3; ++i) step();
    check (std::abs (picture.hear (spectrum, r.live, 0.1).height[0] - first) < 0.12f, "a tenth of a second later it is in the first row behind");
    float last = 2.0f;
    int rises = 0;
    for (int i = 0; i < 24; ++i) { step(); const float now = picture.hear (spectrum, r.live).height[0]; rises += now > last + 0.004f ? 1 : 0; last = now; }
    check (rises == 0 && last < 0.6f * first, "it sinks with the note, without a step back up: " + str (last));
});

static test::Suite pictureBarsLight ("picture: a spectrum that sounds is brighter than one at rest, the louder the more", []
{
    const auto& spectrum = *content().sources[0].spectrum;
    for (auto kind : { Kind::large, Kind::card, Kind::strip })
        for (int note : { 40, 69, 88 })
        {
            const float w = kind == Kind::large ? kWide : kind == Kind::card ? 126.0f : 108.0f, h = kind == Kind::large ? kHigh : kind == Kind::card ? 103.0f : 52.0f;
            std::vector<double> light;
            for (float level : { 0.0f, 12.0f, 25.0f, 50.0f, 100.0f })
            {
                Rig r (SourceType::spectral, LiveSound::partials);
                r.knob (target::source (0, target::level), level);
                SpectrumPicture picture (kind);
                r.on (note);
                for (int i = 0; i < 24; ++i) { r.frame(); picture.follow (r.live, kFrame); }
                const auto image = drawn (w, h, [&] (juce::Graphics& g) { style::well (g, { 0.0f, 0.0f, w, h }, 8.0f); picture.paint (g, spectrum, r.live, w, h, 0.0f, true, juce::Colour (0xffa06cd5)); });
                double sum = 0.0;
                for (int y = 0; y < image.getHeight(); ++y) for (int x = 0; x < image.getWidth(); ++x) { const auto c = image.getPixelAt (x, y); sum += 0.3 * c.getRed() + 0.59 * c.getGreen() + 0.11 * c.getBlue(); }
                light.push_back (sum / (image.getWidth() * image.getHeight()));
            }
            juce::String all;
            bool rises = true;
            for (size_t i = 0; i < light.size(); ++i) { all << " " << str (light[i], 1); rises = rises && (i < 1 || light[i] > light[i - 1] * (i < 2 ? 0.985 : 1.0)); }
            check (rises && light.back() > 1.04 * light.front(), juce::String (kind == Kind::large ? "large" : kind == Kind::card ? "card" : "strip") + ", note " + juce::String (note) + ":" + all);
        }
});

static test::Suite pictureChord ("picture: a chord never lights fewer bars than its lowest note", []
{
    const auto& spectrum = *content().sources[0].spectrum;
    Rig r (SourceType::spectral, LiveSound::partials);
    r.knob (target::env (0, target::sustain), 90.0f);
    r.knob (target::env (0, target::release), 400.0f);
    SpectrumPicture picture (Kind::large);
    auto lit = [&] { const auto b = picture.hear (spectrum, r.live); int n = 0; for (int k = 0; k < b.count; ++k) n += b.height[(size_t) k] > 0.02f ? 1 : 0; return n; };
    auto play = [&] (int frames) { int least = 1000; for (int i = 0; i < frames; ++i) { r.frame(); picture.follow (r.live, kFrame); if (i > 1) least = juce::jmin (least, lit()); } return least; };
    r.on (45);
    const int alone = play (12);
    r.on (76);
    const int above = play (9);
    r.off (76);
    const int after = play (9);
    r.on (79); r.on (84);
    const int chord = play (12);
    check (alone >= 38 && above >= alone && after >= alone && chord >= alone, juce::String (alone) + " bars alone, " + juce::String (above) + " with a high note, " + juce::String (after) + " after it, " + juce::String (chord) + " in a chord");
});

static test::Suite pictureCard ("picture: the grains on a card are brighter than at rest", []
{
    const float w = 126.0f, h = 103.0f;
    const auto& sample = *content().sources[0].sample;
    for (auto [grains, size] : { std::pair { 8, 200.0f }, { 24, 48.0f }, { 32, 60.0f } })
    {
        const RecordingPicture::Grains look { 0.1f, 0.4f, size, grains };
        auto light = [&] (float level, std::initializer_list<int> notes, float& loudness, int& shown)
        {
            Rig r (SourceType::granular, LiveSound::grains);
            r.s.sources[0].grains = grains;
            r.knob (target::source (0, target::pos), 10.0f);
            r.knob (target::source (0, target::spray), 40.0f);
            r.knob (target::source (0, target::size), size);
            r.knob (target::source (0, target::level), level);
            RecordingPicture picture (Kind::card, 0);
            for (int n : notes) r.on (n);
            double sum = 0.0;
            for (int i = 0; i < 40; ++i)
            {
                r.frame();
                picture.follow (r.live, kFrame);
                picture.updateGrains (r.live, sample, kFrame);
                if (i < 20 || i % 4 != 0) continue;
                const auto image = drawn (w, h, [&] (juce::Graphics& g) { style::well (g, { 0.0f, 0.0f, w, h }, 8.0f); picture.paintGrains (g, sample, look, r.live, w, h, { juce::Colour (0xff5b9bea), juce::Colours::white }); });
                for (int y = 0; y < image.getHeight(); ++y) for (int x = 0; x < image.getWidth(); ++x) { const auto c = image.getPixelAt (x, y); sum += 0.2 * (0.3 * c.getRed() + 0.59 * c.getGreen() + 0.11 * c.getBlue()) / (image.getWidth() * image.getHeight()); }
            }
            loudness = r.live.getLoudness();
            shown = 0;
            for (int i = 0; i < r.live.getNumGrains(); ++i) shown += picture.circleOf (r.live.getGrains()[i], look, w, h).strength > 0.0f ? 1 : 0;
            return sum;
        };
        float loud = 0.0f;
        int shown = 0;
        const double still = light (80.0f, {}, loud, shown);
        for (int k = 0; k < 4; ++k)
        {
            const bool chord = (k & 1) != 0;
            const float level = k < 2 ? 80.0f : 42.0f;
            const double sounding = chord ? light (level, { 45, 52, 57, 60, 64 }, loud, shown) : light (level, { 57 }, loud, shown);
            check (sounding > still && shown < 48, juce::String (grains) + " grains of " + str (size, 0) + " ms, " + (chord ? "a chord" : "a note") + " at loudness " + str (loud) + ": " + str (still, 1) + " -> " + str (sounding, 1) + ", " + juce::String (shown) + " of " + "them drawn");
        }
    }
});

static test::Suite pictureGrains ("picture: the circles are the grains that sound", []
{
    for (auto kind : { Kind::large, Kind::strip, Kind::card })
    {
        const float w = kind == Kind::large ? kWide : kind == Kind::card ? 126.0f : 108.0f, h = kind == Kind::large ? kHigh : kind == Kind::card ? 103.0f : 52.0f;
        Rig r (SourceType::granular, LiveSound::grains);
        r.s.sources[0].grains = 9;
        r.knob (target::source (0, target::pos), 40.0f);
        r.knob (target::source (0, target::spray), 45.0f);
        r.knob (target::source (0, target::size), 180.0f);
        RecordingPicture picture (kind, 0);
        const auto& sample = *content().sources[0].sample;
        const RecordingPicture::Grains look { 0.4f, 0.45f, 180.0f, 9 };
        for (int note : { 60, 67 }) r.on (note);
        int found = 0, moved = 0;
        double worst = 0.0;
        std::map<std::uint32_t, RecordingPicture::Circle> before;
        for (int i = 0; i < 45; ++i)
        {
            r.frame();
            picture.follow (r.live, kFrame);
            picture.updateGrains (r.live, sample, kFrame);
            std::array<SoundingGrain, 64> real;
            const int n = r.engine.feedback.tap.readGrains (0, real.data());
            check (n >= 12, "two notes of nine grains: " + juce::String (n));
            std::map<std::uint32_t, RecordingPicture::Circle> now;
            for (int k = 0; k < r.live.getNumGrains(); ++k) { const auto c = picture.circleOf (r.live.getGrains()[k], look, w, h); now[c.id] = c; }
            for (int k = 0; k < n; ++k)
            {
                const auto& g = real[(size_t) k];
                const auto c = now.find (g.id);
                check (c != now.end(), "each grain has its circle");
                if (c == now.end()) continue;
                ++found;
                const float x = c->second.x, y = c->second.y, radius = c->second.radius;
                check (x > 0.0f && x < w && y > 0.0f && y < h && radius > 1.0f && radius < 0.3f * h, "it is in the picture: " + str (x) + ", " + str (y) + ", " + str (radius));
                if (kind != Kind::card) worst = juce::jmax (worst, (double) std::abs (x - (4.0f + (w - (kind == Kind::large ? 24.0f : 8.0f)) * g.place)));
                if (const auto b = before.find (g.id); b != before.end()) { check (std::abs (b->second.y - y) < 0.01f, "it keeps its height"); moved += std::abs (b->second.x - x) > 0.05f ? 1 : 0; }
            }
            before = now;
        }
        check (worst < 0.01 && found > 400, "where they read, to " + str (worst, 4) + " px");
        check (moved > 200, "and they move as they read on: " + juce::String (moved));
    }
    // a small grain is not as large, a faint one neither
    RecordingPicture picture (Kind::large, 0);
    auto radius = [&picture] (float seconds, float loudness) { return picture.circleOf ({ 0.5f, loudness, seconds, 0.0f, 1 }, { 0.5f, 0.5f, 50.0f, 8 }, kWide, kHigh).radius; };
    check (radius (0.2f, 0.6f) > 1.3f * radius (0.05f, 0.6f) && radius (0.05f, 0.6f) > 1.5f * radius (0.05f, 0.15f), "longer and louder ones are larger");
});

static test::Suite pictureManyGrains ("picture: more grains than room do not pulse", []
{
    Rig r (SourceType::granular, LiveSound::grains);
    r.s.sources[0].grains = 32;
    r.knob (target::source (0, target::spray), 60.0f);
    r.knob (target::source (0, target::size), 60.0f);
    for (int note : { 48, 55, 60, 64, 67 }) r.on (note);
    float least = 1.0e9f, most = 0.0f;
    for (int i = 0; i < 60; ++i)
    {
        r.frame();
        if (i < 15) continue;
        float sum = 0.0f;
        for (int k = 0; k < r.live.getNumGrains(); ++k) sum += r.live.getGrains()[k].loudness;
        least = juce::jmin (least, sum);
        most = juce::jmax (most, sum);
    }
    check (most < 1.35f * least, "all circles together stay as strong as the sound does: " + str (least) + " to " + str (most));
});

static test::Suite pictureRecording ("picture: a recording is lit where it is read, as much as it sounds there", []
{
    const auto& sample = *content().sources[0].sample;
    Rig r (SourceType::sample, 0);
    RecordingPicture picture (Kind::large, 0);
    RecordingPicture::Places places { 0.0f, 1.0f, 0.0f, 1.0f, false, -1, {} };
    auto step = [&]
    {
        r.frame();
        picture.follow (r.live, kFrame);
        auto& f = r.engine.feedback;
        std::array<float, kMaxVoices> level;
        for (size_t v = 0; v < kMaxVoices; ++v) { places.at[v] = f.voices[v].sounding.load() ? f.voices[v].position[0].load() : -1.0f; level[v] = f.voices[v].level.load(); }
        places.newest = f.newest.load();
        picture.updatePlaces (r.live, sample, places, level, kFrame);
    };
    r.on (60);
    step();
    check (picture.getLight (0.005f) > 0.5f && picture.getLight (0.3f) < 0.01f, "at the first frame of a note there is light at its place, and none further on: " + str (picture.getLight (0.005f)) + ", " + str (picture.getLight (0.3f)));
    for (int i = 0; i < 29; ++i) step();
    const float at = places.at[(size_t) juce::jmax (0, places.newest)], here = picture.getLight (at);
    check (std::abs (at - 1.0f / 6.0f) < 0.02f, "a second later it reads a second further: " + str (at, 3));
    check (here > picture.getLight (at + 0.3f) + 0.2f && here > picture.getLight (0.9f) + 0.3f, "brightest there: " + str (here) + ", " + str (picture.getLight (at + 0.3f)) + ", " + str (picture.getLight (0.9f)));
    for (int i = 0; i < 45; ++i) step();
    const float later = picture.getLight (places.at[(size_t) juce::jmax (0, places.newest)]);
    check (later < here - 0.05f, "less as the recording dies away: " + str (later));
    for (int i = 0; i < 40; ++i) step();
    check (picture.getLight (0.55f) < 0.02f && ! picture.isMoving(), "dark where nothing is recorded, though the note goes on: " + str (picture.getLight (0.55f)));
});

static test::Suite pictureRecordingRange ("picture: a recording keeps out of its text, and only the setting puts part of it in the dark", []
{
    const auto& sample = *content().sources[0].sample;
    Rig r (SourceType::sample, 0);
    RecordingPicture picture (Kind::large, 0);
    r.on (60);
    RecordingPicture::Places places { 0.0f, 1.0f, 0.0f, 1.0f, false, -1, {}, 0.0f };
    places.at.fill (-1.0f);
    auto look = [&] { return drawn (kWide, kHigh, [&] (juce::Graphics& g) { style::well (g, { 0.0f, 0.0f, kWide, kHigh }, 8.0f); picture.paintStill (g, sample, kWide, kHigh, juce::Colour (0xfff09a3a)); picture.paintPlaces (g, sample, places, kWide, kHigh, { juce::Colour (0xfff09a3a), juce::Colours::white }); }); };
    const auto still = look();
    auto topOf = [] (const juce::Image& m, int x) { int y = 0; while (y < m.getHeight() && m.getPixelAt (x, y).getBrightness() < 0.4f) ++y; return y; };
    int highest = 0;
    for (int k = 0; k < 12; ++k)
    {
        r.frame();
        picture.follow (r.live, kFrame);
        std::array<float, kMaxVoices> level {};
        level[0] = 1.0f;
        places.at[0] = 0.03f + 0.01f * (float) k;
        places.newest = 0;
        places.position = 0.6f;                         // this note has begun further on than the setting says
        picture.updatePlaces (r.live, sample, places, level, kFrame);
        const auto now = look();
        for (int x = 76; x < 180; x += 2) highest = juce::jmax (highest, juce::jmin (topOf (still, x), 2 * 25) - topOf (now, x));
        if (k == 11)
        {
            double was = 0.0, is = 0.0;
            for (int y = 60; y < 170; ++y) for (int x = 200; x < 360; ++x) { was += still.getPixelAt (x, y).getBrightness(); is += now.getPixelAt (x, y).getBrightness(); }
            check (is > 0.98 * was, "what lies before the start of one note is not darker than at rest: " + str (is / was));
        }
    }
    check (highest <= 2, "lit, it comes at most " + juce::String (highest) + " pixels further into the text");
});

//==============================================================================
namespace
{
    constexpr std::array<Kind, 3> kKinds { Kind::large, Kind::card, Kind::strip };
    juce::Point<float> sizeOf (Kind k) { return k == Kind::large ? juce::Point<float> (kWide, kHigh) : k == Kind::card ? juce::Point<float> (126.0f, 103.0f) : juce::Point<float> (108.0f, 52.0f); }
    const TablePicture::Colours kInk { juce::Colour (0xfff09a3a), juce::Colours::white };

    /** 32 frames from a sine to a saw. */
    const ContentSet& tables()
    {
        static const ContentSet all = []
        {
            std::vector<std::vector<float>> cycles (32, std::vector<float> ((size_t) Wavetable::kSize));
            for (size_t f = 0; f < cycles.size(); ++f)
                for (size_t i = 0; i < cycles[f].size(); ++i)
                {
                    double y = 0.0;
                    for (int k = 1; k <= 40; ++k) y += std::sin (juce::MathConstants<double>::twoPi * k * (double) i / Wavetable::kSize) / k * std::pow ((double) f / 31.0, 0.35 * (k - 1));
                    cycles[f][i] = (float) y;
                }
            const auto table = Wavetable::build ("sine to saw", cycles);
            ContentSet c;
            for (auto& s : c.sources) s.table = table;
            return c;
        }();
        return all;
    }
    /** A table alone in the engine, and its picture. */
    struct TableRig : Rig
    {
        TablePicture picture;
        const Kind kind;
        const bool flat;
        float position;
        const ContentSet& set;
        TableRig (Kind k, bool lies, float at = 0.5f, const ContentSet& all = tables()) : Rig (SourceType::wavetable, LiveSound::cycles), picture (k), kind (k), flat (lies), position (at), set (all)
        {
            engine.setContent (&set);
            s.sources[0].unison = 1;
            knob (target::source (0, target::pos), 100.0f * at);
            knob (target::env (0, target::sustain), 100.0f);
            knob (target::env (0, target::release), 60.0f);
            std::array<float, LiveSound::kPoints> cycle;
            drawCycle (*set.sources[0].table, at, Warp::off, 0.0f, Warp::off, 0.0f, cycle.data(), (int) cycle.size());
            live.setReference (cycle.data(), (int) cycle.size());
        }
        void step (int n = 1) { for (; n > 0; --n) { frame(); picture.follow (live, kFrame); } }
        juce::Image look()
        {
            const auto size = sizeOf (kind);
            return drawn (size.x, size.y, [&] (juce::Graphics& g)
            {
                if (picture.getPresence().get() < 1.0f) { style::well (g, { 0.0f, 0.0f, size.x, size.y }, 8.0f); picture.paintStill (g, *set.sources[0].table, flat, size.x, size.y, kInk.source); }
                picture.paint (g, *set.sources[0].table, live, flat, size.x, size.y, position, kInk);
            });
        }
    };
    /** How far white reaches up and down, in units. In a relief without the ends of the line, which stay where they are at rest. */
    float whiteSpan (const juce::Image& image, bool whole)
    {
        int first = image.getHeight(), last = 0;
        for (int y = 0; y < image.getHeight(); ++y) for (int x = whole ? 0 : image.getWidth() / 4; x < (whole ? image.getWidth() : image.getWidth() * 5 / 8); ++x) if (image.getPixelAt (x, y).getBlue() > 125) { first = juce::jmin (first, y); last = juce::jmax (last, y); }
        return 0.5f * (float) juce::jmax (0, last - first);
    }
    double apartIn (const juce::Image& a, const juce::Image& b, juce::Rectangle<int> r) { return apart (a.getClippedImage (r), b.getClippedImage (r)); }
}

static test::Suite pictureLine ("picture: the bright line is as high as the sound is loud", []
{
    for (float level : { 25.0f, 50.0f, 80.0f })
    {
        TableRig r (Kind::large, true);
        r.knob (target::source (0, target::level), level);
        r.on (57);
        r.step (12);
        // (the swell in it is a little of its own)
        const float loud = r.live.getLoudness(), high = whiteSpan (r.look(), true), should = (kHigh - 37.0f) * 1.1f * std::sqrt (loud);
        check (std::abs (high - should - 2.0f) < 7.0f, "lying flat, at loudness " + str (loud) + ": " + str (high, 1) + " of " + str (should, 1) + " px");
    }
    // where most sources play six dB are seen, flat or not
    for (bool flat : { true, false })
    {
        std::array<float, 3> high {};
        for (size_t i = 0; i < high.size(); ++i)
        {
            TableRig r (Kind::large, flat, 0.0f);
            r.knob (target::source (0, target::level), std::array { 26.0f, 41.0f, 65.0f }[i]);     // the law of the knob is not straight: see what is printed
            r.on (57);
            r.step (40);
            high[i] = whiteSpan (r.look(), flat);
            std::cout << "  " << (flat ? "flat" : "relief") << ", loudness " << str (r.live.getLoudness()) << " (" << str (10.0 * std::log10 (LiveSound::powerOf (r.live.getLoudness())), 1) << " dBFS): " << str (high[i], 1) << " px" << std::endl;
        }
        check (high[1] > 1.1f * high[0] && high[2] > 1.1f * high[1], "louder is higher");
    }
    check (Presence::heightOf (LiveSound::scale (0.12f)) > 1.33f * Presence::heightOf (LiveSound::scale (0.0093f)), "a tremolo between -20 and -9 dBFS moves a bar by a quarter");
    // a relief: up at once, and down with the note without a step back up as long as it is heard
    for (bool flat : { false, true })
    {
        TableRig r (Kind::large, flat, 0.9f);
        r.knob (target::env (0, target::sustain), 0.0f);
        r.knob (target::env (0, target::decay), 900.0f);
        r.step (3);
        const float still = whiteSpan (r.look(), flat);
        r.on (57);
        r.step();
        const float first = whiteSpan (r.look(), flat);
        check (r.picture.getPresence().get() >= 1.0f && first > (flat ? 0.8f : 1.15f) * still, "the attack is there in the first frame: " + str (still, 1) + " -> " + str (first, 1));
        float last = first, least = first;
        int rises = 0;
        while (r.live.getLoudness() > 0.12f) { r.step(); const float now = whiteSpan (r.look(), flat); rises += now > last + 1.6f ? 1 : 0; last = now; least = juce::jmin (least, now); }
        check (rises == 0 && least < 0.65f * first, "it sinks with the note: from " + str (first, 1) + " to " + str (least, 1) + ", " + juce::String (rises) + " steps up");
    }
});

static test::Suite pictureRing ("picture: what sounds runs from the bright line outwards", []
{
    TableRig r (Kind::large, false, 0.5f);
    r.step (3);
    const auto still = r.look();
    const juce::Rectangle<int> front (60, 185, 480, 30), middle (120, 90, 420, 50);
    r.on (57);
    r.step();
    auto now = r.look();
    check (apartIn (still, now, middle) > 20.0 && apartIn (still, now, front) < 1.0, "at first only the middle moves: " + str (apartIn (still, now, middle)) + ", the front " + str (apartIn (still, now, front)));
    r.step (12);
    now = r.look();
    check (apartIn (still, now, front) > 15.0, "half a second later the front does: " + str (apartIn (still, now, front)));
    // a held note is alive, and the higher the faster
    std::array<double, 3> pace {};
    for (size_t i = 0; i < pace.size(); ++i)
    {
        TableRig q (Kind::large, false, 0.6f);
        q.on (33 + 24 * (int) i);
        q.step (30);
        auto last = q.look();
        for (int k = 0; k < 20; ++k) { q.step(); auto next = q.look(); pace[i] += apart (last, next) / 20.0; last = next; }
    }
    std::cout << "  a held note, from frame to frame: " << str (pace[0]) << " (A1), " << str (pace[1]) << " (A3), " << str (pace[2]) << " (A5)" << std::endl;
    check (pace[0] > 4.0 && pace[1] > pace[0] && pace[2] > pace[1] && pace[2] < 80.0, "alive, and faster the higher");
});

static test::Suite pictureSettles ("picture: a table comes back to rest without a jump", []
{
    for (auto kind : kKinds)
        for (bool flat : { false, true })
        {
            TableRig r (kind, flat);
            r.step (3);
            const auto still = r.look();
            r.on (57);
            r.step (20);
            r.off (57);
            auto last = r.look();
            int frames = 0;
            double step = 0.0;
            while (r.picture.isMoving() && frames < 90) { r.step(); ++frames; auto now = r.look(); step = apart (last, now); last = now; }
            const auto what = juce::String (kind == Kind::large ? "large" : kind == Kind::card ? "card" : "strip") + (flat ? ", flat: " : ": ");
            check (frames < 45 && same (still, r.look()), what + "at rest after " + str (frames / 30.0) + " s");
            check (step < 6.0, what + "the last step is small: " + str (step));
        }
});

static test::Suite pictureOneLine ("picture: lying flat, one line goes back to rest, not two pictures", []
{
    for (auto kind : kKinds)
    {
        TableRig r (kind, true, 0.6f);
        r.on (57);
        r.step (20);
        r.off (57);
        int two = 0, columns = 0, frames = 0;
        float least = 1.0e6f;
        while (r.live.isMoving() || r.picture.isMoving())
        {
            r.step();
            if (++frames > 60) break;
            const auto now = r.look();
            least = juce::jmin (least, whiteSpan (now, true));
            for (int x = now.getWidth() / 8; x < now.getWidth() * 3 / 4; x += 4)
            {
                int runs = 0;
                bool in = false;
                for (int y = 0; y < now.getHeight(); ++y) { const bool lit = now.getPixelAt (x, y).getBlue() > 90; runs += lit && ! in ? 1 : 0; in = lit; }
                ++columns;
                two += runs > 1 ? 1 : 0;
            }
        }
        check (columns > 200 && two == 0, juce::String (two) + " of " + juce::String (columns) + " columns with a second line");
        check (least > 4.0f, "and it is never quite flat: " + str (least, 1));
    }
});

static test::Suite pictureEnds ("picture: the relief keeps its outline while it sounds", []
{
    const auto empty = drawn (kWide, kHigh, [&] (juce::Graphics& g) { style::well (g, { 0.0f, 0.0f, kWide, kHigh }, 8.0f); });
    auto lit = [&empty] (const juce::Image& m, int x, int y) { return m.getPixelAt (x, y).getBrightness() - empty.getPixelAt (x, y).getBrightness(); };
    for (float at : { 0.0f, 0.5f, 1.0f })
    {
        TableRig r (Kind::large, false, at);
        r.step (3);
        const auto still = r.look();
        // right of the nearest line the last light of a column is the end of one further back
        std::vector<juce::Point<int>> edge;
        for (int x = 560; x < 648; ++x) for (int y = 215; y > 4; --y) if (lit (still, x, y) > 0.12f) { edge.push_back ({ x, y }); break; }
        for (int n : { 45, 57, 64 }) r.on (n);
        r.step (8);
        double off = 0.0;
        for (int k = 0; k < 20; ++k)
        {
            r.step();
            const auto now = r.look();
            for (auto p : edge) { int y = 215; while (y > 4 && lit (now, p.x, y) < 0.12f) --y; off += 0.5 * std::abs (y - p.y) / (20.0 * (double) edge.size()); }
        }
        // (read at the back, the frame has no room above: those lines hang lower in the middle)
        check (edge.size() > 35 && off < (at < 1.0f ? 8.0 : 17.0), "read at " + str (at, 1) + ": its right side stays within " + str (off, 1) + " px");
    }
});

static test::Suite pictureSwell ("picture: the wave through the relief is as large as the low part of the sound", []
{
    // a 20th harmonic, and beside it so much of the 1st
    auto moves = [] (double first)
    {
        std::vector<std::vector<float>> cycles (2, std::vector<float> ((size_t) Wavetable::kSize));
        for (auto& c : cycles) for (size_t i = 0; i < c.size(); ++i) { const double p = juce::MathConstants<double>::twoPi * (double) i / Wavetable::kSize; c[i] = (float) (0.5 * std::sin (20.0 * p) + 0.5 * first * std::sin (p)); }
        ContentSet all;
        for (auto& x : all.sources) x.table = Wavetable::build ("20th", cycles);
        TableRig r (Kind::large, false, 1.0f, all);
        r.on (57);
        r.step (40);
        double sum = 0.0;
        auto last = r.look();
        for (int k = 0; k < 15; ++k) { r.step(); const auto now = r.look(); sum += apart (last, now) / 15.0; last = now; }
        return sum;
    };
    const double none = moves (0.0), trace = moves (0.0005), full = moves (1.0);
    check (std::abs (trace - none) < 0.1 * none, "a trace of the 1st does not bring the whole wave: " + str (none) + " and " + str (trace) + " a frame");
    check (full > 1.5 * none, "as much of the 1st does: " + str (full));
});

static test::Suite pictureInside ("picture: however loud, a table stays in its frame", []
{
    for (auto kind : kKinds)
        for (float at : { 0.0f, 0.5f, 1.0f })
        {
            TableRig r (kind, false, at);
            r.knob (target::source (0, target::level), 100.0f);
            for (int n : { 33, 45, 52, 57, 60, 64 }) r.on (n);
            const auto size = sizeOf (kind);
            const auto empty = drawn (size.x, size.y, [&] (juce::Graphics& g) { style::well (g, { 0.0f, 0.0f, size.x, size.y }, 8.0f); });
            int edge = 0, slider = 0;
            for (int k = 0; k < 40; ++k)
            {
                r.step();
                if (k % 4 != 0) continue;
                const auto now = r.look();
                const int w = now.getWidth(), h = now.getHeight();
                auto lit = [&] (int x, int y) { return now.getPixelAt (x, y).getBrightness() - empty.getPixelAt (x, y).getBrightness() > 0.3f ? 1 : 0; };
                for (int x = 0; x < w; ++x) edge += lit (x, 0) + lit (x, h - 1);
                for (int y = 0; y < h; ++y) edge += lit (0, y) + lit (w - 1, y);
                if (kind == Kind::large) for (int y = 0; y < h; ++y) for (int x = w - 36; x < w - 2; ++x) slider += lit (x, y);
            }
            check (r.live.getLoudness() > 0.8f && edge == 0 && slider == 0, "at " + str (at, 1) + ": " + juce::String (edge) + " bright pixels at the edge, " + juce::String (slider) + " over the slider");
        }
});

//==============================================================================
namespace
{
    /** Counts what is asked to be drawn anew within a component. */
    struct Counter : juce::CachedComponentImage
    {
        explicit Counter (int& c) : count (c) {}
        void paint (juce::Graphics&) override {}
        bool invalidateAll() override { ++count; return true; }
        bool invalidate (const juce::Rectangle<int>&) override { ++count; return true; }
        void releaseResources() override {}
        int& count;
    };
    struct Window
    {
        StSynthProcessor p;
        std::unique_ptr<StSynthEditor> ed;
        explicit Window (ViewKind view)
        {
            test::open (p, kFs, 512);
            p.presets.loadPreset (1);
            test::pumpUntilReady (p);
            ed.reset (dynamic_cast<StSynthEditor*> (p.createEditor()));
            ed->setSize (StSynthEditor::designWidth, StSynthEditor::designHeight);
            ed->showView (view);
            st::pumpMessages (0.1);
            frames (10, false);
        }
        void frames (int n, bool host, std::initializer_list<int> on = {}, std::initializer_list<int> off = {})
        {
            juce::MidiBuffer midi;
            for (int k : on) midi.addEvent (juce::MidiMessage::noteOn (1, k, 0.85f), 0);
            for (int k : off) midi.addEvent (juce::MidiMessage::noteOff (1, k), 0);
            for (int i = 0; i < n; ++i)
            {
                for (int k = 0; host && k < 4; ++k) { juce::AudioBuffer<float> b (2, 400); p.processBlock (b, midi); midi.clear(); }
                ed->tick (kFrame);
            }
        }
        SourceDisplay* find (juce::Component& root, int s)
        {
            for (auto* c : root.getChildren())
            {
                if (! c->isVisible()) continue;
                if (auto* d = dynamic_cast<SourceDisplay*> (c)) { if (d->getComponentID() == ids::source (s, "display")) return d; }
                else if (auto* f = find (*c, s)) return f;
            }
            return nullptr;
        }
        juce::Image look (int s) { auto* d = find (*ed, s); return d != nullptr ? d->createComponentSnapshot (d->getLocalBounds(), true, 2.0f) : juce::Image(); }
        int countRepaints (int s, const std::function<void()>& meanwhile)
        {
            int n = 0;
            auto* d = find (*ed, s);
            d->setCachedComponentImage (new Counter (n));
            n = 0;
            meanwhile();
            const int found = n;
            d->setCachedComponentImage (nullptr);
            return found;
        }
    };
}

static test::Suite pictureRest ("picture: in silence it is the still one again, to the pixel, and nothing is drawn", []
{
    const std::initializer_list<int> chord { 45, 57, 64 };
    for (auto view : { ViewKind::home, ViewKind::blend })
        for (bool flat : { false, true })
        {
            Window w (view);
            const juce::String where = juce::String (view == ViewKind::home ? "Home" : "Blend") + (flat ? ", flat, " : ", ");
            for (int s = 0; s < 4; ++s) if (flat) w.ed->setShown (ids::source (s, "flat"), 1);
            for (int turn = 0; turn < 4; ++turn)
            {
                auto typeOf = [turn] (int s) { return (SourceType) ((s + turn) % 4); };
                auto name = [&] (int s) { return where + letter (s) + " " + sourceTypeNames()[(int) typeOf (s)]; };
                for (int s = 0; s < 4; ++s)
                {
                    set (w.p, ids::source (s, "type"), (float) (int) typeOf (s));
                    set (w.p, ids::source (s, "level"), 70.0f);
                    set (w.p, ids::source (s, "pos"), typeOf (s) == SourceType::sample ? 2.0f : 40.0f);         // Felt Room is over soon
                }
                st::pumpMessages (0.05);
                w.frames (6, true);
                std::array<juce::Image, 4> still, sounding;
                for (int s = 0; s < 4; ++s) still[(size_t) s] = w.look (s);
                w.frames (12, true, chord);
                for (int s = 0; s < 4; ++s) sounding[(size_t) s] = w.look (s);
                for (int s = 0; s < 4; ++s) check (apart (still[(size_t) s], sounding[(size_t) s]) > 6.0, name (s) + ": the sound is seen: " + str (apart (still[(size_t) s], sounding[(size_t) s])));
                w.frames (170, true, {}, chord);
                for (int s = 0; s < 4; ++s)
                {
                    check (same (still[(size_t) s], w.look (s)), name (s) + ": the same picture after the note as before");
                    const int n = w.countRepaints (s, [&] { w.frames (20, true); });
                    check (n == 0, "and nothing is drawn: " + juce::String (n));
                }
                // turned down it is as still as in silence, whatever the others play
                for (int s = 0; s < 4; ++s)
                {
                    set (w.p, ids::source (s, "level"), 0.0f);
                    w.frames (4, true);
                    const auto before = w.look (s);
                    const int n = w.countRepaints (s, [&] { w.frames (12, true, chord); });
                    check (n == 0 && same (before, w.look (s)), name (s) + ": no level, no movement: " + juce::String (n));
                    set (w.p, ids::source (s, "level"), 70.0f);
                    w.frames (6, true);
                    check (! same (before, w.look (s)), "with its level it moves again");
                    w.frames (150, true, {}, chord);
                }
                // the host stops in the middle of a note
                w.frames (10, true, chord);
                w.frames (60, false);
                for (int s = 0; s < 4; ++s) check (same (still[(size_t) s], w.look (s)), name (s) + ": at rest when the host stops");
                w.frames (150, true, {}, chord);
            }
        }
});

static test::Suite pictureChanges ("picture: another place, type or preset while it sounds", []
{
    Window w (ViewKind::home);
    set (w.p, ids::blend ("on"), 0.0f);
    w.frames (8, true, { 45, 57, 64 });
    auto last = w.look (0);
    auto light = [] (const juce::Image& image) { double sum = 0.0; for (int j = 0; j < image.getHeight(); j += 2) for (int i = 0; i < 660; i += 2) sum += image.getPixelAt (i, j).getBrightness(); return sum; };
    for (int i = 0; i <= 40; ++i)
    {
        set (w.p, "a_pos", i <= 20 ? 5.0f * (float) i : 5.0f * (float) (40 - i));
        w.frames (1, true);
        const auto now = w.look (0);
        check (! same (last, now), "it follows the hand");
        last = now;
    }
    for (int turn = 1; turn <= 8; ++turn)
    {
        const int type = turn % 4;
        set (w.p, "a_type", (float) type);
        st::pumpMessages (0.03);
        w.frames (1, true);
        const auto first = w.look (0);
        w.frames (5, true);
        const double part = light (first) / light (w.look (0));
        check (! same (first, w.look (0)) && part > 0.6 && part < 1.6, sourceTypeNames()[type] + juce::String (" is there with its first frame: ") + str (part));
    }
    w.p.presets.loadPreset (5);
    st::pumpMessages (0.1);
    test::pumpUntilReady (w.p);
    w.frames (5, true, { 50 });
    w.p.presets.loadPreset (1);
    test::pumpUntilReady (w.p);
    st::pumpMessages (0.1);
    w.frames (5, true, { 52 }, { 45, 50, 57, 64 });
    w.frames (250, true, {}, { 45, 50, 52, 57, 64 });
    Window fresh (ViewKind::home);
    for (int s = 0; s < 4; ++s) check (same (fresh.look (s), w.look (s)), letter (s) + ": in the end it is the picture of a window that has seen nothing of it");
});

static test::Suite pictureViews ("picture: a view that comes back shows nothing of what sounded when it went", []
{
    for (bool sounds : { false, true })
    {
        Window w (ViewKind::home);
        std::array<juce::Image, 4> still, first;
        for (int s = 0; s < 4; ++s) still[(size_t) s] = w.look (s);
        w.frames (20, true, { 45, 57, 64 });
        w.ed->showView (ViewKind::blend);
        w.frames (150, true, {}, sounds ? std::initializer_list<int> {} : std::initializer_list<int> { 45, 57, 64 });
        w.ed->showView (ViewKind::home);                // not one frame later
        for (int s = 0; s < 4; ++s) first[(size_t) s] = w.look (s);
        if (! sounds) { for (int s = 0; s < 4; ++s) check (same (still[(size_t) s], first[(size_t) s]), letter (s) + ": at rest"); continue; }
        juce::String after;
        auto last = first[0];
        for (int k = 0; k < 6; ++k) { w.frames (1, true); const auto now = w.look (0); after << " " << str (apart (last, now), 1); last = now; }
        check (apart (still[0], first[0]) > 6.0, "if a note is held it sounds at once: " + str (apart (still[0], first[0])) + ", then from frame to frame" + after);
    }
});

static test::Suite pictureLouder ("picture: louder is more, and a steady sound is calm", []
{
    for (auto type : { SourceType::wavetable, SourceType::spectral, SourceType::granular, SourceType::sample })
    {
        std::vector<double> seen;
        double calm = 0.0;
        for (float level : { 25.0f, 50.0f, 100.0f })
        {
            Window w (ViewKind::home);
            for (int s = 0; s < 4; ++s) set (w.p, ids::source (s, "on"), s == 1 ? 1.0f : 0.0f);
            set (w.p, ids::blend ("on"), 0.0f);
            set (w.p, ids::source (1, "type"), (float) (int) type);
            set (w.p, ids::source (1, "unison"), 1.0f);
            set (w.p, ids::source (1, "level"), level);
            set (w.p, ids::source (1, "spray"), 40.0f);
            set (w.p, ids::source (1, "size"), 150.0f);
            set (w.p, ids::source (1, "pos"), type == SourceType::sample ? 2.0f : 40.0f);
            st::pumpMessages (0.05);
            w.frames (5, true);
            const auto still = w.look (1);
            w.frames (8, true, { 57 });
            const auto then = w.look (1);
            // of a spectrum the setting stands behind the bars: the light is what grows
            double light = 0.0;
            for (int j = 0; j < then.getHeight(); j += 2) for (int i = 0; i < 660; i += 2) light += juce::square ((double) then.getPixelAt (i, j).getBrightness());
            seen.push_back (light);
            w.frames (1, true);
            calm = juce::jmax (calm, apart (then, w.look (1)) / apart (still, then));
        }
        for (size_t i = 1; i < seen.size(); ++i) check (seen[i] > 1.02 * seen[i - 1], sourceTypeNames()[(int) type] + juce::String (": twice the level is seen: ") + str (seen[i - 1], 0) + " -> " + str (seen[i], 0));
        std::cout << "  " << sourceTypeNames()[(int) type] << ": from one frame to the next at most " << str (calm) << " of what the sound does to the picture" << std::endl;
        check (calm < (type == SourceType::granular ? 0.8 : 0.6), "calm: " + str (calm));          // grains come and go
    }
});

static test::Suite pictureCost ("picture: what it costs", []
{
    juce::Image page (juce::Image::ARGB, 716, 224, true);
    for (auto type : { SourceType::wavetable, SourceType::spectral, SourceType::granular, SourceType::sample })
        for (auto kind : { Kind::large, Kind::card, Kind::strip })
        {
            Window w (ViewKind::home);
            set (w.p, ids::blend ("on"), 0.0f);
            set (w.p, ids::source (1, "type"), (float) (int) type);
            set (w.p, ids::source (1, "grains"), 24.0f);
            st::pumpMessages (0.05);
            SourceDisplay d (*w.ed, 1, kind);
            d.setBounds (0, 0, kind == Kind::large ? 358 : kind == Kind::card ? 126 : 108, kind == Kind::large ? 112 : kind == Kind::card ? 103 : 52);
            w.frames (3, true, { 45, 52, 57, 64 });
            double ticking = 0.0, painting = 0.0;
            constexpr int n = 60;
            for (int i = 0; i < n + 5; ++i)
            {
                w.frames (1, true);
                const double a = test::threadMs();
                d.tick (kFrame);
                const double b = test::threadMs();
                juce::Graphics g (page);
                g.addTransform (juce::AffineTransform::scale (2.0f));
                d.paintEntireComponent (g, false);
                if (i >= 5) { ticking += b - a; painting += test::threadMs() - b; }
            }
            const double each = (ticking + painting) / n;
            std::cout << "  " << sourceTypeNames()[(int) type] << (kind == Kind::large ? ", large: " : kind == Kind::card ? ", card: " : ", strip: ") << str (each) << " ms a frame (" << str (ticking / n) << " listening, " << str (painting / n) << " drawing)" << std::endl;
            check (each < 4.0, "cheap enough");
        }
});
