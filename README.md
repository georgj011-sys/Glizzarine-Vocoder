# Glizzarine Transmitter v1.0

Vocoder + voice mangler + chaos chopper. Sing (or load an old recording), play the KeyLab, and take it apart.

## Build (GitHub Actions, same as the Harmonizer)

1. Create a new GitHub repository, e.g. `GlizzarineTransmitter`.
2. Upload **everything in this folder**, keeping the folders: `.github/workflows/build.yml` and `dev-tests/qa.cpp`.
   (Drag the whole folder content into GitHub's upload page. If the `.github` folder gets lost, create the file
   `.github/workflows/build.yml` by hand on GitHub and paste the content in.)
3. **Actions** tab: the build runs by itself (about 10 minutes). At the bottom under **Artifacts**, download `GlizzarineTransmitter-Windows`.
   - `VST3/Glizzarine Transmitter.vst3` -> copy to `C:\Program Files\Common Files\VST3\`
   - `Standalone/Glizzarine Transmitter.exe` -> runs without a DAW
4. The second job **tests** checks the sound: clicks, peaks, loudness of every preset, many keys, chaos and pads.
   Open it and read the log. If something says FAIL, copy the log to Claude.

## In Cakewalk Sonar (same routing as the Harmonizer)

1. Vocal track (or the track with your sample) -> FX rack -> **Glizzarine Transmitter**.
2. MIDI track, input = KeyLab, **output = Glizzarine Transmitter**. Input Echo on.
3. Sing. Without keys it is an effect unit. With keys the vocoder takes over.

## Pages

- **MAIN**: what the KeyLab controls out of the box. Knobs 1-9, faders 1-9, pads 1-8.
- **VOICE**: Pitch and Formant move separately. Both down = the deep, huge narrator / demon. Growl adds an octave below, Metal rings, Radio breaks the signal.
- **VOCODER**: 6 synths (Warm Saw, Hollow, Choir, Glass, Organ, Air), octave, sub, detune, tape wobble, attack/release, band shift, S/T, Latch (chord keeps playing after you let go).
- **CHAOS**: every step (1/4 ... 1/32, or free in ms) it may repeat, roll, reverse, jump in pitch, tape-stop, tape-start, shuffle an older slice in, or gate.
  - **Sync**: steps follow Cakewalk's tempo and position.
  - **Back on the 1**: every bar (or 2 / 4 bars) starts clean again.
  - **Build**: wilder towards the end of the bar.
  - **Hold**: tricks last longer than one step.
  - The 6 "what it does" knobs decide how often each trick is picked.
  - **Pads** (hold): Stutter, Roll, Reverse, Tape Stop, Octave Down, Octave Up, Scatter, Freeze. They react instantly.
- **TEXTURE**: Cloud (granular haze; Freeze holds the moment) and Tape (wow, flutter, saturation, hiss, bit crush, downsample, darken).
- **SPACE**: ping-pong echo (can fall or rise an octave with every repeat), dark hall reverb, stereo width with bass always mono.
- **SOURCE**: input (Mono / Left / Right / Stereo), noise gate, sample player, level match, output.
  - Drop an audio file anywhere on the plugin (wav, aiff, flac, mp3, ogg).
  - Sample modes: Loop with Song (follows Cakewalk), Free Loop, One-Shot (Play Sample pad, MIDI-learnable).
- **MIDI**: every link, Quick Learn, defaults.

## KeyLab Essential 61

- Works out of the box with the KeyLab's factory map: encoders CC 74, 71, 76, 77, 93, 18, 19, 16, 17; faders CC 73, 75, 79, 72, 80, 81, 82, 83, 85; pads channel 10 from C1; mod wheel = Chaos.
- If a control does nothing: **MIDI page -> QUICK LEARN KEYLAB**. Turn knob 1, 2, ... then the faders, then the pads. SKIP jumps over one.
- **Right click any control -> MIDI Learn** -> move a KeyLab knob, fader, button or pad.
- Buttons and pads: right click -> Momentary (held = on) or Toggle (press = on / off).
- All links are saved in `Documents\Glizzarine Transmitter\MidiMap.xml` and load in every project and every instance. Link once, never again.

## Clean sound, built in

- **No clicks**: every note has at least 3 ms attack and 30 ms release, smoothed twice. Stolen voices fade out in 6 ms before the new note starts. Every chaos change is a 5 ms crossfade, every repeat edge a 1.5 ms dip. All knobs glide.
- **Many keys**: the synth level is divided by the square root of the sounding notes, and the vocoder is matched to the level of your voice. 12 keys are not louder or noisier than 1.
- **Same loudness for every preset**: Level Match compares input and output and trims slowly. Turn it off on SOURCE if you want the raw level.
- **No distortion**: a look-ahead limiter holds the output at -1 dBFS. The meter at the top right shows how much it works (should be 0 most of the time).
- **Clean stereo**: bass below 120 Hz stays mono, the vocoder spreads its bands left and right, chaos slices can be placed in the stereo field (Spread).

## Presets

Voice: Prophecy Narrator, 1420 MHz Transmission, Abyss Demon, Metal Throat, Chipmunk Choir From Hell, Numbers Station.
Chaos: Father & Son Cut-Up, Backwards Sermon, Snap Back On The One, Stutter Machine, Total Meltdown.
Vocoder: Warm Analog Vocoder, Hollow Choir Vocoder, Broken Organ Hymn, Glass Ghost, Whisper Air, Pulse Robot Hymn.
Texture / Space: Frozen Cassette Cloud, Tape Graveyard, Sunday Afternoon Film, Octave Spiral Echoes, Black Hole Echo.

Your own: **SAVE** at the top -> `Documents\Glizzarine Transmitter\Presets\*.gztpreset`.
Presets never change your setup (input, sample, latch, level match, output).
