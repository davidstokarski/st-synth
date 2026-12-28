#pragma once
#include "../FactoryPresets.h"

/*  What the preset files share. A preset is a list of parameters that differ from Init (plain units) and a function that writes the
    rest (routes, content, shapes, path, chords, clips, macro names) into its state. One file per group of categories.

    tests/PresetTests.cpp plays each of them and wants: at least four named macros that are heard, a loudness between kQuietest and
    kLoudest, no peak above 0 dBFS, sounds that exist, and the root of a built-in recording (all C3 except "Deep Current": 36). */

namespace stsynth::presets
{
/** The order of the preset menu, after Pads: Velvet Engine, which every new instance opens with, comes first and is one. */
inline const juce::StringArray kCategories { "Basses", "Guitar Layers", "Leads", "Plucks", "Keys", "Pads", "Strings & Brass", "Chords", "Sequences", "Textures", "Hits" };
constexpr float kQuietest = -21.0f, kLoudest = -14.0f;      // LUFS of the phrase its category is played with (tests/Audition.cpp)

void addBasses (st::PresetManager&);
void addGuitars (st::PresetManager&);
void addLeads (st::PresetManager&);
void addPlucks (st::PresetManager&);
void addKeys (st::PresetManager&);
void addPads (st::PresetManager&);
void addStrings (st::PresetManager&);
void addChords (st::PresetManager&);
void addSequences (st::PresetManager&);
void addTextures (st::PresetManager&);
void addHits (st::PresetManager&);

using List = std::vector<std::pair<juce::String, float>>;
using State = juce::ValueTree;

inline juce::String s (int source, const char* x) { return ids::source (source, x); }
inline juce::String f (int filter, const char* x) { return ids::filter (filter, x); }
inline juce::String e (int env, const char* x)    { return ids::env (env, x); }
inline juce::String l (int lfo, const char* x)    { return ids::lfo (lfo, x); }
inline float div (const char* name)               { return (float) divisionIndex (name); }
template <typename Choice> float is (Choice c) { return (float) (int) c; }

/** source -> parameter, depth in % of the parameter's travel; `both`: swings around the knob. */
inline void route (State& state, int source, const juce::String& id, float percent, bool both = false)
{
    const int t = target::indexOf (id);
    jassert (t >= 0);
    Patch::writeRoute (state, { source, t, percent * 0.01f, both, true });
}
inline void content (State& state, int source, const char* table, const char* spectrum, const char* sample)
{
    auto c = Patch::defaultContent (source);
    if (table != nullptr)    c.table = "factory:" + juce::String (table);
    if (spectrum != nullptr) c.spectrum = "factory:" + juce::String (spectrum);
    if (sample != nullptr)   c.sample = "factory:" + juce::String (sample);
    Patch::writeContent (state, source, c);
}
inline void shape (State& state, int lfo, std::initializer_list<ShapePoint> points)
{
    Shape sh;
    for (auto& p : points) sh.points[(size_t) sh.count++] = p;
    Patch::writeShape (state, lfo, sh);
}
inline void path (State& state, std::initializer_list<MapPoint> points)
{
    PathData d;
    for (auto& p : points) d.points[(size_t) d.count++] = p;
    Patch::writePath (state, d);
}
inline void macros (State& state, std::initializer_list<const char*> names) { int m = 0; for (auto* n : names) Patch::writeMacroName (state, m++, n); }
/** Notes as { start, length (quarter notes), note (60 = the key that is held), velocity }. */
inline void clip (State& state, int slot, int bars, std::initializer_list<ClipNote> notes)
{
    Clip c;
    c.bars = bars;
    for (auto& n : notes) c.notes[(size_t) c.count++] = n;
    Patch::writeClip (state, slot, c);
}
inline Chord chord (int root, int bass, std::initializer_list<int> pitchClasses)
{
    Chord c { root, bass, 0 };
    for (int p : pitchClasses) c.mask = (std::uint16_t) (c.mask | (1 << p));
    return c;
}

} // namespace stsynth::presets
