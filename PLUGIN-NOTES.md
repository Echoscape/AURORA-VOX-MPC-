# Aurora Vox (ECHOSCAPE) for MPC standalone

A vocal resynthesis insert effect in the spirit of Waves OVox, with ideas from Waves Harmony, iZotope VocalSynth 2 and Vocodine: a 16-band vocoder, a pitch-tracking carrier synth, key-aware harmonies, voice correction, and a **BLEND** page of six modulation dials in the style of Waves Vocal Bender, which can be driven by LFOs, a step sequencer or a time ramp. The UI is drawn as soft dusk gradients and bundles of glowing pastel "spectral lines". It's original artwork, made in code, inspired by the mood of Porter Robinson's Nurture-era visuals.

Needs **MPC OS 3.10.1 or later**, with **Preferences → Enhancements (Beta) → Enable Enhancements** and **External Plugin Support** turned on. It's under **External Plugins** as an insert effect. Put it on the track or audio input that carries your vocal.

## How it works
- **Voice analysis:** the vocal's pitch is tracked about every 12 ms, and its spectrum is measured in 16 bands from 110 Hz to 8 kHz.
- **Note mapping:** the pitch is snapped to the **Key** and **Scale**. **Note Source** can be:
  - **Voice:** follow the singer.
  - **Hold:** keep the last note through consonants and gaps.
  - **Drone:** a fixed note, for robot and monotone sounds.
- **Two engines, VOX A and VOX B**, like OVox 1 and 2. Each one has:
  - **Carrier:** what gets shaped by your voice.
    - **Synth:** a saw→square→pulse oscillator with up to 3 unison voices. It plays the mapped note.
    - **Voice:** pitch-shifted copies of your own voice. The harmonies keep your vibrato and timing.
    - **Noise:** a whisper.
    - **Hybrid:** Synth and Voice together.
  - **Harmony** and **Voices:** up to 8 voices from 18 chord shapes, or **Note Map** (a loaded Waves preset's exact chord table). The diatonic ones (3rd Up, Triad, 7th, Add9, Sus, Open Choir…) follow your key and scale. Octaves, Fifths, Power, Major, Minor, Maj7, Min7, Min9 and Stack 4ths are fixed intervals.
  - **Vocode:** how much the carrier takes on your voice's spectrum. At 0, the synth just follows your loudness. With the Voice carrier at 100, **Formant** shifts the vowel character without changing the pitch, as in Vocal Bender.
  - **Tune / Fine / Formant / Shape / Unison / Detune / Noise / Focus** (band sharpness; high = talkbox) / **Speed** (how fast the bands follow you) / **Glide / Spread / Pan / Level**.
- **Mixer:**
  - **Voice Level:** your dry voice. With **Correction** set to Natural or Hard it's pitch-corrected, which gives the hyperpop hard-tune sound.
  - **Sibilance:** puts the "s" sounds back on top of a vocoder.
  - **Tone, Mix, Output, Limiter.**
- **Effects:** Drive, Chorus, synced Delay and Reverb, with an **FX Amount** macro.

Insert effects get no MIDI on the MPC (that's Akai's rule), so notes always come from your voice, the key/scale or the Drone note. OVox's MIDI-played modes become voice-tracked here.

## Pages
| Key | Page | What's there |
|---|---|---|
| F1 | **AURORA** | Live voice spectrum, the detected **NOTE** with a tuner, the **HARMONY** notes VOX A is singing, Scale / Correction / Note Source, 12 key orbs, the XY field (X = blend VOX A ↔ VOX B, Y = formant), Voice / Sibilance / Mix knobs, in/out meters, and VOX A / VOX B cards (on/off, level meter, Level, Formant, Tune, Carrier, Harmony). Preset and Bank are at the top: drag them sideways to browse. |
| F2 | **BLEND** | Six dials. Each one has a **Depth** knob (bipolar), a live ring showing the modulation, a **Target** and a **Source**. Readouts across the top show LFO 1, LFO 2, the step sequencer and the time ramp moving. |
| F3 | **VOX A / VOX B** | Every engine control. |
| F4 | **MIX / FX** | Levels and pans, and the effects. |
| F5 | **KEY / MOD** | Key, scale, note source, drone note, correction, gate, bank and preset; the 8 sequencer steps and the modulator rates and shapes. |

The text controls on the AURORA and BLEND pages (Target, Source, Carrier, Harmony, Scale…) change when you drag them up or down. Preset and Bank change when you drag sideways.

### BLEND dials
- **Sources:**
  - LFO 1 and LFO 2: tempo-synced, 7 shapes, including S&H and smooth random.
  - Step Seq: 8 steps, 1–8 long, with glide.
  - Time Ramp: Rise, Fall, Rise-Fall or Swell over 0.1–32 s. It restarts on each new phrase, each bar, or loops.
  - Voice Amp.
  - Voice Pitch.
- **Targets:** A/B Tune, A/B Formant, A/B Level, A/B Shape, A/B Vocode, Pitch All, Formant All, Voice Level, Blend X, Spread, Detune, Tone, Drive, Chorus, Delay, Reverb and Pan.
- **Ranges:** at full depth, Tune targets move ±12 semitones and level targets ±24 dB.
- **Step Seq on a Tune target** snaps to whole semitones, so the sequencer plays arps from your voice. Each step shows its value in semitones (100 % = 12 st). Try the "Chiptune Arp Vox" preset.

### MPCe pads and Q-Links
- **AURORA page:** Q-Links 1–2 are Blend X and Formant Y, the same as the XY field. With your MPC Live III's MPCe pads in Q-Link XY mode, a pad's position sweeps between the two engines and moves the formant.
- **Q-Links 3–16 on AURORA:** A/B Level, Voice Level, Mix, Key, Scale, Preset, A/B Formant, A/B Tune, Correction, Sibilance and Output.
- **BLEND page:** Q-Links 1–6 are the six dial depths.

I couldn't test the MPCe mapping without the hardware.

### MPC Sample (Knob FX)
- **Knobs 1–3:** Preset, Blend and Formant.
- **With SHIFT held:** Key, Scale and Mix.

## Presets
- **ECHOSCAPE Factory:** 22 presets. They also show in the MPC's own preset list.
  - Init Vocoder
  - Nurture Choir
  - Hyperpop Robot
  - PlugnB Stack
  - Talkbox Funk
  - Daft Classic
  - K-Pop Doubles
  - Slushwave Haze
  - Chipmunk Bender
  - Deep Adlib
  - Broken Bot
  - Whisper Ghost
  - Fifth Drone
  - Glass Octaves
  - Future R&B Comp
  - Chiptune Arp Vox
  - 8-Bit Vocoder
  - Wobble Bender
  - Swell Choir
  - Shimmer Lift
  - Gated Stutter Choir
  - Ocean Formant Sweep
- **Waves presets (`.xps`): OVox, Vocal Bender and Waves Harmony.**
  - **Where to put them:** in a folder named **`Aurora Vox Presets`** at the root of the drive that holds `VST2 Plugins`, or in the plugin's `Content/Presets`. Keep Waves' own folders (e.g. `OVox Vocal ReSynthesis/Vocoding/...`). Banks are read when the plugin loads; reload the plugin or restart the MPC after adding files.
  - **Banks:** each plug-in category becomes a bank: "OVox / Vocoding", "OVox / Artists", "Vocal Bender / Presets", "Harmony / Auto Harmony"… With your files that's 19 banks and 993 presets. In the Artists banks the artist's name comes first, e.g. "Cam Blackwood: Future Gospel Choir".
  - **Harmony notes are exact:** each preset's note table is read (the chord voicing Waves stores for every input note) and played by VOX A / VOX B as Harmony = **Note Map**, up to 8 voices. Scale is set to Chromatic for these, so the table does the snapping, as in the originals.
  - **What is read exactly:**
    - **OVox:** dry voice, OVox and synth levels, sibilance, output, gate, tone, both engines' on/off, gain, pan, tune (+ global pitch), formant (and its on/off), unison voices and detune, noise, formant-filter Q (Focus) and speed, portamento, and the effect slots (Distortion, Chorus, Delay, Reverb, Auto Pan).
    - **Vocal Bender:** pitch and formant (to the cent), mix, and the pitch / formant modulators (LFO, sequencer, amplitude or pitch).
    - **Waves Harmony:** the harmony note table, or per-voice intervals for the doubler presets, lead and harmony levels, per-voice formant (averaged), pan width, detune and global pitch.
  - **What is approximate or not carried over:**
    - The engines differ (OVox's character filters and Waves' formant processing aren't the same as Aurora Vox's vocoder), so presets sound related, not identical.
    - OVox's modulators (MOD 1–4, envelopes) and modulation routing aren't translated. A few presets that use them to open their output (some Voice FX "Stutter" presets) get their output opened instead, without the gating.
    - Vocal Bender's LFO rates aren't mapped; the dials use Aurora Vox's LFO 1 rate.
    - Effect amounts come from which effect slots are used, not their settings.
    - How the numbers were worked out: the values in a Waves preset aren't labelled, so the positions came from comparing all 993 factory presets (value ranges, defaults, averages per category, and names like "Chipmunk" = +12 pitch / +12 formant). The decoded note tables were checked against preset names.
  - **Overrides:** `Content/waves_map.txt` can add or correct exact values (value position → Aurora Vox parameter). `tools/xps_inspect.py` lists the values of a set of .xps files side by side.
  - **Don't share them:** Waves' presets are theirs, so don't ship them with the plugin.

## Files
- `src/AuroraVox.cpp`: the plugin: settings, presets, modulation and visualizers.
- `src/VoxEngine.h`: the DSP: YIN pitch tracker, note mapper, pitch shifters, oscillators, vocoder.
- `src/Presets.h`: the factory presets and the .xps reader (exact OVox / Vocal Bender / Harmony mapping).
- `src/Inflate.h`: a small zlib decoder for the note tables inside .xps files.
- `src/Effects.h`: chorus, delay, reverb and limiter, shared with the other ECHOSCAPE plugins.
- `skins/`: the touch UI. It's drawn by `skin/build_skins.py` (fonts: Montserrat, SIL OFL). `skin/basic/` is a fallback with only the generated pages.
- `tests/render_test.cpp`: renders a synthetic singing voice through every factory preset, checking level, pitch-tracking accuracy, NaNs and CPU.
- `tools/xps_inspect.py`: helps fill in `waves_map.txt`.

## Tested
- The SDK host simulator passes cleanly at several seeds, block sizes and sample rates.
- **render_test:** all 22 factory presets render cleanly. On the synthetic test voice, the pitch was within a third of a semitone 100% of the time, and outputs were within about −13 to +2 dB of the input.
- **CPU:** 1.4–3.7% of one desktop core at 44.1 kHz. I haven't measured it on an MPC; it'll be several times higher there.
- **Waves presets:** all 993 of your OVox, Vocal Bender and Waves Harmony presets load (about 0.1 s on a desktop) and render without NaNs. With the synthetic voice, the median level is −0.7 dB against the input, and 80% are within −10 to +4 dB.

## If the custom pages don't load
The AURORA and BLEND pages use the XY pad and film-strip knobs. If the plugin shows no pages, replace `skins/` with the contents of `skin/basic/` and rebuild.
