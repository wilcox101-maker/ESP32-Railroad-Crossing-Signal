# History and accuracy of the sounds and signals

This model aims to look and sound like real crossings and trains. This page explains what
each signal and sound is based on, and where the model has to estimate.

**How to read the marks:**
- ✅ **Sourced:** taken from a rule, a standard, a manufacturer or a measured recording,
  cited below.
- 🟡 **Estimated:** a value chosen by ear or as a typical figure, because no published value
  or clean recording was found.

All sounds are synthesised in code; none are recordings. How the measured ones were fitted is
in [bell-measurements.md](bell-measurements.md).

## Crossing lights

| Signal | In the model | Basis |
|---|---|---|
| US / Canada flashers | Two red lamps flashing alternately, 45 flashes a minute per lamp | ✅ The MUTCD (Part 8, flashing-light signals) requires the two red units to flash alternately at 35-65 flashes per minute per lamp ([Maryland MUTCD 2011, ch. 8C](https://www.roads.maryland.gov/mmutcd/2011_Chapters_08C.pdf); [FRA grade crossing toolkit](https://gradecrossingtoolkit.fra.dot.gov/eLib/Details/L00081)) |
| US wig-wag ("Magnetic Flagman") | One red lamp swinging side to side, a gong at each swing | ✅ About 1914 (one account says 1907, Albert Hunt, Pacific Electric). A red disc on a pendulum with a light in the centre, and a mechanical gong struck with each swing ([Wikipedia: Wigwag](https://en.wikipedia.org/wiki/Wigwag_(railroad))). 🟡 Swing rate (30 a minute each way): no published figure found |
| UK | Steady amber, then alternating red | ✅ UK level crossing light sequence ([GOV.UK: level crossing signs and signals](https://www.gov.uk/government/publications/know-your-traffic-signs/level-crossing-signs-and-signals)) |
| Germany | Either a single flashing red ("Blinklicht") or steady amber then steady red ("Lichtzeichen"), with a slow bell, which may strike in time with the flash | ✅ German railway rules, EBO Annex 5 / Bavarian EBOA Annex 10: warning bells may be added to the flashing light, striking in the flashing rhythm ([EBO Anlage 5](https://lxgesetze.de/ebo/AL-5); [BayEBOA Anlage 10](https://www.gesetze-bayern.de/Content/Document/BayEBOA-ANL_10)) |
| France, Denmark | Single flashing red | 🟡 From descriptions of those crossings; not re-checked against a primary rule |
| Russia / CIS | Alternating red; a moon-white light flashes when the crossing is clear | ✅ Russian traffic rules treat the flashing moon-white light as "you may cross" (rules section 6.9, via a [non-official mirror](https://en.avtotachki.com/signaly-svetofora-i-regulirovschika/)); makers' signal heads carry red and moon-white lamps ([Elteza](https://elteza.ru/en/products/napolnoe-oborudovanie-dlya-sistem-zhat/Levelcrossingsignal/)) |
| Japan, Australia, Poland | Alternating red | 🟡 General descriptions; flash rate 50 a minute is a choice |

**Which countries:** the 10 country styles are the systems with the most level crossings,
ranked by published counts:

| Country | Level crossings (approx.) | Source |
|---|---|---|
| USA | ~210,000 (2015) | [FRA](https://railroads.fra.dot.gov/program-areas/highway-rail-grade-crossing/highway-rail-grade-crossings-overview), [BTS Table 2-12](https://www.bts.gov/archive/publications/state_transportation_statistics/state_transportation_statistics_2015/chapter-2/table2_12) |
| Canada | ~23,000 public + private | [Transport Canada](https://tc.canada.ca/en/rail-transportation/grade-crossings/grade-crossings-regulations-what-you-need-know) |
| Japan | ~33,000 (FY2019) | [MIC](https://www.soumu.go.jp/main_content/000779942.pdf) |
| Australia | 20,000+ (2022) | national level crossing safety strategy, via [Level crossings by country](https://en.wikipedia.org/wiki/Level_crossings_by_country) |
| France, Germany, Poland | ~14,000 / ~13,000 / ~12,000 (2024) | [Eurostat](https://ec.europa.eu/eurostat/statistics-explained/index.php?title=Characteristics_of_the_railway_network_in_Europe) |
| UK | ~6,000, of which ~1,500 public road | [Level crossings in the UK](https://en.wikipedia.org/wiki/Level_crossings_in_the_United_Kingdom) |
| Russia | no current published total found | |

## Crossing bells

| Bell | In the model | Basis |
|---|---|---|
| US mechanical gong | 151 strikes a minute, strongest tone 2435 Hz, long ring | ✅ Measured from a US crossing recording ([Freesound 263395](https://freesound.org/s/263395/), CC0) |
| US electronic bell (e-bell) | 160 strikes a minute, exactly regular, tones 600-2743 Hz | ✅ Measured from a Safetran/Siemens e-bell recording ([Freesound 737301](https://freesound.org/s/737301/), CC BY 4.0) |
| Japan "kan-kan" | Two tones struck together, 553 + 654 Hz, 125 a minute | ✅ Measured from a Tokyo crossing ([Wikimedia Commons](https://commons.wikimedia.org/wiki/File:Level_crossing_in_Japan_-_Tokyo_-_near_Ebaramachi_Station_-_2022_Oct_24.ogg), CC BY 4.0). "Kan-kan" is a nickname, not a specification ([trafficnews.jp](https://trafficnews.jp/post/111662)) |
| French electronic bell | 168 a minute, bright inharmonic ring | ✅ Measured from a crossing in Albi ([Freesound 753073](https://freesound.org/s/753073/), CC0) |
| German "Wecker" | 131 a minute, tones 878-4068 Hz | ✅ Measured from a Taunusbahn crossing ([Commons](https://commons.wikimedia.org/wiki/File:B%C3%9C_TSB_Waldkrankenhaus.ogg), CC BY-SA 3.0) |
| UK two-tone yodel | A continuous two-pitch warble | ✅ It exists and rises in pitch and rate when a second train is coming ([Network Rail, 2012](https://www.networkrailmediacentre.co.uk/news/voice-warnings-to-improve-safety-at-level-crossings)). 🟡 Pitches and rate: no clean recording found |
| Russian trembler bell, Polish pulsed tone, pneumatic heavy gong | | 🟡 Stylised; no clean recording found |

**Measured** means the pitch of each overtone, its loudness, how long it rings and the strike
rate were taken from the recording. A render of the model then matched the recording within
about 1 dB.

## Trains

| Train | Speed | Horn or bell | Extras | Basis |
|---|---|---|---|---|
| Freight | 40 mph | Nathan K5LA horn: D#4 F#4 G#4 B4 D#5 (311/370/415/494/622 Hz) | Engine bell, caboose, slack clanks | ✅ 40 mph is the FRA Class 3 freight limit ([49 CFR 213.9](https://www.ecfr.gov/current/title-49/subtitle-B/chapter-II/part-213/subpart-A/section-213.9)); K5LA notes ([train-horn.com](https://train-horn.com/sounds/library/k5la/), per TrainWeb), with the tuning and tone of each note measured from a real horn ([Freesound 554502](https://freesound.org/s/554502/), CC0). 🟡 Clanks, car lengths |
| Steam | 30 mph | Three-chime whistle, about 335/420/545 Hz | Chuffs: 4 per turn of the driving wheels | ✅ Two double-acting cylinders give 4 exhaust beats per wheel turn ([Trains magazine](https://trains.com/?p=39527)); whistle chord ([train-horn.com](https://train-horn.com/sounds/library/steam/)). 🟡 30 mph, 69 in wheels |
| Passenger | 79 mph | Nathan P3 horn: C# E A (277/330/440 Hz) | Whoosh | ✅ 79 mph is the top speed without cab signals or train-stop systems (49 CFR 236.0); P3 notes ([train-horn.com](https://train-horn.com/sounds/library/old-train/), per TrainWeb) |
| Bullet | 270 km/h | None | Rising whine, rush of air | ✅ Tokaido Shinkansen speeds are 270-285 km/h. Real Shinkansen lines have no level crossings, so this one is make-believe. 🟡 Whine pitch |
| European electric | 120 km/h | Two-tone horn, 660 / 370 Hz | Motor hum | ✅ The 660/370 Hz pair is the nominal pair in EN 15153-2 ([Zöllner Makrofon](https://railway-news.com/wp-content/uploads/2022/07/Zollner-Makrofon-Signal-Horn.pdf); an [ISVR study](https://eprints.soton.ac.uk/476995/1/Inter_Noise2022_Train_Horn_Paper_2022_06_18_New_Template4.pdf) measured 368 Hz). 🟡 Speed, hum |
| Trolley | 15 mph | "Clang-clang" foot gong | Wheel squeal on a curve | 🟡 All stylised |

**How every scene works:**
- **Horn timing:** the horn starts 16 seconds before the train reaches the crossing, and the
  last long note is held until it gets there. ✅ US rules require 15-20 seconds and say the
  signal is prolonged until the train occupies the crossing
  ([49 CFR 222.21](https://www.ecfr.gov/current/title-49/subtitle-B/chapter-II/part-222/subpart-B/section-222.21)).
- **Doppler:** the pitch rises as the train approaches and drops as it passes, calculated
  from the speed of sound. ✅ Physics.
- **Wheel clicks:** one click for every axle crossing a rail joint at the crossing.
  - ✅ US rails are 39 ft long ([Wikipedia: Rail profile](https://en.wikipedia.org/wiki/Rail_profile)).
  - 🟡 The freight-truck axle spacing (about 5 ft 8 in) comes from model-railroad references.
  - 🟡 Car lengths are typical values.

## Horn signals

The 11 "Train talk!" signals on the kid page are the North American rule-book horn signals:

| Signal | Sounds | Rule |
|---|---|---|
| Grade crossing | long long short long | 14 (l) |
| Proceed, releasing brakes | long long | 14 (b) |
| Backing up | short short short | 14 (h) |
| Acknowledge | short short | 14 (g) |
| Approaching station | short | 14 (m) |
| Curve or station ahead | long short | 14 (q) |
| Warning, people or animals | series of shorts | 14 (p) |
| Calling for signals | four shorts | 14 (j) |
| Check the train for a brake leak or sticking brakes | short long | 14 (o) |
| Answering a flagman's stop signal | short short long | 14 (f) |
| Brakes applied while standing | short | 14 (a) |

✅ These are the Canadian Rail Operating Rules rule 14 signals and the matching US operating
rules, from the table in [Wikipedia: Train horn](https://en.wikipedia.org/wiki/Train_horn).
The table prints 14 (a) as a plain dash; [American Heritage](https://www.americanheritage.com/node/52748?issue=52747)
lists one short for "apply brakes", so the model uses a short.
🟡 The rules set the order of long and short sounds but not their lengths. Long is 1.8-3 s and
short 0.5-0.9 s in the model.

## Engine bell, conductor and voice

| Sound | Basis |
|---|---|
| Engine bell (brass) | ✅ Tones measured from a passing train ([Freesound 591938](https://freesound.org/s/591938/), CC0). 🟡 Ring rate of about one a second |
| Conductor's whistle | ✅ About 3.6 kHz, the blow tone listed for an Acme Thunderer whistle. 🟡 The pea's trill rate |
| Spoken "All aboard!" | ✅ Vowel sounds use the classic measured averages for adult men (Peterson & Barney, 1952, JASA 24). The voice uses a Klatt-style speech synthesiser (Klatt, 1980). 🟡 Timing and pitch of the phrase |

## One-button train sounds

| Sound | Basis |
|---|---|
| Choo-choo | ✅ Four exhaust beats per turn of the driving wheels ([Trains magazine](https://trains.com/?p=39527)). 🟡 How fast it speeds up, and the puff tone |
| Clickety-clack | ✅ Rhythm, tone and decay measured from freight cars crossing a rail joint ([Freesound 769890](https://freesound.org/s/769890/), WeenyBeany, CC BY). 🟡 Played 1.35 times slower than that fast train |
| Diesel engine | ✅ EMD 16-645: V16 two-stroke, 315 rpm idle and 900 rpm full throttle ([Conrail SD40-2 data](https://conrailphotos.thecrhs.org/conrail-info/sd40-2-technical-information)), so it fires 84 to 240 times a second. Tone fitted to idling locomotives ([Freesound 417553](https://freesound.org/s/417553/), CC0), whose loudness pulses 5.1 and 10.2 times a second, matching about 307 rpm. 🟡 Turbocharger pitch, how fast it revs |
| Grinding brakes | ✅ Tone balance measured from a freight train braking to a stop ([Freesound 87376](https://freesound.org/s/87376/), CC0). 🟡 The way the grinding slows down |
| Coupling cars | ✅ Tone, ringing pitches and decay measured from two coupling recordings ([Freesound 675302](https://freesound.org/s/675302/), CC0; [Freesound 198605](https://freesound.org/s/198605/), toam, CC BY). 🟡 The order and spacing of the clanks |
| Air brakes | 🟡 Stylised |
| Station chime | 🟡 A plain two-note "ding-dong", not any railway's own jingle |

## What this model does not do

- **Gate arms:** the gate is a folding rule moved by hand, so there are no gate lights or gate motors.
- **Bells after the gates are down:** real crossings in some countries stop the bell once the
  gates are down. The model can do this with "Silence bell after N seconds".

## Signal box tune

An original melody written for this project (`src/tune_fx.h`); it copies no existing tune. The
sound is a model of a wooden bar instrument: each note is two decaying resonators, the bar's
fundamental and its first overtone. Marimba makers tune that overtone to the 4th harmonic, two
octaves up, and it dies away much sooner than the fundamental (Rossing, *Science of Percussion
Instruments*; Fletcher & Rossing, *The Physics of Musical Instruments*). ⚠️ The decay times and
the overtone's level are estimates by ear, and the lowest notes are faint on a small speaker.

## Night sounds

All synthesised (`src/night_fx.h`). Nothing is recorded.

To keep it from sounding like a chip tune, nothing holds a steady pure tone. Every voice wobbles a
little in pitch and loudness. The animals are a buzzy source shaped by two throat resonances, with
some breath mixed in. Each cricket pulse slides down in pitch and differs in strength, and a faint
band of "many more, further off" sits behind the near crickets and peepers. A short echo puts it all
outdoors. Rain and wind are weather: showers and breezes build, ease and stop by themselves, and
thunder comes more often in a downpour.

| Sound | What it is based on | Status |
|---|---|---|
| Field crickets | A nearly pure tone near 5 kHz in chirps of a few pulses, under two chirps a second ([J. Exp. Biol. review](https://pmc.ncbi.nlm.nih.gov/articles/PMC3971149); a *Gryllus bimaculatus* song of 4.9 kHz and four pulses per chirp, [PLoS ONE](https://pmc.ncbi.nlm.nih.gov/articles/PMC3436750)). Three crickets at 4.65, 4.92 and 5.18 kHz | ✅ sourced; the pulse lengths are by ear |
| Katydid | Three-pulse bursts of noise around 5.6 kHz ("ka-ty-did") | ⚠️ estimate by ear |
| Spring peepers, bullfrog | Rising peeps near 3 kHz about once a second; a low call near 120 Hz | ⚠️ estimates by ear |
| Great horned owl | Territorial hoot at 300-400 Hz ([Ardea 97(4)](https://bioone.org/journals/Ardea/volume-97/issue-4/078.097.0403/Great-Horned-Owl-Bubo-virginianus-Vocalizations-and-Associated-Behaviours/10.5253/078.097.0403.full)); here 330-366 Hz, with a higher second owl answering | ✅ pitch sourced; the five-hoot rhythm is by ear |
| Wolves | Howls of about 1-13 s whose fundamental glides between 150 and 780 Hz, with harmonics ([Palacios et al. 2007](https://www.uv.es/fon/Palacios_etal2007.pdf), [Current Zoology 63(3)](https://academic.oup.com/cz/article/63/3/341/3002317)); here 5 s howls gliding 300-470-350 Hz, sometimes two wolves | ✅ range sourced; the contour is a choice |
| Coyotes | Rising yips, then a short howl | ⚠️ estimate by ear |
| Crows | Harsh caws, strongest near 1.5 kHz | ⚠️ estimate by ear. Crows are day birds; they are here because they were asked for |
| Wind, rain, thunder | Shaped noise. Thunder is kept above about 150 Hz because the small speaker cannot play a real rumble | ⚠️ by ear |
| Far trains | The crossing's own horn, whistle, bell and clickety-clack at one fifth the level through a low-pass filter | ⚠️ "a mile off" is an impression, not a model |
