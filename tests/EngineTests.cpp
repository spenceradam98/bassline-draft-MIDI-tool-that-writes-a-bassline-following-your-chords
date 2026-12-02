// Engine tests: plain C++, no framework. Exit code 0 = pass.
#include "BassEngine.h"
#include "Presets.h"

#include <cmath>
#include <cstdio>
#include <set>
#include <string>
#include <vector>

using namespace bld;

static int failures = 0, checks = 0;
#define CHECK(cond) do { ++checks; if (! (cond)) { ++failures; std::printf ("  FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); } } while (0)

struct Ev { long long t; int status, d1, d2; };

struct Rig
{
    BassEngine eng;
    double sr = 48000.0;
    int block = 512;
    long long now = 0;
    std::vector<Ev> out;
    std::vector<MidiEvent> queued;
    TransportInfo tr;

    explicit Rig (Settings s = {}, bool host = true)
    {
        s.syncToHost = host;
        s.internalBpm = 120.0f;
        eng.setSettings (s);
        eng.prepare (sr);
        tr.hostPlaying = host;
        tr.bpm = 120.0;
    }
    void chord (std::initializer_list<int> notes, int at = 0)
    {
        for (int n : notes) queued.push_back ({ at, 0x90, (uint8_t) n, 100 });
    }
    void release (std::initializer_list<int> notes, int at = 0)
    {
        for (int n : notes) queued.push_back ({ at, 0x80, (uint8_t) n, 0 });
    }
    void run (double beats)
    {
        const long long end = now + (long long) std::llround (beats * 60.0 / 120.0 * sr);
        std::vector<MidiEvent> o;
        while (now < end)
        {
            o.clear();
            eng.process (queued, o, block, tr);
            queued.clear();
            for (auto& e : o) out.push_back ({ now + e.sampleOffset, e.status, e.data1, e.data2 });
            now += block;
            if (tr.hostPlaying) tr.ppq += block * tr.bpm / 60.0 / sr;
        }
    }
    double beatOf (long long t) const { return (double) t / sr * 2.0; }
    std::vector<Ev> ons() const
    {
        std::vector<Ev> v;
        for (auto& e : out) if ((e.status & 0xF0) == 0x90 && e.d2 > 0) v.push_back (e);
        return v;
    }
    // Max notes sounding at once on the output channel, and whether every on got its off.
    void voices (int& maxOn, bool& balanced, int channel = 0) const
    {
        std::set<int> on;
        maxOn = 0;
        for (auto& e : out)
        {
            if ((e.status & 0x0F) != channel) continue;
            const int t = e.status & 0xF0;
            if (t == 0x90 && e.d2 > 0) on.insert (e.d1);
            else if (t == 0x80 || t == 0x90) on.erase (e.d1);
            maxOn = std::max (maxOn, (int) on.size());
        }
        balanced = on.empty();
    }
};

static Settings plain (int style = 0)
{
    Settings s;
    s.style = style;
    s.variation = 0.0f;
    s.rests = 0.0f;
    s.octaveJumps = 0.5f;
    s.swing = 50.0f;
    s.scale = 0;
    return s;
}

static void testChords()
{
    std::printf ("chord detection\n");
    auto det = [] (std::initializer_list<int> notes) {
        uint16_t m = 0; int lo = 128;
        for (int n : notes) { m = (uint16_t) (m | (1u << (n % 12))); lo = std::min (lo, n); }
        return detectChord (m, lo);
    };
    CHECK (det ({ 60, 64, 67 }).name() == "C");
    CHECK (det ({ 57, 60, 64 }).name() == "Am");
    CHECK (det ({ 57, 60, 64, 67 }).name() == "Am7");
    CHECK (det ({ 60, 64, 67, 69 }).name() == "C6");
    CHECK (det ({ 64, 67, 72 }).name() == "C/E");
    CHECK (det ({ 48, 51, 55, 58, 62 }).name() == "Cm9");
    CHECK (det ({ 55, 59, 62, 65 }).name() == "G7");
    CHECK (det ({ 59, 62, 65, 69 }).name() == "Bm7b5");
    CHECK (det ({ 52, 56, 59, 62, 66 }).name() == "E9");
    CHECK (det ({ 60, 67 }).name() == "C5");
    CHECK (det ({ 62 }).name() == "D");
    CHECK (det ({ 60, 65, 67 }).name() == "Csus4");
    CHECK (! detectChord (0, -1).valid);
    const Chord c = det ({ 57, 60, 64, 67 });
    CHECK (Chord::unpack (c.pack()) == c);
}

static void testScales()
{
    std::printf ("scales\n");
    const uint16_t cMajor = absoluteScaleMask (2, 0, {});
    CHECK (quantise (61, cMajor) == 60);       // C# -> C (ties go down)
    CHECK (quantise (66, cMajor) == 65);       // F# -> F
    CHECK (quantise (64, cMajor) == 64);
    CHECK (scaleStepUp (64, cMajor) == 65);
    CHECK (scaleStepDown (60, cMajor) == 59);
    CHECK (quantise (61, 0xFFF) == 61);
    const Chord am = detectChord ((1u << 9) | (1u << 0) | (1u << 4), 57);
    const uint16_t follow = absoluteScaleMask (kScaleFollowChord, 0, am);   // A dorian
    CHECK (((follow >> 6) & 1) == 1 && ((follow >> 5) & 1) == 0 && ((follow >> 11) & 1) == 1);
}

static void testStylesWellFormed()
{
    std::printf ("styles\n");
    CHECK (styles().size() >= 6);
    for (const auto& st : styles())
    {
        CHECK (! st.bars.empty());
        for (auto* b : st.bars)
        {
            CHECK (std::string (b).size() == 16);
            CHECK (std::string (b).find_first_not_of ("Rr5v37apgqO-.") == std::string::npos);
        }
    }
    bool hasTwoStep = false, hasRolling = false, hasWalking = false;
    for (const auto& st : styles())
    {
        const std::string n = st.name;
        hasTwoStep |= n == "2-Step";
        hasRolling |= n == "Rolling";
        hasWalking |= n == "Walking Funk";
    }
    CHECK (hasTwoStep && hasRolling && hasWalking);
}

static void testFollowsChord()
{
    std::printf ("follows the chord\n");
    Rig r (plain());
    r.chord ({ 57, 60, 64 });      // Am
    r.run (4.0);
    auto on = r.ons();
    CHECK (! on.empty());
    CHECK (! on.empty() && on[0].t == 0 && on[0].d1 == 33);   // A1 on the downbeat
    r.release ({ 57, 60, 64 });
    r.chord ({ 53, 57, 60 });      // F
    const long long change = r.now;
    r.run (4.0);
    bool sawF = false;
    for (auto& e : r.ons()) if (e.t >= change && e.d1 % 12 == 5) sawF = true;
    CHECK (sawF);
    int maxOn = 0; bool bal = false;
    r.voices (maxOn, bal);
    CHECK (maxOn == 1);
}

static void testNoChordNoNotes()
{
    std::printf ("silent without a chord\n");
    Rig r (plain());
    r.run (8.0);
    CHECK (r.ons().empty());
}

static void testHold()
{
    std::printf ("hold\n");
    Settings s = plain (1);
    s.hold = false;
    Rig r (s);
    r.chord ({ 48, 52, 55 });
    r.run (1.0);
    r.release ({ 48, 52, 55 });
    const long long rel = r.now;
    r.run (4.0);
    bool after = false;
    for (auto& e : r.ons()) if (e.t > rel) after = true;
    CHECK (! after);
    int maxOn = 0; bool bal = false;
    r.voices (maxOn, bal);
    CHECK (bal);   // released notes are switched off

    s.hold = true;
    Rig h (s);
    h.chord ({ 48, 52, 55 });
    h.run (1.0);
    h.release ({ 48, 52, 55 });
    const long long rel2 = h.now;
    h.run (8.0);
    bool after2 = false;
    for (auto& e : h.ons()) if (e.t > rel2) after2 = true;
    CHECK (after2);
}

static void testGridAndSwing()
{
    std::printf ("grid, swing and timing\n");
    Settings s = plain (4);   // Offbeat Pump: "..R-..r-..r-..r-"
    Rig r (s);
    r.chord ({ 48, 52, 55 });
    r.run (4.0);
    auto on = r.ons();
    CHECK (on.size() == 4);
    if (on.size() == 4)
    {
        CHECK (std::abs (r.beatOf (on[0].t) - 0.5) < 1e-3);
        CHECK (std::abs (r.beatOf (on[1].t) - 1.5) < 1e-3);
    }

    // 2-Step bar 0 "R--..r.O..r-..5.": step 5 is odd, so swing delays it.
    Settings w = plain (0);
    w.swing = 75.0f;
    w.phrase = 0;
    Rig sw (w);
    sw.chord ({ 48, 52, 55 });
    sw.run (4.0);
    bool found = false;
    for (auto& e : sw.ons())
        if (std::abs (sw.beatOf (e.t) - (5 * 0.25 + 0.125)) < 2e-3) found = true;
    CHECK (found);

    Settings e8 = plain (4);
    e8.grid = 0;   // 1/8: the pattern is twice as long
    Rig r8 (e8);
    r8.chord ({ 48, 52, 55 });
    r8.run (8.0);
    auto on8 = r8.ons();
    CHECK (on8.size() == 4);
    if (! on8.empty()) CHECK (std::abs (r8.beatOf (on8[0].t) - 1.0) < 1e-3);
}

static void testTiesAndGate()
{
    std::printf ("ties and gate\n");
    Settings s = plain (1);  // Rolling "R-------..r-5---"
    s.phrase = 0;
    s.gate = 1.0f;
    Rig r (s);
    r.chord ({ 48, 52, 55 });
    r.run (4.0);
    long long onT = -1, offT = -1;
    for (auto& e : r.out)
    {
        if ((e.status & 0xF0) == 0x90 && e.d2 > 0 && onT < 0) onT = e.t;
        else if (onT >= 0 && offT < 0 && ((e.status & 0xF0) == 0x80)) offT = e.t;
    }
    CHECK (onT == 0);
    CHECK (std::abs (r.beatOf (offT) - 2.0) < 1e-3);   // 8 steps of 1/16

    s.gate = 0.5f;
    Rig g (s);
    g.chord ({ 48, 52, 55 });
    g.run (4.0);
    long long off2 = -1;
    for (auto& e : g.out) if ((e.status & 0xF0) == 0x80) { off2 = e.t; break; }
    CHECK (std::abs (g.beatOf (off2) - 1.0) < 1e-3);
}

static void testGlide()
{
    std::printf ("glide\n");
    Settings s = plain (3);   // Octave Funk: lots of pitch changes
    s.glide = true;
    Rig r (s);
    r.chord ({ 48, 52, 55 });
    r.run (8.0);
    int maxOn = 0; bool bal = false;
    r.voices (maxOn, bal);
    CHECK (maxOn == 2);       // overlap for legato
    // every overlap is an on followed at the same time by the old note's off
    bool ordered = true;
    for (size_t i = 0; i + 1 < r.out.size(); ++i)
        if ((r.out[i].status & 0xF0) == 0x90 && (r.out[i + 1].status & 0xF0) == 0x80 && r.out[i].t == r.out[i + 1].t)
            ordered &= r.out[i].d1 != r.out[i + 1].d1;
    CHECK (ordered);

    s.glide = false;
    Rig m (s);
    m.chord ({ 48, 52, 55 });
    m.run (8.0);
    m.voices (maxOn, bal);
    CHECK (maxOn == 1);
}

static void testDeterminismAndSeed()
{
    std::printf ("determinism and seed\n");
    Settings s = plain (2);
    s.variation = 0.6f;
    s.rests = 0.2f;
    auto pitches = [] (const Settings& st) {
        Rig r (st);
        r.chord ({ 52, 56, 59, 62 });
        r.run (16.0);
        std::vector<long long> v;
        for (auto& e : r.ons()) { v.push_back (e.t); v.push_back (e.d1); }
        return v;
    };
    CHECK (pitches (s) == pitches (s));
    Settings s2 = s;
    s2.seed = 1234;
    CHECK (pitches (s) != pitches (s2));
}

static void testRests()
{
    std::printf ("rests\n");
    Settings s = plain (2);
    s.rests = 1.0f;
    Rig r (s);
    r.chord ({ 48, 52, 55 });
    r.run (16.0);
    auto on = r.ons();
    CHECK (on.size() == 4);   // only the downbeats remain
    for (auto& e : on) CHECK (std::fmod (r.beatOf (e.t) + 1e-6, 4.0) < 1e-3);
}

static void testOctaveAndScaleLock()
{
    std::printf ("octave, root source and scale lock\n");
    Settings s = plain (1);
    s.octave = 2;
    Rig r (s);
    r.chord ({ 60, 64, 67 });
    r.run (1.0);
    CHECK (! r.ons().empty() && r.ons()[0].d1 == 36);   // C2

    Settings lo = plain (1);
    lo.rootSource = 1;     // lowest note: C/E plays E
    Rig l (lo);
    l.chord ({ 64, 67, 72 });
    l.run (1.0);
    CHECK (! l.ons().empty() && l.ons()[0].d1 % 12 == 4);

    // Walking funk uses approach and passing notes; with C major pentatonic every note stays in it.
    Settings sc = plain (2);
    sc.variation = 0.8f;
    sc.scale = 9;          // Major Pentatonic
    sc.scaleRoot = 0;
    Rig k (sc);
    k.chord ({ 55, 59, 62, 65 });   // G7: B and F are outside the scale
    k.run (32.0);
    const uint16_t pent = absoluteScaleMask (9, 0, {});
    bool allIn = ! k.ons().empty();
    for (auto& e : k.ons()) allIn &= ((pent >> (e.d1 % 12)) & 1) != 0;
    CHECK (allIn);

    // Off: chromatic approach notes appear.
    Settings ch = plain (2);
    Rig c (ch);
    c.chord ({ 48, 52, 55 });
    c.run (8.0);
    bool chrom = false;
    for (auto& e : c.ons()) chrom |= (e.d1 % 12 == 11 || e.d1 % 12 == 1);
    CHECK (chrom);
}

static void testLoopAndStop()
{
    std::printf ("transport jumps and stops\n");
    Rig r (plain (1));
    r.chord ({ 48, 52, 55 });
    r.run (3.9);
    r.tr.ppq = 0.0;            // loop back
    r.run (2.0);
    r.tr.hostPlaying = false;  // stop: free clock keeps going because the chord is held
    r.run (2.0);
    int maxOn = 0; bool bal = false;
    r.voices (maxOn, bal);
    CHECK (maxOn == 1);
    r.release ({ 48, 52, 55 });
    Settings s = plain (1); s.hold = false; s.syncToHost = true;
    r.eng.setSettings (s);
    r.run (1.0);
    r.voices (maxOn, bal);
    CHECK (bal);
}

static void testFreeRunning()
{
    std::printf ("free-running clock\n");
    Rig r (plain (4), false);
    r.run (1.0);
    CHECK (r.ons().empty());
    const long long start = r.now + 100;
    r.chord ({ 50, 53, 57 }, 100);
    r.run (4.0);
    auto on = r.ons();
    CHECK (! on.empty());
    if (! on.empty()) CHECK (std::abs (r.beatOf (on[0].t - start) - 0.5) < 1e-3);   // offbeat after the chord
}

static void testDemoAndThrough()
{
    std::printf ("demo progression, through, channel, bypass\n");
    Settings s = plain (0);
    s.demo = 1;           // Garage Minor: Cm7 Abmaj7 Ebmaj7 Bb7
    s.outChannel = 3;
    Rig r (s);
    r.run (16.0);
    std::set<int> roots;
    for (auto& e : r.ons())
    {
        CHECK ((e.status & 0x0F) == 2);
        if (std::fmod (r.beatOf (e.t) + 1e-6, 4.0) < 1e-3) roots.insert (e.d1 % 12);
    }
    CHECK (roots == std::set<int> ({ 0, 8, 3, 10 }));

    Settings t = plain (0);
    t.through = true;
    Rig th (t);
    th.chord ({ 60, 64, 67 });
    th.queued.push_back ({ 5, 0xB0, 1, 64 });
    th.run (1.0);
    int chordOut = 0, cc = 0;
    for (auto& e : th.out)
    {
        if ((e.status & 0xF0) == 0x90 && e.d1 >= 60) ++chordOut;
        if ((e.status & 0xF0) == 0xB0) ++cc;
    }
    CHECK (chordOut == 3 && cc == 1);

    Settings off = plain (0);
    off.enabled = false;
    Rig b (off);
    b.chord ({ 60, 64, 67 });
    b.run (2.0);
    CHECK (b.ons().size() == 3);  // only the chord passes through
}

static void testClips()
{
    std::printf ("MIDI clips\n");
    Settings s = plain (0);
    auto clip = BassEngine::renderClip (s, { { 48, 51, 55 }, { 53, 56, 60 } }, 4);
    CHECK (! clip.empty());
    bool inRange = true;
    for (auto& n : clip) inRange &= n.on >= 0.0 && n.off > n.on && n.off <= 16.0 + 1e-9;
    CHECK (inRange);
    CHECK (! clip.empty() && std::abs (clip[0].on) < 1e-6 && clip[0].pitch == 24);
    bool fInBar2 = false;
    for (auto& n : clip) if (n.on >= 4.0 && n.on < 4.01 && n.pitch % 12 == 5) fInBar2 = true;
    CHECK (fInBar2);

    Rig r (plain (0));
    r.tr.ppq = 2.0;          // start mid-bar
    r.chord ({ 48, 52, 55 });
    r.run (10.0);
    auto c = r.eng.clipFromCapture (2);
    CHECK (! c.empty());
    bool ok = true;
    for (auto& n : c) ok &= n.on >= 0.0 && n.on < 8.0;
    CHECK (ok);
}

static void testPresets()
{
    std::printf ("presets\n");
    CHECK (factoryPresets().size() >= 20);
    std::set<std::string> names;
    for (auto& p : factoryPresets())
    {
        names.insert (p.name);
        Preset q;
        CHECK (fromText (toText (p), q));
        CHECK (q.name == p.name && q.settings.style == p.settings.style && q.settings.seed == p.settings.seed
               && q.settings.scale == p.settings.scale && q.settings.glide == p.settings.glide
               && std::abs (q.settings.variation - p.settings.variation) < 1e-4f);
        // every preset plays something over a demo progression
        Settings st = p.settings;
        st.demo = 3;
        Rig r (st);
        r.run (8.0);
        CHECK (! r.ons().empty());
        int maxOn = 0; bool bal = false;
        r.voices (maxOn, bal);
        CHECK (maxOn <= (st.glide ? 2 : 1));
    }
    CHECK (names.size() == factoryPresets().size());
    Preset junk;
    CHECK (! fromText ("hello=1\n", junk));
}

int main()
{
    testChords();
    testScales();
    testStylesWellFormed();
    testFollowsChord();
    testNoChordNoNotes();
    testHold();
    testGridAndSwing();
    testTiesAndGate();
    testGlide();
    testDeterminismAndSeed();
    testRests();
    testOctaveAndScaleLock();
    testLoopAndStop();
    testFreeRunning();
    testDemoAndThrough();
    testClips();
    testPresets();
    std::printf ("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
