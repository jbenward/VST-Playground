# VST Playground 🎛️

This is a build for learning (messing around). I do not know what I'm doing (in general and with this). Step 1) I will make things in this until I can fool a silly person into thinking I DO know what I'm doing. Step 2) ??? Step 3) PROFIT.

A learning repo for building audio plugins (VST3) with [JUCE](https://juce.com) and CMake.

| Plugin | What it is | Status |
|---|---|---|
| [**Datapath-8**](#datapath-8) | Sound-mangling / configurable delay with a PDP-8/e / IMSAI 8080 style front panel | Rev A: input + output filter cards |
| **First Gain** | Step 01: the simplest useful plugin, a gain knob | Done |

![Datapath-8 front panel](docs/datapath-panel.png)

[![Build](https://github.com/jbenward/vst-playground/actions/workflows/build.yml/badge.svg)](https://github.com/jbenward/vst-playground/actions/workflows/build.yml)

---

## How a plugin works (the 2-minute version)

A plugin is a shared library (a `.vst3` bundle) that a **host** (your DAW: Reaper, Ableton, FL Studio, Bitwig…) loads into its own process. The host and plugin talk through the **VST3 API**. JUCE wraps that API, so you write one C++ class and JUCE can turn it into VST3, AU (macOS), AAX (Pro Tools), Standalone, and other formats.

```
 ┌──────────── DAW (host) ─────────────┐
 │  audio thread ──► processBlock() ───┼──► your DSP code (math on samples)
 │  UI thread    ──► createEditor()  ──┼──► your window (knobs, meters)
 │  save project ──► getStateInfo()  ──┼──► your parameters as XML
 └─────────────────────────────────────┘
```

| File | Role |
|---|---|
| `CMakeLists.txt` | The top-level build recipe. Downloads JUCE once and adds each plugin folder. |
| `plugins/<Name>/CMakeLists.txt` | Declares one plugin (name, IDs, formats, source files). |
| `plugins/<Name>/Source/PluginProcessor.*` | **The brain.** Defines the parameters and does the audio processing in `processBlock()`. |
| `plugins/<Name>/Source/PluginEditor.*` | **The face.** The GUI. It only edits parameters and never touches audio directly. |
| `plugins/<Name>/Tests/` | Automated DSP tests that run without a DAW. |
| `.github/workflows/build.yml` | CI: builds on Windows, macOS and Linux, runs the tests and pluginval, and uploads the `.vst3` files. |

**Key ideas to absorb early:**
1. **Audio arrives in blocks** (e.g. 512 samples at 48 kHz, about 10 ms). `processBlock` gets called for each block and must finish *fast*.
2. **The audio thread is sacred.** No memory allocation, locks, file I/O or `printf` in `processBlock`. Doing any of those causes clicks and dropouts.
3. **Parameters are the contract** between the DAW, the GUI and the DSP. `AudioProcessorValueTreeState` keeps all three in sync and handles automation and save/restore.
4. **Smooth your parameter changes.** Jumping straight from gain 0.2 to 0.8 produces an audible click, so `SmoothedValue` ramps between values instead.

---

## Setting up on Windows

### 1. Install the tools (one time)
- **Visual Studio 2022 Community** (free): <https://visualstudio.microsoft.com/vs/community/>
  In the installer, tick **"Desktop development with C++"**. That gives you the compiler, CMake and Ninja.
- **Git**: <https://git-scm.com/download/win>
- *(Optional)* **VS Code** with the *CMake Tools* and *C/C++* extensions, if you prefer it to Visual Studio.
- *(Optional)* A free DAW for testing. **Reaper** (fully functional free evaluation) works well for plugin dev.

### 2. Get the code and build

**Quick way:** in any PowerShell window, from the repo folder:
```powershell
.\build.ps1 -Run                 # builds Datapath-8 (Debug), then opens the Standalone app
.\build.ps1 -Test                # builds and runs the DSP tests
.\build.ps1 -Release -Install    # optimized build, copied into C:\Program Files\Common Files\VST3
.\build.ps1 -Plugin FirstGain    # build a different plugin
```
(If scripts are blocked, run `Set-ExecutionPolicy -Scope CurrentUser RemoteSigned` once.)

**Manual way** (what the script does), from **"Developer PowerShell for VS 2022"**:

```powershell
cd $HOME\source
git clone https://github.com/jbenward/vst-playground.git
cd vst-playground

cmake -B build                      # generate a Visual Studio solution (first run downloads JUCE, takes a minute)
cmake --build build --config Debug  # compile
```

The output lands in:
```
build\plugins\Datapath\Datapath_artefacts\Debug\VST3\Datapath-8.vst3        <- the plugin
build\plugins\Datapath\Datapath_artefacts\Debug\Standalone\Datapath-8.exe   <- run this to try it instantly
```

> **Prefer an IDE?** In Visual Studio use *File → Open → Folder…* and pick the repo. VS understands CMake natively. Select the `Datapath_Standalone` target and press F5.

### 3. Load it in your DAW
DAWs scan `C:\Program Files\Common Files\VST3`. Either:
- copy the `.vst3` there (needs admin), **or**
- add `...\build\plugins\Datapath\Datapath_artefacts\Debug\VST3` as an extra VST3 path in your DAW's plugin settings. This is the easiest option while developing, because each rebuild is picked up automatically after a rescan.

> ⚠️ Windows locks a loaded `.vst3`. Close the DAW (or remove the plugin) before rebuilding, or the build will fail to overwrite it.

### 4. Debugging inside a DAW
In Visual Studio, set the `Datapath_VST3` target's debug command to your DAW's `.exe` (e.g. `C:\Program Files\REAPER (x64)\reaper.exe`). Press F5, load the plugin, and breakpoints in `processBlock` will hit.
For quick tests without a full DAW, JUCE ships **AudioPluginHost** (`build\_deps\juce-src\extras\AudioPluginHost`), a minimal host you can build yourself.

---

## The development loop

```
edit code ─► cmake --build build ─► test (Standalone / DAW) ─► git commit ─► git push
                                                                               │
                         GitHub Actions builds Win/Mac/Linux + runs pluginval ◄┘
```
- Download CI builds from the **Actions** tab → pick a run → *Artifacts*.
- To cut a release: `git tag v0.1.0 && git push --tags`. CI attaches zipped plugins to a GitHub Release.

---

## Datapath-8

A sound-mangling / configurable-delay processor dressed as a 1970s minicomputer console, inspired by Sonic Charge's Permut8.

### Signal path (Rev A)
```
IN ──► [ STAGE 1: input filter card ] ──► [ CORE: empty ] ──► [ STAGE 2: output filter card ] ──► OUT
```
The **CORE** slot is a pass-through for now. The delay / mangling engine goes there next.

### Each filter card
| Control | What it does |
|---|---|
| **TOPOLOGY** paddles | Which analog circuit is modelled (details below). |
| **MODE** paddles | Low-pass, band-pass or high-pass. |
| **ON** paddle | Bypass. Off = audio passes through completely untouched. |
| **CUTOFF** | Filter frequency, 20 Hz – 20 kHz. |
| **RESO** | Resonance: emphasis at the cutoff. Ladder and K35 self-oscillate near the top. |
| **DRIVE** | Gain *into* the circuit (0 to +24 dB). Pushes the circuit's saturation for grit. |
| **LEVEL** | Gain *out of* the stage (−36 to +12 dB). Use it to rebalance after driving. |
| **DATA REGISTER** | Shows the last knob you touched as a 12-bit binary number, like a front panel showing memory. The lamp next to the knob's name shows which one it is. |
| **SIGNAL** lamps | Output level of the stage, 6 dB per lamp. The rightmost lamp = 0 dBFS. |

Switching topology or mode does a 5 ms fade-out, swap, fade-in, so it never clicks.

### The three topologies
| Paddle | Circuit | Character |
|---|---|---|
| **SVF** | State-variable filter (Oberheim SEM style), 12 dB/oct | Clean and smooth, with a soft clipper on the input. Very sharp resonance, so watch LEVEL at full RESO. |
| **LDR** | Transistor ladder (Moog style), 24 dB/oct | Saturates inside the loop. Thick when driven, and bass thins out as resonance rises. |
| **K35** | Korg-35 (MS-20 style) | Saturator in the feedback loop: aggressive and screamy. LP is 12 dB/oct; HP is 6 dB/oct at low resonance and sharpens as resonance rises, like the original. |

All three are *zero-delay-feedback* (TPT) models: they're solved so they respond like the analog circuit even under fast modulation.

### Code map
| File | What's in it |
|---|---|
| `Source/AnalogFilter.h` | The filter-card DSP: drive, topologies, level, click-free switching. |
| `Source/PluginProcessor.*` | Parameters and the signal path. |
| `Source/PanelComponents.h` | The console hardware: lamps, paddle switches, the register, the meter, the chrome knobs. All drawn in code. |
| `Source/PluginEditor.*` | Lays out the console. |
| `Tests/FilterTests.cpp` | Checks frequency response, stability at extreme settings, true bypass and click-free switching. |

### Datapath roadmap
- [x] **Rev A**: input/output filter cards with switchable topology
- [ ] **Rev B**: CORE = delay line (time, feedback, tempo sync) between the cards
- [ ] **Rev C**: Permut8-style "operators": bit-level manipulation of the delay read/write position, programmed from the paddle switches
- [ ] **Rev D**: Feedback routing through the filter cards, modulation (LFO on cutoff/delay time)
- [ ] **Rev E**: Presets ("programs") loaded like paper-tape images

---

## Learning roadmap (general concepts)

Each step teaches a new concept. Do them in order on a branch, commit, and push.

- [x] **01 Gain**: parameters, smoothing, state save/restore, basic GUI
- [ ] **02 Pan / stereo width**: per-channel processing
- [x] **03 Filters**: done in Datapath-8 (SVF, ladder, Korg-35)
- [x] **04 Level meter**: done in Datapath-8 (atomics + `Timer` → SIGNAL lamps)
- [ ] **05 Distortion / saturation**: waveshaping, oversampling (`juce::dsp::Oversampling`)
- [ ] **06 Delay**: circular buffers, feedback, tempo sync from the host's `AudioPlayHead`
- [x] **07 Custom look**: done in Datapath-8 (`PanelLookAndFeel`, custom components)
- [ ] **08 Synth**: MIDI input, `Synthesiser` / `SynthesiserVoice`, oscillators and envelopes

---

## Licensing note
JUCE is dual-licensed: AGPLv3, or JUCE's own EULA with a **free Starter tier** for individuals and small businesses below a revenue limit. Read the current terms at <https://juce.com/get-juce/> before distributing anything you build.
