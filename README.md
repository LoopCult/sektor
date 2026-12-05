# Sektor

A free five-band frequency isolator and stereo utility by [Loop Cult](https://loopcult.com). Split the sound into five frequency ranges, listen to each one on its own, and shape it.

VST3 (macOS, Windows) and Audio Unit (macOS). Download the installers at [loopcult.com/sektor](https://loopcult.com/sektor/).

## Build

CMake 3.22+ and a C++17 compiler. JUCE 8.0.4 is downloaded automatically.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

## License

AGPL-3.0, see [LICENSE](LICENSE) and [NOTICE](NOTICE). The Loop Cult name and logo are not part of the license.
