class_name ScopeDisplay
extends Control

## Tiny oscilloscope: draws the latest sample window from a Scope module.

var samples: PackedFloat32Array = PackedFloat32Array()

func set_samples(s: PackedFloat32Array) -> void:
	samples = s
	queue_redraw()

func _draw() -> void:
	draw_rect(Rect2(Vector2.ZERO, size), Color(0.07, 0.07, 0.1))
	var n := samples.size()
	var w := size.x
	var h := size.y
	draw_line(Vector2(0, h * 0.5), Vector2(w, h * 0.5), Color(0.2, 0.2, 0.26), 1.0)
	if n < 2:
		return
	var pts := PackedVector2Array()
	pts.resize(n)
	for i in n:
		var x := float(i) / float(n - 1) * w
		var y := h * 0.5 - clampf(samples[i], -1.0, 1.0) * h * 0.45
		pts[i] = Vector2(x, y)
	draw_polyline(pts, Color(0.4, 1.0, 0.55), 1.0)
