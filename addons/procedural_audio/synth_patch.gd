class_name SynthPatch

## Build or load a synth patch into a [SynthEngine] without the patcher UI.
## Use from gameplay code: create an engine, build a patch (a [enum Preset] or a
## custom one), assign the engine to any audio player (AudioStreamPlayer /
## AudioStreamPlayer2D / 3D), then trigger it with [code]note_on/note_off[/code].

## Ready-made voices for quick, quirky game audio. Pass one to [method build].
enum Preset {
	DEFAULT, ## Balanced saw lead with a touch of reverb.
	BASS,    ## Deep, punchy square bass — game UI thuds, footsteps.
	PLUCK,   ## Short plucky stab — pickups, blips, menu moves.
	LEAD,    ## Sustained saw lead with vibrato — melodies.
	BELL,    ## Sine bell with a long tail — coins, chimes, rewards.
	CHIP,    ## Raw square wave, no filter — 8-bit / chiptune.
	ZAP,     ## Filtered noise burst — lasers, hits, explosions.
}

## Build a preset voice into [param engine] and return its module handles (keys:
## keyboard, voices, osc, noise, mixer, env, filter, vca, output, reverb) so you
## can tweak or extend it. Then play it: e.g.
## [code]engine.note_on(72); await get_tree().create_timer(0.2).timeout; engine.note_off(72)[/code].
static func build(engine: SynthEngine, preset: Preset = Preset.DEFAULT) -> Dictionary:
	match preset:
		Preset.BASS: return build_bass(engine)
		Preset.PLUCK: return build_pluck(engine)
		Preset.LEAD: return build_lead(engine)
		Preset.BELL: return build_bell(engine)
		Preset.CHIP: return build_chip(engine)
		Preset.ZAP: return build_zap(engine)
		_: return build_default(engine)

# Build the shared voice skeleton and return its handles. Signal path:
#   Keyboard -> Voices -> (Osc + Noise -> Mixer) -> Filter -> VCA -> Output
#   Voices.gate -> ADSR -> VCA.cv ;  MasterIn -> Reverb -> MasterOut (stereo)
# Presets just dial in the handles this returns.
static func _skeleton(engine: SynthEngine) -> Dictionary:
	engine.clear_patch()
	var keyboard := engine.add_keyboard()
	var voices := engine.add_voices()
	var osc := engine.add_oscillator()
	var noise := engine.add_noise()
	var mixer := engine.add_mixer(); mixer.a = 1.0; mixer.b = 0.0; mixer.c = 0.0; mixer.d = 0.0
	var env := engine.add_adsr()
	var filt := engine.add_filter()
	var vca := engine.add_vca()
	var output := engine.add_output()
	var master_in := engine.add_master_in()
	var rev := engine.add_reverb()
	var master_out := engine.add_master_out()

	keyboard.connect_to(voices)
	voices.connect_to(osc, SynthModule.PITCH)
	voices.connect_to(env, SynthModule.GATE)
	osc.connect_to(mixer, SynthModule.OUT, SynthModule.A)
	noise.connect_to(mixer, SynthModule.OUT, SynthModule.B)
	mixer.connect_to(filt).connect_to(vca)
	env.connect_to(vca, SynthModule.OUT, SynthModule.CV)
	vca.connect_to(output)
	master_in.connect_to(rev)
	rev.connect_to(master_out, SynthModule.LEFT, SynthModule.LEFT)
	rev.connect_to(master_out, SynthModule.RIGHT, SynthModule.RIGHT)
	return {
		"keyboard": keyboard, "voices": voices, "osc": osc, "noise": noise,
		"mixer": mixer, "env": env, "filter": filt, "vca": vca,
		"output": output, "reverb": rev,
	}

# A balanced saw lead with a little reverb (the original default voice).
static func build_default(engine: SynthEngine) -> Dictionary:
	var n := _skeleton(engine)
	n.osc.waveform = 1                       # saw
	n.filter.cutoff = 1800.0; n.filter.resonance = 0.3
	n.env.attack = 0.005; n.env.decay = 0.15; n.env.sustain = 0.75; n.env.release = 0.3
	n.reverb.mix = 0.25
	return n

# Deep, punchy square bass.
static func build_bass(engine: SynthEngine) -> Dictionary:
	var n := _skeleton(engine)
	n.osc.waveform = 2; n.osc.tune = -12.0   # square, an octave down
	n.filter.cutoff = 600.0; n.filter.resonance = 0.4
	n.env.attack = 0.002; n.env.decay = 0.18; n.env.sustain = 0.4; n.env.release = 0.1
	n.reverb.mix = 0.0
	return n

# Short plucky stab — pickups, blips, menu moves.
static func build_pluck(engine: SynthEngine) -> Dictionary:
	var n := _skeleton(engine)
	n.osc.waveform = 1
	n.filter.cutoff = 2600.0; n.filter.resonance = 0.5
	n.env.attack = 0.002; n.env.decay = 0.13; n.env.sustain = 0.0; n.env.release = 0.12
	n.reverb.mix = 0.15
	return n

# Sustained saw lead with gentle vibrato (an LFO into the oscillator's FM input).
static func build_lead(engine: SynthEngine) -> Dictionary:
	var n := _skeleton(engine)
	n.osc.waveform = 1
	n.filter.cutoff = 3000.0; n.filter.resonance = 0.25
	n.env.attack = 0.01; n.env.decay = 0.2; n.env.sustain = 0.8; n.env.release = 0.25
	n.reverb.mix = 0.2
	var lfo := engine.add_lfo(); lfo.rate = 5.5
	lfo.connect_to(n.osc, SynthModule.OUT, SynthModule.FM)
	n.osc.fm_amount = 6.0                    # subtle pitch wobble
	return n

# Sine bell with a long tail — coins, chimes, rewards.
static func build_bell(engine: SynthEngine) -> Dictionary:
	var n := _skeleton(engine)
	n.osc.waveform = 0; n.osc.tune = 12.0    # sine, an octave up
	n.filter.cutoff = 6000.0; n.filter.resonance = 0.1
	n.env.attack = 0.005; n.env.decay = 0.3; n.env.sustain = 0.2; n.env.release =.2
	n.reverb.mix = 0.4
	return n

# Raw square wave with the filter wide open — 8-bit / chiptune.
static func build_chip(engine: SynthEngine) -> Dictionary:
	var n := _skeleton(engine)
	n.osc.waveform = 2
	n.filter.cutoff = 18000.0; n.filter.resonance = 0.0
	n.env.attack = 0.075; n.env.decay = 0.08; n.env.sustain = 0.6; n.env.release = 0.05
	n.reverb.mix = 0.0
	return n

# Filtered noise burst — lasers, hits, explosions.
static func build_zap(engine: SynthEngine) -> Dictionary:
	var n := _skeleton(engine)
	n.mixer.a = 0.0; n.mixer.b = 1.0         # noise only
	n.filter.cutoff = 4000.0; n.filter.resonance = 0.3
	n.env.attack = 0.001; n.env.decay = 0.12; n.env.sustain = 0.0; n.env.release = 0.1
	n.reverb.mix = 0.1
	return n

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
