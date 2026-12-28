#include "Performer.h"

namespace stsynth
{
namespace
{
    constexpr double kNever = 1.0e300;
    constexpr double kEarly = 1.0e-3;           // samples: what falls on a sample may be computed this much too late and still belongs to it
    constexpr double kDrift = 0.02;             // quarter notes the host's position may differ from ours before it counts as a jump
    constexpr float kSoftest = 0.01f;

    double clipLength (const Clip& c) noexcept { return 4.0 * juce::jlimit (1, 8, c.bars); }
    /** The first time after `after` that a note of a clip begins. */
    double nextStart (const Clip& c, const ClipNote& n, double after) noexcept
    {
        const double length = clipLength (c), start = n.start;
        if (! (start >= 0.0 && start < length)) return kNever;
        auto round = std::floor ((after - start) / length);
        while (start + round * length <= after) round += 1.0;
        return start + round * length;
    }
    double noteLength (const Clip& c, const ClipNote& n) noexcept { return juce::jlimit (1.0 / 64.0, clipLength (c), (double) n.length); }

    /** The grid of arp and repeated strums; swing 1 brings every second step half a step late. */
    double stepBeat (std::int64_t step, const Settings& s) noexcept
    {
        return divisionBeats (s.arp.division) * ((double) step + ((step & 1) != 0 ? 0.5 * juce::jlimit (0.0, 1.0, (double) s.arp.swing) : 0.0));
    }
    std::int64_t stepAfter (double beat, const Settings& s) noexcept
    {
        auto k = (std::int64_t) std::floor (beat / divisionBeats (s.arp.division)) - 1;
        while (stepBeat (k, s) <= beat) ++k;
        return k;
    }
    /** A key that comes this much after a step (in quarter notes) was meant for it. */
    double lateness (const Settings& s) noexcept { return juce::jmin (0.12, 0.3 * divisionBeats (s.arp.division)); }

    void setBit (std::array<std::atomic<std::uint32_t>, 4>& bits, int note, bool on) noexcept
    {
        auto& w = bits[(size_t) (note >> 5)];
        const auto bit = 1u << (note & 31), v = w.load (std::memory_order_relaxed);         // only this thread writes
        w.store (on ? v | bit : v & ~bit, std::memory_order_relaxed);
    }
}

//==============================================================================
void Performer::prepare (double rate) noexcept
{
    sampleRate = rate > 0.0 ? rate : 48000.0;
    reset();
}

void Performer::reset() noexcept
{
    owed.add (sent);                            // their offs come with the next block
    sent.clear(); struck.clear(); touched.clear(); cut.clear(); tail.clear();
    holders.fill (0);
    numEvents = numInputs = numPresses = 0;
    lostInput = false;
    down.clear();
    pedal = hasClock = hadSettings = arpWaits = false;
    arpNotes.clear();
    arpIndex = 0; arpLast = -1; arpStepAt = arpStepEnd = -kNever;
    blockStart = 0;
    nextOrder = 1;
    random = 0x2545f491u;
    for (auto& w : keysDown) w.store (0, std::memory_order_relaxed);
    for (auto& w : soundingBits) w.store (0, std::memory_order_relaxed);
    padsDown.store (0, std::memory_order_relaxed);
    ownGrid = 0.0;
    chordKey.store (-1, std::memory_order_relaxed);
    clipBeat.store (-1.0f, std::memory_order_relaxed);
}

bool Performer::isIdle() const noexcept
{
    return numPresses == 0 && numInputs == 0 && ! lostInput && ! down.any() && ! sent.any() && ! tail.any();
}

void Performer::handle (const juce::MidiMessage& m, int offset) noexcept
{
    std::uint8_t status = 0, data1 = 0, data2 = 0;
    if (m.isNoteOnOrOff())
    {
        status = m.isNoteOn() ? kKeyOn : kKeyOff;
        data1 = (std::uint8_t) (m.getNoteNumber() & 127);
        data2 = m.getVelocity();
    }
    else if (m.isController() && (m.getControllerNumber() == 64 || m.getControllerNumber() >= 120) && m.getControllerNumber() != 122)
    {
        status = kControl;
        data1 = (std::uint8_t) m.getControllerNumber();
        data2 = (std::uint8_t) m.getControllerValue();
    }
    else return;
    if (numInputs < (int) inputs.size()) inputs[(size_t) numInputs++] = { offset, status, data1, data2 };
    else lostInput = true;
}

void Performer::handlePad (int index, int velocity, int offset) noexcept
{
    if (numInputs < (int) inputs.size()) inputs[(size_t) numInputs++] = { offset, velocity > 0 ? kPadOn : kKeyOff, (std::uint8_t) chordKeyNote (index), (std::uint8_t) velocity };
    else lostInput = true;
}

int Performer::getVoicing (int* notes) const noexcept
{
    int n = 0;
    for (size_t k = 0; k < voicingBits.size(); ++k)
        for (auto w = voicingBits[k].load (std::memory_order_relaxed); w != 0 && n < theory::kMaxChordNotes; w &= w - 1) notes[n++] = (int) k * 32 + std::countr_zero (w);
    return n;
}

//==============================================================================
double Performer::beatAt (int sample) const noexcept { return beat0 + ((double) sample + kEarly) * beatsPerSample; }

int Performer::sampleOf (double beat, int from, int numSamples) const noexcept
{
    const double x = (beat - beat0) / beatsPerSample - kEarly;
    if (x <= (double) from) return from;
    return x > (double) (numSamples - 1) ? numSamples : (int) std::ceil (x);
}

float Performer::nextRandom() noexcept
{
    random ^= random << 13; random ^= random >> 17; random ^= random << 5;
    return (float) (random >> 8) * (1.0f / 16777216.0f);
}

/** Finds out where the song is; true if it jumped to where the clip has other notes. */
bool Performer::startClock (const Settings& s, const Transport& t) noexcept
{
    beatsPerSample = (std::isfinite (t.bpm) ? juce::jlimit (1.0, 2000.0, t.bpm) : 120.0) / (60.0 * sampleRate);
    songStands = ! t.playing;
    if (! songStands) ownGrid = 0.0;
    beat0 = std::isfinite (t.beat) ? juce::jlimit (-1.0e9, 1.0e9, t.beat + ownGrid) : hasClock ? expectedBeat : 0.0;
    if (! hasClock)
    {
        hasClock = true;
        clipDone = stepDone = beatAt (-1);
        return false;
    }
    const double jump = beat0 - expectedBeat;
    if (std::abs (jump) <= kDrift) return false;

    // What sounds keeps the time it has left; the grid goes on from the new place.
    for (int i = 0; i < numPresses; ++i) { presses[(size_t) i].end += jump; presses[(size_t) i].struck += jump; }
    for (int n = arpNotes.next (0); n < 128; n = arpNotes.next (n + 1)) arpEnd[(size_t) n] += jump;
    arpStepAt += jump; arpStepEnd += jump;
    clipDone = stepDone = beatAt (-1);
    if (! s.clipOn) return false;

    // Rounds of the clip make no difference to it; anywhere else its notes are others.
    const double length = clipLength (s.patch.clips[(size_t) juce::jlimit (0, kNumClips - 1, s.clipSlot)]);
    return std::abs (jump - std::round (jump / length) * length) > kDrift;
}

/** The key that has just come is the first, and no song says where the beat is: it is here. */
void Performer::beginGrid() noexcept
{
    const auto sample = (int) (instant - blockStart);
    const double moved = -(beat0 + (double) sample * beatsPerSample);
    beat0 += moved;
    ownGrid += moved;
    instantBeat = beatAt (sample);
    clipDone = stepDone = beatAt (sample - 1);
}

/** Settings that have changed under held keys: what is held plays on in the new way. True if notes changed. */
bool Performer::applyChanges (const Settings& s, bool jumped) noexcept
{
    Harmony h { s.chords.oneFinger, s.chords.followScale, s.holdToScale, s.chords.oneFinger || s.chords.padsOnKeys,
                s.chords.size, s.chords.inversion, s.chords.doubling, s.key, s.scale, juce::jlimit (0, kMaxChords, s.patch.numChords), std::bit_cast<std::uint32_t> (s.chords.spread), s.patch.chords };
    if (! (h == harmony)) { harmony = h; ++harmonyVersion; }

    const bool clipChanged = jumped || s.clipOn != clipWasOn || (s.clipOn && s.clipSlot != clipWas), arpChanged = s.arp.on != arpWasOn;
    const bool first = ! hadSettings;
    hadSettings = true; clipWasOn = s.clipOn; clipWas = s.clipSlot; arpWasOn = s.arp.on;
    if (first || ! (clipChanged || arpChanged) || ! down.any()) return false;

    if (clipChanged)
    {
        finishAll();
        pressAgain (s);
    }
    else if (s.arp.on)
    {
        for (int i = 0; i < numPresses; ++i)
        {
            auto& p = presses[(size_t) i];
            while (p.numHeld > 0) drop (p.held[(size_t) --p.numHeld]);
            p.numPending = 0;
        }
        arpIndex = 0;
        arpWaits = numPresses > 0;
    }
    else
    {
        stopArp();
        for (int i = 0; i < numPresses; ++i) strum (presses[(size_t) i], s, true);
    }
    return true;
}

void Performer::process (int numSamples, const Settings& s, const Transport& transport) noexcept
{
    numEvents = 0;
    if (numSamples <= 0) return;

    for (int n = owed.next (0); n < 128; n = owed.next (n + 1)) events[(size_t) numEvents++] = { 0, false, n, 0.0f };
    owed.clear();
    for (int i = 0; i < numInputs; ++i)
    {
        auto in = inputs[(size_t) i];
        in.offset = juce::jlimit (0, numSamples - 1, in.offset);
        int k = i;
        for (; k > 0 && inputs[(size_t) k - 1].offset > in.offset; --k) inputs[(size_t) k] = inputs[(size_t) k - 1];
        inputs[(size_t) k] = in;
    }

    instant = blockStart;
    const bool jumped = startClock (s, transport);
    instantBeat = beatAt (0);
    const bool changed = applyChanges (s, jumped);

    int input = 0;
    for (int at = changed ? 0 : nextInstant (0, numSamples, input, s); at < numSamples; at = nextInstant (at + 1, numSamples, input, s))
        runInstant (at, at == numSamples - 1, input, s);

    numInputs = 0;
    clipDone = juce::jmax (clipDone, beatAt (numSamples - 1));
    stepDone = juce::jmax (stepDone, beatAt (numSamples - 1));
    blockStart += numSamples;
    expectedBeat = beat0 + (double) numSamples * beatsPerSample;

    float place = -1.0f;
    if (s.clipOn && down.any())
    {
        const double length = clipLength (s.patch.clips[(size_t) juce::jlimit (0, kNumClips - 1, s.clipSlot)]);
        place = (float) (expectedBeat - std::floor (expectedBeat / length) * length);
    }
    clipBeat.store (place, std::memory_order_relaxed);
}

/** The next sample at which anything happens. */
int Performer::nextInstant (int from, int numSamples, int input, const Settings& s) const noexcept
{
    int at = numSamples;
    auto sample = [&] (std::int64_t absolute) { at = (int) juce::jmin ((std::int64_t) at, juce::jmax ((std::int64_t) from, absolute - blockStart)); };
    auto beat = [&] (double b) { at = juce::jmin (at, sampleOf (b, from, numSamples)); };

    if (input < numInputs) at = juce::jmin (at, juce::jmax (from, inputs[(size_t) input].offset));
    if (tail.any()) sample (tailAt);
    if (lostInput) at = juce::jmin (at, juce::jmax (from, numSamples - 1));
    for (int i = 0; i < numPresses; ++i)
    {
        const auto& p = presses[(size_t) i];
        if (p.fromClip) beat (p.end);
        for (int k = 0; k < p.numPending; ++k) sample (p.pending[(size_t) k].at);
    }
    for (int n = arpNotes.next (0); n < 128; n = arpNotes.next (n + 1)) beat (arpEnd[(size_t) n]);
    if (s.clipOn && down.any())
    {
        const auto& clip = s.patch.clips[(size_t) juce::jlimit (0, kNumClips - 1, s.clipSlot)];
        for (int i = 0; i < juce::jmin (clip.count, kMaxClipNotes); ++i) beat (nextStart (clip, clip.notes[(size_t) i], clipDone));
    }
    if ((s.arp.on || s.strum.repeat) && numPresses > 0) beat (stepBeat (stepAfter (stepDone, s), s));
    return at;
}

void Performer::runInstant (int sample, bool last, int& input, const Settings& s) noexcept
{
    instant = blockStart + sample;
    instantBeat = beatAt (sample);
    // while nothing is held nobody looks at the grid: what passed meanwhile is over
    const double before = instantBeat - beatsPerSample * (1.0 + 1.0e-6);
    if (! down.any()) clipDone = juce::jmax (clipDone, before);
    if (numPresses == 0) stepDone = juce::jmax (stepDone, before);

    // ---- what ends
    if (tail.any() && tailAt <= instant)
    {
        for (int n = tail.next (0); n < 128; n = tail.next (n + 1)) drop (n);
        tail.clear();
    }
    for (int i = numPresses; --i >= 0;) if (presses[(size_t) i].fromClip && presses[(size_t) i].end <= instantBeat) finish (i);
    for (int n = arpNotes.next (0); n < 128; n = arpNotes.next (n + 1)) if (arpEnd[(size_t) n] <= instantBeat) { arpNotes.remove (n); drop (n); }

    // ---- keys and controllers
    for (; input < numInputs && inputs[(size_t) input].offset <= sample; ++input)
    {
        const auto in = inputs[(size_t) input];
        if (in.status == kKeyOn || in.status == kPadOn) keyDown (in.data1, (float) in.data2 / 127.0f, in.status == kPadOn, s);
        else if (in.status == kKeyOff) keyUp (in.data1);
        else if (in.data1 == 64 || in.data1 == 121)
        {
            const bool now = in.data1 == 64 && in.data2 >= 64;
            if (pedal && ! now) for (int n = sent.next (0); n < 128; n = sent.next (n + 1)) if (holders[(size_t) n] == 0) cut.add (n);
            pedal = now;
        }
        else letGo();
    }
    if (last && lostInput) { letGo(); pedal = lostInput = false; }          // nobody knows what was up and what was down

    // ---- the clip
    if (s.clipOn && down.any())
    {
        const auto& clip = s.patch.clips[(size_t) juce::jlimit (0, kNumClips - 1, s.clipSlot)];
        for (int i = 0; i < juce::jmin (clip.count, kMaxClipNotes); ++i)
        {
            const auto& n = clip.notes[(size_t) i];
            const double start = nextStart (clip, n, clipDone);
            if (start > instantBeat) continue;
            for (int k = down.next (0); k < 128; k = down.next (k + 1))
                begin (k, n.note + k - 60, n.velocity * (0.5f + 0.5f * keyVelocity[(size_t) k]), true, start + noteLength (clip, n), s);
        }
    }
    clipDone = juce::jmax (clipDone, instantBeat);

    // ---- the grid
    if ((s.arp.on || s.strum.repeat) && numPresses > 0)
    {
        const auto step = stepAfter (instantBeat, s) - 1;
        const double at = stepBeat (step, s);
        const bool onTime = at > stepDone;
        if (s.arp.on)
        {
            if (onTime) playStep (step, false, s);
            else if (arpWaits && instantBeat - at <= lateness (s)) playStep (step, true, s);
            else if (s.arp.mode == ArpMode::chord) joinStep (s);
        }
        else if (onTime)
            for (int i = 0; i < numPresses; ++i)
            {
                // one that was struck just before the beat was meant for it
                auto& p = presses[(size_t) i];
                if (p.numNotes > 1 && at - p.struck >= 0.5 * divisionBeats (s.arp.division)) strum (p, s, true);
            }
    }
    stepDone = juce::jmax (stepDone, instantBeat);

    // ---- strums under way
    for (int i = 0; i < numPresses; ++i)
    {
        auto& p = presses[(size_t) i];
        p.isNew = false;
        int kept = 0;
        for (int k = 0; k < p.numPending; ++k)
        {
            const auto q = p.pending[(size_t) k];
            if (q.at <= instant) strikeFor (p, q.note, q.velocity);
            else p.pending[(size_t) kept++] = q;
        }
        p.numPending = kept;
    }
    flush (sample);
}

//==============================================================================
void Performer::keyDown (int note, float velocity, bool isPad, const Settings& s) noexcept
{
    keyUp (note);
    if (songStands && ! down.any()) beginGrid();
    down.add (note);
    setBit (keysDown, note, true);
    if (isPad) padsDown.fetch_or (1u << chordKeyAt (note), std::memory_order_relaxed);
    keyVelocity[(size_t) note] = velocity;
    keyOrder[(size_t) note] = nextOrder++;
    if (s.clipOn) playClipUnderWay (note, s);
    else begin (note, note, velocity, false, kNever, s);
}

void Performer::keyUp (int note) noexcept
{
    down.remove (note);
    setBit (keysDown, note, false);
    padsDown.fetch_and (~(1u << chordKeyAt (note)), std::memory_order_relaxed);
    for (int i = numPresses; --i >= 0;) if (presses[(size_t) i].key == note) finish (i);
}

/** All notes off: also those the pedal holds; the pedal itself stays where the foot is. */
void Performer::letGo() noexcept
{
    finishAll();
    down.clear();
    for (auto& w : keysDown) w.store (0, std::memory_order_relaxed);
    padsDown.store (0, std::memory_order_relaxed);
    for (int n = tail.next (0); n < 128; n = tail.next (n + 1)) drop (n);
    tail.clear();
    struck.clear();
    cut.add (sent);
}

/** The held keys once more, in the order they were pressed. */
void Performer::pressAgain (const Settings& s) noexcept
{
    std::uint32_t after = 0;
    for (;;)
    {
        int key = -1;
        for (int k = down.next (0); k < 128; k = down.next (k + 1))
            if (keyOrder[(size_t) k] > after && (key < 0 || keyOrder[(size_t) k] < keyOrder[(size_t) key])) key = k;
        if (key < 0) return;
        after = keyOrder[(size_t) key];
        if (s.clipOn) playClipUnderWay (key, s);
        else begin (key, key, keyVelocity[(size_t) key], false, kNever, s);
    }
}

/** Notes that have begun already in this round of the clip but have some way to go sound with the key. */
void Performer::playClipUnderWay (int key, const Settings& s) noexcept
{
    const auto& clip = s.patch.clips[(size_t) juce::jlimit (0, kNumClips - 1, s.clipSlot)];
    const double length = clipLength (clip), round = std::floor (instantBeat / length) * length;
    for (int i = 0; i < juce::jmin (clip.count, kMaxClipNotes); ++i)
    {
        const auto& n = clip.notes[(size_t) i];
        const double start = nextStart (clip, n, clipDone) - length, end = start + noteLength (clip, n);
        if (start >= round && start < kNever * 0.5 && end - instantBeat > 0.1)
            begin (key, n.note + key - 60, n.velocity * (0.5f + 0.5f * keyVelocity[(size_t) key]), true, end, s);
    }
}

void Performer::begin (int key, int note, float velocity, bool fromClip, double end, const Settings& s) noexcept
{
    if (numPresses >= kMaxPresses || note < 0 || note > 127) return;
    auto& p = presses[(size_t) numPresses++];
    p.key = key; p.note = note; p.velocity = juce::jlimit (kSoftest, 1.0f, velocity);
    p.order = nextOrder++;
    p.fromClip = fromClip; p.isNew = true;
    p.end = end;
    p.numHeld = p.numPending = 0;
    workOut (p, s);
    showChord (p, s);
    if (! s.arp.on) strum (p, s, false);
    else if (numPresses == 1) { arpIndex = 0; arpWaits = true; }
}

void Performer::finish (int i) noexcept
{
    auto& p = presses[(size_t) i];
    while (p.numHeld > 0) drop (p.held[(size_t) --p.numHeld]);
    if (i != --numPresses) p = presses[(size_t) numPresses];
    if (numPresses == 0) stopArp();
}
void Performer::finishAll() noexcept { while (numPresses > 0) finish (numPresses - 1); }

/** The notes a press stands for with the settings of now. */
void Performer::workOut (Press& p, const Settings& s) noexcept
{
    int notes[theory::kMaxChordNotes];
    int n = 0, note = p.note;
    p.harmony = harmonyVersion;
    p.chord = {};
    auto voice = [&] (int lowest) { n = theory::voice (p.chord, lowest, s.chords.spread, s.chords.inversion, s.chords.doubling, notes); };

    if (harmony.keysOn || isPadDown (p.key))
        for (int i = 0; i < harmony.numChords; ++i)
            if (note == chordKeyNote (i) && ! harmony.chords[(size_t) i].isEmpty())
            {
                p.chord = harmony.chords[(size_t) i];
                voice (48);
                if (p.isNew) chordKey.store (i, std::memory_order_relaxed);
            }
    if (n == 0)
    {
        if (s.holdToScale) note = theory::snapToScale (note, s.key, s.scale);
        if (s.chords.oneFinger)
        {
            // the bass lies on the key itself, so that every octave of the keyboard has chords of its own
            if (s.chords.followScale) note = theory::snapToScale (note, s.key, s.scale);
            p.chord = s.chords.followScale ? theory::diatonic (note, s.key, s.scale, s.chords.size)
                                           : theory::transposed (theory::diatonic (60 + s.key, s.key, s.scale, s.chords.size), note - s.key);
            voice (note);
        }
    }
    if (n == 0) { p.chord = {}; notes[n++] = note; }
    p.numNotes = n;
    for (int i = 0; i < n; ++i) p.notes[(size_t) i] = (std::int8_t) notes[i];
}

void Performer::showChord (const Press& p, const Settings& s) noexcept
{
    auto c = p.chord;
    const bool strummed = ! c.isEmpty() && ! s.arp.on;
    NoteSet voicing;
    for (int i = 0; i < p.numNotes; ++i) voicing.add (p.notes[(size_t) i]);
    if (c.isEmpty())
    {
        unsigned mask = 0;
        int lowest = 127;
        for (int i = 0; i < numPresses; ++i)
            if (const auto& q = presses[(size_t) i]; q.chord.isEmpty()) { mask |= 1u << (q.notes[0] % 12); lowest = juce::jmin (lowest, (int) q.notes[0]); voicing.add (q.notes[0]); }
        c = theory::analyse ((std::uint16_t) mask, lowest);
    }
    for (size_t k = 0; k < voicingBits.size(); ++k) voicingBits[k].store ((std::uint32_t) (voicing.w[k / 2] >> (32 * (k % 2))), std::memory_order_relaxed);
    chordBits.store ((std::uint32_t) c.root | (std::uint32_t) c.bass << 4 | (std::uint32_t) c.mask << 8 | (strummed ? 1u << 31 : 0u), std::memory_order_relaxed);
}

/** Lets the notes of a press follow each other. again: it is held already. */
void Performer::strum (Press& p, const Settings& s, bool again) noexcept
{
    if (again && p.harmony != harmonyVersion) { workOut (p, s); showChord (p, s); }
    const int n = p.numNotes;
    for (int i = p.numHeld; --i >= 0;)
        if (const auto note = p.held[(size_t) i]; std::find (p.notes.begin(), p.notes.begin() + n, note) == p.notes.begin() + n)
        {
            drop (note);
            p.held[(size_t) i] = p.held[(size_t) --p.numHeld];
        }
    p.numPending = 0;
    p.struck = instantBeat;
    if (n == 1) { strikeFor (p, p.notes[0], p.velocity); return; }

    std::array<int, theory::kMaxChordNotes> order;
    for (int i = 0; i < n; ++i)
        switch (s.strum.order)
        {
            case StrumOrder::down:    order[(size_t) i] = n - 1 - i; break;
            case StrumOrder::outside: order[(size_t) i] = (i & 1) ? n - 1 - i / 2 : i / 2; break;
            case StrumOrder::up: case StrumOrder::random: default: order[(size_t) i] = i; break;
        }
    if (s.strum.order == StrumOrder::random)
        for (int i = n; --i > 0;) std::swap (order[(size_t) i], order[(size_t) (nextRandom() * (float) (i + 1))]);

    double time = juce::jmax (0.0, (double) s.strum.timeMs) * 0.001 * sampleRate;
    if (s.strum.repeat) time = juce::jmin (time, 0.9 * divisionBeats (s.arp.division) / beatsPerSample);      // done before it comes again
    const double loose = juce::jlimit (0.0, 1.0, (double) s.strum.loose), spacing = time / (double) (n - 1);
    const float lean = juce::jlimit (-1.0f, 1.0f, s.strum.lean), slope = juce::jlimit (-1.0f, 1.0f, s.strum.slope);
    for (int i = 0; i < n; ++i)
    {
        const float u = (float) i / (float) (n - 1), bend = 1.0f + 2.0f * std::abs (lean);
        const float place = lean < 0.0f ? std::pow (u, bend) : 1.0f - std::pow (1.0f - u, bend);
        double delay = time * (double) place;
        if (loose > 0.0 && i > 0)
        {
            const double a = nextRandom(), b = nextRandom();
            delay = juce::jmax (0.0, delay + loose * ((a - 0.5) * 0.8 * spacing + b * 0.008 * sampleRate));
        }
        // slope: from half to double the velocity at most
        const float velocity = juce::jlimit (kSoftest, 1.0f, p.velocity * std::exp2 (slope * (2.0f * u - 1.0f)));
        const auto note = p.notes[(size_t) order[(size_t) i]];
        const auto samples = (std::int64_t) (delay + 0.5);
        if (samples <= 0) strikeFor (p, note, velocity);
        else p.pending[(size_t) p.numPending++] = { instant + samples, velocity, note };
    }
}

void Performer::strikeFor (Press& p, int note, float velocity) noexcept
{
    if (std::find (p.held.begin(), p.held.begin() + p.numHeld, (std::int8_t) note) != p.held.begin() + p.numHeld) drop (note);
    else p.held[(size_t) p.numHeld++] = (std::int8_t) note;
    strike (note, velocity);
}

//==============================================================================
void Performer::playStep (std::int64_t step, bool late, const Settings& s) noexcept
{
    const int octaves = juce::jlimit (1, 4, s.arp.octaves), index = arpIndex;
    NoteSet all;                                                // with the octaves above
    int first = 0;
    for (int i = 0; i < numPresses; ++i)
    {
        auto& p = presses[(size_t) i];
        if (p.harmony != harmonyVersion) workOut (p, s);
        for (int k = 0; k < p.numNotes; ++k)
            for (int o = 0; o < octaves; ++o) if (const int n = p.notes[(size_t) k] + 12 * o; n < 128) all.add (n);
        if (p.order < presses[(size_t) first].order) first = i;
    }
    const int count = all.size();
    if (count == 0) return;

    const double at = stepBeat (step, s), next = stepBeat (step + 1, s), start = late ? instantBeat : at;
    const double end = start + juce::jlimit (0.05, 2.0, (double) s.arp.gate) * (next - start);
    arpWaits = false;
    arpIndex = (arpIndex + 1) & 0x3fffffff;
    arpStepAt = at; arpStepEnd = end;
    arpShift = 12 * (index % octaves);

    if (s.arp.mode == ArpMode::chord)
    {
        for (int i = 0; i < numPresses; ++i)
            for (int k = 0; k < presses[(size_t) i].numNotes; ++k)
                if (const int n = presses[(size_t) i].notes[(size_t) k] + arpShift; n < 128) strikeArp (n, presses[(size_t) i].velocity, end);
        return;
    }

    auto nth = [&all] (int i) { int n = all.next (0); while (--i >= 0) n = all.next (n + 1); return n; };
    int note = 60;
    switch (s.arp.mode)
    {
        case ArpMode::down: note = nth (count - 1 - index % count); break;
        case ArpMode::upDown:
        {
            const int round = juce::jmax (1, 2 * count - 2), i = index % round;
            note = nth (i < count ? i : round - i);
            break;
        }
        case ArpMode::random:
        {
            // never the same twice running
            const bool again = count > 1 && arpLast >= 0 && all.has (arpLast);
            int i = juce::jmin (count - 1, (int) (nextRandom() * (float) (again ? count - 1 : count)));
            note = nth (i);
            if (again && note >= arpLast) note = nth (i + 1);
            break;
        }
        case ArpMode::played:
        {
            // key after key, each chord from its lowest note, then the octave above
            NoteSet had;
            std::array<std::int8_t, 128> row;
            int n = 0;
            for (std::uint32_t after = 0;;)
            {
                int p = -1;
                for (int i = 0; i < numPresses; ++i)
                    if (const auto o = presses[(size_t) i].order; o > after && (p < 0 || o < presses[(size_t) p].order)) p = i;
                if (p < 0) break;
                after = presses[(size_t) p].order;
                for (int k = 0; k < presses[(size_t) p].numNotes; ++k)
                    if (const int v = presses[(size_t) p].notes[(size_t) k]; ! had.has (v)) { had.add (v); row[(size_t) n++] = (std::int8_t) v; }
            }
            const int i = index % (n * octaves);
            note = row[(size_t) (i % n)] + 12 * (i / n);
            while (note > 127) note -= 12;
            break;
        }
        case ArpMode::up: case ArpMode::chord: default: note = nth (index % count); break;
    }
    arpLast = note;

    float velocity = 0.0f;                                      // of the hardest key that has it
    for (int i = 0; i < numPresses; ++i)
        for (int k = 0; k < presses[(size_t) i].numNotes; ++k)
            if (const int above = note - presses[(size_t) i].notes[(size_t) k]; above % 12 == 0 && std::abs (above) < 48) velocity = juce::jmax (velocity, presses[(size_t) i].velocity);
    strikeArp (note, juce::jmax (kSoftest, velocity), end);
}

/** Chord mode: fingers that come a moment after the others still belong to the step. */
void Performer::joinStep (const Settings& s) noexcept
{
    if (instantBeat - arpStepAt > lateness (s) || arpStepEnd <= instantBeat) return;
    for (int i = 0; i < numPresses; ++i)
        if (const auto& p = presses[(size_t) i]; p.isNew)
            for (int k = 0; k < p.numNotes; ++k)
                if (const int n = p.notes[(size_t) k] + arpShift; n < 128 && ! arpNotes.has (n)) strikeArp (n, p.velocity, arpStepEnd);
}

void Performer::strikeArp (int note, float velocity, double end) noexcept
{
    if (arpNotes.has (note)) drop (note);
    arpNotes.add (note);
    arpEnd[(size_t) note] = end;
    strike (note, velocity);
}

void Performer::stopArp() noexcept
{
    for (int n = arpNotes.next (0); n < 128; n = arpNotes.next (n + 1)) drop (n);
    arpNotes.clear();
    arpWaits = false;
    arpIndex = 0;
    arpLast = -1;
}

//==============================================================================
void Performer::strike (int note, float velocity) noexcept
{
    const auto n = (size_t) note;
    strikeVelocity[n] = struck.has (note) ? juce::jmax (strikeVelocity[n], velocity) : velocity;
    struck.add (note);
    ++holders[n];
}
void Performer::drop (int note) noexcept
{
    if (holders[(size_t) note] > 0) --holders[(size_t) note];
    touched.add (note);
}

/** Tells the engine what this sample has changed: first what ends, then what begins. */
void Performer::flush (int sample) noexcept
{
    touched.add (cut);
    touched.add (struck);
    for (int n = touched.next (0); n < 128; n = touched.next (n + 1))
    {
        const bool ends = struck.has (n) || (holders[(size_t) n] == 0 && (! pedal || cut.has (n)));
        if (! (ends && sent.has (n))) continue;
        events[(size_t) numEvents++] = { sample, false, n, 0.0f };
        sent.remove (n);
        setBit (soundingBits, n, false);
    }
    for (int n = struck.next (0); n < 128; n = struck.next (n + 1))
    {
        if (numEvents + sent.size() + 2 > kMaxEvents) continue;             // room for the off of everything that sounds
        events[(size_t) numEvents++] = { sample, true, n, strikeVelocity[(size_t) n] };
        sent.add (n);
        setBit (soundingBits, n, true);
        if (holders[(size_t) n] == 0 && ! pedal) { holders[(size_t) n] = 1; tail.add (n); tailAt = instant + 1; }
    }
    touched.clear(); struck.clear(); cut.clear();
}

} // namespace stsynth
