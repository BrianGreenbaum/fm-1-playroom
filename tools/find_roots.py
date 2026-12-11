#!/usr/bin/env python3
"""Find each animal call's main pitch so the keys can play it in tune.

Writes sounds/animals/roots.json: {name: {"root": MIDI note or null, "voiced": share of loud frames with a clear pitch}}.
A call with too little clear pitch (a bark, a quack) gets null and plays untuned. Edit the file by hand to override."""
import json
import sys
from pathlib import Path

import numpy as np

SR = 11025


def mulaw(path):
    q = np.frombuffer(Path(path).read_bytes(), dtype=np.int8).astype(np.float32) / 127.0
    return np.sign(q) * (256.0 ** np.abs(q) - 1.0) / 255.0


def yin(frame, lo=70.0, hi=3500.0):
    n = len(frame)
    tmax = int(SR / lo)
    tmin = int(SR / hi)
    d = np.array([np.sum((frame[: n - tmax] - frame[t : t + n - tmax]) ** 2) for t in range(tmax)])
    cm = d[1:] * np.arange(1, tmax) / np.maximum(np.cumsum(d[1:]), 1e-12)
    cm = np.concatenate([[1.0], cm])
    for t in range(tmin, tmax - 1):
        if cm[t] < 0.3:
            while t + 1 < tmax and cm[t + 1] < cm[t]:
                t += 1
            a, b, c = cm[t - 1], cm[t], cm[t + 1]
            shift = 0.5 * (a - c) / (a - 2 * b + c) if (a - 2 * b + c) else 0
            return SR / (t + shift), cm[t]
    return None, 1.0


def root_of(x):
    win, hop = 1024, 256
    rms_all = [np.sqrt(np.mean(x[i : i + win] ** 2)) for i in range(0, len(x) - win, hop)]
    if not rms_all:
        return None, 0.0
    peak = max(rms_all)
    notes, weights, loud = [], [], 0
    for k, i in enumerate(range(0, len(x) - win, hop)):
        if rms_all[k] < peak * 0.25:
            continue
        loud += 1
        f, _ = yin(x[i : i + win])
        if f:
            notes.append(69 + 12 * np.log2(f / 440.0))
            weights.append(rms_all[k])
    voiced = len(notes) / max(loud, 1)
    if voiced < 0.5:
        return None, voiced
    order = np.argsort(notes)
    w = np.cumsum(np.array(weights)[order])
    median = np.array(notes)[order][np.searchsorted(w, w[-1] / 2)]
    return round(float(median), 2), voiced


def main(folder):
    folder = Path(folder)
    out = {}
    for path in sorted(folder.glob("*.mulaw")):
        root, voiced = root_of(mulaw(path))
        out[path.stem] = {"root": root, "voiced": round(voiced, 2)}
        print(f"{path.stem:14s} root {root}  voiced {voiced:.2f}")
    (folder / "roots.json").write_text(json.dumps(out, indent=1) + "\n")


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else "sounds/animals")
