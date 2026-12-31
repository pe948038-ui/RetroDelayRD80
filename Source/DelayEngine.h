#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <vector>

namespace rd80
{
struct Settings
{
    float inputDb = 0, delayMs = 120, rateHz = 0.8f, depth = 0, feedback = 0.3f;
    float lowCutHz = 80, highCutHz = 6000, mix = 0.35f, outputDb = 0, color = 0.3f;
    bool mono = false, pingPong = false, triangle = false, modOn = false;
    bool invert = false, hold = false, bypass = false, power = true;
};

// Topology-preserving state variable filter (Butterworth Q), one integrator pair per channel.
struct Svf
{
    float g = 0, a1 = 0, a2 = 0, a3 = 0, s1[2] {}, s2[2] {};
    static constexpr float k = 1.41421356f;

    void setCutoff (float hz, double sr)
    {
        g  = std::tan (3.14159265f * std::min (hz, (float) sr * 0.45f) / (float) sr);
        a1 = 1.0f / (1.0f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }
    void reset() { s1[0] = s1[1] = s2[0] = s2[1] = 0; }
    float process (int ch, float x, bool highPass)
    {
        const float v3 = x - s2[ch];
        const float v1 = a1 * s1[ch] + a2 * v3;
        const float v2 = s2[ch] + a2 * s1[ch] + a3 * v3;
        s1[ch] = 2.0f * v1 - s1[ch];
        s2[ch] = 2.0f * v2 - s2[ch];
        return highPass ? x - k * v1 - v2 : v2;
    }
};

class DelayEngine
{
public:
    // Peaks since the UI last read them (post input gain).
    std::array<std::atomic<float>, 2> peaks { };

    template <typename Spec>
    void prepare (const Spec& spec)
    {
        sr = spec.sampleRate;
        const auto size = (size_t) (sr * 2.1) + 8;   // 2000 ms + modulation + interpolation
        for (auto& b : buffer) b.assign (size, 0.0f);

        for (auto* s : { &inGain, &outGain, &mix, &feedback, &color, &depth, &sign,
                         &mono, &ping, &tri, &hold })
            s->reset (sr, 0.02);
        lowCut.reset (sr, 0.05);
        highCut.reset (sr, 0.05);
        delay.reset (sr, 0.25);      // slow glide gives the tape-style pitch bend
        bypass.reset (sr, 0.015);
        power.reset (sr, 0.02);
        first = true;
        reset();
    }

    void reset()
    {
        for (auto& b : buffer) std::fill (b.begin(), b.end(), 0.0f);
        hp.reset();
        lp.reset();
        writePos = 0;
        phase = 0;
        wasHeld = false;
    }

    // in1 may equal in0 (mono in); out1 may be nullptr (mono out). In-place safe.
    void process (const float* in0, const float* in1, float* out0, float* out1,
                  int numSamples, const Settings& p)
    {
        if (buffer[0].empty()) return;
        setTargets (p);

        const int size = (int) buffer[0].size();
        float peakL = 0, peakR = 0;

        if (p.hold && ! wasHeld)
            holdLength = std::clamp ((int) std::lround (delay.getCurrentValue() * 0.001 * sr), 2, size - 4);
        wasHeld = p.hold;

        for (int n = 0; n < numSamples; ++n)
        {
            const float rawL = clean (in0[n]), rawR = clean (in1[n]);
            const float gain = inGain.getNextValue();
            float l = rawL * gain, r = rawR * gain;
            peakL = std::max (peakL, std::abs (l));
            peakR = std::max (peakR, std::abs (r));

            const float m = mono.getNextValue();
            const float sum = 0.5f * (l + r);
            l += m * (sum - l);
            r += m * (sum - r);

            const float lowHz = lowCut.getNextValue(), highHz = highCut.getNextValue();
            if ((n & 15) == 0)
            {
                hp.setCutoff (lowHz, sr);
                lp.setCutoff (highHz, sr);
            }

            const float time = (float) (delay.getNextValue() * 0.001 * sr);
            const float dep = depth.getNextValue();
            const float shape = tri.getNextValue();
            const float swing = dep * std::min ((float) (0.005 * sr), time * 0.5f);
            const float h = hold.getNextValue();

            float wet[2], held[2] {};
            for (int ch = 0; ch < 2; ++ch)
            {
                const float ph = std::fmod (phase + 0.25f * (float) ch, 1.0f);
                const float sine = std::sin (6.2831853f * ph);
                const float triangle = 1.0f - 4.0f * std::abs (std::fmod (ph + 0.25f, 1.0f) - 0.5f);
                const float lfo = sine + shape * (triangle - sine);
                wet[ch] = read (ch, std::clamp (time + swing * lfo, 2.0f, (float) size - 4.0f));
                if (h > 0.0f)
                    held[ch] = buffer[ch][(size_t) ((writePos - holdLength + size) % size)];
            }

            const float fb = feedback.getNextValue(), s = sign.getNextValue();
            const float c = color.getNextValue(), pp = ping.getNextValue();
            float loop[2];
            for (int ch = 0; ch < 2; ++ch)
                loop[ch] = lp.process (ch, hp.process (ch, wet[ch], true), false) * fb * s;

            float w0 = l + loop[0];
            float w1 = r + loop[1];
            w0 += pp * (0.5f * (l + r) + loop[1] - w0);
            w1 += pp * (loop[0] - w1);

            float write[2] { limit (saturate (w0, c)), limit (saturate (w1, c)) };
            const float pw = power.getNextValue();
            for (int ch = 0; ch < 2; ++ch)
            {
                if (h > 0.0f)   // frozen loop: recirculate bit-exactly, ignore the input
                {
                    write[ch] += h * (held[ch] - write[ch]);
                    wet[ch]   += h * (held[ch] - wet[ch]);
                }
                if (! std::isfinite (write[ch])) { write[ch] = 0; hp.reset(); lp.reset(); }
                buffer[ch][(size_t) writePos] = write[ch] * pw;
            }

            if (++writePos >= size) writePos = 0;
            phase += rate / (float) sr;
            phase -= std::floor (phase);

            const float mx = mix.getNextValue();
            const float dryG = std::cos (mx * 1.5707963f), wetG = std::sin (mx * 1.5707963f);
            const float og = outGain.getNextValue(), by = bypass.getNextValue();
            float yl = (l * dryG + wet[0] * s * wetG) * og * pw;
            float yr = (r * dryG + wet[1] * s * wetG) * og * pw;
            yl += by * (rawL - yl);          // soft bypass: crossfade to the untouched input
            yr += by * (rawR - yr);

            if (out1 != nullptr) { out0[n] = yl; out1[n] = yr; }
            else                   out0[n] = 0.5f * (yl + yr);
        }

        publish (peaks[0], peakL);
        publish (peaks[1], peakR);
    }

private:
    using Linear = juce::SmoothedValue<float>;
    Linear inGain, outGain, mix, feedback, color, depth, sign, mono, ping, tri, hold,
           lowCut, highCut, delay, bypass, power;
    std::array<std::vector<float>, 2> buffer;
    Svf hp, lp;
    double sr = 44100.0;
    float phase = 0, rate = 1;
    int writePos = 0, holdLength = 2;
    bool wasHeld = false, first = true;

    void setTargets (const Settings& p)
    {
        auto set = [this] (Linear& s, float v)
        {
            if (first) s.setCurrentAndTargetValue (v); else s.setTargetValue (v);
        };
        set (inGain,  p.inputDb <= -59.9f ? 0.0f : std::pow (10.0f, p.inputDb / 20.0f));
        set (outGain, std::pow (10.0f, p.outputDb / 20.0f));
        set (mix, p.mix);
        set (feedback, p.feedback);
        set (color, p.color);
        set (depth, p.modOn ? p.depth : 0.0f);
        set (sign, p.invert ? -1.0f : 1.0f);
        set (mono, p.mono ? 1.0f : 0.0f);
        set (ping, p.pingPong ? 1.0f : 0.0f);
        set (tri, p.triangle ? 1.0f : 0.0f);
        set (hold, p.hold ? 1.0f : 0.0f);
        set (lowCut, p.lowCutHz);
        set (highCut, p.highCutHz);
        set (delay, p.delayMs);
        set (bypass, p.bypass ? 1.0f : 0.0f);
        set (power, p.power ? 1.0f : 0.0f);
        rate = p.rateHz;
        first = false;
    }

    float read (int ch, float d) const   // 4-point Hermite interpolation
    {
        const int size = (int) buffer[(size_t) ch].size();
        float pos = (float) writePos - d;
        if (pos < 0) pos += (float) size;
        const int i = (int) pos;
        const float f = pos - (float) i;
        auto at = [&] (int k) { return buffer[(size_t) ch][(size_t) ((k + size) % size)]; };
        const float a = at (i - 1), b = at (i), c = at (i + 1), e = at (i + 2);
        const float c1 = 0.5f * (c - a);
        const float c2 = a - 2.5f * b + 2.0f * c - 0.5f * e;
        const float c3 = 0.5f * (e - a) + 1.5f * (b - c);
        return ((c3 * f + c2) * f + c1) * f + b;
    }

    static float saturate (float x, float amount)   // asymmetric tape-like curve, unity small-signal gain
    {
        const float drive = 1.0f + 3.0f * amount, bias = 0.25f * amount;
        const float t = std::tanh (bias);
        const float shaped = (std::tanh (drive * x + bias) - t) / (drive * (1.0f - t * t));
        return x + amount * (shaped - x);
    }

    static float limit (float x)   // transparent below 0.8, never exceeds 1.0
    {
        const float a = std::abs (x);
        return a <= 0.8f ? x : std::copysign (0.8f + 0.2f * std::tanh ((a - 0.8f) * 5.0f), x);
    }

    static float clean (float x) { return std::isfinite (x) ? std::clamp (x, -16.0f, 16.0f) : 0.0f; }

    static void publish (std::atomic<float>& target, float value)
    {
        float old = target.load();
        while (value > old && ! target.compare_exchange_weak (old, value)) {}
    }
};
} // namespace rd80
