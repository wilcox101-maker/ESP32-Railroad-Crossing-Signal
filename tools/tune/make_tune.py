N={'E2':40,'A2':45,'B2':47,'D3':50,'E3':52,'F#3':54,'A3':57,'B3':59,'C#4':61,'D4':62,'E4':64,'F#4':66,'G#4':68,'A4':69,'B4':71,'C#5':73,'D5':74,'E5':76,'F#5':78,'G#5':80,'A5':81,'B5':83,'C#6':85,'D6':86,'E6':88,'F#6':90}
# bars of 6 eighths: melody (note or chord per step, '.' rest), bass on steps 0 and 3, loudness of the bar
bars=[
 ("E5 . C#5 A4 . B4",        "A3","E4",6),
 ("C#5 E5 . F#5 E5 .",       "F#3","C#4",6),
 ("A5 . F#5 E5 . C#5",       "D3","A3",7),
 ("B4 . . E5 . .",           "E3","B3",6),
 ("F#5 . A5 G#5 . F#5",      "F#3","C#4",7),      # turns to the minor
 ("E5 . C#5 D5 . E5",        "D3","A3",7),
 ("F#5 G#5 A5 B5 . A5",      "B2","F#3",8),
 ("G#5 . . E5 F#5 G#5",      "E3","B3",9),        # climbing
 ("A5+C#6 . E6 C#6 . A5",    "A2+A3","E4",10),    # the high point
 ("B5+D6 . F#6 D6 . B5",     "D3+D4","A3",10),
 ("C#6 . B5 A5 . F#5",       "F#3","C#4",9),
 ("G#5 . . B5 . E5",         "E2+E3","E3",9),
 ("A5 . E5 C#5 . E5",        "A2+A3","E4",7),     # coming home
 ("F#5 . D5 A4 . D5",        "D3","A3",6),
 ("E5 . C#5 B4 . A4",        "E3","A3",5),
 ("B4 . G#4 E4 . .",         "E3","B3",4),
]
ev=[]
for b,(mel,b0,b3,v) in enumerate(bars):
    for i,m in enumerate(mel.split()):
        if m=='.': continue
        for k,n in enumerate(m.split('+')): ev.append((b*6+i, N[n], max(1,v-(1 if i in(1,2,4,5) else 0)-k)))
    for k,n in enumerate(b0.split('+')): ev.append((b*6, N[n], max(1,v-2)))
    ev.append((b*6+3, N[b3], max(1,v-4)))
# a drum-like roll on the low E under bar 12, growing
for i in range(6): ev.append((11*6+i, N['E3'] if i%2 else N['E2'], 4+i))
# the ending: a slow roll up the A chord, then one soft high note
s=96
for i,n in enumerate(['A2','E3','A3','C#4','E4','A4','C#5','E5','A5']): ev.append((s+i, N[n], 5+(i//3)))
ev.append((s+12, N['E6'], 4)); ev.append((s+12, N['A5'], 4))
ev.sort()
rows=[]; line="  "
for e in ev:
    t="{%d, %d, %d}, "%e
    if len(line)+len(t)>110: rows.append(line.rstrip()); line="  "
    line+=t
rows.append(line.rstrip())
p='src/tune_fx.h'; c=open(p,encoding='utf-8',newline='').read().replace('\r\n','\n')
a=c.index('struct TuneNote'); b=c.index('struct TuneVoice')
new='''struct TuneNote { uint8_t step, midi, vel; };       // vel 1..10
// Sixteen bars of 6/8 with no repeat, then a rolled chord: a gentle opening in A major, a darker
// turn to F sharp minor that climbs, a loud high point in octaves over a low rolling E, and a
// quiet walk home. Sorted by step. (Written out by tools/tune/make_tune.py.)
static const TuneNote TUNE[] = {
'''+"\n".join(rows)+'''
};
#define TUNE_NOTES   (sizeof(TUNE) / sizeof(TUNE[0]))
#define TUNE_RING_S  2.6f                           // how long the last chord rings

'''
c=c[:a]+new+c[b:]
a=c.index('struct Tune {'); b=c.index('static void tuneStrike')
c=c[:a]+'''struct Tune {
  bool      on = false;
  uint32_t  t = 0, tail = 0;      // samples into the tune; samples left to ring after the last note
  uint16_t  at = 0;               // the next note in TUNE
  uint8_t   next = 0;
  TuneVoice v[TUNE_VOICES];
};

'''+c[b:]
a=c.index('static HOT float tuneSample'); 
c=c[:a]+'''static HOT float tuneSample(Tune &T, uint32_t &rng) {
  if (!T.on) return 0.0f;
  if (T.t % TUNE_STEP == 0) {                                     // on each eighth: strike its notes
    const uint32_t step = T.t / TUNE_STEP;
    while (T.at < TUNE_NOTES && TUNE[T.at].step <= step) { tuneStrike(T, TUNE[T.at].midi, 0.1f * TUNE[T.at].vel, rng); T.at++; }
    if (T.at >= TUNE_NOTES && !T.tail) T.tail = (uint32_t)(TUNE_RING_S * AUDIO_SAMPLE_RATE);
  }
  T.t++;
  if (T.tail && --T.tail == 0) { T.on = false; return 0.0f; }
  float s = 0.0f;
  for (TuneVoice &V : T.v) {
    const float y = V.a1 * V.y1 - V.a2 * V.y2; V.y2 = V.y1; V.y1 = y;
    const float z = V.b1 * V.z1 - V.b2 * V.z2; V.z2 = V.z1; V.z1 = z;
    s += y + z;
  }
  return 0.33f * s;
}
'''
c=c.replace('#define TUNE_VOICES 8','#define TUNE_VOICES 12')
c=c.replace('// "Signal box tune": a short original melody','// "Signal box tune": an original melody')
open(p,'w',encoding='utf-8',newline='\n').write(c)
print(len(ev),"notes, last step",ev[-1][0])
