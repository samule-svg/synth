# #07654 synthesizer (VST3 instrument for FL Studio)

A polyphonic synthesizer by **V/O/I/D**: two oscillators, unison, sub and noise, a sampler (one sample or a
multisample with velocity layers), a resonant filter with its own envelope, an amp envelope, an LFO,
Poly / Mono / Legato with glide, 249 presets (including 10 pianos, 10 pipe organs, 30 DRIVE, 30 INFERNO, 30 REYNOLDS, 30 LORENTZ, 30 FOURIER and 30 GOD FREQUENCY sounds), and a 10-band EQ on a live spectral graph (built on TAR PIT's EQ).

Built with JUCE 8.0.4. CMake downloads JUCE automatically the first time you build.

![#07654](docs/07654_screenshot.png)

**About the name:** inside FL Studio the plugin is called **#07654**. A `#` in a file or folder name breaks paths,
links and command lines, so everything on disk uses `07654`: the plugin file is `07654 v2.vst3`, the downloads are
`07654-v2-Windows-VST3.zip`, and the CMake target is `Synth07654`.

**v2 and the first #07654:** this is **#07654 v2**, a separate plugin from the first #07654 (versions 1.x): its own
name, file (`07654 v2.vst3` next to `07654.vst3`) and plugin code. Both can be installed at once; projects made with
the first one keep opening with it.

---

## The controls

| Panel | Knobs and buttons |
|-------|-------------------|
| **OSC 1 / OSC 2** | On, wave (Sine, Triangle, Saw, Square), Octave, Semitone, Fine (cents), Pulse Width (Square), Level |
| **Unison / Sub / Noise** | Unison voices (1-8 per note), Detune, Stereo Spread, Sub (sine one octave below Osc 1), Noise |
| **Voice** | Poly / Mono / Legato, Voices (polyphony 1-16), Glide, Pitch Bend range, Velocity (to volume) |
| **Filter** | LP 24, LP 12, HP 12, BP 12; Cutoff, Resonance, Drive, Envelope amount (+/-), Key tracking, Velocity |
| **Filter Envelope / Amp Envelope** | Attack, Decay, Sustain, Release, with a drawing of the shape |
| **LFO** | Sine, Triangle, Saw, Square, Sample & Hold; Rate, to Pitch, to Cutoff, to Volume, Mod Wheel vibrato |
| **Drive** | On, INFERNO, Soft / Hard / Tube / Fold; Drive, Aggro (aggression), Grit, Tone, Mix, Output |
| **Reynolds** | On; Re (Reynolds number, 100 to 100,000), Depth, Speed; a live graph of the pitch, named and coloured by flow regime; a wind tunnel under it |
| **γ** (Lorentz boost) | On; β (speed, 0 to 0.99 c), θ (direction against the line of sight), Time; a picture of the wavefronts, named and coloured blueshift / redshift |
| **God Frequency** | 440 / 432 buttons; A4 (tuning, 415 to 466 Hz), Tone (432 Hz or a Solfeggio frequency), Level; a cymatic figure of the tone |
| **String Theory** (page 3) | On; Radius, Dims, Tension, Coupling, Decay, Mix; a Calabi-Yau slice, the closed string on its circle, the mass spectrum and a T-duality map |
| **Fourier** | SIZE (1K, 2K, 4K, 8K), FREEZE; the Fourier transform of the output (spectrum, loudest note) and a spectrogram under it |
| **Sampler** | On, LOAD / CLEAR, No Loop / Loop / Ping-Pong, Key Track; Level, Root, Tune, Fine, Start, Loop In, Loop Out, X-Fade |
| **Output EQ** | 10 bands (low shelf, 8 bells, high shelf) on a spectrum of the output: drag a node (frequency, gain), scroll on it (Q), double-click it (0 dB) |
| **Master** | Volume |

MIDI: notes and velocity, pitch bend, mod wheel (vibrato), sustain pedal, All Notes Off / All Sound Off.
Double-click any knob to put it back to its default. Hover over a knob to see its full name.
The window has **three pages**, switched with the tabs at the top: **1 SYNTH** (everything else), **2 REYNOLDS + γ**
(the REYNOLDS section with its wind tunnel, and the γ Lorentz boost, both large) and **3 STRING THEORY**. The preset menu is on both; the
page you were on is saved with the session.
The window is resizable: drag its bottom-right corner (from half to twice its normal size, 1600 x 860; it keeps its
shape). The size is saved with the session.

## The DRIVE section

Distortion on the whole synth, after the voices and before the master volume and the EQ.

- **SOFT** smooth saturation (tape-like), **HARD** hard clipping (buzzy), **TUBE** lopsided and warm (adds even
  harmonics), **FOLD** wavefolding (metallic, very aggressive as it is pushed).
- **DRIVE** how hard the sound is pushed (up to +36 dB). The level is kept roughly steady, so more drive means more
  distortion, not just louder.
- **AGGRO** the aggressiveness: boosts the highs going into the distortion (so they break up first and harder) and
  makes it lopsided (even harmonics). It bites and snarls.
- **GRIT** digital dirt: fewer bits (16 down to 4) and a lower sample rate (down to 1/16).
- **TONE** a low-pass after the distortion, to tame the fizz. **MIX** clean to fully distorted. **OUTPUT** the level.
- **INFERNO** (button) stacks a second stage after the distortion, like a high-gain amp: +12 dB more gain, an
  octave-up fuzz (part of the signal is rectified) and tight lows (the low end is split off before it and added back
  clean). Its level matches DRIVE without it, so pressing it changes the character, not the volume. The panel glows
  while it is on.

The distortion runs at four times the sample rate, so high notes stay free of out-of-tune whistles (aliasing), and the
clean sound is blended in at that rate too, so MIX never sounds hollow. Switching the section, or its type, while
playing crossfades instead of clicking. Off, it does nothing at all.

## The REYNOLDS section

How chaotic the pitch is, modelled on the three regimes of fluid flow. **RE** is the Reynolds number:

- **LAMINAR** (below 2,300, blue): the pitch drifts smoothly, slowly and predictably.
- **TRANSITIONAL** (2,300 to 4,000, amber): mostly calm, with bursts of turbulence that come more often as Re rises
  (the share of time spent turbulent goes from 0 to 1 across the range, as in a real pipe).
- **TURBULENT** (above 4,000, red): fully chaotic, from a Lorenz attractor plus a cascade of eddies with Kolmogorov's
  -5/3 energy spectrum; it grows stronger as Re rises.

**DEPTH** is the most the pitch can move, in cents; **SPEED** is the flow velocity. The graph under the knobs shows the
pitch the flow is making over the last two seconds; it and the panel take the regime's colour and name.

**WIND TUNNEL**, under the panel, shows the same flow as air carrying smoke past a cylinder. Laminar: the smoke lines
bend smoothly round it and close up behind. Transitional: during each burst, vortices peel off the cylinder in turn
(a Kármán vortex street) and the wake stirs, then it calms again. Turbulent: the vortices never stop and the wake is
chaotic, more so the higher the Re. SPEED sets how fast the air moves. It follows the actual bursts of the sound. One flow moves
the whole instrument (every note, the oscillators and the sampler). Off, it changes nothing.

**Presets: REYNOLDS** (30): the REYNOLDS section on, ten in each regime (laminar, transitional, turbulent); the wind
tunnel shows each one.

## The γ panel (Lorentz boost)

Named after the Lorentz factor, γ. The instrument becomes a source moving at a fraction of the speed of light, and you
hear it as an observer at rest would, through the relativistic Doppler effect: every frequency is multiplied by
D = 1 / (γ (1 - β cos θ)), where γ = 1 / sqrt(1 - β²).

- **β**: the speed, 0 to 0.99 c.
- **θ**: the direction of motion against the line of sight. 0° = coming straight at you: **BLUESHIFT** (blue, higher);
  180° = going away: **REDSHIFT** (red, lower). At 90°, passing across, there is no classical Doppler shift, yet the
  pitch still drops by 1/γ: time dilation, the moving clock running slow.
- **TIME**: how much of the source's clock is boosted too. 0 % = only the pitch (and the filter with it) moves;
  100 % = everything the source does is heard at the Doppler rate: envelopes, LFO, glide and the REYNOLDS flow.

The picture shows the source (with its speed as an arrow), the wavefronts it sends out (crowded ahead of it, spread
out behind) and the observer at angle θ; γ, D and the shift in semitones are written around it. Changes glide over
about 60 ms; off (or at 0 c) it changes nothing.

**Presets: LORENTZ** (30): the γ section on. Ten come towards you (blueshift; some make exact intervals: 0.6 c head-on
is an octave up, 0.3846 c a fifth, 0.28 c a fourth, 0.2195 c a major third), ten go away (redshift) and ten pass
across (time dilation).

## The GOD FREQUENCY panel

Under γ and FOURIER. Built around 432 Hz, the "God frequency" (also called Verdi's A).

- **A4** tunes the whole instrument: the A above middle C at **440** Hz (concert pitch, the default) or **432** Hz
  (31.8 cents lower), or anything from 415 to 466 Hz. The two buttons in the title jump straight to 440 or 432.
  At 440 Hz nothing changes at all.
- **TONE** picks a pure sine drone: 432 Hz, or one of the Solfeggio frequencies: 174, 285, 396 (UT), 417 (RE),
  528 (MI), 639 (FA), 741 (SOL), 852 (LA), 963 (SI). It keeps its exact frequency whatever the tuning.
- **LEVEL** is how loud the drone is (0 = off). It swells in when you play and fades out after the last note, so it
  never hums on its own.

The picture shows the tuning and the tone, and the tone as a cymatic figure (the pattern sand makes on a plate
vibrating at that frequency, stylised): more rings and spokes as the frequency rises; it glows while the drone sounds.
These frequencies' special meanings come from tradition, not physics: the panel tunes and adds a tone, nothing more.

## The STRING THEORY page

Every note also plucks a closed string that lives in a spacetime with some dimensions curled up into circles of
radius R. What you hear is the string's **mass spectrum**, played as partials over the note. For each curled-up
dimension the string has a momentum number n (waves running round the circle) and a winding number w (times it is
wrapped round it), plus its own vibration level N:

    M² = N + Σ [ (n/R)² + (wR)² ]

The 16 lightest levels above zero become the partials, the lightest at the note's pitch. Swapping R for 1/R (and n for
w) leaves every mass unchanged: **T-duality**. So RADIUS 0.5 and RADIUS 2 sound exactly the same, and R = 1 is the
self-dual radius.

- **RADIUS**: 0.25 to 4. Small and large radii give dense, cluster-like spectra; near 1 the partials are √1, √2, √3...
- **DIMS**: 1 to 6 curled-up dimensions (6, as in superstring theory). More dimensions: more states share each level.
- **TENSION**: brighter (high partials louder) as it rises. **COUPLING**: the string coupling g; interactions split each
  level in two, so the partials beat and spread in stereo. **DECAY**: how long it rings. **MIX**: against the synth.

The page shows four views of the same string:
- **CALABI-YAU SLICE**: a slice of the curled-up space drawn as Andrew Hanson drew the quintic (the surface
  z1^k + z2^k = 1 in k² patches, projected into 3D and turning); k grows with DIMS, and 6 dimensions give the quintic.
  It glows while strings sound.
- **CLOSED STRING**: the curled-up dimension as a cylinder whose girth is R, with the loudest level's string on it:
  wound w times round, n waves travelling round it, N wiggles of its own.
- **MASS SPECTRUM**: the 16 partials over the note (log scale), their set loudness, how many states share each level,
  and, in white, how loud each is ringing right now.
- **T-DUALITY**: every level's mass against the radius from 0.25 to 4: a mirror image about R = 1. The current radius and
  its dual are marked.

This is the textbook picture of a closed bosonic string on a torus, simplified to make a sound: a musical model, not a
calculation of any real physics.

**Presets: GOD FREQUENCY** (30): all tuned to A = 432 Hz; most add a drone at 432 Hz or one of the Solfeggio
frequencies (singing bowls, choirs, pads, drones, bells, keys).

## The FOURIER panel

Beside REYNOLDS: what the synth is playing, taken apart into its frequencies. It only listens and never changes the sound.

- **FFT** (top): the Fourier transform of the output right now: how loud each frequency is, low on the left and high
  on the right on a log scale (like a keyboard), with the loudest frequency and its note in the corner.
- **SPECTROGRAM** (under it): the same thing over time, scrolling to the left (about 7 seconds), low notes at the
  bottom; the colour is the loudness: dark, purple, red, orange, yellow, white. Chords show as stacks of lines,
  REYNOLDS shows as the lines wobbling.
- **SIZE**: 1K follows the sound quickly but blurs nearby frequencies; 8K tells frequencies apart finely but follows more
  slowly. Saved with the session. **FREEZE** holds the picture.

**Presets: FOURIER** (30): sounds with a clear shape in the spectrum and spectrogram: a pure sine, the full harmonic
series, odd harmonics only, pulses with every third or fifth harmonic missing, beating sines, filter sweeps, formants
(Ah, Ee), noise colours, folded sidebands, clipping, bit-crush aliases, an inharmonic bell, and the REYNOLDS and γ
sections seen in the spectrogram.

## The sampler

Click **LOAD...** (or drop files, or a whole folder, anywhere on the window). WAV, AIFF, FLAC and OGG.
The sample goes through the same filter, envelopes, LFO and EQ as the oscillators; turn the oscillators off to hear
only the sample.

- **One file**: played across the keyboard. Its root note (the key where it plays at its own pitch) comes from the
  file itself if it stores one, else from its name (`Piano_C4.wav`, `Bass A#2.wav`, `Kick 36.wav`), else from the
  **ROOT** knob. Note names use C4 = middle C (MIDI 60), as most sample libraries do; FL Studio calls that key C5.
- **Several files** (a multisample): each covers the keys halfway to its neighbours, so a folder named
  `Piano C2.wav, Piano C3.wav, ...` becomes a playable instrument. Files with the **same** root note become
  **velocity layers**: the quietest one plays for soft notes, the loudest for hard ones.
- **Loops**: drag the **S** (start) and **L** (loop) markers on the waveform, or use the knobs. **X-Fade** blends the
  end of a forward loop into its start so the loop has no click. A sample without a loop fades out over its last
  2 ms, and starting it in the middle fades it in, so neither clicks.
- **Key Track off**: every key plays the sample at its own pitch (drums, effects).
- The project remembers the file **paths** (not the audio). If a file is moved, the sampler says which one is missing
  (hover over the waveform).

Loading runs in the background: the sound keeps playing and switches to the new samples when they are ready.
Limits: 128 files, 10 minutes per file, about 480 MB of audio in all.

---

## Files, in order

Read and edit them in this order: each file only depends on the ones above it.

| # | File | Language | What it is |
|---|------|----------|------------|
| 1 | `CMakeLists.txt` | CMake | Build recipe: downloads JUCE, lists the source files, makes the VST3 (and the tests, if asked) |
| 2 | `Source/Equalizer.h` | C++ | The 10-band EQ (filters, smoothing, response curve), built on TAR PIT's EQ |
| 3 | `Source/Sampler.h` | C++ | The sampler's sounds: reading files, root notes, key zones and velocity layers |
| 4 | `Source/Distortion.h` | C++ | The DRIVE section: 4x oversampled distortion, aggression, grit, tone, mix |
| 5 | `Source/Reynolds.h` | C++ | The REYNOLDS flow: laminar, transitional (intermittent bursts), turbulent (Lorenz + Kolmogorov cascade) |
| 5b | `Source/Lorentz.h` | C++ | The γ section: Lorentz factor, relativistic Doppler factor, the gliding boost |
| 5c | `Source/GodFrequency.h` | C++ | The GOD FREQUENCY section: the A4 tuning, the Solfeggio tones, the drone |
| 5d | `Source/StringTheory.h` | C++ | The STRING THEORY section: the closed string's mass spectrum (T-dual) and the plucked strings |
| 5e | `Source/Fourier.h` | C++ | The FOURIER panel's analysis: the output's last moments, the Fourier transform, the spectrogram colours |
| 6 | `Source/SynthVoice.h` | C++ | The sound engine: oscillators, sample playback, envelopes, filter, and one voice |
| 7 | `Source/PluginProcessor.h` | C++ | The plugin's audio side (declarations) and the choice lists |
| 8 | `Source/PluginProcessor.cpp` | C++ | All parameters, MIDI, voice allocation (stealing, mono, legato, sustain), rendering, sample loading |
| 9 | `Source/Presets.h` | C++ | The 249 presets (generated by `tools/presets.py`) |
| 10 | `Source/PresetSystem.h` | C++ | Loading presets and checking them |
| 11 | `Source/Logo.h` | C++ | The emblem beside MASTER: the pencil strokes from the drawing, painted in graphite grey |
| 12 | `Source/LookAndFeel.h` | C++ | The V/O/I/D look: knobs, colours, binary buttons, shared with TAR PIT |
| 13 | `Source/EqGraph.h` | C++ | The spectral graph with the draggable EQ nodes, shared with TAR PIT |
| 14 | `Source/PluginEditor.h` | C++ | The window: choice buttons, envelope drawings, the sampler's waveform view (declarations) |
| 15 | `Source/PluginEditor.cpp` | C++ | The window: knobs, panels, preset menu, EQ strip (code) |
| 16 | `tools/presets.py` | Python | Generates `Source/Presets.h` (only needed to change the presets) |
| 17 | `tools/logo.py`, `docs/logo_drawing.jpg`, `assets/logo*.png` | Python | Lifts the emblem's pencil strokes off the photo of the drawing (removes paper, lighting and ruled lines) |
| 18 | `tests/CMakeLists.txt`, `tests/Synth07654Tests.cpp` | CMake + C++ | Test program: plays the synth through stress tests and loads the built VST3 like a host |
| 19 | `.github/workflows/build.yml` | YAML | Builds the Windows VST3 on GitHub, runs the tests, publishes the download |
| 20 | `.vscode/extensions.json`, `.vscode/settings.json` | JSON | VS Code suggests the right extensions and sets up CMake |
| 21 | `docs/07654_screenshot.png`, `docs/07654_screenshot_page2.png`, `docs/07654_screenshot_page3.png` | - | Screenshots of the plugin (pages 1, 2 and 3) |

---

## Languages you need in VS Code

| Language | Used for | VS Code extension |
|----------|----------|-------------------|
| **C++** (C++17) | The plugin itself (all of `Source/`) | **C/C++** by Microsoft (`ms-vscode.cpptools`) |
| **CMake** | `CMakeLists.txt`, building | **CMake Tools** by Microsoft (`ms-vscode.cmake-tools`), plus **CMake** syntax (`twxs.cmake`) |
| **Python** (optional) | Regenerating the presets | **Python** by Microsoft (`ms-python.python`) |
| **YAML** (optional) | The GitHub build | **YAML** by Red Hat (`redhat.vscode-yaml`) |
| **JSON / Markdown** | VS Code settings, this file | Built into VS Code |

When you open the folder, VS Code offers to install the recommended extensions: click **Install All**.

### Programs to install on Windows (outside VS Code)

1. **Visual Studio 2022 Build Tools** (free), with the workload **"Desktop development with C++"**.
2. **CMake** 3.22 or newer (cmake.org; tick "Add CMake to the PATH").
3. **Git** (git-scm.com); CMake uses it to download JUCE.
4. **Python 3** (python.org); only if you want to edit presets.

---

## Build it in VS Code

1. In VS Code: **File > Open Folder...** and pick the `07654` folder.
2. Install the recommended extensions when asked.
3. When CMake Tools asks for a **kit**, pick **Visual Studio Build Tools 2022 Release - amd64**.
4. At the bottom bar, set the build type to **Release**, then click **Build**.
   The first build takes a few minutes because it downloads and compiles JUCE.
5. The plugin is at `build/Synth07654_artefacts/Release/VST3/07654 v2.vst3`.

The build also tries to copy the plugin to `C:\Program Files\Common Files\VST3`. That folder needs
administrator rights: either start VS Code with **Run as administrator**, or copy `07654 v2.vst3`
there yourself. If the copy step makes the build fail, turn it off: add
`"cmake.configureSettings": { "PLUGIN_COPY_AFTER_BUILD": "OFF" }` to `.vscode/settings.json`
(or pass `-DPLUGIN_COPY_AFTER_BUILD=OFF` to cmake) and copy the plugin by hand.

The Visual C++ runtime is built into the plugin, so it loads on any Windows PC without installing anything else.

## Load it in FL Studio

1. Copy the whole `07654 v2.vst3` folder (it is a folder, not a single file) to
   `C:\Program Files\Common Files\VST3` (Windows) or `/Library/Audio/Plug-Ins/VST3` (Mac).
2. **Options > Manage plugins**, make sure that folder is in the list, then **Find installed plugins**.
3. In the **Channel rack**, click **+** and add **#07654 v2** (by **V/O/I/D**). It is an instrument (a generator),
   so it goes in the Channel rack, not on a mixer insert.

Mac: download `07654-v2-macOS-VST3.zip` from the release (one plugin for Apple Silicon and Intel; built by
`.github/workflows/mac.yml`), unzip it and copy `07654 v2.vst3` to `/Library/Audio/Plug-Ins/VST3`. It is signed
"ad hoc", not notarised by Apple, so macOS may block it: after copying, run
`sudo xattr -dr com.apple.quarantine "/Library/Audio/Plug-Ins/VST3/07654 v2.vst3"` in Terminal once.

## Build it on GitHub instead (no compiler needed)

Push the folder to a GitHub repository. The workflow in `.github/workflows/build.yml` builds it on Windows
and runs the tests on Linux; download the VST3 from the run's **Artifacts** (`07654-v2-VST3-Windows`).
(There is no Mac build on GitHub: their Mac machines were too often unavailable. On a Mac, build it yourself with
CMake as above; it makes one plugin for Apple Silicon and Intel.)

## Publishing a release (download page)

Every push to `main` builds everything, runs the tests and publishes a **Release** page with
`07654-v2-Windows-VST3.zip` (no login needed, never expires).
The release is named after `project(Synth07654 VERSION ...)` in `CMakeLists.txt`: change it (for example to `1.0.1`)
to make a new release; otherwise the current release's downloads are replaced with the newest build.
Pushing a tag such as `v1.0.1` works too.

## Tests (optional)

`tests/` holds a separate test program, built together with the plugin when `PLUGIN_BUILD_TESTS` is on. It checks every
parameter (and that typing a shown value back in lands on the same setting), plays every preset, sample rates from
44.1 to 192 kHz, odd block sizes, mono and stereo, tuning (notes, octaves, semitones, pitch bend), polyphony and voice
stealing, Mono and Legato, the sustain pedal, All Notes Off, clicks (note starts and stops, stealing, retriggering,
switching modes, jumping knobs), the sampler (root notes from names, pitch at every sample rate, Tune, Key Track,
zones, velocity layers, all three loop modes, no clicks at loop seams or sample ends, sessions that remember their
samples, missing files, swapping samples while notes play), the REYNOLDS section (off is bit-identical; the regimes change at 2,300 and 4,000; laminar smooth, transitional
turbulent only part of the time, turbulent all the time and rougher, stronger with higher Re; the graph follows the
pitch; the wind tunnel's wake is calm in laminar flow and stirred more and more towards turbulent), the γ section (γ and D against their formulas; A3 heard an octave up coming at 0.6 c, an octave down going
away, lowered by 1/γ across and unshifted at 70.5°; off and 0 c bit-identical; TIME stretches the attack by 1/D; it
glides; the panel's name and colour), the STRING THEORY section (the mass levels and their degeneracy, T-duality in every number of dimensions and heard
(R 0.5 and R 2 sound the same), the partials where the spectrum puts them, off bit-identical, the worst case, sweeping
RADIUS without jumps), the GOD FREQUENCY section (A4 at 432 Hz plays 432 Hz, at 440 nothing changes; every drone tone at its exact
frequency, only while notes sound, fading in without a click; the 432 button), the FOURIER panel (a sine reads its exact level at every FFT size, the peak is in the right place, a played A4 is
found at 440 Hz, the spectrogram lights up at the right height, the size is saved), the DRIVE section (off is bit-identical to no section; the harmonics each type and INFERNO add; aliasing on a hard-clipped high
note; steady level; MIX and GRIT; no clicks when switching), the 10-band EQ and the conversion of 5-band sessions,
the worst case (16 voices x 8 unison with everything at maximum) and its CPU use, random
automation with random MIDI, save/recall including sessions saved by an older version, and the editor; then it loads the
built `07654 v2.vst3` the way a host does and checks it again. On Linux (the GitHub workflow does this for you):

```
cmake -B build -DCMAKE_BUILD_TYPE=Release -DPLUGIN_BUILD_TESTS=ON -DPLUGIN_COPY_AFTER_BUILD=OFF
cmake --build build
xvfb-run -a build/tests/Synth07654Tests_artefacts/Release/Synth07654Tests "build/Synth07654_artefacts/Release/VST3/07654 v2.vst3" editor.png
```

`SYNTH_QUICK=1` skips the long audio tests.

## Changing the emblem (optional)

The emblem beside MASTER is the pencil drawing itself: `tools/logo.py` takes the photo (`docs/logo_drawing.jpg`),
removes the paper, its uneven lighting and shadows and the blue ruled lines, keeps every pencil stroke with its own
darkness, and writes `assets/logo.png` (large) and `assets/logo_small.png` (the size the window shows). To use a new
drawing, photograph it, replace `docs/logo_drawing.jpg` (adjust `CROP` in the script to frame it) and run, from the
`07654` folder (needs Python with `numpy` and `Pillow`):

```
python tools/logo.py docs/logo_drawing.jpg assets/logo.png
```

`SYNTH_LOGO=logo.png` makes the test program draw the emblem large on a paper colour, to compare it with the drawing.

## Changing presets (optional)

`Source/Presets.h` is generated, so edit `tools/presets.py`, then run from the `07654` folder:

```
python tools/presets.py Source/Presets.h
```

To hear every preset without FL Studio, the test program can play them all into WAV files and print how loud each
one is (handy for keeping levels even): `SYNTH_RENDER=renders build/tests/Synth07654Tests_artefacts/Release/Synth07654Tests`.

A preset only lists what differs from the default sound; everything it does not mention goes back to its default
when it loads. Write values in the units the knobs show (Hz, seconds, cents, dB, 0..1 for percentages) and choices by
name (`'Saw'`, `'LP 24'`, `'Mono'`). The script checks names and choices; the tests check every value against the
real plugin, and the GitHub build fails if `Presets.h` was not regenerated.

---

## For whoever works on this next

What was kept from TAR PIT, and what was changed so it does not cause trouble later:

- **The EQ, the graph and the look come from TAR PIT**, with the namespace renamed from `TarEq` to `VoidEq` so the
  name fits any V/O/I/D plugin. Here the EQ has 10 bands (TAR PIT keeps 5): `numBands` in `Equalizer.h` sets it.
- **Presets are by name, not by position.** TAR PIT stores each preset as a fixed list of numbers, so adding one knob
  shifts every preset. Here each value is tied to its parameter id, choices are stored by name, and anything a preset does
  not list is reset to its default. New parameters and new choices (added at the end of a list) never break a preset.
- **Parameter ids are permanent.** FL Studio projects and automation refer to them (`osc1_wave`, `flt_cutoff`, ...).
  Rename what the user sees freely, but never an id. A new parameter can be added at any time: older projects load it
  at its default (the tests check this).
- **The state has a version number** (`stateVersion` in `PluginProcessor.h`). Raise it if a change ever needs old
  projects converted, and do the conversion in `setStateInformation`. Version 2 (5 to 10 EQ bands) is the example:
  the old high shelf `eq5_*` moves to `eq10_*`, so 5-band projects sound exactly as before (the tests check this).
- **Samples never touch the audio thread's timing**: files are read on a background thread into a new, read-only
  set; the audio thread picks it up only if it can do so without waiting; replaced sets are freed later on the
  message thread, never while a note still plays them.
- **One build for plugin and tests.** The tests are part of the main CMake project (one JUCE download, the same
  source list and compiler settings), so they always test exactly what ships.
- **The `#` in the name** is handled in `CMakeLists.txt` (see the comment there), and the GitHub build checks that the
  name arrived as `#07654 v2` on Windows.
- **Nothing on the audio thread allocates or locks**: voices, the held-key list and scratch buffers are all made in
  `prepareToPlay`; knobs are smoothed so automation never clicks; stolen voices fade out over 4 ms.
- **Mod wheel, pitch bend and sustain pedal in VST3** arrive through hidden "MIDI CC" parameters that JUCE adds
  (VST3 has no MIDI controller messages of its own). That is why a host lists about 2,170 parameters; only the first 101
  are the synth's.
