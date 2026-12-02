// Bassline Draft engine: chord notes in -> bass line MIDI out, sample accurate.
// Plain C++17, no JUCE. No allocation in process() once prepare() has reserved its buffers.
#pragma once

#include "Styles.h"

#include <array>
#include <atomic>
#include <vector>

namespace bld
{

struct MidiEvent
{
    int sampleOffset = 0;
    uint8_t status = 0, data1 = 0, data2 = 0;
};

struct TransportInfo
{
    bool hostPlaying = false;
    double ppq = 0.0;        // host position in quarter notes at block start (valid when playing)
    double bpm = 120.0;      // host tempo, or <= 0 when unknown
};

// A captured output note, in beats (quarter notes).
struct RecNote
{
    double on = 0.0, off = -1.0;
    int pitch = 0, velocity = 0;
};

class BassEngine
{
public:
    BassEngine();

    void prepare (double sampleRate);
    void reset();                                   // silence, forget held notes and the capture

    void setSettings (const Settings& s);
    const Settings& getSettings() const { return settings; }

    // Input events must be sorted by sampleOffset. Output is appended to `out`, in time order.
    void process (const std::vector<MidiEvent>& in, std::vector<MidiEvent>& out,
                  int numSamples, const TransportInfo& transport);

    // The chord the bass is following right now (held, held-over or demo).
    Chord chordAt (double beat) const;

    // Captured output: the current continuous take, and the one before the last jump or stop.
    const std::vector<RecNote>& currentTake() const { return take; }
    const std::vector<RecNote>& previousTake() const { return prevTake; }

    // The last `bars` complete bars of the best take, shifted to start at beat 0.
    std::vector<RecNote> clipFromCapture (int bars) const;

    // Renders a clip offline: one chord per bar (MIDI notes; an empty bar holds the last chord).
    static std::vector<RecNote> renderClip (const Settings& s, const std::vector<std::vector<int>>& chordPerBar,
                                            int bars, double sampleRate = 48000.0);

    // UI feedback (safe to read from another thread).
    std::atomic<uint32_t> uiChord { 0 };            // Chord::pack()
    std::atomic<long long> uiStep { -1 };           // absolute step index of the last fired step
    std::atomic<int> uiPitch { -1 };                // last note played
    std::atomic<int> uiHeldMask { 0 };              // held pitch classes
    std::atomic<bool> uiRunning { false };

private:
    double stepBeat (long long k) const;
    long long firstStepAtOrAfter (double beat) const;
    void inputEvent (const MidiEvent& e, std::vector<MidiEvent>& out);
    void fireStep (long long k, int sample, double beat, std::vector<MidiEvent>& out);
    void startNote (int pitch, int velocity, int sample, double beat, double lengthBeats, std::vector<MidiEvent>& out);
    void stopNote (int sample, double beat, std::vector<MidiEvent>& out);
    void endTake();
    void updateInputChord();
    bool active() const;

    Settings settings;
    double sampleRate = 48000.0;

    std::array<uint8_t, 128> held {};               // count of held keys per note (all channels)
    int heldTotal = 0;
    Chord inputChord, lastInputChord;
    int lastDemo = 0;

    // clock
    bool running = false, hostMode = false;
    double blockBeat = 0.0, bps = 0.0;              // beat at sample 0 of this block, beats per sample
    double expectedNextBeat = -1.0e9;
    double freeBeat = 0.0;
    long long nextK = 0;
    long long absSample = 0;                        // samples since prepare

    // the sounding bass note
    int soundingPitch = -1;
    long long offAtSample = 0;
    int soundingRoot = -1;                          // root pitch of the chord when the note started
    int prevPitch = -1;
    int outChannel = 0;

    std::vector<RecNote> take, prevTake;
};

} // namespace bld
