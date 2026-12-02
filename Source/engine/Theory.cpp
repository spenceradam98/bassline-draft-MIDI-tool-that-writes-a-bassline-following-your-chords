#include "Theory.h"

#include <cmath>

namespace bld
{

namespace
{
    constexpr uint16_t m (std::initializer_list<int> pcs)
    {
        uint16_t r = 0;
        for (int p : pcs) r = (uint16_t) (r | (1u << (p % 12)));
        return r;
    }

    int popcount (uint32_t v)
    {
        int n = 0;
        while (v) { v &= v - 1; ++n; }
        return n;
    }
}

const std::array<ChordQuality, 19>& chordQualities()
{
    static const std::array<ChordQuality, 19> q { {
        { "",     m ({ 0, 4, 7 }),         4, 7, 12 },
        { "m",    m ({ 0, 3, 7 }),         3, 7, 12 },
        { "dim",  m ({ 0, 3, 6 }),         3, 6, 12 },
        { "aug",  m ({ 0, 4, 8 }),         4, 8, 12 },
        { "sus2", m ({ 0, 2, 7 }),         2, 7, 12 },
        { "sus4", m ({ 0, 5, 7 }),         5, 7, 12 },
        { "7",    m ({ 0, 4, 7, 10 }),     4, 7, 10 },
        { "maj7", m ({ 0, 4, 7, 11 }),     4, 7, 11 },
        { "m7",   m ({ 0, 3, 7, 10 }),     3, 7, 10 },
        { "m7b5", m ({ 0, 3, 6, 10 }),     3, 6, 10 },
        { "dim7", m ({ 0, 3, 6, 9 }),      3, 6, 9 },
        { "6",    m ({ 0, 4, 7, 9 }),      4, 7, 9 },
        { "m6",   m ({ 0, 3, 7, 9 }),      3, 7, 9 },
        { "9",    m ({ 0, 4, 7, 10, 2 }),  4, 7, 10 },
        { "m9",   m ({ 0, 3, 7, 10, 2 }),  3, 7, 10 },
        { "maj9", m ({ 0, 4, 7, 11, 2 }),  4, 7, 11 },
        { "add9", m ({ 0, 2, 4, 7 }),      4, 7, 12 },
        { "5",    m ({ 0, 7 }),            7, 7, 12 },   // power chord: the 3 role plays the fifth
        { "",     m ({ 0 }),               7, 7, 12 },   // a single note
    } };
    return q;
}

std::string Chord::name() const
{
    if (! valid) return "-";
    std::string s = pitchClassName (root);
    s += q().suffix;
    if (bass != root && ((notes >> bass) & 1u))
    {
        s += "/";
        s += pitchClassName (bass);
    }
    return s;
}

uint32_t Chord::pack() const
{
    return (valid ? 1u : 0u) | ((uint32_t) root << 1) | ((uint32_t) quality << 5)
         | ((uint32_t) bass << 10) | ((uint32_t) (notes & 0xFFF) << 14);
}

Chord Chord::unpack (uint32_t v)
{
    Chord c;
    c.valid = (v & 1u) != 0;
    c.root = (int) ((v >> 1) & 15u) % 12;
    c.quality = (int) ((v >> 5) & 31u);
    if (c.quality >= (int) chordQualities().size()) c.quality = 0;
    c.bass = (int) ((v >> 10) & 15u) % 12;
    c.notes = (uint16_t) ((v >> 14) & 0xFFFu);
    return c;
}

Chord detectChord (uint16_t mask, int lowestNote)
{
    Chord c;
    mask &= 0xFFF;
    if (mask == 0) return c;
    c.valid = true;
    c.notes = mask;
    c.lowest = lowestNote;
    const int bassPc = lowestNote >= 0 ? lowestNote % 12 : -1;
    c.bass = bassPc >= 0 ? bassPc : 0;

    const auto& qs = chordQualities();
    double best = -1.0e9;
    for (int r = 0; r < 12; ++r)
    {
        const uint16_t rel = rotateMask (mask, 12 - r);   // held notes relative to candidate root
        for (int qi = 0; qi < (int) qs.size(); ++qi)
        {
            const uint16_t t = qs[(size_t) qi].mask;
            const int hits = popcount (rel & t);
            const int miss = popcount (t & (uint16_t) ~rel & 0xFFF);
            const int extra = popcount (rel & (uint16_t) ~t & 0xFFF);
            double score = 2.0 * hits - 1.6 * miss - 1.1 * extra - 0.001 * qi;
            if ((rel & 1u) == 0) score -= 2.5;           // root not held
            if (r == bassPc) score += 0.75;
            if (score > best)
            {
                best = score;
                c.root = r;
                c.quality = qi;
            }
        }
    }
    if (bassPc < 0) c.bass = c.root;
    return c;
}

const std::array<ScaleDef, 11>& scales()
{
    static const std::array<ScaleDef, 11> s { {
        { "Off",              0xFFF },
        { "Follow Chord",     0 },
        { "Major",            m ({ 0, 2, 4, 5, 7, 9, 11 }) },
        { "Minor",            m ({ 0, 2, 3, 5, 7, 8, 10 }) },
        { "Dorian",           m ({ 0, 2, 3, 5, 7, 9, 10 }) },
        { "Mixolydian",       m ({ 0, 2, 4, 5, 7, 9, 10 }) },
        { "Phrygian",         m ({ 0, 1, 3, 5, 7, 8, 10 }) },
        { "Harmonic Minor",   m ({ 0, 2, 3, 5, 7, 8, 11 }) },
        { "Minor Pentatonic", m ({ 0, 3, 5, 7, 10 }) },
        { "Major Pentatonic", m ({ 0, 2, 4, 7, 9 }) },
        { "Blues",            m ({ 0, 3, 5, 6, 7, 10 }) },
    } };
    return s;
}

uint16_t chordScaleMask (const Chord& c)
{
    static const uint16_t ionian = m ({ 0, 2, 4, 5, 7, 9, 11 }), mixo = m ({ 0, 2, 4, 5, 7, 9, 10 }),
                          dorian = m ({ 0, 2, 3, 5, 7, 9, 10 }), locrian = m ({ 0, 1, 3, 5, 6, 8, 10 }),
                          dimWH = m ({ 0, 2, 3, 5, 6, 8, 9, 11 }), whole = m ({ 0, 2, 4, 6, 8, 10 });
    uint16_t s = dorian;
    switch (c.quality)
    {
        case 0: case 4: case 7: case 11: case 15: case 16: s = ionian; break;
        case 5: case 6: case 13: s = mixo; break;
        case 1: case 8: case 12: case 14: case 17: case 18: s = dorian; break;
        case 2: case 9: s = locrian; break;
        case 10: s = dimWH; break;
        case 3: s = whole; break;
        default: break;
    }
    return (uint16_t) (s | c.q().mask);
}

uint16_t absoluteScaleMask (int scaleIndex, int scaleRoot, const Chord& chord)
{
    if (scaleIndex <= kScaleOff || scaleIndex >= (int) scales().size()) return 0xFFF;
    if (scaleIndex == kScaleFollowChord)
        return chord.valid ? rotateMask (chordScaleMask (chord), chord.root) : 0xFFF;
    return rotateMask (scales()[(size_t) scaleIndex].mask, scaleRoot);
}

static bool inMask (int note, uint16_t mask) { return ((mask >> (((note % 12) + 12) % 12)) & 1u) != 0; }

int quantise (int note, uint16_t mask)
{
    mask &= 0xFFF;
    if (mask == 0 || mask == 0xFFF) return note;
    for (int d = 0; d < 12; ++d)
    {
        if (inMask (note - d, mask)) return note - d;
        if (inMask (note + d, mask)) return note + d;
    }
    return note;
}

int scaleStepUp (int note, uint16_t mask)
{
    mask &= 0xFFF;
    if (mask == 0) mask = 0xFFF;
    for (int d = 1; d <= 12; ++d) if (inMask (note + d, mask)) return note + d;
    return note + 1;
}

int scaleStepDown (int note, uint16_t mask)
{
    mask &= 0xFFF;
    if (mask == 0) mask = 0xFFF;
    for (int d = 1; d <= 12; ++d) if (inMask (note - d, mask)) return note - d;
    return note - 1;
}

const char* pitchClassName (int pc)
{
    static const char* n[] = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
    return n[((pc % 12) + 12) % 12];
}

std::string noteName (int midiNote)
{
    return std::string (pitchClassName (midiNote)) + std::to_string (midiNote / 12 - 1);
}

} // namespace bld
