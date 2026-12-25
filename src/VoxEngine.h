// Aurora Vox - vocal resynthesis DSP: pitch tracker, note mapper, harmony pitch shifters,
// carrier synth, 16-band channel vocoder, modulators and the effects bus.
// Everything is allocation-free after prepare(). No per-sample transcendental functions
// (the MPC is an ARM device): tan/pow/exp happen per block or per analysis hop.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>
#include "Effects.h"

namespace av
{
using namespace sp::dsp;

constexpr int kBands = 16;
constexpr int kMaxVoices = 8;     // harmony voices per engine
constexpr int kMaxUnison = 3;
constexpr int kSeqSteps = 8;
constexpr int kDials = 6;

inline float midiToHz (float m) { return 440.0f * std::pow (2.0f, (m - 69.0f) / 12.0f); }
inline float hzToMidi (float f) { return 69.0f + 12.0f * std::log2 (std::max (1.0f, f) / 440.0f); }
inline float dbToGain (float db) { return db <= -59.5f ? 0.0f : std::pow (10.0f, db / 20.0f); }
inline float flushDenorm (float x) { return std::fabs (x) < 1e-20f ? 0.0f : x; }

// --------------------------------------------------------------------------------- scales / chords
struct Scale { const char* name; int n; int steps[12]; };
inline const Scale* scales()
{
    static const Scale s[] = {
        { "Chromatic", 12, { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 } },
        { "Major", 7, { 0, 2, 4, 5, 7, 9, 11 } },       { "Minor", 7, { 0, 2, 3, 5, 7, 8, 10 } },
        { "Dorian", 7, { 0, 2, 3, 5, 7, 9, 10 } },      { "Phrygian", 7, { 0, 1, 3, 5, 7, 8, 10 } },
        { "Lydian", 7, { 0, 2, 4, 6, 7, 9, 11 } },      { "Mixolydian", 7, { 0, 2, 4, 5, 7, 9, 10 } },
        { "Harm Minor", 7, { 0, 2, 3, 5, 7, 8, 11 } },  { "Mel Minor", 7, { 0, 2, 3, 5, 7, 9, 11 } },
        { "Maj Pent", 5, { 0, 2, 4, 7, 9 } },           { "Min Pent", 5, { 0, 3, 5, 7, 10 } },
        { "Blues", 6, { 0, 3, 5, 6, 7, 10 } },          { "Hirajoshi", 5, { 0, 2, 3, 7, 8 } },
        { "Whole Tone", 6, { 0, 2, 4, 6, 8, 10 } },
    };
    return s;
}
constexpr int kNumScales = 14;

// Harmony: up to 4 intervals; diatonic ones are scale degrees, the others semitones.
struct Chord { const char* name; bool diatonic; int n; int iv[4]; };
inline const Chord* chords()
{
    static const Chord c[] = {
        { "Unison", false, 4, { 0, 0, 0, 0 } },          // all voices on the note (thick double)
        { "Octaves", false, 4, { 0, 12, -12, 24 } },
        { "Fifths", false, 4, { 0, 7, 12, 19 } },
        { "Power", false, 4, { 0, -12, 7, 12 } },
        { "3rd Up", true, 4, { 0, 2, 7, 9 } },
        { "3rd Down", true, 4, { 0, -2, -7, -9 } },
        { "Triad", true, 4, { 0, 2, 4, 7 } },
        { "Triad Low", true, 4, { 0, -3, -5, -7 } },
        { "7th", true, 4, { 0, 2, 4, 6 } },
        { "Add9", true, 4, { 0, 2, 4, 8 } },
        { "Sus", true, 4, { 0, 3, 4, 7 } },
        { "Open Choir", true, 4, { 0, 4, -7, 9 } },
        { "Major", false, 4, { 0, 4, 7, 12 } },
        { "Minor", false, 4, { 0, 3, 7, 12 } },
        { "Maj7", false, 4, { 0, 4, 7, 11 } },
        { "Min7", false, 4, { 0, 3, 7, 10 } },
        { "Min9", false, 4, { 0, 3, 10, 14 } },
        { "Stack 4ths", false, 4, { 0, 5, 10, 15 } },
    };
    return c;
}
constexpr int kNumChords = 18;
constexpr int kNoteMapChord = kNumChords;     // extra Harmony choice: the preset's note table

// nearest note of key/scale to m (fractional MIDI)
inline int quantize (float m, int key, int scale)
{
    const Scale& s = scales()[std::clamp (scale, 0, kNumScales - 1)];
    int best = (int) std::lround (m);
    float bestD = 1e9f;
    const int base = (int) std::floor (m) - 12;
    for (int c = base; c <= base + 24; ++c)
    {
        const int pc = ((c - key) % 12 + 12) % 12;
        bool in = false;
        for (int i = 0; i < s.n; ++i) in |= s.steps[i] == pc;
        if (! in) continue;
        const float d = std::fabs ((float) c - m);
        if (d < bestD) { bestD = d; best = c; }
    }
    return best;
}

// moves note (already in the scale) by `deg` scale degrees
inline int degreeShift (int note, int deg, int key, int scale)
{
    const Scale& s = scales()[std::clamp (scale, 0, kNumScales - 1)];
    const int rel = note - key;
    const int oct = (int) std::floor (rel / 12.0);
    const int pc = rel - oct * 12;
    int idx = 0;
    for (int i = 0; i < s.n; ++i) if (s.steps[i] <= pc) idx = i;
    const int t = idx + deg;
    const int o2 = (int) std::floor ((double) t / s.n);
    const int i2 = t - o2 * s.n;
    return key + (oct + o2) * 12 + s.steps[i2] + (pc - s.steps[idx]);
}

// --------------------------------------------------------------------------------- pitch tracker
// YIN on a 4x-decimated copy of the voice, one analysis every 128 decimated samples.
struct PitchTracker
{
    int dec = 4, phase = 0, hop = 128, win = 448, minLag = 11, maxLag = 170, hopCount = 0;
    double fsd = 11025;
    float lp1 = 0, lp2 = 0, a = 0.3f;
    std::vector<float> ring, work, diff;
    int w = 0;
    float f0 = 0, conf = 0, rms = 0;
    float hist[3] = { 0, 0, 0 };
    float gate = 0.001f;

    void prepare (double sr)
    {
        dec = std::max (1, (int) std::lround (sr / 11025.0));
        fsd = sr / dec;
        minLag = (int) (fsd / 1100.0);
        maxLag = (int) (fsd / 65.0);
        win = (int) (fsd * 0.030);
        hop = (int) (fsd * 0.0116);
        ring.assign (4096, 0.0f);
        work.assign ((size_t) (win + maxLag + 2), 0.0f);
        diff.assign ((size_t) (maxLag + 2), 0.0f);
        a = (float) (1.0 - std::exp (-2.0 * kPi * 2400.0 / sr));
        w = 0; phase = 0; hopCount = 0; f0 = 0; conf = 0;
    }

    // returns true when a new estimate is ready
    bool push (float x)
    {
        lp1 += a * (x - lp1); lp2 += a * (lp1 - lp2);
        lp1 = flushDenorm (lp1); lp2 = flushDenorm (lp2);
        if (++phase < dec) return false;
        phase = 0;
        ring[(size_t) w] = lp2; w = (w + 1) & 4095;
        if (++hopCount < hop) return false;
        hopCount = 0;
        analyse();
        return true;
    }

    void analyse()
    {
        const int n = win + maxLag;
        double e = 0;
        for (int i = 0; i < n; ++i)
        {
            const float v = ring[(size_t) ((w - n + i) & 4095)];
            work[(size_t) i] = v;
            if (i >= maxLag) e += (double) v * v;
        }
        rms = (float) std::sqrt (e / win);
        if (rms < gate) { conf = 0; f0 = 0; push3 (0); return; }
        // difference function (on the newest `win` samples against the past)
        const float* x = work.data() + maxLag;
        diff[0] = 1.0f;
        double run = 0;
        int best = -1;
        float bestV = 1e9f;
        for (int t = 1; t <= maxLag; ++t)
        {
            double s = 0;
            const float* y = x - t;
            for (int j = 0; j < win; ++j) { const float d = x[j] - y[j]; s += d * d; }
            run += s;
            const float c = run > 0 ? (float) (s * t / run) : 1.0f;   // cumulative mean normalised
            diff[(size_t) t] = c;
        }
        for (int t = minLag; t < maxLag; ++t)
        {
            if (diff[(size_t) t] < 0.18f)
            {
                while (t + 1 < maxLag && diff[(size_t) t + 1] < diff[(size_t) t]) ++t;
                best = t; bestV = diff[(size_t) t];
                break;
            }
            if (diff[(size_t) t] < bestV) { bestV = diff[(size_t) t]; best = t; }
        }
        if (best <= 0 || bestV > 0.35f) { conf = 0; f0 = 0; push3 (0); return; }
        // parabolic refinement
        double tau = best;
        if (best > 1 && best < maxLag)
        {
            const double s0 = diff[(size_t) best - 1], s1 = diff[(size_t) best], s2 = diff[(size_t) best + 1];
            const double den = s0 + s2 - 2 * s1;
            if (std::fabs (den) > 1e-9) tau += 0.5 * (s0 - s2) / den;
        }
        conf = 1.0f - bestV;
        push3 ((float) (fsd / tau));
    }

    void push3 (float v)
    {
        hist[0] = hist[1]; hist[1] = hist[2]; hist[2] = v;
        float a0 = hist[0], b0 = hist[1], c0 = hist[2];
        if (a0 > b0) std::swap (a0, b0);
        if (b0 > c0) std::swap (b0, c0);
        if (a0 > b0) std::swap (a0, b0);
        f0 = (hist[2] == 0) ? 0 : (b0 > 0 ? b0 : hist[2]);   // median of 3, but drop out at once when unvoiced
    }
};

// --------------------------------------------------------------------------------- pitch shifter
// Two crossfaded taps on a delay line moving at (1 - ratio) samples per sample.
// The grain length follows the detected period so the crossfades stay in phase with the voice.
struct Shifter
{
    std::vector<float> buf;
    int w = 0;
    float d = 0, grain = 1200, nextGrain = 1200, ratio = 1;
    void prepare (double sr) { buf.assign (8192, 0.0f); w = 0; d = 0; grain = nextGrain = (float) (sr * 0.03); }
    void clear() { std::fill (buf.begin(), buf.end(), 0.0f); d = 0; }
    void setPeriod (float periodSamples, double sr)
    {
        const float g = periodSamples > 0 ? periodSamples * 2.0f : (float) (sr * 0.03);
        nextGrain = std::clamp (g, (float) (sr * 0.012), (float) (sr * 0.06));
    }
    float read (float delay) const
    {
        const float rp = (float) w - delay;
        const int i = (int) std::floor (rp);
        const float f = rp - (float) i;
        const float a = buf[(size_t) (i & 8191)], b = buf[(size_t) ((i + 1) & 8191)];
        return a + (b - a) * f;
    }
    void push (float x) { buf[(size_t) w] = x; w = (w + 1) & 8191; }
    float process (float x)
    {
        buf[(size_t) w] = x;
        float out;
        if (std::fabs (ratio - 1.0f) < 1e-4f && d < 1.0f)
            out = x;
        else
        {
            d += 1.0f - ratio;
            if (d < 0) { grain = nextGrain; d += grain; }
            if (d >= grain) { grain = nextGrain; d -= grain; if (d >= grain) d = 0; }
            float d2 = d + grain * 0.5f;
            if (d2 >= grain) d2 -= grain;
            const float g1 = 1.0f - std::fabs (2.0f * d / grain - 1.0f);
            const float g2 = 1.0f - g1;
            out = read (d + 2.0f) * g1 + read (d2 + 2.0f) * g2;
        }
        w = (w + 1) & 8191;
        return out;
    }
};

// --------------------------------------------------------------------------------- oscillators
struct Osc
{
    double ph = 0;
    static float blep (double t, double dt)
    {
        if (t < dt) { const double x = t / dt; return (float) (x + x - x * x - 1.0); }
        if (t > 1.0 - dt) { const double x = (t - 1.0) / dt; return (float) (x * x + x + x + 1.0); }
        return 0.0f;
    }
    static float saw (double p, double dt) { return (float) (2.0 * p - 1.0) - blep (p, dt); }
    // shape 0 = saw, 0.5 = square, 1 = narrow pulse
    float tick (double dt, float shape)
    {
        ph += dt;
        if (ph >= 1.0) ph -= 1.0;
        const float s = saw (ph, dt);
        if (shape <= 0.001f) return s;
        const double pw = shape <= 0.5f ? 0.5 : 0.5 - (shape - 0.5) * 0.85;
        double p2 = ph + pw;
        if (p2 >= 1.0) p2 -= 1.0;
        const float pulse = (s - saw (p2, dt)) * (shape <= 0.5f ? 1.0f : 1.0f / (1.0f + (float) (0.5 - pw) * 2.0f));
        const float mixA = shape <= 0.5f ? shape * 2.0f : 1.0f;
        return s + (pulse - s) * mixA;
    }
};

// --------------------------------------------------------------------------------- vocoder
struct Bp   // TPT state-variable band-pass, unity gain at the centre
{
    float g = 0.1f, k = 0.3f, a1 = 0, a2 = 0, ic1 = 0, ic2 = 0;
    void set (float hz, float q, double sr)
    {
        g = (float) std::tan (kPi * std::min ((double) hz, sr * 0.45) / sr);
        k = 1.0f / std::max (0.3f, q);
        a1 = 1.0f / (1.0f + g * (g + k)); a2 = g * a1;
    }
    float run (float x)
    {
        const float v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + g * v1;
        ic1 = flushDenorm (2.0f * v1 - ic1); ic2 = flushDenorm (2.0f * v2 - ic2);
        return v1 * k;
    }
    void reset() { ic1 = ic2 = 0; }
};

inline float bandHz (int i) { return 110.0f * std::pow (72.0f, i / (float) (kBands - 1)); }   // 110 Hz .. 7.9 kHz

struct Analysis   // shared voice analysis
{
    Bp bp[kBands];
    float env[kBands] = {};
    float att = 0.3f, rel = 0.01f, q = 3.4f;
    void prepare (double sr)
    {
        att = (float) (1.0 - std::exp (-1.0 / (0.0015 * sr)));
        rel = (float) (1.0 - std::exp (-1.0 / (0.006 * sr)));
        setQ (3.4f, sr);
    }
    void setQ (float nq, double sr) { q = nq; for (int i = 0; i < kBands; ++i) bp[i].set (bandHz (i), q, sr); }
    void run (float x)
    {
        for (int i = 0; i < kBands; ++i)
        {
            const float v = std::fabs (bp[i].run (x));
            env[i] += (v > env[i] ? att : rel) * (v - env[i]);
            env[i] = flushDenorm (env[i]);
        }
    }
};

// --------------------------------------------------------------------------------- engine
struct EngineParams
{
    bool on = true;
    int carrier = 0;           // 0 Synth, 1 Voice, 2 Noise, 3 Hybrid
    int chord = 0, voices = 1;
    float spread = 0.5f, tune = 0, fine = 0, formant = 0, shape = 0, detune = 0.1f;
    int unison = 1;
    float noise = 0.05f, vocode = 1.0f, focus = 0.5f, speedMs = 30, glideMs = 40, pan = 0, gain = 1.0f;
};

struct Engine
{
    double sr = 44100;
    EngineParams p;
    Shifter sh[kMaxVoices];
    Osc osc[kMaxVoices][kMaxUnison];
    float freq[kMaxVoices][kMaxUnison] = {};      // smoothed Hz
    float target[kMaxVoices] = {};               // MIDI notes
    float ratio[kMaxVoices] = { 1, 1, 1, 1, 1, 1, 1, 1 };    // voice-carrier shift ratios
    bool silent = false;                         // note map has nothing for this note
    Bp synL[kBands], synR[kBands];
    float env[kBands] = {};
    float comp[kBands] = {};
    float envCoef = 0.01f, glideCoef = 0.01f;
    float lastFormant = 1e9f, lastFocus = -1;
    uint32_t rng = 0x12345u;
    float panL[kMaxVoices][kMaxUnison], panR[kMaxVoices][kMaxUnison];
    float outMeter = 0;

    void prepare (double s)
    {
        sr = s;
        for (auto& x : sh) x.prepare (s);
        for (int i = 0; i < kBands; ++i) comp[i] = std::sqrt (bandHz (i) / 700.0f);
        lastFormant = 1e9f;
        for (int v = 0; v < kMaxVoices; ++v) for (int u = 0; u < kMaxUnison; ++u) { freq[v][u] = 220; osc[v][u].ph = (v * 3 + u) * 0.137; }
    }
    void reset()
    {
        for (auto& x : sh) x.clear();
        for (int i = 0; i < kBands; ++i) { synL[i].reset(); synR[i].reset(); env[i] = 0; }
    }

    float noiseSample()
    {
        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
        return (float) (rng & 0xffffff) / 8388608.0f - 1.0f;
    }

    // per block: carrier notes, ratios, filter tunings, pans
    void update (const int* notes, int baseNote, float inMidi, bool voiced, float periodSamples, float formantOffset, float qBase, int n)
    {
        (void) inMidi;
        const float fr = std::pow (2.0f, std::clamp (p.formant + formantOffset, -24.0f, 24.0f) / 12.0f);
        const float q = qBase * (0.5f + 2.5f * p.focus * p.focus + 0.25f);
        if (std::fabs (fr - lastFormant) > 1e-4f || q != lastFocus)
        {
            for (int i = 0; i < kBands; ++i) { synL[i].set (bandHz (i) * fr, q, sr); synR[i].set (bandHz (i) * fr, q, sr); }
            lastFormant = fr; lastFocus = q;
        }
        envCoef = (float) (1.0 - std::exp (-1.0 / (std::max (1.0f, p.speedMs) * 0.001 * sr)));
        glideCoef = (float) (1.0 - std::exp (-(double) n / (std::max (1.0f, p.glideMs) * 0.001 * sr)));
        const int nv = std::clamp (p.voices, 1, kMaxVoices);
        const int nu = std::clamp (p.unison, 1, kMaxUnison);
        for (int v = 0; v < nv; ++v)
        {
            target[v] = (float) notes[v] + p.tune + p.fine * 0.01f;
            // voices on the same note (doubles) spread by the detune amount
            int dup = 0;
            for (int u2 = 0; u2 < v; ++u2) dup += notes[u2] == notes[v];
            const float dupDet = dup == 0 ? 0.0f : ((dup & 1) ? -1.0f : 1.0f) * (float) ((dup + 1) / 2) * p.detune * 0.6f;
            for (int u = 0; u < nu; ++u)
            {
                const float det = nu == 1 ? 0.0f : (u - (nu - 1) * 0.5f) / ((nu - 1) * 0.5f) * p.detune;   // +- detune (semitones)
                const float hz = midiToHz (target[v] + det + dupDet);
                freq[v][u] += (hz - freq[v][u]) * glideCoef;
                // pan: voices spread across the field, unison inside each voice
                float pos = nv > 1 ? ((float) v / (nv - 1) * 2.0f - 1.0f) * p.spread : 0.0f;
                if (nu > 1) pos += ((float) u / (nu - 1) * 2.0f - 1.0f) * p.spread * 0.5f;
                pos = std::clamp (pos + p.pan, -1.0f, 1.0f);
                const float a = (pos + 1.0f) * 0.125f;         // equal power: 0..1/4 turn
                panL[v][u] = fastSin01 (a + 0.25);
                panR[v][u] = fastSin01 (a);
            }
            // voice carrier: shift the real voice by the harmony interval (from the mapped note), so
            // the singer's own intonation and vibrato stay in every harmony voice
            {
                const float semis = (float) (notes[v] - baseNote) + p.tune + p.fine * 0.01f + dupDet;
                const float r = std::pow (2.0f, std::clamp (semis, -36.0f, 36.0f) / 12.0f);
                ratio[v] += (r - ratio[v]) * std::min (1.0f, glideCoef * 2.0f);
                (void) voiced;
            }
            sh[v].ratio = ratio[v];
            sh[v].setPeriod (periodSamples, sr);
        }
    }

    // one sample. voice = dry voice, a = shared analysis, amp = overall voice level, unvoicedAmt = consonant amount
    void process (float voice, const Analysis& a, float amp, float unvoicedAmt, float& outL, float& outR)
    {
        outL = outR = 0;
        if (! p.on || p.gain < 1e-5f || silent)
        {
            for (int v = 0; v < kMaxVoices; ++v) sh[v].push (voice);    // keep the shifter buffers current
            outMeter *= 0.9995f;
            return;
        }
        const int nv = std::clamp (p.voices, 1, kMaxVoices);
        const int nu = std::clamp (p.unison, 1, kMaxUnison);
        float cl = 0, cr = 0;
        // synth carrier
        if (p.carrier == 0 || p.carrier == 3)
        {
            const float norm = 0.55f / std::sqrt ((float) (nv * nu));
            for (int v = 0; v < nv; ++v)
                for (int u = 0; u < nu; ++u)
                {
                    const float s = osc[v][u].tick (freq[v][u] / sr, p.shape) * norm;
                    cl += s * panL[v][u]; cr += s * panR[v][u];
                }
            const float nz = noiseSample() * (p.noise + unvoicedAmt * 0.7f) * 0.6f;
            cl += nz; cr += nz;
        }
        // voice carrier: pitch-shifted copies of the voice
        if (p.carrier == 1 || p.carrier == 3)
        {
            const float norm = 1.0f / std::sqrt ((float) nv);
            for (int v = 0; v < nv; ++v)
            {
                const float s = sh[v].process (voice) * norm;
                cl += s * panL[v][0]; cr += s * panR[v][0];
            }
        }
        else
            for (int v = 0; v < nv; ++v) sh[v].process (voice);   // keep the shifter buffers warm
        if (p.carrier == 2)
        {
            cl = noiseSample() * 0.8f; cr = noiseSample() * 0.8f;
        }

        float vl = 0, vr = 0;
        if (p.vocode > 0.001f)
        {
            const bool mono = std::fabs (cl - cr) < 1e-7f;
            for (int i = 0; i < kBands; ++i)
            {
                env[i] += envCoef * (a.env[i] - env[i]);
                env[i] = flushDenorm (env[i]);
                const float e = env[i] * comp[i] * 9.0f;
                vl += synL[i].run (cl) * e;
                if (! mono) vr += synR[i].run (cr) * e;
            }
            if (mono) vr = vl;
        }
        const float dryCar = p.carrier == 1 ? 1.0f : amp * 3.0f;      // unvocoded: synth follows the voice level
        outL = (cl * dryCar + (vl - cl * dryCar) * p.vocode) * p.gain;
        outR = (cr * dryCar + (vr - cr * dryCar) * p.vocode) * p.gain;
        const float m = std::max (std::fabs (outL), std::fabs (outR));
        outMeter = m > outMeter ? m : outMeter * 0.9995f;
    }
};

// --------------------------------------------------------------------------------- modulators
inline float lfoShape (double ph, int shape, int64_t cycle)
{
    auto h = [] (int64_t i) { uint32_t x = (uint32_t) (i * 2654435761u) ^ 0x9E3779B9u; x ^= x >> 15; x *= 0x2C1B3C6Du; x ^= x >> 12; return (float) (x & 0xFFFFFF) / 16777215.0f * 2.0f - 1.0f; };
    const float f = (float) ph;
    switch (shape)
    {
        case 1: return f < 0.5f ? f * 4.0f - 1.0f : 3.0f - f * 4.0f;   // triangle
        case 2: return f * 2.0f - 1.0f;                                 // saw up
        case 3: return 1.0f - f * 2.0f;                                 // saw down
        case 4: return f < 0.5f ? 1.0f : -1.0f;                         // square
        case 5: return h (cycle);                                       // sample & hold
        case 6: { const float s = f * f * (3.0f - 2.0f * f); return h (cycle) + (h (cycle + 1) - h (cycle)) * s; }  // smooth random
        default: return fastSin01 (ph);
    }
}

inline double rateBeats (int idx)
{
    static const double b[] = { 16, 8, 4, 2, 1, 0.5, 0.25, 0.125, 4.0 / 3, 2.0 / 3, 1.0 / 3, 1.0 / 6, 3, 1.5, 0.75, 0.375 };
    return b[std::clamp (idx, 0, 15)];
}
constexpr int kNumRates = 16;
inline const char* rateName (int idx)
{
    static const char* n[] = { "4 Bars", "2 Bars", "1 Bar", "1/2", "1/4", "1/8", "1/16", "1/32", "1/2T", "1/4T", "1/8T", "1/16T", "1/2D", "1/4D", "1/8D", "1/16D" };
    return n[std::clamp (idx, 0, 15)];
}
} // namespace av
