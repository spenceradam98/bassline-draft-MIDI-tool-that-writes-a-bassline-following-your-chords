#include "Styles.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace bld
{

const std::vector<StyleDef>& styles()
{
    // Each string is one bar of 16 steps. See Styles.h for the characters.
    static const std::vector<StyleDef> s {
        { "2-Step", "Garage", {
            "R--..r.O..r-..5.",
            "R--..r.O.r..O-.a",
            "R-..5-.r..O..r-.",
            "R-.rO.r.O.r5.O.a" }, true },
        { "Rolling", "Jungle", {
            "R-------..r-5---",
            "R-----r-..r-----",
            "R-------r--.O---",
            "R---r---r-O-5-a-" }, true },
        { "Walking Funk", "Electrofunk", {
            "R..g3..r5..g7.a.",
            "R.rO..3.5.g.O.ap",
            "R..r.O.g5..r3.a.",
            "R.rO3.5.O7.5.3ap" }, true },
        { "Octave Funk", "Electrofunk", {
            "R.O.rO.r.O..R.O.",
            "R.Or.O.r.O.rO.5.",
            "R.ORO.RO.rO5.O7a" }, true },
        { "Offbeat Pump", "Garage / rave", {
            "..R-..r-..r-..r-",
            "..R-..r-..O-..r-",
            "..R-..r-..O-.ra-" }, true },
        { "Dub Drop", "Dub", {
            "R-----..5-.r--..",
            "R-----..O-.5--..",
            "R-------v---r-..",
            "R-----..5-.r.3.a" }, true },
    };
    return s;
}

double hash01 (uint32_t seed, long long a, int b, int salt)
{
    uint64_t x = (uint64_t) seed * 0x9E3779B97F4A7C15ull;
    x ^= (uint64_t) (a + 0x1234567) * 0xBF58476D1CE4E5B9ull;
    x ^= (uint64_t) (b + 77) * 0x94D049BB133111EBull;
    x ^= (uint64_t) (salt + 1) * 0xD6E8FEB86659FD93ull;
    x ^= x >> 31; x *= 0xBF58476D1CE4E5B9ull;
    x ^= x >> 27; x *= 0x94D049BB133111EBull;
    x ^= x >> 33;
    return (double) (x >> 11) * (1.0 / 9007199254740992.0);
}

static const StyleDef& styleOf (const Settings& s)
{
    const auto& all = styles();
    return all[(size_t) std::clamp (s.style, 0, (int) all.size() - 1)];
}

int barVariant (const Settings& s, long long bar)
{
    const auto& st = styleOf (s);
    const int n = (int) st.bars.size();
    const int plain = st.hasFill ? std::max (1, n - 1) : n;
    const int len = s.phraseBars();
    const long long pb = ((bar % len) + len) % len;
    if (pb == 0) return 0;
    if (st.hasFill && len >= 2 && pb == len - 1) return n - 1;
    return std::min (plain - 1, (int) (hash01 (s.seed, pb, 0, 9) * plain));
}

static long long phraseBar (const Settings& s, long long bar)
{
    const int len = s.phraseBars();
    return ((bar % len) + len) % len;
}

static StepNote fromChar (char c)
{
    StepNote n;
    switch (c)
    {
        case 'R': n.role = Role::Root; n.accent = true; break;
        case 'r': n.role = Role::Root; break;
        case 'O': n.role = Role::Octave; break;
        case '5': n.role = Role::Fifth; break;
        case 'v': n.role = Role::FifthBelow; break;
        case '3': n.role = Role::Third; break;
        case '7': n.role = Role::Seventh; break;
        case 'a': n.role = Role::Approach; break;
        case 'p': n.role = Role::Passing; break;
        case 'g': n.role = Role::Root; n.ghost = true; break;
        case 'q': n.role = Role::Octave; n.ghost = true; break;
        case '-': n.role = Role::Tie; break;
        default:  n.role = Role::Rest; break;
    }
    return n;
}

static bool isNote (Role r) { return r != Role::Rest && r != Role::Tie; }

StepNote resolveRole (const Settings& s, long long bar, int step)
{
    const auto& st = styleOf (s);
    const char* str = st.bars[(size_t) barVariant (s, bar)];
    step = std::clamp (step, 0, kStepsPerBar - 1);
    StepNote n = fromChar (str[(size_t) step]);
    const long long pb = phraseBar (s, bar);
    const uint32_t seed = s.seed;

    // Variation: change written notes, and sometimes add ghost notes in the gaps.
    if (isNote (n.role) && step != 0)
    {
        if (hash01 (seed, pb, step, 1) < s.variation * 0.5)
        {
            switch ((int) (hash01 (seed, pb, step, 2) * 4.0))
            {
                case 0: n.role = Role::Rest; n.accent = false; break;
                case 1:
                    switch (n.role)
                    {
                        case Role::Root:       n.role = Role::Octave; break;
                        case Role::Octave:     n.role = Role::Root; break;
                        case Role::Fifth:      n.role = Role::FifthBelow; break;
                        case Role::FifthBelow: n.role = Role::Fifth; break;
                        case Role::Third:      n.role = Role::Fifth; break;
                        case Role::Seventh:    n.role = Role::Octave; break;
                        case Role::Approach:   n.role = Role::Passing; break;
                        case Role::Passing:    n.role = Role::Approach; break;
                        case Role::Rest: case Role::Tie: break;
                    }
                    break;
                case 2: n.ghost = true; n.accent = false; break;
                default: n.role = Role::Passing; break;
            }
        }
    }
    else if (n.role == Role::Rest && step != 0)
    {
        // Only fill a gap when the next written step isn't a tie (that would hold a ghost).
        const char next = step + 1 < kStepsPerBar ? str[(size_t) step + 1] : '.';
        if (next != '-' && hash01 (seed, pb, step, 3) < s.variation * 0.3)
        {
            n.role = hash01 (seed, pb, step, 4) < 0.7 ? Role::Root : Role::Octave;
            n.ghost = true;
        }
    }

    // Rests control: drop notes, but never the downbeat of a bar.
    if (isNote (n.role) && step != 0)
    {
        const double chance = n.accent ? s.rests * 0.5 : s.rests;
        if (hash01 (seed, pb, step, 5) < chance)
        {
            n.role = Role::Rest;
            n.accent = n.ghost = false;
        }
    }

    // Octave jumps: 0.5 plays the written octaves; lower removes them, higher adds more.
    if (n.role == Role::Octave)
    {
        if (hash01 (seed, pb, step, 6) >= std::min (1.0, 2.0 * s.octaveJumps)) n.role = Role::Root;
    }
    else if (n.role == Role::Root || n.role == Role::Fifth)
    {
        const double up = std::max (0.0, 2.0 * s.octaveJumps - 1.0) * 0.5;
        if (step != 0 && hash01 (seed, pb, step, 7) < up) n.octaveShift = 1;
    }
    return n;
}

int rootPitchFor (const Settings& s, const Chord& chord)
{
    const int pc = s.rootSource == 1 && chord.lowest >= 0 ? chord.lowest % 12
                 : s.rootSource == 1 ? chord.bass : chord.root;
    return 12 * (std::clamp (s.octave, 0, 3) + 1) + pc;
}

// Pitch for a chord tone `interval` semitones above the chord root, placed above `rootPitch`.
static int toneAbove (const Chord& c, int rootPitch, int interval)
{
    if (interval >= 12) return rootPitch + 12;
    const int pc = (c.root + interval) % 12;
    int off = ((pc - rootPitch % 12) % 12 + 12) % 12;
    if (off == 0 && interval != 0) off = 12;
    return rootPitch + off;
}

NoteOut resolveNote (const Settings& s, const StepNote& sn, const Chord& chord, int prevPitch, long long bar, int step)
{
    NoteOut o;
    if (! isNote (sn.role) || ! chord.valid) return o;
    const auto& q = chord.q();
    const int root = rootPitchFor (s, chord);
    const uint16_t lock = absoluteScaleMask (s.scale, s.scaleRoot, chord);
    const uint16_t melodic = s.scale == kScaleOff ? absoluteScaleMask (kScaleFollowChord, 0, chord) : lock;
    const long long pb = phraseBar (s, bar);
    int p = root;
    switch (sn.role)
    {
        case Role::Root:       p = root; break;
        case Role::Octave:     p = root + 12; break;
        case Role::Fifth:      p = toneAbove (chord, root, q.fifth); break;
        case Role::FifthBelow: p = toneAbove (chord, root, q.fifth) - 12; break;
        case Role::Third:      p = toneAbove (chord, root, q.third); break;
        case Role::Seventh:    p = toneAbove (chord, root, q.seventh); break;
        case Role::Approach:
        {
            const bool fromAbove = hash01 (s.seed, pb, step, 8) < 0.3;
            if (s.scale == kScaleOff) p = fromAbove ? root + 1 : root - 1;
            else p = fromAbove ? scaleStepUp (root, lock) : scaleStepDown (root, lock);
            break;
        }
        case Role::Passing:
        {
            const int from = prevPitch >= 0 ? prevPitch : root;
            p = from >= root + 7 ? scaleStepDown (from, melodic) : scaleStepUp (from, melodic);
            break;
        }
        case Role::Rest: case Role::Tie: break;
    }
    p += 12 * sn.octaveShift;
    if (s.scale != kScaleOff) p = quantise (p, lock);
    o.pitch = std::clamp (p, 0, 127);

    int v = s.velocity;
    if (sn.accent) v += s.accent;
    if (sn.ghost) v = (int) std::lround (v * 0.55);
    if (s.humanise > 0)
        v += (int) std::lround ((hash01 (s.seed, bar, step, 10) * 2.0 - 1.0) * s.humanise);
    o.velocity = std::clamp (v, 1, 127);
    return o;
}

int tieCount (const Settings& s, long long k)
{
    int n = 0;
    for (long long j = k + 1; n < 31; ++j, ++n)
    {
        const long long bar = j >= 0 ? j / kStepsPerBar : (j - kStepsPerBar + 1) / kStepsPerBar;
        const int step = (int) (j - bar * kStepsPerBar);
        if (resolveRole (s, bar, step).role != Role::Tie) break;
    }
    return n;
}

const std::vector<DemoProgression>& demoProgressions()
{
    static const std::vector<DemoProgression> d {
        { "Off", { { { -1, -1, -1, -1, -1 }, { -1, -1, -1, -1, -1 }, { -1, -1, -1, -1, -1 }, { -1, -1, -1, -1, -1 } } } },
        // Cm7 | Abmaj7 | Ebmaj7 | Bb7
        { "Garage Minor", { { { 48, 51, 55, 58, -1 }, { 56, 60, 63, 67, -1 }, { 51, 55, 58, 62, -1 }, { 58, 62, 65, 68, -1 } } } },
        // Fm7 | Fm7 | Dbmaj7 | Eb
        { "Jungle Roller", { { { 53, 56, 60, 63, -1 }, { 53, 56, 60, 63, -1 }, { 49, 53, 56, 60, -1 }, { 51, 55, 58, -1, -1 } } } },
        // E9 | E9 | A9 | B7
        { "Funk Vamp", { { { 52, 56, 59, 62, 66 }, { 52, 56, 59, 62, 66 }, { 57, 61, 64, 67, 71 }, { 59, 63, 66, 69, -1 } } } },
        // Am | Am | Dm | Em
        { "Dub Minor", { { { 57, 60, 64, -1, -1 }, { 57, 60, 64, -1, -1 }, { 50, 53, 57, -1, -1 }, { 52, 55, 59, -1, -1 } } } },
    };
    return d;
}

} // namespace bld
