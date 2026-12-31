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
  1. **Studio Grand C5 (Yamaha)** — Prefers **Accurate-Salamander V6+** (`CC-BY 3.0`) when installed, falls back to **Salamander Grand Piano V3** (`CC-BY 3.0`, Alexander Holm / FreePats)
  2. **Kawai Upright KW** — `CC0 1.0` Public Domain (Gonzalo & Roberto / FreePats)
  3. **Concert Grand D (Alta RAM)** — **The bitKlavier Grand** (Steinway Model D, `CC-BY 4.0`, Dan Trueman / Princeton University). Displays a high-RAM warning badge and measured RAM usage inside the plugin (1–3+ GB RAM depending on mic/resolution; 16 GB RAM recommended).
  4. **Custom SFZ** — Load any `.sfz` piano library directly from the plugin

## Quick Start

### 1. Download Legal Open-Source Samples
Audio sample banks are excluded from Git to keep the repository lightweight. To install the default lightweight banks (Salamander V3 + Upright KW), run:

- **macOS / Linux:**
  ```bash
  ./scripts/download_samples.sh
  ```
- **Windows (PowerShell):**
  ```powershell
  .\scripts\download_samples.ps1
  ```

#### Optional Higher-Quality Banks (installed separately due to size)
- **Studio Grand C5 (Accurate-Salamander V6+):** Download from [Accurate-Salamander](https://www.ir.isas.jaxa.jp/~cyamauch/AccurateSalamander/) and extract into `<Samples>/AccurateSalamanderGrandPiano/` (keeps `sfz_daw/` intact). Don-Key Piano detects it automatically and prioritizes it over Salamander V3.
- **Concert Grand D (The bitKlavier Grand — ⚠️ High RAM):** Download a mic/resolution pack from [The bitKlavier Grand](https://bitklavier.com/the-bitklavier-grand/) (e.g. Binaural 48 kHz/24-bit on Archive.org), extract into `<Samples>/bitKlavierGrand/`, and generate the SFZ mapping:
  ```bash
  python3 scripts/generate_bitklavier_sfz.py <Samples>/bitKlavierGrand
  ```
  > Because Don-Key Piano currently loads all decoded audio into RAM (no disk streaming yet), Concert Grand D can consume **1–3+ GB of RAM** depending on the chosen pack.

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
