# Aurora Vox by ECHOSCAPE

Aurora Vox: vocal resynthesis effect with a 16-band vocoder, pitch-tracking carrier synth, key-aware harmonies and voice correction, a BLEND page of six LFO / step / time-ramp modulation dials, and a spectral-line UI. Reads Waves OVox and Vocal Bender .xps presets.

![Aurora Vox](previews/AuroraVox_AURORA.png)

| | |
|---|---|
| ![BLEND](previews/AuroraVox_BLEND.png) | ![VOX_A](previews/AuroraVox_VOX_A.png) |
| ![VOX_B](previews/AuroraVox_VOX_B.png) | ![MIX](previews/AuroraVox_MIX.png) |
| ![FX](previews/AuroraVox_FX.png) | ![KEY](previews/AuroraVox_KEY.png) |
| ![MOD](previews/AuroraVox_MOD.png) |   |

## Downloads (version 1.1.0)

- [`ECHOSCAPE-Aurora-Vox-v1.1.0-MPC-Gen1.zip`](dist/ECHOSCAPE-Aurora-Vox-v1.1.0-MPC-Gen1.zip): MPC Live, Live II, One, One+, X, X SE, Key 61/37, Force (32-bit)
- [`ECHOSCAPE-Aurora-Vox-v1.1.0-MPC-Gen2.zip`](dist/ECHOSCAPE-Aurora-Vox-v1.1.0-MPC-Gen2.zip): MPC Live III, MPC XL and later (64-bit); effects also load on the MPC Sample
- [`ECHOSCAPE-Aurora-Vox-v1.1.0-Windows-CLAP.zip`](dist/ECHOSCAPE-Aurora-Vox-v1.1.0-Windows-CLAP.zip): Windows 64-bit CLAP
- [`ECHOSCAPE-Aurora-Vox-v1.1.0-Windows-VST3.zip`](dist/ECHOSCAPE-Aurora-Vox-v1.1.0-Windows-VST3.zip): Windows 64-bit VST3

The same zips can be attached to a GitHub release.

## Install on the MPC

Needs MPC OS 3.10.1 or later with External Plugin Support turned on:
Preferences > Enhancements (Beta) > Enable Enhancements and External Plugin Support.

  1. Unzip.
  2. Copy the folder "ECHOSCAPE - VST - Aurora Vox" into a folder named "VST2 Plugins"
     at the top of your MPC's drive (internal drive, SD card or USB stick). Create the folder if needed.
  3. Restart the MPC, then load Aurora Vox as an insert effect.

Each zip also has an INSTALL.txt.

## Source

Full MPC Plugin SDK project: `src/` (engine and plugin), `skin/` (skin builder), `skins/` (built skin), `ui.json`, `plugin.json`, plus the original notes in `PLUGIN-NOTES.md`. Build with `python3 tools/build.py "plugins/Aurora Vox" --target all` from the SDK.

*Screens above are rendered with the MPC Plugin SDK previewer; XY pads and live meters are drawn by the MPC itself.*

---
ECHOSCAPE · [thumpermusic.us](https://www.thumpermusic.us) · [Bandcamp](https://thumper1.bandcamp.com/) · [Ko-fi](https://ko-fi.com/jamiestarrmusic)
