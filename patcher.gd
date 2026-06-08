extends Control

# Emitted (on the main thread) whenever any sequencer step fires a note.
# Hook gameplay to this. seq_id = the Sequencer module's id, step = 0..15.
signal sequencer_step(synth_name, seq_id, step, note)

# Modular patcher with a RACK of independent synths. Each synth is its own
# SynthEngine (own patch + 16 voices + FX), playing through its own
# AudioStreamPlayer. All "armed" synths sound in parallel from one keyboard.
# The GraphEdit edits the currently-selected synth; switching captures the old
# patch to data and rebuilds the new one.
#
# Module types — MUST match ModuleType in src/dsp/graph_module.h
enum { T_NOTE, T_OSC, T_NOISE, T_FILTER, T_ADSR, T_LFO, T_VCA, T_MIXER, T_OUTPUT, T_KEYBOARD, T_SEQUENCER, T_VOICES, T_MIDI_TRANSPOSE, T_MIDI_ARP, T_MASTER_IN, T_DELAY, T_REVERB, T_MASTER_OUT, T_SCOPE, T_BITCRUSHER, T_DRIVE, T_RINGMOD, T_SAMPLEHOLD, T_PLUCK, T_INPUT, T_DRUM, T_CHORUS, T_PAN }

# Global ids — MUST match GlobalId in src/dsp/graph_module.h
const G_MASTER_GAIN := 0
const G_DELAY_MIX := 3
const G_REVERB_MIX := 7
const G_BPM := 8

# Signal types: 0 = Audio (green), 1 = CV (blue), 2 = MIDI (orange).
# Audio<->CV are interchangeable float buffers; MIDI is its own type.
# Param defaults MUST match default_params() in src/dsp/graph.h.
var CATALOG := {
	T_NOTE:   {"name": "Note",   "ins": [], "in_t": [],            "outs": ["pitch", "gate", "vel"], "out_t": [1, 1, 1], "params": []},
	T_OSC:    {"name": "Osc",    "ins": ["pitch", "fm"], "in_t": [1, 0], "outs": ["out"], "out_t": [0],
		"params": [{"n": "wave", "min": 0, "max": 3, "step": 1, "def": 1},
				   {"n": "tune", "min": -24, "max": 24, "step": 1, "def": 0},
				   {"n": "fm_amt", "min": 0, "max": 2000, "def": 0},
				   {"n": "pw", "min": 0.02, "max": 0.98, "def": 0.5},
				   {"n": "detune", "min": 0, "max": 1, "def": 0}]},
	T_NOISE:  {"name": "Noise",  "ins": [], "in_t": [],            "outs": ["out"], "out_t": [0],
		"params": [{"n": "color", "min": 0, "max": 2, "step": 1, "def": 0}]},
	T_FILTER: {"name": "Filter", "ins": ["in", "cutoff"], "in_t": [0, 1], "outs": ["out"], "out_t": [0],
		"params": [{"n": "cutoff", "min": 20, "max": 18000, "def": 2200},
				   {"n": "res", "min": 0, "max": 0.98, "def": 0.3},
				   {"n": "mod_oct", "min": -4, "max": 4, "def": 0},
				   {"n": "mode", "min": 0, "max": 3, "step": 1, "def": 0}]},
	T_ADSR:   {"name": "ADSR",   "ins": ["gate"], "in_t": [1],     "outs": ["env"], "out_t": [1],
		"params": [{"n": "delay", "min": 0, "max": 2, "def": 0},
				   {"n": "attack", "min": 0.001, "max": 2, "def": 0.005},
				   {"n": "hold", "min": 0, "max": 2, "def": 0},
				   {"n": "decay", "min": 0.001, "max": 2, "def": 0.15},
				   {"n": "sustain", "min": 0, "max": 1, "def": 0.75},
				   {"n": "release", "min": 0.001, "max": 3, "def": 0.3}]},
	T_LFO:    {"name": "LFO",    "ins": [], "in_t": [],            "outs": ["out"], "out_t": [1],
		"params": [{"n": "rate", "min": 0.05, "max": 30, "def": 5},
				   {"n": "wave", "min": 0, "max": 3, "step": 1, "def": 0}]},
	T_VCA:    {"name": "VCA",    "ins": ["in", "cv"], "in_t": [0, 1], "outs": ["out"], "out_t": [0],
		"params": [{"n": "gain", "min": 0, "max": 2, "def": 1}]},
	T_MIXER:  {"name": "Mixer",  "ins": ["a", "b", "c", "d"], "in_t": [0, 0, 0, 0], "outs": ["out"], "out_t": [0],
		"params": [{"n": "a", "min": 0, "max": 1.5, "def": 1},
				   {"n": "b", "min": 0, "max": 1.5, "def": 1},
				   {"n": "c", "min": 0, "max": 1.5, "def": 1},
				   {"n": "d", "min": 0, "max": 1.5, "def": 1}]},
	T_OUTPUT: {"name": "Output", "ins": ["L", "R"], "in_t": [0, 0], "outs": [], "out_t": [], "params": []},
	T_KEYBOARD: {"name": "Keyboard", "ins": [], "in_t": [],        "outs": ["midi"], "out_t": [2], "params": []},
	T_SEQUENCER: {"name": "Seq", "ins": [], "in_t": [],            "outs": ["midi"], "out_t": [2], "params": []},
	T_VOICES: {"name": "Voices", "ins": ["midi"], "in_t": [2],     "outs": ["pitch", "gate", "vel"], "out_t": [1, 1, 1], "params": []},
	T_MIDI_TRANSPOSE: {"name": "Transpose", "ins": ["midi"], "in_t": [2], "outs": ["midi"], "out_t": [2],
		"params": [{"n": "semitones", "min": -24, "max": 24, "step": 1, "def": 0}]},
	T_MIDI_ARP: {"name": "Arp", "ins": ["midi"], "in_t": [2], "outs": ["midi"], "out_t": [2],
		"params": [{"n": "division", "min": 1, "max": 8, "step": 1, "def": 4},
				   {"n": "mode", "min": 0, "max": 3, "step": 1, "def": 0},
				   {"n": "octaves", "min": 1, "max": 4, "step": 1, "def": 1},
				   {"n": "gate", "min": 0.05, "max": 1.0, "def": 0.5}]},
	# Master FX section (runs once on the summed voices; tails ring out).
	T_MASTER_IN: {"name": "Master In", "ins": [], "in_t": [], "outs": ["L", "R"], "out_t": [0, 0], "params": []},
	T_DELAY: {"name": "Delay", "ins": ["L", "R"], "in_t": [0, 0], "outs": ["L", "R"], "out_t": [0, 0],
		"params": [{"n": "time", "min": 0.02, "max": 1.5, "def": 0.33},
				   {"n": "feedback", "min": 0.0, "max": 0.95, "def": 0.4},
				   {"n": "mix", "min": 0.0, "max": 1.0, "def": 0.35}]},
	T_REVERB: {"name": "Reverb", "ins": ["L", "R"], "in_t": [0, 0], "outs": ["L", "R"], "out_t": [0, 0],
		"params": [{"n": "room", "min": 0.0, "max": 1.0, "def": 0.6},
				   {"n": "damp", "min": 0.0, "max": 1.0, "def": 0.5},
				   {"n": "mix", "min": 0.0, "max": 1.0, "def": 0.3}]},
	T_MASTER_OUT: {"name": "Master Out", "ins": ["L", "R"], "in_t": [0, 0], "outs": [], "out_t": [], "params": []},
	T_SCOPE: {"name": "Scope", "ins": ["in"], "in_t": [0], "outs": ["out"], "out_t": [0], "params": []},
	# Voice-domain inserts / sources / modulators.
	T_BITCRUSHER: {"name": "Bitcrush", "ins": ["in"], "in_t": [0], "outs": ["out"], "out_t": [0],
		"params": [{"n": "bits", "min": 1, "max": 16, "step": 1, "def": 8},
				   {"n": "downsample", "min": 1, "max": 50, "step": 1, "def": 4},
				   {"n": "mix", "min": 0, "max": 1, "def": 1}]},
	T_DRIVE: {"name": "Drive", "ins": ["in"], "in_t": [0], "outs": ["out"], "out_t": [0],
		"params": [{"n": "drive", "min": 1, "max": 50, "def": 3},
				   {"n": "mix", "min": 0, "max": 1, "def": 1}]},
	T_RINGMOD: {"name": "RingMod", "ins": ["a", "b"], "in_t": [0, 0], "outs": ["out"], "out_t": [0],
		"params": [{"n": "mix", "min": 0, "max": 1, "def": 1}]},
	T_SAMPLEHOLD: {"name": "S&H", "ins": [], "in_t": [], "outs": ["out"], "out_t": [1],
		"params": [{"n": "rate", "min": 0.1, "max": 50, "def": 8}]},
	T_PLUCK: {"name": "Pluck", "ins": ["pitch", "gate"], "in_t": [1, 1], "outs": ["out"], "out_t": [0],
		"params": [{"n": "damping", "min": 0, "max": 1, "def": 0.5}]},
	T_INPUT: {"name": "Input", "ins": [], "in_t": [], "outs": ["out"], "out_t": [1],
		"params": [{"n": "value", "min": -1, "max": 1, "def": 0},
				   {"n": "smooth", "min": 0, "max": 1, "def": 0.5}]},
	T_DRUM: {"name": "Drum", "ins": ["pitch", "gate"], "in_t": [1, 1], "outs": ["out"], "out_t": [0],
		"params": [{"n": "type", "min": 0, "max": 3, "step": 1, "def": 0},
				   {"n": "tune", "min": -24, "max": 24, "step": 1, "def": 0},
				   {"n": "decay", "min": 0.1, "max": 2, "def": 1}]},
	T_CHORUS: {"name": "Chorus", "ins": ["in"], "in_t": [0], "outs": ["out"], "out_t": [0],
		"params": [{"n": "rate", "min": 0.05, "max": 8, "def": 1.5},
				   {"n": "depth", "min": 0, "max": 1, "def": 0.6},
				   {"n": "mix", "min": 0, "max": 1, "def": 0.4}]},
	T_PAN: {"name": "Pan", "ins": ["in", "pan"], "in_t": [0, 1], "outs": ["L", "R"], "out_t": [0, 0],
		"params": [{"n": "pan", "min": -1, "max": 1, "def": 0}]},
}

const KEYMAP := {
	KEY_A: 0,  KEY_W: 1,  KEY_S: 2,  KEY_E: 3,  KEY_D: 4,
	KEY_F: 5,  KEY_T: 6,  KEY_G: 7,  KEY_Y: 8,  KEY_H: 9,
	KEY_U: 10, KEY_J: 11, KEY_K: 12, KEY_O: 13, KEY_L: 14, KEY_P: 15,
}

const COLOR_IN := Color(0.55, 0.78, 1.0)
const COLOR_OUT := Color(0.5, 1.0, 0.6)

var synths: Array[Synth] = []
var current := -1
var next_id := 1

var graph: GraphEdit
var synth_list: HBoxContainer
var master_slider: HSlider
var scope_display: ScopeDisplay
var perf_count: SpinBox
var perf_label: Label
var voices_spin: SpinBox

# Live cable activity. _midi_pulse maps a Sequencer/Arp module id -> a 0..1 pulse
# (set on its step event, decayed each frame) for the currently-displayed synth.
var _midi_pulse := {}

# --- undo / redo (snapshot-based, per displayed synth) ------------------------
# Each stack entry is a full patch dict (_capture_patch). Structural edits snapshot
# immediately; parameter/move edits coalesce into one step after a short idle.
const MAX_UNDO := 64
var _undo_stack: Array = []
var _redo_stack: Array = []
var _baseline: Dictionary = {}   # current clean snapshot (what undo restores FROM)
var _param_pending := false      # an uncommitted parameter/move burst
var _param_idle := 0.0           # seconds until the burst commits
var _loading := false            # rebuilding UI from data: ignore edit signals
var undo_btn: Button
var redo_btn: Button
var save_dialog: FileDialog
var load_dialog: FileDialog
var save_synth_dialog: FileDialog

var octave := 0
var held := {}

# --- transport (global play/stop; each Sequencer node owns its pattern in C++) ---
const SEQ_STEPS := 16
var clock: SynthClock      # the shared, app-wide transport (SynthClock.global())
var seq_play_btn: Button
var bpm_spin: SpinBox

const MIX_BUS := "Synths"  # all synths route here; carries a brickwall limiter
var base_master := 0.25    # master level before 1/sqrt(N) gain-staging

# The engine of the synth currently being edited.
func engine() -> SynthEngine:
	return synths[current].engine

func _ready() -> void:
	clock = SynthClock.global()   # one shared transport for the whole rack
	clock.bpm = 120.0
	_setup_mix_bus()
	_build_ui()
	_new_synth() # creates + selects the first synth (default patch)
	seq_play_btn.text = "■ Stop" if clock.playing else "▶ Play"
	print("[rack] ready — play A S D F G H J K L / W E T Y U O P, Z/X octave")

func _exit_tree() -> void:
	# Leave the shared clock clean when the rack scene closes.
	if is_instance_valid(clock):
		for s in synths:
			clock.unregister(s.engine)

# ================================================================ UI scaffolding
func _build_ui() -> void:
	var vbox := VBoxContainer.new()
	vbox.set_anchors_preset(Control.PRESET_FULL_RECT)
	add_child(vbox)

	# Row 1: rack management.
	var rack := HBoxContainer.new()
	vbox.add_child(rack)
	var rl := Label.new(); rl.text = "Synths:"; rack.add_child(rl)
	synth_list = HBoxContainer.new()
	rack.add_child(synth_list)
	rack.add_child(VSeparator.new())
	_btn(rack, "+ New", _new_synth)
	_btn(rack, "Remove", _remove_current)
	_btn(rack, "Save", func(): save_dialog.popup_centered(Vector2i(700, 500)))
	_btn(rack, "Load", func(): load_dialog.popup_centered(Vector2i(700, 500)))
	_btn(rack, "Save Synth", func(): save_synth_dialog.popup_centered(Vector2i(700, 500)))
	rack.add_child(VSeparator.new())
	undo_btn = _btn(rack, "↶ Undo", _undo); undo_btn.tooltip_text = "Undo (Ctrl+Z)"
	redo_btn = _btn(rack, "↷ Redo", _redo); redo_btn.tooltip_text = "Redo (Ctrl+Shift+Z)"
	rack.add_child(VSeparator.new())
	seq_play_btn = _btn(rack, "▶ Play", _toggle_transport)
	var bl := Label.new(); bl.text = "  BPM"; rack.add_child(bl)
	bpm_spin = SpinBox.new()
	bpm_spin.min_value = 20; bpm_spin.max_value = 300; bpm_spin.value = clock.bpm
	bpm_spin.value_changed.connect(func(v): clock.bpm = v)
	rack.add_child(bpm_spin)

	# Module palette, grouped into one line per category.
	_palette_row(vbox, "Voice / Osc", [T_VOICES, T_OSC, T_NOISE, T_PLUCK, T_DRUM, T_ADSR, T_LFO, T_SAMPLEHOLD, T_INPUT])
	_palette_row(vbox, "MIDI FX", [T_KEYBOARD, T_SEQUENCER, T_MIDI_TRANSPOSE, T_MIDI_ARP])
	_palette_row(vbox, "Audio FX", [T_FILTER, T_VCA, T_MIXER, T_RINGMOD, T_DRIVE, T_CHORUS, T_BITCRUSHER, T_PAN, T_MASTER_IN, T_DELAY, T_REVERB, T_SCOPE, T_MASTER_OUT, T_OUTPUT])

	# Performance test line: master level + spawn/clear + live FPS readout + scope.
	var bar := HBoxContainer.new()
	vbox.add_child(bar)
	var pl := Label.new(); pl.text = "Perf"; pl.custom_minimum_size = Vector2(72, 0); bar.add_child(pl)
	var vl := Label.new(); vl.text = "voices"; bar.add_child(vl)
	voices_spin = SpinBox.new()
	voices_spin.min_value = 1; voices_spin.max_value = 32; voices_spin.step = 1; voices_spin.value = 16
	voices_spin.custom_minimum_size = Vector2(56, 0)
	voices_spin.tooltip_text = "Polyphony for the current synth (1 = mono)"
	voices_spin.value_changed.connect(func(v):
		if current >= 0:
			synths[current].voices = int(v)
			engine().set_voice_count(int(v)))
	bar.add_child(voices_spin)
	bar.add_child(VSeparator.new())
	var ml := Label.new(); ml.text = "master"; bar.add_child(ml)
	master_slider = HSlider.new()
	master_slider.min_value = 0.0; master_slider.max_value = 0.6; master_slider.value = base_master
	master_slider.custom_minimum_size = Vector2(84, 0)
	master_slider.value_changed.connect(func(v):
		base_master = v
		_rescale_gains())
	bar.add_child(master_slider)
	bar.add_child(VSeparator.new())
	perf_count = SpinBox.new()
	perf_count.min_value = 1; perf_count.max_value = 200; perf_count.step = 1; perf_count.value = 50
	perf_count.custom_minimum_size = Vector2(64, 0)
	bar.add_child(perf_count)
	_btn(bar, "Spawn", _on_perf_spawn)
	_btn(bar, "Clear", _on_perf_clear)
	perf_label = Label.new()
	perf_label.custom_minimum_size = Vector2(260, 0)
	perf_label.text = "—"
	bar.add_child(perf_label)
	bar.add_child(VSeparator.new())
	scope_display = ScopeDisplay.new()
	scope_display.custom_minimum_size = Vector2(220, 48)
	bar.add_child(scope_display)

	graph = GraphEdit.new()
	graph.size_flags_vertical = Control.SIZE_EXPAND_FILL
	graph.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	graph.right_disconnects = true
	graph.connection_request.connect(_on_connection_request)
	graph.disconnection_request.connect(_on_disconnection_request)
	graph.delete_nodes_request.connect(_on_delete_nodes)
	# Audio (0) and CV (1) are interchangeable float signals; MIDI (2) is distinct.
	graph.add_valid_connection_type(0, 1)
	graph.add_valid_connection_type(1, 0)
	vbox.add_child(graph)

	save_dialog = _make_dialog(FileDialog.FILE_MODE_SAVE_FILE)
	save_dialog.file_selected.connect(_save_rack)
	load_dialog = _make_dialog(FileDialog.FILE_MODE_OPEN_FILE)
	load_dialog.file_selected.connect(_load_rack)
	save_synth_dialog = _make_dialog(FileDialog.FILE_MODE_SAVE_FILE)
	save_synth_dialog.file_selected.connect(_save_synth)

func _btn(parent: Control, text: String, cb: Callable) -> Button:
	var b := Button.new()
	b.text = text
	b.pressed.connect(cb)
	parent.add_child(b)
	return b

# One labelled palette line: a category name + an "add module" button per type.
func _palette_row(parent: Control, label_text: String, types: Array) -> void:
	var row := HBoxContainer.new()
	parent.add_child(row)
	var l := Label.new(); l.text = label_text; l.custom_minimum_size = Vector2(72, 0)
	row.add_child(l)
	for t in types:
		_btn(row, CATALOG[t]["name"], _on_add_button.bind(t))

func _global_slider(bar: HBoxContainer, label: String, gid: int, lo: float, hi: float) -> HSlider:
	var l := Label.new(); l.text = "  " + label; bar.add_child(l)
	var s := HSlider.new()
	s.min_value = lo; s.max_value = hi; s.value = lo
	s.custom_minimum_size = Vector2(84, 0)
	s.value_changed.connect(func(v): engine().set_global(gid, v))
	bar.add_child(s)
	return s

func _make_dialog(mode) -> FileDialog:
	var d := FileDialog.new()
	d.access = FileDialog.ACCESS_FILESYSTEM
	d.file_mode = mode
	d.current_dir = ProjectSettings.globalize_path("user://")
	d.add_filter("*.json", "Synth Rack")
	add_child(d)
	return d

# ================================================================ mix / loudness
# A dedicated bus with a brickwall limiter so stacking synths never clips.
func _setup_mix_bus() -> void:
	if AudioServer.get_bus_index(MIX_BUS) != -1:
		return
	var idx := AudioServer.bus_count
	AudioServer.add_bus(idx)
	AudioServer.set_bus_name(idx, MIX_BUS)
	AudioServer.set_bus_send(idx, "Master")
	var lim := AudioEffectLimiter.new()
	lim.ceiling_db = -1.0
	AudioServer.add_bus_effect(idx, lim)

# Gain-stage every synth by 1/sqrt(N) so perceived loudness stays ~constant.
func _rescale_gains() -> void:
	var n: int = max(synths.size(), 1)
	var g: float = base_master / sqrt(float(n))
	for s in synths:
		s.engine.set_global(G_MASTER_GAIN, g)

# ================================================================= rack handling
func _new_synth() -> void:
	var s := Synth.new("Synth %d" % (synths.size() + 1))
	s.engine = SynthEngine.new()
	s.player = AudioStreamPlayer.new()
	s.player.stream = s.engine
	s.player.bus = MIX_BUS
	add_child(s.player)
	s.player.play()
	s.patch = _default_patch_data()
	synths.append(s)
	_connect_engine_signal(s)
	_realize_engine(s)
	clock.register(s.engine)   # shares tempo + starts in sync if playing
	s.engine.set_voice_count(s.voices)
	_rescale_gains()
	_select(synths.size() - 1)

func _remove_current() -> void:
	if synths.size() <= 1 or current < 0:
		return
	var s: Synth = synths[current]
	clock.unregister(s.engine)
	s.player.queue_free()
	synths.remove_at(current)
	current = -1
	_rescale_gains()
	_select(0)

# ---- performance test: spawn many randomized, sequenced synths ----------------
# Spawn randomized synths up to the target count and start the transport, so you
# can watch FPS / frame time (in the Perf readout) as the load climbs.
func _on_perf_spawn() -> void:
	var target := int(perf_count.value)
	var guard := 0
	while synths.size() < target and guard < 500:
		_new_synth_random()
		guard += 1
	if not clock.playing:
		_toggle_transport()
	_rebuild_synth_list()
	print("[perf] now ", synths.size(), " synths playing")

# Tear the rack back down to a single synth.
func _on_perf_clear() -> void:
	while synths.size() > 1:
		var s: Synth = synths.pop_back()
		clock.unregister(s.engine)
		s.player.queue_free()
	current = -1
	_rescale_gains()
	_select(0)
	_rebuild_synth_list()
	print("[perf] cleared — 1 synth")

func _new_synth_random() -> void:
	var s := Synth.new("Rnd %d" % (synths.size() + 1))
	s.engine = SynthEngine.new()
	s.player = AudioStreamPlayer.new()
	s.player.stream = s.engine
	s.player.bus = MIX_BUS
	add_child(s.player)
	s.player.play()
	s.patch = _default_patch_data()
	_randomize_patch_data(s.patch)
	synths.append(s)
	_connect_engine_signal(s)
	_realize_engine(s)
	clock.register(s.engine)
	s.engine.set_voice_count(s.voices)
	_rescale_gains()

func _randomize_patch_data(d: Dictionary) -> void:
	var scale := [60, 62, 63, 65, 67, 68, 70, 72]
	for m in d["modules"]:
		match int(m["type"]):
			T_OSC:
				m["params"] = [randi() % 3, randi_range(-12, 12), 0.0]
			T_FILTER:
				m["params"] = [randf_range(300.0, 6000.0), randf_range(0.1, 0.7), 0.0]
			T_ADSR:
				m["params"] = [0.0, randf_range(0.005, 0.2), 0.0, randf_range(0.05, 0.4), randf_range(0.3, 0.9), randf_range(0.1, 0.7)]
			T_REVERB:
				m["params"] = [randf_range(0.3, 0.8), 0.5, randf_range(0.1, 0.4)]
			T_SEQUENCER:
				var steps := []
				for i in range(SEQ_STEPS):
					steps.append({"on": randf() < 0.6, "note": scale[randi() % scale.size()] + (randi() % 3 - 1) * 12})
				m["seq"] = {"gate": randf_range(0.3, 0.8), "swing": randf_range(0.0, 0.4), "steps": steps}

func _select(i: int) -> void:
	if i < 0 or i >= synths.size():
		return
	if current >= 0 and current < synths.size():
		synths[current].patch = _capture_patch()
	current = i
	_midi_pulse.clear()
	_build_ui_from_data(synths[i].patch)
	_rebuild_synth_list()
	if voices_spin:
		voices_spin.set_value_no_signal(synths[i].voices)
	_reset_history()   # undo history is per displayed synth

func _rebuild_synth_list() -> void:
	for c in synth_list.get_children():
		c.queue_free()
	for i in range(synths.size()):
		var s: Synth = synths[i]
		var row := HBoxContainer.new()
		var arm := CheckBox.new()
		arm.button_pressed = s.armed
		arm.tooltip_text = "armed (plays keyboard + sequencer)"
		arm.toggled.connect(func(on):
			s.armed = on
			s.engine.seq_enable(on))
		row.add_child(arm)
		var sel := Button.new()
		sel.text = ("● " if i == current else "") + s.synth_name
		sel.pressed.connect(_select.bind(i))
		row.add_child(sel)
		synth_list.add_child(row)

# ================================================================ patch <-> data
func _defaults(type: int) -> Array:
	var out := []
	for p in CATALOG[type]["params"]:
		out.append(p["def"])
	return out

func _default_patch_data() -> Dictionary:
	return {
		"next_id": 13,
		"globals": [[G_MASTER_GAIN, 0.25]],
		"modules": [
			{"id": 1, "type": T_KEYBOARD, "pos": [40, 80], "params": []},
			{"id": 2, "type": T_SEQUENCER, "pos": [40, 240], "params": [], "seq": _default_seq()},
			{"id": 3, "type": T_VOICES, "pos": [240, 140], "params": []},
			{"id": 4, "type": T_OSC, "pos": [470, 40], "params": _defaults(T_OSC)},
			{"id": 5, "type": T_ADSR, "pos": [470, 320], "params": _defaults(T_ADSR)},
			{"id": 6, "type": T_FILTER, "pos": [710, 90], "params": _defaults(T_FILTER)},
			{"id": 7, "type": T_VCA, "pos": [950, 160], "params": _defaults(T_VCA)},
			{"id": 8, "type": T_OUTPUT, "pos": [1170, 180], "params": []},
			# Master FX section (post-mix; tails ring out).
			{"id": 9, "type": T_MASTER_IN, "pos": [400, 520], "params": []},
			{"id": 10, "type": T_REVERB, "pos": [620, 520], "params": _defaults(T_REVERB)},
			{"id": 12, "type": T_SCOPE, "pos": [860, 520], "params": []},
			{"id": 11, "type": T_MASTER_OUT, "pos": [1080, 520], "params": []},
		],
		"connections": [
			[1, 0, 3, 0], # Keyboard.midi  -> Voices.midi
			[2, 0, 3, 0], # Sequencer.midi -> Voices.midi
			[3, 0, 4, 0], # Voices.pitch   -> Osc.pitch
			[3, 1, 5, 0], # Voices.gate    -> ADSR.gate
			[4, 0, 6, 0], # Osc -> Filter
			[6, 0, 7, 0], # Filter -> VCA
			[5, 0, 7, 1], # ADSR -> VCA.cv
			[7, 0, 8, 0], # VCA -> Output
			[9, 0, 10, 0], # MasterIn L -> Reverb L
			[9, 1, 10, 1], # MasterIn R -> Reverb R
			[10, 0, 12, 0], # Reverb L -> Scope
			[12, 0, 11, 0], # Scope    -> MasterOut L
			[10, 1, 11, 1], # Reverb R -> MasterOut R
		],
	}

# Push a synth's data into its (own) engine. Works whether or not it's displayed.
func _realize_engine(s: Synth) -> void:
	var e: SynthEngine = s.engine
	var d: Dictionary = s.patch
	e.clear_patch()
	for m in d["modules"]:
		var mtype := int(m["type"])
		var h := e.add_module(int(m["id"]), mtype)
		var params = m["params"]
		var info = CATALOG[mtype]
		for pi in range(params.size()):
			h.set_param(info["params"][pi]["n"], float(params[pi]))
		if mtype == T_SEQUENCER:
			_push_node_seq(h as SynthSequencer, m.get("seq", _default_seq()))
	for c in d["connections"]:
		e.connect_ports(int(c[0]), int(c[1]), int(c[2]), int(c[3]))
	for g in d["globals"]:
		e.set_global(int(g[0]), float(g[1]))

# Read the live GraphEdit + controls into a data dict.
func _capture_patch() -> Dictionary:
	var modules := []
	for ch in graph.get_children():
		if ch is GraphNode:
			var params := []
			for sp in ch.get_meta("spins"):
				params.append(sp.value)
			var mod := {"id": ch.get_meta("mid"), "type": ch.get_meta("mtype"),
				"pos": [ch.position_offset.x, ch.position_offset.y], "params": params}
			if ch.has_meta("seqctl"):
				mod["seq"] = _capture_seqctl(ch.get_meta("seqctl"))
			modules.append(mod)
	var conns := []
	for c in graph.get_connection_list():
		conns.append([_id(c["from_node"]), int(c["from_port"]), _id(c["to_node"]), int(c["to_port"])])
	return {
		"next_id": next_id,
		"globals": [],
		"modules": modules,
		"connections": conns,
	}

# Rebuild the visual graph from data (engine already realized separately).
func _build_ui_from_data(d: Dictionary) -> void:
	graph.clear_connections()
	for ch in graph.get_children():
		if ch is GraphNode:
			ch.free()
	next_id = int(d["next_id"])
	for m in d["modules"]:
		_make_node(int(m["type"]), int(m["id"]), Vector2(m["pos"][0], m["pos"][1]), m["params"], m.get("seq", null))
	for c in d["connections"]:
		graph.connect_node("M%d" % int(c[0]), int(c[1]), "M%d" % int(c[2]), int(c[3]))

# ================================================================== node factory
func _make_node(type: int, id: int, pos: Vector2, params = null, seqdata = null) -> SynthModule:
	var info = CATALOG[type]
	var gn := GraphNode.new()
	gn.name = "M%d" % id
	gn.title = "%s  (%d)" % [info["name"], id]
	gn.position_offset = pos
	gn.set_meta("mid", id)
	gn.set_meta("mtype", type)

	var nin: int = info["ins"].size()
	var nout: int = info["outs"].size()
	for i in range(max(nin, nout)):
		var hb := HBoxContainer.new()
		var li := Label.new()
		li.text = info["ins"][i] if i < nin else ""
		li.custom_minimum_size = Vector2(58, 0)
		var ro := Label.new()
		ro.text = info["outs"][i] if i < nout else ""
		ro.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
		ro.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		hb.add_child(li); hb.add_child(ro)
		gn.add_child(hb)
		var lt: int = info["in_t"][i] if i < nin else 0
		var rt: int = info["out_t"][i] if i < nout else 0
		gn.set_slot(i, i < nin, lt, _port_color(lt), i < nout, rt, _port_color(rt))

	# Typed handle for this module; controls forward through it (named params).
	var handle: SynthModule = engine().make_handle(id, type)
	gn.set_meta("handle", handle)

	var spins := []
	if type == T_SEQUENCER:
		_build_seq_body(gn, handle as SynthSequencer, seqdata if seqdata != null else _default_seq())
	for pi in range(info["params"].size()): # no-op for Sequencer (no generic params)
		var p = info["params"][pi]
		var pname: String = p["n"]
		var st: float = p.get("step", 0.0)
		if st <= 0.0:
			st = 1.0 if float(p["max"]) >= 50.0 else 0.001
		var hb := HBoxContainer.new()
		var lab := Label.new(); lab.text = pname; lab.custom_minimum_size = Vector2(64, 0)
		var sl := HSlider.new()
		sl.min_value = p["min"]; sl.max_value = p["max"]; sl.step = st; sl.value = p["def"]
		sl.custom_minimum_size = Vector2(90, 0)
		sl.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		var spin := SpinBox.new()
		spin.min_value = p["min"]; spin.max_value = p["max"]; spin.step = st; spin.value = p["def"]
		spin.custom_minimum_size = Vector2(78, 0)
		sl.value_changed.connect(func(v):
			spin.set_value_no_signal(v)
			handle.set_param(pname, v)
			_mark_param_edit())
		spin.value_changed.connect(func(v):
			sl.set_value_no_signal(v)
			handle.set_param(pname, v)
			_mark_param_edit())
		if params != null and pi < params.size():
			sl.set_value_no_signal(float(params[pi]))
			spin.set_value_no_signal(float(params[pi]))
		hb.add_child(lab); hb.add_child(sl); hb.add_child(spin)
		gn.add_child(hb)
		spins.append(spin)
	gn.set_meta("spins", spins)

	gn.position_offset_changed.connect(_mark_param_edit)  # dragging a node is undoable
	graph.add_child(gn)
	return handle

func _port_color(t: int) -> Color:
	match t:
		1: return Color(0.55, 0.78, 1.0) # CV  — blue
		2: return Color(1.0, 0.7, 0.3)   # MIDI — orange
		_: return Color(0.5, 1.0, 0.6)   # Audio — green

# =============================================================== graph authoring
func _id(node_name) -> int:
	return int(str(node_name).substr(1))

func _on_add_button(type: int) -> void:
	_begin_structural_edit()
	var id := next_id
	next_id += 1
	engine().add_module(id, type)
	var pos := graph.scroll_offset + Vector2(60 + (id % 6) * 30, 60 + (id % 8) * 26)
	var handle := _make_node(type, id, pos)
	if type == T_SEQUENCER:
		_push_node_seq(handle as SynthSequencer, _default_seq())
	_after_edit()

func _on_connection_request(from: StringName, from_port: int, to: StringName, to_port: int) -> void:
	_begin_structural_edit()
	graph.connect_node(from, from_port, to, to_port)
	engine().connect_ports(_id(from), from_port, _id(to), to_port)
	_after_edit()

func _on_disconnection_request(from: StringName, from_port: int, to: StringName, to_port: int) -> void:
	_begin_structural_edit()
	graph.disconnect_node(from, from_port, to, to_port)
	engine().disconnect_ports(_id(from), from_port, _id(to), to_port)
	_after_edit()

func _on_delete_nodes(names: Array) -> void:
	_begin_structural_edit()
	for nm in names:
		var node := graph.get_node_or_null(NodePath(str(nm)))
		if node == null:
			continue
		for c in graph.get_connection_list():
			if c["from_node"] == nm or c["to_node"] == nm:
				graph.disconnect_node(c["from_node"], c["from_port"], c["to_node"], c["to_port"])
		engine().remove_module(_id(nm))
		node.queue_free()
	_after_edit()

# ===================================================================== undo/redo
# Snapshot the patch before a discrete (add/delete/connect/disconnect) edit.
func _begin_structural_edit() -> void:
	if current < 0:
		return
	_flush_param_edit()             # commit any pending slider/move burst first
	_commit_undo(_baseline)         # _baseline is the clean pre-edit state

# Refresh the baseline after any committed edit.
func _after_edit() -> void:
	if current < 0:
		return
	_baseline = _capture_patch()
	_update_undo_buttons()

# Mark a parameter/move change; coalesces a drag into one undo step (see _process).
func _mark_param_edit() -> void:
	if _loading or current < 0:
		return
	if not _param_pending:
		_param_pending = true       # _baseline still holds the pre-burst state
		_update_undo_buttons()
	_param_idle = 0.5

func _flush_param_edit() -> void:
	if not _param_pending:
		return
	_param_pending = false
	_commit_undo(_baseline)
	_baseline = _capture_patch()
	_update_undo_buttons()

func _commit_undo(snapshot: Dictionary) -> void:
	_undo_stack.push_back(snapshot)
	if _undo_stack.size() > MAX_UNDO:
		_undo_stack.pop_front()
	_redo_stack.clear()

func _undo() -> void:
	_flush_param_edit()
	if _undo_stack.is_empty():
		return
	var from := _capture_patch()
	_redo_stack.push_back(from)
	var prev: Dictionary = _undo_stack.pop_back()
	_restore(from, prev)
	_baseline = prev
	_update_undo_buttons()

func _redo() -> void:
	_flush_param_edit()   # a pending edit starts a new branch, invalidating redo
	if _redo_stack.is_empty():
		return
	var from := _capture_patch()
	_undo_stack.push_back(from)
	var nxt: Dictionary = _redo_stack.pop_back()
	_restore(from, nxt)
	_baseline = nxt
	_update_undo_buttons()

# Move the current synth from one patch snapshot to another. Applies only the
# DELTA to the engine (so unchanged modules keep their runtime state — e.g. a
# running Sequencer's clock isn't reset), then rebuilds the visual graph.
func _restore(from: Dictionary, to: Dictionary) -> void:
	_loading = true
	_apply_patch_diff(synths[current].engine, from, to)
	synths[current].patch = to.duplicate(true)
	_build_ui_from_data(synths[current].patch)
	_loading = false

func _conn_key(c) -> String:
	return "%d:%d>%d:%d" % [int(c[0]), int(c[1]), int(c[2]), int(c[3])]

func _apply_module_params(h: SynthModule, mtype: int, m: Dictionary) -> void:
	var params = m.get("params", [])
	var info = CATALOG[mtype]
	for pi in range(min(params.size(), info["params"].size())):
		h.set_param(info["params"][pi]["n"], float(params[pi]))
	if mtype == T_SEQUENCER and m.has("seq"):
		_push_node_seq(h as SynthSequencer, m["seq"])  # updates pattern, not the clock

# Bring [param e] from patch [param from] to patch [param to] with the minimum set
# of add/remove/connect/disconnect/set_param commands.
func _apply_patch_diff(e: SynthEngine, from: Dictionary, to: Dictionary) -> void:
	var from_mods := {}
	for m in from.get("modules", []):
		from_mods[int(m["id"])] = m
	var to_mods := {}
	for m in to.get("modules", []):
		to_mods[int(m["id"])] = m
	var from_conns := {}
	for c in from.get("connections", []):
		from_conns[_conn_key(c)] = c
	var to_conns := {}
	for c in to.get("connections", []):
		to_conns[_conn_key(c)] = c

	# Disconnect cables that are gone, then remove modules that are gone.
	for k in from_conns:
		if not to_conns.has(k):
			var c = from_conns[k]
			e.disconnect_ports(int(c[0]), int(c[1]), int(c[2]), int(c[3]))
	for id in from_mods:
		if not to_mods.has(id):
			e.remove_module(int(id))
	# Add new modules (with their params), update params on modules that changed.
	for id in to_mods:
		var m = to_mods[id]
		var mtype := int(m["type"])
		if not from_mods.has(id):
			var h := e.add_module(int(id), mtype)
			_apply_module_params(h, mtype, m)
		elif from_mods[id].get("params", []) != m.get("params", []) \
				or from_mods[id].get("seq", null) != m.get("seq", null):
			_apply_module_params(e.make_handle(int(id), mtype), mtype, m)
	# Add new cables.
	for k in to_conns:
		if not from_conns.has(k):
			var c = to_conns[k]
			e.connect_ports(int(c[0]), int(c[1]), int(c[2]), int(c[3]))
	# Globals.
	for g in to.get("globals", []):
		e.set_global(int(g[0]), float(g[1]))

func _reset_history() -> void:
	_undo_stack.clear()
	_redo_stack.clear()
	_param_pending = false
	_baseline = _capture_patch() if current >= 0 else {}
	_update_undo_buttons()

func _update_undo_buttons() -> void:
	if undo_btn:
		undo_btn.disabled = _undo_stack.is_empty() and not _param_pending
	if redo_btn:
		redo_btn.disabled = _redo_stack.is_empty()

# ================================================================== save / load
func _save_rack(path: String) -> void:
	if current >= 0:
		synths[current].patch = _capture_patch()
	var rack := {"current": current, "bpm": clock.bpm, "master": base_master, "synths": []}
	for s in synths:
		rack["synths"].append({"name": s.synth_name, "armed": s.armed, "voices": s.voices, "patch": s.patch})
	var f := FileAccess.open(path, FileAccess.WRITE)
	if f == null:
		push_error("could not write " + path)
		return
	f.store_string(JSON.stringify(rack, "\t"))
	f.close()
	print("[rack] saved ", path)

# Save just the current synth's patch (for use in gameplay via SynthPatch).
func _save_synth(path: String) -> void:
	if current < 0:
		return
	var d := _capture_patch()
	var f := FileAccess.open(path, FileAccess.WRITE)
	if f == null:
		push_error("could not write " + path)
		return
	f.store_string(JSON.stringify(d, "\t"))
	f.close()
	print("[synth] saved patch -> ", path)

func _load_rack(path: String) -> void:
	var f := FileAccess.open(path, FileAccess.READ)
	if f == null:
		push_error("could not read " + path)
		return
	var rack = JSON.parse_string(f.get_as_text())
	f.close()
	if typeof(rack) != TYPE_DICTIONARY or not rack.has("synths"):
		push_error("invalid rack file")
		return
	for s in synths:
		clock.unregister(s.engine)
		s.player.queue_free()
	synths.clear()
	current = -1
	clock.bpm = float(rack.get("bpm", 120.0))
	bpm_spin.set_value_no_signal(clock.bpm)
	for entry in rack["synths"]:
		var s := Synth.new(str(entry["name"]))
		s.engine = SynthEngine.new()
		s.player = AudioStreamPlayer.new()
		s.player.stream = s.engine
		s.player.bus = MIX_BUS
		add_child(s.player)
		s.player.play()
		s.armed = bool(entry["armed"])
		s.voices = int(entry.get("voices", 16))
		s.patch = entry["patch"]
		synths.append(s)
		_connect_engine_signal(s)
		_realize_engine(s)
		clock.register(s.engine)
		s.engine.set_voice_count(s.voices)
	base_master = float(rack.get("master", 0.25))
	master_slider.set_value_no_signal(base_master)
	_rescale_gains()
	_select(int(rack.get("current", 0)))
	print("[rack] loaded ", path, " (", synths.size(), " synths)")

# =================================================================== sequencer
func _default_seq() -> Dictionary:
	var scale := [60, 62, 63, 65, 67, 68, 70, 72] # C natural-minor-ish
	var steps := []
	for i in range(SEQ_STEPS):
		steps.append({"on": (i % 2 == 0), "note": scale[i % 8]})
	return {"gate": 0.5, "swing": 0.0, "length": SEQ_STEPS, "steps": steps}

# Custom body for a Sequencer node: bpm/gate/swing + a 16-step grid, wired to
# the node's own SynthSequencer handle.
func _build_seq_body(gn: GraphNode, seq: SynthSequencer, sd: Dictionary) -> void:
	var ctl := HBoxContainer.new()
	var gl := Label.new(); gl.text = "gate"; ctl.add_child(gl)
	var gate := HSlider.new()
	gate.min_value = 0.05; gate.max_value = 1.0; gate.value = sd["gate"]; gate.custom_minimum_size = Vector2(60, 0)
	gate.value_changed.connect(func(v): seq.set_gate(v); _mark_param_edit())
	ctl.add_child(gate)
	var swl := Label.new(); swl.text = "swing"; ctl.add_child(swl)
	var sw := HSlider.new()
	sw.min_value = 0.0; sw.max_value = 0.75; sw.value = sd["swing"]; sw.custom_minimum_size = Vector2(60, 0)
	sw.value_changed.connect(func(v): seq.set_swing(v); _mark_param_edit())
	ctl.add_child(sw)
	gn.add_child(ctl)

	var checks := []
	var notes := []
	var grid := GridContainer.new()
	grid.columns = 8
	for i in range(SEQ_STEPS):
		var cell := VBoxContainer.new()
		var chk := CheckBox.new()
		chk.button_pressed = bool(sd["steps"][i]["on"])
		cell.add_child(chk)
		var nt := SpinBox.new()
		nt.min_value = 0; nt.max_value = 127; nt.step = 1; nt.value = int(sd["steps"][i]["note"])
		nt.custom_minimum_size = Vector2(46, 0)
		cell.add_child(nt)
		grid.add_child(cell)
		checks.append(chk); notes.append(nt)
		var idx := i
		chk.toggled.connect(func(on): seq.set_step(idx, on, int(nt.value)); _mark_param_edit())
		nt.value_changed.connect(func(v): seq.set_step(idx, chk.button_pressed, int(v)); _mark_param_edit())
	gn.add_child(grid)

	# Euclidean generator + loop length: `pulses` hits spread over `length` steps.
	var erow := HBoxContainer.new()
	var euL := Label.new(); euL.text = "Euclid"; erow.add_child(euL)
	var pulses := SpinBox.new(); pulses.min_value = 0; pulses.max_value = SEQ_STEPS; pulses.value = 4
	pulses.custom_minimum_size = Vector2(46, 0); erow.add_child(pulses)
	var slash := Label.new(); slash.text = "/"; erow.add_child(slash)
	var lenspin := SpinBox.new(); lenspin.min_value = 1; lenspin.max_value = SEQ_STEPS
	lenspin.value = int(sd.get("length", SEQ_STEPS)); lenspin.custom_minimum_size = Vector2(46, 0)
	erow.add_child(lenspin)
	var rotL := Label.new(); rotL.text = "rot"; erow.add_child(rotL)
	var rot := SpinBox.new(); rot.min_value = 0; rot.max_value = SEQ_STEPS - 1; rot.value = 0
	rot.custom_minimum_size = Vector2(46, 0); erow.add_child(rot)
	lenspin.value_changed.connect(func(v): seq.set_length(int(v)); _mark_param_edit())
	var fillbtn := Button.new(); fillbtn.text = "Fill"
	fillbtn.pressed.connect(func(): _euclid_fill(checks, seq, int(pulses.value), int(lenspin.value), int(rot.value)))
	erow.add_child(fillbtn)
	gn.add_child(erow)

	gn.set_meta("seqctl", {"gate": gate, "swing": sw, "checks": checks, "notes": notes, "length": lenspin})

func _capture_seqctl(c: Dictionary) -> Dictionary:
	var steps := []
	for i in range(c["checks"].size()):
		steps.append({"on": c["checks"][i].button_pressed, "note": int(c["notes"][i].value)})
	return {"gate": c["gate"].value, "swing": c["swing"].value, "length": int(c["length"].value), "steps": steps}

# Toggle the step checkboxes to a Euclidean rhythm (which updates the engine via
# the checkbox signals) and set the loop length.
func _euclid_fill(checks: Array, seq: SynthSequencer, pulses: int, length: int, rotation: int) -> void:
	var pat := _euclid(pulses, length)
	for i in range(checks.size()):
		var on := false
		if i < length:
			on = pat[((i - rotation) % length + length) % length]
		checks[i].button_pressed = on   # fires toggled -> seq.set_step
	seq.set_length(length)
	_mark_param_edit()

func _euclid(pulses: int, steps: int) -> Array:
	var pat := []
	pat.resize(steps)
	pat.fill(false)
	if steps <= 0 or pulses <= 0:
		return pat
	pulses = min(pulses, steps)
	var bucket := 0
	for i in steps:
		bucket += pulses
		if bucket >= steps:
			bucket -= steps
			pat[i] = true
	return pat

func _push_node_seq(seq: SynthSequencer, sd: Dictionary) -> void:
	seq.set_gate(sd["gate"])
	seq.set_swing(sd.get("swing", 0.0))
	seq.set_length(int(sd.get("length", sd["steps"].size())))
	for i in range(sd["steps"].size()):
		seq.set_step(i, bool(sd["steps"][i]["on"]), int(sd["steps"][i]["note"]))

func _toggle_transport() -> void:
	if clock.playing:
		clock.stop()
	else:
		clock.play()
	seq_play_btn.text = "■ Stop" if clock.playing else "▶ Play"

# Drain audio-thread events each frame so engines can emit their step signals.
func _process(delta: float) -> void:
	for s in synths:
		s.engine.poll_events()
	# Commit a parameter/move burst once the user has paused.
	if _param_pending:
		_param_idle -= delta
		if _param_idle <= 0.0:
			_flush_param_edit()
	_update_perf()
	if current < 0:
		return
	var samples := engine().get_scope()
	if scope_display:
		scope_display.set_samples(samples)
	# Output envelope of the displayed synth -> glow for its audio/CV cables.
	var peak := 0.0
	for v in samples:
		peak = maxf(peak, absf(v))
	_update_cable_activity(clampf(peak * 1.6, 0.0, 1.0), delta)

func _update_perf() -> void:
	if not perf_label:
		return
	var fps := int(Performance.get_monitor(Performance.TIME_FPS))
	var proc_ms := Performance.get_monitor(Performance.TIME_PROCESS) * 1000.0
	var armed := 0
	for s in synths:
		if s.armed:
			armed += 1
	perf_label.text = "FPS %d  |  %.1f ms  |  %d synths (%d armed)" % [fps, proc_ms, synths.size(), armed]

# Animate the displayed synth's cables: MIDI cables pulse on note/step activity;
# audio & CV cables glow with the synth's current output level.
func _update_cable_activity(audio_env: float, delta: float) -> void:
	for k in _midi_pulse.keys():
		_midi_pulse[k] = maxf(0.0, _midi_pulse[k] - delta * 5.0)

	var mtype := {}
	var node_midi := {}
	var kbd_active := 1.0 if held.size() > 0 else 0.0
	for ch in graph.get_children():
		if ch is GraphNode:
			var id: int = ch.get_meta("mid")
			var mt: int = ch.get_meta("mtype")
			mtype[id] = mt
			if mt == T_KEYBOARD:
				node_midi[id] = kbd_active
			elif mt == T_SEQUENCER or mt == T_MIDI_ARP:
				node_midi[id] = float(_midi_pulse.get(id, 0.0))
			else:
				node_midi[id] = 0.0

	var conns := graph.get_connection_list()
	# Carry MIDI activity downstream through Transpose/Arp passthroughs.
	for _pass in range(4):
		for c in conns:
			var sid := _id(c["from_node"])
			if _conn_is_midi(mtype, sid, int(c["from_port"])):
				var did := _id(c["to_node"])
				node_midi[did] = maxf(node_midi.get(did, 0.0), node_midi.get(sid, 0.0))

	for c in conns:
		var sid := _id(c["from_node"])
		var a := audio_env
		if _conn_is_midi(mtype, sid, int(c["from_port"])):
			a = float(node_midi.get(sid, 0.0))
		graph.set_connection_activity(c["from_node"], int(c["from_port"]), c["to_node"], int(c["to_port"]), a)

func _conn_is_midi(mtype: Dictionary, sid: int, port: int) -> bool:
	var mt: int = mtype.get(sid, -1)
	if mt < 0:
		return false
	var ot: Array = CATALOG[mt]["out_t"]
	return port < ot.size() and int(ot[port]) == 2

func _connect_engine_signal(s: Synth) -> void:
	var sname: String = s.synth_name
	s.engine.sequencer_step.connect(func(seq_id: int, step: int, note: int) -> void:
		_on_seq_step(sname, seq_id, step, note))

func _on_seq_step(sname: String, seq_id: int, step: int, note: int) -> void:
	# Pulse the displayed synth's Sequencer/Arp MIDI cables on each step.
	if current >= 0 and synths[current].synth_name == sname:
		_midi_pulse[seq_id] = 1.0
	# Re-emit for gameplay; no print (would flood with many synths).
	sequencer_step.emit(sname, seq_id, step, note)

# ======================================================================= playing
func _midi(semi: int) -> int:
	return 60 + semi + octave * 12

func _unhandled_input(event: InputEvent) -> void:
	if not (event is InputEventKey) or event.echo:
		return
	var kc: int = event.keycode
	if event.pressed:
		if event.ctrl_pressed:
			if kc == KEY_Z and event.shift_pressed:
				_redo()
			elif kc == KEY_Z:
				_undo()
			elif kc == KEY_Y:
				_redo()
			return
		if KEYMAP.has(kc):
			var m := _midi(KEYMAP[kc])
			held[kc] = m
			# Send to every synth; each one plays only if it has Keyboard -> Voices.
			for s in synths:
				s.engine.note_on(m, 0.9)
		elif kc == KEY_Z:
			octave = max(octave - 1, -4)
		elif kc == KEY_X:
			octave = min(octave + 1, 4)
	else:
		if held.has(kc):
			var m: int = held[kc]
			held.erase(kc)
			for s in synths:
				s.engine.note_off(m) # off to all, avoids stuck notes
