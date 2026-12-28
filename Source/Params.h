#pragma once
#include <st_shell/st_shell.h>

/*  Every parameter of ST Synth: IDs, choices, and which of them can be modulated ("targets").
    IDs, ranges and the order of choices are permanent once released. */

namespace stsynth
{

constexpr int kNumSources = 4;      // A..D
constexpr int kNumFilters = 2, kNumEnvs = 4, kNumLfos = 8, kNumMacros = 8, kNumFx = 8;
constexpr int kMaxVoices = 16;      // sounding notes; the engine keeps a few more so that stolen ones can fade
constexpr int kMaxUnison = 16;
constexpr int kMaxRoutes = 64, kMaxChords = 8, kNumClips = 4;

// ---- choices (the order is permanent) ----------------------------------------------------------------------
enum class SourceType { wavetable, spectral, granular, sample };
/** What bends a source. phase* act on a wavetable's phase, spec* on a spectrum's partials; the rest act on any type.
    One that means nothing to the source's type leaves it as it is. */
enum class Warp { off, bend, sync, mirror, squeeze, quantise, fold,          // wavetable
                  smear, stretch, shift, comb,                              // spectral
                  lowCut, highCut, drive, crush,                            // any
                  fmA, fmB, fmC, fmD, fmSub, ringA, ringB, ringC, ringD, ringSub, count };
bool warpSuits (Warp, SourceType) noexcept;
enum class Route { filter1, filter2, both, direct };
enum class Loop { off, forward, pingPong };
enum class SubShape { sine, triangle, saw, square };
enum class FilterType { low12, low24, ladder, acid, high12, high24, band12, band24, notch, peak, combPlus, combMinus, vowel, phase, count };
enum class LfoMode { retrigger, free, envelope };
enum class LfoShape { drawn, sine, triangle, saw, ramp, square, steps, drift, count };
enum class BlendMode { blend, morph, vector };
enum class PathType { still, drawn, circle, eight, wander, count };
enum class Follow { none, pitch, velocity };
enum class StrumOrder { up, down, outside, random };
enum class ArpMode { up, down, upDown, played, random, chord };
enum class Fx { drive, chorus, phaser, delay, reverb, eq, comp, width };
enum class DriveType { tube, tape, transformer, diode, soft, fold, crush };
enum class ChorusType { ensemble, dimension, vintage, count };
enum class DelayType { tape, bucket, clean, cloud, count };
/** The first eight are those of st::dsp::Reverb, in its order. */
enum class ReverbType { room, chamber, plate, hall, cathedral, spring, ambience, bloom, halo, nebula, count };

juce::StringArray sourceTypeNames(), warpNames(), routeNames(), filterTypeNames(), lfoShapeNames(), fxNames(), chorusTypeNames(), delayTypeNames(), reverbTypeNames();
/** Tempo divisions shared by LFOs, delay, arpeggiator and blend path: "8 bars" .. "1/64", and their length in quarter notes. */
juce::StringArray divisionNames();
double divisionBeats (int index) noexcept;
int divisionIndex (const juce::String& name);

// ---- IDs ---------------------------------------------------------------------------------------------------
inline juce::String letter (int source) { return juce::String::charToString ((juce::juce_wchar) ('A' + source)); }
namespace ids
{
    /** source (0, "pos") -> "a_pos". Suffixes: on type oct semi fine coarse pos unison detune blend phase random size spray grains
        pan level w1 w1t w2 w2t route loop keys root reverse end lstart lend */
    inline juce::String source (int s, const juce::String& suffix) { return juce::String::charToString ((juce::juce_wchar) ('a' + s)) + "_" + suffix; }
    /** sub_: on shape oct level route */
    inline juce::String sub (const juce::String& suffix) { return "sub_" + suffix; }
    /** f1_ f2_: on type cutoff reso drive mix keys from (= takes the other filter's output) */
    inline juce::String filter (int f, const juce::String& suffix) { return "f" + juce::String (f + 1) + "_" + suffix; }
    /** env1_ .. env4_ (env1 = Amp): a h d s r, ac dc rc (curves) */
    inline juce::String env (int e, const juce::String& suffix) { return "env" + juce::String (e + 1) + "_" + suffix; }
    /** lfo1_ .. lfo8_: rate (Hz) div sync mode shape voice rise delay smooth phase stereo */
    inline juce::String lfo (int l, const juce::String& suffix) { return "lfo" + juce::String (l + 1) + "_" + suffix; }
    inline juce::String macro (int m) { return "macro" + juce::String (m + 1); }
    /** fx_drive_ : on type amount tone mix | chorus: on type rate depth delay mix | phaser: on rate depth centre feedback mix
        delay: on type sync div time feedback tone width mix duck | reverb: on type decay size predelay tone mix duck
        eq: on lowgain lowfreq midgain midfreq midq highgain highfreq | comp: on amount attack release mix | width: on width mono */
    juce::String fx (Fx, const juce::String& suffix);
    /** bl_: on mode ax ay bx by cx cy dx dy (peaks, 0..1), path div offset smooth focus wander follow */
    inline juce::String blend (const juce::String& suffix) { return "bl_" + suffix; }
    /** ch_: one keys follow size spread invert double | st_: time lean loose order repeat slope */
    inline juce::String chord (const juce::String& suffix) { return "ch_" + suffix; }
    inline juce::String strum (const juce::String& suffix) { return "st_" + suffix; }
    inline const juce::String key = "key", scale = "scale", scaleOn = "scale_on";
    /** arp_: on mode div oct gate swing | clip_: on slot */
    inline juce::String arp (const juce::String& suffix) { return "arp_" + suffix; }
    inline const juce::String clipOn = "clip_on", clipSlot = "clip_slot";
    /** v_: voices mode legato glide drift spread curve vel bend tuning quality warmth */
    inline juce::String voice (const juce::String& suffix) { return "v_" + suffix; }
    inline const juce::String outGain = "out_gain";
}

// ---- modulation sources -------------------------------------------------------------------------------------
/** Flat order: envelopes, LFOs, macros, then what is played. */
enum ModSource { srcEnv = 0, srcLfo = srcEnv + kNumEnvs, srcMacro = srcLfo + kNumLfos, srcVelocity = srcMacro + kNumMacros,
                 srcNote, srcWheel, srcPressure, srcRandom, srcBend, kNumModSources };
/** "env1", "lfo3", "macro2", "velocity" ... (saved in presets) and back (-1 = unknown). */
juce::String modSourceKey (int source);
int modSourceFromKey (const juce::String&);
/** "Amp", "Env 2", "LFO 3", "Macro 2", "Velocity" ... (macros: Patch knows their own names) */
juce::String modSourceName (int source);
/** note and bend run -1..1; everything else 0..1 */
inline bool isNaturallyBipolar (int source) noexcept { return source == srcNote || source == srcBend; }

// ---- modulation targets -------------------------------------------------------------------------------------
/** Continuous parameters that can be modulated, by flat index. The engine keeps their values (plain units) in one array per voice. */
namespace target
{
    enum SourceT { pos, coarse, fine, detune, blendAmt, phase, size, spray, warp1, warp2, pan, level, numPerSource };
    enum FilterT { cutoff, reso, drive, mix, keys, numPerFilter };
    enum EnvT    { attack, hold, decay, sustain, release, numPerEnv };
    enum BlendT  { blOffset, blFocus, blWander, numBlend };
    enum FxT     { driveAmount, driveTone, driveMix,
                   chorusRate, chorusDepth, chorusDelay, chorusMix,
                   phaserRate, phaserDepth, phaserCentre, phaserFeedback, phaserMix,
                   delayTime, delayFeedback, delayTone, delayWidth, delayMix, delayDuck,
                   reverbDecay, reverbSize, reverbPredelay, reverbTone, reverbMix, reverbDuck,
                   eqLowGain, eqLowFreq, eqMidGain, eqMidFreq, eqMidQ, eqHighGain, eqHighFreq,
                   compAmount, compAttack, compRelease, compMix,
                   widthWidth, widthMono, numFxT };

    constexpr int firstSource = 0;
    constexpr int subLevel    = firstSource + kNumSources * numPerSource;
    constexpr int firstFilter = subLevel + 1;
    constexpr int firstEnv    = firstFilter + kNumFilters * numPerFilter;
    constexpr int firstLfo    = firstEnv + kNumEnvs * numPerEnv;            // the rate (Hz) of each LFO
    constexpr int firstBlend  = firstLfo + kNumLfos;
    constexpr int firstFx     = firstBlend + numBlend;                      // from here on: one value for all voices
    constexpr int outGain     = firstFx + numFxT;
    constexpr int count       = outGain + 1;

    constexpr int source (int s, SourceT t) noexcept { return firstSource + s * numPerSource + t; }
    constexpr int filter (int f, FilterT t) noexcept { return firstFilter + f * numPerFilter + t; }
    constexpr int env (int e, EnvT t) noexcept       { return firstEnv + e * numPerEnv + t; }
    constexpr int lfoRate (int l) noexcept           { return firstLfo + l; }
    constexpr int blend (BlendT t) noexcept          { return firstBlend + t; }
    constexpr int fx (FxT t) noexcept                { return firstFx + t; }
    /** True for targets each voice has a value of its own for; false: effects and output, which follow the newest voice. */
    constexpr bool isPerVoice (int t) noexcept       { return t < firstFx; }

    /** Parameter ID of a target, and back (-1 = not a target). */
    const juce::String& id (int target);
    int indexOf (const juce::String& paramId);
}
/** One value per target, in plain units (Hz, ms, %, dB ...). */
using Values = std::array<float, (size_t) target::count>;

// ---- meaning of values, shared by sound and pictures -----------------------------------------------------------
/** Source / sub level: 0..100 -> gain (square law; 100 = 0 dB). */
inline float levelGain (float percent) noexcept { const float v = juce::jmax (0.0f, percent * 0.01f); return v * v; }
/** Position inside a segment after its curve: bend -1..1 (0 = straight, below 0 = fast at first). */
inline float curved (float t, float bend) noexcept
{
    if (std::abs (bend) < 0.001f) return t;
    const float k = bend * 8.0f;
    return (std::exp (k * t) - 1.0f) / (std::exp (k) - 1.0f);
}
/** Velocity (0..1) after the player's curve (-1..1). */
inline float velocityCurve (float v, float bend) noexcept { return curved (juce::jlimit (0.0f, 1.0f, v), bend); }

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

} // namespace stsynth
