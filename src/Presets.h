// Aurora Vox - factory presets and the Waves (.xps) preset reader for OVox, Vocal Bender and
// Waves Harmony.
//
// A preset here is a list of (parameter name, plain value) pairs applied on top of the
// "Init" settings, so presets only list what they change, plus an optional note map.
//
// Waves presets are read in three layers:
//   1. exact values from the preset's parameter list (levels, tune, formant, pans, unison,
//      noise, focus, speed, glide, gate, tone ... - see exactSettings) and its note table
//      (the exact chord voicing for every input note, played as Aurora Vox's "Note Map");
//   2. effects / movement the values don't carry, from the effect slots and the preset name;
//   3. optional user overrides from Content/waves_map.txt.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <memory>
#include <string>
#include <sys/stat.h>
#include <tuple>
#include <utility>
#include <vector>
#include "Inflate.h"

namespace av
{
using Setting = std::pair<std::string, float>;
using SettingList = std::vector<Setting>;

struct Preset
{
    std::string name;
    SettingList settings;
    std::vector<int8_t> noteMap;      // empty, or 128 input notes x 8 output notes (-1 = none)
};

struct Bank
{
    std::string name;
    std::vector<Preset> presets;
};

// ----------------------------------------------------------------------------- factory bank
inline Bank factoryBank()
{
    Bank b;
    b.name = "ECHOSCAPE Factory";
    auto add = [&] (const char* n, SettingList s) { b.presets.push_back ({ n, std::move (s) }); };

    add ("Init Vocoder", {});
    add ("Nurture Choir", { { "A Carrier", 1 }, { "A Harmony", 11 }, { "A Voices", 4 }, { "A Spread", 80 }, { "A Vocode", 60 },
                            { "B Carrier", 0 }, { "B Harmony", 6 }, { "B Voices", 3 }, { "B Shape", 20 }, { "B Unison", 3 }, { "B Detune", 18 },
                            { "B Level", -10 }, { "Voice Level", -6 }, { "Reverb", 45 }, { "Reverb Size", 80 }, { "Chorus", 25 }, { "Tone", 15 } });
    add ("Hyperpop Robot", { { "Correction", 2 }, { "Correct Speed", 1 }, { "A Shape", 10 }, { "A Unison", 3 }, { "A Detune", 22 }, { "A Focus", 70 },
                             { "B Carrier", 1 }, { "B Harmony", 1 }, { "B Voices", 2 }, { "B Tune", 12 }, { "B Formant", 4 }, { "B Level", -8 },
                             { "Voice Level", -4 }, { "Drive", 20 }, { "Chorus", 30 }, { "Delay", 15 }, { "Tone", 25 } });
    add ("PlugnB Stack", { { "Scale", 2 }, { "A Carrier", 1 }, { "A Harmony", 8 }, { "A Voices", 4 }, { "A Spread", 70 }, { "A Vocode", 0 },
                           { "B On", 0 }, { "Correction", 1 }, { "Delay", 25 }, { "Delay Time", 14 }, { "Reverb", 30 }, { "Voice Level", -3 } });
    add ("Talkbox Funk", { { "A Shape", 62 }, { "A Focus", 100 }, { "A Speed", 12 }, { "A Noise", 2 }, { "A Glide", 15 }, { "B On", 0 },
                           { "Voice Level", -60 }, { "Sibilance", 40 }, { "Drive", 15 } });
    add ("Daft Classic", { { "Note Source", 1 }, { "Correction", 2 }, { "A Shape", 0 }, { "A Unison", 2 }, { "A Detune", 8 }, { "A Focus", 55 },
                           { "B On", 0 }, { "Voice Level", -60 }, { "Chorus", 35 }, { "Sibilance", 25 } });
    add ("K-Pop Doubles", { { "A Carrier", 1 }, { "A Harmony", 0 }, { "A Voices", 2 }, { "A Detune", 14 }, { "A Spread", 100 }, { "A Vocode", 0 },
                            { "B Carrier", 1 }, { "B Harmony", 1 }, { "B Voices", 2 }, { "B Tune", 0 }, { "B Spread", 60 }, { "B Vocode", 80 }, { "B Formant", 2 }, { "B Level", -9 },
                            { "Correction", 1 }, { "Reverb", 20 }, { "Tone", 20 } });
    add ("Slushwave Haze", { { "A Carrier", 1 }, { "A Formant", -4 }, { "A Tune", -2 }, { "A Vocode", 100 }, { "A Voices", 2 }, { "A Harmony", 0 }, { "A Detune", 25 },
                             { "B Shape", 30 }, { "B Unison", 3 }, { "B Detune", 30 }, { "B Tune", -12 }, { "B Level", -12 },
                             { "Voice Level", -60 }, { "Chorus", 60 }, { "Reverb", 60 }, { "Reverb Size", 95 }, { "Tone", -35 } });
    add ("Chipmunk Bender", { { "A Carrier", 1 }, { "A Tune", 7 }, { "A Formant", 6 }, { "A Vocode", 100 }, { "B On", 0 }, { "Voice Level", -60 },
                              { "Dial 1 Target", 2 }, { "Dial 1 Source", 1 }, { "Dial 1 Depth", 25 }, { "LFO 1 Rate", 5 } });
    add ("Deep Adlib", { { "A Carrier", 1 }, { "A Tune", -12 }, { "A Formant", -5 }, { "A Vocode", 100 }, { "B Carrier", 1 }, { "B Tune", -7 }, { "B Formant", -3 },
                         { "B Vocode", 100 }, { "B Level", -8 }, { "Voice Level", -60 }, { "Delay", 20 }, { "Delay Time", 4 } });
    add ("Broken Bot", { { "Correction", 2 }, { "A Shape", 85 }, { "A Focus", 80 }, { "B On", 0 }, { "Drive", 45 }, { "Voice Level", -60 },
                         { "Dial 1 Target", 11 }, { "Dial 1 Source", 2 }, { "Dial 1 Depth", 60 }, { "LFO 2 Shape", 5 }, { "LFO 2 Rate", 6 },
                         { "Dial 2 Target", 12 }, { "Dial 2 Source", 1 }, { "Dial 2 Depth", -40 }, { "LFO 1 Rate", 4 } });
    add ("Whisper Ghost", { { "A Carrier", 2 }, { "A Speed", 20 }, { "A Formant", 3 }, { "B Carrier", 1 }, { "B Tune", 12 }, { "B Vocode", 100 }, { "B Formant", 7 },
                            { "B Level", -14 }, { "Voice Level", -60 }, { "Reverb", 55 }, { "Reverb Size", 70 } });
    add ("Fifth Drone", { { "Note Source", 2 }, { "Drone Note", 45 }, { "A Harmony", 3 }, { "A Voices", 4 }, { "A Shape", 15 }, { "A Unison", 2 }, { "A Detune", 12 },
                          { "B On", 0 }, { "Voice Level", -60 }, { "Reverb", 35 } });
    add ("Glass Octaves", { { "A Carrier", 1 }, { "A Harmony", 1 }, { "A Voices", 3 }, { "A Vocode", 50 }, { "B Shape", 90 }, { "B Harmony", 1 }, { "B Voices", 2 },
                            { "B Tune", 12 }, { "B Level", -12 }, { "Chorus", 30 }, { "Reverb", 40 }, { "Tone", 30 } });
    add ("Future R&B Comp", { { "Scale", 3 }, { "A Carrier", 1 }, { "A Harmony", 16 }, { "A Voices", 3 }, { "A Spread", 75 }, { "A Vocode", 0 }, { "A Level", -3 },
                              { "B Shape", 40 }, { "B Harmony", 15 }, { "B Voices", 4 }, { "B Level", -15 }, { "Correction", 1 }, { "Delay", 20 }, { "Reverb", 25 } });
    add ("Chiptune Arp Vox", { { "A Shape", 75 }, { "A Glide", 1 }, { "A Focus", 75 }, { "B On", 0 }, { "Voice Level", -60 },
                               { "Dial 1 Target", 11 }, { "Dial 1 Source", 3 }, { "Dial 1 Depth", 100 }, { "Seq Rate", 6 }, { "Seq Length", 8 },
                               { "Seq Step 1", 0 }, { "Seq Step 2", 33.4f }, { "Seq Step 3", 58.4f }, { "Seq Step 4", 100 },
                               { "Seq Step 5", 58.4f }, { "Seq Step 6", 33.4f }, { "Seq Step 7", 0 }, { "Seq Step 8", -41.6f }, { "Delay", 15 }, { "Delay Time", 6 } });
    add ("8-Bit Vocoder", { { "A Shape", 100 }, { "A Unison", 1 }, { "A Speed", 8 }, { "B Shape", 50 }, { "B Tune", -12 }, { "B Level", -8 }, { "Drive", 35 },
                            { "Voice Level", -60 }, { "Correction", 2 } });
    add ("Wobble Bender", { { "A Carrier", 1 }, { "A Vocode", 100 }, { "B On", 0 }, { "Voice Level", -60 },
                            { "Dial 1 Target", 2 }, { "Dial 1 Source", 1 }, { "Dial 1 Depth", 50 }, { "LFO 1 Rate", 5 }, { "LFO 1 Shape", 1 },
                            { "Dial 2 Target", 1 }, { "Dial 2 Source", 2 }, { "Dial 2 Depth", 4 }, { "LFO 2 Rate", 6 } });
    add ("Swell Choir", { { "A Carrier", 1 }, { "A Harmony", 6 }, { "A Voices", 4 }, { "A Vocode", 40 }, { "B Harmony", 11 }, { "B Voices", 4 }, { "B Unison", 2 },
                          { "Dial 1 Target", 3 }, { "Dial 1 Source", 4 }, { "Dial 1 Depth", 100 }, { "Dial 2 Target", 8 }, { "Dial 2 Source", 4 }, { "Dial 2 Depth", 100 },
                          { "A Level", -24 }, { "B Level", -30 }, { "Ramp Time", 4 }, { "Reverb", 50 }, { "Reverb Size", 85 } });
    add ("Shimmer Lift", { { "A Carrier", 1 }, { "A Harmony", 1 }, { "A Voices", 1 }, { "A Tune", 12 }, { "A Vocode", 70 }, { "A Level", -6 }, { "Voice Level", 0 },
                           { "B On", 0 }, { "Dial 1 Target", 21 }, { "Dial 1 Source", 4 }, { "Dial 1 Depth", 70 }, { "Ramp Time", 8 }, { "Ramp Shape", 0 },
                           { "Reverb", 40 }, { "Reverb Size", 95 }, { "Tone", 25 } });
    add ("Gated Stutter Choir", { { "A Carrier", 1 }, { "A Harmony", 6 }, { "A Voices", 3 }, { "B On", 0 },
                                  { "Dial 1 Target", 3 }, { "Dial 1 Source", 2 }, { "Dial 1 Depth", -100 }, { "LFO 2 Shape", 4 }, { "LFO 2 Rate", 6 }, { "Reverb", 25 } });
    add ("Ocean Formant Sweep", { { "A Carrier", 3 }, { "A Shape", 35 }, { "A Vocode", 100 }, { "B On", 0 }, { "Voice Level", -12 },
                                  { "Dial 1 Target", 12 }, { "Dial 1 Source", 1 }, { "Dial 1 Depth", 60 }, { "LFO 1 Rate", 1 }, { "LFO 1 Shape", 0 },
                                  { "Chorus", 40 }, { "Reverb", 45 } });
    return b;
}

// ----------------------------------------------------------------------------- Waves .xps
// Real layout (checked against the OVox, Vocal Bender and Waves Harmony factory presets):
//   <PresetXMLTree><Preset Name=".."><PresetHeader><PluginName>..</PluginName>..</PresetHeader>
//   <PresetData><Parameters Type="RealWorld">v0 v1 ...</Parameters>
//   <PluginSpecificXMLData> effect slots, each holding a nested Waves preset in CDATA </...>
//   <PluginSpecific TagName="Chord table" DataType="CompressedBase64"> zlib data:
//      128 input notes x 8 voices x (int32 note, int32 velocity), note -1 = unused.
struct WavesPreset
{
    std::string name, plugin, context;     // context: "/Folder/Sub" relative to the scan root
    std::vector<float> values;             // NaN = "*"
    std::vector<std::string> fx;           // effect slot plug-in names (OVox)
    std::vector<int8_t> noteMap;           // 1024 entries or empty
};

inline std::string lowerStr (std::string s) { for (auto& c : s) c = (char) std::tolower ((unsigned char) c); return s; }

inline std::string tagText (const std::string& t, size_t from, size_t to, const char* tag)
{
    const std::string open = std::string ("<") + tag;
    size_t a = t.find (open, from);
    while (a != std::string::npos && a < to && std::isalnum ((unsigned char) t[a + open.size()])) a = t.find (open, a + 1);
    if (a == std::string::npos || a >= to) return {};
    a = t.find ('>', a);
    if (a == std::string::npos || a >= to || t[a - 1] == '/') return {};
    const size_t b = t.find (std::string ("</") + tag, a);
    if (b == std::string::npos || b > to) return {};
    return t.substr (a + 1, b - a - 1);
}

inline std::string attrOf (const std::string& t, size_t tagStart, const char* name)
{
    const size_t e = t.find ('>', tagStart);
    const std::string key = std::string (name) + "=\"";
    const size_t a = t.find (key, tagStart);
    if (a == std::string::npos || a > e) return {};
    const size_t b = t.find ('"', a + key.size());
    std::string v = t.substr (a + key.size(), b - a - key.size());
    for (auto [from, to] : { std::pair<const char*, const char*> { "&amp;", "&" }, { "&lt;", "<" }, { "&gt;", ">" }, { "&quot;", "\"" }, { "&apos;", "'" } })
        for (size_t p; (p = v.find (from)) != std::string::npos;) v.replace (p, std::strlen (from), to);
    return v;
}

inline std::vector<int8_t> decodeChordTable (const std::string& b64)
{
    std::vector<int8_t> map;
    const auto raw = inflate::base64 (b64);
    std::vector<uint8_t> z;
    if (raw.empty() || ! inflate::zlib (raw.data(), raw.size(), z) || z.size() < 8192) return map;
    map.assign (1024, -1);
    for (int i = 0; i < 1024; ++i)
    {
        int32_t note;
        std::memcpy (&note, z.data() + (size_t) i * 8, 4);
        map[(size_t) i] = (note >= 0 && note < 128) ? (int8_t) note : (int8_t) -1;
    }
    return map;
}

inline void parseXps (const std::string& path, const std::string& context, std::vector<WavesPreset>& out)
{
    FILE* f = std::fopen (path.c_str(), "rb");
    if (! f) return;
    std::string t;
    char buf[65536];
    size_t n;
    while ((n = std::fread (buf, 1, sizeof buf, f)) > 0 && t.size() < (16u << 20)) t.append (buf, n);
    std::fclose (f);
    size_t pos = 0;
    while (true)
    {
        const size_t s = t.find ("<Preset ", pos);
        if (s == std::string::npos) break;
        size_t e = t.find ("</PresetData>", s);
        if (e == std::string::npos) e = t.size();
        WavesPreset p;
        p.name = attrOf (t, s, "Name");
        p.plugin = tagText (t, s, e, "PluginName");
        p.context = context;
        // effect slots: plug-in names, then skip the whole slot area (it holds nested presets)
        size_t body = s;
        const size_t sx = t.find ("<PluginSpecificXMLData>", s);
        size_t sxEnd = sx;
        if (sx != std::string::npos && sx < e)
        {
            sxEnd = t.find ("</PluginSpecificXMLData>", sx);
            if (sxEnd == std::string::npos) sxEnd = e;
            for (size_t q = sx; (q = t.find ("<plugin_name>", q)) != std::string::npos && q < sxEnd; ++q)
            {
                const size_t qe = t.find ("</plugin_name>", q);
                if (qe == std::string::npos || qe > sxEnd) break;
                p.fx.push_back (t.substr (q + 13, qe - q - 13));
            }
            e = t.find ("</PresetData>", sxEnd);
            if (e == std::string::npos) e = t.size();
        }
        const std::string vals = tagText (t, body, sx != std::string::npos && sx < e ? sx : e, "Parameters");
        const char* c = vals.c_str();
        while (*c)
        {
            while (*c == ' ' || *c == '\n' || *c == '\r' || *c == '\t') ++c;
            if (! *c) break;
            if (*c == '*') { p.values.push_back (std::nanf ("")); ++c; continue; }
            char* end = nullptr;
            const float v = std::strtof (c, &end);
            if (end == c) { while (*c && *c != ' ') ++c; p.values.push_back (std::nanf ("")); continue; }
            p.values.push_back (v);
            c = end;
        }
        // note table
        const size_t ct = t.find ("TagName=\"Chord table\"", sxEnd);
        if (ct != std::string::npos && ct < e)
        {
            const size_t a = t.find ("<![CDATA[", ct), b = a == std::string::npos ? a : t.find ("]]>", a);
            if (a != std::string::npos && b != std::string::npos && b < e) p.noteMap = decodeChordTable (t.substr (a + 9, b - a - 9));
        }
        if (p.name.empty()) p.name = "Preset " + std::to_string (out.size() + 1);
        if (! p.plugin.empty()) out.push_back (std::move (p));
        const size_t pe = t.find ("</Preset>", e);
        pos = pe == std::string::npos ? t.size() : pe + 1;
        // a nested preset inside the slot area would have been skipped with it
    }
}

inline void findXps (const std::string& dir, const std::string& context, std::vector<std::pair<std::string, std::string>>& files, int depth = 0)
{
    if (depth > 6) return;
    DIR* d = opendir (dir.c_str());
    if (! d) return;
    std::vector<std::string> names;
    while (dirent* e = readdir (d)) { const std::string nm = e->d_name; if (! nm.empty() && nm[0] != '.') names.push_back (nm); }
    closedir (d);
    std::sort (names.begin(), names.end());
    for (const auto& nm : names)
    {
        const std::string full = dir + "/" + nm;
        struct stat st {};
        if (stat (full.c_str(), &st) != 0) continue;
        if (S_ISDIR (st.st_mode)) findXps (full, context + "/" + nm, files, depth + 1);
        else if (nm.size() > 4 && lowerStr (nm.substr (nm.size() - 4)) == ".xps") files.push_back ({ full, context });
    }
}

// --- optional user overrides (Content/waves_map.txt)
struct MapEntry { std::string plugin; int index; std::string param; float scale, offset; };

inline std::vector<MapEntry> loadMap (const std::string& path)
{
    std::vector<MapEntry> m;
    FILE* f = std::fopen (path.c_str(), "r");
    if (! f) return m;
    char line[512];
    std::string section;
    while (std::fgets (line, sizeof line, f))
    {
        std::string s = line;
        if (auto h = s.find ('#'); h != std::string::npos) s.resize (h);
        while (! s.empty() && std::isspace ((unsigned char) s.back())) s.pop_back();
        size_t a = 0; while (a < s.size() && std::isspace ((unsigned char) s[a])) ++a;
        s = s.substr (a);
        if (s.empty()) continue;
        if (s.front() == '[') { section = lowerStr (s.substr (1, s.find (']') - 1)); continue; }
        char* end = nullptr;
        MapEntry e;
        e.plugin = section;
        e.index = (int) std::strtol (s.c_str(), &end, 10);
        e.scale = std::strtof (end, &end);
        e.offset = std::strtof (end, &end);
        std::string rest = end;
        size_t b = 0; while (b < rest.size() && std::isspace ((unsigned char) rest[b])) ++b;
        e.param = rest.substr (b);
        if (! e.param.empty()) m.push_back (e);
    }
    std::fclose (f);
    return m;
}

inline bool has (const std::string& s, std::initializer_list<const char*> keys)
{
    for (auto k : keys) if (s.find (k) != std::string::npos) return true;
    return false;
}

enum class WavesKind { OVox, Bender, Harmony, Other };
inline WavesKind kindOf (const std::string& plugin)
{
    const std::string p = lowerStr (plugin);
    if (has (p, { "ovox" })) return WavesKind::OVox;
    if (has (p, { "bender", "blender" })) return WavesKind::Bender;
    if (has (p, { "harmony" })) return WavesKind::Harmony;
    return WavesKind::Other;
}

inline float clampf (float v, float lo, float hi) { return std::max (lo, std::min (hi, v)); }
inline float dbToLin (float db) { return db <= -60.0f ? 0.0f : std::pow (10.0f, db / 20.0f); }
inline float linToDb (float g) { return g <= 0.001f ? -60.0f : 20.0f * std::log10 (g); }

// most notes any input note maps to (the table's voice count)
inline int mapVoices (const std::vector<int8_t>& m)
{
    int best = 0;
    for (int n = 0; n < 128 && ! m.empty(); ++n)
    {
        int c = 0;
        for (int v = 0; v < 8; ++v) c += m[(size_t) (n * 8 + v)] >= 0;
        best = std::max (best, c);
    }
    return best;
}

// Layer 1: exact values. Index numbers were worked out from the factory presets (value ranges,
// defaults, category averages and preset names); see README "How the Waves presets are read".
inline SettingList exactSettings (const WavesPreset& w, std::vector<int8_t>& mapOut)
{
    SettingList s;
    const auto& v = w.values;
    auto at = [&] (int i, float def) { return (i >= 0 && i < (int) v.size() && ! std::isnan (v[(size_t) i])) ? v[(size_t) i] : def; };
    const std::string ctx = lowerStr (w.context), nm = lowerStr (w.name);
    mapOut = w.noteMap;
    int mv = mapVoices (mapOut);
    bool haveMap = mv > 0;
    if (! haveMap) mapOut.clear();
    auto useMap = [&] (const char* eng)
    {
        if (! haveMap) return;
        s.push_back ({ std::string (eng) + " Harmony", 18 });       // Note Map
        s.push_back ({ std::string (eng) + " Voices", (float) std::min (8, mv) });
    };

    switch (kindOf (w.plugin))
    {
        case WavesKind::OVox:
        {
            const float ovoxDb = at (0, 0), synthDb = at (6, -60);
            float gO = dbToLin (ovoxDb), gS = dbToLin (synthDb);
            // both outputs down at -inf: the preset brings them up with its modulators (stutter
            // gates, envelopes), which aren't translated - open the vocoder path instead
            if (gO + gS <= 0.0f) gO = dbToLin (-3.0f);
            const float vocode = gO / (gO + gS);
            const float busDb = linToDb (std::max (gO, gS));
            const bool voiceCarrier = has (ctx, { "doubler", "vocal comping", "comping" }) || has (nm, { "doubl", "comp" });
            s.push_back ({ "Voice Level", clampf (at (2, -60), -60, 6) });
            s.push_back ({ "Sibilance", clampf ((at (3, -15) + 45.0f) / 45.0f * 60.0f, 0, 100) });
            s.push_back ({ "Output", clampf (at (5, 0), -24, 12) });
            s.push_back ({ "Gate", clampf (at (157, -60), -80, -20) });
            s.push_back ({ "Tone", clampf (at (122, 0) / 30.0f * 100.0f, -100, 100) });
            s.push_back ({ "Scale", haveMap ? 0.0f : 1.0f });
            const float glide = at (99, 0) > 0.5f ? clampf (at (100, 99.5f), 1, 1000) : 2.0f;
            const float global = at (91, 0);
            for (int e = 0; e < 2; ++e)
            {
                const std::string P = e == 0 ? "A " : "B ";
                s.push_back ({ P + "On", at (9 + e, e == 0 ? 1 : 0) > 0.5f ? 1.0f : 0.0f });
                s.push_back ({ P + "Carrier", voiceCarrier ? 1.0f : 0.0f });
                s.push_back ({ P + "Vocode", voiceCarrier ? 100.0f : vocode * 100.0f });
                s.push_back ({ P + "Level", clampf (at (11 + e, e == 0 ? 10 : 5) - 10.0f + busDb, -60, 6) });
                s.push_back ({ P + "Pan", clampf (at (17 + e, 0) / 45.0f * 100.0f, -100, 100) });
                s.push_back ({ P + "Tune", clampf (std::round (at (21 + e, 0) + global), -24, 24) });
                s.push_back ({ P + "Formant", at (171 + e, 1) > 0.5f ? clampf (at (165 + e, 0), -12, 12) : 0.0f });
                s.push_back ({ P + "Shape", clampf (at (31 + e, 20), 0, 100) });
                s.push_back ({ P + "Unison", clampf (at (49 + e, 1), 1, 3) });
                s.push_back ({ P + "Detune", clampf (at (51 + e, 16), 0, 100) });
                s.push_back ({ P + "Noise", clampf (dbToLin (at (57 + e, -60)) * 100.0f, 0, 100) });
                s.push_back ({ P + "Focus", clampf (std::log10 (std::max (0.1f, at (146 + e, 1.45f)) / 0.1f) * 50.0f, 0, 100) });
                s.push_back ({ P + "Speed", clampf (at (161 + e, 1.5f), 2, 400) });
                s.push_back ({ P + "Glide", glide });
                s.push_back ({ P + "Spread", 60 });
                useMap (P.substr (0, 1).c_str());
            }
            // effect slots
            for (const auto& f : w.fx)
            {
                const std::string fl = lowerStr (f);
                if (has (fl, { "distortion", "dynamixdist" })) s.push_back ({ "Drive", 30 });
                else if (has (fl, { "chorus" })) s.push_back ({ "Chorus", 35 });
                else if (has (fl, { "delay" })) s.insert (s.end(), { { "Delay", 28 }, { "Delay Time", 14 } });
                else if (has (fl, { "verb" })) s.insert (s.end(), { { "Reverb", 32 }, { "Reverb Size", 65 } });
                else if (has (fl, { "auto pan" })) s.insert (s.end(), { { "Dial 6 Target", 22 }, { "Dial 6 Source", 2 }, { "Dial 6 Depth", 60 } });
            }
            break;
        }
        case WavesKind::Bender:
        {
            const float mix = clampf (at (1456, 100), 0, 100) / 100.0f;
            const float pitch = at (1372, 0) / 100.0f, formant = at (1373, 0) / 100.0f;
            const float semis = std::round (pitch);
            s.insert (s.end(), { { "A On", 1 }, { "A Carrier", 1 }, { "A Vocode", 100 }, { "A Voices", 1 }, { "A Harmony", 0 }, { "B On", 0 },
                                 { "A Tune", clampf (semis, -24, 24) }, { "A Fine", clampf ((pitch - semis) * 100.0f, -100, 100) },
                                 { "A Formant", clampf (formant, -12, 12) }, { "A Level", linToDb (mix) },
                                 { "Voice Level", linToDb (1.0f - mix) }, { "Scale", 0 } });
            // modulators: (depth, type) pairs for pitch and formant; type 1 LFO, 2 step seq,
            // 3 amplitude, 4 pitch (approximate - Vocal Bender's rates aren't mapped)
            static const int srcFor[5] = { 0, 1, 3, 5, 6 };
            int dial = 1;
            for (auto [di, ti, target, scale] : { std::tuple<int, int, int, float> { 1457, 1458, 1, 0.25f }, { 1465, 1466, 2, 0.5f } })
            {
                const int type = (int) at (ti, 0);
                const float depth = at (di, 0);
                if (type >= 1 && type <= 4 && std::fabs (depth) > 0.5f)
                {
                    const std::string D = "Dial " + std::to_string (dial++);
                    s.insert (s.end(), { { D + " Target", (float) target }, { D + " Source", (float) srcFor[type] }, { D + " Depth", clampf (depth * scale, -100, 100) } });
                }
            }
            break;
        }
        case WavesKind::Harmony:
        {
            // voices: on flag (912+k), pitch cents (948+k), formant cents (957+k), level dB (966+k),
            // pan (975+k). With a chord table the table gives the notes (auto harmony); with an
            // empty table the voices are doubles / fixed intervals from the input note.
            float formSum = 0, panMax = 0, detSum = 0;
            int nOn = 0;
            int8_t fixedSemis[8];
            int nFixed = 0;
            for (int k = 0; k < 8; ++k)
            {
                if (at (912 + k, k < 3 ? 1 : 0) < 0.5f || at (966 + k, 0) <= -59.5f) continue;
                ++nOn;
                formSum += at (957 + k, 0);
                panMax = std::max (panMax, std::fabs (at (975 + k, 0)));
                const float c = at (948 + k, 0);
                const float semis = std::round (c / 100.0f);
                detSum += std::fabs (c - semis * 100.0f);
                fixedSemis[nFixed++] = (int8_t) clampf (semis, -36, 36);
            }
            if (! haveMap && nFixed > 0)
            {
                mapOut.assign (1024, -1);
                for (int note = 0; note < 128; ++note)
                    for (int k = 0; k < nFixed; ++k)
                    {
                        const int o = note + fixedSemis[k];
                        mapOut[(size_t) (note * 8 + k)] = (int8_t) (o >= 0 && o < 128 ? o : -1);
                    }
                mv = nFixed;
                haveMap = true;
            }
            const float n = (float) std::max (1, nOn);
            if (detSum / n < 4.0f && nFixed > 1) detSum = 12.0f * n;      // doubles: a little detune so they don't phase
            s.insert (s.end(), { { "A On", 1 }, { "A Carrier", 1 }, { "A Vocode", 100 }, { "B On", 0 }, { "Scale", 0 },
                                 { "Voice Level", clampf (at (869, 0), -60, 6) }, { "A Level", clampf (at (870, -6), -60, 6) },
                                 { "A Formant", clampf ((formSum / n + at (866, 0)) / 100.0f, -12, 12) },
                                 { "A Tune", clampf (std::round (at (865, 0) / 100.0f), -24, 24) },
                                 { "A Spread", clampf (panMax, 0, 100) }, { "A Detune", clampf (detSum / n, 0, 100) },
                                 { "A Glide", 20 } });
            if (haveMap) useMap ("A");
            else s.insert (s.end(), { { "A Harmony", 6 }, { "A Voices", (float) std::max (1, nOn) } });
            break;
        }
        default: break;
    }
    return s;
}

// Layer 2: effects and movement suggested by the preset's folder and name (things the exact
// values above don't carry, e.g. Vocal Bender / Harmony effects).
inline SettingList flavour (const WavesPreset& w)
{
    SettingList s;
    const std::string all = lowerStr (w.context) + " " + lowerStr (w.name);
    const bool ovox = kindOf (w.plugin) == WavesKind::OVox;     // OVox effects come from its slots
    if (! ovox)
    {
        if (has (all, { "space", "verb", "hall", "dream", "ambient", "huge" })) s.insert (s.end(), { { "Reverb", 40 }, { "Reverb Size", 80 } });
        if (has (all, { "delay", "echo" }))                                 s.insert (s.end(), { { "Delay", 30 }, { "Delay Time", 14 } });
        if (has (all, { "dist", "crush", "dirt", "grit", "lofi", "lo-fi", "radio", "broken", "tape" })) s.push_back ({ "Drive", 35 });
        if (has (all, { "chorus", "wide", "ensemble" }))                    s.push_back ({ "Chorus", 25 });
    }
    if (has (all, { "wobble", "vibrato", "wow", "drunk", "siren" }) && kindOf (w.plugin) != WavesKind::Bender)
        s.insert (s.end(), { { "Dial 5 Target", 2 }, { "Dial 5 Source", 1 }, { "Dial 5 Depth", 35 }, { "LFO 1 Rate", 5 } });
    return s;
}

struct WavesLoad
{
    std::vector<Bank> banks;
    int presets = 0, files = 0, maps = 0, overrides = 0;
};

// Reads every .xps under the given folders. Banks: one per plug-in category folder
// (e.g. "OVox / Vocoding", "Harmony / Artists"); deeper folders (artists) prefix the preset name.
inline WavesLoad loadWaves (const std::vector<std::string>& roots, const std::string& mapPath, size_t maxBanks, size_t maxPerBank)
{
    WavesLoad r;
    const auto map = loadMap (mapPath);
    std::vector<std::pair<std::string, std::string>> files;
    for (const auto& root : roots) findXps (root, "", files);
    r.files = (int) files.size();
    struct Group { std::string key; std::vector<std::pair<std::string, WavesPreset>> items; };
    std::vector<Group> groups;
    for (const auto& [path, ctx] : files)
    {
        std::vector<WavesPreset> ps;
        parseXps (path, ctx, ps);
        // context "/Plugin Folder/Category/Artist" -> group "Category", prefix "Artist"
        std::vector<std::string> parts;
        for (size_t a = 1, b; a <= ctx.size(); a = b + 1) { b = ctx.find ('/', a); if (b == std::string::npos) b = ctx.size(); if (b > a) parts.push_back (ctx.substr (a, b - a)); }
        for (auto& p : ps)
        {
            if (kindOf (p.plugin) == WavesKind::Other) continue;
            const char* shortName = kindOf (p.plugin) == WavesKind::OVox ? "OVox" : kindOf (p.plugin) == WavesKind::Bender ? "Vocal Bender" : "Harmony";
            std::string cat = parts.size() >= 2 ? parts[1] : "Presets";
            std::string prefix;
            for (size_t i = 2; i < parts.size(); ++i) prefix += (prefix.empty() ? "" : " ") + parts[i];
            const std::string key = std::string (shortName) + " / " + cat;
            auto it = std::find_if (groups.begin(), groups.end(), [&] (const Group& g) { return g.key == key; });
            if (it == groups.end()) { groups.push_back ({ key, {} }); it = groups.end() - 1; }
            it->items.push_back ({ prefix.empty() ? p.name : prefix + ": " + p.name, std::move (p) });
        }
    }
    for (auto& g : groups)
    {
        if (r.banks.size() >= maxBanks) break;
        Bank b;
        b.name = g.key;
        for (auto& [label, w] : g.items)
        {
            if (b.presets.size() >= maxPerBank) break;
            std::vector<int8_t> nmap;
            Preset p { label, exactSettings (w, nmap), {} };
            const SettingList fl = flavour (w);
            p.settings.insert (p.settings.end(), fl.begin(), fl.end());
            if (nmap.size() == 1024) { p.noteMap = std::move (nmap); ++r.maps; }
            const std::string pl = lowerStr (w.plugin);
            for (const auto& e : map)
                if (! e.plugin.empty() && pl.find (e.plugin) != std::string::npos && e.index >= 0 && e.index < (int) w.values.size()
                    && ! std::isnan (w.values[(size_t) e.index]))
                {
                    p.settings.push_back ({ e.param, w.values[(size_t) e.index] * e.scale + e.offset });
                    ++r.overrides;
                }
            b.presets.push_back (std::move (p));
            ++r.presets;
        }
        r.banks.push_back (std::move (b));
    }
    return r;
}
} // namespace av
