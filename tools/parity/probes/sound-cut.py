#!/usr/bin/env python3
"""Read a sound probe's recording (sound-record.py): the sounds heard, and what each EV row of the probe produced.

  sound-cut.py segs build/sound-probes/NAME/retail.wav [--thr -60]        every sound above a level, with its peak and rms
  sound-cut.py segs build/sound-probes/NAME/native.raw --raw             (ours writes raw 44.1 kHz stereo S16)
  sound-cut.py cut  ROWS.txt RECORDING [--raw] T0                         one line per EV row, from the row's time

A recording of retail holds the game's loading screen and music before the probe starts (the probe's own sounds come
after the last long stretch of sound), so find the time T0 of the first EV row's sound with `segs` and pass it to `cut`.
A sound is a run of 50 ms windows above the threshold (rms, dBFS), joined across gaps of up to 0.25 s. Times in a
recording drift from the probe clock by a few tenths of a second over a minute: read `cut` with that in mind, and
match sounds by order and level (the volume ladder, the same file's length) when a row looks off.
"""
import re
import sys
import wave

import numpy as np


def load(path, raw):
    """Samples as (frames, 2) floats and the rate: a WAV from retail's PipeWire recording, or ours' raw S16 file."""
    if raw:
        return np.fromfile(path, dtype="<i2").astype(np.float32).reshape(-1, 2) / 32768, 44100
    with wave.open(str(path)) as w:
        return np.frombuffer(w.readframes(w.getnframes()), dtype="<i2").astype(np.float32).reshape(-1, 2) / 32768, w.getframerate()


def segs(path, raw, thr=-60.0, win=0.05, gap=0.25):
    d, sr = load(path, raw)
    n = int(sr * win)
    m = len(d) // n
    x = d[:m * n].reshape(m, n, 2)
    rms = 20 * np.log10(np.sqrt((x ** 2).mean(axis=(1, 2))) + 1e-9)
    peak = 20 * np.log10(np.abs(x).max(axis=(1, 2)) + 1e-9)
    on, found, i = rms > thr, [], 0
    while i < m:
        if not on[i]:
            i += 1
            continue
        last, j = i, i
        while j < m and j - last <= gap / win:
            last = j if on[j] else last
            j += 1
        found.append((i * win, (last + 1) * win, peak[i:last + 1].max(), rms[i:last + 1].max()))
        i = last + 1
    return found


def cut(rows, path, raw, t0):
    events = [(float(a), int(b)) for a, b in re.findall(r"PROBE t=([0-9.]+) EV (\d+)", open(rows).read())]
    d, sr = load(path, raw)
    win = int(sr * 0.01)
    for i, (t, k) in enumerate(events):
        a = t0 + t - events[0][0]
        b = t0 + events[i + 1][0] - events[0][0] if i + 1 < len(events) else a + 3
        seg = d[int((a - 0.05) * sr):int((b - 0.02) * sr)]
        n = len(seg) // win
        env = 20 * np.log10(np.sqrt((seg[:n * win].reshape(n, win, 2) ** 2).mean(axis=(1, 2))) + 1e-9) if n else []
        loud = np.where(np.asarray(env) > -70)[0]
        if not len(loud):
            print(f"EV{k:<4} t={t:6.2f}  silent")
            continue
        end = loud[0]
        for k2 in loud:  # the first sound only: a gap over 0.25 s starts the next row's sound
            if k2 - end > 25:
                break
            end = k2
        loud = np.asarray([loud[0], end])
        x = seg[loud[0] * win:(loud[-1] + 1) * win]
        ch = [20 * np.log10(np.sqrt((x[:, c] ** 2).mean()) + 1e-9) for c in (0, 1)]
        print(f"EV{k:<4} t={t:6.2f}  onset {loud[0] * 0.01 - 0.05:+5.2f}s  length {(loud[-1] + 1 - loud[0]) * 0.01:5.2f}s  "
              f"peak {20 * np.log10(np.abs(x).max() + 1e-9):6.1f}  L {ch[0]:6.1f}  R {ch[1]:6.1f}")


if __name__ == "__main__":
    raw = "--raw" in sys.argv
    args = [a for a in sys.argv[1:] if a != "--raw"]
    if args[:1] == ["segs"]:
        thr = float(args[args.index("--thr") + 1]) if "--thr" in args else -60.0
        for s, e, pk, r in segs(args[1], raw, thr):
            print(f"{s:8.2f} -> {e:8.2f}  length {e - s:5.2f}s  peak {pk:6.1f}  rms {r:6.1f}")
    elif args[:1] == ["cut"] and len(args) == 4:
        cut(args[1], args[2], raw, float(args[3]))
    else:
        sys.exit(__doc__)
