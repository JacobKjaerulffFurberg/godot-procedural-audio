# Procedural Audio

Real-time modular synthesizer for Godot 4 (C++ GDExtension). See the
[project README](../../README.md) for the full feature list, quick-start, and build
instructions.

## What's in here

| File | Purpose |
|------|---------|
| `procedural_audio.gdextension` | Loads the native library (auto-discovered by Godot). |
| `bin/` | Prebuilt binaries (Windows, Linux, macOS, Web). |
| `synth_patch.gd` (`SynthPatch`) | Build / realize / load a patch into a `SynthEngine` without any UI. |
| `world_synth.gd` (`WorldSynth`) | An `AudioStreamPlayer2D` that hosts a self-contained synth, spatialised by position. |
| `scope_display.gd` (`ScopeDisplay`) | A tiny `Control` oscilloscope widget for a Scope module's output. |

## API

The native classes (`SynthEngine`, `SynthOscillator`, `SynthFilter`, `SynthADSR`,
`SynthLFO`, `SynthVCA`, `SynthMixer`, `SynthMidiTranspose`, `SynthArpeggiator`,
`SynthDelay`, `SynthReverb`, `SynthSequencer`, `SynthModule`) ship with full in-editor
documentation — select a class and press **F1**.

Minimal usage:

```gdscript
var engine := SynthEngine.new()
var player := AudioStreamPlayer.new()
add_child(player)
player.stream = engine
player.play()
SynthPatch.build_default(engine)
engine.note_on(60, 0.9)
```

## License

MIT — see [LICENSE](LICENSE).
