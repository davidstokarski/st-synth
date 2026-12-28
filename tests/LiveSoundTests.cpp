#include "Harness.h"
#include "ui/LiveSound.h"
#include "dsp/Voice.h"
#include "dsp/Modulators.h"
#include "dsp/SourceParts.h"
#include <map>
#include <thread>
#if JUCE_MAC
 #include <libproc.h>
 #include <unistd.h>
#endif

/*  What the pictures of the sources are told about the sound: that it is true. */

using namespace stsynth;
using test::check;

namespace
{
    constexpr double kTwoPi = juce::MathConstants<double>::twoPi;
    juce::String str (double v, int decimals = 2) { return juce::String (v, decimals); }
    double hertz (double note) { return 440.0 * std::pow (2.0, (note - 69.0) / 12.0); }

    /** Frame 0 of the table: harmonics with these levels, no DC; frame 1: a sine. */
    float harmonic (int h) { return h == 1 ? 1.0f : h == 2 ? 0.5f : h == 3 ? 0.7f : h == 7 ? 0.25f : h == 20 ? 0.1f : 0.0f; }
    const ContentSet& content()
    {
        static const ContentSet set = []
        {
            std::vector<std::vector<float>> cycles (2, std::vector<float> (2048));
            for (size_t i = 0; i < 2048; ++i)
            {
                const double p = kTwoPi * (double) i / 2048.0;
                for (int h = 1; h <= 20; ++h) cycles[0][i] += 0.4f * harmonic (h) * (float) std::sin (p * h + 0.3 * h * h);
                cycles[1][i] = (float) std::sin (p);
            }
            auto spectrum = std::make_shared<Spectrum>();
            spectrum->numFrames = 1;
            spectrum->magnitude.assign (Spectrum::kPartials, 0.0f);
            spectrum->noise.assign (Spectrum::kPartials, 0.0f);
            float power = 0.0f;
            for (int k = 0; k < 40; ++k) { const float m = 1.0f / (float) (k + 1) * (k % 3 == 1 ? 0.3f : 1.0f); spectrum->magnitude[(size_t) k] = m; power += m * m; }
            for (auto& m : spectrum->magnitude) m /= std::sqrt (power);
            auto tone = std::make_shared<SampleData>();
            tone->audio.setSize (1, 96000);
            for (int i = 0; i < 96000; ++i) tone->audio.setSample (0, i, 0.5f * (float) std::sin (kTwoPi * 261.6256 * i / 48000.0));
            tone->measure();
            auto noise = std::make_shared<SampleData>();
            juce::Random rng (3);
            noise->audio.setSize (1, 96000);
            for (int i = 0; i < 96000; ++i) noise->audio.setSample (0, i, rng.nextFloat() - 0.5f);
            noise->measure();
            ContentSet c;
            const auto table = Wavetable::build ("test", cycles);
            for (auto& s : c.sources) { s.table = table; s.spectrum = spectrum; s.sample = tone; }
            c.sources[3].sample = noise;
            return c;
        }();
        return set;
    }
    Settings plain()
    {
        auto s = Settings::defaults();
        for (auto& source : s.sources) { source.type = SourceType::wavetable; source.randomPhase = 0.0f; source.warp1 = source.warp2 = Warp::off; }
        s.voice.drift = s.voice.warmth = 0.0f;                          // (the finish would colour what is compared)
        s.filters[0].on = s.filters[1].on = s.sub.on = false;
        s.patch.numRoutes = 0;
        return s;
    }
    void knob (Settings& s, int t, float value) { s.base[(size_t) t] = value; s.norm[(size_t) t] = TargetRanges::get().toNorm (t, value); }
    void route (Settings& s, int source, int t, float depth, bool bipolar = false) { s.patch.routes[(size_t) s.patch.numRoutes++] = { source, t, depth, bipolar, true }; }

    struct Rig
    {
        explicit Rig (double rate = 48000.0, bool looks = true) : fs (rate)
        {
            engine.prepare (rate, 4096);
            engine.setContent (&content());
            midi.ensureSize (4096);
            if (looks) watch = std::make_unique<SourceTap::Watch> (tap());
        }
        SourceTap& tap() { return engine.feedback.tap; }
        Engine engine;
        std::unique_ptr<SourceTap::Watch> watch;
        double fs;
        Settings s = plain();
        std::vector<float> left, right;
        std::int64_t now = 0;
        juce::MidiBuffer midi;
        std::vector<std::pair<std::int64_t, juce::MidiMessage>> events;
        std::uint64_t heard = 0;                                    // cells
        std::vector<SourceTap::Cell> cells;                         // of source `kept`, all of them
        int kept = 0;

        void on (int note, float velocity = 1.0f, double later = 0.0) { events.push_back ({ now + (std::int64_t) (later * fs), juce::MidiMessage::noteOn (1, note, velocity) }); }
        void off (int note, double later = 0.0) { events.push_back ({ now + (std::int64_t) (later * fs), juce::MidiMessage::noteOff (1, note) }); }
        void block (int n)
        {
            left.assign ((size_t) n, 0.0f);
            right = left;
            midi.clear();
            for (auto& e : events) if (e.first >= now && e.first < now + n) midi.addEvent (e.second, (int) (e.first - now));
            engine.process (left.data(), right.data(), n, midi, s, { 120.0, (double) now * 2.0 / fs, true });
            now += n;
            const auto written = tap().getWritten();
            if (const auto count = written - heard; count > 0)
            {
                cells.resize (cells.size() + (size_t) count);
                check (tap().read (kept, heard, (int) count, cells.data() + cells.size() - count), "the cells can be read");
            }
            heard = written;
        }
        void play (double seconds, int size = 480) { for (const auto end = now + (std::int64_t) (seconds * fs); now < end;) block ((int) juce::jmin ((std::int64_t) size, end - now)); }
        std::vector<float> sound() const { std::vector<float> x; for (auto& c : cells) x.insert (x.end(), c.sound.begin(), c.sound.end()); return x; }
    };
    /** Sound and picture in step: `each` after every frame of 1 / fps. */
    void run (Rig& r, std::initializer_list<LiveSound*> pictures, double seconds, const std::function<void()>& each = {}, double fps = 30.0)
    {
        const int size = (int) (r.fs / fps);
        for (double at = 0.0; at < seconds; at += 1.0 / fps)
        {
            r.play ((double) size / r.fs, 256);
            for (auto* p : pictures) p->update ((double) size / r.fs);
            if (each) each();
        }
    }
    /** Cycles and instructions of this process; 0 where the system does not tell. */
    std::pair<double, double> used()
    {
       #if JUCE_MAC
        rusage_info_v4 info {};
        if (proc_pid_rusage (getpid(), RUSAGE_INFO_V4, reinterpret_cast<rusage_info_t*> (&info)) == 0) return { (double) info.ri_cycles, (double) info.ri_instructions };
       #endif
        return { 0.0, 0.0 };
    }
    double correlation (const float* a, const float* b, size_t n)
    {
        double ab = 0.0, aa = 0.0, bb = 0.0;
        for (size_t i = 0; i < n; ++i) { ab += (double) a[i] * b[i]; aa += (double) a[i] * a[i]; bb += (double) b[i] * b[i]; }
        return ab / std::sqrt (aa * bb + 1.0e-30);
    }
    /** Highest correlation when b may lie anywhere within +-reach of a, to a fraction of a sample. */
    double bestCorrelation (const std::vector<float>& a, const std::vector<float>& b, size_t from, size_t n, int reach, double* where = nullptr)
    {
        double best = -1.0;
        std::vector<float> moved (n);
        auto at = [&] (double shift)
        {
            for (size_t i = 0; i < n; ++i)
            {
                const double p = (double) (from + i) + shift;
                const auto k = (size_t) p;
                const float u = (float) (p - (double) k), y0 = b[k - 1], y1 = b[k], y2 = b[k + 1], y3 = b[k + 2];
                moved[i] = y1 + 0.5f * u * (y2 - y0 + u * (2.0f * y0 - 5.0f * y1 + 4.0f * y2 - y3 + u * (3.0f * (y1 - y2) + y3 - y0)));
            }
            return correlation (a.data() + from, moved.data(), n);
        };
        double place = 0.0;
        for (int k = -reach; k <= reach; ++k) if (const double c = at (k); c > best) { best = c; place = k; }
        const double middle = place;
        for (double d = -1.0; d <= 1.0; d += 0.05) if (const double c = at (middle + d); c > best) { best = c; place = middle + d; }
        if (where != nullptr) *where = place;
        return best;
    }
}

//==============================================================================
static test::Suite tapSound ("live: the tap has the sound of the source, at every rate, factor and block size", []
{
    double worst = 1.0, worstLevel = 0.0;
    for (auto type : { SourceType::wavetable, SourceType::spectral, SourceType::sample })
        for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
            for (int factor : { 1, 2, 4 })
            {
                Rig r (fs);
                r.s.voice.factor = factor;
                r.s.sources[0].type = type;
                r.s.sources[0].unison = 1;
                r.on (57);
                static constexpr int sizes[] = { 1, 7, 32, 33, 480, 1024, 64, 63 };
                for (int k = 0; r.now < (std::int64_t) (0.35 * fs); ++k) r.block (sizes[k % 8]);
                // the same source by itself, at the rate the tap has
                const double rate = r.tap().getRate();
                check (rate > 25000.0 && rate <= 50000.0, "a rate of " + str (rate));
                SourceVoice alone;
                alone.prepare (rate);
                SourceBlock b;
                b.type = type;
                b.data = &content().sources[0];
                b.hz = hertz (57);
                b.fixed = &r.s.sources[0];
                b.position = r.s.base[(size_t) target::source (0, target::pos)] * 0.01f;
                b.phase = r.s.base[(size_t) target::source (0, target::phase)] / 360.0f;
                const auto seed = 1u;
                alone.start (b, seed, false);
                const auto heard = r.sound();
                std::vector<float> l (heard.size() + 64), other (heard.size() + 64);
                for (size_t i = 0; i + 32 <= l.size(); i += 32) alone.render (b, l.data() + i, other.data() + i, 32);
                const auto from = (size_t) (0.12 * rate), n = (size_t) (0.1 * rate);
                const double c = bestCorrelation (heard, l, from, n, (int) (rate / hertz (57)) / 2 + 2);
                if (c < worst) worst = c;
                check (c > 0.99, juce::String ((int) type) + ", " + str (fs, 0) + " Hz x" + juce::String (factor) + ": like the source itself, " + str (c, 4));
                // one voice, one copy, in the middle: its sound has all the power there is
                float mine = 0.0f, all = 0.0f;
                const auto periods = (size_t) std::lround (22.0 * rate / hertz (57) / 32.0);
                for (size_t k = r.cells.size() - periods; k < r.cells.size(); ++k) { all += r.cells[k].power * 32.0f; for (float x : r.cells[k].sound) mine += x * x; }
                worstLevel = juce::jmax (worstLevel, (double) std::abs (10.0f * std::log10 (mine / all)));
                const auto& last = r.cells.back();
                check (std::abs (last.hz / (float) hertz (57) - 1.0f) < 1.0e-4f, "the pitch: " + str (last.hz));
            }
    std::cout << "  least correlation " << str (worst, 5) << ", sound against power " << str (worstLevel, 2) << " dB" << std::endl;
    check (worstLevel < 0.2, "its own power is all there is, " + str (worstLevel) + " dB");
});

/** With the filters off a single voice of one source is also what comes out: that is known without any of this. */
static test::Suite tapAgainstOutput ("live: what is modulated, sliced, faded or turned down is in the tap as it is heard", []
{
    struct Case { const char* name; std::function<void (Settings&)> set; std::function<void (Rig&)> between; double least; };
    auto direct = [] (Settings& s) { for (int i = 0; i < kNumSources; ++i) { s.sources[(size_t) i].on = i == 0; s.sources[(size_t) i].route = Route::direct; s.sources[(size_t) i].unison = 1; } s.voice.factor = 1; };
    const Case cases[] = {
        { "plain", {}, {}, 0.99 },
        { "4x", [] (Settings& s) { s.voice.factor = 4; }, {}, 0.99 },
        { "unison, detuned and wide", [] (Settings& s) { s.sources[0].unison = 7; knob (s, target::source (0, target::detune), 40.0f); }, {}, 0.99 },
        { "FM by B", [] (Settings& s) { s.sources[0].warp1 = Warp::fmB; knob (s, target::source (0, target::warp1), 30.0f); knob (s, target::source (1, target::coarse), 7.0f); }, {}, 0.99 },
        { "A and B modulate each other", [] (Settings& s) { s.sources[0].warp1 = Warp::fmB; s.sources[1].warp1 = Warp::fmA; knob (s, target::source (0, target::warp1), 25.0f); knob (s, target::source (1, target::warp1), 25.0f); }, {}, 0.99 },
        { "a tremolo", [] (Settings& s) { s.lfos[0].sync = false; s.lfos[0].shape = LfoShape::sine; knob (s, target::lfoRate (0), 6.0f); route (s, srcLfo, target::source (0, target::level), -0.6f); }, {}, 0.99 },
        { "the blend map", [] (Settings& s) { s.blend.on = true; s.sources[1].on = true; knob (s, target::source (1, target::level), 0.0f); }, {}, 0.99 },
        { "another type in the middle of a note", {}, [] (Rig& r) { r.s.sources[0].type = SourceType::spectral; }, 0.99 },
        { "another route in the middle of a note", [] (Settings& s) { s.sources[0].route = Route::both; }, [] (Rig& r) { r.s.sources[0].route = Route::direct; }, 0.99 },
    };
    for (const auto& c : cases)
    {
        Rig r;
        direct (r.s);
        knob (r.s, target::outGain, 0.0f);
        knob (r.s, target::env (0, target::attack), 30.0f);
        for (auto& fx : r.s.fxOn) fx = false;
        if (c.set) c.set (r.s);
        r.on (50);
        r.off (50, 0.5);
        std::vector<float> out;
        bool changed = false;
        for (int k = 0; r.now < 40000; ++k)
        {
            if (! changed && c.between && r.now > 12000) { c.between (r); changed = true; }
            r.block (std::array { 100, 512, 33, 256 }[(size_t) k % 4]);
            for (size_t i = 0; i < r.left.size(); ++i) out.push_back (0.5f * (r.left[i] + r.right[i]));
        }
        const auto heard = r.sound();
        out.resize (heard.size() + 64);
        double where = 0.0;
        const size_t length = juce::jmin ((size_t) 36000, heard.size()) - 300;         // (after the release nothing is written)
        check (length > 24500, "the release is in it");
        const double like = bestCorrelation (heard, out, 200, length, 60, &where);
        double a = 0.0, b = 0.0;
        for (size_t i = 200; i < 200 + length; ++i) { a += (double) heard[i] * heard[i]; b += (double) out[i] * out[i]; }
        const double level = 10.0 * std::log10 (a / b);
        check (like > c.least, juce::String (c.name) + ": like what comes out, " + str (like, 4) + " (" + str (where) + " samples apart)");
        check (std::abs (level) < 0.3, juce::String (c.name) + ": as loud as what comes out, " + str (level) + " dB");
    }
});

static test::Suite tapNotes ("live: the tap names a new note, survives anything, and rests when nobody looks", []
{
    {
        Rig r;
        r.on (60);
        r.play (0.1);
        const auto first = r.cells.back().note;
        r.play (0.1);
        check (first != 0 && r.cells.back().note == first, "a note keeps its number");
        r.on (67);
        r.play (0.05);
        const auto second = r.cells.back().note;
        check (second != first && std::abs (r.cells.back().hz / hertz (67) - 1.0) < 1.0e-4, "the next one leads");
        r.on (60);
        r.play (0.05);
        check (r.cells.back().note != second && r.cells.back().note != first, "the same key again is another note");
        r.off (60); r.off (67);
        r.s.sources[0].on = true;
        r.play (4.0);
        check (! r.tap().isRunning(), "silence says so");
        const auto written = r.tap().getWritten();
        r.play (0.5);
        check (r.tap().getWritten() == written, "and costs nothing");
        r.on (60);
        r.play (0.05);
        check (r.tap().isRunning() && r.tap().getWritten() > written, "until something sounds");
        r.engine.showSilence();
        check (! r.tap().isRunning(), "a host that stops");
        r.block (64);
        check (r.tap().isRunning(), "and goes on");
        r.watch = nullptr;
        r.block (64);
        const auto last = r.tap().getWritten();
        r.play (0.3);
        check (r.tap().getWritten() == last && ! r.tap().isRunning(), "nobody looks, nothing is written");
        r.watch = std::make_unique<SourceTap::Watch> (r.tap());
        {
            const SourceTap::Watch another (r.tap());
            r.block (64);
        }
        r.play (0.1);
        check (r.tap().getWritten() > last, "somebody looks again");
        r.engine.reset();
        const auto before = r.cells.back().note;
        r.on (62);
        r.play (0.01);
        check (r.cells.back().note != before, "a new number after a reset too");
    }
    // stolen voices, all types, everything changing, odd blocks
    juce::Random rng (7);
    for (double fs : { 48000.0, 96000.0 })
    {
        Rig r (fs);
        std::vector<std::unique_ptr<LiveSound>> pictures;
        for (int s = 0; s < kNumSources; ++s) pictures.push_back (std::make_unique<LiveSound> (r.tap(), s, LiveSound::cycles | LiveSound::partials | LiveSound::grains));
        int allocated = 0;
        bool finite = true;
        std::vector<float> a ((size_t) juce::jmax (LiveSound::kPoints + 1, LiveSound::kPartials));
        for (int k = 0; k < 1200; ++k)
        {
            for (auto& s : r.s.sources)
                if (rng.nextInt (30) == 0)
                {
                    s.on = rng.nextInt (4) > 0; s.type = (SourceType) rng.nextInt (4); s.warp1 = (Warp) rng.nextInt ((int) Warp::count); s.warp2 = (Warp) rng.nextInt ((int) Warp::count);
                    s.unison = 1 + rng.nextInt (4); s.route = (Route) rng.nextInt (4);
                }
            for (int t = 0; t < target::firstFilter; ++t) if (rng.nextInt (40) == 0) { const float x = rng.nextFloat(); r.s.norm[(size_t) t] = x; r.s.base[(size_t) t] = TargetRanges::get().toPlain (t, x); }
            r.s.voice.voices = 3; r.s.voice.mono = k > 700; r.s.voice.legato = k > 900; r.s.voice.glideMs = 80.0f;
            if (rng.nextInt (80) == 0) r.s.voice.factor = 1 << rng.nextInt (3);
            if (rng.nextInt (3) == 0) r.on (20 + rng.nextInt (90), rng.nextFloat());
            if (rng.nextInt (3) == 0) r.off (20 + rng.nextInt (90));
            const int n = rng.nextInt (5) == 0 ? 1 + rng.nextInt (7) : 1 + rng.nextInt (700);
            r.midi.clear();
            for (auto& e : r.events) r.midi.addEvent (e.second, rng.nextInt (n));
            r.events.clear();
            r.left.assign ((size_t) n, 0.0f);
            r.right = r.left;
            if (k == 600) r.engine.prepare (fs > 50000.0 ? 44100.0 : 88200.0, 4096);        // the host changes its mind
            test::startCounting();
            r.engine.process (r.left.data(), r.right.data(), n, r.midi, r.s, { 120.0, (double) r.now * 2.0 / fs, true });
            for (auto& p : pictures)
            {
                p->update (n / fs);
                for (double age : { 0.0, 0.01, 0.3, 1.1, 5.0 })
                {
                    p->readCycle (age, a.data());
                    for (size_t i = 0; i <= (size_t) LiveSound::kPoints; ++i) finite = finite && std::abs (a[i]) <= 1.001f;
                    p->readPartials (age, a.data());
                    for (int i = 0; i < LiveSound::kPartials; ++i) finite = finite && a[(size_t) i] >= 0.0f && a[(size_t) i] <= 1.2f;
                    finite = finite && std::isfinite (p->getTravel (age)) && p->getLoudness (age) >= 0.0f && p->getLoudness (age) <= 1.0f && std::isfinite (p->getPeak (age));
                }
                for (int i = 0; i < p->getNumGrains(); ++i) { const auto& g = p->getGrains()[i]; finite = finite && g.place >= 0.0f && g.place <= 1.0f && g.loudness >= 0.0f && g.loudness <= 1.0f && g.seconds > 0.0f && std::abs (g.pan) <= 1.0f; }
            }
            allocated += test::stopCounting();
            r.now += n;
        }
        check (allocated == 0, str (fs, 0) + " Hz: no allocations, neither in the engine nor in what looks: " + juce::String (allocated));
        check (finite, str (fs, 0) + " Hz: nothing out of bounds");
    }
});

static test::Suite tapLeads ("live: the newest that is held leads; in a spectrum the lowest", []
{
    Rig r;
    r.s.sources[1].on = true;
    r.s.sources[1].type = SourceType::spectral;
    knob (r.s, target::env (0, target::attack), 5.0f);
    knob (r.s, target::env (0, target::sustain), 80.0f);
    knob (r.s, target::env (0, target::release), 600.0f);
    auto leads = [&r] (int source) { std::array<SourceTap::Cell, 1> c; r.tap().read (source, r.tap().getWritten() - 1, 1, c.data()); return std::pair { c[0].note, 69.0 + 12.0 * std::log2 ((double) c[0].hz / 440.0) }; };
    auto is = [&] (int source, int note, const juce::String& what) { check (std::abs (leads (source).second - note) < 0.1, what + ": " + str (leads (source).second)); };
    r.on (45);
    r.play (0.5);
    is (0, 45, "a bass");
    is (1, 45, "in the spectrum too");
    const auto bass = leads (1).first;
    r.on (76);
    r.play (0.2);
    is (0, 76, "a high note over it leads");
    is (1, 45, "but the spectrum keeps the partials of the bass");
    r.off (76);
    r.play (0.05);
    is (0, 45, "let go, it gives the picture back at once, though it still sounds");
    check (leads (1).first == bass, "in the spectrum nothing has changed");
    const auto where = r.tap().getReading (0);
    check (where.slot >= 0 && r.engine.feedback.voices[(size_t) where.slot].note.load() == 45, "the picture is told where that voice reads");
    r.on (40);
    r.play (0.2);
    is (1, 40, "a lower one takes the spectrum");
    r.off (40); r.off (45);
    r.play (0.1);
    is (0, 40, "all keys up: the last one stays as long as it sounds");
    r.on (64);
    r.play (1.2);
    is (1, 64, "what has died away does not lead");
    r.engine.showSilence();
    check (r.tap().getReading (0).slot < 0, "in silence nobody does");
});

static test::Suite tapGrains ("live: the grains are those of the voices", []
{
    Rig r;
    auto& s = r.s.sources[0];
    s.type = SourceType::granular;
    s.grains = 16;
    r.s.voice.factor = 1;
    knob (r.s, target::source (0, target::spray), 60.0f);
    knob (r.s, target::source (0, target::size), 80.0f);
    knob (r.s, target::env (0, target::attack), 0.0f);
    r.on (60);
    // the first voice by itself, with the seed the engine gives it, in the engine's chunks
    SourceVoice alone;
    alone.prepare (48000.0);
    SourceBlock b;
    b.type = s.type; b.data = &content().sources[0]; b.fixed = &s;
    b.hz = hertz (60);
    auto at = [&r] (target::SourceT t) { return r.s.base[(size_t) target::source (0, t)]; };
    b.position = at (target::pos) * 0.01f; b.detune = at (target::detune) * 0.01f; b.blend = at (target::blendAmt) * 0.01f; b.phase = at (target::phase) / 360.0f;
    b.spray = at (target::spray) * 0.01f; b.sizeMs = at (target::size);
    const auto seed = reseed (1u, 7);
    alone.start (b, reseed (seed, 20), false);
    std::array<float, 32> l, right;
    std::array<SoundingGrain, 64> shown, real;
    double worst = 0.0;
    int most = 0, seen = 0;
    std::map<std::uint32_t, float> known;
    for (int k = 0; k < 200; ++k)
    {
        r.block (256);
        for (int i = 0; i < 8; ++i) alone.render (b, l.data(), right.data(), 32);
        const int n = r.tap().readGrains (0, shown.data()), m = alone.getGrains (real.data(), 64);
        check (n == m && n > 8, "as many as there are: " + juce::String (n) + " of " + juce::String (m));
        const float gain = levelGain (at (target::level)) * 1.19f;           // the envelope is at 1 or on its way to the sustain
        for (int i = 0; i < juce::jmin (n, m); ++i)
        {
            const auto &x = shown[(size_t) i], &y = real[(size_t) i];
            worst = juce::jmax (worst, (double) std::abs (x.place - y.place), (double) std::abs (x.seconds - y.seconds), (double) std::abs (x.pan - y.pan));
            check ((x.id & 0xffffu) == (y.id & 0xffffu) && x.loudness <= juce::jmin (1.0f, y.loudness * gain) + 1.0e-4f, "the same grain, no louder than its voice");
            if (const auto f = known.find (x.id); f != known.end()) { check (std::abs (f->second - x.seconds) < 1.0e-6f, "its number is its own"); ++seen; }
            known[x.id] = x.seconds;
        }
        most = juce::jmax (most, n);
    }
    check (worst < 1.0e-5 && seen > 1000, "place, length and side to " + str (worst, 7) + ", met again " + juce::String (seen) + " times");
    // more voices than there is room for: the same ones stay in view
    for (int n : { 62, 64, 67, 69, 71 }) r.on (n);
    r.play (0.1);
    std::map<std::uint32_t, float> before;
    int cut = 0, looks = 0;
    for (int k = 0; k < 100; ++k)
    {
        r.block (192);
        const int n = r.tap().readGrains (0, shown.data());
        std::map<std::uint32_t, float> now;
        for (int i = 0; i < n; ++i) now[shown[(size_t) i].id] = shown[(size_t) i].loudness;
        check (n >= 36 && n <= 64 && (int) now.size() == n, "well filled, and no number twice: " + juce::String (n));
        for (auto& g : before) { ++looks; if (now.count (g.first) == 0 && g.second > 0.1f) ++cut; }
        before = now;
    }
    check (cut == 0, "none is gone in the middle of its life: " + juce::String (cut) + " of " + juce::String (looks));
    LiveSound picture (r.tap(), 0, LiveSound::grains);
    run (r, { &picture }, 0.2);
    check (picture.getNumGrains() >= 60, "the picture has them: " + juce::String (picture.getNumGrains()));
    r.s.sources[0].on = false;
    run (r, { &picture }, 0.6);
    check (picture.getNumGrains() == 0 && ! picture.isMoving(), "and loses them with the source");
});

//==============================================================================
static test::Suite liveCycle ("live: the cycle is that of the table, stands still with the sound and follows its pitch", []
{
    std::vector<float> table ((size_t) LiveSound::kPoints);
    const float* cycle = content().sources[0].table->cycle (0, 5);                      // harmonics up to 32
    for (size_t i = 0; i < table.size(); ++i) table[i] = cycle[i * 2048 / table.size()];
    std::array<float, (size_t) LiveSound::kPoints + 1> a, b;
    double least = 1.0, most = 0.0;
    for (int note : { 28, 40, 52, 64, 76, 88 })
        for (double fs : { 44100.0, 96000.0 })
        {
            Rig r (fs);
            r.s.sources[0].randomPhase = 1.0f;
            r.s.sources[0].unison = 1;
            r.s.base[(size_t) target::source (0, target::pos)] = 0.0f; r.s.norm[(size_t) target::source (0, target::pos)] = 0.0f;
            LiveSound picture (r.tap(), 0, LiveSound::cycles);
            picture.setReference (table.data(), (int) table.size());
            r.on (note);
            run (r, { &picture }, 0.4);
            picture.readCycle (0.0, a.data());
            // the picture shows harmonics up to 57 and softens them; so does this
            std::vector<float> soft (table.size());
            for (size_t i = 0; i < soft.size(); ++i)
            {
                double sum = 0.0;
                for (int d = -36; d <= 36; ++d) sum += (37 - std::abs (d)) * (double) cycle[((size_t) (i * 2048 / soft.size()) + 2048 + (size_t) d) & 2047];
                soft[i] = (float) sum;
            }
            const double like = hertz (note) * 20 < 0.4 * r.tap().getRate() ? correlation (a.data(), soft.data(), soft.size()) : 1.0;
            least = juce::jmin (least, like);
            check (like > 0.99, "note " + juce::String (note) + ": the cycle of the table, in its place, " + str (like, 4));
            check (std::abs (juce::FloatVectorOperations::findMaximum (a.data(), 129) + 0.0f) <= 1.001f && picture.getSteadiness() > 0.97f, "steady: " + str (picture.getSteadiness(), 3));
            double moved = 0.0, back = 0.0;
            run (r, { &picture }, 0.3, [&]
            {
                picture.readCycle (0.0, b.data());
                for (size_t i = 0; i < a.size(); ++i) moved = juce::jmax (moved, (double) std::abs (a[i] - b[i]));
                picture.readCycle (0.21, b.data());
                for (size_t i = 0; i < a.size(); ++i) back = juce::jmax (back, (double) std::abs (a[i] - b[i]));
            });
            most = juce::jmax (most, moved, back);
            check (moved < 0.02 && back < 0.02, "note " + juce::String (note) + ": it stands still to " + str (moved, 4) + ", its past to " + str (back, 4));
        }
    std::cout << "  against the table " << str (least, 5) << ", moves by at most " << str (most, 4) << " of 1 while the sound stands" << std::endl;

    {
        // glides: in place all the way, and the travel is the pitch
        Rig r;
        r.s.sources[0].unison = 1;
        r.s.voice.mono = r.s.voice.legato = true;
        r.s.voice.glideMs = 600.0f;
        LiveSound picture (r.tap(), 0, LiveSound::cycles);
        picture.setReference (table.data(), (int) table.size());
        r.on (45);
        run (r, { &picture }, 0.3);
        picture.readCycle (0.0, a.data());
        r.on (57);
        double worst = 1.0, travelled = picture.getTravel(), added = 0.0;
        run (r, { &picture }, 0.8, [&]
        {
            picture.readCycle (0.0, b.data());
            worst = juce::jmin (worst, correlation (a.data(), b.data(), 128));
            added += LiveSound::kPace * std::sqrt (picture.getHz() / 440.0) / 30.0;
        });
        check (worst > 0.985, "an octave of glide: the shape stays, " + str (worst, 4));
        check (std::abs (picture.getHz() / hertz (57) - 1.0) < 1.0e-3, "and arrives");
        const double way = picture.getTravel() - travelled;
        check (std::abs (way / added - 1.0) < 0.03, "travelled " + str (way) + " turns of " + str (added));
    }
    {
        // no reference: from where the fundamental rises; a sound without a pitch does not flicker
        Rig r;
        r.s.sources[0].unison = 1;
        knob (r.s, target::source (0, target::pos), 100.0f);
        LiveSound picture (r.tap(), 0, LiveSound::cycles);
        r.on (57);
        run (r, { &picture }, 0.3);
        picture.readCycle (0.0, a.data());
        double off = 0.0;
        for (size_t i = 0; i <= 128; ++i) off = juce::jmax (off, std::abs ((double) a[i] - std::sin (kTwoPi * (double) i / 128.0)));
        check (off < 0.01, "a sine is a sine from its beginning: " + str (off, 4));
        float highest = 0.0f;
        for (size_t k = r.cells.size() - 60; k < r.cells.size(); ++k) for (float x : r.cells[k].sound) highest = juce::jmax (highest, std::abs (x));
        check (std::abs (picture.getPeak() / highest - 1.0f) < 0.02f, "its height " + str (picture.getPeak(), 3) + " of " + str (highest, 3));
    }
    {
        // what has no phase that holds still does not flicker, and detuned copies of a table still look like it
        struct Case { const char* name; int source; double alike, table, steadyLeast, steadyMost; std::function<void (Settings&)> set; };
        const Case cases[] = {
            { "noise", 3, 0.7, -1.0, 0.0, 0.4, [] (Settings& s) { s.sources[3].type = SourceType::sample; } },
            { "seven copies", 0, 0.8, 0.7, 0.3, 1.0, [] (Settings& s) { s.sources[0].unison = 7; s.sources[0].randomPhase = 1.0f; knob (s, target::source (0, target::detune), 35.0f); } },
            { "three copies, far apart", 0, 0.8, 0.7, 0.1, 1.0, [] (Settings& s) { s.sources[0].unison = 3; s.sources[0].randomPhase = 1.0f; knob (s, target::source (0, target::detune), 70.0f); } },
            { "FM that is no part of the note", 0, 0.8, -1.0, 0.1, 1.0, [] (Settings& s) { s.sources[0].unison = 1; s.sources[0].warp1 = Warp::fmB; knob (s, target::source (0, target::warp1), 30.0f); knob (s, target::source (1, target::coarse), 6.3f); } },
        };
        for (const auto& c : cases)
        {
            Rig r;
            for (int i = 0; i < 4; ++i) r.s.sources[(size_t) i].on = i == c.source;
            knob (r.s, target::source (0, target::pos), 0.0f);
            c.set (r.s);
            LiveSound picture (r.tap(), c.source, LiveSound::cycles);
            if (c.source == 0) picture.setReference (table.data(), (int) table.size());
            r.on (57);
            run (r, { &picture }, 0.2);
            picture.readCycle (0.0, a.data());
            double alike = 1.0, mean = 0.0, like = 0.0, steady = 0.0;
            int frames = 0;
            run (r, { &picture }, 2.0, [&]
            {
                picture.readCycle (0.0, b.data());
                const double c1 = correlation (a.data(), b.data(), 128);
                alike = juce::jmin (alike, c1);
                mean += c1;
                like += correlation (table.data(), b.data(), 128);
                steady += picture.getSteadiness();
                ++frames;
                a = b;
            });
            like /= frames;
            steady /= frames;
            mean /= frames;
            std::cout << "  " << c.name << ": two frames alike to " << str (mean, 3) << ", " << str (alike) << " at least, like the table to " << str (like) << ", steadiness " << str (steady) << std::endl;
            check (alike > c.alike && like > c.table && steady >= c.steadyLeast && steady <= c.steadyMost, juce::String (c.name) + ": calm");
        }
    }
});

static test::Suite livePartials ("live: the partials of known sounds to a decibel", []
{
    double worst = 0.0;
    std::array<float, (size_t) LiveSound::kPartials> found;
    for (auto type : { SourceType::wavetable, SourceType::spectral })
        for (int note : { 31, 43, 57, 69, 81 })
            for (int factor : { 1, 2, 4 })
            {
                Rig r;
                r.s.voice.factor = factor;
                r.s.sources[0].type = type;
                r.s.sources[0].unison = 1;
                r.s.sources[0].randomPhase = 1.0f;
                knob (r.s, target::source (0, target::pos), 0.0f);
                LiveSound picture (r.tap(), 0, LiveSound::partials);
                r.on (note);
                run (r, { &picture }, 0.5);
                std::array<float, (size_t) LiveSound::kPartials> known {};
                float power = 0.0f;
                for (int k = 0; k < LiveSound::kPartials; ++k) if (hertz (note) * (k + 1) < 21000.0) { const float x = (type == SourceType::wavetable ? harmonic (k + 1) : content().sources[0].spectrum->frame (0)[k]) * source::topOf ((float) (hertz (note) * (k + 1))); known[(size_t) k] = x; power += x * x; }
                for (double age : { 0.0, 0.15 })
                {
                    picture.readPartials (age, found.data());
                    for (int k = 0; k < LiveSound::kPartials && hertz (note) * (k + 1) < 16000.0; ++k)
                    {
                        const float x = known[(size_t) k] / std::sqrt (power), y = found[(size_t) k];
                        if (x < 0.005f) { check (y < 0.02f, "partial " + juce::String (k + 1) + " of note " + juce::String (note) + " is not there: " + str (y, 4)); continue; }
                        const double off = std::abs (20.0 * std::log10 (y / x));
                        worst = juce::jmax (worst, off);
                        check (off < 1.0, juce::String (type == SourceType::wavetable ? "table" : "spectrum") + ", note " + juce::String (note) + " x" + juce::String (factor) + ", partial " + juce::String (k + 1) + ": " + str (y, 4) + " for " + str (x, 4));
                    }
                }
            }
    std::cout << "  farthest off " << str (worst) << " dB" << std::endl;
});

static test::Suite liveManyPartials ("live: all partials that a spectrum can have", []
{
    auto spectrum = std::make_shared<Spectrum>();
    spectrum->numFrames = 1;
    spectrum->noise.assign (Spectrum::kPartials, 0.0f);
    spectrum->magnitude.assign (Spectrum::kPartials, 1.0f / std::sqrt ((float) Spectrum::kPartials));
    ContentSet c;
    for (auto& s : c.sources) s.spectrum = spectrum;
    for (int note : { 28, 33, 45 })
    {
        Rig r;
        r.engine.setContent (&c);
        r.s.sources[0].type = SourceType::spectral;
        r.s.sources[0].unison = 1;
        LiveSound picture (r.tap(), 0, LiveSound::partials);
        r.on (note);
        run (r, { &picture }, 0.5);
        std::array<float, (size_t) LiveSound::kPartials> found;
        picture.readPartials (0.0, found.data());
        const int most = juce::jmin (Spectrum::kPartials, (int) (18000.0 / hertz (note)));
        float least = 10.0f, highest = 0.0f;
        for (int k = 0; k < most; ++k) { const float x = found[(size_t) k] / source::topOf ((float) (hertz (note) * (k + 1))); least = juce::jmin (least, x); highest = juce::jmax (highest, x); }
        check (least > 0.7f * highest && highest < 0.14f, "note " + juce::String (note) + ": " + juce::String (most) + " alike but for the soft top, " + str (least, 3) + " .. " + str (highest, 3));
    }
});

static test::Suite liveBeside ("live: what sounds beside the harmonics is in the cycle too", []
{
    // a sine rung by another a tritone up: nothing of it stands on a harmonic
    for (int note : { 45, 57, 69, 81 })
        for (auto warp : { Warp::off, Warp::ringB, Warp::fmB })
        {
            Rig r;
            for (auto& s : r.s.sources) s.unison = 1;
            r.s.sources[1].on = true;
            r.s.sources[0].warp1 = warp;
            for (int s : { 0, 1 }) knob (r.s, target::source (s, target::pos), 100.0f);
            knob (r.s, target::source (0, target::warp1), warp == Warp::ringB ? 100.0f : 50.0f);
            knob (r.s, target::source (1, target::coarse), 6.0f);
            LiveSound picture (r.tap(), 0, LiveSound::cycles);
            r.on (note);
            double wave = 0.0, real = 0.0;
            for (int k = 0; k < 40; ++k)
            {
                run (r, { &picture }, 0.03);
                if (k < 10) continue;
                std::array<float, (size_t) LiveSound::kPoints + 1> c;
                picture.readCycle (0.0, c.data());
                for (size_t i = 0; i < (size_t) LiveSound::kPoints; ++i) wave += juce::square ((double) c[i] * picture.getPeak()) / LiveSound::kPoints;
                double power = 0.0;
                for (size_t i = r.cells.size() - 50; i < r.cells.size(); ++i) for (float x : r.cells[i].sound) power += (double) x * x / (50 * 32);
                real += power;
            }
            const double held = 10.0 * std::log10 (wave / real);
            check (held > -6.0 && held < 1.5, juce::String (warp == Warp::off ? "plain" : warp == Warp::ringB ? "ring" : "FM") + ", note " + juce::String (note) + ": the cycle holds " + str (held, 1) + " dB of the voice");
        }
});

//==============================================================================
static test::Suite liveLoudness ("live: the height follows the envelope, a tremolo, and all voices", []
{
    check (juce::exactlyEqual (LiveSound::scale (0.0f), 0.0f) && std::abs (LiveSound::scale (0.5012f) - 1.0f) < 1.0e-4f && LiveSound::scale (0.0f) < LiveSound::scale (1.0e-4f), "the scale");
    for (float power : { 1.0e-5f, 0.003f, 0.2f }) check (std::abs (LiveSound::powerOf (LiveSound::scale (power)) / power - 1.0f) < 1.0e-3f, "and back");
    auto loudnessOf = [] (const std::vector<float>& l, const std::vector<float>& r, size_t end, size_t n)
    {
        double sum = 0.0;
        for (size_t i = end > n ? end - n : 0; i < end; ++i) sum += 0.5 * ((double) l[i] * l[i] + (double) r[i] * r[i]);
        return LiveSound::scale ((float) (sum / (double) n));
    };
    for (int kind = 0; kind < 3; ++kind)
    {
        Rig r;
        for (auto& fx : r.s.fxOn) fx = false;
        for (size_t i = 0; i < 4; ++i) { r.s.sources[i].on = i == 0; r.s.sources[i].route = Route::direct; }
        r.s.voice.factor = 1;
        knob (r.s, target::outGain, 0.0f);
        knob (r.s, target::env (0, target::attack), kind == 0 ? 0.0f : 400.0f);
        knob (r.s, target::env (0, target::decay), 900.0f);
        knob (r.s, target::env (0, target::sustain), kind == 0 ? 0.0f : 80.0f);
        if (kind == 2) { r.s.lfos[0].sync = false; r.s.lfos[0].shape = LfoShape::sine; knob (r.s, target::lfoRate (0), 5.0f); route (r.s, srcLfo, target::source (0, target::level), -0.7f); }
        LiveSound picture (r.tap(), 0, 0);
        if (kind == 0) r.on (57); else for (int n : { 45, 52, 57, 61 }) r.on (n);
        std::vector<float> l, right, shown, heard;
        run (r, { &picture }, 1.4, [&]
        {
            shown.push_back (picture.getLoudness());
        }, 30.0);
        // the same once more, only listened to
        Rig q;
        q.s = r.s;
        if (kind == 0) q.on (57); else for (int n : { 45, 52, 57, 61 }) q.on (n);
        float falling = 0.0f;
        for (size_t k = 0; k < 2 * shown.size(); ++k)               // the picture works out 60 moments a second
        {
            for (int done = 0; done < 800; done += 160) { q.block (160); l.insert (l.end(), q.left.begin(), q.left.end()); right.insert (right.end(), q.right.begin(), q.right.end()); }
            falling = juce::jmax (loudnessOf (l, right, l.size(), 1152), falling * (float) std::exp (-1.0 / 60.0 / LiveSound::kFall));
            if (k % 2 == 1) heard.push_back (falling);
        }
        double worst = 0.0;
        for (size_t k = 1; k < shown.size(); ++k) worst = juce::jmax (worst, std::abs ((double) shown[k] - (double) heard[k]));
        const auto low = *std::min_element (shown.begin() + 12, shown.end()), high = *std::max_element (shown.begin() + 12, shown.end());
        check (worst < 0.04, juce::String (std::array { "a pluck", "a chord that swells", "a tremolo" }[(size_t) kind]) + ": off by " + str (worst, 3));
        if (kind == 0) check (shown[0] > 0.6f * *std::max_element (shown.begin(), shown.end()) && shown.back() < 0.4f * shown[0], "there in the first frame (" + str (shown[0]) + "), nearly gone at the end (" + str (shown.back()) + ")");
        if (kind == 2) check (high - low > 0.25f, "the tremolo is seen: " + str (low) + " .. " + str (high));
        // and the past is what it was
        const auto then = shown[shown.size() - 1 - 15];
        check (std::abs (picture.getLoudness (0.5) - then) < 0.06f, "half a second ago: " + str (picture.getLoudness (0.5)) + ", then " + str (then));
    }
});

static test::Suite liveRest ("live: silence, no level, no source, the map and a host that stops: at rest within a second", []
{
    struct Case { const char* name; std::function<void (Rig&)> end; };
    const Case cases[] = {
        { "the note ends", [] (Rig& r) { r.off (57); r.off (64); } },
        { "level 0", [] (Rig& r) { knob (r.s, target::source (0, target::level), 0.0f); } },
        { "the source is off", [] (Rig& r) { r.s.sources[0].on = false; r.s.sources[1].on = true; } },
        { "far away on the map", [] (Rig& r)
            {
                r.s.sources[1].on = true;
                r.s.blend.on = true; r.s.blend.mode = BlendMode::blend; r.s.blend.path = PathType::drawn;
                for (size_t i = 0; i < 4; ++i) r.s.blend.peaks[i] = { i == 0 ? 0.0f : 1.0f, i == 0 ? 0.0f : 1.0f };
                r.s.patch.path.count = 1; r.s.patch.path.points[0] = { 1.0f, 1.0f };
                knob (r.s, target::blend (target::blFocus), 100.0f); knob (r.s, target::blend (target::blWander), 0.0f);
            } },
        { "the engine says it is silent", {} },
    };
    for (const auto& c : cases)
    {
        Rig r;
        knob (r.s, target::env (0, target::release), 60.0f);
        LiveSound picture (r.tap(), 0, LiveSound::cycles | LiveSound::partials);
        std::array<float, (size_t) LiveSound::kPoints + 1> rest, now;
        picture.readCycle (0.0, rest.data());
        check (! picture.isMoving() && ! picture.update (0.03), "at rest before");
        r.on (57); r.on (64);
        run (r, { &picture }, 0.1);
        check (picture.isMoving() && picture.getLoudness() > 0.3f, juce::String (c.name) + ": moving, " + str (picture.getLoudness()));
        run (r, { &picture }, 0.6);
        if (c.end) c.end (r); else r.engine.showSilence();
        double seconds = 0.0, jump = 0.0;
        float last = picture.getLoudness();
        for (; seconds < 2.0 && picture.isMoving(); seconds += 1.0 / 30.0)
        {
            if (c.end) run (r, { &picture }, 0.03); else picture.update (1.0 / 30.0);
            jump = juce::jmax (jump, (double) (last - picture.getLoudness()));
            last = picture.getLoudness();
        }
        check (seconds < 0.62, juce::String (c.name) + ": at rest after " + str (seconds) + " s");
        check (jump < 0.45, juce::String (c.name) + ": softly, by at most " + str (jump) + " a frame");
        picture.readCycle (0.0, now.data());
        bool same = juce::exactlyEqual (picture.getLoudness(), 0.0f) && juce::exactlyEqual (picture.getLoudness (0.4), 0.0f) && juce::exactlyEqual (picture.getTravel(), 0.0);
        for (size_t i = 0; i < now.size(); ++i) same = same && juce::exactlyEqual (now[i], rest[i]);
        check (same, juce::String (c.name) + ": as before the first note");
        bool still = true;
        if (c.end) run (r, { &picture }, 0.3, [&] { still = still && ! picture.isMoving(); }); else for (int k = 0; k < 10; ++k) still = still && ! picture.update (0.03);
        check (still, juce::String (c.name) + ": and stays");
        if (! c.end) { run (r, { &picture }, 0.05); check (picture.isMoving(), "the host goes on: moving at once"); }
    }
    {
        // out of view for a while
        Rig r;
        LiveSound picture (r.tap(), 0, LiveSound::cycles);
        r.on (57);
        run (r, { &picture }, 0.3);
        r.play (2.0);
        picture.update (1.0 / 30.0);
        check (picture.isMoving() && picture.getLoudness (0.25) > 0.3f && juce::exactlyEqual (picture.getLoudness (0.6), 0.0f), "back in view: the last moments are there, " + str (picture.getLoudness (0.25)));
        r.off (57);
        r.play (4.0);
        picture.reset();
        check (! picture.isMoving() && ! picture.update (0.03), "back in view in silence");
        r.on (64);
        run (r, { &picture }, 0.06);
        check (picture.isMoving() && juce::exactlyEqual (picture.getLoudness (0.2), 0.0f), "and a new note has no past");
    }
    {
        // the window as a whole: the host stops in the middle of a note
        StSynthProcessor p;
        test::open (p);
        p.presets.loadPreset (1);
        test::pumpUntilReady (p);
        std::unique_ptr<StSynthEditor> e (dynamic_cast<StSynthEditor*> (p.createEditor()));
        LiveSound picture (p.engine.feedback.tap, 0, LiveSound::cycles);
        juce::AudioBuffer<float> b (2, 512);
        juce::MidiBuffer midi;
        midi.addEvent (juce::MidiMessage::noteOn (1, 57, 0.8f), 0);
        for (int k = 0; k < 90; ++k) { p.processBlock (b, midi); if (k % 3 == 2) picture.update (0.032); }
        check (picture.isMoving(), "the window is open: the tap runs");
        double seconds = 0.0;
        for (; seconds < 2.0 && picture.isMoving(); seconds += 0.032) { e->tick (0.032); picture.update (0.032); }
        check (seconds < 1.0, "a host that stops: at rest after " + str (seconds) + " s");
        const auto written = p.engine.feedback.tap.getWritten();
        e = nullptr;
        for (int k = 0; k < 50; ++k) p.processBlock (b, midi);
        check (p.engine.feedback.tap.getWritten() == written, "no window, nothing is written");
    }
});

static test::Suite liveClock ("live: large blocks do not make the past move in jerks", []
{
    for (auto [size, rate] : { std::pair { 256, 48000.0 }, { 1024, 48000.0 }, { 2048, 48000.0 }, { 8192, 48000.0 }, { 8192, 44100.0 } })
    {
        Rig r (rate);
        knob (r.s, target::env (0, target::attack), 0.0f);
        LiveSound picture (r.tap(), 0, 0);
        r.on (57);
        // frames in even time; blocks when the host has used one up
        double most = 0.0, least = 1.0, before = 0.0;
        for (int k = 0; k < 120; ++k)
        {
            const double now = (k + 1) / 30.0;
            while ((double) r.now / r.fs < now) r.block (size);
            picture.update (1.0 / 30.0);
            const double travel = picture.getTravel();
            if (k > 60) { most = juce::jmax (most, travel - before); least = juce::jmin (least, travel - before); }
            before = travel;
        }
        const double even = LiveSound::kPace * std::sqrt (hertz (57) / 440.0) / 30.0;
        check (most / even < 1.08 && least / even > (size > 4096 ? 0.8 : 0.92), "blocks of " + juce::String (size) + ": steps of " + str (least / even) + " .. " + str (most / even));
    }
});

static test::Suite liveLow ("live: below hearing the cycle is the one that is meant, and stands still", []
{
    std::vector<float> saw (128);
    for (size_t i = 0; i < saw.size(); ++i) saw[i] = 1.0f - (float) i / 64.0f;
    Rig r;
    r.s.sources[0].unison = 1;
    knob (r.s, target::source (0, target::coarse), -12.0f);
    LiveSound picture (r.tap(), 0, LiveSound::cycles);
    picture.setReference (saw.data(), (int) saw.size());
    r.on (12);
    std::array<float, (size_t) LiveSound::kPoints + 1> a, b;
    run (r, { &picture }, 0.5);
    picture.readCycle (0.0, a.data());
    double most = 0.0;
    run (r, { &picture }, 1.0, [&] { picture.readCycle (0.0, b.data()); for (size_t i = 0; i < a.size(); ++i) most = juce::jmax (most, (double) std::abs (a[i] - b[i])); });
    check (picture.getHz() < 10.0f && picture.isMoving() && most < 1.0e-4 && std::abs (a[32] - 0.5f) < 0.02f, str (picture.getHz()) + " Hz: moves by " + str (most, 4));
});

static test::Suite liveThreads ("live: whoever reads while another thread writes never gets half a cell", []
{
    Rig r;                                              // a real engine writes as fast as it can
    std::atomic<bool> stop { false };
    std::atomic<int> torn { 0 }, good { 0 }, late { 0 };
    // a sine of one pitch: the cells read in a row have to fit together at every seam, and all belong to one time
    for (auto& s : r.s.sources) s.unison = 1;
    knob (r.s, target::source (0, target::pos), 100.0f);
    r.s.sources[0].on = true;
    r.s.sources[1].type = SourceType::granular;
    r.s.sources[1].on = true;
    r.on (81);
    r.play (0.5);
    const float w = 2.0f * std::cos ((float) (kTwoPi * hertz (81) / 48000.0));
    auto read = [&] (int length)
    {
        std::vector<SourceTap::Cell> c ((size_t) length);
        LiveSound picture (r.tap(), 0, LiveSound::cycles | LiveSound::partials | LiveSound::grains);
        std::array<SoundingGrain, 64> g;
        while (! stop.load())
        {
            const auto end = r.tap().getWritten();
            if (! r.tap().read (0, end - (std::uint64_t) length, length, c.data())) { ++late; continue; }
            bool whole = true;
            for (size_t i = 2; i < c.size() * 32; ++i)
            {
                auto x = [&c] (size_t k) { return c[k / 32].sound[k % 32]; };
                whole = whole && std::abs (x (i) - w * x (i - 1) + x (i - 2)) < 0.002f;
            }
            whole ? ++good : ++torn;
            picture.update (0.01);
            if (const int n = r.tap().readGrains (1, g.data()); n > 0)
                for (int i = 0; i < n; ++i) if (! (g[(size_t) i].seconds > 0.0f && g[(size_t) i].place >= 0.0f && g[(size_t) i].place <= 1.0f)) ++torn;
        }
    };
    std::thread a ([&] { read (8); }), b ([&] { read (500); });
    std::vector<float> left (480), right (480);
    const juce::MidiBuffer none;
    const auto until = juce::Time::getMillisecondCounterHiRes() + 1500.0;
    while (juce::Time::getMillisecondCounterHiRes() < until) r.engine.process (left.data(), right.data(), 480, none, r.s, { 120.0, 0.0, false });
    stop = true;
    a.join();
    b.join();
    check (torn == 0 && good > 100, juce::String (good.load()) + " reads in one piece, " + juce::String (torn.load()) + " torn, " + juce::String (late.load()) + " too late and known to be");
    std::cout << "  " << good.load() << " reads in one piece, " << torn.load() << " torn, " << late.load() << " noticed that they were overtaken" << std::endl;
});

static test::Suite liveCost ("live: what it costs", []
{
    auto heavy = [] (Rig& r)
    {
        r.s.voice.factor = 2;
        r.s.voice.voices = 8;
        for (auto& f : r.s.filters) f.on = true;
        const SourceType types[] = { SourceType::wavetable, SourceType::spectral, SourceType::granular, SourceType::wavetable };
        for (size_t i = 0; i < 4; ++i) { r.s.sources[i].on = true; r.s.sources[i].type = types[i]; r.s.sources[i].unison = 5; r.s.sources[i].grains = 24; knob (r.s, target::source ((int) i, target::detune), 30.0f); }
        for (int n : { 45, 52, 57, 60, 64, 67, 71, 74 }) r.on (n);
        r.play (0.2, 512);
    };
    double ms[2] { 1.0e9, 1.0e9 }, spent[2] { 1.0e30, 1.0e30 }, instructions[2] {};
    for (int turn = 0; turn < 6; ++turn)
    {
        const bool looks = turn % 2 == 1;
        Rig r (48000.0, looks);
        heavy (r);
        r.left.assign (512, 0.0f);
        r.right = r.left;
        r.midi.clear();
        const auto start = used();
        const double before = test::threadMs();
        for (int k = 0; k < 200; ++k) r.engine.process (r.left.data(), r.right.data(), 512, r.midi, r.s, { 120.0, 0.0, false });
        ms[looks ? 1 : 0] = juce::jmin (ms[looks ? 1 : 0], test::threadMs() - before);
        const auto end = used();
        spent[looks ? 1 : 0] = juce::jmin (spent[looks ? 1 : 0], end.first - start.first);
        instructions[looks ? 1 : 0] = end.second - start.second;
    }
    const double seconds = 200.0 * 512.0 / 48000.0;
    std::cout << "  8 voices, 4 sources of 5: " << str (ms[0] / seconds * 0.1) << " % of a core without a window, " << str (ms[1] / seconds * 0.1) << " % with one";
    if (instructions[0] > 0.0) std::cout << "; per sample " << str (spent[0] / 102400.0, 0) << " and " << str (spent[1] / 102400.0, 0) << " cycles, " << str (instructions[0] / 102400.0, 0) << " and " << str (instructions[1] / 102400.0, 0) << " instructions (+" << str (100.0 * (instructions[1] / instructions[0] - 1.0)) << " %)";
    std::cout << std::endl;
    check (instructions[1] <= 1.05 * instructions[0], "the audio thread hardly notices the window");
    Rig r;
    heavy (r);
    for (auto [name, wishes] : { std::pair { "loudness alone", 0u }, { "cycles", (unsigned) LiveSound::cycles }, { "partials", (unsigned) LiveSound::partials }, { "cycles and partials", LiveSound::cycles | LiveSound::partials }, { "grains", (unsigned) LiveSound::grains } })
    {
        LiveSound picture (r.tap(), name[0] == 'g' ? 2 : 0, wishes);
        run (r, { &picture }, 0.2);
        double sum = 0.0;
        const int frames = 60;
        for (int k = 0; k < frames; ++k) { r.play (1.0 / 30.0, 512); const double t = test::threadMs(); picture.update (1.0 / 30.0); sum += test::threadMs() - t; }
        std::cout << "  " << name << ": " << str (1000.0 * sum / frames, 1) << " us a frame" << std::endl;
        check (sum / frames < 0.3, juce::String (name) + ": " + str (sum / frames, 3) + " ms a frame");
    }
});
