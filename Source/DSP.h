#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace kdsp
{
constexpr float pi = 3.14159265358979f;

// Schnelle tanh-Näherung (Padé), bei ±3 stetig auf ±1 begrenzt
constexpr float fastTanh (float x) noexcept
{
    x = std::clamp (x, -3.0f, 3.0f);
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

inline constexpr float crunchOffset = fastTanh (0.3f);

// Unter 0.9 linear, darüber weich auf max. 1.0 begrenzt
inline float softLimit (float x) noexcept
{
    const float a = std::abs (x);
    if (a <= 0.9f) return x;
    const float y = 0.9f + 0.1f * fastTanh ((a - 0.9f) * 10.0f);
    return x > 0.0f ? y : -y;
}

// Waveshaper: 0 = Warm, 1 = Crunch (asymmetrisch), 2 = Fuzz (hart)
inline float shape (float x, int mode) noexcept
{
    switch (mode)
    {
        case 0:  return fastTanh (x);
        case 1:  return fastTanh (1.5f * x + 0.3f) - crunchOffset;
        default: return std::clamp (2.5f * x, -1.0f, 1.0f) * 0.9f;
    }
}

struct OnePole
{
    float a = 1.0f, z = 0.0f;
    void setCutoff (float hz, float fs) noexcept { a = 1.0f - std::exp (-2.0f * pi * hz / fs); }
    float process (float x) noexcept { z += a * (x - z); return z; }
    void reset() noexcept { z = 0.0f; }
};

struct DCBlocker
{
    float x1 = 0.0f, y1 = 0.0f;
    float process (float x) noexcept { const float y = x - x1 + 0.995f * y1; x1 = x; y1 = y; return y; }
    void reset() noexcept { x1 = y1 = 0.0f; }
};

// Kleine Ganzzahl-Verzögerung (für Latenzausgleich des Dry-Signals)
struct IntDelay
{
    std::array<float, 64> buf {};
    int w = 0, d = 0;
    void setDelay (int samples) noexcept { d = std::clamp (samples, 0, 63); buf.fill (0.0f); w = 0; }
    float process (float x) noexcept
    {
        buf[(size_t) w] = x;
        const float y = buf[(size_t) ((w - d) & 63)];
        w = (w + 1) & 63;
        return y;
    }
};

// TPT State-Variable-Filter (Zavalishin/Simper), modulierbar pro Sample
struct SVFCoeffs
{
    float k = 1.0f, a1 = 0.0f, a2 = 0.0f, a3 = 0.0f;
    void set (float cutoff, float fs, float q) noexcept
    {
        const float g = std::tan (pi * cutoff / fs);
        k  = 1.0f / q;
        a1 = 1.0f / (1.0f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }
};

struct SVF
{
    float ic1 = 0.0f, ic2 = 0.0f;
    void reset() noexcept { ic1 = ic2 = 0.0f; }
    float process (float x, const SVFCoeffs& c, int type) noexcept
    {
        const float v3 = x - ic2;
        const float v1 = c.a1 * ic1 + c.a2 * v3;
        const float v2 = ic2 + c.a2 * ic1 + c.a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        switch (type)
        {
            case 0:  return v2;                    // Lowpass
            case 1:  return c.k * v1;              // Bandpass (Peak = 0 dB)
            default: return x - c.k * v1 - v2;     // Highpass
        }
    }
};

// Ringpuffer-Delay mit kubischer Hermite-Interpolation
class DelayLine
{
public:
    void prepare (int maxDelaySamples)
    {
        int size = 1;
        while (size < maxDelaySamples + 8) size <<= 1;
        buffer.assign ((size_t) size, 0.0f);
        mask = size - 1;
        writePos = 0;
    }

    float read (double delaySamples) const noexcept
    {
        double pos = (double) writePos - delaySamples;
        if (pos < 0.0) pos += (double) (mask + 1);
        const int i = (int) pos;
        const float f = (float) (pos - (double) i);
        const float xm1 = buffer[(size_t) ((i - 1) & mask)];
        const float x0  = buffer[(size_t) (i & mask)];
        const float x1  = buffer[(size_t) ((i + 1) & mask)];
        const float x2  = buffer[(size_t) ((i + 2) & mask)];
        const float c1 = 0.5f * (x1 - xm1);
        const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
        const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * f + c2) * f + c1) * f + x0;
    }

    void write (float x) noexcept
    {
        buffer[(size_t) writePos] = x;
        writePos = (writePos + 1) & mask;
    }

private:
    std::vector<float> buffer;
    int mask = 0, writePos = 0;
};
} // namespace kdsp
