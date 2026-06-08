# Procedural Audio

A real-time **modular synthesizer for Godot 4**, written in C++ as a GDExtension. Build synth
voices and effect chains from patchable modules — oscillators, filters, envelopes, LFOs,
sequencers, arpeggiators, delay, reverb, an oscilloscope — and drive them from gameplay code.
Polyphonic, sample-accurate, and spatialisable on any `AudioStreamPlayer`,
`AudioStreamPlayer2D`, or `3D`.

All DSP runs on the audio thread in native code; GDScript only sends patch and parameter
changes through a lock-free queue, so your game logic never blocks or glitches the audio.

Use it for procedural sound effects, adaptive music, retro/chiptune synthesis, spatial
ambience, or anything where you'd rather *generate* sound than ship `.wav` files.

> The root of this repository is a **demo project** (a VCV-Rack-style patch editor). The thing
> you install into your own game is the `addons/procedural_audio/` folder.

---

## Table of contents

- [Install](#install)
- [30-second start](#30-second-start)
- [Core concepts](#core-concepts)
- [Recipes](#recipes) — game-audio examples
- [Module reference](#module-reference)
- [API cheat sheet](#api-cheat-sheet)
- [Performance notes](#performance-notes)
- [Platform support](#platform-support)
- [Build from source](#build-from-source)
- [Publishing / Asset Library](#publishing)
- [License](#license)

---

## Install

### From the Godot Asset Library
1. In the editor, open the **AssetLib** tab.
2. Search for **Procedural Audio**, click it, then **Download** → **Install**.
3. Restart the editor. (GDExtensions load on startup — there's no plugin to enable.)

### Manually
Copy the `addons/procedural_audio/` folder into your project's `addons/` directory and restart
Godot. Prebuilt binaries for Windows, Linux, macOS, and Web are bundled — no compiler needed.

To verify it loaded: open the script editor and type `SynthEngine` — it should autocomplete.

---

## 30-second start

```gdscript
extends Node

func _ready() -> void:
    var engine := SynthEngine.new()       # the synth — it IS an AudioStream
    var player := AudioStreamPlayer.new()
    add_child(player)
    player.stream = engine
    player.play()

    SynthPatch.build_default(engine)      # a ready-made subtractive voice + reverb

    engine.note_on(60, 0.9)                # play middle C (MIDI 60) at velocity 0.9
    await get_tree().create_timer(0.4).timeout
    engine.note_off(60)
```

`SynthEngine` is an `AudioStream`, so it plugs into the normal Godot audio nodes — that's what
makes it spatialisable for free (see [spatial](#spatial-2d--3d)).

---

## Core concepts

- **Engine** — `SynthEngine`, an `AudioStream`. Assign it to a player and `play()`. One engine
  is one independent synth (16-voice polyphonic).
- **Patch** — the graph of modules and the cables between them. You build it once with the
  `add_*` factories and `connect_to`, or load one with `SynthPatch`.
- **Modules** — nodes in the patch (oscillator, filter, …). Each `add_*` factory returns a
  **typed handle** with named properties. Ids are **auto-assigned** — you don't pass numbers:
  ```gdscript
  var osc := engine.add_oscillator()     # no id needed
  osc.waveform = 1                        # 0 sine, 1 saw, 2 square
  osc.tune = 7.0                          # +7 semitones
  ```
  (Pass an explicit id, e.g. `add_oscillator(3)`, only when you need a stable one — e.g. to
  match a hand-written saved patch.)
- **Ports & cables** — connect modules by reference with `source.connect_to(dest)`. Ports
  default to the first one, and where you need a specific port you use a **named constant** —
  no magic numbers, no magic strings:
  ```gdscript
  osc.connect_to(filter)                              # default out -> default in
  osc.connect_to(filter).connect_to(vca)              # chains read left-to-right
  voices.connect_to(env, SynthModule.GATE)            # named source port
  env.connect_to(vca, SynthModule.OUT, SynthModule.CV)  # named source AND dest port
  ```
  Port constants live on `SynthModule`: `OUT`, `IN`, `PITCH`, `GATE`, `VEL`, `CUTOFF`, `FM`,
  `CV`, `A`–`D` (mixer), `LEFT`, `RIGHT`. `connect_to(dest, from_port, to_port)` returns `dest`
  so you can chain; `get_output_names()` / `get_input_names()` list a module's ports. Audio and
  CV (control) signals are interchangeable, so you can patch an LFO into a filter cutoff exactly
  like audio. (The low-level `engine.connect_ports(src_id, src_port, dst_id, dst_port)` is still
  there if you ever want raw ids.)
- **The voice boundary** — `Keyboard`/`Sequencer` → `Voices` → your sound modules → `Output`.
  Anything left of `Voices` is MIDI-ish routing; anything from `Voices` rightward is
  instantiated once **per polyphonic voice**.
- **Master section** — post-mix effects (`MasterIn` → Delay/Reverb/Scope → `MasterOut`) whose
  tails ring out independently of the voices. The master output is **stereo**.
- **Real-time safe** — calling `note_on`, setting `osc.waveform`, etc. just enqueues a message;
  it never allocates on or blocks the audio thread.

---

## Recipes

### Preset sounds (the fast path)

Don't want to wire a patch? `SynthPatch` ships ready-made voices — `DEFAULT`, `BASS`,
`PLUCK`, `LEAD`, `BELL`, `CHIP`, `ZAP`:

```gdscript
var e := SynthEngine.new()
var p := AudioStreamPlayer.new(); add_child(p); p.stream = e; p.play()

SynthPatch.build(e, SynthPatch.Preset.BELL)   # coins/chimes
e.note_on(84); await get_tree().create_timer(0.2).timeout; e.note_off(84)
```

Or, zero code: add a **`WorldSynth`** node and pick the preset from the inspector dropdown.

### Quirky SFX cookbook

Presets + a couple of note tricks cover most retro game sounds. (Here `e` is a `SynthEngine`
built with the named preset.)

```gdscript
# Coin — BELL, a quick two-note bounce up
func coin() -> void:
    e.note_on(84); await get_tree().create_timer(0.06).timeout; e.note_off(84)
    e.note_on(91); await get_tree().create_timer(0.18).timeout; e.note_off(91)

# Laser — ZAP, with a downward pitch sweep via a tween on the oscillator tune
func laser(osc: SynthOscillator) -> void:
    osc.tune = 12.0
    create_tween().tween_method(func(v): osc.tune = v, 12.0, -24.0, 0.18)
    e.note_on(72); await get_tree().create_timer(0.2).timeout; e.note_off(72)

# Power-up — PLUCK, a fast arpeggio
func powerup() -> void:
    for n in [60, 64, 67, 72, 76]:
        e.note_on(n); await get_tree().create_timer(0.05).timeout; e.note_off(n)
```

Keep a handle to a module (e.g. the `SynthOscillator` returned by `add_oscillator`, or grab one
while building) when you want to automate it like the laser above.

### One-shot sound effect (pickup, blip, UI beep)

```gdscript
var sfx := SynthEngine.new()
var p := AudioStreamPlayer.new()
add_child(p); p.stream = sfx; p.play()
SynthPatch.build_default(sfx)

func pickup() -> void:
    sfx.note_on(84, 1.0)                  # high, snappy
    await get_tree().create_timer(0.12).timeout
    sfx.note_off(84)
```

### Spatial (2D / 3D)

Because `SynthEngine` is an `AudioStream`, drop it on a positional player:

```gdscript
var s := SynthEngine.new()
var p := AudioStreamPlayer3D.new()        # or AudioStreamPlayer2D
enemy.add_child(p); p.stream = s; p.play()
SynthPatch.build_default(s)
s.note_on(48)                             # heard from the enemy's position
```

Or use the bundled **`WorldSynth`** node (an `AudioStreamPlayer2D`) for the common 2D case —
add it to a scene, optionally set its `patch_path`, and:

```gdscript
$WorldSynth.blip(67)                      # play G for 0.2s at this node's location
$WorldSynth.play_note(72)                 # hold
$WorldSynth.release_note(72)
```

(2D spatialisation needs an `AudioListener2D` or a current `Camera2D` in the scene.)

### Procedural variation (no two hits sound the same)

Grab handles when you build the patch, then jitter them per trigger:

```gdscript
var osc: SynthOscillator
var filt: SynthFilter

func _ready() -> void:
    # ... build patch, keep the handles ...
    osc = engine.add_oscillator()
    filt = engine.add_filter()

func footstep() -> void:
    filt.cutoff = randf_range(600.0, 2400.0)
    osc.tune = randf_range(-2.0, 2.0)
    engine.note_on(40 + randi() % 5, randf_range(0.6, 1.0))
    await get_tree().create_timer(0.08).timeout
    engine.note_off(40)                   # note: note_off takes the original midi
```

### Background music with the built-in sequencer

```gdscript
var seq := engine.add_sequencer()         # returns a SynthSequencer handle
seq.gate = 0.5
for i in 16:
    seq.set_step(i, i % 4 == 0, 36 + (i % 8) * 2)   # (step, on?, midi note)
engine.set_global(8, 120.0)               # global BPM (GlobalId 8 = BPM)
engine.seq_play(true)                     # start transport
engine.seq_enable(true)                   # unmute
```

Listen for steps (e.g. to flash a light on the beat):

```gdscript
engine.sequencer_step.connect(func(seq_id, step, note): on_beat(step))
engine.poll_events()                      # call once per frame, e.g. in _process
```

### Build a voice from scratch

`SynthPatch.build_default` is just a starting point — here's the whole subtractive voice it
builds, written by hand. No ids, no port numbers, no strings:

```gdscript
var e := SynthEngine.new()

var keyboard := e.add_keyboard()
var voices := e.add_voices()
var osc := e.add_oscillator(); osc.waveform = 1   # saw
var env := e.add_adsr()
var filt := e.add_filter(); filt.cutoff = 1800.0
var vca := e.add_vca()
var output := e.add_output()

keyboard.connect_to(voices)
voices.connect_to(osc, SynthModule.PITCH)
voices.connect_to(env, SynthModule.GATE)
osc.connect_to(filt).connect_to(vca)              # osc -> filter -> vca
env.connect_to(vca, SynthModule.OUT, SynthModule.CV)
vca.connect_to(output)
```

Swap `osc` for a `Mixer` of several oscillators, drop an `LFO` into `filt`'s `CUTOFF`, add a
master `Reverb` — same pattern throughout.

### One global clock for music + gameplay (`SynthClock`)

`SynthClock` is a single transport that keeps every engine on the same tempo, starts
them in lock-step, and emits beat/step signals your game logic can ride:

```gdscript
var clock := SynthClock.new()
clock.bpm = 120.0
add_child(clock)

clock.register(engine_a)          # all registered engines share tempo + transport
clock.register(engine_b)
clock.play()                       # their sequencers start together, stay locked

# gameplay subscribes to the same clock
clock.beat.connect(func(i): pulse_ui())                  # every quarter note
clock.step.connect(func(i): if i % 4 == 0: spawn_wave()) # every quarter (16th * 4)
clock.bar.connect(func(i): advance_day())                # every bar
```

Because a house's `SynthEngine` emits `sequencer_step` when its sequencer fires a note, you
can make **gameplay events follow the music** — production, spawns, animations all on the beat.

**Quantize an action to the grid** — "from now, fire on the next 1/8 note":

```gdscript
await clock.wait_next(8)      # 4 = quarter, 8 = eighth, 16 = sixteenth, 6 = triplet
shoot()                        # lands exactly on the next eighth-note line
# or query it: var secs := clock.seconds_to_next(4)   # until the next beat
```

### Euclidean rhythms (one line of code)

A sequencer can generate a classic Euclidean pattern — `pulses` hits spread evenly over `steps`:

```gdscript
var seq := engine.add_sequencer()
seq.connect_to(voices)
seq.fill_euclid(5, 8, 0, 36)      # 5 hits over 8 steps, no rotation, MIDI note 36
```

Pair it with a drum voice for instant procedural percussion:

```gdscript
var drum := engine.add_drum(); drum.type = 0   # kick
voices.connect_to(drum, SynthModule.PITCH)
voices.connect_to(drum, SynthModule.GATE, SynthModule.GATE)   # voices.gate -> drum.gate
drum.connect_to(output)
```

### Design a patch visually, ship it as data

Run the demo project, build a sound in the patcher, hit **Save Synth** to export a `.json`,
then load it at runtime:

```gdscript
SynthPatch.load_file(engine, "res://sounds/laser.json")
```

…or point a `WorldSynth`'s `patch_path` at it in the inspector.

---

## Module reference

Build modules with the typed factories on `SynthEngine`. Each returns a handle whose
properties are listed below (all are documented in-editor — select the class and press **F1**).

| Factory | Handle | Properties / methods |
|---|---|---|
| `add_oscillator()` | `SynthOscillator` | `waveform` (0 sine/1 saw/2 square/3 pulse), `tune`, `fm_amount`, `pulse_width`, `detune` (supersaw) |
| `add_noise()` | `SynthNoise` | `color` (0 white/1 pink/2 brown) |
| `add_filter()` | `SynthFilter` | `cutoff` (Hz), `resonance`, `mod_octaves`, `mode` (0 LP/1 HP/2 BP/3 notch) |
| `add_adsr()` | `SynthADSR` | `delay`, `attack`, `hold`, `decay`, `sustain`, `release` |
| `add_lfo()` | `SynthLFO` | `rate` (Hz), `waveform` |
| `add_vca()` | `SynthVCA` | `gain` |
| `add_mixer()` | `SynthMixer` | `a`, `b`, `c`, `d` |
| `add_transpose()` | `SynthMidiTranspose` | `semitones` |
| `add_arpeggiator()` | `SynthArpeggiator` | `division`, `mode` (0 up/1 down/2 updown/3 random), `octaves`, `gate` |
| `add_delay()` | `SynthDelay` | `time` (s), `feedback`, `mix` — stereo ping-pong out (ports L=0, R=1) |
| `add_reverb()` | `SynthReverb` | `room`, `damp`, `mix` — stereo out (ports L=0, R=1) |
| `add_sequencer()` | `SynthSequencer` | `gate`, `swing`, `set_step(i, on, note)` |
| `add_pluck()` | `SynthPluck` | `damping` — Karplus-Strong string; in: pitch, gate |
| `add_drum()` | `SynthDrum` | `type` (0 kick/1 snare/2 hat/3 tom), `tune`, `decay`; in: pitch, gate |
| `add_bitcrusher()` | `SynthBitcrusher` | `bits`, `downsample`, `mix` — lo-fi/retro |
| `add_drive()` | `SynthDrive` | `drive`, `mix` — overdrive / waveshaper |
| `add_chorus()` | `SynthChorus` | `rate`, `depth`, `mix` — chorus / flanger |
| `add_ringmod()` | `SynthRingMod` | `mix`; in: a, b — multiply (metallic, sci-fi) |
| `add_samplehold()` | `SynthSampleHold` | `rate` (Hz) — stepped random CV |
| `add_input()` | `SynthInput` | `value`, `smooth` — gameplay-driven CV (set `value` from script) |
| `add_keyboard()` | `SynthModule` | the live note source |
| `add_voices()` | `SynthModule` | the polyphony boundary; outs: pitch(0), gate(1), velocity(2) |
| `add_pan()` | `SynthPan` | `pan` (−1 L … +1 R); in: audio, pan-CV; out: L, R — place a voice in stereo |
| `add_output()` | `SynthModule` | per-voice audio sink (stereo: in L, R) |
| `add_master_in()` | `SynthModule` | the summed voice mix (start of the master chain) |
| `add_master_out()` | `SynthModule` | final stereo output; ins: L(0), R(1) |
| `add_scope()` | `SynthModule` | audio passthrough that captures samples for `get_scope()` |

Tempo is global: `engine.set_global(8, bpm)` drives every sequencer and arpeggiator.

The insert FX (`add_bitcrusher`, `add_drive`, `add_ringmod`, `add_chorus`) take a `master` flag —
`add_drive(-1, true)` puts one instance on the whole mix instead of per-voice. And
`engine.set_voice_count(1)` makes the synth monophonic (1–32 voices).

---

## API cheat sheet

```gdscript
# lifecycle
var e := SynthEngine.new()                 # an AudioStream
e.clear_patch()
e.set_voice_count(1)                        # 1 = monophonic .. 32 (default 16)

# build
var h := e.add_oscillator()                # typed factories (preferred); id auto-assigned
src.connect_to(dest, SynthModule.OUT, SynthModule.IN)  # ports default to first; returns dest
src.disconnect_from(dest, from_port, to_port)
h.get_input_names(); h.get_output_names()  # discover a module's ports
e.connect_ports(src_id, src_port, dst_id, dst_port)  # low-level (raw ids), still available
e.remove_module(h.get_id())

# play
e.note_on(midi, velocity := 1.0)
e.note_off(midi)
e.set_global(global_id, value)             # 0 = master gain, 8 = BPM

# transport
e.seq_play(true); e.seq_enable(true)

# feedback (call poll_events() each frame)
e.poll_events()                            # emits `sequencer_step(seq_id, step, note)`
var samples := e.get_scope()               # PackedFloat32Array, last ~512 samples

# helpers (GDScript, in the addon)
SynthPatch.build_default(e)
SynthPatch.realize(e, patch_dict)
SynthPatch.load_file(e, "res://patch.json")
```

---

## Performance notes

- **Build patches at load time, then play.** Adding/removing modules or cables rebuilds the
  voice graph; do it during loading, not every frame. Changing parameters (`osc.cutoff = …`,
  `note_on`, etc.) is cheap and safe to do continuously.
- **One engine per independent voice source.** 16 simultaneous notes per engine. For many
  emitters, reuse a small pool of engines rather than thousands.
- **Stacking many synths?** Route their players to a dedicated bus with a Limiter — gains sum,
  and a brick-wall ceiling keeps peaks safe. The engine also flushes denormals and clamps
  NaN/Inf internally, so a runaway feedback patch can't blast the speakers.

---

## Platform support

| Platform | Arch | Status |
|----------|------|--------|
| Windows  | x86_64 | ✅ |
| Linux    | x86_64 | ✅ |
| macOS    | universal (x86_64 + arm64) | ✅ |
| Web      | wasm32 (threads) | ✅ |
| Android  | — | planned |

Web export: enable **Extensions Support** in the export preset, keep **Thread Support** on, and
serve with cross-origin isolation (COOP/COEP) headers.

---

## Build from source

Requires Python, [SCons](https://scons.org), and a C++17 compiler. `godot-cpp` is a submodule.

```bash
git clone --recurse-submodules <your-repo-url>
cd procedural-audio
scons platform=windows target=template_release   # or linux / macos / web
```

Binaries land in `addons/procedural_audio/bin/`. A `build_profile.json` trims godot-cpp's
bindings to just the classes used, so a clean build takes seconds rather than minutes. On
Windows, `build.ps1` is a convenience wrapper (`build.ps1 -Web` for the wasm build).

---

## Examples

- **Village sim** — [`examples/village/village.tscn`](examples/village/village.tscn): houses each
  run their own synth on one shared `SynthClock`; every house produces a resource on its
  sequencer's rhythm, and the market pulses on the global beat. A compact tour of `SynthClock`,
  `SynthPatch` presets, per-engine sequencers, spatial players, and `sequencer_step`-driven
  gameplay. Open it and press Space.
- **Patcher** — the repo's root scene (`patcher.tscn`): a full VCV-Rack-style modular editor with
  live cable-signal visualization, undo/redo, save/load, and a performance test.

## Publishing

Maintainers: see **[PUBLISHING.md](PUBLISHING.md)** for how to cut a release and submit/update
the entry on the Godot Asset Library.

---

## License

MIT — see [LICENSE](LICENSE). Free to use in commercial and open-source games alike.
