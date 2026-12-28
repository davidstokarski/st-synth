#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "FactoryPresets.h"
#include "ui/Style.h"

using namespace stsynth;

namespace
{
constexpr int kMidiRoom = 16384, kMidiSize = 6 + PadMessage::size;      // bytes, and what JUCE takes for the longest message
}

StSynthProcessor::StSynthProcessor()
    : ProcessorBase (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true), createParameterLayout())
{
    style::applyTheme();
    // JUCE's lists of listeners make room for themselves when they are called for the first time, which would be on the audio thread
    // if a host automates a parameter nobody has touched before
    for (auto* p : getParameters()) p->sendValueChangedMessageToListeners (p->getValue());
    registerFactoryPresets (presets);
    presets.loadPreset (1);                     // a new instance opens with the first sound, not with the plain sine of Init
}

StSynthProcessor::~StSynthProcessor()
{
    unregisterInstance();                       // first: views of this instance elsewhere still use its members
}

bool StSynthProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo()) && layouts.getMainInputChannelSet().isDisabled();
}

void StSynthProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    prepareShell (sampleRate);
    samplesPerBlock = juce::jmax (1, samplesPerBlock);
    engine.prepare (sampleRate, samplesPerBlock);
    spare.assign ((size_t) samplesPerBlock, 0.0f);
    midiIn.ensureSize ((size_t) kMidiRoom);
    midiPiece.ensureSize ((size_t) kMidiRoom);
    midiIn.clear();
    midiLost = bypassed = false;
    load.reset (sampleRate, samplesPerBlock);
    reader.read (settings);
    patch.take (settings.patch);
    changes.mark();
    prepared = true;
    setLatencySamples (engine.getLatency());
}

void StSynthProcessor::reset()
{
    if (! prepared) return;
    engine.reset();
    midiIn.clear();
}

/** Audio thread: a message for the next block with samples. Only what the engine reads (3 bytes at most, no clock) and only while there
    is room: a large one would allocate. */
void StSynthProcessor::take (const std::uint8_t* bytes, int size, int at, bool noteOns)
{
    if (size < 2 || size > 3 || bytes[0] >= 0xf0) return;
    if (! noteOns && (bytes[0] & 0xf0) == 0x90 && size == 3 && bytes[2] > 0) return;
    add (bytes, size, at);
}
void StSynthProcessor::add (const std::uint8_t* bytes, int size, int at)
{
    if (midiIn.data.size() + 3 * kMidiSize <= kMidiRoom) midiIn.addEvent (bytes, size, at);       // two more end everything
    else midiLost = true;
}

void StSynthProcessor::process (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi, bool isBypassed)
{
    juce::ScopedNoDenormals noDenormals;
    const int total = buffer.getNumSamples();
    buffer.clear();
    if (! prepared) { midi.clear(); return; }
    if (buffer.getNumChannels() == 0 || total == 0)     // a host hands over its last events like this: they wait for the next block
    {
        for (const auto m : midi) take (m.data, m.numBytes, 0, ! isBypassed);
        midi.clear();
        return;
    }
    const juce::AudioProcessLoadMeasurer::ScopedTimer timer (load, total);

    if (isNonRealtime() && ! isBypassed) library.waitUntilReady (10000);
    if (const auto* set = library.take()) engine.setContent (set);
    if (changes.take()) reader.read (settings);
    patch.take (settings.patch);

    // where the song is; stopped, the beat runs on by itself
    {
        double bpm = transport.bpm, beat = transport.beat;
        bool playing = false;
        if (auto* head = getPlayHead())
            if (const auto pos = head->getPosition())
            {
                bpm = pos->getBpm().orFallback (120.0);
                playing = pos->getIsPlaying() || pos->getIsRecording();
                if (playing) beat = pos->getPpqPosition().orFallback (beat);
            }
        if (! std::isfinite (bpm) || bpm < 10.0) bpm = 120.0;
        transport = { juce::jmin (bpm, 999.0), std::isfinite (beat) ? beat : 0.0, playing };
    }
    tempo.store (transport.bpm, std::memory_order_relaxed);

    // the window's keys and wheels come in front of the host's, both behind what an empty block has left
    {
        auto send = [this, isBypassed] (WindowEvent e)
        {
            if (e.status != 0) { const std::uint8_t bytes[] = { e.status, e.data1, e.data2 }; take (bytes, 3, 0, ! isBypassed); }
            else if (! isBypassed || e.data2 == 0) add (PadMessage (e.data1, e.data2).bytes.data(), PadMessage::size, 0);
        };
        if (const int b = windowBend.exchange (-1, std::memory_order_relaxed); b >= 0) send ({ 0xe0, (std::uint8_t) (b & 127), (std::uint8_t) (b >> 7) });
        if (const int w = windowWheel.exchange (-1, std::memory_order_relaxed); w >= 0) send ({ 0xb0, 1, (std::uint8_t) w });
        const auto r = windowFifo.read (windowFifo.getNumReady());
        r.forEach ([&] (int i) { send (windowEvents[(size_t) i]); });
        for (const auto m : midi) take (m.data, m.numBytes, juce::jlimit (0, total - 1, m.samplePosition), ! isBypassed);
        midi.clear();
        // nobody knows what is up and what is down then
        const bool keyLost = windowLost.exchange (false, std::memory_order_acquire);
        if (std::exchange (midiLost, false) || keyLost)
            for (const auto what : { std::uint8_t (64), std::uint8_t (123) }) { const std::uint8_t bytes[] = { 0xb0, what, 0 }; midiIn.addEvent (bytes, 3, total - 1); }
    }
    for (const auto m : midiIn)
    {
        if (m.numBytes != 3) continue;
        const int kind = m.data[0] & 0xf0;
        if (kind == 0xe0) bendSeen.store ((float) (m.data[1] | (m.data[2] << 7)) / 16383.0f, std::memory_order_relaxed);
        else if (kind == 0xb0 && m.data[1] == 1) wheelSeen.store ((float) m.data[2] / 127.0f, std::memory_order_relaxed);
    }

    // hosts may send more than they promised: in pieces then
    const int most = (int) spare.size();
    const bool stereo = buffer.getNumChannels() > 1;
    for (int at = 0; at < total; at += most)
    {
        const int n = juce::jmin (most, total - at);
        float* left = buffer.getWritePointer (0, at);
        float* right = stereo ? buffer.getWritePointer (1, at) : spare.data();
        if (at == 0 && n == total) engine.process (left, right, n, midiIn, settings, transport);
        else
        {
            midiPiece.clear();
            midiPiece.addEvents (midiIn, at, n, -at);
            engine.process (left, right, n, midiPiece, settings, transport);
        }
        if (! stereo) for (int i = 0; i < n; ++i) left[i] = 0.5f * (left[i] + right[i]);
        transport.beat += (double) n * transport.bpm / (60.0 * getSampleRate());
    }
    midiIn.clear();
    if (isBypassed)
    {
        const int fade = std::exchange (bypassed, true) ? 0 : juce::jmin (total, juce::roundToInt (0.005 * getSampleRate()));
        if (fade > 0) { buffer.applyGainRamp (0, fade, 1.0f, 0.0f); engine.reset(); }
        buffer.clear (fade, total - fade);
    }
    else bypassed = false;
    tail.store (isBypassed ? 0.0 : engine.getTailSeconds (settings), std::memory_order_relaxed);

    int w = scopeAt.load (std::memory_order_relaxed);
    const float* l = buffer.getReadPointer (0);
    const float* r = stereo ? buffer.getReadPointer (1) : l;
    for (int i = 0; i < total; ++i) { scope[(size_t) w].store (0.5f * (l[i] + r[i]), std::memory_order_relaxed); w = (w + 1) & (scopeSize - 1); }
    scopeAt.store (w, std::memory_order_release);
    outputMeter.push (buffer, total);
}

void StSynthProcessor::readScope (float* d, int n) const noexcept
{
    const int w = scopeAt.load (std::memory_order_acquire);
    for (int i = 0; i < n; ++i) d[i] = scope[(size_t) ((w - n + i + scopeSize) & (scopeSize - 1))].load (std::memory_order_relaxed);
}

//==============================================================================
void StSynthProcessor::push (WindowEvent e)
{
    const auto s = windowFifo.write (1);
    if (s.blockSize1 > 0) windowEvents[(size_t) s.startIndex1] = e;
    else if (s.blockSize2 > 0) windowEvents[(size_t) s.startIndex2] = e;
    else windowLost.store (true, std::memory_order_release);
}
void StSynthProcessor::playNote (int note, float velocity, bool on)
{
    push ({ (std::uint8_t) (on ? 0x90 : 0x80), (std::uint8_t) juce::jlimit (0, 127, note), (std::uint8_t) (on ? juce::jlimit (1, 127, juce::roundToInt (velocity * 127.0f)) : 0) });
}
void StSynthProcessor::playPad (int index, float velocity, bool on)
{
    push ({ 0, (std::uint8_t) juce::jlimit (0, kMaxChords - 1, index), (std::uint8_t) (on ? juce::jlimit (1, 127, juce::roundToInt (velocity * 127.0f)) : 0) });
}
void StSynthProcessor::setBend (float v) { windowBend.store (juce::jlimit (0, 16383, juce::roundToInt ((v * 0.5f + 0.5f) * 16383.0f)), std::memory_order_relaxed); }
void StSynthProcessor::setModWheel (float v) { windowWheel.store (juce::jlimit (0, 127, juce::roundToInt (v * 127.0f)), std::memory_order_relaxed); }
void StSynthProcessor::allNotesOff() { push ({ 0xb0, 123, 0 }); }
void StSynthProcessor::setPlain (const juce::String& id, float plain)
{
    auto& p = param (id);
    p.beginChangeGesture();
    p.setValueNotifyingHost (p.convertTo0to1 (plain));
    p.endChangeGesture();
}

juce::AudioProcessorEditor* StSynthProcessor::createEditor() { return new StSynthEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new StSynthProcessor(); }
