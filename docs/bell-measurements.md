# Bell measurements

Published specs (AREMA, Network Rail, the German EBO, Japanese makers' data sheets) give bell
loudness and when a bell must sound, but no pitch, overtone or strike-rate figures. The bell
voices marked MEASURED in `src/bells.h` were therefore fitted to free-licensed field recordings.
No audio from these recordings is stored in this repo or on the board; only the numbers below.

## Method (`tools/bell-analysis/`)
1. `fetch.py` downloads each recording (Freesound preview MP3 or Wikimedia Commons original).
2. `analyze.py`: high-pass at 250 Hz (traffic/wind), strike onsets from spectral flux,
   strike rate from the median onset interval, partials from the averaged spectrum of the first
   250 ms after each strike, and each partial's decay time constant from its band envelope.
3. `render.py` renders the firmware voices with the same synthesis as `main.cpp`, and
   `analyze.py` re-measures the renders. Partial levels were then corrected once for the
   250 ms window, so each render's partial levels land within about 1 dB of its recording.

## Results

| Voice | Recording (licence) | Rate /min | Partials, Hz (level dB re strongest) |
|---|---|---|---|
| Mechanical gong (US classic) | [Freesound 263395](https://freesound.org/s/263395/), scotcampbell (CC0) | 151 | 867 (-25), 953 (-12), 1414 (-15), 1906 (-9, long ring), 2435 (0), 2999 (-20); 2.1 kHz hammer transient |
| Electronic bell (US e-bell) | [Freesound 737301](https://freesound.org/s/737301/), WeenyBeany, Safetran/Siemens e-bell (CC BY 4.0) | 160, exactly regular | 600 (-2), 1069 (-11), 1587 (0), 2145 (-5), 2743 (-12) |
| Japanese electronic (kan-kan) | [Commons: Level crossing in Japan - Tokyo](https://commons.wikimedia.org/wiki/File:Level_crossing_in_Japan_-_Tokyo_-_near_Ebaramachi_Station_-_2022_Oct_24.ogg) (CC BY 4.0) | 125 | two tones 553 (-4) and 654 (-2), with 2nd and 3rd harmonics 1106 / 1309 (0) / 1658 / 1962 |
| European electronic bell (France) | [Freesound 753073](https://freesound.org/s/753073/), Sadiquecat, Albi (CC0) | 168 | 1135 (-2), 1946 (-4), 2925 (-1), 4165 (-3), 5504 (-8), 6926 (0) |
| Slow Wecker bell (Germany) | [Commons: BÜ TSB Waldkrankenhaus](https://commons.wikimedia.org/wiki/File:B%C3%9C_TSB_Waldkrankenhaus.ogg) (CC BY-SA 3.0) | 131 | 878 (-10), 1502 (-1), 2246 (-3), 3108 (0, very short), 4068 (-6) |

Also measured, not used for a voice:
- [Freesound 720564](https://freesound.org/s/720564/) "WCH E-Bell" (CC0): made in Audacity, not a field
  recording (941 + 1209 Hz, 172/min).
- [Freesound 457125](https://freesound.org/s/457125/) Toronto crossing (CC0): 156/min, strongest 1554 Hz; mixed with traffic.
- [Commons: Bue Laeutewerk zweifach](https://commons.wikimedia.org/wiki/File:Bue_Laeutewerk_zweifach.ogg)
  (CC BY-SA 3.0): a gatekeeper's mechanical signal bell, not a road warning bell.
- [Commons: Level crossing Belgium 2022](https://commons.wikimedia.org/wiki/File:Level_crossing_Belgium_2022.ogg)
  (CC0): 317/min electronic pulses, 752 + 2001 Hz. No Belgian preset uses it now.

## Not measured yet
No clean recording was found for: pneumatic bells, the UK two-tone yodel, the Russian trembler
bell or the Polish pulsed tone. Those voices are still stylised. A phone recording of any of
them (close up, little traffic) can be measured with the same scripts.

## Train horn and steam whistle
Chord notes come from train-horn.com: Nathan K5LA (D#4 F#4 G#4 B4 D#5 = 311/370/415/494/622 Hz,
per TrainWeb's bell list) and a three-chime steam whistle at about 335/420/545 Hz. Both sound the
US grade-crossing pattern of long, long, short, long ([49 CFR 222.21](https://www.ecfr.gov/current/title-49/subtitle-B/chapter-II/part-222/subpart-B/section-222.21)).
Blast lengths (2.0 / 2.0 / 0.9 / 2.6 s) are a choice; the rule sets the order, not the lengths.

## Locomotive bell
Partials from [Freesound 591938](https://freesound.org/s/591938/) (train passing with steam
whistle and bell, CC0, FunWithSound): 650 (-7), 1234 (-1), 1541 (-2), 2655 (0), 4086 (-3) Hz,
decay 0.3-0.8 s. The train noise in that recording hides the strike timing, so the bell's rate
(60 a minute, about one swing a second) is a choice, not a measurement.

## "A train comes by" scene (src/train_fx.h)
- Speed 40 mph (17.9 m/s), the FRA Class 3 freight limit ([49 CFR 213.9](https://www.ecfr.gov/current/title-49/subtitle-B/chapter-II/part-213/subpart-A/section-213.9)).
- Horn starts 16 s before the train reaches the crossing; [49 CFR 222.21(b)](https://www.ecfr.gov/current/title-49/subtitle-B/chapter-II/part-222/subpart-B/section-222.21)
  requires 15-20 s, with the signal prolonged until the train occupies the crossing.
- Doppler: f' = f * c / (c + v_r) with c = 343 m/s and the listener 8 m from the track; the pitch
  goes from x1.055 while approaching to x0.950 after passing. Loudness follows 1/r.
- Wheel clicks: each axle crossing one rail joint at the crossing. US rail lengths are 39 ft
  (Wikipedia "Rail profile"); a 70-ton freight truck's axles are about 5 ft 8 in (68 in) apart, a figure from model-railroad references for the Barber S-2 truck rather than a primary drawing. Locomotive
  and car lengths and truck centres (21 m / 14 m, 16 m / 12.4 m) are typical values chosen for
  the sound, not sourced figures.
- Mix: at closest approach the horn and passing train are about as loud as the crossing bell,
  and the bell is ducked up to 6 dB under the passing train. `tools/bell-analysis/render_scene.py`
  renders the scene to a WAV with the firmware's own numbers.
