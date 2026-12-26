# NATURA — DEVELOPMENT_STATUS

**Build status (2026-12-23) — first full trial build, authorised by the owner ("nastavi"):**
- Platform: Linux x86_64, GCC 13, CMake 3.28, JUCE 8.0.4 (local checkout). ALSA/JACK disabled for the trial
  (headers not available in the build sandbox); X11 extension headers supplied as minimal ABI-compatible stubs.
- Built: `natura_core`, `natura_tests`, `natura_demo`, **NATURA VST3**, **NATURA Standalone** (Release + Debug + ASan).
- `natura_tests`: **21 745 checks, 0 failures.**
- **pluginval strictness 10 (Release VST3): SUCCESS. pluginval strictness 5 under AddressSanitizer: SUCCESS, no memory errors.**
- Standalone launches and renders the GUI (real screenshot: `docs/images/gui_real_standalone_linux.png`).
- Warnings: 35, all sign-conversion / float-equality style warnings from JUCE's recommended warning set; none functional.
- NOT yet done: macOS (universal, AU + auval) and Windows builds, DAW listening tests, CPU profiling.

Bugs found and fixed by the trial build:
1. 4 compile errors (`juce::File = {}` ambiguous in JUCE 8) → `juce::File()`.
2. Crash at start-up: procedural IR written before `prepareToPlay` allocated the convolver → guarded (`prepared()`).
3. Use-after-free (found with ASan + pluginval): the processor's `juce::Timer` could fire on an already deleted
   instance when a host destroys plugins off the message thread → replaced by a joined housekeeping thread;
   IR generation and re-preparation now serialised by a mutex.
4. Non-ASCII "·" in a GUI string literal (JUCE expects ASCII from `const char*`) → replaced.
5. Linux fonts now use JUCE's default sans / mono faces.

Earlier (demo render, 2026-12-20): MIDI/parameter ordering, modal-resonator DC, per-engine loudness — see git history.

## Completed modules (source written, statically reviewed)

| Layer | Files | Notes |
|---|---|---|
| Core | `Source/Core/Common.h`, `Parameters.h/.cpp`, `NaturaEngine.h/.cpp` | Platform-independent, no JUCE. 786 registry entries (774 host-automatable parameters, 12 internal reserved slots) in a single registry. |
| DSP primitives | `Source/DSP/*` | TPT SVF, one-pole, DC blocker, envelope follower, 7 noise colours, cubic delay line, ring buffer, radix-2 FFT, streaming STFT, PolyBLEP osc, modal resonators / banks, impact exciter, chirp (bubble/grain) pool |
| Physical models | `Source/PhysicalModels/SurfaceModel.h` | 12 surface materials (contact + modal + granular + squelch + scrape) |
| 8 procedural sources | `Source/Sources/*.h` | Birds & Wings, Animal Movement, Human Foley, Insects & Organisms, Water & Fluid, Wind & Air, Earth & Vegetation, Abstract Organic — each with 10 dedicated physical parameters |
| Source module | `SourceModule.h` | 32 voices per source, voice stealing with 1.5 ms steal fade, ADSR, LFO (7 shapes, sync, phase, fade-in, destination), organic MOD AMOUNT/RATE, HPF, arpeggiator, behaviour engine, sustain pedal, per-channel pitch bend (MPE), routing + 2 sends |
| SUB OSC / NOISE / SAMPLE | `AuxGenerators.h` | Sub: 4 waves, −1/−2/−3 oct, drive, ADSR, LFO. Noise: 7 types, filter, ADSR, mod, LFO, HPF, width, 5 character layers (air, friction, feather, wind, organic). Sample: playback / granular, lock-free hand-over |
| Behaviour engine | `Source/Behaviour/BehaviourEngine.h` | Stage tables for all 8 sources; modes Off / One-Shot / Loop / Hold & Release; speed, intensity, duration, randomness, variation, transition, sequence variants, trigger modes |
| Arpeggiator | `Source/Arpeggiator/Arpeggiator.h` | Up/Down/Up-Down/Random/As Played, rate, gate, swing, octaves, steps, hold, host sync, procedural-event target |
| Modulation matrix | `Source/Modulation/ModMatrix.h` | 16 slots, 39 sources, every modulatable float parameter as destination, depth, polarity, 4 curves |
| Event sequencer | `Source/Sequencer/EventSequencer.h` | 16 steps (active / probability / value), notes / procedural events / behaviour-stage advance, free / transport / MIDI-gate, swing, variation |
| Motion designer | `Source/Spatial/MotionDesigner.h` + GUI pad | 16-point closed path, Catmull-Rom smoothing, DAW-synced or free; outputs position, speed, direction, acceleration |
| 12 cinematic effects | `Source/Effects/*` | Spectral Morph, Granular Freeze, Time Warp, Resonator, Glitch/Stutter, Frequency Shifter, Convolution/Space, Doppler Motion, Pitch Dimension, Spectral Distortion, Spatial Motion, Sub Harmonic; reorderable, serial/parallel, ON/MIX/LEVEL, dry-path latency alignment, per-effect presets |
| Audio analysis | `Source/AudioAnalysis/ReferenceAnalyzer.*` | Spectral, transient, frequency, temporal, envelope, texture, loop analysis → parameter guidance |
| Presets | `Source/Presets/*` | 500/500 slot limits, 14 categories, save / save-as / rename / delete / search / favourites / import / export, effect presets, randomiser with locks and intensity, A/B preset morph; 43 factory presets |
| Plugin wrapper | `Source/Plugin/PluginProcessor.*` | APVTS from the registry, state save/restore incl. FX order, motion path, MIDI-learn map, locks, sample / IR paths; MIDI learn; scope feed |
| GUI | `Source/GUI/*` | **v2 "Cool Steel" (dark, modern, decluttered, chosen by the owner):** steel-graphite panels, ice-blue accents, brushed-graphite frame, black knobs with coloured value arcs, black LCDs with light lettering, LED buttons, pill switches; source modules show 4 key controls, all others on pages (Detail: Physical / Env·LFO·Filter / Arp·Behaviour; SUB, NOISE, FX cells paged) — no control removed; 8 source modules, detail panel, SUB, NOISE, FX section, workbench (matrix, sequencer, motion, global, sample & analysis), spectrum + meters, zoom 50–150 %, resizable, scrollable, **fiftyONE3 plaque bottom right** |
| Tests | `Tests/NaturaTests.cpp` | Registry, factory-preset IDs, ADSR, LFO, filter stability, FFT round trip, arpeggiator order, behaviour hold/release, all sources × 3 sample rates × random block sizes with all effects on |
| Build system | `CMakeLists.txt`, `scripts/*`, `.github/workflows/build.yml` | Prepared only; CI is `workflow_dispatch` (manual) — never triggered |

## In progress / next (after authorised compilation)
1. Compile on macOS (universal), Windows, Linux; fix compiler errors/warnings (expected: some, since nothing has been compiled).
2. Run `natura_tests`; profile CPU per source; tune default levels and gain staging of every engine by listening.
3. Validate with pluginval (VST3) and auval (AU, Logic Pro).
4. Visual QA of the GUI at every zoom level on high-DPI displays.

## Remaining modules / planned work
- AAX format (architecture ready: add the AAX SDK path and `AAX` to `FORMATS`).
- Per-voice modulation matrix (currently control-rate and global — see known issues).
- Factory bank growth towards 500 presets once engines are tuned by ear (currently 43 hand-designed presets; no placeholders).
- Expandable/collapsible source modules (all controls are currently always visible; layout scrolls instead).
- Unit tests for preset serialisation (requires JUCE in the test target).

## Known issues / limitations (honest list)
- **Untested**: no compile, no run, no listening. Level balance between sources and effects is estimated, not measured.
- Modulation matrix and source LFOs run at control rate (32 samples) and are global per source, not per voice. Velocity
  and MPE pitch bend are per voice; MPE pressure / timbre enter the matrix as global values.
- MIDI events are applied with ≤ 32-sample (≈0.7 ms) quantisation.
- Spectral Morph / Spectral Distortion have 1024 samples wet latency (dry path is aligned inside the rack; the plugin
  reports 0 latency to the host). Convolution wet path has 512 samples latency (acceptable for reverb).
- Changing the procedural IR in Convolution mode briefly clears the reverb tail (IR swap without crossfade).
- Preset morph is applied on the message thread by setting parameters (host sees automation while morphing).
- Physically based models are perceptual approximations at practical CPU cost (e.g. Minnaert bubbles instead of CFD,
  modal bodies instead of FEM, Strouhal-tuned resonators for Aeolian tones). See `docs/ARCHITECTURE.md`.
- Fonts: Futura / Avenir Next (macOS), Bahnschrift / Segoe UI (Windows), DejaVu (Linux) are requested; JUCE falls
  back to the system default if missing. No font files are bundled.

## Architectural decisions
- DSP core (`natura_core` static library) has **no JUCE and no platform headers**; JUCE is only used for the plugin
  wrapper, preset files and GUI → future AAX or other wrappers need no DSP changes.
- One parameter registry is the single source of truth (host parameters, presets, matrix destinations, randomiser).
- Real-time safety: all allocation in `prepare()`; sample / IR / motion-path / MIDI-learn hand-over is lock-free;
  no file I/O, locks or allocation in the audio callback; denormals flushed (`ScopedNoDenormals` + `flushDenormal`).
- Click-free: smoothed effect on/off, mix and level; ADSR retriggers from the current level; steal fade.

## Dependencies
- JUCE 8.0.4 (fetched by CMake or a local checkout via `NATURA_JUCE_DIR`), CMake ≥ 3.22, a C++20 compiler
  (MSVC 2022, Xcode 14+/Apple Clang, GCC 11+/Clang 14+). Linux: the usual JUCE packages (ALSA, X11, freetype…).
