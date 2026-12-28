#include "Params.h"
#include "dsp/Theory.h"

namespace stsynth
{

juce::StringArray sourceTypeNames() { return { "Wavetable", "Spectral", "Granular", "Sample" }; }
juce::StringArray warpNames()
{
    return { "Off", "Bend", "Sync", "Mirror", "Squeeze", "Quantise", "Fold", "Smear", "Stretch", "Shift", "Comb", "Low Cut", "High Cut",
             "Drive", "Crush", "FM from A", "FM from B", "FM from C", "FM from D", "FM from Sub",
             "Ring with A", "Ring with B", "Ring with C", "Ring with D", "Ring with Sub" };
}
juce::StringArray routeNames() { return { "Filter 1", "Filter 2", "F1 + F2", "Direct" }; }
juce::StringArray filterTypeNames()
{
    return { "Low Pass 12", "Low Pass 24", "Ladder", "Acid", "High Pass 12", "High Pass 24", "Band Pass 12", "Band Pass 24",
             "Notch", "Peak", "Comb Plus", "Comb Minus", "Vowel", "Phase" };
}
juce::StringArray lfoShapeNames() { return { "Drawn", "Sine", "Triangle", "Saw", "Ramp", "Square", "Steps", "Drift" }; }
juce::StringArray chorusTypeNames() { return { "Ensemble", "Dimension", "Vintage" }; }
juce::StringArray delayTypeNames()  { return { "Tape", "Bucket", "Clean", "Cloud" }; }
juce::StringArray reverbTypeNames() { auto n = st::dsp::Reverb::getTypeNames(); n.addArray ({ "Halo", "Nebula" }); return n; }
juce::StringArray fxNames() { return { "Drive", "Chorus", "Phaser", "Delay", "Reverb", "EQ", "Comp", "Width" }; }

bool warpSuits (Warp w, SourceType t) noexcept
{
    if (w >= Warp::bend && w <= Warp::fold) return t == SourceType::wavetable;
    if (w >= Warp::smear && w <= Warp::comb) return t == SourceType::spectral;
    return true;
}

namespace
{
    struct Division { const char* name; double beats; };
    constexpr Division divisions[] = { { "8 bars", 32.0 }, { "4 bars", 16.0 }, { "2 bars", 8.0 }, { "1 bar", 4.0 }, { "1/2 D", 3.0 }, { "1/2", 2.0 },
                                       { "1/2 T", 4.0 / 3.0 }, { "1/4 D", 1.5 }, { "1/4", 1.0 }, { "1/4 T", 2.0 / 3.0 }, { "1/8 D", 0.75 }, { "1/8", 0.5 },
                                       { "1/8 T", 1.0 / 3.0 }, { "1/16 D", 0.375 }, { "1/16", 0.25 }, { "1/16 T", 1.0 / 6.0 }, { "1/32", 0.125 }, { "1/64", 0.0625 } };
    constexpr int numDivisions = (int) std::size (divisions);
}
juce::StringArray divisionNames() { juce::StringArray a; for (auto& d : divisions) a.add (d.name); return a; }
double divisionBeats (int i) noexcept { return divisions[juce::jlimit (0, numDivisions - 1, i)].beats; }
int divisionIndex (const juce::String& name) { return juce::jmax (0, divisionNames().indexOf (name)); }

juce::String ids::fx (Fx f, const juce::String& suffix)
{
    static const char* const prefix[] = { "fx_drive_", "fx_chorus_", "fx_phaser_", "fx_delay_", "fx_reverb_", "fx_eq_", "fx_comp_", "fx_width_" };
    return prefix[(int) f] + suffix;
}

//==============================================================================
juce::String modSourceKey (int s)
{
    if (s >= srcEnv && s < srcLfo)        return "env" + juce::String (s - srcEnv + 1);
    if (s < srcMacro && s >= srcLfo)      return "lfo" + juce::String (s - srcLfo + 1);
    if (s < srcVelocity && s >= srcMacro) return "macro" + juce::String (s - srcMacro + 1);
    switch (s) { case srcVelocity: return "velocity"; case srcNote: return "note"; case srcWheel: return "wheel";
                 case srcPressure: return "pressure"; case srcRandom: return "random"; case srcBend: return "bend"; default: return {}; }
}
int modSourceFromKey (const juce::String& k)
{
    for (int s = 0; s < kNumModSources; ++s) if (modSourceKey (s) == k) return s;
    return -1;
}
juce::String modSourceName (int s)
{
    if (s == srcEnv)                      return "Amp";
    if (s > srcEnv && s < srcLfo)         return "Env " + juce::String (s - srcEnv + 1);
    if (s < srcMacro && s >= srcLfo)      return "LFO " + juce::String (s - srcLfo + 1);
    if (s < srcVelocity && s >= srcMacro) return "Macro " + juce::String (s - srcMacro + 1);
    switch (s) { case srcVelocity: return "Velocity"; case srcNote: return "Note"; case srcWheel: return "Mod wheel";
                 case srcPressure: return "Pressure"; case srcRandom: return "Random"; case srcBend: return "Pitch bend"; default: return {}; }
}

//==============================================================================
namespace target
{
    static const std::array<juce::String, (size_t) count>& table()
    {
        static const auto t = []
        {
            std::array<juce::String, (size_t) count> a;
            static const char* const src[numPerSource] = { "pos", "coarse", "fine", "detune", "blend", "phase", "size", "spray", "w1", "w2", "pan", "level" };
            static const char* const flt[numPerFilter] = { "cutoff", "reso", "drive", "mix", "keys" };
            static const char* const en[numPerEnv] = { "a", "h", "d", "s", "r" };
            static const std::pair<Fx, const char*> fxs[numFxT] = {
                { Fx::drive, "amount" }, { Fx::drive, "tone" }, { Fx::drive, "mix" },
                { Fx::chorus, "rate" }, { Fx::chorus, "depth" }, { Fx::chorus, "delay" }, { Fx::chorus, "mix" },
                { Fx::phaser, "rate" }, { Fx::phaser, "depth" }, { Fx::phaser, "centre" }, { Fx::phaser, "feedback" }, { Fx::phaser, "mix" },
                { Fx::delay, "time" }, { Fx::delay, "feedback" }, { Fx::delay, "tone" }, { Fx::delay, "width" }, { Fx::delay, "mix" }, { Fx::delay, "duck" },
                { Fx::reverb, "decay" }, { Fx::reverb, "size" }, { Fx::reverb, "predelay" }, { Fx::reverb, "tone" }, { Fx::reverb, "mix" }, { Fx::reverb, "duck" },
                { Fx::eq, "lowgain" }, { Fx::eq, "lowfreq" }, { Fx::eq, "midgain" }, { Fx::eq, "midfreq" }, { Fx::eq, "midq" }, { Fx::eq, "highgain" }, { Fx::eq, "highfreq" },
                { Fx::comp, "amount" }, { Fx::comp, "attack" }, { Fx::comp, "release" }, { Fx::comp, "mix" },
                { Fx::width, "width" }, { Fx::width, "mono" } };
            for (int s = 0; s < kNumSources; ++s) for (int k = 0; k < numPerSource; ++k) a[(size_t) source (s, (SourceT) k)] = ids::source (s, src[k]);
            a[(size_t) subLevel] = ids::sub ("level");
            for (int f = 0; f < kNumFilters; ++f) for (int k = 0; k < numPerFilter; ++k) a[(size_t) filter (f, (FilterT) k)] = ids::filter (f, flt[k]);
            for (int e = 0; e < kNumEnvs; ++e) for (int k = 0; k < numPerEnv; ++k) a[(size_t) env (e, (EnvT) k)] = ids::env (e, en[k]);
            for (int l = 0; l < kNumLfos; ++l) a[(size_t) lfoRate (l)] = ids::lfo (l, "rate");
            a[(size_t) blend (blOffset)] = ids::blend ("offset");
            a[(size_t) blend (blFocus)] = ids::blend ("focus");
            a[(size_t) blend (blWander)] = ids::blend ("wander");
            for (int k = 0; k < numFxT; ++k) a[(size_t) fx ((FxT) k)] = ids::fx (fxs[k].first, fxs[k].second);
            a[(size_t) outGain] = ids::outGain;
            return a;
        }();
        return t;
    }
    const juce::String& id (int t) { return table()[(size_t) juce::jlimit (0, count - 1, t)]; }
    int indexOf (const juce::String& paramId)
    {
        static const auto lookup = [] { std::unordered_map<juce::String, int> m; for (int i = 0; i < count; ++i) m[table()[(size_t) i]] = i; return m; }();
        const auto it = lookup.find (paramId);
        return it != lookup.end() ? it->second : -1;
    }
}

//==============================================================================
namespace
{
    using namespace st::params;
    using Attr = juce::AudioParameterFloatAttributes;

    float number (const juce::String& s) { return plainNumbers (s).getFloatValue(); }
    /** (juce::String writes every digit there is when it is asked for none behind the point) */
    juce::String written (float v, int decimals) { return decimals > 0 ? juce::String (v, decimals) : juce::String (juce::roundToInt (v)); }
    Attr plain (int decimals, const juce::String& unit = {}, bool plus = false)
    {
        return Attr().withStringFromValueFunction ([=] (float v, int) { return (plus && v > 0.0f ? "+" : "") + written (v, decimals) + unit; })
                     .withValueFromStringFunction ([] (const juce::String& s) { return number (s); });
    }
    /** The texts bring their units along: a label with the unit, too, would make a host that shows both write it twice. */
    std::unique_ptr<juce::AudioParameterFloat> makeFloat (const juce::String& id, const juce::String& name, const juce::NormalisableRange<float>& range, float def, const Attr& a)
    {
        return st::params::makeFloat (id, name, range, def, a.withLabel ({}));
    }
    /** Whole numbers, and it says so: hosts draw its steps. */
    struct WholeNumber : juce::AudioParameterFloat
    {
        using AudioParameterFloat::AudioParameterFloat;
        int getNumSteps() const override { return juce::roundToInt (range.end - range.start) + 1; }
        bool isDiscrete() const override { return true; }
    };
    /** "C3", "f#2", "Bb-1", or the number of the key. */
    float parseNote (const juce::String& text)
    {
        const auto t = text.trim().toLowerCase();
        static constexpr int steps[] = { 9, 11, 0, 2, 4, 5, 7 };                                    // a..g
        if (t.isEmpty() || t[0] < 'a' || t[0] > 'g') return number (t);
        const int sign = t[1] == '#' ? 1 : t[1] == 'b' ? -1 : 0;
        return (float) (12 * (t.substring (sign == 0 ? 1 : 2).getIntValue() + 2) + steps[t[0] - 'a'] + sign);
    }
    Attr noteAttr()
    {
        return Attr().withStringFromValueFunction ([] (float v, int) { return theory::noteName (juce::roundToInt (v)); })
                     .withValueFromStringFunction ([] (const juce::String& s) { return parseNote (s); });
    }
    Attr levelAttr()        // a level of 0..100 (square law) read in dB
    {
        return Attr().withStringFromValueFunction ([] (float v, int) { return v < 0.5f ? juce::String ("-inf dB") : juce::String (juce::Decibels::gainToDecibels (levelGain (v)), 1) + " dB"; })
                     .withValueFromStringFunction ([] (const juce::String& s) { return s.containsIgnoreCase ("inf") ? 0.0f : 100.0f * std::sqrt (juce::Decibels::decibelsToGain (juce::jmin (0.0f, parseDb (s)))); });
    }
    Attr timeAttr()         // ms, read as s from one second on
    {
        return Attr().withStringFromValueFunction ([] (float v, int) { return v >= 1000.0f ? juce::String (v * 0.001f, 2) + " s" : written (v, v < 10.0f && v > 0.0f ? 1 : 0) + " ms"; })
                     .withValueFromStringFunction ([] (const juce::String& s) { const bool ms = s.containsIgnoreCase ("ms"); return number (s) * (! ms && s.containsIgnoreCase ("s") ? 1000.0f : 1.0f); });
    }
    Attr panAttr()
    {
        return Attr().withStringFromValueFunction ([] (float v, int) { const int p = juce::roundToInt (v); return p == 0 ? juce::String ("C") : (p < 0 ? "L" : "R") + juce::String (std::abs (p)); })
                     .withValueFromStringFunction ([] (const juce::String& s) { const float v = number (s.retainCharacters ("0123456789.-")); return s.containsAnyOf ("lL") ? -std::abs (v) : s.containsAnyOf ("rR") ? std::abs (v) : v; });
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    using Group = juce::AudioProcessorParameterGroup;
    auto pct = [] (const juce::String& id, const juce::String& name, float def) { return makeFloat (id, name, linear (0.0f, 100.0f), def, percentAttributes()); };
    auto bi = [] (const juce::String& id, const juce::String& name, float def) { return makeFloat (id, name, linear (-100.0f, 100.0f), def, percentAttributes (true)); };
    auto wholeAs = [] (const juce::String& id, const juce::String& name, int lo, int hi, int def, const Attr& a)
        { return std::make_unique<WholeNumber> (juce::ParameterID { id, 1 }, name, linear ((float) lo, (float) hi, 1.0f), (float) def, a); };
    auto whole = [wholeAs] (const juce::String& id, const juce::String& name, int lo, int hi, int def, const juce::String& unit = {}, bool plus = false)
        { return wholeAs (id, name, lo, hi, def, plain (0, unit, plus)); };

    for (int s = 0; s < kNumSources; ++s)
    {
        const auto n = letter (s) + " ";
        auto id = [s] (const char* x) { return ids::source (s, x); };
        auto g = std::make_unique<Group> ("source" + letter (s), "Source " + letter (s), "|");
        g->addChild (makeBool (id ("on"), n + "On", s == 0));
        g->addChild (makeChoice (id ("type"), n + "Type", sourceTypeNames(), s));
        g->addChild (whole (id ("oct"), n + "Octave", -4, 4, 0, {}, true));
        g->addChild (whole (id ("semi"), n + "Semitones", -12, 12, 0, {}, true));
        g->addChild (makeFloat (id ("fine"), n + "Fine", linear (-100.0f, 100.0f), 0.0f, plain (0, " ct", true)));
        g->addChild (makeFloat (id ("coarse"), n + "Coarse", linear (-48.0f, 48.0f), 0.0f, plain (2, " st", true)));
        g->addChild (pct (id ("pos"), n + "Position", 0.0f));
        g->addChild (whole (id ("unison"), n + "Unison", 1, kMaxUnison, 1));
        g->addChild (pct (id ("detune"), n + "Detune", 25.0f));
        g->addChild (pct (id ("blend"), n + "Unison Blend", 75.0f));
        g->addChild (makeFloat (id ("phase"), n + "Phase", linear (0.0f, 360.0f), 0.0f, plain (0, juce::String::fromUTF8 ("\xc2\xb0"))));
        g->addChild (pct (id ("random"), n + "Random Phase", 100.0f));
        g->addChild (makeFloat (id ("size"), n + "Grain Size", skewed (5.0f, 500.0f, 60.0f), 60.0f, msAttributes()));
        g->addChild (pct (id ("spray"), n + "Spray", 20.0f));
        g->addChild (whole (id ("grains"), n + "Grains", 1, 32, 12));
        g->addChild (makeFloat (id ("pan"), n + "Pan", linear (-100.0f, 100.0f), 0.0f, panAttr()));
        g->addChild (makeFloat (id ("level"), n + "Level", linear (0.0f, 100.0f), 65.0f, levelAttr()));
        g->addChild (makeChoice (id ("w1t"), n + "Warp 1", warpNames(), 0));
        g->addChild (pct (id ("w1"), n + "Warp 1 Amount", 0.0f));
        g->addChild (makeChoice (id ("w2t"), n + "Warp 2", warpNames(), 0));
        g->addChild (pct (id ("w2"), n + "Warp 2 Amount", 0.0f));
        g->addChild (makeChoice (id ("route"), n + "Route", routeNames(), 0));
        g->addChild (makeChoice (id ("loop"), n + "Loop", { "Off", "Loop", "Ping-pong" }, 0));
        g->addChild (makeBool (id ("keys"), n + "Follow Keys", true));
        g->addChild (wholeAs (id ("root"), n + "Root Note", 0, 127, 60, noteAttr()));
        g->addChild (makeBool (id ("reverse"), n + "Reverse", false));
        g->addChild (pct (id ("end"), n + "Sample End", 100.0f));
        g->addChild (pct (id ("lstart"), n + "Loop Start", 25.0f));
        g->addChild (pct (id ("lend"), n + "Loop End", 90.0f));
        layout.add (std::move (g));
    }
    {
        auto g = std::make_unique<Group> ("sub", "Sub", "|");
        g->addChild (makeBool (ids::sub ("on"), "Sub On", false));
        g->addChild (makeChoice (ids::sub ("shape"), "Sub Shape", { "Sine", "Triangle", "Saw", "Square" }, 0));
        g->addChild (whole (ids::sub ("oct"), "Sub Octave", -3, 0, -1, " oct"));
        g->addChild (makeFloat (ids::sub ("level"), "Sub Level", linear (0.0f, 100.0f), 70.0f, levelAttr()));
        g->addChild (makeChoice (ids::sub ("route"), "Sub Route", routeNames(), 3));
        layout.add (std::move (g));
    }
    for (int f = 0; f < kNumFilters; ++f)
    {
        const auto n = "Filter " + juce::String (f + 1) + " ";
        auto id = [f] (const char* x) { return ids::filter (f, x); };
        auto g = std::make_unique<Group> ("filter" + juce::String (f + 1), "Filter " + juce::String (f + 1), "|");
        g->addChild (makeBool (id ("on"), n + "On", f == 0));
        g->addChild (makeChoice (id ("type"), n + "Type", filterTypeNames(), f == 0 ? 1 : 12));
        g->addChild (makeFloat (id ("cutoff"), n + "Cutoff", logarithmic (20.0f, 20000.0f), 20000.0f, hzAttributes()));
        g->addChild (pct (id ("reso"), n + "Resonance", 10.0f));
        g->addChild (pct (id ("drive"), n + "Drive", 0.0f));
        g->addChild (pct (id ("mix"), n + "Mix", 100.0f));
        g->addChild (pct (id ("keys"), n + "Key Follow", 0.0f));
        g->addChild (makeBool (id ("from"), n + "Takes Filter " + juce::String (2 - f), false));
        layout.add (std::move (g));
    }
    for (int e = 0; e < kNumEnvs; ++e)
    {
        const auto n = modSourceName (srcEnv + e) + " ";
        auto id = [e] (const char* x) { return ids::env (e, x); };
        auto g = std::make_unique<Group> ("env" + juce::String (e + 1), modSourceName (srcEnv + e), "|");
        g->addChild (makeFloat (id ("a"), n + "Attack", skewed (0.0f, 20000.0f, 400.0f), e == 0 ? 2.0f : 10.0f, timeAttr()));
        g->addChild (makeFloat (id ("h"), n + "Hold", skewed (0.0f, 5000.0f, 300.0f), 0.0f, timeAttr()));
        g->addChild (makeFloat (id ("d"), n + "Decay", skewed (1.0f, 20000.0f, 600.0f), 600.0f, timeAttr()));
        g->addChild (makeFloat (id ("s"), n + "Sustain", linear (0.0f, 100.0f), e == 0 ? 80.0f : 50.0f, percentAttributes()));
        g->addChild (makeFloat (id ("r"), n + "Release", skewed (1.0f, 20000.0f, 600.0f), e == 0 ? 120.0f : 300.0f, timeAttr()));
        g->addChild (bi (id ("ac"), n + "Attack Curve", 0.0f));
        g->addChild (bi (id ("dc"), n + "Decay Curve", -50.0f));
        g->addChild (bi (id ("rc"), n + "Release Curve", -50.0f));
        layout.add (std::move (g));
    }
    for (int l = 0; l < kNumLfos; ++l)
    {
        const auto n = "LFO " + juce::String (l + 1) + " ";
        auto id = [l] (const char* x) { return ids::lfo (l, x); };
        auto g = std::make_unique<Group> ("lfo" + juce::String (l + 1), "LFO " + juce::String (l + 1), "|");
        g->addChild (makeFloat (id ("rate"), n + "Rate", logarithmic (0.01f, 40.0f), 1.0f, plain (2, " Hz")));
        g->addChild (makeChoice (id ("div"), n + "Division", divisionNames(), divisionIndex ("1/4")));
        g->addChild (makeBool (id ("sync"), n + "Sync", true));
        g->addChild (makeChoice (id ("mode"), n + "Mode", { "Retrigger", "Free", "Envelope" }, 0));
        g->addChild (makeChoice (id ("shape"), n + "Shape", lfoShapeNames(), 0));
        g->addChild (makeBool (id ("voice"), n + "Per Voice", true));
        g->addChild (makeFloat (id ("rise"), n + "Rise", skewed (0.0f, 10000.0f, 800.0f), 0.0f, timeAttr()));
        g->addChild (makeFloat (id ("delay"), n + "Delay", skewed (0.0f, 10000.0f, 800.0f), 0.0f, timeAttr()));
        g->addChild (pct (id ("smooth"), n + "Smooth", 0.0f));
        g->addChild (makeFloat (id ("phase"), n + "Phase", linear (0.0f, 360.0f), 0.0f, plain (0, juce::String::fromUTF8 ("\xc2\xb0"))));
        g->addChild (pct (id ("stereo"), n + "Stereo", 0.0f));
        layout.add (std::move (g));
    }
    {
        auto g = std::make_unique<Group> ("macros", "Macros", "|");
        for (int m = 0; m < kNumMacros; ++m) g->addChild (pct (ids::macro (m), "Macro " + juce::String (m + 1), 0.0f));
        layout.add (std::move (g));
    }
    {
        auto id = [] (const char* x) { return ids::blend (x); };
        auto g = std::make_unique<Group> ("blend", "Blend", "|");
        g->addChild (makeBool (id ("on"), "Blend On", false));
        g->addChild (makeChoice (id ("mode"), "Blend Mode", { "Blend", "Morph", "Vector" }, 0));
        static const char* const pid[] = { "ax", "ay", "bx", "by", "cx", "cy", "dx", "dy" };
        static const float pdef[] = { 0.207f, 0.26f, 0.745f, 0.23f, 0.76f, 0.763f, 0.229f, 0.763f };
        for (int i = 0; i < 8; ++i) g->addChild (makeFloat (id (pid[i]), "Blend " + letter (i / 2) + (i % 2 ? " Y" : " X"), linear (0.0f, 1.0f), pdef[i], plain (2)));
        g->addChild (makeChoice (id ("path"), "Blend Path", { "Still point", "Drawn loop", "Circle", "Figure eight", "Wander" }, 1));
        g->addChild (makeChoice (id ("div"), "Blend Rate", divisionNames(), divisionIndex ("2 bars")));
        g->addChild (pct (id ("offset"), "Blend Note Offset", 25.0f));
        g->addChild (pct (id ("smooth"), "Blend Smooth", 60.0f));
        g->addChild (pct (id ("focus"), "Blend Focus", 44.0f));
        g->addChild (pct (id ("wander"), "Blend Wander", 0.0f));
        g->addChild (makeChoice (id ("follow"), "Blend Follow", { "Off", "Pitch", "Velocity" }, 0));
        layout.add (std::move (g));
    }
    {
        auto g = std::make_unique<Group> ("chord", "Chord", "|");
        g->addChild (makeBool (ids::chord ("one"), "One Finger", false));
        g->addChild (makeBool (ids::chord ("keys"), "Pads On Keys", false));
        g->addChild (makeBool (ids::chord ("follow"), "Follow Scale", true));
        g->addChild (makeChoice (ids::chord ("size"), "Chord Colour", { "3", "7", "9", "11" }, 1));
        g->addChild (pct (ids::chord ("spread"), "Chord Spread", 30.0f));
        g->addChild (whole (ids::chord ("invert"), "Chord Inversion", 0, 5, 0));
        g->addChild (makeChoice (ids::chord ("double"), "Chord Double", { "Off", "Bass", "Top", "Both" }, 0));
        g->addChild (makeFloat (ids::strum ("time"), "Strum Time", skewed (0.0f, 1000.0f, 120.0f), 0.0f, msAttributes()));
        g->addChild (bi (ids::strum ("lean"), "Strum Lean", 0.0f));
        g->addChild (pct (ids::strum ("loose"), "Strum Looseness", 0.0f));
        g->addChild (makeChoice (ids::strum ("order"), "Strum Order", { "Low to high", "High to low", "Outside in", "Random" }, 0));
        g->addChild (makeBool (ids::strum ("repeat"), "Strum Repeat", false));
        g->addChild (bi (ids::strum ("slope"), "Strum Velocity Slope", 0.0f));
        g->addChild (makeChoice (ids::key, "Key", { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" }, 9));
        g->addChild (makeChoice (ids::scale, "Scale", { "Major", "Minor", "Dorian", "Phrygian", "Lydian", "Mixolydian", "Harmonic Minor", "Melodic Minor",
                                                       "Major Pentatonic", "Minor Pentatonic", "Blues", "Chromatic" }, 1));
        g->addChild (makeBool (ids::scaleOn, "Hold To Scale", false));
        layout.add (std::move (g));
    }
    {
        auto g = std::make_unique<Group> ("arp", "Arpeggiator and Clip", "|");
        g->addChild (makeBool (ids::arp ("on"), "Arp On", false));
        g->addChild (makeChoice (ids::arp ("mode"), "Arp Mode", { "Up", "Down", "Up & Down", "As Played", "Random", "Chord" }, 0));
        g->addChild (makeChoice (ids::arp ("div"), "Arp Rate", divisionNames(), divisionIndex ("1/16")));
        g->addChild (whole (ids::arp ("oct"), "Arp Octaves", 1, 4, 1));
        g->addChild (makeFloat (ids::arp ("gate"), "Arp Gate", linear (5.0f, 200.0f), 80.0f, percentAttributes()));
        g->addChild (pct (ids::arp ("swing"), "Arp Swing", 0.0f));
        g->addChild (makeBool (ids::clipOn, "Clip On", false));
        g->addChild (makeChoice (ids::clipSlot, "Clip", { "A", "B", "C", "D" }, 0));
        layout.add (std::move (g));
    }
    {
        auto fx = [] (Fx f, const char* x) { return ids::fx (f, x); };
        const auto hz = hzAttributes();
        auto g = std::make_unique<Group> ("effects", "Effects", "|");
        g->addChild (makeBool (fx (Fx::drive, "on"), "Drive On", false));
        g->addChild (makeChoice (fx (Fx::drive, "type"), "Drive Type", { "Tube", "Tape", "Transformer", "Diode", "Soft", "Fold", "Crush" }, 0));
        g->addChild (pct (fx (Fx::drive, "amount"), "Drive Amount", 35.0f));
        g->addChild (bi (fx (Fx::drive, "tone"), "Drive Tone", 0.0f));
        g->addChild (pct (fx (Fx::drive, "mix"), "Drive Mix", 100.0f));

        g->addChild (makeBool (fx (Fx::chorus, "on"), "Chorus On", false));
        g->addChild (makeChoice (fx (Fx::chorus, "type"), "Chorus Type", chorusTypeNames(), 0));
        g->addChild (makeFloat (fx (Fx::chorus, "rate"), "Chorus Rate", logarithmic (0.02f, 10.0f), 0.5f, plain (2, " Hz")));
        g->addChild (pct (fx (Fx::chorus, "depth"), "Chorus Depth", 40.0f));
        g->addChild (makeFloat (fx (Fx::chorus, "delay"), "Chorus Delay", linear (1.0f, 30.0f), 8.0f, msAttributes()));
        g->addChild (pct (fx (Fx::chorus, "mix"), "Chorus Mix", 40.0f));

        g->addChild (makeBool (fx (Fx::phaser, "on"), "Phaser On", false));
        g->addChild (makeFloat (fx (Fx::phaser, "rate"), "Phaser Rate", logarithmic (0.02f, 10.0f), 0.25f, plain (2, " Hz")));
        g->addChild (pct (fx (Fx::phaser, "depth"), "Phaser Depth", 60.0f));
        g->addChild (makeFloat (fx (Fx::phaser, "centre"), "Phaser Centre", logarithmic (80.0f, 8000.0f), 800.0f, hz));
        g->addChild (bi (fx (Fx::phaser, "feedback"), "Phaser Feedback", 30.0f));
        g->addChild (pct (fx (Fx::phaser, "mix"), "Phaser Mix", 50.0f));

        g->addChild (makeBool (fx (Fx::delay, "on"), "Delay On", false));
        g->addChild (makeChoice (fx (Fx::delay, "type"), "Delay Type", delayTypeNames(), 0));
        g->addChild (makeBool (fx (Fx::delay, "sync"), "Delay Sync", true));
        g->addChild (makeChoice (fx (Fx::delay, "div"), "Delay Division", divisionNames(), divisionIndex ("1/8 D")));
        g->addChild (makeFloat (fx (Fx::delay, "time"), "Delay Time", skewed (1.0f, 2000.0f, 300.0f), 300.0f, msAttributes()));
        g->addChild (pct (fx (Fx::delay, "feedback"), "Delay Feedback", 40.0f));
        g->addChild (bi (fx (Fx::delay, "tone"), "Delay Tone", -20.0f));
        g->addChild (pct (fx (Fx::delay, "width"), "Delay Width", 60.0f));
        g->addChild (pct (fx (Fx::delay, "mix"), "Delay Mix", 25.0f));
        g->addChild (pct (fx (Fx::delay, "duck"), "Delay Duck", 0.0f));

        g->addChild (makeBool (fx (Fx::reverb, "on"), "Reverb On", false));
        g->addChild (makeChoice (fx (Fx::reverb, "type"), "Reverb Type", reverbTypeNames(), 3));
        g->addChild (makeFloat (fx (Fx::reverb, "decay"), "Reverb Decay", skewed (0.1f, 20.0f, 2.5f), 2.5f, plain (2, " s")));
        g->addChild (pct (fx (Fx::reverb, "size"), "Reverb Size", 60.0f));
        g->addChild (makeFloat (fx (Fx::reverb, "predelay"), "Reverb Pre-delay", linear (0.0f, 250.0f), 15.0f, msAttributes()));
        g->addChild (bi (fx (Fx::reverb, "tone"), "Reverb Tone", 0.0f));
        g->addChild (pct (fx (Fx::reverb, "mix"), "Reverb Mix", 30.0f));
        g->addChild (pct (fx (Fx::reverb, "duck"), "Reverb Duck", 0.0f));

        g->addChild (makeBool (fx (Fx::eq, "on"), "EQ On", false));
        g->addChild (makeFloat (fx (Fx::eq, "lowgain"), "EQ Low Gain", linear (-18.0f, 18.0f), 0.0f, dbAttributes()));
        g->addChild (makeFloat (fx (Fx::eq, "lowfreq"), "EQ Low Frequency", logarithmic (20.0f, 1000.0f), 120.0f, hz));
        g->addChild (makeFloat (fx (Fx::eq, "midgain"), "EQ Mid Gain", linear (-18.0f, 18.0f), 0.0f, dbAttributes()));
        g->addChild (makeFloat (fx (Fx::eq, "midfreq"), "EQ Mid Frequency", logarithmic (100.0f, 12000.0f), 1000.0f, hz));
        g->addChild (makeFloat (fx (Fx::eq, "midq"), "EQ Mid Q", logarithmic (0.2f, 10.0f), 0.9f, plain (2)));
        g->addChild (makeFloat (fx (Fx::eq, "highgain"), "EQ High Gain", linear (-18.0f, 18.0f), 0.0f, dbAttributes()));
        g->addChild (makeFloat (fx (Fx::eq, "highfreq"), "EQ High Frequency", logarithmic (1000.0f, 20000.0f), 7000.0f, hz));

        g->addChild (makeBool (fx (Fx::comp, "on"), "Comp On", false));
        g->addChild (pct (fx (Fx::comp, "amount"), "Comp Amount", 40.0f));
        g->addChild (makeFloat (fx (Fx::comp, "attack"), "Comp Attack", skewed (0.1f, 200.0f, 15.0f), 10.0f, msAttributes()));
        g->addChild (makeFloat (fx (Fx::comp, "release"), "Comp Release", skewed (5.0f, 1000.0f, 120.0f), 100.0f, msAttributes()));
        g->addChild (pct (fx (Fx::comp, "mix"), "Comp Mix", 100.0f));

        g->addChild (makeBool (fx (Fx::width, "on"), "Width On", false));
        g->addChild (makeFloat (fx (Fx::width, "width"), "Width Amount", linear (0.0f, 200.0f), 120.0f, percentAttributes()));
        g->addChild (makeFloat (fx (Fx::width, "mono"), "Width Mono Below", logarithmic (20.0f, 500.0f), 120.0f, hz));
        layout.add (std::move (g));
    }
    {
        auto id = [] (const char* x) { return ids::voice (x); };
        auto g = std::make_unique<Group> ("voice", "Voice", "|");
        g->addChild (whole (id ("voices"), "Voices", 1, kMaxVoices, 8));
        g->addChild (makeChoice (id ("mode"), "Voice Mode", { "Poly", "Mono" }, 0));
        g->addChild (makeBool (id ("legato"), "Legato", false));
        g->addChild (makeFloat (id ("glide"), "Glide", skewed (0.0f, 2000.0f, 150.0f), 0.0f, timeAttr()));
        g->addChild (pct (id ("drift"), "Drift", 10.0f));
        g->addChild (pct (id ("spread"), "Voice Spread", 0.0f));
        g->addChild (bi (id ("curve"), "Velocity Curve", 0.0f));
        g->addChild (pct (id ("vel"), "Velocity To Level", 60.0f));
        g->addChild (whole (id ("bend"), "Bend Range", 0, 24, 2, " st"));
        g->addChild (makeFloat (id ("tuning"), "Tuning", linear (400.0f, 480.0f, 0.1f), 440.0f, plain (1, " Hz")));
        g->addChild (makeChoice (id ("quality"), "Oversampling", { "1x", "2x", "4x" }, 1));
        g->addChild (pct (id ("warmth"), "Warmth", 35.0f));
        g->addChild (makeFloat (ids::outGain, "Output", linear (-48.0f, 12.0f), 0.0f, dbAttributes()));
        layout.add (std::move (g));
    }
    return layout;
}

} // namespace stsynth
