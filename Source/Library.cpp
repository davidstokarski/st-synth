#include "Library.h"
#include <condition_variable>
#include <future>
#include <map>
#include <mutex>

namespace stsynth
{
namespace convert { int noteOf (const juce::AudioBuffer<float>&, double sampleRate); }     // Content.cpp

namespace
{
const juce::String factoryPrefix = "factory:", drawnPrefix = "drawn:";
constexpr double kMostSeconds = 60.0, lowestRate = 1000.0, highestRate = 1.0e6;         // of a file
constexpr int kMostFrames = 60 * 192000;        // so that a header that lies cannot ask for more memory than a long file at 192 kHz needs

enum Kind { tableKind, spectrumKind, sampleKind, numKinds };
Kind kindOf (SourceType t) noexcept { return t == SourceType::wavetable ? tableKind : t == SourceType::spectral ? spectrumKind : sampleKind; }
juce::String& textOf (SourceContent& c, Kind k) noexcept { return k == tableKind ? c.table : k == spectrumKind ? c.spectrum : c.sample; }
juce::StringArray factoryNames (Kind k) { return k == tableKind ? factory::tableNames() : k == spectrumKind ? factory::spectrumNames() : factory::sampleNames(); }
/** Drawn is only what has harmonics; anywhere else the word means nothing. */
bool isDrawn (const juce::String& r, Kind k)  { return k != sampleKind && r.startsWith (drawnPrefix); }
bool isBuiltIn (const juce::String& r, Kind k) { return r.isEmpty() || r.startsWith (factoryPrefix) || isDrawn (r, k); }
juce::String factoryName (const juce::String& r) { return r.fromFirstOccurrenceOf (factoryPrefix, false, false); }
/** A path from another system is none here, and juce::File must not see it. */
juce::File fileOf (const juce::String& r) { return juce::File::isAbsolutePath (r) ? juce::File (r) : juce::File(); }
juce::String shortName (const juce::String& r) { return r.substring (juce::jmax (r.lastIndexOfChar ('/'), r.lastIndexOfChar ('\\')) + 1); }

/** One of the three, by kind. */
struct Piece
{
    std::shared_ptr<const Wavetable> table;
    std::shared_ptr<const Spectrum> spectrum;
    std::shared_ptr<const SampleData> sample;

    void putInto (SourceData& d, Kind k) const { if (k == tableKind) d.table = table; else if (k == spectrumKind) d.spectrum = spectrum; else d.sample = sample; }
};
Piece builtIn (const juce::String& r, Kind k)
{
    Piece p;
    const auto text = isDrawn (r, k) ? r.fromFirstOccurrenceOf (drawnPrefix, false, false) : factoryName (r);
    if (k == tableKind) p.table = isDrawn (r, k) ? convert::tableFromHarmonics (text) : factory::table (text);
    else if (k == spectrumKind) p.spectrum = isDrawn (r, k) ? convert::spectrumFromHarmonics (text) : factory::spectrum (text);
    else p.sample = factory::sample (text);
    return p;
}

/** What has been made of a file, for all instances: kept only as long as some of them plays it. */
struct FileShelf
{
    struct Entry
    {
        std::mutex lock;                        // held while it is read, so that nobody reads it twice
        juce::int64 changed = 0, size = 0;
        std::weak_ptr<const Wavetable> table;
        std::weak_ptr<const Spectrum> spectrum;
        std::weak_ptr<const SampleData> sample;
    };
    static std::shared_ptr<Entry> of (const juce::String& path)
    {
        static std::mutex lock;
        static std::map<juce::String, std::shared_ptr<Entry>> all;
        const std::lock_guard<std::mutex> hold (lock);
        std::erase_if (all, [] (const auto& e) { return e.second.use_count() == 1 && e.second->sample.expired() && e.second->table.expired() && e.second->spectrum.expired(); });
        auto& e = all[path];
        if (e == nullptr) e = std::make_shared<Entry>();
        return e;
    }
};

template <typename Stop> std::shared_ptr<const SampleData> decode (const juce::File& file, Stop&& stop)
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    const std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    if (reader == nullptr || ! (reader->sampleRate >= lowestRate && reader->sampleRate <= highestRate) || reader->lengthInSamples <= 0 || reader->numChannels == 0) return {};
    const int n = (int) juce::jmin ((juce::int64) (kMostSeconds * reader->sampleRate), reader->lengthInSamples, (juce::int64) kMostFrames), channels = juce::jmin (2, (int) reader->numChannels);
    auto s = std::make_shared<SampleData>();
    s->name = file.getFileName();
    s->sampleRate = reader->sampleRate;
    s->audio.setSize (channels, n);
    for (int at = 0; at < n; at += 65536)
        if (stop() || ! reader->read (&s->audio, at, juce::jmin (65536, n - at), at, true, channels > 1)) return {};

    // Damaged float files hold anything. Whole numbers of 32 bits kept as floats are the largest values anybody means: what is beyond
    // them goes no higher than the rest does, and whole numbers are brought to a peak of 1.
    constexpr float meant = 1.0e10f;
    float most = 0.0f;
    for (int c = 0; c < channels; ++c)
    {
        const float* d = s->audio.getReadPointer (c);
        for (int i = 0; i < n; ++i) if (std::abs (d[i]) <= meant) most = juce::jmax (most, std::abs (d[i]));
    }
    if (most <= 0.0f) most = 1.0f;
    const float gain = most > 100.0f ? 1.0f / most : 1.0f;
    for (int c = 0; c < channels; ++c)
    {
        float* d = s->audio.getWritePointer (c);
        for (int i = 0; i < n; ++i) d[i] = std::isfinite (d[i]) ? gain * juce::jlimit (-most, most, d[i]) : 0.0f;
    }
    bool same = channels == 2;
    for (int i = 0; i < n && same; ++i) same = juce::exactlyEqual (s->audio.getSample (0, i), s->audio.getSample (1, i));
    if (same) s->audio.setSize (1, n, true);                    // mono in two channels: half the work for the voices

    const auto told = reader->metadataValues.getValue ("MidiUnityNote", {});
    const int note = told.isNotEmpty() ? told.getIntValue() : convert::noteOf (s->audio, s->sampleRate);
    s->root = juce::isPositiveAndBelow (note, 128) ? note : 60;
    s->measure();
    return s;
}

/** The kinds asked for, or a problem to show. */
template <typename Stop> Piece loadFile (const juce::String& path, const std::array<bool, numKinds>& wanted, juce::String& problem, Stop&& stop)
{
    Piece p;
    const auto file = fileOf (path);
    if (! file.existsAsFile()) { problem = shortName (path) + " was not found"; return p; }
    const auto entry = FileShelf::of (path);
    const std::lock_guard<std::mutex> hold (entry->lock);
    const auto changed = file.getLastModificationTime().toMilliseconds(), size = file.getSize();
    if (changed != entry->changed || size != entry->size) { entry->table.reset(); entry->spectrum.reset(); entry->sample.reset(); entry->changed = changed; entry->size = size; }

    p.table = entry->table.lock();
    p.spectrum = entry->spectrum.lock();
    p.sample = entry->sample.lock();
    const bool needsTable = wanted[tableKind] && p.table == nullptr, needsSpectrum = wanted[spectrumKind] && p.spectrum == nullptr;
    if (p.sample == nullptr && (wanted[sampleKind] || needsTable || needsSpectrum))
    {
        p.sample = decode (file, stop);
        if (p.sample == nullptr) { problem = file.getFileName() + " could not be read"; return {}; }
        entry->sample = p.sample;
    }
    if (needsTable && ! stop()) entry->table = p.table = convert::tableFromAudio (file.getFileName(), p.sample->audio, p.sample->sampleRate);
    if (needsSpectrum && ! stop()) entry->spectrum = p.spectrum = convert::spectrumFromAudio (file.getFileName(), p.sample->audio, p.sample->sampleRate);
    return p;
}
}

//==============================================================================
struct Library::State
{
    struct Wish { juce::String reference, problem; bool started = false, pending = false; };       // pending: a file that has not arrived
    /** A set on its way to the audio thread, with it, or back from it. */
    struct Parcel { ContentSet set; Parcel* next = nullptr; int rest = 0; };

    std::mutex loading;                         // one load() at a time: when it returns, what it was asked for is there
    std::mutex lock;                            // the members down to `seen`; never held for long
    std::condition_variable arrived;
    std::array<std::array<Wish, numKinds>, kNumSources> wishes;
    ContentSet now;
    int busy = 0;
    std::vector<std::unique_ptr<Parcel>> retired;
    std::uint32_t takesSeen = 0;

    std::array<SourceContent, kNumSources> seen;                // what the patch named when it was last asked (message thread)

    std::atomic<bool> ready { true };
    std::atomic<Parcel*> incoming { nullptr }, returned { nullptr };
    std::atomic<std::uint32_t> takes { 0 };
    Parcel* playing = nullptr;                                  // audio thread

    ~State()
    {
        delete incoming.load();
        delete playing;
        for (auto* p = returned.load(); p != nullptr;) { auto* next = p->next; delete p; p = next; }
    }
    bool allThere() const
    {
        if (busy > 0) return false;
        for (auto& source : wishes) for (auto& w : source) if (w.pending) return false;
        return true;
    }
    /** With `lock` held. */
    void publish()
    {
        auto p = std::make_unique<Parcel>();
        p->set = now;
        delete incoming.exchange (p.release(), std::memory_order_acq_rel);      // one that was never taken
    }
    void settle()
    {
        ready.store (allThere(), std::memory_order_release);
        arrived.notify_all();
    }
};

Library::Library (Patch& p) : juce::Thread ("ST Synth content"), state (std::make_unique<State>()), patch (p)
{
    for (int s = 0; s < kNumSources; ++s) state->seen[(size_t) s] = patch.getContent (s);
    load (state->seen, false);
    patch.addChangeListener (this);
    patch.onStateArrived = [this] (const juce::ValueTree& t) { refresh (t); };
}

Library::~Library()
{
    patch.onStateArrived = nullptr;
    patch.removeChangeListener (this);
    stopThread (30000);                         // it looks for this between two pieces of a file
    stopTimer();                                // after it: it starts the timer
}

//==============================================================================
void Library::refresh (const juce::ValueTree& tree)
{
    std::array<SourceContent, kNumSources> c;
    for (int s = 0; s < kNumSources; ++s) c[(size_t) s] = Patch::readContent (tree, s);
    load (c, true);
}

void Library::followPatch()
{
    std::array<SourceContent, kNumSources> c;
    for (int s = 0; s < kNumSources; ++s) c[(size_t) s] = patch.getContent (s);
    if (c == state->seen) return;               // some other edit, or a session is here already that the patch does not know of yet
    state->seen = c;
    load (c, false);
}
void Library::changeListenerCallback (juce::ChangeBroadcaster*) { followPatch(); }

void Library::load (const std::array<SourceContent, kNumSources>& content, bool tryAgain)
{
    auto& st = *state;
    const std::lock_guard<std::mutex> one (st.loading);
    struct Job { int source; Kind kind; juce::String reference; Piece piece; };
    std::vector<Job> jobs;
    bool files = false;
    {
        const std::lock_guard<std::mutex> hold (st.lock);
        for (int s = 0; s < kNumSources; ++s)
            for (int k = 0; k < numKinds; ++k)
            {
                auto& w = st.wishes[(size_t) s][(size_t) k];
                auto c = content[(size_t) s];
                const auto reference = textOf (c, (Kind) k);
                if (w.started && w.reference == reference && ! (tryAgain && w.problem.isNotEmpty())) continue;
                w = { reference, {}, true, false };
                if (isBuiltIn (reference, (Kind) k)) { jobs.push_back ({ s, (Kind) k, reference, {} }); continue; }
                w.pending = files = true;
                Piece().putInto (st.now.sources[(size_t) s], (Kind) k);          // silence until it is here
            }
        if (jobs.empty() && ! files) return;
        ++st.busy;
        st.ready.store (false, std::memory_order_release);
    }

    // the first time, a few of them have to be calculated: side by side
    std::vector<std::future<void>> others;
    for (size_t i = 1; i < jobs.size(); ++i)
    {
        const auto same = std::find_if (jobs.begin(), jobs.begin() + (std::ptrdiff_t) i, [&] (auto& j) { return j.kind == jobs[i].kind && j.reference == jobs[i].reference; });
        if (same == jobs.begin() + (std::ptrdiff_t) i) others.push_back (std::async (std::launch::async, [&job = jobs[i]] { job.piece = builtIn (job.reference, job.kind); }));
    }
    if (! jobs.empty()) jobs[0].piece = builtIn (jobs[0].reference, jobs[0].kind);
    others.clear();                             // waits for them
    for (auto& j : jobs)
        for (auto& k : jobs)
            if (&k != &j && k.kind == j.kind && k.reference == j.reference && j.piece.table == nullptr && j.piece.spectrum == nullptr && j.piece.sample == nullptr) j.piece = k.piece;

    {
        const std::lock_guard<std::mutex> hold (st.lock);
        for (auto& j : jobs) j.piece.putInto (st.now.sources[(size_t) j.source], j.kind);
        --st.busy;
        st.publish();
        st.settle();
        startTimer (500);
    }
    if (files)
    {
        if (! isThreadRunning()) startThread();
        notify();
    }
    sendChangeMessage();
}

void Library::run()
{
    auto& st = *state;
    while (! threadShouldExit())
    {
        juce::String path;
        std::array<bool, numKinds> wanted {};
        {
            const std::lock_guard<std::mutex> hold (st.lock);
            for (auto& source : st.wishes)
                for (auto& w : source) if (path.isEmpty() && w.pending) path = w.reference;
            for (auto& source : st.wishes)
                for (size_t k = 0; k < numKinds; ++k) wanted[k] = wanted[k] || (source[k].pending && source[k].reference == path);
        }
        if (path.isEmpty()) { wait (-1); continue; }

        juce::String problem;
        Piece piece;
        try { piece = loadFile (path, wanted, problem, [this] { return threadShouldExit(); }); }
        catch (const std::exception&) { problem = shortName (path) + " could not be read"; }          // no memory, for one: nobody above this thread would catch it
        if (threadShouldExit()) return;
        {
            const std::lock_guard<std::mutex> hold (st.lock);
            for (size_t s = 0; s < kNumSources; ++s)
                for (size_t k = 0; k < numKinds; ++k)
                    if (auto& w = st.wishes[s][k]; wanted[k] && w.pending && w.reference == path)
                    {
                        piece.putInto (st.now.sources[s], (Kind) k);
                        w.problem = problem;
                        w.pending = false;
                    }
            st.publish();
            st.settle();
            startTimer (500);
        }
        sendChangeMessage();
    }
}

//==============================================================================
const ContentSet* Library::take() noexcept
{
    auto& st = *state;
    st.takes.fetch_add (1, std::memory_order_relaxed);
    if (st.incoming.load (std::memory_order_acquire) == nullptr) return nullptr;
    // the old one goes back first: the timer that frees it runs for as long as it sees one of the two
    if (auto* old = st.playing)
    {
        old->next = st.returned.load (std::memory_order_relaxed);
        while (! st.returned.compare_exchange_weak (old->next, old, std::memory_order_release, std::memory_order_relaxed)) {}
    }
    st.playing = st.incoming.exchange (nullptr, std::memory_order_acq_rel);     // only this thread empties it: there is one
    return &st.playing->set;
}

void Library::timerCallback()
{
    // Voices may still fade out of a set after its successor has come. It is freed when the audio thread has been seen at work
    // in several of these half seconds since; while the host is not calling, it stays.
    auto& st = *state;
    std::vector<std::unique_ptr<State::Parcel>> done;
    const std::lock_guard<std::mutex> hold (st.lock);
    const auto takes = st.takes.load (std::memory_order_relaxed);
    const bool working = takes != st.takesSeen;
    st.takesSeen = takes;
    if (working) for (auto& p : st.retired) ++p->rest;
    for (auto& p : st.retired) if (p->rest >= 4) done.push_back (std::move (p));
    std::erase (st.retired, nullptr);
    for (auto* p = st.returned.exchange (nullptr, std::memory_order_acquire); p != nullptr;) { auto* next = p->next; st.retired.emplace_back (p); p = next; }
    if (st.retired.empty() && st.incoming.load() == nullptr && st.returned.load() == nullptr) stopTimer();
}

bool Library::isReady() const noexcept { return state->ready.load (std::memory_order_acquire); }

bool Library::waitUntilReady (int milliseconds)
{
    // on the message thread the news of an edit may still be in its queue
    if (juce::MessageManager::existsAndIsCurrentThread()) followPatch();
    if (isReady()) return true;
    std::unique_lock<std::mutex> hold (state->lock);
    return state->arrived.wait_for (hold, std::chrono::milliseconds (juce::jmax (0, milliseconds)), [this] { return state->allThere(); });
}

//==============================================================================
SourceData Library::get (int source) const
{
    if (! juce::isPositiveAndBelow (source, kNumSources)) return {};
    const std::lock_guard<std::mutex> hold (state->lock);
    return state->now.sources[(size_t) source];
}

juce::String Library::referenceOf (const SourceContent& c, SourceType t) { auto copy = c; return textOf (copy, kindOf (t)); }

juce::String Library::describe (int source, SourceType type) const
{
    const auto r = referenceOf (patch.getContent (source), type);
    const auto k = kindOf (type);
    if (isDrawn (r, k)) return "Drawn";
    if (! isBuiltIn (r, k)) return shortName (r);
    const auto names = factoryNames (k);
    return names.contains (factoryName (r)) ? factoryName (r) : names[0];        // an unknown one plays the first
}

juce::String Library::getProblem (int source, SourceType type) const
{
    if (! juce::isPositiveAndBelow (source, kNumSources)) return {};
    const std::lock_guard<std::mutex> hold (state->lock);
    return state->wishes[(size_t) source][(size_t) kindOf (type)].problem;
}

void Library::choose (int source, SourceType type, const juce::String& reference)
{
    if (! juce::isPositiveAndBelow (source, kNumSources)) return;
    auto c = patch.getContent (source);
    auto& r = textOf (c, kindOf (type));
    if (r == reference) { load (state->seen, true); return; }        // a file that was missing may be back
    const auto kind = kindOf (type);
    const bool wasBuiltIn = isBuiltIn (r, kind), builtInNow = isBuiltIn (reference, kind);
    r = reference;
    patch.beginStep ("Choose sound");
    patch.setContent (source, c);
    // of a file it is only a guess, which the editor offers; but it does not get that of the built-in one before it
    if (kind == sampleKind && builtInNow) patch.setRoot (source, builtIn (reference, kind).sample->root);
    else if (kind == sampleKind && wasBuiltIn) patch.setRoot (source, 60);
    followPatch();
}

void Library::step (int source, SourceType type, int direction)
{
    if (! juce::isPositiveAndBelow (source, kNumSources) || direction == 0) return;
    const auto k = kindOf (type);
    const auto r = referenceOf (patch.getContent (source), type);
    const int by = direction > 0 ? 1 : -1;
    if (! isBuiltIn (r, k))
    {
        const auto file = fileOf (r);
        std::vector<juce::String> names;
        if (file != juce::File())
            for (const auto& e : juce::RangedDirectoryIterator (file.getParentDirectory(), false, "*", juce::File::findFiles))
                if (isAudioFile (e.getFile()) && ! e.getFile().getFileName().startsWithChar ('.')) names.push_back (e.getFile().getFileName());
        if (! names.empty())
        {
            auto before = [] (const juce::String& a, const juce::String& b) { const int c = a.compareNatural (b); return c != 0 ? c < 0 : a < b; };
            std::sort (names.begin(), names.end(), before);
            // one that is gone counts as standing between its neighbours
            const int n = (int) names.size(), at = (int) (std::lower_bound (names.begin(), names.end(), file.getFileName(), before) - names.begin());
            const bool there = at < n && names[(size_t) at] == file.getFileName();
            const int next = by > 0 ? at + (there ? 1 : 0) : at - 1;
            choose (source, type, file.getSiblingFile (names[(size_t) ((next % n + n) % n)]).getFullPathName());
            return;
        }
    }
    const auto names = factoryNames (k);
    const int at = isDrawn (r, k) || ! isBuiltIn (r, k) ? -1 : juce::jmax (0, names.indexOf (factoryName (r)));
    const int next = at < 0 ? (by > 0 ? 0 : names.size() - 1) : (at + by + names.size()) % names.size();
    choose (source, type, factoryPrefix + names[next]);
}

static const juce::StringArray& audioEndings()
{
    static const juce::StringArray endings { ".wav", ".aif", ".aiff", ".flac", ".mp3", ".ogg"
                                            #if JUCE_MAC
                                             , ".m4a", ".caf"                    // read by the system
                                            #endif
                                            };
    return endings;
}
bool Library::isAudioFile (const juce::File& f) { return audioEndings().contains (f.getFileExtension(), true) && f.existsAsFile(); }
juce::String Library::wildcard()
{
    const auto all = "*" + audioEndings().joinIntoString (";*");
   #if JUCE_LINUX
    return all + ";" + all.toUpperCase();                                       // its dialogs tell KICK.WAV from kick.wav
   #else
    return all;
   #endif
}

} // namespace stsynth
