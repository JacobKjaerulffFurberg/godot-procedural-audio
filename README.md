# Procedural Audio

A real-time **modular synthesizer for Godot 4**, implemented as a C++ GDExtension. Build
subtractive synth voices and effect chains from patchable modules (oscillators, filters,
envelopes, LFOs, sequencers, arpeggiators, delay, reverb, oscilloscope) and play them from
gameplay code — sample-accurate, polyphonic, and spatialisable on any `AudioStreamPlayer`,
`AudioStreamPlayer2D`, or `3D`.

All DSP runs on the audio thread in native C++; GDScript only sends patch/parameter changes
through a lock-free queue, so it never blocks or glitches audio.

> This is an **addon** meant to drop into your own games, not a standalone app. The repo's
> root project is a live **demo/patcher** (a VCV-Rack-style cable editor) you can run to
> explore everything the engine can do.

## Features

- 16-voice polyphony with note-stealing
- Runtime-patchable module graph (add/remove modules and re-wire cables while sound plays)
- Modules: Keyboard, Sequencer, Voices, Oscillator (sine/saw/square, PolyBLEP), Noise,
  Filter (TPT state-variable LP), DAHDSR envelope, LFO, VCA, Mixer, MIDI Transpose,
  Arpeggiator, Delay, Reverb (Freeverb), Oscilloscope
- Sample-accurate C++ clock driving the sequencer and arpeggiator (global BPM)
- Stereo master section
- Save / load patches as JSON
- Typed GDScript API with in-editor F1 documentation for every class

## Install

### Godot Asset Library
Search for **Procedural Audio** in the AssetLib tab and install. Enable nothing else —
GDExtensions load automatically. Restart the editor after install.

### Manual
Copy the `addons/procedural_audio/` folder into your project, then restart Godot. The
extension's prebuilt binaries are included for Windows, Linux, macOS, and Web.

## Quick start

```gdscript
extends Node

func _ready() -> void:
    var engine := SynthEngine.new()          # the native synth (an AudioStream)
    var player := AudioStreamPlayer.new()
    add_child(player)
    player.stream = engine
    player.play()

    SynthPatch.build_default(engine)          # standard voice + master reverb

    engine.note_on(60, 0.9)                    # middle C
    await get_tree().create_timer(0.5).timeout
    engine.note_off(60)
```

### Positional audio in one node

Drop a `WorldSynth` node (extends `AudioStreamPlayer2D`) into a 2D scene and trigger it on
gameplay events — it's spatialised by its position:

```gdscript
$WorldSynth.blip(67)            # play G for 0.2s at this node's location
$WorldSynth.play_note(72)       # hold a note
$WorldSynth.release_note(72)
```

Set its `patch_path` in the inspector to a `.json` exported from the demo patcher, or leave
it empty for the built-in default voice.

### Building a patch by hand

```gdscript
var e := SynthEngine.new()
e.add_keyboard(1)
e.add_voices(2)
var osc := e.add_oscillator(3); osc.waveform = 1   # saw
var env := e.add_adsr(4)
var filt := e.add_filter(5); filt.cutoff = 1800.0
e.add_vca(6)
e.add_output(7)
e.connect_ports(1, 0, 2, 0)   # keyboard -> voices
e.connect_ports(2, 0, 3, 0)   # voices.pitch -> osc
e.connect_ports(2, 1, 4, 0)   # voices.gate  -> adsr
e.connect_ports(3, 0, 5, 0)   # osc -> filter
e.connect_ports(5, 0, 6, 0)   # filter -> vca
e.connect_ports(4, 0, 6, 1)   # adsr -> vca.cv
e.connect_ports(6, 0, 7, 0)   # vca -> output
```

Every `Synth*` class is documented in-editor — select one and press **F1**.

## Platform support

| Platform | Arch            | Status |
|----------|-----------------|--------|
| Windows  | x86_64          | ✅     |
| Linux    | x86_64          | ✅     |
| macOS    | universal       | ✅     |
| Web      | wasm32 (threads)| ✅     |
| Android  | —               | planned|

Web export requires **Extensions Support** enabled in the export preset and cross-origin
isolation (COOP/COEP) headers when serving.

## Build from source

Requires Python, [SCons](https://scons.org), and a C++17 compiler. `godot-cpp` is a submodule.

```bash
git clone --recurse-submodules <your-repo-url>
cd procedural-audio
scons platform=windows target=template_release    # or linux / macos / web
```

Binaries are written to `addons/procedural_audio/bin/`. On Windows you can use the
`build.ps1` helper.

## License

MIT — see [LICENSE](LICENSE). Free to use in commercial and open-source games alike.
