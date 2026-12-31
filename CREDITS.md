# Credits & Licenses — Don-Key Piano

Don-Key Piano is a free, open-source acoustic piano VST3/AU/Standalone plugin released under the **GNU General Public License v3.0 (GPLv3)** (see [LICENSE](LICENSE)).

## Acoustic Piano Sample Libraries

### 1. Studio Grand C5 — Accurate-Salamander / Salamander Grand Piano V3 (Yamaha C5)
- **Original Author:** Alexander Holm (`Salamander Grand Piano V3`)
- **Accurate-Salamander V6+ Retuning & SFZ Optimization:** Chisato Yamauchi (retuned by Hiroharu Narikawa; SFZ scripts/adjustments with Jeff Learman)
- **SFZ+FLAC Packaging / Updates:** FreePats project (`freepats.zenvoid.org`) / community contributors
- **License:** Creative Commons Attribution 3.0 Unported (**CC-BY 3.0**)
  - https://creativecommons.org/licenses/by/3.0/
- **Sources:**
  - Accurate-Salamander: https://www.ir.isas.jaxa.jp/~cyamauch/AccurateSalamander/
  - Salamander V3 (FreePats): https://freepats.zenvoid.org/Piano/acoustic-grand-piano.html#SalamanderGrandPiano
- **Notes:** Recorded with a pair of AKG C414 microphones in AB position; 16–20 velocity layers, hammer noise, string resonances, and pedal noise. Don-Key Piano automatically prefers Accurate-Salamander V6+ when installed and falls back to Salamander Grand V3.

### 2. Kawai Upright KW (Upright Piano KW)
- **Authors:** Gonzalo and Roberto (Zenvoid / FreePats project), recorded in Spain with thanks to Inma Martínez de Miguel and Claudia Marín Martínez.
- **License:** Creative Commons CC0 1.0 Universal (**Public Domain Dedication**)
  - https://creativecommons.org/publicdomain/zero/1.0/
- **Source:** https://freepats.zenvoid.org/Piano/acoustic-grand-piano.html#UprightKW

### 3. Concert Grand D — The bitKlavier Grand (Steinway Model D)
- **Author:** Dan Trueman / Princeton University (recorded at Taplin Auditorium, Princeton)
- **License:** Creative Commons Attribution 4.0 International (**CC-BY 4.0**)
  - https://creativecommons.org/licenses/by/4.0/
- **Source:** https://bitklavier.com/the-bitklavier-grand/
- **Notes:** Multi-mic Steinway D concert grand (16 velocity layers, harmonic release resonances, hammer release noises, and pedal noises). Converted to SFZ locally via `scripts/generate_bitklavier_sfz.py`. Not bundled in the default repository or CI installer due to file size and high RAM usage.

## Frameworks & Standards
- **JUCE Framework** — Cross-platform C++ audio plugin framework (GPLv3 / JUCE licensing): https://juce.com / https://github.com/juce-framework/JUCE
- **Steinberg VST3** — Virtual Studio Technology 3 (GPLv3 via JUCE): https://www.steinberg.net
