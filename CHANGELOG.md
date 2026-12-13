# Changelog

DRIFTLAND's releases. The packages are on the releases page; the [FM-1 Firmware Hub](https://thefirmwarehub.com)
installs them. Identity: FM-1_37438 for every version.

## 0.2

- A new identity, FM-1_37438 ("DRIFT" on a phone keypad). 0.1's FM-1_947 lies in Bytemania's range on the Firmware
  Hub, so installers could mistake one for the other. Nothing else changed: same sounds, scenes and controls.

## 0.1

The first one.

- Eight scenes to drift through: MEADOW, DUSK, NIGHT LAKE, SNOWFALL, MESA, MISTY PINES, AURORA, ORBIT. Each has its
  own pixel landscape, key, tempo, sounds and beat.
- Nothing can sound wrong: the 7 keys on the left play whole 7th chords of the scene's key, the 20 on the right a
  melody that stays in key.
- PLAY starts a dusty beat (LOFI, BOSSA, DREAMY or NO DRUMS) with a bass that follows the chord; SEQ (DRIFT) plays
  chords and melody by itself.
- Melody sounds CHIP, FLUTE, BELL, KALIMBA, DREAM; chord sounds KEYS, PAD, GLOW.
- Knobs: TAPE (wobble, crackle, hiss, and a VHS screen), SPACE (echo and reverb), DRIFT (how busy it plays), TONE.
- HOLD latches chords, ARP plays them as arpeggios. MIDI in plays the melody sound; program change picks the scene;
  a MIDI clock leads. Notes from the keys go out over USB-MIDI. USB audio into any DAW.
- Built on Dinghy 0.6.1 (zvenson), on Felucca and SLOOP. Runs on newer FM-1s (flash 0xB36014) too.
