# Sektor

A free five-band frequency isolator and stereo utility by [Loop Cult](https://loopcult.com). Split the sound into five frequency ranges, listen to each one on its own, and shape it.

* **Five bands** with crossovers at 60, 130, 1300 and 6000 Hz by default; drag the yellow tags up or down, or double-click to type a frequency. Slope 24, 12 or 6 dB/oct.
* **Per band** - Gain (-12 to +12 dB), Width (-100 % = mono, 0 = untouched, +100 % = twice the side), polarity flip, Mute, Solo and a peak meter.
* **Master** - Monitor (L, R, M or S: listen to one channel, the mid or the side), LR swap, Mono, a stereo phase meter, Dim (-18 dB), Output (-24 to +24 dB), Bypass and Init (everything back to default).
* **Phase aligned** - with every control at its default the bands add up flat at every slope.
* **Latency** - none.

Formats: VST3, Audio Unit (macOS), Standalone. macOS 11+ (Apple Silicon and Intel), Windows 10/11 (x64).

## Download

Installers (macOS `.pkg`, Windows `.exe`) are on the
[Releases](https://github.com/LoopCult/sektor/releases) page.

* macOS: signed and notarized by Apple.
* Windows: not code-signed. SmartScreen may show "Windows protected your PC";
  choose **More info -> Run anyway**.

## Build from source

Requires CMake 3.22+ and a C++17 compiler (Xcode on macOS, Visual Studio on Windows).
JUCE 8.0.4 is downloaded automatically.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

Offline test:

```bash
cmake --build build --target SektorTest --config Release
./build/SektorTest_artefacts/Release/SektorTest
```

## License

AGPL-3.0, see [LICENSE](LICENSE) and [NOTICE](NOTICE). The idea (a frequency isolator with mute and solo per band) is a common one; no code from any other plugin is used. The Loop Cult name and logo are not part of the license.
