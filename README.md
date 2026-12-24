# ESP32 Railroad Crossing Signal

A working model railroad crossing, made as a holiday gift for a young train fan: two flashing
red lamps on a crossbuck mast of reclaimed wood, a ringing crossing bell, and trains you can
hear coming, passing and rolling away. It runs on an ESP32 and two rings of 12 LEDs, plays all
its sounds through a small speaker, and is controlled by a hardwired
SNES game controller or a phone. Left alone, its lamps turn into a pair of eyes that look
around and wink, and at bedtime it plays the sounds of a night by the tracks.

**Status: complete and working.** Everything below is built, on the board and documented. The
firmware fills about 79 % of the ESP32's program space and a third of its memory.

![The finished crossing, lamps flashing](docs/photos/11-finished-crossing-flashing.jpg)

## About

Some gifts are bought; this one was built. The mast and base are reclaimed wood, given a
second life as a railroad crossing. Inside is an ESP32, a small and inexpensive computer
with Wi-Fi, driving two rings of colour LEDs for the lamps and a little amplifier for the
bell. Every sound is created by the code as it plays, from the clang of a 1950s gong to a
steam engine's chuffs and the rush of a bullet train. None of them are recordings, and the
real-world ones are checked against recordings and published sources.

The idea is a bit of holiday magic that keeps on giving:
- **For the child:** pick up the SNES controller and run the railroad. START sets the lamps
  flashing and the bell ringing, and the right arrow brings the next of six trains down the
  line, rumbling past and away. Other buttons blow the horn and whistle, ring the engine bell,
  call "All aboard!" and change the crossing to another country's.
- **No phone needed:** the controller has the trains, the crossings, the volume and the main
  sounds, plus your own recordings once they are added. The phone page adds
  picture buttons, night sounds, recording and the Train Conductor Settings.
- **When nobody is playing:** the lamps become eyes after a quiet minute, and a night mode
  plays crickets, rain, owls and far-away trains beside a flickering campfire in the lamps.
- **For the grown-up who built it:** real crossing rules from ten countries, measured bell
  sounds, rule-book horn signals and an auto demo for display, all documented here.

## What it does

| | |
|---|---|
| **Crossing** | Alternating red flashers (or 6 other patterns), a crossing bell, and 11 crossing styles from 10 countries plus a 1920s-50s US wig-wag |
| **Trains** | Freight (with caboose), steam, passenger, bullet, European electric and trolley. Each plays a full "train comes by" scene with Doppler shift |
| **Sounds** | Train horns, steam whistle, engine bell, crossing bells, spoken "All aboard!", choo-choo, clickety-clack, brakes, diesel engine, coupling cars, station chime, an original marimba tune, and 11 rule-book horn signals |
| **My sounds** | Ten slots for your own 5-second sounds, recorded or uploaded from a phone |
| **Night sounds** | A sleepy night by the tracks for 15 minutes to all night: crickets, frogs, wind, rain, thunder, owls, wolves, coyotes, crows and far-away trains, different every time, with a campfire in the lamp rings that flickers and flares with the sound |
| **Idle eyes** | After a quiet minute the two lamp rings turn into eyes: they look around, blink with an eyelid from top to bottom, wink, go cross-eyed and roll, in slowly changing colours with a white pupil. A calibration on the page lines the rings up |
| **Wi-Fi** | Joins your home network, or makes its own when there is none; firmware updates over Wi-Fi |
| **Controls** | A hardwired [original SNES controller](docs/instructions.md#game-controller) ([kid's button map](docs/controller-map.md)). Phone: a kid page with ON, OFF, Reset and volume always in view, big picture buttons, and Train Conductor Settings |

![Kid page](docs/photos/ui-1_idle_full.png)

## Documents

- **[Build and use instructions](docs/instructions.md):** parts, wiring, flashing, first use,
  the buttons, the web page, settings and troubleshooting.
- **[History and accuracy](docs/history-and-accuracy.md):** how real crossings, bells, horns
  and trains look and sound, the sources, and which sounds are estimates.
- **[Bell measurements](docs/bell-measurements.md):** the recordings, method and numbers
  behind the synthesised sounds.
- **[The Engineer's Handbook](docs/kids-manual.md)** ([printable PDF](docs/kids-manual.pdf)):
  a kids' guide to every button and feature.
- **[Crossing Controller map](docs/controller-map.md):** what every controller button does.

## Photos

### The finished crossing

Two videos are on the [release page](https://github.com/wilcox101-maker/ESP32-Railroad-Crossing-Signal/releases/latest):
[a two-minute tour driven from the SNES controller](https://github.com/wilcox101-maker/ESP32-Railroad-Crossing-Signal/releases/download/v1.0/railroad-crossing-controller-demo.mp4)
(the eyes, the crossing number, flashing lamps, and the campfire), and a shorter clip of it running
(`railroad-crossing-demo.mov`).

| | |
|---|---|
| ![Lamps flashing](docs/photos/11-finished-crossing-flashing.jpg) Crossing active: the red lamps flash and the bell rings | ![With the advance sign](docs/photos/18-finished-crossing-and-advance-sign.jpg) The crossbuck, the bell on top and the round yellow advance sign beside it |
| ![Eyes](docs/photos/12-finished-crossing-eyes.jpg) Left alone for a minute, the lamps turn into eyes | ![Eyes, another colour](docs/photos/19-finished-crossing-eyes-wide.jpg) The eyes drift through the rainbow |
| ![Eyes, closer](docs/photos/13-eyes-blinking.jpg) Crossing number 789. Why was 6 afraid of 7? Because 7 ate 9 | ![Eyes close-up](docs/photos/14-eyes-close-up.jpg) The eyes close up, with the printed Engineer's Handbook at the foot of the mast |
| ![Campfire](docs/photos/21-campfire-in-the-lamps.jpg) Night mode: a campfire in the lamps (taken before the left ring's fire was levelled) | ![SNES controller](docs/photos/15-snes-controller-mounted.jpg) The SNES controller parks on the back of the crossbuck |
| ![ESP32 on the mast](docs/photos/16-esp32-in-case-on-mast.jpg) The ESP32 in its clear case on the back of the mast | ![Back of the mast](docs/photos/17-back-of-mast-and-base.jpg) The back: cable runs, the braced base, and the crossing arm folded away |

### The crossing arm

The gate is a folding carpenter's rule painted with red stripes. It hinges on the mast and folds
out across the "road".

| | |
|---|---|
| ![Arm folded out](docs/photos/22-crossing-arm-folded-out.jpg) Folded out across the road | ![Arm and lamp](docs/photos/20-lamp-and-folded-crossing-arm.jpg) From the front, under the lamps |
| ![Arm raised](docs/photos/23-crossing-arm-raised.jpg) Folding up | ![Arm lowered](docs/photos/24-crossing-arm-lowered.jpg) Folded back along itself |
| ![Arm folding](docs/photos/25-crossing-arm-folding.jpg) Another fold | |

### The build

| | |
|---|---|
| ![Crossbuck mast build](docs/photos/06-crossbuck-mast-build.jpg) Crossbuck mast: two 12-LED ring lamps; round yellow advance sign on the second post | ![Bench test](docs/photos/05-bench-test-setup.jpg) Bench test: ESP32 board, strip, amp, 4 Ω speaker |
| ![ESP32 board](docs/photos/03-esp32-expansion-board.jpg) ESP32-WROOM-32D on a G/V/S expansion board | ![NS4168 amp](docs/photos/01-ns4168-amp-board.jpg) NS4168 amp board: G / V / BCL / LRC / DIN |
| ![Built assembly](docs/photos/07-built-assembly.jpg) The working parts: electronics in a clear case, a metal tube up to the bell, and the LED strip | ![Speaker and bell](docs/photos/10-speaker-and-bell.jpg) The speaker sits beside a real bell |
| ![Wiring](docs/photos/08-esp32-wiring-underside.jpg) ESP32 wiring from underneath, with lever connectors for 5 V, ground and LED data | ![ESP32 and amp](docs/photos/09-esp32-and-amp-in-case.jpg) ESP32 and NS4168 amp in the clear case |
| ![Strip input](docs/photos/02-strip-input-pads.jpg) Strip input end: GND / Din / +5V | ![Strip wiring](docs/photos/04-strip-wiring-lever-connectors.jpg) White/grey = GND, green (330 Ω inline) = Din, red = +5V |

### Web page (phone)
| | | |
|---|---|---|
| ![Kid page](docs/photos/ui-1_idle_full.png) Kid page | ![Steam coming](docs/photos/ui-2_steam_coming.png) A train is coming | ![Wave at the caboose](docs/photos/ui-3_wave_caboose.png) Wave at the caboose |
| ![Train Conductor Settings](docs/photos/ui-4_conductor_settings.png) Train Conductor Settings | | |

### Game controller

An original SNES controller, hardwired to the ESP32, runs the crossing. Print the map and keep it with the signal: [Crossing Controller map](docs/controller-map.md). For the young engineer: [the Engineer's Handbook](docs/kids-manual.md) ([printable PDF](docs/kids-manual.pdf)), a kids' guide to every button and feature.

![Crossing Controller map: what every button does](docs/photos/controller-map.png)

## Quick start

1. Build it as shown in [the instructions](docs/instructions.md#wiring).
2. Copy `src/local_config.example.h` to `src/local_config.h` if you want to change any build
   settings. (The name at the top of the page is set on the page itself: Train Conductor Settings,
   **Name**.)
3. Flash it with PlatformIO (`pio run -t upload`), or run `flash.ps1` on Windows.
4. Power it from a 5 V 2 A USB supply. Join the Wi-Fi **RR_Crossing** (password **RR123456**) and
   open http://192.168.4.1, or use the game controller. A phone that joins is offered your home
   Wi-Fi networks, like a WLED light; once it has joined one, the page is at http://crossing.local/
   (see [where to find the crossing's page](docs/instructions.md#where-to-find-the-crossings-page)). Step by step for phones and computers:
   [Connecting a phone or computer](docs/instructions.md#connecting-a-phone-or-computer).

### Ready-made firmware

No toolchain needed: [the latest release](https://github.com/wilcox101-maker/ESP32-Railroad-Crossing-Signal/releases/latest)
has two files.

- **`railroad-crossing-vX.Y-full.bin`** for a new board: write it at address `0x0` with
  [esptool](https://github.com/espressif/esptool), for example
  `esptool.py --chip esp32 write_flash 0x0 railroad-crossing-v1.0-full.bin`.
- **`railroad-crossing-vX.Y-update.bin`** for a board already running this firmware: upload it in
  the page's **Firmware update** card.

They are built with the default settings: the header says "Railroad Crossing" until you change it
under Train Conductor Settings, **Name**, and the controller
uses the pins in [the instructions](docs/instructions.md#game-controller). For other settings,
build from source (`pio run -e release` makes the same binary).

Toolchain: PlatformIO, `espressif32@6.9.0` (Arduino-ESP32 2.0.17 / ESP-IDF 4.4), Adafruit
NeoPixel 1.12.x. It uses the legacy `driver/i2s.h` API.

The sound engine is plain C++ headers, so it also builds on a PC: `tools/tests` holds the
checks for sounds taking turns and for the controller, and `tools/bell-analysis/host_render.cpp`
writes every sound to a WAV file for listening and level checks.

## Licence and credits

Open source under the [MIT License](LICENSE): code, documents and photos are free to use,
change, share and build on. The libraries it builds with (Arduino-ESP32, Adafruit NeoPixel)
keep their own licences.

The sounds are synthesised in code; the field recordings used to measure them are credited in
[docs/bell-measurements.md](docs/bell-measurements.md) and are not included here.
