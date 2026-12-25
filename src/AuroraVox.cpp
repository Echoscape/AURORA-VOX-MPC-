// Aurora Vox (ECHOSCAPE) - vocal resynthesis insert effect for MPC standalone.
// Two engines (VOX A / VOX B), each a pitch-tracking carrier synth and/or harmony pitch shifters
// played through a 16-band vocoder driven by your voice; key/scale note mapping, voice
// correction, a Vocal Bender-style BLEND page of six modulation dials (LFO / step sequencer /
// time ramp / voice) and an effects bus. Reads its own presets plus Waves OVox and Vocal Bender
// .xps preset files.
#include "mpc_plugin.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cmath>
#include <cstring>
#include <memory>
#include <map>
#include <mutex>
#include <string>
#include <vector>

#include "Effects.h"
#include "VoxEngine.h"
#include "Presets.h"

using namespace av;

namespace
{
// engine parameter layout (same for A and B)
enum EngineSlot
{
    E_ON, E_CARRIER, E_HARMONY, E_VOICES, E_SPREAD, E_TUNE, E_FINE, E_FORMANT, E_SHAPE, E_UNISON,
    E_DETUNE, E_NOISE, E_VOCODE, E_FOCUS, E_SPEED, E_GLIDE, E_PAN, E_LEVEL, E_COUNT
};

enum Param
{
    kMix, kOutput, kBank, kPreset, kKey, kScale, kNoteSource, kDroneNote, kCorrection, kCorrectSpeed,
    kGate, kBlendX, kFormantY,
    kA0, kB0 = kA0 + E_COUNT,
    kVoiceLevel = kB0 + E_COUNT, kSibilance, kTone, kLimiter,
    kFxAmount, kDrive, kChorus, kDelay, kDelayTime, kDelayFeedback, kReverb, kReverbSize,
    kModAmount, kLfo1Rate, kLfo1Shape, kLfo2Rate, kLfo2Shape, kSeqRate, kSeqLength, kSeqGlide,
    kSeqStep1, kRampTime = kSeqStep1 + kSeqSteps, kRampShape, kRampTrigger,
    kDial1Target, kDial1Source = kDial1Target + kDials, kDial1Depth = kDial1Source + kDials,
    // display-only (visualizers)
    kVisBand1 = kDial1Depth + kDials,
    kVisNote = kVisBand1 + kBands, kVisTune, kVisHarmony, kVisIn, kVisOut, kVisA, kVisB,
    kVisDial1, kVisLfo1 = kVisDial1 + kDials, kVisLfo2, kVisSeq, kVisRamp,
    kNumParams
};

constexpr int kMaxBanks = 128;
constexpr int kMaxPresets = 512;
constexpr int kBandLevels = 13, kMeterLevels = 16, kEngMeterLevels = 12, kDialFrames = 33, kModFrames = 17, kTuneFrames = 21;

const char* kTargets[] = { "Off", "A Tune", "A Formant", "A Level", "A Shape", "A Vocode", "B Tune", "B Formant", "B Level", "B Shape", "B Vocode",
                           "Pitch All", "Formant All", "Voice Level", "Blend X", "Spread", "Detune", "Tone", "Drive", "Chorus", "Delay", "Reverb", "Pan" };
constexpr int kNumTargets = 23;
const char* kSources[] = { "Off", "LFO 1", "LFO 2", "Step Seq", "Time Ramp", "Voice Amp", "Voice Pitch" };
constexpr int kNumSources = 7;
const char* kNoteNames[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };

std::string noteName (int m) { return std::string (kNoteNames[((m % 12) + 12) % 12]) + std::to_string (m / 12 - 1); }

std::vector<std::string> names (const char* const* a, int n) { return std::vector<std::string> (a, a + n); }
} // namespace

class AuroraVox : public mpc::Plugin
{
public:
    AuroraVox() : mpc::Plugin (makeInfo())
    {
        auto add = [&] (int id, mpc::Param p) { if (numParams() != id) mpc::log ("Aurora Vox: param order broken at %d", id); addParam (p); };
        auto keepStr = [&] (const std::string& s) { strings.push_back (std::make_unique<std::string> (s)); return strings.back()->c_str(); };

        add (kMix, mpc::floatParam ("mix", "Mix", 0, 100, 100, "%", 0));
        add (kOutput, mpc::floatParam ("output", "Output", -24, 12, 0, "dB", 1));
        add (kBank, mpc::intParam ("bank", "Bank", 1, kMaxBanks, 1));
        add (kPreset, mpc::intParam ("preset", "Preset", 1, kMaxPresets, 1));
        add (kKey, mpc::choiceParam ("key", "Key", names (kNoteNames, 12), 0));
        {
            std::vector<std::string> sc;
            for (int i = 0; i < kNumScales; ++i) sc.push_back (scales()[i].name);
            add (kScale, mpc::choiceParam ("scale", "Scale", sc, 1));
        }
        add (kNoteSource, mpc::choiceParam ("note_source", "Note Source", { "Voice", "Hold", "Drone" }, 0));
        add (kDroneNote, mpc::intParam ("drone_note", "Drone Note", 24, 84, 48));
        add (kCorrection, mpc::choiceParam ("correction", "Correction", { "Off", "Natural", "Hard" }, 0));
        add (kCorrectSpeed, mpc::logParam ("correct_speed", "Correct Speed", 1, 400, 60, "ms"));
        add (kGate, mpc::floatParam ("gate", "Gate", -80, -20, -58, "dB", 0));
        add (kBlendX, mpc::floatParam ("blend_x", "Blend X", 0, 100, 50, "", 0));
        add (kFormantY, mpc::floatParam ("formant_y", "Formant Y", -12, 12, 0, "st", 1));

        std::vector<std::string> chordNames;
        for (int i = 0; i < kNumChords; ++i) chordNames.push_back (chords()[i].name);
        chordNames.push_back ("Note Map");          // the loaded Waves preset's own chord table
        for (int e = 0; e < 2; ++e)
        {
            const std::string P = e == 0 ? "A " : "B ", id = e == 0 ? "a_" : "b_";
            const int b = e == 0 ? kA0 : kB0;
            auto I = [&] (const char* s) { return keepStr (id + s); };
            auto N = [&] (const char* s) { return keepStr (P + s); };
            add (b + E_ON, mpc::boolParam (I ("on"), N ("On"), true));
            add (b + E_CARRIER, mpc::choiceParam (I ("carrier"), N ("Carrier"), { "Synth", "Voice", "Noise", "Hybrid" }, 0));
            add (b + E_HARMONY, mpc::choiceParam (I ("harmony"), N ("Harmony"), chordNames, e == 0 ? 0 : 1));
            add (b + E_VOICES, mpc::intParam (I ("voices"), N ("Voices"), 1, kMaxVoices, 1));
            add (b + E_SPREAD, mpc::floatParam (I ("spread"), N ("Spread"), 0, 100, 50, "%", 0));
            add (b + E_TUNE, mpc::intParam (I ("tune"), N ("Tune"), -24, 24, e == 0 ? 0 : -12));
            add (b + E_FINE, mpc::floatParam (I ("fine"), N ("Fine"), -100, 100, 0, "ct", 0));
            add (b + E_FORMANT, mpc::floatParam (I ("formant"), N ("Formant"), -12, 12, 0, "st", 1));
            add (b + E_SHAPE, mpc::floatParam (I ("shape"), N ("Shape"), 0, 100, e == 0 ? 0 : 50, "%", 0));
            add (b + E_UNISON, mpc::intParam (I ("unison"), N ("Unison"), 1, kMaxUnison, 1));
            add (b + E_DETUNE, mpc::floatParam (I ("detune"), N ("Detune"), 0, 100, 10, "ct", 0));
            add (b + E_NOISE, mpc::floatParam (I ("noise"), N ("Noise"), 0, 100, 4, "%", 0));
            add (b + E_VOCODE, mpc::floatParam (I ("vocode"), N ("Vocode"), 0, 100, 100, "%", 0));
            add (b + E_FOCUS, mpc::floatParam (I ("focus"), N ("Focus"), 0, 100, 50, "%", 0));
            add (b + E_SPEED, mpc::logParam (I ("speed"), N ("Speed"), 2, 400, 30, "ms"));
            add (b + E_GLIDE, mpc::logParam (I ("glide"), N ("Glide"), 1, 1000, 15, "ms"));
            add (b + E_PAN, mpc::floatParam (I ("pan"), N ("Pan"), -100, 100, 0, "", 0));
            add (b + E_LEVEL, mpc::floatParam (I ("level"), N ("Level"), -60, 6, e == 0 ? 0 : -60, "dB", 1));
        }
        add (kVoiceLevel, mpc::floatParam ("voice_level", "Voice Level", -60, 6, -60, "dB", 1));
        add (kSibilance, mpc::floatParam ("sibilance", "Sibilance", 0, 100, 30, "%", 0));
        add (kTone, mpc::floatParam ("tone", "Tone", -100, 100, 0, "", 0));
        add (kLimiter, mpc::boolParam ("limiter", "Limiter", true));
        add (kFxAmount, mpc::floatParam ("fx_amount", "FX Amount", 0, 100, 100, "%", 0));
        add (kDrive, mpc::floatParam ("drive", "Drive", 0, 100, 0, "%", 0));
        add (kChorus, mpc::floatParam ("chorus", "Chorus", 0, 100, 0, "%", 0));
        add (kDelay, mpc::floatParam ("delay", "Delay", 0, 100, 0, "%", 0));
        {
            std::vector<std::string> rn;
            for (int i = 0; i < kNumRates; ++i) rn.push_back (rateName (i));
            add (kDelayTime, mpc::choiceParam ("delay_time", "Delay Time", rn, 13));
            add (kDelayFeedback, mpc::floatParam ("delay_feedback", "Delay Feedback", 0, 90, 35, "%", 0));
            add (kReverb, mpc::floatParam ("reverb", "Reverb", 0, 100, 0, "%", 0));
            add (kReverbSize, mpc::floatParam ("reverb_size", "Reverb Size", 0, 100, 60, "%", 0));
            add (kModAmount, mpc::floatParam ("mod_amount", "Mod Amount", 0, 100, 100, "%", 0));
            std::vector<std::string> shapes { "Sine", "Triangle", "Saw Up", "Saw Down", "Square", "S&H", "Smooth Rnd" };
            add (kLfo1Rate, mpc::choiceParam ("lfo1_rate", "LFO 1 Rate", rn, 4));
            add (kLfo1Shape, mpc::choiceParam ("lfo1_shape", "LFO 1 Shape", shapes, 0));
            add (kLfo2Rate, mpc::choiceParam ("lfo2_rate", "LFO 2 Rate", rn, 5));
            add (kLfo2Shape, mpc::choiceParam ("lfo2_shape", "LFO 2 Shape", shapes, 1));
            add (kSeqRate, mpc::choiceParam ("seq_rate", "Seq Rate", rn, 6));
        }
        add (kSeqLength, mpc::intParam ("seq_length", "Seq Length", 1, kSeqSteps, 8));
        add (kSeqGlide, mpc::floatParam ("seq_glide", "Seq Glide", 0, 100, 0, "%", 0));
        for (int i = 0; i < kSeqSteps; ++i)
            add (kSeqStep1 + i, mpc::floatParam (keepStr ("seq_step" + std::to_string (i + 1)), keepStr ("Seq Step " + std::to_string (i + 1)), -100, 100, 0, "%", 0));
        add (kRampTime, mpc::logParam ("ramp_time", "Ramp Time", 0.1f, 32, 2, "s"));
        add (kRampShape, mpc::choiceParam ("ramp_shape", "Ramp Shape", { "Rise", "Fall", "Rise-Fall", "Swell" }, 0));
        add (kRampTrigger, mpc::choiceParam ("ramp_trigger", "Ramp Trigger", { "Phrase", "Bar", "Loop" }, 0));
        for (int d = 0; d < kDials; ++d)
            add (kDial1Target + d, mpc::choiceParam (keepStr ("dial" + std::to_string (d + 1) + "_target"), keepStr ("Dial " + std::to_string (d + 1) + " Target"),
                                                     names (kTargets, kNumTargets), 0));
        for (int d = 0; d < kDials; ++d)
            add (kDial1Source + d, mpc::choiceParam (keepStr ("dial" + std::to_string (d + 1) + "_source"), keepStr ("Dial " + std::to_string (d + 1) + " Source"),
                                                     names (kSources, kNumSources), 0));
        for (int d = 0; d < kDials; ++d)
            add (kDial1Depth + d, mpc::floatParam (keepStr ("dial" + std::to_string (d + 1) + "_depth"), keepStr ("Dial " + std::to_string (d + 1) + " Depth"),
                                                   -100, 100, 0, "%", 0));
        // visualizers: display-only film-strip parameters
        auto steps = [] (int n) { std::vector<std::string> v; for (int i = 0; i < n; ++i) v.push_back (std::to_string (i)); return v; };
        auto vis = [&] (int id, const std::string& pid, const std::string& name, std::vector<std::string> choices)
        {
            mpc::Param p = mpc::choiceParam (keepStr (pid), keepStr (name), choices, 0);
            p.automatable = false;
            add (id, p);
        };
        for (int b = 0; b < kBands; ++b) vis (kVisBand1 + b, "vis_band" + std::to_string (b + 1), "Vis Band " + std::to_string (b + 1), steps (kBandLevels));
        {
            std::vector<std::string> nn { "--" };
            for (int m = 0; m < 128; ++m) nn.push_back (noteName (m));
            vis (kVisNote, "vis_note", "Vis Note", nn);
        }
        vis (kVisTune, "vis_tune", "Vis Tune", steps (kTuneFrames));
        {
            mpc::Param p = mpc::intParam ("vis_harmony", "Vis Harmony", 0, 999, 0);
            p.automatable = false;
            add (kVisHarmony, p);
        }
        vis (kVisIn, "vis_in", "Vis In", steps (kMeterLevels));
        vis (kVisOut, "vis_out", "Vis Out", steps (kMeterLevels));
        vis (kVisA, "vis_a", "Vis A", steps (kEngMeterLevels));
        vis (kVisB, "vis_b", "Vis B", steps (kEngMeterLevels));
        for (int d = 0; d < kDials; ++d) vis (kVisDial1 + d, "vis_dial" + std::to_string (d + 1), "Vis Dial " + std::to_string (d + 1), steps (kDialFrames));
        vis (kVisLfo1, "vis_lfo1", "Vis LFO 1", steps (kModFrames));
        vis (kVisLfo2, "vis_lfo2", "Vis LFO 2", steps (kModFrames));
        vis (kVisSeq, "vis_seq", "Vis Seq", steps (kSeqSteps + 1));
        vis (kVisRamp, "vis_ramp", "Vis Ramp", steps (kModFrames));
        if (numParams() != kNumParams) mpc::log ("Aurora Vox: parameter count mismatch");

        for (int i = 0; i < kNumParams; ++i) index[param (i).name] = i;
        loadBanks();
        // the factory bank also goes in the MPC's program list
        const Bank& fb = banks.front();
        for (size_t i = 0; i < fb.presets.size(); ++i)
        {
            std::vector<float> v = defaults();
            v[(size_t) kBank] = 1; v[(size_t) kPreset] = (float) (i + 1);
            applyTo (v, fb.presets[i].settings);
            addProgram (fb.presets[i].name.c_str(), v);
        }
    }

    // ------------------------------------------------------------------------------ lifecycle
    void prepare (double sampleRate, int /*maxBlock*/) override
    {
        sr = sampleRate;
        tracker.prepare (sr);
        analysis.prepare (sr);
        engA.prepare (sr); engB.prepare (sr);
        dryShifter.prepare (sr);
        chorus.prepare (sr); delay.prepare (sr); reverb.prepare (sr); limiter.prepare (sr);
        sib.set (4500, 0.7, sr);
        toneCoef = (float) (1.0 - std::exp (-2.0 * kPi * 900.0 / sr));
        ampAtt = (float) (1.0 - std::exp (-1.0 / (0.004 * sr)));
        ampRel = (float) (1.0 - std::exp (-1.0 / (0.08 * sr)));
        meterRel = (float) std::exp (-1.0 / (0.25 * sr));
        reset();
    }

    void reset() override
    {
        engA.reset(); engB.reset(); dryShifter.clear();
        chorus.reset(); delay.reset(); reverb.clear();
        amp = 0; unvoiced = 0; inMidi = 0; curNote = 60; silentFor = 1e9;
        holdVis.store ((int) (sr * 3.0), std::memory_order_relaxed);
        for (auto& v : last) v = -1;
    }

    // ------------------------------------------------------------------------------ audio
    void process (mpc::ProcessContext& ctx) override
    {
        const int n = ctx.numFrames;
        const float* inL = ctx.inputs[0];
        const float* inR = ctx.numInputs > 1 ? ctx.inputs[1] : ctx.inputs[0];
        float* outL = ctx.outputs[0];
        float* outR = ctx.numOutputs > 1 ? ctx.outputs[1] : ctx.outputs[0];

        // ---- transport / modulators (control rate: once per block)
        const auto& tp = ctx.transport;
        const double bpm = (tp.valid && tp.tempoValid && tp.bpm > 20) ? tp.bpm : 120.0;
        if (tp.valid && tp.playing && tp.ppqValid) ppq = tp.ppqPos;
        else ppq += n / sr * bpm / 60.0;
        computeMods (n, bpm);

        // ---- engine settings
        readEngine (engA.p, kA0, 0);
        readEngine (engB.p, kB0, 1);
        const float blend = std::clamp (get (kBlendX) / 100.0f + mod[14] * 0.5f, 0.0f, 1.0f);
        engA.p.gain *= std::min (1.0f, (1.0f - blend) * 2.0f);
        engB.p.gain *= std::min (1.0f, blend * 2.0f);
        const float formantAll = get (kFormantY) + mod[12] * 12.0f;
        const float voiceGain = dbToGain (get (kVoiceLevel) + mod[13] * 24.0f);
        const float sibGain = get (kSibilance) * 0.01f * 1.2f;
        const float tone = std::clamp (get (kTone) * 0.01f + mod[17], -1.0f, 1.0f);
        const float fx = get (kFxAmount) * 0.01f;
        const float drive = std::clamp (get (kDrive) * 0.01f + mod[18], 0.0f, 1.0f) * fx;
        const float chorusAmt = std::clamp (get (kChorus) * 0.01f + mod[19], 0.0f, 1.0f) * fx;
        const float delayAmt = std::clamp (get (kDelay) * 0.01f + mod[20], 0.0f, 1.0f) * fx;
        const float reverbAmt = std::clamp (get (kReverb) * 0.01f + mod[21], 0.0f, 1.0f) * fx;
        const float mix = get (kMix) * 0.01f;
        const float outGain = dbToGain (get (kOutput));
        const bool useLimiter = getBool (kLimiter);
        tracker.gate = dbToGain (get (kGate));
        const float gateLin = tracker.gate;

        chorus.set (0.011, 0.45, 0.005, 0.0, chorusAmt * 0.6, 0.5, 1.0, 0, 2);
        const double dsec = rateBeats (getInt (kDelayTime)) * 60.0 / bpm;
        delay.set (dsec, dsec * 1.5 > 4 ? dsec : dsec * (getInt (kDelayTime) == 13 ? 1.0 : 1.0), get (kDelayFeedback), get (kDelayFeedback) * 0.85, delayAmt * 55.0, delayAmt * 55.0);
        reverb.set (0.2 * std::pow (75.0, get (kReverbSize) * 0.01), reverbAmt * 0.55, 0.35, 0.65, 1.0, 0.012);
        limiter.set (-1.0, 0.0);

        const int key = getInt (kKey), scale = getInt (kScale), source = getInt (kNoteSource);
        const int corr = getInt (kCorrection);
        const float corrCoef = (float) (1.0 - std::exp (-(double) n / ((corr == 2 ? 2.0 : get (kCorrectSpeed)) * 0.001 * sr)));

        // ---- per sample
        float pkIn = 0, pkOut = 0;
        for (int i = 0; i < n; ++i)
        {
            const float xl = inL[i], xr = inR[i];
            const float voice = 0.5f * (xl + xr);
            if (tracker.push (voice)) onPitch (key, scale, source);
            analysis.run (voice);
            const float av = std::fabs (voice);
            amp += (av > amp ? ampAtt : ampRel) * (av - amp);
            amp = flushDenorm (amp);
            const bool open = amp > gateLin;
            if (! open) silentFor += 1; else silentFor = 0;
            const float uvTarget = (open && tracker.f0 <= 0) ? 1.0f : 0.0f;
            unvoiced += 0.002f * (uvTarget - unvoiced);

            if ((i & 31) == 0) blockUpdate (key, scale, source, formantAll, n);

            float al, ar, bl, br;
            const float ampN = std::min (1.0f, amp * 4.0f) * (open ? 1.0f : 0.0f);
            engA.process (voice, analysis, ampN, unvoiced, al, ar);
            engB.process (voice, analysis, ampN, unvoiced, bl, br);

            float dry = voice;
            if (corr > 0) { dryShifter.ratio = corrRatio; dry = dryShifter.process (voice); }
            else dryShifter.process (voice);
            float s = sib.run (voice) * sibGain;
            float l = dry * voiceGain + al + bl + s, r = dry * voiceGain + ar + br + s;

            // tone tilt around 900 Hz
            toneL += toneCoef * (l - toneL); toneR += toneCoef * (r - toneR);
            toneL = flushDenorm (toneL); toneR = flushDenorm (toneR);
            const float lo = 1.0f - std::max (0.0f, tone) * 0.6f, hi = 1.0f + tone * 0.9f;
            l = toneL * lo + (l - toneL) * hi;
            r = toneR * lo + (r - toneR) * hi;

            if (drive > 0.001f)
            {
                const float g = 1.0f + drive * 9.0f, comp = 1.0f / (0.6f + drive * 1.6f);
                l = lerpf (l, fastTanh (l * g) * comp, std::min (1.0f, drive * 2.0f));
                r = lerpf (r, fastTanh (r * g) * comp, std::min (1.0f, drive * 2.0f));
            }
            if (chorusAmt > 0.001f) chorus.process (l, r);
            if (delayAmt > 0.001f) delay.process (l, r);
            if (reverbAmt > 0.001f) reverb.process (l, r);
            l *= outGain; r *= outGain;
            if (useLimiter) limiter.process (l, r);

            l = flushDenorm (lerpf (xl, l, mix));
            r = flushDenorm (lerpf (xr, r, mix));
            outL[i] = l; outR[i] = r;
            pkIn = std::max (pkIn, av);
            pkOut = std::max (pkOut, std::max (std::fabs (l), std::fabs (r)));
        }
        meterIn = std::max (pkIn, meterIn * std::pow (meterRel, (float) n));
        meterOut = std::max (pkOut, meterOut * std::pow (meterRel, (float) n));
        // voice correction ratio follows the target smoothly
        corrRatio += (corrTarget - corrRatio) * corrCoef;
        updateVisuals (n);
    }

    // ------------------------------------------------------------------------------ host / UI
    void parameterChanged (int idx, float plain) override
    {
        if (applying || kNumParamsBuilt == false) return;
        if (idx == kBank)
        {
            std::lock_guard<std::mutex> lk (bankMutex);
            if (! restoring) applyPreset (std::max (1, (int) plain), getInt (kPreset));
        }
        else if (idx == kPreset && ! restoring)
            applyPreset (getInt (kBank), std::max (1, (int) plain));
    }

    bool formatValue (int idx, float plain, std::string& out) override
    {
        if (idx == kBank)
        {
            const int b = (int) plain - 1;
            out = std::to_string (b + 1) + " " + (b >= 0 && b < (int) banks.size() ? banks[(size_t) b].name : std::string ("(empty)"));
            return true;
        }
        if (idx == kPreset)
        {
            const Bank* b = bankAt (getInt (kBank));
            const int p = (int) plain - 1;
            if (b && ! b->presets.empty())
            {
                const auto& pr = b->presets[(size_t) (p % (int) b->presets.size())];
                out = std::to_string (p % (int) b->presets.size() + 1) + " " + pr.name;
            }
            else out = std::to_string ((int) plain);
            return true;
        }
        if (idx == kDroneNote) { out = noteName ((int) plain); return true; }
        if (idx == kVisHarmony) { out = harmonyText(); return true; }
        if (idx >= kSeqStep1 && idx < kSeqStep1 + kSeqSteps)
        {
            char b[32]; std::snprintf (b, sizeof b, "%+.0f%% (%+.1f st)", plain, plain * 0.12f); out = b;
            return true;
        }
        return false;
    }

    // "AVX1", bank name length (2 bytes), bank name, has-map flag, 1024-entry note map
    void saveExtraState (std::vector<uint8_t>& out) override
    {
        const Bank* b = bankAt (getInt (kBank));
        const std::string name = b ? b->name : std::string();
        out = { 'A', 'V', 'X', '1', (uint8_t) (name.size() & 0xff), (uint8_t) (name.size() >> 8) };
        out.insert (out.end(), name.begin(), name.end());
        const int mi = mapIdx.load (std::memory_order_acquire);
        out.push_back (mapValid[mi] ? 1 : 0);
        out.insert (out.end(), (const uint8_t*) maps[mi], (const uint8_t*) maps[mi] + 1024);
    }

    void loadExtraState (const uint8_t* data, size_t size) override
    {
        holdVis.store ((int) (sr * 3.0), std::memory_order_relaxed);
        std::string name (reinterpret_cast<const char*> (data), size);
        if (size >= 6 && std::memcmp (data, "AVX1", 4) == 0)
        {
            const size_t len = data[4] | (data[5] << 8);
            if (6 + len <= size) name.assign (reinterpret_cast<const char*> (data + 6), len);
            const size_t m = 6 + len;
            if (m + 1 + 1024 <= size && data[m]) setNoteMap (reinterpret_cast<const int8_t*> (data + m + 1));
            else clearNoteMap();
        }
        for (size_t i = 0; i < banks.size(); ++i)
            if (banks[i].name == name && getInt (kBank) != (int) i + 1)
            {
                restoring = true;            // keep the restored settings, only fix the bank index
                set (kBank, (float) (i + 1));
                restoring = false;
                break;
            }
    }

private:
    static mpc::PluginInfo makeInfo()
    {
        mpc::PluginInfo info;
        info.name = "Aurora Vox";
        info.vendor = "ECHOSCAPE";
        info.uniqueId = MPC_FOURCC ('E', 'A', 'v', 'x');
        info.version = 1100;
        info.isInstrument = false;
        info.numInputs = 2;
        info.numOutputs = 2;
        info.tailSamples = 44100 * 6;
        return info;
    }

    // ---------------------------------------------------------------- presets
    std::vector<float> defaults() const
    {
        std::vector<float> v ((size_t) kNumParams);
        for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = param (i).def;
        return v;
    }

    void applyTo (std::vector<float>& v, const SettingList& s) const
    {
        for (const auto& [name, value] : s)
        {
            auto it = index.find (name);
            if (it == index.end()) continue;
            const auto& p = param (it->second);
            v[(size_t) it->second] = std::clamp (value, p.min, p.max);
        }
    }

    const Bank* bankAt (int oneBased) const
    {
        const int b = oneBased - 1;
        return (b >= 0 && b < (int) banks.size()) ? &banks[(size_t) b] : nullptr;
    }

    void applyPreset (int bankIdx, int presetIdx)
    {
        const Bank* b = bankAt (bankIdx);
        if (! b || b->presets.empty()) return;
        const Preset& p = b->presets[(size_t) ((presetIdx - 1) % (int) b->presets.size())];
        std::vector<float> v = defaults();
        applyTo (v, p.settings);
        if (p.noteMap.size() == 1024) setNoteMap (p.noteMap.data());
        applying = true;
        for (int i = 0; i < kVisBand1; ++i)
        {
            if (i == kBank || i == kPreset || i == kMix || i == kOutput) continue;   // keep the user's mix / output
            if (get (i) != v[(size_t) i]) { set (i, v[(size_t) i]); notifyHostParameterChanged (i); }
        }
        applying = false;
    }

    // note map handed to the audio thread through a double buffer
    void setNoteMap (const int8_t* m)
    {
        const int next = 1 - mapIdx.load (std::memory_order_acquire);
        std::memcpy (maps[next], m, 1024);
        mapValid[next] = true;
        mapIdx.store (next, std::memory_order_release);
    }

    void clearNoteMap()
    {
        const int next = 1 - mapIdx.load (std::memory_order_acquire);
        std::memset (maps[next], 0, 1024);          // contents unused while not valid
        mapValid[next] = false;
        mapIdx.store (next, std::memory_order_release);
    }

    void loadBanks()
    {
        banks.push_back (factoryBank());
        std::vector<std::string> roots { mpc::contentPath ("Presets") };
        // "<drive>/VST2 Plugins/<this plugin>"  ->  "<drive>/Aurora Vox Presets"
        std::string folder = mpc::pluginFolder();
        while (! folder.empty() && folder.back() == '/') folder.pop_back();
        const std::string vst = folder.substr (0, folder.find_last_of ('/'));
        if (vst.size() >= 12 && vst.substr (vst.size() - 12) == "VST2 Plugins")
            roots.push_back (vst.substr (0, vst.find_last_of ('/')) + "/Aurora Vox Presets");
        const WavesLoad w = loadWaves (roots, mpc::contentPath ("waves_map.txt"), kMaxBanks - 1, kMaxPresets);
        for (const auto& b : w.banks) banks.push_back (b);
        mpc::log ("Aurora Vox: %d .xps files, %d Waves presets in %d banks (%d with note maps, %d overrides)", w.files, w.presets, (int) w.banks.size(), w.maps, w.overrides);
        kNumParamsBuilt = true;
    }

    // ---------------------------------------------------------------- engines
    void readEngine (EngineParams& p, int b, int which)
    {
        const int m0 = which == 0 ? 1 : 6;   // mod targets: Tune, Formant, Level, Shape, Vocode
        p.on = getBool (b + E_ON);
        p.carrier = getInt (b + E_CARRIER);
        p.chord = getInt (b + E_HARMONY);
        p.voices = getInt (b + E_VOICES);
        p.spread = std::clamp (get (b + E_SPREAD) * 0.01f + mod[15], 0.0f, 1.0f);
        float tuneMod = (mod[m0] + mod[11]) * 12.0f;
        if (seqTune[which]) tuneMod = std::round (tuneMod);
        p.tune = (float) getInt (b + E_TUNE) + tuneMod;
        p.fine = get (b + E_FINE);
        p.formant = get (b + E_FORMANT) + mod[m0 + 1] * 12.0f;
        p.gain = dbToGain (get (b + E_LEVEL) + mod[m0 + 2] * 24.0f);          // level dials: +-24 dB
        p.shape = std::clamp (get (b + E_SHAPE) * 0.01f + mod[m0 + 3] * 0.5f, 0.0f, 1.0f);
        p.unison = getInt (b + E_UNISON);
        p.detune = std::clamp (get (b + E_DETUNE) * 0.01f + mod[16] * 0.5f, 0.0f, 1.0f);
        p.noise = get (b + E_NOISE) * 0.01f;
        p.vocode = std::clamp (get (b + E_VOCODE) * 0.01f + mod[m0 + 4], 0.0f, 1.0f);
        p.focus = get (b + E_FOCUS) * 0.01f;
        p.speedMs = get (b + E_SPEED);
        p.glideMs = get (b + E_GLIDE);
        p.pan = std::clamp (get (b + E_PAN) * 0.01f + mod[22], -1.0f, 1.0f);
    }

    // new pitch estimate (about every 12 ms)
    void onPitch (int key, int scale, int source)
    {
        const float f0 = tracker.f0;
        if (f0 > 0)
        {
            inMidi = hzToMidi (f0);
            period = (float) (sr / f0);
            if (std::fabs (inMidi - (float) curNote) > 0.62f || source == 0)
            {
                const int q = quantize (inMidi, key, scale);
                if (std::fabs (inMidi - (float) curNote) > 0.62f || q != curNote) curNote = q;
            }
            corrTarget = std::pow (2.0f, ((float) curNote - inMidi) / 12.0f);
        }
        else
            period = 0;
        if (source == 2) curNote = getInt (kDroneNote);
    }

    void blockUpdate (int key, int scale, int source, float formantAll, int n)
    {
        int notesA[kMaxVoices], notesB[kMaxVoices];
        const int base = source == 2 ? getInt (kDroneNote) : curNote;
        buildChord (engA, base, key, scale, notesA);
        buildChord (engB, base, key, scale, notesB);
        const bool voiced = tracker.f0 > 0;
        engA.update (notesA, base, inMidi, voiced, period, formantAll, analysis.q, 32);
        engB.update (notesB, base, inMidi, voiced, period, formantAll, analysis.q, 32);
        (void) n;
        for (int v = 0; v < kMaxVoices; ++v) { shownA[v].store (notesA[v] + (int) std::lround (engA.p.tune), std::memory_order_relaxed); }
        shownVoices.store (engA.p.on ? engA.p.voices : 0, std::memory_order_relaxed);
    }

    void buildChord (Engine& eng, int base, int key, int scale, int* out)
    {
        EngineParams& p = eng.p;
        eng.silent = false;
        if (p.chord == kNoteMapChord)
        {
            const int mi = mapIdx.load (std::memory_order_acquire);
            int n = 0;
            if (mapValid[mi])
            {
                const int8_t* row = maps[mi] + std::clamp (base, 0, 127) * 8;
                for (int v = 0; v < 8 && n < kMaxVoices; ++v) if (row[v] >= 0) out[n++] = row[v];
            }
            else out[n++] = base;                       // no table loaded: plain unison
            for (int v = n; v < kMaxVoices; ++v) out[v] = n ? out[v % n] : base;
            p.voices = std::min (p.voices, std::max (1, n));
            eng.silent = n == 0;
            return;
        }
        const Chord& c = chords()[std::clamp (p.chord, 0, kNumChords - 1)];
        for (int v = 0; v < kMaxVoices; ++v)
        {
            const int iv = c.iv[v % 4];
            const int oct = 12 * (v / 4);
            out[v] = (c.diatonic ? degreeShift (base, iv, key, scale) : base + iv) + oct;
        }
    }

    void computeMods (int n, double bpm)
    {
        auto lfo = [&] (int rateP, int shapeP)
        {
            const double beats = rateBeats (getInt (rateP));
            const double c = ppq / beats;
            const double fl = std::floor (c);
            return lfoShape (c - fl, getInt (shapeP), (int64_t) fl);
        };
        src[1] = lfo (kLfo1Rate, kLfo1Shape);
        src[2] = lfo (kLfo2Rate, kLfo2Shape);
        // step sequencer
        const int len = std::clamp (getInt (kSeqLength), 1, kSeqSteps);
        const double sb = rateBeats (getInt (kSeqRate));
        seqStep = (int) ((int64_t) std::floor (ppq / sb) % len);
        if (seqStep < 0) seqStep += len;
        const float st = get (kSeqStep1 + seqStep) * 0.01f;
        const float g = get (kSeqGlide) * 0.01f;
        seqVal = g <= 0.001f ? st : seqVal + (st - seqVal) * (float) (1.0 - std::exp (-(double) n / (g * sb * 60.0 / bpm * sr * 0.5)));
        src[3] = seqVal;
        // time ramp
        const double rampSec = std::max (0.1f, get (kRampTime));
        const int trig = getInt (kRampTrigger);
        if (trig == 0) { if (silentFor > sr * 0.25) rampT = 0; else rampT += n / sr; }
        else if (trig == 1) rampT = std::fmod (std::max (0.0, ppq), 4.0) * 60.0 / bpm;
        else rampT = std::fmod (rampT + n / sr, rampSec);
        float t = (float) std::min (1.0, rampT / rampSec);
        switch (getInt (kRampShape))
        {
            case 1: t = 1.0f - t; break;
            case 2: t = 1.0f - std::fabs (2.0f * t - 1.0f); break;
            case 3: t = t * t * (3.0f - 2.0f * t); break;
            default: break;
        }
        src[4] = t;
        src[5] = std::min (1.0f, amp * 5.0f);
        src[6] = tracker.f0 > 0 ? std::clamp ((inMidi - (float) curNote) * 2.0f, -1.0f, 1.0f) : 0.0f;

        std::fill (std::begin (mod), std::end (mod), 0.0f);
        seqTune[0] = seqTune[1] = false;
        const float amt = get (kModAmount) * 0.01f;
        for (int d = 0; d < kDials; ++d)
        {
            const int tgt = getInt (kDial1Target + d), s = getInt (kDial1Source + d);
            const float v = (s > 0 && tgt > 0) ? src[s] * get (kDial1Depth + d) * 0.01f * amt : 0.0f;
            dialVal[d] = v;
            if (tgt <= 0 || tgt >= kNumTargets) continue;
            mod[tgt] += v;
            if (s == 3 && (tgt == 1 || tgt == 11)) seqTune[0] = true;
            if (s == 3 && (tgt == 6 || tgt == 11)) seqTune[1] = true;
        }
    }

    std::string harmonyText() const
    {
        const int nv = shownVoices.load (std::memory_order_relaxed);
        if (nv <= 0 || tracker.f0 <= 0) return "--";
        std::string s;
        for (int v = 0; v < nv; ++v) { if (v) s += "  "; s += noteName (shownA[v].load (std::memory_order_relaxed)); }
        return s;
    }

    // ---------------------------------------------------------------- visualizers (audio thread)
    void show (int idx, int v)
    {
        int& l = last[idx - kVisBand1];
        if (v != l) { l = v; set (idx, (float) v); }
    }

    static int level (float a, float floorDb, int steps)
    {
        const float db = 20.0f * std::log10 (std::max (1.0e-6f, a));
        return std::clamp ((int) std::floor ((db - floorDb) / -floorDb * (steps - 1) + 0.5f), 0, steps - 1);
    }

    void updateVisuals (int n)
    {
        const int hold = holdVis.load (std::memory_order_relaxed);
        if (hold > 0) { holdVis.store (std::max (0, hold - n), std::memory_order_relaxed); return; }
        visClock += n;
        if (visClock < (int) (sr * 0.03)) return;
        visClock = 0;
        for (int b = 0; b < kBands; ++b) show (kVisBand1 + b, level (analysis.env[b] * 3.0f * std::sqrt (bandHz (b) / 500.0f), -54.0f, kBandLevels));
        const bool voiced = tracker.f0 > 0 && amp > tracker.gate;
        show (kVisNote, voiced ? std::clamp (curNote, 0, 127) + 1 : 0);
        show (kVisTune, voiced ? std::clamp ((int) std::lround ((inMidi - (float) curNote) * 20.0f) + 10, 0, kTuneFrames - 1) : 10);
        {
            const std::string h = harmonyText();
            uint32_t hv = 2166136261u;
            for (char c : h) { hv ^= (uint8_t) c; hv *= 16777619u; }
            show (kVisHarmony, (int) (hv % 1000));
        }
        show (kVisIn, level (meterIn, -48.0f, kMeterLevels));
        show (kVisOut, level (meterOut, -48.0f, kMeterLevels));
        show (kVisA, level (engA.outMeter, -48.0f, kEngMeterLevels));
        show (kVisB, level (engB.outMeter, -48.0f, kEngMeterLevels));
        for (int d = 0; d < kDials; ++d)
            show (kVisDial1 + d, std::clamp ((int) std::lround (dialVal[d] * 16.0f) + 16, 0, kDialFrames - 1));
        show (kVisLfo1, std::clamp ((int) std::lround ((src[1] + 1.0f) * 8.0f), 0, kModFrames - 1));
        show (kVisLfo2, std::clamp ((int) std::lround ((src[2] + 1.0f) * 8.0f), 0, kModFrames - 1));
        show (kVisSeq, seqStep + 1);
        show (kVisRamp, std::clamp ((int) std::lround (src[4] * 16.0f), 0, kModFrames - 1));
    }

    // ---------------------------------------------------------------- state
    double sr = 44100, ppq = 0, rampT = 0;
    PitchTracker tracker;
    Analysis analysis;
    Engine engA, engB;
    Shifter dryShifter;
    Bp sib;
    sp::dsp::ModDelay chorus;
    sp::dsp::StereoDelay delay;
    sp::dsp::Reverb reverb;
    sp::dsp::Limiter limiter;
    float amp = 0, unvoiced = 0, inMidi = 0, period = 0, ampAtt = 0.1f, ampRel = 0.01f;
    int curNote = 60;
    double silentFor = 1e9;
    float corrTarget = 1, corrRatio = 1;
    float toneL = 0, toneR = 0, toneCoef = 0.1f;
    float meterIn = 0, meterOut = 0, meterRel = 0.999f;
    float src[kNumSources] = {};
    float mod[kNumTargets] = {};
    float dialVal[kDials] = {};
    bool seqTune[2] = { false, false };
    float seqVal = 0;
    int seqStep = 0;
    std::atomic<int> shownA[kMaxVoices] {};
    std::atomic<int> shownVoices { 0 };
    std::atomic<int> holdVis { 0 };
    int visClock = 0;
    int last[kNumParams - kVisBand1];

    int8_t maps[2][1024] = {};
    bool mapValid[2] = { false, false };
    std::atomic<int> mapIdx { 0 };
    std::vector<Bank> banks;
    std::mutex bankMutex;
    std::map<std::string, int> index;
    std::vector<std::unique_ptr<std::string>> strings;
    bool applying = false, restoring = false, kNumParamsBuilt = false;
};

MPC_PLUGIN_ENTRY (AuroraVox)
