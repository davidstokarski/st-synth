#include "ModBinder.h"

namespace stsynth
{

ModBinder::ModBinder (StSynthProcessor& p, juce::Component& r) : proc (p), root (r)
{
    proc.patch.addChangeListener (this);
    changeListenerCallback (nullptr);
}
ModBinder::~ModBinder()
{
    proc.patch.removeChangeListener (this);
    for (auto& b : bound)
        if (auto* k = b.knob.getComponent())
        {
            k->setModulationSource ({});
            k->onModulationDropped = nullptr;
            k->onModulationDepthBegin = nullptr;
            k->onModulationDepthDrag = nullptr;
            k->extendContextMenu = nullptr;
        }
}
void ModBinder::changeListenerCallback (juce::ChangeBroadcaster*)
{
    routes = proc.patch.getRoutes();
    used.fill (false);
    for (auto& r : routes) used[(size_t) r.source] = true;
    for (auto& b : bound) if (b.knob != nullptr) b.knob->repaint();
}

void ModBinder::refresh()
{
    std::erase_if (bound, [] (const Bound& b) { return b.knob == nullptr; });
    std::vector<juce::Component*> stack { &root };
    while (! stack.empty())
    {
        auto* c = stack.back();
        stack.pop_back();
        if (auto* k = dynamic_cast<st::Knob*> (c))
            if (const int t = target::indexOf (k->getParameter().getParameterID()); t >= 0
                && std::none_of (bound.begin(), bound.end(), [k] (const Bound& b) { return b.knob == k; }))
                bind (*k, t);
        for (auto* child : c->getChildren()) stack.push_back (child);
    }
    if (dragSource >= 0)
        if (auto* container = dynamic_cast<juce::DragAndDropContainer*> (root.findParentComponentOfClass<juce::AudioProcessorEditor>()); container != nullptr && ! container->isDragAndDropActive())
            setDragSource (-1);
}

void ModBinder::bind (st::Knob& k, int t)
{
    bound.push_back ({ &k, t });
    k.setModulationSource ([this, knob = &k, t] { return getDisplay (t, knob->getNormalised()); });
    k.onModulationDropped = [this, t] (int source) { connect (source, t); setDragSource (-1); };
    k.onModulationDepthBegin = [this] { proc.patch.beginStep ("Modulation depth"); };
    k.onModulationDepthDrag = [this, t] (float d)
    {
        for (auto& r : proc.patch.getRoutesTo (t)) { r.depth = juce::jlimit (-1.0f, 1.0f, r.depth + d); proc.patch.setRoute (r); }
    };
    k.extendContextMenu = [this, previous = k.extendContextMenu, t] (juce::PopupMenu& m) { if (previous) previous (m); addMenuItems (m, t); };
    if (dragSource >= 0) k.setModulationDropHint (true, style::modSource (dragSource));
}

st::ModulationDisplay ModBinder::getDisplay (int t, float base) const
{
    st::ModulationDisplay d;
    float lo = 0.0f, hi = 0.0f;
    for (auto& r : routes)
    {
        if (r.target != t || ! r.on) continue;
        const float from = r.bipolar || isNaturallyBipolar (r.source) ? -r.depth : 0.0f;
        lo += juce::jmin (from, r.depth);
        hi += juce::jmax (from, r.depth);
        if (! d.active) d.colour = style::modSource (r.source);
        d.active = true;
    }
    if (! d.active) return d;
    d.lo = juce::jlimit (0.0f, 1.0f, base + lo);
    d.hi = juce::jlimit (0.0f, 1.0f, base + hi);
    const auto& f = proc.engine.feedback;
    d.current = f.newest.load (std::memory_order_relaxed) >= 0 ? f.values[(size_t) t].load (std::memory_order_relaxed) : base;
    return d;
}

void ModBinder::connect (int source, int t)
{
    if (! juce::isPositiveAndBelow (source, (int) kNumModSources) || proc.patch.getRoute (source, t)) return;
    const bool pitch = t < target::subLevel && (t % target::numPerSource == target::coarse || t % target::numPerSource == target::fine);
    proc.patch.beginStep (proc.patch.getSourceName (source) + " to " + proc.param (target::id (t)).getName (48));
    proc.patch.setRoute ({ source, t, pitch ? 0.25f : 0.4f, pitch, true });
}

void ModBinder::addMenuItems (juce::PopupMenu& menu, int t)
{
    juce::WeakReference<ModBinder> weak (this);
    const auto here = proc.patch.getRoutesTo (t);
    auto& patch = proc.patch;
    menu.addSeparator();
    menu.addSectionHeader ("Modulation");
    for (const auto& r : here)
    {
        juce::PopupMenu sub;
        auto edit = [weak, r] (const char* name, const std::function<void (ModRoute&)>& change)
        {
            return [weak, r, step = juce::String (name), change] { if (weak != nullptr) { auto c = r; change (c); weak->proc.patch.beginStep (step); weak->proc.patch.setRoute (c); } };
        };
        sub.addItem ("On", true, r.on, edit ("Modulation on or off", [] (ModRoute& c) { c.on = ! c.on; }));
        sub.addItem ("Both directions", ! isNaturallyBipolar (r.source), r.bipolar || isNaturallyBipolar (r.source), edit ("Modulation direction", [] (ModRoute& c) { c.bipolar = ! c.bipolar; }));
        sub.addItem ("Turn around", edit ("Modulation depth", [] (ModRoute& c) { c.depth = -c.depth; }));
        juce::PopupMenu depth;
        for (int d : { 100, 75, 50, 40, 25, 10, 5, -5, -10, -25, -40, -50, -75, -100 })
            depth.addItem ((d > 0 ? "+" : "") + style::minus (juce::String (d)) + "%", true, juce::roundToInt (r.depth * 100.0f) == d, edit ("Modulation depth", [d] (ModRoute& c) { c.depth = (float) d * 0.01f; }));
        sub.addSubMenu ("Depth", depth);
        sub.addSeparator();
        sub.addItem ("Remove", [weak, r] { if (weak != nullptr) { weak->proc.patch.beginStep ("Remove modulation"); weak->proc.patch.removeRoute (r.source, r.target); } });
        menu.addSubMenu (patch.getSourceName (r.source) + "   " + (r.depth > 0 ? "+" : "") + style::minus (juce::String (juce::roundToInt (r.depth * 100.0f))) + "%", sub);
    }
    juce::PopupMenu add;
    auto item = [&] (juce::PopupMenu& m, int s)
    {
        const bool there = std::any_of (here.begin(), here.end(), [s] (auto& r) { return r.source == s; });
        m.addItem (patch.getSourceName (s), ! there, there, [weak, s, t] { if (weak != nullptr) weak->connect (s, t); });
    };
    juce::PopupMenu env, lfo, macro, played;
    for (int s = srcEnv; s < srcLfo; ++s) item (env, s);
    for (int s = srcLfo; s < srcMacro; ++s) item (lfo, s);
    for (int s = srcMacro; s < srcVelocity; ++s) item (macro, s);
    for (int s = srcVelocity; s < kNumModSources; ++s) item (played, s);
    add.addSubMenu ("Envelopes", env); add.addSubMenu ("LFOs", lfo); add.addSubMenu ("Macros", macro); add.addSubMenu ("Played", played);
    menu.addSubMenu ("Modulate with", add);
    if (here.size() > 1) menu.addItem ("Remove all modulation", [weak, t] { if (weak != nullptr) { weak->proc.patch.beginStep ("Remove modulation"); weak->proc.patch.removeRoutesTo (t); } });
}

void ModBinder::setDragSource (int s)
{
    if (s == dragSource) return;
    dragSource = s;
    for (auto& b : bound) if (b.knob != nullptr) b.knob->setModulationDropHint (s >= 0, s >= 0 ? style::modSource (s) : juce::Colour());
}

} // namespace stsynth
