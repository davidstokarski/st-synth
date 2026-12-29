#include "Harness.h"
#include <thread>

// The whole instrument through its processor: factory sounds, filters, effects, sessions, presets, odd hosts.

using namespace stsynth;

namespace
{
    juce::String str (double v, int decimals = 2) { return juce::String (v, decimals); }

    /** A processor with a song and a stereo recording of what it says. */
    struct Player
    {
        struct Head : juce::AudioPlayHead
        {
            double bpm = 120.0, beat = 0.0; bool playing = true;
            juce::Optional<PositionInfo> getPosition() const override { PositionInfo i; i.setBpm (bpm); i.setPpqPosition (beat); i.setIsPlaying (playing); return i; }
        } head;
        test::InitSynth p;
        std::vector<float> left, right;
        std::int64_t now = 0;
        struct Event { std::int64_t at; juce::MidiMessage m; };
        std::vector<Event> events;

        explicit Player (double fs = 48000.0, int promised = 512, int channels = 2)
        {
            p.setPlayHead (&head);
            test::open (p, fs, promised, channels);
        }
        ~Player() { p.setPlayHead (nullptr); }
        double fs() const { return p.getSampleRate(); }
        size_t at (double seconds) const { return (size_t) std::llround (seconds * fs()); }
        void set (const juce::String& id, float v) { test::set (p, id, v); }
        void add (double seconds, const juce::MidiMessage& m) { events.push_back ({ (std::int64_t) at (seconds), m }); }
        void on (double seconds, int note, float velocity = 0.8f) { add (seconds, juce::MidiMessage::noteOn (1, note, velocity)); }
        void off (double seconds, int note) { add (seconds, juce::MidiMessage::noteOff (1, note)); }

        /** `between`: called before each block, on whatever thread this runs. */
        void play (double seconds, int block = 512, const std::function<void()>& between = {})
        {
            const auto end = now + (std::int64_t) at (seconds);
            juce::AudioBuffer<float> b (juce::jmax (1, p.getTotalNumOutputChannels()), block);
            while (now < end)
            {
                if (between) between();
                const int n = (int) juce::jmin ((std::int64_t) block, end - now);
                juce::AudioBuffer<float> part (b.getArrayOfWritePointers(), b.getNumChannels(), n);
                juce::MidiBuffer midi;
                for (auto& e : events) if (e.at >= now && e.at < now + n) midi.addEvent (e.m, (int) (e.at - now));
                head.beat = (double) now * head.bpm / (60.0 * fs());
                p.processBlock (part, midi);
                left.insert (left.end(), part.getReadPointer (0), part.getReadPointer (0) + n);
                right.insert (right.end(), part.getReadPointer (part.getNumChannels() - 1), part.getReadPointer (part.getNumChannels() - 1) + n);
                now += n;
            }
        }
        int restarts() const { return p.engine.feedback.restarts.load(); }
        void content (int source, SourceType type, const juce::String& name) { p.library.choose (source, type, "factory:" + name); }
    };

    double differenceDb (const std::vector<float>& a, const std::vector<float>& b, size_t from = 0)
    {
        double e = 0.0, s = 0.0;
        for (size_t i = from; i < juce::jmin (a.size(), b.size()); ++i) { const double d = (double) a[i] - b[i]; e += d * d; s += (double) a[i] * a[i]; }
        return 10.0 * std::log10 ((e + 1.0e-30) / (s + 1.0e-20));
    }
    double noteHz (double note) { return 440.0 * std::pow (2.0, (note - 69.0) / 12.0); }

    /** How far the middle of what sounds near hz is from it, in cents: weighed by power, the way copies side by side are heard. */
    double centsFrom (const std::vector<float>& x, double hz, double fs, size_t from)
    {
        double sum = 0.0, power = 0.0;
        for (double c = -60.0; c <= 60.0; c += 2.0)
        {
            const double p = std::pow (10.0, 0.1 * (double) test::toneDb (x, hz * std::exp2 (c / 1200.0), fs, from));
            sum += p * c;
            power += p;
        }
        return sum / (power + 1.0e-30);
    }

    /** What lies above 9 kHz, by pieces of 1 ms: where a click would be. */
    std::vector<float> topOf (const std::vector<float>& x, double fs)
    {
        double a[2][2] {};
        const double g = std::tan (juce::MathConstants<double>::pi * 9000.0 / fs);
        std::vector<float> out;
        const auto piece = (size_t) (0.001 * fs);
        double most = 0.0;
        for (size_t i = 0; i < x.size(); ++i)
        {
            double v = (double) x[i];
            for (auto& z : a)                                           // two steep high-passes, 24 dB per octave together
            {
                const double k = 1.2, h = (v - (k + g) * z[0] - z[1]) / (1.0 + g * (k + g)), band = g * h + z[0], low = g * band + z[1];
                z[0] = g * h + band;
                z[1] = g * band + low;
                v = h;
            }
            most = juce::jmax (most, std::abs (v));
            if ((i + 1) % piece == 0) { out.push_back ((float) most); most = 0.0; }
        }
        return out;
    }
    /** The loudest piece between two moments, dB. */
    double topDb (const std::vector<float>& top, double from, double to)
    {
        float m = 1.0e-6f;
        for (auto i = (size_t) (from * 1000.0); i < juce::jmin (top.size(), (size_t) (to * 1000.0)); ++i) m = juce::jmax (m, top[i]);
        return 20.0 * std::log10 ((double) m);
    }

    /** Everything on, nothing at its default. */
    void rich (StSynthProcessor& p)
    {
        using test::set;
        const SourceType types[] = { SourceType::wavetable, SourceType::spectral, SourceType::granular, SourceType::sample };
        for (int s = 0; s < kNumSources; ++s)
        {
            auto id = [s] (const char* x) { return ids::source (s, x); };
            set (p, id ("on"), 1.0f); set (p, id ("type"), (float) (int) types[s]); set (p, id ("unison"), s == 3 ? 1.0f : 3.0f); set (p, id ("pos"), 20.0f + 15.0f * (float) s);
            set (p, id ("route"), (float) s); set (p, id ("fine"), 3.0f * (float) s); set (p, id ("level"), 60.0f);
        }
        set (p, ids::source (3, "pos"), 0.0f); set (p, ids::source (3, "loop"), 1.0f);
        set (p, ids::source (0, "w1t"), (float) (int) Warp::bend); set (p, ids::source (0, "w1"), 30.0f);
        set (p, ids::source (1, "w1t"), (float) (int) Warp::smear); set (p, ids::source (1, "w1"), 40.0f);
        set (p, ids::source (2, "w1t"), (float) (int) Warp::lowCut); set (p, ids::source (2, "w1"), 30.0f);
        set (p, ids::source (3, "w1t"), (float) (int) Warp::ringA); set (p, ids::source (3, "w1"), 25.0f);
        set (p, ids::source (0, "w2t"), (float) (int) Warp::fmSub); set (p, ids::source (0, "w2"), 12.0f);
        set (p, ids::sub ("on"), 1.0f);
        for (int f = 0; f < 2; ++f) { set (p, ids::filter (f, "on"), 1.0f); set (p, ids::filter (f, "cutoff"), f == 0 ? 1800.0f : 900.0f); set (p, ids::filter (f, "reso"), 40.0f); set (p, ids::filter (f, "drive"), 25.0f); set (p, ids::filter (f, "keys"), 50.0f); }
        set (p, ids::filter (1, "type"), (float) (int) FilterType::ladder);
        set (p, ids::env (0, "a"), 8.0f); set (p, ids::env (0, "r"), 200.0f); set (p, ids::env (1, "d"), 250.0f);
        set (p, ids::lfo (1, "shape"), (float) (int) LfoShape::sine); set (p, ids::lfo (1, "sync"), 0.0f); set (p, ids::lfo (1, "rate"), 3.7f); set (p, ids::lfo (2, "mode"), (float) (int) LfoMode::free);
        set (p, ids::blend ("on"), 1.0f); set (p, ids::blend ("path"), (float) (int) PathType::drawn); set (p, ids::blend ("div"), (float) divisionIndex ("1/2"));
        set (p, ids::macro (0), 70.0f);
        set (p, ids::voice ("spread"), 50.0f); set (p, ids::voice ("drift"), 30.0f); set (p, ids::voice ("warmth"), 60.0f);
        for (int f = 0; f < kNumFx; ++f) set (p, ids::fx ((Fx) f, "on"), 1.0f);
        p.library.choose (0, SourceType::wavetable, "factory:Velvet Saw");
        p.library.choose (1, SourceType::spectral, "factory:Silk Bows");
        p.library.choose (2, SourceType::granular, "factory:Tape Strings");
        p.library.choose (3, SourceType::sample, "factory:Night Flute");
        for (auto r : { ModRoute { srcLfo, target::source (0, target::pos), 0.3f, true, true }, { srcLfo + 1, target::filter (0, target::cutoff), 0.2f, true, true }, { srcLfo + 2, target::source (1, target::level), -0.2f, false, true },
                        { srcEnv + 1, target::filter (1, target::cutoff), 0.3f, false, true }, { srcMacro, target::fx (target::reverbMix), 0.2f, false, true }, { srcVelocity, target::filter (0, target::reso), 0.1f, false, true } })
            p.patch.setRoute (r);
        Shape s;
        s.count = 4;
        s.points[0] = { 0.0f, 0.9f, 0.3f }; s.points[1] = { 0.3f, 0.1f, 0.0f }; s.points[2] = { 0.6f, 0.7f, -0.5f }; s.points[3] = { 1.0f, 0.2f, 0.0f };
        p.patch.setShape (0, s);
        PathData path;
        path.count = 3;
        path.points[0] = { 0.2f, 0.2f }; path.points[1] = { 0.8f, 0.35f }; path.points[2] = { 0.4f, 0.8f };
        p.patch.setPath (path);
        p.patch.setChords ({ { 9, 9, (1 << 9) | (1 << 0) | (1 << 4) }, { 5, 5, (1 << 5) | (1 << 9) | (1 << 0) } });
        Clip c;
        c.bars = 1;
        c.count = 3;
        c.notes[0] = { 0.0f, 0.4f, 60, 0.9f }; c.notes[1] = { 0.5f, 0.4f, 67, 0.6f }; c.notes[2] = { 1.0f, 0.9f, 72, 0.8f };
        p.patch.setClip (0, c);
        set (p, ids::clipOn, 1.0f);
        p.patch.setFxOrder ({ 6, 0, 2, 1, 5, 3, 7, 4 });
        p.patch.setMacroName (0, "Haze");
    }
    void phrase (Player& r) { r.on (0.0, 45); r.on (0.02, 57, 0.6f); r.on (0.3, 64); r.off (0.55, 45); r.off (0.6, 57); r.off (0.7, 64); }
}

//==============================================================================
static test::Suite inTune ("instrument: factory sounds are in tune, whatever plays them", []
{
    struct Case { SourceType type; juce::String name; double limit; };
    std::vector<Case> cases;
    for (auto& n : factory::tableNames()) cases.push_back ({ SourceType::wavetable, n, 1.0 });
    for (auto& n : factory::spectrumNames()) cases.push_back ({ SourceType::spectral, n, 4.0 });
    for (auto& c : cases) if (c.name == "Whisper Room") c.limit = 40.0;     // breath: a second of it has no exact middle
    for (auto* n : { "Felt Room", "Tape Strings", "Night Flute", "Nylon Garden", "Thumb Piano", "Deep Current", "Amber Keys", "Temple Bells", "Singing Bowl" })
    {
        cases.push_back ({ SourceType::sample, n, 5.0 });
        cases.push_back ({ SourceType::granular, n, 9.0 });
    }
    for (auto& c : cases) if (c.name == "Deep Current") c.limit *= 3.0;     // low and slowly beating: a second is hardly enough to tell
    for (int type = 0; type < 4; ++type)
    {
        double worst = 0.0, quietest = 0.0, loudest = -100.0;
        juce::String who;
        Player r;
        r.set (ids::voice ("drift"), 0.0f);
        r.set (ids::source (0, "type"), (float) type);
        r.set (ids::source (0, "level"), 75.0f);
        r.set (ids::source (0, "size"), 200.0f);                        // long grains: short ones spread the pitch
        for (auto& c : cases)
        {
            if ((int) c.type != type) continue;
            r.content (0, c.type, c.name);
            r.p.engine.reset();
            r.left.clear(); r.right.clear(); r.events.clear();
            r.now = 0;
            const int note = c.name == "Deep Current" ? 45 : 69;
            r.on (0.0, note);
            r.play (1.0);
            // the loudest of the first harmonics tells: not every sound has its fundamental
            double best = -200.0, hz = noteHz (note);
            for (int h = 1; h <= 4; ++h) if (const double l = (double) test::toneDb (r.left, noteHz (note) * h, r.fs(), r.at (0.2)); l > best + 3.0) { best = l; hz = noteHz (note) * h; }
            const double cents = centsFrom (r.left, hz, r.fs(), r.at (0.2)), level = (double) test::rmsDb (r.left, r.at (0.05), r.at (0.4));
            test::check (std::abs (cents) < c.limit, sourceTypeNames()[type] + " " + c.name + ": " + str (cents) + " cents off");
            test::check (level > -32.0 && level < -8.0, sourceTypeNames()[type] + " " + c.name + ": " + str (level, 1) + " dB");
            if (std::abs (cents) > std::abs (worst)) { worst = cents; who = c.name; }
            quietest = juce::jmin (quietest, level);
            loudest = juce::jmax (loudest, level);
        }
        test::check (r.restarts() == 0, "nothing broke");
        std::cout << "  " << sourceTypeNames()[type] << ": at most " << str (worst) << " cents off (" << who << "), " << str (quietest, 1) << " .. " << str (loudest, 1) << " dB rms" << std::endl;
    }
});

static test::Suite recordingLevels ("instrument: built-in recordings are as loud as a wavetable and leave room for chords", []
{
    auto db = [] (const Player& r) { return 20.0 * std::log10 ((double) juce::jmax (test::peak (r.left), test::peak (r.right)) + 1.0e-9); };
    auto momentary = [] (const Player& r)                               // the loudest 400 ms
    {
        float most = -200.0f;
        for (size_t i = 0; i + 19200 <= r.left.size(); i += 4800)
            most = juce::jmax (most, test::loudness ({ r.left.begin() + (long) i, r.left.begin() + (long) i + 19200 }, { r.right.begin() + (long) i, r.right.begin() + (long) i + 19200 }));
        return (double) most;
    };
    auto render = [] (SourceType type, const juce::String& name, float position, std::initializer_list<int> notes)
    {
        auto r = std::make_unique<Player>();
        r->set (ids::source (0, "type"), (float) (int) type);
        if (name.isNotEmpty()) r->content (0, type, name);
        r->set (ids::source (0, "pos"), position);
        for (int n : notes) r->on (0.0, n);
        r->play (type == SourceType::sample ? 5.0 : 1.2);
        return r;
    };
    const double usual = momentary (*render (SourceType::wavetable, {}, 0.0f, { 60 }));
    double highest = -100.0, highestFour = -100.0, softest = 100.0, softestPlace = 100.0;
    for (auto& name : factory::sampleNames())
    {
        const float loudPart = name == "Rising Air" ? 60.0f : 0.0f;     // it takes four seconds to get there
        for (auto [type, position] : { std::pair { SourceType::sample, loudPart }, { SourceType::granular, 0.0f }, { SourceType::granular, 25.0f }, { SourceType::granular, 50.0f } })
        {
            const auto one = render (type, name, position, { 60 }), four = render (type, name, position, { 48, 55, 60, 64 });
            const double loud = momentary (*one) - usual, peak = db (*one), peakFour = db (*four);
            const auto what = name + " as " + sourceTypeNames()[(int) type] + " at " + str (position, 0) + " %: ";
            test::check (peak < -8.0, what + "one note peaks at " + str (peak, 1) + " dBFS");
            test::check (peakFour < -0.8, what + "four at " + str (peakFour, 1) + " dBFS");
            // the ends of what is struck are more than 50 dB down in the recording
            test::check (loud < 2.0 && loud > (type == SourceType::sample ? -5.0 : -18.0), what + str (loud, 1) + " LU louder than a wavetable");
            highest = juce::jmax (highest, peak);
            highestFour = juce::jmax (highestFour, peakFour);
            (type == SourceType::sample ? softest : softestPlace) = juce::jmin (type == SourceType::sample ? softest : softestPlace, loud);
        }
    }
    std::cout << "  one note peaks at " << str (highest, 1) << " dBFS at most, four at " << str (highestFour, 1) << "; recordings at least " << str (softest, 1) << " LU from a wavetable, grains anywhere in the first half " << str (softestPlace, 1) << std::endl;
});

static test::Suite roots ("instrument: a built-in recording brings its root note", []
{
    test::InitSynth p;
    auto root = [&] { return juce::roundToInt (test::get (p, ids::source (2, "root"))); };
    p.library.choose (2, SourceType::granular, "factory:Deep Current");
    test::check (root() == 36, "Deep Current was made two octaves lower");
    p.undoLastStep();
    test::check (root() == 60 && p.patch.getContent (2).sample != "factory:Deep Current", "one step takes both back");
    p.library.choose (2, SourceType::granular, "factory:Deep Current");
    p.library.choose (2, SourceType::granular, "factory:Dust");
    test::check (root() == 60, "the next one has its own");

    // a preset that plays a built-in recording means it to be in tune
    for (int i = 0; i < (int) p.presets.getPresets().size(); ++i)
    {
        if (! p.presets.getPresets()[(size_t) i].isFactory) continue;
        p.presets.loadPreset (i);
        for (int s = 0; s < kNumSources; ++s)
        {
            const auto type = (SourceType) p.getChoice (ids::source (s, "type"));
            const auto name = p.patch.getContent (s).sample;
            if (! p.isOn (ids::source (s, "on")) || (type != SourceType::granular && type != SourceType::sample) || ! name.startsWith ("factory:")) continue;
            const int own = factory::sample (name.fromFirstOccurrenceOf (":", false, false))->root;
            test::check (p.getChoice (ids::source (s, "root")) == own, p.presets.getPresets()[(size_t) i].name + ", source " + letter (s) + ": root " + juce::String (p.getChoice (ids::source (s, "root"))) + " for a recording at " + juce::String (own));
        }
    }
});

//==============================================================================
static test::Suite routed ("instrument: every source goes through the filters and past them", []
{
    const juce::String names[] = { "Velvet Saw", "Glass Choir", "Tape Strings", "Tape Strings" };
    for (int type = 0; type < 4; ++type)
    {
        auto render = [&] (Route route, bool f1, bool f2, const std::function<void (Player&)>& more = {})
        {
            Player r;
            r.set (ids::source (0, "type"), (float) type);
            r.content (0, (SourceType) type, names[type]);
            r.set (ids::source (0, "pos"), type == 3 ? 0.0f : 50.0f);
            r.set (ids::source (0, "route"), (float) (int) route);
            r.set (ids::filter (0, "on"), f1 ? 1.0f : 0.0f); r.set (ids::filter (1, "on"), f2 ? 1.0f : 0.0f);
            r.set (ids::filter (0, "type"), (float) (int) FilterType::low24); r.set (ids::filter (0, "cutoff"), 300.0f);
            r.set (ids::filter (1, "type"), (float) (int) FilterType::high24); r.set (ids::filter (1, "cutoff"), 3000.0f);
            if (more) more (r);
            r.on (0.0, 57);
            r.play (0.9);
            test::check (r.restarts() == 0 && test::allFinite (r.left), "finite");
            return std::pair { (double) test::bandDb (r.left, 150.0, 260.0, 48000.0, 4000), (double) test::bandDb (r.left, 5000.0, 16000.0, 48000.0, 4000) };
        };
        const auto t = sourceTypeNames()[type] + ": ";
        const auto open = render (Route::direct, true, true), off = render (Route::filter1, false, false), low = render (Route::filter1, true, true), high = render (Route::filter2, true, true), both = render (Route::both, true, true);
        test::check (std::abs (open.first - off.first) < 1.0 && std::abs (open.second - off.second) < 2.0, t + "past the filters is as without them");
        test::check (std::abs (low.first - open.first) < 3.0 && low.second < open.second - 40.0, t + "filter 1 takes the top: " + str (low.second - open.second, 1) + " dB");
        test::check (high.first < open.first - 40.0 && std::abs (high.second - open.second) < 3.0, t + "filter 2 takes the bottom: " + str (high.first - open.first, 1) + " dB");
        test::check (std::abs (both.first - open.first) < 3.0 && std::abs (both.second - open.second) < 3.0, t + "both leave both ends");
        const auto row = render (Route::filter1, true, true, [] (Player& r) { r.set (ids::filter (1, "from"), 1.0f); });
        test::check (row.first < open.first - 40.0 && row.second < open.second - 40.0, t + "one after the other leaves neither");
    }
});

static test::Suite effectsHeard ("instrument: every filter kind and every effect is heard and stays in the room", []
{
    auto render = [] (const std::function<void (Player&)>& change)
    {
        Player r;
        r.content (0, SourceType::wavetable, "Velvet Saw");
        r.set (ids::source (0, "pos"), 60.0f);
        r.set (ids::source (0, "random"), 0.0f);
        r.set (ids::filter (0, "on"), 0.0f);
        change (r);
        r.on (0.0, 45); r.on (0.0, 52); r.on (0.0, 60);
        r.off (0.6, 45); r.off (0.6, 52); r.off (0.6, 60);
        r.play (0.8);
        test::check (r.restarts() == 0 && test::allFinite (r.left) && test::allFinite (r.right), "finite");
        return r.left;
    };
    const auto dry = render ([] (Player&) {});
    auto compare = [&] (const juce::String& what, const std::vector<float>& x)
    {
        const double d = differenceDb (dry, x), louder = (double) (test::rmsDb (x, 9600, 28800) - test::rmsDb (dry, 9600, 28800));
        test::check (d > -30.0, what + " does something: " + str (d, 1) + " dB");
        test::check (louder > -30.0 && louder < 7.0 && test::peak (x) < 2.0f, what + ": " + str (louder, 1) + " dB louder, peak " + str (test::peak (x)));
    };
    for (int t = 0; t < (int) FilterType::count; ++t)
        compare (filterTypeNames()[t], render ([t] (Player& r) { r.set (ids::filter (0, "on"), 1.0f); r.set (ids::filter (0, "type"), (float) t); r.set (ids::filter (0, "cutoff"), 900.0f); r.set (ids::filter (0, "reso"), 50.0f); }));
    for (int f = 0; f < kNumFx; ++f)
        compare (fxNames()[f], render ([f] (Player& r)
        {
            r.set (ids::fx ((Fx) f, "on"), 1.0f);
            r.set (ids::fx (Fx::eq, "midgain"), 9.0f);
            r.set (ids::fx (Fx::comp, "amount"), 70.0f);
            if ((Fx) f == Fx::width) { r.set (ids::source (0, "unison"), 5.0f); r.set (ids::fx (Fx::width, "width"), 0.0f); }
        }));
    // the order counts, through the patch
    auto two = [] (Player& r) { r.set (ids::fx (Fx::drive, "on"), 1.0f); r.set (ids::fx (Fx::drive, "amount"), 80.0f); r.set (ids::fx (Fx::reverb, "on"), 1.0f); r.set (ids::fx (Fx::reverb, "mix"), 60.0f); };
    const auto a = render (two), b = render ([&] (Player& r) { two (r); r.p.patch.setFxOrder ({ 4, 0, 1, 2, 3, 5, 6, 7 }); });
    test::check (differenceDb (a, b) > -20.0, "drive after the reverb is another sound");
});

//==============================================================================
static test::Suite sessions ("instrument: a session comes back as the same sound", []
{
    juce::MemoryBlock saved;
    std::vector<float> left, right;
    {
        Player r;
        rich (r.p);
        r.p.setNonRealtime (true);
        phrase (r);
        r.play (1.2);
        left = r.left;
        right = r.right;
        r.p.getStateInformation (saved);
        test::check (r.restarts() == 0 && test::rmsDb (left, 0, 24000) > -30.0f, "it sounds: " + str (test::rmsDb (left, 0, 24000), 1) + " dB");
    }
    auto same = [&] (Player& r, const juce::String& how)
    {
        test::check (test::allFinite (r.left), how + ": finite");
        const double d = juce::jmax (differenceDb (left, r.left), differenceDb (right, r.right));
        test::check (d < -90.0, how + ": " + str (d, 1) + " dB apart");
    };
    {
        Player r;
        r.p.setNonRealtime (true);
        r.p.setStateInformation (saved.getData(), (int) saved.getSize());
        phrase (r);
        r.play (1.2);
        same (r, "restored after prepareToPlay, first block at once");
        const auto routes = r.p.patch.getRoutes();
        test::check (routes.size() == 6 && r.p.patch.getMacroName (0) == "Haze" && r.p.patch.getChords().size() == 2 && r.p.patch.getClip (0).count == 3 && r.p.patch.getPath().count == 3 && r.p.patch.getShape (0).count == 4
                     && r.p.patch.getFxOrder()[0] == 6 && r.p.patch.getContent (3).sample == "factory:Night Flute", "everything of the patch is there");
        juce::MemoryBlock again;
        r.p.getStateInformation (again);
        Player r2;
        r2.p.setNonRealtime (true);
        r2.p.setStateInformation (again.getData(), (int) again.getSize());
        phrase (r2);
        r2.play (1.2);
        same (r2, "saved and restored again");
    }
    {
        // a host that restores on its own thread and renders there
        Player r;
        r.p.setNonRealtime (true);
        phrase (r);
        std::thread host ([&] { r.p.setStateInformation (saved.getData(), (int) saved.getSize()); r.play (1.2); });
        host.join();
        same (r, "restored and rendered on another thread");
    }
    {
        // restored on the message thread, rendered on another one before any message has been delivered
        Player r;
        r.p.setNonRealtime (true);
        phrase (r);
        r.p.setStateInformation (saved.getData(), (int) saved.getSize());
        std::thread host ([&] { r.play (1.2); });
        host.join();
        same (r, "restored here, rendered there");
    }
    {
        // a preset in the same way: nothing of the sound may lag behind its parameters
        Player a, b;
        for (auto* r : { &a, &b }) { r->p.setNonRealtime (true); r->p.presets.loadPreset (1); phrase (*r); }
        test::pumpUntilReady (a.p);
        st::pumpMessages (0.05);
        a.play (1.0);
        std::thread host ([&] { b.play (1.0); });
        host.join();
        test::check (differenceDb (a.left, b.left) < -90.0, "a preset, rendered at once: " + str (differenceDb (a.left, b.left), 1) + " dB apart");
    }
});

//==============================================================================
static test::Suite changesPlaying ("instrument: changing anything while it plays is heard without a click", []
{
    // The change comes at 0.5 s. No millisecond around it may have more above 9 kHz than the sound has of its own before or after.
    auto look = [] (const juce::String& what, const std::function<void (Player&)>& before, const std::function<void (Player&)>& change, double room = 3.0, double settled = 0.9)
    {
        Player r;
        before (r);
        r.on (0.0, 40); r.on (0.0, 47); r.on (0.0, 56);
        r.play (0.5, 480);
        change (r);
        r.play (1.0, 480);
        test::check (r.restarts() == 0 && test::allFinite (r.left) && test::allFinite (r.right), what + ": finite");
        const auto top = topOf (r.left, r.fs());
        const double calm = juce::jmax (-72.0, juce::jmax (topDb (top, 0.2, 0.49), topDb (top, settled, 1.45))), at = topDb (top, 0.495, 0.75);
        test::check (at < calm + room, what + ": " + str (at, 1) + " dB at the change, " + str (calm, 1) + " otherwise");
        std::cout << "  " << what << ": " << str (at, 1) << " dB above 9 kHz at the change, " << str (calm, 1) << " otherwise" << std::endl;
    };
    auto sine = [] (Player& r) { r.content (0, SourceType::wavetable, "Basic Shapes"); r.set (ids::filter (0, "on"), 0.0f); r.set (ids::source (0, "pos"), 0.0f); };
    auto dark = [] (Player& r) { r.content (0, SourceType::wavetable, "Velvet Saw"); r.set (ids::filter (0, "cutoff"), 500.0f); };

    look ("another table", sine, [] (Player& r) { r.content (0, SourceType::wavetable, "Leaning Sine"); });
    look ("a table with more in it", sine, [] (Player& r) { r.content (0, SourceType::wavetable, "Velvet Saw"); });
    look ("from a table to a spectrum", dark, [] (Player& r) { r.set (ids::source (0, "type"), 1.0f); });
    look ("to grains", dark, [] (Player& r) { r.set (ids::source (0, "type"), 2.0f); r.content (0, SourceType::granular, "Tape Strings"); });
    look ("to a recording", dark, [] (Player& r) { r.set (ids::source (0, "type"), 3.0f); r.content (0, SourceType::sample, "Night Flute"); });
    look ("more copies", sine, [] (Player& r) { r.set (ids::source (0, "unison"), 7.0f); });
    look ("oversampling 2x to 4x", sine, [] (Player& r) { r.set (ids::voice ("quality"), 2.0f); });
    look ("oversampling 2x to 1x", sine, [] (Player& r) { r.set (ids::voice ("quality"), 0.0f); });
    look ("oversampling, richer", dark, [] (Player& r) { r.set (ids::voice ("quality"), 0.0f); });
    look ("another source", sine, [] (Player& r) { r.set (ids::source (1, "on"), 1.0f); r.set (ids::source (0, "on"), 0.0f); });
    look ("the sub", sine, [] (Player& r) { r.set (ids::sub ("on"), 1.0f); });
    look ("filters one after the other", dark, [] (Player& r) { r.set (ids::filter (1, "on"), 1.0f); r.set (ids::filter (1, "from"), 1.0f); r.set (ids::filter (1, "type"), 0.0f); r.set (ids::filter (1, "cutoff"), 700.0f); });
    look ("all effects at once", sine, [] (Player& r) { for (int f = 0; f < kNumFx; ++f) r.set (ids::fx ((Fx) f, "on"), 1.0f); });
    look ("their order", [&] (Player& r) { sine (r); for (int f = 0; f < kNumFx; ++f) r.set (ids::fx ((Fx) f, "on"), 1.0f); }, [] (Player& r) { r.p.patch.setFxOrder ({ 7, 6, 5, 4, 3, 2, 1, 0 }); });
    look ("the warmth, from nothing to everything", dark, [] (Player& r) { r.set (ids::voice ("warmth"), 100.0f); });
    look ("and to nothing again", [&] (Player& r) { dark (r); r.set (ids::voice ("warmth"), 100.0f); }, [] (Player& r) { r.set (ids::voice ("warmth"), 0.0f); });
    look ("a route to the level", sine, [] (Player& r) { r.p.patch.setRoute ({ srcMacro, target::source (0, target::level), -0.9f, false, true }); r.set (ids::macro (0), 100.0f); });
    look ("the blend map", sine, [] (Player& r) { r.set (ids::source (1, "on"), 1.0f); r.set (ids::blend ("on"), 1.0f); });
    look ("from Init to the second preset", [] (Player&) {}, [] (Player& r) { r.p.presets.loadPreset (1); });
    look ("and back", [] (Player& r) { r.p.presets.loadPreset (1); }, [] (Player& r) { r.p.presets.loadPreset (0); });
    // The grains' place and the second filter's cutoff are there before: knobs glide for a block, and on their way the one would pass the noise of
    // the first bow, which is as loud as any other place, and the other would let the top of the new spectrum through. Sounds of their own, no clicks.
    look ("a session", [&] (Player& r) { dark (r); r.set (ids::source (2, "pos"), 50.0f); r.set (ids::filter (1, "cutoff"), 900.0f); r.set (ids::filter (1, "type"), (float) (int) FilterType::ladder); }, [] (Player& r)
    {
        test::InitSynth other;
        rich (other);
        juce::MemoryBlock m;
        other.getStateInformation (m);
        r.p.setStateInformation (m.getData(), (int) m.getSize());
    }, 3.0, 0.52);                                                      // (a sound that fades: what it has right behind the change is its own)
});

//==============================================================================
static test::Suite hosts ("instrument: mono, other rates, blocks nobody announced", []
{
    auto make = [] (double fs, int promised, int channels) { auto r = std::make_unique<Player> (fs, promised, channels); rich (r->p); r->p.setNonRealtime (true); phrase (*r); return r; };
    auto stereo = make (48000.0, 512, 2);
    stereo->play (1.0);
    {
        auto mono = make (48000.0, 512, 1);
        mono->play (1.0);
        std::vector<float> middle (stereo->left.size());
        for (size_t i = 0; i < middle.size(); ++i) middle[i] = 0.5f * (stereo->left[i] + stereo->right[i]);
        test::check (differenceDb (middle, mono->left) < -100.0, "mono is the middle of stereo: " + str (differenceDb (middle, mono->left), 1) + " dB apart");
    }
    {
        auto longer = make (48000.0, 128, 2);
        longer->play (1.0, 1500);
        auto exact = make (48000.0, 1500, 2);
        exact->play (1.0, 1500);
        // (the knobs glide as long as a block lasts, but nobody turns any here)
        test::check (differenceDb (exact->left, longer->left) < -60.0, "blocks of 1500 where 128 were announced: " + str (differenceDb (exact->left, longer->left), 1) + " dB apart");
        test::check (exact->restarts() + longer->restarts() == 0, "finite");
    }
    for (double fs : { 44100.0, 88200.0, 96000.0, 192000.0 })
    {
        auto other = make (fs, 512, 2);
        other->play (1.0);
        const double level = (double) (test::rmsDb (other->left, other->at (0.1), other->at (0.7)) - test::rmsDb (stereo->left, 4800, 33600));
        test::check (other->restarts() == 0 && test::allFinite (other->left) && std::abs (level) < 2.0, str (fs, 0) + " Hz: as loud as at 48000: " + str (level) + " dB");

        Player plain (fs);
        plain.set (ids::voice ("drift"), 0.0f);
        plain.on (0.0, 69);
        plain.play (1.0);
        const double cents = centsFrom (plain.left, 440.0, fs, plain.at (0.2));
        test::check (std::abs (cents) < 1.0, str (fs, 0) + " Hz: " + str (cents) + " cents off");
    }
    {
        // a song that jumps, stops and changes its tempo; prepared again in the middle
        Player r;
        rich (r.p);
        r.set (ids::arp ("on"), 1.0f);
        r.set (ids::chord ("one"), 1.0f);
        r.on (0.0, 50); r.on (0.2, 55);
        juce::Random rng (5);
        r.play (1.0, 333, [&] { r.head.bpm = 40.0 + 200.0 * rng.nextDouble(); r.head.playing = rng.nextInt (4) > 0; });
        test::open (r.p, 96000.0, 64);
        test::open (r.p, 44100.0, 1024);
        r.now = 0;
        r.play (0.5, 1024);
        test::check (r.restarts() == 0 && test::allFinite (r.left) && test::peak (r.left) < 4.0f, "a restless song");
    }
});

static test::Suite ending ("instrument: it ends when it says so", []
{
    Player r;
    rich (r.p);
    r.set (ids::clipOn, 0.0f);
    phrase (r);
    r.play (1.0);
    const double tail = r.p.getTailLengthSeconds();
    test::check (tail > 0.2 && tail < 60.0, "a tail of " + str (tail) + " s");
    const float loud = test::rmsDb (r.left, 0, r.at (0.7));
    const auto from = r.left.size();
    r.play (tail + 0.2);
    const float after = test::rmsDb (r.left, from + r.at (tail), from + r.at (tail + 0.2));
    test::check (after < loud - 55.0f, "after it " + str (after, 1) + " dB, it was " + str (loud, 1));
    test::check (r.p.engine.feedback.numSounding.load() == 0, "no voice is left");
    std::cout << "  tail " << str (tail) << " s: from " << str (loud, 1) << " to " << str (after, 1) << " dB" << std::endl;
});

//==============================================================================
namespace
{
    /** Table, spectrum and grains with five copies each, both filters at 24 dB, four LFOs, 14 routes and every effect. */
    void heavy (StSynthProcessor& p)
    {
        using test::set;
        const char* const names[] = { "Velvet Saw", "Glass Choir", "Dust" };
        for (int s = 0; s < 3; ++s)
        {
            set (p, ids::source (s, "on"), 1.0f); set (p, ids::source (s, "type"), (float) s); set (p, ids::source (s, "unison"), 5.0f); set (p, ids::source (s, "pos"), 40.0f);
            set (p, ids::source (s, "level"), 60.0f); set (p, ids::source (s, "route"), (float) (s == 2 ? (int) Route::both : s));
            p.library.choose (s, (SourceType) s, "factory:" + juce::String (names[s]));
        }
        for (int f = 0; f < 2; ++f) { set (p, ids::filter (f, "on"), 1.0f); set (p, ids::filter (f, "type"), (float) (int) FilterType::low24); set (p, ids::filter (f, "cutoff"), 2500.0f); set (p, ids::filter (f, "reso"), 40.0f); }
        for (int l = 0; l < 4; ++l) set (p, ids::lfo (l, "shape"), (float) l);
        for (int f = 0; f < kNumFx; ++f) set (p, ids::fx ((Fx) f, "on"), 1.0f);
        const int targets[] = { target::source (0, target::pos), target::source (1, target::pos), target::source (2, target::pos), target::filter (0, target::cutoff), target::filter (1, target::cutoff), target::source (0, target::detune),
                                target::source (1, target::level), target::source (2, target::pan), target::filter (0, target::reso), target::source (0, target::fine), target::source (2, target::spray), target::source (0, target::level),
                                target::filter (1, target::reso), target::source (1, target::pan) };
        for (int i = 0; i < 14; ++i) p.patch.setRoute ({ i % 5 == 4 ? srcEnv + 1 : srcLfo + i % 4, targets[i], 0.15f, (i & 1) == 0, true });
    }
    /** What a second of sound takes while the keys are held: percent of one core, the best of a few goes, and millions of instructions. */
    struct Cost { double percent = 0.0, work = 0.0; };
    Cost cost (const std::function<void (StSynthProcessor&)>& setup, int notes, double fs = 48000.0)
    {
        Player r (fs);
        setup (r.p);
        for (int i = 0; i < notes; ++i) r.on (0.0, 40 + 4 * i);
        r.play (0.4);
        double best = 1.0e9, work = 1.0e9;
        for (int i = 0; i < 6; ++i)
        {
            const double w = test::millionInstructions(), t = test::threadMs();
            r.play (0.3);
            best = juce::jmin (best, test::threadMs() - t);
            work = juce::jmin (work, test::millionInstructions() - w);
        }
        test::check (r.p.engine.feedback.numSounding.load() == notes && r.restarts() == 0, "all notes sound");
        return { best / 300.0 * 100.0, work / 0.3 };
    }
}
static test::Suite atRest ("instrument: what is turned while nothing sounds holds from the first sample of the next note", []
{
    auto begins = [] (int block, int late, bool turnedAtRest)
    {
        Player r;
        r.content (0, SourceType::wavetable, "Basic Shapes");
        auto turn = [&r] { r.set (ids::fx (Fx::eq, "on"), 1.0f); r.set (ids::fx (Fx::eq, "lowgain"), 12.0f); r.set (ids::fx (Fx::eq, "lowfreq"), 800.0f); };
        if (! turnedAtRest) turn();
        const auto second = (std::int64_t) (block * (4 * 48000 / block));              // at the beginning of a block
        r.events.push_back ({ 0, juce::MidiMessage::noteOn (1, 48, 0.8f) });
        r.events.push_back ({ 9600 + late, juce::MidiMessage::noteOff (1, 48) });
        r.events.push_back ({ second, juce::MidiMessage::noteOn (1, 48, 0.8f) });
        r.play ((double) (second - 40 * block) / 48000.0, block);
        if (turnedAtRest) turn();
        r.play (0.05 + 40.0 * block / 48000.0, block);
        return test::rmsDb (std::vector<float> (r.left.begin() + (long) second, r.left.begin() + (long) second + 480));
    };
    for (int block : { 512, 441, 100, 33 })
        for (int late : { 0, 17 })
        {
            const float at = begins (block, late, true), always = begins (block, late, false);
            test::check (std::abs (at - always) < 0.2f, "blocks of " + juce::String (block) + ", key up " + juce::String (late) + " later: the note begins with " + str (at, 1) + " dB, " + str (always, 1) + " if it was turned before");
        }
});

static test::Suite costs ("instrument: what it costs", []
{
    auto say = [] (const juce::String& what, Cost c) { std::cout << "  " << what << ": " << str (c.percent) << " % of a core, " << juce::roundToInt (c.work) << " million instructions a second" << std::endl; return c; };
    say ("Init, nothing played", cost ([] (StSynthProcessor&) {}, 0));
    say ("Init, one note", cost ([] (StSynthProcessor&) {}, 1));
    say ("Init, eight notes", cost ([] (StSynthProcessor&) {}, 8));
    say ("Velvet Engine, eight notes", cost ([] (StSynthProcessor& p) { p.presets.loadPreset (1); test::set (p, ids::voice ("voices"), 8.0f); }, 8));
    const auto full = say ("three sources of five copies, both filters, all effects, eight notes", cost (heavy, 8));
    test::check (test::isCheap (full.percent, full.work, 30.0, 3500.0), "far from too slow: " + str (full.percent) + " %, " + juce::String (juce::roundToInt (full.work)) + " million instructions a second");
});
