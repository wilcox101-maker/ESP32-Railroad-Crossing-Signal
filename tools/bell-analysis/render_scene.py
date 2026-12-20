"""Render the "train comes by" scene as the firmware plays it (src/train_fx.h), with the
US classic crossing bell under it, to a WAV for listening.
Usage: python render_scene.py <projectDir> <out.wav>
"""
import re, sys
from pathlib import Path
import numpy as np
import soundfile as sf

SR = 22050
proj, out = Path(sys.argv[1]), Path(sys.argv[2])
fx = (proj / "src/train_fx.h").read_text(encoding="utf-8")
num = lambda name: float(re.search(rf"#define {name}\s+([\d.]+)f", fx).group(1))
V, D, TP, TH, TB, PAD, C = (num(n) for n in ("SCENE_SPEED_MPS", "SCENE_OFFSET_M", "SCENE_TPASS_S",
                                              "SCENE_HORN_S", "SCENE_BELL_S", "SCENE_END_PAD_S", "SOUND_SPEED_MPS"))
horn_pat = [int(v) for v in re.search(r"SCENE_HORN\[\] = \{([^}]*)\}", fx).group(1).split(",") if int(v)]

# train axles (same layout as sceneBuildTrain)
ax, front = [], 0.0
for _ in range(2):
    for t in (-1, 1):
        for a in (-1, 0, 1): ax.append(front + 21 / 2 + t * 14 / 2 + a * 2.0)
    front += 21
for _ in range(10):
    for t in (-1, 1):
        for a in (-1, 1): ax.append(front + 16 / 2 + t * 12.4 / 2 + a * 1.73 / 2)
    front += 16
ax.sort(); length = front
T = TP + length / V + PAD + 1.0
n = int(T * SR); t = np.arange(n) / SR
x = V * (t - TP); r = np.sqrt(x * x + D * D)
pitch = C / (C + V * x / r); gain = np.maximum(0.06, D / r)
rng = np.random.default_rng(3)

# horn (K5LA) with Doppler
gate = np.zeros(n); i0 = int(TH * SR)
for k, ms in enumerate(horn_pat):
    L = int(ms * SR / 1000)
    if k % 2 == 0: gate[i0:i0 + L] = 1
    i0 += L
env = np.zeros(n); e = 0.0
for i in range(n):
    e += (gate[i] - e) * (0.0008 if gate[i] else 0.0004); env[i] = e
horn = np.zeros(n)
for f0 in (311.1, 370.0, 415.3, 493.9, 622.3):
    for k in range(1, 8):
        if f0 * k * 1.1 > 0.45 * SR: break
        horn += k ** -1.1 * np.sin(2 * np.pi * np.cumsum(f0 * k * pitch) / SR)
horn = horn / 5 * env * gain

# locomotive bell
src = (proj / "src/bells.h").read_text(encoding="utf-8")
m = re.search(r'\{"Locomotive bell \(brass\)", ([\d.]+)f,\s*\{(.*?)\},\s*(\d+)', src, re.S)
base = float(m.group(1))
parts = [tuple(float(v.rstrip("f")) for v in re.findall(r"[\d.]+f?", p)) for p in re.findall(r"\{([^{}]*)\}", m.group(2))][: int(m.group(3))]
bell = np.zeros(n); s = TB
while s < TP + 2:
    i = int(s * SR); tt = t[: n - i]; ph = np.cumsum(pitch[i:]) / SR
    for ratio, amp, dec in parts:
        bell[i:] += amp * np.exp(-tt / dec) * np.sin(2 * np.pi * base * ratio * ph)
    s += 1.0 * (0.95 + 0.1 * rng.random())
bell *= 0.55 * gain

# clicks + rumble
clicks = np.zeros(n)
for a in ax:
    i = int((TP + a / V) * SR); L = min(n - i, int(0.12 * SR)); tt = np.arange(L) / SR
    lv = 0.75 + 0.5 * rng.random()
    clicks[i:i + L] += lv * (0.9 * np.exp(-tt / 0.010) * rng.uniform(-1, 1, L) + 0.8 * np.exp(-tt / 0.035) * np.sin(2 * np.pi * 180 * tt))
near = np.where(x < 0, -x, np.where(x < length, 0, x - length))
tgt = D / np.sqrt(near ** 2 + D ** 2)
from scipy import signal
rum_lvl = signal.lfilter([0.0005], [1, -0.9995], tgt)
noise = rng.uniform(-1, 1, n)
lp2 = signal.lfilter([0.12], [1, -0.88], signal.lfilter([0.12], [1, -0.88], noise))
lp3 = signal.lfilter([0.04], [1, -0.96], lp2)
rumble = 2.2 * (lp2 - lp3) * rum_lvl

# crossing bell (US mechanical gong), active for the whole scene
m0 = re.search(r'\{"Mechanical gong \(US classic\)", ([\d.]+)f,\s*\{(.*?)\},\s*(\d+)', src, re.S)
b0 = float(m0.group(1)); p0 = [tuple(float(v.rstrip("f")) for v in re.findall(r"[\d.]+f?", p)) for p in re.findall(r"\{([^{}]*)\}", m0.group(2))][: int(m0.group(3))]
xb = np.zeros(n); s = 0.0
while s < T - 1.0:
    i = int(s * SR); tt = t[: n - i]
    for ratio, amp, dec in p0: xb[i:] += amp * np.exp(-tt / dec) * np.sin(2 * np.pi * b0 * ratio * tt)
    s += 60 / 150
xb[int((T - 1.0) * SR):] *= 0

# same weights and ducking as main.cpp; then the firmware's peak limiter, approximated
mix = 0.95 * xb * (1 - 0.5 * np.minimum(1, rum_lvl)) + 8.0 * horn + 3.0 * bell + 5.0 * (clicks + rumble)
ceil = np.percentile(np.abs(mix), 99.5); g = 1.0; rel = 1 - np.exp(-1 / (0.15 * SR)); y = np.empty_like(mix)
for i, v in enumerate(mix):
    if abs(v) * g > ceil: g = ceil / abs(v)
    y[i] = v * g; g += (1 - g) * rel
mix = y
mix = mix / np.abs(mix).max() * 0.85
sf.write(str(out), mix.astype(np.float32), SR, subtype="PCM_16")
print(f"wrote {out}  {T:.1f}s  axles {len(ax)}  train {length:.0f} m  passes {length / V:.1f}s  "
      f"Doppler {pitch.max():.3f} -> {pitch.min():.3f}")
