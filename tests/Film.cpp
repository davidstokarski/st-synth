#include "Harness.h"
#include "ui/LiveSound.h"
#include "dsp/Sources.h"

/*  --film <dir>: the window plays a phrase, sound and picture in step, and is filmed. For every phrase a folder with

        frame-0001.png ...      what the window shows at the end of each frame's sound
        sound.wav  film.mp4     (the latter with ffmpeg)
        sheet-a_display.png     every third frame of one component in rows, with the time and the loudness of its source beside it
        levels.txt              per frame: time, output in dBFS (rms), loudness of A..D as LiveSound has it

    --phrase <text>     pluck, pad, tremolo, short, bend, crescendo, show, hold, velocity, all (each with a sound that suits it); none = all of them
    --preset <text>     another sound: the first factory preset whose name contains it
    --shot <text>       a state of the window as for --snapshot (its setup and what it opens)
    --of <id>[,<id>]    components by their ID instead of the displays of A, B and C; --whole: the entire window
    --scale <x>         pixels per unit (2)      --fps <n> (30)      --seconds <x>      --every <n> frame on the sheet (3)
    --view home|chord|blend                      --no-frames: only the film, the sound and the sheets stay
    --transpose <n>     all notes, semitones     --set <id>=<value>[,...]: parameters, after the preset and the phrase
    --live              also sheet-live-a.png ...: what LiveSound says, drawn plainly: the cycle at its loudness (white) over that of a
                        quarter of a second ago, the partials, and the loudness of the last second from right to left                     */

using namespace stsynth;

namespace test
{
namespace
{
    constexpr double kFs = 48000.0;

    struct Phrase
    {
        const char* name;
        const char* preset;
        double seconds;
        std::vector<std::pair<double, juce::MidiMessage>> events;
        std::function<void (StSynthProcessor&)> setup;          // what the phrase needs from any sound
    };
    void notes (Phrase& p, double at, double length, std::initializer_list<int> keys, float velocity)
    {
        for (int n : keys) { p.events.push_back ({ at, juce::MidiMessage::noteOn (1, n, velocity) }); p.events.push_back ({ at + length, juce::MidiMessage::noteOff (1, n) }); }
    }
    std::vector<Phrase> allPhrases()
    {
        std::vector<Phrase> all;
        {
            Phrase p { "pluck", "Small Hours", 3.0, {}, {} };
            notes (p, 0.2, 2.2, { 45 }, 0.9f);
            all.push_back (p);
        }
        {
            Phrase p { "pad", "Velvet Engine", 5.0, {}, {} };
            notes (p, 0.2, 3.4, { 45, 57, 64, 71 }, 0.8f);
            all.push_back (p);
        }
        {
            Phrase p { "tremolo", "Velvet Engine", 3.0, {}, [] (StSynthProcessor& s)
            {
                set (s, ids::lfo (7, "sync"), 0.0f); set (s, ids::lfo (7, "rate"), 4.0f); set (s, ids::lfo (7, "shape"), (float) (int) LfoShape::sine);
                set (s, ids::blend ("on"), 0.0f);
                for (int i = 0; i < kNumSources; ++i) s.patch.setRoute ({ srcLfo + 7, target::source (i, target::level), -0.55f, false, true });
            } };
            notes (p, 0.2, 2.4, { 45, 57, 64 }, 0.8f);
            all.push_back (p);
        }
        {
            Phrase p { "short", "Velvet Engine", 3.0, {}, [] (StSynthProcessor& s) { set (s, ids::env (0, "a"), 2.0f); set (s, ids::env (0, "r"), 90.0f); set (s, ids::strum ("time"), 0.0f); set (s, ids::blend ("on"), 0.0f); } };
            for (int k = 0; k < 9; ++k) notes (p, 0.2 + 0.28 * k, 0.12, { std::array { 45, 45, 57, 45, 52, 45, 57, 60, 45 }[(size_t) k] }, k % 3 == 2 ? 1.0f : 0.7f);
            all.push_back (p);
        }
        {
            Phrase p { "bend", "Velvet Engine", 3.4, {}, [] (StSynthProcessor& s) { set (s, ids::voice ("bend"), 12.0f); set (s, ids::blend ("on"), 0.0f); } };
            notes (p, 0.2, 2.8, { 45 }, 0.9f);
            for (int k = 0; k <= 100; ++k)
            {
                const double t = k / 100.0, x = 0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * t);
                p.events.push_back ({ 0.9 + 1.8 * t, juce::MidiMessage::pitchWheel (1, 8192 + (int) (8191.0 * x)) });
            }
            all.push_back (p);
        }
        {
            Phrase p { "crescendo", "Velvet Engine", 5.0, {}, [] (StSynthProcessor& s)
            {
                set (s, ids::blend ("on"), 0.0f);
                for (int i = 0; i < kNumSources; ++i) { set (s, ids::source (i, "level"), 12.0f); s.patch.setRoute ({ srcWheel, target::source (i, target::level), 0.78f, false, true }); }
            } };
            notes (p, 0.2, 4.2, { 45, 57, 64 }, 0.9f);
            for (int k = 0; k <= 127; ++k) p.events.push_back ({ 0.3 + 3.4 * k / 127.0, juce::MidiMessage::controllerEvent (1, 1, k) });
            all.push_back (p);
        }
        {
            // single notes one after the other, a chord, and how it dies away
            Phrase p { "show", "Velvet Engine", 13.0, {}, {} };
            double at = 0.4;
            for (int n : { 45, 52, 57, 60, 64 }) { notes (p, at, 0.75, { n }, 0.8f); at += 1.0; }
            notes (p, at, 0.2, { 69 }, 0.95f);
            notes (p, at + 1.2, 3.6, { 45, 57, 60, 64, 71 }, 0.85f);
            all.push_back (p);
        }
        {
            Phrase p { "hold", "Velvet Engine", 5.0, {}, {} };          // two short high notes over a bass
            notes (p, 0.4, 3.6, { 45 }, 0.85f);
            notes (p, 1.4, 0.3, { 76 }, 0.8f);
            notes (p, 2.4, 0.3, { 79 }, 0.8f);
            all.push_back (p);
        }
        {
            Phrase p { "velocity", "Small Hours", 6.4, {}, {} };        // the same note, harder every time
            for (int k = 0; k < 6; ++k) notes (p, 0.4 + k, 0.6, { 52 }, std::array { 0.15f, 0.3f, 0.5f, 0.7f, 0.85f, 1.0f }[(size_t) k]);
            all.push_back (p);
        }
        return all;
    }

    juce::Component* findShowing (juce::Component& root, const juce::String& id)
    {
        if (root.getComponentID() == id) return &root;
        for (auto* c : root.getChildren()) if (c->isVisible()) if (auto* f = findShowing (*c, id)) return f;
        return nullptr;
    }
    void writePng (const juce::File& file, const juce::Image& image)
    {
        file.deleteFile();
        juce::FileOutputStream out (file);
        juce::PNGImageFormat().writeImageToStream (image, out);
    }

    juce::Image plain (const LiveSound& x)
    {
        constexpr int w = 320, h = 110;
        juce::Image image (juce::Image::RGB, w, h, true);
        juce::Graphics g (image);
        g.fillAll (juce::Colour (0xff17161a));
        std::array<float, (size_t) LiveSound::kPoints + 1> y;
        for (double age : { 0.25, 0.0 })
        {
            x.readCycle (age, y.data());
            juce::Path line;
            for (int i = 0; i <= LiveSound::kPoints; ++i)
            {
                const juce::Point<float> p (5.0f + 130.0f * (float) i / LiveSound::kPoints, 55.0f - 50.0f * x.getLoudness (age) * y[(size_t) i]);
                if (i == 0) line.startNewSubPath (p); else line.lineTo (p);
            }
            g.setColour (juce::Colours::white.withAlpha (age > 0.0 ? 0.3f : 1.0f));
            g.strokePath (line, juce::PathStrokeType (1.3f));
        }
        std::array<float, (size_t) LiveSound::kPartials> level;
        x.readPartials (0.0, level.data());
        g.setColour (juce::Colours::orange);
        for (int i = 0; i < 48; ++i) { const float tall = 100.0f * std::pow (level[(size_t) i], 0.42f) * x.getLoudness(); g.fillRect (145.0f + 1.8f * (float) i, 105.0f - tall, 1.2f, tall); }
        g.setColour (juce::Colours::skyblue);
        for (int i = 0; i < 75; ++i) { const float tall = 100.0f * x.getLoudness ((74 - i) / 75.0); g.fillRect (240.0f + (float) i, 105.0f - tall, 1.0f, tall); }
        return image;
    }

    struct Sheet
    {
        juce::String id;
        juce::Rectangle<int> place;                             // in the filmed picture, pixels
        int source = -1;
        std::vector<std::pair<juce::String, juce::Image>> tiles;

        juce::Image arrange() const
        {
            if (tiles.empty()) return {};
            constexpr int gap = 8, caption = 18, widest = 1960;
            const float shrink = juce::jmin (1.0f, 320.0f / (float) place.getWidth(), 640.0f / (float) place.getHeight());
            const int w = juce::roundToInt ((float) place.getWidth() * shrink), h = juce::roundToInt ((float) place.getHeight() * shrink);
            const int across = juce::jmax (1, (widest - gap) / (w + gap)), down = ((int) tiles.size() + across - 1) / across;
            juce::Image all (juce::Image::RGB, gap + across * (w + gap), gap + down * (h + caption + gap), true);
            juce::Graphics g (all);
            g.fillAll (juce::Colours::black);
            g.setFont (juce::FontOptions (13.0f));
            for (int i = 0; i < (int) tiles.size(); ++i)
            {
                const juce::Rectangle<int> r (gap + i % across * (w + gap), gap + i / across * (h + caption + gap), w, h);
                g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
                g.drawImage (tiles[(size_t) i].second, r.toFloat());
                g.setColour (juce::Colours::white);
                g.drawText (tiles[(size_t) i].first, r.getX(), r.getBottom(), w, caption, juce::Justification::centredLeft);
            }
            return all;
        }
    };
}

int film (const juce::File& dir, const juce::StringArray& args)
{
    auto value = [&args] (const char* key, const juce::String& otherwise = {}) { const int i = args.indexOf (key); return i >= 0 && i + 1 < args.size() ? args[i + 1] : otherwise; };
    const auto wanted = value ("--phrase"), preset = value ("--preset"), shot = value ("--shot"), view = value ("--view");
    const float scale = juce::jlimit (0.25f, 4.0f, value ("--scale", "2").getFloatValue());
    const double fps = juce::jlimit (5.0, 120.0, value ("--fps", "30").getDoubleValue());
    const int every = juce::jmax (1, value ("--every", "3").getIntValue());
    const bool whole = args.contains ("--whole"), live = args.contains ("--live");
    const int transpose = value ("--transpose", "0").getIntValue();
    int filmed = 0;
    for (const auto& phrase : allPhrases())
    {
        if (wanted.isNotEmpty() && wanted != "all" && ! juce::String (phrase.name).containsIgnoreCase (wanted)) continue;
        ++filmed;
        StSynthProcessor p;
        open (p, kFs, 256);
        p.setNonRealtime (true);
        std::function<void (StSynthEditor&)> afterOpen;
        if (shot.isNotEmpty())
        {
            const auto* s = findShot (shot);
            if (s == nullptr) { std::cout << "no shot called " << shot << std::endl; return 1; }
            if (s->setup) s->setup (p);
            afterOpen = s->afterOpen;
        }
        else
        {
            const auto& all = p.presets.getPresets();
            const juce::String name = preset.isNotEmpty() ? preset : juce::String (phrase.preset);
            const auto found = std::find_if (all.begin(), all.end(), [&name] (const auto& x) { return x.isFactory && x.name.containsIgnoreCase (name); });
            if (found == all.end()) { std::cout << "no preset called " << name << std::endl; return 1; }
            p.presets.loadPreset ((int) (found - all.begin()));
        }
        if (phrase.setup) phrase.setup (p);
        for (const auto& x : juce::StringArray::fromTokens (value ("--set"), ",", "")) set (p, x.upToFirstOccurrenceOf ("=", false, false), x.fromFirstOccurrenceOf ("=", false, false).getFloatValue());
        pumpUntilReady (p);

        std::unique_ptr<StSynthEditor> e (dynamic_cast<StSynthEditor*> (p.createEditor()));
        e->setSize (StSynthEditor::designWidth, StSynthEditor::designHeight);
        if (view.isNotEmpty()) e->showView (view == "chord" ? ViewKind::chord : view == "blend" ? ViewKind::blend : ViewKind::home);
        if (afterOpen) afterOpen (*e);
        // the last messages, and what the window does by itself when it opens; from here on only this loop moves it
        st::pumpMessages (0.15);
        for (int i = 0; i < 20; ++i) e->tick (1.0 / fps);

        const auto to = dir.getChildFile (phrase.name);
        to.createDirectory();
        for (const auto& old : to.findChildFiles (juce::File::findFiles, false, "frame-*.png")) old.deleteFile();
        std::vector<Sheet> sheets;
        juce::Rectangle<int> area;
        for (const auto& id : juce::StringArray::fromTokens (value ("--of", "a_display,b_display,c_display"), ",", ""))
        {
            auto* c = findShowing (*e, id);
            if (c == nullptr) { std::cout << "nothing called " << id << " is showing" << std::endl; continue; }
            Sheet s;
            s.id = id;
            s.place = e->getLocalArea (c, c->getLocalBounds());
            s.source = id.length() > 1 && id[1] == '_' ? id[0] - 'a' : -1;
            area = area.isEmpty() ? s.place : area.getUnion (s.place);
            sheets.push_back (std::move (s));
        }
        if (whole || area.isEmpty()) area = e->getLocalBounds();
        for (auto& s : sheets) s.place = ((s.place - area.getPosition()).toFloat() * scale).getSmallestIntegerContainer();

        std::vector<std::unique_ptr<LiveSound>> heard;
        for (int s = 0; s < kNumSources; ++s) heard.push_back (std::make_unique<LiveSound> (p.engine.feedback.tap, s, live ? LiveSound::cycles | LiveSound::partials : 0u));
        std::array<Sheet, kNumSources> data;
        for (int s = 0; s < kNumSources; ++s) { data[(size_t) s].id = "live-" + letter (s).toLowerCase(); data[(size_t) s].place = { 320, 110 }; }
        std::vector<float> left, right;
        juce::String levels ("seconds\tdBFS\tA\tB\tC\tD\n");
        const double seconds = value ("--seconds", juce::String (phrase.seconds)).getDoubleValue();
        const int frames = juce::jmax (1, (int) (seconds * fps));
        juce::int64 at = 0;
        double painting = 0.0, slowest = 0.0;
        for (int k = 0; k < frames; ++k)
        {
            const auto end = (juce::int64) std::llround ((k + 1) * kFs / fps);
            const auto from = left.size();
            while (at < end)
            {
                const int n = (int) juce::jmin ((juce::int64) 256, end - at);
                juce::AudioBuffer<float> b (2, n);
                juce::MidiBuffer midi;
                for (auto [when, m] : phrase.events)
                    if (const auto s = (juce::int64) std::llround (when * kFs); s >= at && s < at + n)
                    {
                        if (m.isNoteOnOrOff()) m.setNoteNumber (juce::jlimit (0, 127, m.getNoteNumber() + transpose));
                        midi.addEvent (m, (int) (s - at));
                    }
                p.processBlock (b, midi);
                left.insert (left.end(), b.getReadPointer (0), b.getReadPointer (0) + n);
                right.insert (right.end(), b.getReadPointer (1), b.getReadPointer (1) + n);
                at += n;
            }
            for (int s = 0; live && s < kNumSources; ++s)           // as a display does it: the cycle at the place that is read, with its warps
                if (const auto table = p.library.get (s).table; table != nullptr && p.getChoice (ids::source (s, "type")) == (int) SourceType::wavetable)
                {
                    std::array<float, 128> cycle;
                    const auto& f = p.engine.feedback;
                    auto now = [&] (target::SourceT t) { return f.values[(size_t) target::source (s, t)].load(); };
                    drawCycle (*table, now (target::pos), (Warp) p.getChoice (ids::source (s, "w1t")), now (target::warp1), (Warp) p.getChoice (ids::source (s, "w2t")), now (target::warp2), cycle.data(), 128);
                    heard[(size_t) s]->setReference (cycle.data(), 128);
                }
            for (auto& h : heard) h->update (1.0 / fps);
            e->tick (1.0 / fps);
            const double before = threadMs();
            const auto picture = e->createComponentSnapshot (area, true, scale);
            painting += threadMs() - before;
            slowest = juce::jmax (slowest, threadMs() - before);
            writePng (to.getChildFile ("frame-" + juce::String (k + 1).paddedLeft ('0', 4) + ".png"), picture);
            levels << juce::String ((k + 1) / fps, 3) << "\t" << juce::String (rmsDb (left, from), 1);
            for (auto& h : heard) levels << "\t" << juce::String (h->getLoudness(), 3);
            levels << "\n";
            if (k % every == 0 && live)
                for (size_t s = 0; s < data.size(); ++s)
                    if (p.isOn (ids::source ((int) s, "on"))) data[s].tiles.push_back ({ juce::String ((k + 1) / fps, 2) + " s   " + juce::String (heard[s]->getHz(), 1) + " Hz   steady " + juce::String (heard[s]->getSteadiness(), 2), plain (*heard[s]) });
            if (k % every == 0)
                for (auto& s : sheets)
                {
                    auto caption = juce::String ((k + 1) / fps, 2) + " s";
                    if (juce::isPositiveAndBelow (s.source, kNumSources)) caption << "   " << juce::String (heard[(size_t) s.source]->getLoudness(), 2);
                    s.tiles.push_back ({ caption, picture.getClippedImage (s.place.getIntersection (picture.getBounds())).createCopy() });
                }
        }
        writeWav (to.getChildFile ("sound.wav"), left, right, kFs);
        to.getChildFile ("levels.txt").replaceWithText (levels);
        for (auto& s : sheets) writePng (to.getChildFile ("sheet-" + s.id + ".png"), s.arrange());
        for (auto& s : data) if (! s.tiles.empty()) writePng (to.getChildFile ("sheet-" + s.id + ".png"), s.arrange());

        const juce::File ffmpeg ("/opt/homebrew/bin/ffmpeg"), movie = to.getChildFile ("film.mp4");
        bool made = false;
        if (ffmpeg.existsAsFile())
        {
            juce::ChildProcess run;
            const juce::StringArray command { ffmpeg.getFullPathName(), "-y", "-loglevel", "error", "-framerate", juce::String (fps), "-i", to.getChildFile ("frame-%04d.png").getFullPathName(), "-i", to.getChildFile ("sound.wav").getFullPathName(),
                                              "-vf", "pad=ceil(iw/2)*2:ceil(ih/2)*2", "-c:v", "libx264", "-crf", "16", "-pix_fmt", "yuv420p", "-c:a", "aac", "-b:a", "192k", "-shortest", movie.getFullPathName() };
            if (run.start (command)) { const auto said = run.readAllProcessOutput(); made = run.waitForProcessToFinish (60000) && run.getExitCode() == 0; if (! made) std::cout << said << std::endl; }
        }
        if (args.contains ("--no-frames")) for (const auto& old : to.findChildFiles (juce::File::findFiles, false, "frame-*.png")) old.deleteFile();
        std::cout << phrase.name << ": " << frames << " frames of " << area.getWidth() << " x " << area.getHeight() << " (" << juce::String (painting / frames, 1) << " ms each to draw in software, at most " << juce::String (slowest, 1) << "), "
                  << juce::String (loudness (left, right), 1) << " LUFS" << (made ? ", film.mp4" : ", no film") << " -> " << to.getFullPathName() << std::endl;
    }
    if (filmed == 0) { std::cout << "no phrase called " << wanted << std::endl; return 1; }
    return 0;
}
}
