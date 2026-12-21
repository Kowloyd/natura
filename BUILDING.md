# Building NATURA

> Per the project specification, **do not build until the owner explicitly authorises it.**
> The scripts below are prepared but have never been run.

Requirements: CMake ≥ 3.22, C++20 compiler, Git (JUCE 8.0.4 is fetched automatically), or pass
`-DNATURA_JUCE_DIR=/path/to/JUCE`.

| Platform | Command (after approval) | Output |
|---|---|---|
| macOS (Intel + Apple Silicon universal) | `scripts/build_mac.sh` | `build-mac/NATURA_artefacts/Release/{VST3,AU,Standalone}` |
| Windows 10/11 (VS 2022) | `scripts\build_windows.bat` | `build-win\NATURA_artefacts\Release\{VST3,Standalone}` |
| Linux | `scripts/build_linux.sh` | `build-linux/NATURA_artefacts/Release/{VST3,Standalone}` |

Unit tests (DSP core only): `ctest --test-dir <build-dir> -C Release`.

Install manually after a successful build (COPY_PLUGIN_AFTER_BUILD is off on purpose):
- macOS: `~/Library/Audio/Plug-Ins/VST3/` and `~/Library/Audio/Plug-Ins/Components/` (then `auval -v aumu Natr F513`)
- Windows: `C:\Program Files\Common Files\VST3\`
- Linux: `~/.vst3/`

CI (`.github/workflows/build.yml`) runs **only** when started manually (`workflow_dispatch`).
