# NATURA
### Procedural Nature Synthesis & Cinematic Sound Design — by fiftyONE3

NATURA is a modular software instrument that **generates natural sounds from mathematical and physical models,
with no samples required**, and transforms them into cinematic sound design. Optional sample-based and hybrid
synthesis is included.

* 8 independent procedural sources (Birds & Wings, Animal Movement, Human Foley, Insects & Organisms, Water & Fluid,
  Wind & Air, Earth & Vegetation, Abstract Organic), each with 10 dedicated physical parameters, its own ADSR, LFO,
  HPF, organic modulation, arpeggiator, behaviour engine, routing and sends, 32 voices.
* SUB OSC, NOISE GENERATOR (7 colours + 5 character layers), SAMPLE / granular hybrid layer.
* Behaviour Engine (e.g. bird flight: takeoff → acceleration → flight → turning → deceleration → landing).
* 16-slot modulation matrix, 16-step procedural Event Sequencer, drawable Motion Designer.
* 12 cinematic master effects, reorderable, serial or parallel.
* Presets (500 factory / 500 user slots, categories, search, favourites, import/export), randomiser with locks,
  A/B preset morph, MIDI learn, MPE pitch bend, host sync.
* Light vintage-modern GUI: dark wood frame, cream panels, black knobs with coloured rings, black LCD displays
  with light lettering, zoom 50–150 %.

Universal C++20 / JUCE 8 codebase for VST3, AU and Standalone on Windows, macOS (Intel + Apple Silicon) and Linux;
AAX-ready. See `docs/ARCHITECTURE.md`, `BUILDING.md` and **`DEVELOPMENT_STATUS.md` (not compiled yet)**.

![NATURA GUI preview (rendered from the GUI layout code, not a plugin screenshot)](docs/images/gui_preview_window.png)
