// Renders a synthetic singing voice through every factory preset: checks NaN/Inf, level,
// pitch tracking accuracy and CPU time. Optionally writes WAV files.
// g++ -std=c++17 -O2 -I<sdk>/framework -Isrc tests/render_test.cpp -o render_test -lpthread
#include <atomic>
#include <map>
#include <memory>
#include <string>
#include <vector>
#include <cmath>
#include <cstring>
#include <chrono>
#include <cstdio>
#define private public
#define protected public
#include "mpc_plugin.h"
#undef MPC_PLUGIN_ENTRY
#define MPC_PLUGIN_ENTRY(x)
#include "AuroraVox.cpp"

#include "voice_gen.h"

static void writeWav (const char* path, const std::vector<float>& l, const std::vector<float>& r, int sr)
{
    FILE* f = fopen (path, "wb"); if (! f) return;
    const int n = (int) l.size(); const int bytes = n * 4;
    auto w32 = [&] (uint32_t v) { fwrite (&v, 4, 1, f); }; auto w16 = [&] (uint16_t v) { fwrite (&v, 2, 1, f); };
    fwrite ("RIFF", 1, 4, f); w32 (36 + bytes); fwrite ("WAVEfmt ", 1, 8, f); w32 (16); w16 (1); w16 (2); w32 (sr); w32 (sr * 4); w16 (4); w16 (16);
    fwrite ("data", 1, 4, f); w32 (bytes);
    for (int i = 0; i < n; ++i) { int16_t a = (int16_t) std::clamp (l[i] * 32767.0f, -32767.0f, 32767.0f), b = (int16_t) std::clamp (r[i] * 32767.0f, -32767.0f, 32767.0f); fwrite (&a, 2, 1, f); fwrite (&b, 2, 1, f); }
    fclose (f);
}

int main (int argc, char** argv)
{
    const double sr = 44100; const int block = 256;
    const char* wavDir = argc > 1 ? argv[1] : nullptr;
    std::vector<float> truth;
    const auto voice = makeVoice (sr, 4.0, &truth);
    double inRms = 0; for (float x : voice) inRms += x * x; inRms = std::sqrt (inRms / voice.size());
    AuroraVox g;
    printf ("params %d, programs %d, banks %zu\n", g.numParams(), (int) g.banks.front().presets.size(), g.banks.size());
    int bad = 0;
    for (size_t p = 0; p < g.banks.front().presets.size(); ++p)
    {
        g.prepare (sr, block);
        g.set (kBank, 1); g.set (kPreset, (float) (p + 1)); g.applyPreset (1, (int) p + 1);
        g.reset();
        std::vector<float> L (voice.size()), R (voice.size());
        int pitchOk = 0, pitchN = 0;
        auto t0 = std::chrono::high_resolution_clock::now();
        for (size_t i = 0; i < voice.size(); i += block)
        {
            const int n = (int) std::min ((size_t) block, voice.size() - i);
            const float* ins[2] = { voice.data() + i, voice.data() + i };
            float* outs[2] = { L.data() + i, R.data() + i };
            mpc::ProcessContext ctx {}; ctx.inputs = ins; ctx.outputs = outs; ctx.numInputs = 2; ctx.numOutputs = 2; ctx.numFrames = n; ctx.sampleRate = sr;
            ctx.transport.valid = true; ctx.transport.playing = true; ctx.transport.ppqValid = true; ctx.transport.tempoValid = true; ctx.transport.bpm = 120;
            ctx.transport.ppqPos = i / sr * 2.0;
            g.process (ctx);
            const float tr = truth[i];
            if (tr > 0 && i > sr * 0.1) { ++pitchN; if (g.tracker.f0 > 0 && std::fabs (g.inMidi - tr) < 0.35f) ++pitchOk; }
        }
        auto t1 = std::chrono::high_resolution_clock::now();
        double rms = 0, pk = 0; bool nan = false;
        for (size_t i = 0; i < L.size(); ++i) { if (! std::isfinite (L[i]) || ! std::isfinite (R[i])) nan = true; rms += L[i] * L[i] + R[i] * R[i]; pk = std::max (pk, (double) std::fabs (L[i])); }
        rms = std::sqrt (rms / (2 * L.size()));
        const double cpu = std::chrono::duration<double> (t1 - t0).count() / 4.0 * 100.0;
        const double rel = 20 * std::log10 (std::max (1e-9, rms / inRms));
        const bool warn = nan || rel < -20 || rel > 12 || pk > 1.01;
        if (warn) ++bad;
        printf ("[%.4f/%.4f] %-22s level %+6.1f dB  peak %.2f  pitch %3d%%  cpu %.2f%%%s\n", rms, inRms, g.banks.front().presets[p].name.c_str(), rel, pk,
                pitchN ? pitchOk * 100 / pitchN : 0, cpu, warn ? "  <-- CHECK" : "");
        if (wavDir) { char path[512]; snprintf (path, sizeof path, "%s/%02zu %s.wav", wavDir, p + 1, g.banks.front().presets[p].name.c_str()); writeWav (path, L, R, (int) sr); }
    }
    if (wavDir) { std::vector<float> v2 = voice; writeWav ((std::string (wavDir) + "/00 dry voice.wav").c_str(), v2, v2, (int) sr); }
    printf ("%d presets to check\n", bad);
}
