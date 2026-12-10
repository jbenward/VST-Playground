# VST Playground 🎛️

This is a build for learning (messing around). I do not know what I'm doing (in general and with this). Step 1) I will make things in this until I can fool a silly person into thinking I DO know what I'm doing. Step 2) ??? Step 3) PROFIT.

A learning repo for building audio plugins (VST3) with [JUCE](https://juce.com) and CMake.
It starts with the simplest useful plugin, a **gain knob**, and grows one step at a time.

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
| `CMakeLists.txt` | The build recipe. Downloads JUCE and declares the plugin (name, IDs, formats). |
| `Source/PluginProcessor.*` | **The brain.** Defines the parameters and does the audio processing in `processBlock()`. |
| `Source/PluginEditor.*` | **The face.** The GUI. It only edits parameters and never touches audio directly. |
| `.github/workflows/build.yml` | CI: builds on Windows, macOS and Linux, tests with pluginval, and uploads the `.vst3` files. |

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
.\build.ps1 -Run        # builds Debug, then opens the Standalone app
.\build.ps1 -Release    # optimized build
.\build.ps1 -Install    # also copies the .vst3 into C:\Program Files\Common Files\VST3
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
build\FirstGain_artefacts\Debug\VST3\First Gain.vst3        <- the plugin
build\FirstGain_artefacts\Debug\Standalone\First Gain.exe   <- run this to try it instantly
```

> **Prefer an IDE?** In Visual Studio use *File → Open → Folder…* and pick the repo. VS understands CMake natively. Select the `FirstGain_Standalone` target and press F5.

### 3. Load it in your DAW
DAWs scan `C:\Program Files\Common Files\VST3`. Either:
- copy `First Gain.vst3` there (needs admin), **or**
- add `...\build\FirstGain_artefacts\Debug\VST3` as an extra VST3 path in your DAW's plugin settings. This is the easiest option while developing, because each rebuild is picked up automatically after a rescan.

> ⚠️ Windows locks a loaded `.vst3`. Close the DAW (or remove the plugin) before rebuilding, or the build will fail to overwrite it.

### 4. Debugging inside a DAW
In Visual Studio, set the `FirstGain_VST3` target's debug command to your DAW's `.exe` (e.g. `C:\Program Files\REAPER (x64)\reaper.exe`). Press F5, load the plugin, and breakpoints in `processBlock` will hit.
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

## Roadmap: suggested next steps

Each step teaches a new concept. Do them in order on a branch, commit, and push.

- [x] **01 Gain**: parameters, smoothing, state save/restore, basic GUI
- [ ] **02 Pan / stereo width**: per-channel processing
- [ ] **03 Low-pass filter**: `juce::dsp::StateVariableTPTFilter`, cutoff + resonance
- [ ] **04 Level meter**: passing data from the audio thread to the GUI safely (atomics + `Timer`)
- [ ] **05 Distortion / saturation**: waveshaping, oversampling (`juce::dsp::Oversampling`)
- [ ] **06 Delay**: circular buffers, feedback, tempo sync from the host's `AudioPlayHead`
- [ ] **07 Custom look**: `LookAndFeel` for your own knob graphics
- [ ] **08 Synth**: MIDI input, `Synthesiser` / `SynthesiserVoice`, oscillators and envelopes

---

## Licensing note
JUCE is dual-licensed: AGPLv3, or JUCE's own EULA with a **free Starter tier** for individuals and small businesses below a revenue limit. Read the current terms at <https://juce.com/get-juce/> before distributing anything you build.
