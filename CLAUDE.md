# ST Synth

A polyphonic synthesiser in the ST family (JUCE 9, C++20, shared module `st_shell` in `../st-shell`; read its CLAUDE.md and docs first:
its rules hold here too). The approved design is `docs/design/silk/home.png`, `chord.png`, `blend.png`: one connected sheet with veils of colour, no
cards. Where things stand, texts and drawing maths are in `docs/design/mockup/`: `synth.mjs` (1280 x 800, header 44, footer from y 752), the sheet and
its lines in `connected.mjs`, the veils in `silk.js`. (`docs/design/*.png` are the older look with cards.)

## Where things are
- `Source/Params.*`       every parameter ID, range, choice and modulation target. IDs and orders are permanent once released.
- `Source/Patch.*`        what a preset holds besides parameters (routes, LFO shapes, path, chords, clips, effect order, content).
- `Source/Library.*`      which sounds the sources play, loading, handing them to the audio thread.
- `Source/FactoryPresets.*`, `Source/presets/` the 114 factory presets: Velvet Engine in the former, the others one file per category.
  `presets/Kit.h` holds the names they are written with, the order of the categories and the loudness they keep to.
- `Source/dsp/Settings.*` everything the engine reads in a block; the only file in `dsp/` that knows the parameter tree. `dsp/Engine` and
  below know no AudioProcessor.
- `Source/dsp/Fx*.cpp`    one file per kind of effect, `dsp/Space*` the rooms of the reverb, `dsp/Finish.*` the last stage every sound passes ("Warmth").
- `Source/dsp/SourceTap.*` hands the window what each source really plays (one relaxed load a block while no window is open);
  `Source/ui/LiveSound.*` makes loudness, cycle, partials and grains of it, and `ui/*Picture.*` draw them: nothing there moves by itself.
- `Source/ui/Silk.*`      the sheet that all parts of a view stand on, and the light that runs from the sources to where they are routed.
- `Source/ui/`            the window. `ui/Services.h` is what a panel may ask of it.
- `tests/`                one tool for everything, see `tests/Harness.h`. `*Tests.cpp` hold the suites, `Shots*.cpp` the states that are
  pictured, `Audition.cpp` the phrase each category is played with and how it is measured.

## Rules
- The audio thread never allocates, locks, logs or touches files. Tests count allocations.
- Values are read once per chunk (`kChunk` = 32 samples); whatever is heard glides inside the chunk.
- Modulation targets are the continuous parameters in `namespace target`; everything else is fixed for a block.
- Colours come from `st::Theme` and `ui/Style.h`, text from `st::fonts`, menus only through `st::showMenu`.
- How far and how fast a drag or the wheel goes is the shell's (`st::feel`, DESIGN.md §7): a `Control` uses `beginDrag` / `moveDrag` / `endDrag` and
  `turnWheel`. Handles in a display lie under the pointer and stay 1:1 (`st::PointerTrail`). `WheelTurn` (`ui/Controls.h`) is for turns that set
  more than one value, or one that others limit.
- Names (sounds, presets, comments) are our own. Never another company's product, preset or artwork.
- Comments say what the code cannot: why, units, threads. No history, no decoration.
- UI work is done when its snapshot has been looked at next to the design, at 100 % and 75 %.
- What a frame costs is only seen in a real window (`--load --only open --playing --preset 1`): the system repeats every step of the drawing for
  each place that has changed, so the editor gathers a frame's changes into one (`GatheredChanges`).
- A preset is done when its category passes "Preset sounds": level, peak, processor time, and every named macro changes what is heard.

## Build and test
```bash
cmake -S . -B build-dev -G Ninja -DCMAKE_BUILD_TYPE=Release -DSTSYNTH_DEV=ON -DCMAKE_OSX_ARCHITECTURES=arm64
cmake --build build-dev && build-dev/tests/StSynthPluginTests
```
`build-dev` makes only the test tool, without the plug-in formats. All suites take a few minutes, shared out among copies of the tool
(`--jobs <n>`, three quarters of the cores without it). Options:
`--list`, `--only "<text>,<text>"` (suites whose name contains one of them), `--snapshot <dir> [--shot <text>]` (PNG at 2x),
`--render <dir> [--preset <text>]` (WAV, loudness, peak, processor time), `--load` (opens a window),
`--film <dir> --phrase show --preset "<name>" [--whole]` (plays a phrase and writes the window as frames, contact sheets and a film with
sound, see `tests/Film.cpp`: the way to look at anything that moves).
The plug-in itself: `cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build build`, then `auval -v aumu Stsy StAu`.

Windows and Linux: GitHub builds, tests and packages both on every push (`.github/workflows`, with the scripts of `../st-shell`; its docs
WINDOWS.md, LINUX.md and RELEASING.md say how to look at the results and release). Vector code goes through `core/Simd.h` of the shell:
Microsoft's compiler has no vector types of its own, so where `SourceParts.h` needs more it brings both versions. With `CI` set, time limits
in tests are six times as long.
