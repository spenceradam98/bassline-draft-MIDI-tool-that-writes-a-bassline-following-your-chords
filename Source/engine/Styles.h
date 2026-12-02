// Bass line styles and the step resolver. A style is a set of one-bar rhythm strings
// (16 steps each). The resolver turns a step into a concrete note for a chord, applying the
// seed-driven variation, rests and octave-jump controls. It depends only on its inputs, so the
// same position always gives the same note: loops and bounces repeat exactly.
#pragma once

#include "Theory.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace bld
{

// Pattern characters:
//   R root (accented)   r root        O octave up     5 fifth above   v fifth below
//   3 third             7 seventh     a approach note into the root   p passing note
//   g ghost root        q ghost octave
//   - tie (holds the previous note)   . rest
enum class Role : uint8_t { Rest, Tie, Root, Octave, Fifth, FifthBelow, Third, Seventh, Approach, Passing };

struct StyleDef
{
    const char* name;
    const char* genre;
    std::vector<const char*> bars;   // 16 characters each; the last one is the fill when hasFill
    bool hasFill;
};

const std::vector<StyleDef>& styles();
constexpr int kStepsPerBar = 16;

struct Settings
{
    bool enabled = true;
    int style = 0;
    int octave = 1;              // 0..3: the root sits in octave C0, C1, C2 or C3
    float octaveJumps = 0.5f;    // 0..1; 0.5 plays the octaves as written
    float rests = 0.0f;          // 0..1 chance that an off-downbeat note is dropped
    float variation = 0.25f;     // 0..1 amount of seed-driven change from the written pattern
    float gate = 0.85f;          // 0.1..1 note length as a fraction of its steps
    float swing = 50.0f;         // 50..75 percent
    int velocity = 100;          // 1..127
    int accent = 20;             // 0..60 added to accented notes
    int humanise = 0;            // 0..30 random velocity spread
    bool glide = false;          // legato overlap so mono synths slide
    bool hold = true;            // keep playing the last chord after the keys are released
    int rootSource = 0;          // 0 = detect the chord root, 1 = lowest held note
    int scaleRoot = 0;           // 0..11
    int scale = 0;               // index into scales(); 0 = Off
    int grid = 1;                // 0 = 1/8, 1 = 1/16
    int phrase = 2;              // index: 0 = 1 bar, 1 = 2, 2 = 4, 3 = 8 bars before the variation repeats
    int outChannel = 1;          // 1..16
    bool through = false;        // pass the incoming chord notes to the output too
    int demo = 0;                // 0 = off, else a built-in chord progression plays when no keys are held
    bool syncToHost = true;
    float internalBpm = 124.0f;
    uint32_t seed = 1;

    int phraseBars() const { static const int b[] = { 1, 2, 4, 8 }; return b[phrase < 0 ? 0 : phrase > 3 ? 3 : phrase]; }
    double stepBeats() const { return grid == 0 ? 0.5 : 0.25; }
};

struct StepNote
{
    Role role = Role::Rest;
    bool accent = false;
    bool ghost = false;
    int octaveShift = 0;         // extra octaves added by the octave-jump control
};

// The rhythm role for step `stepInBar` (0..15) of bar `bar` (counted from the song start).
StepNote resolveRole (const Settings& s, long long bar, int stepInBar);

// Which of the style's bar strings plays in `bar`.
int barVariant (const Settings& s, long long bar);

struct NoteOut
{
    int pitch = -1;
    int velocity = 0;
};

// Pitch and velocity for a played step. prevPitch is the last note played (or -1).
NoteOut resolveNote (const Settings& s, const StepNote& sn, const Chord& chord, int prevPitch, long long bar, int stepInBar);

// The pitch the root role plays for this chord (octave setting and root source applied).
int rootPitchFor (const Settings& s, const Chord& chord);

// Number of tie steps following step `stepIndex` (absolute step index), capped at 31.
int tieCount (const Settings& s, long long stepIndex);

// Built-in chord progressions for the Demo control: four bars, one chord per bar.
struct DemoProgression
{
    const char* name;
    std::array<std::array<int, 5>, 4> chords;   // MIDI notes, -1 = unused
};
const std::vector<DemoProgression>& demoProgressions();   // index 0 is "Off"

// Deterministic hash in [0, 1).
double hash01 (uint32_t seed, long long a, int b, int salt);

} // namespace bld
