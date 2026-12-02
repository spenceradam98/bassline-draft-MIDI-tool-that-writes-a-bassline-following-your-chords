// Music theory for Bassline Draft: chord detection from held notes, scales, quantising.
// Plain C++17, no JUCE.
#pragma once

#include <array>
#include <cstdint>
#include <string>

namespace bld
{

// ---- chords ---------------------------------------------------------------------------------

struct ChordQuality
{
    const char* suffix;      // "m7", "maj7", "" ...
    uint16_t mask;           // pitch classes relative to the root (bit 0 = root)
    int third, fifth, seventh;   // intervals in semitones the bass uses for the 3, 5 and 7 roles
};

const std::array<ChordQuality, 19>& chordQualities();

struct Chord
{
    bool valid = false;
    int root = 0;            // pitch class 0..11
    int quality = 0;         // index into chordQualities()
    int bass = 0;            // pitch class of the lowest held note
    int lowest = -1;         // lowest held MIDI note, -1 if none
    uint16_t notes = 0;      // held pitch-class mask

    bool operator== (const Chord& o) const
    {
        return valid == o.valid && root == o.root && quality == o.quality && bass == o.bass && notes == o.notes;
    }
    bool operator!= (const Chord& o) const { return ! (*this == o); }

    const ChordQuality& q() const { return chordQualities()[(size_t) quality]; }
    std::string name() const;            // "Am7", "C/E", "F#dim"
    // Packs into 32 bits for passing to the UI through an atomic.
    uint32_t pack() const;
    static Chord unpack (uint32_t v);
};

// Finds the best root and quality for a set of held notes. `lowestNote` (a MIDI note) breaks ties
// between inversions (C6 versus Am7) and becomes Chord::bass. Returns an invalid chord for an empty mask.
Chord detectChord (uint16_t pitchClassMask, int lowestNote);

// ---- scales ---------------------------------------------------------------------------------

struct ScaleDef
{
    const char* name;
    uint16_t mask;           // pitch classes relative to the scale root
};

// Index 0 is "Off" (chromatic, no lock). Index 1 is "Follow Chord": the scale comes from the chord.
const std::array<ScaleDef, 11>& scales();
constexpr int kScaleOff = 0, kScaleFollowChord = 1;

// The scale a chord implies (used by Follow Chord): mask relative to the chord root.
uint16_t chordScaleMask (const Chord& c);

// Absolute pitch-class mask (bit n = pitch class n is in the scale) for a scale setting.
// For Off it returns all 12. For Follow Chord it uses the chord.
uint16_t absoluteScaleMask (int scaleIndex, int scaleRoot, const Chord& chord);

// Moves a MIDI note to the nearest note in the mask (ties go down). Mask 0 or 0xFFF leaves it.
int quantise (int note, uint16_t absMask);

// The next note strictly above / below `note` that is in the mask.
int scaleStepUp (int note, uint16_t absMask);
int scaleStepDown (int note, uint16_t absMask);

const char* pitchClassName (int pc);     // C, C#, D, Eb, E, F, F#, G, Ab, A, Bb, B
std::string noteName (int midiNote);     // "C1", "F#2" (MIDI 60 = C4)

inline uint16_t rotateMask (uint16_t relMask, int root)
{
    root = ((root % 12) + 12) % 12;
    const uint32_t m = relMask & 0xFFFu;
    return (uint16_t) (((m << root) | (m >> (12 - root))) & 0xFFFu);
}

} // namespace bld
