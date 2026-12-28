#include "Harness.h"

/*  Factory presets as they open: three of each category, one in each view, a chord held. "presets-<category>-<n>-<view>". */

using namespace stsynth;

namespace
{
struct PresetShots
{
    std::vector<std::unique_ptr<test::Shot>> shots;
    std::deque<std::string> names;
    PresetShots()
    {
        static constexpr const char* const categories[] = { "Basses", "Guitar Layers", "Leads", "Plucks", "Keys", "Pads", "Strings & Brass", "Chords", "Sequences", "Textures", "Hits" };
        static constexpr const char* const views[] = { "home", "chord", "blend" };
        int count = 0;
        for (auto* category : categories)
            for (int n = 0; n < 3; ++n)
            {
                const int view = (n + count / 3) % 3, which = 2 + 3 * n;
                ++count;
                names.push_back (("presets-" + juce::String (category).upToFirstOccurrenceOf (" ", false, false).toLowerCase() + "-" + juce::String (n + 1) + "-" + views[view]).toStdString());
                shots.push_back (std::make_unique<test::Shot> (names.back().c_str(), [category, which, n] (StSynthProcessor& p)
                {
                    const auto& all = p.presets.getPresets();
                    std::vector<int> here;
                    for (int i = 0; i < (int) all.size(); ++i) if (all[(size_t) i].category == category) here.push_back (i);
                    p.presets.loadPreset (here[(size_t) ((int) here.size() > 8 ? which : n)]);       // a small category: its first three
                    test::pumpUntilReady (p);
                }, [view] (StSynthEditor& e) { e.showView ((ViewKind) view); }, 1.0f, 90));
            }
    }
} presetShots;
}
