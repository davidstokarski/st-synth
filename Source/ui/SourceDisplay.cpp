#include "RecordingPicture.h"
#include "TablePicture.h"
#include "../dsp/Sources.h"

/*  What changes only with the content (the relief of a table, a waveform) is kept as an image in pixels. What moves (the frame being
    read, partials, grains, places) is drawn over it by a child that covers the display and takes the mouse and dropped files. While the
    source sounds, that child draws everything (TablePicture, SpectrumPicture, RecordingPicture). */

namespace stsynth
{
using namespace style;

namespace
{

using Kind = SourceDisplay::Kind;
constexpr float kRadius = 8.0f;

juce::Colour ground() { return st::Theme::get().silkWell; }
/** Off sources keep a trace of their hue. */
juce::Colour colourOf (int source, bool on) { return on ? style::source (source) : style::source (source).interpolatedWith (juce::Colour (0xff4c4a53), 0.78f); }
/** Tells when a component that has been out of sight comes back, because one of those it lies in is shown again: nobody else would before it is
    drawn, and it would show once more what sounded when it went. */
class Above : private juce::ComponentListener
{
public:
    explicit Above (std::function<void()> f) : appears (std::move (f)) {}
    ~Above() override { leave(); }
    void watch (juce::Component& c)
    {
        leave();
        for (auto* p = c.getParentComponent(); p != nullptr; p = p->getParentComponent()) { p->addComponentListener (this); all.emplace_back (p); }
    }
private:
    std::function<void()> appears;
    std::vector<juce::Component::SafePointer<juce::Component>> all;
    void leave() { for (auto& p : all) if (p != nullptr) p->removeComponentListener (this); all.clear(); }
    void componentVisibilityChanged (juce::Component& c) override { if (c.isVisible()) appears(); }
};
juce::Colour markOf (bool on) { return on ? white() : juce::Colour (0xff85828e); }

}

//==============================================================================
struct SourceDisplay::Impl : public Control, public juce::FileDragAndDropTarget
{
    Impl (SourceDisplay& d, Services& s, int i, Kind k)
        : Control (s.getProcessor().param (ids::source (i, "pos")), s.getProcessor().undoManager),
          owner (d), services (s), proc (s.getProcessor()), source (i), kind (k), sound (s.getProcessor().engine.feedback.tap, i, 0), relief (k), spectrum (k), recording (k, i)
    {
        static const char* const names[] = { "on", "type", "size", "spray", "grains", "end", "lstart", "lend", "loop", "keys", "w1t", "w2t" };
        for (size_t p = 0; p < plain.size(); ++p) plain[p] = proc.apvts.getRawParameterValue (ids::source (i, names[p]));
        setComponentID (ids::source (i, "picture"));
        setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
        setTooltip ("Drag up or down to move the position. Double-click types it, Cmd-click resets it. Sound files can be dropped here.");
        fetch();
        state = look();
    }

    Library& library() noexcept { return proc.library; }

    // ---- what there is to show
    void fetch()
    {
        const auto now = proc.library.get (source);
        for (int t = 0; t < 4; ++t) problems[(size_t) t] = proc.library.getProblem (source, (SourceType) t);
        if (now.table != data.table) { relief.forget(); referred = {}; }
        if (now.spectrum != data.spectrum) spectrum.forget();
        if (now.sample != data.sample) recording.forget();
        data = now;
        // only what is needed is worked out, when it is painted for the first time
        dirty = true;
        repaintAll();
    }
    /** Our own part may be a kept picture, so it has to be told as well. */
    void repaintAll() { owner.repaint(); repaint(); }
    void tick (double dt)
    {
        const bool heard = listen (dt);
        const auto now = look();
        const bool other = now.type != state.type || now.on != state.on || now.flat != state.flat;
        if (moves() && ! heard && ! other) return;                    // the sound sets the pace: what else changes comes with its next frame
        if (now == state && ! heard) return;
        state = now;
        if (other) { dirty = true; repaintAll(); }
        else repaint();
    }
    /** Takes in what the source plays. True: the picture has to follow it. */
    bool listen (double dt)
    {
        const auto t = typeNow();
        // the view was hidden: what sounded then is over
        const auto timeNow = juce::Time::getMillisecondCounter();
        const bool away = timeNow - lastTick > 1000 || std::exchange (comesBack, false);
        lastTick = timeNow;
        bool stopped = false;
        if (t != heardAs || away)
        {
            stopped = moves();
            heardAs = t;
            sound.setWishes (t == SourceType::wavetable ? LiveSound::cycles : t == SourceType::spectral ? LiveSound::partials : t == SourceType::granular ? LiveSound::grains : 0u);
            sound.reset();
            relief.rest();
            spectrum.rest();
            recording.rest();
            behind = behindSpray = 0.0f;
            followed = 0;
            sinceHeard = 1.0 / 60.0;                    // what sounds is there with the first picture
        }
        if (data.isEmptyFor (t)) return stopped;
        // as often as the window draws by itself, also while a hand moves something and it draws more often
        if ((sinceHeard += dt) < 0.015) return stopped;
        const double step = std::exchange (sinceHeard, 0.0);
        if (t == SourceType::wavetable) refer();
        if (! sound.update (step) && ! moves()) return stopped;
        goOver (step);
        if (t == SourceType::wavetable) { relief.follow (sound, step); return true; }
        if (t == SourceType::spectral) { spectrum.follow (sound, step); return true; }
        recording.follow (sound, step);
        if (t == SourceType::granular) recording.updateGrains (sound, *data.sample, step);
        else
        {
            std::array<float, kMaxVoices> level;
            for (size_t v = 0; v < level.size(); ++v) level[v] = proc.engine.feedback.voices[v].level.load (std::memory_order_relaxed);
            recording.updatePlaces (sound, *data.sample, placesOf (look()), level, step);
        }
        return true;
    }

    /** Tells the sound which cycle it is meant to be, so that it lies in the picture as that of the table does: what the source makes of the
        place it reads with those warps that bend a cycle. */
    void refer()
    {
        const auto lead = reading();
        const Reading r { lead.slot >= 0 ? lead.position : param.getValue(), lead.warp1, lead.warp2, juce::roundToInt (get (warp1)), juce::roundToInt (get (warp2)), true };
        auto near = [] (float a, float b) { return std::abs (a - b) < 0.002f; };
        if (referred.known && r.type1 == referred.type1 && r.type2 == referred.type2 && near (r.position, referred.position) && near (r.amount1, referred.amount1) && near (r.amount2, referred.amount2)) return;
        referred = r;
        std::array<float, LiveSound::kPoints> cycle;
        drawCycle (*data.table, r.position, (Warp) r.type1, r.amount1, (Warp) r.type2, r.amount2, cycle.data(), (int) cycle.size());
        sound.setReference (cycle.data(), (int) cycle.size());
    }
    SourceTap::Reading reading() const noexcept { return proc.engine.feedback.tap.getReading (source); }
    /** Another voice leads: the picture goes over to where it reads instead of jumping there. */
    void goOver (double dt)
    {
        const float fade = (float) std::exp (-dt / 0.035);
        if (const auto now = sound.getNote(); now != std::exchange (followed, now) && now != 0 && heardAs != SourceType::sample && presence().getHold() > 0.5f)
        {
            const float position = lastPosition, spray = lastSpray;
            behind = behindSpray = 0.0f;
            look();
            behind = position - lastPosition;
            behindSpray = spray - lastSpray;
        }
        behind = std::abs (behind) > 0.0005f ? behind * fade : 0.0f;
        behindSpray = std::abs (behindSpray) > 0.0005f ? behindSpray * fade : 0.0f;
    }

    // ---- painting
    void paintStill (juce::Graphics& g)
    {
        const float w = (float) getWidth(), h = (float) getHeight();
        well (g, { 0.0f, 0.0f, w, h }, kRadius);
        if (data.isEmptyFor (state.type)) return;
        clip (g, w, h);
        const auto c = colourOf (source, state.on);
        if (state.type == SourceType::wavetable) relief.paintStill (g, *data.table, state.flat, w, h, c);
        else if (state.type == SourceType::sample || (state.type == SourceType::granular && kind != Kind::card))
        {
            recording.paintStill (g, *data.sample, w, h, c);
        }
    }
    /** The still part, for the owner: drawn anew only when it has changed. */
    void paintKept (juce::Graphics& g)
    {
        if (! data.isEmptyFor (state.type) && presence().get() >= 1.0f) return;      // all of it is covered
        const float scale = g.getInternalContext().getPhysicalPixelScaleFactor();
        const int w = juce::jmax (1, juce::roundToInt ((float) getWidth() * scale)), h = juce::jmax (1, juce::roundToInt ((float) getHeight() * scale));
        if (dirty || kept.getWidth() != w || kept.getHeight() != h || std::abs (scale - keptScale) > 0.001f)
        {
            dirty = false;
            keptScale = scale;
            kept = juce::Image (juce::Image::ARGB, w, h, true);
            juce::Graphics p (kept);
            p.addTransform (juce::AffineTransform::scale (scale));
            paintStill (p);
        }
        const juce::Graphics::ScopedSaveState saved (g);
        g.setImageResamplingQuality (juce::Graphics::lowResamplingQuality);         // pixel for pixel
        g.drawImageTransformed (kept, juce::AffineTransform::scale (1.0f / scale));
    }
    void paint (juce::Graphics& g) override
    {
        const float w = (float) getWidth(), h = (float) getHeight();
        const auto c = colourOf (source, state.on), mark = markOf (state.on);
        if (data.isEmptyFor (state.type))
        {
            const bool large = kind == Kind::large;
            auto problem = problems[(size_t) state.type];
            if (! large && problem.endsWith (" was not found")) problem = "Not found";                  // the name is written above it
            if (! large && problem.endsWith (" could not be read")) problem = "Could not be read";
            const float em = large ? 10.5f : 9.5f;
            text (g, problem.isNotEmpty() ? shortened (problem, em, w - (large ? 70.0f : 14.0f), Weight::medium) : juce::String ("Loading..."), large ? (w - 16.0f) * 0.5f : w * 0.5f, h * 0.5f + (kind == Kind::strip ? 9.0f : 4.0f), em,
                  problem.isNotEmpty() ? quiet() : dim(), Anchor::centre, Weight::medium);
        }
        else
        {
            const juce::Graphics::ScopedSaveState saved (g);
            switch (state.type)
            {
                case SourceType::wavetable: relief.paint (g, *data.table, sound, state.flat, w, h, state.position, { c, mark }); break;
                case SourceType::spectral: spectrum.paint (g, *data.spectrum, sound, w, h, state.position, ! state.flat, c); break;
                case SourceType::granular:
                    if (presence().get() < 1.0f) clip (g, w, h);
                    recording.paintGrains (g, *data.sample, { state.position, state.spray, state.size, state.grains }, sound, w, h, { c, mark });
                    break;
                case SourceType::sample:
                    if (presence().get() < 1.0f) clip (g, w, h);
                    recording.paintPlaces (g, *data.sample, placesOf (state), w, h, { c, mark });
                    break;
            }
        }
        if (kind == Kind::large) { paintInfo (g, { 40.0f, 17.5f }, 10.0f); paintSlider (g, w, h, c); }
        else if (kind == Kind::strip) paintInfo (g, { std::round (w - 6.0f - style::width (describe(), 9.0f)), h - 5.5f }, 9.0f);     // the start is at the left
        if (fileOver)
        {
            g.setColour (style::source (source).withAlpha (0.12f));
            g.fillRoundedRectangle (0.0f, 0.0f, w, h, kRadius);
            g.setColour (style::source (source));
            g.drawRoundedRectangle (0.75f, 0.75f, w - 1.5f, h - 1.5f, kRadius - 0.75f, 1.5f);
        }
    }

    // ---- the mouse
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
        {
            showContextMenu ([this] (juce::PopupMenu& m) { m.addItem ("Enter value...", [safe = juce::Component::SafePointer<Impl> (this)] { if (safe != nullptr) safe->type(); }); });
            return;
        }
        if (e.mods.isCommandDown() || e.mods.isAltDown()) { resetToDefault(); return; }
        // beside the pointer the cap of the slider keeps pace with it; in the picture the way is longer
        travel = onSlider (e.position) ? (float) getHeight() - 28.0f : 180.0f;
        dragged = normValue;
        lastY = e.position.y;
        beginEdit();
        repaint();
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! gestureActive) return;
        dragged = juce::jlimit (0.0f, 1.0f, dragged + (lastY - e.position.y) / travel * (e.mods.isShiftDown() ? 0.2f : 1.0f));
        lastY = e.position.y;
        setNormalisedDuringEdit (dragged);
    }
    void mouseUp (const juce::MouseEvent&) override { endEdit(); repaint(); }
    void mouseDoubleClick (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) { endEdit(); type(); } }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override
    {
        const float dy = WheelTurn::amount (wheel);
        if (gestureActive || juce::exactlyEqual (dy, 0.0f)) return;
        turn.move (param, (e.mods.isShiftDown() ? 0.002f : 0.02f) * (dy > 0.0f ? 1.0f : -1.0f) * juce::jmin (4.0f, 1.0f + std::abs (dy) * 4.0f));       // like a knob
    }

    // ---- files
    bool isInterestedInFileDrag (const juce::StringArray& f) override { return f.size() > 0 && Library::isAudioFile (juce::File (f[0])); }
    void fileDragEnter (const juce::StringArray&, int, int) override { fileOver = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { fileOver = false; repaint(); }
    void filesDropped (const juce::StringArray& f, int, int) override
    {
        fileOver = false;
        repaint();
        if (isInterestedInFileDrag (f)) proc.library.choose (source, look().type, f[0]);
    }
    void parentHierarchyChanged() override { above.watch (*this); }
    void parentSizeChanged() override { setBounds (owner.getLocalBounds()); relief.forget(); dirty = true; }

private:
    enum Plain { isOn, type_, size, spray, grains, end, loopStart, loopEnd, loop, followKeys, warp1, warp2 };
    /** What the picture shows; nothing is painted while it stays the same. */
    struct State
    {
        SourceType type = SourceType::wavetable;
        bool on = false, flat = false, sounding = false, fixed = false;
        float position = 0.0f, set = 0.0f, spray = 0.0f, size = 0.0f, end = 1.0f, loopFrom = 0.0f, loopTo = 1.0f;     // set: the position without modulation
        int grains = 0, loop = 0, newest = -1;
        std::array<float, kMaxVoices> places {};            // where sounding notes read in a recording, below 0 = none
        bool operator== (const State& o) const
        {
            auto all = [] (const State& s) { return std::tie (s.type, s.on, s.flat, s.sounding, s.fixed, s.grains, s.loop, s.newest); };
            auto same = [] (float a, float b) { return juce::exactlyEqual (a, b); };
            return all (*this) == all (o) && same (position, o.position) && same (set, o.set) && same (spray, o.spray) && same (size, o.size) && same (end, o.end)
                && same (loopFrom, o.loopFrom) && same (loopTo, o.loopTo) && std::equal (places.begin(), places.end(), o.places.begin(), same);
        }
    };
    struct Content : SourceData
    {
        Content& operator= (const SourceData& d) { SourceData::operator= (d); return *this; }
        bool isEmptyFor (SourceType t) const
        {
            return t == SourceType::wavetable ? table == nullptr || table->numFrames < 1 : t == SourceType::spectral ? spectrum == nullptr || spectrum->numFrames < 1 : sample == nullptr || sample->length() < 1;
        }
    };

    SourceDisplay& owner;
    Services& services;
    StSynthProcessor& proc;
    const int source;
    const Kind kind;
    std::array<std::atomic<float>*, 12> plain {};
    Content data;
    std::array<juce::String, 4> problems;
    LiveSound sound;                                        // what the source plays now
    struct Reading { float position = 0.0f, amount1 = 0.0f, amount2 = 0.0f; int type1 = 0, type2 = 0; bool known = false; } referred;     // of a table
    TablePicture relief;
    SpectrumPicture spectrum;
    RecordingPicture recording;
    State state;
    juce::Image kept;
    float keptScale = 0.0f;
    bool dirty = true, fileOver = false;
    float travel = 180.0f, dragged = 0.0f, lastY = 0.0f;
    float lastPosition = 0.0f, lastSpray = 0.0f;            // where the last note has read, with modulation
    float behind = 0.0f, behindSpray = 0.0f;                // on the way from one voice to another: how far from where it reads
    std::uint32_t followed = 0;                             // LiveSound::getNote() of the voice that leads
    bool comesBack = false;                                 // the view has been out of sight
    Above above { [this] { comesBack = true; tick (0.0); } };
    double sinceHeard = 0.0;
    SourceType heardAs = SourceType::wavetable;
    std::uint32_t lastTick = 0;
    juce::String info;
    juce::Image infoPicture;
    float infoScale = 0.0f;

    float get (Plain p) const noexcept { return plain[(size_t) p]->load (std::memory_order_relaxed); }
    const Presence& presence() const { return heardAs == SourceType::wavetable ? relief.getPresence() : heardAs == SourceType::spectral ? spectrum.getPresence() : recording.getPresence(); }
    bool moves() const { return heardAs == SourceType::wavetable ? relief.isMoving() : heardAs == SourceType::spectral ? spectrum.isMoving() : recording.isMoving(); }
    SourceType typeNow() const { return (SourceType) juce::jlimit (0, 3, juce::roundToInt (get (type_))); }
    static RecordingPicture::Places placesOf (const State& s) { return { s.position, s.end, s.loopFrom, s.loopTo, s.loop != 0, s.newest, s.places, s.set }; }
    State look()
    {
        const auto& f = proc.engine.feedback;
        State s;
        s.type = typeNow();
        s.on = get (isOn) >= 0.5f;
        s.flat = services.getShown (ids::source (source, "flat"), 0) != 0;
        s.fixed = get (followKeys) < 0.5f;
        const auto lead = reading();
        s.newest = s.on ? lead.slot : -1;
        s.sounding = s.newest >= 0;
        auto fine = [] (float v) { return (float) juce::roundToInt (juce::jlimit (0.0f, 1.0f, v) * 1024.0f) / 1024.0f; };      // finer than a third of a pixel is not seen
        s.position = fine (s.sounding ? lead.position : param.getValue());
        if (s.type == SourceType::granular)
        {
            s.spray = fine (s.sounding ? lead.spray : get (spray) * 0.01f);
            s.size = get (size);
            s.grains = juce::roundToInt (get (grains));
        }
        s.places.fill (-1.0f);
        if (s.sounding && s.newest < kMaxVoices && s.type != SourceType::sample) s.position = fine (f.voices[(size_t) s.newest].position[(size_t) source].load (std::memory_order_relaxed));
        // Notes that are not heard from this source leave its picture alone. When it falls silent the picture goes back from where the last one
        // has read, whether that note is still there or not, to where the next one will.
        if (s.sounding) { lastPosition = s.position + behind; lastSpray = s.spray + behindSpray; }
        const float hold = s.on ? presence().getHold() : 0.0f, still = fine (param.getValue()), stillSpray = fine (get (spray) * 0.01f);
        s.set = still;
        s.position = fine (still + hold * (lastPosition - still));
        if (s.type == SourceType::granular) s.spray = fine (stillSpray + hold * (lastSpray - stillSpray));
        s.sounding = s.sounding && hold > 0.0f;
        if (! s.sounding) s.newest = -1;
        if (s.type == SourceType::sample)
        {
            s.end = get (end) * 0.01f;
            s.loop = juce::roundToInt (get (loop));
            s.loopFrom = juce::jmin (get (loopStart), get (loopEnd)) * 0.01f;
            s.loopTo = juce::jmax (get (loopStart), get (loopEnd)) * 0.01f;
            if (s.sounding) for (size_t v = 0; v < kMaxVoices; ++v) if (f.voices[v].sounding.load (std::memory_order_relaxed)) s.places[v] = fine (f.voices[v].position[(size_t) source].load (std::memory_order_relaxed));
        }
        else s.newest = s.sounding ? 0 : -1;                // which voice it is matters only for places
        return s;
    }
    void type() { openValueEntry (juce::Rectangle<int> (60, 20).withCentre ({ getWidth() / 2, kind == Kind::strip ? getHeight() - 16 : getHeight() / 2 })); }
    static void clip (juce::Graphics& g, float w, float h)
    {
        juce::Path rounded;
        rounded.addRoundedRectangle (0.0f, 0.0f, w, h, kRadius);
        g.reduceClipRegion (rounded);
    }

    /** How long, how many; and that every key plays the same note, where this is so. */
    juce::String describe()
    {
        if (data.isEmptyFor (state.type)) return {};
        if (kind == Kind::strip) return state.fixed ? "Fixed pitch" : "";
        return measure() + (state.fixed ? ", fixed pitch" : "");
    }
    juce::String measure()
    {
        switch (state.type)
        {
            case SourceType::wavetable: return juce::String (1 + juce::roundToInt (state.position * (float) (data.table->numFrames - 1))) + " / " + juce::String (data.table->numFrames);
            case SourceType::spectral:  { const int n = spectrum.countAudible (*data.spectrum); return juce::String (n) + (n == 1 ? " partial" : " partials"); }
            case SourceType::granular:  return state.size < 10.0f ? juce::String (state.size, 1) + " ms" : juce::String (juce::roundToInt (state.size)) + " ms";
            case SourceType::sample:    break;
        }
        const double s = (double) data.sample->length() / juce::jmax (1.0, data.sample->sampleRate);
        if (s >= 60.0) return juce::String ((int) s / 60) + ":" + juce::String ((int) s % 60).paddedLeft ('0', 2);
        return s < 1.0 ? juce::String (juce::roundToInt (s * 1000.0)) + " ms" : juce::String (s, 2) + " s";
    }
    /** Kept as a picture: outlined text is dear, and where it is outlined it seldom changes. */
    void paintInfo (juce::Graphics& g, juce::Point<float> baseline, float em)
    {
        const float scale = g.getInternalContext().getPhysicalPixelScaleFactor();
        constexpr float w = 180.0f, h = 24.0f, left = 6.0f, below = 8.5f;
        const auto at = baseline - juce::Point<float> (left, h - below);
        if (const auto now = describe(); now != info || ! juce::exactlyEqual (scale, infoScale))
        {
            info = now;
            infoScale = scale;
            infoPicture = juce::Image (juce::Image::ARGB, juce::roundToInt (w * scale), juce::roundToInt (h * scale), true);
            juce::Graphics p (infoPicture);
            p.addTransform (juce::AffineTransform::scale (scale));
            if (state.type != SourceType::wavetable || state.fixed)     // clear of the picture behind it; a relief leaves room for the numbers
            {
                juce::GlyphArrangement line;
                line.addLineOfText (font (em), info, left, h - below);
                juce::Path shape;
                line.createPath (shape);
                p.setColour (ground());
                p.strokePath (shape, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }
            text (p, info, left, h - below, em, quiet());
        }
        if (info.isNotEmpty()) g.drawImageTransformed (infoPicture, juce::AffineTransform::scale (1.0f / scale).translated (at));
    }
    bool onSlider (juce::Point<float> p) const { return kind == Kind::large && p.x > (float) getWidth() - 18.0f && p.y > 14.0f; }
    void paintSlider (juce::Graphics& g, float w, float h, juce::Colour c) const
    {
        const juce::Rectangle<float> track (w - 11.0f, 20.0f, 5.0f, h - 28.0f);
        const float y = track.getBottom() - track.getHeight() * normValue;
        g.setColour (juce::Colour (0xff26242b));
        g.fillRoundedRectangle (track, 2.5f);
        g.setColour (c.withAlpha (0.75f));
        if (normValue > 0.0f) g.fillRoundedRectangle (track.withTop (juce::jmin (y, track.getBottom() - 1.0f)), 2.5f);
        const auto cap = juce::Rectangle<float> (11.0f, 6.0f).withCentre ({ track.getCentreX(), y });
        if (isMouseOverOrDragging()) { g.setColour (c.withAlpha (0.35f)); g.fillRoundedRectangle (cap.expanded (2.0f), 5.0f); }
        g.setColour (white());
        g.fillRoundedRectangle (cap, 3.0f);
    }
};

//==============================================================================
SourceDisplay::SourceDisplay (Services& s, int source, Kind kind) : impl (std::make_unique<Impl> (*this, s, source, kind))
{
    setComponentID (ids::source (source, "display"));
    setTitle ("Display of source " + letter (source));
    addAndMakeVisible (*impl);
    s.getProcessor().library.addChangeListener (this);
}
SourceDisplay::~SourceDisplay() { impl->library().removeChangeListener (this); }
void SourceDisplay::tick (double dt) { impl->tick (dt); }
void SourceDisplay::paint (juce::Graphics& g) { impl->paintKept (g); }
// the child has the mouse; these are for whoever holds the display itself
void SourceDisplay::mouseDown (const juce::MouseEvent& e)        { impl->mouseDown (e.getEventRelativeTo (impl.get())); }
void SourceDisplay::mouseDrag (const juce::MouseEvent& e)        { impl->mouseDrag (e.getEventRelativeTo (impl.get())); }
void SourceDisplay::mouseUp (const juce::MouseEvent& e)          { impl->mouseUp (e.getEventRelativeTo (impl.get())); }
void SourceDisplay::mouseDoubleClick (const juce::MouseEvent& e) { impl->mouseDoubleClick (e.getEventRelativeTo (impl.get())); }
void SourceDisplay::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) { impl->mouseWheelMove (e.getEventRelativeTo (impl.get()), w); }
// several pieces of content may arrive at once: one look is enough
void SourceDisplay::changeListenerCallback (juce::ChangeBroadcaster*) { triggerAsyncUpdate(); }
void SourceDisplay::handleAsyncUpdate() { impl->fetch(); }

} // namespace stsynth
