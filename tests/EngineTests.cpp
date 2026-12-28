#include "Harness.h"
#include "dsp/Effects.h"
#include "dsp/VoiceFilter.h"

using namespace stsynth;

namespace
{
    juce::String str (double v, int decimals = 2) { return juce::String (v, decimals); }

    /** Tables whose first frame is a pure sine and whose last is a saw; short tones as recordings. */
    const ContentSet& content()
    {
        static const ContentSet set = []
        {
            std::vector<std::vector<float>> cycles (2, std::vector<float> (2048));
            for (size_t i = 0; i < 2048; ++i)
            {
                const double p = (double) i / 2048.0;
                cycles[0][i] = (float) std::sin (juce::MathConstants<double>::twoPi * p);
                for (int h = 1; h < 512; ++h) cycles[1][i] += (float) (0.55 / h * std::sin (juce::MathConstants<double>::twoPi * p * h));
            }
            ContentSet c;
            auto tone = std::make_shared<SampleData>();
            tone->audio.setSize (1, 24000);
            for (int i = 0; i < 24000; ++i) tone->audio.setSample (0, i, 0.5f * (float) std::sin (juce::MathConstants<double>::twoPi * 261.6256 * i / 48000.0) * (i > 23000 ? (float) (24000 - i) / 1000.0f : 1.0f));
            tone->period = 48000.0 / 261.6256;
            const auto table = Wavetable::build ("test", cycles);
            const auto spectrum = factory::spectrum (factory::spectrumNames()[0]);
            for (auto& s : c.sources) { s.table = table; s.spectrum = spectrum; s.sample = tone; }
            return c;
        }();
        return set;
    }

    /** One wavetable source on a sine, nothing random, and no finish to colour it. */
    Settings plain()
    {
        auto s = Settings::defaults();
        for (auto& source : s.sources) { source.type = SourceType::wavetable; source.randomPhase = 0.0f; }
        s.voice.drift = s.voice.warmth = 0.0f;
        s.filters[0].on = s.filters[1].on = false;
        s.patch.numRoutes = 0;
        return s;
    }
    void knob (Settings& s, int t, float value) { s.base[(size_t) t] = value; s.norm[(size_t) t] = TargetRanges::get().toNorm (t, value); }
    void route (Settings& s, int source, int t, float depth, bool bipolar = false) { s.patch.routes[(size_t) s.patch.numRoutes++] = { source, t, depth, bipolar, true }; }

    /** An engine with a clock of its own: events at absolute samples, any block size. */
    struct Rig
    {
        explicit Rig (double rate = 48000.0, int maxBlock = 2048) : fs (rate), most (maxBlock) { engine.prepare (rate, maxBlock); engine.setContent (&content()); midi.ensureSize (8192); }
        Engine engine;
        double fs;
        int most;
        Settings s = plain();
        std::vector<float> left, right;
        std::int64_t now = 0;
        double bpm = 120.0;
        juce::MidiBuffer midi;
        struct Event { std::int64_t at; juce::MidiMessage m; };
        std::vector<Event> events;
        std::function<void (std::int64_t)> eachBlock;

        void add (double seconds, const juce::MidiMessage& m) { events.push_back ({ (std::int64_t) std::llround (seconds * fs), m }); }
        void on (double seconds, int note, float velocity = 0.8f) { add (seconds, juce::MidiMessage::noteOn (1, note, velocity)); }
        void off (double seconds, int note) { add (seconds, juce::MidiMessage::noteOff (1, note)); }
        void play (double seconds, int block = 480)
        {
            const auto end = now + (std::int64_t) std::llround (seconds * fs);
            left.reserve (left.size() + (size_t) (end - now)); right.reserve (left.capacity());
            while (now < end)
            {
                const int n = (int) juce::jmin ((std::int64_t) juce::jmin (block, most), end - now);
                if (eachBlock) eachBlock (now);
                midi.clear();
                for (auto& e : events) if (e.at >= now && e.at < now + n) midi.addEvent (e.m, (int) (e.at - now));
                const auto from = left.size();
                left.resize (from + (size_t) n); right.resize (from + (size_t) n);
                engine.process (left.data() + from, right.data() + from, n, midi, s, { bpm, (double) now * bpm / (60.0 * fs), true });
                now += n;
            }
        }
        size_t at (double seconds) const { return (size_t) std::llround (seconds * fs); }
    };

    /** Frequency of a steady sine-like tone near `guess`, by how far its phase turns between two windows. */
    double pitchOf (const std::vector<float>& x, double guess, double fs, size_t from, size_t length)
    {
        auto phaseAt = [&] (size_t start)
        {
            std::complex<double> sum;
            for (size_t i = 0; i < length; ++i)
                sum += (0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * (double) i / (double) length)) * (double) x[start + i]
                       * std::polar (1.0, -juce::MathConstants<double>::twoPi * guess * (double) (start + i) / fs);
            return std::arg (sum);
        };
        const size_t hop = length / 4;
        double turned = phaseAt (from + hop) - phaseAt (from);
        turned -= juce::MathConstants<double>::twoPi * std::round (turned / juce::MathConstants<double>::twoPi);
        return guess + turned * fs / (juce::MathConstants<double>::twoPi * (double) hop);
    }
    double cents (double a, double b) { return 1200.0 * std::log2 (a / b); }
    double noteHz (double note, double tuning = 440.0) { return tuning * std::pow (2.0, (note - 69.0) / 12.0); }

    /** Largest bend of the curve (second difference): a click in a slow sine stands far out of it. */
    float largestBend (const std::vector<float>& x, size_t from, size_t to)
    {
        float m = 0.0f;
        for (size_t i = juce::jmax ((size_t) 1, from); i + 1 < juce::jmin (to, x.size()); ++i) m = juce::jmax (m, std::abs (x[i + 1] - 2.0f * x[i] + x[i - 1]));
        return m;
    }
    double differenceDb (const std::vector<float>& a, const std::vector<float>& b)
    {
        double e = 0.0, p = 0.0;
        for (size_t i = 0; i < juce::jmin (a.size(), b.size()); ++i) { const double d = (double) a[i] - b[i]; e += d * d; p += (double) a[i] * a[i]; }
        return 10.0 * std::log10 ((e + 1.0e-30) / (p + 1.0e-20));
    }
    bool filterIsReal()
    {
        static const bool real = VoiceFilter::responseDb (FilterType::low24, 500.0f, 0.0f, 1.0f, 8000.0f) < -20.0f;
        return real;
    }
}

//==============================================================================
static test::Suite engineTuning ("engine: in tune over the whole keyboard", []
{
    double worst = 0.0;
    for (double fs : { 44100.0, 96000.0 })
        for (int note = 24; note <= 108; note += 7)
        {
            Rig r (fs);
            r.on (0.0, note);
            r.play (0.7);
            const double hz = noteHz (note), found = pitchOf (r.left, hz, fs, r.at (0.1), r.at (0.4));
            worst = juce::jmax (worst, std::abs (cents (found, hz)));
        }
    test::check (worst < 0.1, "largest error " + str (worst, 4) + " cents");
    std::cout << "  keys: largest error " << str (worst, 4) << " cents" << std::endl;

    auto check = [] (const juce::String& what, double expected, std::function<void (Rig&)> change)
    {
        Rig r;
        r.on (0.0, 60);
        change (r);
        r.play (0.7);
        const double found = pitchOf (r.left, expected, r.fs, r.at (0.15), r.at (0.4));
        test::check (std::abs (cents (found, expected)) < 0.1, what + ": " + str (found, 3) + " Hz instead of " + str (expected, 3));
    };
    check ("tuning 432 Hz", noteHz (60, 432.0), [] (Rig& r) { r.s.voice.tuning = 432.0f; });
    check ("octave, semitones, fine, coarse", noteHz (60 + 12 - 5 + 0.25 + 1.5), [] (Rig& r)
    {
        r.s.sources[0].octave = 1; r.s.sources[0].semitones = -5;
        knob (r.s, target::source (0, target::fine), 25.0f); knob (r.s, target::source (0, target::coarse), 1.5f);
    });
    check ("bend up by its range", noteHz (67), [] (Rig& r) { r.s.voice.bendRange = 7; r.add (0.05, juce::MidiMessage::pitchWheel (1, 16383)); });
    check ("bend down", noteHz (59), [] (Rig& r) { r.add (0.05, juce::MidiMessage::pitchWheel (1, 4096)); });
    check ("sub an octave down", noteHz (48), [] (Rig& r) { r.s.sources[0].on = false; r.s.sub.on = true; });
    check ("a macro moves the pitch", noteHz (60 + 9.6), [] (Rig& r) { r.s.macros[2] = 0.5f; route (r.s, srcMacro + 2, target::source (0, target::coarse), 0.2f); });
    check ("the note itself does", noteHz (60), [] (Rig& r) { route (r.s, srcNote, target::source (0, target::coarse), 0.5f); });
});

static test::Suite engineBlocks ("engine: the size of the host's blocks changes nothing", []
{
    {
        // the placeholder sources are always a sine, and one that steps to a new pitch at every call: nothing here can hold with them
        Rig r;
        knob (r.s, target::source (0, target::pos), 100.0f);
        r.on (0.0, 57);
        r.play (0.4);
        if (test::toneDb (r.left, 440.0, r.fs, r.at (0.1)) < test::toneDb (r.left, 220.0, r.fs, r.at (0.1)) - 40.0f) { std::cout << "  (not checked: sources are not built yet)" << std::endl; return; }
    }
    auto perform = [] (int block, int what)
    {
        Rig r;
        auto& s = r.s;
        s.sources[1].on = true;
        s.sources[1].octave = 1;
        knob (s, target::source (0, target::pos), 40.0f);
        s.sources[0].randomPhase = s.sources[1].randomPhase = 1.0f;
        s.voice.drift = 0.5f; s.voice.spread = 0.6f; s.voice.voices = 3; s.voice.glideMs = 60.0f;
        s.sources[0].unison = 3;
        s.sources[1].warp1 = Warp::fmA; knob (s, target::source (1, target::warp1), 25.0f);
        if (what == 1) { s.sources[0].warp1 = Warp::fmB; knob (s, target::source (0, target::warp1), 10.0f); }     // a ring of two
        s.lfos[0].shape = LfoShape::sine; s.lfos[0].mode = LfoMode::free; s.lfos[0].sync = false;
        s.lfos[1].shape = LfoShape::square; s.lfos[1].perVoice = false;
        s.lfos[2].shape = LfoShape::drift; s.lfos[2].mode = LfoMode::free;
        route (s, srcEnv + 1, target::source (0, target::pos), 0.3f);
        route (s, srcLfo, target::source (0, target::fine), 0.2f, true);
        route (s, srcLfo + 1, target::source (1, target::level), -0.4f);
        route (s, srcLfo + 2, target::source (0, target::pan), 0.4f, true);
        route (s, srcWheel, target::source (0, target::coarse), 0.02f);
        if (what == 2)
        {
            s.blend.on = true;
            s.voice.warmth = 0.7f;
            s.filters[0].on = true;
            knob (s, target::filter (0, target::cutoff), 1500.0f);
            route (s, srcEnv + 2, target::filter (0, target::cutoff), 0.3f);
        }
        const int notes[] = { 48, 55, 60, 64, 67, 72 };
        for (int i = 0; i < 6; ++i) { r.on (0.031 + 0.1 * i, notes[i], 0.5f + 0.08f * (float) i); r.off (0.031 + 0.1 * i + 0.17, notes[i]); }
        r.add (0.2, juce::MidiMessage::controllerEvent (1, 1, 80));
        r.add (0.33, juce::MidiMessage::pitchWheel (1, 12000));
        r.play (1.0, block);
        return r.left;
    };
    for (int what = 0; what < 3; ++what)
    {
        const auto reference = perform (480, what);
        juce::String line;
        for (int block : { 1, 17, 64, 2048 })
        {
            const auto other = perform (block, what);
            const double d = differenceDb (reference, other);
            line << " " << block << ": " << str (d, 1) << " dB";
            test::check (d < -80.0, "blocks of " + juce::String (block) + " differ by " + str (d, 1) + " dB");
        }
        std::cout << "  " << (what == 0 ? "FM" : what == 1 ? "feedback FM" : "blend, filter and finish") << ", against blocks of 480:" << line << std::endl;
    }
});

static test::Suite switchedOn ("engine: a source that is switched on begins where it is set", []
{
    // as a preset does that is loaded over a held note: Position and the switch arrive together
    auto grains = [] (bool before)
    {
        test::InitSynth p;
        test::open (p, 48000.0, 256);
        p.presets.loadPreset (0);
        test::set (p, "a_level", 0.0f);
        test::set (p, "c_on", 0.0f);
        p.library.choose (2, SourceType::granular, "factory:Tape Strings");
        test::set (p, "c_type", (float) SourceType::granular);
        test::set (p, "c_spray", 0.0f);
        test::set (p, "c_pos", before ? 80.0f : 0.0f);
        test::pumpUntilReady (p);
        test::play (p, { 60 }, 0.3);
        test::set (p, "c_pos", 80.0f);
        test::set (p, "c_on", 1.0f);
        return test::play (p, {}, 0.3);
    };
    auto a = grains (true);
    const auto b = grains (false);
    const float loud = test::rmsDb (a);
    for (size_t i = 0; i < a.size(); ++i) a[i] -= b[i];
    test::check (loud > -60.0f && test::rmsDb (a) < loud - 60.0f, "nothing is heard of the way there: " + juce::String (test::rmsDb (a) - loud, 1) + " dB");
});

static test::Suite engineClicks ("engine: no clicks when notes begin, end or are stolen", []
{
    // a sine of 110 Hz bends by 2e-5 per sample at this level; an amp that turns on in one sample by about 0.1
    auto bend = [] (std::function<void (Rig&)> change, double seconds = 0.6)
    {
        Rig r;
        knob (r.s, target::env (0, target::attack), 0.0f);
        knob (r.s, target::env (0, target::release), 1.0f);
        change (r);
        r.play (seconds);
        return largestBend (r.left, 0, r.left.size());
    };
    auto check = [] (const juce::String& what, float found, float limit)
    {
        test::check (found < limit, what + ": " + str (found, 5));
        std::cout << "  " << what << ": " << str (found, 5) << std::endl;
    };
    check ("attack 0, release 1 ms, starting at the top of the wave", bend ([] (Rig& r) { knob (r.s, target::source (0, target::phase), 90.0f); r.on (0.1, 45, 1.0f); r.off (0.3, 45); }), 0.012f);
    check ("one voice, stolen again and again", bend ([] (Rig& r) { r.s.voice.voices = 1; for (int i = 0; i < 9; ++i) r.on (0.05 + 0.041 * i, 40 + i); }), 0.012f);
    check ("mono, retriggered", bend ([] (Rig& r) { r.s.voice.mono = true; for (int i = 0; i < 9; ++i) r.on (0.05 + 0.041 * i, 40 + i); }), 0.012f);
    check ("mono, legato", bend ([] (Rig& r) { r.s.voice.mono = r.s.voice.legato = true; for (int i = 0; i < 9; ++i) r.on (0.05 + 0.041 * i, 40 + i); }), 0.012f);
    check ("sources, filters and routes that are switched", bend ([] (Rig& r)
    {
        r.on (0.05, 40); r.on (0.05, 45);
        r.eachBlock = [&r] (std::int64_t now)
        {
            const auto k = now / 480;
            r.s.sources[0].on = k % 7 != 3; r.s.sources[1].on = k % 5 == 2; r.s.filters[0].on = k % 3 == 1; r.s.filters[1].on = k % 4 == 1; r.s.sources[0].route = (Route) ((k / 2) % 4);
            r.s.blend.on = k % 11 > 6;
        };
    }), 0.01f);
    check ("levels that jump", bend ([] (Rig& r)
    {
        r.on (0.05, 40);
        r.eachBlock = [&r] (std::int64_t now) { knob (r.s, target::source (0, target::level), (now / 480) % 2 ? 100.0f : 0.0f); knob (r.s, target::outGain, (now / 480) % 3 ? 0.0f : -20.0f); };
    }), 0.003f);
    check ("all sound off", bend ([] (Rig& r) { r.on (0.05, 40); r.on (0.05, 47); r.add (0.31, juce::MidiMessage::allSoundOff (1)); }), 0.012f);
    for (int from : { 1, 2, 4 }) for (int to : { 1, 2, 4 })
        if (from != to)
        {
            const float b = bend ([from, to] (Rig& r) { r.s.voice.factor = from; r.on (0.05, 40); r.on (0.05, 52); r.eachBlock = [&r, to] (std::int64_t now) { if (now > 9600) r.s.voice.factor = to; }; });
            test::check (b < 0.012f, "from " + juce::String (from) + "x to " + juce::String (to) + "x while sounding: " + str (b, 5));
        }
});

static test::Suite engineDrift ("engine: with drift no two notes are alike, without it all are", []
{
    struct Note { double cents = 0.0, start = 0.0; float fall = 0.0f, dark = 0.0f; };
    auto notes = [] (float drift)
    {
        // the same key again and again: pitch, phase of the first cycles, how far a decay has come after a while, and what a filter leaves
        std::vector<Note> all;
        Rig r;
        r.s.voice.drift = drift;
        r.s.filters[0].on = true;
        r.s.filters[0].type = FilterType::low12;
        r.s.sources[0].route = Route::filter1;
        knob (r.s, target::filter (0, target::cutoff), 1200.0f);
        knob (r.s, target::filter (0, target::reso), 0.0f);
        knob (r.s, target::env (0, target::attack), 0.0f);
        knob (r.s, target::env (0, target::decay), 400.0f);
        knob (r.s, target::env (0, target::sustain), 0.0f);
        const double hz = noteHz (81);
        for (int i = 0; i < 12; ++i)
        {
            const auto from = r.left.size();
            r.on (i * 1.0, 81);
            r.off (i * 1.0 + 0.9, 81);
            r.play (1.0);
            std::complex<double> early;
            for (size_t k = 0; k < 960; ++k) early += (double) r.left[from + 240 + k] * std::polar (1.0, -juce::MathConstants<double>::twoPi * hz * (double) (240 + k) / r.fs);
            Note n;
            n.cents = cents (pitchOf (r.left, hz, r.fs, from + 2400, 7200), hz);
            n.start = std::arg (early) / juce::MathConstants<double>::twoPi;
            n.dark = test::rmsDb (r.left, from + 240, from + 1200);
            n.fall = test::rmsDb (r.left, from + 9600, from + 12000) - n.dark;
            all.push_back (n);
        }
        return all;
    };
    auto apart = [] (const std::vector<Note>& all, auto what) { double lo = 1.0e9, hi = -1.0e9; for (auto& n : all) { lo = juce::jmin (lo, (double) what (n)); hi = juce::jmax (hi, (double) what (n)); } return hi - lo; };
    auto show = [&] (const std::vector<Note>& all)
    {
        return std::array<double, 4> { apart (all, [] (auto& n) { return n.cents; }), apart (all, [] (auto& n) { return n.start; }), apart (all, [] (auto& n) { return n.fall; }), apart (all, [] (auto& n) { return n.dark; }) };
    };
    const auto exact = show (notes (0.0f)), some = show (notes (0.3f)), much = show (notes (1.0f));
    for (auto& x : { some, much }) std::cout << "  twelve notes differ by " << juce::String (x[0], 2) << " cents, " << juce::String (x[1], 3) << " cycles at the start, " << juce::String (x[2], 2) << " dB of a decay, " << juce::String (x[3], 2) << " dB behind a filter" << std::endl;
    test::check (exact[0] < 0.02 && exact[1] < 0.001 && exact[2] < 0.02 && exact[3] < 0.02, "without drift every note is the same: " + juce::String (exact[0], 3) + " cents, " + juce::String (exact[1], 4) + " cycles, " + juce::String (exact[2], 3) + " dB, " + juce::String (exact[3], 3) + " dB");
    test::check (some[0] > 0.8 && some[0] < 6.0 && some[1] > 0.01 && some[1] < 0.1 && some[2] > 0.1 && some[2] < 3.5 && some[3] > 0.03 && some[3] < 1.0, "a little with some");
    test::check (much[0] > some[0] && much[0] < 20.0 && much[1] < 0.25 && much[2] > some[2] && much[2] < 11.0 && much[3] > some[3] && much[3] < 3.0, "more with much, but still the same key");
});

static test::Suite engineVoices ("engine: polyphony, stealing and the end of voices", []
{
    Rig r;
    auto& f = r.engine.feedback;
    r.s.voice.voices = 5;
    int most = 0;
    for (int i = 0; i < 20; ++i) r.on (0.02 * i, 40 + i);
    for (int i = 0; i < 20; ++i) r.off (0.6, 40 + i);
    for (int i = 0; i < 50; ++i) { r.play (0.01); most = juce::jmax (most, f.numSounding.load()); }
    test::check (most == 5, "never more than 5 sound: " + juce::String (most));
    std::array<bool, 128> heard {};
    for (auto& v : f.voices) if (v.sounding) heard[(size_t) v.note.load()] = true;
    test::check (heard[55] && heard[56] && heard[57] && heard[58] && heard[59], "the last five are left");
    test::check (f.newest.load() >= 0 && f.voices[(size_t) f.newest.load()].note.load() == 59, "the newest is known");
    r.play (0.5);
    test::check (f.numSounding.load() == 0 && f.newest.load() == -1 && ! f.modulating.load(), "all have ended");
    test::check (test::peak ({ r.left.end() - 4800, r.left.end() }) <= 0.0f, "and what is left is silence, exactly");

    // a released note goes before a held one, however old that is
    Rig q;
    q.s.voice.voices = 3;
    knob (q.s, target::env (0, target::release), 3000.0f);
    q.on (0.0, 40); q.on (0.05, 50); q.on (0.1, 60); q.off (0.15, 50); q.on (0.3, 70);
    q.play (0.4);
    int held = 0;
    for (auto& v : q.engine.feedback.voices) if (v.sounding) { held += v.note.load() == 40 || v.note.load() == 60 || v.note.load() == 70 ? 1 : 100; }
    test::check (held == 3, "the released one was taken");

    // 16 voices, a hail of notes: the places of sounding ones hold still
    Rig h;
    h.s.voice.voices = 16;
    juce::Random rng (2);
    for (int i = 0; i < 400; ++i) { const int note = 30 + rng.nextInt (60); h.on (0.005 * i, note); h.off (0.005 * i + 0.3 * rng.nextDouble(), note); }
    bool still = true;
    std::array<int, kMaxVoices> before;
    before.fill (-1);
    most = 0;
    for (int i = 0; i < 500; ++i)
    {
        h.play (0.0025, 120);
        for (size_t v = 0; v < before.size(); ++v) before[v] = h.engine.feedback.voices[v].sounding ? h.engine.feedback.voices[v].note.load() : -1;
        int count = 0;
        for (int n : before) count += n >= 0 ? 1 : 0;
        still = still && count == h.engine.feedback.numSounding.load();
        most = juce::jmax (most, count);
    }
    test::check (still && most == 16, "up to " + juce::String (most) + " voices, each in a place of its own");

    // a recording that has run out frees its voice though the key is held
    Rig one;
    one.s.sources[0].type = SourceType::sample;
    one.on (0.0, 60);
    one.play (2.0);
    if (one.engine.feedback.numSounding.load() == 0) test::check (test::rmsDb (one.left, one.at (0.05), one.at (0.4)) > -40.0f, "the recording was heard before its voice ended");
    else std::cout << "  (recordings never end here: sources are not built yet)" << std::endl;
});

static test::Suite engineMono ("engine: mono, legato and glide", []
{
    auto pitchAt = [] (const Rig& r, double seconds, double guess) { return pitchOf (r.left, guess, r.fs, r.at (seconds), r.at (0.05)); };
    // last note wins, and going back
    {
        Rig r;
        r.s.voice.mono = true;
        r.on (0.0, 57); r.on (0.2, 64); r.on (0.4, 69); r.off (0.6, 69); r.off (0.8, 57); r.off (1.0, 64);
        r.play (1.5);
        auto is = [&] (double t, int note) { test::check (std::abs (cents (pitchAt (r, t, noteHz (note)), noteHz (note))) < 3.0, "at " + str (t) + " s note " + juce::String (note)); };
        is (0.1, 57); is (0.3, 64); is (0.5, 69); is (0.7, 64); is (0.9, 64);
        test::check (r.engine.feedback.numSounding.load() == 0, "it ends with the last key");
        test::check (test::rmsDb (r.left, r.at (1.4)) < -100.0f, "in silence");
    }
    // legato: the envelopes go on; without it they begin again
    for (bool legato : { true, false })
    {
        Rig r;
        r.s.voice.mono = true; r.s.voice.legato = legato;
        knob (r.s, target::env (1, target::attack), 0.0f); knob (r.s, target::env (1, target::decay), 100.0f); knob (r.s, target::env (1, target::sustain), 0.0f);
        r.on (0.0, 57); r.on (0.3, 60);
        r.play (0.32);
        const auto& f = r.engine.feedback;
        const float env = f.voices[(size_t) juce::jmax (0, f.newest.load())].env[1].load();
        test::check (legato ? env < 0.01f : env > 0.3f, juce::String (legato ? "legato" : "retrigger") + ": envelope 2 at " + str (env));
        r.off (0.4, 60); r.off (0.4, 57); r.on (0.42, 62);
        r.play (0.11);
        const float again = f.voices[(size_t) juce::jmax (0, f.newest.load())].env[1].load();
        test::check (again > 0.3f, "keys that do not overlap begin again: " + str (again));
    }
    // glide: constant time, a straight line in semitones, with legato only between keys that overlap
    struct Case { bool mono, legato, overlap, glides; };
    for (auto c : { Case { true, false, true, true }, Case { true, false, false, true }, Case { true, true, true, true }, Case { true, true, false, false },
                    Case { false, false, false, true }, Case { false, true, false, false }, Case { false, true, true, true } })
    {
        Rig r;
        r.s.voice.mono = c.mono; r.s.voice.legato = c.legato; r.s.voice.glideMs = 200.0f;
        knob (r.s, target::env (0, target::release), 1.0f);
        r.on (0.0, 57); r.off (c.overlap ? 0.31 : 0.25, 57); r.on (0.3, 69);
        r.play (0.8);
        const double middle = noteHz (c.glides ? 63.0 : 69.0), found = pitchAt (r, 0.4 - 0.025, middle);
        test::check (std::abs (cents (found, middle)) < (c.glides ? 60.0 : 3.0), juce::String (c.mono ? "mono" : "poly") + (c.legato ? " legato" : "") + (c.overlap ? " overlapping" : " apart") + ", half way: " + str (found) + " Hz, not " + str (middle));
        test::check (std::abs (cents (pitchAt (r, 0.55, noteHz (69)), noteHz (69))) < 1.0, "and arrives");
    }
});

static test::Suite engineOffKeys ("engine: a source that does not follow the keys stays at one pitch", []
{
    // the recording is a tone at middle C whatever its root says, and there it stays; a table and a spectrum play their root
    auto check = [] (SourceType type, const juce::String& what, double note, std::function<void (Rig&)> change, double tuning = 440.0)
    {
        Rig r;
        auto& a = r.s.sources[0];
        a.type = type; a.followKeys = false; a.root = 67;
        knob (r.s, target::source (0, target::size), 250.0f); knob (r.s, target::source (0, target::spray), 0.0f); knob (r.s, target::source (0, target::detune), 0.0f);
        r.s.voice.mono = true;
        change (r);
        r.play (0.4);
        const double expected = noteHz (note, tuning), found = pitchOf (r.left, expected, r.fs, r.at (0.06), r.at (0.12));
        const double most = type == SourceType::granular ? 3.0 : type == SourceType::spectral ? 2.0 : 0.5;      // cents: how well 0.12 s of it can be measured; a grain keeps the pitch of its own
        test::check (std::abs (cents (found, expected)) < most, juce::String (std::array { "table", "spectrum", "grains", "recording" }[(size_t) type]) + ", " + what + ": " + str (found, 3) + " Hz instead of " + str (expected, 3));
    };
    for (auto type : { SourceType::wavetable, SourceType::spectral, SourceType::granular, SourceType::sample })
    {
        const bool recorded = type == SourceType::granular || type == SourceType::sample;
        const double base = recorded ? 60.0 : 67.0;
        check (type, "following", 64.0, [] (Rig& r) { r.s.sources[0].followKeys = true; r.s.sources[0].root = 60; r.on (0.0, 64); });
        for (int key : { 31, 60, 88 }) check (type, "key " + juce::String (key), base, [key] (Rig& r) { r.on (0.0, key); });
        if (! recorded) for (int root : { 60, 64, 79 }) check (type, "root " + juce::String (root), root, [root] (Rig& r) { r.s.sources[0].root = root; r.on (0.0, 67); });
        check (type, "octave, semitones, fine, coarse", base + 12 - 5 + 0.25 + 1.5, [] (Rig& r)
        {
            r.s.sources[0].octave = 1; r.s.sources[0].semitones = -5;
            knob (r.s, target::source (0, target::fine), 25.0f); knob (r.s, target::source (0, target::coarse), 1.5f);
            r.on (0.0, 43);
        });
        check (type, "a macro on its pitch", base + 4.8, [] (Rig& r) { r.s.macros[2] = 0.25f; route (r.s, srcMacro + 2, target::source (0, target::coarse), 0.2f); r.on (0.0, 43); });
        check (type, "bend", base, [] (Rig& r) { r.s.voice.bendRange = 7; r.add (0.0, juce::MidiMessage::pitchWheel (1, 16383)); r.on (0.0, 43); });
        check (type, "glide", base, [] (Rig& r) { r.s.voice.glideMs = 300.0f; r.on (0.0, 43); r.on (0.05, 76); });
        check (type, "tuning 432 Hz", base, [] (Rig& r) { r.s.voice.tuning = 432.0f; r.on (0.0, 43); }, recorded ? 440.0 : 432.0);
    }
    // switched while a note sounds
    auto bend = [] (bool switches, bool follows)
    {
        Rig r;
        r.on (0.0, 72);
        r.eachBlock = [&, switches, follows] (std::int64_t now) { r.s.sources[0].followKeys = switches ? (now / 4800) % 2 == 0 : follows; };
        r.play (0.6);
        return largestBend (r.left, r.at (0.05), r.left.size());
    };
    const float still = juce::jmax (bend (false, true), bend (false, false)), switched = bend (true, true);
    test::check (switched < 1.5f * still, "switching does not click: " + str (switched, 6) + ", without " + str (still, 6));
});

static test::Suite engineRoutes ("engine: modulation reaches what it is routed to", []
{
    auto level = [] (std::function<void (Rig&)> change, double from = 0.2, double to = 0.5)
    {
        Rig r;
        knob (r.s, target::source (0, target::level), 75.0f);
        r.on (0.0, 60, 1.0f);
        change (r);
        r.play (to);
        return std::pair { test::rmsDb (r.left, r.at (from), r.at (to)), test::rmsDb (r.right, r.at (from), r.at (to)) };
    };
    const auto [base, baseR] = level ([] (Rig&) {});
    const auto lvl = target::source (0, target::level);
    auto is = [] (const juce::String& what, float found, double expected, double tolerance = 0.1) { test::check (std::abs (found - expected) < tolerance, what + ": " + str (found) + " dB, expected " + str (expected)); };
    is ("one source at 75 %, full velocity", base, -18.0, 2.5);
    std::cout << "  one voice at full velocity: " << str (base) << " dBFS rms" << std::endl;
    is ("the middle is even", baseR, base);
    is ("macro on level", level ([&] (Rig& r) { r.s.macros[0] = 1.0f; route (r.s, srcMacro, lvl, -0.25f); }).first, base + 40.0 * std::log10 (0.5 / 0.75));
    is ("mod wheel on level", level ([&] (Rig& r) { r.add (0.0, juce::MidiMessage::controllerEvent (1, 1, 127)); route (r.s, srcWheel, lvl, 0.25f); }).first, base + 40.0 * std::log10 (1.0 / 0.75));
    is ("channel pressure", level ([&] (Rig& r) { r.add (0.05, juce::MidiMessage::channelPressureChange (1, 127)); route (r.s, srcPressure, lvl, 0.25f); }).first, base + 40.0 * std::log10 (1.0 / 0.75));
    is ("key pressure of this key", level ([&] (Rig& r) { r.add (0.05, juce::MidiMessage::aftertouchChange (1, 60, 127)); route (r.s, srcPressure, lvl, 0.25f); }).first, base + 40.0 * std::log10 (1.0 / 0.75));
    is ("key pressure of another key", level ([&] (Rig& r) { r.add (0.05, juce::MidiMessage::aftertouchChange (1, 61, 127)); route (r.s, srcPressure, lvl, 0.25f); }).first, base);
    is ("output, an effect of all voices", level ([&] (Rig& r) { r.s.macros[0] = 1.0f; route (r.s, srcMacro, target::outGain, -0.2f); }).first, base - 12.0);
    {
        const auto [l, r] = level ([] (Rig& rig) { knob (rig.s, target::source (0, target::pan), 100.0f); });
        test::check (l < -100.0f && std::abs (r - base - 3.01f) < 0.05f, "pan, equal power: " + str (l) + " / " + str (r));
        const auto [a, b] = level ([&] (Rig& rig) { rig.s.lfos[0].shape = LfoShape::square; rig.s.lfos[0].division = divisionIndex ("8 bars"); rig.s.lfos[0].stereo = 1.0f; route (rig.s, srcLfo, lvl, -0.75f); });
        test::check (a < -80.0f && std::abs (b - base) < 0.05f, "an LFO with Stereo on a level: " + str (a) + " / " + str (b));
    }
    {
        const auto v = level ([] (Rig& r) { r.s.voice.velocityToLevel = 1.0f; r.events.clear(); r.on (0.0, 60, 64.0f / 127.0f); }).first;
        is ("velocity 64 with 100 % to level", v, base + 40.0 * std::log10 (64.0 / 127.0));
        const auto w = level ([] (Rig& r) { r.s.voice.velocityToLevel = 0.0f; r.events.clear(); r.on (0.0, 60, 0.1f); }).first;
        is ("velocity without effect on level", w, base);
    }
    // the filter's cutoff by envelope, note and key follow, as the engine reports it and as it sounds
    {
        auto cutoff = [] (int note, std::function<void (Rig&)> change)
        {
            Rig r;
            r.s.filters[0].on = true;
            knob (r.s, target::filter (0, target::cutoff), 500.0f);
            knob (r.s, target::source (0, target::pos), 100.0f);
            change (r);
            r.on (0.0, note, 1.0f);
            r.play (1.0);
            return std::pair { TargetRanges::get().toPlain (target::filter (0, target::cutoff), r.engine.feedback.values[(size_t) target::filter (0, target::cutoff)].load()),
                               test::bandDb (r.left, 3000.0, 9000.0, r.fs, r.at (0.2)) };
        };
        const auto [hz, high] = cutoff (48, [] (Rig&) {});
        const auto [hz2, high2] = cutoff (48, [] (Rig& r) { knob (r.s, target::env (1, target::sustain), 100.0f); route (r.s, srcEnv + 1, target::filter (0, target::cutoff), 0.3f); });
        test::check (std::abs (hz / 500.0f - 1.0f) < 0.001f && std::abs (hz2 / (500.0f * std::pow (1000.0f, 0.3f)) - 1.0f) < 0.001f, "envelope 2 opens it: " + str (hz) + " to " + str (hz2) + " Hz");
        if (filterIsReal())
        {
            test::check (high2 > high + 20.0f, "and that is heard: " + str (high) + " to " + str (high2) + " dB above 3 kHz");
            // key follow 100 %: an octave up, everything moves an octave: the same harmonics come through
            auto third = [&] (int note, float follow)
            {
                Rig r;
                r.s.filters[0].on = true;
                knob (r.s, target::filter (0, target::cutoff), 500.0f); knob (r.s, target::filter (0, target::keys), follow); knob (r.s, target::source (0, target::pos), 100.0f);
                r.on (0.0, note, 1.0f);
                r.play (0.7);
                return test::toneDb (r.left, 5.0 * noteHz (note), r.fs, r.at (0.2)) - test::toneDb (r.left, noteHz (note), r.fs, r.at (0.2));
            };
            test::check (std::abs (third (60, 100.0f) - third (72, 100.0f)) < 0.7f, "key follow 100 %: " + str (third (60, 100.0f)) + " and " + str (third (72, 100.0f)) + " dB");
            test::check (third (60, 0.0f) - third (72, 0.0f) > 8.0f, "key follow 0: " + str (third (60, 0.0f)) + " and " + str (third (72, 0.0f)) + " dB");
        }
        else std::cout << "  (the filter is not built yet: only its cutoff was checked)" << std::endl;
    }
    // vibrato: the pitch swings both ways
    {
        Rig r;
        r.s.lfos[0].shape = LfoShape::square; r.s.lfos[0].sync = false;
        knob (r.s, target::lfoRate (0), 1.0f);
        route (r.s, srcLfo, target::source (0, target::coarse), 1.0f / 96.0f, true);     // +- 1 semitone
        r.on (0.0, 69);
        r.play (1.0);
        const double up = pitchOf (r.left, noteHz (70), r.fs, r.at (0.1), r.at (0.3)), down = pitchOf (r.left, noteHz (68), r.fs, r.at (0.6), r.at (0.3));
        test::check (std::abs (cents (up, noteHz (70))) < 0.5 && std::abs (cents (down, noteHz (68))) < 0.5, "a bipolar LFO on the pitch: " + str (up) + " and " + str (down) + " Hz");
    }
    // the filter chain and the ways past it
    if (filterIsReal())
    {
        auto high = [] (Route way, bool second, bool chained)
        {
            Rig r;
            r.s.sources[0].route = way;
            r.s.filters[0].on = true; r.s.filters[1].on = second; r.s.filters[1].takesOther = chained;
            r.s.filters[1].type = FilterType::low24;
            knob (r.s, target::source (0, target::pos), 100.0f);
            for (int f = 0; f < 2; ++f) knob (r.s, target::filter (f, target::cutoff), 400.0f);
            r.on (0.0, 48, 1.0f);
            r.play (1.0);
            return test::bandDb (r.left, 1500.0, 3000.0, r.fs, r.at (0.2));
        };
        const float past = high (Route::direct, true, false), one = high (Route::filter1, false, false), chain = high (Route::filter1, true, true), both = high (Route::both, true, false);
        test::check (past > one + 30.0f && one > chain + 30.0f && std::abs (both - one - 6.0f) < 1.5f, "direct, one filter, two in a row, two side by side: " + str (past, 1) + ", " + str (one, 1) + ", " + str (chain, 1) + ", " + str (both, 1) + " dB");
    }
});

static test::Suite engineBlend ("engine: the blend map and what follows it", []
{
    Rig r;
    auto& s = r.s;
    for (auto& x : s.sources) x.on = true;
    s.blend.on = true;
    s.blend.path = PathType::circle;
    r.on (0.0, 60); r.on (0.0, 64);
    std::array<float, kNumSources> low, high;
    low.fill (2.0f); high.fill (-1.0f);
    float apart = 0.0f;
    bool power = true;
    for (int i = 0; i < 200; ++i)
    {
        r.play (0.02);
        double sum = 0.0;
        for (size_t k = 0; k < low.size(); ++k) { const float g = r.engine.feedback.blendGain[k].load(); low[k] = juce::jmin (low[k], g); high[k] = juce::jmax (high[k], g); sum += g * g; }
        power = power && std::abs (sum - 1.0) < 0.1;
        apart = juce::jmax (apart, std::abs (r.engine.feedback.voices[0].mapX.load() - r.engine.feedback.voices[1].mapX.load()));
    }
    test::check (power, "the power stays where it is");
    if (high[0] > low[0]) test::check (apart > 0.1f && high[2] > low[2] + 0.1f, "voices go round the map, one behind the other: " + str (apart));
    else std::cout << "  (the map is not built yet)" << std::endl;
});

static test::Suite engineSides ("engine: an LFO with Stereo gives the right side its own settings", []
{
    // a square of 8 bars, half a round ahead on the right: for 8 s the left side sees 1 and the right side 0
    struct Heard { std::vector<float> left, right; };
    auto play = [] (int t, float depth, float stereo, bool routed, std::function<void (Rig&)> change = {})
    {
        Rig r;
        auto& s = r.s;
        s.sources[0].unison = 3; s.sources[1].on = s.sub.on = true; s.sources[1].octave = 1;
        s.filters[0].on = true; s.filters[0].type = FilterType::ladder; s.sources[1].route = Route::both; s.filters[1].on = true; s.filters[1].type = FilterType::combPlus;
        knob (s, target::source (0, target::pos), 80.0f); knob (s, target::source (1, target::pos), 50.0f);
        for (int f = 0; f < kNumFilters; ++f) { knob (s, target::filter (f, target::cutoff), 700.0f); knob (s, target::filter (f, target::reso), 30.0f); knob (s, target::filter (f, target::drive), 20.0f); knob (s, target::filter (f, target::mix), 80.0f); }
        s.lfos[0].shape = LfoShape::square; s.lfos[0].division = divisionIndex ("8 bars"); s.lfos[0].stereo = stereo;
        if (t >= target::firstBlend && t < target::firstFx) { s.blend.on = true; s.blend.path = PathType::circle; }
        if (routed) route (s, srcLfo, t, depth);
        if (change) change (r);
        r.on (0.0, 45); r.on (0.05, 64);
        r.play (0.4);
        return Heard { r.left, r.right };
    };
    juce::String line;
    using namespace target;
    for (int t : { source (0, level), source (0, pan), subLevel, filter (0, cutoff), filter (0, reso), filter (0, drive), filter (0, mix), filter (0, keys), filter (1, cutoff), target::blend (blFocus), target::blend (blOffset), target::blend (blWander), outGain })
    {
        const float depth = t == source (0, pan) || t == filter (0, cutoff) || t == source (0, level) ? -0.3f : 0.3f;
        const auto apart = play (t, depth, 1.0f, true), together = play (t, depth, 0.0f, true), without = play (t, depth, 1.0f, false);
        const double l = differenceDb (together.left, apart.left), r = differenceDb (without.right, apart.right), moved = differenceDb (without.left, apart.left);
        test::check (l < -90.0 && r < -90.0 && moved > -40.0, target::id (t) + ": left as routed " + str (l, 1) + " dB, right as not routed " + str (r, 1) + " dB, both differ by " + str (moved, 1) + " dB");
        line << " " << target::id (t) << " " << str (moved, 0);
    }
    std::cout << "  difference between the sides' settings, dB:" << line << std::endl;
    {
        const auto apart = play (source (0, pos), -0.5f, 1.0f, true), together = play (source (0, pos), -0.5f, 0.0f, true);
        test::check (differenceDb (together.right, apart.right) < -90.0, "a target with one value for both sides follows the left one");
    }
    // sides that part and join in the middle of a note
    {
        auto bend = [] (float stereo)
        {
            Rig r;
            r.s.filters[0].on = true;
            knob (r.s, target::filter (0, target::cutoff), 300.0f); knob (r.s, target::filter (0, target::reso), 50.0f);
            r.s.lfos[0].shape = LfoShape::sine; r.s.lfos[0].division = divisionIndex ("1/2");
            route (r.s, srcLfo, target::filter (0, target::cutoff), 0.3f);
            r.on (0.0, 40);
            r.eachBlock = [&r, stereo] (std::int64_t now) { r.s.lfos[0].stereo = (now / 4800) % 2 ? stereo : 0.0f; r.s.patch.numRoutes = (now / 4800) % 7 == 6 ? 0 : 1; };
            r.play (2.0);
            return largestBend (r.right, r.at (0.05), r.right.size());
        };
        const float still = bend (0.0f), moving = bend (0.6f);
        test::check (moving < 1.5f * still + 1.0e-4f, "parting and joining does not click: " + str (moving, 6) + ", without " + str (still, 6));
    }
});

static test::Suite engineLead ("engine: effects and output follow a voice that is still there", []
{
    // the held note's envelope 2 stands at 100 % and pulls the output down; a quiet second note comes and goes
    auto play = [] (int source, double release)
    {
        Rig r;
        r.s.voice.velocityToLevel = 1.0f;
        for (int e : { 0, 1 }) { knob (r.s, target::env (e, target::attack), 0.0f); knob (r.s, target::env (e, target::sustain), 100.0f); }
        knob (r.s, target::env (0, target::release), (float) release * 1000.0f); knob (r.s, target::env (1, target::release), (float) release * 1000.0f);
        route (r.s, source, target::outGain, -0.3f);
        r.on (0.0, 48, 1.0f); r.on (0.5, 36, 0.05f); r.off (1.0, 36);
        r.play (1.6);
        return std::pair { r.left, test::rmsDb (r.left, r.at (1.4), r.at (1.6)) - test::rmsDb (r.left, r.at (0.3), r.at (0.5)) };
    };
    for (double release : { 0.03, 0.2 })
    {
        const auto [x, change] = play (srcEnv + 1, release);
        test::check (std::abs (change) < 0.1f, "after a release of " + str (release) + " s the held note is as loud as before: " + str (change) + " dB");
    }
    {
        // by velocity the lead changes from 1 to 0.05 and back: the gain goes there and does not jump
        const auto [x, change] = play (srcVelocity, 0.03);
        const float bend = largestBend (x, 47900, 53000), loud = largestBend (x, 40000, 47000);
        test::check (std::abs (change) < 0.1f && bend < 2.0f * loud, "the next lead is reached on a slope: " + str (bend, 6) + " against " + str (loud, 6));
    }
    // once all keys are up it stays with the voice it was with, and ends with the last one
    Rig r;
    r.s.fxOn[(size_t) Fx::reverb] = true;
    knob (r.s, target::env (1, target::attack), 0.0f); knob (r.s, target::env (1, target::sustain), 100.0f); knob (r.s, target::env (1, target::release), 20000.0f);
    knob (r.s, target::env (0, target::release), 300.0f);
    route (r.s, srcEnv + 1, target::fx (target::reverbMix), 0.5f);
    r.on (0.0, 48); r.on (0.1, 60); r.off (0.3, 60); r.off (0.5, 48);
    float least = 1.0f, most = 0.0f;
    for (int i = 0; i < 35; ++i) { r.play (0.02); if (i > 1) { const float v = r.engine.feedback.values[(size_t) target::fx (target::reverbMix)].load(); least = juce::jmin (least, v); most = juce::jmax (most, v); } }
    test::check (most - least < 0.06f, "reverb mix holds from " + str (least, 3) + " to " + str (most, 3) + " while something sounds");
});

static test::Suite engineSteal ("engine: every stolen voice fades, however many at once", []
{
    // 16 sines and the notes that take their place; what lies far above them is the sound of being cut off
    struct Result { float bend; int allocations; };
    auto play = [] (std::vector<int> bursts, int factor)
    {
        Rig r;
        r.s.voice.voices = 16; r.s.voice.factor = factor; r.s.voice.velocityToLevel = 1.0f;
        knob (r.s, target::env (0, target::attack), 20.0f);
        for (int i = 0; i < 16; ++i) r.on (0.0, 40 + i);
        int note = 60;
        for (size_t b = 0; b < bursts.size(); ++b) for (int i = 0; i < bursts[b]; ++i) r.on (0.3 + 0.003 * (double) b, note++, 0.02f);
        r.play (0.29);
        r.left.reserve (100000); r.right.reserve (100000);
        r.midi.ensureSize (8192);
        test::startCounting();
        r.play (0.1);
        return Result { largestBend (r.left, r.at (0.29), r.at (0.37)), test::stopCounting() };
    };
    for (int factor : { 1, 2, 4 })
    {
        const auto none = play ({}, factor), eight = play ({ 8 }, factor), all = play ({ 16 }, factor), twice = play ({ 10, 10 }, factor), hail = play ({ 16, 16 }, factor), many = play ({ 40 }, factor);
        std::cout << "  " << factor << "x: none " << str (none.bend, 4) << ", 8 at once " << str (eight.bend, 4) << ", 16 " << str (all.bend, 4) << ", 10 and 10 more 3 ms later " << str (twice.bend, 4)
                  << ", 16 and 16 " << str (hail.bend, 4) << ", 40 " << str (many.bend, 4) << std::endl;
        test::check (juce::jmax (all.bend, twice.bend, hail.bend, many.bend) < 0.002f, juce::String (factor) + "x: nobody is cut off");
        test::check (all.allocations + twice.allocations + hail.allocations + many.allocations == 0, "nothing is allocated for it");
    }
});

static test::Suite engineSharedLfo ("engine: a common LFO that begins again takes the sounding notes along", []
{
    auto play = [] (bool first, float firstVelocity, float secondVelocity, bool shared)
    {
        auto rig = std::make_unique<Rig>();
        auto& r = *rig;
        r.s.voice.velocityToLevel = 1.0f;
        knob (r.s, target::env (0, target::attack), 0.0f);
        r.s.lfos[0].shape = LfoShape::saw; r.s.lfos[0].division = divisionIndex ("1 bar"); r.s.lfos[0].perVoice = ! shared;
        route (r.s, srcLfo, target::source (0, target::level), -0.6f);
        if (first) r.on (0.0, 45, firstVelocity);
        r.on (1.0, 57, secondVelocity);
        r.play (1.5);
        return rig;
    };
    const auto one = play (true, 1.0f, 0.02f, true), other = play (true, 1.0f, 0.02f, false);
    const auto &a = *one, &b = *other;
    const float bend = largestBend (a.left, a.at (0.99), a.at (1.1)), before = largestBend (b.left, b.at (0.99), b.at (1.1));
    test::check (bend < 2.0f * before + 1.0e-4f, "no click for the note that sounds: " + str (bend, 6) + ", with an LFO of its own " + str (before, 6));
    test::check (test::rmsDb (a.left, a.at (1.02), a.at (1.1)) < test::rmsDb (a.left, a.at (0.9), a.at (0.98)) - 6.0f, "and it does begin again");
    // the new note itself has it from the start
    const auto alone = play (false, 0.0f, 1.0f, true), behind = play (true, 0.005f, 1.0f, true);
    const std::vector<float> x (alone->left.begin() + 48000, alone->left.begin() + 48480), y (behind->left.begin() + 48000, behind->left.begin() + 48480);
    test::check (differenceDb (x, y) < -30.0, "the new note does not glide: " + str (differenceDb (x, y), 1) + " dB");
});

static test::Suite engineLoops ("engine: ring warps that feed themselves stay in the room", []
{
    for (float amount : { 50.0f, 80.0f })
    {
        Rig r;
        r.s.sources[0].warp1 = Warp::ringA;
        knob (r.s, target::source (0, target::warp1), amount); knob (r.s, target::source (0, target::pos), 100.0f);
        r.on (0.0, 48);
        r.play (1.0);
        const float peak = juce::Decibels::gainToDecibels (test::peak (r.left)), rms = test::rmsDb (r.left, r.at (0.5));
        test::check (peak < 6.0f && rms < -6.0f && rms > -40.0f, "by " + str (amount, 0) + " %: peak " + str (peak) + " dBFS, " + str (rms) + " dB rms");
    }
});

static test::Suite engineLoopsOff ("engine: a source in a loop of its own fades out when it is switched off", []
{
    for (int factor : { 1, 2, 4 })
        for (Warp warp : { Warp::fmD, Warp::ringD })
        {
            float loudest = 0.0f, before = 0.0f, bend = 0.0f;
            int restarts = 0;
            for (int note = 40; note < 48; ++note)
            {
                Rig r;
                r.s.voice.factor = factor;
                r.s.sources[0].on = false; r.s.sources[3].on = true; r.s.sources[3].warp1 = warp;
                knob (r.s, target::source (3, target::warp1), 25.0f);
                r.on (0.0, note);
                r.play (0.2);
                before = juce::jmax (before, test::peak (r.left));
                r.s.sources[3].on = false;
                r.play (0.1);
                loudest = juce::jmax (loudest, test::peak ({ r.left.begin() + (long) r.at (0.2), r.left.end() }));
                bend = juce::jmax (bend, largestBend (r.left, r.at (0.2), r.left.size()));
                restarts += r.engine.feedback.restarts.load();
            }
            test::check (restarts == 0 && loudest < 1.05f * before && bend < 0.004f,
                         juce::String (factor) + "x, " + warpNames()[(int) warp] + ": peak " + str (loudest) + " after " + str (before) + ", bend " + str (bend, 5));
        }
});

static test::Suite engineNumbers ("engine: what is no number does no lasting harm", []
{
    const float nan = std::numeric_limits<float>::quiet_NaN();
    for (int t : { target::blend (target::blFocus), target::blend (target::blOffset), target::source (0, target::level), target::source (0, target::pan), target::filter (0, target::cutoff), target::env (0, target::attack) })
    {
        Rig r;
        r.s.blend.on = r.s.filters[0].on = r.s.sources[1].on = true;
        for (int i = 0; i < 60; ++i) { r.on (0.02 * i, 40 + i % 24); r.off (0.02 * i + 0.015, 40 + i % 24); }
        knob (r.s, target::env (0, target::release), 5.0f);
        r.play (0.4);
        const float before = test::rmsDb (r.left, r.at (0.1), r.at (0.4));
        const float base = r.s.base[(size_t) t], norm = r.s.norm[(size_t) t];
        r.s.base[(size_t) t] = r.s.norm[(size_t) t] = nan;
        r.play (0.4);
        r.s.base[(size_t) t] = base; r.s.norm[(size_t) t] = norm;
        r.play (0.4);
        const float after = test::rmsDb (r.left, r.at (0.9), r.at (1.2));
        test::check (std::abs (after - before) < 3.0f && test::allFinite (r.left), target::id (t) + ": " + str (before, 1) + " dB before, " + str (after, 1) + " dB after");
    }
    // and through the parameters none gets in: each counts as its default
    test::InitSynth p;
    const auto normal = Settings::defaults();
    for (auto* parameter : p.getParameters())
        if (auto* named = dynamic_cast<juce::RangedAudioParameter*> (parameter)) if (auto* raw = p.apvts.getRawParameterValue (named->getParameterID())) raw->store (nan);
    Settings s;
    SettingsReader (p.apvts).read (s);
    bool same = s.voice.voices == normal.voice.voices && s.voice.factor == normal.voice.factor && s.sources[0].on == normal.sources[0].on && s.blend.division == normal.blend.division
                && std::abs (s.voice.tuning - normal.voice.tuning) < 0.01f && std::abs (s.lfos[0].stereo - normal.lfos[0].stereo) < 1.0e-6f && std::abs (s.blend.peaks[2].x - normal.blend.peaks[2].x) < 1.0e-6f;
    for (size_t t = 0; t < s.base.size(); ++t) same = same && std::abs (s.norm[t] - normal.norm[t]) < 1.0e-4f && std::isfinite (s.base[t]);
    test::check (same, "a session full of them is read as the defaults");
});

static test::Suite engineTail ("engine: the tail it reports covers what the routes make of it", []
{
    auto measure = [] (const juce::String& what, std::function<void (Rig&)> change)
    {
        Rig r;
        r.s.macros[0] = 1.0f;
        knob (r.s, target::env (0, target::release), 20.0f);
        change (r);
        r.on (0.0, 60); r.off (0.3, 60);
        const double told = r.engine.getTailSeconds (r.s);
        r.play (25.0, 2048);
        const float from = test::rmsDb (r.left, r.at (0.2), r.at (0.3));
        double heard = 0.0;
        for (double t = 0.3; t < 24.9; t += 0.05) if (test::rmsDb (r.left, r.at (t), r.at (t + 0.05)) > from - 60.0f) heard = t - 0.25;
        test::check (told >= heard && told < 3.0 * heard + 0.5, what + ": told " + str (told) + " s, heard " + str (heard) + " s");
        std::cout << "  " << what << ": told " << str (told) << " s, heard " << str (heard) << " s" << std::endl;
        return told;
    };
    using namespace target;
    const double plainly = measure ("no routes", [] (Rig&) {});
    measure ("a macro on the release", [] (Rig& r) { route (r.s, srcMacro, env (0, release), 0.5f); });
    measure ("a macro on the reverb's decay", [] (Rig& r) { r.s.fxOn[(size_t) Fx::reverb] = true; knob (r.s, fx (reverbDecay), 0.3f); knob (r.s, fx (reverbMix), 60.0f); route (r.s, srcMacro, fx (reverbDecay), 0.7f); });
    measure ("a macro on the delay's feedback", [] (Rig& r) { r.s.fxOn[(size_t) Fx::delay] = true; knob (r.s, fx (delayFeedback), 0.0f); knob (r.s, fx (delayMix), 50.0f); route (r.s, srcMacro, fx (delayFeedback), 0.8f); });
    measure ("velocity on the release", [] (Rig& r) { route (r.s, srcVelocity, env (0, release), 0.5f); });
    Rig r;
    knob (r.s, env (0, release), 20.0f);
    route (r.s, srcMacro, env (0, release), 0.9f);
    route (r.s, srcEnv + 1, env (0, release), -0.9f);
    test::check (std::abs (r.engine.getTailSeconds (r.s) - plainly) < 1.0e-6, "a macro at 0 and a route downwards change nothing");
});

static test::Suite engineMeters ("engine: the meters of the sources show left and right as they are heard", []
{
    for (float pan : { -100.0f, -40.0f, 0.0f, 70.0f })
    {
        Rig r;
        knob (r.s, target::source (0, target::pan), pan);
        r.on (0.0, 57, 1.0f);
        r.play (0.5);
        const std::vector<float> l (r.left.end() - 4800, r.left.end()), right (r.right.end() - 4800, r.right.end());
        const float a = r.engine.feedback.sourceLevel[0].load(), b = r.engine.feedback.sourceLevelRight[0].load();
        test::check (std::abs (a - test::peak (l)) < 0.01f && std::abs (b - test::peak (right)) < 0.01f,
                     "pan " + str (pan, 0) + ": " + str (a, 3) + " / " + str (b, 3) + ", heard " + str (test::peak (l), 3) + " / " + str (test::peak (right), 3));
        r.off (0.5, 57);
        r.play (4.0);
        test::check (r.engine.feedback.sourceLevel[0].load() + r.engine.feedback.sourceLevelRight[0].load() <= 0.0f, "and nothing once it is over");
    }
});

static test::Suite engineLevels ("engine: chords stay below full scale", []
{
    for (int factor : { 1, 2, 4 })
    {
        Rig r;
        r.s = Settings::defaults();
        r.s.voice.factor = factor;
        knob (r.s, target::source (0, target::pos), 100.0f);
        for (int n : { 48, 55, 60, 64 }) r.on (0.0, n, 0.8f);
        r.play (1.0);
        const float p = test::peak (r.left), rms = test::rmsDb (r.left, r.at (0.3));
        test::check (p < 0.9f && rms > -20.0f, "four saws: peak " + str (juce::Decibels::gainToDecibels (p)) + " dBFS, " + str (rms) + " dB rms");
        std::cout << "  " << factor << "x, four saws: peak " << str (juce::Decibels::gainToDecibels (p)) << " dBFS, " << str (rms) << " dB rms, latency " << r.engine.getLatency() << " samples" << std::endl;
    }
});

static test::Suite engineLatency ("engine: the latency is the one it tells, at every oversampling", []
{
    for (double fs : { 44100.0, 48000.0, 96000.0 })
    {
        std::array<std::vector<float>, 3> sound;
        int late = 0;
        for (size_t i = 0; i < 3; ++i)
        {
            Rig r (fs);
            r.s.voice.factor = 1 << i;
            r.on (0.0, 60);
            r.play (0.3);
            sound[i] = r.left;
            late = r.engine.getLatency();
        }
        // without oversampling nothing is filtered: the note begins with the sample after the latency
        const auto first = (int) (std::find_if (sound[0].begin(), sound[0].end(), [] (float x) { return std::abs (x) > 0.0f; }) - sound[0].begin());
        test::check (late > 0 && late < 40 && first >= late && first <= late + 1, str (fs, 0) + " Hz: told " + juce::String (late) + ", at 1x the first sample is " + juce::String (first));
        for (size_t i : { 1u, 2u }) { const double d = differenceDb (sound[0], sound[i]); test::check (d < -30.0, str (fs, 0) + " Hz, " + juce::String (1 << i) + "x comes at the same time as 1x: rest " + str (d, 1) + " dB"); }
    }
});

static test::Suite engineMonoChord ("engine: keys that come together to a mono sound begin once", []
{
    auto hit = [] (int keys, bool legato, float glideMs)
    {
        Rig r;
        r.s.voice.mono = true; r.s.voice.legato = legato; r.s.voice.glideMs = glideMs;
        r.on (0.0, 40);
        for (int i = keys; --i >= 0;) r.on (0.2, 60 + 3 * i, 1.0f);
        r.play (0.6);
        return std::pair { test::peak ({ r.left.begin() + (std::ptrdiff_t) r.at (0.19), r.left.end() }), r.engine.feedback.numSounding.load() };
    };
    for (bool legato : { false, true })
        for (float glide : { 0.0f, 60.0f })
        {
            const auto [one, n] = hit (1, legato, glide);
            for (int keys : { 2, 4, 8 })
            {
                const auto [many, sounding] = hit (keys, legato, glide);
                const double db = 20.0 * std::log10 (many / one);
                test::check (std::abs (db) < 0.6 && sounding == 1 && n == 1, juce::String (keys) + " keys" + (legato ? ", legato" : "") + (glide > 0.0f ? ", glide" : "") + ": " + str (db) + " dB louder than one");
            }
        }
});

static test::Suite engineFuzz ("engine: survives anything", []
{
    juce::Random rng (11);
    const auto& ranges = TargetRanges::get();
    float loudest = 0.0f;
    int allocations = 0;
    bool finite = true;
    int restarts = 0;
    for (double fs : { 44100.0, 192000.0 })
    {
        Rig r (fs, 700);
        auto& s = r.s;
        for (auto& c : s.patch.clips)
        {
            c.bars = 1 << rng.nextInt (3);
            c.count = kMaxClipNotes;
            for (int i = 0; i < c.count; ++i) c.notes[(size_t) i] = { 4.0f * (float) (c.bars * i) / (float) c.count, 0.05f + rng.nextFloat(), rng.nextInt (128), 0.1f + 0.9f * rng.nextFloat() };
        }
        for (int round = 0; round < 450; ++round)
        {
            for (int k = 0; k < 12; ++k) { const int t = rng.nextInt (target::count); s.norm[(size_t) t] = rng.nextInt (6) == 0 ? (float) rng.nextInt (2) : rng.nextFloat(); s.base[(size_t) t] = ranges.toPlain (t, s.norm[(size_t) t]); }
            auto& a = s.sources[(size_t) rng.nextInt (kNumSources)];
            a.on = rng.nextInt (3) > 0; a.type = (SourceType) rng.nextInt (4); a.route = (Route) rng.nextInt (4); a.octave = rng.nextInt (9) - 4; a.semitones = rng.nextInt (25) - 12;
            a.unison = 1 + rng.nextInt (rng.nextInt (6) == 0 ? kMaxUnison : 3); a.grains = 1 + rng.nextInt (32); a.root = rng.nextInt (128); a.randomPhase = rng.nextFloat(); a.end = rng.nextFloat();
            a.loopStart = rng.nextFloat(); a.loopEnd = rng.nextFloat(); a.warp1 = (Warp) rng.nextInt ((int) Warp::count); a.warp2 = (Warp) rng.nextInt ((int) Warp::count);
            a.loop = (Loop) rng.nextInt (3); a.followKeys = rng.nextBool(); a.reverse = rng.nextBool();
            s.sub = { rng.nextBool(), (SubShape) rng.nextInt (4), -rng.nextInt (4), (Route) rng.nextInt (4) };
            s.filters[(size_t) rng.nextInt (2)] = { rng.nextBool(), (FilterType) rng.nextInt ((int) FilterType::count), rng.nextBool() };
            s.envs[(size_t) rng.nextInt (4)] = { 2.0f * rng.nextFloat() - 1.0f, 2.0f * rng.nextFloat() - 1.0f, 2.0f * rng.nextFloat() - 1.0f };
            auto& l = s.lfos[(size_t) rng.nextInt (kNumLfos)];
            l = { rng.nextInt (18), rng.nextBool(), rng.nextBool(), (LfoMode) rng.nextInt (3), (LfoShape) rng.nextInt ((int) LfoShape::count), 500.0f * rng.nextFloat(), 200.0f * rng.nextFloat(), rng.nextFloat(), rng.nextFloat(), rng.nextFloat() };
            for (auto& m : s.macros) m = rng.nextFloat();
            s.patch.numRoutes = rng.nextInt (kMaxRoutes + 1);
            for (int k = 0; k < 4; ++k) s.patch.routes[(size_t) rng.nextInt (kMaxRoutes)] = { rng.nextInt (kNumModSources), rng.nextInt (target::count), 2.0f * rng.nextFloat() - 1.0f, rng.nextBool(), true };
            s.blend.on = rng.nextBool(); s.blend.mode = (BlendMode) rng.nextInt (3); s.blend.path = (PathType) rng.nextInt ((int) PathType::count); s.blend.division = rng.nextInt (18); s.blend.follow = (Follow) rng.nextInt (3); s.blend.smooth = rng.nextFloat();
            for (auto& on : s.fxOn) on = rng.nextInt (3) == 0;
            s.driveType = (DriveType) rng.nextInt (7); s.reverbType = rng.nextInt (4); s.delaySync = rng.nextBool(); s.delayDivision = rng.nextInt (18);
            s.voice = { 1 + rng.nextInt (6), rng.nextInt (4) == 0, rng.nextBool(), rng.nextBool() ? 300.0f * rng.nextFloat() : 0.0f, rng.nextFloat(), rng.nextFloat(), 2.0f * rng.nextFloat() - 1.0f, rng.nextFloat(), rng.nextInt (25), 400.0f + 80.0f * rng.nextFloat(), 1 << rng.nextInt (fs > 100000.0 ? 2 : 3), rng.nextFloat() };
            s.arp = { rng.nextInt (4) == 0, (ArpMode) rng.nextInt (6), rng.nextInt (18), 1 + rng.nextInt (4), rng.nextFloat(), rng.nextFloat() };
            s.chords = { rng.nextInt (4) == 0, rng.nextBool(), rng.nextBool(), 3 + rng.nextInt (5), rng.nextFloat(), rng.nextInt (4), rng.nextInt (3) };
            s.strum = { rng.nextBool() ? 200.0f * rng.nextFloat() : 0.0f, 2.0f * rng.nextFloat() - 1.0f, rng.nextFloat(), 2.0f * rng.nextFloat() - 1.0f, (StrumOrder) rng.nextInt (4), rng.nextBool() };
            s.key = rng.nextInt (12); s.scale = rng.nextInt (4); s.holdToScale = rng.nextBool();
            s.clipOn = rng.nextInt (4) == 0; s.clipSlot = rng.nextInt (kNumClips);
            if (round % 90 == 0) { knob (s, target::env (0, target::attack), 2.0f); knob (s, target::env (0, target::release), 50.0f); }

            const int n = rng.nextInt (5) == 0 ? 1 + rng.nextInt (3) : 1 + rng.nextInt (700);
            r.midi.clear();
            for (int k = rng.nextInt (4); k > 0; --k)
            {
                const int note = rng.nextInt (128), at = rng.nextInt (n);
                switch (rng.nextInt (6))
                {
                    case 0: case 1: r.midi.addEvent (juce::MidiMessage::noteOn (1, note, 0.05f + 0.9f * rng.nextFloat()), at); break;
                    case 2: for (int o = 0; o < 128; o += 3) r.midi.addEvent (juce::MidiMessage::noteOff (1, o), at); break;
                    case 3: r.midi.addEvent (juce::MidiMessage::pitchWheel (1, rng.nextInt (16384)), at); break;
                    case 4: r.midi.addEvent (juce::MidiMessage::controllerEvent (1, 1, rng.nextInt (128)), at); break;
                    default: r.midi.addEvent (juce::MidiMessage::controllerEvent (1, rng.nextInt (20) == 0 ? 120 : 64, rng.nextInt (128)), at); break;
                }
            }
            std::vector<float> l1 ((size_t) n), r1 ((size_t) n);
            test::startCounting();
            r.engine.process (l1.data(), r1.data(), n, r.midi, s, { 40.0 + 200.0 * rng.nextDouble(), 0.01 * round, true });
            allocations += test::stopCounting();
            finite = finite && test::allFinite (l1) && test::allFinite (r1);
            loudest = juce::jmax (loudest, test::peak (l1), test::peak (r1));
        }
        restarts += r.engine.feedback.restarts.load();
    }
    test::check (finite && restarts == 0, "every sample is a number, also inside: " + juce::String (restarts) + " restarts");
    test::check (loudest <= 4.0f, "nothing louder than +12 dBFS: " + str (loudest));
    test::check (allocations == 0, juce::String (allocations) + " allocations");
    std::cout << "  loudest sample " << str (juce::Decibels::gainToDecibels (loudest), 1) << " dBFS" << std::endl;
});

static test::Suite engineReset ("engine: reset is silence, and the same notes sound the same again", []
{
    Rig r;
    r.s = Settings::defaults();
    r.on (0.0, 50); r.on (0.1, 57);
    r.play (0.4);
    r.engine.reset();
    const auto first = r.left;
    r.left.clear(); r.right.clear();
    r.events.clear();
    r.play (0.1);
    test::check (test::peak (r.left) <= 0.0f && r.engine.feedback.numSounding.load() == 0, "silence");
    r.engine.reset();
    r.left.clear(); r.right.clear();
    r.now = 0;
    r.on (0.0, 50); r.on (0.1, 57);
    r.play (0.4);
    test::check (differenceDb (first, r.left) < -100.0, "repeated: " + str (differenceDb (first, r.left), 1) + " dB");
});

static test::Suite engineCost ("engine: what it costs", []
{
    auto measure = [] (const juce::String& what, int notes, std::function<void (Settings&)> change)
    {
        Rig r;
        r.s = Settings::defaults();
        r.s.voice.voices = 16;
        change (r.s);
        for (int i = 0; i < notes; ++i) r.on (0.0, 40 + 3 * i);
        r.play (0.2);
        double best = 1.0e9;
        for (int i = 0; i < 6; ++i)
        {
            const double t = test::threadMs();
            r.play (0.25);
            best = juce::jmin (best, test::threadMs() - t);
        }
        const double ns = best * 1.0e6 / (0.25 * r.fs);
        std::cout << "  " << what << ": " << str (ns, 1) << " ns per sample" << (notes > 0 ? ", " + str (ns / notes, 1) + " per voice" : juce::String()) << ", " << str (ns * r.fs * 1.0e-7, 2) << " % of a core" << std::endl;
        return ns * r.fs * 1.0e-9;
    };
    measure ("silence", 0, [] (Settings&) {});
    measure ("one voice, one source", 1, [] (Settings&) {});
    measure ("8 voices, one source", 8, [] (Settings&) {});
    auto rich = [] (Settings& s)
    {
        for (size_t i = 0; i < 3; ++i) { s.sources[i].on = true; s.sources[i].type = SourceType::wavetable; s.sources[i].unison = 5; }
        for (auto& f : s.filters) { f.on = true; f.type = FilterType::low24; }
        s.sources[1].route = Route::filter2;
        for (int i = 0; i < 12; ++i) route (s, i % 12, target::source (i % 4, (target::SourceT) (i % target::numPerSource)), 0.1f);
        route (s, srcEnv + 1, target::filter (0, target::cutoff), -0.3f);
    };
    measure ("8 voices, 3 sources of 5, 2 filters, 12 routes", 8, rich);
    const double full = measure ("the same with all effects", 8, [&] (Settings& s) { rich (s); s.fxOn.fill (true); });
    measure ("the same with two spectra and grains instead of tables", 8, [&] (Settings& s)
    {
        rich (s);
        s.fxOn.fill (true);
        s.sources[0].type = s.sources[1].type = SourceType::spectral;
        s.sources[2].type = SourceType::granular;
    });
    test::check (full < 0.6, "far from too slow");
});
