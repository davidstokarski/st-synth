# ST Synth

A polyphonic synthesiser. Four sources play tables, spectra, grains or recordings side by side, a map blends them while the notes sound,
and whole chords come from one key. VST3 and AU instrument for macOS, VST3 for Windows and Linux. Part of the ST family, built on
[st-shell](https://github.com/davidstokarski/st-shell).

![ST Synth](docs/screenshot.png)

**Download (macOS 11 or later, Apple Silicon + Intel):**
[ST-Synth-macOS.zip](https://github.com/davidstokarski/st-synth/releases/latest/download/ST-Synth-macOS.zip).
Copy `ST Synth.vst3` to `~/Library/Audio/Plug-Ins/VST3/` and `ST Synth.component` to `~/Library/Audio/Plug-Ins/Components/`.
The same folders in `/Library`, for every user of the Mac, work too.
The builds are ad-hoc signed. If macOS blocks them, run
`sudo find /Library/Audio/Plug-Ins ~/Library/Audio/Plug-Ins -name "ST Synth.*" -exec xattr -dr com.apple.quarantine {} +`.
It asks for your Mac password, which stays invisible while you type.

**Download (Windows, 64-bit):**
[ST-Synth-Windows.zip](https://github.com/davidstokarski/st-synth/releases/latest/download/ST-Synth-Windows.zip).
On Windows (64-bit, VST3), extract the zip and run `Install.cmd`, or copy `ST Synth.vst3` to
`C:\Program Files\Common Files\VST3\`. The builds aren't code-signed yet: if Windows warns you, choose More info, then Run anyway.

**Download (Linux, 64-bit):**
[ST-Synth-Linux.tar.gz](https://github.com/davidstokarski/st-synth/releases/latest/download/ST-Synth-Linux.tar.gz).
On Linux (64-bit Intel / AMD, VST3; Ubuntu 22.04, Debian 12, Fedora 36 or newer), extract the archive and run `./install.sh`,
or copy `ST Synth.vst3` to `~/.vst3/`.

## Quick start

1. Put ST Synth on an instrument track. Play your controller, or click the keys at the bottom of the window.
2. Press the preset's name in the header for the list: 114 sounds in eleven groups, and **Init**, a plain sine, to
   begin from nothing. **‹ ›** steps through them.
3. Turn the macros. Each sound names the ones that do something ("Open", "Motion", "Space" ...).
4. Change what you like and press **Save**. Your own presets come after the built-in ones in the same list.

## Three views

The tabs at the top left change the page. Keys, wheels, clip, arpeggiator and scale stay where they are. The light behind the controls shows where
the sound goes: each source's colour runs to the filters it is routed to, and moves with its loudness.

| View | What it is for |
|---|---|
| **Home** | The whole patch on one page: sources, filters, envelopes, LFOs, macros, effects, voices |
| **Chord** | The chord that sounds as a shape on a circle of twelve notes, what could come next, how it is voiced and strummed, and eight pads for chords of your own |
| **Blend** | The four sources as hills on a map. Every held note travels along a path, and what it is near is what it sounds like |

### Chord

- **One finger**: every key plays a chord. **Follow scale** takes its notes from the key and scale; off, every key plays the same shape.
  **Colour** adds the seventh, ninth or eleventh.
- Press a note on the circle to add it to the chosen chord or take it out, drag it to move it.
- **Next** suggests three chords. Hold one to hear it, double-click to add it to the pads.
- The pads are played with the mouse. With **Pads on keys** or **One finger** on they also lie on the white keys from C1; otherwise those keys are
  ordinary notes. The switch belongs to the patch, so a song plays the same whichever view is open, or none.
- **Strum** spreads a chord in time, **Voicing** opens, inverts and doubles it.

### Blend

- **Blend** mixes by distance, **Morph** takes only the two nearest sources, **Vector** puts the sources into the corners.
- The path is a still point, a circle, a figure eight, a slow wander or a loop you draw. **Offset** starts each further note further along,
  **Focus** decides how far a source reaches, **Follow** moves a note along the path by its pitch or velocity.
- The map has a switch of its own. Off, each source is as loud as its Level says.

## What is inside

- **Four sources**, each of any type: **wavetable** (27 built in), **spectral** (16), **granular** and **sample** (15 recordings, made by
  calculation). Up to 16 copies in unison, two warps per source: bend, sync, fold, smear, stretch, crush, FM and ring with another source and more.
  A **sub** (sine, triangle, saw or square) goes with them.
- **Two filters** of 14 kinds, side by side or one after the other. The chips below the curve say what goes in.
- **Four envelopes** with curves you bend, **eight LFOs** you draw or choose, one for each note or one for all, in time with the song or free.
- **Eight macros**, and velocity, note, mod wheel, pressure (per note, too), random and pitch bend as further sources of modulation.
  Up to 64 routes, all in one table.
- **Eight effects** in any order: drive (seven kinds of gear), chorus (Ensemble, Dimension, Vintage), phaser, delay (Tape, Bucket, Clean, Cloud),
  reverb (ten rooms, from a small one to Halo, which climbs in octaves, and Nebula, which never stands still), EQ, compressor, width.
  **Duck** holds a delay or reverb back while you play and lets it come forward when you stop.
- **Warmth**, at the bottom of the window: the last stage every sound passes. It holds back highs that stand still, rounds the top and the
  peaks, and adds a little density. 0 % leaves the sound exactly as it is.
- **Arpeggiator**, **four clips** of up to eight bars that a held key plays transposed, and a **scale** that keys are held to.
  They keep to the beat of the song; while it stands still they begin with the first key.
- Up to 16 voices, poly or mono, legato, glide. **Drift** lets copies, partials and notes stray a little, each by itself; at 0 all is exact. Oversampling 1x, 2x or 4x, always with the same latency (half a millisecond).
- All MIDI channels play the same sound. There is no MPE.

## Your own sounds

- **A file**: drop it on a source's picture or name, or press the name and choose "Load file...". WAV, AIFF, FLAC, Ogg, MP3, and CAF and M4A on
  the Mac. A wavetable source cuts it into cycles, a spectral one takes its partials, the other two play it. ‹ › then steps through the
  files of the same folder.
- **Drawn**: the pencil in a source's picture opens its editor. A wavetable or spectrum is drawn as harmonics, in up to eight frames; a recording
  gets its start, end and loop there. **Follow keys** off, every key plays the same note, the one set beside it.
- Presets and sessions remember where a file is, not what is in it. If it has moved, the source says so and stays silent.
- Presets are kept in `~/Library/Audio/Presets/Stokarski Studios/ST Synth/` ("Show presets folder" in the preset list), on Windows in
  `%APPDATA%\Stokarski Studios\ST Synth`, on Linux in `~/.config/Stokarski Studios/ST Synth`.
- Undo covers everything in a patch: knobs, routes, drawings, chords, clips and files. Loading a preset ends that history, so save first, or use
  **A/B** and **Copy**.

## Mouse and keys

| Action | Gesture |
|---|---|
| Change a value | drag up or down (Shift = fine), or the mouse wheel; over a list it goes entry by entry |
| Type a value / reset it | double-click / Cmd-click (Ctrl-click on Windows and Linux) or Alt-click |
| Points in a picture (envelope, EQ, start and loop) | drag, type and reset them just so, right-click for the menu; the filter's point, which goes both ways, is reset by a double-click |
| Modulate a knob | drag the ring beside an envelope, an LFO or a macro onto it, or right-click the knob > Modulate with |
| Depth of a modulation | drag the coloured arc around the knob, or open the **Matrix** (the wheel turns a depth there while the whole table fits, and scrolls a longer one) |
| All controls of source D | press its letter |
| Settings of an effect / its place | click its tile / drag it |
| Name a macro | double-click the name |
| LFO shape | drag the line to bend it, click beside it to add a point, double-click removes one, right-click for ready shapes |
| Close a panel | Esc, its ×, or a click beside it |

## Build

Expects `../st-shell` next to this repo (otherwise fetched from GitHub) and JUCE 9.0.5 in `../.st-deps/JUCE-9.0.5` (otherwise fetched).
Command Line Tools are enough.

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
auval -v aumu Stsy StAu
```

Builds are copied to `~/Library/Audio/Plug-Ins/{VST3,Components}`; with `-DST_COPY_AFTER_BUILD=OFF` they stay in `build`.

Windows and Linux are built, tested and packaged on GitHub (`.github/workflows`). Release: `scripts/release.sh`, then the shell's
`release-windows.sh` and `release-linux.sh` ([RELEASING.md](https://github.com/davidstokarski/st-shell/blob/main/docs/RELEASING.md)).

## Test

One tool does everything. This builds only the tool, without the plug-in formats:

```bash
cmake -S . -B build-dev -G Ninja -DCMAKE_BUILD_TYPE=Release -DSTSYNTH_DEV=ON -DCMAKE_OSX_ARCHITECTURES=arm64
cmake --build build-dev
build-dev/tests/StSynthPluginTests                                          # every suite, on most of the cores: a few minutes
build-dev/tests/StSynthPluginTests --list                                   # their names
build-dev/tests/StSynthPluginTests --only "filter:,Chord pads"              # those whose name contains one of these
build-dev/tests/StSynthPluginTests --snapshot /tmp/shots --shot home        # pictures of the window
build-dev/tests/StSynthPluginTests --render /tmp/sounds --preset Basses     # presets as WAV, with loudness, peak and processor load
build-dev/tests/StSynthPluginTests --load                                   # processor time while it plays; opens a window
```

## License

Copyright © 2026 David Stokarski. ST Synth is free software under the
[GNU Affero General Public License, version 3](LICENSE) (`AGPL-3.0-only`). Use it, change it and share it:
whoever gets a copy from you, changed or not, gets the same license and the source code. There is no warranty.

The license does not cover the names "ST Synth" and "Stokarski Studios" or the ST logo (its section 7e). Pass on unchanged
copies under them, but give a changed version a name and a logo of its own.

Built on [ST Shell](https://github.com/davidstokarski/st-shell) and [JUCE](https://juce.com) (both AGPL-3.0). All licenses of
parts by others:
[THIRD-PARTY-LICENSES.txt](https://github.com/davidstokarski/st-shell/blob/main/resources/licenses/THIRD-PARTY-LICENSES.txt).
