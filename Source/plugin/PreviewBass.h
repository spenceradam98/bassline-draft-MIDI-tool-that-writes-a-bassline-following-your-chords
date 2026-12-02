// A small mono bass synth so the line can be heard without routing it to an instrument
// (on by default in the standalone app). Saw + sub sine through a resonant low-pass with a
// short filter envelope, and a glide when notes overlap.
#pragma once

#include <algorithm>
#include <cmath>

namespace bld
{

class PreviewBass
{
public:
    void prepare (double sr) { *this = PreviewBass(); sampleRate = sr; }

    void noteOn (int pitch, int vel, bool legato)
    {
        target = 440.0 * std::pow (2.0, (pitch - 69) / 12.0);
        if (! legato || ! gateOn || freq <= 0.0) freq = target;
        current = pitch;
        gain = 0.25f * (float) vel / 127.0f;
        gateOn = true;
        if (! legato) fenv = 1.0f;
    }

    void noteOff (int pitch) { if (pitch == current) gateOn = false; }
    void allOff() { gateOn = false; }

    void render (float* left, float* right, int start, int num, float level)
    {
        const float att = (float) (1.0 / (0.003 * sampleRate));
        const float rel = (float) std::exp (-1.0 / (0.05 * sampleRate));
        const float fdec = (float) std::exp (-1.0 / (0.12 * sampleRate));
        const double glide = 1.0 - std::exp (-1.0 / (0.04 * sampleRate));
        for (int i = start; i < start + num; ++i)
        {
            if (gateOn) env = std::min (1.0f, env + att);
            else env *= rel;
            if (env < 1.0e-5f && ! gateOn) { env = 0.0f; continue; }
            freq += (target - freq) * glide;
            phase += freq / sampleRate;
            if (phase >= 1.0) phase -= 1.0;
            const float saw = (float) (phase * 2.0 - 1.0);
            const float sub = (float) std::sin (phase * 6.283185307179586);
            fenv *= fdec;
            const double cutoff = std::min (0.45 * sampleRate, 180.0 + 2200.0 * fenv + freq * 2.0);
            const float g = (float) std::tan (3.141592653589793 * cutoff / sampleRate);
            const float k = 0.6f;
            // two one-pole stages with a little feedback: simple and stable
            const float x = saw * 0.6f - k * s2;
            s1 += g * (x - s1) / (1.0f + g);
            s2 += g * (s1 - s2) / (1.0f + g);
            const float out = (s2 + sub * 0.8f) * env * gain * level;
            left[i] += out;
            right[i] += out;
        }
    }

private:
    double sampleRate = 48000.0;
    double phase = 0.0, freq = 0.0, target = 0.0;
    float env = 0.0f, fenv = 0.0f, gain = 0.0f, s1 = 0.0f, s2 = 0.0f;
    bool gateOn = false;
    int current = -1;
};

} // namespace bld
