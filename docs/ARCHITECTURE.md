# NATURA — Technical architecture

```
Host (VST3 / AU / Standalone / future AAX)
 └─ Plugin wrapper (JUCE)            Source/Plugin      APVTS ⇄ ParamRegistry, MIDI → MidiEvent, state, MIDI learn
     ├─ GUI (JUCE)                    Source/GUI         panels, LCDs, spectrum, motion pad
     ├─ Preset management (JUCE)      Source/Presets     files, favourites, randomiser, morph
     └─ NaturaEngine (pure C++20)     Source/Core        no JUCE, no platform code
         ├─ ParamSnapshot  ← host values every block; ModMatrix writes effective values every 32 samples
         ├─ 8 × SourceModule          Source/Sources     32 voices × procedural generator
         │    ├─ Arpeggiator, LFO, ADSR, HPF, organic micro-modulation
         │    └─ BehaviourEngine      Source/Behaviour   multi-stage events → intensity/speed/pitch/motion
         ├─ SubOsc, Noise, Sample(hybrid)
         ├─ EventSequencer, MotionDesigner
         ├─ Buses: NATURAL (dry) · FX send · SPACE send
         └─ FxRack (12 effects, order, serial/parallel) → CINEMATIC bus → master + safety limiter
```

Processing runs in control blocks of 32 samples: MIDI → modulation sources → matrix → sequencer → generators →
routing → effects → master. Each block the GUI receives telemetry through atomics / lock-free FIFOs only.

## Sound engines (models and approximations)

| Source | Model | Approximation chosen |
|---|---|---|
| Birds & Wings | flap oscillator, asymmetric down/upstroke pressure pulses (band-limited noise), feather friction + crackle, wing claps, 3-mode body, aerodynamic flow ∝ v², flap-gliding | aeroacoustics reduced to filtered noise pulses shaped by wing kinematics |
| Animal Movement | gait generator (crawl / walk / trot / gallop / jump) → Hertz-like contact force → surface model (modal + granular + squelch + scrape), mass-dependent body boom | contact mechanics approximated by half-sine force pulses |
| Human Foley | heel–toe footsteps, shoe hardness, 8 surfaces, clothing friction + crinkle, breathing with inhale/exhale formants, body impacts | — |
| Insects | band-limited additive wing-beat buzz, thorax formant, swarm of up to 6 individuals with wander, butterfly flaps < 40 Hz, stridulation chirps, micro-clicks | — |
| Water | Minnaert bubbles (f = 3.26/r), van den Doel damping & pitch rise, Poisson drops, flow populations, splashes, viscosity, underwater filtering | no fluid simulation (CFD is not real-time) |
| Wind | asymmetric stochastic gusts + turbulence, decorrelated stereo body, hiss, rumble, Aeolian tones f = St·U/d on high-Q resonators | — |
| Earth & Vegetation | PhISEM-style stochastic micro-collisions per material, avalanche clustering, drag friction, material modal body, fracture + splinter sequences, ice chirps | — |
| Abstract Organic | 4 cyclic phase-modulated operators + Lorenz attractor + morphing vowel formants + breath + bio-chatter | — |

## Effects
STFT-based (1024, 75 % overlap, own FFT): Spectral Morph, Spectral Distortion. Granular / buffer: Granular Freeze,
Time Warp (pitch-preserving), Glitch (tempo-synced). Resonator: 8-mode banks, 4 materials. Frequency Shifter: IIR
Hilbert (Niemitalo). Space: 8-line modulated FDN + uniformly partitioned convolution (procedural or user IR). Doppler:
physical propagation delay d/c, 1/r, air absorption, azimuth. Pitch Dimension: dual-tap delay shifter + harmoniser +
micro-pitch. Spatial Motion: M/S width, auto-pan, distance cues, follows the Motion Designer. Sub Harmonic: octave-
divider with envelope shaping and low enhancement.

## Real-time rules
No allocation, file I/O, locks or blocking in `processBlock`. Data shared with other threads uses atomics,
`juce::AbstractFifo`, or single-slot pointer hand-over where deletion happens on the message thread.
