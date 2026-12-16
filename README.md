# VoxWave Master

One-knob-to-full-control mastering for beats and songs, in a single insert: a three-band
multiband stage, a glue compressor with automatic make-up, a four-band EQ, stereo width
and a 4x oversampled soft clipper. VST3 and AU, for macOS and Windows. Part of the
VoxWave plugin series, with the same Liquid-Glass look as VoxWave Glue.

![VoxWave Master, dark mode](Assets/screenshot.png)

![VoxWave Master, light mode](Assets/screenshot-light.png)

## Download

Get the latest build from **[GitHub Releases](https://github.com/j7723938-web/voxwave-master/releases/latest)**.

| Platform | File | Copy to |
| --- | --- | --- |
| macOS (Intel and Apple Silicon) | `VoxWave-Master-macOS.zip` | `.component` → `~/Library/Audio/Plug-Ins/Components`<br>`.vst3` → `~/Library/Audio/Plug-Ins/VST3` |
| Windows (64-bit) | `VoxWave-Master-Windows.zip` | `.vst3` → `C:\Program Files\Common Files\VST3` |

In FL Studio, open *Options → Manage plugins* and click *Find installed plugins* after copying.

The builds are not signed or notarised yet. If macOS blocks the plugin, clear the quarantine flag once:

```sh
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/Components/"VoxWave Master.component"
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/"VoxWave Master.vst3"
```

## Signal flow

```
Input → 3-band split (120 Hz / 4.5 kHz, Linkwitz-Riley 24 dB/oct) → SUB / PUNCH / AIR level
      → band compression → sum → EQ → width → DRIVE (glue compressor + make-up + saturation)
      → loudness push + soft clipper (4x oversampled) → VOLUME → meter
```

## Controls

| Control | Range | Default | What it does |
| --- | --- | --- | --- |
| **SUB** | ±12 dB | 0 dB | Level of everything below 120 Hz (808, sub) |
| **PUNCH** | ±12 dB | 0 dB | 120 Hz – 4.5 kHz: kick, snare, body |
| **AIR** | ±12 dB | 0 dB | Above 4.5 kHz: hats, melody, presence |
| **DRIVE** | 0–100 % | 25 % | Loudness. Threshold 0 → −30 dBFS at 4:1; the automatic make-up gives back what came off the peaks, plus gentle tanh saturation. With CLIP on, DRIVE also pushes up to +12 dB into the clipper, which is what makes the beat audibly louder |
| **LOW** | ±6 dB | 0 dB | 80 Hz shelf |
| **LO-MID** | ±6 dB | 0 dB | 500 Hz bell, Q 1 |
| **HI-MID** | ±6 dB | 0 dB | 3 kHz bell, Q 1 |
| **HIGH** | ±6 dB | 0 dB | 10 kHz shelf |
| **WIDTH** | 0–200 % | 100 % | Mid/side width; 0 % is mono. Above 150 % the plugin warns about mono compatibility |
| **CLIP** | on/off | on | Soft clipper, 4x oversampled. Off = no loudness push, DRIVE then only compresses |
| **CEILING** | −6…0 dB | −1 dB | The clipper's ceiling; while CLIP is on, the output never exceeds it (before VOLUME) |
| **VOLUME** | −inf…+6 dB | 0 dB | Output gain |

Each band also gets a light, fixed compression (SUB 2:1 30/100 ms, PUNCH 3:1 5/80 ms, AIR 2:1 10/60 ms).
**Interface (v2):** shader-based Liquid Glass (refraction, chromatic dispersion, specular highlights,
soft shadows), rendered on the GPU with OpenGL. Dark mode by default, light mode as an option. The audio
processing is identical to 1.x.

Every parameter is smoothed and can be automated. The oversampling adds a few samples of latency,
which is reported to the host.

**Presets:** Clean, Loud, Warm, Crisp, 808 Heavy, Trap, Boom Bap, Pop, Lo-Fi, plus your own via SAVE
and LOAD. User presets (`*.masterpreset`) are stored in `~/Library/Application Support/VoxWave/Master/Presets`
on macOS and `%APPDATA%\VoxWave\Master\Presets` on Windows.

**Making a beat loud:** leave CLIP on with the ceiling at −1 dB and turn DRIVE up. Around 50 % the beat
is clearly louder (about +5 dB push), 70–100 % is competitive loudness (+7.5 to +12 dB). Stop when the kick
loses its snap, then use SUB / PUNCH / AIR for balance. *Loud* and *Trap* are good starting points.

## Building

Requires CMake 3.22+ and a C++17 compiler (Xcode on macOS, Visual Studio 2022 or later on Windows).
JUCE 8 and the shared [VoxWave Liquid Glass](https://github.com/j7723938-web/voxwave-liquid-glass) UI
module are included as submodules. Minimum systems: macOS 10.15, Windows 10 (64-bit).

```sh
git clone --recursive https://github.com/j7723938-web/voxwave-master.git
cd voxwave-master
cmake -B build
cmake --build build --config Release --parallel
```

The plugins end up in `build/VoxWaveMaster_artefacts/Release`. To build and run the DSP tests,
configure with `-DVOXWAVE_BUILD_TESTS=ON` and run `VoxWaveMasterTests`.
`-DVOXWAVE_BUILD_SNAPSHOT=ON` builds `VoxWaveMasterSnapshot`, which renders the screenshots above.

## License

The source code in this repository is released under the [MIT License](LICENSE). JUCE is licensed
separately under the AGPLv3 or a commercial JUCE licence, which also applies to binaries built with it.

---

Made by VoxWave
