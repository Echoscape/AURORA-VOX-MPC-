// Synthetic singing voice for the tests (glottal pulses through vowel formants, vibrato, "s" sounds).
#pragma once
#include <cmath>
#include <cstdint>
#include <vector>
#include <algorithm>

static std::vector<float> makeVoice (double sr, double secs, std::vector<float>* f0Out)
{
    const int n = (int) (sr * secs);
    std::vector<float> v (n);
    const float notes[] = { 57, 60, 64, 62, 59, 57, 55, 57 };   // A3 C4 E4 D4 B3 A3 G3 A3
    double ph = 0; uint32_t rng = 1;
    // two vowel formant sets, alternating per note
    const float F[2][3] = { { 700, 1220, 2600 }, { 320, 2200, 3000 } };
    float s1[3][2] = {}, z = 0;
    for (int i = 0; i < n; ++i)
    {
        const double t = i / sr;
        const int k = (int) (t / 0.5) % 8;
        const double inNote = std::fmod (t, 0.5);
        const float m = notes[k] + 0.25f * std::sin (2 * M_PI * 5.5 * t) * (inNote > 0.2 ? 1.0f : 0.0f) + 0.1f;   // vibrato, slightly sharp
        const double f0 = 440.0 * std::pow (2.0, (m - 69) / 12.0);
        if (f0Out) (*f0Out).push_back (inNote > 0.06 && inNote < 0.44 ? m : 0);
        ph += f0 / sr; if (ph >= 1) ph -= 1;
        float g = (float) (ph < 0.6 ? std::sin (M_PI * ph / 0.6) : 0.0);      // glottal pulse
        g = g * g - 0.25f;
        float env = inNote < 0.04 ? (float) (inNote / 0.04) : inNote > 0.42 ? (float) std::max (0.0, (0.5 - inNote) / 0.08) : 1.0f;
        float x = 0;
        for (int f = 0; f < 3; ++f)
        {
            const float fc = F[k & 1][f], bw = 80 + fc * 0.05f;
            const float r = (float) std::exp (-M_PI * bw / sr), c = (float) (2 * r * std::cos (2 * M_PI * fc / sr));
            const float y = g * (1 - r) * (f == 0 ? 1.0f : 0.6f / f) + c * s1[f][0] - r * r * s1[f][1];
            s1[f][1] = s1[f][0]; s1[f][0] = y; x += y;
        }
        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
        const float noise = ((rng & 0xffff) / 32768.0f - 1.0f);
        z += 0.6f * (noise - z);
        const float sss = (inNote > 0.44 ? (noise - z) * 0.08f : 0.0f);     // "s" between notes
        v[i] = x * env + sss;
    }
    float pk = 0; for (float x : v) pk = std::max (pk, std::fabs (x));
    for (float& x : v) x *= 0.5f / pk;          // peak -6 dBFS
    return v;
}

