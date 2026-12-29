#include "Harness.h"
#include <ui/Silk.h>
#include <ui/LiveSound.h>

/** The sheet the views stand on, and the light in it. */
namespace
{
using namespace stsynth;
using test::check;

/** A view with nothing but the sheet, somewhere in a window. */
struct Sheet
{
    struct Page : View
    {
        Silk silk;
        bool lit = true;
        Page (StSynthProcessor& proc, Silk::Page which) : silk (proc, which, *this) { setSize (1280, 622); }
        void tick (double) override {}
        void paintStill (juce::Graphics& g) override { g.fillAll (juce::Colours::black); silk.paintSheet (g); }
        void paintLive (juce::Graphics& g) override { if (lit) silk.paint (g); }
        juce::Rectangle<int> getCovered() const override { return lit ? silk.getArea() : juce::Rectangle<int>(); }
    };
    test::InitSynth p;
    juce::Component window;
    Page page;
    Silk& silk = page.silk;
    explicit Sheet (Silk::Page which = Silk::Page::home) : page (p, which)
    {
        window.setSize (1280, 666);
        window.addAndMakeVisible (page);
        page.setTopLeftPosition (0, 44);
        for (int s = 0; s < kNumSources; ++s) loudness (s, 0.0f);
    }

    void loudness (int s, float peak)
    {
        p.engine.feedback.sourceLevel[(size_t) s] = peak;
        p.engine.feedback.sourceLevelRight[(size_t) s] = peak;
    }
    /** Pictures that were made in this time. */
    int run (double seconds) { int n = 0; for (int i = 0; i < juce::roundToInt (seconds * 60.0); ++i) n += silk.tick (1.0 / 60.0) ? 1 : 0; return n; }
    /** The view, 1280 units wide, `scale` pixels per unit. */
    juce::Image look (float scale = 1.0f) { return window.createComponentSnapshot (page.getBounds(), true, scale); }
    juce::Image lookAtWindow (float scale) { return window.createComponentSnapshot (window.getLocalBounds(), true, scale); }
};
/** Mean of how far the strongest of red, green and blue lies above the weakest. */
float colourIn (const juce::Image& image, juce::Rectangle<int> r)
{
    float sum = 0.0f;
    for (int y = r.getY(); y < r.getBottom(); ++y)
        for (int x = r.getX(); x < r.getRight(); ++x)
        {
            const auto c = image.getPixelAt (x, y);
            sum += (float) (juce::jmax (c.getRed(), c.getGreen(), c.getBlue()) - juce::jmin (c.getRed(), c.getGreen(), c.getBlue()));
        }
    return sum / (float) (r.getWidth() * r.getHeight());
}
int largestDifference (const juce::Image& a, const juce::Image& b, juce::Rectangle<int> r)
{
    int most = 0;
    for (int y = r.getY(); y < r.getBottom(); ++y)
        for (int x = r.getX(); x < r.getRight(); ++x)
        {
            const auto c = a.getPixelAt (x, y), d = b.getPixelAt (x, y);
            most = juce::jmax (most, std::abs (c.getRed() - d.getRed()), std::abs (c.getGreen() - d.getGreen()), std::abs (c.getBlue() - d.getBlue()));
        }
    return most;
}

test::Suite subAlone ("silk: the sub's veil moves with the sub, whatever else is on", []
{
    Sheet s;
    for (int i = 0; i < kNumSources; ++i) test::set (s.p, ids::source (i, "on"), 0.0f);
    test::set (s.p, ids::sub ("on"), 1.0f);
    test::set (s.p, ids::sub ("route"), (float) (int) Route::filter1);
    auto& feedback = s.p.engine.feedback;
    feedback.values[(size_t) target::subLevel] = 1.0f;
    s.run (3.0);
    check (s.run (1.0) == 0, "no pictures without sound");
    feedback.voices[0].level = 0.8f;
    const int sounding = s.run (2.0);
    check (sounding > 15 && sounding < 45, juce::String (sounding) + " pictures in two seconds of sound");
    feedback.values[(size_t) target::subLevel] = 0.0f;
    s.run (6.0);
    check (s.run (1.0) == 0, "turned down it rests, though the note is held");
});

test::Suite routes ("silk: the veils hang where the sound goes", []
{
    Sheet s;
    auto is = [&] (int source, float first, float second, const juce::String& what)
    {
        const float a = s.silk.getStrength (source, 0), b = s.silk.getStrength (source, 1);
        check (std::abs (a - first) < 0.01f && std::abs (b - second) < 0.01f, what + ": " + juce::String (a, 2) + ", " + juce::String (b, 2));
    };
    for (int i = 0; i <= kNumSources; ++i)
    {
        auto id = [i] (const char* t) { return i == Silk::kSub ? ids::sub (t) : ids::source (i, t); };
        const auto name = i == Silk::kSub ? juce::String ("Sub") : juce::String::charToString ((juce::juce_wchar) ('A' + i));
        test::set (s.p, id ("on"), 1.0f);
        test::set (s.p, id ("route"), (float) (int) Route::filter1);
        s.run (2.0);
        is (i, 1.0f, 0.0f, name + " into filter 1");
        test::set (s.p, id ("route"), (float) (int) Route::filter2);
        s.run (0.1);
        check (s.silk.getStrength (i, 0) > 0.05f && s.silk.getStrength (i, 1) > 0.05f, name + ": one fades while the other comes");
        s.run (2.0);
        is (i, 0.0f, 1.0f, name + " into filter 2");
        test::set (s.p, id ("route"), (float) (int) Route::both);
        s.run (2.0);
        is (i, 0.62f, 0.62f, name + " into both");
        test::set (s.p, id ("route"), (float) (int) Route::direct);
        s.run (2.0);
        is (i, 0.0f, 0.0f, name + " past the filters");
        test::set (s.p, id ("route"), (float) (int) Route::both);
        test::set (s.p, id ("on"), 0.0f);
        s.run (2.0);
        is (i, 0.0f, 0.0f, name + " off");
    }

    Sheet map (Silk::Page::blend);
    for (int i = 0; i < kNumSources; ++i) test::set (map.p, ids::source (i, "on"), i == 3 ? 0.0f : 1.0f);
    map.silk.setShares ({ 1.0f, 0.2f, 0.0f, 0.0f });
    map.run (2.0);
    check (map.silk.getStrength (0, 0) > map.silk.getStrength (1, 0) && map.silk.getStrength (1, 0) > map.silk.getStrength (2, 0) && map.silk.getStrength (2, 0) > 0.3f, "Blend: the more is heard, the brighter");
    check (juce::exactlyEqual (map.silk.getStrength (3, 0), 0.0f), "Blend: none for a source that is off");
});

test::Suite rest ("silk: moves with the sound and rests in silence", []
{
    for (auto page : { Silk::Page::home, Silk::Page::blend })
    {
        const juce::String name (page == Silk::Page::home ? "Home" : "Blend");
        Sheet s (page);
        for (int i = 0; i < kNumSources; ++i) { test::set (s.p, ids::source (i, "on"), 1.0f); test::set (s.p, ids::source (i, "route"), 0.0f); }
        s.silk.setShares ({ 0.25f, 0.25f, 0.25f, 0.25f });
        s.run (3.0);
        check (s.run (2.0) == 0, name + ": no pictures in silence");
        const auto still = s.look();
        const auto area = s.silk.getArea();
        s.loudness (0, 0.3f);
        const int made = s.run (1.0);
        check (made >= 13 && made <= 21, name + ": " + juce::String (made) + " pictures in a second of sound");
        const auto first = s.look();
        s.run (1.0);
        const auto then = s.look();
        check (largestDifference (still, first, area) > 2 && largestDifference (first, then, area) > 2, name + ": it moves");
        // where only the veil of A is
        const auto near = page == Silk::Page::home ? juce::Rectangle<int> (300, 278, 150, 18) : juce::Rectangle<int> (895, 40, 50, 90);
        check (colourIn (then, near) > colourIn (still, near) * 1.1f, name + ": brighter with the sound, " + juce::String (colourIn (still, near), 1) + " -> " + juce::String (colourIn (then, near), 1));
        s.loudness (0, 0.0f);
        double seconds = 0.0;
        while (seconds < 10.0 && s.run (0.5) > 0) seconds += 0.5;
        check (seconds < 5.0, name + ": rests " + juce::String (seconds, 1) + " s after the sound");
        check (largestDifference (still, s.look(), area) == 0, name + ": and lies as it did before");
    }
    Sheet chord (Silk::Page::chord);
    chord.loudness (0, 0.5f);
    check (chord.run (1.0) == 0, "Chord: its rings are what moves");
});

/** The moving part is a picture of its own over the sheet: nobody may see where it begins. */
test::Suite seams ("silk: no edge where the moving part begins", []
{
    for (auto page : { Silk::Page::home, Silk::Page::blend })
        for (float scale : { 0.6f, 0.75f, 0.9f, 1.0f, 1.1f, 1.25f, 1.5f, 2.0f })
        {
            const juce::String name = juce::String (page == Silk::Page::home ? "Home" : "Blend") + " at " + juce::String (scale);
            Sheet s (page);
            for (int i = 0; i < kNumSources; ++i) test::set (s.p, ids::source (i, "on"), 0.0f);
            s.run (0.2);
            const auto with = s.lookAtWindow (scale);
            s.page.lit = false;
            const int most = largestDifference (s.lookAtWindow (scale), with, with.getBounds());
            check (most <= 2, name + ": without veils it is the sheet itself, " + juce::String (most) + " apart");
        }
});

test::Suite cost ("silk: what it costs", []
{
    for (auto page : { Silk::Page::home, Silk::Page::blend })
    {
        Sheet s (page);
        for (int i = 0; i < kNumSources; ++i) { test::set (s.p, ids::source (i, "on"), 1.0f); test::set (s.p, ids::source (i, "route"), (float) (int) Route::both); s.loudness (i, 0.3f); }
        s.silk.setShares ({ 0.25f, 0.25f, 0.25f, 0.25f });
        s.run (1.0);
        juce::Image image (juce::Image::ARGB, 2560, 1244, true);
        juce::Graphics g (image);
        g.addTransform (juce::AffineTransform::scale (2.0f));
        s.silk.paint (g);
        double ms = 1.0e9, work = 1.0e9;
        for (int k = 0; k < 20; ++k)
        {
            s.run (0.06);
            const double t = test::threadMs(), w = test::millionInstructions();
            s.silk.paint (g);
            ms = juce::jmin (ms, test::threadMs() - t);
            work = juce::jmin (work, test::millionInstructions() - w);
        }
        const auto told = juce::String (page == Silk::Page::home ? "Home" : "Blend") + ": " + juce::String (ms, 2) + " ms, " + juce::String (work, 1) + " million instructions a picture, at 2x";
        std::cout << "    " << told << "\n";
        check (test::isCheap (ms, work, 6.0, 60.0), told);
    }
});
}
