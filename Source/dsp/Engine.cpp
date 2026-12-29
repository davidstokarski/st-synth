#include "Engine.h"
#include "Effects.h"
#include "Finish.h"
#include "Voice.h"

namespace stsynth
{

namespace
{
    constexpr int kPool = kMaxVoices + 8;               // the ones beyond kMaxVoices let stolen voices fade
    constexpr int kRush = 2 * kChunk;                   // samples in which a stolen voice fades whose place is needed at once
    constexpr double kNewLead = 0.005, kNextLead = 0.03;    // seconds in which effects and output go over to a note that begins, or to one that is left
    constexpr int kSegment = 256;                       // samples that are brought down to the host's rate in one go
    constexpr int kFlush = 256;                         // samples until the downsampling filter has forgotten everything
    constexpr int kWaitRoom = 64;                       // samples, a power of two: more than the filters differ by
    constexpr float kCeiling = 2.0f;                    // +6 dBFS: up to here the output is left alone

    float outputGain (const Values& v) noexcept { return st::dsp::dbToGain (v[(size_t) target::outGain]); }
    void put (std::atomic<float>& a, float v) noexcept { a.store (v, std::memory_order_relaxed); }

    /** The knobs as the voices see them: a change takes at least 10 ms or as long as the host's block, so that turning one is a line, not stairs. */
    struct Knobs
    {
        Values base {}, norm {};
        std::array<float, kNumMacros> macros {};

        /** `rests`: sources that nobody hears. They have the new values at once: grains read on the way there would be heard later. */
        void take (const Settings& s, int numSamples, double rate, bool atOnce, const std::array<bool, kNumSources>& rests) noexcept
        {
            const int chunks = juce::jlimit (1, 1 << 20, (int) (juce::jmax ((double) numSamples, 0.01 * rate) / kChunk) + 1);
            for (size_t i = 0; i < (size_t) total; ++i)
            {
                const float g = i < (size_t) target::count ? s.norm[i] : s.macros[i - (size_t) target::count];
                const float b = i < (size_t) target::count ? s.base[i] : g;
                if (! atOnce && juce::exactlyEqual (g, goal[i]) && juce::exactlyEqual (b, goalBase[i])) continue;
                goal[i] = g; goalBase[i] = b;
                if (atOnce || (i < (size_t) target::subLevel && rests[i / (size_t) target::numPerSource])) { left[i] = 0; settle (i); }
                else { left[i] = chunks; moving = true; }
            }
            if (atOnce) moving = false;
        }
        void advance (const ModMatrix& m) noexcept
        {
            if (! moving) return;
            moving = false;
            for (size_t i = 0; i < (size_t) total; ++i)
            {
                if (left[i] == 0) continue;
                if (--left[i] == 0) { settle (i); continue; }
                moving = true;
                float& x = i < (size_t) target::count ? norm[i] : macros[i - (size_t) target::count];
                x += (goal[i] - x) / (float) (left[i] + 1);
                if (i < (size_t) target::count) base[i] = m.toPlain ((int) i, x);
            }
        }
    private:
        static constexpr int total = target::count + kNumMacros;
        std::array<float, (size_t) total> goal {}, goalBase {};
        std::array<int, (size_t) total> left {};
        bool moving = false;
        void settle (size_t i) noexcept
        {
            if (i < (size_t) target::count) { norm[i] = goal[i]; base[i] = goalBase[i]; }
            else macros[i - (size_t) target::count] = goal[i];
        }
    };

    /** What moves for all voices together. Copied like Motion, so that a chunk can be taken back. */
    struct Shared
    {
        std::array<Lfo, kNumLfos> lfos;
        float wheel = 0.0f, bend = 0.0f, pressure = 0.0f;
        float leadGlide = 0.0f;                         // 1..0: what is left of the way to the voice that leads
    };

    /** The modulation sources of the voice that effects and output follow. right: with the LFOs as they are on the right side. */
    struct Lead
    {
        SourceValues value {}, swing {}, right {};
        void clear() noexcept { value.fill (0.0f); right.fill (0.0f); swing.fill (1.0f); }
        void between (const Lead& a, const Lead& b, float t) noexcept
        {
            for (size_t i = 0; i < value.size(); ++i)
            {
                value[i] = a.value[i] + (b.value[i] - a.value[i]) * t;
                swing[i] = a.swing[i] + (b.swing[i] - a.swing[i]) * t;
                right[i] = a.right[i] + (b.right[i] - a.right[i]) * t;
            }
        }
    };

    struct Bank                                         // everything that exists once per oversampling factor
    {
        int factor = 1, latency = 0;                    // of the filter, in samples of the host
        int wait = 0, waitAt = 0;                       // what is missing to the latency of the longest filter
        std::array<std::array<float, (size_t) kWaitRoom>, 2> waiting {};
        st::dsp::Oversampler sampler;                   // only its way down is needed; the way up supplies the (empty) buffer
        std::array<VoiceSound, (size_t) kPool> sounds;
        juce::dsp::AudioBlock<float> bus;
        bool open = false;
        int ringing = 0;                                // samples until the filter is empty
        std::array<std::array<float, (size_t) (kRush * kMaxFactor)>, 2> rushed {};      // the end of stolen voices, a ring: what is yet to be heard
        int rushAt = 0, rushLeft = 0;                   // in oversampled samples: where in the ring the bus is, how much is left
        void clear() noexcept { sampler.reset(); open = false; ringing = 0; for (auto& c : rushed) c.fill (0.0f); rushLeft = 0; for (auto& c : waiting) c.fill (0.0f); }
    };
}

//==============================================================================
struct Engine::Impl
{
    explicit Impl (Feedback& f) : feedback (f) {}

    Feedback& feedback;
    Performer performer;
    Effects effects;
    Finish finish;
    ModMatrix matrix;
    Wiring wiring;
    Knobs knobs;
    std::array<Bank, 3> banks;
    std::array<Voice, (size_t) kPool> voices;
    std::array<Shared, 2> shareds;
    int current = 0;
    Scratch scratch;
    const ContentSet* content = nullptr;
    double rate = 48000.0;
    int maxSegment = kSegment, latency = 0;

    // ---- controllers and keys
    float wheel = 0.0f, bend = 0.0f, pressure = 0.0f;
    std::array<float, 128> keyPressure {};
    struct Key { int note = 60; float velocity = 0.8f; };
    std::array<Key, 128> keys {};                       // held, the last one on top
    int numKeys = 0;
    std::int64_t clock = 0, lastOn = -1, noteNumber = 0;
    int lastNote = -1, burstFrom = -1;                  // glides start at burstFrom: the note before the chord that is being played
    bool burstOverlaps = false;

    // ---- time
    int chunkAt = 0;                                    // samples of the chunk that have been rendered
    bool planned = false;
    bool knobsKnown = false;
    std::array<int, kNumSources> unheard {};            // samples since a source was switched off, up to two chunks

    // ---- effects and output follow one voice: the newest that is held; once all keys are up the one they followed last, as long as it
    //      sounds, then the newest that still does
    Lead lead, leadGoal, leadFrom;                      // now, without the glide, and where the glide began
    std::int64_t leadNumber = -1, shown = -1;           // shown: the newest voice, which the pictures follow
    float leadStep = 0.0f;                              // of the glide, per sample
    Values globals {}, globalsFrom {}, globalsTo {};
    float outRight = 0.0f, outRightFrom = 0.0f, outRightTo = 0.0f;      // target::outGain of the right side, dB
    std::array<float, 2> outGain { 1.0f, 1.0f };

    // ---- changing the factor: two banks for a moment
    int bank = 1, oldBank = -1;
    int fadeAt = -1;                                    // -1: waits for the next segment
    alignas (16) std::array<float, (size_t) kSegment> zeros {}, spareL {}, spareR {};

    VoiceSound::Peaks sourcePeaks {};
    bool tapped = false;                                // a window looks at what the sources play

    // set for the length of a block
    const Settings* settings = nullptr;
    const Transport* transport = nullptr;

    //==========================================================================
    void prepare (double sampleRate, int maxBlock)
    {
        rate = sampleRate > 0.0 ? sampleRate : 48000.0;
        maxSegment = juce::jlimit (1, kSegment, maxBlock);
        performer.prepare (rate);
        feedback.tap.prepare (rate);
        effects.prepare (rate, juce::jmax (1, maxBlock));
        finish.prepare (rate);
        const auto bench = SourceVoice::makeWorkbench();
        for (int i = 0; i < (int) banks.size(); ++i)
        {
            auto& b = banks[(size_t) i];
            b.factor = 1 << i;
            for (auto& s : b.sounds) s.prepare (rate, b.factor, bench);
            b.sampler.prepare (rate, kSegment, 2, i);
            b.sampler.setFactorIndex (i);
            b.latency = measureLatency (b);
        }
        latency = 0;
        for (auto& b : banks) latency = juce::jmax (latency, b.latency);
        for (auto& b : banks) b.wait = juce::jlimit (0, kWaitRoom - 1, latency - b.latency);
        for (auto& v : voices) v.prepare (rate);
        for (auto& s : shareds) for (auto& l : s.lfos) l.prepare (rate);
        knobsKnown = false;
        reset();
    }

    /** The oversampler counts its way up as well, which is not used here: what is left is measured, as the delay of low frequencies. */
    static int measureLatency (Bank& b)
    {
        b.sampler.reset();
        double sum = 0.0, moment = 0.0;
        const std::vector<float> silence ((size_t) kSegment, 0.0f);
        std::vector<float> l ((size_t) kSegment), r ((size_t) kSegment);
        for (int block = 0; block < 2; ++block)
        {
            const float* in[] = { silence.data(), silence.data() };
            float* out[] = { l.data(), r.data() };
            auto bus = b.sampler.processUp (juce::dsp::AudioBlock<const float> (in, 2, (size_t) kSegment));
            if (block == 0) bus.getChannelPointer (0)[0] = 1.0f;
            juce::dsp::AudioBlock<float> down (out, 2, (size_t) kSegment);
            b.sampler.processDown (down);
            for (int i = 0; i < kSegment; ++i) { sum += (double) l[(size_t) i]; moment += (double) l[(size_t) i] * (block * kSegment + i); }
        }
        b.sampler.reset();
        return sum > 0.0 ? juce::roundToInt (moment / sum) : 0;
    }

    void reset() noexcept
    {
        performer.reset();
        effects.reset();
        finish.reset();
        stopVoices();
        for (auto& b : banks) b.clear();
        for (auto& s : shareds) { for (int i = 0; i < kNumLfos; ++i) s.lfos[(size_t) i].start (reseed (1, i)); s.pressure = s.leadGlide = 0.0f; }
        numKeys = 0;
        pressure = 0.0f;
        keyPressure.fill (0.0f);
        clock = noteNumber = 0;
        lastOn = leadNumber = shown = -1;
        lastNote = burstFrom = -1;
        burstOverlaps = false;
        for (auto* l : { &lead, &leadGoal, &leadFrom }) l->clear();
        oldBank = -1;
        chunkAt = 0;
        planned = false;
        knobsKnown = false;
        outGain.fill (-1.0f);
        sourcePeaks = {};
        feedback.tap.forget();
        publishSilence();
    }
    void stopVoices() noexcept { for (auto& v : voices) v.stop(); }

    //==========================================================================
    bool anyVoice() const noexcept { return std::any_of (voices.begin(), voices.end(), [] (const Voice& v) { return v.isActive(); }); }
    int numSounding() const noexcept { return (int) std::count_if (voices.begin(), voices.end(), [] (const Voice& v) { return v.isActive() && ! v.isDying(); }); }
    Voice* newest() noexcept
    {
        Voice* best = nullptr;
        for (auto& v : voices) if (v.isActive() && ! v.isDying() && (best == nullptr || v.getNumber() > best->getNumber())) best = &v;
        return best;
    }
    double beatAt (int sample) const noexcept { return transport->beat + (double) sample * transport->bpm / (60.0 * rate); }

    SourceValues commonOf (const Shared& s) const noexcept
    {
        SourceValues v {};
        for (size_t i = 0; i < (size_t) kNumMacros; ++i) v[(size_t) srcMacro + i] = knobs.macros[i];
        v[srcWheel] = s.wheel; v[srcBend] = s.bend; v[srcPressure] = s.pressure;
        return v;
    }
    Frame frame (const Shared& s, const SourceValues& common, double beat) const noexcept
    {
        return { *settings, matrix, wiring, knobs.base, knobs.norm, s.lfos, common, keyPressure, *transport, beat, rate, shown };
    }

    void moveShared (Shared& s, int n, double beat) noexcept
    {
        const double ms = 1000.0 * n / rate;
        const float slow = (float) -std::expm1 (-ms / 12.0), quick = (float) -std::expm1 (-ms / 4.0);
        s.wheel += (wheel - s.wheel) * slow;
        s.pressure += (pressure - s.pressure) * slow;
        s.bend += (bend - s.bend) * quick;
        if (std::abs (bend - s.bend) < 1.0e-5f) s.bend = bend;
        if (std::abs (wheel - s.wheel) < 1.0e-5f) s.wheel = wheel;
        s.leadGlide = juce::jmax (0.0f, s.leadGlide - leadStep * (float) n);
        for (int i = 0; i < kNumLfos; ++i)
        {
            const auto& l = settings->lfos[(size_t) i];
            if (l.perVoice && l.mode != LfoMode::free) continue;
            const int t = target::lfoRate (i);
            const float hz = matrix.reaches (t, t + 1) ? matrix.toPlain (t, matrix.norm (t, knobs.norm[(size_t) t], lead.value, lead.swing)) : knobs.base[(size_t) t];
            s.lfos[(size_t) i].advance (l, settings->patch.shapes[(size_t) i], hz, *transport, beat, n);
        }
    }

    //==========================================================================
    /** From now on effects and output go by this voice (-1: by none). */
    void follow (std::int64_t number, double seconds) noexcept
    {
        leadNumber = number;
        const bool heard = ! effects.isSilent() || std::any_of (voices.begin(), voices.end(), [] (const Voice& v) { return v.isActive() && v.motion().seconds > 0.0; });
        leadFrom = lead;
        leadStep = (float) (1.0 / (seconds * rate));
        shareds[(size_t) current].leadGlide = heard ? 1.0f : 0.0f;
    }
    void chooseLead() noexcept
    {
        const Voice *held = nullptr, *any = nullptr;
        bool goesOn = false;
        for (auto& v : voices)
        {
            if (! v.isActive() || v.isDying()) continue;
            if (any == nullptr || v.getNumber() > any->getNumber()) any = &v;
            if (v.isHeld() && (held == nullptr || v.getNumber() > held->getNumber())) held = &v;
            goesOn = goesOn || v.getNumber() == leadNumber;
        }
        shown = any != nullptr ? any->getNumber() : -1;
        const auto next = held != nullptr ? held->getNumber() : goesOn ? leadNumber : shown;
        if (next != leadNumber) follow (next, kNextLead);
    }
    /** Where the lead is at the moment of `s`: `ahead` at the end of the chunk that has just been planned, else at its start. */
    void readLead (const Shared& s, const SourceValues& common, bool ahead) noexcept
    {
        auto& g = leadGoal;
        const auto v = std::find_if (voices.begin(), voices.end(), [this] (const Voice& x) { return x.isActive() && x.getNumber() == leadNumber; });
        if (v != voices.end())
        {
            const auto& m = ahead ? v->planned() : v->motion();
            g.value = g.right = m.sources;
            g.swing = m.swing;
            std::copy (m.lfoRight.begin(), m.lfoRight.end(), g.right.begin() + srcLfo);
        }
        else
        {
            std::fill (g.value.begin() + srcEnv, g.value.begin() + srcLfo, 0.0f);
            std::copy (common.begin() + srcMacro, common.begin() + srcVelocity, g.value.begin() + srcMacro);
            for (int i : { (int) srcWheel, (int) srcPressure, (int) srcBend }) g.value[(size_t) i] = common[(size_t) i];
            for (size_t i = 0; i < (size_t) kNumLfos; ++i)
                if (! settings->lfos[i].perVoice) { g.value[srcLfo + i] = s.lfos[i].left(); g.swing[srcLfo + i] = Motion::swingOf (s.lfos[i]); }
            g.right = g.value;
            for (size_t i = 0; i < (size_t) kNumLfos; ++i) if (! settings->lfos[i].perVoice) g.right[srcLfo + i] = s.lfos[i].right();
        }
        const float x = s.leadGlide;
        if (x > 0.0f) lead.between (g, leadFrom, x * x * (3.0f - 2.0f * x)); else lead = g;
    }

    //==========================================================================
    // chunks: `at` is the sample of the block where they begin or are cut

    void plan (int at) noexcept
    {
        changeBank();
        const int limit = settings->voice.mono ? 1 : juce::jlimit (1, kMaxVoices, settings->voice.voices);
        while (numSounding() > limit) steal();
        chooseLead();
        knobs.advance (matrix);

        auto& next = shareds[(size_t) (1 - current)];
        next = shareds[(size_t) current];
        const double beat = beatAt (at + kChunk);
        moveShared (next, kChunk, beat);
        const auto common = commonOf (next);
        const auto end = frame (next, common, beat);
        for (auto& v : voices) if (v.isActive()) v.plan (end);
        readLead (next, common, true);
        globalsFrom = globals;
        outRightFrom = outRight;
        matrix.apply (knobs.base, knobs.norm, lead.value, lead.swing, target::firstFx, target::count, globalsTo);
        constexpr int out = target::outGain;
        outRightTo = wiring.apart.output ? matrix.toPlain (out, matrix.norm (out, knobs.norm[(size_t) out], lead.right, lead.swing)) : globalsTo[(size_t) out];
        chunkAt = 0;
        planned = true;
    }

    void finishChunk() noexcept
    {
        for (int i = 0; i < kPool; ++i)
        {
            auto& v = voices[(size_t) i];
            if (! v.isActive()) continue;
            v.commit();
            if (v.isOver() || (v.tailPeak < 1.0e-5f && banks[(size_t) bank].sounds[(size_t) i].isFinished (wiring))) v.stop();
        }
        current = 1 - current;
        chunkAt = 0;
        planned = false;
    }

    /** Something happens inside the chunk: what was planned beyond this sample is taken back. */
    void cutChunk (int at) noexcept
    {
        if (! planned) return;
        if (chunkAt > 0)
        {
            auto& next = shareds[(size_t) (1 - current)];
            next = shareds[(size_t) current];
            const double beat = beatAt (at);
            moveShared (next, chunkAt, beat);
            const auto common = commonOf (next);
            const auto now = frame (next, common, beat);
            for (auto& v : voices)
            {
                if (! v.isActive()) continue;
                v.cut (now, chunkAt);
                if (v.isOver()) v.stop();
            }
            current = 1 - current;
        }
        const auto& s = shareds[(size_t) current];
        readLead (s, commonOf (s), false);
        chunkAt = 0;
        planned = false;
    }

    //==========================================================================
    void changeBank() noexcept
    {
        const int wanted = settings->voice.factor >= 4 ? 2 : settings->voice.factor >= 2 ? 1 : 0;
        if (wanted == bank || oldBank >= 0) return;
        auto& b = banks[(size_t) wanted];
        b.clear();
        if (anyVoice() || banks[(size_t) bank].ringing > 0) { oldBank = bank; fadeAt = -1; }
        bank = wanted;
        const auto common = commonOf (shareds[(size_t) current]);
        const auto now = frame (shareds[(size_t) current], common, 0.0);
        for (int i = 0; i < kPool; ++i)
            if (const auto& v = voices[(size_t) i]; v.isActive()) b.sounds[(size_t) i].start (now, content, v.getNow(), v.seed, false);
    }

    void steal() noexcept
    {
        Voice* pick = nullptr;
        for (auto& v : voices)
            if (v.isActive() && ! v.isDying() && ! v.isHeld() && (pick == nullptr || v.getLevel() < pick->getLevel())) pick = &v;
        if (pick == nullptr)
            for (auto& v : voices)
                if (v.isHeld() && (pick == nullptr || v.getNumber() < pick->getNumber())) pick = &v;
        if (pick != nullptr) pick->fadeOut();
    }
    /** A place for a new note. When all are taken, the quietest of the voices that fade has to end sooner. */
    int freeVoice() noexcept
    {
        int pick = -1;
        for (int i = 0; i < kPool; ++i)
        {
            const auto& v = voices[(size_t) i];
            if (! v.isActive()) return i;
            if (v.isDying() && (pick < 0 || v.getLevel() < voices[(size_t) pick].getLevel())) pick = i;
        }
        jassert (pick >= 0);                            // no more than kMaxVoices sound, all others fade
        pick = juce::jmax (0, pick);
        if (voices[(size_t) pick].getLevel() > 0.0f) rush ((size_t) pick);
        voices[(size_t) pick].stop();
        return pick;
    }
    /** What is left of a voice, rendered ahead of time as a fade of kRush samples: heard while its place is somebody else's already. */
    void rush (size_t index) noexcept
    {
        const auto& v = voices[index];
        for (int k : { oldBank, bank })
        {
            if (k < 0) continue;
            auto& b = banks[(size_t) k];
            const int n = kChunk * b.factor, all = kRush * b.factor;
            for (int done = 0; done < all; done += n)
            {
                VoiceSound::Peaks unused;
                b.sounds[index].render (*settings, wiring, content, v.getNow(), v.getNow(), 0, n, scratch, unused);
                for (int i = 0; i < n; ++i)
                {
                    const float x = 1.0f - (float) (done + i + 1) / (float) all, gain = v.getLevel() * x * x * (3.0f - 2.0f * x);
                    for (size_t c = 0; c < 2; ++c) b.rushed[c][(size_t) ((b.rushAt + done + i) % all)] += scratch.out[c][i] * gain;
                }
            }
            b.rushLeft = all;
        }
    }
    int freeSlot() const noexcept
    {
        for (int slot = 0; slot < kMaxVoices; ++slot)
            if (std::none_of (voices.begin(), voices.end(), [slot] (const Voice& v) { return v.isActive() && v.getSlot() == slot; })) return slot;
        return kMaxVoices - 1;
    }

    void startVoice (Key key, double fromPitch, const Voice* goesOnFrom, int at) noexcept
    {
        const auto seed = reseed ((std::uint32_t) noteNumber * 2654435761u + 1u, 7);
        auto& now = shareds[(size_t) current];
        const double beat = beatAt (at);
        const bool first = ! anyVoice();
        for (auto& v : voices) if (v.isActive()) v.lfosRestart();
        for (int i = 0; i < kNumLfos; ++i)
        {
            const auto& l = settings->lfos[(size_t) i];
            if (l.perVoice) continue;
            if (l.mode != LfoMode::free) now.lfos[(size_t) i].start (reseed (seed, i));
            else if (first) Motion::restart (now.lfos[(size_t) i]);
            now.lfos[(size_t) i].advance (l, settings->patch.shapes[(size_t) i], 1.0f, *transport, beat, 0);
        }
        static constexpr float sides[] = { -1.0f, 1.0f, -0.5f, 0.5f };
        const int index = freeVoice();
        auto& v = voices[(size_t) index];
        const auto common = commonOf (now);
        follow (noteNumber, kNewLead);
        shown = noteNumber;
        const auto f = frame (now, common, beat);
        v.begin (f, { key.note, key.velocity, seed, noteNumber, freeSlot(), settings->voice.mono ? 0.0f : sides[noteNumber & 3], fromPitch, goesOnFrom });
        ++noteNumber;
        readLead (now, common, false);
        banks[(size_t) bank].sounds[(size_t) index].start (f, content, v.getNow(), seed, false);
        if (oldBank >= 0) banks[(size_t) oldBank].sounds[(size_t) index].start (f, content, v.getNow(), seed, false);
    }

    void playMono (Key key, bool overlaps, int at) noexcept
    {
        auto* sounding = newest();
        const bool legato = settings->voice.legato;
        const bool glide = settings->voice.glideMs > 0.0f && lastNote >= 0 && (overlaps || ! legato);
        if (legato && overlaps && sounding != nullptr && sounding->isHeld())
        {
            sounding->moveTo (key.note, glide);
            const auto common = commonOf (shareds[(size_t) current]);
            const auto f = frame (shareds[(size_t) current], common, beatAt (at));
            const auto index = (size_t) (sounding - voices.data());
            banks[(size_t) bank].sounds[index].start (f, content, sounding->getNow(), sounding->seed, true);
            if (oldBank >= 0) banks[(size_t) oldBank].sounds[index].start (f, content, sounding->getNow(), sounding->seed, true);
            return;
        }
        // One that began at this very sample has not been heard: faded out, the notes of a chord would add up to one loud beginning.
        const auto justBegun = sounding != nullptr && sounding->motion().seconds <= 0.0 ? sounding->getNumber() : -1;
        for (auto& v : voices) if (v.isActive()) v.fadeOut();
        startVoice (key, glide ? (sounding != nullptr ? sounding->getPitch() : (double) lastNote) : (double) key.note, sounding, at);
        for (auto& v : voices) if (v.isActive() && v.getNumber() == justBegun) v.stop();      // (not before: the new one goes on from it)
    }

    void noteOn (Key key, int at) noexcept
    {
        letGo (key.note);
        const bool overlaps = numKeys > 0;
        if (numKeys < (int) keys.size()) keys[(size_t) numKeys++] = key;
        if (settings->voice.mono) playMono (key, overlaps, at);
        else
        {
            const std::int64_t now = clock + at;
            if (lastOn < 0 || (double) (now - lastOn) > 0.02 * rate) { burstFrom = lastNote; burstOverlaps = overlaps; }
            for (auto& v : voices) if (v.isHeld() && v.getNote() == key.note) v.release();      // struck again without being let go
            const int limit = juce::jlimit (1, kMaxVoices, settings->voice.voices);
            while (numSounding() >= limit) steal();
            const bool glide = settings->voice.glideMs > 0.0f && burstFrom >= 0 && (burstOverlaps || ! settings->voice.legato);
            startVoice (key, glide ? (double) burstFrom : (double) key.note, nullptr, at);
            lastOn = now;
        }
        lastNote = key.note;
    }
    void letGo (int note) noexcept
    {
        int kept = 0;
        for (int i = 0; i < numKeys; ++i) if (keys[(size_t) i].note != note) keys[(size_t) kept++] = keys[(size_t) i];
        numKeys = kept;
    }
    void noteOff (int note, int at) noexcept
    {
        letGo (note);
        const auto* sounding = newest();
        if (settings->voice.mono && numKeys > 0 && sounding != nullptr && sounding->isHeld())
        {
            if (sounding->getNote() != note) return;
            const auto key = keys[(size_t) numKeys - 1];
            playMono (key, true, at);
            lastNote = key.note;
            return;
        }
        for (auto& v : voices) if (v.isHeld() && v.getNote() == note) v.release();
    }

    void control (const juce::MidiMessageMetadata& m) noexcept
    {
        if (m.numBytes < 2) return;
        const int kind = m.data[0] & 0xf0, a = m.data[1] & 127, b = m.numBytes > 2 ? m.data[2] & 127 : 0;
        if (kind == 0xe0) { const int v = (a | (b << 7)) - 8192; bend = v >= 0 ? (float) v / 8191.0f : (float) v / 8192.0f; }
        else if (kind == 0xd0) pressure = (float) a / 127.0f;
        else if (kind == 0xa0) keyPressure[(size_t) a] = (float) b / 127.0f;
        else if (kind == 0xb0 && a == 1) wheel = (float) b / 127.0f;
        else if (kind == 0xb0 && a == 120) { for (auto& v : voices) if (v.isActive()) v.fadeOut(); }
        else if (kind == 0xb0 && a == 121) { bend = wheel = pressure = 0.0f; keyPressure.fill (0.0f); }
    }
    static bool cutsSound (const juce::MidiMessageMetadata& m) noexcept { return m.numBytes == 3 && (m.data[0] & 0xf0) == 0xb0 && m.data[1] == 120; }

    //==========================================================================
    /** Where the voices of this bank add up, for `length` samples of the host. */
    void openBus (Bank& b, int length) noexcept
    {
        if (b.open) return;
        const float* in[] = { zeros.data(), zeros.data() };
        b.bus = b.sampler.processUp (juce::dsp::AudioBlock<const float> (in, 2, (size_t) length));
        b.open = true;
    }
    void closeBus (Bank& b, float* left, float* right, int length) noexcept
    {
        if (! b.open)
        {
            if (b.ringing <= 0) { std::fill (left, left + length, 0.0f); std::fill (right, right + length, 0.0f); return; }
            openBus (b, length);
            b.ringing -= length;
        }
        else b.ringing = kFlush + b.wait;
        float* out[] = { left, right };
        juce::dsp::AudioBlock<float> down (out, 2, (size_t) length);
        b.sampler.processDown (down);
        b.open = false;
        if (b.wait == 0) return;
        for (size_t c = 0; c < 2; ++c)
            for (int i = 0; i < length; ++i)
            {
                const int at = b.waitAt + i;
                b.waiting[c][(size_t) (at & (kWaitRoom - 1))] = out[c][i];
                out[c][i] = b.waiting[c][(size_t) ((at - b.wait) & (kWaitRoom - 1))];
            }
        b.waitAt = (b.waitAt + length) & (kWaitRoom - 1);
    }

    void renderVoices (int length, int offset, int segment) noexcept
    {
        const int end = chunkAt + length;
        for (int k : { oldBank, bank })
        {
            if (k < 0 || banks[(size_t) k].rushLeft <= 0) continue;
            auto& b = banks[(size_t) k];
            openBus (b, segment);
            const int all = kRush * b.factor, n = juce::jmin (b.rushLeft, length * b.factor);
            for (size_t c = 0; c < 2; ++c)
            {
                float* to = b.bus.getChannelPointer (c) + offset * b.factor;
                for (int i = 0; i < n; ++i) to[i] += std::exchange (b.rushed[c][(size_t) ((b.rushAt + i) % all)], 0.0f);
            }
            b.rushAt = (b.rushAt + n) % all;
            b.rushLeft -= n;
        }
        if (tapped) feedback.tap.choose (*settings, voices.data(), kPool, leadNumber);
        for (int i = 0; i < kPool; ++i)
        {
            auto& v = voices[(size_t) i];
            if (! v.isActive()) continue;
            const auto& a = v.getNow();
            const auto& b = v.moveOn (end);
            if (! v.isSilent())
                for (int k : { oldBank, bank })
                {
                    if (k < 0) continue;
                    auto& to = banks[(size_t) k];
                    openBus (to, segment);
                    VoiceSound::Peaks peaks {};
                    v.tailPeak = to.sounds[(size_t) i].render (*settings, wiring, content, a, b, chunkAt, length * to.factor, scratch, peaks);
                    if (tapped && k == bank) feedback.tap.add (*settings, v, scratch, a, b, chunkAt, end, to.factor);
                    v.addTo (to.bus.getChannelPointer (0) + offset * to.factor, to.bus.getChannelPointer (1) + offset * to.factor, scratch, chunkAt, end, to.factor);
                    for (size_t s = 0; s < (size_t) kNumSources; ++s) for (size_t c = 0; c < 2; ++c) sourcePeaks[s][c] = juce::jmax (sourcePeaks[s][c], peaks[s][c] * v.getLevel());
                }
            v.arrive (end);
        }
        if (tapped) feedback.tap.advance (length, banks[(size_t) bank].factor);
    }

    /** Down to the host's rate, through the effects and out. `at`: place in the block. */
    void finishSegment (float* left, float* right, int at, int length, bool modulated) noexcept
    {
        auto& b = banks[(size_t) bank];
        const bool sounds = b.open || b.ringing > 0 || oldBank >= 0;
        closeBus (b, left, right, length);
        if (oldBank >= 0)
        {
            auto& old = banks[(size_t) oldBank];
            closeBus (old, spareL.data(), spareR.data(), length);
            const int fadeLength = (int) (0.012 * rate);
            const bool waits = fadeAt < 0;
            for (int i = 0; i < length; ++i)
            {
                const float x = waits ? 0.0f : juce::jmin (1.0f, (float) (fadeAt + i) / (float) fadeLength) * juce::MathConstants<float>::halfPi;
                const float in = std::sin (x), out = std::cos (x);
                left[i] = left[i] * in + spareL[(size_t) i] * out;
                right[i] = right[i] * in + spareR[(size_t) i] * out;
            }
            fadeAt = waits ? 0 : fadeAt + length;
            if (fadeAt >= fadeLength) oldBank = -1;
        }

        if (modulated)
        {
            const float t = (float) chunkAt / (float) kChunk;
            for (size_t i = (size_t) target::firstFx; i < (size_t) target::count; ++i) globals[i] = globalsFrom[i] + (globalsTo[i] - globalsFrom[i]) * t;
            outRight = outRightFrom + (outRightTo - outRightFrom) * t;
        }
        else
        {
            std::copy (knobs.base.begin() + target::firstFx, knobs.base.end(), globals.begin() + target::firstFx);
            outRight = globals[(size_t) target::outGain];
        }
        const float gain = outputGain (globals), gainRight = juce::exactlyEqual (outRight, globals[(size_t) target::outGain]) ? gain : st::dsp::dbToGain (outRight);
        if (outGain[0] < 0.0f) outGain = { gain, gainRight };       // nothing to glide from
        if (! sounds && effects.isSilent() && finish.isSilent()) { effects.rest(); outGain = { gain, gainRight }; return; }

        auto here = *transport;
        here.beat = beatAt (at);
        effects.process (left, right, length, *settings, globals, here);
        finish.process (left, right, length, settings->voice.warmth);

        const float step = (gain - outGain[0]) / (float) length, stepRight = (gainRight - outGain[1]) / (float) length;
        float loudest = 0.0f, sum = 0.0f;
        for (int i = 0; i < length; ++i)
        {
            left[i] *= outGain[0] + step * (float) (i + 1);
            right[i] *= outGain[1] + stepRight * (float) (i + 1);
        }
        outGain = { gain, gainRight };
        finish.round (left, right, length);
        for (int i = 0; i < length; ++i)
        {
            loudest = juce::jmax (loudest, std::abs (left[i]), std::abs (right[i]));
            sum += left[i] + right[i];
        }
        if (! std::isfinite (sum)) panic (left, right, length);
        else if (loudest > kCeiling)
            for (float* x : { left, right })
                for (int i = 0; i < length; ++i)
                    if (const float a = std::abs (x[i]); a > kCeiling) x[i] = std::copysign (kCeiling + kCeiling * std::tanh ((a - kCeiling) / kCeiling), x[i]);
    }

    /** A number that is none has come out of somewhere: silence, and everything from the start. */
    void panic (float* left, float* right, int length) noexcept
    {
        feedback.restarts.fetch_add (1, std::memory_order_relaxed);
        std::fill (left, left + length, 0.0f);
        std::fill (right, right + length, 0.0f);
        stopVoices();
        effects.reset();
        finish.reset();
        for (auto& b : banks) b.clear();
        oldBank = -1;
    }

    //==========================================================================
    void process (float* left, float* right, int n, const juce::MidiBuffer& midi, const Settings& s, const Transport& t) noexcept
    {
        settings = &s;
        transport = &t;
        tapped = feedback.tap.open();
        for (const auto m : midi)
            if (m.numBytes <= 3) performer.handle (juce::MidiMessage (m.data, m.numBytes, 0.0), m.samplePosition);
            else if (PadMessage::is (m.data, m.numBytes)) performer.handlePad (m.data[2], m.data[3], m.samplePosition);
        performer.process (n, s, t);
        matrix.set (s.patch);
        wiring.set (s, matrix);
        std::array<bool, kNumSources> rests;
        for (size_t i = 0; i < rests.size(); ++i)
        {
            rests[i] = unheard[i] >= 2 * kChunk;                // it has faded within one
            unheard[i] = wiring.on[i] || wiring.carries[i] ? 0 : juce::jmin (2 * kChunk, unheard[i] + n);
        }

        if (! anyVoice()) changeBank();
        const bool quiet = ! anyVoice() && oldBank < 0 && banks[(size_t) bank].ringing <= 0 && effects.isSilent() && finish.isSilent();
        knobs.take (s, n, rate, quiet || ! knobsKnown, rests);
        knobsKnown = true;

        const NoteEvent* note = performer.begin();
        const NoteEvent* const lastEvent = performer.end();
        auto controller = midi.cbegin();
        const auto lastController = midi.cend();

        // LFOs that run free have to keep running, but only if somebody will want to know where they are
        bool freeRunning = false;
        for (int i = 0; i < kNumLfos; ++i) freeRunning = freeRunning || (s.lfos[(size_t) i].mode == LfoMode::free && ! s.lfos[(size_t) i].sync && matrix.reads (srcLfo + i));

        if (quiet && ! freeRunning && note == lastEvent)
        {
            for (; controller != lastController; ++controller) control (*controller);
            std::fill (left, left + n, 0.0f);
            std::fill (right, right + n, 0.0f);
            chunkAt = 0;
            planned = false;
            clock += n;
            outGain.fill (outputGain (knobs.base));
            effects.rest();
            publishSilence();
            return;
        }

        const bool modulated = matrix.reaches (target::firstFx, target::count);     // then the effects are fed chunk by chunk
        sourcePeaks = {};
        int segment = 0, segmentAt = 0;                                             // length, and where it began
        for (int at = 0; at < n;)
        {
            for (; controller != lastController && (*controller).samplePosition <= at; ++controller)
            {
                if (cutsSound (*controller)) cutChunk (at);
                control (*controller);
            }
            if (note != lastEvent && note->offset <= at)
            {
                cutChunk (at);
                if (! anyVoice()) { auto& now = shareds[(size_t) current]; now.wheel = wheel; now.bend = bend; now.pressure = pressure; }
                for (; note != lastEvent && note->offset <= at; ++note)
                {
                    const int key = juce::jlimit (0, 127, note->note);
                    if (note->on) noteOn ({ key, juce::jlimit (0.0f, 1.0f, note->velocity) }, at); else noteOff (key, at);
                }
            }
            if (! planned) plan (at);

            int length = juce::jmin (n - at, kChunk - chunkAt);
            if (note != lastEvent) length = juce::jmin (length, juce::jmax (1, note->offset - at));
            if (controller != lastController && cutsSound (*controller)) length = juce::jmin (length, juce::jmax (1, (*controller).samplePosition - at));
            if (segment == 0) { segmentAt = at; segment = modulated ? juce::jmin (length, maxSegment) : juce::jmin (maxSegment, n - at); }
            length = juce::jmin (length, segmentAt + segment - at);

            renderVoices (length, at - segmentAt, segment);
            at += length;
            chunkAt += length;
            if (at == segmentAt + segment) { finishSegment (left + segmentAt, right + segmentAt, segmentAt, segment, modulated); segment = 0; }
            if (chunkAt >= kChunk) finishChunk();
        }
        for (; controller != lastController; ++controller)                          // moved after the last reading: heard in the next chunk
        {
            if (cutsSound (*controller)) cutChunk (n);
            control (*controller);
        }
        clock += n;
        publish (n);
    }

    //==========================================================================
    bool wasSilent = false;
    void publishSilence() noexcept
    {
        if (! std::exchange (wasSilent, true)) showSilence();
    }
    void showSilence() noexcept
    {
        for (auto& v : feedback.voices) { v.sounding.store (false, std::memory_order_relaxed); v.note.store (-1, std::memory_order_relaxed); put (v.level, 0.0f); }
        for (auto* side : { &feedback.sourceLevel, &feedback.sourceLevelRight }) for (auto& l : *side) put (l, 0.0f);
        feedback.numSounding.store (0, std::memory_order_relaxed);
        feedback.newest.store (-1, std::memory_order_relaxed);
        feedback.modulating.store (false, std::memory_order_relaxed);
        feedback.tap.showSilence();
    }

    void publish (int n) noexcept
    {
        constexpr auto relaxed = std::memory_order_relaxed;
        wasSilent = false;
        auto& f = feedback;
        std::array<bool, kMaxVoices> used {};
        const auto& sounds = banks[(size_t) bank].sounds;
        for (int i = 0; i < kPool; ++i)
        {
            const auto& v = voices[(size_t) i];
            if (! v.isActive() || v.isDying() || v.getSlot() < 0) continue;
            const auto slot = (size_t) v.getSlot();
            used[slot] = true;
            const auto& m = v.motion();
            auto& o = f.voices[slot];
            o.note.store (v.getNote(), relaxed);
            put (o.level, m.envs[0].getValue() * m.velocityGain);
            for (size_t e = 0; e < (size_t) kNumEnvs; ++e)
            {
                put (o.env[e], m.envs[e].getValue());
                o.envStage[e].store ((int) m.envs[e].getStage(), relaxed);
                put (o.envPlace[e], m.envs[e].getPlace());
            }
            for (size_t l = 0; l < (size_t) kNumLfos; ++l) put (o.lfoPhase[l], (settings->lfos[l].perVoice ? m.lfos[l] : shareds[(size_t) current].lfos[l]).getPhase());
            put (o.mapX, m.place.x);
            put (o.mapY, m.place.y);
            for (int k = 0; k < kNumSources; ++k) put (o.position[(size_t) k], sounds[(size_t) i].getReadPosition (k));
            o.sounding.store (true, relaxed);
        }
        int count = 0;
        for (size_t i = 0; i < used.size(); ++i)
        {
            if (used[i]) { ++count; continue; }
            f.voices[i].sounding.store (false, relaxed);
            f.voices[i].note.store (-1, relaxed);
            put (f.voices[i].level, 0.0f);
        }
        const auto* v = newest();
        const auto& sources = v != nullptr ? v->motion().sources : lead.value;
        const auto& swing = v != nullptr ? v->motion().swing : lead.swing;
        for (int i = 0; i < target::firstFx; ++i) put (f.values[(size_t) i], matrix.norm (i, knobs.norm[(size_t) i], sources, swing));
        for (int i = target::firstFx; i < target::count; ++i) put (f.values[(size_t) i], matrix.norm (i, knobs.norm[(size_t) i], lead.value, lead.swing));
        for (size_t i = 0; i < (size_t) kNumModSources; ++i) put (f.sources[i], sources[i]);
        const float fall = (float) std::exp (-(double) n / (0.15 * rate));              // the pictures look less often than blocks come
        for (size_t i = 0; i < (size_t) kNumSources; ++i)
        {
            auto meter = [&] (std::atomic<float>& m, float peak) { const float fallen = m.load (relaxed) * fall; put (m, juce::jmin (1.0f, juce::jmax (peak, fallen < 1.0e-4f ? 0.0f : fallen))); };
            meter (f.sourceLevel[i], sourcePeaks[i][0]);
            meter (f.sourceLevelRight[i], sourcePeaks[i][1]);
            if (v != nullptr) put (f.blendGain[i], v->motion().mapGain[0][i]);
        }
        bool runs = count > 0;
        for (int i = 0; i < kNumLfos; ++i) runs = runs || (settings->lfos[(size_t) i].mode == LfoMode::free && matrix.reads (srcLfo + i));
        f.modulating.store (runs, relaxed);
        f.numSounding.store (count, relaxed);
        f.newest.store (v != nullptr ? v->getSlot() : -1, relaxed);
        if (! tapped) return;
        for (int i = 0; i < kNumSources; ++i)
        {
            const auto x = std::find_if (voices.begin(), voices.end(), [number = f.tap.getLeader (i)] (const Voice& y) { return y.isActive() && ! y.isDying() && y.getNumber() == number; });
            const auto* leads = x != voices.end() ? &*x : v;
            if (leads == nullptr) { f.tap.setReading (i, {}); continue; }
            auto of = [&] (target::SourceT t) { const int k = target::source (i, t); return matrix.norm (k, knobs.norm[(size_t) k], leads->motion().sources, leads->motion().swing); };
            f.tap.setReading (i, { leads->getSlot(), of (target::pos), of (target::spray), of (target::warp1), of (target::warp2) });
        }
        f.tap.takeGrains (*settings, voices.data(), sounds.data(), kPool, n);
    }
};

//==============================================================================
Engine::Engine() : impl (std::make_unique<Impl> (feedback)) {}
Engine::~Engine() = default;
void Engine::prepare (double sampleRate, int maxBlock) { impl->prepare (sampleRate, maxBlock); }
void Engine::reset() noexcept { impl->reset(); }
void Engine::setContent (const ContentSet* set) noexcept { impl->content = set; }
void Engine::process (float* left, float* right, int n, const juce::MidiBuffer& midi, const Settings& s, const Transport& t) noexcept
{
    const st::dsp::FastNoDenormals noDenormals;
    if (n > 0) impl->process (left, right, n, midi, s, t);
    feedback.blocks.fetch_add (1, std::memory_order_relaxed);
}
int Engine::getLatency() const noexcept { return impl->latency; }
double Engine::getTailSeconds (const Settings& s) const noexcept
{
    return 0.05 + 0.001 * (double) highestValue (s, target::env (0, target::release)) * (1.0 + 0.4 * (double) s.voice.drift) + impl->effects.getTailSeconds (s);
}
Performer& Engine::getPerformer() noexcept { return impl->performer; }
const std::array<std::atomic<float>, kNumFx>& Engine::getFxLevels() const noexcept { return impl->effects.level; }
void Engine::showSilence() noexcept
{
    impl->showSilence();
    impl->effects.compGainDb.store (0.0f, std::memory_order_relaxed);
    for (auto& l : impl->effects.level) l.store (0.0f, std::memory_order_relaxed);
}
float Engine::getCompGainDb() const noexcept { return impl->effects.compGainDb.load (std::memory_order_relaxed); }

} // namespace stsynth
