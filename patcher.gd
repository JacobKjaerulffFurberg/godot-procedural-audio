extends Control

# Modular patcher with a RACK of independent synths. Each synth is its own
# SynthEngine (own patch + 16 voices + FX), playing through its own
# AudioStreamPlayer. All "armed" synths sound in parallel from one keyboard.
# The GraphEdit edits the currently-selected synth; switching captures the old
# patch to data and rebuilds the new one.
#
# Module types — MUST match ModuleType in src/dsp/graph_module.h
enum { T_NOTE, T_OSC, T_NOISE, T_FILTER, T_ADSR, T_LFO, T_VCA, T_MIXER, T_OUTPUT }

# Global ids — MUST match GlobalId in src/dsp/graph_module.h
const G_MASTER_GAIN := 0
const G_DELAY_MIX := 3
const G_REVERB_MIX := 7

# Signal types: 0 = Audio (green), 1 = CV (blue), 2 = MIDI (orange).
# Audio<->CV are interchangeable float buffers; MIDI is its own type.
# Param defaults MUST match default_params() in src/dsp/graph.h.
var CATALOG := {
	T_NOTE:   {"name": "Note",   "ins": [], "in_t": [],            "outs": ["pitch", "gate", "vel"], "out_t": [1, 1, 1], "params": []},
	T_OSC:    {"name": "Osc",    "ins": ["pitch", "fm"], "in_t": [1, 0], "outs": ["out"], "out_t": [0],
		"params": [{"n": "wave", "min": 0, "max": 2, "step": 1, "def": 1},
				   {"n": "tune", "min": -24, "max": 24, "step": 1, "def": 0},
				   {"n": "fm amt", "min": 0, "max": 2000, "def": 0}]},
	T_NOISE:  {"name": "Noise",  "ins": [], "in_t": [],            "outs": ["out"], "out_t": [0], "params": []},
	T_FILTER: {"name": "Filter", "ins": ["in", "cutoff"], "in_t": [0, 1], "outs": ["out"], "out_t": [0],
		"params": [{"n": "cutoff", "min": 20, "max": 18000, "def": 2200},
				   {"n": "res", "min": 0, "max": 0.98, "def": 0.3},
				   {"n": "mod oct", "min": -4, "max": 4, "def": 0}]},
	T_ADSR:   {"name": "ADSR",   "ins": ["gate"], "in_t": [1],     "outs": ["env"], "out_t": [1],
		"params": [{"n": "delay", "min": 0, "max": 2, "def": 0},
				   {"n": "A", "min": 0.001, "max": 2, "def": 0.005},
				   {"n": "hold", "min": 0, "max": 2, "def": 0},
				   {"n": "D", "min": 0.001, "max": 2, "def": 0.15},
				   {"n": "S", "min": 0, "max": 1, "def": 0.75},
				   {"n": "R", "min": 0.001, "max": 3, "def": 0.3}]},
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
	T_OUTPUT: {"name": "Output", "ins": ["in"], "in_t": [0],       "outs": [], "out_t": [], "params": []},
}

const KEYMAP := {
	KEY_A: 0,  KEY_W: 1,  KEY_S: 2,  KEY_E: 3,  KEY_D: 4,
	KEY_F: 5,  KEY_T: 6,  KEY_G: 7,  KEY_Y: 8,  KEY_H: 9,
	KEY_U: 10, KEY_J: 11, KEY_K: 12, KEY_O: 13, KEY_L: 14, KEY_P: 15,
}

const COLOR_IN := Color(0.55, 0.78, 1.0)
const COLOR_OUT := Color(0.5, 1.0, 0.6)

var synths: Array = []   # each: {engine, player, name, armed, data}
var current := -1
var next_id := 1

var graph: GraphEdit
var synth_list: HBoxContainer
var master_slider: HSlider
var reverb_slider: HSlider
var delay_slider: HSlider
var save_dialog: FileDialog
var load_dialog: FileDialog

var octave := 0
var held := {}

# --- step sequencer (rack-global; drives all armed synths) ---
const SEQ_STEPS := 16
var seq_playing := false
var seq_step := -1
var seq_acc := 0.0
var seq_bpm := 120.0
var seq_gate := 0.5
var seq_active_note := -1
var seq_off_timer := 0.0
var seq_checks: Array = []
var seq_notes: Array = []
var seq_cells: Array = []
var seq_play_btn: Button
var seq_bpm_spin: SpinBox
var seq_gate_slider: HSlider

# convenience
func engine():
	return synths[current]["engine"]

func _ready() -> void:
	_build_ui()
	_new_synth() # creates + selects the first synth (default patch)
	print("[rack] ready — play A S D F G H J K L / W E T Y U O P, Z/X octave")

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

	# Row 2: module palette + per-synth globals.
	var bar := HBoxContainer.new()
	vbox.add_child(bar)
	var al := Label.new(); al.text = "Add:"; bar.add_child(al)
	for t in [T_OSC, T_NOISE, T_FILTER, T_ADSR, T_LFO, T_VCA, T_MIXER, T_NOTE, T_OUTPUT]:
		_btn(bar, CATALOG[t]["name"], _on_add_button.bind(t))
	bar.add_child(VSeparator.new())
	master_slider = _global_slider(bar, "master", G_MASTER_GAIN, 0.0, 0.6)
	reverb_slider = _global_slider(bar, "reverb", G_REVERB_MIX, 0.0, 1.0)
	delay_slider = _global_slider(bar, "delay", G_DELAY_MIX, 0.0, 1.0)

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

	_build_sequencer(vbox)

	save_dialog = _make_dialog(FileDialog.FILE_MODE_SAVE_FILE)
	save_dialog.file_selected.connect(_save_rack)
	load_dialog = _make_dialog(FileDialog.FILE_MODE_OPEN_FILE)
	load_dialog.file_selected.connect(_load_rack)

func _btn(parent: Control, text: String, cb: Callable) -> Button:
	var b := Button.new()
	b.text = text
	b.pressed.connect(cb)
	parent.add_child(b)
	return b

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

# ================================================================= rack handling
func _new_synth() -> void:
	var e = ClassDB.instantiate("SynthEngine")
	var p := AudioStreamPlayer.new()
	p.stream = e
	add_child(p)
	p.play()
	var s := {"engine": e, "player": p, "name": "Synth %d" % (synths.size() + 1),
		"armed": true, "data": _default_patch_data()}
	synths.append(s)
	_realize_engine(s)
	_push_seq_to_engine(s)
	_select(synths.size() - 1)

func _remove_current() -> void:
	if synths.size() <= 1 or current < 0:
		return
	var s = synths[current]
	s["player"].queue_free()
	synths.remove_at(current)
	current = -1
	_select(0)

func _select(i: int) -> void:
	if i < 0 or i >= synths.size():
		return
	if current >= 0 and current < synths.size():
		synths[current]["data"] = _capture_patch()
	current = i
	_build_ui_from_data(synths[i]["data"])
	_rebuild_synth_list()

func _rebuild_synth_list() -> void:
	for c in synth_list.get_children():
		c.queue_free()
	for i in range(synths.size()):
		var s = synths[i]
		var row := HBoxContainer.new()
		var arm := CheckBox.new()
		arm.button_pressed = s["armed"]
		arm.tooltip_text = "armed (plays keyboard + sequencer)"
		arm.toggled.connect(func(on):
			s["armed"] = on
			s["engine"].seq_enable(on))
		row.add_child(arm)
		var sel := Button.new()
		sel.text = ("● " if i == current else "") + s["name"]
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
		"next_id": 7,
		"globals": [[G_MASTER_GAIN, 0.25], [G_DELAY_MIX, 0.0], [G_REVERB_MIX, 0.18]],
		"modules": [
			{"id": 1, "type": T_NOTE, "pos": [40, 200], "params": []},
			{"id": 2, "type": T_OSC, "pos": [240, 60], "params": _defaults(T_OSC)},
			{"id": 3, "type": T_ADSR, "pos": [240, 330], "params": _defaults(T_ADSR)},
			{"id": 4, "type": T_FILTER, "pos": [480, 110], "params": _defaults(T_FILTER)},
			{"id": 5, "type": T_VCA, "pos": [720, 180], "params": _defaults(T_VCA)},
			{"id": 6, "type": T_OUTPUT, "pos": [940, 200], "params": []},
		],
		"connections": [[1, 0, 2, 0], [1, 1, 3, 0], [2, 0, 4, 0], [4, 0, 5, 0], [3, 0, 5, 1], [5, 0, 6, 0]],
	}

# Push a synth's data into its (own) engine. Works whether or not it's displayed.
func _realize_engine(s: Dictionary) -> void:
	var e = s["engine"]
	var d = s["data"]
	e.clear_patch()
	for m in d["modules"]:
		e.add_module(int(m["id"]), int(m["type"]))
		var params = m["params"]
		for pi in range(params.size()):
			e.set_module_param(int(m["id"]), pi, float(params[pi]))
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
			modules.append({"id": ch.get_meta("mid"), "type": ch.get_meta("mtype"),
				"pos": [ch.position_offset.x, ch.position_offset.y], "params": params})
	var conns := []
	for c in graph.get_connection_list():
		conns.append([_id(c["from_node"]), int(c["from_port"]), _id(c["to_node"]), int(c["to_port"])])
	return {
		"next_id": next_id,
		"globals": [[G_MASTER_GAIN, master_slider.value], [G_DELAY_MIX, delay_slider.value], [G_REVERB_MIX, reverb_slider.value]],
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
		_make_node(int(m["type"]), int(m["id"]), Vector2(m["pos"][0], m["pos"][1]), m["params"])
	for c in d["connections"]:
		graph.connect_node("M%d" % int(c[0]), int(c[1]), "M%d" % int(c[2]), int(c[3]))
	for g in d["globals"]:
		match int(g[0]):
			G_MASTER_GAIN: master_slider.set_value_no_signal(float(g[1]))
			G_DELAY_MIX: delay_slider.set_value_no_signal(float(g[1]))
			G_REVERB_MIX: reverb_slider.set_value_no_signal(float(g[1]))

# ================================================================== node factory
func _make_node(type: int, id: int, pos: Vector2, params = null) -> void:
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

	var spins := []
	for pi in range(info["params"].size()):
		var p = info["params"][pi]
		var st: float = p.get("step", 0.0)
		if st <= 0.0:
			st = 1.0 if float(p["max"]) >= 50.0 else 0.001
		var hb := HBoxContainer.new()
		var lab := Label.new(); lab.text = p["n"]; lab.custom_minimum_size = Vector2(58, 0)
		var sl := HSlider.new()
		sl.min_value = p["min"]; sl.max_value = p["max"]; sl.step = st; sl.value = p["def"]
		sl.custom_minimum_size = Vector2(90, 0)
		sl.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		var spin := SpinBox.new()
		spin.min_value = p["min"]; spin.max_value = p["max"]; spin.step = st; spin.value = p["def"]
		spin.custom_minimum_size = Vector2(78, 0)
		var idx := pi
		sl.value_changed.connect(func(v):
			spin.set_value_no_signal(v)
			engine().set_module_param(id, idx, v))
		spin.value_changed.connect(func(v):
			sl.set_value_no_signal(v)
			engine().set_module_param(id, idx, v))
		if params != null and pi < params.size():
			sl.set_value_no_signal(float(params[pi]))
			spin.set_value_no_signal(float(params[pi]))
		hb.add_child(lab); hb.add_child(sl); hb.add_child(spin)
		gn.add_child(hb)
		spins.append(spin)
	gn.set_meta("spins", spins)

	graph.add_child(gn)

func _port_color(t: int) -> Color:
	match t:
		1: return Color(0.55, 0.78, 1.0) # CV  — blue
		2: return Color(1.0, 0.7, 0.3)   # MIDI — orange
		_: return Color(0.5, 1.0, 0.6)   # Audio — green

# =============================================================== graph authoring
func _id(node_name) -> int:
	return int(str(node_name).substr(1))

func _on_add_button(type: int) -> void:
	var id := next_id
	next_id += 1
	engine().add_module(id, type)
	var pos := graph.scroll_offset + Vector2(60 + (id % 6) * 30, 60 + (id % 8) * 26)
	_make_node(type, id, pos)

func _on_connection_request(from: StringName, from_port: int, to: StringName, to_port: int) -> void:
	graph.connect_node(from, from_port, to, to_port)
	engine().connect_ports(_id(from), from_port, _id(to), to_port)

func _on_disconnection_request(from: StringName, from_port: int, to: StringName, to_port: int) -> void:
	graph.disconnect_node(from, from_port, to, to_port)
	engine().disconnect_ports(_id(from), from_port, _id(to), to_port)

func _on_delete_nodes(names: Array) -> void:
	for nm in names:
		var node := graph.get_node_or_null(NodePath(str(nm)))
		if node == null:
			continue
		for c in graph.get_connection_list():
			if c["from_node"] == nm or c["to_node"] == nm:
				graph.disconnect_node(c["from_node"], c["from_port"], c["to_node"], c["to_port"])
		engine().remove_module(_id(nm))
		node.queue_free()

# ================================================================== save / load
func _save_rack(path: String) -> void:
	if current >= 0:
		synths[current]["data"] = _capture_patch()
	var rack := {"current": current, "synths": [], "sequencer": _capture_sequencer()}
	for s in synths:
		rack["synths"].append({"name": s["name"], "armed": s["armed"], "patch": s["data"]})
	var f := FileAccess.open(path, FileAccess.WRITE)
	if f == null:
		push_error("could not write " + path)
		return
	f.store_string(JSON.stringify(rack, "\t"))
	f.close()
	print("[rack] saved ", path)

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
		s["player"].queue_free()
	synths.clear()
	current = -1
	for entry in rack["synths"]:
		var e = ClassDB.instantiate("SynthEngine")
		var p := AudioStreamPlayer.new()
		p.stream = e
		add_child(p)
		p.play()
		var s := {"engine": e, "player": p, "name": str(entry["name"]),
			"armed": bool(entry["armed"]), "data": entry["patch"]}
		synths.append(s)
		_realize_engine(s)
	_select(int(rack.get("current", 0)))
	if rack.has("sequencer"):
		_apply_sequencer(rack["sequencer"])
	for s in synths:
		_push_seq_to_engine(s)
	print("[rack] loaded ", path, " (", synths.size(), " synths)")

# =================================================================== sequencer
func _build_sequencer(parent: Control) -> void:
	var panel := PanelContainer.new()
	parent.add_child(panel)
	var v := VBoxContainer.new()
	panel.add_child(v)

	var ctl := HBoxContainer.new()
	v.add_child(ctl)
	seq_play_btn = _btn(ctl, "▶ Play", _toggle_seq)
	var bl := Label.new(); bl.text = "  BPM"; ctl.add_child(bl)
	seq_bpm_spin = SpinBox.new()
	seq_bpm_spin.min_value = 20; seq_bpm_spin.max_value = 300; seq_bpm_spin.value = seq_bpm
	seq_bpm_spin.value_changed.connect(func(x):
		seq_bpm = x
		for s in synths:
			s["engine"].seq_set_bpm(x))
	ctl.add_child(seq_bpm_spin)
	var gl := Label.new(); gl.text = "  gate"; ctl.add_child(gl)
	seq_gate_slider = HSlider.new()
	seq_gate_slider.min_value = 0.05; seq_gate_slider.max_value = 1.0; seq_gate_slider.value = seq_gate
	seq_gate_slider.custom_minimum_size = Vector2(90, 0)
	seq_gate_slider.value_changed.connect(func(x):
		seq_gate = x
		for s in synths:
			s["engine"].seq_set_gate(x))
	ctl.add_child(seq_gate_slider)
	var hint := Label.new()
	hint.text = "   (16-step / 16th notes — plays all armed synths)"
	ctl.add_child(hint)

	var grid := HBoxContainer.new()
	v.add_child(grid)
	var scale := [60, 62, 63, 65, 67, 68, 70, 72] # C natural-minor-ish
	for i in range(SEQ_STEPS):
		var cell := VBoxContainer.new()
		var chk := CheckBox.new()
		chk.button_pressed = (i % 2 == 0)
		cell.add_child(chk)
		var nt := SpinBox.new()
		nt.min_value = 0; nt.max_value = 127; nt.step = 1; nt.value = scale[i % 8]
		nt.custom_minimum_size = Vector2(48, 0)
		cell.add_child(nt)
		grid.add_child(cell)
		seq_checks.append(chk); seq_notes.append(nt); seq_cells.append(cell)
		var idx := i
		chk.toggled.connect(func(_on): _seq_step_changed(idx))
		nt.value_changed.connect(func(_v): _seq_step_changed(idx))

func _step_dur() -> float:
	return (60.0 / seq_bpm) / 4.0 # 16th notes (visual playhead only)

func _toggle_seq() -> void:
	seq_playing = not seq_playing
	seq_play_btn.text = "■ Stop" if seq_playing else "▶ Play"
	for s in synths:
		s["engine"].seq_play(seq_playing)
	if seq_playing:
		seq_step = -1
		seq_acc = 0.0
	else:
		for c in seq_cells:
			c.modulate = Color.WHITE

# Visual playhead only — the real note timing runs sample-accurately in C++.
func _process(delta: float) -> void:
	if not seq_playing:
		return
	seq_acc += delta
	var sd := _step_dur()
	while seq_acc >= sd:
		seq_acc -= sd
		seq_step = (seq_step + 1) % SEQ_STEPS
		for i in range(seq_cells.size()):
			seq_cells[i].modulate = Color(0.5, 1.0, 0.5) if i == seq_step else Color.WHITE

func _seq_step_changed(i: int) -> void:
	var on: bool = seq_checks[i].button_pressed
	var note := int(seq_notes[i].value)
	for s in synths:
		s["engine"].seq_set_step(i, on, note)

# Push the whole sequencer state to one engine (new synth / after load).
func _push_seq_to_engine(s: Dictionary) -> void:
	var e = s["engine"]
	e.seq_set_bpm(seq_bpm)
	e.seq_set_gate(seq_gate)
	for i in range(SEQ_STEPS):
		e.seq_set_step(i, seq_checks[i].button_pressed, int(seq_notes[i].value))
	e.seq_enable(s["armed"])
	if seq_playing:
		e.seq_play(true)

func _capture_sequencer() -> Dictionary:
	var steps := []
	for i in range(SEQ_STEPS):
		steps.append({"on": seq_checks[i].button_pressed, "note": int(seq_notes[i].value)})
	return {"bpm": seq_bpm, "gate": seq_gate, "steps": steps}

func _apply_sequencer(d: Dictionary) -> void:
	seq_bpm = float(d.get("bpm", 120.0))
	seq_gate = float(d.get("gate", 0.5))
	seq_bpm_spin.set_value_no_signal(seq_bpm)
	seq_gate_slider.set_value_no_signal(seq_gate)
	var steps = d.get("steps", [])
	for i in range(min(steps.size(), SEQ_STEPS)):
		seq_checks[i].button_pressed = bool(steps[i]["on"])
		seq_notes[i].set_value_no_signal(int(steps[i]["note"]))

# ======================================================================= playing
func _midi(semi: int) -> int:
	return 60 + semi + octave * 12

func _unhandled_input(event: InputEvent) -> void:
	if not (event is InputEventKey) or event.echo:
		return
	var kc: int = event.keycode
	if event.pressed:
		if KEYMAP.has(kc):
			var m := _midi(KEYMAP[kc])
			held[kc] = m
			for s in synths:
				if s["armed"]:
					s["engine"].note_on(m, 0.9)
		elif kc == KEY_Z:
			octave = max(octave - 1, -4)
		elif kc == KEY_X:
			octave = min(octave + 1, 4)
	else:
		if held.has(kc):
			var m: int = held[kc]
			held.erase(kc)
			for s in synths:
				s["engine"].note_off(m) # off to all, avoids stuck notes
