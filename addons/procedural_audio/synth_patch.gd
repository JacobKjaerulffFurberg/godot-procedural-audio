class_name SynthPatch

## Build or load a synth patch into a [SynthEngine] without the patcher UI.
## Use from gameplay code: create an engine, realize a patch, assign it to any
## audio player (AudioStreamPlayer / AudioStreamPlayer2D / 3D), then note_on().

# A standard subtractive voice + master reverb, built with the typed factories.
# Trigger notes with engine.note_on(midi, velocity) / engine.note_off(midi).
static func build_default(engine: SynthEngine) -> void:
	engine.clear_patch()
	engine.add_keyboard(1)
	engine.add_voices(2)
	var osc := engine.add_oscillator(3)
	osc.waveform = 1
	var env := engine.add_adsr(4)
	var filt := engine.add_filter(5)
	filt.cutoff = 1800.0
	filt.resonance = 0.3
	engine.add_vca(6)
	engine.add_output(7)
	engine.add_master_in(8)
	var rev := engine.add_reverb(9)
	rev.mix = 0.25
	engine.add_master_out(10)
	engine.connect_ports(1, 0, 2, 0)  # keyboard -> voices
	engine.connect_ports(2, 0, 3, 0)  # voices.pitch -> osc.pitch
	engine.connect_ports(2, 1, 4, 0)  # voices.gate  -> adsr.gate
	engine.connect_ports(3, 0, 5, 0)  # osc -> filter
	engine.connect_ports(5, 0, 6, 0)  # filter -> vca
	engine.connect_ports(4, 0, 6, 1)  # adsr -> vca.cv
	engine.connect_ports(6, 0, 7, 0)  # vca -> output
	engine.connect_ports(8, 0, 9, 0)  # master in -> reverb
	engine.connect_ports(9, 0, 10, 0) # reverb L  -> master out L
	engine.connect_ports(9, 1, 10, 1) # reverb R  -> master out R

# Realize a patch dict (the format the patcher's "Save Synth" writes) into an
# engine. Self-contained: reads param names from the module handles themselves.
static func realize(engine: SynthEngine, data: Dictionary) -> void:
	engine.clear_patch()
	for m in data.get("modules", []):
		var h: SynthModule = engine.add_module(int(m["id"]), int(m["type"]))
		var params = m.get("params", [])
		var names := h.get_param_names()
		for pi in range(min(params.size(), names.size())):
			h.set_param(names[pi], float(params[pi]))
		if m.has("seq"):
			var sq := h as SynthSequencer
			var sd: Dictionary = m["seq"]
			sq.set_gate(float(sd.get("gate", 0.5)))
			sq.set_swing(float(sd.get("swing", 0.0)))
			var steps = sd.get("steps", [])
			for i in range(steps.size()):
				sq.set_step(i, bool(steps[i]["on"]), int(steps[i]["note"]))
	for c in data.get("connections", []):
		engine.connect_ports(int(c[0]), int(c[1]), int(c[2]), int(c[3]))
	for g in data.get("globals", []):
		engine.set_global(int(g[0]), float(g[1]))

# Load a single-synth patch JSON (from the patcher's "Save Synth") and realize it.
static func load_file(engine: SynthEngine, path: String) -> bool:
	var f := FileAccess.open(path, FileAccess.READ)
	if f == null:
		return false
	var d = JSON.parse_string(f.get_as_text())
	f.close()
	if typeof(d) != TYPE_DICTIONARY:
		return false
	realize(engine, d)
	return true
