# DRIFTLAND

**A cozy lo-fi landscape for the M-VAVE FM-1.**

Drift through eight pixel places, each with its own key, tempo and little band. You don't need to know any music
theory. The seven keys on the left play whole jazzy chords, and the twenty on the right play a melody that always
stays in key. Press PLAY for a dusty beat, press SEQ and it plays by itself, and the landscape moves with the
music.

<p align="center"><img src="docs/scenes.png" width="720" alt="The eight scenes: MEADOW, DUSK, NIGHT LAKE, SNOWFALL, MESA, MISTY PINES, AURORA, ORBIT"></p>

## How to play

| | |
| --- | --- |
| **F3 to B3** (the 7 keys on the left) | **Chords**: one finger plays a whole 7th chord of the scene's key |
| **C4 to G5** (the other 20 keys) | **Melody**: every key is in key |
| **PLAY** | The beat on or off. Drums, plus a bass that follows your chord |
| **SEQ** | **DRIFT**: it plays chords and melody by itself (and starts the beat) |
| **FX** | Beat style: LOFI, BOSSA, DREAMY, NO DRUMS |
| **ENV** | HOLD: a chord key keeps playing after you let go. Tap it again to stop |
| **ARP** | Play the chord as an arpeggio |
| **OCT- / OCT+** | The melody's octave |
| **PRESETS** (big knob) | The scene |
| **ALGORITHM** | Melody sound: CHIP, FLUTE, BELL, KALIMBA, DREAM |
| **SELECT** | Chord sound: KEYS, PAD, GLOW |
| **Knob 1** TAPE | Wobble, crackle and hiss (and a VHS look on screen when you turn it up) |
| **Knob 2** SPACE | Echo and reverb |
| **Knob 3** DRIFT | How busy the autoplay is |
| **Knob 4** TONE | Dark to bright |
| **REC** | Tap the tempo |
| **EDIT** | This help, on the screen |
| **GLO** | Settings: MIDI channel, sync, tempo |
| **HOME** | Back to the scene |

### The scenes

| Scene | Key | Tempo | Sounds | Beat |
| --- | --- | --- | --- | --- |
| MEADOW | F major | 80 | CHIP and KEYS | LOFI |
| DUSK | D lydian | 72 | DREAM and PAD | DREAMY |
| NIGHT LAKE | A dorian | 68 | BELL and KEYS | LOFI |
| SNOWFALL | Bb major | 70 | KALIMBA and GLOW | DREAMY |
| MESA | E mixolydian | 86 | CHIP and KEYS | BOSSA |
| MISTY PINES | D dorian | 74 | FLUTE and PAD | LOFI |
| AURORA | C lydian | 64 | DREAM and GLOW | DREAMY |
| ORBIT | C# minor | 60 | BELL and PAD | NO DRUMS |

Changing the scene brings its own sounds, beat and tempo. You can change any of them afterwards. Your settings are
saved a couple of seconds after you stop playing.

### MIDI and USB

Notes from a MIDI keyboard (USB or the TRS jack) play the melody sound. Program change 0 to 7 picks the scene. A MIDI
clock leads the tempo. The keys send their notes out over USB-MIDI, and the FM-1 shows up as a USB audio input, so
you can record it straight into a DAW.

## Install

From the [FM-1 Firmware Hub](https://thefirmwarehub.com) in Chrome or Edge: connect the FM-1, find DRIFTLAND, press
Install. To go back, install any other firmware the same way, or the official V15. If an install gets stuck, hold
**OCT-** while switching the FM-1 on (the USB rescue), then install again.

Or a file from the [releases](../../releases) with the installer here (Python 3, the FM-1 on USB and switched on):

```sh
pip3 install mido python-rtmidi
python3 tools/fm1_install.py driftland-0.1.fwsc
```

Installing firmware is at your own risk. DRIFTLAND runs on the newer FM-1s too (flash chip 0xB36014).

## Build it yourself

DRIFTLAND is built on [Dinghy](https://github.com/zvenson/dinghy), and builds the same way: Linux on x86-64 (or
Docker), Python 3 with Pillow, JieLi's toolchain and three files of the AC79 SDK.

```sh
pip3 install Pillow
tools/get_toolchain.sh
git clone --depth 1 --branch AC79NN_SDK_V1.2.1_2023-12-13 https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK.git ~/fw-AC79_AIoT_SDK
./build.sh                  # -> build/driftland.fwsc
tests/run_host.sh           # hear and see it without an FM-1: build/host/driftland.wav and screen PNGs
```

On GitHub, every push to `main` builds a test package (the Actions tab, under Artifacts). A tag `vX.Y` builds,
signs and releases one through the Firmware Hub's shared workflow. All the code is in
[`firmware/src/driftland.c`](firmware/src/driftland.c). The platform under it is documented in
[docs/API.md](docs/API.md) and [docs/RULES.md](docs/RULES.md).

## Credits and licence

DRIFTLAND by PonkFM, written with Claude. Built on Dinghy by zvenson, on [Felucca](https://github.com/hugelton/Felucca)
by Leo Kuroshita (Hügelton Instruments) and [SLOOP](https://github.com/isod89/sloop-fm1) by isod89. Every sound
is synthesized: no samples. GPL-3.0-only; who made what is in [LICENSING.md](LICENSING.md).

"M-VAVE" and "FM-1" belong to their owners. DRIFTLAND is not made or endorsed by them.
