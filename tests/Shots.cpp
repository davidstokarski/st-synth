#include "Harness.h"
#include <st_shell/testing/st_gestures.h>

/*  States of the window for --snapshot. `demo` is the preset the design was drawn with ("Velvet Engine"), so that a picture can be laid
    next to docs/design/. Every panel's own states are registered in a file of their own (tests/Shots<Name>.cpp). */

using namespace stsynth;

static void demo (StSynthProcessor& p) { p.presets.loadPreset (1); }

static test::Shot init ("init", {});
static test::Shot home ("home", demo);
static test::Shot homeSmall ("home75", demo, {}, 0.75f);
static test::Shot chord ("chord", [] (StSynthProcessor& p) { demo (p); test::set (p, ids::chord ("one"), 1); test::set (p, ids::chord ("keys"), 1); }, [] (StSynthEditor& e) { e.showView (ViewKind::chord); });
static test::Shot chordSmall ("chord75", [] (StSynthProcessor& p) { demo (p); test::set (p, ids::chord ("one"), 1); test::set (p, ids::chord ("keys"), 1); }, [] (StSynthEditor& e) { e.showView (ViewKind::chord); }, 0.75f);
static test::Shot blend ("blend", demo, [] (StSynthEditor& e) { e.showView (ViewKind::blend); });
static test::Shot blendSmall ("blend75", demo, [] (StSynthEditor& e) { e.showView (ViewKind::blend); }, 0.75f);
static test::Shot matrix ("popover-matrix", demo, [] (StSynthEditor& e) { e.showMatrix(); });
static test::Shot clip ("popover-clip", demo, [] (StSynthEditor& e) { e.showClip(); });
static test::Shot arp ("popover-arp", demo, [] (StSynthEditor& e)
{
    PlayStrip* strip = nullptr;
    std::function<void (juce::Component&)> walk = [&] (juce::Component& c) { if (auto* s = dynamic_cast<PlayStrip*> (&c)) strip = s; for (auto* k : c.getChildren()) walk (*k); };
    walk (e);
    if (strip != nullptr) st::testing::click (*strip, { 100.0f, 38.0f });
});
static test::Shot table ("popover-table", demo, [] (StSynthEditor& e) { e.showContentEditor (0); });
static test::Shot sample ("popover-sample", demo, [] (StSynthEditor& e) { e.showContentEditor (3); });
static test::Shot home60 ("home60", demo, {}, 0.6f);
static test::Shot home200 ("home200", demo, {}, 2.0f);
static test::Shot chord60 ("chord60", demo, [] (StSynthEditor& e) { e.showView (ViewKind::chord); }, 0.6f);
static test::Shot blend60 ("blend60", demo, [] (StSynthEditor& e) { e.showView (ViewKind::blend); }, 0.6f);
