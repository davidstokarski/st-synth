#include "Settings.h"

namespace stsynth
{

float TargetRanges::toPlain (int t, float n) const noexcept
{
    const auto& a = r[(size_t) t];
    n = juce::jlimit (0.0f, 1.0f, n);
    if (a.logarithmic) return a.lo * std::exp (std::log (a.hi / a.lo) * n);
    if (a.skew != 1.0f && n > 0.0f) n = std::exp (std::log (n) / a.skew);
    return a.lo + (a.hi - a.lo) * n;
}
float TargetRanges::toNorm (int t, float v) const noexcept
{
    const auto& a = r[(size_t) t];
    v = juce::jlimit (a.lo, a.hi, v);
    if (a.logarithmic) return std::log (v / a.lo) / std::log (a.hi / a.lo);
    const float p = (v - a.lo) / (a.hi - a.lo);
    return a.skew == 1.0f || p <= 0.0f ? p : std::pow (p, a.skew);
}
namespace
{
    /** The layout's parameters without a processor. */
    struct Layout
    {
        struct Host : juce::AudioProcessor
        {
            Host() : AudioProcessor (BusesProperties().withOutput ("Out", juce::AudioChannelSet::stereo())), apvts (*this, nullptr, "STATE", createParameterLayout()) {}
            const juce::String getName() const override { return {}; }
            void prepareToPlay (double, int) override {}  void releaseResources() override {}
            void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override {}  using AudioProcessor::processBlock;
            double getTailLengthSeconds() const override { return 0.0; }  bool acceptsMidi() const override { return true; }  bool producesMidi() const override { return false; }
            juce::AudioProcessorEditor* createEditor() override { return nullptr; }  bool hasEditor() const override { return false; }
            int getNumPrograms() override { return 1; }  int getCurrentProgram() override { return 0; }  void setCurrentProgram (int) override {}
            const juce::String getProgramName (int) override { return {}; }  void changeProgramName (int, const juce::String&) override {}
            void getStateInformation (juce::MemoryBlock&) override {}  void setStateInformation (const void*, int) override {}
            juce::AudioProcessorValueTreeState apvts;
        } host;
    };
}
const TargetRanges& TargetRanges::get()
{
    static const TargetRanges ranges = []
    {
        TargetRanges t;
        Layout l;
        for (int i = 0; i < target::count; ++i)
        {
            const auto* p = l.host.apvts.getParameter (target::id (i));
            jassert (p != nullptr);
            if (p == nullptr) continue;
            const auto& nr = p->getNormalisableRange();
            Range a { nr.start, nr.end, nr.skew, false };
            if (nr.start > 0.0f) a.logarithmic = std::abs (nr.convertFrom0to1 (0.5f) / std::sqrt (nr.start * nr.end) - 1.0f) < 1.0e-3f;
            if (a.logarithmic) a.skew = 1.0f;
            t.r[(size_t) i] = a;
        }
        return t;
    }();
    return ranges;
}
Settings Settings::defaults()
{
    Layout l;
    Settings s;
    SettingsReader (l.host.apvts).read (s);
    s.patch = Patch::read (l.host.apvts.state);
    return s;
}

SettingsReader::SettingsReader (juce::AudioProcessorValueTreeState& s)
{
    TargetRanges::get();
    auto bind = [&s] (Ref& r, const juce::String& id) { r.bind (s, id); };
    for (int i = 0; i < target::count; ++i) bind (targets[(size_t) i], target::id (i));
    for (int i = 0; i < kNumSources; ++i)
    {
        auto& r = sources[(size_t) i];
        const std::pair<Ref*, const char*> all[] = { { &r.on, "on" }, { &r.type, "type" }, { &r.route, "route" }, { &r.oct, "oct" }, { &r.semi, "semi" }, { &r.unison, "unison" },
            { &r.grains, "grains" }, { &r.root, "root" }, { &r.random, "random" }, { &r.end, "end" }, { &r.lstart, "lstart" }, { &r.lend, "lend" }, { &r.w1t, "w1t" }, { &r.w2t, "w2t" },
            { &r.loop, "loop" }, { &r.keys, "keys" }, { &r.reverse, "reverse" } };
        for (auto& [ref, name] : all) bind (*ref, ids::source (i, name));
    }
    bind (subOn, ids::sub ("on")); bind (subShape, ids::sub ("shape")); bind (subOct, ids::sub ("oct")); bind (subRoute, ids::sub ("route"));
    for (int i = 0; i < kNumFilters; ++i) { auto& r = filters[(size_t) i]; bind (r.on, ids::filter (i, "on")); bind (r.type, ids::filter (i, "type")); bind (r.from, ids::filter (i, "from")); }
    for (int i = 0; i < kNumEnvs; ++i) { auto& r = envs[(size_t) i]; bind (r.ac, ids::env (i, "ac")); bind (r.dc, ids::env (i, "dc")); bind (r.rc, ids::env (i, "rc")); }
    for (int i = 0; i < kNumLfos; ++i)
    {
        auto& r = lfos[(size_t) i];
        const std::pair<Ref*, const char*> all[] = { { &r.div, "div" }, { &r.sync, "sync" }, { &r.mode, "mode" }, { &r.shape, "shape" }, { &r.voice, "voice" }, { &r.rise, "rise" },
            { &r.delay, "delay" }, { &r.smooth, "smooth" }, { &r.phase, "phase" }, { &r.stereo, "stereo" } };
        for (auto& [ref, name] : all) bind (*ref, ids::lfo (i, name));
    }
    for (int i = 0; i < kNumMacros; ++i) bind (macros[(size_t) i], ids::macro (i));
    bind (blOn, ids::blend ("on")); bind (blMode, ids::blend ("mode")); bind (blPath, ids::blend ("path")); bind (blDiv, ids::blend ("div")); bind (blSmooth, ids::blend ("smooth")); bind (blFollow, ids::blend ("follow"));
    static const char* const peakIds[] = { "ax", "ay", "bx", "by", "cx", "cy", "dx", "dy" };
    for (int i = 0; i < 8; ++i) bind (blPeaks[(size_t) i], ids::blend (peakIds[i]));
    bind (chOne, ids::chord ("one")); bind (chKeys, ids::chord ("keys")); bind (chFollow, ids::chord ("follow")); bind (chSize, ids::chord ("size")); bind (chSpread, ids::chord ("spread")); bind (chInvert, ids::chord ("invert")); bind (chDouble, ids::chord ("double"));
    bind (stTime, ids::strum ("time")); bind (stLean, ids::strum ("lean")); bind (stLoose, ids::strum ("loose")); bind (stSlope, ids::strum ("slope")); bind (stOrder, ids::strum ("order")); bind (stRepeat, ids::strum ("repeat"));
    bind (key, ids::key); bind (scale, ids::scale); bind (scaleOn, ids::scaleOn);
    bind (arpOn, ids::arp ("on")); bind (arpMode, ids::arp ("mode")); bind (arpDiv, ids::arp ("div")); bind (arpOct, ids::arp ("oct")); bind (arpGate, ids::arp ("gate")); bind (arpSwing, ids::arp ("swing"));
    bind (clipOn, ids::clipOn); bind (clipSlot, ids::clipSlot);
    for (int i = 0; i < kNumFx; ++i) bind (fxOn[(size_t) i], ids::fx ((Fx) i, "on"));
    bind (driveType, ids::fx (Fx::drive, "type")); bind (chorusType, ids::fx (Fx::chorus, "type")); bind (delayType, ids::fx (Fx::delay, "type")); bind (reverbType, ids::fx (Fx::reverb, "type")); bind (delaySync, ids::fx (Fx::delay, "sync")); bind (delayDiv, ids::fx (Fx::delay, "div"));
    bind (vVoices, ids::voice ("voices")); bind (vMode, ids::voice ("mode")); bind (vLegato, ids::voice ("legato")); bind (vGlide, ids::voice ("glide")); bind (vDrift, ids::voice ("drift")); bind (vSpread, ids::voice ("spread"));
    bind (vCurve, ids::voice ("curve")); bind (vVel, ids::voice ("vel")); bind (vBend, ids::voice ("bend")); bind (vTuning, ids::voice ("tuning")); bind (vQuality, ids::voice ("quality")); bind (vWarmth, ids::voice ("warmth"));
}

void SettingsReader::read (Settings& s) const noexcept
{
    const auto& ranges = TargetRanges::get();
    auto unit = [] (const Ref& r) { return r.get() * 0.01f; };
    for (size_t i = 0; i < (size_t) target::count; ++i) { s.base[i] = targets[i].get(); s.norm[i] = ranges.toNorm ((int) i, s.base[i]); }
    for (size_t i = 0; i < (size_t) kNumSources; ++i)
    {
        const auto& r = sources[i];
        auto& d = s.sources[i];
        d.on = r.on.getBool(); d.type = (SourceType) r.type.getInt(); d.route = (Route) r.route.getInt();
        d.octave = r.oct.getInt(); d.semitones = r.semi.getInt(); d.unison = r.unison.getInt(); d.grains = r.grains.getInt(); d.root = r.root.getInt();
        d.randomPhase = unit (r.random); d.end = unit (r.end); d.loopStart = unit (r.lstart); d.loopEnd = unit (r.lend);
        d.warp1 = (Warp) r.w1t.getInt(); d.warp2 = (Warp) r.w2t.getInt(); d.loop = (Loop) r.loop.getInt(); d.followKeys = r.keys.getBool(); d.reverse = r.reverse.getBool();
    }
    s.sub = { subOn.getBool(), (SubShape) subShape.getInt(), subOct.getInt(), (Route) subRoute.getInt() };
    for (size_t i = 0; i < (size_t) kNumFilters; ++i) s.filters[i] = { filters[i].on.getBool(), (FilterType) filters[i].type.getInt(), filters[i].from.getBool() };
    if (s.filters[0].takesOther && s.filters[1].takesOther) s.filters[0].takesOther = false;     // a ring: the first wins its place in front
    for (size_t i = 0; i < (size_t) kNumEnvs; ++i) s.envs[i] = { unit (envs[i].ac), unit (envs[i].dc), unit (envs[i].rc) };
    for (size_t i = 0; i < (size_t) kNumLfos; ++i)
    {
        const auto& r = lfos[i];
        s.lfos[i] = { r.div.getInt(), r.sync.getBool(), r.voice.getBool(), (LfoMode) r.mode.getInt(), (LfoShape) r.shape.getInt(),
                      r.rise.get(), r.delay.get(), unit (r.smooth), r.phase.get() / 360.0f, unit (r.stereo) };
    }
    for (size_t i = 0; i < (size_t) kNumMacros; ++i) s.macros[i] = unit (macros[i]);
    s.blend.on = blOn.getBool(); s.blend.mode = (BlendMode) blMode.getInt(); s.blend.path = (PathType) blPath.getInt(); s.blend.division = blDiv.getInt(); s.blend.smooth = unit (blSmooth); s.blend.follow = (Follow) blFollow.getInt();
    for (size_t i = 0; i < (size_t) kNumSources; ++i) s.blend.peaks[i] = { blPeaks[2 * i].get(), blPeaks[2 * i + 1].get() };
    static constexpr int sizes[] = { 3, 7, 9, 11 };
    s.chords = { chOne.getBool(), chKeys.getBool(), chFollow.getBool(), sizes[juce::jlimit (0, 3, chSize.getInt())], unit (chSpread), chInvert.getInt(), chDouble.getInt() };
    s.strum = { stTime.get(), unit (stLean), unit (stLoose), unit (stSlope), (StrumOrder) stOrder.getInt(), stRepeat.getBool() };
    s.key = key.getInt(); s.scale = scale.getInt(); s.holdToScale = scaleOn.getBool();
    s.arp = { arpOn.getBool(), (ArpMode) arpMode.getInt(), arpDiv.getInt(), arpOct.getInt(), unit (arpGate), unit (arpSwing) };
    s.clipOn = clipOn.getBool(); s.clipSlot = clipSlot.getInt();
    for (size_t i = 0; i < (size_t) kNumFx; ++i) s.fxOn[i] = fxOn[i].getBool();
    s.driveType = (DriveType) driveType.getInt(); s.chorusType = (ChorusType) chorusType.getInt(); s.delayType = (DelayType) delayType.getInt(); s.reverbType = reverbType.getInt(); s.delaySync = delaySync.getBool(); s.delayDivision = delayDiv.getInt();
    s.voice = { vVoices.getInt(), vMode.getInt() == 1, vLegato.getBool(), vGlide.get(), unit (vDrift), unit (vSpread), unit (vCurve), unit (vVel), vBend.getInt(), vTuning.get(), 1 << juce::jlimit (0, 2, vQuality.getInt()), unit (vWarmth) };
}

} // namespace stsynth
