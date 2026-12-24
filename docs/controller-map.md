# 🎮 Crossing Controller

The game controller runs the crossing, with no phone needed. Print this page and keep it with the
signal.

![Controller map: what every button does](photos/controller-map.png)

The pictures are the same ones the phone page uses, so a button and its phone tile look alike.

## The buttons

| Button | Picture | What happens |
|:---:|:---:|---|
| **START** | 🚦 | The crossing turns **ON**, lights flash and the bell rings. Press again for **OFF**: everything goes quiet. |
| **SELECT** | 🚧 | A **different crossing**: 1 USA bell, 2 USA beep, 3 Japan, 4 Australia, 5 France, 6 Germany, 7 Germany 2, 8 Poland, 9 UK, 10 Russia, 11 Old wig-wag, then 1 again. |
| **▶ Right** | 🚂 | **A train comes by!** Each press brings the next train: 1 freight, 2 steam, 3 passenger, 4 bullet, 5 European, 6 trolley, then 1 again. |
| **◀ Left** | 🚃 | **Go back:** the train *before* comes by. After 3 passenger, it brings 2 steam. |
| **▲ Up** | 🔊 | **Louder.** Hold it to keep going. |
| **▼ Down** | 🔈 | **Quieter.** Hold it to keep going. When the crossing is off, the bell rings once so you can hear how loud it is. |
| **A** | 📣 | **Horn:** a diesel train blows for the crossing. |
| **B** | 💨 | **Whistle:** a steam train blows for the crossing. |
| **X** | 👋 | **"All aboard!"** the conductor calls, then the whistle. |
| **Y** | 🔔 | The **engine bell**: ding, ding, ding. |
| **L** | ⚠️ | **"Look out!"**: lots of short horn blasts, the warning signal. |
| **R** | 🚂 | **Choo-choo!**: a steam engine puffing. |

## ⭐ Secret sounds

Hold **SELECT** down, then press:

| Hold SELECT + | Picture | Sound |
|:---:|:---:|---|
| **A** | ⛽ | Diesel engine |
| **B** | 🛑 | Grinding brakes |
| **X** | 🔗 | Coupling cars |
| **Y** | 🛤️ | Clickety-clack |
| **L** | 🚉 | Station chime |
| **R** | 🌬️ | Air brakes |
| **▼ Down** | 🌙 | **Night sounds** and the campfire, all night. Press it again, or **START**, to stop. |

## 🎤 My sounds

Hold **L and R together**, then press a button to play one of your own recordings
(added on the phone page, see [My sounds](instructions.md#my-sounds)):

| Hold L + R, then | Plays |
|:---:|---|
| **A**, **B**, **X**, **Y** | My sounds 1, 2, 3, 4 |
| **▲**, **▶**, **▼**, **◀** | My sounds 5, 6, 7, 8 |
| **SELECT**, **START** | My sounds 9, 10 |

An empty number does nothing. L or R by itself still plays its own sound, a blink later.

## 🔄 Reset

Hold **SELECT + START** together for **5 seconds**. Everything goes back to the start, the same as
*Reset all settings* on the phone page: the crossing is off and quiet, the first crossing style,
the normal volume. Then the voice says **"Reset!"** The Wi-Fi settings stay the same.

## For grown-ups

- The whole kids' guide, controller and phone page: [the Engineer's Handbook](kids-manual.md).
- Wiring and parts: [Game controller](instructions.md#game-controller) in the instructions.
- The firmware also knows an original NES controller. It has fewer buttons: **Select + A** is "All aboard!" and
  **Select + B** is the engine bell. The other secret sounds and My sounds need the SNES controller.
- The picture is drawn from `tools/controller-map/controller-map.html`. To redraw it after a change,
  run `tools/controller-map/render.ps1` on Windows.