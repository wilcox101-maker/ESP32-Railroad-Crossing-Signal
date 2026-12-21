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

## Train scenes (src/train_fx.h)
Common to all six trains:
- Horn starts 16 s before the train reaches the crossing; [49 CFR 222.21(b)](https://www.ecfr.gov/current/title-49/subtitle-B/chapter-II/part-222/subpart-B/section-222.21)
  requires 15-20 s, with the signal prolonged until the train occupies the crossing.
- Doppler: f' = f * c / (c + v_r) with c = 343 m/s and the listener 8 m from the track.
  Loudness follows 1/r.
- Wheel clicks: each axle crossing one rail joint at the crossing. US rails are 39 ft
  (Wikipedia "Rail profile"). Freight trucks' axles are about 5 ft 8 in (68 in) apart, a figure
  from model-railroad references for the Barber S-2 truck rather than a primary drawing.
  Car and locomotive lengths and truck centres are typical values chosen for the sound.
- Mix: at closest approach the horn and passing train are about as loud as the crossing bell,
  and the bell is ducked up to 6 dB under the passing train.
- `tools/bell-analysis/host_render.cpp` compiles the firmware's own `bells.h` and `train_fx.h`
  on a PC and renders every train to a WAV, so previews are the board's exact code.

| Train | Source-backed | Choices (no published figure used) |
|---|---|---|
| Freight | 40 mph = FRA Class 3 freight limit ([49 CFR 213.9](https://www.ecfr.gov/current/title-49/subtitle-B/chapter-II/part-213/subpart-A/section-213.9)); K5LA chord (train-horn.com, TrainWeb) | slack-clank timing and tone; caboose length |
| Steam | 4 exhaust beats per driving-wheel turn for two double-acting cylinders ([Trains magazine](https://trains.com/?p=39527)); three-chime whistle about 335/420/545 Hz (train-horn.com) | 30 mph; 69 in drivers; chuff tone |
| Passenger | 79 mph, the top speed without cab signals / ATS (49 CFR 236.0); Nathan P3 chord C# E A = 277/330/440 Hz (train-horn.com, per TrainWeb) | whoosh level |
| Bullet | 270 km/h (Tokaido Shinkansen line speeds 270-285 km/h) | whine pitch (1150 Hz) and whoosh. Real Shinkansen lines have no level crossings. |
| Europe | two-tone horn 660 / 370 Hz, the nominal pair in EN 15153-2 (per Zollner's Makrofon documentation; an ISVR paper measured a 368 Hz low tone) | 120 km/h; horn rhythm; 400 Hz motor hum |
| Trolley | | 15 mph; gong tone and "clang-clang" timing; squeal pitch (2.6 kHz) |
| All aboard! | Acme Thunderer 660 blow tone 3.6 kHz (retailer listing) | pea warble rate (28 Hz) and the tweet rhythm |
## Spoken "All aboard!" (src/train_fx.h)
A formant synthesiser: a glottal pulse train (noise for the "b" and "d" bursts) through three
resonators. Vowel formants are the adult-male averages from Peterson & Barney (1952), "Control
methods used in a study of the vowels", JASA 24: "aw" 570 / 840 / 2410 Hz, "uh" 520 / 1190 /
2390 Hz. /r/ uses its characteristic F3 dip (about 1600 Hz) and /l/ a low F2 near 1000 Hz.
Re-measured from a PC render of the firmware code: "aaall" peaks at 559 / 882 / 2390 Hz,
"-boooo" at 581 / 796 / 2347 Hz, "r" F3 at 1701 Hz. Segment lengths, pitch contour and
bandwidths are choices. Code only: about 2 KB of flash, no stored audio.

Voice v2 (warmer, after the first version sounded thin and metallic on the speaker): a Klatt-style
cascade of five resonators (F4 3300 Hz, F5 3750 Hz and bandwidths 90/110/170/250/200 Hz, after
Klatt 1980), a Rosenberg-style glottal pulse (open quotient 0.6) instead of an impulse, breath
noise, jitter, shimmer, 4.5 Hz vibrato and a second source 0.6 % flat. On the PC render, energy
above 2.5 kHz fell from -25 to -37 dB re the total, with the vowel formants still in place.

## Brakes, rail joints, coupling and diesel (src/extra_fx.h)
Measured with `tools/bell-analysis/analyze_fx.py` and fitted by shaping noise bursts through seven
octave filters. The renders were then measured the same way. No recorded audio is stored.

| Sound | Recording | Octave levels, dB of total (125 / 250 / 500 / 1k / 2k / 4k / 8k Hz) | Other measurements |
|---|---|---|---|
| Grinding brakes | [Freesound 87376](https://freesound.org/s/87376/), Heigh-hoo, CC0 | -9 / -8 / -12 / -11 / -6 / -5 / -18 | loudness swells at 1.4, 5.1 and 8.6 Hz |
| Clickety-clack | [Freesound 769890](https://freesound.org/s/769890/), WeenyBeany, CC BY | -9 / -8 / -4 / -9 / -8 / -14 / -23 | gaps 0.07, 0.10, 0.07, 0.25 s, repeating; each hit falls 5 dB in 10 ms, 8 dB in 25 ms |
| Coupling cars | [Freesound 675302](https://freesound.org/s/675302/), craigsmith, CC0, and [198605](https://freesound.org/s/198605/), toam, CC BY | -4 / -11 / -12 / -11 / -8 / -7 / -13 and -14 / -11 / -6 / -8 / -9 / -8 / -7 | ringing at 546, 801, 1136, 1592, 2204, 2484, 3771 and 6636 Hz; each hit falls 3 dB in 10 ms and 5-11 dB in 80 ms |
| Diesel engine | [Freesound 417553](https://freesound.org/s/417553/), Wakerone, CC0 | -10 / -8 / -5 / -8 / -13 / -21 / -28 | loudness pulses at 5.1, 10.2, 20.6 and 30.7 Hz: once a turn at about 307 rpm, and its multiples |

The clickety-clack gaps are the four wheelsets either side of a car joint. They match the layout
of two freight trucks, which is why the pattern is "da-dum da-dum, pause". The short outdoor
echo added to these four sounds is a choice.

## K5LA diesel horn (src/train_fx.h)
Measured from the steady part (10.4-11.4 s) of [Freesound 554502](https://freesound.org/s/554502/)
"train horn and wheel screeches" (C-V, CC0). Its five notes match a Nathan K5LA, with two of
them a little flat, as real horns often are. Levels in dB re the loudest partial:

| Note | Harmonic 1 | 2 | 3 | 4 | 5 | 6 | 7 |
|---|---|---|---|---|---|---|---|
| 310.8 Hz | -6 | -12 | -18 | -16 | -17 | -18 | -17 |
| 366.2 Hz | -7 | -5 | -14 | -7 | -19 | -20 | -17 |
| 416.2 Hz | -3 | -9 | -16 | -17 | -21 | -23 | -20 |
| 484.0 Hz | -14 | -4 | -14 | -17 | -15 | -20 | -26 |
| 622.2 Hz | -12 | -16 | -18 | -23 | -31 | -33 | -35 |

The 2nd harmonic of the lowest note lands on the highest note, so that level was split between
them. The open-air echo, the slightly different speaking time of each note and the small
variation in blast length are choices.

## Sound engine and fidelity (src/audio_core.h, src/audio_engine.h)
The whole engine now compiles on a PC too (`tools/bell-analysis/host_render.cpp`), so it can be
measured. What was limiting quality, and what changed:

| | Before | Now |
|---|---|---|
| Limiter distortion, long diesel horn blast | -19 dB (about 11 %) at 60 % volume | -28 dB (about 4 %) at every volume |
| Sample rate | 22.05 kHz | 32 kHz: sound up to about 15 kHz instead of 10 kHz |
| Sine waves | 2048-step table | the same table with interpolation |
| Output rounding | cut off | dithered with noise shaping |
| Below 120 Hz | sent to the speaker | filtered out: a speaker this small cannot play it |
| Volume control | before the limiter | after it, so the slider works evenly on loud sounds |

- **Limiter:** it now sees peaks 4 ms early, eases the level down before they arrive and holds
  it for 80 ms. The settings came from a sweep of renders.
- **Trade-off:** horns play about 5 dB quieter at the same slider position than before.
- **For scale:** the NS4168's own distortion is about 0.2 % at 1 W (its data sheet).
- **Checked:** moving to 32 kHz kept the octave balance of the one-shot sounds within about 1 dB
  for most bands (the lowest and highest differ by up to 3 dB).
- **Bells:** the five measured crossing bells were refitted with 8-12 overtones each instead of
  5-6. That includes close pairs (such as 1839/1868 Hz in the US gong), which beat against each
  other like a real bell. On mechanical bells each strike also excites the overtones slightly
  differently.
- **Processor load:** the board times its own busiest mix at every start and prints it in the boot
  log: 51 % of one core. The first version needed 208 %. Playing each horn note from one prepared
  wave, updating slow controls every 0.5 ms and running the sound code from internal memory
  brought it down.
- **Not measured:** the speaker itself. Its response is probably the largest remaining error.
