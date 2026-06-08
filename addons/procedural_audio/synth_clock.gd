class_name SynthClock
extends Node

## A single global musical clock. Register [SynthEngine]s so they all share one
## tempo and start/stop in lock-step (their native sequencers stay sample-synced),
## and connect gameplay to the [signal step] / [signal beat] / [signal bar] signals
## so game logic runs on the same groove as the music.
##
## Add it to your scene (or make it an autoload), call [method register] for each
## engine, then [method play]. Gameplay subscribes to the signals:
## [codeblock]
## clock.beat.connect(func(i): spawn_enemy())        # every quarter note
## clock.step.connect(func(i): if i % 2 == 0: blink()) # every 8th note
## [/codeblock]

## Fires every 1/[member steps_per_beat] of a beat (default: 16th notes).
signal step(index: int)
## Fires every quarter note.
signal beat(index: int)
## Fires every [member beats_per_bar] beats.
signal bar(index: int)

const _G_BPM := 8   # GlobalId.G_BPM in the native engine (set via set_global)

## Tempo in beats per minute. Broadcast to every registered engine.
@export var bpm: float = 120.0: set = set_bpm
## Clock resolution: how many [signal step]s per beat (4 = 16th notes).
@export_range(1, 8) var steps_per_beat: int = 4
## Beats per bar, for the [signal bar] signal.
@export_range(1, 16) var beats_per_bar: int = 4
## Start the transport automatically on _ready.
@export var autoplay: bool = false

var playing: bool = false
var _pos_beats: float = 0.0
var _last_step: int = -1
var _engines: Array[SynthEngine] = []

static var _global: SynthClock

## The one shared, app-wide clock. Lazily created and parented to the scene-tree
## root, so every system that calls this drives (and listens to) the same transport.
## Use this instead of [code]SynthClock.new()[/code] when you want everything synced.
static func global() -> SynthClock:
	if _global == null or not is_instance_valid(_global):
		_global = SynthClock.new()
		_global.name = "SynthClockGlobal"
		Engine.get_main_loop().root.call_deferred("add_child", _global)
	return _global

func _ready() -> void:
	if autoplay:
		play()

func _prune() -> void:
	var alive: Array[SynthEngine] = []
	for e in _engines:
		if is_instance_valid(e):
			alive.append(e)
	_engines = alive

func set_bpm(v: float) -> void:
	bpm = maxf(1.0, v)
	for e in _engines:
		if is_instance_valid(e):
			e.set_global(_G_BPM, bpm)

## Register an engine so it shares this clock's tempo and transport. If the clock
## is already playing, the engine starts immediately.
func register(engine: SynthEngine) -> void:
	if engine == null or _engines.has(engine):
		return
	_prune()
	_engines.append(engine)
	engine.set_global(_G_BPM, bpm)
	if playing:
		engine.seq_play(true)

func unregister(engine: SynthEngine) -> void:
	_engines.erase(engine)

## Start the transport. Every registered engine restarts its sequencer at the same
## moment, so they stay locked together.
func play() -> void:
	playing = true
	_pos_beats = 0.0
	_last_step = -1
	for e in _engines:
		if is_instance_valid(e):
			e.seq_play(true)

## Stop the transport (and every registered engine's sequencer).
func stop() -> void:
	playing = false
	for e in _engines:
		if is_instance_valid(e):
			e.seq_play(false)

## Current transport position in beats (float), useful for smooth animation.
func position_beats() -> float:
	return _pos_beats

# --- quantize: "from now, when is the next 1/note grid line?" ------------------
# [param note] is the note value: 4 = quarter note (= one beat), 8 = eighth,
# 16 = sixteenth, 6 = quarter-note triplet, 2 = half note, 1 = whole note.

## Beats remaining until the next 1/[param note] grid line.
func beats_to_next(note: float = 4.0) -> float:
	if note <= 0.0:
		return 0.0
	var grid := 4.0 / note                      # grid size in beats (quarter = 1 beat)
	var next_line := (floorf(_pos_beats / grid) + 1.0) * grid
	return next_line - _pos_beats

## Seconds remaining until the next 1/[param note] grid line (uses current [member bpm]).
func seconds_to_next(note: float = 4.0) -> float:
	return beats_to_next(note) * 60.0 / maxf(bpm, 1.0)

## Absolute beat position of the next 1/[param note] grid line.
func next_grid_beat(note: float = 4.0) -> float:
	return _pos_beats + beats_to_next(note)

## Await this to resume exactly on the next 1/[param note] grid line:
## [codeblock]
## await clock.wait_next(8)   # continue on the next eighth note
## spawn_bullet()
## [/codeblock]
func wait_next(note: float = 4.0) -> void:
	var s := seconds_to_next(note)
	if s > 0.0001:
		await get_tree().create_timer(s).timeout

func _process(delta: float) -> void:
	if not playing:
		return
	_pos_beats += delta * bpm / 60.0
	var target := int(_pos_beats * steps_per_beat)
	while _last_step < target:
		_last_step += 1
		var s := _last_step
		step.emit(s)
		if s % steps_per_beat == 0:
			var b := s / steps_per_beat
			beat.emit(b)
			if b % beats_per_bar == 0:
				bar.emit(b / beats_per_bar)
