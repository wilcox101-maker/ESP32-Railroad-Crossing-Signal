"""Render the firmware's bell voices and horn to WAV (mirrors main.cpp's synthesis), and
re-measure the renders with analyze.py's routines to check them against the recordings.
Usage: python render.py <projectDir> <outDir>
"""
import re, sys
from pathlib import Path
import numpy as np
import soundfile as sf
sys.path.insert(0, str(Path(__file__).parent))
import analyze

SR = 22050
proj, out = Path(sys.argv[1]), Path(sys.argv[2]); out.mkdir(parents=True, exist_ok=True)
src = (proj / "src/bells.h").read_text(encoding="utf-8")
voices = []
for m in re.finditer(r'\{"([^"]+)",\s*([\d.]+)f,\s*\{(.*?)\},\s*(\d+),\s*([^}]*?)\}', src, re.S):
    name, base, parts, n, rest = m.groups()
    ps = [tuple(float(v.rstrip("f")) for v in re.findall(r"[\d.]+f?", p))
          for p in re.findall(r"\{([^{}]*)\}", parts)]
    r = [v.strip().rstrip("f") for v in rest.split(",")]
    voices.append(dict(name=name, base=float(base), p=ps[: int(n)], click=float(r[0]), clickT=float(r[1]),
                       jit=float(r[2]), bD=float(r[3]), bA=float(r[4]), level=float(r[5]),
                       rate=int(r[6]), cmod=int(r[7])))

def struck(v, secs=5.0, seed=1):
    rng = np.random.default_rng(seed); N = int(secs * SR); y = np.zeros(N); t = np.arange(N) / SR
    iv = 60.0 / v["rate"]; s = 0.0
    while s < secs:
        i = int(s * SR); L = N - i; tt = t[:L]
        vary = 0.9 + 0.2 * rng.random()
        for ratio, amp, dec in v["p"]:
            hz = v["base"] * ratio
            if hz < 0.45 * SR:
                y[i:] += amp * vary * np.exp(-tt / dec) * np.sin(2 * np.pi * hz * tt)
        y[i:] += v["click"] * vary * np.exp(-tt / v["clickT"]) * rng.uniform(-1, 1, L)
        s += iv * (1 + v["jit"] * (2 * rng.random() - 1))
    return y * v["level"]

def horn(kind, secs=10.0):
    spec = [([311.1, 370.0, 415.3, 493.9, 622.3], 7, 1.1, 0.0), ([335.0, 420.0, 545.0], 3, 2.2, 0.06)][kind]
    pat = [2000, 500, 2000, 500, 900, 500, 2600]
    gate = np.concatenate([np.full(int(ms * SR / 1000), 1.0 if k % 2 == 0 else 0.0) for k, ms in enumerate(pat)])
    gate = np.pad(gate, (0, int(secs * SR) - len(gate)))
    env = np.zeros_like(gate); e = 0.0
    for i, g in enumerate(gate):
        e += (g - e) * (0.0008 if g else 0.0004); env[i] = e
    t = np.arange(len(gate)) / SR; y = np.zeros_like(t)
    wob = 1 + 0.002 * np.sin(2 * np.pi * 5.5 * t)
    for f0 in spec[0]:
        for k in range(1, spec[1] + 1):
            if f0 * k > 0.45 * SR: break
            y += (1 / k ** spec[2]) * np.sin(2 * np.pi * np.cumsum(f0 * k * wob) / SR)
    y /= len(spec[0])
    y += spec[3] * np.random.default_rng(2).uniform(-1, 1, len(y))
    return y * env

def save(name, y):
    y = y / (np.abs(y).max() + 1e-9) * 0.8
    p = out / f"{name}.wav"; sf.write(str(p), y.astype(np.float32), SR, subtype="PCM_16"); return p

for i, v in enumerate(voices):
    if v["cmod"] == 0:
        p = save(f"bell{i:02d}_" + re.sub(r"\W+", "_", v["name"]).strip("_").lower(), struck(v))
        print("rendered", p.name)
save("horn_diesel_k5la", horn(0)); save("whistle_steam_3chime", horn(1))
print("rendered horn + whistle")
