# Bassline Draft: design (v0.1)

Bassline Draft is a MIDI bass line generator that follows the chords on another track. It is
plugin 16 of batch 3 (garage and jungle first, with electrofunk and dub styles too).

## Goals

1. Chords in, bass out, in time with the host, with no setup beyond routing MIDI.
2. Lines that sound written, not arpeggiated: each style is a set of real one-bar rhythms with
   roles (root, octave, fifth, third, seventh, approach and passing notes), not a note order.
3. Repeatable: the same seed, settings and chords always give the same line, so loops and
   bounces match. Re-roll the seed for a new take.
4. Works everywhere: VST3 (Windows and macOS), AU and AU MIDI FX (macOS, Logic), and a standalone
   app with MIDI in and out, on macOS 11 Intel upwards and Windows.

## How it works

- **Chord detection** (`Theory.cpp`): the held notes become a pitch-class set, scored against 19
  chord shapes on all 12 roots (hits, missing tones, extra notes, and a bonus when the root is the
  lowest note). This names inversions, slash chords, 7ths and 9ths, power chords and single notes.
  *Root from* can instead use the lowest held note, for slash chords and pedal lines.
- **Styles** (`Styles.cpp`): each style is three or four bar strings of 16 steps. The last string
  is the fill and plays on the last bar of a phrase. Characters:
  `R` accented root, `r` root, `O` octave, `5` fifth, `v` fifth below, `3` third, `7` seventh,
  `a` approach note into the root, `p` passing note, `g` / `q` ghost root / octave, `-` tie, `.` rest.
  - **2-Step** (garage): skippy sub hits that dodge beat 3, with octave pops.
  - **Rolling** (jungle): long tied subs with rolling retriggers; works at 1/8 for half-time.
  - **Walking Funk** (electrofunk): chord tones on the beats, ghost notes and approach notes between.
  - **Octave Funk** (electrofunk): root and octave bounce.
  - **Offbeat Pump** (garage, rave): bass on every offbeat 8th.
  - **Dub Drop** (dub): heavy held roots with melodic fifth and third moves.
- **Step resolver**: for any bar and step it works out the role, then applies the controls using
  a hash of the seed, the bar within the phrase and the step (no running random state, so a
  position always gives the same answer):
  - *Variation* changes written notes (rest, swap root and octave or fifth up and down, ghost,
    passing note) and adds ghost notes in gaps.
  - *Rests* drops notes, never the downbeat of a bar.
  - *Octave Jumps* at 50% plays the written octaves; lower removes them, higher adds more.
  - *Phrase* (1, 2, 4 or 8 bars) is how long before the variation repeats.
- **Pitch**: chord tones are placed above the root in the chosen octave (C0 to C3). Approach notes
  are a semitone away with the lock off, or the next scale note with it on. Passing notes move a
  step along the chord's own scale. *Scale lock* quantises every note to a fixed scale, or
  *Follow Chord* uses the scale the chord implies (dorian for minor 7ths, mixolydian for
  dominants and so on).
- **Engine** (`BassEngine.cpp`): sample accurate. It locks to the host's bar grid while the
  transport plays, restarts cleanly on loops and jumps, and runs its own clock when the transport
  is stopped (starting on the first chord). It is monophonic. *Glide* overlaps notes so mono synths
  slide. A tie restarts on the new root if the chord changes under it. *Hold* keeps the last chord
  after the keys are released. *Chords through* passes the input notes on as well. Controllers
  and pitch bend always pass through.
- **MIDI clips**: the engine records what it plays. *Drag MIDI clip* writes the last 4 or 8
  complete bars to a `.mid` file and starts a drag to the DAW (*Save .mid* writes it to disk). If
  nothing has played yet, it renders a clip over the held chord or the demo chords.
- **Demo chords**: four built-in progressions (Garage Minor, Jungle Roller, Funk Vamp, Dub Minor)
  play when no keys are held, so the plugin can be heard and auditioned on its own. The
  standalone app starts with these and its preview synth on.

## Decisions taken (Nov 2026)

- Name **Bassline Draft** and the feature set from the batch 3 plan, approved by Adam.
- Same layout as the other plugins in the project: a plain C++ engine with tests, a JUCE wrapper,
  one CI workflow that builds installers and publishes a Release on pushes to `main`.
- 4/4 only for now: one pattern bar is 16 steps.
