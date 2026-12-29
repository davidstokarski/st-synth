#include "ModBinder.h"
#include "Panels.h"
#include "Silk.h"
#include "../dsp/Theory.h"

/*  The Chord view: the pitch circle in the middle of rings that swell where the chord lies, harmony and strum at the left, voicing and
    sources at the right, four macros, eight chord pads. Harmony (below) knows what is played and holds everything that can be done
    with chords; the parts show it. */

namespace stsynth
{
using namespace style;

namespace
{

constexpr int kTop = 44;                                        // the design counts from the top of the window, this page begins below the header
constexpr juce::Point<float> kMiddle { 640.0f, 268.0f };
constexpr float kRim = 219.9f, kNames = 185.5f, kPoints = 150.2f;
constexpr const char* kDragged = "stchord:";                    // what a chord on its way to a pad is called

juce::Point<float> onCircle (juce::Point<float> c, float r, float degrees)
{
    const float a = juce::degreesToRadians (degrees);
    return { c.x + r * std::sin (a), c.y - r * std::cos (a) };
}
juce::Rectangle<float> disc (juce::Point<float> c, float r) { return { c.x - r, c.y - r, 2.0f * r, 2.0f * r }; }
juce::Path arc (juce::Point<float> c, float r, float from, float to)
{
    juce::Path p;
    p.addCentredArc (c.x, c.y, r, r, 0.0f, juce::degreesToRadians (from), juce::degreesToRadians (to), true);
    return p;
}
juce::PathStrokeType rounded (float width) { return { width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded }; }

/** One line that gets smaller, down to `least` of its size, before it is cut. */
void fitted (juce::Graphics& g, const juce::String& t, float x, float baseline, float em, juce::Colour c, float maxWidth = 1000.0f, Anchor a = Anchor::centre, Weight w = Weight::semibold, float least = 0.66f)
{
    const float total = width (t, em, w), size = em * juce::jlimit (least, 1.0f, maxWidth / juce::jmax (1.0f, total)), all = juce::jmin (maxWidth, total * size / em);
    x -= a == Anchor::left ? 0.0f : a == Anchor::right ? all : all * 0.5f;
    text (g, t, x, baseline, size, c, Anchor::left, w, all + 1.0f);
}

/** The notes of a chord joined up on a circle. */
juce::Path polygon (juce::Point<float> c, float r, const Chord& chord)
{
    std::vector<juce::Point<float>> corners;
    for (int i = 0; i < 12; ++i) if (chord.has (i)) corners.push_back (onCircle (c, r, (float) i * 30.0f));
    juce::Path p;
    if (corners.size() < 2) return p;
    p.startNewSubPath (corners[0]);
    for (size_t i = 1; i < corners.size(); ++i) p.lineTo (corners[i]);
    p.closeSubPath();
    return p;
}

/** Colour of a chord's notes, counted upwards from its root. */
juce::Colour noteColour (int order)
{
    switch (order)
    {
        case 0: return source (0);
        case 1: return envelope();
        case 2: return lfo (1);
        case 3: return lfo (0);
        case 4: return source (3);
        case 5: return source (2);
        case 6: return source (1);
        default: return ivory();
    }
}
juce::Colour padColour (int i)
{
    const juce::Colour c[] = { source (0), source (2), source (3), source (1), envelope(), lfo (0), lfo (1), ivory() };
    return c[juce::jlimit (0, 7, i)];
}
/** The pitch classes of a chord, root first. */
std::vector<int> notesOf (const Chord& c)
{
    std::vector<int> v;
    for (int i = 0; i < 12; ++i) if (c.has (c.root + i)) v.push_back ((c.root + i) % 12);
    return v;
}
/** Root, third and fifth: enough to recognise a suggestion by. */
Chord triadOf (const Chord& c)
{
    Chord t { c.root, c.root, (std::uint16_t) (1u << c.root) };
    auto first = [&] (std::initializer_list<int> choices) { for (int i : choices) if (c.has (c.root + i)) { t.mask = (std::uint16_t) (t.mask | (1u << ((c.root + i) % 12))); return; } };
    first ({ 4, 3, 5, 2 });
    first ({ 7, 6, 8 });
    return t;
}
/** "F", "Em", "B°": what fits on a small button. */
juce::String shortName (const Chord& c, bool flats)
{
    const bool minor = c.has (c.root + 3) && ! c.has (c.root + 4), diminished = minor && c.has (c.root + 6) && ! c.has (c.root + 7);
    return signs (theory::pitchName (c.root, flats)) + (diminished ? juce::String::fromUTF8 ("\xc2\xb0") : juce::String (minor ? "m" : ""));
}

/** A parameter that is set from a menu, one undo step each time. */
struct Linked
{
    Linked (StSynthProcessor& p, const juce::String& id) : proc (p), param (p.param (id)), link (param, [] (float) {}, &p.undoManager) {}
    void set (float plain) { st::gesture::set (param, link, &proc.undoManager, param.convertTo0to1 (plain)); }
    StSynthProcessor& proc;
    juce::RangedAudioParameter& param;
    juce::ParameterAttachment link;
};

struct Progression { const char* name; const char* degrees; };
constexpr Progression kProgressions[] = {
    { "Homeward", "1564" }, { "Long Road", "1645" }, { "Evening Light", "2516" }, { "Falling Stairs", "1765" }, { "Slow Tide", "1415" }, { "Lanterns", "6415" },
    { "Open Window", "1345" }, { "Blue Hour", "4321" }, { "Old Letter", "15634145" }, { "Great Wheel", "14736251" }, { "Every Step", "1234567" } };

//==============================================================================
/** What the parts of the view share: the chord to show, what may follow it, the pads, and what can be done with them. */
class Harmony : private juce::ChangeListener
{
public:
    explicit Harmony (Services& s) : services (s), proc (s.getProcessor())
    {
        const std::pair<st::params::Ref&, juce::String> refs[] = {
            { keyRef, ids::key }, { scaleRef, ids::scale }, { sizeRef, ids::chord ("size") }, { oneRef, ids::chord ("one") }, { keysRef, ids::chord ("keys") }, { followRef, ids::chord ("follow") }, { holdRef, ids::scaleOn },
            { spreadRef, ids::chord ("spread") }, { invertRef, ids::chord ("invert") }, { doubleRef, ids::chord ("double") },
            { timeRef, ids::strum ("time") }, { repeatRef, ids::strum ("repeat") }, { arpRef, ids::arp ("on") }, { clipRef, ids::clipOn } };
        for (auto& [ref, id] : refs) ref.bind (proc.apvts, id);
        proc.patch.addChangeListener (this);
        refresh (0.0);
    }
    ~Harmony() override { stop(); proc.patch.removeChangeListener (this); }

    // ---- facts, new with every frame
    std::vector<Chord> pads;
    int selected = 0;
    Chord shown;                                                // what the circle draws: what sounds, else the selected pad
    Chord heard;                                                // what sounds, or sounded last
    bool sounding = false, showsHeard = false;                  // the latter: `shown` is what sounds, not the selected pad
    int key = 9, scale = 1, size = 7;
    bool flats = false;
    std::array<Chord, 3> next;
    std::array<int, theory::kMaxChordNotes> notes {};           // `shown` as it sounds, or as its pad would
    int numNotes = 0;
    std::array<float, 12> level {};                             // how strongly each note of `shown` sounds; a little when it only is shown
    int strikes = 0;                                            // counts chords as they begin
    int patchVersion = 0;                                       // counts changes of the patch

    void refresh (double dt)
    {
        if (changed)
        {
            changed = false;
            pads = proc.patch.getChords();
            selected = proc.patch.getSelectedChord();
            ++patchVersion;
        }
        key = keyRef.getInt(); scale = scaleRef.getInt();
        static constexpr int sizes[] = { 3, 7, 9, 11 };
        size = sizes[juce::jlimit (0, 3, sizeRef.getInt())];
        flats = theory::prefersFlats (key, scale);

        const auto now = listen (dt);
        sounding = ! now.isEmpty();
        if (sounding) heard = now;
        editedFor = juce::jmax (0.0, editedFor - dt);
        showsHeard = sounding && editedFor <= 0.0;
        if (showsHeard) { shown = now; notes = heardNotes; numNotes = numHeard; }
        else { shown = getSelected(); numNotes = voiced (shown, 48, notes); }

        // while a suggestion is being played it would replace itself: the three stay until it is over
        if (! suggestionPressed) keepFor = juce::jmax (0.0, keepFor - dt);
        const Question q { shown, key, scale, size, (int) pads.size(), oneRef.getBool(), followRef.getBool(), holdRef.getBool() };
        if (! suggestionPressed && keepFor <= 0.0 && ! (q == asked)) { asked = q; next = findNext(); }

        level.fill (0.0f);
        if (sounding)
            for (auto& v : proc.engine.feedback.voices)
                if (v.sounding.load (std::memory_order_relaxed))
                    if (const int n = v.note.load (std::memory_order_relaxed); n >= 0)
                        level[(size_t) (n % 12)] = juce::jmax (level[(size_t) (n % 12)], juce::jlimit (0.0f, 1.0f, v.level.load (std::memory_order_relaxed)));
        for (int i = 0; i < 12; ++i) level[(size_t) i] = shown.has (i) ? 0.3f + 0.7f * std::sqrt (level[(size_t) i]) : 0.0f;
    }
    Chord getSelected() const { return juce::isPositiveAndBelow (selected, (int) pads.size()) ? pads[(size_t) selected] : Chord(); }
    /** Whether pad `i` sounds: its key is down, or its chord is what another key, the pedal or a hand plays. */
    bool plays (int i) const
    {
        if (! sounding || ! juce::isPositiveAndBelow (i, (int) pads.size())) return false;
        const auto& performer = proc.engine.getPerformer();
        const int key_ = Performer::chordKeyNote (i);
        return pads[(size_t) i] == heard || (! clipRef.getBool() && performer.isKeyDown (key_) && (arePadsOnKeys() || performer.isPadDown (key_)));
    }
    /** The white keys from C1 play the pads. */
    bool arePadsOnKeys() const { return keysRef.getBool() || oneRef.getBool(); }
    juce::String nameOf (const Chord& c) const { return signs (theory::chordName (c, flats)); }

    // ---- playing: always as keys, so that arp, strum and clip take part
    void playPad (int i) { hold ({ i, {} }); }
    void playSuggestion (int i) { suggestionPressed = true; hold (keysFor (next[(size_t) i])); }
    void stop()
    {
        hold ({});
        if (suggestionPressed) { suggestionPressed = false; keepFor = 0.6; }        // (a double click comes back to the same chord)
    }

    // ---- editing, one undo step each
    void setPads (const juce::String& step, const std::vector<Chord>& now, int select)
    {
        proc.patch.beginStep (step);
        write (now, select);
    }
    void select (int i) { proc.patch.setSelectedChord (i); selected = proc.patch.getSelectedChord(); }
    /** Into pad `i`, or behind the last one. */
    void store (const Chord& c, int i)
    {
        if (c.isEmpty()) return;
        auto now = pads;
        if (i < (int) now.size()) now[(size_t) i] = c;
        else if ((int) now.size() < kMaxChords) { i = (int) now.size(); now.push_back (c); }
        else return;
        setPads (i < (int) pads.size() ? "Replace chord" : "Add chord", now, i);
    }
    void storeSuggestion (int i) { store (next[(size_t) i], (int) pads.size() < kMaxChords ? (int) pads.size() : selected); }
    /** Adds a note to the selected chord or takes it out; its last one stays. */
    void toggle (int pc)
    {
        auto c = getSelected();
        const auto bit = (std::uint16_t) (1u << pc);
        if (c.mask == bit) return;
        const int bass = c.isEmpty() ? pc : c.bass;
        setSelected (c.has (pc) ? "Remove note" : "Add note", read ((std::uint16_t) (c.mask ^ bit), bass));
    }
    /** The chord with one note in another place. */
    static Chord moved (const Chord& c, int from, int to)
    {
        const auto mask = (std::uint16_t) ((c.mask & ~(1u << from)) | (1u << to));
        return read (mask, c.bass == from ? to : c.bass);
    }
    void setSelected (const juce::String& step, const Chord& c) { proc.patch.beginStep (step); putSelected (c); }
    /** The same inside a step that has begun. */
    void putSelected (const Chord& c)
    {
        auto now = pads;
        if (now.empty()) now.push_back (c); else now[(size_t) selected] = c;
        write (now, selected);
        editedFor = 1.5;                                        // shows what was changed even if something else sounds
    }
    std::vector<Chord> progression (const Progression& p) const
    {
        // scales without seven notes borrow the steps of major or minor
        auto mask = theory::scaleMask (scale);
        const int home = std::popcount (mask) == 7 ? scale : (mask & 0x10) != 0 ? 0 : 1;
        mask = theory::scaleMask (home);
        std::vector<int> steps;
        for (int i = 0; i < 12; ++i) if ((mask >> i) & 1) steps.push_back (i);
        std::vector<Chord> v;
        for (const char* d = p.degrees; *d != 0; ++d) v.push_back (theory::diatonic (60 + key + steps[(size_t) (*d - '1') % steps.size()], key, home, size));
        return v;
    }

    Services& services;
    StSynthProcessor& proc;

private:
    st::params::Ref keyRef, scaleRef, sizeRef, oneRef, keysRef, followRef, holdRef, spreadRef, invertRef, doubleRef, timeRef, repeatRef, arpRef, clipRef;
    struct Question
    {
        Chord chord;
        int key = -1, scale = 0, size = 0, pads = 0;
        bool one = false, follow = false, hold = false;
        bool operator== (const Question&) const = default;
    } asked;
    struct Hand { int pad = -1; std::vector<int> keys; } hand;  // what the mouse holds: a pad, or keys
    std::uint16_t sounds = 0;
    std::array<int, theory::kMaxChordNotes> heardNotes {};      // of `heard`
    int numHeard = 0;
    double sinceChange = 0.0, editedFor = 0.0, keepFor = 0.0;
    bool changed = true, suggestionPressed = false;

    void changeListenerCallback (juce::ChangeBroadcaster*) override { changed = true; }
    void write (const std::vector<Chord>& now, int select_)
    {
        proc.patch.setChords (now);
        pads = proc.patch.getChords();
        select (select_);
        changed = true;
    }
    void hold (const Hand& now)
    {
        if (hand.pad >= 0) proc.playPad (hand.pad, 0.0f, false);
        for (int n : hand.keys) proc.playNote (n, 0.0f, false);
        hand = now;
        if (hand.pad >= 0) proc.playPad (hand.pad, 0.8f, true);
        for (int n : hand.keys) proc.playNote (n, 0.8f, true);
    }
    static Chord read (std::uint16_t mask, int bass)
    {
        while (((mask >> bass) & 1) == 0) bass = (bass + 1) % 12;
        return theory::analyse (mask, bass);
    }

    /** The chord that sounds, or an empty one. */
    Chord listen (double dt)
    {
        const auto& performer = proc.engine.getPerformer();
        std::uint16_t now = 0;
        int lowest = -1;
        bool keyDown = false;
        for (int n = 0; n < 128; ++n)
        {
            keyDown = keyDown || performer.isKeyDown (n);
            if (performer.isSounding (n)) { now = (std::uint16_t) (now | (1u << (n % 12))); if (lowest < 0) lowest = n; }
        }
        if (services.isHostResting()) now = 0, keyDown = false;
        const bool begins = now != 0 && sounds == 0;
        sinceChange = now == sounds ? sinceChange + dt : 0.0;
        sounds = now;
        if (now == 0) return keyDown ? heard : Chord();         // between two steps of the arp

        // the Performer knows chords by their root; while a strum or an arp is under way not all of their notes sound
        const auto played = performer.getChord();
        const bool underWay = arpRef.getBool() || clipRef.getBool() || repeatRef.getBool() || sinceChange < 0.1 + 0.0015 * timeRef.get();
        const bool known = now == played.mask || (underWay && (now & ~played.mask) == 0);
        const auto c = known ? played : theory::analyse (now, lowest % 12);
        if (known) numHeard = performer.getVoicing (heardNotes.data());
        else { numHeard = 0; for (int n = lowest; n < 128 && numHeard < theory::kMaxChordNotes; ++n) if (performer.isSounding (n)) heardNotes[(size_t) numHeard++] = n; }
        if ((begins || ! (c == heard)) && known && performer.isStrummed()) ++strikes;
        return c;
    }

    /** What a key plays in one-finger mode, as the Performer works it out. */
    Chord fingerChord (int note) const
    {
        if (followRef.getBool()) return theory::diatonic (note, key, scale, size);
        return theory::transposed (theory::diatonic (60 + key, key, scale, size), note - 60 - key);
    }
    bool isChordKey (int note) const { return arePadsOnKeys() && Performer::chordKeyAt (note) < (int) pads.size(); }
    /** Hold to scale leaves this key where it is. */
    bool isFree (int note) const { return ! holdRef.getBool() || theory::snapToScale (note, key, scale) == note; }
    int fingerFor (const Chord& c) const
    {
        for (int n = 48; n < 72; ++n) if (! isChordKey (n) && isFree (n)) if (const auto f = fingerChord (n); f.mask == c.mask && f.root == c.root) return n;
        return -1;
    }
    int voiced (const Chord& c, int lowest, std::array<int, theory::kMaxChordNotes>& v) const { return theory::voice (c, lowest, spreadRef.get() * 0.01f, invertRef.getInt(), doubleRef.getInt(), v.data()); }
    /** Whether keys can make it sound as it is. */
    bool canPlay (const Chord& c) const
    {
        if (oneRef.getBool()) return fingerFor (c) >= 0;
        for (int i = 0; i < 12; ++i) if (c.has (i) && ! isFree (60 + i)) return false;
        return ! c.isEmpty();
    }
    /** What makes a chord sound: its pad, one finger, or its notes. */
    Hand keysFor (const Chord& c) const
    {
        for (int i = 0; i < (int) pads.size(); ++i) if (pads[(size_t) i] == c) return { i, {} };
        if (oneRef.getBool()) { const int n = fingerFor (c); return { -1, n >= 0 ? std::vector<int> { n } : std::vector<int>() }; }
        // an octave higher where one of its notes would be the key of a pad
        std::vector<int> keys;
        std::array<int, theory::kMaxChordNotes> v {};
        for (int lowest = 48; lowest <= 72; lowest += 12)
        {
            keys.assign (v.begin(), v.begin() + voiced (c, lowest, v));
            if (std::none_of (keys.begin(), keys.end(), [this] (int k) { return isChordKey (k); })) break;
        }
        return { -1, keys };
    }
    std::array<Chord, 3> findNext() const
    {
        auto v = theory::suggest (shown, key, scale, size);
        if (! oneRef.getBool() && ! holdRef.getBool()) return v;
        // only what the keys can play is a suggestion; other steps of the scale take the place of the rest
        std::vector<Chord> found;
        auto add = [&] (const Chord& c)
        {
            if (found.size() < 3 && ! c.isEmpty() && canPlay (c) && c.mask != shown.mask
                && std::none_of (found.begin(), found.end(), [&] (auto& f) { return f.mask == c.mask; })) found.push_back (c);
        };
        for (auto& c : v) add (c);
        for (int d : { 5, 7, 9, 2, 0, 4, 10 }) add (oneRef.getBool() ? fingerChord (48 + (key + d) % 12) : theory::diatonic (60 + key + d, key, scale, size));
        for (size_t i = 0; i < found.size(); ++i) v[i] = found[i];
        return v;
    }
};

//==============================================================================
/** Draws thin closed lines of one colour straight into the pixels of a picture: the background is thirty lines around the window, and as
    paths they would take longer than a frame lasts. Where two pieces meet the stronger pixel stays, so they need not fit exactly. */
class Plot
{
public:
    void begin (juce::Rectangle<float> area_, float scale_, juce::Colour c)
    {
        area = area_;
        scale = scale_;
        const int w = juce::jmax (1, juce::roundToInt (area.getWidth() * scale)), h = juce::jmax (1, juce::roundToInt (area.getHeight() * scale));
        if (image.getWidth() != w || image.getHeight() != h) image = juce::Image (juce::Image::ARGB, w, h, false);
        pixels.emplace (image, juce::Image::BitmapData::readWrite);
        for (int y = 0; y < h; ++y) juce::zeromem (pixels->getLinePointer (y), (size_t) w * sizeof (juce::PixelARGB));
        if (c != colour) { colour = c; for (int i = 0; i < 256; ++i) shades[(size_t) i] = c.withAlpha ((juce::uint8) i).getPixelARGB(); }
    }
    /** `alphaAt` (x, y): how strong the line is there. */
    template <typename Alpha>
    void closedLine (const std::vector<juce::Point<float>>& p, float lineWidth, Alpha&& alphaAt)
    {
        for (size_t i = 0; i < p.size(); ++i)
        {
            const auto a = p[i], b = p[i + 1 < p.size() ? i + 1 : 0];
            if (const float alpha = alphaAt ((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f); alpha > 0.004f)
                piece ((a - area.getPosition()) * scale, (b - area.getPosition()) * scale, lineWidth * scale * 0.5f, alpha * 255.0f);
        }
    }
    void end() { pixels.reset(); }
    void draw (juce::Graphics& g) const
    {
        if (image.isValid()) g.drawImageTransformed (image, juce::AffineTransform::scale (1.0f / scale).translated (area.getX(), area.getY()));
    }
    float getScale() const noexcept { return scale; }
private:
    juce::Rectangle<float> area;
    float scale = 0.0f;
    juce::Image image;
    std::optional<juce::Image::BitmapData> pixels;
    juce::Colour colour;
    std::array<juce::PixelARGB, 256> shades;

    void piece (juce::Point<float> a, juce::Point<float> b, float half, float alpha)
    {
        const auto w = (float) pixels->width + 2.0f, h = (float) pixels->height + 2.0f;
        if ((a.y < -2.0f && b.y < -2.0f) || (a.y > h && b.y > h) || (a.x < -2.0f && b.x < -2.0f) || (a.x > w && b.x > w)) return;
        // along the longer axis, half a pixel longer at both ends
        const bool flat = std::abs (b.x - a.x) >= std::abs (b.y - a.y);
        if (! flat) { std::swap (a.x, a.y); std::swap (b.x, b.y); }
        if (b.x < a.x) std::swap (a, b);
        const int along = flat ? pixels->width : pixels->height, across = flat ? pixels->height : pixels->width;
        const float slope = b.x - a.x > 1.0e-4f ? (b.y - a.y) / (b.x - a.x) : 0.0f, thick = half * std::sqrt (1.0f + slope * slope);
        const int first = juce::jmax (0, (int) std::ceil (a.x - 1.0f)), last = juce::jmin (along - 1, (int) std::ceil (b.x) - 1);
        const auto step = (std::ptrdiff_t) (flat ? pixels->lineStride : pixels->pixelStride), next = (std::ptrdiff_t) (flat ? pixels->pixelStride : pixels->lineStride);
        auto* line = pixels->data + first * next;
        float lo = a.y + slope * ((float) first + 0.5f - a.x) - thick;
        for (int i = first; i <= last; ++i, lo += slope, line += next)
        {
            const float hi = lo + 2.0f * thick;
            for (int j = juce::jmax (0, (int) lo); j < across && (float) j < hi; ++j)
            {
                const int strength = (int) (alpha * (juce::jmin ((float) j + 1.0f, hi) - juce::jmax ((float) j, lo)) + 0.5f);
                auto* pixel = reinterpret_cast<juce::PixelARGB*> (line + j * step);
                if (pixel->getAlpha() < strength) *pixel = shades[(size_t) juce::jmin (255, strength)];
            }
        }
    }
};

/** The rings behind everything. */
class Rings
{
public:
    /** Between the panels at the sides; further out they have faded. */
    static juce::Rectangle<int> getArea() { return { 160, 0, 960, 616 }; }
    /** True if the picture is a new one. It is made 20 times a second while they swell and 15 times while they only breathe: they move
        less than half a pixel in that time. */
    bool tick (double dt, const std::array<float, 12>& level, bool sounding)
    {
        since += dt;
        if (since < (swelling ? 0.049 : 0.065)) return false;
        const auto step = (float) std::exchange (since, 0.0);
        bool moves = false;
        for (size_t i = 0; i < 12; ++i)
        {
            const float before = swell[i];
            swell[i] += (level[i] - before) * (1.0f - std::exp (-3.5f * step));
            if (std::abs (level[i] - swell[i]) < 0.004f) swell[i] = level[i];
            moves = moves || ! juce::exactlyEqual (before, swell[i]);
        }
        swelling = moves;
        speed += ((sounding ? 1.0f : 0.0f) - speed) * (1.0f - std::exp (-2.0f * step));
        if (! sounding && speed < 0.02f) speed = 0.0f;
        breath += speed * step * 0.45f;
        moves = moves || speed > 0.0f || ! drawn;
        if (moves) stale = drawn = true;
        return moves;
    }
    void draw (juce::Graphics& g)
    {
        const float scale = g.getInternalContext().getPhysicalPixelScaleFactor();
        if (stale || std::abs (scale - plot.getScale()) > 0.001f) redraw (scale);
        plot.draw (g);
    }
private:
    static constexpr int kSteps = 220, kRings = 32;
    std::array<float, 12> swell {};
    float speed = 0.0f, breath = 0.0f;
    double since = 1.0;
    bool stale = true, drawn = false, swelling = false;
    Plot plot;
    std::vector<juce::Point<float>> line;

    void redraw (float scale)
    {
        stale = false;
        struct Table { std::array<float, kSteps> sin1, cos1, sin4, cos4, sin6, cos6, sin9, cos9; };
        static const Table t = []
        {
            Table a;
            for (int i = 0; i < kSteps; ++i)
            {
                const auto k = (size_t) i;
                const float th = juce::MathConstants<float>::twoPi * (float) i / (float) kSteps;
                a.sin1[k] = std::sin (th); a.cos1[k] = std::cos (th); a.sin4[k] = std::sin (4.0f * th); a.cos4[k] = std::cos (4.0f * th);
                a.sin6[k] = std::sin (6.0f * th); a.cos6[k] = std::cos (6.0f * th); a.sin9[k] = std::sin (9.0f * th); a.cos9[k] = std::cos (9.0f * th);
            }
            return a;
        }();
        std::array<float, kSteps> hills {};
        for (int pc = 0; pc < 12; ++pc)
            if (swell[(size_t) pc] > 0.001f)
                for (int i = 0; i < kSteps; ++i)
                {
                    float d = (float) i / (float) kSteps - (float) pc / 12.0f;
                    d = (d - std::round (d)) * juce::MathConstants<float>::twoPi / 0.42f;
                    hills[(size_t) i] += swell[(size_t) pc] * std::exp (-d * d);
                }

        plot.begin (getArea().toFloat(), scale, ivory());
        line.resize ((size_t) kSteps);
        for (int ring = 0; ring < kRings - 1; ++ring)           // (the last has faded out)
        {
            const float far = (float) ring / (float) (kRings - 1), r = 250.0f + 310.0f * far, height = 12.0f + 24.0f * far;
            const float p6 = far * 5.0f + breath, p9 = -far * 7.0f - breath * 1.3f, p4 = far * 3.0f + breath * 0.7f;
            const float s6 = 0.4f * std::sin (p6), c6 = 0.4f * std::cos (p6), s9 = 0.3f * std::sin (p9), c9 = 0.3f * std::cos (p9), s4 = 0.45f * std::sin (p4), c4 = 0.45f * std::cos (p4);
            for (size_t i = 0; i < (size_t) kSteps; ++i)
            {
                const float ripple = t.sin6[i] * c6 + t.cos6[i] * s6 + t.sin9[i] * c9 + t.cos9[i] * s9 + t.sin4[i] * c4 + t.cos4[i] * s4;
                const float at = r + height * (hills[i] * 1.15f + ripple * 0.38f);
                line[i] = { kMiddle.x + at * t.sin1[i], kMiddle.y - at * t.cos1[i] };
            }
            // fading towards both sides, and where the view ends above the keys
            const float alpha = 0.225f * (1.0f - far), left = kMiddle.x - r, slope = 1.0f / (0.4f * r);
            plot.closedLine (line, 0.9f, [=] (float x, float y) { return alpha * juce::jlimit (0.0f, 1.0f, juce::jmin ((x - left) * slope, (left + 2.0f * r - x) * slope, (614.0f - y) / 40.0f)); });
        }
        plot.end();
    }
};

//==============================================================================
constexpr int kCycle = 128;
/** One cycle of what a source plays at `place` (0..1), about -1..1, whatever its type. False: nothing there. */
bool readCycle (const SourceData& d, SourceType type, float place, std::array<float, kCycle>& out)
{
    place = juce::jlimit (0.0f, 1.0f, place);
    if (type == SourceType::wavetable)
    {
        if (d.table == nullptr || d.table->numFrames < 1) return false;
        const float at = place * (float) (d.table->numFrames - 1);
        const int f = (int) at, g = juce::jmin (f + 1, d.table->numFrames - 1);
        const auto *a = d.table->cycle (f, 5), *b = d.table->cycle (g, 5);          // 32 harmonics: more than the ring can show
        for (int i = 0; i < kCycle; ++i) { const int k = i * (Wavetable::kSize / kCycle); out[(size_t) i] = juce::jlimit (-1.2f, 1.2f, a[k] + (at - (float) f) * (b[k] - a[k])); }
        return true;
    }
    if (type == SourceType::spectral)
    {
        if (d.spectrum == nullptr || d.spectrum->numFrames < 1) return false;
        static const auto sine = [] { std::array<float, kCycle> s; for (int i = 0; i < kCycle; ++i) s[(size_t) i] = std::sin (juce::MathConstants<float>::twoPi * (float) i / (float) kCycle); return s; }();
        const auto* m = d.spectrum->frame (juce::roundToInt (place * (float) (d.spectrum->numFrames - 1)));
        out.fill (0.0f);
        for (int k = 0; k < 24; ++k) for (int i = 0; i < kCycle; ++i) out[(size_t) i] += m[k] * sine[(size_t) (((k + 1) * i + 7 * k * k) % kCycle)];
    }
    else
    {
        if (d.sample == nullptr || d.sample->length() < 64) return false;
        // one period of the recording's note, its end led over into its beginning
        const auto& s = *d.sample;
        const auto period = juce::jmin ((float) s.length() * 0.4f, (float) (s.sampleRate / juce::MidiMessage::getMidiNoteInHertz (s.root)));
        const float from = period + place * ((float) s.length() - 2.0f * period - 2.0f);
        const auto* x = s.audio.getReadPointer (0);
        auto sample = [&] (float at) { const int k = juce::jlimit (0, s.length() - 2, (int) at); return x[k] + (at - (float) k) * (x[k + 1] - x[k]); };
        for (int i = 0; i < kCycle; ++i)
        {
            const float u = (float) i / (float) kCycle, at = from + u * period, mix = juce::jmax (0.0f, (u - 0.7f) / 0.3f);
            out[(size_t) i] = sample (at) + mix * (sample (at - period) - sample (at));
        }
    }
    float peak = 0.02f;
    for (float v : out) peak = juce::jmax (peak, std::abs (v));
    for (auto& v : out) v /= peak;
    return true;
}

/** Takes the edges off a cycle: what is above its first dozen harmonics would only look torn on so small a ring. */
void soften (std::array<float, kCycle>& c)
{
    constexpr int reach = 3;
    for (int pass = 0; pass < 2; ++pass)
    {
        const auto from = c;
        for (int i = 0; i < kCycle; ++i)
        {
            float sum = 0.0f;
            for (int k = -reach; k <= reach; ++k) sum += from[(size_t) ((i + k + kCycle) % kCycle)];
            c[(size_t) i] = sum / (float) (2 * reach + 1);
        }
    }
}

/** Twelve notes in a circle with the chord as a polygon. Press a note to add it to the selected chord or take it out, drag it to move it. */
class PitchCircle : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit PitchCircle (Harmony& h) : harmony (h)
    {
        setComponentID ("circle");
        setTitle ("Notes of the chord");
        setBounds (disc (kMiddle, (float) kHalf).toNearestInt());
    }
    void tick (double dt)
    {
        Still now { harmony.shown, triadOf (harmony.next[0]), triadOf (harmony.next[1]), harmony.key, harmony.scale, harmony.flats, over };
        if (! (now == still)) { still = now; order = notesOf (still.chord); repaint(); }

        if ((since += dt) < 0.032) return;
        const float ease = 1.0f - std::exp (-14.0f * (float) std::exchange (since, 0.0));
        for (int pc = 0; pc < 12; ++pc)
        {
            auto& a = arcs[(size_t) pc];
            const float target = harmony.level[(size_t) pc];
            a.length = std::abs (target - a.length) < 0.004f ? target : a.length + (target - a.length) * ease;
            if (std::abs (a.length - a.drawn) * 15.0f < 0.15f && (a.length > 0.0f || a.drawn <= 0.0f)) continue;
            a.drawn = a.length;
            repaint (arc (centre(), kRim, (float) pc * 30.0f - 15.0f, (float) pc * 30.0f + 15.0f).getBounds().expanded (6.0f).getSmallestIntegerContainer());
        }
        followWave();
    }
    void paint (juce::Graphics& g) override
    {
        picture.draw (g, *this, getLocalBounds(), still, [this] (juce::Graphics& p) { paintStill (p); });
        for (size_t i = 0; i < order.size(); ++i)
        {
            const float length = arcs[(size_t) order[i]].drawn, middle = (float) order[i] * 30.0f;
            if (length < 0.02f) continue;
            const auto colour = noteColour ((int) i);
            g.setColour (colour.withAlpha (0.28f));
            g.strokePath (arc (centre(), kRim, middle - 15.0f * length, middle + 15.0f * length), rounded (8.0f));
            g.setColour (colour);
            g.strokePath (arc (centre(), kRim, middle - 14.0f * length, middle + 14.0f * length), rounded (3.5f));
        }
        if (waves.empty() || ! g.clipRegionIntersects (waveArea().getSmallestIntegerContainer())) return;
        const float scale = g.getInternalContext().getPhysicalPixelScaleFactor();
        if (wavesStale || std::abs (scale - plot.getScale()) > 0.001f)
        {
            wavesStale = false;
            plot.begin (waveArea(), scale, ivory());
            for (size_t j = waves.size() - 1; j > 0; --j) plot.closedLine (waves[j], 0.8f, [j] (float, float) { return 0.5f - 0.045f * (float) j; });
            plot.end();
            front = lineThrough (waves[0]);
            front.closeSubPath();
        }
        plot.draw (g);
        g.setColour (white());
        g.strokePath (front, rounded (2.0f));
    }
    bool hitTest (int x, int y) override { return juce::Point<int> (x, y).toFloat().getDistanceFrom (centre()) < kRim; }
    juce::String getTooltip() override
    {
        if (over < 0) return {};
        const auto c = harmony.getSelected();
        if (c.isEmpty()) return "Press to add the note to a new chord";
        return c.has (over) ? "Press to take the note out of " + harmony.nameOf (c) + ", drag to move it" : "Press to add the note to " + harmony.nameOf (c);
    }
    void mouseMove (const juce::MouseEvent& e) override { setOver (noteAt (e.position)); }
    void mouseExit (const juce::MouseEvent&) override { if (! moving) setOver (-1); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        pressed = noteAt (e.position);
        moving = false;
        setOver (pressed);
        if (pressed >= 0 && e.mods.isPopupMenu()) st::showMenu (menuFor (std::exchange (pressed, -1)), this, {}, true);
    }
    juce::PopupMenu menuFor (int pc)
    {
        const auto c = harmony.getSelected();
        const auto name = signs (theory::pitchName (pc, harmony.flats));
        juce::PopupMenu m;
        const juce::Component::SafePointer<PitchCircle> safe (this);
        auto edit = [safe, pc] (auto change) { return [safe, pc, change] { if (safe != nullptr) change (safe->harmony, pc); }; };
        m.addSectionHeader (c.isEmpty() ? "New chord" : harmony.nameOf (c));
        if (! c.has (pc)) m.addItem ("Add " + name, edit ([] (Harmony& h, int n) { h.toggle (n); }));
        else
        {
            m.addItem ("Take " + name + " out", notesOf (c).size() > 1, false, edit ([] (Harmony& h, int n) { h.toggle (n); }));
            m.addItem ("Make " + name + " the root", c.root != pc, false, edit ([] (Harmony& h, int n) { auto now = h.getSelected(); now.root = n; h.setSelected ("Chord root", now); }));
            m.addItem ("Make " + name + " the lowest note", c.bass != pc, false, edit ([] (Harmony& h, int n) { auto now = h.getSelected(); now.bass = n; h.setSelected ("Lowest note", now); }));
        }
        return m;
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (pressed < 0 || (! moving && e.getDistanceFromDragStart() < 5)) return;
        if (! moving)
        {
            before = harmony.getSelected();
            if (! before.has (pressed)) return;
            moving = true;
            written = before;
            at = pressed;
        }
        if (! (harmony.getSelected() == written)) { pressed = -1; return; }          // a preset was loaded meanwhile
        const auto d = e.position - centre();
        const int to = (juce::roundToInt (std::atan2 (d.x, -d.y) / juce::MathConstants<float>::twoPi * 12.0f) + 12) % 12;
        if (to == at || d.getDistanceFromOrigin() < 40.0f || (to != pressed && before.has (to))) return;
        written = to == pressed ? before : Harmony::moved (before, pressed, to);
        if (std::exchange (stepBegun, true)) harmony.putSelected (written);
        else harmony.setSelected ("Move note", written);
        at = to;
        setOver (to);
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (pressed >= 0 && ! moving && e.getDistanceFromDragStart() < 5) harmony.toggle (pressed);
        pressed = -1;
        moving = stepBegun = false;
        setOver (noteAt (e.position));
    }

private:
    static constexpr int kHalf = 228;
    static constexpr float kWaveReach = 118.0f;
    Harmony& harmony;
    struct Still
    {
        Chord chord, next1, next2;
        int key = -1, scale = 0;
        bool flats = false;
        int over = -1;
        bool operator== (const Still&) const = default;
    } still;
    st::StillPicture<Still> picture;
    std::vector<int> order;
    struct Arc { float length = 0.0f, drawn = 0.0f; };
    std::array<Arc, 12> arcs;
    double since = 1.0;
    int over = -1, pressed = -1, at = -1;
    bool moving = false, stepBegun = false;
    Chord before, written;                                      // the chord as the drag found it, and as it left it
    // the sound of the first source that is on, bent into a circle: now, and nine fainter ones on the way there
    struct Wave
    {
        const void* content = nullptr;
        int source = -1, type = -1, place = -1;
        bool operator== (const Wave&) const = default;
    } wave;
    std::vector<std::vector<juce::Point<float>>> waves;
    juce::Path front;
    Plot plot;
    bool wavesStale = true;

    juce::Point<float> centre() const { return { (float) kHalf, (float) kHalf }; }
    juce::Rectangle<float> waveArea() const { return disc (centre(), kWaveReach); }
    void setOver (int pc)
    {
        if (pc == over) return;
        over = pc;
        setMouseCursor (pc >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    }
    int noteAt (juce::Point<float> p) const
    {
        for (int i = 0; i < 12; ++i)
            if (p.getDistanceFrom (onCircle (centre(), kPoints, (float) i * 30.0f)) < 16.0f || p.getDistanceFrom (onCircle (centre(), kNames, (float) i * 30.0f)) < 19.0f) return i;
        return -1;
    }
    void followWave()
    {
        auto& proc = harmony.proc;
        int s = 0;
        while (s < kNumSources && ! proc.isOn (ids::source (s, "on"))) ++s;
        if (s == kNumSources) s = 0;
        const auto& feedback = proc.engine.feedback;
        const int newest = feedback.newest.load (std::memory_order_relaxed);
        const float place = harmony.sounding && newest >= 0 ? feedback.voices[(size_t) newest].position[(size_t) s].load (std::memory_order_relaxed)
                                                            : proc.getPlain (ids::source (s, "pos")) * 0.01f;
        const auto type = (SourceType) proc.getChoice (ids::source (s, "type"));
        const auto data = proc.library.get (s);
        const void* content = type == SourceType::wavetable ? (const void*) data.table.get() : type == SourceType::spectral ? (const void*) data.spectrum.get() : (const void*) data.sample.get();
        const Wave now { content, s, (int) type, juce::roundToInt (place * 500.0f) };
        if (now == wave) return;
        wave = now;
        waves.assign (10, {});
        for (size_t j = 0; j < waves.size(); ++j)
        {
            std::array<float, kCycle> cycle {};
            if (! readCycle (data, type, place - 0.07f * (float) j, cycle)) cycle.fill (0.0f);
            soften (cycle);
            const float r = 0.905f * (70.0f + 5.5f * (float) j);
            for (int i = 0; i < 3 * kCycle; ++i) waves[j].push_back (onCircle (centre(), r + 10.0f * cycle[(size_t) (i % kCycle)], 360.0f * (float) i / (float) (3 * kCycle)));
        }
        wavesStale = true;
        repaint (waveArea().getSmallestIntegerContainer());
    }
    void paintStill (juce::Graphics& g) const
    {
        const auto& theme = st::Theme::get();
        const auto c = centre();
        g.setColour (theme.bg0.interpolatedWith (theme.bg1, 0.5f).withAlpha (0.92f));
        g.fillEllipse (disc (c, kRim));
        g.setColour (juce::Colours::white.withAlpha (0.1f));
        g.drawEllipse (disc (c, kRim), 1.0f);
        juce::Path ticks;
        for (int i = 0; i < 120; ++i)
        {
            ticks.startNewSubPath (onCircle (c, 213.6f, (float) i * 3.0f));
            ticks.lineTo (onCircle (c, i % 10 == 0 ? 204.5f : 209.1f, (float) i * 3.0f));
        }
        g.setColour (theme.silkTick);
        g.strokePath (ticks, rounded (1.0f));

        // where the chord can go next, behind the one that is there
        for (int i = 0; i < 2; ++i)
        {
            juce::Path dashed;
            const float dashes[] = { 2.0f, 5.0f };
            rounded (1.2f).createDashedStroke (dashed, polygon (c, kPoints, i == 0 ? still.next1 : still.next2), dashes, 2);
            g.setColour (source (i == 0 ? 2 : 1).withAlpha (0.6f));
            g.fillPath (dashed);
        }
        const auto shape = polygon (c, kPoints, still.chord);
        g.setColour (ivory().withAlpha (0.05f));
        g.fillPath (shape);
        g.setColour (ivory().withAlpha (0.65f));
        g.strokePath (shape, rounded (1.4f));

        for (int pc = 0; pc < 12; ++pc)
        {
            const float angle = (float) pc * 30.0f;
            const auto name = onCircle (c, kNames, angle), point = onCircle (c, kPoints, angle);
            const auto in = std::find (order.begin(), order.end(), pc);
            const bool held = in != order.end(), hover = still.over == pc;
            fitted (g, signs (theory::pitchName (pc, still.flats)), name.x, name.y + (held ? 6.0f : 4.5f), held ? 16.0f : 12.0f, held || hover ? white() : dim(), 60.0f, Anchor::centre, held ? Weight::bold : Weight::medium);
            if (! held)
            {
                g.setColour (hover ? white() : theme.silkTick);
                g.fillEllipse (disc (point, hover ? 3.5f : 2.0f));
                continue;
            }
            const auto colour = noteColour ((int) (in - order.begin()));
            g.setColour (colour.withAlpha (hover ? 0.34f : 0.2f));
            g.fillEllipse (disc (point, hover ? 14.0f : 12.0f));
            g.setColour (colour);
            g.fillEllipse (disc (point, 5.5f));
            g.setColour (white());
            g.fillEllipse (disc (point, 2.0f));
        }

        if (still.chord.isEmpty())
        {
            text (g, "No chord yet", c.x, c.y - 1.0f, 12.0f, white(), Anchor::centre);
            text (g, "Press notes", c.x, c.y + 15.0f, 10.5f, quiet(), Anchor::centre);
            return;
        }
        fitted (g, harmony.nameOf (still.chord), c.x, c.y + 3.0f, 32.0f, white(), 95.0f, Anchor::centre, Weight::bold, 0.36f);
        const auto detail = signs (theory::chordDetail (still.chord, still.key, still.scale));
        if (width (detail, 11.0f) <= 92.0f) { fitted (g, detail, c.x, c.y + 22.0f, 11.0f, quiet()); return; }
        fitted (g, detail.upToFirstOccurrenceOf (",", false, false), c.x, c.y + 19.0f, 10.0f, quiet(), 92.0f);
        fitted (g, detail.fromFirstOccurrenceOf (",", false, false).trim(), c.x, c.y + 32.0f, 10.0f, quiet(), 78.0f);
    }
};

//==============================================================================
/** Key and scale in one slot, one menu. */
class KeyChoice : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit KeyChoice (Harmony& h) : harmony (h), key (h.proc, ids::key), scale (h.proc, ids::scale)
    {
        setComponentID ("key");
        setTitle ("Key and scale");
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        setTooltip ("The key and scale that one-finger chords, suggestions and progressions are built in");
    }
    void tick()
    {
        const auto kind = scale.param.getCurrentValueAsText();
        if (const auto now = signs (key.param.getCurrentValueAsText()) + " " + kind.toLowerCase(); now != shown) { shown = now; repaint(); }
    }
    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        slot (g, r, isMouseOver());
        fitted (g, shown, 8.0f, r.getCentreY() + 3.8f, 10.5f, isMouseOver() ? white() : ink(), r.getRight() - 24.0f, Anchor::left);
        menuArrow (g, { r.getRight() - 10.0f, r.getCentreY() }, isMouseOver() ? white() : quiet());
    }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDown (const juce::MouseEvent&) override { st::showMenu (menu(), this); }
    juce::PopupMenu menu()
    {
        juce::PopupMenu m, keys;
        const juce::Component::SafePointer<KeyChoice> safe (this);
        const auto names = key.param.getAllValueStrings(), scales = scale.param.getAllValueStrings();
        for (int i = 0; i < names.size(); ++i) keys.addItem (signs (names[i]), true, i == harmony.key, [safe, i] { if (safe != nullptr) safe->key.set ((float) i); });
        m.addSubMenu ("Key: " + signs (key.param.getCurrentValueAsText()), keys);
        m.addSeparator();
        for (int i = 0; i < scales.size(); ++i) m.addItem (scales[i], true, i == harmony.scale, [safe, i] { if (safe != nullptr) safe->scale.set ((float) i); });
        return m;
    }
private:
    Harmony& harmony;
    Linked key, scale;
    juce::String shown;
};

/** A chord that could follow: sounds while it is pressed, a double click or a drag puts it on a pad. */
class NextChord : public juce::Component, public juce::SettableTooltipClient
{
public:
    NextChord (Harmony& h, int i) : harmony (h), index (i)
    {
        setComponentID ("next" + juce::String (i));
        setTitle ("Suggested chord " + juce::String (i + 1));
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }
    void tick()
    {
        const auto name = shortName (chord(), harmony.flats);
        if (chord() == known && name == shown) return;
        known = chord();
        shown = name;
        setTooltip (harmony.nameOf (known) + ": hold to hear it, double-click to add it to the pads, or drag it onto one");
        repaint();
    }
    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        const bool over = isMouseOverOrDragging();
        slot (g, r, over, index < 2 ? source (index == 0 ? 2 : 1) : juce::Colour());
        fitted (g, shown, r.getCentreX(), r.getCentreY() + 3.7f, 10.5f, index < 2 || over ? white() : quiet(), r.getWidth() - 7.0f);
    }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (! e.mods.isPopupMenu()) { harmony.playSuggestion (index); repaint(); return; }
        juce::PopupMenu m;
        const juce::Component::SafePointer<NextChord> safe (this);
        m.addSectionHeader (harmony.nameOf (chord()));
        const bool full = (int) harmony.pads.size() >= kMaxChords;
        m.addItem ("Add to the pads", ! full, false, [safe, c = chord()] { if (safe != nullptr) safe->harmony.store (c, kMaxChords); });
        m.addItem ("Replace " + harmony.nameOf (harmony.getSelected()), ! harmony.pads.empty(), false, [safe, c = chord()] { if (safe != nullptr) safe->harmony.store (c, safe->harmony.selected); });
        st::showMenu (m, this, {}, true);
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu() || e.getDistanceFromDragStart() < 5) return;
        auto* container = juce::DragAndDropContainer::findParentDragContainerFor (this);
        if (container == nullptr || container->isDragAndDropActive()) return;
        juce::Image ghost (juce::Image::ARGB, 2 * getWidth(), 2 * getHeight(), true);
        {
            juce::Graphics p (ghost);
            p.addTransform (juce::AffineTransform::scale (2.0f));
            slot (p, getLocalBounds().toFloat(), true, source (index == 0 ? 2 : index == 1 ? 1 : 0));
            fitted (p, shown, (float) getWidth() * 0.5f, (float) getHeight() * 0.5f + 3.7f, 10.5f, white(), (float) getWidth() - 4.0f);
        }
        const auto c = chord();
        harmony.stop();
        container->startDragging (kDragged + juce::String (c.root) + "," + juce::String (c.bass) + "," + juce::String ((int) c.mask), this, juce::ScaledImage (ghost, 2.0), false, nullptr, &e.source);
    }
    void mouseUp (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) harmony.stop(); repaint(); }
    void mouseDoubleClick (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) harmony.storeSuggestion (index); }
private:
    Harmony& harmony;
    const int index;
    Chord known;
    juce::String shown;
    const Chord& chord() const { return harmony.next[(size_t) index]; }
};

//==============================================================================
/** The notes of the chord one after the other, as the strum plays them: where each begins, how hard it is struck. */
class StrumPicture : public juce::Component
{
public:
    explicit StrumPicture (Harmony& h) : harmony (h)
    {
        setComponentID ("strum");
        setInterceptsMouseClicks (false, false);
        int i = 0;
        for (auto* id : { "time", "lean", "loose", "slope", "order" }) refs[(size_t) i++].bind (h.proc.apvts, ids::strum (id));
    }
    void tick (double dt)
    {
        State now { harmony.numNotes, {} };
        for (size_t i = 0; i < refs.size(); ++i) now.values[i] = refs[i].get();
        if (! (now == state)) { state = now; repaint(); }
        if (harmony.strikes != seen) { seen = harmony.strikes; since = 0.0; repaint(); }
        else if (since >= 0.0)
        {
            since += dt;
            if (since > 0.0012 * (double) state.values[0] + 0.7) since = -1.0;
            repaint();
        }
    }
    void paint (juce::Graphics& g) override
    {
        // without a chord faintly for one of four notes: the dials below still show what they do
        const int n = state.notes > 0 ? state.notes : 4;
        const float shine = state.notes > 0 ? 1.0f : 0.3f;
        const auto [time, lean, loose, slope, order] = state.values;
        const float h = (float) getHeight(), row = juce::jmin (12.5f, 62.5f / (float) juce::jmax (1, n - 1)), middle = h * 0.5f, reach = 85.0f * std::sqrt (refs[0].param->convertTo0to1 (time));
        for (int i = 0; i < n; ++i)
        {
            // the same sums as the Performer's, the chance in them drawn once for all
            const int step = stepOf (i, n, (StrumOrder) juce::roundToInt (order));
            const float u = n > 1 ? (float) step / (float) (n - 1) : 0.0f, bend = 1.0f + 0.02f * std::abs (lean);
            const float place = lean < 0.0f ? std::pow (u, bend) : 1.0f - std::pow (1.0f - u, bend);
            static constexpr float chance[] = { 0.0f, 0.31f, -0.27f, 0.42f, -0.12f, -0.38f, 0.22f, -0.3f };
            const float at = juce::jlimit (0.0f, 1.1f, place + 0.008f * loose * chance[(size_t) step % 8] / (float) juce::jmax (1, n - 1));
            const float force = 0.01f * slope * (2.0f * u - 1.0f);                  // octaves of velocity
            float strength = 0.65f + 0.35f * std::tanh (7.5f * force), lit = 0.0f;
            if (since >= 0.0)
            {
                const auto past = (float) since - at * time * 0.001f;
                if (past < 0.0f) strength *= 0.4f;
                else lit = std::exp (-6.0f * past);
            }
            const float x = 10.0f + at * reach, y = middle + ((float) (n - 1) * 0.5f - (float) i) * row, thick = juce::jmin (6.0f, row * 0.62f) * std::exp2 (0.4f * force);
            const juce::Rectangle<float> bar (x, y - thick * 0.5f, 102.0f + 20.0f * u - x, thick);
            g.setColour (source (0).withAlpha (shine * (strength + (1.0f - strength) * lit)));
            g.fillRoundedRectangle (bar, thick * 0.5f);
            if (lit > 0.02f) { g.setColour (white().withAlpha (0.3f * lit)); g.fillEllipse (disc ({ x + 1.2f, y }, 3.0f + 4.0f * lit)); }
            g.setColour (white().withAlpha (shine));
            g.fillRoundedRectangle (bar.withWidth (2.5f), 1.2f);
        }
    }
private:
    Harmony& harmony;
    std::array<st::params::Ref, 5> refs;
    struct State { int notes = -1; std::array<float, 5> values {}; bool operator== (const State&) const = default; } state;
    int seen = 0;
    double since = -1.0;                                        // seconds since a chord was struck, -1 = over

    static int stepOf (int note, int n, StrumOrder order)
    {
        static constexpr int shuffled[] = { 2, 0, 5, 1, 4, 3, 7, 6 };
        switch (order)
        {
            case StrumOrder::down:    return n - 1 - note;
            case StrumOrder::outside: return note < (n + 1) / 2 ? 2 * note : 2 * (n - 1 - note) + 1;
            case StrumOrder::random:  { int k = 0; for (int i = 0; i < n; ++i) k += shuffled[i] < shuffled[note] ? 1 : 0; return k; }
            case StrumOrder::up: break;
        }
        return note;
    }
};

/** The notes the chord is played with, lowest at the bottom. */
class VoicingPicture : public juce::Component
{
public:
    explicit VoicingPicture (Harmony& h) : harmony (h) { setComponentID ("voicing"); setInterceptsMouseClicks (false, false); }
    void tick()
    {
        State now { harmony.numNotes, harmony.notes, harmony.flats };
        std::fill (now.notes.begin() + now.count, now.notes.end(), 0);
        if (! (now == state)) { state = now; repaint(); }
    }
    void paint (juce::Graphics& g) override
    {
        const int n = state.count;
        if (n == 0) text (g, "No chord yet", (float) getWidth() * 0.5f, (float) getHeight() * 0.5f + 3.5f, 10.0f, dim(), Anchor::centre);
        const float row = juce::jmin (15.0f, 75.0f / (float) juce::jmax (1, n - 1)), lowest = (float) getHeight() * 0.5f + 0.5f * (float) (n - 1) * row;
        for (int i = 0; i < n; ++i)
        {
            const float y = lowest - (float) i * row;
            if (i > 0) { g.setColour (juce::Colours::white.withAlpha (0.06f)); g.fillRect (6.0f, y + row * 0.5f - 0.5f, 120.0f, 1.0f); }
            g.setColour (source (0).withAlpha (n > 1 ? 0.4f + 0.5f * (float) i / (float) (n - 1) : 0.9f));
            g.fillRoundedRectangle (32.0f, y - 3.0f, 86.0f, 6.0f, 3.0f);
            fitted (g, signs (theory::noteName (state.notes[(size_t) i], state.flats)), 7.0f, y + 3.5f, 9.0f, quiet(), 24.0f, Anchor::left);
        }
    }
private:
    Harmony& harmony;
    struct State { int count = 0; std::array<int, theory::kMaxChordNotes> notes {}; bool flats = false; bool operator== (const State&) const = default; } state;
};

/** A dial for a few whole steps: it rests on them, also while it is dragged. */
class StepDial : public Dial
{
public:
    using Dial::Dial;
    void paint (juce::Graphics& g) override
    {
        const juce::ScopedValueSetter<float> onStep (normValue, param.convertTo0to1 (param.convertFrom0to1 (normValue)));
        Dial::paint (g);
    }
    void mouseUp (const juce::MouseEvent& e) override { Dial::mouseUp (e); normValue = param.getValue(); repaint(); }
};

/** "Velocity slope    +12%". */
class SlopeValue : public NumberSlot
{
public:
    explicit SlopeValue (Services& s) : NumberSlot (s, ids::strum ("slope"), "Velocity slope")
    {
        setComponentID ("slope");
        setTooltip ("Makes the later notes of a strum louder or softer. Drag up or down.");
    }
    void paint (juce::Graphics& g) override
    {
        const bool over = isMouseOver (true) || gestureActive;
        text (g, "Velocity slope", 0.0f, 11.0f, 11.0f, over ? white() : ink());
        text (g, minus (param.getCurrentValueAsText()), (float) getWidth(), 11.0f, 11.0f, over ? ivory() : white(), Anchor::right);
    }
};

//==============================================================================
/** Name of what a source plays; opens the menu of sounds. */
class SourceName : public juce::Component, public juce::SettableTooltipClient
{
public:
    SourceName (Services& s, int i) : services (s), index (i)
    {
        setComponentID ("sound" + juce::String (i));
        setTitle ("Source " + letter (i) + " sound");
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        setTooltip ("Choose what source " + letter (i) + " plays");
    }
    void tick()
    {
        auto& p = services.getProcessor();
        const auto name = p.library.describe (index, type());
        const bool lit = p.isOn (ids::source (index, "on"));
        if (name != shown || lit != on) { shown = name; on = lit; repaint(); }
    }
    void paint (juce::Graphics& g) override { text (g, shown, 0.0f, 12.0f, 11.0f, isMouseOver() ? white() : on ? ink() : dim(), Anchor::left, Weight::semibold, (float) getWidth()); }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDown (const juce::MouseEvent&) override { services.showContentMenu (index, type(), *this); }
private:
    Services& services;
    const int index;
    juce::String shown;
    bool on = false;
    SourceType type() const { return (SourceType) services.getProcessor().getChoice (ids::source (index, "type")); }
};

/** Level of a source: a line with a cap, the value below it while it is touched. */
class LevelSlider : public Control
{
public:
    LevelSlider (Services& s, int i)
        : Control (s.getProcessor().param (ids::source (i, "level")), s.getProcessor().undoManager), services (s), index (i), modTarget (target::source (i, target::level))
    {
        setComponentID ("level" + juce::String (i));
        setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
        extendContextMenu = [this] (juce::PopupMenu& m) { services.getMods().addMenuItems (m, modTarget); };
    }
    void tick()
    {
        const auto m = services.getMods().getDisplay (modTarget, normValue);
        const bool lit = services.getProcessor().isOn (ids::source (index, "on"));
        const float now = m.active ? m.current : -1.0f;
        if (lit != on || std::abs (now - live) > 0.004f || m.colour != liveColour) { on = lit; live = now; liveColour = m.colour; repaint(); }
    }
    void paint (juce::Graphics& g) override
    {
        const float x = kSide + normValue * kTravel, y = 9.0f;
        const bool over = isMouseOver (true) || gestureActive;
        auto bar = [&] (float thick, float to) { return juce::Rectangle<float> (kSide - thick * 0.5f, y - thick * 0.5f, to - kSide + thick, thick); };
        g.setColour (juce::Colour (0xff0c0b0e));
        g.fillRoundedRectangle (bar (4.0f, kSide + kTravel), 2.0f);
        g.setColour (on ? source (index) : dim());
        g.fillRoundedRectangle (bar (2.5f, x), 1.25f);
        if (live >= 0.0f) { g.setColour (liveColour); g.fillEllipse (disc ({ kSide + live * kTravel, y - 7.0f }, 1.8f)); }
        const juce::Rectangle<float> cap (x - 7.0f, y - 4.5f, 14.0f, 9.0f);
        g.setColour (st::Theme::get().silkCap.brighter (over ? 0.45f : 0.22f));
        g.fillRoundedRectangle (cap, 4.5f);
        g.setColour (over ? white() : quiet());
        g.drawRoundedRectangle (cap, 4.5f, 0.8f);
        if (over && ! valueEntry.isOpen())
        {
            const auto t = minus (param.getCurrentValueAsText());
            const float w = width (t, 10.0f) * 0.5f;
            text (g, t, juce::jlimit (w + 1.0f, (float) getWidth() - w - 1.0f, x), y + 17.0f, 10.0f, white(), Anchor::centre);
        }
    }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
        {
            showContextMenu ([this] (juce::PopupMenu& m) { m.addItem ("Enter value...", [safe = juce::Component::SafePointer<LevelSlider> (this)] { if (safe != nullptr) safe->type(); }); });
            return;
        }
        if (e.mods.isCommandDown() || e.mods.isAltDown()) { resetToDefault(); return; }
        grabbed = normValue;
        moved = false;
        path.start (e);
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu() || grabbed < 0.0f || (! moved && std::abs (e.getDistanceFromDragStartX()) < 2)) return;
        if (! std::exchange (moved, true))
        {
            // beside the cap: it comes to the mouse first
            beginEdit();
            if (const float at = e.mouseDownPosition.x - kSide; std::abs (at - grabbed * kTravel) > 8.0f) grabbed = juce::jlimit (0.0f, 1.0f, at / kTravel);
        }
        setNormalisedDuringEdit (grabbed + path.to (e).x / kTravel);
    }
    void mouseUp (const juce::MouseEvent&) override
    {
        grabbed = -1.0f;
        endEdit();
        repaint();
    }
    void mouseDoubleClick (const juce::MouseEvent& e) override { if (! e.mods.isAnyModifierKeyDown()) type(); }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        if (! gestureActive) turn.move (param, juce::jlimit (-0.08f, 0.08f, WheelTurn::amount (w) * 0.2f) * (e.mods.isShiftDown() ? 0.1f : 1.0f));
    }
private:
    static constexpr float kSide = 12.0f, kTravel = 122.0f;
    Services& services;
    const int index, modTarget;
    bool on = false, moved = false;
    float live = -1.0f, grabbed = -1.0f;
    DragPath path;
    juce::Colour liveColour;
    void type() { openValueEntry ({ getWidth() / 2 - 34, 0, 68, 18 }); }
};

//==============================================================================
/** What a macro moves, in as few words as possible: "Filter 1 Cutoff" -> "Cutoff", "Reverb Mix" -> "Reverb", a warp by its name. */
juce::String shortTarget (StSynthProcessor& p, int t)
{
    if (t < target::subLevel)
    {
        const int s = t / target::numPerSource, w = t % target::numPerSource;
        if (w == target::warp1 || w == target::warp2)
            if (const auto id = ids::source (s, w == target::warp1 ? "w1t" : "w2t"); p.getChoice (id) != (int) Warp::off) return p.param (id).getCurrentValueAsText();
    }
    auto n = p.param (target::id (t)).getName (48);
    if (n.startsWith ("Filter ")) n = n.substring (9);
    else if (t < target::subLevel) n = n.substring (2);
    else if (n.startsWith ("Blend ")) n = n.substring (6);
    for (auto* rest : { " Mix", " Amount" }) if (n.endsWith (rest)) n = n.dropLastCharacters ((int) std::strlen (rest));
    return n;
}

/** A large dial: ticks, number, its name, and below it what it moves. A double click on the name renames it. */
class MacroDial : public st::Knob
{
public:
    MacroDial (Harmony& h, int m) : Knob (h.proc.param (ids::macro (m)), &h.proc.undoManager), harmony (h), index (m)
    {
        setComponentID ("macro" + juce::String (m));
        setSize (Size::mini);
        setDialSize (2.0f * kRadius);
        setCaptionOverlap ((float) (2 * kMiddleY - kHeight));                       // the dial's middle lies at kMiddleY
        extendContextMenu = [safe = juce::Component::SafePointer<MacroDial> (this)] (juce::PopupMenu& menu)
        {
            menu.addItem ("Rename...", [safe] { if (safe != nullptr) safe->rename(); });
        };
    }
    void placeAt (float x, float y) { setBounds (juce::roundToInt (x) - kWidth / 2, juce::roundToInt (y) - kMiddleY, kWidth, kHeight); }
    void tick()
    {
        if (known == harmony.patchVersion) return;
        known = harmony.patchVersion;
        name = harmony.proc.patch.getMacroName (index);
        setTitle (name);
        juce::StringArray moves, all;
        for (auto& r : harmony.proc.patch.getRoutesFrom (srcMacro + index))
        {
            if (! r.on) continue;
            const auto moved = shortTarget (harmony.proc, r.target);
            moves.addIfNotAlreadyThere (isAnotherOf (moved, r.target) ? letter (r.target / target::numPerSource) + " " + moved : moved);
            all.add (harmony.proc.param (target::id (r.target)).getName (48) + (r.depth < 0.0f ? minus (" -") : " +") + juce::String (std::abs (juce::roundToInt (r.depth * 100.0f))) + "%");
        }
        // at most two by name, fewer if they are long
        caption = "Moves nothing yet";
        for (int n = juce::jmin (2, moves.size()); n > 0; --n)
        {
            const int more = moves.size() - n;
            caption = moves.joinIntoString (", ", 0, n) + (more > 0 ? " and " + juce::String (more) + " more" : juce::String());
            if (width (caption, 11.0f) <= (float) kWidth) break;
        }
        connected = moves.size() > 0;
        setTooltip (connected ? name + " moves " + all.joinIntoString (", ") : "To let " + name + " move something, drag its ring on the Home view onto a knob");
        repaint();
    }
    void paint (juce::Graphics& g) override
    {
        const State now { normValue, isShowingValue(), name, caption };
        base.draw (g, *this, getLocalBounds(), 0, [] (juce::Graphics& p) { paintBase (p); });
        picture.draw (g, *this, getLocalBounds(), now, [this] (juce::Graphics& p) { paintValue (p); });
    }
    bool hitTest (int x, int y) override
    {
        return juce::Point<int> (x, y).toFloat().getDistanceFrom (middle()) < kRadius + 2.0f || (y > kMiddleY + 72 && std::abs (x - kWidth / 2) < 80);
    }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu()) return;
        if (nameArea().contains (e.getPosition())) rename();
        else openValueEntry ({ kWidth / 2 - 32, kMiddleY - 14, 64, 22 });
    }
private:
    /** Whether another macro moves the same of another source: then the name alone would not tell them apart. */
    bool isAnotherOf (const juce::String& what, int t) const
    {
        if (t >= target::subLevel) return false;
        const auto routes = harmony.proc.patch.getRoutes();
        return std::any_of (routes.begin(), routes.end(), [&] (const ModRoute& r)
        {
            return r.on && r.source >= srcMacro && r.source < srcVelocity && r.source != srcMacro + index && r.target != t && r.target < target::subLevel && shortTarget (harmony.proc, r.target) == what;
        });
    }
    static constexpr float kRadius = 66.0f;
    static constexpr int kWidth = 184, kHeight = 188, kMiddleY = 90;
    Harmony& harmony;
    const int index;
    int known = -1;
    juce::String name, caption;
    bool connected = false;
    st::ValueEntry nameEntry;
    struct State { float value; bool hover; juce::String name, caption; bool operator== (const State& o) const { return juce::exactlyEqual (value, o.value) && hover == o.hover && name == o.name && caption == o.caption; } };
    st::StillPicture<int> base;
    st::StillPicture<State> picture;

    static juce::Point<float> middle() { return { (float) kWidth * 0.5f, (float) kMiddleY }; }
    static juce::Rectangle<int> nameArea() { return { kWidth / 2 - 42, kMiddleY + 29, 84, 18 }; }
    void rename()
    {
        nameEntry.open (*this, nameArea(), name, [safe = juce::Component::SafePointer<MacroDial> (this)] (const juce::String& t)
        {
            if (safe == nullptr) return;
            auto& proc = safe->harmony.proc;
            proc.patch.beginStep ("Rename macro");
            proc.patch.setMacroName (safe->index, t);
        });
    }
    static void paintBase (juce::Graphics& g)
    {
        const auto& theme = st::Theme::get();
        const auto c = middle();
        juce::Path round;
        round.addEllipse (disc (c, kRadius));
        juce::DropShadow (juce::Colours::black.withAlpha (0.5f), 18, { 0, 6 }).drawForPath (g, round);
        g.setColour (theme.bg0);
        g.fillPath (round);
        g.setColour (juce::Colours::white.withAlpha (0.09f));
        g.drawEllipse (disc (c, kRadius - 0.5f), 1.0f);
        constexpr float face = 0.7f * kRadius;
        g.setGradientFill (juce::ColourGradient (theme.silkFaceTop, 0.0f, c.y - face, theme.silkFace, 0.0f, c.y + face, false));
        g.fillEllipse (disc (c, face));
        g.setColour (theme.silkOutline);
        g.strokePath (arc (c, face, -140.0f, 140.0f), rounded (1.0f));
    }
    void paintValue (juce::Graphics& g) const
    {
        const auto c = middle();
        const auto colour = macro (index);
        const float angle = -140.0f + 280.0f * normValue;
        juce::Path lit, unlit;
        for (int i = 0; i < 49; ++i)
        {
            const float t = (float) i / 48.0f, a = -140.0f + 280.0f * t;
            auto& p = t <= normValue ? lit : unlit;
            p.startNewSubPath (onCircle (c, kRadius - 5.0f, a));
            p.lineTo (onCircle (c, kRadius - (i % 12 == 0 ? 13.0f : 10.5f), a));
        }
        g.setColour (st::Theme::get().silkTick);
        g.strokePath (unlit, rounded (1.5f));
        g.setColour (colour);
        g.strokePath (lit, rounded (1.5f));
        if (normValue > 0.004f) g.strokePath (arc (c, 0.7f * kRadius - 3.5f, -140.0f, angle), rounded (3.0f));
        juce::Path mark;
        mark.startNewSubPath (onCircle (c, 0.7f * kRadius + 2.0f, angle));
        mark.lineTo (onCircle (c, kRadius - 4.0f, angle));
        g.setColour (white());
        g.strokePath (mark, rounded (isShowingValue() ? 3.2f : 2.6f));
        text (g, juce::String (juce::roundToInt (normValue * 100.0f)), c.x, c.y + 5.9f, 23.8f, white(), Anchor::centre, Weight::bold);
        text (g, "%", c.x, c.y + 21.1f, 11.2f, quiet(), Anchor::centre);
        fitted (g, name, c.x, c.y + 41.6f, 11.9f, colour, 74.0f, Anchor::centre, Weight::semibold, 0.8f);
        fitted (g, caption, c.x, c.y + 86.0f, 11.0f, connected ? quiet() : dim(), (float) kWidth);
    }
};

//==============================================================================
/** The eight chord keys. Hold one to hear it, drag it to another place; the first empty one takes a new chord. */
class PadRow : public juce::Component
{
public:
    explicit PadRow (Harmony& h) : harmony (h)
    {
        setComponentID ("pads");
        setInterceptsMouseClicks (false, true);
        for (int i = 0; i < kMaxChords; ++i) addAndMakeVisible (*pads.emplace_back (std::make_unique<Pad> (*this, i)));
        for (auto& p : pads) p->place();
    }
    void tick (double dt)
    {
        for (auto& p : pads)
        {
            if (p->isTaken() && ! isAsFound()) giveUp();
            if (! p->held && p->shift.tick (dt, 18.0f)) p->place();
            p->tick();
        }
    }
    /** What a right click on pad `i` offers. */
    juce::PopupMenu menuFor (int i)
    {
        const bool isChord = i < (int) harmony.pads.size(), full = (int) harmony.pads.size() >= kMaxChords;
        juce::PopupMenu m;
        const juce::Component::SafePointer<PadRow> safe (this);
        auto act = [safe] (std::function<void (PadRow&)> f) { return [safe, f] { if (safe != nullptr) f (*safe); }; };
        const auto heard = harmony.heard;
        const auto played = heard.isEmpty() ? juce::String() : " (" + harmony.nameOf (heard) + ")";
        const auto held = juce::String (harmony.sounding || heard.isEmpty() ? "what is held" : "what was played last") + played;
        if (isChord)
        {
            const auto c = harmony.pads[(size_t) i];
            m.addSectionHeader (harmony.nameOf (c));
            m.addItem ("Replace by " + held, ! heard.isEmpty(), false, act ([i, heard] (PadRow& r) { r.harmony.store (heard, i); }));
            juce::PopupMenu transpose;
            for (int d : { 7, 5, 4, 3, 2, 1, -1, -2, -3, -4, -5 })
            {
                const auto to = theory::transposed (c, d);
                transpose.addItem ((d > 0 ? "+" : "") + minus (juce::String (d)) + (std::abs (d) == 1 ? " semitone   " : " semitones   ") + harmony.nameOf (to),
                                   act ([i, to] (PadRow& r) { r.replace ("Transpose chord", i, to); }));
            }
            m.addSubMenu ("Transpose", transpose);
            m.addSeparator();
            m.addItem ("Copy", act ([c] (PadRow&) { copied = c; }));
        }
        else
        {
            m.addSectionHeader ("Add chord");
            m.addItem ("Add " + held, ! heard.isEmpty(), false, act ([heard] (PadRow& r) { r.harmony.store (heard, kMaxChords); }));
            for (auto& c : harmony.next) m.addItem ("Add " + harmony.nameOf (c), act ([c] (PadRow& r) { r.harmony.store (c, kMaxChords); }));
            m.addSeparator();
        }
        m.addItem ("Paste" + (copied.isEmpty() ? juce::String() : " " + harmony.nameOf (copied)), ! copied.isEmpty() && (isChord || ! full), false,
                   act ([i] (PadRow& r) { r.replace ("Paste chord", i, copied); }));
        if (isChord)
            m.addItem ("Clear", act ([i] (PadRow& r)
            {
                auto now = r.harmony.pads;
                if (i >= (int) now.size()) return;
                now.erase (now.begin() + i);
                r.harmony.setPads ("Clear chord", now, juce::jlimit (0, juce::jmax (0, (int) now.size() - 1), r.harmony.selected > i ? r.harmony.selected - 1 : r.harmony.selected));
            }));
        m.addSeparator();
        juce::PopupMenu list;
        list.addSectionHeader ("For all pads, in " + signs (theory::chordDetail ({}, harmony.key, harmony.scale)));
        for (auto& p : kProgressions)
        {
            const auto chords = harmony.progression (p);
            juce::StringArray names;
            for (auto& c : chords) names.add (harmony.nameOf (c));
            list.addItem (juce::String (p.name) + "   " + names.joinIntoString (", "), act ([chords, step = juce::String (p.name)] (PadRow& r) { r.harmony.setPads (step, chords, 0); }));
        }
        m.addSubMenu ("Progressions", list);
        return m;
    }
    static juce::Rectangle<float> padArea (int i) { return { 12.0f + 157.7f * (float) i, 524.0f, 151.5f, 86.0f }; }

private:
    class Pad : public juce::Component, public juce::SettableTooltipClient, public juce::DragAndDropTarget
    {
    public:
        Pad (PadRow& r, int i) : index (i), row (r), harmony (r.harmony) { setComponentID ("pad" + juce::String (i)); setTitle ("Chord pad " + juce::String (i + 1)); }
        st::Animated shift;                                     // away from its own place while the row is being sorted
        bool held = false;                                      // hangs on the mouse
        void place()
        {
            const auto r = padArea (index).translated (shift.current, 0.0f).expanded ((float) kMargin);
            const auto whole = r.getSmallestIntegerContainer();
            part = r.getX() - (float) whole.getX();
            setBounds (whole.withTrimmedBottom (juce::jmax (0, whole.getBottom() - 616)));
        }
        void tick()
        {
            const int count = (int) harmony.pads.size();
            State now;
            now.kind = index < count ? State::chord : index == count ? State::add : State::blank;
            if (now.kind == State::chord)
            {
                now.what = harmony.pads[(size_t) index];
                now.selected = index == harmony.selected;
                now.playing = harmony.plays (index);
                now.shown = harmony.showsHeard ? now.playing : now.selected;
            }
            now.flats = harmony.flats;
            now.onKey = harmony.arePadsOnKeys();
            now.over = now.kind != State::blank && isMouseOver();
            now.dropping = dropping;
            now.part = juce::roundToInt (part * 64.0f);
            if (now == state) return;
            if (now.kind != state.kind)
            {
                setMouseCursor (now.kind == State::blank ? juce::MouseCursor::NormalCursor : juce::MouseCursor::PointingHandCursor);
                setTooltip (now.kind == State::chord ? "Hold to play the chord, drag to move it, right-click for more" : now.kind == State::add ? "Adds the chord that is held, or the first suggestion" : "");
            }
            state = now;
            repaint();
        }
        void paint (juce::Graphics& g) override { picture.draw (g, *this, getLocalBounds(), state, [this] (juce::Graphics& p) { draw (p); }); }
        bool hitTest (int x, int y) override { return state.kind != State::blank && face().contains ((float) x, (float) y); }
        void mouseDown (const juce::MouseEvent& e) override
        {
            if (e.mods.isPopupMenu()) { st::showMenu (row.menuFor (index), this, {}, true); return; }
            adding = state.kind == State::add;
            if (! isChord()) return;
            harmony.select (index);
            harmony.playPad (index);
            pressed = true;
            row.sorted = harmony.pads;
        }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (! pressed || (! held && e.getDistanceFromDragStart() < 6)) return;
            if (! row.isAsFound()) { row.giveUp(); return; }
            if (! held) { held = true; harmony.stop(); toFront (false); setMouseCursor (juce::MouseCursor::DraggingHandCursor); }
            // (measured in the row: the pad itself moves)
            row.dragTo (*this, (float) (e.getEventRelativeTo (&row).x - e.getEventRelativeTo (&row).getMouseDownX()));
        }
        void mouseUp (const juce::MouseEvent& e) override
        {
            if (held && ! row.isAsFound()) row.giveUp();
            if (std::exchange (pressed, false)) harmony.stop();
            if (std::exchange (held, false)) { setMouseCursor (juce::MouseCursor::PointingHandCursor); row.drop (*this); return; }
            if (std::exchange (adding, false) && state.kind == State::add && face().contains (e.position)) row.addChord();
        }
        bool isInterestedInDragSource (const SourceDetails& d) override { return state.kind != State::blank && d.description.toString().startsWith (kDragged); }
        void itemDragEnter (const SourceDetails&) override { dropping = true; }
        void itemDragExit (const SourceDetails&) override { dropping = false; }
        void itemDropped (const SourceDetails& d) override
        {
            dropping = false;
            const auto v = juce::StringArray::fromTokens (d.description.toString().fromFirstOccurrenceOf (kDragged, false, false), ",", "");
            if (v.size() == 3) harmony.store ({ v[0].getIntValue(), v[1].getIntValue(), (std::uint16_t) v[2].getIntValue() }, index);
        }
        bool isTaken() const { return pressed; }
        void letGo() { held = false; if (std::exchange (pressed, false)) harmony.stop(); setMouseCursor (state.kind == State::blank ? juce::MouseCursor::NormalCursor : juce::MouseCursor::PointingHandCursor); }
        bool isChord() const { return index < (int) harmony.pads.size(); }
        const int index;
    private:
        static constexpr int kMargin = 10;
        PadRow& row;
        Harmony& harmony;
        struct State
        {
            enum Kind { none, blank, add, chord } kind = none;
            Chord what;
            bool selected = false, playing = false, shown = false, flats = false, onKey = false, over = false, dropping = false;
            int part = 0;                                       // 1/64 of a pixel
            bool operator== (const State&) const = default;
        } state;
        st::StillPicture<State> picture;
        float part = 0.0f;                                      // of a pixel its left edge lies to the right of the component's margin
        bool dropping = false, pressed = false, adding = false;

        juce::Rectangle<float> face() const { return { (float) kMargin + part, (float) kMargin, 151.5f, 86.0f }; }
        void draw (juce::Graphics& g) const
        {
            const auto r = face();
            if (state.kind == State::blank) { g.beginTransparencyLayer (0.35f); pad (g, r); g.endTransparencyLayer(); return; }
            const auto colour = padColour (index);
            // the light is on the chord that the circle draws; the one a press on the circle would change keeps its edge
            pad (g, r, state.shown || state.dropping ? colour : juce::Colour());
            if (state.selected && ! state.shown) { g.setColour (colour.withAlpha (0.5f)); g.drawRoundedRectangle (r.reduced (0.5f), 8.5f, 1.0f); }
            if (state.dropping || state.over)
            {
                g.setColour (state.dropping ? colour.withAlpha (0.09f) : juce::Colours::white.withAlpha (0.035f));
                g.fillRoundedRectangle (r, 9.0f);
            }
            if (state.kind == State::add)
            {
                const auto c = juce::Point<float> (r.getCentreX(), r.getY() + 36.0f);
                g.setColour (state.over ? white() : quiet());
                g.drawLine (c.x - 6.0f, c.y, c.x + 6.0f, c.y, 1.5f);
                g.drawLine (c.x, c.y - 6.0f, c.x, c.y + 6.0f, 1.5f);
                text (g, "Add chord", c.x, r.getY() + 64.0f, 10.5f, state.over ? white() : quiet(), Anchor::centre);
                return;
            }
            const auto c = r.getPosition() + juce::Point<float> (42.0f, 43.0f);
            const auto shape = polygon (c, 28.0f, state.what);
            g.setColour (colour.withAlpha (state.playing ? 0.34f : 0.18f));
            g.fillPath (shape);
            g.setColour (colour);
            g.strokePath (shape, rounded (1.5f));
            for (int i = 0; i < 12; ++i)
            {
                const bool in = state.what.has (i);
                g.setColour (in ? colour : dim().withAlpha (0.8f));
                g.fillEllipse (disc (onCircle (c, 28.0f, (float) i * 30.0f), in ? 3.2f : 1.5f));
            }
            fitted (g, signs (theory::chordName (state.what, state.flats)), r.getX() + 84.0f, r.getY() + 41.0f, 15.0f, state.shown || state.over ? white() : ink(), 63.0f, Anchor::left, Weight::bold, 0.5f);
            if (state.onKey) text (g, "Key " + theory::noteName (Performer::chordKeyNote (index)), r.getX() + 84.0f, r.getY() + 58.0f, 10.5f, quiet());
        }
    };

    Harmony& harmony;
    std::vector<std::unique_ptr<Pad>> pads;
    std::vector<Chord> sorted;                                  // the chords as the press on a pad found them
    static inline Chord copied;                                 // shared by all windows of the plug-in

    bool isAsFound() const { return harmony.proc.patch.getChords() == sorted; }
    /** An undo or a preset has put other chords there: what the hand holds is gone. */
    void giveUp() { for (auto& p : pads) { p->letGo(); p->shift.setTarget (0.0f); } }
    int slotFor (const Pad& p) const { return juce::jlimit (0, (int) sorted.size() - 1, p.index + juce::roundToInt (p.shift.current / 157.7f)); }
    void dragTo (Pad& p, float x)
    {
        const int last = (int) sorted.size() - 1;
        p.shift.snap (juce::jlimit (-157.7f * (float) p.index - 8.0f, 157.7f * (float) (last - p.index) + 8.0f, x));
        p.place();
        const int to = slotFor (p);
        for (auto& o : pads)
            if (o.get() != &p) o->shift.setTarget (o->index > p.index && o->index <= to ? -157.7f : o->index < p.index && o->index >= to ? 157.7f : 0.0f);
    }
    void drop (Pad& p)
    {
        const int from = p.index, to = slotFor (p);
        const float left = p.shift.current - 157.7f * (float) (to - from);          // the way it still has to its new place
        for (auto& o : pads) { if (from != to) o->shift.snap (0.0f); else o->shift.setTarget (0.0f); }
        pads[(size_t) to]->shift.current = left;
        if (from != to)
        {
            auto now = sorted;
            const auto c = now[(size_t) from];
            now.erase (now.begin() + from);
            now.insert (now.begin() + to, c);
            harmony.setPads ("Move chord", now, to);
        }
        for (auto& o : pads) o->place();
        pads[(size_t) to]->toFront (false);
    }
    void addChord() { harmony.store (harmony.sounding ? harmony.heard : harmony.next[0], kMaxChords); }

    void replace (const juce::String& step, int i, const Chord& c)
    {
        auto now = harmony.pads;
        if (i < (int) now.size()) now[(size_t) i] = c;
        else if ((int) now.size() < kMaxChords) { i = (int) now.size(); now.push_back (c); }
        else return;
        harmony.setPads (step, now, i);
    }
};

//==============================================================================
class ChordView : public View
{
public:
    explicit ChordView (Services& s)
        : harmony (s), circle (harmony), one (s, ids::chord ("one"), source (0), Switch::Look::slide), padKeys (s, ids::chord ("keys"), source (0), Switch::Look::slide), follow (s, ids::chord ("follow"), source (0), Switch::Look::slide),
          key (harmony), strum (harmony), order (s, ids::strum ("order")), repeat (s, ids::strum ("repeat"), source (0), Switch::Look::slide), slope (s), voicing (harmony), pads (harmony)
    {
        setOpaque (true);
        for (juce::Component* c : std::initializer_list<juce::Component*> { &circle, &one, &follow, &padKeys, &key, &strum, &order, &repeat, &slope, &voicing, &pads }) addAndMakeVisible (c);

        // harmony
        one.setBounds (124, 87 - kTop - 4, 28, 19);
        one.setTooltip ("Every key plays a whole chord");
        follow.setBounds (124, 111 - kTop - 4, 28, 19);
        follow.setTooltip ("One-finger chords take their notes from the scale; off, every key plays the same shape");
        key.setBounds (24, 150 - kTop, 124, 20);
        static constexpr const char* sizes[] = { "3", "7", "9", "11" };
        for (int i = 0; i < 4; ++i)
        {
            auto& c = own (chips, std::make_unique<ParamChip> (s, ids::chord ("size"), i, sizes[i], source (0)));
            c.setBounds (24 + 63 * i / 2, 193 - kTop, 29, 20);
            if (i % 2 == 1) c.setTransform (juce::AffineTransform::translation (0.5f, 0.0f));
            c.setTooltip (i == 0 ? "Chords of three notes" : juce::String ("Chords with the ") + (i == 1 ? "seventh" : i == 2 ? "ninth" : "eleventh"));
        }
        for (int i = 0; i < 3; ++i) own (next, std::make_unique<NextChord> (harmony, i)).setBounds (56 + 32 * i, 218 - kTop, 28, 20);

        padKeys.setBounds (124, 247 - kTop - 4, 28, 19);
        padKeys.setTooltip ("The white keys from C1 play the pads below, here and in the song. With One finger on they always do.");

        // strum
        strum.setBounds (20, 310 - kTop, 132, 82);
        dial (s, ids::strum ("time"), "Time", 38, 420, "How long it takes until all notes of a chord sound");
        dial (s, ids::strum ("lean"), "Lean", 86, 420, "Moves the notes together at the beginning or at the end of the strum");
        dial (s, ids::strum ("loose"), "Loosen", 134, 420, "Lets every note come a little early or late");
        order.setBounds (24, 464 - kTop, 124, 20);
        repeat.setBounds (124, 495 - kTop - 4, 28, 19);
        repeat.setTooltip ("Strums again with every step of the arpeggiator's rate while the chord is held");
        slope.setBounds (24, 527 - kTop - 11, 124, 16);

        // voicing and sources
        voicing.setBounds (1128, 86 - kTop, 132, 92);
        dial (s, ids::chord ("spread"), "Spread", 1146, 206, "Opens the chord over up to two octaves");
        dial (s, ids::chord ("invert"), "Invert", 1194, 206, "Lifts the lowest notes an octave, one after the other", true);
        dial (s, ids::chord ("double"), "Double", 1242, 206, "Adds the bass an octave lower, the top note an octave higher, or both", true);
        for (int i = 0; i < kNumSources; ++i)
        {
            const int y = 312 + 56 * i - kTop;
            auto& power = own (powers, std::make_unique<Switch> (s, ids::source (i, "on"), source (i)));
            power.setBounds (1129, y - 5, 18, 18);
            power.setTooltip ("Source " + letter (i) + " on or off");
            own (names, std::make_unique<SourceName> (s, i)).setBounds (1151, y - 4, 106, 16);
            own (levels, std::make_unique<LevelSlider> (s, i)).setBounds (1121, y + 17, 146, 30);
        }
        for (int m = 0; m < 4; ++m)
            own (macros, std::make_unique<MacroDial> (harmony, m)).placeAt (m < 2 ? 262.0f : 1018.0f, (m % 2 == 0 ? 186.0f : 412.0f) - (float) kTop);
        pads.setBounds (0, 0, 1280, 616);

        findRingArea();
    }
    void tick (double dt) override
    {
        harmony.refresh (dt);
        circle.tick (dt);
        key.tick();
        for (auto& n : next) n->tick();
        strum.tick (dt);
        voicing.tick();
        for (auto& n : names) n->tick();
        for (auto& l : levels) l->tick();
        for (auto& m : macros) m->tick();
        pads.tick (dt);
        if ((int) harmony.pads.size() != padsShown) findRingArea();
        if (harmony.numNotes != countShown) { countShown = harmony.numNotes; repaint (countArea); }
        if (rings.tick (dt, harmony.level, harmony.sounding)) for (auto& r : ringArea) repaint (r);
    }
    void visibilityChanged() override { if (! isVisible()) harmony.stop(); }

    void paintStill (juce::Graphics& g) override
    {
        const juce::Graphics::ScopedSaveState state (g);
        g.addTransform (juce::AffineTransform::translation (0.0f, (float) -kTop));
        window (g, { 0.0f, 0.0f, 1280.0f, 800.0f });
        {
            const juce::Graphics::ScopedSaveState view (g);
            g.addTransform (juce::AffineTransform::translation (0.0f, (float) kTop));
            Silk (harmony.proc, Silk::Page::chord, *this).paintSheet (g);
        }
        const auto c = kMiddle.translated (0.0f, (float) kTop);
        const auto violet = source (1).interpolatedWith (ivory(), 0.4f);
        juce::ColourGradient glow (source (0).interpolatedWith (ivory(), 0.35f).withAlpha (0.11f), c.x, c.y, violet.withAlpha (0.0f), c.x + 430.0f, c.y, true);
        glow.addColour (0.55, violet.withAlpha (0.036f));
        g.setGradientFill (glow);
        g.fillRect (0, kTop, 1280, 616);

        for (auto& [x, y, title] : std::initializer_list<std::tuple<float, float, const char*>> { { 12, 50, "Harmony" }, { 12, 274, "Strum" }, { 1120, 50, "Voicing" }, { 1120, 274, "Sources" } })
            text (g, title, x + 12.0f, y + 18.0f, 11.5f, white());
        text (g, "One finger", 24.0f, 97.0f, 11.0f, ink());
        text (g, "Follow scale", 24.0f, 121.0f, 11.0f, ink());
        text (g, "Key", 24.0f, 144.0f, 10.5f, quiet());
        text (g, "Colour", 24.0f, 187.0f, 10.5f, quiet());
        text (g, "Next", 24.0f, 229.0f, 10.5f, quiet());
        text (g, "Pads on keys", 24.0f, 257.0f, 11.0f, ink());
        text (g, "Repeat", 24.0f, 505.0f, 11.0f, ink());
        text (g, "Notes", 1132.0f, 257.0f, 11.0f, quiet(), Anchor::left, Weight::medium);
        well (g, { 20.0f, 310.0f, 132.0f, 82.0f });
        well (g, { 1128.0f, 86.0f, 132.0f, 92.0f });
    }
    void paintLive (juce::Graphics& g) override
    {
        if (g.clipRegionIntersects (Rings::getArea())) rings.draw (g);
        if (g.clipRegionIntersects (countArea)) text (g, juce::String (juce::jmax (0, countShown)), 1256.0f, 257.0f - (float) kTop, 11.0f, white(), Anchor::right);
    }

private:
    const juce::Rectangle<int> countArea { 1230, 200, 30, 18 };
    Harmony harmony;                                            // first: everything else looks at it
    Rings rings;
    std::vector<juce::Rectangle<int>> ringArea;
    int countShown = -1, padsShown = -1;
    PitchCircle circle;
    Switch one, padKeys, follow;
    KeyChoice key;
    std::vector<std::unique_ptr<ParamChip>> chips;
    std::vector<std::unique_ptr<NextChord>> next;
    StrumPicture strum;
    Drop order;
    Switch repeat;
    SlopeValue slope;
    VoicingPicture voicing;
    std::vector<std::unique_ptr<Dial>> dials;
    std::vector<std::unique_ptr<Switch>> powers;
    std::vector<std::unique_ptr<SourceName>> names;
    std::vector<std::unique_ptr<LevelSlider>> levels;
    std::vector<std::unique_ptr<MacroDial>> macros;
    PadRow pads;

    /** Where rings show between everything that covers them: only that is drawn anew when they move. */
    void findRingArea()
    {
        padsShown = (int) harmony.pads.size();
        juce::RectangleList<int> visible (Rings::getArea());
        visible.subtract (disc (kMiddle, kRim * 0.7f).toNearestInt());
        for (auto& m : macros) visible.subtract (m->getBounds().withSizeKeepingCentre (92, 92).withY (m->getY() + 44));
        for (int i = 0; i < juce::jmin (kMaxChords, padsShown + 1); ++i) visible.subtract (PadRow::padArea (i).reduced (2.0f).toNearestInt());
        ringArea.clear();
        for (auto& r : visible) ringArea.push_back (r);
    }
    template <typename Part> Part& own (std::vector<std::unique_ptr<Part>>& list, std::unique_ptr<Part> p)
    {
        addAndMakeVisible (*p);
        return *list.emplace_back (std::move (p));
    }
    void dial (Services& s, const juce::String& id, const char* caption, int x, int y, const char* tip, bool steps = false)
    {
        auto& d = own (dials, steps ? std::make_unique<StepDial> (s, id, caption, source (0)) : std::make_unique<Dial> (s, id, caption, source (0)));
        d.centreAt ((float) x, (float) (y - kTop));
        d.setTooltip (tip);
    }
};

}

std::unique_ptr<View> makeChordView (Services& s) { return std::make_unique<ChordView> (s); }

} // namespace stsynth
