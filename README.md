# Playroom for the M-VAVE FM-1

Playroom is a toy box firmware for little kids. Every key makes a paper cut-out animal, instrument or drum kit bounce and sing. PLAY sings nursery songs, and the key lights teach the tune. Every other button is a toy sound, and nothing can be saved or broken.

The art is drawn as paper cut-outs at 8 frames a second, like stop-motion, in a warm daytime palette that turns into a night sky for songs.

![Playroom on the browser simulator](demo/simulator.png)

![A tour of the banks](demo/tour.png)

## Banks

Turn **PRESETS** to change bank and **ALGORITHM** to pick what plays in it. Every key gives the same full-size bounce.

| Bank | Choices |
| --- | --- |
| Animals | Cow, duck, cat, dog, sheep, frog, bird, lion, pig, horse, chick, owl, elephant, donkey, goat and rooster. Keys play the call at different pitches. The pig uses a second call on the black keys. |
| Instruments | Piano, guitar, banjo, violin, xylophone, flute, trumpet and music box. |
| Drums | Toy drums, bongos, pots and pans, body band, animal drums, marching band, steel drum, and rain and thunder. The keys are split into five drums, marked by dim key lights. |
| Songs | Twinkle Twinkle, Mary's Lamb, Old MacDonald, Row Your Boat, Happy Birthday, London Bridge, Frère Jacques and Itsy Bitsy Spider. |

## Songs and teaching

Turn **SELECT** to choose a song. Press **PLAY** and Playroom sings it, lighting the current key brightly and the next one dimly. Press PLAY again to stop.

In the Songs bank with the song stopped, the next key of the tune blinks. Press it to move on. Finishing the whole song throws a party.

## Knobs and buttons

| Control | What it does |
| --- | --- |
| K1 | Size. Bigger characters with lower voices, smaller with higher. |
| K2 | Silly. Adds wobble to the voices and the art. |
| K3 | Night. Turns the sky dark and the sound warm and soft. |
| K4 | Echo. Repeats each note, and the art bounces again. |
| FX, SEL, ENV, LFO, EDIT | Boing, pop, whoosh, siren and honk. |
| GLO | Party. |
| HOME, SAVE, ARP, SEQ, REC | Yawn, ta-da, sparkle, drum roll and zap. |
| OCT−, OCT+ | Slide whistle down and up. |
| PLAY | Sing the selected song. |

Mashing six keys at once starts a party. After a minute without input, the character takes a nap and snores. Any key wakes it with a peekaboo. Volume is capped at about 70 percent of the FM-1's maximum.

## Play it in the browser

```sh
./build.sh --web
python3 tools/preview.py
```

Open the [local browser simulator](http://localhost:8814/emu/) and select **Switch on**. Click the keys or use the computer keyboard. The web build needs [Emscripten](https://emscripten.org/).

## Install on the FM-1

```sh
FM1B_TOOLCHAIN=jieli ./build.sh
python3 tools/preview.py
```

From the simulator, choose **Install on FM-1**. In Chrome or Edge, connect the FM-1 with a USB data cable, allow MIDI access, select its port if asked, and choose **Install Playroom**. Keep the cable connected until the FM-1 restarts as `FM-1_721500`. The installer sends `app/build/playroom.fwsc`.

You can also install that `.fwsc` file with [FM-Static](https://seajaysec.github.io/fm-static/). Back up other firmware's patches first. The [FM-1 Firmware Hub rescue guide](https://thefirmwarehub.com/kb/#the-usb-rescue) covers returning to stock.

The device build passes the platform size checks (334 KB image in a 581 KB slot, 20 KB RAM, 261 KB pool). It has not yet been tested on a physical FM-1.

## Build and test

`./build.sh` checks out the pinned [fm1-base](https://github.com/charlesvestal/fm1-base) platform under `.deps/` and converts `sounds/animals/*.mulaw` into `app/samples_gen.h`. `FM1B_TOOLCHAIN=jieli` uses the JieLi toolchain that `tools/setup_toolchain.sh --only jieli` and `--only ac79-sdk` fetch in fm1-base.

```sh
./build.sh --host
mkdir -p app/build/host/checks
app/build/host/playroom_host tests/smoke.txt app/build/host/checks
```

The smoke test covers banks, items, knobs, toys, the mash party, teaching, song playback, nap and wake, and drawing bounds.

## Animal sounds

The animal calls were generated with Google Gemini as 10-second clips. `tools/pick_calls.py` finds the call in each clip, removes background noise and pre-roll, and writes 8-bit mu-law at 11 kHz, about 1.3 seconds at most. `sounds/animals/picks.json` records which take was chosen.

[Third-party firmware notices](THIRD_PARTY_NOTICES.md)
