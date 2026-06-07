class_name SynthPatch

## Build or load a synth patch into a [SynthEngine] without the patcher UI.
## Use from gameplay code: create an engine, realize a patch, assign it to any
## audio player (AudioStreamPlayer / AudioStreamPlayer2D / 3D), then note_on().

# A standard subtractive voice + master reverb, built with the typed factories.
# Trigger notes with engine.note_on(midi, velocity) / engine.note_off(midi).
static func build_default(engine: SynthEngine) -> void:
	engine.clear_patch()
	var keyboard := engine.add_keyboard()
	var voices := engine.add_voices()
	var osc := engine.add_oscillator(); osc.waveform = 1
	var env := engine.add_adsr()
	var filt := engine.add_filter(); filt.cutoff = 1800.0; filt.resonance = 0.3
	var vca := engine.add_vca()
	var output := engine.add_output()
	var master_in := engine.add_master_in()
	var rev := engine.add_reverb(); rev.mix = 0.25
	var master_out := engine.add_master_out()

	keyboard.connect_to(voices)                                         # keyboard -> voices
	voices.connect_to(osc, SynthModule.PITCH)                           # voices.pitch -> osc
	voices.connect_to(env, SynthModule.GATE)                            # voices.gate  -> adsr
	osc.connect_to(filt).connect_to(vca)                               # osc -> filter -> vca
	env.connect_to(vca, SynthModule.OUT, SynthModule.CV)                # adsr -> vca.cv
	vca.connect_to(output)                                              # vca -> output
	master_in.connect_to(rev)                                           # master in -> reverb
	rev.connect_to(master_out, SynthModule.LEFT, SynthModule.LEFT)      # reverb L -> out L
	rev.connect_to(master_out, SynthModule.RIGHT, SynthModule.RIGHT)    # reverb R -> out R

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
