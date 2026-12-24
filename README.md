# Playroom for the M-VAVE FM-1

Playroom is a toy box firmware for little kids. Every key makes a paper cut-out animal, instrument or drum kit bounce and sing. PLAY sings nursery songs, and the key lights teach the tune. Every other button is a toy sound, and nothing can be saved or broken.

The art is drawn as paper cut-outs at 8 frames a second, like stop-motion that starts over on every note, in a warm daytime palette with five weathers.

![Playroom on the browser simulator](demo/simulator.png)

![A tour of the banks](demo/tour.png)

## Banks

Turn **PRESETS** to change bank and **ALGORITHM** to pick what plays in it. Every key gets the same size of reaction, picked from a hop, a lean toward the key, a stretch, a double hop and a wiggle.

| Bank | Choices |
| --- | --- |
| Animals | Cow, duck, cat, dog, sheep, frog, bird, lion, pig, horse, chick, owl, elephant, donkey, goat and rooster. One animal sings at a time, and each new key cuts the last call short so runs sound like a tune. Calls with a clear pitch are tuned so each key plays its real note. The pig uses a second call on the black keys. |
| Instruments | Piano, guitar, banjo, violin, xylophone, flute, trumpet, music box, saxophone, bass, electric guitar and clarinet. The sax is breathy and honky with a wide vibrato, the trumpet bright and buzzy, the clarinet hollow and woody. The piano has two detuned strings and a felt hammer, the violin two bowed strings, the trumpet and flute a late vibrato, and everything plays in a small room reverb. |
| Drums | Only the lit keys play drums: C, D, E, F and G, twice an octave apart, one drum each. Kits: toy drums (bass, snare, deep boom tom, bright pop tom, cymbal), bongos, pots and pans, body band, rock drums (kick, snare, hi-hat, tom, crash), marching band (bass drum, snare, rim click, cymbal, triangle), steel drum, and Latin drums (deep tumba, high conga slap, cowbell, shaker, tambourine). |
| Vehicles | Car (beep beep horn), train (steam whistle), fire truck (siren), plane (fly-by), boat (foghorn), bike (bell), tractor (putt-putt engine that thumps faster on higher keys), rocket (blast off) and police car (a two-tone woo-woo siren, with its light bar flashing). Every key plays the sound at its own pitch, so songs work on vehicles too. |
| Under the sea | Whale (a low, swaying song with a spout), dolphin (quick whistles that sweep up), fish (bubbly blips), crab (snip snap claws), jellyfish (a soft, wobbly glow) and submarine (a sonar ping and its echo). They swim under the waves over sand and swaying seaweed, with bubbles rising. Every key plays at its own pitch, so songs work here too. |
| Outer space | Alien (a wobbly theremin woo-oo), robot (beep boop), UFO (a deep wee-oo wobble with its beam shining down), astronaut (a walkie-talkie beep beep and a crackle of radio), planet (a big slow hum, its ring turning) and shooting star (a swoop down onto the note with sparkles trailing). They float in deep blue space over a grey moon, with stars twinkling and the Earth far away, and twirl as if there were no gravity. Every key plays at its own pitch. |
| Monsters | Fuzzy monster (a warm, buzzy rawr), slime (bloops up like a bubble, then wobbles), ghost (a soft boo-oo that wavers), dragon (a bright little horn toot with a puff of smoke), yeti (a deep ocarina hoo hoo) and giggle monster (hee-hee-hee, then a wiggly note). Every one has a clear pitch, so songs work on them all. They stomp on the grass by a spotty rock and a toadstool, in any weather. |

## Songs: PLAY and play along

Songs: Twinkle Twinkle, Mary's Lamb, Old MacDonald, Row Your Boat, Happy Birthday, London Bridge, Frère Jacques and Itsy Bitsy Spider, plus four Christmas songs: Jingle Bells, Deck the Halls, We Wish You a Merry Christmas (shown as MERRY CHRISTMAS) and Silent Night. All are public domain, and every song works in every sound.

Turn **SELECT** to choose a song. A big card shows the song's picture (a star, a schoolhouse, a barn, a rowing boat, a cake, a bridge, a bell or a spider) and its name. The card hides itself about 3 seconds after you stop turning, or at once when you play a key or turn PRESETS or ALGORITHM, so you're always back to your sound.

Press **PLAY** and Playroom plays the song in the sound you have chosen, lighting the current key brightly and the next one dimly. A thin banner at the top names the song. Change the sound with PRESETS or ALGORITHM and the song carries on in the new sound. Turn SELECT to switch songs. Press PLAY again to stop.

Press **REC** to play along. REC lights, the next key of the tune lights up, and the banner says which one (PRESS C). Press it to move on: the banner flashes yellow for each right note. Finishing the whole song throws a party. Press REC again to stop playing along.

## Copycat and My tune

Hold **REC** for Copycat. Playroom plays two notes and lights their keys (COPY ME!), then five keys glow and it's your turn. Copy it right and the next one is a note longer, up to eight notes and a party. A wrong key gets a friendly boing and another look, and every other key still plays without counting. If nobody answers for a while it shows the notes once more. Tap REC or PLAY to stop. It works in every sound, drums too.

Hold **SEQ** for My tune. Playroom always remembers the last thing you played, up to 64 notes. The drum roll leads in, your tune plays back with its keys lit, in whatever sound is picked now, and it ends with a ta-da. A new tune starts after four quiet seconds. Nothing is saved, so it's forgotten when the FM-1 is switched off.

While you play freely, light runs out along the keys from every note. Every few dozen notes a visitor crosses the screen and hops along: a butterfly or a balloon, a turtle under the sea, or a little rocket in space.

## Spoken names

A friendly voice (ElevenLabs, voice "Vexa") says the sound you pick with PRESET or ALGORITHM, and the song you pick
with SELECT. When nothing is sounding it speaks up, and the sound's preview waits until the name is said. When a song
or a note is playing it says the name softly on top, and the music dips a little without stopping.

The takes are in `sounds/voice/` (one recording per bank, with each name's start and end in `items.json`).
`python3 tools/make_voice.py app/voice_gen.h [preview_dir]` cuts them into 4-bit IMA ADPCM clips at 8 kHz
(63 names, about 225 KB of flash). With trimmed/packed fonts and `boot_pack`, the app image is about 615 KB of the 815 KB slot.
All seven banks and all twelve songs are voiced; any new banks go last in `make_voice.py`, after the existing clips, so older offsets never move and any bank without a take in `sounds/voice/` stays silent.

## Knobs and buttons

| Control | What it does |
| --- | --- |
| K1 | Weather: one click per weather, sunny, rainy, snowy, sunset and night. Sunny is bright and the characters hop happily. Rainy brings grey clouds, rain, puddles, an umbrella held up in the animal's paw and a soft rain patter. Snowy turns the ground white with falling flakes; characters shiver and the sound goes soft and muffled. Sunset is warm and orange. Night has the moon and stars (a bright twilight blue, so everyone stays easy to see), sleepy eyes, a little echo and crickets. Weather sounds play only for a few seconds after you play. In Outer space, rain is a meteor shower and snow is twinkling star dust, with no rain patter or crickets on the moon. |
| K2 | Friends: one click per friend, up to four. Each friend is a smaller copy of the sound you're playing (another cow, another piano) who sings every note with you, tuned a hair sharp or flat and a moment late, so together they sound like a little choir. Drums' friends make a soft flam. Everyone plays a little softer as friends join, and a gentle lookahead limiter keeps big stacks from distorting. Turn it back to send them home. |
| K3 | Silly, and it always stays in tune. A little: notes slide up into place like a slide whistle, voices get a gentle vibrato and things sway. Past a quarter: googly eyes (instruments too), a burst on every note (confetti for animals, hearts for instruments, stars for drums, a rainbow trail for vehicles, bubbles under the sea, stars in space) and a bouncy tremolo in eighth notes. Past 40: a wah-wah sweep. Past halfway: notes yodel up an octave and back on the beat, and each bank does its own trick (animals turn like paper dolls, instruments go to jelly, drums jump off the floor, vehicles pop wheelies, sea friends do a somersault, space friends float up and twirl, monsters do a big stompy hop). Past 75: the yodel becomes a little arpeggio (note, octave, fifth, octave) and the tremolo chops like a toy robot. Drums keep their beat and only get the slide. |
| K4 | Echo. Repeats each note, and the art bounces again. |
| FX, SEL, ENV, LFO, EDIT | Boing, pop, whoosh, siren and honk. |
| GLO | Party. |
| HOME | Nap time (silent). |
| ARP | Chord mode on or off (ARP lights while on). Every key plays a chord that fits the white keys: the note plus the third and fifth up the C major scale, so any key sounds good. Black keys play a major chord. |
| SAVE, SEQ | Ta-da and drum roll. Hold SEQ to hear My tune (see above). |
| REC | Tap to play along with the selected song, hold for Copycat (see above). |
| OCT−, OCT+ | Move the keys down or up an octave, two each way. The lit button shows the keys are shifted. Songs and play along are not affected. |
| PLAY | Sing the selected song in the current sound. After SELECT picks a song, PLAY blinks green for a few seconds as a hint. |

Mashing six keys at once starts a party. Pressing harder into a held key (pressure / aftertouch) makes characters puff up and open wide while swelling sustained instruments, adding vibrato, and revving vehicles. On the built-in speaker the mix stays mono; plug in headphones and Friends pan left and right to match where they stand on stage, the room reverb widens, and Echo bounces gently ear to ear.

After a minute without input, the character takes a quiet nap, with Zz on the screen. After two more minutes asleep it goes into a deep nap: the backlight drops to its lowest level (the FM-1 cannot turn the screen fully off), every light goes dark and the screen stops redrawing. Any key wakes it with a peekaboo. Volume is capped at about 70 percent of the FM-1's maximum.

## Engine load check

Hold both OCT buttons for two seconds to show (or hide) a strip along the bottom: the sound engine's load now, its
peak over the last two seconds, and the dropouts since power-on (`plat_cpu_pct`, `plat_xruns`). If the peak nears
100% or dropouts climb while something sounds hissy or crackly, the engine is running late.

## Sound levels

Every sound is trimmed so its loudest note peaks at the same level, leaving headroom for chords, friends and songs. The voices pass a smooth block-lookahead limiter before the echo and room reverb, a gentle DC blocker to protect the speaker, and a second linked limiter before the output, whose clipper is perfectly clean below 70%. So a big stack turns down smoothly instead of distorting. `tools/level_audit.py` (after `./build.sh --host`) plays every sound in every setup and reports how hot each stage runs. `--calibrate` re-measures the trims.

When everything has died away, echo and room included, the engine rests: it writes silence and skips the whole mix until the next note, toy or voice.

## Play it in the browser

```sh
./build.sh --web
python3 tools/preview.py
```

Open the [local browser simulator](http://localhost:8820/emu/) and select **Switch on**. Click the keys or use the computer keyboard. The web build needs [Emscripten](https://emscripten.org/).

## Hosted on Vercel

`site/` is a ready-made static copy of the simulator (`/emu/`), the Install on FM-1 page (`/install/`) and the device package (`/firmware/playroom.fwsc`). `vercel.json` tells Vercel to serve it with no build step, so importing the repo in Vercel is all it takes, and every push to main redeploys. Install on FM-1 needs Chrome or Edge, and works there because Vercel serves over HTTPS.

After a change, refresh it with:

```sh
FM1B_TOOLCHAIN=jieli ./build.sh && ./build.sh --web
python3 tools/export_site.py
```

## Install on the FM-1

```sh
FM1B_TOOLCHAIN=jieli ./build.sh
python3 tools/preview.py
```

From the simulator, choose **Install on FM-1**. In Chrome or Edge, connect the FM-1 with a USB data cable, allow MIDI access, select its port if asked, and choose **Install Playroom**. Keep the cable connected until the FM-1 restarts as `FM-1_721500`. The installer sends `app/build/playroom.fwsc`, or the committed `site/firmware/playroom.fwsc` when there is no local device build.

You can also install that `.fwsc` file with [FM-Static](https://seajaysec.github.io/fm-static/). Playroom does not read or save patches or projects on the FM-1's flash, though switching firmwares can overwrite or leave behind another firmware's stored data—back up your patches and samples before switching. The [FM-1 Firmware Hub rescue guide](https://thefirmwarehub.com/kb/#the-usb-rescue) covers returning to stock.

The device build passes all platform checks (615 KB image in an 815 KB slot, 25 KB RAM code in `.ram_text` with dual-core voice rendering, 44 KB RAM, 306 KB pool).

## Build and test

`./build.sh` checks out the pinned [fm1-base](https://github.com/charlesvestal/fm1-base) platform under `.deps/` and converts `sounds/animals/*.mulaw` into `app/samples_gen.h`. `FM1B_TOOLCHAIN=jieli` uses the JieLi toolchain that `tools/setup_toolchain.sh --only jieli` and `--only ac79-sdk` fetch in fm1-base.

```sh
./build.sh --host
mkdir -p app/build/host/checks
app/build/host/playroom_host tests/smoke.txt app/build/host/checks
```

The smoke test covers banks, items, knobs, toys, the mash party, teaching, song playback, Copycat, My tune, the resting engine, nap and wake, and drawing bounds.

## Animal sounds

The animal calls were generated with Google Gemini as 10-second clips. `tools/pick_calls.py` finds the call in each clip, removes background noise and pre-roll, and writes 8-bit mu-law at 11 kHz, about 1.3 seconds at most. `sounds/animals/picks.json` records which take was chosen. The files keep the call as recorded. The build (`tools/make_samples.py`) gives a call that begins slowly, such as the cow or the bird, a quick start: it cuts the quiet lead-in and lifts what is left of it, so the animal answers the key at once. `tools/find_roots.py` measures each call's pitch into `sounds/animals/roots.json`, which you can edit by hand. A call without a clear pitch (bark, quack, oink) plays untuned.

[MIT License](LICENSE) · [Third-party firmware notices](THIRD_PARTY_NOTICES.md)
