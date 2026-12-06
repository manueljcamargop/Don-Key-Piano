# Don-Key Piano

Open-source, free acoustic piano synthesizer plugin (**VST3 / AU / Standalone**) built in C++20 with **JUCE** for **macOS, Windows, and Linux**.

## Features
- **Native SFZ + FLAC/WAV Engine**: Built-in SFZ parser (`<control>`, `<global>`, `<group>`, `<region>`, `#define`, `#include`, velocity layers, round-robin, release triggers, `rt_decay`, AHDSR envelopes, looping).
- **Acoustic Piano DSP**:
  - 96-voice polyphony with Catmull-Rom cubic interpolation & intelligent voice stealing
  - Full pedal support: **Sustain (CC64)**, **Sostenuto (CC66)**, and **Una Corda / Soft (CC67)**
  - **Velocity Curve** shaping, **Dynamic Tone / Lid Position** filter, **Sympathetic String Resonance**, **Mid/Side Stereo Width**, **Acoustic Room Reverb**, and transparent soft limiter
  - Lock-free background sample loading & bank caching for instant switching between pianos
- **Supported Open-Source Sample Banks**:
  1. **Salamander Grand Piano V3 (Yamaha C5)** — CC-BY 3.0 (Alexander Holm)
  2. **Upright Piano KW (Kawai)** — CC0 1.0 Public Domain (Gonzalo & Roberto / FreePats)
  3. **Custom SFZ** — Load any `.sfz` piano library directly from the plugin

## Quick Start

### 1. Download Legal Open-Source Samples
Audio sample banks are excluded from Git to keep the repository lightweight. Run:

- **macOS / Linux:**
  ```bash
  ./scripts/download_samples.sh
  ```
- **Windows (PowerShell):**
  ```powershell
  .\scripts\download_samples.ps1
  ```

The plugin automatically searches for sample banks in:
- `<PluginBundle>/Contents/Resources/Samples` (macOS) or `<PluginDir>/Samples` (Windows/Linux)
- `~/Music/DonKeyPiano/Samples`
- User/Common Application Data `DonKeyPiano/Samples`
- `assets/samples` (when built with `-DDONKEY_USE_DEV_SAMPLES_DIR=ON`)

### 2. Build (macOS, Windows, Linux)
```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
ctest --test-dir build --build-config Release --output-on-failure
```

To install the macOS VST3 to your user plugin folder after building:
```bash
cp -R "build/DonKeyPiano_artefacts/Release/VST3/Don-Key Piano.vst3" ~/Library/Audio/Plug-Ins/VST3/
```

## License & Credits
- Plugin source code: **GNU General Public License v3.0 (GPLv3)** — see [LICENSE](LICENSE).
- Sample library attributions and licenses: see [CREDITS.md](CREDITS.md).
