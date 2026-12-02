# Bassline Draft

A MIDI bass line generator that follows the chords on another track (VST3, AU, AU MIDI FX and
standalone). Route a chord track's MIDI in, and it writes a bass line in time with the host:
2-step garage, rolling jungle subs, walking funk, octave funk, offbeat pump and dub drop styles,
with octave, rest and variation controls, a scale lock, glide, swing and a seed you can re-roll.
Drag the line out as a MIDI clip when you like it. 24 factory presets and 5 themes.
See `docs/DESIGN.md` for how it works.

![Themes](docs/screenshots/theme-sound-system.png)

## Build

CI (`.github/workflows/build.yml`) builds universal macOS (11+) VST3 + AU + AU MIDI FX + standalone
and Windows x64 VST3 + standalone. It runs the engine tests and makes a `.pkg` and a `Setup.exe`,
and on every push to `main` (and on `v*` tags) publishes both to a GitHub Release.

```
cmake -B build -DCMAKE_BUILD_TYPE=Release            # fetches JUCE 8.0.4
# or: cmake -B build -DJUCE_DIR=/path/to/JUCE
cmake --build build --config Release
ctest --test-dir build                                # engine tests
```

macOS builds target macOS 11+ universal (Intel + Apple Silicon). No AVX2 or other `-march` flags
are used. Windows builds use the static runtime. Linux needs the usual JUCE packages (ALSA, X11,
Xrandr, Xinerama, Xcursor, freetype, fontconfig).

## Using it in a DAW

VST3 has no proper "MIDI effect" type, so the VST3 loads as an instrument that outputs MIDI:

- **Ableton Live**: put Bassline Draft on a MIDI track and set its *MIDI From* to your chord track.
  On your bass synth's track, set *MIDI From* to the Bassline Draft track and pick
  *Bassline Draft* in the second menu.
- **Bitwig, Reaper, FL Studio, Cubase, Studio One**: send the chord track's MIDI to Bassline Draft
  and route its MIDI output to the bass instrument (in Reaper you can put it before the synth on
  the chord track and leave *Chords through* off).
- **Logic Pro**: use **Bassline Draft MIDI FX** in the MIDI FX slot of the bass instrument and play
  or record chords on that track.
- **Standalone**: choose MIDI input and output ports under *Options > Audio/MIDI Settings*. The
  preview synth and the demo chords are on by default so you hear a line straight away.

## Layout

`Source/engine` is plain C++ (chord detection and scales, styles and the step resolver, the
sample-accurate engine, presets) with tests in `tests/`. `Source/plugin` is the JUCE wrapper,
preview synth, themes and UI. `tools/Snapshot.cpp` (`-DBASSLINE_BUILD_SNAPSHOT=ON`) renders the
screenshots and smoke-tests the processor and built VST3s.
User presets are `.bdpreset` text files in the user application-data folder under
`Bassline Draft/Presets`.
