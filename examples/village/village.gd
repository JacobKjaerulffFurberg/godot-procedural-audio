extends Node2D

## Village sim — a playable example of Procedural Audio.
##
## 16 houses, each running its own SynthEngine with a looping sequencer pattern,
## all registered to the ONE shared SynthClock (SynthClock.global()) so they share
## a tempo and start together (their native sequencers stay locked). A house
## produces a resource every time its sequencer fires a note — so the economy's
## rhythm IS the music. The beat dot (top-right) pulses on the global beat:
## gameplay riding the same clock the music runs on.
##
## Set this as the main scene (or run it directly) with Procedural Audio enabled.
## Space = play/stop. Drag the BPM slider to speed up the whole village.

const BUS := "Village"
const STEPS := 16
const G_MASTER_GAIN := 0   # GlobalId.G_MASTER_GAIN
const COLS := 4

var clock: SynthClock
var _houses: Array = []
var _total := 0
var _total_label: Label
var _beat_dot: ColorRect

# 16 houses, generated so they harmonise: every house plays notes from a C minor
# pentatonic across a few octaves, with rotating presets and rhythmic patterns.
func _house_defs() -> Array:
	var presets := [SynthPatch.Preset.BASS, SynthPatch.Preset.PLUCK, SynthPatch.Preset.ZAP, SynthPatch.Preset.BELL]
	var penta := [0, 3, 5, 7, 10]
	var patterns := [
		[0, -1, -1, -1,  -1, -1, -1, -1,  0, -1, -1, -1,  -1, -1, -1, -1],   # half notes
		[0, -1, -1, -1,  0, -1, -1, -1,  0, -1, -1, -1,  0, -1, -1, -1],     # quarters
		[-1, -1, 0, -1,  -1, -1, 0, -1,  -1, -1, 0, -1,  -1, -1, 0, -1],     # offbeats
		[0, -1, 0, -1,  -1, 0, -1, -1,  0, -1, -1, 0,  -1, 0, -1, -1],       # syncopated
	]
	var names := ["Forge", "Bakery", "Mill", "Tavern", "Smithy", "Dock", "Farm", "Chapel",
		"Market", "Stable", "Brewery", "Lodge", "Quarry", "Garden", "Watch", "Well"]
	var defs := []
	for i in 16:
		defs.append({
			"name": names[i],
			"preset": presets[i % presets.size()],
			"color": Color.from_hsv(float(i) / 16.0, 0.45, 0.85),
			"root": 36 + penta[i % penta.size()] + 12 * (i % 3),
			"steps": patterns[i % patterns.size()],
		})
	return defs

func _ready() -> void:
	_setup_bus()
	var cam := Camera2D.new()
	cam.zoom = Vector2(0.72, 0.72)              # zoom out so the whole village fits
	add_child(cam)

	clock = SynthClock.global()                 # the one shared, app-wide clock
	clock.bpm = 110.0
	if not clock.beat.is_connected(_on_beat):
		clock.beat.connect(_on_beat)

	_build_ui()
	_build_houses()
	clock.play()

func _exit_tree() -> void:
	if is_instance_valid(clock):
		if clock.beat.is_connected(_on_beat):
			clock.beat.disconnect(_on_beat)
		for h in _houses:
			clock.unregister(h.engine)

func _setup_bus() -> void:
	if AudioServer.get_bus_index(BUS) != -1:
		return
	var idx := AudioServer.bus_count
	AudioServer.add_bus(idx)
	AudioServer.set_bus_name(idx, BUS)
	AudioServer.set_bus_send(idx, "Master")
	var lim := AudioEffectLimiter.new()
	lim.ceiling_db = -1.0
	AudioServer.add_bus_effect(idx, lim)

func _build_houses() -> void:
	var defs := _house_defs()
	var sx := 200.0
	var sy := 155.0
	var rows: int = ceili(float(defs.size()) / COLS)
	for i in defs.size():
		var col := i % COLS
		var row := i / COLS
		var x := (col - (COLS - 1) * 0.5) * sx
		var y := (row - (rows - 1) * 0.5) * sy
		_build_house(defs[i], Vector2(x, y))

func _build_house(data: Dictionary, pos: Vector2) -> void:
	# --- audio: a preset voice driven by its own sequencer ---
	var e := SynthEngine.new()
	var h := SynthPatch.build(e, data.preset)
	e.set_global(G_MASTER_GAIN, 0.13)               # headroom for 16 stacked voices
	var seq := e.add_sequencer()
	seq.connect_to(h.voices)                         # sequencer.midi -> voices.midi
	for s in STEPS:
		var off: int = data.steps[s]
		seq.set_step(s, off >= 0, data.root + max(off, 0))

	var player := AudioStreamPlayer2D.new()
	player.stream = e
	player.bus = BUS
	add_child(player)
	player.position = pos
	player.play()
	clock.register(e)

	# --- visuals: a coloured house with a name + running count ---
	var node := Node2D.new()
	node.position = pos
	add_child(node)
	var body := ColorRect.new()
	body.size = Vector2(120, 92)
	body.position = -body.size * 0.5
	body.pivot_offset = body.size * 0.5
	body.color = data.color
	node.add_child(body)
	var label := Label.new()
	label.position = Vector2(-60, 52)
	label.size = Vector2(120, 0)
	label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	label.text = "%s\n0" % data.name
	node.add_child(label)

	var house := {"data": data, "engine": e, "body": body, "label": label, "node": node, "count": 0}
	_houses.append(house)
	var idx := _houses.size() - 1
	# Produce a resource each time this house's sequencer fires a note.
	e.sequencer_step.connect(func(_seq_id, _step, _note): _produce(idx))

func _produce(idx: int) -> void:
	var house: Dictionary = _houses[idx]
	house.count += 1
	_total += 1
	house.label.text = "%s\n%d" % [house.data.name, house.count]
	_total_label.text = "Resources: %d" % _total
	var body: ColorRect = house.body
	body.scale = Vector2(1.18, 1.18)
	create_tween().tween_property(body, "scale", Vector2.ONE, 0.18)
	_popup("+1", house.node.position + Vector2(0, -70), house.data.color)

func _popup(text: String, pos: Vector2, color: Color) -> void:
	var l := Label.new()
	l.text = text
	l.position = pos
	l.modulate = color
	add_child(l)
	var t := create_tween()
	t.set_parallel(true)
	t.tween_property(l, "position", pos + Vector2(0, -42), 0.6)
	t.tween_property(l, "modulate:a", 0.0, 0.6)
	t.chain().tween_callback(l.queue_free)

func _on_beat(_index: int) -> void:
	if not _beat_dot:
		return
	_beat_dot.scale = Vector2(1.4, 1.4)
	create_tween().tween_property(_beat_dot, "scale", Vector2.ONE, 0.22)

func _build_ui() -> void:
	var canvas := CanvasLayer.new()
	add_child(canvas)
	_total_label = Label.new()
	_total_label.text = "Resources: 0"
	_total_label.position = Vector2(16, 12)
	_total_label.add_theme_font_size_override("font_size", 28)
	canvas.add_child(_total_label)

	# Beat indicator (top-right) — pulses on the global clock.
	_beat_dot = ColorRect.new()
	_beat_dot.size = Vector2(28, 28)
	_beat_dot.position = Vector2(1100, 18)
	_beat_dot.pivot_offset = _beat_dot.size * 0.5
	_beat_dot.color = Color("ffd36b")
	canvas.add_child(_beat_dot)

	var box := HBoxContainer.new()
	box.position = Vector2(16, 54)
	canvas.add_child(box)
	var play_btn := Button.new()
	play_btn.text = "Stop"
	play_btn.pressed.connect(func():
		if clock.playing:
			clock.stop(); play_btn.text = "Play"
		else:
			clock.play(); play_btn.text = "Stop")
	box.add_child(play_btn)
	var bl := Label.new(); bl.text = "   BPM "; box.add_child(bl)
	var bpm := HSlider.new()
	bpm.min_value = 60; bpm.max_value = 180; bpm.value = clock.bpm
	bpm.custom_minimum_size = Vector2(180, 0)
	bpm.value_changed.connect(func(v): clock.bpm = v)
	box.add_child(bpm)
	var hint := Label.new()
	hint.text = "Space = play/stop"
	hint.position = Vector2(16, 92)
	canvas.add_child(hint)

func _process(_delta: float) -> void:
	for h in _houses:
		h.engine.poll_events()   # drain step events so houses can react

func _unhandled_input(event: InputEvent) -> void:
	if event is InputEventKey and event.pressed and not event.echo and event.keycode == KEY_SPACE:
		if clock.playing:
			clock.stop()
		else:
			clock.play()
