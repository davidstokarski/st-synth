#pragma once
#if defined (_WIN32)
 #define NOGDI              // Windows draws with a function called Chord
#endif
#include <PluginProcessor.h>
#include <PluginEditor.h>
#include <st_shell/testing/st_test_app.h>
#include <iostream>

// StSynthPluginTests [--jobs <n>]       runs every suite, shared out among n copies of itself (three quarters of the cores)
//   --list | --only <text>[,<text>...]
//   --snapshot <dir> [--shot <text>]    renders the window's states to PNG (2x)
//   --render <dir> [--preset <text>] [--set "id=value,..."]    plays presets (name or category contains the text), with these parameters changed
//                                       (plain units), to WAV and measures them
//   --film <dir> [--phrase <text>]      plays phrases with the window open: frames, a film with sound, contact sheets (options: Film.cpp)
//   --load                              processor time while it plays (options: st_load.h)
namespace test
{
void check (bool ok, const juce::String& what);       // prints failures, counts both
struct Suite { Suite (const char* name, std::function<void()> run); };
/** `setup` before the window opens, `afterOpen` a few frames after. Notes 57 64 72 79 sound while it is taken (`silent`: none do). */
struct Shot
{
    Shot (const char* name, std::function<void (StSynthProcessor&)> setup, std::function<void (StSynthEditor&)> afterOpen = {}, float scale = 1.0f, int ticks = 60, bool silent = false);
};
void set (StSynthProcessor&, const juce::String& id, float plainValue);
float get (StSynthProcessor&, const juce::String& id);

/** A synth on Init, which most tests start from; a new one has the first preset. Without the finish, which would colour what is measured:
    a preset that is loaded brings its own. */
struct InitSynth : StSynthProcessor { InitSynth(); };

void open (StSynthProcessor&, double fs = 48000.0, int block = 512, int channels = 2);
/** Delivers messages until the sounds the patch names have been loaded. */
void pumpUntilReady (StSynthProcessor&);
/** Left channel of `seconds` of sound; notes are played at the start and let go after `held` seconds. */
std::vector<float> play (StSynthProcessor&, std::initializer_list<int> notes, double seconds, double held = 1.0e9, float velocity = 0.8f, int block = 512);

float rmsDb (const std::vector<float>&, size_t from = 0, size_t to = ~(size_t) 0);
float peak (const std::vector<float>&);
/** Level (dB) of a sine component at hz. */
float toneDb (const std::vector<float>&, double hz, double fs, size_t from = 0);
/** Power (dB) between two frequencies, in the 32768 samples after `from` (0.68 s at 48 kHz): a tail or an echo after them is not seen. */
float bandDb (const std::vector<float>&, double lowHz, double highHz, double fs, size_t from = 0);
/** Largest jump between two neighbouring samples: clicks. */
float largestStep (const std::vector<float>&, size_t from = 0, size_t to = ~(size_t) 0);
bool allFinite (const std::vector<float>&);
void writeWav (const juce::File&, const std::vector<float>& left, const std::vector<float>& right, double fs);
double threadMs();
/** Millions of instructions this program has carried out so far. What lies between two calls is what something costs, the same however busy
    the computer is and whichever core it runs on; time is neither. The rest of the program has to rest meanwhile. 0 where the system
    does not count them (only macOS does). */
double millionInstructions();
/** Whether something that took `ms` of processor time and `work` (millions of instructions) stays below `mostWork`; without a count, below `mostMs`. */
inline bool isCheap (double ms, double work, double mostMs, double mostWork) { return work > 0.0 ? work < mostWork : ms < mostMs; }

/** A phrase that suits the category, played on the loaded preset. */
struct Take { std::vector<float> left, right; double cpuPercent = 0.0; int notes = 0; };
Take playPhrase (StSynthProcessor&, const juce::String& category);
/** Integrated loudness (ITU-R BS.1770, gated) of 48 kHz sound. */
float loudness (const std::vector<float>& left, const std::vector<float>& right);
void audition (const juce::File& dir, const juce::String& filter, const juce::StringArray& changes);

/** What a Shot was given; null: none has the text in its name. */
struct ShotSetup { std::function<void (StSynthProcessor&)> setup; std::function<void (StSynthEditor&)> afterOpen; };
const ShotSetup* findShot (const juce::String& text);
int film (const juce::File& dir, const juce::StringArray& args);

/** Allocations of this thread between the two (AllocationTests.cpp counts operator new). */
void startCounting();
int stopCounting();
}
