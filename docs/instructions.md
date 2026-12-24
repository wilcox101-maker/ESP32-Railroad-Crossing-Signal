# Build and use instructions

## Contents
1. [Parts](#parts)
2. [Wiring](#wiring)
3. [Building the mast](#building-the-mast)
4. [Software and flashing](#software-and-flashing)
5. [First use](#first-use)
   - [Connecting a phone or computer](#connecting-a-phone-or-computer)
   - [Where to find the crossing's page](#where-to-find-the-crossings-page)
   - [Putting it on your home Wi-Fi](#putting-it-on-your-home-wi-fi)
6. [Game controller](#game-controller)
7. [The web page](#the-web-page)
8. [Train Conductor Settings](#train-conductor-settings)
   - [Idle eyes](#idle-eyes)
   - [Night sounds](#night-sounds)
   - [My sounds](#my-sounds)
9. [Troubleshooting](#troubleshooting)
10. [HTTP API](#http-api)

## Parts

| Part | Used here | Notes |
|---|---|---|
| ESP32 board | ESP32-WROOM-32D dev board (CP2102 USB) on a G/V/S expansion board | Any classic ESP32 dev board works |
| LEDs | 24 × WS2812B (two 12-LED rings or strip lengths) | LED 1-12 = left lamp, LED 13-24 = right lamp |
| Amplifier | NS4168 I2S mono class-D module (pins G / V / BCL / LRC / DIN) | CTRL is tied on this module |
| Speaker | 4 Ω, 3 W | The firmware limits output to about 2.5 W peak |
| Controller | Original SNES controller | Hardwired to the ESP32, 5 wires. See [Game controller](#game-controller) |
| Power | 5 V 2 A USB supply | Shared by the ESP32, LEDs and amplifier |
| Small parts | 330 Ω resistor (LED data line), 1000 µF capacitor (across the LED supply), lever connectors | A 74AHCT125 level shifter on the LED data line is recommended |
| Mast and base | Reclaimed wood, crossbuck sign, optional round yellow advance-warning sign | |

## Wiring

| Function | ESP32 GPIO | Notes |
|---|---:|---|
| WS2812B data in | 13 | Through the 330 Ω resistor |
| NS4168 BCLK | 26 | |
| NS4168 LRCLK | 25 | |
| NS4168 DIN (data) | 22 | |
| NS4168 CTRL | – | Tied on this module (`AMP_CTRL_PIN -1`). To drive it, use a free GPIO |
| SNES controller | 18, 19, 21 | Clock, latch, data; powered from 3V3. See [Game controller](#game-controller) |
| Trigger input | – | Off in this build (`TRIGGER_PIN -1`). Set a GPIO in `src/config.h` to use a track detector or relay contact |

**Power:**
- **Supply:** 5 V to the LED strip, the amplifier and the ESP32's 5 V pin, all on one common ground.
- **Capacitor:** put the 1000 µF capacitor across the strip's 5 V input.
- **LED current:** the firmware estimates it every frame and keeps it under 850 mA. That
  leaves room on a 2 A supply for Wi-Fi peaks and the amplifier. Red-only patterns at full
  brightness draw about 0.3 A.

**Pin choice:**
- **Safe pins:** none of the pins used is a strapping pin (0, 2, 5, 12, 15) or a flash pin (6-11)
  (ESP-IDF GPIO reference).
- **Controller data (21):** it has an internal pull-up, so it reads "no buttons" if a wire comes loose.

## Building the mast

- **Lamps:** the two 12-LED lamps go side by side under the crossbuck, left lamp = LEDs 1-12.
- **Bell and speaker:** in this build the speaker is mounted beside a real bell at the top of a metal
  tube, so the ringing comes from the right place ([photo](photos/10-speaker-and-bell.jpg)).
- **Controller:** its cable runs to the ESP32 and is wired to it directly.
- **Electronics:** the ESP32 and the amplifier, here in a clear case ([photo](photos/07-built-assembly.jpg)), with the USB socket reachable for power
  and updates.
- **White "safe" lamp:** some country styles use a white lamp, made from the centre four
  LEDs of each lamp (LEDs 5-8 and 17-20).

## Software and flashing

1. **Install** [PlatformIO](https://platformio.org/) (in VS Code, or the command-line tool).
2. **Clone** this repository.
3. **Local settings:** copy `src/local_config.example.h` to `src/local_config.h`, then set:
   - `SITE_NAME`: the starting name in the web page header. You can change the name later on the
     page itself (Train Conductor Settings, **Name**).
   - Optional: `AP_SSID` / `AP_PASSWORD` for a private Wi-Fi name and password (8-63 characters).
     Without them the crossing uses **RR_Crossing** / **RR123456**.
   - Optional: `STA_SSID` / `STA_PASSWORD`: a home Wi-Fi to try on the very first start. It's easier
     to set it on the web page, see [Putting it on your home Wi-Fi](#putting-it-on-your-home-wi-fi).

   `local_config.h` is never committed, so your names and passwords stay on your computer.
4. **Flash:**
   - With PlatformIO: `pio run -t upload` (the port is set in `platformio.ini`).
   - On Windows: run `.\flash.ps1`, or `.\flash.ps1 -Port COM9` for another port.

   `flash.ps1` builds, uploads and then shows the boot log.

   **Over Wi-Fi**, once the crossing runs this firmware: `.\flash.ps1 -Ota` (PC and crossing on the
   same Wi-Fi; it finds `crossing.local`, or add `-Target` and the crossing's address). Or, with no
   PlatformIO: build the `.bin` (`.pio/build/esp32dev/firmware.bin`) and use **Firmware update** in
   Train Conductor Settings. Both ask for the update password, which is the Wi-Fi password
   **RR123456** unless you set `OTA_PASSWORD` in `local_config.h` (then pass `-Password`). The
   board keeps two firmware slots, so a cut-off update leaves the old one running. The crossing goes
   quiet and dark while it updates, then restarts.
5. **Serial log:** run `.\monitor.ps1` (or `pio device monitor`) at 115200 baud.

## First use

1. Power the board. The crossing always starts **off** (clear). Settings from last time are
   kept.
2. Press **START** on the controller: the lamps flash and the bell rings. Press it again to stop.
3. **For the phone page:** see [Connecting a phone or computer](#connecting-a-phone-or-computer).

## Connecting a phone or computer

Until it's on your home Wi-Fi, the crossing makes its own Wi-Fi network. It has no internet; it is
just for the crossing. Phones usually open the crossing's page by themselves when they join it.

| | |
|---|---|
| **Wi-Fi name** | `RR_Crossing` |
| **Password** | `RR123456` |
| **Web page** | http://192.168.4.1 |

To change the name or password, set `AP_SSID` / `AP_PASSWORD` in `src/local_config.h` and flash again.
The password must be **at least 8 characters** (up to 63): that is the Wi-Fi (WPA2) rule, and the
ESP32 will not start its Wi-Fi with a shorter one. The build stops with a message if it is too short.

**iPhone or iPad**
1. Open **Settings**, then **Wi-Fi**, and tap **RR_Crossing**.
2. Type the password `RR123456` and tap **Join**.
3. It may say *No Internet Connection*. That's normal: stay connected.
4. Open **Safari** and go to **192.168.4.1**.
5. Optional: tap **Share**, then **Add to Home Screen**, for a crossing button on the home screen.

**Android phone or tablet**
1. Open **Settings**, then **Wi-Fi** (or **Network & internet**), and tap **RR_Crossing**.
2. Type the password `RR123456` and tap **Connect**.
3. If it asks *"This network has no internet access. Stay connected?"*, choose **Yes** / **Keep**.
4. Open **Chrome** and go to **192.168.4.1**.
5. Optional: menu ⋮, then **Add to Home screen**.

**Windows computer**
1. Click the Wi-Fi icon at the bottom right of the screen and pick **RR_Crossing**.
2. Click **Connect**, type `RR123456`, and click **Next**.
3. Open a web browser and go to **http://192.168.4.1**.

**Mac**
1. Click the Wi-Fi icon at the top right of the screen and pick **RR_Crossing**.
2. Type `RR123456` and click **Join**.
3. Open Safari and go to **http://192.168.4.1**.

**If the page won't open:**
- Check you're still on **RR_Crossing**. Phones sometimes switch back to a Wi-Fi with internet.
- Turn off mobile data for a moment. Some phones send web pages over mobile data when the Wi-Fi
  has no internet.
- Type the address exactly: **192.168.4.1**, with dots, not commas.
- Power the crossing off and on, and wait 5 seconds for the Wi-Fi to appear.

## Where to find the crossing's page

| The crossing is on | Wi-Fi to use on your phone or computer | Address |
|---|---|---|
| Its own Wi-Fi | **RR_Crossing** (password `RR123456`) | **http://192.168.4.1** always |
| Your home Wi-Fi | your home Wi-Fi | **http://crossing.local/**, or the address your router gave it |

On your home Wi-Fi the router picks the address (something like `192.168.1.23`), and it can change.
Find it in any of these places:
- the Wi-Fi setup page and the **Wi-Fi** card show it right after joining;
- the task bar at the top of the page shows it;
- your router's list of devices, under the name `crossing`;
- the serial log at power-up: `[wifi] on <name>  http://<address>/`.

Tip: in your router, reserve that address for the crossing so it never changes.

## Putting it on your home Wi-Fi
The crossing can join your home Wi-Fi, like a WLED light: then any phone or computer at home can
open it, with no network switching.

1. Join **RR_Crossing** with a phone. While the crossing isn't on a home Wi-Fi, the phone pops up
   the crossing's **Wi-Fi setup page** by itself, listing the Wi-Fi networks near the crossing. If no
   network is in range, it goes straight to the play page. (It is
   also at http://192.168.4.1/wifi, and the same controls are on the **Wi-Fi** card in Train
   Conductor Settings.)
2. Tap your home Wi-Fi in the list, or type its name. The crossing needs 2.4 GHz Wi-Fi.
3. Type the home Wi-Fi password and tap **Join this Wi-Fi**.
4. Or tap **Skip: just play with the crossing** to use it on RR_Crossing as before.
5. The crossing joins, and its own **RR_Crossing** Wi-Fi turns off. If a phone was on RR_Crossing,
   it stays on for 30 more seconds so the card can show the crossing's new address.
6. Put the phone back on your home Wi-Fi and open **http://crossing.local/**. If that doesn't open
   (some Android phones), use the address the card showed, or look for `crossing` in your router's
   list of devices.

**How it decides, the way WLED does:**
- No home Wi-Fi saved: **RR_Crossing** is on.
- Home Wi-Fi saved: it joins at power-up. If it isn't connected after 12 seconds, **RR_Crossing**
  comes on, and it keeps trying the home Wi-Fi every 18 seconds (every 5 minutes while a phone is on
  RR_Crossing, so that phone isn't knocked off).
- On the home Wi-Fi: **RR_Crossing** is off. If the home Wi-Fi goes away for 12 seconds, it comes back.

To go back to RR_Crossing only, tap **Forget it** on the Wi-Fi card. The home Wi-Fi name and
password are kept on the board only. A settings reset (on the page, or SELECT + START on the
controller) keeps them.

## Game controller

The original SNES controller is hardwired: the five wires in its cable go straight to the ESP32. It runs the crossing, the trains, the
volume and the main sounds without a phone. Night sounds, the other horn signals, the bell choice, the
Signal box tune, adding My sounds and the settings are on the phone page only.

The firmware also knows an original NES controller and tells the two apart by itself.

| Wire | SNES pin | SNES usual colour | NES usual colour | ESP32 |
|---|---|---|---|---|
| Power | 1 | White | White | **3V3** (not 5V: that could damage the ESP32) |
| Clock | 2 | Yellow | Red | 18 |
| Latch | 3 | Orange | Orange | 19 |
| Data | 4 | Red | Yellow | 21 |
| Ground | 7 | Brown | Brown | GND |

**SNES plug:** pins 1-4 are the group of four, pins 5-7 the group of three by the rounded end.
Pins 5 and 6 are not used.

Colours vary, especially on clones and extension cables, and red and yellow are swapped between
SNES and NES. Check each wire against the plug with a multimeter first
([SNES pinout](https://connectorbook.com/hardwarebook/connector/userinput/snescontroller.html),
[NES pinout](https://consolemods.org/wiki/NES:Connector_Pinouts)). Adafruit also
[runs a SNES pad at 3.3 V](https://learn.adafruit.com/super-nintendo-usb-controller).

| Button | What it does |
|---|---|
| **Start** | Crossing on / off. Off also stops every sound |
| **Right / Left** | The next / previous train comes by |
| **Up / Down** | Volume. Hold to keep going; with the crossing off, the bell strikes once so you can hear it |
| **A** | Diesel horn, crossing call |
| **B** | Steam whistle, crossing call |
| **X** | "All aboard!" (NES: Select + A) |
| **Y** | Engine bell (NES: Select + B) |
| **L** | "Look out!" warning horn |
| **R** | Choo-choo |
| **Select** | Next crossing style |

A printable, kid-friendly picture of these buttons: [Crossing Controller map](controller-map.md).

**Hold Select for more sounds (SNES):** A diesel engine, B grinding brakes, X coupling cars,
Y clickety-clack, L station chime, R air brakes.

**Night sounds:** hold **Select** and press **Down**. Night sounds start with no time limit, with the
sounds and campfire last chosen on the page. The same again, or Start, stops them. (This works on
an NES controller too.)

**My sounds (SNES):** hold **L + R** together, then A, B, X, Y play your own sounds 1-4, Up, Right, Down,
Left play 5-8, and Select and Start play 9 and 10 (see [My sounds](#my-sounds)). Because of this, L
or R alone acts 0.15 s after the press.

**Reset:** hold **Select + Start** for 5 seconds. Everything goes back to the defaults, the same as
*Reset all settings* on the web page: crossing off and quiet, style #1, default volume. The voice says
"Reset!" when it is done. The Wi-Fi settings do not change.

## The web page

A header stays at the top while you scroll, so its controls are always in reach:
- **ON / OFF:** OFF stops everything at once: the crossing, any train, horns, whistles, bells
  and the voice.
- **Reset:** puts every setting back to the defaults. It asks first. Wi-Fi, My sounds and the eye
  calibration stay.
- **Volume:** a big slider for all sounds. It is saved.

The header also shows the name, whether the crossing is active, and a **task bar** about the board (swipe it sideways for the rest):

| On the task bar | Meaning |
|---|---|
| 📶 name and bars, or 📡 RR_Crossing | The home Wi-Fi it's on and its signal, or its own Wi-Fi |
| `192.168.x.x` | The crossing's address right now |
| 🔊 60% | Volume |
| 💾 126 KB free | Free memory |
| ⏱ 2h 14m | Time since it was powered up |
| v1.0 | Its firmware version |

Under the header, the **two lamps** are drawn as rings of 12 LEDs, placed where the LEDs really
sit (from the eye calibration). They follow the crossing's flashing, and when the eyes, the
campfire or the calibration spot are on, they show the real LEDs live.

Below that, the page is for a young child:
- **Status banner:** says what is happening, for example "The steam train is coming!",
  "Here it goes!", "Wave at the caboose!" (freight train only) or "Bye-bye, freight train!"
- **The eyes:** **Wake up the eyes** shows the [idle eyes](#idle-eyes) straight away, for two
  minutes or until anything is pressed.
- **Night sounds:** a sleepy night by the tracks, with a sleep timer. See [Night sounds](#night-sounds).
- **My sounds!:** appears once you have added recordings of your own (see
  [Train Conductor Settings](#train-conductor-settings)). One button per sound.
- **Pick a train!:** six picture buttons. Each plays a whole scene:
  1. The crossing comes on.
  2. The train approaches with its horn or bell getting higher and louder.
  3. It passes with wheel clicks and rumble.
  4. It leaves, and the crossing clears.
- **Pick a crossing!:** 11 flag buttons. One tap switches the lights and bell to that country
  and turns the crossing on. The current one is outlined in yellow.
- **Train talk!:** the 11 horn signals engineers really use, from "Look out!" to "Backing up".
  Pick one of 4 horns first (diesel, steam, passenger, Europe). The dots and dashes on each
  button show the short and long blasts.
- **Pick a bell!:** all 13 bells. A tap rings the bell for 3 seconds and makes it the
  crossing's bell. Picking a crossing brings back that country's own bell.
- **Make a sound!:** horn, steam whistle, engine bell, crossing bell, choo-choo, clickety-clack,
  air brakes, grinding brakes, diesel engine, coupling cars, station chime, "All aboard!" (a
  spoken "All aboard!" and then the conductor's whistle), and the **Signal box tune**, an
  original 24-second melody on a soft wooden marimba sound: gentle, then darker and climbing to a
  loud high point, then calm again (`POST /api/tune`).

## Train Conductor Settings

Tap **Train Conductor Settings** to open:

| Card | What it does |
|---|---|
| Status | Live state, LED current, and a lamp test (steady) |
| Auto demo | A random train every ~2-60 minutes while idle (off by default; saved) |
| Country preset | The 11 crossing styles, the same as the flag buttons |
| Lights | Pattern (alternating, alternating with gap, unison, double-flash, wig-wag sweep, UK amber-then-red, German amber-then-red), colour, speed, brightness, LED or incandescent fade, white "safe" lamp, amber time |
| Bell | Bell on/off, volume, strike rate, tune, strike in time with the lamps, silence after N seconds |
| Timing & settings | Auto-clear after N seconds, trigger clear delay, **Reset all settings** (the same as **Reset** in the header) |
| Eye calibration | Line the two lamp rings up so the eyes and campfire agree. See [Eye calibration](#eye-calibration) |
| My sounds | Add up to 10 of your own sounds, 5 seconds each. See [My sounds](#my-sounds) |
| Name | The name at the top of the page and on the browser tab, up to 32 characters: for example a child's own railroad. It is saved on the board and a settings reset keeps it. Clear the box and save to go back to the built-in name |
| Restart | Turns the crossing off and on again, like pulling the plug, after asking first. Nothing is lost, and it is back in about 10 seconds |
| Firmware update | Send a new firmware `.bin` over Wi-Fi, with the update password |
| Wi-Fi | Join your home Wi-Fi (find networks, name, password), or forget it. See [Putting it on your home Wi-Fi](#putting-it-on-your-home-wi-fi) |

- **Saving:** settings save automatically.
- **Custom:** changing a light or bell setting by hand switches the style to *Custom*.

## Idle eyes

Leave the crossing alone for a minute and the two lamps come alive as a pair of **eyes**. A big
pupil on each ring is three LEDs (colour, white, colour) on an otherwise dark ring, and the colour drifts through the whole
rainbow every 45 seconds. What they do, at random:

- look around, look up, look down;
- the middle LED of each pupil is always white, and the LED each side of it takes the rainbow
  colour;
- blink, blink twice, or a slow sleepy blink: the lid comes down from the top of the ring to the
  bottom, wiping the pupil out, and the closed eye shows as a lit arc along the bottom of the
  ring (LEDs 1 to 3 and 10 to 12) before it opens again;
- **wink** with one eye or the other, the same way;
- now and then, for a moment, go cross-eyed, or roll right round;
- open wide in surprise.

Anything puts the lamps straight back to normal: a tap on the page, any controller button,
a train, or the crossing turning on. The eyes come back after another quiet minute.
They don't appear while night sounds play (the campfire is on then).

To switch them off: **Train Conductor Settings**, **Lights**, untick **Idle eyes**.

### Eye calibration

Each lamp is a ring of 12 LEDs, and how a ring was mounted (turned a little, or facing the other
way) decides which LED is "up". If the two eyes don't look the same way, line them up once in
**Train Conductor Settings**, **Eye calibration**:

1. Tap **Start (up)**. Each lamp shows one green spot. It should point straight up.
2. If a lamp's spot is off, tap its **Turn** buttons until it points up. Each tap is half an LED.
3. Tap **Left**, then **Right**. Both spots should move to the same side as the button says.
4. If one lamp's spot goes the wrong way, tap **Flip** for that lamp, then repeat steps 1 and 2 for it.
5. Tap **Done**.

**Match the brightness:** if one lamp looks a little brighter than the other, tap **Left dimmer**
or **Right dimmer** to turn the brighter one down 1 % at a time (up to 20 %). This happens when
the second ring sits at the end of a long, thin lead: its supply voltage is a little lower, which can
leave it slightly dimmer. The proper cure is a
thicker 5 V and ground lead to the second ring, or a second feed straight from the supply; the
trim only hides a small difference. At very dim levels a 1 % step is smaller than the LEDs can
show.

It is saved on the board as you go, and a settings reset keeps it. The eyes and the campfire
both use it. The defaults suit the first build (seen from the front, the right ring has LED 1 at 6 o'clock and
runs clockwise; the left ring runs anticlockwise from 5 o'clock).
## Night sounds
A calm soundscape for bedtime, different every time, with a sleep timer.

- **How long:** tap **15m**, **30m**, **1h**, **2h** or **∞** (until you tap **Stop**). When the time is up it fades out slowly, over about 20 seconds.
- **What you hear:** tap the pictures to switch each layer on or off. Your choice is remembered.

| Layer | What it is |
|---|---|
| 🦗 Insects | Field crickets chirping, and a katydid |
| 🐸 Frogs | Spring peepers, and now and then a bullfrog |
| 🌬️ Wind | Weather that changes by itself: calm spells, breezes and gusts |
| 🌧️ Rain | Showers that come and go: dry spells, light rain and downpours, a minute or two each |
| ⛈️ Thunder | A far-off rumble every minute or two |
| 🦉 Animals | One call at a time from far away: a great horned owl (sometimes a second owl answers), wolves howling, coyotes yipping, crows |
| 🚂 Far trains | Every few minutes a train a mile off: a horn, a whistle, an engine bell or clickety-clack, soft and muffled |
| 🔥 Campfire | The lamps become a campfire while the night sounds play. The bottom LED of each ring is the white-hot heart. The other LEDs are pairs climbing each side from it, with one at the tip (where the bottom is comes from the eye calibration): yellow next to the heart, then orange, then deep red, each LED flickering by itself so the edge of the flame dances. Now and then a spark climbs to the tip. Its brightness follows the volume: the volume setting sets how bright the fire is overall (a quarter at 0, full at 100), and the sound of the moment moves it, so thunder makes it flare and quiet spells let it sink |

The crossing still works: buttons and sounds play over the night sounds, and **OFF** on the
page stops everything, night sounds included. Start on the controller does too, but while the crossing is
off the first press turns it on, so press twice. All of it is synthesised; which numbers
come from published measurements and which are by ear is in
[history and accuracy](history-and-accuracy.md#night-sounds).

## My sounds
The crossing can keep **10 sounds of your own**, up to **5 seconds** each: a grandparent's voice,
a real train you recorded, anything. They get their own **My sounds!** buttons on the page, and
they take turns with the other sounds.

1. Open **Train Conductor Settings**, then **My sounds**, and type a short name in a free row.
2. **On an iPhone or iPad, the best way is a voice memo** (tried on an iPhone, and it works):
   record it in **Voice Memos**, trim it so the part you want comes first, tap **Share**, then
   **Save to Files**. On the page tap **📁** and pick it from Files. Voice memos live inside the
   Voice Memos app, so the page cannot see one until it is saved to Files.
   **On other phones:** tap **🎙** to record, or **📁** to pick a sound file already on the device
   (m4a, mp3, wav; a video with sound works too). On an iPhone or iPad the record button shows as
   **🎥** and opens the camera: a short video works, and only its sound is kept.
3. The page keeps the first 5 seconds, makes it as loud as it can be without distortion, converts
   it, and sends it. The crossing plays it once so you can check.
4. **▶** plays a sound, **✕** deletes it, and 🎙 or 📁 on a used row replaces it.

What **🎙** does depends on the phone. The page can only ask the phone to record (a file input
with the `capture` hint): Android opens a recorder app, and some iPhones offer a recorder or the
camera's video recorder (a video's sound works), while others show only the file picker. If yours
does, record with the phone's own recorder first (Voice Memos on iPhone, then **Share**, then
**Save to Files**) and use **📁**.

Why not record inside the page? Browsers only let a page listen to the microphone on a secure
(https) page, and the crossing's page is plain http on your own network.
Technical: sounds are stored as mono 16 kHz 8-bit mu-law (ITU-T G.711), 80 KB for 5 seconds, in
the board's 1.4 MB file area, so all ten fit. A settings reset keeps them.

## Troubleshooting
| Symptom | Check |
|---|---|
| Red shows as green | The LEDs may be RGB rather than GRB: change `NEO_GRB` to `NEO_RGB` in `src/main.cpp` |
| No sound | Volume above 0 and the bell enabled, then the amplifier wiring (BCLK 26, LRCLK 25, DIN 22) and its 5 V supply |
| Sound distorts or the board resets at loud volume | Use a 2 A or better supply, add the 1000 µF capacitor, and keep LED brightness moderate |
| No `RR_Crossing` Wi-Fi | Wait 5 seconds after power-up, then check the serial log for `[wifi] AP ...` |
| Page loads but buttons do nothing | Reload the page. The phone must stay on the same Wi-Fi as the crossing |
| Can't find the page after joining home Wi-Fi | Try http://crossing.local/, the address the Wi-Fi card showed, or the router's device list. Or switch the crossing off and on: if it can't reach the home Wi-Fi within 12 seconds, RR_Crossing comes back |
| A train arrives on its own | The auto demo is on: set it to Off in Train Conductor Settings |
| Lamps too dim | Raise brightness. If "power-capped" shows in the status, the 850 mA LED limit is in force |

## HTTP API

- `GET /api/state`: every setting and the live state, as JSON.
- `GET /api/bells`, `/api/presets`, `/api/trains`, `/api/horncalls`: the lists of bell voices,
  crossing styles, trains and horn signals.
- `POST|GET /api/set?...`: any subset of settings, for example
  `mode=1&preset=3&vol=60`. `mode` is 0 = clear, 1 = active, 2 = lamp test, and
  `demo=N` sets the auto demo to every ~N minutes (0 = off).
- `POST /api/scene?type=N`: train N comes by. `?stop=1` stops everything.
- `POST /api/horn?type=0-3&call=N`: horn 0 = diesel K5LA, 1 = steam whistle,
  2 = passenger P3, 3 = European two-tone, playing horn signal N.
- `POST /api/bell?type=N`: make bell N the crossing's bell and ring it for 3 seconds.
- `POST /api/strike`: the crossing bell. `POST /api/locobell`: the engine bell.
  `POST /api/allaboard`: the voice and whistle.
- `POST /api/fx?type=0-6`: choo-choo, air brakes, grinding brakes, clickety-clack, coupling cars,
  diesel engine, station chime.
- `POST /api/reset`: back to the defaults.
- `POST /api/restart`: restart the board; everything saved is kept.
- `POST /api/name` with `name=`: the page header name (up to 32 characters; `<`, `>`, `"`, `&` and `\` are
  dropped).
- `POST /api/eyes`: wake the idle eyes now. `GET /api/leds`: what the 24 LEDs show right now, as
  `RRGGBB` hex. `POST /api/eyecal`: eye calibration (`eye=0|1` with `turn=-1|1` or `flip=1`,
  `dir=0..11` for the test spot, `match=1|-1` to dim the left or right ring 1 %, `done=1`).
- `POST /api/night?min=N`: night sounds for N minutes (0 stops, 9999 has no limit).
  `layers=<bits>` picks the layers (1 insects, 2 frogs, 4 wind, 8 rain, 16 thunder, 32 animals,
  64 far trains) and `light=0|1` the campfire in the lamps.
- `GET /api/clips`: the ten My sounds slots (name, length) and free space.
  `POST /api/clip/play?slot=N` plays one, `POST /api/clip/delete?slot=N` deletes one, and
  `POST /api/clip?slot=N&name=...` saves an uploaded file of raw 16 kHz mu-law (5 s at most).
- `GET /wifi`: the Wi-Fi setup page.
- `GET /api/wifi`: Wi-Fi status (home Wi-Fi name, connected, address, whether RR_Crossing is on).
  The password is never sent back.
- `GET /api/wifi/scan`: nearby Wi-Fi networks. The first call starts a scan and answers
  `{"scanning":true}`; ask again until the list comes.
- `POST /api/wifi/save?ssid=...&pass=...`: join that home Wi-Fi (password empty or 8-63 characters).
- `POST /api/wifi/forget`: forget the home Wi-Fi and go back to RR_Crossing.
- `POST /update?pw=<update password>`: a firmware `.bin` as a file upload (multipart). The crossing
  restarts on success. PlatformIO's `espota` upload (port 3232) is there too, but the PC's firewall
  must let the crossing connect back.
