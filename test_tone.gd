extends Node

# Simple arpeggio demo on the polyphonic engine. Not the main scene — the
# playable keyboard is keyboard.tscn. Run this one directly to hear a loop.

var synth : SynthEngine
var player: AudioStreamPlayer
var t := 0.0
var idx := -1
# A minor arpeggio as MIDI notes: A3, C4, E4, A4
var notes := [57, 60, 64, 69]

func _ready() -> void:
	synth = ClassDB.instantiate("SynthEngine")
	player = AudioStreamPlayer.new()
	player.stream = synth
	add_child(player)
	player.play()
	synth.set_gain(0.25)
	synth.set_waveform(1) # saw
	print("[tone] ", synth.version())

func _process(delta: float) -> void:
	t += delta
	var step := int(t / 0.40) % notes.size()
	if step != idx:
		if idx >= 0:
			synth.note_off(notes[idx])
		idx = step
		synth.note_on(notes[idx], 0.9)
