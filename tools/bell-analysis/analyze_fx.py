"""Measure noise-like train sounds: octave-band balance, tonal peaks, loudness modulation, and
the spacing and decay of hits. Used to fit src/extra_fx.h and to check its renders.
Usage: python analyze_fx.py [--from S] [--to S] file ...
"""
import argparse
import numpy as np
import soundfile as sf
from scipy import signal

BANDS = [63, 125, 250, 500, 1000, 2000, 4000, 8000]

def load(path, a, b):
    with sf.SoundFile(path) as f:
        sr = f.samplerate
        f.seek(min(int(a * sr), max(0, f.frames - 1)))
        x = f.read(int((b - a) * sr), always_2d=True).mean(axis=1)
    g = np.gcd(sr, 22050)
    return signal.resample_poly(x, 22050 // g, sr // g), 22050

def bands(x, sr):
    f, p = signal.welch(x, sr, nperseg=4096)
    e = np.array([p[(f >= c / 2 ** .5) & (f < c * 2 ** .5)].sum() for c in BANDS]) + 1e-20
    return 10 * np.log10(e / e.sum()), f, p

def report(path, a, b):
    x, sr = load(path, a, b)
    print(f"\n== {path.split(chr(92))[-1]}  {a:g}-{a + len(x) / sr:.1f} s")
    db, f, p = bands(x, sr)
    print("  octaves dB: " + "  ".join(f"{c}:{d:.0f}" for c, d in zip(BANDS, db)))
    fl, pl = signal.welch(x, sr, nperseg=16384)
    lp = 10 * np.log10(pl + 1e-20); floor = signal.medfilt(lp, 101)
    pk, _ = signal.find_peaks(lp - floor, height=6, distance=6)
    pk = [i for i in pk if fl[i] > 25]
    pk = sorted(sorted(pk, key=lambda i: floor[i] - lp[i])[:12])
    print("  tones Hz (dB over floor): " + "  ".join(f"{fl[i]:.0f}({lp[i] - floor[i]:.0f})" for i in pk))
    hop = 110  # 5 ms envelope
    n = len(x) // hop
    hp = signal.sosfilt(signal.butter(2, 200, "high", fs=sr, output="sos"), x)
    env = np.sqrt((hp[: n * hop].reshape(n, hop) ** 2).mean(axis=1) + 1e-14)
    e0 = env / env.mean()
    print(f"  envelope: cv {e0.std():.2f}  crest(p99/median) {np.percentile(env, 99) / np.median(env):.1f}")
    fm, pm = signal.welch(e0 - 1, sr / hop, nperseg=min(1024, n))
    mk, _ = signal.find_peaks(pm); mk = sorted(mk, key=lambda i: -pm[i])[:5]
    print("  modulation Hz: " + "  ".join(f"{fm[i]:.1f}" for i in mk))
    base = signal.medfilt(env, 201)
    on, _ = signal.find_peaks(env / base, height=2.2, distance=8, prominence=1.2)
    if len(on) > 3:
        iv = np.diff(on) * hop / sr
        print(f"  hits {len(on)}  gaps s: " + " ".join(f"{v:.2f}" for v in iv[:24]))
        segs = np.array([env[i:i + 24] / env[i] for i in on if i + 24 < n])
        m = np.median(segs, axis=0)
        print("  median decay dB @10/25/50/80 ms: " + " ".join(f"{20 * np.log10(m[k]):.0f}" for k in (2, 5, 10, 16)))
        hit = np.concatenate([x[i * hop - hop:i * hop + 5 * hop] * np.hanning(6 * hop) for i in on if i * hop > hop and (i + 5) * hop < len(x)])
        k = hit.reshape(-1, 6 * hop); P = (np.abs(np.fft.rfft(k, axis=1)) ** 2).mean(axis=0); ff = np.fft.rfftfreq(6 * hop, 1 / sr)
        e = np.array([P[(ff >= c / 2 ** .5) & (ff < c * 2 ** .5)].sum() for c in BANDS]) + 1e-20
        print("  hit octaves dB: " + "  ".join(f"{c}:{10 * np.log10(v / e.sum()):.0f}" for c, v in zip(BANDS, e)))

if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--from", dest="a", type=float, default=0)
    ap.add_argument("--to", dest="b", type=float, default=40)
    ap.add_argument("files", nargs="+")
    o = ap.parse_args()
    for f in o.files:
        report(f, o.a, o.b)
