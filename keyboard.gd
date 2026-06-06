extends Node

# Polyphonic test keyboard (Ableton-style computer-keyboard layout).
#
#   White:  A S D F G H J K L   ->  C D E F G A B C D
#   Black:  W E   T Y U   O P   ->  C# D#  F# G# A#  C# D#
#
#   Z / X      octave down / up
#   1 / 2 / 3  oscillator wave: sine / saw / square
#   Up / Down  filter cutoff
#   Left/Right filter resonance
#   [ / ]      LFO -> cutoff amount (wobble)
#   - / =      LFO rate
#   N          toggle noise
#   V          toggle vibrato (LFO -> pitch)

# Param ids — MUST match ParamId in src/dsp/params.h
const P_OSC_WAVEFORM := 1
const P_NOISE_LEVEL := 3
const P_FILTER_CUTOFF := 4
const P_FILTER_RES := 5
const P_LFO_RATE := 16
const P_LFO_PITCH_AMT := 17
const P_LFO_CUTOFF_AMT := 18
const P_DELAY_TIME := 19
const P_DELAY_MIX := 21
const P_REVERB_ROOM := 22
const P_REVERB_MIX := 25

const KEYMAP := {
	KEY_A: 0,  KEY_W: 1,  KEY_S: 2,  KEY_E: 3,  KEY_D: 4,
	KEY_F: 5,  KEY_T: 6,  KEY_G: 7,  KEY_Y: 8,  KEY_H: 9,
	KEY_U: 10, KEY_J: 11, KEY_K: 12, KEY_O: 13, KEY_L: 14, KEY_P: 15,
}

@onready var label: Label = $Label

var synth
var player: AudioStreamPlayer

var octave := 0
var held := {}      # keycode -> midi note (so octave changes don't strand notes)

var wave := 1
var cutoff := 2200.0
var res := 0.25
var lfo_rate := 5.0
var lfo_cut := 0.0
var noise_on := false
var vibrato_on := false

var delay_time := 0.33
var delay_mix := 0.0
var reverb_room := 0.6
var reverb_mix := 0.18

func _ready() -> void:
	synth = ClassDB.instantiate("SynthEngine")
	player = AudioStreamPlayer.new()
	player.stream = synth
	add_child(player)
	player.play()
	synth.set_gain(0.25)
	synth.set_waveform(wave)
	_refresh_label()
	print("[keyboard] poly synth ready — ", synth.version())

func _midi(semi: int) -> int:
	return 60 + semi + octave * 12

func _unhandled_input(event: InputEvent) -> void:
	if not (event is InputEventKey) or event.echo:
		return
	var kc: int = event.keycode

	if event.pressed:
		if KEYMAP.has(kc):
			var midi := _midi(KEYMAP[kc])
			held[kc] = midi
			synth.note_on(midi, 0.9)
		else:
			_control(kc)
	else:
		if held.has(kc):
			synth.note_off(held[kc])
			held.erase(kc)

func _control(kc: int) -> void:
	match kc:
		KEY_Z: octave = max(octave - 1, -4)
		KEY_X: octave = min(octave + 1, 4)
		KEY_1:
			wave = 0
			synth.set_waveform(wave)
		KEY_2:
			wave = 1
			synth.set_waveform(wave)
		KEY_3:
			wave = 2
			synth.set_waveform(wave)
		KEY_UP:
			cutoff = clamp(cutoff * 1.2, 50.0, 18000.0)
			synth.set_param(P_FILTER_CUTOFF, cutoff)
		KEY_DOWN:
			cutoff = clamp(cutoff / 1.2, 50.0, 18000.0)
			synth.set_param(P_FILTER_CUTOFF, cutoff)
		KEY_RIGHT:
			res = clamp(res + 0.05, 0.0, 0.98)
			synth.set_param(P_FILTER_RES, res)
		KEY_LEFT:
			res = clamp(res - 0.05, 0.0, 0.98)
			synth.set_param(P_FILTER_RES, res)
		KEY_BRACKETRIGHT:
			lfo_cut = clamp(lfo_cut + 0.1, 0.0, 4.0)
			synth.set_param(P_LFO_CUTOFF_AMT, lfo_cut)
		KEY_BRACKETLEFT:
			lfo_cut = clamp(lfo_cut - 0.1, 0.0, 4.0)
			synth.set_param(P_LFO_CUTOFF_AMT, lfo_cut)
		KEY_EQUAL:
			lfo_rate = clamp(lfo_rate * 1.2, 0.1, 30.0)
			synth.set_param(P_LFO_RATE, lfo_rate)
		KEY_MINUS:
			lfo_rate = clamp(lfo_rate / 1.2, 0.1, 30.0)
			synth.set_param(P_LFO_RATE, lfo_rate)
		KEY_N:
			noise_on = not noise_on
			synth.set_param(P_NOISE_LEVEL, 0.4 if noise_on else 0.0)
		KEY_V:
			vibrato_on = not vibrato_on
			synth.set_param(P_LFO_PITCH_AMT, 0.3 if vibrato_on else 0.0)
		KEY_COMMA:
			delay_mix = clamp(delay_mix - 0.05, 0.0, 1.0)
			synth.set_param(P_DELAY_MIX, delay_mix)
		KEY_PERIOD:
			delay_mix = clamp(delay_mix + 0.05, 0.0, 1.0)
			synth.set_param(P_DELAY_MIX, delay_mix)
		KEY_SEMICOLON:
			delay_time = clamp(delay_time / 1.15, 0.02, 1.5)
			synth.set_param(P_DELAY_TIME, delay_time)
		KEY_APOSTROPHE:
			delay_time = clamp(delay_time * 1.15, 0.02, 1.5)
			synth.set_param(P_DELAY_TIME, delay_time)
		KEY_7:
			reverb_mix = clamp(reverb_mix - 0.05, 0.0, 1.0)
			synth.set_param(P_REVERB_MIX, reverb_mix)
		KEY_8:
			reverb_mix = clamp(reverb_mix + 0.05, 0.0, 1.0)
			synth.set_param(P_REVERB_MIX, reverb_mix)
		KEY_9:
			reverb_room = clamp(reverb_room - 0.05, 0.0, 1.0)
			synth.set_param(P_REVERB_ROOM, reverb_room)
		KEY_0:
			reverb_room = clamp(reverb_room + 0.05, 0.0, 1.0)
			synth.set_param(P_REVERB_ROOM, reverb_room)
	_refresh_label()

func _refresh_label() -> void:
	var waves := ["sine", "saw", "square"]
	label.text = "POLY SYNTH  (16 voices)\n\n" \
		+ "White: A S D F G H J K L    Black: W E  T Y U  O P\n\n" \
		+ "Z/X octave: %d     1/2/3 wave: %s\n" % [octave, waves[wave]] \
		+ "Up/Down cutoff: %d Hz     Left/Right res: %.2f\n" % [int(cutoff), res] \
		+ "[ / ] LFO->cutoff: %.1f     - / = LFO rate: %.1f Hz\n" % [lfo_cut, lfo_rate] \
		+ "N noise: %s     V vibrato: %s\n\n" % ["on" if noise_on else "off", "on" if vibrato_on else "off"] \
		+ "FX:  , / . delay mix: %.2f    ; / ' delay time: %.2fs\n" % [delay_mix, delay_time] \
		+ "     7 / 8 reverb mix: %.2f    9 / 0 reverb room: %.2f" % [reverb_mix, reverb_room]
