class_name WorldSynth
extends AudioStreamPlayer2D

## A positional, in-world synth. Drop this node anywhere in your 2D scene and it
## plays a self-contained SynthEngine, spatialised by its position (needs an
## AudioListener2D or a current Camera2D in the scene). Call play_note() on
## gameplay events.
##
## Set [member patch_path] in the inspector to a .json saved from the patcher's
## "Save Synth" button, or leave it empty for the built-in default voice.

## Optional patcher-designed patch to load. Empty = default voice.
@export var patch_path: String = ""

var engine: SynthEngine

func _ready() -> void:
	engine = SynthEngine.new()
	if patch_path != "" and SynthPatch.load_file(engine, patch_path):
		pass
	else:
		SynthPatch.build_default(engine)
	stream = engine
	play()

## Trigger a note (MIDI number, e.g. 60 = middle C).
func play_note(midi: int, velocity: float = 0.9) -> void:
	engine.note_on(midi, velocity)

## Release a note started with play_note().
func release_note(midi: int) -> void:
	engine.note_off(midi)

## One-shot: play a note for [param seconds] then release it.
func blip(midi: int, seconds: float = 0.2, velocity: float = 0.9) -> void:
	engine.note_on(midi, velocity)
	await get_tree().create_timer(seconds).timeout
	engine.note_off(midi)
