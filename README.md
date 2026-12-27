# KFITZ

A mono bass synth for garage and house (VST3, plus AU on Mac): 4-operator FM or 101-style analog, a saturation EQ, a three-band compressor and an optional linear phase high pass. Its window follows CHAKALAKA and TEHOM.

Every push builds and tests the Mac and Windows versions. Open the **Actions** tab, pick the latest run and download **KFITZ-Mac** or **KFITZ-Windows** at the bottom. Then follow INSTALL.txt inside.

- `Source/Params.h`: parameters and patches
- `Source/Engine.h`: the sound
- `Source/Editor.cpp`: the window
- `Tests/test.cpp`: automatic checks
- `Web/`: the browser test page. `clang++ --target=wasm32-wasi -O3 -std=c++17 -fno-exceptions -mexec-model=reactor -o kfitz.wasm Web/web.cpp`, then `python3 Web/make.py out kfitz.wasm`

Built with [JUCE](https://juce.com), which has its own licence terms if you share or sell the plugin.
