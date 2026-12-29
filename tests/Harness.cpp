#include "Harness.h"
#include <st_shell/testing/st_load.h>
#include <atomic>
#include <mutex>
#include <thread>
#if JUCE_MAC
 #include <filesystem>
 #include <unistd.h>
#endif

namespace test
{
namespace
{
    struct S { juce::String name; std::function<void()> run; };
    struct J { juce::String name; std::function<void (StSynthProcessor&)> setup; std::function<void (StSynthEditor&)> afterOpen; float scale; int ticks; bool silent; };
    std::vector<S>& suites() { static std::vector<S> v; return v; }
    std::vector<J>& shots()  { static std::vector<J> v; return v; }
    int passed = 0, failed = 0;
    juce::File shotDir;
    juce::String shotFilter;
    int part = 0, parts = 1;            // of the suites or pictures, for a copy that shares the work
}

void check (bool ok, const juce::String& what)
{
    if (ok) { ++passed; return; }
    ++failed;
    std::cout << "  FAILED: " << what << std::endl;
}
Suite::Suite (const char* name, std::function<void()> run) { suites().push_back ({ name, std::move (run) }); }
Shot::Shot (const char* name, std::function<void (StSynthProcessor&)> setup, std::function<void (StSynthEditor&)> afterOpen, float scale, int ticks, bool silent)
{
    shots().push_back ({ name, std::move (setup), std::move (afterOpen), scale, ticks, silent });
}
const ShotSetup* findShot (const juce::String& text)
{
    static ShotSetup found;
    const auto j = std::find_if (shots().begin(), shots().end(), [&text] (const J& x) { return x.name == text; });
    const auto k = j != shots().end() ? j : std::find_if (shots().begin(), shots().end(), [&text] (const J& x) { return x.name.contains (text); });
    if (k == shots().end()) return nullptr;
    found = { k->setup, k->afterOpen };
    return &found;
}
void set (StSynthProcessor& p, const juce::String& id, float v) { auto& prm = p.param (id); prm.setValueNotifyingHost (prm.convertTo0to1 (v)); }
float get (StSynthProcessor& p, const juce::String& id) { return p.apvts.getRawParameterValue (id)->load(); }
InitSynth::InitSynth()
{
    presets.loadPreset (0);
    apvts.getRawParameterValue (stsynth::ids::voice ("warmth"))->store (0.0f);       // behind the parameter's back: nothing to undo, nothing modified
}

void open (StSynthProcessor& p, double fs, int block, int channels)
{
    auto layout = p.getBusesLayout();
    layout.outputBuses.set (0, channels == 1 ? juce::AudioChannelSet::mono() : juce::AudioChannelSet::stereo());
    check (p.setBusesLayout (layout) && p.getTotalNumOutputChannels() == channels, "the layout is accepted");
    p.setRateAndBufferSizeDetails (fs, block);
    p.prepareToPlay (fs, block);
}
std::vector<float> play (StSynthProcessor& p, std::initializer_list<int> notes, double seconds, double held, float velocity, int block)
{
    std::vector<float> out;
    const double fs = p.getSampleRate();
    const auto total = (int64_t) (seconds * fs), off = (int64_t) (held * fs);
    juce::AudioBuffer<float> b (juce::jmax (1, p.getTotalNumOutputChannels()), block);
    for (int64_t at = 0; at < total; at += block)
    {
        juce::MidiBuffer midi;
        if (at == 0) for (int n : notes) midi.addEvent (juce::MidiMessage::noteOn (1, n, velocity), 0);
        if (off >= at && off < at + block) for (int n : notes) midi.addEvent (juce::MidiMessage::noteOff (1, n), (int) (off - at));
        p.processBlock (b, midi);
        out.insert (out.end(), b.getReadPointer (0), b.getReadPointer (0) + block);
    }
    return out;
}

float peak (const std::vector<float>& x) { float m = 0.0f; for (float v : x) m = juce::jmax (m, std::abs (v)); return m; }
float largestStep (const std::vector<float>& x, size_t from, size_t to) { float m = 0.0f; for (size_t i = from + 1; i < juce::jmin (to, x.size()); ++i) m = juce::jmax (m, std::abs (x[i] - x[i - 1])); return m; }
bool allFinite (const std::vector<float>& x) { return std::all_of (x.begin(), x.end(), [] (float v) { return std::isfinite (v); }); }
void writeWav (const juce::File& file, const std::vector<float>& l, const std::vector<float>& r, double fs)
{
    juce::AudioBuffer<float> b (2, (int) l.size());
    b.copyFrom (0, 0, l.data(), (int) l.size());
    b.copyFrom (1, 0, r.size() == l.size() ? r.data() : l.data(), (int) l.size());
    file.deleteFile();
    std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::FileOutputStream> (file);
    if (auto writer = juce::WavAudioFormat().createWriterFor (stream, juce::AudioFormatWriterOptions().withSampleRate (fs).withNumChannels (2).withBitsPerSample (24)))
        writer->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}

float rmsDb (const std::vector<float>& x, size_t from, size_t to)
{
    to = juce::jmin (to, x.size());
    double sum = 0.0;
    for (size_t i = from; i < to; ++i) sum += (double) x[i] * x[i];
    return to > from ? (float) (10.0 * std::log10 (sum / (double) (to - from) + 1.0e-20)) : -200.0f;
}
float toneDb (const std::vector<float>& x, double hz, double fs, size_t from)
{
    std::complex<double> sum;
    double weights = 0.0;
    const size_t n = x.size() - from;
    for (size_t i = 0; i < n; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * (double) i / (double) n);
        sum += w * (double) x[from + i] * std::polar (1.0, -juce::MathConstants<double>::twoPi * hz * (double) i / fs);
        weights += w;
    }
    return (float) (20.0 * std::log10 (2.0 * std::abs (sum) / weights + 1.0e-12));
}
float bandDb (const std::vector<float>& x, double lo, double hi, double fs, size_t from)
{
    constexpr int order = 15, size = 1 << order;
    static const juce::dsp::FFT fft (order);                    // (its tables take longer than the transform)
    std::vector<float> d ((size_t) (2 * size), 0.0f);
    for (int i = 0; i < size && from + (size_t) i < x.size(); ++i)
        d[(size_t) i] = x[from + (size_t) i] * (float) (0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * i / size));
    fft.performFrequencyOnlyForwardTransform (d.data());
    double sum = 0.0;
    for (int k = juce::jmax (1, (int) (lo * size / fs)); k <= juce::jmin (size / 2, (int) (hi * size / fs)); ++k) sum += (double) d[(size_t) k] * d[(size_t) k];
    return (float) (10.0 * std::log10 (sum * 16.0 / 3.0 / ((double) size * size) + 1.0e-20));
}
double threadMs()
{
    static const double slack = st::paintTimeSlack();           // every limit is one for a computer people work on
    [[maybe_unused]] static const double first = st::cputime::thread();     // on Windows the clock measures itself for 80 ms: not part of what is timed
    return 1000.0 * st::cputime::thread() / slack;
}

double millionInstructions() { return 1.0e-6 * st::cputime::instructions(); }

//==============================================================================
namespace
{
    struct Snapshots : juce::Timer
    {
        std::unique_ptr<StSynthProcessor> p;
        std::unique_ptr<juce::AudioProcessorEditor> ed;
        size_t index = 0;
        int ticks = 0;
        bool opened = false;

        void render (int blocks)
        {
            juce::AudioBuffer<float> b (2, 512);
            juce::MidiBuffer none;
            for (int i = 0; i < blocks; ++i) p->processBlock (b, none);
        }
        void timerCallback() override
        {
            auto& jobs = shots();
            while (ed == nullptr && index < jobs.size() && ((int) index % parts != part || (shotFilter.isNotEmpty() && ! jobs[index].name.contains (shotFilter)))) ++index;
            if (index >= jobs.size()) { stopTimer(); juce::JUCEApplicationBase::quit(); return; }
            auto& j = jobs[index];
            if (ed == nullptr)
            {
                p = std::make_unique<InitSynth>();
                open (*p);
                if (j.setup) j.setup (*p);
                if (! j.silent) for (int n : { 57, 64, 72, 79 }) p->playNote (n, 0.8f, true);
                render (20);
                ed.reset (p->createEditor());
                ed->setSize (juce::roundToInt ((float) StSynthEditor::designWidth * j.scale), juce::roundToInt ((float) StSynthEditor::designHeight * j.scale));
                ticks = 0;
                opened = false;
            }
            render (2);
            if (! opened && ticks > 6) { if (j.afterOpen) j.afterOpen (dynamic_cast<StSynthEditor&> (*ed)); opened = true; }
            if (++ticks > j.ticks - 5 && ticks <= j.ticks) ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
            if (ticks > j.ticks)
            {
                auto file = shotDir.getChildFile (j.name + ".png");
                file.deleteFile();
                juce::FileOutputStream out (file);
                juce::PNGImageFormat().writeImageToStream (ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f), out);
                std::cout << "wrote " << file.getFullPathName() << std::endl;
                ed.reset();
                p.reset();
                ++index;
            }
        }
    };
    struct SnapshotApp : juce::JUCEApplicationBase
    {
        std::unique_ptr<Snapshots> s;
        const juce::String getApplicationName() override { return "StSynthSnapshots"; }
        const juce::String getApplicationVersion() override { return "1"; }
        bool moreThanOneInstanceAllowed() override { return true; }
        void initialise (const juce::String&) override { shotDir.createDirectory(); s = std::make_unique<Snapshots>(); s->startTimer (8); }
        void shutdown() override { s.reset(); }
        void anotherInstanceStarted (const juce::String&) override {}
        void systemRequestedQuit() override { quit(); }
        void suspended() override {}
        void resumed() override {}
        void unhandledException (const std::exception*, const juce::String&, int) override {}
    };
    juce::JUCEApplicationBase* createApp() { return new SnapshotApp(); }
}
/** Shares work out among as many copies of this program as run at the same time; they have a message thread each. A copy is given `args`
    and --part k/n; `done` gets the text it printed, one after the other. */
static void shareOut (int copies, int shares, const juce::StringArray& args, const std::function<void (int share, const juce::String& said)>& done)
{
    std::atomic<int> next { 0 };
    std::mutex oneAtATime;
    auto work = [&]
    {
        for (int k = next++; k < shares; k = next++)
        {
            juce::StringArray line { juce::File::getSpecialLocation (juce::File::currentExecutableFile).getFullPathName() };
            line.addArray (args);
            line.addArray ({ "--part", juce::String (k) + "/" + juce::String (shares) });
            // JUCE closes a copy's pipe twice: if another one were started in between, the second time would hit its pipe
            auto copy = std::make_unique<juce::ChildProcess>();
            const bool started = [&] { const std::lock_guard<std::mutex> lock (oneAtATime); return copy->start (line); }();
            const auto said = started ? copy->readAllProcessOutput() : juce::String();
            const std::lock_guard<std::mutex> lock (oneAtATime);
            copy.reset();
            done (k, said);
        }
    };
    std::vector<std::thread> threads;
    for (int i = 0; i < copies; ++i) threads.emplace_back (work);
    for (auto& t : threads) t.join();
}
static int runInParts (int copies)
{
    const int shares = juce::jmin (4 * copies, (int) suites().size());
    int ran = 0;
    shareOut (copies, shares, {}, [&] (int share, const juce::String& said)
    {
        // "ALL PASSED (3 suites, 120 checks, 0 failures)"; one that has crashed does not get as far as that
        const auto end = said.trimEnd().fromLastOccurrenceOf ("\n", false, false);
        const auto numbers = juce::StringArray::fromTokens (end.fromFirstOccurrenceOf ("(", false, false), " ", "");
        std::cout << said.upToLastOccurrenceOf (end, false, false);
        if (numbers.size() == 6) { ran += numbers[0].getIntValue(); passed += numbers[2].getIntValue(); failed += numbers[4].getIntValue(); }
        else { ++failed; std::cout << end << "\n  FAILED: part " << share << " of " << shares << " ended early, in the last suite named above" << std::endl; }
    });
    return ran;
}
/** 0 if every picture was taken. */
static int takeInParts (int copies, const juce::String& dir)
{
    int taken = 0;
    shareOut (copies, juce::jmin (4 * copies, (int) shots().size()), { "--snapshot", dir }, [&] (int, const juce::String& said)
    {
        std::cout << said << std::flush;
        for (auto& l : juce::StringArray::fromLines (said)) taken += l.startsWith ("wrote ") ? 1 : 0;
    });
    std::cout << taken << " of " << shots().size() << " pictures" << std::endl;
    return taken == (int) shots().size() ? 0 : 1;
}
void pumpUntilReady (StSynthProcessor& p) { for (int i = 0; i < 200 && ! p.library.isReady(); ++i) st::pumpMessages (0.02); }

static int run (int argc, char** argv)
{
    const juce::StringArray args (argv + 1, argc - 1);
    auto value = [&args] (const char* key) { const int i = args.indexOf (key); return i >= 0 && i + 1 < args.size() ? args[i + 1] : juce::String(); };
    if (args.contains ("--list")) { for (auto& s : suites()) std::cout << s.name << "\n"; return 0; }
    const int copies = juce::jmax (1, value ("--jobs").isNotEmpty() ? value ("--jobs").getIntValue() : juce::SystemStats::getNumCpus() * 3 / 4);
    if (const auto p = juce::StringArray::fromTokens (value ("--part"), "/", ""); p.size() == 2) { part = p[0].getIntValue(); parts = juce::jmax (1, p[1].getIntValue()); }
    const bool share = copies > 1 && ! args.contains ("--part");
    if (args.contains ("--snapshot"))
    {
        shotDir = juce::File::getCurrentWorkingDirectory().getChildFile (value ("--snapshot"));
        shotFilter = value ("--shot");
        if (share && shotFilter.isEmpty()) return takeInParts (copies, value ("--snapshot"));
        juce::JUCEApplicationBase::createInstance = &createApp;
        return st::runTestApp (argc, argv);
    }
    juce::ScopedJuceInitialiser_GUI gui;
    if (args.contains ("--render")) { audition (juce::File::getCurrentWorkingDirectory().getChildFile (value ("--render")), value ("--preset"), juce::StringArray::fromTokens (value ("--set"), ",", "")); return 0; }
    if (args.contains ("--film")) return film (juce::File::getCurrentWorkingDirectory().getChildFile (value ("--film")), args);
    if (args.contains ("--load")) { test::InitSynth p; return st::runLoadTool (p, args); }
    const auto only = juce::StringArray::fromTokens (value ("--only"), ",", "");
    int ran = 0, index = 0;
    if (only.isEmpty() && share) ran = runInParts (copies);
    else for (auto& s : suites())
    {
        bool wanted = only.isEmpty() && index++ % parts == part;
        for (auto& o : only) wanted = wanted || s.name.containsIgnoreCase (o);
        if (! wanted) continue;
        ++ran;
        const int f0 = failed, p0 = passed;
        std::cout << s.name << std::endl;
        s.run();
        std::cout << "  " << (failed == f0 ? "ok" : "FAILED") << " (" << (passed - p0) << " passed, " << (failed - f0) << " failed)" << std::endl;
    }
    std::cout << (failed == 0 && ran > 0 ? "ALL PASSED" : "FAILED") << " (" << ran << " suites, " << passed << " checks, " << failed << " failures)" << std::endl;
    return failed == 0 && ran > 0 ? 0 : 1;
}
}

int main (int argc, char** argv)
{
   #if JUCE_MAC
    // presets and shared settings live in the home folder: the tests get one of their own
    const auto home = std::filesystem::temp_directory_path() / ("st-synth-tests-" + std::to_string (getpid()));
    std::filesystem::create_directories (home / "Library");
    setenv ("CFFIXED_USER_HOME", home.c_str(), 1);
    const int result = test::run (argc, argv);
    std::error_code ignored;
    std::filesystem::remove_all (home, ignored);
    return result;
   #else
    return test::run (argc, argv);
   #endif
}
