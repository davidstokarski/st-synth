#include "Patch.h"

namespace stsynth
{

/*  In the state:  <PATCH fx="0,1,.." path="x,y;.." chords="root,bass,mask;.." chord="0">
                       <ROUTE source="env2" target="a_pos" depth="0.4" bipolar="0" on="1"/>
                       <LFO id="1" points="x,y,curve;.."/>  <CLIP id="1" bars="4" notes="start,length,note,velocity;.."/>
                       <MACRO id="1" name="Open"/>  <SOURCE id="a" table=".." spectrum=".." sample=".."/>  </PATCH>  */
namespace
{
    const juce::Identifier tPatch ("PATCH"), tRoute ("ROUTE"), tLfo ("LFO"), tClip ("CLIP"), tMacro ("MACRO"), tSource ("SOURCE");
    const juce::Identifier pId ("id"), pSource ("source"), pTarget ("target"), pDepth ("depth"), pBipolar ("bipolar"), pOn ("on"), pPoints ("points"),
                           pBars ("bars"), pNotes ("notes"), pName ("name"), pFx ("fx"), pPath ("path"), pChords ("chords"), pChord ("chord"),
                           pTable ("table"), pSpectrum ("spectrum"), pSample ("sample");

    juce::ValueTree patchOf (juce::ValueTree state, juce::UndoManager* um) { return state.getOrCreateChildWithName (tPatch, um); }
    juce::ValueTree childWithId (const juce::ValueTree& patch, const juce::Identifier& type, const juce::String& id)
    {
        for (const auto& c : patch) if (c.hasType (type) && c[pId].toString() == id) return c;
        return {};
    }
    juce::ValueTree makeChild (juce::ValueTree patch, const juce::Identifier& type, const juce::String& id, juce::UndoManager* um)
    {
        auto c = childWithId (patch, type, id);
        if (! c.isValid()) { c = juce::ValueTree (type); c.setProperty (pId, id, nullptr); patch.appendChild (c, um); }
        return c;
    }
    juce::ValueTree findRoute (const juce::ValueTree& patch, int source, int target)
    {
        const auto s = modSourceKey (source), t = target::id (target);
        for (const auto& c : patch) if (c.hasType (tRoute) && c[pSource].toString() == s && c[pTarget].toString() == t) return c;
        return {};
    }
    ModRoute routeFrom (const juce::ValueTree& c)
    {
        return { modSourceFromKey (c[pSource].toString()), target::indexOf (c[pTarget].toString()), juce::jlimit (-1.0f, 1.0f, (float) c[pDepth]),
                 (bool) c.getProperty (pBipolar, false), (bool) c.getProperty (pOn, true) };
    }
    bool isRoute (const ModRoute& r) { return juce::isPositiveAndBelow (r.source, (int) kNumModSources) && juce::isPositiveAndBelow (r.target, target::count); }

    /** "a,b;c,d" -> rows of numbers */
    std::vector<std::vector<float>> rows (const juce::String& text)
    {
        std::vector<std::vector<float>> out;
        for (auto& row : juce::StringArray::fromTokens (text, ";", ""))
        {
            if (row.trim().isEmpty()) continue;
            out.emplace_back();
            for (auto& n : juce::StringArray::fromTokens (row, ",", "")) { const float v = n.getFloatValue(); out.back().push_back (std::isfinite (v) ? v : 0.0f); }
        }
        return out;
    }
    juce::String num (float v) { return juce::String (v, 5).trimCharactersAtEnd ("0").trimCharactersAtEnd ("."); }
    float at (const std::vector<float>& r, size_t i, float def) { return i < r.size() ? r[i] : def; }

    Shape shapeFrom (const juce::String& text)
    {
        Shape s;
        float last = 0.0f;
        for (auto& r : rows (text))
        {
            if (s.count == kMaxShapePoints) break;
            const float x = juce::jlimit (last, 1.0f, at (r, 0, 0.0f));
            s.points[(size_t) s.count++] = { x, juce::jlimit (0.0f, 1.0f, at (r, 1, 0.0f)), juce::jlimit (-1.0f, 1.0f, at (r, 2, 0.0f)) };
            last = x;
        }
        if (s.count < 2) return Patch::defaultShape();
        s.points[0].x = 0.0f;
        s.points[(size_t) s.count - 1].x = 1.0f;
        return s;
    }
    juce::String textOf (const Shape& s)
    {
        juce::StringArray a;
        for (int i = 0; i < s.count; ++i) { auto& p = s.points[(size_t) i]; a.add (num (p.x) + "," + num (p.y) + "," + num (p.curve)); }
        return a.joinIntoString (";");
    }
    PathData pathFrom (const juce::String& text)
    {
        PathData p;
        for (auto& r : rows (text)) if (p.count < kMaxPathPoints) p.points[(size_t) p.count++] = { juce::jlimit (0.0f, 1.0f, at (r, 0, 0.5f)), juce::jlimit (0.0f, 1.0f, at (r, 1, 0.5f)) };
        return p.count > 0 ? p : Patch::defaultPath();
    }
    juce::String textOf (const PathData& p)
    {
        juce::StringArray a;
        for (int i = 0; i < p.count; ++i) a.add (num (p.points[(size_t) i].x) + "," + num (p.points[(size_t) i].y));
        return a.joinIntoString (";");
    }
    std::vector<Chord> chordsFrom (const juce::String& text)
    {
        std::vector<Chord> v;
        for (auto& r : rows (text))
            if ((int) v.size() < kMaxChords)
                v.push_back ({ juce::jlimit (0, 11, (int) at (r, 0, 0.0f)), juce::jlimit (0, 11, (int) at (r, 1, 0.0f)), (std::uint16_t) (juce::jlimit (0, 4095, (int) at (r, 2, 0.0f))) });
        return v;
    }
    juce::String textOf (const std::vector<Chord>& v)
    {
        juce::StringArray a;
        for (auto& c : v) if (a.size() < kMaxChords) a.add (juce::String (c.root) + "," + juce::String (c.bass) + "," + juce::String ((int) c.mask));
        return a.joinIntoString (";");
    }
    int allowedBars (int b) { return b >= 8 ? 8 : b >= 4 ? 4 : b >= 2 ? 2 : 1; }
    Clip clipFrom (const juce::ValueTree& t)
    {
        Clip c;
        c.bars = allowedBars ((int) t.getProperty (pBars, 1));
        const float end = (float) c.bars * 4.0f;
        for (auto& r : rows (t[pNotes].toString()))
        {
            if (c.count == kMaxClipNotes) break;
            const float start = at (r, 0, 0.0f);
            if (start < 0.0f || start >= end) continue;
            c.notes[(size_t) c.count++] = { start, juce::jlimit (0.02f, end - start, at (r, 1, 0.25f)), juce::jlimit (0, 127, (int) at (r, 2, 60.0f)), juce::jlimit (0.0f, 1.0f, at (r, 3, 0.8f)) };
        }
        std::stable_sort (c.notes.begin(), c.notes.begin() + c.count, [] (const ClipNote& a, const ClipNote& b) { return a.start < b.start; });
        return c;
    }
    juce::String textOf (const Clip& c)
    {
        juce::StringArray a;
        for (int i = 0; i < c.count; ++i) { auto& n = c.notes[(size_t) i]; a.add (num (n.start) + "," + num (n.length) + "," + juce::String (n.note) + "," + num (n.velocity)); }
        return a.joinIntoString (";");
    }
    std::array<int, kNumFx> orderFrom (const juce::String& text)
    {
        std::array<int, kNumFx> o {};
        std::array<bool, kNumFx> seen {};
        int n = 0;
        for (auto& t : juce::StringArray::fromTokens (text, ",", ""))
            if (const int i = t.getIntValue(); t.isNotEmpty() && juce::isPositiveAndBelow (i, kNumFx) && ! seen[(size_t) i]) { seen[(size_t) i] = true; o[(size_t) n++] = i; }
        for (int i = 0; i < kNumFx; ++i) if (! seen[(size_t) i]) o[(size_t) n++] = i;
        return o;
    }
    juce::String textOf (const std::array<int, kNumFx>& o) { juce::StringArray a; for (int i : o) a.add (juce::String (i)); return a.joinIntoString (","); }
    juce::String sourceId (int s) { return juce::String::charToString ((juce::juce_wchar) ('a' + s)); }

    void putRoute (juce::ValueTree patch, const ModRoute& r, juce::UndoManager* um)
    {
        auto c = findRoute (patch, r.source, r.target);
        const bool isNew = ! c.isValid();
        if (isNew) { c = juce::ValueTree (tRoute); c.setProperty (pSource, modSourceKey (r.source), nullptr); c.setProperty (pTarget, target::id (r.target), nullptr); }
        auto* u = isNew ? nullptr : um;
        c.setProperty (pDepth, juce::jlimit (-1.0f, 1.0f, r.depth), u);
        c.setProperty (pBipolar, r.bipolar, u);
        c.setProperty (pOn, r.on, u);
        if (isNew) patch.appendChild (c, um);
    }
    void putClip (juce::ValueTree patch, int slot, const Clip& c, juce::UndoManager* um)
    {
        auto t = makeChild (patch, tClip, juce::String (slot + 1), um);
        t.setProperty (pBars, allowedBars (c.bars), um);
        t.setProperty (pNotes, textOf (c), um);
    }
    void putContent (juce::ValueTree patch, int source, const SourceContent& c, juce::UndoManager* um)
    {
        auto t = makeChild (patch, tSource, sourceId (source), um);
        t.setProperty (pTable, c.table, um);
        t.setProperty (pSpectrum, c.spectrum, um);
        t.setProperty (pSample, c.sample, um);
    }
}

float Shape::at (float x) const noexcept
{
    if (count <= 0) return 0.0f;
    x = juce::jlimit (0.0f, 1.0f, x);
    for (int i = 0; i + 1 < count; ++i)
    {
        const auto& a = points[(size_t) i];
        const auto& b = points[(size_t) i + 1];
        if (x <= b.x || i + 2 == count)
        {
            const float w = b.x - a.x;
            return w <= 1.0e-6f ? b.y : a.y + (b.y - a.y) * curved (juce::jlimit (0.0f, 1.0f, (x - a.x) / w), a.curve);
        }
    }
    return points[(size_t) count - 1].y;
}

Shape Patch::defaultShape() { Shape s; s.count = 3; s.points[0] = { 0.0f, 0.0f, 0.0f }; s.points[1] = { 0.5f, 1.0f, 0.0f }; s.points[2] = { 1.0f, 0.0f, 0.0f }; return s; }
PathData Patch::defaultPath()
{
    PathData p;
    for (auto& m : { MapPoint { 0.31f, 0.35f }, { 0.476f, 0.231f }, { 0.632f, 0.311f }, { 0.705f, 0.522f }, { 0.622f, 0.743f }, { 0.449f, 0.733f }, { 0.331f, 0.582f } }) p.points[(size_t) p.count++] = m;
    return p;
}
SourceContent Patch::defaultContent (int s)
{
    static const char* const tables[] = { "Basic Shapes", "Vowel Fold", "Basic Shapes", "Basic Shapes" };
    static const char* const samples[] = { "Felt Room", "Felt Room", "Dust", "Felt Room" };
    return { "factory:" + juce::String (tables[s]), "factory:Glass Choir", "factory:" + juce::String (samples[s]) };
}

//==============================================================================
Patch::Patch (juce::AudioProcessorValueTreeState& s, juce::UndoManager& um) : apvts (s), undo (um)
{
    apvts.state.addListener (this);
    if (auto* source = dynamic_cast<st::SessionListener::Source*> (&apvts.processor)) source->addSessionListener (this);
    publish (apvts.state);
}
Patch::~Patch()
{
    if (auto* source = dynamic_cast<st::SessionListener::Source*> (&apvts.processor)) source->removeSessionListener (this);
    apvts.state.removeListener (this);
}
bool Patch::isOurs (const juce::ValueTree& t) { return t.hasType (tPatch) || t.getParent().hasType (tPatch); }
void Patch::beginStep (const juce::String& name)
{
    st::StateUndoManager::takeValuesOf (&undo);         // what changed until now belongs to the step before
    undo.beginNewTransaction (name);
}
void Patch::changed() { publish (apvts.state); sendChangeMessage(); }
void Patch::sessionArrived (const juce::ValueTree& state)
{
    publish (state);
    if (onStateArrived) onStateArrived (state);
}
void Patch::publish (const juce::ValueTree& state)
{
    const juce::ScopedLock sl (publishLock);
    const auto data = std::make_unique<PatchData> (read (state));
    const juce::SpinLock::ScopedLockType hl (handover);
    pending = *data;
    fresh.store (true, std::memory_order_release);
}
bool Patch::take (PatchData& data) noexcept
{
    if (! fresh.load (std::memory_order_acquire)) return false;
    const juce::SpinLock::ScopedTryLockType tl (handover);
    if (! tl.isLocked()) return false;
    data = pending;
    fresh.store (false, std::memory_order_release);
    return true;
}

PatchData Patch::read (const juce::ValueTree& state)
{
    PatchData d;
    const auto patch = state.getChildWithName (tPatch);
    d.shapes.fill (defaultShape());
    for (const auto& c : patch)
    {
        if (c.hasType (tRoute))
        {
            const auto r = routeFrom (c);
            if (r.on && isRoute (r) && d.numRoutes < kMaxRoutes) d.routes[(size_t) d.numRoutes++] = r;
        }
        else if (c.hasType (tLfo))
        {
            if (const int i = (int) c[pId] - 1; juce::isPositiveAndBelow (i, kNumLfos)) d.shapes[(size_t) i] = shapeFrom (c[pPoints].toString());
        }
        else if (c.hasType (tClip))
        {
            if (const int i = (int) c[pId] - 1; juce::isPositiveAndBelow (i, kNumClips)) d.clips[(size_t) i] = clipFrom (c);
        }
    }
    d.path = pathFrom (patch[pPath].toString());
    for (auto& c : chordsFrom (patch[pChords].toString())) d.chords[(size_t) d.numChords++] = c;
    d.fxOrder = orderFrom (patch[pFx].toString());
    return d;
}
SourceContent Patch::readContent (const juce::ValueTree& state, int s)
{
    auto c = defaultContent (s);
    if (const auto t = childWithId (state.getChildWithName (tPatch), tSource, sourceId (s)); t.isValid())
    {
        if (const auto v = t[pTable].toString(); v.isNotEmpty()) c.table = v;
        if (const auto v = t[pSpectrum].toString(); v.isNotEmpty()) c.spectrum = v;
        if (const auto v = t[pSample].toString(); v.isNotEmpty()) c.sample = v;
    }
    return c;
}

//==============================================================================
std::vector<ModRoute> Patch::getRoutes() const
{
    std::vector<ModRoute> v;
    for (const auto& c : apvts.state.getChildWithName (tPatch)) if (c.hasType (tRoute)) if (const auto r = routeFrom (c); isRoute (r)) v.push_back (r);
    return v;
}
std::vector<ModRoute> Patch::getRoutesTo (int t) const   { auto v = getRoutes(); std::erase_if (v, [t] (auto& r) { return r.target != t; }); return v; }
std::vector<ModRoute> Patch::getRoutesFrom (int s) const { auto v = getRoutes(); std::erase_if (v, [s] (auto& r) { return r.source != s; }); return v; }
std::optional<ModRoute> Patch::getRoute (int s, int t) const
{
    if (const auto c = findRoute (apvts.state.getChildWithName (tPatch), s, t); c.isValid()) return routeFrom (c);
    return {};
}
bool Patch::setRoute (const ModRoute& r)
{
    if (! isRoute (r) || (! getRoute (r.source, r.target) && (int) getRoutes().size() >= kMaxRoutes)) return false;
    putRoute (patchOf (apvts.state, &undo), r, &undo);
    return true;
}
void Patch::removeRoute (int s, int t) { auto p = apvts.state.getChildWithName (tPatch); if (auto c = findRoute (p, s, t); c.isValid()) p.removeChild (c, &undo); }
void Patch::removeRoutesTo (int t)     { for (auto& r : getRoutesTo (t)) removeRoute (r.source, r.target); }
void Patch::removeRoutesFrom (int s)   { for (auto& r : getRoutesFrom (s)) removeRoute (r.source, r.target); }

Shape Patch::getShape (int l) const
{
    const auto t = childWithId (apvts.state.getChildWithName (tPatch), tLfo, juce::String (l + 1));
    return t.isValid() ? shapeFrom (t[pPoints].toString()) : defaultShape();
}
void Patch::setShape (int l, const Shape& s) { makeChild (patchOf (apvts.state, &undo), tLfo, juce::String (l + 1), &undo).setProperty (pPoints, textOf (s), &undo); }
PathData Patch::getPath() const { return pathFrom (apvts.state.getChildWithName (tPatch)[pPath].toString()); }
void Patch::setPath (const PathData& p) { patchOf (apvts.state, &undo).setProperty (pPath, textOf (p), &undo); }
std::vector<Chord> Patch::getChords() const { return chordsFrom (apvts.state.getChildWithName (tPatch)[pChords].toString()); }
void Patch::setChords (const std::vector<Chord>& c) { patchOf (apvts.state, &undo).setProperty (pChords, textOf (c), &undo); }
int Patch::getSelectedChord() const { return juce::jlimit (0, juce::jmax (0, (int) getChords().size() - 1), (int) apvts.state.getChildWithName (tPatch).getProperty (pChord, 0)); }
void Patch::setSelectedChord (int i) { patchOf (apvts.state, nullptr).setProperty (pChord, i, nullptr); }
Clip Patch::getClip (int slot) const { return clipFrom (childWithId (apvts.state.getChildWithName (tPatch), tClip, juce::String (slot + 1))); }
void Patch::setClip (int slot, const Clip& c) { putClip (patchOf (apvts.state, &undo), slot, c, &undo); }
std::array<int, kNumFx> Patch::getFxOrder() const { return orderFrom (apvts.state.getChildWithName (tPatch)[pFx].toString()); }
void Patch::setFxOrder (const std::array<int, kNumFx>& o) { patchOf (apvts.state, &undo).setProperty (pFx, textOf (o), &undo); }
juce::String Patch::getMacroName (int m) const
{
    const auto n = childWithId (apvts.state.getChildWithName (tPatch), tMacro, juce::String (m + 1))[pName].toString();
    return n.isNotEmpty() ? n : modSourceName (srcMacro + m);
}
void Patch::setMacroName (int m, const juce::String& n) { makeChild (patchOf (apvts.state, &undo), tMacro, juce::String (m + 1), &undo).setProperty (pName, n.trim().substring (0, 24), &undo); }
SourceContent Patch::getContent (int s) const { return readContent (apvts.state, s); }
void Patch::setContent (int s, const SourceContent& c) { putContent (patchOf (apvts.state, &undo), s, c, &undo); }
void Patch::setRoot (int s, int note)
{
    auto* p = apvts.getParameter (ids::source (s, "root"));
    const float v = p->convertTo0to1 ((float) note);
    if (juce::approximatelyEqual (v, p->getValue())) return;
    p->beginChangeGesture();
    p->setValueNotifyingHost (v);
    p->endChangeGesture();
    st::StateUndoManager::takeValuesOf (&undo);
}
juce::String Patch::getSourceName (int s) const { return s >= srcMacro && s < srcVelocity ? getMacroName (s - srcMacro) : modSourceName (s); }

//==============================================================================
void Patch::writeRoute (juce::ValueTree& s, const ModRoute& r)                 { jassert (isRoute (r)); putRoute (patchOf (s, nullptr), r, nullptr); }
void Patch::writeShape (juce::ValueTree& s, int l, const Shape& v)             { makeChild (patchOf (s, nullptr), tLfo, juce::String (l + 1), nullptr).setProperty (pPoints, textOf (v), nullptr); }
void Patch::writePath (juce::ValueTree& s, const PathData& p)                  { patchOf (s, nullptr).setProperty (pPath, textOf (p), nullptr); }
void Patch::writeChords (juce::ValueTree& s, const std::vector<Chord>& c)      { patchOf (s, nullptr).setProperty (pChords, textOf (c), nullptr); }
void Patch::writeClip (juce::ValueTree& s, int slot, const Clip& c)            { putClip (patchOf (s, nullptr), slot, c, nullptr); }
void Patch::writeFxOrder (juce::ValueTree& s, const std::array<int, kNumFx>& o){ patchOf (s, nullptr).setProperty (pFx, textOf (o), nullptr); }
void Patch::writeMacroName (juce::ValueTree& s, int m, const juce::String& n)  { makeChild (patchOf (s, nullptr), tMacro, juce::String (m + 1), nullptr).setProperty (pName, n, nullptr); }
void Patch::writeContent (juce::ValueTree& s, int i, const SourceContent& c)   { putContent (patchOf (s, nullptr), i, c, nullptr); }

} // namespace stsynth
