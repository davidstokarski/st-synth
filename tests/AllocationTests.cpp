#include "Harness.h"
#include <cstdlib>
#include <new>

// Counts what a thread allocates while it is told to: the audio thread must not allocate anything.
#if JUCE_MAC
#include <pthread.h>
// The system's allocator reports every malloc, realloc and free here: JUCE's own containers do not go through operator new. (Nothing
// thread_local may be touched in there: its first use on a thread allocates.)
extern "C" void (*malloc_logger) (std::uint32_t, std::uintptr_t, std::uintptr_t, std::uintptr_t, std::uintptr_t, std::uint32_t);
namespace
{
    std::atomic<pthread_t> counted { nullptr };
    std::atomic<int> allocations { 0 };
    void countOne (std::uint32_t, std::uintptr_t, std::uintptr_t, std::uintptr_t, std::uintptr_t, std::uint32_t) { if (pthread_equal (counted.load(), pthread_self())) ++allocations; }
}
void test::startCounting() { allocations = 0; malloc_logger = &countOne; counted = pthread_self(); }
int test::stopCounting() { counted = nullptr; malloc_logger = nullptr; return allocations; }
constexpr bool everyMalloc = true;
void* operator new (std::size_t n) { if (void* p = std::malloc (n > 0 ? n : 1)) return p; throw std::bad_alloc(); }
#else
namespace { thread_local bool counting = false; thread_local int allocations = 0; }
void test::startCounting() { allocations = 0; counting = true; }
int test::stopCounting() { counting = false; return allocations; }
constexpr bool everyMalloc = false;
void* operator new (std::size_t n) { if (counting) ++allocations; if (void* p = std::malloc (n > 0 ? n : 1)) return p; throw std::bad_alloc(); }
#endif
void* operator new[] (std::size_t n) { return operator new (n); }
void operator delete (void* p) noexcept { std::free (p); }
void operator delete[] (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }
void operator delete[] (void* p, std::size_t) noexcept { std::free (p); }

using namespace stsynth;

static test::Suite noAllocations ("the audio thread allocates nothing", []
{
    {
        volatile int keep = 0;
        test::startCounting();
        for (volatile int size = 100; size > 98; size = size - 1) { juce::HeapBlock<char> a ((size_t) size); a[0] = 1; std::vector<char> b ((size_t) size); b[0] = a[0]; keep = keep + b[0]; }
        test::check (test::stopCounting() >= (everyMalloc ? 4 : 2), "the counter counts");
    }
    struct Head : juce::AudioPlayHead
    {
        double bpm = 120.0, beat = 0.0; bool playing = true;
        juce::Optional<PositionInfo> getPosition() const override { PositionInfo i; i.setBpm (bpm); i.setPpqPosition (beat); i.setIsPlaying (playing); return i; }
    } head;
    for (double fs : { 48000.0, 96000.0 })
    {
        test::InitSynth p;
        p.setPlayHead (&head);
        test::open (p, fs, 512);
        juce::AudioBuffer<float> all (2, 1500);
        juce::Random rng (fs > 50000.0 ? 4 : 3);
        const auto& parameters = p.getParameters();
        const juce::StringArray names[] = { factory::tableNames(), factory::spectrumNames(), factory::sampleNames() };
        auto turn = [&p] (const juce::String& id, float v) { auto& a = p.param (id); a.setValueNotifyingHost (a.convertTo0to1 (v)); };
        auto edit = [&]         // what the window does meanwhile
        {
            const int s = rng.nextInt (kNumSources);
            switch (rng.nextInt (12))
            {
                case 0: { std::array<int, kNumFx> o { 0, 1, 2, 3, 4, 5, 6, 7 }; for (int i = kNumFx; --i > 0;) std::swap (o[(size_t) i], o[(size_t) rng.nextInt (i + 1)]); p.patch.setFxOrder (o); break; }
                case 1: case 2: case 3: p.patch.setRoute ({ rng.nextInt (kNumModSources), rng.nextInt (target::count), rng.nextFloat() * 2.0f - 1.0f, rng.nextBool(), true }); break;
                case 4: p.patch.removeRoutesFrom (rng.nextInt (kNumModSources)); break;
                case 5: { Shape a; a.count = 2 + rng.nextInt (kMaxShapePoints - 1); for (int i = 0; i < a.count; ++i) a.points[(size_t) i] = { (float) i / (float) (a.count - 1), rng.nextFloat(), rng.nextFloat() * 2.0f - 1.0f }; p.patch.setShape (rng.nextInt (kNumLfos), a); break; }
                case 6: { PathData a; a.count = 1 + rng.nextInt (kMaxPathPoints); for (int i = 0; i < a.count; ++i) a.points[(size_t) i] = { rng.nextFloat(), rng.nextFloat() }; p.patch.setPath (a); break; }
                case 7: { std::vector<Chord> a; for (int i = rng.nextInt (kMaxChords + 1); i > 0; --i) a.push_back ({ rng.nextInt (12), rng.nextInt (12), (std::uint16_t) rng.nextInt (4096) }); p.patch.setChords (a); break; }
                case 8: { Clip a; a.bars = 1 << rng.nextInt (4); a.count = rng.nextInt (kMaxClipNotes + 1); for (int i = 0; i < a.count; ++i) a.notes[(size_t) i] = { (float) (4 * a.bars * i) / (float) a.count, 0.1f + rng.nextFloat(), 40 + rng.nextInt (40), rng.nextFloat() }; p.patch.setClip (rng.nextInt (kNumClips), a); break; }
                case 9: case 10: { const auto type = (SourceType) rng.nextInt (4); const auto& n = names[juce::jmin (2, (int) type)]; p.library.choose (s, type, "factory:" + n[rng.nextInt (n.size())]); break; }
                default: turn (ids::source (s, rng.nextBool() ? "w1t" : "w2t"), (float) rng.nextInt ((int) Warp::count)); turn (ids::source (s, "on"), 1.0f); break;
            }
        };
        int blocks = 0, voices = 0;
        juce::int64 now = 0;
        std::array<bool, kNumFx> fxHeard {};
        std::array<bool, 4> typesHeard {};
        float loudest = 0.0f;
        bool finite = true;
        juce::StringArray guilty;
        for (int k = 0; k < 1500; ++k)
        {
            if (k % 300 == 299) p.presets.loadPreset (k % 600 == 299 ? 1 : 0);
            for (int i = 0; i < 3; ++i) parameters[rng.nextInt (parameters.size())]->setValueNotifyingHost (rng.nextInt (8) == 0 ? (float) rng.nextInt (2) : rng.nextFloat());
            edit();
            if (k % 40 == 39) st::pumpMessages (0.001);
            if (k % 40 == 0)                                            // or half the time nothing would sound
            {
                turn (ids::env (0, "a"), 2.0f); turn (ids::env (0, "s"), 80.0f); turn (ids::outGain, -6.0f); turn (ids::voice ("voices"), (float) (4 + rng.nextInt (6)));
                for (int s = 0; s < kNumSources; ++s) turn (ids::source (s, "unison"), (float) (1 + rng.nextInt (4)));
                turn (ids::arp ("on"), (float) rng.nextInt (2)); turn (ids::clipOn, (float) rng.nextInt (2)); turn (ids::chord ("one"), (float) rng.nextInt (2)); turn (ids::blend ("on"), (float) rng.nextInt (2));
            }
            const int n = rng.nextInt (20) == 0 ? 513 + rng.nextInt (900) : rng.nextInt (8) == 0 ? 1 + rng.nextInt (8) : 512;
            juce::MidiBuffer midi;
            midi.ensureSize (1024);
            if (k % 3 == 0) midi.addEvent (juce::MidiMessage::noteOn (1, 36 + rng.nextInt (48), 0.7f), rng.nextInt (n));
            if (k % 4 == 0) midi.addEvent (juce::MidiMessage::noteOff (1, 36 + rng.nextInt (48)), rng.nextInt (n));
            if (k % 50 == 0) midi.addEvent (juce::MidiMessage::allNotesOff (1), 0);
            if (k % 7 == 0) midi.addEvent (juce::MidiMessage::pitchWheel (1, rng.nextInt (16384)), rng.nextInt (n));
            if (k % 11 == 0) midi.addEvent (juce::MidiMessage::controllerEvent (1, rng.nextBool() ? 1 : 64, rng.nextInt (128)), rng.nextInt (n));
            if (rng.nextInt (60) == 0) head.bpm = 40.0 + 200.0 * rng.nextDouble();
            head.playing = rng.nextInt (10) > 0;
            head.beat = rng.nextInt (100) == 0 ? 64.0 * rng.nextDouble() : (double) now * head.bpm / (60.0 * fs);
            juce::AudioBuffer<float> b (all.getArrayOfWritePointers(), 2, n);
            // a host automates from the audio thread, just before the block: whoever listens works there as well
            static constexpr const char* automated[] = { "quality", "voices", "drift" };
            auto& moved = p.param (ids::voice (automated[k % 3]));
            const float target = rng.nextFloat();
            test::startCounting();
            moved.setValue (target);
            moved.sendValueChangedMessageToListeners (target);
            p.processBlock (b, midi);
            if (const int made = test::stopCounting(); made > 0) { blocks += 1; guilty.add (juce::String (k) + " (" + juce::String (made) + ")"); }
            now += n;
            for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i) { const float x = b.getSample (c, i); finite = finite && std::isfinite (x); loudest = juce::jmax (loudest, std::abs (x)); }
            voices = juce::jmax (voices, p.engine.feedback.numSounding.load());
            for (size_t f = 0; f < fxHeard.size(); ++f) fxHeard[f] = fxHeard[f] || p.engine.getFxLevels()[f].load() > 0.001f;
            for (int s = 0; s < kNumSources; ++s) if (p.engine.feedback.sourceLevel[(size_t) s].load() > 0.001f) typesHeard[(size_t) p.getChoice (ids::source (s, "type"))] = true;
        }
        const auto at = juce::String (fs, 0) + " Hz: ";
        test::check (blocks == 0, at + "allocations in " + juce::String (blocks) + " blocks: " + guilty.joinIntoString (", ").substring (0, 200));
        test::check (finite && p.engine.feedback.restarts.load() == 0, at + "nothing is infinite, inside or outside (" + juce::String (p.engine.feedback.restarts.load()) + " restarts)");
        test::check (loudest <= 4.01f, at + "peak " + juce::String (loudest));
        test::check (std::all_of (fxHeard.begin(), fxHeard.end(), [] (bool h) { return h; }) && std::all_of (typesHeard.begin(), typesHeard.end(), [] (bool h) { return h; }) && voices >= 4, at + "all of it was at work");
        p.setPlayHead (nullptr);
    }
});
