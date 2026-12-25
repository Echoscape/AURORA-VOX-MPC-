#!/usr/bin/env python3
"""xps_inspect.py - lists the values inside Waves .xps preset files side by side.

    python3 tools/xps_inspect.py <folder with .xps files> [--plugin OVox] [--csv out.csv]

Each column is one value index, each row one preset. Indexes whose value changes between
presets that you know differ in one setting (e.g. two presets that differ only in Tune) are the
ones to put in Content/waves_map.txt.
"""
import argparse, csv, os, re, sys


def presets(path):
    t = open(path, encoding="utf-8", errors="replace").read()
    for m in re.finditer(r'<Preset\s[^>]*Name="([^"]*)"(.*?)</Preset>', t, re.S):
        body = m.group(2)
        plug = re.search(r"<PluginName>(.*?)</PluginName>", body, re.S)
        vals = re.search(r"<Parameters[^>]*>(.*?)</Parameters>", body, re.S)
        yield m.group(1), (plug.group(1).strip() if plug else ""), (vals.group(1).split() if vals else [])


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("folder")
    ap.add_argument("--plugin", default="")
    ap.add_argument("--csv")
    a = ap.parse_args()
    rows = []
    for dp, _, fs in os.walk(a.folder):
        for f in sorted(fs):
            if f.lower().endswith(".xps"):
                for name, plug, vals in presets(os.path.join(dp, f)):
                    if a.plugin.lower() in plug.lower():
                        rows.append([os.path.relpath(os.path.join(dp, f), a.folder), name, plug] + vals)
    if not rows:
        sys.exit("no presets found")
    width = max(len(r) for r in rows) - 3
    header = ["file", "preset", "plugin"] + ["v%d" % i for i in range(width)]
    if a.csv:
        with open(a.csv, "w", newline="") as fh:
            csv.writer(fh).writerows([header] + rows)
        print("wrote", a.csv, len(rows), "presets,", width, "values")
    # indexes that vary
    varying = [i for i in range(width) if len({r[3 + i] for r in rows if 3 + i < len(r)}) > 1]
    print("%d presets, %d values each, %d values that differ between presets:" % (len(rows), width, len(varying)))
    print(" ".join("v%d" % i for i in varying))


if __name__ == "__main__":
    main()
