"""Measure crossing-bell recordings: strike rate, spectral partials, per-partial decay.
Usage: python analyze.py <audiodir> [file ...]
"""
import sys
from pathlib import Path
import numpy as np
import soundfile as sf
from scipy import signal

def load(p):
    x, sr = sf.read(str(p), always_2d=True)
    x = x.mean(axis=1)
    if sr != 44100:
        x = signal.resample_poly(x, 44100, sr); sr = 44100
    b, a = signal.butter(4, 250 / (sr / 2), "high")  # drop traffic rumble / wind
    return signal.filtfilt(b, a, x), sr

def onsets(x, sr):
    hop = int(0.005 * sr)
    f, t, Z = signal.stft(x, sr, nperseg=1024, noverlap=1024 - hop)
    mag = np.abs(Z)
    band = (f > 400) & (f < 8000)
    flux = np.maximum(0, np.diff(np.log1p(mag[band] * 50), axis=1)).sum(axis=0)
    flux = signal.medfilt(flux, 3)
    thr = np.median(flux) + 3 * np.std(flux)
    pk, _ = signal.find_peaks(flux, height=thr, distance=int(0.06 / 0.005))
    return t[1:][pk], flux

def partials(x, sr, starts, win=0.25, n=8):
    """Average magnitude spectrum of the first `win` s after each strike; return top peaks."""
    L = int(win * sr); N = 1 << 15
    acc = np.zeros(N // 2 + 1); k = 0
    for s in starts:
        i = int(s * sr)
        seg = x[i:i + L]
        if len(seg) < L: continue
        acc += np.abs(np.fft.rfft(seg * np.hanning(L), N)); k += 1
    if not k: return [], None
    acc /= k
    f = np.fft.rfftfreq(N, 1 / sr)
    sel = (f > 300) & (f < 9000)
    db = 20 * np.log10(acc + 1e-12)
    pk, prop = signal.find_peaks(np.where(sel, db, -300), prominence=8, distance=int(40 / (f[1])))
    pk = pk[np.argsort(db[pk])[::-1][:n]]
    top = db[pk].max() if len(pk) else 0
    return sorted([(float(f[p]), float(db[p] - top)) for p in pk]), (f, db)

def decay(x, sr, starts, freq, span=1.2):
    """Time constant (s) of the envelope of a narrow band around freq after strikes."""
    bw = max(25, freq * 0.02)
    sos = signal.butter(4, [(freq - bw) / (sr / 2), (freq + bw) / (sr / 2)], "band", output="sos")
    y = np.abs(signal.hilbert(signal.sosfiltfilt(sos, x)))
    taus = []
    for s, nxt in zip(starts, list(starts[1:]) + [s + span for s in starts[-1:]]):
        i0 = int(s * sr); i1 = int(min(nxt, s + span) * sr)
        seg = y[i0:i1]
        if len(seg) < int(0.08 * sr): continue
        pk = int(np.argmax(seg[: int(0.05 * sr)]))
        e = seg[pk:]
        tt = np.arange(len(e)) / sr
        ok = e > e[0] * 0.05
        if ok.sum() < 50: continue
        slope = np.polyfit(tt[ok], np.log(e[ok] + 1e-12), 1)[0]
        if slope < 0: taus.append(-1 / slope)
    return float(np.median(taus)) if taus else None

def main():
    d = Path(sys.argv[1])
    files = [d / f for f in sys.argv[2:]] or sorted(p for p in d.iterdir() if p.suffix in (".mp3", ".ogg", ".wav", ".flac"))
    for p in files:
        x, sr = load(p)
        st, _ = onsets(x, sr)
        iv = np.diff(st)
        iv = iv[(iv > 0.05) & (iv < 3)]
        rate = 60 / np.median(iv) if len(iv) else 0
        jit = float(np.std(iv) / np.mean(iv)) if len(iv) > 2 else 0
        parts, _ = partials(x, sr, st)
        print(f"\n== {p.name}  dur {len(x)/sr:.1f}s  strikes {len(st)}  rate {rate:.0f}/min  "
              f"interval cv {jit:.2f}")
        if len(iv): print(f"   intervals (s) median {np.median(iv):.3f}  p10 {np.percentile(iv,10):.3f}  p90 {np.percentile(iv,90):.3f}")
        base = parts[0][0] if parts else 0
        for f, db in parts:
            tau = decay(x, sr, st, f)
            print(f"   {f:7.1f} Hz  ratio {f/base:5.2f}  {db:6.1f} dB  tau {tau if tau is None else round(tau,3)} s")

if __name__ == "__main__":
    main()
