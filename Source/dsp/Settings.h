#pragma once
#include "../Patch.h"

/*  Everything the engine works from in a block: the parameters as plain numbers and the patch. Read by SettingsReader on the
    audio thread; tests fill one by hand (Settings::defaults()). */

namespace stsynth
{

constexpr int kChunk = 32;                  // samples (before oversampling) between two readings of the modulation
constexpr int kMaxFactor = 4;               // oversampling
constexpr int kMaxChunk = kChunk * kMaxFactor;

/** Travel of every modulation target, without std::function: 0..1 <-> plain units. */
struct TargetRanges
{
    struct Range { float lo = 0.0f, hi = 1.0f, skew = 1.0f; bool logarithmic = false; };
    std::array<Range, (size_t) target::count> r {};
    float toPlain (int target, float norm) const noexcept;      // norm is limited to 0..1
    float toNorm (int target, float plain) const noexcept;
    static const TargetRanges& get();                           // made from the parameter layout; call once off the audio thread first
};

struct Settings
{
    Values base {};                                             // plain values of the targets, unmodulated
    Values norm {};                                             // the same, 0..1

    struct Source
    {
        bool on = false; SourceType type = SourceType::wavetable; Route route = Route::filter1;
        int octave = 0, semitones = 0, unison = 1, grains = 12, root = 60;
        float randomPhase = 1.0f, end = 1.0f, loopStart = 0.25f, loopEnd = 0.9f;        // 0..1
        Warp warp1 = Warp::off, warp2 = Warp::off; Loop loop = Loop::off; bool followKeys = true, reverse = false;
    };
    std::array<Source, kNumSources> sources;
    struct Sub { bool on = false; SubShape shape = SubShape::sine; int octave = -1; Route route = Route::direct; } sub;
    struct Filter { bool on = false; FilterType type = FilterType::low24; bool takesOther = false; };
    std::array<Filter, kNumFilters> filters;
    struct Env { float attackCurve = 0.0f, decayCurve = -0.5f, releaseCurve = -0.5f; };                     // -1..1
    std::array<Env, kNumEnvs> envs;
    struct Lfo
    {
        int division = 8; bool sync = true, perVoice = true; LfoMode mode = LfoMode::retrigger; LfoShape shape = LfoShape::drawn;
        float riseMs = 0.0f, delayMs = 0.0f, smooth = 0.0f, phase = 0.0f, stereo = 0.0f;                    // smooth, phase, stereo 0..1
    };
    std::array<Lfo, kNumLfos> lfos;
    std::array<float, kNumMacros> macros {};                                                                // 0..1

    struct Blend { bool on = false; BlendMode mode = BlendMode::blend; blend::Peaks peaks {}; PathType path = PathType::drawn; int division = 2; float smooth = 0.6f; Follow follow = Follow::none; } blend;
    struct Chords { bool oneFinger = false, padsOnKeys = false, followScale = true; int size = 7; float spread = 0.3f; int inversion = 0, doubling = 0; } chords;
    struct Strum { float timeMs = 0.0f, lean = 0.0f, loose = 0.0f, slope = 0.0f; StrumOrder order = StrumOrder::up; bool repeat = false; } strum;
    int key = 9, scale = 1; bool holdToScale = false;
    struct Arp { bool on = false; ArpMode mode = ArpMode::up; int division = 14, octaves = 1; float gate = 0.8f, swing = 0.0f; } arp;
    bool clipOn = false; int clipSlot = 0;

    std::array<bool, kNumFx> fxOn {};
    DriveType driveType = DriveType::tube; ChorusType chorusType = ChorusType::ensemble; DelayType delayType = DelayType::tape;
    int reverbType = 3; bool delaySync = true; int delayDivision = 10;

    struct Voice { int voices = 8; bool mono = false, legato = false; float glideMs = 0.0f, drift = 0.1f, spread = 0.0f, curve = 0.0f, velocityToLevel = 0.6f; int bendRange = 2; float tuning = 440.0f; int factor = 2; float warmth = 0.35f; } voice;

    PatchData patch;

    static Settings defaults();                                 // what a new instance has
};

/** Reads the parameters into a Settings. Bind on the message thread; read() is for the audio thread. A parameter whose value is no number
    (a damaged session) counts as its default. */
class SettingsReader
{
public:
    explicit SettingsReader (juce::AudioProcessorValueTreeState&);
    void read (Settings&) const noexcept;                       // everything but the patch
private:
    struct Ref : st::params::Ref
    {
        float get() const noexcept      { const float v = st::params::Ref::get(); return std::isfinite (v) ? v : param->convertFrom0to1 (param->getDefaultValue()); }
        int   getInt() const noexcept   { return (int) std::lround (get()); }
        bool  getBool() const noexcept  { return get() >= 0.5f; }
    };
    std::array<Ref, (size_t) target::count> targets;
    struct SourceRefs { Ref on, type, route, oct, semi, unison, grains, root, random, end, lstart, lend, w1t, w2t, loop, keys, reverse; };
    std::array<SourceRefs, kNumSources> sources;
    Ref subOn, subShape, subOct, subRoute;
    struct FilterRefs { Ref on, type, from; };
    std::array<FilterRefs, kNumFilters> filters;
    struct EnvRefs { Ref ac, dc, rc; };
    std::array<EnvRefs, kNumEnvs> envs;
    struct LfoRefs { Ref div, sync, mode, shape, voice, rise, delay, smooth, phase, stereo; };
    std::array<LfoRefs, kNumLfos> lfos;
    std::array<Ref, kNumMacros> macros;
    Ref blOn, blMode, blPath, blDiv, blSmooth, blFollow;
    std::array<Ref, 8> blPeaks;
    Ref chOne, chKeys, chFollow, chSize, chSpread, chInvert, chDouble, stTime, stLean, stLoose, stSlope, stOrder, stRepeat, key, scale, scaleOn;
    Ref arpOn, arpMode, arpDiv, arpOct, arpGate, arpSwing, clipOn, clipSlot;
    std::array<Ref, kNumFx> fxOn;
    Ref driveType, chorusType, delayType, reverbType, delaySync, delayDiv;
    Ref vVoices, vMode, vLegato, vGlide, vDrift, vSpread, vCurve, vVel, vBend, vTuning, vQuality, vWarmth;
};

/** Where the song is. */
struct Transport
{
    double bpm = 120.0;
    double beat = 0.0;          // quarter notes at the first sample of the block
    bool playing = false;       // stopped: `beat` still runs on, counted by the processor
};

} // namespace stsynth
