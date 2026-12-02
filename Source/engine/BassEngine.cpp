#include "BassEngine.h"

#include <algorithm>
#include <climits>
#include <cmath>

namespace bld
{

namespace
{
    constexpr size_t kTakeCapacity = 4096;

    long long floorDiv (long long a, long long b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }
}

BassEngine::BassEngine()
{
    take.reserve (kTakeCapacity);
    prevTake.reserve (kTakeCapacity);
}

void BassEngine::prepare (double sr)
{
    sampleRate = sr > 0.0 ? sr : 48000.0;
    reset();
}

void BassEngine::reset()
{
    held.fill (0);
    heldTotal = 0;
    inputChord = lastInputChord = Chord();
    running = hostMode = false;
    expectedNextBeat = -1.0e9;
    freeBeat = 0.0;
    nextK = 0;
    soundingPitch = soundingRoot = prevPitch = -1;
    take.clear();
    prevTake.clear();
    uiChord = 0;
    uiStep = -1;
    uiPitch = -1;
    uiHeldMask = 0;
    uiRunning = false;
}

void BassEngine::setSettings (const Settings& s)
{
    if (s.demo != lastDemo && s.demo > 0) lastInputChord = Chord();   // a newly picked demo takes over
    lastDemo = s.demo;
    settings = s;
}

double BassEngine::stepBeat (long long k) const
{
    const double sl = settings.stepBeats();
    double b = (double) k * sl;
    if (k & 1) b += (std::clamp (settings.swing, 50.0f, 75.0f) / 100.0 - 0.5) * 2.0 * sl;
    return b;
}

long long BassEngine::firstStepAtOrAfter (double beat) const
{
    long long k = (long long) std::floor (beat / settings.stepBeats()) - 2;
    while (stepBeat (k) < beat - 1.0e-9) ++k;
    return k;
}

bool BassEngine::active() const
{
    return heldTotal > 0 || (settings.hold && lastInputChord.valid) || settings.demo > 0;
}

Chord BassEngine::chordAt (double beat) const
{
    if (heldTotal > 0) return inputChord;
    if (settings.hold && lastInputChord.valid) return lastInputChord;
    const auto& demos = demoProgressions();
    if (settings.demo > 0 && settings.demo < (int) demos.size())
    {
        const long long bar = (long long) std::floor (beat / 4.0 + 1.0e-9);
        const auto& notes = demos[(size_t) settings.demo].chords[(size_t) (((bar % 4) + 4) % 4)];
        uint16_t mask = 0;
        int lowest = 128;
        for (int n : notes)
            if (n >= 0) { mask = (uint16_t) (mask | (1u << (n % 12))); lowest = std::min (lowest, n); }
        return detectChord (mask, lowest < 128 ? lowest : -1);
    }
    return {};
}

void BassEngine::updateInputChord()
{
    uint16_t mask = 0;
    int lowest = -1;
    for (int n = 0; n < 128; ++n)
        if (held[(size_t) n] > 0)
        {
            mask = (uint16_t) (mask | (1u << (n % 12)));
            if (lowest < 0) lowest = n;
        }
    inputChord = detectChord (mask, lowest);
    if (inputChord.valid) lastInputChord = inputChord;
    uiHeldMask = mask;
}

void BassEngine::inputEvent (const MidiEvent& e, std::vector<MidiEvent>& out)
{
    const int type = e.status & 0xF0;
    const bool isOn = type == 0x90 && e.data2 > 0;
    const bool isOff = type == 0x80 || (type == 0x90 && e.data2 == 0);
    if (isOn || isOff)
    {
        auto& c = held[(size_t) (e.data1 & 127)];
        if (isOn && c < 255) { ++c; ++heldTotal; }
        if (isOff && c > 0) { --c; --heldTotal; }
        updateInputChord();
        if (settings.through) out.push_back (e);
        return;
    }
    if (type == 0xB0 && (e.data1 == 123 || e.data1 == 120))
    {
        held.fill (0);
        heldTotal = 0;
        updateInputChord();
    }
    out.push_back (e);   // controllers, pitch bend and the rest pass straight through
}

void BassEngine::startNote (int pitch, int velocity, int sample, double beat, double lengthBeats, std::vector<MidiEvent>& out)
{
    const auto ch = (uint8_t) (std::clamp (settings.outChannel, 1, 16) - 1);
    const MidiEvent on { sample, (uint8_t) (0x90 | ch), (uint8_t) pitch, (uint8_t) velocity };
    if (soundingPitch >= 0)
    {
        if (settings.glide && soundingPitch != pitch)
        {
            out.push_back (on);          // legato: new note first, then release the old one
            stopNote (sample, beat, out);
        }
        else
        {
            stopNote (sample, beat, out);
            out.push_back (on);
        }
    }
    else
        out.push_back (on);

    soundingPitch = pitch;
    outChannel = ch;
    offAtSample = absSample + sample + std::max (1LL, (long long) std::llround (lengthBeats / bps));
    prevPitch = pitch;
    uiPitch = pitch;

    if (take.size() >= kTakeCapacity)
        take.erase (take.begin(), take.begin() + (long) (kTakeCapacity / 2));
    take.push_back ({ beat, -1.0, pitch, velocity });
}

void BassEngine::stopNote (int sample, double beat, std::vector<MidiEvent>& out)
{
    if (soundingPitch < 0) return;
    out.push_back ({ sample, (uint8_t) (0x80 | outChannel), (uint8_t) soundingPitch, 0 });
    for (auto it = take.rbegin(); it != take.rend() && it - take.rbegin() < 4; ++it)
        if (it->off < 0.0 && it->pitch == soundingPitch) { it->off = std::max (it->on, beat); break; }
    soundingPitch = -1;
}

void BassEngine::endTake()
{
    if (take.empty()) return;
    const double span = take.back().on - take.front().on;
    if (span >= 4.0 || prevTake.empty())
    {
        prevTake.swap (take);
    }
    take.clear();
}

void BassEngine::fireStep (long long k, int sample, double beat, std::vector<MidiEvent>& out)
{
    uiStep = k;
    const long long bar = floorDiv (k, kStepsPerBar);
    const int step = (int) (k - bar * kStepsPerBar);
    const Chord chord = chordAt (beat);
    if (! chord.valid)
    {
        stopNote (sample, beat, out);
        return;
    }
    uiChord = chord.pack();

    StepNote sn = resolveRole (settings, bar, step);
    const int rootPitch = rootPitchFor (settings, chord);
    if (sn.role == Role::Tie)
    {
        if (soundingPitch < 0 || rootPitch == soundingRoot) return;
        sn = StepNote();                 // the chord moved under a held note: restart on the new root
        sn.role = Role::Root;
    }
    if (sn.role == Role::Rest) return;

    const NoteOut no = resolveNote (settings, sn, chord, prevPitch, bar, step);
    if (no.pitch < 0) return;
    const int ties = tieCount (settings, k);
    const double end = stepBeat (k + 1 + ties);
    double len = (end - beat) * std::clamp (settings.gate, 0.05f, 1.0f);
    if (sn.ghost) len = std::min (len, (stepBeat (k + 1) - beat) * 0.5);
    else if (settings.glide) len = (end - beat) + settings.stepBeats() * 0.25;
    len = std::max (len, 1.0 / 128.0);
    startNote (no.pitch, no.velocity, sample, beat, len, out);
    soundingRoot = rootPitch;
}

void BassEngine::process (const std::vector<MidiEvent>& in, std::vector<MidiEvent>& out,
                          int n, const TransportInfo& tr)
{
    if (n <= 0) return;

    if (! settings.enabled)
    {
        stopNote (0, blockBeat, out);
        if (running) endTake();
        running = false;
        uiRunning = false;
        const bool thr = settings.through;
        settings.through = true;         // bypassed: everything passes through
        for (auto& e : in) inputEvent (e, out);
        settings.through = thr;
        absSample += n;
        expectedNextBeat = -1.0e9;
        return;
    }

    const bool host = settings.syncToHost && tr.hostPlaying && tr.bpm > 0.0;
    const double bpm = host ? tr.bpm : (settings.syncToHost && tr.bpm > 0.0 ? tr.bpm : (double) settings.internalBpm);
    bps = std::max (1.0, bpm) / 60.0 / sampleRate;

    if (host)
    {
        const double tol = std::max (1.0e-4, bps * 4.0);
        if (! hostMode || std::abs (tr.ppq - expectedNextBeat) > tol)
        {
            stopNote (0, tr.ppq, out);       // start, loop or jump: begin cleanly at the new position
            endTake();
            nextK = firstStepAtOrAfter (tr.ppq);
        }
        hostMode = true;
        running = true;
        blockBeat = tr.ppq;
    }
    else
    {
        if (hostMode)
        {
            stopNote (0, blockBeat, out);    // transport stopped
            endTake();
            running = false;
            hostMode = false;
        }
        if (running && ! active())
        {
            stopNote (0, freeBeat, out);
            endTake();
            running = false;
        }
        blockBeat = freeBeat;
        if (! running && active())
        {
            running = true;
            blockBeat = 0.0;
            nextK = 0;
        }
    }

    size_t ii = 0;
    int pos = 0;
    for (;;)
    {
        const int sIn = ii < in.size() ? std::clamp (in[ii].sampleOffset, pos, n - 1) : INT_MAX;
        int sStep = INT_MAX;
        if (running)
        {
            const double x = (stepBeat (nextK) - blockBeat) / bps;
            const int s = std::max (pos, (int) std::ceil (x - 1.0e-6));
            if (x < (double) n - 1.0e-6 && s < n) sStep = s;
        }
        int sOff = INT_MAX;
        if (soundingPitch >= 0)
        {
            const long long r = offAtSample - absSample;
            if (r < n) sOff = (int) std::max<long long> (r, pos);
        }
        const int s = std::min ({ sIn, sStep, sOff });
        if (s == INT_MAX) break;
        pos = s;

        if (sIn == s)
        {
            while (ii < in.size() && std::clamp (in[ii].sampleOffset, pos, n - 1) == s)
                inputEvent (in[ii++], out);
            if (host)
            {
                if (! active()) stopNote (s, blockBeat + s * bps, out);
            }
            else if (running && ! active())
            {
                stopNote (s, blockBeat + s * bps, out);
                endTake();
                running = false;
            }
            else if (! running && active())
            {
                running = true;
                blockBeat = -s * bps;            // the free clock starts on the first chord
                nextK = 0;
            }
            continue;
        }
        if (sStep == s)
        {
            const double b = stepBeat (nextK);
            fireStep (nextK, s, b, out);
            ++nextK;
            continue;
        }
        stopNote (s, blockBeat + s * bps, out);
    }

    if (host) expectedNextBeat = blockBeat + n * bps;
    else if (running) freeBeat = blockBeat + n * bps;
    else freeBeat = 0.0;
    uiRunning = running && chordAt (blockBeat).valid;
    absSample += n;

    std::stable_sort (out.begin(), out.end(), [] (const MidiEvent& a, const MidiEvent& b) { return a.sampleOffset < b.sampleOffset; });
}

std::vector<RecNote> BassEngine::clipFromCapture (int bars) const
{
    auto spanOf = [] (const std::vector<RecNote>& t) { return t.empty() ? -1.0 : t.back().on - t.front().on; };
    const std::vector<RecNote>* src = &take;
    if (spanOf (take) < bars * 4.0 - 4.0 && spanOf (prevTake) > spanOf (take)) src = &prevTake;
    std::vector<RecNote> clip;
    if (src->empty()) return clip;

    const long long endBar = (long long) std::floor (src->back().on / 4.0) + 1;
    const long long startBar = std::max ((long long) std::floor (src->front().on / 4.0), endBar - bars);
    const double b0 = startBar * 4.0, b1 = endBar * 4.0;
    for (const auto& r : *src)
    {
        if (r.on < b0 - 1.0e-9 || r.on >= b1) continue;
        RecNote c = r;
        c.on -= b0;
        c.off = (r.off < 0.0 ? r.on + 0.25 : r.off) - b0;
        c.off = std::min (c.off, b1 - b0);
        if (c.off <= c.on) c.off = c.on + 1.0 / 64.0;
        clip.push_back (c);
    }
    return clip;
}

std::vector<RecNote> BassEngine::renderClip (const Settings& sIn, const std::vector<std::vector<int>>& chordPerBar,
                                             int bars, double sr)
{
    BassEngine e;
    Settings s = sIn;
    s.syncToHost = true;
    s.hold = true;
    s.through = false;
    s.enabled = true;
    e.setSettings (s);
    e.prepare (sr);

    TransportInfo tr;
    tr.hostPlaying = true;
    tr.bpm = 120.0;
    const double samplesPerBar = 4.0 * 60.0 / tr.bpm * sr;
    const int block = 256;
    const long long total = (long long) std::ceil (bars * samplesPerBar);
    std::vector<MidiEvent> in, out;
    in.reserve (64);
    out.reserve (256);
    std::vector<int> sounding;
    long long t = 0;
    int nextBar = 0;
    while (t < total)
    {
        const int n = (int) std::min<long long> (block, total - t);
        in.clear();
        out.clear();
        while (nextBar < bars && (long long) std::ceil (nextBar * samplesPerBar) < t + n)
        {
            const int off = (int) std::max<long long> (0, (long long) std::ceil (nextBar * samplesPerBar) - t);
            if (! chordPerBar.empty())
            {
                const auto& c = chordPerBar[(size_t) nextBar % chordPerBar.size()];
                if (! c.empty())
                {
                    for (int p : sounding) in.push_back ({ off, 0x80, (uint8_t) p, 0 });
                    sounding.clear();
                    for (int p : c)
                        if (p >= 0 && p < 128) { in.push_back ({ off, 0x90, (uint8_t) p, 100 }); sounding.push_back (p); }
                }
            }
            ++nextBar;
        }
        tr.ppq = (double) t / samplesPerBar * 4.0;
        e.process (in, out, n, tr);
        t += n;
    }
    return e.clipFromCapture (bars);
}

} // namespace bld
